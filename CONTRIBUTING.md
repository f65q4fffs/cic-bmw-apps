# Contributing to `cic-bmw-apps`

Thank you for helping grow this community project!  
**`cic-bmw-apps` is built to evolve with BMW CIC owners, tinkerers, and developers.** Whether you have a real car/bench CIC to test on, spotted a UI quirk, decoded a new ECU/CAN signal, or built a brand-new app, your contribution is genuinely appreciated.

## Ways to Contribute

1. **Test on a physical BMW CIC headunit (highest impact!)**
   - Deploy one or more apps via CFW on a real E-series or F-series CIC.
   - Open a **Real-Vehicle Test Report** issue with your chassis, CIC firmware version (`C1A`/`C16`/`C13`), screen size (`8.8"` or `10.25"`), photos/videos, and `framework.log` / `plugin.log`.
2. **Propose new apps or features**
   - Check `apps/common/cic_oem_ui.h` first — reusing the shared shell guarantees consistent OEM looks, themes, and iDrive navigation.
3. **Improve ECU / vehicle data integration**
   - Verify real PID/KWP/UDS addresses, scaling formulas, and error handling across engine families (N47, N52, N54, N55, N57, S65, M57, etc.).
4. **Fix bugs & SH-4 portability issues**
   - Small, focused pull requests are easiest to review and merge.
5. **Add translations or polish documentation**
   - English & French are maintained in parallel (`README.md` / `README.fr.md`, `docs/*.md` / `docs/*.fr.md`).

## Development Guidelines

### 1. Keep the OEM Visual Language Consistent
- Use `apps/common/cic_oem_ui.h` (`CicOemShell`, `cic_oem_style_row()`, `cic_shell_point_connector()`).
- Match the parent menu default theme (`CIC_DEFAULT_THEME = 1`, `Multimedia` Champagne for apps under `CD/Multimedia`).
- Avoid neon colors; keep alerts restrained (BMW `#E84210` orange-red / `#E29434` amber / `#D6E4D8` sage-white).

### 2. Mandatory QNX SH-4 ABI Rules
Because CFW isolated `type=app` plugins link **without `libgcc.a`**:
- **Never** perform runtime variable integer division `/` or modulo `%` (causes unresolved `__sdivsi3_i4i`). Use `double` division helper functions for division and `if` wrap checks for modulo.
- Export **only** `cfw_app_query` and have **zero** `DT_NEEDED` libraries.
- Always include `[plugin]` on line 1 of `plugin.ini`.
- Avoid `&` in menu titles (BMW HMI XML strips `&`).
- Use ASCII `-` instead of em-dash `U+2014` (missing in Montserrat LVGL font).

### 3. Verify Before Opening a Pull Request
1. Preview visually and inspect the output screenshot:
   ```bash
   python tools/host_preview/preview.py --app <your-app> --dump check.png --steps "tick:2000"
   ```
2. Compile and ELF-audit for SH-4 with zero warnings:
   ```bash
   python tools/build_app_sh4.py --all
   ```
3. Never commit:
   - BMW firmware dumps (`fs0.img`, `flash.img`, `efs.ifs`, `ifs.bin`)
   - Personal VINs, FSC certificates, MFi keys, or `.sdk/`
   - Compiled binaries (`*.so`, `*.exe`, `*.o`, `*.a`)

## Pull Request Checklist
- [ ] Code compiles cleanly with `tools/build_app_sh4.py` (0 warnings, ELF audit passed)
- [ ] Tested in `tools/host_preview/preview.py` (screenshot attached in PR description)
- [ ] Mention whether tested on IDEmu and/or physical CIC hardware
- [ ] No proprietary dumps, VINs, keys, or binaries committed
