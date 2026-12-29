# kwid-wince-mod (v5.0)

Custom **Windows CE 6.0 (MIPS32 little-endian)** cockpit UI suite for the **Renault Kwid 1.0 RXT White (`LAN5200WR2`, FW `9.1.3`)**, inspired by [`Suoliman/WindowsCE-car-mod`](https://github.com/Suoliman/WindowsCE-car-mod).

> **Safety first:** Runs entirely from a FAT32 USB stick (`\MD\`) — never touches `\Windows`, `NK.BIN`, or stock Renault files. Every full-screen app checks `RVC WND` every 80–100 ms and hides immediately when shifting into reverse.

## Download Ready-to-Use USB Pack

**[Download `kwid-usb-pack.zip` (9.5 MB)](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/kwid-usb-pack.zip)**

> **Upgrading from v4.x?** Delete the old `KWID\` folder on your USB stick first (so old `home_dark_0..3.raw` / `home_light_0..3.raw` files are removed), then extract `kwid-usb-pack.zip` to the **root** of your FAT32 USB stick.

Extracted layout:
- `mcmtest_activate_4nng.ini` (0-byte unlock file for WinCE desktop access)
- `KWIDHOME.EXE`, `PLAYER.EXE`, `MAP.EXE`, `HELLO.EXE`, `PROBE.EXE`
- `KWID\` (`spin_d_0..9.raw`, `spin_l_0..9.raw`, `apps_dark.raw`, `apps_light.raw`, `player_dark.raw`, `player_light.raw`, `art.raw`, `home.ini`, `MUSIC\`, `MAP\tiles.pak`)

## What's New in v5.0

- **Real-Photo 10-Angle 360° White Kwid Turntable (`KWIDHOME.EXE`)** — Built from 10 matched studio photos of a **White Renault Kwid 1.0 RXT (black roof)** (`tools/build_kwid_360.py`). Drag left/right directly on the car on the Home screen to spin smoothly across all 360° with **zero separate menu and zero extra buttons**.
- **RAM-Cached Zero-Lag Rotation** — All 10 frames of the active theme (7.68 MB) are preloaded into RAM on startup (`spin_d_0..9.raw` for Dark obsidian-bronze studio, `spin_l_0..9.raw` for Light pearl gallery studio) so dragging spins instantaneously via offscreen `BitBlt`.
- **v4.1 `MAP.EXE` Freeze Fix** — Replaced the unsafe `nngnavi.exe` (`iGO NAV`) launch (which caused a black-screen hang when `MAP.EXE` still held `COM4:`) with safe **`CLEAR`** (removes pin/route) and **`STOCK`** (closes `tiles.pak` and exits `MAP.EXE` cleanly before launching `AppMain.exe`).
- **v4.1 `PLAYER.EXE` Audio Diagnostics** — Restored unconditional `\MD\AUDIO_LOG.TXT` logging (`waveOutGetNumDevs`, `waveOutOpen`, `waveOutSetVolume`, `waveOutWrite`, PCM peak amplitude, and `AppMain_ULC_running`) plus a live green on-screen telemetry line (`d= o= v= w= pk= AM=`) to pinpoint why speaker output is muted.

## Core Features

- **Real Frosted Glass UI** — Gaussian-blurred cards, specular edge highlights, soft drop shadows, and 4× supersampled modern icons (`tools/gen_ui_v4.py`).
- **Dark Mode & Light Mode Toggle** — 1-tap **Sun / Moon** pill in the top bar switches both Home and `PLAYER.EXE` via `\MD\KWID\theme.txt`.
- **Full India + Hisar, Haryana Offline Map (`MAP.EXE`)** — **154 real ArcGIS World Street Map tiles** (`dist/KWID/MAP/tiles.pak`): `Z5` All India → `Z7` North India → `Z10` Hisar–Delhi corridor → `Z12` Hisar District → `Z14` Hisar city streets (`Mahabir Stadium`, `CRM Jat College`, `Defence Colony`, `Mall Road`, `Sector 15`, `Model Town`, `NH-9`). Includes **on-screen touch Search keyboard** (50+ cities & Hisar landmarks), **Set Pin / route line** with distance (km), bearing & ETA, live breadcrumb trail, and `CLEAR` / `STOCK`.
- **Honest Hardware Integration** — **FM Radio** and **Phone / Bluetooth (Calls, Dialpad, Contacts, Loudspeaker, A2DP)** open the real stock Renault `AppMain.exe`, because the FM tuner, BT module, and amplifier mute are owned by LG's closed `AppMain.exe` / `Blue.exe` / `MicomManager.exe`. **USB phone screen mirroring** (Android/iPhone over USB-A) is not physically supported by `LAN5200WR2`'s USB-Host-only WinCE 6 hardware.

## Previews

| Dark Mode Home (`KWIDHOME.EXE`) | Light Mode Home (`KWIDHOME.EXE`) |
|---|---|
| ![Home Dark](docs/images/home_dark.png) | ![Home Light](docs/images/home_light.png) |

### 10-Angle 360° Turntable (Dark & Light)

![Dark Turntable](docs/images/turntable_dark.png)
![Light Turntable](docs/images/turntable_light.png)

| Dark Mode Apps Drawer | Light Mode Apps Drawer |
|---|---|
| ![Apps Dark](docs/images/apps_dark.png) | ![Apps Light](docs/images/apps_light.png) |

| Hisar, Haryana Street Map Z14 (`MAP.EXE`) | Hisar → Delhi Route Line Z10 (`MAP.EXE`) |
|---|---|
| ![Hisar Z14](docs/images/map_hisar14.png) | ![Route Z10](docs/images/map_route.png) |

## Checksums (SHA-256)

| File | Size | SHA-256 |
|---|---|---|
| `KWIDHOME.EXE` | 16,896 B | `9f14a1144f3cc708c16f52f6534838ebb5c29a28a992ea598b40d61243f5fd86` |
| `PLAYER.EXE` | 95,744 B | `33ad54cbd367ef5d8357cbde3b9daefdfcfd13404edf309014b3c2e679b95a5e` |
| `MAP.EXE` | 42,496 B | `8cf17e13da273a4ca8f2ec16aa7d05adec11dd9d01b6beeb9a91a318dd059427` |
| `HELLO.EXE` | 3,584 B | `8ac0640d5b95852d1b7f64c20e298a47461090d09c010fdb408af84941e9504f` |
| `PROBE.EXE` | 8,192 B | `79062249ee7498c7cde3ffabc1aaec72a482ae8bf516b124ac1d7212d1c5f4e5` |
| `kwid-usb-pack.zip` | 9,959,649 B | `9abc52f1a1209e2837378ec22660bf64c3edc99147ead00da7c7725fffe583f4` |

*(v5.1 hotfix: fixed `waveOutPrepareHeader` returning `11` (`MMSYSERR_INVALPARAM`) from car `AUDIO_LOG.TXT` — `g_pcm` was linked at `0x0010248e` (2-byte aligned, not 4-byte aligned for 16-bit stereo PCM). Aligned `g_pcm` and `g_wh` to 32 bytes (`0x001025a0` and `0x00110fe0`) and block-aligned `dwBufferLength`.)*
