# kwid-wince-mod (v6.1)

Custom **Windows CE 6.0 (MIPS32 little-endian)** cockpit UI suite for the **Renault Kwid 1.0 RXT White (`LAN5200WR2`, FW `9.1.3`)**, inspired by [`Suoliman/WindowsCE-car-mod`](https://github.com/Suoliman/WindowsCE-car-mod).

> **Safety first:** Runs entirely from a FAT32 USB stick (`\MD\`) — never touches `\Windows`, `NK.BIN`, or stock Renault files. Every full-screen app checks `RVC WND` every 80–100 ms and hides immediately when shifting into reverse.

## Download Ready-to-Use USB Pack

**[Download `kwid-usb-pack.zip` (6.0 MB)](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/kwid-usb-pack.zip)**

> **Upgrading from an older version?** Delete the old `KWID\` folder on your FAT32 USB stick first, then extract `kwid-usb-pack.zip` directly to the **root** of the USB stick and copy your `.mp3` songs into `KWID\MUSIC\`. (If upgrading from `v6.0`, you can also just overwrite `MAP.EXE` and `KWID\spin_*.raw`.)

## What's New in v6.1

- **Seamless 360° Real-Photo White Kwid Turntable (`KWID/spin_*.raw`)** — Eliminated the rectangular border seam around the partial-blit region (`x=0..482, y=54..350`) with an identical exposure-matched studio backdrop across all 10 angles (`max_diff = 0` on perimeter in both Dark and Light mode), fixed the Light Mode vertical alpha seam, added clearance so side-profile bumpers never clip, toned the Dark Mode studio curve to melt smoothly into graphite-bronze, and 4× supersampled the turntable arc dots. Zero UI layout changes.
- **Fixed `MAP.EXE` Bottom Keyboard Row (`ZXCVBNM`)** — Scoped the right-hand `SPC / DEL / ENTER` row-3 handler to `x >= 536` so taps on `Z..M` (`x = 46..530`) register properly.

## What's New in v6.0

- **CarPlay / MBUX-Grade Apps Drawer (`KWIDHOME.EXE`)** — Replaced the boxy neon-bordered grid with a full-bleed deeply blurred atmospheric canvas, circular frosted `×` close button, and **6 sculpted glossy gradient squircle icons** with colored ambient shadows (`Music`, `Maps`, `FM Radio`, `Phone & BT`, `Files`, `Desktop`).
- **50× Faster 360° Real-Photo White Kwid Turntable (`KWIDHOME.EXE`)** — Replaced byte-by-byte `memcpy` with 4×-unrolled 32-bit word copy and switched live drag rotation to **partial car-viewport `BitBlt`** (`482×296`, zero clock re-rasterization while spinning). Also added subtle turntable arc dots under the tires and whisper-thin glass borders.
- **REAL Offline Road-Network Routing (`MAP.EXE` + `roads.pak`)** — Built a real OSRM-backed offline road graph (**44 nodes, 65 highway & local road corridors, 9.4 KB** — `NH-9`, `MDR-108`, `NH148B`, `SH12`, `NH-52`, `NH-44`) with on-device integer **Dijkstra shortest-path routing**. Draws glowing curved road-following routes (no longer a straight line!), shows real road distance, ETA, and highway names (e.g., `Via NH9 > MDR108`).
- **Crisp Apple Maps Dark Tile Palette (`tiles.pak`)** — Replaced the harsh neon electric-blue wash with matte charcoal-slate land, soft teal water, warm amber-gold National Highways, and sharp white road labels (154 tiles, `Z5` All India → `Z14` Hisar city streets).
- **Fixed Search Modal (`MAP.EXE`)** — Completely hides background speed/GPS/zoom HUD while searching (zero overlap!), adds prominent emerald **`GO`** and **`ENTER`** buttons, and auto-frames + zooms cleanly to fit both your car and destination.
- **Polished Glass Music Player (`PLAYER.EXE`)** — Pre-blurred frosted glass stage, rounded album art, glowing circular gradient hero Play/Pause button, lush rounded gradient 18-bar equalizer, full Dark/Light text contrast sync, and **includes the `v5.1` 32-byte `g_pcm`/`g_wh` alignment fix** for WinCE `waveOutPrepareHeader` error `11` (`MMSYSERR_INVALPARAM`). Auto-hides the diagnostic line once audio plays cleanly.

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
| `KWIDHOME.EXE` | 17,408 B | `66dc422d760666ab43bb3dc14d6068b5e44c1ba18ea90acc169fbada0e70abd1` |
| `PLAYER.EXE` | 85,504 B | `4fcc22392f18a2aacd3cad1d72a06b15d0469f8927c7d38f377b35111c05f816` |
| `MAP.EXE` | 50,176 B | `bd5e07b7048686de55cf342236654013bedf05513a7ef15d84c89d03a9a45926` |
| `AUDIOTST.EXE` | 15,360 B | `30797369f58163dfe0e1a38b4a47367a1cd91ecb535c9af304f7d57204e995c1` |
| `HELLO.EXE` | 3,584 B | `8ac0640d5b95852d1b7f64c20e298a47461090d09c010fdb408af84941e9504f` |
| `PROBE.EXE` | 8,192 B | `79062249ee7498c7cde3ffabc1aaec72a482ae8bf516b124ac1d7212d1c5f4e5` |
| `kwid-usb-pack.zip` | 6,239,167 B | `ed09214005983721eedf763504e1993953b03ef5a4ba31c37b471264f8639b0d` |

## Honest Hardware Limits (`LAN5200WR2` WinCE 6.0)
- **Offline map tiles & road routing:** This unit has no Wi-Fi/4G, so map tiles (`tiles.pak`) and the road graph (`roads.pak`) are pre-cached offline (not live streaming Google Maps). Routes outside the Haryana/North India highway graph show direct bearing & distance.
- **FM Radio & Phone / BT:** Owned by LG's closed `AppMain.exe` / `Blue.exe` / `MicomManager.exe`; those tiles launch the real stock Renault apps.
- **USB phone screen mirroring / CarPlay / Android Auto:** Physically unsupported on `LAN5200WR2`'s USB-Host-only WinCE 6 hardware.
