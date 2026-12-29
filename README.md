# kwid-wince-mod (v7.0)

Custom **Windows CE 6.0 (MIPS32 little-endian)** cockpit UI suite for the **Renault Kwid 1.0 RXT White (`LAN5200WR2`, FW `9.1.3`)**, inspired by [`Suoliman/WindowsCE-car-mod`](https://github.com/Suoliman/WindowsCE-car-mod).

> **Safety first:** Runs from FAT32 USB (`\MD\`) or safely from **`\Storage Card4\KWID\`** (~32 MB of 1.8 GB free) — **never touches `\Storage Card\`, `NK.BIN`, `AppMain.exe`, or `NNGNAVI.EXE`.** Every full-screen app checks `RVC WND` every 100 ms and hides immediately when shifting into reverse.

## Download Ready-to-Use USB Pack

**[Download `kwid-usb-pack.zip` (7.1 MB)](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/kwid-usb-pack.zip)**

> **Quick install:** Delete the old `KWID\` folder on your FAT32 USB stick, extract `kwid-usb-pack.zip` directly to the **root** of the USB stick, copy `.mp3` songs into `KWID\MUSIC\`, and copy `.mp4`/`.mkv`/`.avi` videos into `KWID\VIDEO\`.
> - Run **`KWIDHOME.EXE`** straight from USB (safest), **OR** run **`INSTALL.EXE`** to copy the suite safely into `\Storage Card4\KWID\`.
> - To return to stock MediaNav (or completely uninstall `\Storage Card4\KWID\`), run **`STOCK.EXE`**.

## What's New in v7.0

- **Real Video Player (`VIDEO.EXE` + `SnurkPlayer.exe` v0.3.0)** — Added a frosted-glass USB video browser (`VIDEO.EXE`, accessible via the new **`VIDEOS`** button in `PLAYER.EXE`) scanning `\MD\KWID\VIDEO\`, `\MD\VIDEO\`, `\MD\MOVIES\`, `\MD\KWID\MUSIC\`, and `\MD\`. Launches the verified open-source **[`SnurkPlayer v0.3.0`](https://github.com/m-a-x-s-e-e-l-i-g/SnurkPlayer/releases/tag/v0.3.0)** (GPL-3.0, MIPS32 WinCE 6) for **MP4 (H.264 / MPEG-4 / MPEG-2 + AAC / MP3 / FLAC), MKV, and AVI** playback with SRT subtitles, touch controls, and resume.
  - License files included under `KWID/LICENSES/SnurkPlayer-*.txt`; matching upstream source archive: [`SnurkPlayer-source.zip` (v0.3.0)](https://github.com/m-a-x-s-e-e-l-i-g/SnurkPlayer/releases/download/v0.3.0/SnurkPlayer-source.zip).
- **Safe Non-Bricking Installer (`INSTALL.EXE`)** — Copies the suite strictly into **`\Storage Card4\KWID\`** (checks ≥64 MB free, verifies every copied file's byte count, writes `\MD\INSTALL_LOG.TXT`). **Never overwrites `AppMain.exe`, `NK.BIN`, or any stock Renault file.**
- **1-Tap Return to Stock & Uninstaller (`STOCK.EXE`)** — Cleanly closes KWID windows and gives two choices: **Back to Stock** (keeps installed) or **Uninstall + Back to Stock** (deletes only `\Storage Card4\KWID\` with strict path-prefix guard, logs to `\MD\UNINSTALL_LOG.TXT`), then relaunches `\Storage Card\System\AppMain.exe`.

## What's New in v6.2

- **Live GPS Dashboard Card (`KWIDHOME.EXE`)** — Replaced the static car/location/WinCE/theme text inside the right glass card with a real **Speedometer (`km/h` from `COM4:`)**, **satellite lock count (`GPS: 9 Sats`)**, **compass heading + session Trip odometer (tap card to reset)**, and **live USB free space (`GetDiskFreeSpaceExW` on `\MD\`)**. Opens/closes `COM4:` non-blocking per poll and automatically yields while `MAP.EXE` is open.
- **Primary I2S Device Priority (`PLAYER.EXE`)** — Reordered `waveOutOpen` to open **`DEV 0`** (`wavedev2_i2s.dll`, MediaNav's native 48 kHz speaker driver) first before falling back to `WAVE_MAPPER` / `DEV 1` (`wavedev2_i2s2.dll`, 8 kHz mono BT HFP channel). Keeps `g_pcm` / `g_wh` 32-byte aligned (`mod32=0`).

## What's New in v6.1

- **Seamless 360° Real-Photo White Kwid Turntable (`KWID/spin_*.raw`)** — Eliminated the rectangular border seam around the partial-blit region (`x=0..482, y=54..350`) with an identical exposure-matched studio backdrop across all 10 angles (`max_diff = 0` on perimeter in both Dark and Light mode), fixed the Light Mode vertical alpha seam, added clearance so side-profile bumpers never clip, toned the Dark Mode studio curve to melt smoothly into graphite-bronze, and 4× supersampled the turntable arc dots. Zero UI layout changes.
- **Fixed `MAP.EXE` Bottom Keyboard Row (`ZXCVBNM`)** — Scoped the right-hand `SPC / DEL / ENTER` row-3 handler to `x >= 536` so taps on `Z..M` (`x = 46..530`) register properly.

## What's New in v6.0

- **CarPlay / MBUX-Grade Apps Drawer (`KWIDHOME.EXE`)** — Full-bleed blurred glass drawer with circular `×` button and 6 glossy gradient squircle icons (`Music`, `Maps`, `FM Radio`, `Phone & BT`, `Files`, `Desktop`).
- **REAL Offline Road-Network Routing (`MAP.EXE` + `roads.pak`)** — OSRM-backed offline road graph (**44 nodes, 65 highway & local road corridors, 9.4 KB**) with integer Dijkstra routing and Apple Maps Dark tiles (`tiles.pak`, 154 tiles, `Z5`–`Z14`).
- **Polished Glass Music Player (`PLAYER.EXE`)** — Pre-blurred frosted glass stage, rounded album art, glowing Play/Pause hero circle, 18-bar equalizer, Dark/Light contrast sync, and 32-byte `g_pcm`/`g_wh` alignment.

## Previews

| Dark Mode Home (`KWIDHOME.EXE`) | Light Mode Home (`KWIDHOME.EXE`) |
|---|---|
| ![Home Dark](docs/images/home_dark.png) | ![Home Light](docs/images/home_light.png) |

| CarPlay Apps Drawer (Dark) | CarPlay Apps Drawer (Light) |
|---|---|
| ![Apps Dark](docs/images/apps_dark.png) | ![Apps Light](docs/images/apps_light.png) |

| Real Road Route → Hansi (`MAP.EXE`) | Real Road Route → Hisar (`MAP.EXE`) |
|---|---|
| ![Route Hansi](docs/images/map_route.png) | ![Route Hisar](docs/images/map_hisar14.png) |

| Glass Music Player Backdrop (`PLAYER.EXE`) | 10-Angle 360° Turntable |
|---|---|
| ![Player Dark](docs/images/player.png) | ![Turntable](docs/images/turntable_dark.png) |

## Checksums (SHA-256)

| File | Size | SHA-256 |
|---|---|---|
| `KWIDHOME.EXE` | 22,016 B | `1a7cd3a580175d7d08df3ffcb1a397a21b145474e754763415d7297e4284d3c5` |
| `PLAYER.EXE` | 85,504 B | `6db9b360b8a03e3bdf6f0334ec9ddfe6f4398211e8e0cf0bb5e48933889c8797` |
| `VIDEO.EXE` | 13,824 B | `c2bd81c8796172c8a86e806080a1ef0524509ef974dc9e960acf14442c39613a` |
| `SnurkPlayer.exe` | 2,767,872 B | `71f59c2a87812729d4dade1e0bafcbda8f38c3ae9fc818c231fc8c3f76986690` |
| `MAP.EXE` | 50,176 B | `bd5e07b7048686de55cf342236654013bedf05513a7ef15d84c89d03a9a45926` |
| `INSTALL.EXE` | 17,408 B | `1df6be8f1e50f28b13ee87c954f62730aabd219de6b5437db0cc745551071cbe` |
| `STOCK.EXE` | 10,752 B | `d79be97889babb8eac0814eb295ca2ed7a8b20b5e01c934c8913a08fde448b6a` |
| `AUDIOTST.EXE` | 15,360 B | `30797369f58163dfe0e1a38b4a47367a1cd91ecb535c9af304f7d57204e995c1` |
| `HELLO.EXE` | 3,584 B | `8ac0640d5b95852d1b7f64c20e298a47461090d09c010fdb408af84941e9504f` |
| `PROBE.EXE` | 8,192 B | `79062249ee7498c7cde3ffabc1aaec72a482ae8bf516b124ac1d7212d1c5f4e5` |
| `kwid-usb-pack.zip` | 7,497,293 B | `8aa70b04be496801545ffcb4f6be3550ed4ac1d8b28f2e3012fd091110113e85` |

## Honest Hardware Limits (`LAN5200WR2` WinCE 6.0)
- **Original Renault/iGO maps (`\Storage Card4\NNG\`):** Encrypted/proprietary `.fbl` vector format licensed exclusively to `NNGNAVI.EXE` — cannot be loaded inside `MAP.EXE`. Tap **Stock Nav** inside `MAP.EXE` to return to the real stock Renault navigator.
- **Audio amplifier mux:** `DEV 0` (`wavedev2_i2s.dll`, 48 kHz) opens and writes PCM cleanly, and `mixerGetNumDevs=0`, while LG's closed `MicomManager.exe` / `AppMain.exe` owns the physical speaker amplifier mute/source switch.
- **FM Radio & Phone / BT:** Owned by LG's closed `AppMain.exe` / `Blue.exe` / `MicomManager.exe`; those tiles launch the real stock Renault apps.
- **No `AppMain.exe` / `NK.BIN` overwrite:** Intentionally kept non-destructive to eliminate brick risk.
- **USB phone screen mirroring / CarPlay / Android Auto:** Physically unsupported on `LAN5200WR2`'s USB-Host-only WinCE 6 hardware.
