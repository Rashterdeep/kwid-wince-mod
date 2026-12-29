#!/usr/bin/env python3
"""Generate Apple CarPlay / MBUX-grade 4x-supersampled Dark & Light mode UI assets
for Renault Kwid MediaNav (LAN5200WR2, 800x480 RGB565).

Eliminates the jagged 'MS Paint' look completely by pre-rendering:
  - True Gaussian-blurred frosted glass cards
  - Specular gradient inner borders + soft ambient drop shadows
  - 4x-supersampled anti-aliased modern vector icons
  - 4-angle real-photo White Kwid turntable frames right on the Home screen!
  - Both Dark Mode (obsidian + warm bronze) and Light Mode (frosted pearl + slate blue)
"""
import math
import os
import struct
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageOps

ROOT = "/home/antigravity/kwid-wince-mod"
ASSETS = os.path.join(ROOT, "assets")
OUT = os.path.join(ROOT, "dist", "KWID")
PREVIEW = "/home/antigravity/.gemini/jetski/brain/v1/default/jetski_remote_agents_3p_devbox/07a17691-7742-40be-87af-f24183bb0288"
W, H = 800, 480


def to_rgb565_bytes(img: Image.Image) -> bytes:
    """Convert RGB Image to little-endian RGB565 with subtle 2x2 ordered dither."""
    im = img.convert("RGB")
    px = im.load()
    dth = (-2, 2, 1, -1)
    out = bytearray(im.width * im.height * 2)
    idx = 0
    for y in range(im.height):
        for x in range(im.width):
            r, g, b = px[x, y]
            d = dth[((y & 1) << 1) | (x & 1)]
            r = max(0, min(255, r + d))
            g = max(0, min(255, g + d))
            b = max(0, min(255, b + d))
            val = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
            out[idx] = val & 0xFF
            out[idx + 1] = (val >> 8) & 0xFF
            idx += 2
    return bytes(out)


def draw_glass_card(base: Image.Image, box, rad, tint_rgba, border_top, border_bot, blur_r=14, shadow=True) -> Image.Image:
    """Composite a true frosted Gaussian-blurred glass card with specular gradient edge."""
    x0, y0, x1, y1 = box
    out = base.convert("RGBA")

    if shadow:
        sh = Image.new("RGBA", out.size, (0, 0, 0, 0))
        sd = ImageDraw.Draw(sh)
        sd.rounded_rectangle((x0 + 2, y0 + 6, x1 + 2, y1 + 8), radius=rad, fill=(0, 0, 0, 105))
        sh = sh.filter(ImageFilter.GaussianBlur(radius=9))
        out = Image.alpha_composite(out, sh)

    # Blur background region cleanly
    pad = blur_r * 2
    cx0, cy0 = max(0, x0 - pad), max(0, y0 - pad)
    cx1, cy1 = min(out.width, x1 + pad), min(out.height, y1 + pad)
    crop = out.crop((cx0, cy0, cx1, cy1)).filter(ImageFilter.GaussianBlur(radius=blur_r))
    blurred_full = out.copy()
    blurred_full.paste(crop, (cx0, cy0))

    # Supersampled 2x rounded mask for razor-sharp corners
    mask_hi = Image.new("L", ((x1 - x0) * 2, (y1 - y0) * 2), 0)
    md = ImageDraw.Draw(mask_hi)
    md.rounded_rectangle((0, 0, mask_hi.width - 1, mask_hi.height - 1), radius=rad * 2, fill=255)
    mask = mask_hi.resize((x1 - x0, y1 - y0), Image.LANCZOS)

    # Tint overlay + subtle top-gloss sheen
    glass = blurred_full.crop((x0, y0, x1, y1)).convert("RGBA")
    tint = Image.new("RGBA", glass.size, tint_rgba)
    glass = Image.alpha_composite(glass, tint)

    sheen = Image.new("RGBA", glass.size, (0, 0, 0, 0))
    shd = ImageDraw.Draw(sheen)
    for y in range(min(32, glass.height)):
        a = int(32 * (1.0 - y / 32.0))
        shd.line([(0, y), (glass.width, y)], fill=(255, 255, 255, a))
    glass = Image.alpha_composite(glass, sheen)

    out.paste(glass, (x0, y0), mask)

    # 2x supersampled gradient border (bright specular top -> subtle bottom)
    bw, bh = (x1 - x0) * 2, (y1 - y0) * 2
    bimg = Image.new("RGBA", (bw, bh), (0, 0, 0, 0))
    bd = ImageDraw.Draw(bimg)
    bd.rounded_rectangle((1, 1, bw - 2, bh - 2), radius=rad * 2, outline=(255, 255, 255, 255), width=3)
    grad = Image.new("RGBA", (bw, bh), (0, 0, 0, 0))
    gd = ImageDraw.Draw(grad)
    for y in range(bh):
        t = y / max(1, bh - 1)
        col = tuple(int(border_top[c] * (1 - t) + border_bot[c] * t) for c in range(4))
        gd.line([(0, y), (bw, y)], fill=col)
    # Use border alpha as mask for gradient color
    b_alpha = bimg.split()[3]
    colored_border = Image.new("RGBA", (bw, bh), (0, 0, 0, 0))
    colored_border.paste(grad, (0, 0), b_alpha)
    border_lo = colored_border.resize((x1 - x0, y1 - y0), Image.LANCZOS)
    out.alpha_composite(border_lo, (x0, y0))
    return out


