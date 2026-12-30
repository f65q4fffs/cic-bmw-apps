#!/usr/bin/env python3
"""
Instant Native Windows LVGL 8.3.11 Previewer for BMW CIC CFW Apps.

Compiles any apps/<app>/app.c against host_sim.c + liblvgl.a in < 1 second —
zero QEMU / IDEmu boot needed!

Usage:
  python tools/host_preview/preview.py --build-lvgl
  python tools/host_preview/preview.py --app cic-sport-gauges --live
  python tools/host_preview/preview.py --app cic-fault-memory --dump out.png --steps "tick:1800,key:push,tick:400"
"""
import argparse
import os
import shutil
import struct
import subprocess
import tarfile
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO_ROOT = HERE.parents[1]
APPS_DIR = REPO_ROOT / "apps"
COMMON_DIR = APPS_DIR / "common"
BUILD_DIR = HERE / "build"
DATA_ROOT = BUILD_DIR / "fs_data"
USB_ROOT = BUILD_DIR / "fs_usb"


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


def resolve_mingw() -> tuple[Path, Path]:
    search_dirs: list[Path] = []
    if os.environ.get("W64DEVKIT_DIR"):
        p = Path(os.environ["W64DEVKIT_DIR"]).resolve()
        search_dirs.extend([p / "bin", p])
    search_dirs.append(REPO_ROOT.parent / "idemu" / "toolchain" / "w64devkit" / "bin")

    for d in search_dirs:
        for ext in (".exe", ""):
            gcc = d / f"gcc{ext}"
            ar = d / f"ar{ext}"
            if gcc.is_file() and ar.is_file():
                return gcc, ar

    gcc_str = shutil.which("gcc")
    ar_str = shutil.which("ar")
    if gcc_str and ar_str:
        return Path(gcc_str), Path(ar_str)

    raise SystemExit(
        "Host C compiler (gcc / ar) not found.\n"
        "Install w64devkit (https://github.com/skeeto/w64devkit) and set W64DEVKIT_DIR or add its bin/ to PATH."
    )


def resolve_lvgl_src(sdk_dir: Path) -> Path:
    for cand in (
        sdk_dir / "lvgl",
        BUILD_DIR / "lvgl_src",
        REPO_ROOT.parent / "idemu" / "tools" / "host_preview" / "lvgl_src",
    ):
        if (cand / "lvgl.h").is_file() and (cand / "src").is_dir():
            return cand

    tar_path = sdk_dir / "lvgl-74d0a81.tar.gz"
    if tar_path.is_file():
        dst = BUILD_DIR / "lvgl_src"
        print(f"Extracting {tar_path.name} -> {dst} ...")
        tmp = BUILD_DIR / "_lvgl_extract"
        if tmp.exists():
            shutil.rmtree(tmp, ignore_errors=True)
        tmp.mkdir(parents=True, exist_ok=True)
        with tarfile.open(tar_path, "r:gz") as tf:
            tf.extractall(tmp)
        subs = [p for p in tmp.iterdir() if p.is_dir()]
        target = subs[0] if len(subs) == 1 else tmp
        if dst.exists():
            shutil.rmtree(dst, ignore_errors=True)
        target.rename(dst)
        if tmp.exists():
            shutil.rmtree(tmp, ignore_errors=True)
        return dst

    raise SystemExit(
        "LVGL 8.3.11 source tree not found.\n"
        "Run: python tools/setup_sdk.py"
    )


def resolve_liblvgl(explicit: Path | None) -> Path | None:
    if explicit:
        return explicit.resolve()
    local = BUILD_DIR / "liblvgl.a"
    if local.is_file():
        return local
    sibling = REPO_ROOT.parent / "idemu" / "tools" / "host_preview" / "liblvgl.a"
    if sibling.is_file():
        return sibling
    return None


def _win_env(gcc: Path) -> dict[str, str]:
    env = os.environ.copy()
    env["PATH"] = str(gcc.parent) + os.pathsep + env.get("PATH", "")
    return env


