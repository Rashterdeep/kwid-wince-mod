# Safe Install & Uninstall Guide — Renault Kwid MediaNav (`LAN5200WR2`, FW `9.1.3`)

This suite installs cleanly into **`\Storage Card4\KWID\`** (`~67 MB` out of `1,849 MB` free on your unit — under 4% of free internal space).

> **Safety guarantee:**
> - **NEVER** touches `\Storage Card\`, `NK.BIN`, `NB.BIN`, `NA.BIN`, `AppMain.exe`, `NNGNAVI.EXE`, or the Windows CE registry.
> - **No destructive `upgrade.lgu`**, zero brick risk.
> - Reverse camera (`RVC WND`) auto-hides every screen and floating bar within `100 ms`.
> - 100% reversible anytime in 1 tap via **`STOCK.EXE` → `UNINSTALL + BACK TO STOCK`**.

---

## Step 1 — Prepare Your USB Stick (FAT32)
1. Download **[`kwid-usb-pack.zip`](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/kwid-usb-pack.zip)** (`v11.2`).
2. Delete any old `KWID\` folder and old EXEs on your USB stick.
3. Extract `kwid-usb-pack.zip` directly to the **root** of the USB stick so you see:
   - `\MD\INSTALL.EXE`
   - `\MD\KWIDHOME.EXE`
   - `\MD\PLAYER.EXE`
   - `\MD\VIDEO.EXE`
   - `\MD\SnurkPlayer.exe`
   - `\MD\MAP.EXE`
   - `\MD\STOCK.EXE`
   - `\MD\AUDIOTST.EXE`
   - `\MD\KWID\` (assets + 5-state maps + `KRG2` routing)
4. Keep your songs in `\MD\KWID\MUSIC\` and converted videos in `\MD\KWID\VIDEO\` (they stay on USB — `INSTALL.EXE` v2.0 automatically **skips** `MUSIC`, `VIDEO`, and legacy `tiles.pak`/`roads.pak` so internal storage stays clean).

---

## Step 2 — Install Safely onto Internal Storage (`\Storage Card4\KWID\`)
1. Plug the USB stick into the MediaNav and open **WinCE Desktop → My Device → MD**.
2. Double-tap **`INSTALL.EXE`** (`v2.0`).
3. Confirm it shows **`Card4 Free: ~1849 MB`**.
4. Tap **`INSTALL / UPDATE (Safe Copy ~67 MB)`**.
   - Shows live per-file and per-MB progress while copying the 5-state map pack (`map_5states.kvec` 31.5 MB, `routes.krg` 9.8 MB, `places.idx` 2.3 MB).
   - Verifies byte count of **every single file** and writes `\MD\INSTALL_LOG.TXT`.
   - Wait until it says **`Install complete & verified!`** with **`0 err`**.
5. Tap **`LAUNCH KWID FROM CARD4`** to start right away!

---

## Step 3 — Switching Between Custom UI & Stock MediaNav
- **Custom UI → Stock MediaNav:** Open **All Apps** → tap **`Back to Stock`**.
  Renault's stock MediaNav comes to the front **and** a small **`KWID UI`** pill stays at the top center (auto-hidden when shifting into reverse).
- **Stock MediaNav → Custom UI:** Tap the floating **`KWID UI`** pill at the top center — 1 tap back to `KWIDHOME.EXE`.
- **After ignition off/on:** Because we do **not** overwrite Renault's stock `AppMain.exe`, the unit boots safely into stock MediaNav. Launch `\Storage Card4\KWID\KWIDHOME.EXE` once from WinCE (with or without USB plugged in — UI + full 5-state offline maps + GPS dashboard all work without USB; plug in USB for your MP3/video files).

---

## Updating Later
1. Extract the new `kwid-usb-pack.zip` (or replace just the updated `.EXE`) on your USB stick.
2. Open **`INSTALL.EXE`** → tap **`INSTALL / UPDATE`**. It cleanly overwrites only `\Storage Card4\KWID\`.

---

## 1-Tap Uninstall / Revert to Pure Factory Stock
1. From **`INSTALL.EXE`**, tap **`UNINSTALL / BACK TO STOCK`** (or run **`STOCK.EXE`** directly from `\MD\` or `\Storage Card4\KWID\`).
2. Tap **`UNINSTALL + BACK TO STOCK (Clean Card4)`**.
   - Closes all KWID apps, pills, and overlay bars.
   - Strictly deletes **only** files inside `\Storage Card4\KWID\` (hard path-prefix guard) and logs to `\MD\UNINSTALL_LOG.TXT`.
   - Relaunches stock Renault `AppMain.exe`.
   - *(Tip: run `STOCK.EXE` from `\MD\` so even `\Storage Card4\KWID\STOCK.EXE` itself isn't locked and can be deleted cleanly.)*

---

## Why No `upgrade.lgu` Auto-Boot Patch?
True auto-boot on `LAN5200WR2` (`FW 9.1.3`) requires replacing `\Storage Card\System\AppMain.exe` (because `default.fdf` lives inside read-only ROM `NK.BIN`). Replacing a core Renault system binary carries real brick risk if anything crashes or conflicts with Micom/reverse camera — so we intentionally keep `\Storage Card\` 100% untouched.
