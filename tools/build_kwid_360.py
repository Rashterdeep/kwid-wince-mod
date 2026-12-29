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
    scale = 480.0 / (sh * 1.16)
    nw, nh = int(round(sw * scale)), int(round(sh * scale))
    im_s = im.resize((nw, nh), Image.LANCZOS)

    canvas = Image.new("RGB", (W, H))
    car_cx = nw // 2
    car_cy = int(nh * 0.56)
    paste_x = 248 - car_cx
    paste_y = int(H * 0.43) - car_cy

    # Fill entire canvas smoothly from the scaled photo's right-edge studio wall gradient
    strip_x = min(nw - 1, int(nw * 0.90))
    cd = ImageDraw.Draw(canvas)
    for y in range(H):
        sy = max(0, min(nh - 1, y - paste_y))
        col = im_s.getpixel((strip_x, sy))
        cd.line([(0, y), (W - 1, y)], fill=col)

    # Crop off bottom-right sparkle watermark corner cleanly before pasting
    crop_w = int(nw * 0.89)
    im_clean = im_s.crop((0, 0, crop_w, nh))

    # Feather top, bottom, left & right edges seamlessly into studio wall
    mask = Image.new("L", (crop_w, nh), 255)
    md = ImageDraw.Draw(mask)
    fade_x = 56
    for fx in range(fade_x):
        a = int(255 * (1.0 - fx / fade_x))
        md.line([(crop_w - fade_x + fx, 0), (crop_w - fade_x + fx, nh)], fill=a)
        md.line([(fx, 0), (fx, nh)], fill=int(255 * (fx / fade_x)))
    fade_y = 28
    for fy in range(fade_y):
        a = int(255 * (fy / fade_y))
        md.line([(0, fy), (crop_w - 1, fy)], fill=a)
        md.line([(0, nh - 1 - fy), (crop_w - 1, nh - 1 - fy)], fill=a)
    canvas.paste(im_clean, (paste_x, paste_y), mask)
    return canvas


