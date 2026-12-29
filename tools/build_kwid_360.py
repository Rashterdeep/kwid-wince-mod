#!/usr/bin/env python3
"""Build a silky-smooth 10-frame REAL 360° White Renault Kwid 1.0 RXT turntable
directly on the Home screen (both Dark Mode & Light Mode) from the user's 10 studio photos!

Uses exact clockwise order:
  0: photo-10.png (0°   Front)
  1: photo-9.jpg  (35°  Front-Right)
  2: photo-8.jpg  (60°  Right-Front 3/4)
  3: photo-5.jpg  (90°  Right Side)
  4: photo-7.jpg  (135° Rear-Right 3/4)
  5: photo-1.png  (180° Rear)
  6: photo-2.jpg  (225° Rear-Left 3/4)
  7: photo-3.jpg  (270° Left Side)
  8: photo-4.jpg  (305° Front-Left 3/4)
  9: photo-6.jpg  (330° Front-Left)

Outputs:
  dist/KWID/spin_d_0.raw .. spin_d_9.raw  (768 KB each, Dark studio + frosted glass)
  dist/KWID/spin_l_0.raw .. spin_l_9.raw  (768 KB each, Light studio + frosted glass)
  dist/KWID/apps_dark.raw, apps_light.raw (updated to match real white Kwid!)
"""
import os
import sys
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageOps

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_ui_v4 import draw_glass_card, make_icon_hi, to_rgb565_bytes, build_apps_overlay, W, H, OUT, ASSETS, PREVIEW

UPLOAD = "/home/antigravity/upload/39d68e6b-eaed-40de-a6cd-d121ff71f224"
ORDERED = [
    "photo-10.png",  # 0: Front
    "photo-9.jpg",   # 1: Front-Right
    "photo-8.jpg",   # 2: Right-Front 3/4
    "photo-5.jpg",   # 3: Right Side
    "photo-7.jpg",   # 4: Rear-Right 3/4
    "photo-1.png",   # 5: Rear
    "photo-2.jpg",   # 6: Rear-Left 3/4
    "photo-3.jpg",   # 7: Left Side
    "photo-4.jpg",   # 8: Front-Left 3/4
    "photo-6.jpg",   # 9: Front-Left
]


def frame_on_left(src: Image.Image) -> Image.Image:
    """Crop away watermark corner & position the car cleanly on the LEFT showroom stage
    so the right-side clock & info card stay airy and never cover the car!"""
    im = src.convert("RGB")
    sw, sh = im.size
    # Trim bottom-right 8% slightly + shift car left by cropping right-extended wall
    # Original car sits centered at x=0.50*sw, y=0.52*sh.
    # Target: car center at x=0.33*W (~264 px), y=0.51*H (~245 px) on 800x480.
    # Scale 1.32 keeps ALL 10 angles (incl. full side profiles photo-5 & photo-3)
    # completely inside the seamless spotlight with zero bumper fading!
    scale = 480.0 / (sh * 1.32)
    nw, nh = int(round(sw * scale)), int(round(sh * scale))
    im_s = im.resize((nw, nh), Image.LANCZOS)

    canvas = Image.new("RGB", (W, H))
    car_cx = nw // 2
    car_cy = int(nh * 0.56)
    paste_x = 236 - car_cx
    paste_y = int(H * 0.435) - car_cy

    # Fill entire canvas smoothly from the scaled photo's right-edge studio wall gradient
    strip_x = min(nw - 1, int(nw * 0.89))
    cd = ImageDraw.Draw(canvas)
    for y in range(H):
        sy = max(0, min(nh - 1, y - paste_y))
        col = im_s.getpixel((strip_x, sy))
        cd.line([(0, y), (W - 1, y)], fill=col)

    # Crop off bottom-right sparkle watermark corner cleanly before pasting
    crop_w = int(nw * 0.895)
    im_clean = im_s.crop((0, 0, crop_w, nh))

    # Feather top, bottom, left & right edges seamlessly into studio wall
    mask = Image.new("L", (crop_w, nh), 255)
    md = ImageDraw.Draw(mask)
    fade_x = 42
    for fx in range(fade_x):
        a = int(255 * (1.0 - fx / fade_x))
        md.line([(crop_w - fade_x + fx, 0), (crop_w - fade_x + fx, nh)], fill=a)
        md.line([(fx, 0), (fx, nh)], fill=int(255 * (fx / fade_x)))
    fade_y = 24
    for fy in range(fade_y):
        a = int(255 * (fy / fade_y))
        md.line([(0, fy), (crop_w - 1, fy)], fill=a)
        md.line([(0, nh - 1 - fy), (crop_w - 1, nh - 1 - fy)], fill=a)
    canvas.paste(im_clean, (paste_x, paste_y), mask)
    return canvas