def build_lvgl(sdk_dir: Path, gcc: Path, ar: Path, out_lib: Path | None = None) -> Path:
    lvgl_src = resolve_lvgl_src(sdk_dir)
    lib_path = out_lib or (BUILD_DIR / "liblvgl.a")
    obj_dir = BUILD_DIR / "lvgl_obj"
    obj_dir.mkdir(parents=True, exist_ok=True)
    lib_path.parent.mkdir(parents=True, exist_ok=True)

    src_files = sorted((lvgl_src / "src").rglob("*.c"))
    print(f"Compiling {len(src_files)} LVGL 8.3.11 source files -> {lib_path} ...")

    env = _win_env(gcc)
    base_flags = [
        "-O2",
        "-w",
        "-DLV_CONF_INCLUDE_SIMPLE",
        f"-I{sdk_dir / 'include'}",
        f"-I{lvgl_src}",
    ]

    objs: list[Path] = []

    def compile_one(src: Path) -> Path:
        rel = src.relative_to(lvgl_src / "src").as_posix().replace("/", "_")
        obj = obj_dir / (rel[:-2] + ".o")
        objs.append(obj)
        if obj.is_file() and obj.stat().st_mtime >= src.stat().st_mtime:
            return obj
        r = subprocess.run([str(gcc), *base_flags, "-c", str(src), "-o", str(obj)], env=env, capture_output=True, text=True)
        if r.returncode != 0:
            raise RuntimeError(f"Failed {src}:\n{r.stderr}")
        return obj

    with ThreadPoolExecutor(max_workers=max(2, os.cpu_count() or 4)) as ex:
        list(ex.map(compile_one, src_files))

    if lib_path.exists():
        lib_path.unlink()
    objs_sorted = sorted(objs)
    batch_size = 80
    for i in range(0, len(objs_sorted), batch_size):
        batch = [str(o) for o in objs_sorted[i : i + batch_size]]
        r = subprocess.run([str(ar), "rcs", str(lib_path), *batch], env=env, capture_output=True, text=True)
        if r.returncode != 0:
            raise SystemExit(f"ar failed:\n{r.stderr}")
    print(f"Built {lib_path} ({lib_path.stat().st_size:,} bytes)")
    return lib_path