def build_stage_bg(raw_img: Image.Image, theme: str) -> Image.Image:
    """Create Light (bright gallery studio) or Dark (obsidian luxury showroom) Home frame."""
    is_light = (theme == "light")
    framed = frame_on_left(raw_img)

    if is_light:
        # Bright crisp gallery studio — car looks 100% real showroom!
        base = ImageEnhance.Contrast(framed).enhance(1.06)
        base = ImageEnhance.Brightness(base).enhance(1.02).convert("RGBA")
        # Gentle pearl gradient on right clock area for crystal-clear dark text
        veil = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        vd = ImageDraw.Draw(veil)
        for x in range(W):
            t = max(0.0, (x - 360) / 440.0)
            vd.line([(x, 0), (x, H)], fill=(242, 246, 252, int(145 * t)))
        base = Image.alpha_composite(base, veil)

        card_tint = (255, 255, 255, 162)
        b_top = (255, 255, 255, 240)
        b_bot = (148, 163, 184, 150)
        icon_col = (24, 34, 52, 245)
        accent = (37, 99, 235, 240)
        pill_tint = (255, 255, 255, 175)
    else:
        # Dark luxury showroom: use a smooth radial vignette that keeps the REAL White Kwid
        # sharply illuminated on its turntable while melting the outer walls into obsidian-bronze!
        src = ImageEnhance.Contrast(framed).enhance(1.12).convert("RGBA")
        # Build soft elliptical spotlight mask centered on the Kwid (cx=255, cy=255)
        spot = Image.new("L", (W, H), 0)
        sd = ImageDraw.Draw(spot)
        sd.ellipse((28, 72, 488, 412), fill=255)
        spot = spot.filter(ImageFilter.GaussianBlur(radius=62))

        dark_wall = Image.new("RGBA", (W, H), (14, 14, 18, 255))
        # Subtle warm bronze horizon glow on the dark showroom wall
        wd = ImageDraw.Draw(dark_wall)
        for y in range(H):
            dist = abs(y - 245) / 245.0
            g = int(28 * max(0.0, 1.0 - dist * dist))
            wd.line([(0, y), (W, y)], fill=(18 + g, 14 + int(g * 0.65), 14 + int(g * 0.40), 255))
        # Multiply framed photo slightly into the dark wall so it blends like a real moody studio
        dimmed = ImageEnhance.Brightness(framed).enhance(0.28).convert("RGBA")
        moody = Image.blend(dark_wall, dimmed, 0.35)
        # Keep the White Kwid brightly lit inside the spotlight ellipse!
        base = Image.composite(src, moody, spot)

        card_tint = (24, 20, 20, 138)
        b_top = (255, 240, 224, 88)
        b_bot = (212, 168, 120, 28)
        icon_col = (250, 246, 242, 245)
        accent = (232, 176, 114, 240)
        pill_tint = (255, 255, 255, 26)

    # Right translucent info card
    base = draw_glass_card(base, (490, 198, 778, 308), 22, card_tint, b_top, b_bot, blur_r=18)

    # Subtle 360° turntable arc indicator right under the Kwid tires
    td = ImageDraw.Draw(base)
    ac_dim = (30, 41, 59, 65) if is_light else (255, 255, 255, 65)
    ac_hi = (37, 99, 235, 190) if is_light else (232, 176, 114, 195)
    td.arc((112, 294, 384, 344), start=22, end=158, fill=ac_dim, width=2)
    for k in range(5):
        ang_x = 186 + k * 31
        r_d = 3 if k == 2 else 2
        td.ellipse((ang_x - r_d, 340 - r_d, ang_x + r_d, 340 + r_d), fill=ac_hi if k == 2 else ac_dim)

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
    # Remove old 4-photo frames
    for old in os.listdir(OUT):
        if old.startswith("home_dark_") or old.startswith("home_light_"):
            os.remove(os.path.join(OUT, old))

    print("Generating v6.0 10-frame REAL 360° White Kwid + CarPlay Apps + Glass Player (Dark + Light)...")
    sheet_d = Image.new("RGB", (W * 5 // 2, H * 2 // 2))
    sheet_l = Image.new("RGB", (W * 5 // 2, H * 2 // 2))

    saved_for_apps = {}
    for idx, fn in enumerate(ORDERED):
        fp = os.path.join(UPLOAD, fn)
        raw = Image.open(fp).convert("RGB")
        for theme, pfx, sheet in (("dark", "d", sheet_d), ("light", "l", sheet_l)):
            out_im = build_stage_bg(raw, theme)
            with open(os.path.join(OUT, f"spin_{pfx}_{idx}.raw"), "wb") as f:
                f.write(to_rgb565_bytes(out_im))
            col = idx % 5
            row = idx // 5
            sheet.paste(out_im.resize((W // 2, H // 2), Image.LANCZOS), (col * (W // 2), row * (H // 2)))
            if idx == 2:
                out_im.save(os.path.join(PREVIEW, f"v6_home_{theme}_hero.png"))
                saved_for_apps[theme] = out_im
        print(f"  [{idx+1}/10] {fn} done")

    sheet_d.save(os.path.join(PREVIEW, "v6_turntable_dark_sheet.png"))
    sheet_l.save(os.path.join(PREVIEW, "v6_turntable_light_sheet.png"))

    for theme in ("dark", "light"):
        apps_im = build_apps_overlay(saved_for_apps[theme], theme)
        with open(os.path.join(OUT, f"apps_{theme}.raw"), "wb") as f:
            f.write(to_rgb565_bytes(apps_im))
        apps_im.save(os.path.join(PREVIEW, f"v6_apps_{theme}.png"))

        p_im = build_player_bg(theme)
        with open(os.path.join(OUT, f"player_{theme}.raw"), "wb") as f:
            f.write(to_rgb565_bytes(p_im))
        p_im.save(os.path.join(PREVIEW, f"v6_player_{theme}.png"))

    print("All v6.0 Home turntable, CarPlay Apps Drawer, and Glass Player assets generated!")


if __name__ == "__main__":
    main()
