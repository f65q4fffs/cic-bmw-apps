# BMW CIC OEM Apps (`cic-bmw-apps`)

[English](README.md) | [Français](README.fr.md)

**A collection of 6 authentic BMW CIC OEM-style apps** built on **CFW (`cic-plugin-framework` API V1 / LVGL 8.3.11)**, complete with a **shared multi-theme UI shell (`cic_oem_ui.h`)**, an **instant `< 1 s` desktop previewer**, and a **standalone QNX SH-4 cross-builder + ELF ABI auditor**.

> [!WARNING]
> **Not yet tested on a physical BMW CIC headunit.**  
> All 6 apps have been visually verified in the **desktop LVGL 8.3.11 simulator** (`tools/host_preview/preview.py`), compiled and ELF-audited for **QNX SH-4**, and tested in **QNX SH-4 emulation via IDEmu** (`Sport Gauges` & `Fault Memory` live with zero errors in `framework.log` / `plugin.log`). **Real-vehicle testing has NOT been done yet** — if you test on a bench unit or real car, please share your feedback!

> [!TIP]
> **Community-driven project — contributions are warmly welcomed!**  
> The main goal of `cic-bmw-apps` is to **grow together with the BMW CIC community**. Whether you are a developer or an enthusiast, **your help is genuinely appreciated**:
> - Test the apps on a **physical BMW CIC** (E-series / F-series) and open a [Real-Vehicle Test Report](.github/ISSUE_TEMPLATE/real-vehicle-test.md)
> - Improve real **ECU / CAN / KWP / UDS** data mapping across engine families
> - Suggest or submit **bug fixes, UI polish, new themes, translations, or brand-new apps**
>
> Read [CONTRIBUTING.md](CONTRIBUTING.md) to get started.

---

## How It Works

Each app compiles to a single **isolated QNX SH-4 shared library (`app.so`)** loaded by **CFW (`cicfw-app`)** in its own process — `HmiMain` never executes app code directly and never crashes if a plugin misbehaves.

```text
  apps/common/cic_oem_ui.h          (Shared OEM shell: 8 themes, Day/Night Amber,
           │                         metallic arcs, concentric rings, 88px medallion,
           │                         curved scrollbar, #E84210 connector)
           ▼
  apps/cic-<name>/app.c + plugin.ini
     ├──► tools/host_preview/preview.py  ──► Instant Win32 LVGL 8.3.11 preview (< 1 s)
     └──► tools/build_app_sh4.py         ──► QNX SH-4 app.so + strict ELF ABI audit
                                                └──► IDEmu / Physical BMW CIC (CFW v0.12.4+)
```

- **Default theme matches the parent menu**: because all 6 apps mount under **`CD/Multimedia`**, their default theme is **`Multimedia` (Champagne / Bronze `#CEBA8F`)** — and all **8 OEM themes + Night Amber** remain switchable live inside the slide-over `Options` drawer.
- **No proprietary files or CFW headers bundled**: run `python tools/setup_sdk.py` once to fetch upstream CFW headers and LVGL 8.3.11 into `.sdk/` (gitignored).

---

## Applications Gallery (`R01`–`R06`)

### `R01` — Sport Gauges (`cic-sport-gauges`)
Dual analog Power (`ch`/`kW`) & Torque (`Nm`) dials, Turbo Boost & Oil Temp view, dynamic peak tracking, live Split-Screen engine bars (`Coolant`, `Oil`, `Boost`, `RPM`, `Battery`), and `Simulation / Live ECU` toggle.

| Power & Torque (View 0) | Turbo Boost & Oil Temp (View 1) |
| :---: | :---: |
| ![Sport Gauges View 0](docs/screenshots/apps/r01_sport_gauges_v0.png) | ![Sport Gauges View 1](docs/screenshots/apps/r01_sport_gauges_v1.png) |

### `R02` — System Info (`cic-sysinfo`)
Borderless OEM overview of headunit model, CFW version, active screen resolution, `REMOTE_HMI` coding status, HMI capabilities, bus health, and storage readiness.

![System Info](docs/screenshots/apps/r02_sysinfo.png)

### `R03` — Fault Memory (`cic-fault-memory`)
Multi-ECU diagnostic overview (`0x12`, `0x18`, `0x29`, `0x60`, `0x63`, `0x00`) with drill-down DTC fault code listing (`ACTIF` / `MEM.`) and restrained BMW severity indicators.

