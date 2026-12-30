# Video Playback Profile — Renault Kwid MediaNav (`LAN5200WR2`)

## Actual Hardware (Verified via `PROBE_LOG.TXT`)
- **CPU:** **MIPS32 little-endian** (`Au1320`, single-core, ~500 MHz) — *not* ARM 667 MHz
- **RAM:** **233 MB total** (~203 MB free at boot) — *not* 512 MB
- **OS:** Windows CE 6.0, `800×480` 4-wire single-touch resistive screen
- **Video hardware decode:** **None confirmed** (run updated `PROBE.EXE` to check if `quartz.dll` / DirectDraw / WMV codecs exist in FW `9.1.3`).

## Why `SnurkPlayer v0.3.0` Was ~5 FPS With Retro Controls
1. **CPU-bound software decode:** A 360p ~980 kbps H.264 MP4 (`26 MB` for 3:42) saturates software decoding + scaling on a single-core 500 MHz MIPS32 CPU with no hardware H.264 block.
2. **Retro bitmap overlay:** `SnurkPlayer v0.3.0` draws its controls into a hardcoded `400×80` RGB24 bitmap doubled to `800×160` (`src/controls.h`) using a 5×7 pixel font.

## Recommended Video Profiles (Convert on PC First)

| Target | Resolution | Codec | Settings | Expected Feel (SW decode) |
| --- | --- | --- | --- | --- |
| **Smooth (Recommended)** | `400×240` | H.264 Constrained Baseline (L2.1) | `24 fps`, `380 kbps`, `-bf 0 -coder 0 -refs 1`, `48 kHz` AAC-LC `96 kbps` | Smooth & responsive (~20–24 fps) |
| **Balanced (Test)** | `480×272` | MPEG-4 ASP (`libxvid`/`mpeg4`) or H.264 Baseline | `24 fps`, `500 kbps`, `-bf 0`, `48 kHz` AAC-LC `96 kbps` | Moderate CPU; may drop frames on fast action |
| **Unconverted 360p/720p** | `640×360+` | H.264 Main/High w/ CABAC & B-frames | 900+ kbps | Slideshow (~5 fps) in software decode |

Use [`tools/convert_video_for_kwid.py`](../tools/convert_video_for_kwid.py) or drag-and-drop any video onto [`tools/convert_video_for_kwid.bat`](../tools/convert_video_for_kwid.bat) on Windows, then copy the output into `\MD\KWID\VIDEO\`.

## What About `800×480` ≥ 24 FPS via DirectShow?
- `800×480` H.264 at ≥ 24 fps requires either a **hardware video decoder/overlay** exposed through DirectShow (`quartz.dll` + vendor filter + `ddraw.dll`) or a much faster CPU.
- Run the updated **`PROBE.EXE`** on your head unit and send back **`\MD\PROBE_LOG.TXT`**:
  - If `quartz.dll` + video codecs + `ddraw.dll` are present, we can build a native DirectShow filter-graph player inside `VIDEO.EXE` with hardware overlay, audio master clock, and a 3-second auto-hide frosted control bar.
  - If they are stripped from `NK.BIN` (common on `LAN5200WR2` FW `9.1.3`), **software decode of `400×240` Baseline** is the honest hardware limit on this 500 MHz MIPS32 CPU.
