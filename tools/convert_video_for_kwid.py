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


def convert_video(src: str, dst: str, high_res: bool = False, mjpeg: bool = False) -> None:
    if not shutil.which("ffmpeg"):
        raise SystemExit("ERROR: ffmpeg not found. Install ffmpeg first (Windows: winget install Gyan.FFmpeg).")
    if not os.path.isfile(src):
        raise SystemExit(f"ERROR: input file not found: {src}")

    if mjpeg:
        w, h, fps = (400, 240, 15) if not high_res else (320, 192, 20)
        cmd = [
            "ffmpeg", "-y", "-i", src,
            "-vf", f"scale={w}:{h}:force_original_aspect_ratio=decrease,pad={w}:{h}:(ow-iw)/2:(oh-ih)/2",
            "-r", str(fps),
            "-c:v", "mjpeg",
            "-q:v", "7",
            "-pix_fmt", "yuvj420p",
            "-c:a", "pcm_s16le",
            "-ar", "48000",
            "-ac", "2",
            dst,
        ]
    else:
        w, h, fps = (400, 240, 12) if high_res else (320, 192, 15)
        cmd = [
            "ffmpeg", "-y", "-i", src,
            "-vf", f"scale={w}:{h}:force_original_aspect_ratio=decrease,pad={w}:{h}:(ow-iw)/2:(oh-ih)/2,format=yuv420p",
            "-r", str(fps),
            "-c:v", "libx264",
            "-profile:v", "baseline",
            "-level:v", "1.3",
            "-preset", "fast",
            "-tune", "fastdecode",
            "-coder", "0",
            "-bf", "0",
            "-refs", "1",
            "-g", str(fps * 2),
            "-b:v", "300k",
            "-maxrate", "400k",
            "-bufsize", "600k",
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
    args = sys.argv[1:]
    high_res = False
    mjpeg = False
    if "--400p" in args:
        high_res = True
        args.remove("--400p")
    if "--mjpeg" in args:
        mjpeg = True
        args.remove("--mjpeg")
    if len(args) < 1:
        print("Usage: python3 convert_video_for_kwid.py [--mjpeg] [--400p] <input_video> [output]")
        print("  Default : 320x192 @ 15 fps H.264 Baseline MP4 (tiny file, smooth)")
        print("  --400p  : 400x240 @ 12 fps H.264 Baseline MP4 (sharper, slightly heavier)")
        print("  --mjpeg : 400x240 @ 15 fps Motion JPEG + PCM AVI (fastest CPU decode, larger file)")
        sys.exit(1)
    src = args[0]
    if len(args) >= 2:
        dst = args[1]
    else:
        stem, _ = os.path.splitext(src)
        if mjpeg:
            dst = f"{stem}_kwid_mjpeg.avi"
        else:
            tag = "400x240_12fps" if high_res else "320x192_15fps"
            dst = f"{stem}_kwid_{tag}.mp4"
    convert_video(src, dst, high_res=high_res, mjpeg=mjpeg)


if __name__ == "__main__":
    main()
