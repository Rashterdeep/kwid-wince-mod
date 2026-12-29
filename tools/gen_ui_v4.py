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


def make_squircle_icon(kind: str, size: int, col_top: tuple, col_bot: tuple, shadow_col: tuple | None = None) -> Image.Image:
    """Create a jaw-dropping iOS / Apple CarPlay-tier glossy gradient squircle app icon (4x supersampled)."""
    S = size * 4
    pad = S // 4
    canvas = Image.new("RGBA", (S + pad * 2, S + pad * 2), (0, 0, 0, 0))

    # Soft colored ambient drop shadow underneath icon
    sh = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    sc = shadow_col if shadow_col else col_bot
    ImageDraw.Draw(sh).rounded_rectangle(
        (pad + S * 0.04, pad + S * 0.14, pad + S * 0.96, pad + S * 1.06),
        radius=int(S * 0.25),
        fill=(sc[0], sc[1], sc[2], 125),
    )
    sh = sh.filter(ImageFilter.GaussianBlur(radius=pad * 0.55))
    canvas = Image.alpha_composite(canvas, sh)

    # Smooth vertical + subtle diagonal gradient body
    grad = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    gd = ImageDraw.Draw(grad)
    for y in range(S):
        t = y / max(1, S - 1)
        r = int(col_top[0] * (1 - t) + col_bot[0] * t)
        g = int(col_top[1] * (1 - t) + col_bot[1] * t)
        b = int(col_top[2] * (1 - t) + col_bot[2] * t)
        gd.line([(0, y), (S - 1, y)], fill=(r, g, b, 255))

    # Top-left soft radial gloss sheen
    gloss = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    gld = ImageDraw.Draw(gloss)
    gld.ellipse((-S * 0.2, -S * 0.45, S * 1.2, S * 0.55), fill=(255, 255, 255, 58))
    gloss = gloss.filter(ImageFilter.GaussianBlur(radius=S * 0.08))
    grad = Image.alpha_composite(grad, gloss)

    # Crisp squircle mask + subtle specular top rim
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, S - 1, S - 1), radius=int(S * 0.26), fill=255)
    rim = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(rim).rounded_rectangle((3, 3, S - 4, S - 4), radius=int(S * 0.25), outline=(255, 255, 255, 95), width=5)
    grad = Image.alpha_composite(grad, rim)

    # Composite crisp white sculpted vector glyph centered inside squircle
    glyph_sz = int(size * 0.54)
    glyph = make_icon_hi(kind, glyph_sz, (255, 255, 255, 255)).resize((glyph_sz * 4, glyph_sz * 4), Image.LANCZOS)
    gx = (S - glyph.width) // 2
    gy = (S - glyph.height) // 2
    # Subtle glyph drop shadow for depth
    gsh = Image.new("RGBA", glyph.size, (0, 0, 0, 0))
    gsh.paste((0, 0, 0, 68), (0, 0), glyph.split()[3])
    gsh = gsh.filter(ImageFilter.GaussianBlur(radius=8))
    grad.alpha_composite(gsh, (gx, gy + 8))
    grad.alpha_composite(glyph, (gx, gy))

    icon_box = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    icon_box.paste(grad, (0, 0), mask)
    canvas.alpha_composite(icon_box, (pad, pad))
    out_w = int(round(size * 1.5))
    return canvas.resize((out_w, out_w), Image.LANCZOS)


