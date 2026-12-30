#!/usr/bin/env python3
"""
Standalone SH-4 ELF32 LE cross-builder & strict CFW ABI auditor for BMW CIC apps.

Zero external Python dependencies (stdlib only). Checks that every compiled app.so:
  - is a little-endian SH-4 shared library (ELF32, e_type=ET_DYN, e_machine=42)
  - includes a SysV hash section (SHT_HASH, required by QNX dlopen)
  - exports ONLY 'cfw_app_query'
  - declares NO DT_NEEDED shared libraries
  - references ONLY symbols allowed by symbols.txt

Usage:
  python tools/build_app_sh4.py --all
  python tools/build_app_sh4.py cic-sport-gauges cic-fault-memory
  python tools/build_app_sh4.py --all --sdk-dir .sdk --toolchain-dir /path/to/bin
"""
import argparse
import os
import shutil
import struct
import subprocess
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
APPS_DIR = REPO_ROOT / "apps"
COMMON_DIR = APPS_DIR / "common"

APP_CFLAGS = [
    "-m4",
    "-ml",
    "-Wa,-isa=sh4",
    "-std=gnu99",
    "-Os",
    "-fPIC",
    "-ffreestanding",
    "-fno-stack-protector",
    "-fno-asynchronous-unwind-tables",
    "-Wall",
    "-Wextra",
    "-nostdinc",
    "-DLV_CONF_INCLUDE_SIMPLE",
    "-fno-leading-underscore",
    "-mdiv=inv",
]

APP_LDFLAGS = [
    "-m", "shlelf",
    "-EL",
    "-shared",
    "-soname", "app.so",
    "--hash-style=sysv",
    "-z", "norelro",
    "-z", "max-page-size=0x1000",
    "-z", "noseparate-code",
    "--build-id=none",
    "-s",
]


def resolve_sdk_dir(explicit: Path | None) -> Path:
    candidates = []
    if explicit:
        candidates.append(explicit.resolve())
    if os.environ.get("CIC_SDK_DIR"):
        candidates.append(Path(os.environ["CIC_SDK_DIR"]).resolve())
    candidates.append(REPO_ROOT / ".sdk")
    candidates.append(REPO_ROOT.parent / "idemu" / "sdk-build")
    for c in candidates:
        if (c / "include" / "cicfw" / "app.h").is_file():
            return c
    raise SystemExit(
        "CFW SDK not found. Run:\n"
        "  python tools/setup_sdk.py\n"
        "or pass --sdk-dir / set CIC_SDK_DIR."
    )


def resolve_toolchain(explicit: Path | None) -> tuple[Path, Path]:
    """Return (gcc_path, ld_path) for SH-4 cross compilation."""
    search_dirs: list[Path] = []
    if explicit:
        search_dirs.append(explicit.resolve())
    if os.environ.get("SH4_TOOLCHAIN_DIR"):
        search_dirs.append(Path(os.environ["SH4_TOOLCHAIN_DIR"]).resolve())
    search_dirs.append(REPO_ROOT.parent / "idemu" / "toolchain" / "sh4-mingw" / "out" / "bin")

    prefixes = ("sh4-elf-", "sh4-linux-gnu-")
    for d in search_dirs:
        for pfx in prefixes:
            for ext in (".exe", ""):
                cc = d / f"{pfx}gcc{ext}"
                ld = d / f"{pfx}ld{ext}"
                if cc.is_file() and ld.is_file():
                    return cc, ld

    for pfx in prefixes:
        cc_str = shutil.which(f"{pfx}gcc")
        ld_str = shutil.which(f"{pfx}ld")
        if cc_str and ld_str:
            return Path(cc_str), Path(ld_str)

    raise SystemExit(
        "SH-4 cross-compiler not found (sh4-elf-gcc or sh4-linux-gnu-gcc).\n"
        "Install gcc-sh4-linux-gnu (Linux), add your SH-4 toolchain to PATH,\n"
        "or pass --toolchain-dir / set SH4_TOOLCHAIN_DIR."
    )


def audit_sh4_so(path: Path) -> tuple[set[str], set[str], list[str], bool]:
    """Inspect SH-4 ELF32 LE shared library: (exported, undefined, needed, has_sysv_hash)."""
    d = path.read_bytes()
    if len(d) < 52 or d[:6] != b"\x7fELF\x01\x01":
        raise ValueError(f"Not an ELF32 little-endian binary: {path.name}")
    e_type, e_machine = struct.unpack_from("<HH", d, 16)
    if (e_type, e_machine) != (3, 42):
        raise ValueError(f"Expected SH-4 ET_DYN (3, 42), got ({e_type}, {e_machine}): {path.name}")

    e_shoff = struct.unpack_from("<I", d, 32)[0]
    e_shentsize, e_shnum = struct.unpack_from("<HH", d, 46)
    sections = [struct.unpack_from("<10I", d, e_shoff + i * e_shentsize) for i in range(e_shnum)]

    def read_cstr(off: int) -> str:
        end = d.index(b"\0", off)
        return d[off:end].decode("ascii", "replace")

    exported: set[str] = set()
    undefined: set[str] = set()
    needed: list[str] = []
    has_sysv_hash = False

    for sh in sections:
        sh_type, sh_offset, sh_size, sh_link = sh[1], sh[4], sh[5], sh[6]
        if sh_type == 5:  # SHT_HASH (SysV)
            has_sysv_hash = True
        elif sh_type == 11:  # SHT_DYNSYM
            str_off = sections[sh_link][4]
            for i in range(sh_offset + 16, sh_offset + sh_size, 16):
                st_name, _, _, st_info, _, st_shndx = struct.unpack_from("<IIIBBH", d, i)
                if (st_info >> 4) in (1, 2):  # STB_GLOBAL / STB_WEAK
                    sym = read_cstr(str_off + st_name)
                    if st_shndx:
                        exported.add(sym)
                    else:
                        undefined.add(sym)
        elif sh_type == 6:  # SHT_DYNAMIC
            str_off = sections[sh_link][4]
            for i in range(sh_offset, sh_offset + sh_size, 8):
                d_tag, d_val = struct.unpack_from("<II", d, i)
                if d_tag == 1:  # DT_NEEDED
                    needed.append(read_cstr(str_off + d_val))

    return exported, undefined, needed, has_sysv_hash


