#!/usr/bin/env python3
"""Import your own real walk-around photos of your Renault Kwid 1.0 RXT White
to create a custom photorealistic turntable for the Home screen.

Usage:
  1. Walk around your parked White Kwid taking 4, 8, or 16 photos (front-3/4, side, rear-3/4, etc.)
  2. Put them in a folder sorted in rotation order (e.g. 01.jpg, 02.jpg, ...)
  3. Run: python3 tools/import_my_kwid.py path/to/photos/
  4. Copy the generated dist/KWID/home_*.raw files to your USB stick \MD\KWID\
"""
import glob
import os
import sys
from PIL import Image, ImageOps

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_ui_v4 import build_home_angle, to_rgb565_bytes, OUT


def main():
    if len(sys.argv) < 2:
        sys.exit("Usage: python3 tools/import_my_kwid.py <folder_of_kwid_photos>")
    folder = sys.argv[1]
    exts = ("*.jpg", "*.jpeg", "*.png", "*.webp")
    files = []
    for e in exts:
        files.extend(glob.glob(os.path.join(folder, e)))
    files.sort()
    if len(files) < 2:
        sys.exit(f"Found {len(files)} images in {folder}. Please add at least 4 walk-around photos.")

    # Pick 4 evenly spaced angles (or update kwidhome.c MAX_SPIN if using more)
    step = len(files) / 4.0
    chosen = [files[int(i * step)] for i in range(4)]
    print("Importing angles:", [os.path.basename(p) for p in chosen])
    os.makedirs(OUT, exist_ok=True)
    for theme in ("dark", "light"):
        for idx, p in enumerate(chosen):
            im = ImageOps.exif_transpose(Image.open(p)).convert("RGB")
            framed = build_home_angle(im, theme)
            with open(os.path.join(OUT, f"home_{theme}_{idx}.raw"), "wb") as f:
                f.write(to_rgb565_bytes(framed))
            print(f"  wrote home_{theme}_{idx}.raw")
    print("Done! Copy dist/KWID/home_*.raw to your USB stick \\MD\\KWID\\.")


if __name__ == "__main__":
    main()
