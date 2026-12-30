# Phase 2 & 3 Guide — Safe `upgrade.lgu` / `downgrade.lgu` for Kwid MediaNav (`LAN5200WR2`, `9.1.3`)

> **Design chosen (safest for your only car):** **Option A-Overlay via Safe `NNGNAVI.EXE` Rename-Wrapper in `\Storage Card4\NNG\`**
> - **ZERO** edits to `\Storage Card\`, `NK.BIN`, `NB.BIN`, `NA.BIN`, `AppMain.exe`, `MicomManager.exe`, `UpgradeManager.exe`, `Blue.exe`, `Version_Info.txt`, or `\Storage Card2\` (BT pairings / radio presets).
> - Stock `NNGNAVI.EXE` is preserved **byte-identical** as `\Storage Card4\NNG\NNGNAVI_stock.exe`.
> - **Why not `HKLM\Init\Launch90`?** Your real `BOOT_LOG.TXT` proved `RegistryType = DWORD:0` (RAM-based registry wiped on every cold boot) and `\Windows\StartUp\` does not run without `explorer.exe`.
> - **Why not wrap `AppMain.exe`?** If anything went wrong before spawning `AppMain_stock.exe`, stock UI and reverse camera would not start. Wrapping `NNGNAVI.EXE` inside `\Storage Card4\` keeps boot, camera, radio, BT, and steering **100% factory stock always**.

---

## Part 1 — Build Both Verified LGUs on Your PC (5 Minutes)

Because your official `9.1.3` `upgrade.lgu` is ~200–300 MB (over the upload limit), build both packages locally on your PC so they inherit the **exact** official `9.1.3` structure and `NNGNAVI.EXE` binary:

1. Put these **4 files** in one empty folder on your PC:
   - `upgrade.lgu` — your **official Renault `9.1.3`** firmware file
   - [`kwid-usb-pack.zip`](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/kwid-usb-pack.zip) (`v11.3+`, includes `KWIDBOOT.EXE` v2.0 & `STOCK.EXE` v1.1)
   - `lgu2dir.exe` and `dir2lgu.exe` from [`LGU-file-tools`](https://github.com/m-a-x-s-e-e-l-i-g/LGU-file-tools)
   - [`tools/build_kwid_lgu.py`](../tools/build_kwid_lgu.py) and [`tools/BUILD_LGU_WINDOWS.bat`](../tools/BUILD_LGU_WINDOWS.bat)
2. Double-click **`BUILD_LGU_WINDOWS.bat`** (requires Python 3).
   - Verifies `Version_Info.txt` == `9.1.3` (aborts on anything else).
   - Auto-detects the exact `Storage Card4` folder name inside your official `9.1.3` LGU.
   - Hard-blocks all forbidden system/boot/Micom/`AppMain.exe` files.
   - Creates two separate folders:
     - `lgu_out\INSTALL\upgrade.lgu` (`KWID_INSTALL_913`)
     - `lgu_out\UNINSTALL\downgrade.lgu` (`KWID_RESTORE_913`)
   - Re-extracts **both** LGUs and verifies **every file size and SHA-256 hash** round-trip.
3. **STOP before flashing:** Upload **`lgu_out\DIFF_REPORT.txt`** in chat so we double-check the exact detected folder layout, content header, and hashes first!

---

## Part 2 — Before Flashing in Your Car (Pre-Flight Checklist)
- Have your **4-digit Renault radio unlock code** written down (just in case).
- Keep your **full stock backup** saved on your PC.
- **Engine running** (never flash on battery-only ignition).
- Use a clean **FAT32-formatted USB stick** (**1–4 GB** recommended; larger sticks can be flaky on MN2).
- Keep your music/videos in a separate USB folder (or on a second USB stick).

---

## Part 3 — Install `INSTALL\upgrade.lgu`
1. Copy **only** `lgu_out\INSTALL\upgrade.lgu` to the **root** of the empty FAT32 USB stick (so the path is `USB:\upgrade.lgu`).
2. Start the car (engine running). Wait until **Stock MediaNav Home** finishes loading.
3. Plug in the USB stick. Wait ~10–20 seconds for the **Update available** dialog (`KWID_INSTALL_913`).
4. Confirm the update prompt → **do NOT touch anything** while it installs (~2–5 minutes):
   - **DO NOT** turn off ignition / engine.
   - **DO NOT** shift into reverse gear.
   - **DO NOT** unplug the USB stick.
5. Wait until the unit restarts and returns normally to **Stock MediaNav Home**.
6. Unplug the USB stick.

---

## Part 4 — Post-Install Test Checklist
- [ ] **Cold boot:** Unit boots normally into Stock MediaNav `9.1.3` with zero errors.
- [ ] **Overlay launcher:** Wait ~15 s (if `AppMain.exe` auto-starts `NNGNAVI.EXE`), or tap **Nav / Map** once → small **`KWID UI`** pill appears at top center.
- [ ] **Switch Custom ↔ Stock (5×):** Tap **`KWID UI`** → `KWIDHOME` opens (no USB needed for UI, 360° Kwid, GPS, and full 5-state maps!) → tap **All Apps → Back to Stock** → Stock MediaNav returns with the pill on top.
- [ ] **Standby-resume:** Turn ignition off ~15 s, turn back on → verify Stock MediaNav & pill behave cleanly.
- [ ] **Reverse camera:** Shift into reverse (briefly, safely) on Stock **and** inside `KWIDHOME` → camera appears immediately, UI/pill returns cleanly afterward.
- [ ] **Bluetooth call:** Make a quick test call → verify Stock call screen takes over cleanly and audio works.
- [ ] **Steering controls & FM radio:** Verify volume, track skip, mute, and radio presets all work as stock.
- [ ] **Stock iGO Nav:** Run `KWIDBOOT.EXE stocknav` (or check `\Storage Card4\NNG\NNGNAVI_stock.exe`) to confirm original Renault maps/licenses still work.
- [ ] **3-strike watchdog log:** Inspect `\Storage Card4\KWID\INSTALLED_VERSION.txt` and `\Storage Card4\KWID\boot.log` (mirrored to `\MD\BOOT_LOG.TXT` whenever USB is plugged in).

---

## Part 5 — Uninstall / Rollback to Pure Stock `9.1.3`
1. Copy `lgu_out\UNINSTALL\downgrade.lgu` to the **root** of an empty FAT32 USB stick.
2. **Rename it to `upgrade.lgu`** (`USB:\upgrade.lgu` — MediaNav only recognizes this exact filename!).
   *(Never keep INSTALL and UNINSTALL on the same USB stick.)*
3. Engine running → plug in USB → confirm the `KWID_RESTORE_913` update prompt → wait until reboot completes.
   - This restores your **byte-identical official `9.1.3` `NNGNAVI.EXE`** (`sha256` verified in `DIFF_REPORT.txt`).
4. *(Optional final cleanup)* Run **`STOCK.EXE` → `UNINSTALL + BACK TO STOCK`** to delete the unused `\Storage Card4\KWID\` folder (strict prefix guard — leaves pure factory `9.1.3`!).
   - Verify `\Storage Card4\NNG\NNGNAVI.EXE` works directly as stock Renault Navigation.

---

## Part 6 — Emergency Recovery & Honest Limits
- **If `KWIDHOME.EXE` fails or crashes:** Our 3-strike watchdog (`\Storage Card4\KWID\watchdog.txt`) disables the pill automatically after 3 consecutive failed starts and falls back to untouched Stock MediaNav.
- **If anything feels wrong after flashing `upgrade.lgu`:**
  1. First try `UNINSTALL\downgrade.lgu` renamed to `upgrade.lgu`.
  2. If needed, put your **official untouched Renault `9.1.3` `upgrade.lgu`** on a clean 1–4 GB FAT32 USB stick, start the engine, and let `UpgradeManager.exe` reflash factory `9.1.3`.
- **Honest limits (what cannot be recovered over USB):**
  - If power is lost mid-flash while writing `\Storage Card\` (`NK.BIN` / `AppMain.exe`) — **which our safe LGU intentionally never touches** — recovery requires Renault dealer service or hardware iNAND/SD soldering.
  - Note: because `dir2lgu` / `lgu2dir` flags can vary across versions, **always test `build_kwid_lgu.py`'s round-trip check AND confirm `DIFF_REPORT.txt` before flashing.**
  - Note: if `UpgradeManager.exe` rejects `KWID_RESTORE_913` because `NNGNAVI.EXE` is a same-version content name on your unit, tell us the exact message shown on screen — do **not** randomly force or edit `Version_Info.txt`!
