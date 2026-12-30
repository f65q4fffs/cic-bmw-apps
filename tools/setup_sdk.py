#!/usr/bin/env python3
"""
Fetch or import upstream SDK dependencies into the gitignored .sdk/ folder.

Why a setup script?
- Keeps this repository 100% MIT-licensed original code (no redistributed
  CFW PolyForm Noncommercial headers or 25 MB LVGL source archive).
- Upstream licenses:
  * CFW (josemalm32/cic-plugin-framework): PolyForm Noncommercial 1.0.0
  * LVGL 8.3.11 (lvgl/lvgl @ 74d0a81):    MIT License

Usage:
  python tools/setup_sdk.py
  python tools/setup_sdk.py --cfw-dir /path/to/cfw-sdk --lvgl-tar /path/to/lvgl-74d0a81.tar.gz
  python tools/setup_sdk.py --cfw-dir /path/to/idemu/sdk-build
"""
import argparse
import io
import json
import shutil
import tarfile
import urllib.request
import zipfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
SDK_OUT = REPO_ROOT / ".sdk"

CFW_REPO_TAR = "https://github.com/josemalm32/cic-plugin-framework/archive/refs/heads/main.tar.gz"
CFW_RELEASES_API = "https://api.github.com/repos/josemalm32/cic-plugin-framework/releases/latest"
LVGL_TAR_URL = "https://github.com/lvgl/lvgl/archive/74d0a81.tar.gz"


def _download(url: str, label: str) -> bytes:
    print(f"Downloading {label}: {url}")
    req = urllib.request.Request(url, headers={"User-Agent": "cic-bmw-apps-setup/1.0"})
    with urllib.request.urlopen(req, timeout=60) as resp:
        data = resp.read()
    print(f"  -> {len(data):,} bytes")
    return data


def _extract_strip(raw: bytes, dest: Path, is_zip: bool = False) -> None:
    if dest.exists():
        shutil.rmtree(dest)
    dest.mkdir(parents=True, exist_ok=True)
    if is_zip:
        with zipfile.ZipFile(io.BytesIO(raw)) as zf:
            zf.extractall(dest)
    else:
        with tarfile.open(fileobj=io.BytesIO(raw), mode="r:gz") as tf:
            tf.extractall(dest)
    subs = [p for p in dest.iterdir() if p.is_dir()]
    if len(subs) == 1 and not any(p.is_file() for p in dest.iterdir()):
        single = subs[0]
        for child in list(single.iterdir()):
            shutil.move(str(child), str(dest / child.name))
        single.rmdir()


def _copy_tree(src: Path, dst: Path) -> None:
    if dst.exists():
        shutil.rmtree(dst)
    shutil.copytree(src, dst)


def _import_cfw_dir(src: Path, out: Path) -> bool:
    """Import CFW headers, libc shims, lv_conf.h, and symbols.txt from a local folder.

    Accepts:
      1) Pre-staged SDK folder (include/cicfw, include-app/libc, include/lv_conf.h, symbols.txt)
      2) Unpacked CFW SDK release archive (include/cicfw, include-app/libc, lib/app/symbols.txt)
      3) Git checkout of josemalm32/cic-plugin-framework (include/cicfw, sdk/include-app/libc, src/lvgl/lv_conf.h)
    """
    inc_cicfw = src / "include" / "cicfw"
    if not inc_cicfw.is_dir():
        return False

    (out / "include").mkdir(parents=True, exist_ok=True)
    _copy_tree(inc_cicfw, out / "include" / "cicfw")

    for cand in (src / "include" / "lv_conf.h", src / "src" / "lvgl" / "lv_conf.h", src / "src" / "gfx" / "lv_conf.h"):
        if cand.is_file():
            shutil.copy2(cand, out / "include" / "lv_conf.h")
            break

    for cand in (src / "include-app" / "libc", src / "sdk" / "include-app" / "libc"):
        if cand.is_dir():
            (out / "include-app").mkdir(parents=True, exist_ok=True)
            _copy_tree(cand, out / "include-app" / "libc")
            break

    got_symbols = False
    for cand in (src / "symbols.txt", src / "lib" / "app" / "symbols.txt"):
        if cand.is_file():
            shutil.copy2(cand, out / "symbols.txt")
            got_symbols = True
            break

    return got_symbols


