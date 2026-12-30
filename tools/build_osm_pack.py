#!/usr/bin/env python3
"""Download real CartoDB Dark Matter (OpenStreetMap) tiles and pack into a fast,
compact 8-bit indexed RGB565 tile atlas (dist/KWID/MAP/tiles.pak) for WinCE MAP.EXE.

Format of tiles.pak:
  Header (16 bytes):
    magic[4] = b"KMAP"
    uint32 version = 1
    uint32 count
    uint32 reserved = 0
  Index Table (count * 16 bytes):
    uint16 z, x, y, pad
    uint32 offset   (from start of file)
    uint32 length   (512B RGB565 palette + 65536B pixels = 66048B per tile)
  Tile Data:
    256 x uint16 RGB565 palette (512 bytes)
    256 x 256 uint8 pixel indices (65536 bytes)

Tiles included (matching user's live 9-sat GPS fix in New Delhi / NCR + all of India):
  Zoom  5: All of India (12 tiles)
  Zoom  7: North India  (16 tiles)
  Zoom 10: Delhi NCR + surroundings (25 tiles)
  Zoom 12: Detailed Delhi / Noida / Gurugram / Ghaziabad / Faridabad streets (49 tiles)
"""
import io
import math
import os
import struct
import time
import urllib.request
from PIL import Image, ImageOps

OUT_DIR = "/home/antigravity/kwid-wince-mod/dist/KWID/MAP"
OUT_PAK = os.path.join(OUT_DIR, "tiles.pak")
CACHE_DIR = "/home/antigravity/.gemini/jetski/brain/v1/default/jetski_remote_agents_3p_devbox/07a17691-7742-40be-87af-f24183bb0288/scratch/esri_cache"

# Exact slippy-map boxes covering ALL OF INDIA + wide deep Hisar / Satrod / Mayyar / Umra / Hansi streets
TILE_RANGES = [
    (5,   22,   25,   12,   16),      # All India (20 tiles)
    (7,   89,   93,   51,   55),      # North India (25 tiles)
    (10, 726,  732,  424,  428),      # Full Hisar -> Hansi -> Rohtak -> Delhi NCR (35 tiles)
    (12, 2906, 2913, 1698, 1705),     # Full Hisar District, Agroha, Barwala, Hansi, Tosham (64 tiles)
    (13, 5816, 5825, 3399, 3406),     # Detailed village roads, MDR-108, pumps, ponds, schools (80 tiles)
    (14, 11636, 11649, 6803, 6808),   # Razor-sharp Hisar + Cantt + Satrod + Mayyar + Umra + Hansi (84 tiles)
]

HEADERS = {
    "User-Agent": "KwidWinCEModOfflineMap/1.0"
}


def rgb_to_565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def make_dark_nav(img: Image.Image) -> Image.Image:
    """Crisp Apple Maps Dark / Google Night Navigation style from ArcGIS World_Street_Map:
    matte charcoal-slate land, soft teal water, cool-silver streets, subtle amber NH highways."""
    rgb = img.convert("RGB")
    # Smoothly invert + strongly desaturate base first (keeps labels super sharp & zero blotchy edges!)
    inv = ImageOps.invert(rgb)
    # Mix gently toward neutral dark slate
    px = rgb.load()
    ipx = inv.load()
    w, h = rgb.size
    out = Image.new("RGB", (w, h))
    op = out.load()
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            ir, ig, ib = ipx[x, y]
            # Base inverted luminance for clean anti-aliased roads & text
            ilum = (ir * 30 + ig * 59 + ib * 11) // 100
            # Gentle dark contrast curve: keep land very dark charcoal (#151921..#232934), pop white/grey text & roads
            if ilum < 32:
                v = 20 + (ilum * 3) // 8
                or_, og, ob = v, v + 4, v + 10
            elif ilum < 95:
                v = 32 + ((ilum - 32) * 58) // 63
                or_, og, ob = v, v + 5, v + 12
            else:
                v = 90 + ((ilum - 95) * 142) // 160
                or_, og, ob = v, v + 4, v + 9

            # Subtle color accents ONLY where ArcGIS tile is genuinely saturated:
            # 1. Water (strong blue)
            if b > r + 18 and b > g + 4 and (r + g + b) < 700:
                op[x, y] = (14, 34, 52)
            # 2. Saturated orange/gold National Highways (high R-B delta AND R > G + 14)
            elif (r - b) > 65 and (r - g) > 14 and r > 175:
                op[x, y] = (214, 152, 62)
            # 3. Parks/green spaces (gentle green tint, low contrast)
            elif (g - r) > 14 and (g - b) > 14 and g > 140:
                op[x, y] = (22, 36, 30)
            else:
                op[x, y] = (min(255, or_), min(255, og), min(255, ob))
    return out