def bmp_to_png(bmp_path: Path, png_path: Path) -> None:
    """Zero-dependency 32-bit top-down BGRA BMP -> RGB PNG converter."""
    raw = bmp_path.read_bytes()
    off = struct.unpack_from("<I", raw, 10)[0]
    w, h_signed = struct.unpack_from("<ii", raw, 18)
    top_down = h_signed < 0
    h = abs(h_signed)
    bpp = struct.unpack_from("<H", raw, 28)[0]
    if bpp != 32:
        raise ValueError(f"Expected 32-bit BMP, got {bpp}")

    scanlines = bytearray()
    stride = w * 4
    for y in range(h):
        sy = y if top_down else (h - 1 - y)
        row_off = off + sy * stride
        scanlines.append(0)
        for x in range(w):
            p = row_off + x * 4
            b, g, r = raw[p], raw[p + 1], raw[p + 2]
            scanlines.append(r)
            scanlines.append(g)
            scanlines.append(b)

    def chunk(tag: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    idat = zlib.compress(bytes(scanlines), level=6)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")
    png_path.write_bytes(png)


def compile_app(app_name: str, sdk_dir: Path, gcc: Path, ar: Path, liblvgl: Path | None) -> Path:
    app_dir = APPS_DIR / app_name
    app_c = app_dir / "app.c"
    if not app_c.is_file():
        raise SystemExit(f"App source not found: {app_c}")

    lvgl_src = resolve_lvgl_src(sdk_dir)
    if liblvgl is None or not liblvgl.is_file():
        liblvgl = build_lvgl(sdk_dir, gcc, ar)

    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    exe = BUILD_DIR / f"preview_{app_name}.exe"
    env = _win_env(gcc)

    flags = [
        "-O2",
        "-Wall",
        "-Wextra",
        "-Wno-unused-parameter",
        "-DLV_CONF_INCLUDE_SIMPLE",
        f"-I{sdk_dir / 'include'}",
        f"-I{lvgl_src}",
        f"-I{COMMON_DIR}",
        f"-I{app_dir}",
        str(HERE / "host_sim.c"),
        str(app_c),
        str(liblvgl),
        "-o", str(exe),
        "-lgdi32",
        "-luser32",
        "-lm",
    ]
    r = subprocess.run([str(gcc), *flags], env=env, capture_output=True, text=True)
    if r.stdout:
        print(r.stdout, end="")
    if r.stderr:
        print(r.stderr, end="")
    if r.returncode != 0:
        raise SystemExit(f"Host build failed for {app_name} (rc={r.returncode})")
    return exe


def main() -> None:
    ap = argparse.ArgumentParser(description="Instant Windows LVGL previewer for BMW CIC CFW apps")
    ap.add_argument("--build-lvgl", action="store_true", help="Compile LVGL 8.3.11 into tools/host_preview/build/liblvgl.a")
    ap.add_argument("--sdk-dir", type=Path, help="Path to SDK folder (.sdk)")
    ap.add_argument("--liblvgl", type=Path, help="Path to a prebuilt liblvgl.a")
    ap.add_argument("--app", help="App directory name under apps/")
    ap.add_argument("--live", action="store_true", help="Launch interactive Win32 window")
    ap.add_argument("--dump", help="Output screenshot path (.png or .bmp)")
    ap.add_argument("--steps", default="tick:2000", help="Scripted input/tick sequence for --dump")
    ap.add_argument("--width", type=int, default=1280)
    ap.add_argument("--height", type=int, default=480)
    ap.add_argument("--no-ecu", action="store_true")
    ap.add_argument("--reset-data", action="store_true", help="Clear preview persistence folder before running")
    args = ap.parse_args()

    sdk_dir = resolve_sdk_dir(args.sdk_dir)
    gcc, ar = resolve_mingw()

    if args.build_lvgl:
        build_lvgl(sdk_dir, gcc, ar, args.liblvgl)
        if not args.app:
            return

    if not args.app:
        ap.error("--app is required")

    liblvgl = resolve_liblvgl(args.liblvgl)
    exe = compile_app(args.app, sdk_dir, gcc, ar, liblvgl)
    data_dir = DATA_ROOT / args.app
    usb_dir = USB_ROOT / args.app
    if args.reset_data and data_dir.exists():
        shutil.rmtree(data_dir, ignore_errors=True)
    data_dir.mkdir(parents=True, exist_ok=True)
    usb_dir.mkdir(parents=True, exist_ok=True)

    cmd = [
        str(exe),
        "--app-id", args.app,
        "--width", str(args.width),
        "--height", str(args.height),
        "--data-dir", str(data_dir),
        "--usb-dir", str(usb_dir),
    ]
    if args.no_ecu:
        cmd.append("--no-ecu")

    if args.dump:
        out_path = Path(args.dump).resolve()
        out_path.parent.mkdir(parents=True, exist_ok=True)
        bmp_path = out_path.with_suffix(".bmp") if out_path.suffix.lower() == ".png" else out_path
        cmd.extend(["--dump", str(bmp_path), "--steps", args.steps])
        r = subprocess.run(cmd, env=_win_env(gcc))
        if r.returncode != 0:
            raise SystemExit(r.returncode)
        if out_path.suffix.lower() == ".png":
            bmp_to_png(bmp_path, out_path)
            bmp_path.unlink(missing_ok=True)
            print(f"Saved PNG: {out_path} ({out_path.stat().st_size:,} bytes)")
    else:
        cmd.append("--live")
        subprocess.run(cmd, env=_win_env(gcc), check=False)


if __name__ == "__main__":
    main()
