#!/usr/bin/env python3
"""Convert any video into smooth playback format for Renault Kwid MediaNav (LAN5200WR2)
running SnurkPlayer v0.3.0 on a single-core ~500 MHz MIPS32 Au1320 CPU (no HW H.264 decoder).

Recommended profile:
  - 400x240 (keeps aspect ratio with letterbox/fit, exact SnurkPlayer README recommendation)
  - 24 fps
  - H.264 Constrained Baseline profile, no CABAC (-coder 0), no B-frames (-bf 0), level 2.1
  - ~380 kbps video bitrate (tiny file, dramatically lower CPU decode load vs 360p/720p)
  - Stereo 48 kHz AAC-LC 96 kbps audio (matches LAN5200WR2 native 48 kHz wavedev2_i2s.dll)

Usage:
    python3 convert_video_for_kwid.py input.mp4 [output.mp4]
"""
import os
import shutil
import subprocess
import sys


def convert_video(src: str, dst: str) -> None:
    if not shutil.which("ffmpeg"):
        raise SystemExit("ERROR: ffmpeg not found. Install ffmpeg first (Windows: winget install Gyan.FFmpeg).")
    if not os.path.isfile(src):
        raise SystemExit(f"ERROR: input file not found: {src}")

    cmd = [
        "ffmpeg", "-y", "-i", src,
        "-vf", "scale=400:240:force_original_aspect_ratio=decrease,pad=400:240:(ow-iw)/2:(oh-ih)/2,format=yuv420p",
        "-r", "24",
        "-c:v", "libx264",
        "-profile:v", "baseline",
        "-level:v", "2.1",
        "-preset", "fast",
        "-tune", "fastdecode",
        "-coder", "0",
        "-bf", "0",
        "-refs", "1",
        "-g", "48",
        "-b:v", "380k",
        "-maxrate", "480k",
        "-bufsize", "760k",
        "-c:a", "aac",
        "-ar", "48000",
        "-ac", "2",
        "-b:a", "96k",
        "-movflags", "+faststart",
        dst,
    ]
    print("Running:", " ".join(cmd))
    subprocess.check_call(cmd)
    sz_mb = os.path.getsize(dst) / (1024 * 1024)
    print(f"\nDone! Saved {dst} ({sz_mb:.1f} MB)")
    print("Copy it to \\MD\\KWID\\VIDEO\\ on your FAT32 USB drive.")


def main() -> None:
    if len(sys.argv) < 2:
        print("Usage: python3 convert_video_for_kwid.py <input_video> [output.mp4]")
        sys.exit(1)
    src = sys.argv[1]
    if len(sys.argv) >= 3:
        dst = sys.argv[2]
    else:
        stem, _ = os.path.splitext(src)
        dst = f"{stem}_kwid_400x240.mp4"
    convert_video(src, dst)


if __name__ == "__main__":
    main()