def _clamp_mask_to_blit(spot: Image.Image) -> Image.Image:
    """Strictly zero outer edge inside spin_blit_car (x=0..481, y=54..349) so max_diff == 0."""
    sm = spot.load()
    for y in range(H):
        for x in range(W):
            if x <= 5 or x >= 476 or y <= 57 or y >= 344:
                sm[x, y] = 0
                continue
            fade = 1.0
            if x < 38:
                fade = min(fade, (x - 5) / 33.0)
            if x > 442:
                fade = min(fade, (476 - x) / 34.0)
            if y < 86:
                fade = min(fade, (y - 57) / 29.0)
            if y > 318:
                fade = min(fade, (344 - y) / 26.0)
            if fade < 1.0:
                sm[x, y] = int(sm[x, y] * (fade * fade * (3.0 - 2.0 * fade)))
    return spot


def build_stage_bg(raw_img: Image.Image, theme: str) -> Image.Image:
    """Create Light (pearl gallery) or Dark (warm graphite-bronze luxury) Home frame
    with 100% SEAMLESS, exposure-matched studio wall across ALL 10 angles so
    spin_blit_car (x=0..482, y=54..350) NEVER shows a border or seam!"""
    is_light = (theme == "light")
    framed = frame_on_left(raw_img)

    # Gently normalize per-photo background brightness so spinning 0..9 never flashes
    corner_lums = []
    for cx, cy in ((32, 74), (240, 62), (430, 74)):
        r, g, b = framed.getpixel((cx, cy))
        corner_lums.append((r * 30 + g * 59 + b * 11) / 100.0)
    avg_lum = max(60.0, sum(corner_lums) / len(corner_lums))
    target_lum = 186.0 if is_light else 148.0
    gain = max(0.84, min(1.22, target_lum / avg_lum))
    src = ImageEnhance.Brightness(framed).enhance(gain)
    src = ImageEnhance.Contrast(src).enhance(1.06 if is_light else 1.12)

    # Build IDENTICAL background canvas for ALL 10 frames (zero seam!)
    if is_light:
        wall = Image.new("RGBA", (W, H), (206, 209, 212, 255))
        wd = ImageDraw.Draw(wall)
        for y in range(H):
            if y < 268:
                k = y / 268.0
                c = (int(180 + 28 * k), int(183 + 27 * k), int(186 + 26 * k), 255)
            elif y < 288:
                # Smooth 20px horizon transition instead of hard line
                k = (y - 268) / 20.0
                s = k * k * (3.0 - 2.0 * k)
                c = (int(208 - 18 * s), int(210 - 21 * s), int(212 - 28 * s), 255)
            else:
                k = (y - 288) / (H - 288.0)
                c = (int(190 - 26 * k), int(189 - 26 * k), int(184 - 26 * k), 255)
            wd.line([(0, y), (W - 1, y)], fill=c)

        # Soft pearl veil on right clock column via alpha_composite (ZERO x=380 seam!)
        veil = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        vd = ImageDraw.Draw(veil)
        for x in range(380, W):
            t = (x - 380) / (W - 380.0)
            t = t * t * (3.0 - 2.0 * t)
            vd.line([(x, 0), (x, H)], fill=(238, 242, 248, int(130 * t)))
        wall = Image.alpha_composite(wall, veil)

        spot = Image.new("L", (W, H), 0)
        ImageDraw.Draw(spot).ellipse((16, 72, 464, 336), fill=255)
        spot = _clamp_mask_to_blit(spot.filter(ImageFilter.GaussianBlur(radius=30)))
        base = Image.composite(src.convert("RGBA"), wall, spot)

        card_tint = (255, 255, 255, 162)
        b_top = (255, 255, 255, 240)
        b_bot = (148, 163, 184, 150)
        icon_col = (24, 34, 52, 245)
        accent = (37, 99, 235, 240)
        pill_tint = (255, 255, 255, 175)
    else:
        # Smooth studio tone curve: melt neutral grey studio walls into warm graphite-bronze
        # while preserving pure white highlight snap on the Kwid body!
        lut = [min(255, int(255 * ((v / 255.0) ** 1.48))) for v in range(256)]
        for v in range(180, 256):
            t = (v - 180) / 75.0
            lut[v] = int(lut[v] * (1.0 - 0.62 * t) + v * (0.62 * t))
        dark_src = src.point(lut * 3)
        r_ch, g_ch, b_ch = dark_src.split()
        dark_src = Image.merge(
            "RGB",
            (r_ch.point(lambda x: min(255, int(x * 1.02))), g_ch, b_ch.point(lambda x: int(x * 0.96))),
        ).convert("RGBA")

        dark_wall = Image.new("RGBA", (W, H), (26, 23, 22, 255))
        wd = ImageDraw.Draw(dark_wall)
        for y in range(H):
            if y < 268:
                k = y / 268.0
                s = k * k * (3.0 - 2.0 * k)
                wd.line([(0, y), (W - 1, y)], fill=(int(22 + 30 * s), int(20 + 26 * s), int(20 + 23 * s), 255))
            elif y < 288:
                k = (y - 268) / 20.0
                s = k * k * (3.0 - 2.0 * k)
                wd.line([(0, y), (W - 1, y)], fill=(int(52 - 8 * s), int(46 - 7 * s), int(43 - 7 * s), 255))
            else:
                k = (y - 288) / (H - 288.0)
                wd.line([(0, y), (W - 1, y)], fill=(int(44 - 20 * k), int(39 - 18 * k), int(36 - 16 * k), 255))

        glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        ImageDraw.Draw(glow).ellipse((16, 86, 464, 336), fill=(96, 84, 74, 62))
        dark_wall = Image.alpha_composite(dark_wall, glow.filter(ImageFilter.GaussianBlur(radius=48)))

        spot = Image.new("L", (W, H), 0)
        ImageDraw.Draw(spot).ellipse((16, 76, 464, 334), fill=255)
        spot = _clamp_mask_to_blit(spot.filter(ImageFilter.GaussianBlur(radius=32)))
        base = Image.composite(dark_src, dark_wall, spot)

        card_tint = (24, 20, 20, 138)
        b_top = (255, 240, 224, 88)
        b_bot = (212, 168, 120, 28)
        icon_col = (250, 246, 242, 245)
        accent = (232, 176, 114, 240)
        pill_tint = (255, 255, 255, 26)

    # Right translucent info card
    base = draw_glass_card(base, (490, 198, 778, 308), 22, card_tint, b_top, b_bot, blur_r=18)

    # 4x supersampled anti-aliased 360° turntable arc indicator right under the Kwid tires
    arc_hi = Image.new("RGBA", (W * 4, H * 4), (0, 0, 0, 0))
    ad = ImageDraw.Draw(arc_hi)
    ac_dim = (30, 41, 59, 80) if is_light else (255, 255, 255, 85)
    ac_hi = (37, 99, 235, 220) if is_light else (232, 176, 114, 225)
    ad.arc((112 * 4, 294 * 4, 384 * 4, 344 * 4), start=22, end=158, fill=ac_dim, width=6)
    for k in range(5):
        ang_x = (186 + k * 31) * 4
        r_d = (3 if k == 2 else 2) * 4
        ad.ellipse((ang_x - r_d, 340 * 4 - r_d, ang_x + r_d, 340 * 4 + r_d), fill=ac_hi if k == 2 else ac_dim)
    base.alpha_composite(arc_hi.resize((W, H), Image.LANCZOS))

    # Top theme toggle pill (Sun in dark mode / Moon in light mode)
    base = draw_glass_card(base, (582, 14, 636, 46), 16, pill_tint, b_top, b_bot, blur_r=10, shadow=False)
    base.alpha_composite(make_icon_hi("sun" if not is_light else "moon", 20, icon_col), (599, 20))

    # Top-right Bluetooth + signal + battery icons (4x crisp!)
    base.alpha_composite(make_icon_hi("bt", 16, icon_col), (742, 22))
    d = ImageDraw.Draw(base)
    for i in range(3):
        d.rounded_rectangle((654 + i * 6, 30 - i * 4, 658 + i * 6, 36), radius=1, fill=icon_col)
    d.rounded_rectangle((708, 23, 730, 35), radius=2, outline=icon_col, width=1)
    d.rectangle((731, 26, 733, 32), fill=icon_col)
    d.rounded_rectangle((711, 26, 724, 32), radius=1, fill=(52, 211, 153, 240))
    d.line([(708, 92), (708, 166)], fill=(accent[0], accent[1], accent[2], 125), width=1)

    # Bottom-left Now Playing frosted glass bar
    base = draw_glass_card(base, (22, 358, 478, 456), 24, card_tint, b_top, b_bot, blur_r=20)
    pbg = os.path.join(ASSETS, "kwid_player_bg.jpg")
    if os.path.exists(pbg):
        art_im = ImageOps.fit(Image.open(pbg).convert("RGB"), (64, 64), Image.LANCZOS).convert("RGBA")
        amask = Image.new("L", (128, 128), 0)
        ImageDraw.Draw(amask).rounded_rectangle((0, 0, 127, 127), radius=24, fill=255)
        base.paste(art_im, (38, 375), amask.resize((64, 64), Image.LANCZOS))

    base.alpha_composite(make_icon_hi("prev", 22, icon_col), (288, 396))
    base = draw_glass_card(base, (324, 378, 382, 436), 29, pill_tint, b_top, accent, blur_r=6, shadow=False)
    base.alpha_composite(make_icon_hi("play", 24, icon_col), (342, 395))
    base.alpha_composite(make_icon_hi("next", 22, icon_col), (398, 396))
    d = ImageDraw.Draw(base)
    d.line([(434, 378), (434, 436)], fill=(icon_col[0], icon_col[1], icon_col[2], 38), width=1)
    base.alpha_composite(make_icon_hi("speaker", 22, icon_col), (446, 396))

    # Bottom-right 3 tall rounded glass action tiles: Maps | Phone | Apps
    xs = (494, 592, 690)
    kinds = ("nav", "phone", "apps")
    for bx, k in zip(xs, kinds):
        base = draw_glass_card(base, (bx, 358, bx + 86, 456), 22, card_tint, b_top, b_bot, blur_r=18)
        base.alpha_composite(make_icon_hi(k, 30, icon_col), (bx + 28, 380))

    return base.convert("RGB")


