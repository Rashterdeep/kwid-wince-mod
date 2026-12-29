# Kwid MediaNav WinCE 6 Car Mod (`LAN5200WR2`, FW `9.1.3`)

A complete custom **800×480 automotive UI suite** inspired by [`Suoliman/WindowsCE-car-mod`](https://github.com/Suoliman/WindowsCE-car-mod), built natively for the **Renault Kwid MediaNav Evolution (`LAN5200WR2`, MIPS32 LE, Windows Embedded CE 6.0)** with **no Windows CE SDK**.

| Home Screen (Warm Bronze Kwid Cockpit) | Apps & Controls Drawer |
| :---: | :---: |
| ![Home Screen](docs/images/home.png) | ![Apps Drawer](docs/images/apps.png) |

| Full-Screen Music Player | 3D Car Showcase (Blue & Bronze) |
| :---: | :---: |
| ![Music Player](docs/images/player.png) | ![3D Car View](docs/images/car3d.png) |

| Offline Dark-Mode India Map & Live GPS |
| :---: |
| ![Offline Map](docs/images/map.png) |

> **Safety First:** Everything runs **100% from your USB stick (`\MD`)** — zero internal files are modified. Every app checks `FindWindowW(u"RVC WND", 0)` every 100 ms and **immediately hides** when reversing so the rear camera is never covered.

## Download & Install on USB Stick (1-Step Pack)

1. Download **[`dist/kwid-usb-pack.zip`](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/kwid-usb-pack.zip)** and extract it straight onto the root of your **FAT32** USB stick. Your stick should look like:
   ```text
   \MD\
     mcmtest_activate_4nng.ini   (empty 0-byte file)
     KWIDHOME.EXE                (23,040 B)
     PLAYER.EXE                  (18,432 B)
     MAP.EXE                     (12,800 B)
     HELLO.EXE                   (3,584 B)
     PROBE.EXE                   (8,192 B)
     KWID\
       home.ini                  (editable clock/card/GPS config)
       home_bg.raw               (800×480 warm bronze Kwid wallpaper)
       player_bg.raw             (800×480 synthwave night highway wallpaper)
       art.raw                   (64×64 album art thumbnail)
       car_0.raw .. car_3.raw    (multi-angle Kwid turntable frames)
       MUSIC\                    (drop .WAV PCM songs here!)
       MAP\
         india_map.raw           (800×480 dark-mode India map)
   ```
2. On MediaNav `9.1.3`, go to **Settings → System → System version**, do the 5-tap sequence, enter **`2383`** → **OK**, clear, enter **`9065`** → **OK**.
3. On the Windows CE desktop, open **My Device → MD** and double-tap **`KWIDHOME.EXE`**.

*(Later, once everything is tested to your liking, you can optionally copy `KWID\` to `\Storage Card4\KWID\` where you have **1.85 GB free** — all 3 apps check `\MD\KWID\` first and `\Storage Card4\KWID\` second.)*

## What's Included

| File | Size | SHA-256 | Features |
| :--- | :--- | :--- | :--- |
| [`dist/KWIDHOME.EXE`](dist/KWIDHOME.EXE) | 23,040 B | `321e2f68a7615a4bad271344589ed910c8223ce18731fc07fb576c08525065e8` | Warm bronze Kwid cockpit, live clock/date/RAM %, info card, Now Playing bar, `Navigate`/`Call`/`Apps` tiles, Apps drawer, interactive 3D Car View, `home.ini` loader, `RVC WND` guard |
| [`dist/PLAYER.EXE`](dist/PLAYER.EXE) | 18,432 B | `c90fa0cbb292e7e5d9f4092e3f59f8acd832f07dc637732c92de8d9ba23ff040` | Full-screen synthwave music player, animated sine-wave visualizer, cyan progress bar, `< HOME` & bottom dock, native USB **`.WAV` PCM audio playback** via `COREDLL waveOut*`, `RVC WND` guard |
| [`dist/MAP.EXE`](dist/MAP.EXE) | 12,800 B | `a1e4356a8d7f2e4f2d76cc04e5c3712afe4308285a13ef583ef545da47cff422` | Dark-mode India map, read-only `COM4:` NMEA GPS parser (auto-detects 9600/38400/115200 baud), live km/h speedometer, satellite count, 1×/2× zoom + drag-to-pan, `LOG GPS` button, `RVC WND` guard |
| [`dist/HELLO.EXE`](dist/HELLO.EXE) | 3,584 B | `8ac0640d5b95852d1b7f64c20e298a47461090d09c010fdb408af84941e9504f` | Proven WinCE MIPS32 popup test |
| [`dist/PROBE.EXE`](dist/PROBE.EXE) | 8,192 B | `79062249ee7498c7cde3ffabc1aaec72a482ae8bf516b124ac1d7212d1c5f4e5` | Read-only system/storage/COM-port/window dumper |

## Confirmed Hardware (`LAN5200WR2`, FW `9.1.3`)

- **OS:** Windows Embedded CE 6.0 (MIPS32 LE, R4000 / Au1320)
- **RAM:** 239 MB total (~203 MB free)
- **Display:** `800×480` RGB565
- **Storage:** `\Storage Card` (55 MB free), `\Storage Card2` (92 MB free), `\Storage Card3` (398 MB free), `\Storage Card4` (**1,849 MB free**), `\MD` (USB)
- **COM Ports:** `COM1:`, `COM4:`
- **Reverse Camera Window:** `cls="RVC WND" txt="RVC WND"`

## Roadmap / Next Upgrades

- Add native fixed-point `.MP3` decoding inside `PLAYER.EXE` (currently plays uncompressed `.WAV` PCM natively while scanning `.MP3` names)
- Upgrade `car_0..3.raw` to a **real 360° turntable** of your own Kwid (per Guide 06)
- Add **high-detail city OpenStreetMap tile pack** for your city inside `\Storage Card4\KWID\MAP\` (per Guide 07)