def build_one(
    app_dir: Path,
    sdk_dir: Path,
    cc: Path,
    ld: Path,
    builtin: str,
    allowed: set[str] | None,
    env: dict[str, str],
) -> None:
    app_c = app_dir / "app.c"
    if not app_c.is_file():
        raise SystemExit(f"Missing {app_c}")

    out_dir = app_dir / "build" / "sh4"
    out_dir.mkdir(parents=True, exist_ok=True)
    obj = out_dir / "app.o"
    so = out_dir / "app.so"
    map_file = out_dir / "app.map"
    map_file.write_text("{ global: cfw_app_query; local: *; };\n", encoding="ascii", newline="\n")

    cflags = [
        *APP_CFLAGS,
        "-isystem", str(sdk_dir / "include-app" / "libc"),
        "-isystem", builtin,
        f"-I{sdk_dir / 'include'}",
        f"-I{COMMON_DIR}",
        f"-I{app_dir}",
    ]
    r_cc = subprocess.run([str(cc), *cflags, "-c", str(app_c), "-o", str(obj)], env=env, capture_output=True, text=True)
    if r_cc.stderr:
        print(r_cc.stderr, end="")
    if r_cc.returncode != 0:
        raise SystemExit(f"[{app_dir.name}] Compile failed (rc={r_cc.returncode})")

    ldflags = [*APP_LDFLAGS, "--version-script", str(map_file), str(obj), "-o", str(so)]
    r_ld = subprocess.run([str(ld), *ldflags], env=env, capture_output=True, text=True)
    if r_ld.stderr:
        print(r_ld.stderr, end="")
    if r_ld.returncode != 0:
        raise SystemExit(f"[{app_dir.name}] Link failed (rc={r_ld.returncode})")

    map_file.unlink(missing_ok=True)
    obj.unlink(missing_ok=True)

    exported, undefined, needed, sysv = audit_sh4_so(so)
    if exported != {"cfw_app_query"} or needed or not sysv:
        raise SystemExit(f"[{app_dir.name}] FAIL exports={sorted(exported)} needed={needed} sysv={sysv}")
    if allowed is not None:
        bad = sorted(undefined - allowed)
        if bad:
            raise SystemExit(f"[{app_dir.name}] FAIL disallowed undefined symbols: {bad}")
    sym_note = f"undef={len(undefined):2d}" if allowed is not None else f"undef={len(undefined):2d} (no symbols.txt)"
    print(f"[OK] {app_dir.name:20s} -> {so.stat().st_size:6d} B | {sym_note} | exp=['cfw_app_query'] | sysv=True")


def main() -> None:
    ap = argparse.ArgumentParser(description="Build & ELF-audit BMW CIC CFW apps for QNX SH-4")
    ap.add_argument("--all", action="store_true", help="Build all apps under apps/cic-*")
    ap.add_argument("--sdk-dir", type=Path, help="Path to SDK folder containing include/cicfw and symbols.txt")
    ap.add_argument("--toolchain-dir", type=Path, help="Directory containing sh4-elf-gcc / sh4-linux-gnu-gcc")
    ap.add_argument("apps", nargs="*", help="App directory names under apps/")
    args = ap.parse_args()

    sdk_dir = resolve_sdk_dir(args.sdk_dir)
    cc, ld = resolve_toolchain(args.toolchain_dir)

    env = os.environ.copy()
    env["PATH"] = str(cc.parent) + os.pathsep + env.get("PATH", "")
    builtin = subprocess.run([str(cc), "-print-file-name=include"], env=env, capture_output=True, text=True, check=True).stdout.strip()

    sym_file = sdk_dir / "symbols.txt"
    allowed: set[str] | None = None
    if sym_file.is_file():
        allowed = set(sym_file.read_text(encoding="ascii").split())
    else:
        print(f"WARNING: {sym_file} not found — skipping undefined symbol whitelist check.")

    targets = []
    if args.all:
        for p in sorted(APPS_DIR.iterdir()):
            if p.is_dir() and p.name.startswith("cic-") and (p / "app.c").is_file() and (p / "plugin.ini").is_file():
                targets.append(p)
    else:
        targets = [APPS_DIR / a for a in args.apps]
    if not targets:
        raise SystemExit("No apps selected. Pass --all or app names.")

    print(f"SDK:       {sdk_dir}")
    print(f"Toolchain: {cc}")
    for t in targets:
        build_one(t, sdk_dir, cc, ld, builtin, allowed, env)
    print(f"ALL {len(targets)} APPS BUILT & ELF-AUDITED OK.")


if __name__ == "__main__":
    main()
