# kwid-wince-mod (v3.0)

Custom **Windows CE 6.0 (MIPS32 little-endian)** cockpit UI suite built natively for the **Renault Kwid MediaNav Evolution (`LAN5200WR2`, FW `9.1.3`)**, inspired by [`Suoliman/WindowsCE-car-mod`](https://github.com/Suoliman/WindowsCE-car-mod).

> **Safety first:** Everything runs **from a FAT32 USB stick (`\MD\`)** — nothing modifies `\Windows`, `NK.BIN`, or stock Renault files. Every full-screen app checks `RVC WND` every 50–100 ms and hides immediately when shifting into reverse.

## Download Ready-to-Use USB Pack

**[Download `kwid-usb-pack.zip` (5.9 MB)](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/kwid-usb-pack.zip)**

Extract the contents directly to the **root** of a FAT32 USB drive:
- `mcmtest_activate_4nng.ini` (0-byte unlock file for WinCE desktop access)
- `KWIDHOME.EXE`, `CAR3D.EXE`, `PLAYER.EXE`, `MAP.EXE`, `HELLO.EXE`, `PROBE.EXE`
- `KWID\` (`home_bg.raw`, `player_bg.raw`, `art.raw`, `home.ini`, `MUSIC\`, `MAP\tiles.pak`)

## What's New in v3.0 (Built From Real In-Car Testing)

1. **Zero Flicker Across Every App** — All pixel graphics, overlays, and WinCE GDI `DrawTextW` text are rendered into an offscreen DIB backbuffer (`g_memdc`) and presented with one atomic `BitBlt` (`WM_ERASEBKGND` returns `1`).
2. **Real-Time Interactive 3D Renault Kwid (`CAR3D.EXE`)** — Replaced the old 4-photo slideshow with a true **fixed-point software 3D engine** (`1,927` vertices, `1,794` triangles, 16-bit Z-buffer, metallic + glass specular lighting). Drag 360° with inertia momentum, tap 5 paint swatches (Bronze, Blue, Red, Silver, White), toggle LED DRLs/headlights & taillights, toggle wireframe blueprint mode, auto-spin, and zoom `-/+`.
3. **Real MP3 + WAV Music Player (`PLAYER.EXE`)** — Embedded **Helix fixed-point MP3 decoder** (`apps/player/libhelix-mp3`, RPSL/RCSL license included) alongside PCM `.WAV` streaming. Recursively scans `\MD\KWID\MUSIC`, `\MD\MUSIC`, and `\MD\` (depth 2). Working Play/Pause, Prev/Next, **tap/drag Seek bar**, Volume `-/+`, Shuffle, interactive **Playlist queue drawer**, audio-reactive 18-bar visualizer, and automatic error logging to `\MD\AUDIO_LOG.TXT` if audio routing fails.
4. **Real Multi-Zoom Dark-Mode Navigation Map (`MAP.EXE`)** — Replaced the static cartoon India outline with **107 real ArcGIS World Street Map tiles** graded into a midnight-blue + cyan-highway night navigation theme (`dist/KWID/MAP/tiles.pak`). Four zoom levels (`Z5` All India → `Z7` North India → `Z10` Delhi NCR → `Z12` Street View centered on Delhi/NCR where `COM4:` locked 9 satellites), exact Mercator projection, live directional heading arrow, breadcrumb trail, live drag-to-pan, and `FOLLOW` lock.
5. **Fixed Home Screen (`KWIDHOME.EXE`)** — Fixed the Apps Drawer overlap bug, fixed `Apps & Controls` (`DT_NOPREFIX`), fixed UTF-8 `·` mojibake, removed fake hardcoded `0:42 / 3:18` progress text, and synced the Now Playing bar from `\MD\KWID\nowplaying.txt`.

## Preview Renders

| Real-Time 3D Kwid (`CAR3D.EXE`) | Wireframe Mode |
|---|---|
| ![3D Kwid](docs/images/car3d.png) | ![Wireframe](docs/images/car3d_wire.png) |

| Real MP3/WAV Player (`PLAYER.EXE`) | Dark-Mode Street Map Z12 (`MAP.EXE`) |
|---|---|
| ![Music Player](docs/images/player.png) | ![Map Z12](docs/images/map.png) |

| Delhi NCR Regional Map Z10 (`MAP.EXE`) |
|---|
| ![Map Z10](docs/images/map_z10.png) |

## Checksums (SHA-256)

| File | Size | SHA-256 |
|---|---|---|
| `KWIDHOME.EXE` | 45,056 B | `9e25ddcc8cb057f5d9fd38e3b40ddef009e6daa71ee9ecc7bd99d576ce226ff5` |
| `CAR3D.EXE` | 44,032 B | `d65e79c977b03080aef5875978cb1ba0b49831da65b75087b43afec5584a6dda` |
| `PLAYER.EXE` | 92,672 B | `c62c2657dd0613a89f23f2ea3ea92ab8320196cf51fc63ca97ecda15f3f11dd2` |
| `MAP.EXE` | 23,552 B | `22df1f5ed1f02224cf80e21a300f02252e015de67cb0f6d10f7546cef002b415` |
| `HELLO.EXE` | 3,584 B | `8ac0640d5b95852d1b7f64c20e298a47461090d09c010fdb408af84941e9504f` |
| `PROBE.EXE` | 8,192 B | `79062249ee7498c7cde3ffabc1aaec72a482ae8bf516b124ac1d7212d1c5f4e5` |
| `kwid-usb-pack.zip` | 6,110,112 B | `584ebb42ba43e059143441c691f4de8c999d8bfbb3665453e0ba8235636e7070` |

## Hardware & Build Target

- Unit: LG `LAN5200WR2` (`FW 9.1.3`, `WinCE 6.0`, MIPS32 LE R4000 / Au1320, 239 MB RAM, `800×480`)
- Verified on car: `HELLO.EXE`, `PROBE.EXE`, `COM4:` GPS (9-satellite lock over Delhi/NCR)
- Custom PE32 toolchain: `tools/mkpe_mips.py` (`clang-18`, `ld.lld-18`, zero `$gp` refs, zero undefined symbols)
- License note: `apps/player/libhelix-mp3/` retains its upstream RealNetworks RPSL/RCSL licenses (`LICENSE.txt`, `RPSL.txt`, `RCSL.txt`). Map tiles generated from ArcGIS World Street Map (personal offline demo).