def build_apps_overlay(home_img: Image.Image, theme: str) -> Image.Image:
    """Flagship full-bleed CarPlay / MBUX-tier Apps screen — zero clunky boxes or wireframe borders!"""
    is_light = (theme == "light")
    base = home_img.convert("RGBA").filter(ImageFilter.GaussianBlur(radius=22))
    # Deep moody atmospheric tint with subtle ambient color glow
    tint_col = (242, 245, 250, 198) if is_light else (10, 12, 18, 195)
    base = Image.alpha_composite(base, Image.new("RGBA", (W, H), tint_col))

    # Subtle ambient radial glow in upper-center behind the icon grid
    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.ellipse((140, -60, 660, 320), fill=(56, 120, 220, 28) if not is_light else (180, 205, 245, 45))
    gd.ellipse((460, 180, 860, 480), fill=(180, 110, 60, 20) if not is_light else (225, 210, 245, 35))
    glow = glow.filter(ImageFilter.GaussianBlur(radius=65))
    base = Image.alpha_composite(base, glow)

    # Sleek circular frosted Close (X) button in top-right (no big word pill box!)
    cx, cy, cr = 736, 46, 22
    c_tint = (255, 255, 255, 200) if is_light else (255, 255, 255, 30)
    c_rim = (180, 190, 205, 160) if is_light else (255, 255, 255, 70)
    base = draw_glass_card(base, (cx - cr, cy - cr, cx + cr, cy + cr), cr, c_tint, c_rim, c_rim, blur_r=8, shadow=False)
    # Crisp 4x 'X' icon
    xi = Image.new("RGBA", (64, 64), (0, 0, 0, 0))
    xd = ImageDraw.Draw(xi)
    xc = (30, 38, 52, 235) if is_light else (255, 255, 255, 235)
    xd.line([(18, 18), (46, 46)], fill=xc, width=5)
    xd.line([(46, 18), (18, 46)], fill=xc, width=5)
    base.alpha_composite(xi.resize((16, 16), Image.LANCZOS), (cx - 8, cy - 8))

    # 2x3 generous CarPlay-style glossy gradient squircle app icons (NO wireframe box borders!)
    apps = [
        ("music",  (255, 72, 128),  (186, 40, 178),  (210, 46, 140)),   # Apple Music rose-violet
        ("map",    (28, 214, 152),  (14, 138, 168),  (16, 170, 146)),   # Maps emerald-teal
        ("radio",  (255, 164, 52),  (234, 88, 46),   (240, 108, 42)),   # FM Radio amber-coral
        ("phone",  (76, 196, 255),  (32, 108, 245),  (38, 126, 242)),   # Phone sapphire-sky
        ("folder", (252, 212, 62),  (232, 148, 22),  (228, 158, 28)),   # Files warm gold
        ("power",  (124, 136, 156), (52, 60, 76),    (62, 70, 88)),     # WinCE Desktop graphite
    ]
    icon_sz = 92
    xs = (176, 400, 624)   # Icon center X
    ys = (162, 326)        # Icon center Y
    for r in range(2):
        for c in range(3):
            k, ct, cb, cs = apps[r * 3 + c]
            sq = make_squircle_icon(k, icon_sz, ct, cb, cs)
            base.alpha_composite(sq, (xs[c] - sq.width // 2, ys[r] - sq.height // 2))

    # Subtle bottom floating pill indicator (like CarPlay/iOS page dots)
    pd = ImageDraw.Draw(base)
    dc = (30, 41, 59, 120) if is_light else (255, 255, 255, 180)
    dm = (30, 41, 59, 45) if is_light else (255, 255, 255, 65)
    pd.ellipse((386, 446, 394, 454), fill=dc)
    pd.ellipse((404, 447, 410, 453), fill=dm)
    return base.convert("RGB")


def build_player_bg(theme: str) -> Image.Image:
    """Luxury frosted glass Music Player surface (4x blurred pills & hero button, zero harsh wireframe!)."""
    is_light = (theme == "light")
    pbg = os.path.join(ASSETS, "kwid_player_bg.jpg")
    base = fit_cover(Image.open(pbg), W, H).convert("RGBA")
    # Soft background blur for modern depth-of-field album backdrop
    base = base.filter(ImageFilter.GaussianBlur(radius=6))
    if is_light:
        veil = Image.new("RGBA", (W, H), (242, 246, 252, 185))
        base = Image.alpha_composite(base, veil)
        tint = (255, 255, 255, 180)
        b_top, b_bot = (255, 255, 255, 240), (148, 163, 184, 110)
        ic_col = (24, 34, 52, 240)
        hero_t, hero_b = (37, 99, 235, 255), (14, 116, 144, 255)
    else:
        veil = Image.new("RGBA", (W, H), (10, 12, 20, 165))
        base = Image.alpha_composite(base, veil)
        tint = (28, 32, 46, 145)
        b_top, b_bot = (255, 255, 255, 68), (255, 255, 255, 18)
        ic_col = (248, 250, 252, 245)
        hero_t, hero_b = (56, 189, 248, 255), (99, 102, 241, 255)

    # Top sleek frosted pill bar
    base = draw_glass_card(base, (22, 16, 778, 60), 22, tint, b_top, b_bot, blur_r=14, shadow=True)
    # Subtle back pill & playlist pill (soft fill, NO neon outline!)
    pt = (255, 255, 255, 150) if is_light else (255, 255, 255, 26)
    base = draw_glass_card(base, (30, 22, 122, 54), 16, pt, b_top, b_bot, blur_r=6, shadow=False)
    base = draw_glass_card(base, (648, 22, 770, 54), 16, pt, b_top, b_bot, blur_r=6, shadow=False)

    # Central sleek album art frame + right-side equalizer glass stage
    art_card = draw_glass_card(base, (38, 84, 762, 306), 24, (255, 255, 255, 125) if is_light else (16, 18, 28, 128), b_top, b_bot, blur_r=16, shadow=True)
    base = art_card

    # Crisp album art square on left of glass stage
    art_src = ImageOps.fit(Image.open(pbg).convert("RGB"), (168, 168), Image.LANCZOS).convert("RGBA")
    amask = Image.new("L", (336, 336), 0)
    ImageDraw.Draw(amask).rounded_rectangle((0, 0, 335, 335), radius=40, fill=255)
    ash = Image.new("RGBA", (200, 200), (0, 0, 0, 0))
    ImageDraw.Draw(ash).rounded_rectangle((16, 20, 184, 188), radius=20, fill=(0, 0, 0, 110))
    ash = ash.filter(ImageFilter.GaussianBlur(radius=10))
    base.alpha_composite(ash, (46, 98))
    base.paste(art_src, (62, 111), amask.resize((168, 168), Image.LANCZOS))

    # Transport control glass pills (NO bright cyan/white wireframe borders!)
    base = draw_glass_card(base, (62, 356, 174, 396), 20, pt, b_top, b_bot, blur_r=8, shadow=False)
    base = draw_glass_card(base, (582, 356, 738, 396), 20, pt, b_top, b_bot, blur_r=8, shadow=False)

    # Prev / Next circular soft glass buttons
    base = draw_glass_card(base, (286, 348, 342, 404), 28, pt, b_top, b_bot, blur_r=8, shadow=True)
    base.alpha_composite(make_icon_hi("prev", 22, ic_col), (303, 365))
    base = draw_glass_card(base, (458, 348, 514, 404), 28, pt, b_top, b_bot, blur_r=8, shadow=True)
    base.alpha_composite(make_icon_hi("next", 22, ic_col), (475, 365))

    # Hero glossy gradient Play/Pause button (icon drawn live in PLAYER.EXE!)
    hero = Image.new("RGBA", (144, 144), (0, 0, 0, 0))
    hd = ImageDraw.Draw(hero)
    for y in range(144):
        t = y / 143.0
        col = tuple(int(hero_t[c] * (1 - t) + hero_b[c] * t) for c in range(4))
        hd.line([(0, y), (143, y)], fill=col)
    hmask = Image.new("L", (144, 144), 0)
    ImageDraw.Draw(hmask).ellipse((0, 0, 143, 143), fill=255)
    hsh = Image.new("RGBA", (96, 96), (0, 0, 0, 0))
    ImageDraw.Draw(hsh).ellipse((12, 16, 84, 88), fill=(hero_b[0], hero_b[1], hero_b[2], 125))
    hsh = hsh.filter(ImageFilter.GaussianBlur(radius=9))
    base.alpha_composite(hsh, (352, 330))
    hcirc = Image.new("RGBA", (144, 144), (0, 0, 0, 0))
    hcirc.paste(hero, (0, 0), hmask)
    base.alpha_composite(hcirc.resize((72, 72), Image.LANCZOS), (364, 340))

    # Bottom sleek floating dock pill
    base = draw_glass_card(base, (180, 420, 620, 464), 22, tint, b_top, b_bot, blur_r=14, shadow=True)
    act = (37, 99, 235, 55) if is_light else (255, 255, 255, 38)
    base = draw_glass_card(base, (400, 426, 496, 458), 16, act, b_top, b_bot, blur_r=6, shadow=False)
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