| ECU Summary (View 0) | Engine `0x12` DTC List (View 1) |
| :---: | :---: |
| ![Fault Memory View 0](docs/screenshots/apps/r03_fault_memory_v0.png) | ![Fault Memory View 1](docs/screenshots/apps/r03_fault_memory_v1.png) |

### `R04` — Perf Timer (`cic-perf-timer`)
Open BMW M-style telemetry grid (`0–50`, `0–100`, `0–150`, `80–120`, `1/4 mile`, `100–0 braking`), live speed bar, best-record Split-Screen pane, and speed curve / run history.

| Live Telemetry Grid (View 0) | Speed Curve & Run History (View 1) |
| :---: | :---: |
| ![Perf Timer View 0](docs/screenshots/apps/r04_perf_timer_v0.png) | ![Perf Timer View 1](docs/screenshots/apps/r04_perf_timer_v1.png) |

### `R05` — Fuel - Trips (`cic-logs`)
Fill-up logbook & trip journal with average consumption (`L/100 km`), cost tracking, modal add-fuel dialog, and CSV export to USB.

| Fill-Ups Logbook (View 0) | Trip Journal (View 1) |
| :---: | :---: |
| ![Fuel Trips View 0](docs/screenshots/apps/r05_fuel_trips_v0.png) | ![Fuel Trips View 1](docs/screenshots/apps/r05_fuel_trips_v1.png) |

### `R06` — Mini View (`cic-mini-view`)
Persistent compact telemetry banner (`CICFW_NOTICE_FIXED` Check Control style) visible across native CIC menus, configurable dual slots, and open 2×2 crosshair live grid.

| Banner Configuration (View 0) | Open 2×2 Live Grid (View 1) |
| :---: | :---: |
| ![Mini View View 0](docs/screenshots/apps/r06_mini_view_v0.png) | ![Mini View View 1](docs/screenshots/apps/r06_mini_view_v1.png) |

---

## Live QNX SH-4 Verification (IDEmu Emulation)

Real screenshots captured directly from **QNX SH-4 inside IDEmu** running the compiled `app.so` binaries inside native `CD/Multimedia`:

| Native `CD/Multimedia` Menu | `Sport Gauges` Live SH-4 | `Fault Memory` Live SH-4 |
| :---: | :---: | :---: |
| ![IDEmu CD Menu](docs/screenshots/idemu/idemu_cd_menu.png) | ![IDEmu Sport Gauges](docs/screenshots/idemu/idemu_sport_gauges_live.png) | ![IDEmu Fault Memory](docs/screenshots/idemu/idemu_fault_memory_live.png) |

- `cic-sport-gauges` (`28,364 B`): `overlay path: direct (cpu=2 ms gf=8 ms readback=ok)`, RAM `12,876 KB` (`128 MB free`), CPU `21.4%–29.2%`.
- `cic-fault-memory` (`23,244 B`): `overlay path: direct (cpu=5 ms gf=6 ms readback=ok)`, RAM `12,872 KB` (`116 MB free`), idle CPU `0.2%–0.4%`.
- **Zero errors, zero crashes, zero watchdog timeouts** in `framework.log`.

---

## OEM Themes Gallery (8 Themes + Night Amber + Options)

Every app built on `apps/common/cic_oem_ui.h` supports **8 authentic BMW CIC themes** plus **Night Amber** mode from the slide-over `Options` drawer (tilt iDrive **Right**):

| `01` Multimedia — Champagne *(Default)* | `00` Vehicle Info — Titanium Blue-Grey |
| :---: | :---: |
| ![Theme Multimedia Champagne](docs/screenshots/themes/theme_01_multimedia_champagne.png) | ![Theme Vehicle Info Titanium](docs/screenshots/themes/theme_00_vehicle_info_titanium.png) |
| `02` Settings — Brushed Silver | `03` Radio — Warm Copper |
| ![Theme Reglages Silver](docs/screenshots/themes/theme_02_reglages_silver.png) | ![Theme Radio Copper](docs/screenshots/themes/theme_03_radio_copper.png) |
| `04` Navigation — Emerald Sage | `05` Telephone — Sapphire Blue |
| ![Theme Navigation Emerald](docs/screenshots/themes/theme_04_navigation_emerald.png) | ![Theme Telephone Sapphire](docs/screenshots/themes/theme_05_telephone_sapphire.png) |
| `06` Sport Red — Crimson Carbon | `07` Sport Blue — BMW M Estoril |
| ![Theme Sport Red](docs/screenshots/themes/theme_06_sport_red.png) | ![Theme Sport Blue M](docs/screenshots/themes/theme_07_sport_blue_m.png) |
| `08` Night Amber Mode | Slide-Over `Options` Drawer |
| ![Theme Night Amber](docs/screenshots/themes/theme_08_night_amber.png) | ![Options Drawer](docs/screenshots/themes/options_drawer.png) |

