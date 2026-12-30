# Development Environment Setup

[English](SETUP.md) | [Français](SETUP.fr.md)

This guide explains how to install everything needed to **preview, develop, and cross-compile** BMW CIC CFW apps on your machine.

---

## 1. Prerequisites

| Tool | Purpose | Where to get it |
| --- | --- | --- |
| **Python 3.10+** | Runs `setup_sdk.py`, `preview.py`, and `build_app_sh4.py` | [python.org](https://www.python.org/downloads/) |
| **w64devkit** (Windows) or `gcc` (MinGW) | Instant `< 1 s` native desktop LVGL 8.3.11 preview | [skeeto/w64devkit](https://github.com/skeeto/w64devkit/releases) |
| **SH-4 cross-compiler** (`sh4-elf-gcc` or `sh4-linux-gnu-gcc`) | Builds real `app.so` binaries for QNX SH-4 | `apt install gcc-sh4-linux-gnu` (Linux/WSL) or Docker or MinGW SH-4 build |
| **IDEmu** *(optional)* | Full QNX SH-4 BMW CIC emulator for pre-vehicle testing | Upstream IDEmu release (requires your own CIC dump or PSdZData) |

---

## 2. Clone the Repository & Fetch Upstream SDK

This repository does **not** redistribute CFW headers (PolyForm Noncommercial 1.0.0) or LVGL sources. Run `setup_sdk.py` once to populate the gitignored `.sdk/` directory:

```bash
git clone https://github.com/f65q4fffs/cic-bmw-apps.git
cd cic-bmw-apps

# Automatic download from official GitHub repositories
python tools/setup_sdk.py
```

### Offline / Local SDK Import
If you already downloaded the official **CFW SDK release zip** and/or **LVGL 8.3.11 (`74d0a81`)**:

```bash
python tools/setup_sdk.py \
  --cfw-dir /path/to/unpacked-cfw-sdk \
  --lvgl-tar /path/to/lvgl-74d0a81.tar.gz
```

> **Note about `symbols.txt`**: Strict SH-4 ABI auditing requires `symbols.txt` from the official **CFW SDK release archive** (`lib/app/symbols.txt`). If you used the git tarball fallback, download the SDK zip from the [CFW Releases](https://github.com/josemalm32/cic-plugin-framework/releases) page and re-run with `--cfw-dir`.

---

## 3. Instant Desktop Preview (No Emulator Needed!)

On Windows, add `w64devkit\bin` to `PATH` (or set `W64DEVKIT_DIR`):

```powershell
$env:W64DEVKIT_DIR = "C:\tools\w64devkit"

# One-time step: compile LVGL 8.3.11 into tools/host_preview/build/liblvgl.a (~10 s)
python tools/host_preview/preview.py --build-lvgl

# Launch an interactive live window (< 1 s recompile on edit!)
python tools/host_preview/preview.py --app cic-sport-gauges --live
```

### Headless Screenshot Capture
```bash
python tools/host_preview/preview.py \
  --app cic-fault-memory \
  --dump check.png \
  --steps "tick:1800,key:push,tick:400"
```

### Desktop Controls (iDrive Emulation)
| Keyboard | iDrive Controller Action |
| --- | --- |
| `Up` / `Down` or Mouse Wheel | Rotate ZBE knob (`CCW` / `CW`) |
| `Enter` / `Space` | Push ZBE knob (`PUSH`) |
| `Left` / `Right` | Tilt left / right (Right opens `Options`) |
| `Esc` / `Backspace` | `BACK` button |

---

## 4. Cross-Compile for QNX SH-4 (`app.so`)

With `sh4-elf-gcc` or `sh4-linux-gnu-gcc` in `PATH` (or `SH4_TOOLCHAIN_DIR` / `--toolchain-dir`):

```bash
# Build & ELF-audit all 6 apps
python tools/build_app_sh4.py --all

# Build a single app
python tools/build_app_sh4.py cic-sport-gauges
```

Expected output:
```text
[OK] cic-fault-memory     ->  23244 B | undef=51 | exp=['cfw_app_query'] | sysv=True
[OK] cic-logs             ->  22516 B | undef=50 | exp=['cfw_app_query'] | sysv=True
[OK] cic-mini-view        ->  22244 B | undef=52 | exp=['cfw_app_query'] | sysv=True
[OK] cic-perf-timer       ->  23932 B | undef=66 | exp=['cfw_app_query'] | sysv=True
[OK] cic-sport-gauges     ->  28364 B | undef=68 | exp=['cfw_app_query'] | sysv=True
[OK] cic-sysinfo          ->  21476 B | undef=60 | exp=['cfw_app_query'] | sysv=True
ALL 6 APPS BUILT & ELF-AUDITED OK.
```

Compiled libraries are placed under `apps/<app>/build/sh4/app.so` (gitignored).

---

## 5. Testing in IDEmu (QNX SH-4 Emulation)

Before flashing anything to a real car, test your compiled `app.so` inside **IDEmu**:
1. Obtain a legal backup of your own CIC (`fs0.img`, see [DUMP_CIC.md](DUMP_CIC.md)) or official PSdZData (`swfl_000003a6` + `swfl_00000417`).
2. Inject CFW (`v0.12.4`+) and copy each app folder (`app.so` + `plugin.ini`) into the CFW plugins folder of `efs.ifs`.
3. Cold-boot IDEmu (`~100 s` on CPU SH-4 emulation), open `CD/Multimedia`, and check `/mnt/HBpersistence/hbdebug/cicfw/logs/framework.log` and `plugin.log` for zero errors.

---

## 6. Critical SH-4 & CFW Rules (Read Before Coding!)

1. **No runtime variable integer `/` or `%`** — SH-4 freestanding `app.so` links without `libgcc.a`. Variable integer division/modulo emits `__sdivsi3_i4i` and fails the build. Use `double` division helpers and `if` wrap checks.
2. **Only `cfw_app_query` exported** — keep helpers `static`; zero `DT_NEEDED` libraries.
3. **`[plugin]` header on line 1 of `plugin.ini`** — missing it causes `"Not installed. See Settings > CFW"`.
4. **No `&` in menu titles** — BMW HMI XML silently strips `&` (use `Fuel - Trips`, not `Fuel & Trips`).
5. **No `U+2014` em-dash (`—`)** — not present in LVGL Montserrat font; use ASCII `-`.
6. **Creation order = Z-order** — `lv_obj_move_foreground` is not exported in `symbols.txt`; call `cic_shell_finalize_zorder(&g_sh, ...)` after creating your view widgets.
7. **Default theme** — match the parent menu (`CIC_DEFAULT_THEME = 1` for `CD/Multimedia`).

---

## 7. Creating a New App

1. Copy `apps/cic-sysinfo/` to `apps/cic-my-app/`.
2. Update `plugin.ini` (`id`, `name`, `version`, `section`).
3. Reuse `#include "cic_oem_ui.h"` for instant BMW CIC OEM visuals, 8 themes, Day/Night Amber mode, curved scrollbar, medallion, and `#E84210` connector.
4. Preview with `preview.py --app cic-my-app --live`, build with `build_app_sh4.py cic-my-app`, and share a PR with the community!