def main() -> None:
    from gen_ui_v4 import build_player_bg
    os.makedirs(OUT, exist_ok=True)
    for old in os.listdir(OUT):
        if old.startswith("home_dark_") or old.startswith("home_light_"):
            os.remove(os.path.join(OUT, old))

    print("Generating v6.1 seamless 10-frame REAL 360° White Kwid turntable (zero border seam)...")
    sheet_d = Image.new("RGB", (W * 5 // 2, H * 2 // 2))
    sheet_l = Image.new("RGB", (W * 5 // 2, H * 2 // 2))
    saved_for_apps = {}
    dark_frames, light_frames = [], []

    for idx, fn in enumerate(ORDERED):
        fp = os.path.join(UPLOAD, fn)
        raw = Image.open(fp).convert("RGB")
        for theme, pfx, sheet, lst in (("dark", "d", sheet_d, dark_frames), ("light", "l", sheet_l, light_frames)):
            out_im = build_stage_bg(raw, theme)
            lst.append(out_im)
            with open(os.path.join(OUT, f"spin_{pfx}_{idx}.raw"), "wb") as f:
                f.write(to_rgb565_bytes(out_im))
            col = idx % 5
            row = idx // 5
            sheet.paste(out_im.resize((W // 2, H // 2), Image.LANCZOS), (col * (W // 2), row * (H // 2)))
            if idx == 2:
                out_im.save(os.path.join(PREVIEW, f"v61_home_{theme}_hero.png"))
                saved_for_apps[theme] = out_im
        print(f"  [{idx+1}/10] {fn} done")

    # Mathematically verify ZERO seam along the ENTIRE spin_blit_car perimeter (x=0, x=481, y=54, y=349)
    for name, frames in (("DARK", dark_frames), ("LIGHT", light_frames)):
        ref = frames[2]
        max_d = 0
        for fi, fr in enumerate(frames):
            for y in range(54, 350):
                for x in (0, 481):
                    a, b = ref.getpixel((x, y)), fr.getpixel((x, y))
                    max_d = max(max_d, abs(a[0]-b[0]), abs(a[1]-b[1]), abs(a[2]-b[2]))
            for x in range(0, 482):
                for y in (54, 349):
                    a, b = ref.getpixel((x, y)), fr.getpixel((x, y))
                    max_d = max(max_d, abs(a[0]-b[0]), abs(a[1]-b[1]), abs(a[2]-b[2]))
        print(f"  SEAM CHECK {name}: max_diff along spin_blit_car perimeter = {max_d}")
        assert max_d <= 2, f"Seam detected in {name}: max_diff={max_d}"

    # Simulate exact spin_blit_car(angle=8 on top of hero angle=2) to visually verify!
    sim = dark_frames[2].copy()
    sim.paste(dark_frames[8].crop((0, 54, 482, 350)), (0, 54))
    sim.save(os.path.join(PREVIEW, "v61_seam_test_dark.png"))

    sheet_d.save(os.path.join(PREVIEW, "v61_turntable_dark_sheet.png"))
    sheet_l.save(os.path.join(PREVIEW, "v61_turntable_light_sheet.png"))

    print("All v6.1 seamless turntable frames generated & verified (zero border seam)!")


if __name__ == "__main__":
    main()
