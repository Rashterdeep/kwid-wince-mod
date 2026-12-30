# kwid-wince-mod (v8.0)

Custom **Windows CE 6.0 (MIPS32 little-endian)** cockpit UI suite for the **Renault Kwid 1.0 RXT White (`LAN5200WR2`, FW `9.1.3`)**, inspired by [`Suoliman/WindowsCE-car-mod`](https://github.com/Suoliman/WindowsCE-car-mod).

> **Safety first:** Runs from FAT32 USB (`\MD\`) or safely from **`\Storage Card4\KWID\`** (~42 MB of 1.8 GB free) — **never touches `\Storage Card\`, `NK.BIN`, `AppMain.exe`, or `NNGNAVI.EXE`.** Every full-screen app checks `RVC WND` every 100 ms and hides immediately when shifting into reverse.

## Download Ready-to-Use USB Pack

**[Download `kwid-usb-pack.zip` (9.9 MB)](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/kwid-usb-pack.zip)**

> **Quick install:** Delete the old `KWID\` folder on your FAT32 USB stick, extract `kwid-usb-pack.zip` directly to the **root** of the USB stick, copy `.mp3` songs into `KWID\MUSIC\`, and copy `.mp4`/`.mkv`/`.avi` videos into `KWID\VIDEO\`.
> - Run **`KWIDHOME.EXE`** straight from USB (safest), **OR** run **`INSTALL.EXE`** to copy the suite safely into `\Storage Card4\KWID\`.
> - To return to stock MediaNav (or completely uninstall `\Storage Card4\KWID\`), run **`STOCK.EXE`**.

## What's New in v8.0

- **Pixel-Exact Map Routing & 2× Richer Offline Tiles (`MAP.EXE` + `tiles.pak` + `roads.pak` + `places.txt`)**
  - Upgraded Web Mercator projection from 16-bit (`65,536` steps — up to 35 px drift at Z14!) to **22-bit (`4,194,304` steps)** + full `1e-4°` longitude precision so cyan routes hug `NH-9` / `MDR-108` pixel-for-pixel.
  - Expanded **`tiles.pak`** from 154 → **308 tiles (`19.4 MB`)** covering `Z5`, `Z7`, `Z10`, `Z12`, **new `Z13` village roads**, and wide **`Z14` streets** across Hisar, Satrod Khurd/Kalan, Hisar Cantt, Ladwa, Mayyar, Umra, and Hansi.
  - Added **parent-tile upscaling fallback** — zooming into an edge tile **never** renders black voids.
  - Expanded **`roads.pak`** from 44/65 → **56 nodes, 94 OSRM-backed road edges (17.6 KB)** with nodes snapped onto real highway centerlines, tighter local detour guard (`1.6× + 1.5 km`), and honest dashed orange off-road connectors.
  - Added **Pin → green `GO` confirmation**, **double-tap zoom-in** (centered on tap), and dynamic **`\MD\KWID\MAP\places.txt`** CSV search support. Full format guide: [`docs/MAP_DATA_FORMAT.md`](docs/MAP_DATA_FORMAT.md).
- **Polished `VIDEO.EXE` v1.1 + Smooth Video Converter Tools**
  - Increased frosted-glass backdrop opacity so Apps Drawer icons never bleed through behind video rows; added crisp card borders, emerald **`PLAY >`** pills, and a `400×240` playback tip.
  - Added [`tools/convert_video_for_kwid.py`](tools/convert_video_for_kwid.py) and drag-and-drop Windows [`tools/convert_video_for_kwid.bat`](tools/convert_video_for_kwid.bat) (`400×240`, `24 fps`, H.264 Constrained Baseline, no B-frames/CABAC, `48 kHz` AAC-LC) tuned for `LAN5200WR2`'s 500 MHz MIPS32 CPU.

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
| `VIDEO.EXE` | 15,360 B | `115f9bf470ae9e8a9d558c186315142c53daf8dbb2796e9444930eb662977331` |
| `SnurkPlayer.exe` | 2,767,872 B | `71f59c2a87812729d4dade1e0bafcbda8f38c3ae9fc818c231fc8c3f76986690` |
| `MAP.EXE` | 60,416 B | `3f0c9da0cccbfc754d354dbeb5d3f5c50de578ffd07eeb6888d8ed7c0d23b8b3` |
| `INSTALL.EXE` | 17,408 B | `1df6be8f1e50f28b13ee87c954f62730aabd219de6b5437db0cc745551071cbe` |
| `STOCK.EXE` | 10,752 B | `d79be97889babb8eac0814eb295ca2ed7a8b20b5e01c934c8913a08fde448b6a` |
| `AUDIOTST.EXE` | 15,360 B | `30797369f58163dfe0e1a38b4a47367a1cd91ecb535c9af304f7d57204e995c1` |
| `HELLO.EXE` | 3,584 B | `8ac0640d5b95852d1b7f64c20e298a47461090d09c010fdb408af84941e9504f` |
| `PROBE.EXE` | 8,192 B | `79062249ee7498c7cde3ffabc1aaec72a482ae8bf516b124ac1d7212d1c5f4e5` |
| `KWID/MAP/tiles.pak` | 20,347,728 B | `99c3a1bd1588bea2da9edae490ec8ed084a0b6d6d08c918dfb771312498c8e78` |
| `KWID/MAP/roads.pak` | 18,044 B | `2562c0f00792e4d75c5c436e9d8f7d380191deaa682539a4ffaa63af932acf0c` |
| `KWID/MAP/places.txt` | 995 B | `ec1703fba8baa94696e6c8db93fcb799c81ae715c94db388ac26cacbecbeaff9` |
| `kwid-usb-pack.zip` | 10,350,346 B | `34077c154d38fb0ac7a0c570d33eef1c91bbe301ebdbc43de41b719a10134bdf` |

## Honest Hardware Limits (`LAN5200WR2` WinCE 6.0)
- **Touchscreen gestures:** The `LAN5200WR2` uses a **4-wire single-touch resistive screen** — hardware pinch-to-zoom and two-finger rotate are physically impossible. Use 1-finger drag, double-tap zoom-in, `Zoom -/+`, and `Pin` → `GO`.
- **Video playback speed & `SnurkPlayer` UI:** Single-core ~500 MHz MIPS32 `Au1320` has **no hardware H.264 decoder** — convert videos to `400×240` H.264 Baseline (no B-frames/CABAC) with `tools/convert_video_for_kwid.py` (or `.bat`) for smooth playback. `SnurkPlayer v0.3.0`'s on-screen controls come from its upstream `400×80` bitmap panel (`src/controls.h`).
- **Original Renault/iGO maps (`\Storage Card4\NNG\`):** Encrypted/proprietary `.fbl` vector format licensed exclusively to `NNGNAVI.EXE` — cannot be loaded inside `MAP.EXE`. Tap **Stock Nav** inside `MAP.EXE` to return to the real stock Renault navigator.
- **Audio amplifier mux:** `DEV 0` (`wavedev2_i2s.dll`, 48 kHz) opens and writes PCM cleanly, and `mixerGetNumDevs=0`, while LG's closed `MicomManager.exe` / `AppMain.exe` owns the physical speaker amplifier mute/source switch.
- **FM Radio & Phone / BT:** Owned by LG's closed `AppMain.exe` / `Blue.exe` / `MicomManager.exe`; those tiles launch the real stock Renault apps.
- **No `AppMain.exe` / `NK.BIN` overwrite:** Intentionally kept non-destructive to eliminate brick risk.
- **USB phone screen mirroring / CarPlay / Android Auto:** Physically unsupported on `LAN5200WR2`'s USB-Host-only WinCE 6 hardware.