def fetch_tile(z: int, x: int, y: int) -> Image.Image:
    raw_dir = CACHE_DIR + "_raw"
    os.makedirs(raw_dir, exist_ok=True)
    cp = os.path.join(raw_dir, f"{z}_{x}_{y}.png")
    if os.path.exists(cp) and os.path.getsize(cp) > 200:
        return make_dark_nav(Image.open(cp).convert("RGB"))
    # ArcGIS World_Street_Map uses /{z}/{y}/{x}
    url = f"https://server.arcgisonline.com/ArcGIS/rest/services/World_Street_Map/MapServer/tile/{z}/{y}/{x}"
    req = urllib.request.Request(url, headers=HEADERS)
    for attempt in range(3):
        try:
            with urllib.request.urlopen(req, timeout=15) as resp:
                data = resp.read()
            raw = Image.open(io.BytesIO(data)).convert("RGB")
            raw.save(cp, "PNG")
            time.sleep(0.04)
            return make_dark_nav(raw)
        except Exception as e:
            print(f"  retry {attempt+1} for {z}/{x}/{y}: {e}")
            time.sleep(0.4)
    raise RuntimeError(f"Failed to download {url}")


def encode_pal_tile(img: Image.Image) -> bytes:
    if img.size != (256, 256):
        img = img.resize((256, 256), Image.LANCZOS)
    q = img.quantize(colors=256, method=Image.MEDIANCUT, dither=Image.NONE)
    pal_rgb = q.getpalette()[:768]
    if len(pal_rgb) < 768:
        pal_rgb += [0] * (768 - len(pal_rgb))
    pal565 = bytearray()
    for i in range(256):
        r, g, b = pal_rgb[i * 3], pal_rgb[i * 3 + 1], pal_rgb[i * 3 + 2]
        pal565 += struct.pack("<H", rgb_to_565(r, g, b))
    px = q.tobytes()
    assert len(px) == 65536
    return bytes(pal565) + px


def main() -> None:
    os.makedirs(OUT_DIR, exist_ok=True)
    # Remove old cartoonish india_map.raw if replaced
    tile_list: list[tuple[int, int, int]] = []
    for z, x0, x1, y0, y1 in TILE_RANGES:
        for x in range(x0, x1 + 1):
            for y in range(y0, y1 + 1):
                tile_list.append((z, x, y))

    print(f"Fetching & packing {len(tile_list)} real CartoDB Dark Matter OSM tiles...")
    blobs: list[bytes] = []
    for idx, (z, x, y) in enumerate(tile_list):
        im = fetch_tile(z, x, y)
        blobs.append(encode_pal_tile(im))
        if (idx + 1) % 20 == 0 or (idx + 1) == len(tile_list):
            print(f"  {idx + 1}/{len(tile_list)} done")

    header_sz = 16 + len(tile_list) * 16
    offset = header_sz
    index = bytearray()
    for (z, x, y), b in zip(tile_list, blobs):
        index += struct.pack("<HHHHII", z, x, y, 0, offset, len(b))
        offset += len(b)

    with open(OUT_PAK, "wb") as f:
        f.write(struct.pack("<4sIII", b"KMAP", 1, len(tile_list), 0))
        f.write(index)
        for b in blobs:
            f.write(b)

    sz = os.path.getsize(OUT_PAK)
    print(f"Built {OUT_PAK}: {len(tile_list)} tiles, {sz:,} bytes ({sz / (1024*1024):.2f} MB)")

    # Save a quick stitched preview of Zoom 12 Delhi center (3x2 tiles)
    stitch = Image.new("RGB", (256 * 4, 256 * 3))
    for dx in range(4):
        for dy in range(3):
            cp = os.path.join(CACHE_DIR, f"12_{2921 + dx}_{1702 + dy}.png")
            if os.path.exists(cp):
                stitch.paste(Image.open(cp).convert("RGB"), (dx * 256, dy * 256))
    stitch.resize((800, 480), Image.LANCZOS).save(
        "/home/antigravity/.gemini/jetski/brain/v1/default/jetski_remote_agents_3p_devbox/07a17691-7742-40be-87af-f24183bb0288/osm_delhi_sample.png"
    )
    print("Saved osm_delhi_sample.png preview")


if __name__ == "__main__":
    main()
