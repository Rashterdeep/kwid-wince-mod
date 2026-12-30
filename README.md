# kwid-wince-mod (v11.2)

Custom **Windows CE 6.0 (MIPS32 little-endian)** cockpit UI suite for the **Renault Kwid 1.0 RXT White (`LAN5200WR2`, FW `9.1.3`)**, inspired by [`Suoliman/WindowsCE-car-mod`](https://github.com/Suoliman/WindowsCE-car-mod).

> **Hardware verified via `PROBE_LOG.TXT`:** **MIPS32 LE** (`Au1320`, 1-core, ~500 MHz), **233 MB RAM** (~203 MB free), WinCE 6.0, `800×480` 4-wire single-touch resistive screen.
> **Safety first:** Runs from FAT32 USB (`\MD\`) or safely from **`\Storage Card4\KWID\`** (~63 MB of 1.8 GB free) — **never touches `\Storage Card\`, `NK.BIN`, `AppMain.exe`, or `NNGNAVI.EXE`.** Every full-screen app (plus floating pills/bars) checks `RVC WND` every 100 ms and hides immediately when shifting into reverse.

## Download Ready-to-Use USB Pack (`v11.2`)

- **Complete USB Pack (All EXEs + UI Assets + Full 5-State Offline Maps + `KRG2` Routing):**
  **[Download `kwid-usb-pack.zip` (31.3 MB)](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/kwid-usb-pack.zip)**
- **Standalone `INSTALL.EXE` v2.0 (Safe internal installer — `\Storage Card4\KWID\`):**
  **[Download `INSTALL.EXE` (15.5 KB)](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/INSTALL.EXE)**
- **Standalone `VIDEO.EXE` v3.2 (quick fix — replace only this EXE on USB):**
  **[Download `VIDEO.EXE` (21 KB)](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/VIDEO.EXE)**
- **Standalone `MAP.EXE` v9.1:**
  **[Download `MAP.EXE` (49 KB)](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/MAP.EXE)**

> **Quick install ([full guide](docs/INSTALL_GUIDE.md)):** Delete the old `KWID\` folder on your FAT32 USB stick, extract **`kwid-usb-pack.zip`** directly to the **root** of the USB stick, copy `.mp3` songs into `KWID\MUSIC\`, and copy converted videos into `KWID\VIDEO\`.
> - Run **`INSTALL.EXE`** (v2.0) to copy cleanly into **`\Storage Card4\KWID\`** (`64 MB` of `1,849 MB` free; skips `MUSIC`/`VIDEO` and legacy `.pak` files; stock OS untouched), **OR** run **`KWIDHOME.EXE`** straight from USB.
> - **Two-way UI switcher:** Tap **`Back to Stock`** in All Apps → raises Renault MediaNav **and** floats a small **`KWID UI`** pill at the top center (auto-hidden when reversing) so you can jump **back to custom UI in 1 tap** without modifying `AppMain.exe`.
> - **1-tap Revert / Uninstall:** Tap **`UNINSTALL / BACK TO STOCK`** in `INSTALL.EXE` (or run **`STOCK.EXE`** directly) to delete ONLY `\Storage Card4\KWID\` and restore pure stock MediaNav.

## What's New in v11.2 (Video Playback Regression Fix!)

- **Fixed `VIDEO.EXE` v3.2 closing `SnurkPlayer.exe` immediately on launch:**
  - Root cause found in upstream `SnurkPlayer/src/controls.h:214`: `if (GetForegroundWindow() != window) ui.quit = 1;`.
  - In `v11.0`/`v11.1`, the floating top bar (`KwidVidBarV1`) called `ShowWindow(..., SW_SHOW)` + `SetWindowPos` without `SWP_NOACTIVATE` every `100 ms`, stealing foreground focus and immediately quitting `SnurkPlayer`.
  - Fix: deferred bar show (`1500 ms`, non-blocking), leaves `VIDEO.EXE` behind `SnurkPlayer` (matching `v10.0`), uses `SWP_NOACTIVATE | SWP_SHOWWINDOW` + `SW_SHOWNA` + `WM_MOUSEACTIVATE → MA_NOACTIVATE`, and adds an **auto-safe fallback** that disables the bar and automatically relaunches with zero overlay if WinCE 6.0 still causes `SnurkPlayer` to exit within `2 s` of showing the bar.
  - Added detailed diagnostics to `\MD\VIDEO_LOG.TXT` (`VIDEO_LAUNCH_FILE`, `VIDEO_SNURK_EXIT_CODE`, `VIDEO_LAUNCH_ELAPSED_MS`, `VIDEO_BAR_CONFLICT_FALLBACK`, `VIDEO_SNURK_DIED_BEFORE_BAR`).

## What's New in v11.0 (Fixes from Real Car Logs!)

- **Fixed Map Routing Accuracy (`routes.krg` → `KRG2`, `MAP.EXE` v9.1):**
  - Replaced `0.1 km` (`100 m` minimum!) edge rounding with **1-meter precision (`u16 dist_m`)** so A\* no longer penalizes real multi-intersection highways (saved `7.5 km` bogus detour on `Hisar→Delhi` and `15.5 km` on `Delhi→Jaipur`).
  - Added true **`oneway=yes/1/true`, `junction=roundabout`, and `oneway=-1`** direction support + curve-bend preservation (`260,345` nodes, `498,463` directed edges, `9.75 MB`).
  - Fixed `ibearing_deg` `cos(28.5°)` scaling, added exact **point-to-segment snapping**, filtered `< 25 m` median stubs, stopped showing destination name on intermediate turns, and formatted `>= 1000 m` turns as `X.X km ahead`.
- **Upgraded `VIDEO.EXE` v3.0 — Modern Cinema Hub + Live `PREV` / `NEXT` Overlay Bar:**
  - Sleek obsidian-indigo UI with large **`|<< PREV`**, **`PLAY >`**, and **`NEXT >>|`** buttons + playlist counter.
  - Shows a **floating top overlay bar (`KwidVidBarV1`, `800×46`)** above `SnurkPlayer.exe` with **`< LIST` | `filename (i/N)` | `|<< PREV` | `NEXT >>|`** (auto-hides on `RVC WND` reverse camera!).
  - Tuned [convert_video_for_kwid.py](tools/convert_video_for_kwid.py) default to **`320×192 @ 15 fps` H.264 Baseline** (matching `SnurkPlayer v0.3.0`'s own recommendation for this codec-less 500 MHz MIPS32 CPU; optional `--400p` for `400×240 @ 12 fps`).
- **2-Way `Back to Stock` ↔ `KWID UI` Return Pill (`KWIDHOME.EXE` + `STOCK.EXE`):**
  - Tapping **`Back to Stock`** keeps a tiny always-on-top **`KWID UI`** pill at the top center (auto-hidden when reversing) so you can toggle between Stock MediaNav and `KWIDHOME.EXE` in **1 tap** with zero firmware edits.
  - **`STOCK.EXE`** cleanly closes the pill/video bar and provides **`UNINSTALL + BACK TO STOCK`** to remove `\Storage Card4\KWID\`.
- **Verified Audio Root Cause (`AUDIO_LOG.TXT` + `PROBE_LOG.TXT`):**
  - `PLAYER.EXE` decodes loudly and writes cleanly (`waveOutOpen dev0=0`, `write_rc=0`, `pcm_peak=24226`, `post_vol=0xD998D998`). Silence occurs because **`MicomManager.exe`** (`COM2:` 300k baud, `mixerGetNumDevs=0`) mutes the physical speaker amp when running from WinCE Desktop without an active stock MediaNav audio source. See **Honest Hardware Limits** below for the safe workaround.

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
| `KWIDHOME.EXE` (v11.3) | 23,040 B | `21db5607131df19aaadbf8abd357b1b9ec28490e1aba735f2c5d320f47e5636a` |
| `PLAYER.EXE` (v4.1) | 98,816 B | `1fd63724c6498d6a6c997f91b815177e0f05fea968c8bae0665357b927966028` |
| `VIDEO.EXE` (v3.2) | 21,504 B | `2d3265906e63ad7d67baa8e46a994e950aca7aa8dd882c8ea48a751735129a0f` |
| `SnurkPlayer.exe` | 2,767,872 B | `71f59c2a87812729d4dade1e0bafcbda8f38c3ae9fc818c231fc8c3f76986690` |
| `MAP.EXE` (v9.1) | 50,176 B | `e34ef2da2e672d3e9631566d7737a7613d1c075a6cee537e10e94d096f25733e` |
| `INSTALL.EXE` (v2.0) | 15,872 B | `0a1677bdb1bd836488d908ddb963f803c198f955db3706928a32720d1d53da6f` |
| `STOCK.EXE` (v1.1) | 9,728 B | `1676c4ecc800d5603c2a6399c71b308d03b5da3d3d840115795ebca3659b214d` |
| `AUDIOTST.EXE` | 16,896 B | `a5c8acc73d20ca190cb55c44e67754bbddc1cbd3c05547bb4a59606d6d1de5f2` |
| `HELLO.EXE` | 3,584 B | `8ac0640d5b95852d1b7f64c20e298a47461090d09c010fdb408af84941e9504f` |
| `KWIDBOOT.EXE` (v2.1 NNGNAVI wrapper) | 13,824 B | `3b507ce85b4346139136a4bba5f8bf513f2331db59026e63c8c09e4f2c1a7833` |
| `PROBE.EXE` (v2.0 Phase 0) | 17,920 B | `39e8b34a7d36ac9e6029aea63b974d47462556c7b52f9c9c037bbb2752619d30` |
| `BACKUP.EXE` (v1.0 Phase 0) | 16,384 B | `8de913c32b6d60e34a2c7e56418f77ed0233484057c9aa46afd7a48c4edf9b33` |
| `KWID/MAP/map_5states.kvec` (in zip) | 32,986,054 B | `fdfce3fdb17057174e7e0b22de321a26ae666f3ff09967d7398d71ac7e3eed97` |
| `KWID/MAP/places.idx` (in zip) | 2,394,737 B | `61baa796f8e4ac0e80d07ec9b5b867715dca2944ec03c41d4be7f65b0beb1204` |
| `KWID/MAP/routes.krg` (`KRG2`, in zip) | 10,221,778 B | `8fdb851dd90d515c38d80faff9788979ad20987c85e22c53aa6687c3590d7644` |
| `kwid-usb-pack.zip` (complete v11.3) | 32,863,156 B | `05c36a8f065654551574b8d17a8bc14fcf7015abf9f92ca047a3c72f7e672628` |

## Honest Hardware Limits (`LAN5200WR2` WinCE 6.0)
- **Touchscreen gestures:** The `LAN5200WR2` uses a **4-wire single-touch resistive screen** — hardware pinch-to-zoom and two-finger rotate are physically impossible. Use 1-finger drag, double-tap zoom-in, `Zoom -/+`, and `Pin` → `GO`.
- **Video playback speed & `SnurkPlayer` UI:** Single-core ~500 MHz MIPS32 `Au1320` has **no hardware H.264 decoder** — convert videos to `400×240` H.264 Baseline (no B-frames/CABAC) with `tools/convert_video_for_kwid.py` (or `.bat`) for smooth playback. `SnurkPlayer v0.3.0`'s on-screen controls come from its upstream `400×80` bitmap panel (`src/controls.h`).
- **Original Renault/iGO maps (`\Storage Card4\NNG\`):** Encrypted/proprietary `.fbl` vector format licensed exclusively to `NNGNAVI.EXE` — cannot be loaded inside `MAP.EXE`. Tap **Stock Nav** inside `MAP.EXE` to return to the real stock Renault navigator.
- **Audio amplifier mux:** `DEV 0` (`wavedev2_i2s.dll`, 48 kHz) opens and writes PCM cleanly, and `mixerGetNumDevs=0`, while LG's closed `MicomManager.exe` / `AppMain.exe` owns the physical speaker amplifier mute/source switch.
- **FM Radio & Phone / BT:** Owned by LG's closed `AppMain.exe` / `Blue.exe` / `MicomManager.exe`; those tiles launch the real stock Renault apps.
- **No `AppMain.exe` / `NK.BIN` overwrite:** Intentionally kept non-destructive to eliminate brick risk.
- **USB phone screen mirroring / CarPlay / Android Auto:** Physically unsupported on `LAN5200WR2`'s USB-Host-only WinCE 6 hardware.