---

## Quick Start

```bash
# 1. Clone the repository
git clone https://github.com/f65q4fffs/cic-bmw-apps.git
cd cic-bmw-apps

# 2. Fetch upstream CFW headers + LVGL 8.3.11 into .sdk/ (gitignored)
python tools/setup_sdk.py

# 3. Compile LVGL once for instant desktop preview (requires w64devkit / MinGW gcc)
python tools/host_preview/preview.py --build-lvgl

# 4. Launch any app live in < 1 second (no QEMU / IDEmu needed!)
python tools/host_preview/preview.py --app cic-sport-gauges --live

# 5. Cross-compile & ELF-audit all 6 apps for QNX SH-4
python tools/build_app_sh4.py --all
```

### Detailed Guides
- **[Development Setup Guide (`docs/SETUP.md`)](docs/SETUP.md)** — prerequisites, SDK setup, live preview controls, SH-4 rules, and how to create new apps
- **[Dump a BMW CIC & Deploy Guide (`docs/DUMP_CIC.md`)](docs/DUMP_CIC.md)** — safe read-only `fs0.img` dump over D-Link DUB-E100, PSdZData option for IDEmu, and CFW deployment
- **[Contributing (`CONTRIBUTING.md`)](CONTRIBUTING.md)** — how to help, PR checklist, and SH-4 ABI rules

---

## Repository Structure

```text
cic-bmw-apps/
├── apps/
│   ├── common/cic_oem_ui.h         # Shared BMW CIC OEM multi-theme UI shell
│   ├── cic-sport-gauges/           # R01 — Sport Displays & Turbo/Thermal
│   ├── cic-sysinfo/                # R02 — CIC System Info
│   ├── cic-fault-memory/           # R03 — Multi-ECU Fault Memory (DTC)
│   ├── cic-perf-timer/             # R04 — Performance Timer & Speed Curve
│   ├── cic-logs/                   # R05 — Fuel Logbook & Trip Journal
│   └── cic-mini-view/              # R06 — Persistent Telemetry Banner & Mini Grid
├── tools/
│   ├── setup_sdk.py                # Fetches official CFW headers & LVGL 8.3.11 -> .sdk/
│   ├── build_app_sh4.py            # Standalone SH-4 cross-builder & ELF ABI auditor
│   └── host_preview/               # Instant native Win32 LVGL 8.3.11 preview simulator
│       ├── preview.py
│       └── host_sim.c
├── docs/
│   ├── SETUP.md / SETUP.fr.md
│   ├── DUMP_CIC.md / DUMP_CIC.fr.md
│   └── screenshots/                # App, theme & live IDEmu SH-4 screenshots
├── CONTRIBUTING.md
└── LICENSE                         # MIT License (code in this repository)
```

---

## Credits & License

- **Code in this repository** (`apps/`, `tools/`, `docs/`): licensed under the **[MIT License](LICENSE)**.
- **Upstream runtime & headers (NOT bundled in this repo)**:
  - **[CFW (`josemalm32/cic-plugin-framework`)](https://github.com/josemalm32/cic-plugin-framework)**: **PolyForm Noncommercial 1.0.0** — required by `setup_sdk.py` and at runtime on the CIC headunit.
  - **[LVGL 8.3.11](https://github.com/lvgl/lvgl)**: **MIT License**.
- **Inspired by** the BMW CIC community (including [CIC-Hub-Ultimate](https://tbogdane.github.io/CIC-Hub-Ultimate/#apps) and IDEmu).
- *Disclaimer*: This project is not affiliated with BMW AG. All trademarks belong to their respective owners.
