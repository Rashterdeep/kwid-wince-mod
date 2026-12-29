# kwid-wince-mod (v4.0)

Custom **Windows CE 6.0 (MIPS32 little-endian)** cockpit UI suite for the **Renault Kwid 1.0 RXT White (`LAN5200WR2`, FW `9.1.3`)**, inspired by [`Suoliman/WindowsCE-car-mod`](https://github.com/Suoliman/WindowsCE-car-mod).

> **Safety first:** Runs entirely from a FAT32 USB stick (`\MD\`) — never touches `\Windows`, `NK.BIN`, or stock Renault files. Every full-screen app checks `RVC WND` every 80–100 ms and hides immediately when shifting into reverse.

## Download Ready-to-Use USB Pack

**[Download `kwid-usb-pack.zip` (8.6 MB)](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/kwid-usb-pack.zip)**

Extract directly to the **root** of your FAT32 USB stick:
- `mcmtest_activate_4nng.ini` (0-byte unlock file for WinCE desktop access)
- `KWIDHOME.EXE`, `PLAYER.EXE`, `MAP.EXE`, `HELLO.EXE`, `PROBE.EXE`
- `KWID\` (`home_dark_0..3.raw`, `home_light_0..3.raw`, `apps_dark.raw`, `apps_light.raw`, `player_dark.raw`, `player_light.raw`, `art.raw`, `home.ini`, `MUSIC\`, `MAP\tiles.pak`)

## What's New in v4.0

- **Real Frosted Glass UI (No More "MS Paint" Look)** — Every card, specular edge highlight, drop shadow, and modern icon is pre-rendered with **4× supersampling and true Gaussian blur** (`tools/gen_ui_v4.py`).
- **Dark Mode & Light Mode Toggle** — 1-tap **Sun / Moon** pill in the top bar switches the entire UI (and syncs `PLAYER.EXE` via `\MD\KWID\theme.txt`).
- **Inline Real-Photo White Kwid Rotation** — Removed the cartoon 3D mesh app and extra buttons. Swipe left/right directly on the car on the Home screen to rotate! To use **real walk-around photos of your exact White Kwid**, run `python3 tools/import_my_kwid.py <folder_of_photos>`.
- **Full India + Hisar, Haryana Offline Map (`MAP.EXE`)** — **154 real ArcGIS World Street Map tiles** (`dist/KWID/MAP/tiles.pak`): `Z5` All India → `Z7` North India → `Z10` Hisar–Delhi corridor → `Z12` Hisar District → `Z14` Hisar city streets (`Mahabir Stadium`, `CRM Jat College`, `Defence Colony`, `Mall Road`, `Sector 15`, `Model Town`, `NH-9`). Includes **on-screen touch Search keyboard** (50+ cities & Hisar landmarks), **Set Pin / route line** with distance (km), bearing & ETA, live breadcrumb trail, and a **1-tap `iGO NAV` button** for stock turn-by-turn routing.
- **Music Player Audio Diagnostics (`PLAYER.EXE`)** — Helix fixed-point `.MP3` + `.WAV` playback with full `\MD\AUDIO_LOG.TXT` logging (`waveOutGetNumDevs`, `waveOutOpen`, `waveOutSetVolume`, `waveOutWrite`, and exact decoded PCM peak amplitude).
- **Honest Hardware Integration** — **FM Radio** and **Phone / Bluetooth (Calls, Dialpad, Contacts, Loudspeaker, A2DP)** open the real stock Renault `AppMain.exe`, because the FM tuner, BT module, and amplifier mute are owned by LG's closed `AppMain.exe` / `Blue.exe` / `MicomManager.exe`. **USB phone screen mirroring** (Android/iPhone over USB-A) is not physically supported by `LAN5200WR2`'s USB-Host-only WinCE 6 hardware.

## Previews

| Dark Mode Home (`KWIDHOME.EXE`) | Light Mode Home (`KWIDHOME.EXE`) |
|---|---|
| ![Home Dark](docs/images/home_dark.png) | ![Home Light](docs/images/home_light.png) |

| Dark Mode Apps Drawer | Light Mode Apps Drawer |
|---|---|
| ![Apps Dark](docs/images/apps_dark.png) | ![Apps Light](docs/images/apps_light.png) |

| Hisar, Haryana Street Map Z14 (`MAP.EXE`) | Hisar → Delhi Route Line Z10 (`MAP.EXE`) |
|---|---|
| ![Hisar Z14](docs/images/map_hisar14.png) | ![Route Z10](docs/images/map_route.png) |

## Checksums (SHA-256)

| File | Size | SHA-256 |
|---|---|---|
| `KWIDHOME.EXE` | 17,408 B | `19004f8daaf45cae5584938b526b8b84fcb3b1e9f6b09201c86ced252949a6c2` |
| `PLAYER.EXE` | 95,744 B | `1299cf91d734ab9228d43857df0d4a22ee58bbc3b2f7b42828a00c3e09961470` |
| `MAP.EXE` | 42,496 B | `8cf17e13da273a4ca8f2ec16aa7d05adec11dd9d01b6beeb9a91a318dd059427` |
| `HELLO.EXE` | 3,584 B | `8ac0640d5b95852d1b7f64c20e298a47461090d09c010fdb408af84941e9504f` |
| `PROBE.EXE` | 8,192 B | `79062249ee7498c7cde3ffabc1aaec72a482ae8bf516b124ac1d7212d1c5f4e5` |
| `kwid-usb-pack.zip` | 9,008,275 B | `b39a66eecc429ae81df625c366bf63ead7382ad5f8c99087796e93015fe6bef9` |

*(v4.1 hotfix: fixed `MAP.EXE` black-screen freeze by replacing the unsafe `nngnavi.exe` launch with safe `CLEAR` / `STOCK`, restored unconditional `\MD\AUDIO_LOG.TXT` logging in `PLAYER.EXE`, and added a live on-screen `waveOut` diagnostic line.)*
