# kwid-wince-mod (v10.0)

Custom **Windows CE 6.0 (MIPS32 little-endian)** cockpit UI suite for the **Renault Kwid 1.0 RXT White (`LAN5200WR2`, FW `9.1.3`)**, inspired by [`Suoliman/WindowsCE-car-mod`](https://github.com/Suoliman/WindowsCE-car-mod).

> **Hardware verified via `PROBE_LOG.TXT`:** **MIPS32 LE** (`Au1320`, 1-core, ~500 MHz), **233 MB RAM** (~203 MB free), WinCE 6.0, `800×480` 4-wire single-touch resistive screen.
> **Safety first:** Runs from FAT32 USB (`\MD\`) or safely from **`\Storage Card4\KWID\`** (~60 MB of 1.8 GB free) — **never touches `\Storage Card\`, `NK.BIN`, `AppMain.exe`, or `NNGNAVI.EXE`.** Every full-screen app checks `RVC WND` every 100 ms and hides immediately when shifting into reverse.

## Download Ready-to-Use USB Pack (`v10.0`)

- **Complete USB Pack (Recommended — Suite + Full 5-State Offline Maps):**
  **[Download `kwid-usb-pack-v10.0.zip` (29.7 MB)](https://github.com/Rashterdeep/kwid-wince-mod/releases/download/v10.0/kwid-usb-pack-v10.0.zip)**
- **5-State Maps Only (if upgrading from `v9.0`):**
  **[Download `kwid-map-5states-v10.0.zip` (26.2 MB)](https://github.com/Rashterdeep/kwid-wince-mod/releases/download/v10.0/kwid-map-5states-v10.0.zip)**
- **Core EXEs + UI Only (no map data):**
  **[Download `kwid-usb-pack.zip` (3.5 MB)](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/kwid-usb-pack.zip)**

> **Quick install:** Delete the old `KWID\` folder on your FAT32 USB stick, extract **`kwid-usb-pack-v10.0.zip`** directly to the **root** of the USB stick, copy `.mp3` songs into `KWID\MUSIC\`, and copy `.mp4`/`.mkv`/`.avi` videos into `KWID\VIDEO\`.
> - Run **`KWIDHOME.EXE`** straight from USB (safest), **OR** run **`INSTALL.EXE`** to copy the suite safely into `\Storage Card4\KWID\`.
> - To return to stock MediaNav (or completely uninstall `\Storage Card4\KWID\`), use **`Back to Stock`** in All Apps or run **`STOCK.EXE`**.

## What's New in v10.0 (Phase 4 — Full 5-State Offline Vector Maps!)

- **Complete `KVEC` v1 Offline Vector Map Engine (`MAP.EXE` v9.0, `48,128 B`):**
  - Covers **ALL 5 states in full `Z14–Z16` street + POI detail**: **Haryana (HR), Delhi (DL), Himachal Pradesh (HP), Rajasthan (RJ), and Punjab (PB)** — **`40.6 MB` uncompressed (`26.2 MB` zipped)**.
  - **Light Google-Maps-style theme:** warm-gray land, crisp white streets with thin casing, golden NH/SH highways, blue rivers & ponds, green parks, blue route line, red pin, blue GPS dot with heading arrow.
  - **Progressive zoom decluttering (`Z5–Z16`):** highways → city roads → streets → street names, highway shields (`NH9`, `NH48`, `NH148B`, `MDR107`), and POIs (fuel, hospital, pharmacy, shop, food, bank, school, station) with collision-free screen-space label placement that stays clear of buttons.
  - **Offline prefix search (`places.idx` — `91,042` places, `O(log N)` binary search):** instant lookup with fixed disjoint `ZXCVBNM` row.
  - **Offline turn-by-turn A* routing (`routes.krg` — `150,711` nodes, `385,654` edges):** verified real-world corridors (`Satrod→Hansi 16.6 km`, `Hisar→Delhi 179.0 km`, `Delhi→Jaipur 312.4 km`, `Chandigarh→Shimla 115.7 km`, `Amritsar→Ludhiana 150.4 km`), distance + ETA, top navigation banner with next maneuver & road name, GPS dot **route snapping (`<= 60 m`)**, **heading-up / north-up toggle**, auto-recenter, and **automatic off-route rerouting (`> 300 m`)**.
  - **Bounded memory & speed:** `2–7 ms` software render in host preview, LRU tile cache capped at `<= 12 MB` (`34–468 KB` typical), double-buffered offscreen DIB, zero idle repaint loop, `>= 56 px` resistive touch buttons.
  - **Reusable PC build pipeline:** [`tools/build_kvec_5states.py`](tools/build_kvec_5states.py) + step-by-step [`docs/MAP_BUILD_GUIDE.md`](docs/MAP_BUILD_GUIDE.md) to regenerate from Geofabrik `.osm.pbf` extracts anytime.

## What's New in v9.0 (Phases 3, 1, 2 & 5)

- **Phase 3 — Single Audio-Session Lifecycle & Recovery (`KWIDHOME.EXE`, `PLAYER.EXE`, `VIDEO.EXE`, `AUDIOTST.EXE`, `STOCK.EXE`):**
  - Added shared [`apps/common/audio_session.h`](apps/common/audio_session.h) with single-instance guards and `WM_APP+1` (`0x8001`) release handoff so two apps never fight over `DEV 0` (`wavedev2_i2s.dll`).
  - `PLAYER.EXE` releases `waveOut` cleanly on `WM_ACTIVATE` (inactive) / `WM_CLOSE` / `WM_ENDSESSION` / `WM_DESTROY`, reacquires + restores volume on resume, and **auto-recovers from dead/stalled devices** (checks every `waveOutWrite` `MMRESULT` + 2.5 s `WHDR_DONE` watchdog).
  - Timestamped, 128 KB-capped diagnostics written to `\MD\AUDIO_LOG.TXT`; `AUDIOTST.EXE` dumps pre-set `waveOutGetVolume`, `mixerGetNumDevs`, and all shell/player windows.
- **Phase 1 — Video Browser v2.0 + DirectShow Hardware Probe (`VIDEO.EXE`, `PROBE.EXE`, `docs/VIDEO_PROFILE.md`):**
  - Enlarged all touch targets to **`>= 56 px`** height, enforced clean audio handoff to `SnurkPlayer.exe`, added read-only `quartz.dll` (DirectShow) detection logged to `\MD\VIDEO_LOG.TXT`.
  - Extended **`PROBE.EXE`** (read-only) to inspect `quartz.dll`, `ddraw.dll`, `ole32.dll`, `msacm32.dll`, WMV/MPEG-4 codec DLLs, and `wavedev2_i2s*` DLLs.
- **Phase 2 — Smooth Audio-Clock Seek Bar + Worker Thread + Visualizer Fix (`PLAYER.EXE` v4.0):**
  - Moved USB `ReadFile` + Helix `MP3Decode` + `waveOutWrite` onto a dedicated background thread (`CreateThread` + `CRITICAL_SECTION`) — UI stays instant.
  - Seek bar uses `waveOutGetPosition` (`TIME_BYTES`) at `0..1000` precision + smooth interpolation, **dirty-rect double-buffered repaints ONLY** (no full-screen loop!). Dragging previews cleanly with zero `waveOutReset` storm.
  - Fixed post-seek visualizer freeze: flushes PCM ring buffer + peak decay + generation counter **and** resets Helix decoder pool cleanly on every seek (added frosted **`-10s`** / **`+10s`** buttons).
- **Phase 5 — `Back to Stock` Tile (`KWIDHOME.EXE`):**
  - Replaced the **`Desktop / WinCE`** tile in All Apps with a glossy indigo **`Back to Stock / MediaNav UI`** tile that releases all KWID audio apps first and cleanly restores Renault's `AppMain.exe`.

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

| Real Road Route → Hansi (`MAP.EXE` v9) | Real Road Route → New Delhi (`MAP.EXE` v9) |
|---|---|
| ![Route Hansi](docs/images/map_route.png) | ![Route Delhi](docs/images/map_route_delhi.png) |

| Hisar Z14 Streets & POIs (`KVEC` v1) | New Delhi Z14 Streets & POIs (`KVEC` v1) |
|---|---|
| ![Hisar Z14](docs/images/map_hisar14.png) | ![Delhi Z14](docs/images/map_delhi14.png) |

| Offline Search (`places.idx`, 91,042 places) | Glass Music Player Backdrop (`PLAYER.EXE`) |
|---|---|
| ![Search](docs/images/map_search.png) | ![Player Dark](docs/images/player.png) |

## Checksums (SHA-256)

| File | Size | SHA-256 |
|---|---|---|
| `KWIDHOME.EXE` | 24,064 B | `eaa2ec7b44827ed30fe1a105e363523e2b8cbccb8acd6a472f6962ccf61754a6` |
| `PLAYER.EXE` | 98,304 B | `d19058d6c03e2d642d6ce416ded55d20c3d7e3cd68779ba2b27da737230c4aa3` |
| `VIDEO.EXE` | 17,920 B | `8ebec58770efeac2b7d838defe9c2a2c62f177febc148de377a68c6672f98f09` |
| `SnurkPlayer.exe` | 2,767,872 B | `71f59c2a87812729d4dade1e0bafcbda8f38c3ae9fc818c231fc8c3f76986690` |
| `MAP.EXE` (v9.0) | 48,128 B | `970958b568da73d00dda871fc0ad7fc6d6ae7ab72400009560e8982c9f08f42f` |
| `INSTALL.EXE` | 17,408 B | `1df6be8f1e50f28b13ee87c954f62730aabd219de6b5437db0cc745551071cbe` |
| `STOCK.EXE` | 9,216 B | `ca27480431629c13a40e25b0ae7c6ce586a474a4e4096a6a5b849caee510a78f` |
| `AUDIOTST.EXE` | 16,896 B | `a5c8acc73d20ca190cb55c44e67754bbddc1cbd3c05547bb4a59606d6d1de5f2` |
| `HELLO.EXE` | 3,584 B | `8ac0640d5b95852d1b7f64c20e298a47461090d09c010fdb408af84941e9504f` |
| `PROBE.EXE` | 9,728 B | `e39723cadea6e1cb868d8e2e0a3bb3c1720365f81bd2f7140b720cd08e5c36a0` |
| `KWID/MAP/map_5states.kvec` (Release) | 32,986,054 B | `fdfce3fdb17057174e7e0b22de321a26ae666f3ff09967d7398d71ac7e3eed97` |
| `KWID/MAP/places.idx` (Release) | 2,394,737 B | `61baa796f8e4ac0e80d07ec9b5b867715dca2944ec03c41d4be7f65b0beb1204` |
| `KWID/MAP/routes.krg` (Release) | 7,113,926 B | `cb5719925bccecf9b7c4920b1bfb8c8815383637e2b08342c8a0684354912d45` |
| `kwid-usb-pack-v10.0.zip` (Release) | 31,166,225 B | `1f3595514923799033deeef8a845cb693292d6ac0f753606af1ab1c9716eb0ac` |
| `kwid-map-5states-v10.0.zip` (Release) | 27,489,818 B | `92cadab0d9a490dcfa56b7904b663a66420ea74f4efa4b019a398665ca499342` |
| `kwid-usb-pack.zip` (core only) | 3,676,429 B | `75ef8748ac913d26e9f833d0d334aaf2181d1a8f74a5b3d96f9d1b23114cfa1f` |

## Honest Hardware Limits (`LAN5200WR2` WinCE 6.0)
- **Touchscreen gestures:** The `LAN5200WR2` uses a **4-wire single-touch resistive screen** — hardware pinch-to-zoom and two-finger rotate are physically impossible. Use 1-finger drag, double-tap zoom-in, `Zoom -/+`, and `Pin` → `GO`.
- **Video playback speed & `SnurkPlayer` UI:** Single-core ~500 MHz MIPS32 `Au1320` has **no hardware H.264 decoder** — convert videos to `400×240` H.264 Baseline (no B-frames/CABAC) with `tools/convert_video_for_kwid.py` (or `.bat`) for smooth playback. `SnurkPlayer v0.3.0`'s on-screen controls come from its upstream `400×80` bitmap panel (`src/controls.h`).
- **Original Renault/iGO maps (`\Storage Card4\NNG\`):** Encrypted/proprietary `.fbl` vector format licensed exclusively to `NNGNAVI.EXE` — cannot be loaded inside `MAP.EXE`. Tap **Stock Nav** inside `MAP.EXE` to return to the real stock Renault navigator.
- **Audio amplifier mux:** `DEV 0` (`wavedev2_i2s.dll`, 48 kHz) opens and writes PCM cleanly, and `mixerGetNumDevs=0`, while LG's closed `MicomManager.exe` / `AppMain.exe` owns the physical speaker amplifier mute/source switch.
- **FM Radio & Phone / BT:** Owned by LG's closed `AppMain.exe` / `Blue.exe` / `MicomManager.exe`; those tiles launch the real stock Renault apps.
- **No `AppMain.exe` / `NK.BIN` overwrite:** Intentionally kept non-destructive to eliminate brick risk.
- **USB phone screen mirroring / CarPlay / Android Auto:** Physically unsupported on `LAN5200WR2`'s USB-Host-only WinCE 6 hardware.
