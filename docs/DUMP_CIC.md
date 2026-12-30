# How to Dump a BMW CIC & Deploy CFW Apps

[English](DUMP_CIC.md) | [Français](DUMP_CIC.fr.md)

> [!CAUTION]
> **Safety & Legal Disclaimer**
> - **Never share or upload** your `fs0.img`, `flash.img`, `efs.ifs`, `ifs.bin`, FSC certificates, MFi keys, or VIN — they are copyrighted BMW firmware and vehicle-specific secrets.
> - **Do this strictly on a headunit you own**, with a **stable 13.5–14.2 V battery maintainer** connected (never rely solely on the car battery during flash/filesystem operations).
> - **Read-only backup first!** Always verify your backup size and checksum before modifying anything on the unit.

---

## 1. Two Ways to Get Files for IDEmu

| Method | Best For | What You Get |
| --- | --- | --- |
| **Method A — Raw NOR dump (`fs0.img`) from your CIC** | Exact match to your own unit's firmware & menus | 128 MB (`134,217,728 bytes`) full NOR flash (`IFS`, `IFS2`, `EFS_RO`) |
| **Method B — BMW PSdZData (`swfl_*`)** | Testing in IDEmu without touching your car | Official flash containers `swfl_000003a6.bin.008_090_002` + `swfl_00000417.bin.008_090_002` |

---

## 2. Required Hardware (Method A — Real CIC)

- **D-Link DUB-E100** (rev B1/C1/D1 — ASIX chipset) USB-to-Ethernet adapter plugged into the **glovebox USB port** (gives direct access to the CIC's QNX network at `169.254.199.99`).
  - *Alternative*: Bench harness with direct Ethernet / ICOM / ENET (where applicable).
- **Windows / Linux laptop** with Ethernet cable + static IP `169.254.199.100` (netmask `255.255.0.0`).
- **K+DCAN cable** *(optional)*: useful for reading coding (`REMOTE_HMI`), checking I-Level, or running ISTA/E-Sys/Tool32.
- **Stable 13.8 V power supply** (for bench or vehicle).

---

## 3. Method A — Backing Up Your Own CIC (Read-Only)

### Step 1: Connect Over USB-Ethernet
1. Plug the **D-Link DUB-E100** into the glovebox USB port and connect it to your laptop.
2. Set your laptop Ethernet interface to:
   - IP address: `169.254.199.100`
   - Subnet mask: `255.255.0.0`
3. Wait ~30 seconds after CIC boot and test connectivity:
   ```bash
   ping 169.254.199.99
   ```

### Step 2: Check Existing Firmware & Access Shell/FTP
Depending on your CIC firmware and whether SSH/FTP/Telnet is already enabled (via community patcher / Hutool / CIC shell unlock):
- Connect via **FTP** (`ftp://169.254.199.99`, user `root`, password usually `Hm83stN` on unpatched stock units — varies by firmware/region) to back up **persistent partitions & EFS configs** (`HBpersistence`, `mnt/efs`, FSCs if desired).
- Connect via **SSH / Telnet** to the QNX shell (`# ` prompt) to dump the raw NOR flash safely **read-only**.

> **Important**: Keep the exact command strictly read-only (`if=/dev/fs0` → output file on a USB drive or streamed over network). **Never** write to `/dev/fs0` directly!

### Step 3: Read-Only NOR Dump (`fs0.img`, 128 MB)
1. Identify the mounted flash device and verify free space on your glovebox/USB stick (`/fs/usb0`) or stream via `nc`:
   ```sh
   ls -l /dev/fs0*
   df -h
   ```
2. Dump `fs0` to a FAT32 USB stick (read-only on NOR):
   ```sh
   dd if=/dev/fs0 of=/fs/usb0/fs0.img bs=65536
   sync
   ```
   *(Or inspect your specific firmware layout carefully before running any `dd` command.)*
3. Verify on your PC that the dump is **exact**:
   - Expected raw NOR size: **`134,217,728` bytes** (exactly `128 MiB`).
   - Compute and store a SHA-256 checksum locally alongside a second offline backup copy.

---

## 4. Method B — Using PSdZData for IDEmu (No Car Required)

If you only want to run **IDEmu** on your PC to develop apps without dumping your physical unit:
1. Obtain a legal **PSdZData Full** package containing BMW CIC `swfl` files.
2. Locate the two packages requested by IDEmu:
   - **CIC system (applications & HMI)**: `swfl_000003a6.bin.008_090_002`
   - **CIC data (maps, voices & resources)**: `swfl_00000417.bin.008_090_002`
3. Point IDEmu directly to those files (or to the parent PSdZData folder) in the IDEmu setup wizard.

---

## 5. Deploying CFW & Apps to a Physical CIC *(Advanced — Untested with These Apps Yet!)*

> [!WARNING]
> **These 6 apps (`R01`–`R06`) have NOT been tested on a physical CIC headunit yet.**  
> Test them one at a time on a bench unit first if possible, and keep a full backup of your original files so you can revert instantly.

1. Follow the official **CFW (`josemalm32/cic-plugin-framework`)** installation guide to install CFW `v0.12.4`+ on your CIC (requires `REMOTE_HMI` coding enabled).
2. Compile the apps you want to test:
   ```bash
   python tools/build_app_sh4.py --all
   ```
3. Copy **one app folder at a time** into the CIC CFW apps directory (for example, `cic-sport-gauges/app.so` + `cic-sport-gauges/plugin.ini`).
4. Reboot the CIC cleanly, navigate to `CD/Multimedia`, and open the app.
5. Inspect logs over SSH/FTP if anything looks wrong:
   - `/mnt/HBpersistence/hbdebug/cicfw/logs/framework.log`
   - `/mnt/HBpersistence/hbdebug/cicfw/logs/<app-id>/plugin.log`
6. **Please share your findings!** Open a [Real-Vehicle Test Report](../.github/ISSUE_TEMPLATE/real-vehicle-test.md) — every report helps stabilize compatibility for the whole community.