def setup_cfw(out: Path, cfw_dir: Path | None) -> None:
    if cfw_dir:
        print(f"Importing CFW SDK from local directory: {cfw_dir}")
        has_sym = _import_cfw_dir(cfw_dir, out)
        if not (out / "include" / "cicfw" / "app.h").is_file():
            raise SystemExit(f"Could not find include/cicfw/app.h in {cfw_dir}")
        if not has_sym:
            print("WARNING: symbols.txt not found in --cfw-dir. Provide a CFW SDK release archive to enable strict SH-4 ABI auditing.")
        return

    # 1. Try latest GitHub release SDK archive (contains lib/app/symbols.txt)
    tmp = out / "_tmp_cfw"
    try:
        req = urllib.request.Request(CFW_RELEASES_API, headers={"User-Agent": "cic-bmw-apps-setup/1.0"})
        with urllib.request.urlopen(req, timeout=30) as resp:
            rel = json.loads(resp.read().decode("utf-8"))
        assets = rel.get("assets") or []
        sdk_asset = next((a for a in assets if "sdk" in a.get("name", "").lower() and a.get("name", "").endswith((".zip", ".tar.gz", ".tgz"))), None)
        if sdk_asset:
            raw = _download(sdk_asset["browser_download_url"], sdk_asset["name"])
            _extract_strip(raw, tmp, is_zip=sdk_asset["name"].endswith(".zip"))
            if _import_cfw_dir(tmp, out):
                print("Imported CFW SDK from latest official release.")
                return
    except Exception as exc:
        print(f"Note: could not fetch CFW release asset ({exc}); falling back to repository archive.")
    finally:
        if tmp.exists():
            shutil.rmtree(tmp, ignore_errors=True)

    # 2. Fallback: clone main branch tarball (headers + libc shims + lv_conf.h)
    try:
        raw = _download(CFW_REPO_TAR, "josemalm32/cic-plugin-framework (main)")
        _extract_strip(raw, tmp, is_zip=False)
        has_sym = _import_cfw_dir(tmp, out)
        if not has_sym:
            print("NOTE: Upstream git tarball does not include symbols.txt.")
            print("      Download the CFW SDK release zip from https://github.com/josemalm32/cic-plugin-framework/releases")
            print("      and re-run: python tools/setup_sdk.py --cfw-dir <unpacked-sdk>")
    finally:
        if tmp.exists():
            shutil.rmtree(tmp, ignore_errors=True)


def setup_lvgl(out: Path, lvgl_dir: Path | None, lvgl_tar: Path | None) -> None:
    lvgl_out = out / "lvgl"
    if lvgl_dir:
        print(f"Importing LVGL source from local directory: {lvgl_dir}")
        _copy_tree(lvgl_dir, lvgl_out)
    elif lvgl_tar:
        print(f"Extracting LVGL archive: {lvgl_tar}")
        _extract_strip(lvgl_tar.read_bytes(), lvgl_out, is_zip=lvgl_tar.suffix.lower() == ".zip")
    else:
        raw = _download(LVGL_TAR_URL, "LVGL 8.3.11 (commit 74d0a81)")
        _extract_strip(raw, lvgl_out, is_zip=False)

    # Also expose <sdk>/include/lvgl symlink/copy so `#include <lvgl/lvgl.h>` works out of the box
    inc_lvgl = out / "include" / "lvgl"
    inc_lvgl.parent.mkdir(parents=True, exist_ok=True)
    if inc_lvgl.exists():
        shutil.rmtree(inc_lvgl)
    (inc_lvgl / "src").parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(lvgl_out / "src", inc_lvgl / "src")
    shutil.copy2(lvgl_out / "lvgl.h", inc_lvgl / "lvgl.h")


def main() -> None:
    ap = argparse.ArgumentParser(description="Setup gitignored .sdk/ (CFW headers + LVGL 8.3.11)")
    ap.add_argument("--out", type=Path, default=SDK_OUT, help="Destination SDK folder (default: .sdk)")
    ap.add_argument("--cfw-dir", type=Path, help="Local CFW SDK or cic-plugin-framework checkout")
    ap.add_argument("--lvgl-dir", type=Path, help="Local LVGL 8.3.11 source tree")
    ap.add_argument("--lvgl-tar", type=Path, help="Local LVGL 8.3.11 .tar.gz archive")
    ap.add_argument("--skip-lvgl", action="store_true", help="Only setup CFW headers")
    ap.add_argument("--skip-cfw", action="store_true", help="Only setup LVGL sources")
    args = ap.parse_args()

    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)

    if not args.skip_cfw:
        setup_cfw(out, args.cfw_dir.resolve() if args.cfw_dir else None)
    if not args.skip_lvgl:
        setup_lvgl(
            out,
            args.lvgl_dir.resolve() if args.lvgl_dir else None,
            args.lvgl_tar.resolve() if args.lvgl_tar else None,
        )

    print("\nSDK ready at:", out)
    print("Upstream license notice:")
    print("  - CFW headers/symbols: Copyright (c) 2026 josemalm32 (PolyForm Noncommercial 1.0.0)")
    print("  - LVGL 8.3.11:         MIT License (https://github.com/lvgl/lvgl)")


if __name__ == "__main__":
    main()
