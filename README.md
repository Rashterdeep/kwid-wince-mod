# kwid-wince-mod (v6.2)

Custom **Windows CE 6.0 (MIPS32 little-endian)** cockpit UI suite for the **Renault Kwid 1.0 RXT White (`LAN5200WR2`, FW `9.1.3`)**, inspired by [`Suoliman/WindowsCE-car-mod`](https://github.com/Suoliman/WindowsCE-car-mod).

> **Safety first:** Runs entirely from a FAT32 USB stick (`\MD\`) — never touches `\Windows`, `NK.BIN`, or stock Renault files. Every full-screen app checks `RVC WND` every 80–100 ms and hides immediately when shifting into reverse.

## Download Ready-to-Use USB Pack

**[Download `kwid-usb-pack.zip` (6.0 MB)](https://raw.githubusercontent.com/Rashterdeep/kwid-wince-mod/main/dist/kwid-usb-pack.zip)**

> **Upgrading from `v6.1`?** Just replace `KWIDHOME.EXE` and `PLAYER.EXE` on your FAT32 USB stick. From older versions, extract the full zip to the root of the USB stick (delete old `KWID\` first and copy your `.mp3` songs into `KWID\MUSIC\`).

## What's New in v6.2

- **Live GPS Dashboard Card (`KWIDHOME.EXE`)** — Replaced the static car/location/WinCE/theme text inside the right glass card with a real **Speedometer (`km/h` from `COM4:`)**, **satellite lock count (`GPS: 9 Sats`)**, **compass heading + session Trip odometer (tap card to reset)**, and **live USB free space (`GetDiskFreeSpaceExW` on `\MD\`)**. Opens/closes `COM4:` non-blocking per poll and automatically yields while `MAP.EXE` is open.
- **Primary I2S Device Priority (`PLAYER.EXE`)** — Reordered `waveOutOpen` to open **`DEV 0`** (`wavedev2_i2s.dll`, MediaNav's native 48 kHz speaker driver) first before falling back to `WAVE_MAPPER` / `DEV 1` (`wavedev2_i2s2.dll`, 8 kHz mono BT HFP channel). Keeps `g_pcm` / `g_wh` 32-byte aligned (`mod32=0`).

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
| `KWIDHOME.EXE` | 22,016 B | `1a7cd3a580175d7d08df3ffcb1a397a21b145474e754763415d7297e4284d3c5` |
| `PLAYER.EXE` | 85,504 B | `82ac4d245b0db7ccb1cbb6c0add0c0dc9cb75fdaab2c2f5dd3ea070dd14a764d` |
| `MAP.EXE` | 50,176 B | `bd5e07b7048686de55cf342236654013bedf05513a7ef15d84c89d03a9a45926` |
| `AUDIOTST.EXE` | 15,360 B | `30797369f58163dfe0e1a38b4a47367a1cd91ecb535c9af304f7d57204e995c1` |
| `HELLO.EXE` | 3,584 B | `8ac0640d5b95852d1b7f64c20e298a47461090d09c010fdb408af84941e9504f` |
| `PROBE.EXE` | 8,192 B | `79062249ee7498c7cde3ffabc1aaec72a482ae8bf516b124ac1d7212d1c5f4e5` |
| `kwid-usb-pack.zip` | 6,241,730 B | `89ed0cd6dbb155e2f4a810ae9a167b24ccaf9f1f9f8cacef9b651640e02e76cb` |

## Honest Hardware Limits (`LAN5200WR2` WinCE 6.0)
- **Offline map tiles & road routing:** This unit has no Wi-Fi/4G, so map tiles (`tiles.pak`) and the road graph (`roads.pak`) are pre-cached offline (not live streaming Google Maps). Routes outside the Haryana/North India highway graph show direct bearing & distance.
- **FM Radio & Phone / BT:** Owned by LG's closed `AppMain.exe` / `Blue.exe` / `MicomManager.exe`; those tiles launch the real stock Renault apps.
- **USB phone screen mirroring / CarPlay / Android Auto:** Physically unsupported on `LAN5200WR2`'s USB-Host-only WinCE 6 hardware.