def make_icon_hi(kind: str, size: int, color: tuple) -> Image.Image:
    """Render ultra-crisp 4x-supersampled modern minimalist vector icon."""
    S = size * 4
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    c = color
    sw = max(6, S // 13)
    m = S // 2

    if kind == "nav":
        d.polygon([(S*0.18, S*0.52), (S*0.84, S*0.18), (S*0.50, S*0.84), (S*0.44, S*0.56)], fill=c)
    elif kind == "phone":
        # Crisp Apple/SF-style tilted phone handset drawn horizontally then rotated -42°
        tmp = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        td = ImageDraw.Draw(tmp)
        # Main curved handle body
        td.rounded_rectangle((S*0.18, S*0.44, S*0.82, S*0.64), radius=S*0.09, fill=c)
        # Left earpiece & right mouthpiece blocks curving down
        td.rounded_rectangle((S*0.14, S*0.46, S*0.33, S*0.72), radius=S*0.07, fill=c)
        td.rounded_rectangle((S*0.67, S*0.46, S*0.86, S*0.72), radius=S*0.07, fill=c)
        # Carve clean inner curve arch below center handle
        td.ellipse((S*0.30, S*0.56, S*0.70, S*0.88), fill=(0, 0, 0, 0))
        im = tmp.rotate(42, resample=Image.BICUBIC)
    elif kind == "apps":
        g = S * 0.14
        r = S * 0.08
        for ry in (0, 1):
            for cx in (0, 1):
                x0 = S*0.20 + cx*(S*0.33)
                y0 = S*0.20 + ry*(S*0.33)
                d.rounded_rectangle((x0, y0, x0+S*0.27, y0+S*0.27), radius=r, fill=c)
    elif kind == "music":
        d.ellipse((S*0.16, S*0.60, S*0.42, S*0.84), fill=c)
        d.ellipse((S*0.56, S*0.50, S*0.82, S*0.74), fill=c)
        d.rectangle((S*0.36, S*0.22, S*0.43, S*0.72), fill=c)
        d.rectangle((S*0.76, S*0.12, S*0.83, S*0.62), fill=c)
        d.polygon([(S*0.36, S*0.22), (S*0.83, S*0.12), (S*0.83, S*0.26), (S*0.36, S*0.36)], fill=c)
    elif kind == "radio":
        d.rounded_rectangle((S*0.14, S*0.34, S*0.86, S*0.80), radius=S*0.09, outline=c, width=sw)
        d.line([(S*0.28, S*0.34), (S*0.68, S*0.14)], fill=c, width=sw)
        d.ellipse((S*0.24, S*0.47, S*0.46, S*0.69), fill=c)
        d.rounded_rectangle((S*0.54, S*0.48, S*0.76, S*0.55), radius=S*0.02, fill=c)
        d.rounded_rectangle((S*0.54, S*0.61, S*0.76, S*0.68), radius=S*0.02, fill=c)
    elif kind == "map":
        d.polygon([(S*0.14, S*0.24), (S*0.38, S*0.16), (S*0.38, S*0.74), (S*0.14, S*0.84)], outline=c, width=sw)
        d.polygon([(S*0.38, S*0.16), (S*0.62, S*0.28), (S*0.62, S*0.86), (S*0.38, S*0.74)], outline=c, width=sw)
        d.polygon([(S*0.62, S*0.28), (S*0.86, S*0.18), (S*0.86, S*0.76), (S*0.62, S*0.86)], outline=c, width=sw)
    elif kind == "folder":
        d.rounded_rectangle((S*0.14, S*0.24, S*0.46, S*0.42), radius=S*0.05, fill=c)
        d.rounded_rectangle((S*0.14, S*0.34, S*0.86, S*0.78), radius=S*0.08, fill=c)
    elif kind == "power":
        d.arc((S*0.20, S*0.24, S*0.80, S*0.84), start=300, end=240, fill=c, width=sw)
        d.rounded_rectangle((m-sw//2, S*0.12, m+sw//2, S*0.50), radius=sw//2, fill=c)
    elif kind == "sun":
        d.ellipse((S*0.32, S*0.32, S*0.68, S*0.68), fill=c)
        for k in range(8):
            a = math.pi * k / 4
            d.line([
                (m + math.cos(a)*S*0.26, m + math.sin(a)*S*0.26),
                (m + math.cos(a)*S*0.40, m + math.sin(a)*S*0.40),
            ], fill=c, width=int(sw*0.8))
    elif kind == "moon":
        d.ellipse((S*0.22, S*0.20, S*0.78, S*0.78), fill=c)
        # Carve inner circle using alpha clear
        cut = Image.new("L", (S, S), 255)
        cd = ImageDraw.Draw(cut)
        cd.ellipse((S*0.38, S*0.12, S*0.92, S*0.68), fill=0)
        a = im.split()[3]
        from PIL import ImageChops
        im.putalpha(ImageChops.multiply(a, cut))
    elif kind == "play":
        d.polygon([(S*0.30, S*0.18), (S*0.30, S*0.82), (S*0.82, S*0.50)], fill=c)
    elif kind == "pause":
        d.rounded_rectangle((S*0.26, S*0.20, S*0.44, S*0.80), radius=S*0.04, fill=c)
        d.rounded_rectangle((S*0.56, S*0.20, S*0.74, S*0.80), radius=S*0.04, fill=c)
    elif kind == "prev":
        d.rounded_rectangle((S*0.20, S*0.24, S*0.31, S*0.76), radius=S*0.03, fill=c)
        d.polygon([(S*0.78, S*0.24), (S*0.78, S*0.76), (S*0.34, S*0.50)], fill=c)
    elif kind == "next":
        d.polygon([(S*0.22, S*0.24), (S*0.22, S*0.76), (S*0.66, S*0.50)], fill=c)
        d.rounded_rectangle((S*0.69, S*0.24, S*0.80, S*0.76), radius=S*0.03, fill=c)
    elif kind == "speaker":
        d.polygon([(S*0.18, S*0.40), (S*0.36, S*0.40), (S*0.56, S*0.22), (S*0.56, S*0.78), (S*0.36, S*0.60), (S*0.18, S*0.60)], fill=c)
        d.arc((S*0.50, S*0.32, S*0.76, S*0.68), start=-55, end=55, fill=c, width=int(sw*0.75))
        d.arc((S*0.44, S*0.20, S*0.88, S*0.80), start=-55, end=55, fill=c, width=int(sw*0.75))
    elif kind == "bt":
        pts = [(m, S*0.16), (S*0.70, S*0.34), (S*0.30, S*0.66), (m, S*0.84), (S*0.70, S*0.66), (S*0.30, S*0.34)]
        d.line([(m, S*0.16), (m, S*0.84)], fill=c, width=int(sw*0.8))
        d.line([(m, S*0.16), (S*0.70, S*0.34), (S*0.30, S*0.66)], fill=c, width=int(sw*0.8))
        d.line([(m, S*0.84), (S*0.70, S*0.66), (S*0.30, S*0.34)], fill=c, width=int(sw*0.8))
    elif kind == "search":
        d.ellipse((S*0.18, S*0.18, S*0.66, S*0.66), outline=c, width=sw)
        d.line([(S*0.60, S*0.60), (S*0.84, S*0.84)], fill=c, width=int(sw*1.1))
    return im.resize((size, size), Image.LANCZOS)


def fit_cover(im: Image.Image, tw: int, th: int) -> Image.Image:
    return ImageOps.fit(im.convert("RGB"), (tw, th), Image.LANCZOS)


def whiten_kwid_paint(im: Image.Image, light_mode: bool = False) -> Image.Image:
    """Subtly shift metallic silver body toward crisp Ice Cool White (Renault Kwid 1.0 RXT)."""
    im = ImageEnhance.Contrast(im).enhance(1.06)
    im = ImageEnhance.Brightness(im).enhance(1.12 if light_mode else 1.06)
    # Cool neutral studio tint for crisp white sheet metal
    r, g, b = im.split()
    if light_mode:
        r = r.point(lambda x: min(255, int(x * 1.06 + 12)))
        g = g.point(lambda x: min(255, int(x * 1.08 + 14)))
        b = b.point(lambda x: min(255, int(x * 1.12 + 18)))
    return Image.merge("RGB", (r, g, b))


def build_home_angle(raw_bg: Image.Image, theme: str) -> Image.Image:
    """Composite a complete luxury glassmorphic Home Screen frame with blurred cards + 4x icons."""
    is_light = (theme == "light")
    base = whiten_kwid_paint(fit_cover(raw_bg, W, H), light_mode=is_light).convert("RGBA")

    if is_light:
        # Bright airy daylight frosted haze on right side for ultra-clean dark typography
        veil = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        vd = ImageDraw.Draw(veil)
        for x in range(W):
            t = max(0.0, (x - 280) / 520.0)
            vd.line([(x, 0), (x, H)], fill=(238, 243, 250, int(195 * t)))
        base = Image.alpha_composite(base, veil)
        card_tint = (255, 255, 255, 148)
        b_top = (255, 255, 255, 235)
        b_bot = (148, 163, 184, 140)
        icon_col = (24, 34, 52, 245)
        accent = (37, 99, 235, 240)
        pill_tint = (255, 255, 255, 165)
    else:
        # Rich luxury obsidian-bronze vignette on right & top/bottom
        veil = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        vd = ImageDraw.Draw(veil)
        for x in range(W):
            t = max(0.0, (x - 310) / 490.0)
            vd.line([(x, 0), (x, H)], fill=(12, 10, 10, int(145 * t)))
        for y in range(60):
            vd.line([(0, y), (W, y)], fill=(8, 7, 7, int(130 * (1.0 - y / 60.0))))
        base = Image.alpha_composite(base, veil)
        card_tint = (26, 20, 18, 138)
        b_top = (255, 232, 206, 155)
        b_bot = (212, 156, 104, 72)
        icon_col = (250, 244, 238, 245)
        accent = (232, 172, 110, 240)
        pill_tint = (32, 24, 20, 150)

    # Right translucent info card
    base = draw_glass_card(base, (490, 198, 778, 308), 22, card_tint, b_top, b_bot, blur_r=16)

    # Top theme toggle pill (Sun in dark mode / Moon in light mode)
    base = draw_glass_card(base, (582, 14, 636, 46), 14, pill_tint, b_top, b_bot, blur_r=10, shadow=False)
    ic_theme = make_icon_hi("sun" if not is_light else "moon", 20, icon_col)
    base.alpha_composite(ic_theme, (599, 20))

    # Top-right Bluetooth + status icons (4x crisp!)
    ic_bt = make_icon_hi("bt", 16, icon_col)
    base.alpha_composite(ic_bt, (742, 22))
    d = ImageDraw.Draw(base)
    # Signal bars
    for i in range(3):
        d.rounded_rectangle((654 + i * 6, 30 - i * 4, 658 + i * 6, 36), radius=1, fill=icon_col)
    # Battery icon
    d.rounded_rectangle((708, 23, 730, 35), radius=2, outline=icon_col, width=1)
    d.rectangle((731, 26, 733, 32), fill=icon_col)
    d.rounded_rectangle((711, 26, 724, 32), radius=1, fill=(52, 211, 153, 240))
    # Subtle vertical hairline divider beside clock
    d.line([(708, 92), (708, 166)], fill=(accent[0], accent[1], accent[2], 140), width=1)

    # Bottom-left Now Playing frosted glass bar
    base = draw_glass_card(base, (22, 358, 478, 456), 24, card_tint, b_top, b_bot, blur_r=18)

    # Album art thumbnail (64x64 rounded)
    art_path = os.path.join(OUT, "art.raw")
    pbg = os.path.join(ASSETS, "kwid_player_bg.jpg")
    if os.path.exists(pbg):
        art_im = ImageOps.fit(Image.open(pbg).convert("RGB"), (64, 64), Image.LANCZOS).convert("RGBA")
        amask = Image.new("L", (128, 128), 0)
        ImageDraw.Draw(amask).rounded_rectangle((0, 0, 127, 127), radius=24, fill=255)
        base.paste(art_im, (38, 375), amask.resize((64, 64), Image.LANCZOS))

    # Crisp Prev / Play Circle / Next / Speaker icons inside Music bar
    base.alpha_composite(make_icon_hi("prev", 22, icon_col), (288, 396))
    base = draw_glass_card(base, (324, 378, 382, 436), 29, pill_tint, b_top, accent, blur_r=6, shadow=False)
    base.alpha_composite(make_icon_hi("play", 24, icon_col), (342, 395))
    base.alpha_composite(make_icon_hi("next", 22, icon_col), (398, 396))
    d = ImageDraw.Draw(base)
    d.line([(434, 378), (434, 436)], fill=(icon_col[0], icon_col[1], icon_col[2], 45), width=1)
    base.alpha_composite(make_icon_hi("speaker", 22, icon_col), (446, 396))

    # Bottom-right 3 tall rounded glass action tiles: Maps | Phone | Apps
    xs = (494, 592, 690)
    kinds = ("nav", "phone", "apps")
    for bx, k in zip(xs, kinds):
        base = draw_glass_card(base, (bx, 358, bx + 86, 456), 22, card_tint, b_top, b_bot, blur_r=16)
        base.alpha_composite(make_icon_hi(k, 30, icon_col), (bx + 28, 380))

    return base.convert("RGB")


def build_apps_overlay(home_img: Image.Image, theme: str) -> Image.Image:
    """Luxury frosted full-modal Apps & Controls drawer (zero paint-style boxes!)."""
    is_light = (theme == "light")
    base = home_img.convert("RGBA").filter(ImageFilter.GaussianBlur(radius=10))
    dim = Image.new("RGBA", (W, H), (242, 246, 252, 120) if is_light else (8, 8, 12, 130))
    base = Image.alpha_composite(base, dim)

    card_tint = (255, 255, 255, 165) if is_light else (24, 22, 24, 175)
    b_top = (255, 255, 255, 245) if is_light else (255, 238, 218, 160)
    b_bot = (148, 163, 184, 145) if is_light else (196, 146, 98, 70)
    base = draw_glass_card(base, (66, 58, 734, 422), 28, card_tint, b_top, b_bot, blur_r=18)

    # Close button pill
    base = draw_glass_card(base, (622, 76, 710, 110), 12, (255, 255, 255, 120) if is_light else (60, 48, 42, 160), b_top, b_bot, blur_r=6, shadow=False)

    # 2x3 sleek app tiles with glossy glowing icon badges
    tiles = [
        ("music",  (56, 189, 248)),
        ("map",    (52, 211, 153)),
        ("radio",  (251, 146, 60)),
        ("phone",  (96, 165, 250)),
        ("folder", (250, 204, 21)),
        ("power",  (248, 113, 113)),
    ]
    tx = (96, 306, 516)
    ty = (128, 268)
    tile_tint = (255, 255, 255, 175) if is_light else (38, 34, 34, 165)
    for r in range(2):
        for c in range(3):
            idx = r * 3 + c
            k, col = tiles[idx]
            x0, y0 = tx[c], ty[r]
            base = draw_glass_card(base, (x0, y0, x0 + 188, y0 + 122), 20, tile_tint, (col[0], col[1], col[2], 190), b_bot, blur_r=6, shadow=True)
            # Soft badge circle
            badge = Image.new("RGBA", (64, 64), (0, 0, 0, 0))
            ImageDraw.Draw(badge).ellipse((4, 4, 60, 60), fill=(col[0], col[1], col[2], 48 if not is_light else 36))
            badge.alpha_composite(make_icon_hi(k, 32, (col[0], col[1], col[2], 255)), (16, 16))
            base.alpha_composite(badge, (x0 + 62, y0 + 14))
    return base.convert("RGB")


def build_player_bg(theme: str) -> Image.Image:
    is_light = (theme == "light")
    pbg = os.path.join(ASSETS, "kwid_player_bg.jpg")
    base = fit_cover(Image.open(pbg), W, H).convert("RGBA")
    if is_light:
        veil = Image.new("RGBA", (W, H), (242, 246, 252, 165))
        base = Image.alpha_composite(base, veil)
        tint = (255, 255, 255, 175)
        b_top, b_bot = (255, 255, 255, 245), (148, 163, 184, 145)
    else:
        veil = Image.new("RGBA", (W, H), (6, 8, 16, 125))
        base = Image.alpha_composite(base, veil)
        tint = (16, 20, 34, 160)
        b_top, b_bot = (255, 255, 255, 125), (56, 189, 248, 95)

    # Top bar + bottom dock pre-blurred frosted glass!
    base = draw_glass_card(base, (18, 14, 782, 62), 16, tint, b_top, b_bot, blur_r=14)
    base = draw_glass_card(base, (180, 424, 620, 464), 16, tint, b_top, b_bot, blur_r=14)
    return base.convert("RGB")


def main() -> None:
    os.makedirs(OUT, exist_ok=True)
    # Prepare 4 REAL PHOTO Kwid angles (rear-3/4, rear-3/4 mirrored, front-3/4, front-3/4 mirrored)
    rear_src = Image.open(os.path.join(ASSETS, "kwid_home_bg.jpg")).convert("RGB")
    front_raw = Image.open(os.path.join(ASSETS, "kwid_car3d_blue.jpg")).convert("RGB")

    # Frame front-3/4 slightly left so right clock column stays airy & uncluttered
    front_fit = ImageOps.fit(front_raw, (960, 540), Image.LANCZOS)
    front_left = front_fit.crop((140, 30, 940, 510))
    front_mir = ImageOps.mirror(front_fit).crop((140, 30, 940, 510))

    # Rear-3/4 already framed on the left! Create a nice horizontal shift for mirror
    rear_fit = ImageOps.fit(rear_src, (960, 540), Image.LANCZOS)
    rear_left = rear_src.resize((800, 480), Image.LANCZOS)
    rear_mir = ImageOps.mirror(rear_src).resize((800, 480), Image.LANCZOS)
    # Shift mirrored rear slightly left using smooth dark edge extension
    rcanvas = rear_left.copy()
    rcrop = rear_mir.crop((240, 0, 800, 480))
    rcanvas_arr = rear_left.crop((480, 0, 800, 480)).resize((800, 480), Image.LANCZOS).filter(ImageFilter.GaussianBlur(18))
    rcanvas_arr.paste(rcrop, (0, 0))
    # Better: use mirrored front & original rear as cleanly framed angles!
    angles = [front_left, rear_left, front_mir, rear_left.transpose(Image.FLIP_LEFT_RIGHT).crop((180, 0, 800, 480)).resize((800, 480), Image.LANCZOS)]

    # Save Dark & Light theme 4-angle Home turntables + Apps drawers + Player bg
    for theme in ("dark", "light"):
        for idx, ang in enumerate(angles):
            h_img = build_home_angle(ang, theme)
            with open(os.path.join(OUT, f"home_{theme}_{idx}.raw"), "wb") as f:
                f.write(to_rgb565_bytes(h_img))
            if idx == 0:
                h_img.save(os.path.join(PREVIEW, f"v4_home_{theme}_0.png"))
            if idx == 1:
                h_img.save(os.path.join(PREVIEW, f"v4_home_{theme}_1.png"))
        apps_img = build_apps_overlay(build_home_angle(angles[1], theme), theme)
        with open(os.path.join(OUT, f"apps_{theme}.raw"), "wb") as f:
            f.write(to_rgb565_bytes(apps_img))
        apps_img.save(os.path.join(PREVIEW, f"v4_apps_{theme}.png"))

        p_img = build_player_bg(theme)
        with open(os.path.join(OUT, f"player_{theme}.raw"), "wb") as f:
            f.write(to_rgb565_bytes(p_img))

    # Clean up old v2 raw files not needed anymore
    for old in ("home_bg.raw", "player_bg.raw"):
        op = os.path.join(OUT, old)
        if os.path.exists(op):
            os.remove(op)
    print("Generated all v4.0 4x-supersampled Dark & Light glass UI assets!")


if __name__ == "__main__":
    main()
