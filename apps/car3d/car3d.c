/* CAR3D.EXE — Real-Time Interactive 3D Renault Kwid Viewer (WinCE 6 MIPS32 LE)
 * Zero-floating-point, 16-bit Z-buffered software 3D engine!
 *
 * Features:
 *   - True 360° touch-drag orbit (yaw + pitch) with smooth momentum inertia
 *   - 16-bit Z-buffer hidden-surface removal + backface culling
 *   - Metallic directional + hemisphere + specular studio lighting
 *   - 5 live paint colors (Bronze, Zanskar Blue, Fiery Red, Silver, White)
 *   - Toggleable LED DRLs & headlights/taillights, Auto-Spin, Wireframe, Zoom -/+
 *   - ZERO FLICKER: all 3D + UI + WinCE GDI text drawn to g_memdc, single BitBlt!
 *   - HARD SAFETY: checks RVC WND every 100 ms & hides immediately when reversing.
 */

#include "kwid_mesh.h"

#ifdef HOST_PREVIEW
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
typedef unsigned int U;
typedef unsigned short u16;
typedef unsigned char u8;
#else
typedef unsigned short wchar_t;
typedef unsigned int U;
typedef unsigned short u16;
typedef unsigned char u8;
typedef void *H;

extern void *IAT[];
extern char __bss_start[], __bss_end[];

enum {
    iFindWindowW,
    iIsWindowVisible,
    iRegisterClassW,
    iCreateWindowExW,
    iDefWindowProcW,
    iShowWindow,
    iSetWindowPos,
    iInvalidateRect,
    iBeginPaint,
    iEndPaint,
    iGetDC,
    iReleaseDC,
    iCreateCompatibleDC,
    iCreateDIBSection,
    iSelectObject,
    iBitBlt,
    iDeleteDC,
    iDeleteObject,
    iCreateFontIndirectW,
    iSetBkMode,
    iSetTextColor,
    iDrawTextW,
    iPeekMessageW,
    iTranslateMessage,
    iDispatchMessageW,
    iPostQuitMessage,
    iSetTimer,
    iKillTimer,
    iSetCapture,
    iReleaseCapture,
    iSleep,
};

#define F(i, T) ((T)IAT[i])

void *memset(void *d, int c, U n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, U n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }

typedef struct { int x, y; } PT;
typedef struct { int left, top, right, bottom; } RECT;
typedef struct { H hwnd; U msg; U wp; int lp; U time; PT pt; } MSG;
typedef struct {
    U style; void *proc; int ce, we; H inst, icon, cur, bg;
    const wchar_t *menu, *cls;
} WNDCLASSW;
typedef struct { H hdc; int erase; RECT rc; int restore, incupd; u8 rgb[32]; } PAINTSTRUCT;
typedef struct { U size; int w, h; u16 planes, bpp; U comp, isz; int xp, yp; U used, imp; U masks[3]; } BMI;
typedef struct {
    int height, width, escapement, orientation, weight;
    u8 italic, underline, strikeout, charset, out_prec, clip_prec, quality, pitch;
    wchar_t face[32];
} LOGFONTW;
#endif /* !HOST_PREVIEW */

#define SCR_W 800
#define SCR_H 480
#define VP_CY 208

/* Fixed-point Q10 sine lookup (256 entries = full 360°, range -1024..1024) */
static const short sin_q64[65] = {
       0,   25,   50,   75,  100,  125,  150,  175,
     200,  224,  248,  273,  297,  320,  344,  367,
     390,  413,  436,  458,  480,  501,  523,  544,
     564,  584,  604,  623,  642,  660,  678,  695,
     712,  728,  744,  759,  774,  788,  802,  815,
     828,  840,  851,  862,  872,  882,  891,  899,
     907,  914,  921,  927,  932,  937,  941,  944,
     947,  950,  952,  953,  954,  955,  955,  955,
     955
};
/* Scaled to 1024 cleanly using exact standard quarter-wave */
static int isin256(int a) {
    a &= 255;
    int s;
    if (a < 64)       s =  sin_q64[a];
    else if (a < 128) s =  sin_q64[128 - a];
    else if (a < 192) s = -sin_q64[a - 128];
    else              s = -sin_q64[256 - a];
    return (s * 1024) / 955;
}
static int icos256(int a) { return isin256(a + 64); }

/* Fast integer sqrt (for lighting normalization) */
static int isqrt(U v) {
    U r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
        b >>= 2;
    }
    return (int)r;
}

/* Paint presets (R, G, B) */
#define NUM_PAINTS 5
static const u8 g_paints[NUM_PAINTS][3] = {
    { 176, 118,  76 }, /* Outback Bronze */
    {  36, 116, 206 }, /* Zanskar Blue */
    { 196,  42,  46 }, /* Fiery Red */
    { 182, 192, 206 }, /* Moonlight Silver */
    { 228, 232, 238 }, /* Ice Cool White */
};

/* State */
static u16 g_bg[SCR_W * SCR_H];
static u16 g_fb[SCR_W * SCR_H];
static u16 g_zbuf[SCR_W * SCR_H];
static int g_tv[KWID_NUM_VERTS][3]; /* view-space x,y,z */
static int g_sx[KWID_NUM_VERTS];    /* screen x */
static int g_sy[KWID_NUM_VERTS];    /* screen y */
static int g_sz[KWID_NUM_VERTS];    /* depth 0..65535 */

static int g_yaw = 38;     /* 0..255 (= 0..360°) */
static int g_yaw_q8 = 38 * 256;
static int g_vel_yaw = 0;  /* inertia Q8 per tick */
static int g_pitch = 16;   /* -8..56 (= -11°..+78°) */
static int g_dist = 675;   /* camera distance (360..900) */
static int g_paint = 0;    /* 0..4 */
static int g_lights = 1;
static int g_auto_spin = 1;
static int g_wire = 0;

static u16 rgb565(int r, int g, int b) {
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;
    return (u16)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static void blend_px(int x, int y, int r, int g, int b, int a) {
    if ((U)x >= SCR_W || (U)y >= SCR_H || a <= 0) return;
    if (a >= 255) { g_fb[y * SCR_W + x] = rgb565(r, g, b); return; }
    u16 dst = g_fb[y * SCR_W + x];
    int dr = ((dst >> 11) & 0x1F) * 255 / 31;
    int dg = ((dst >> 5) & 0x3F) * 255 / 63;
    int db = (dst & 0x1F) * 255 / 31;
    int inv = 255 - a;
    g_fb[y * SCR_W + x] = rgb565(
        (r * a + dr * inv) >> 8,
        (g * a + dg * inv) >> 8,
        (b * a + db * inv) >> 8
    );
}

static void draw_rr(int x, int y, int w, int h, int rad, int r, int g, int b, int a) {
    int r2 = rad * rad;
    for (int j = y; j < y + h; j++) {
        int dy = j < y + rad ? (y + rad) - j : (j >= y + h - rad ? j - (y + h - rad - 1) : 0);
        for (int i = x; i < x + w; i++) {
            int dx = i < x + rad ? (x + rad) - i : (i >= x + w - rad ? i - (x + w - rad - 1) : 0);
            if (dx > 0 && dy > 0) {
                int d2 = dx * dx + dy * dy;
                if (d2 > r2) continue;
                int aa = (r2 - d2 < rad * 2) ? (a * (r2 - d2) / (rad * 2)) : a;
                blend_px(i, j, r, g, b, aa);
            } else blend_px(i, j, r, g, b, a);
        }
    }
}

static void draw_rr_border(int x, int y, int w, int h, int rad, int r, int g, int b, int a) {
    int r2 = rad * rad, ri2 = (rad - 1) * (rad - 1);
    for (int j = y; j < y + h; j++) {
        int dy = j < y + rad ? (y + rad) - j : (j >= y + h - rad ? j - (y + h - rad - 1) : 0);
        for (int i = x; i < x + w; i++) {
            int dx = i < x + rad ? (x + rad) - i : (i >= x + w - rad ? i - (x + w - rad - 1) : 0);
            if (dx > 0 && dy > 0) {
                int d2 = dx * dx + dy * dy;
                if (d2 <= r2 && d2 >= ri2) blend_px(i, j, r, g, b, a);
            } else if (i == x || i == x + w - 1 || j == y || j == y + h - 1)
                blend_px(i, j, r, g, b, a);
        }
    }
}

static void fill_circle(int cx, int cy, int rad, int r, int g, int b, int a) {
    int r2 = rad * rad;
    for (int dy = -rad; dy <= rad; dy++)
        for (int dx = -rad; dx <= rad; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= r2) {
                int aa = (r2 - d2 < rad * 2) ? (a * (r2 - d2) / (rad * 2)) : a;
                blend_px(cx + dx, cy + dy, r, g, b, aa);
            }
        }
}

static void ring_circle(int cx, int cy, int rad, int thick, int r, int g, int b, int a) {
    int ro2 = rad * rad, ri2 = (rad - thick) * (rad - thick);
    for (int dy = -rad; dy <= rad; dy++)
        for (int dx = -rad; dx <= rad; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= ro2 && d2 >= ri2) blend_px(cx + dx, cy + dy, r, g, b, a);
        }
}

static void draw_line_rgb(int x0, int y0, int x1, int y1, u16 col) {
    int dx = x1 - x0; if (dx < 0) dx = -dx;
    int dy = y1 - y0; if (dy < 0) dy = -dy;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (int guard = 0; guard < 1200; guard++) {
        if ((U)x0 < SCR_W && (U)y0 < SCR_H) g_fb[y0 * SCR_W + x0] = col;
        if (x0 == x1 && y0 == y1) break;
        int e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

/* Precompute rich dark showroom background gradient with horizon glow */
static void build_studio_bg(void) {
    for (int y = 0; y < SCR_H; y++) {
        int dy = y - 245;
        for (int x = 0; x < SCR_W; x++) {
            int dx = (x - 400) >> 1;
            int d2 = dx * dx + dy * dy;
            int glow = 0;
            if (d2 < 90000) glow = (90000 - d2) / 1900;
            int r = 10 + glow / 2;
            int g = 15 + glow;
            int b = 26 + glow + (glow >> 1);
            if (y > 265) {
                int f = (y - 265);
                r += f / 24;
                g += f / 18;
                b += f / 14;
            }
            g_bg[y * SCR_W + x] = rgb565(r, g, b);
        }
    }
}

/* Fast edge-function triangle rasterizer with 16-bit Z-buffer */
static void raster_tri_z(
    int x0, int y0, int z0,
    int x1, int y1, int z1,
    int x2, int y2, int z2,
    u16 col
) {
    int area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (area == 0) return;

    int minx = x0; if (x1 < minx) minx = x1; if (x2 < minx) minx = x2;
    int maxx = x0; if (x1 > maxx) maxx = x1; if (x2 > maxx) maxx = x2;
    int miny = y0; if (y1 < miny) miny = y1; if (y2 < miny) miny = y2;
    int maxy = y0; if (y1 > maxy) maxy = y1; if (y2 > maxy) maxy = y2;
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx >= SCR_W) maxx = SCR_W - 1;
    if (maxy >= SCR_H) maxy = SCR_H - 1;
    if (minx > maxx || miny > maxy) return;

    /* Ensure positive area for consistent inside test */
    if (area < 0) {
        int t;
        t = x1; x1 = x2; x2 = t;
        t = y1; y1 = y2; y2 = t;
        t = z1; z1 = z2; z2 = t;
        area = -area;
    }

    int a01 = y0 - y1, b01 = x1 - x0;
    int a12 = y1 - y2, b12 = x2 - x1;
    int a20 = y2 - y0, b20 = x0 - x2;

    int w0_row = a12 * (minx - x1) + b12 * (miny - y1);
    int w1_row = a20 * (minx - x2) + b20 * (miny - y2);
    int w2_row = a01 * (minx - x0) + b01 * (miny - y0);

    /* Use average triangle Z for super-fast MIPS inner loop?
       No — linear Z per pixel keeps intersections razor-clean! */
    int dz0 = z1 - z0;
    int dz1 = z2 - z0;
    /* dZ/dX and dZ/dY in Q8 fixed-point */
    int dzdx = ((dz0 * (y2 - y0) - dz1 * (y1 - y0)) << 8) / area;
    int dzdy = ((dz1 * (x1 - x0) - dz0 * (x2 - x0)) << 8) / area;
    int z_row = (z0 << 8) + (minx - x0) * dzdx + (miny - y0) * dzdy;

    for (int y = miny; y <= maxy; y++) {
        int w0 = w0_row, w1 = w1_row, w2 = w2_row;
        int zq = z_row;
        u16 *fb_r = &g_fb[y * SCR_W];
        u16 *zb_r = &g_zbuf[y * SCR_W];
        for (int x = minx; x <= maxx; x++) {
            if ((w0 | w1 | w2) >= 0) {
                int zv = zq >> 8;
                if ((U)zv < 65535u && (u16)zv < zb_r[x]) {
                    zb_r[x] = (u16)zv;
                    fb_r[x] = col;
                }
            }
            w0 += a12; w1 += a20; w2 += a01;
            zq += dzdx;
        }
        w0_row += b12; w1_row += b20; w2_row += b01;
        z_row += dzdy;
    }
}

/* Shade a triangle in view space with studio key + fill + rim + specular highlight */
static u16 shade_face(int mat, int nx, int ny, int nz) {
    /* Light directions (normalized * 256):
       Key light from upper-right-front, Fill light from left-front, Rim from top-rear */
    int ldot = (nx * 110 + ny * 180 + nz * 145) >> 8; /* -256..256 */
    if (ldot < 0) ldot = 0;
    int fill = (nx * -150 + ny * 60 + nz * 100) >> 8;
    if (fill < 0) fill = 0;
    int rim = (nz < 0) ? 0 : ((256 - nz) >> 1);

    /* View-space halfway specular (camera sits along +Z!) */
    int spec = 0;
    if (nz > 0) {
        int hdot = (nx * 55 + ny * 110 + nz * 224) >> 8;
        if (hdot > 180) {
            int s = hdot - 180;
            spec = (s * s) >> 5; /* sharp glossy highlight */
        }
    }

    int br, bg, bb;
    int amb = 68, kd = 185, ks = 18;
    switch (mat) {
    case MAT_BODY:
        br = g_paints[g_paint][0];
        bg = g_paints[g_paint][1];
        bb = g_paints[g_paint][2];
        amb = 66; kd = 195; ks = 115;
        break;
    case MAT_CLADDING:
        br = 34; bg = 36; bb = 40;
        amb = 90; kd = 120; ks = 18;
        break;
    case MAT_GLASS:
        /* Sleek dark tinted blue-sky glass reflection */
        br = 26 + (ny > 0 ? (ny * 28) / 256 : 0);
        bg = 44 + (ny > 0 ? (ny * 46) / 256 : 0);
        bb = 68 + (ny > 0 ? (ny * 64) / 256 : 0);
        amb = 135; kd = 100; ks = 195;
        break;
    case MAT_SILVER:
        br = 190; bg = 198; bb = 212;
        amb = 95; kd = 165; ks = 160;
        break;
    case MAT_TIRE:
        br = 26; bg = 28; bb = 32;
        amb = 90; kd = 110; ks = 8;
        break;
    case MAT_DRL:
        if (g_lights) return rgb565(240, 252, 255);
        br = 110; bg = 125; bb = 140; amb = 110; kd = 120; ks = 80;
        break;
    case MAT_TAIL:
        if (g_lights) return rgb565(255, 58, 52);
        br = 120; bg = 24; bb = 26; amb = 95; kd = 135; ks = 60;
        break;
    case MAT_GRILLE:
        br = 18; bg = 20; bb = 24;
        amb = 80; kd = 90; ks = 12;
        break;
    case MAT_FLOOR:
        br = 20; bg = 26; bb = 38;
        amb = 115; kd = 75; ks = 35;
        break;
    case MAT_RING:
        return rgb565(46, 204, 248);
    default:
        br = 160; bg = 160; bb = 160;
    }

    int lit = amb + (ldot * kd) / 256 + (fill * 65) / 256;
    int r = (br * lit) / 256 + (spec * ks) / 256 + (rim * 18) / 256;
    int g = (bg * lit) / 256 + (spec * ks) / 256 + (rim * 28) / 256;
    int b = (bb * lit) / 256 + (spec * ks) / 256 + (rim * 42) / 256;
    return rgb565(r, g, b);
}

static void render_scene(void) {
    memcpy(g_fb, g_bg, SCR_W * SCR_H * 2);
    memset(g_zbuf, 0xFF, SCR_W * SCR_H * 2);

    int cy = icos256(g_yaw), sy = isin256(g_yaw);
    int cp = icos256(g_pitch), sp = isin256(g_pitch);
    const int fov = 620;

    /* Transform all vertices into view space and project */
    for (int i = 0; i < KWID_NUM_VERTS; i++) {
        int x = kwid_verts[i][0];
        int y = kwid_verts[i][1];
        int z = kwid_verts[i][2];

        /* Rotate around Y (yaw) */
        int x1 = (x * cy + z * sy) >> 10;
        int z1 = (-x * sy + z * cy) >> 10;
        /* Rotate around X (pitch) */
        int y2 = (y * cp - z1 * sp) >> 10;
        int z2 = (y * sp + z1 * cp) >> 10;

        /* Camera sits at +dist looking toward origin along -Z */
        int depth = g_dist - z2;
        if (depth < 80) depth = 80;
        g_tv[i][0] = x1;
        g_tv[i][1] = y2;
        g_tv[i][2] = depth;
        g_sx[i] = 400 + (x1 * fov) / depth;
        g_sy[i] = VP_CY - (y2 * fov) / depth;
        int sz = (depth * 40);
        if (sz < 0) sz = 0; else if (sz > 65534) sz = 65534;
        g_sz[i] = sz;
    }

    /* Draw triangles */
    for (int i = 0; i < KWID_NUM_TRIS; i++) {
        int i0 = kwid_tris[i][0];
        int i1 = kwid_tris[i][1];
        int i2 = kwid_tris[i][2];
        int mat = kwid_tris[i][3];

        int x0 = g_sx[i0], y0 = g_sy[i0];
        int x1 = g_sx[i1], y1 = g_sy[i1];
        int x2 = g_sx[i2], y2 = g_sy[i2];

        /* View-space face normal via cross product (v1 - v0) x (v2 - v0) */
        int ux = g_tv[i1][0] - g_tv[i0][0];
        int uy = g_tv[i1][1] - g_tv[i0][1];
        int uz = g_tv[i1][2] - g_tv[i0][2]; /* note: depth increases away */
        int vx = g_tv[i2][0] - g_tv[i0][0];
        int vy = g_tv[i2][1] - g_tv[i0][1];
        int vz = g_tv[i2][2] - g_tv[i0][2];

        /* Convert depth back to right-handed +Z toward viewer */
        int ruz = -uz, rvz = -vz;
        int nx = uy * rvz - ruz * vy;
        int ny = ruz * vx - ux * rvz;
        int nz = ux * vy - uy * vx;

        /* Skip backface unless floor/ring or wireframe */
        int scr_cross = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
        if (!g_wire && mat != MAT_FLOOR && mat != MAT_RING) {
            /* In screen Y-down coords, CCW front faces have negative cross */
            if (nz <= 0 && scr_cross >= 0) continue;
            if (nz <= 0) continue;
        } else if (g_wire && (mat == MAT_FLOOR)) {
            continue;
        }

        if (g_wire) {
            u16 wc = (mat == MAT_RING) ? rgb565(250, 200, 90) : rgb565(72, 212, 250);
            draw_line_rgb(x0, y0, x1, y1, wc);
            draw_line_rgb(x1, y1, x2, y2, wc);
            draw_line_rgb(x2, y2, x0, y0, wc);
            continue;
        }

        int nlen = isqrt((U)(nx * nx + ny * ny + nz * nz));
        if (nlen < 1) nlen = 1;
        nx = (nx * 256) / nlen;
        ny = (ny * 256) / nlen;
        nz = (nz * 256) / nlen;
        if (mat == MAT_FLOOR || mat == MAT_RING) {
            if (nz < 0) { nx = -nx; ny = -ny; nz = -nz; }
        }
        /* Slight Z bias so turntable ring renders cleanly above floor */
        int zoff = (mat == MAT_RING) ? -120 : ((mat == MAT_FLOOR) ? 200 : 0);
        u16 col = shade_face(mat, nx, ny, nz);
        raster_tri_z(x0, y0, g_sz[i0] + zoff, x1, y1, g_sz[i1] + zoff, x2, y2, g_sz[i2] + zoff, col);
    }

    /* Overlay sleek floating glass UI chrome */
    /* Top-left < HOME pill */
    draw_rr(18, 16, 114, 38, 12, 14, 20, 32, 200);
    draw_rr_border(18, 16, 114, 38, 12, 56, 189, 248, 160);

    /* Top-right compact info pill */
    draw_rr(546, 16, 236, 38, 12, 14, 20, 32, 190);
    draw_rr_border(546, 16, 236, 38, 12, 255, 255, 255, 75);

    /* Bottom glass control dock */
    draw_rr(18, 404, 764, 58, 18, 12, 18, 30, 210);
    draw_rr_border(18, 404, 764, 58, 18, 56, 189, 248, 120);

    /* 5 Paint swatches */
    for (int i = 0; i < NUM_PAINTS; i++) {
        int cx = 56 + i * 44, cy2 = 433;
        fill_circle(cx, cy2, 14, g_paints[i][0], g_paints[i][1], g_paints[i][2], 255);
        if (i == g_paint) ring_circle(cx, cy2, 18, 2, 255, 255, 255, 245);
        else ring_circle(cx, cy2, 14, 1, 255, 255, 255, 95);
    }

    /* Divider */
    draw_rr(268, 416, 1, 34, 0, 255, 255, 255, 55);

    /* Buttons: LIGHTS | SPIN | WIRE | - | + */
    draw_rr(286, 415, 108, 36, 10, g_lights ? 14 : 24, g_lights ? 116 : 32, g_lights ? 144 : 46, 220);
    draw_rr_border(286, 415, 108, 36, 10, g_lights ? 125 : 90, g_lights ? 211 : 100, g_lights ? 252 : 120, 170);

    draw_rr(404, 415, 102, 36, 10, g_auto_spin ? 14 : 24, g_auto_spin ? 116 : 32, g_auto_spin ? 144 : 46, 220);
    draw_rr_border(404, 415, 102, 36, 10, g_auto_spin ? 125 : 90, g_auto_spin ? 211 : 100, g_auto_spin ? 252 : 120, 170);

    draw_rr(516, 415, 96, 36, 10, g_wire ? 14 : 24, g_wire ? 116 : 32, g_wire ? 144 : 46, 220);
    draw_rr_border(516, 415, 96, 36, 10, g_wire ? 125 : 90, g_wire ? 211 : 100, g_wire ? 252 : 120, 170);

    draw_rr(626, 415, 64, 36, 10, 26, 36, 52, 225);
    draw_rr_border(626, 415, 64, 36, 10, 56, 189, 248, 130);

    draw_rr(700, 415, 64, 36, 10, 26, 36, 52, 225);
    draw_rr_border(700, 415, 64, 36, 10, 56, 189, 248, 130);
}

#ifdef HOST_PREVIEW
int main(int argc, char **argv) {
    if (argc > 1) g_yaw = atoi(argv[1]);
    if (argc > 2) g_pitch = atoi(argv[2]);
    if (argc > 3) g_paint = atoi(argv[3]);
    if (argc > 4) g_wire = atoi(argv[4]);
    const char *out = (argc > 5) ? argv[5] : "/tmp/car3d.ppm";
    build_studio_bg();
    render_scene();
    FILE *f = fopen(out, "wb");
    if (!f) return 1;
    fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H);
    for (int i = 0; i < SCR_W * SCR_H; i++) {
        u16 p = g_fb[i];
        unsigned char rgb[3] = {
            (unsigned char)(((p >> 11) & 0x1F) * 255 / 31),
            (unsigned char)(((p >> 5) & 0x3F) * 255 / 63),
            (unsigned char)((p & 0x1F) * 255 / 31),
        };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    return 0;
}
#else
/* ========== WinCE 6 Runtime ========== */
static H g_hwnd, g_memdc, g_bmp;
static u16 *g_dib;
static H g_fnt_lbl, g_fnt_tiny;
static int g_dragging, g_last_x, g_last_y, g_hidden_rvc, g_running = 1;

static void wcpy(wchar_t *d, const wchar_t *s, int m) {
    int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0;
}

static H make_font(int h, int w) {
    LOGFONTW lf; memset(&lf, 0, sizeof(lf));
    lf.height = -h; lf.weight = w; lf.quality = 4; wcpy(lf.face, u"Tahoma", 32);
    return F(iCreateFontIndirectW, H(*)(const LOGFONTW *))(&lf);
}

static void draw_txt(H dc, H fnt, int x, int y, int w, int h, const wchar_t *s, U bgr, U fmt) {
    RECT rc; rc.left = x; rc.top = y; rc.right = x + w; rc.bottom = y + h;
    F(iSelectObject, H(*)(H, H))(dc, fnt);
    F(iSetTextColor, U(*)(H, U))(dc, bgr);
    /* 0x800 = DT_NOPREFIX so '&' never renders as '_' */
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, s, -1, &rc, fmt | 0x800u);
}

static void paint_all(H dc) {
    /* 1. Render 3D scene + glass buttons into g_dib (backed by g_memdc) */
    render_scene();
    memcpy(g_dib, g_fb, SCR_W * SCR_H * 2);

    /* 2. Draw ALL text directly onto g_memdc (OFFSCREEN!) — ZERO FLICKER! */
    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);
    draw_txt(g_memdc, g_fnt_lbl, 18, 16, 114, 38, u"<  HOME", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_tiny, 554, 16, 220, 38, u"Drag 360\u00B0  -  Renault Kwid 3D", 0x00F0E0D0u, 0x25);

    draw_txt(g_memdc, g_fnt_lbl, 286, 415, 108, 36, g_lights ? u"LIGHTS ON" : u"LIGHTS OFF", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 404, 415, 102, 36, g_auto_spin ? u"SPIN ON" : u"SPIN OFF", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 516, 415, 96, 36,  g_wire ? u"SOLID" : u"WIRE", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 626, 415, 64, 36,  u"ZOOM -", 0x00FCE37Du, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 700, 415, 64, 36,  u"ZOOM +", 0x00FCE37Du, 0x25);

    /* 3. ONE atomic BitBlt to the screen DC */
    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    switch (msg) {
    case 0x0014: /* WM_ERASEBKGND — suppress flicker! */
        return 1;
    case 0x000F: {
        PAINTSTRUCT ps;
        H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        paint_all(dc);
        F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps);
        return 0;
    }
    case 0x0201: { /* WM_LBUTTONDOWN */
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        /* Check top/bottom buttons first */
        if (x >= 18 && x < 132 && y >= 16 && y < 56) {
            g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0;
        }
        if (y >= 404) {
            for (int i = 0; i < NUM_PAINTS; i++) {
                int cx = 56 + i * 44;
                if (x >= cx - 22 && x < cx + 22) { g_paint = i; break; }
            }
            if (x >= 286 && x < 394) g_lights = !g_lights;
            else if (x >= 404 && x < 506) g_auto_spin = !g_auto_spin;
            else if (x >= 516 && x < 612) g_wire = !g_wire;
            else if (x >= 626 && x < 690) { g_dist += 55; if (g_dist > 840) g_dist = 840; }
            else if (x >= 700 && x < 764) { g_dist -= 55; if (g_dist < 360) g_dist = 360; }
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        g_dragging = 1;
        g_auto_spin = 0;
        g_vel_yaw = 0;
        g_last_x = x;
        g_last_y = y;
        F(iSetCapture, H(*)(H))(h);
        return 0;
    }
    case 0x0200: { /* WM_MOUSEMOVE */
        if (g_dragging) {
            int x = (short)(lp & 0xFFFF);
            int y = (short)((lp >> 16) & 0xFFFF);
            int dx = x - g_last_x;
            int dy = y - g_last_y;
            g_last_x = x;
            g_last_y = y;
            g_yaw_q8 = (g_yaw_q8 + dx * 128) & 0xFFFF;
            g_yaw = (g_yaw_q8 >> 8) & 255;
            g_vel_yaw = dx * 85;
            g_pitch += dy / 3;
            if (g_pitch < -4) g_pitch = -4;
            if (g_pitch > 52) g_pitch = 52;
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        }
        return 0;
    }
    case 0x0202: /* WM_LBUTTONUP */
        if (g_dragging) { g_dragging = 0; F(iReleaseCapture, int(*)(void))(); }
        return 0;
    case 0x0113: { /* WM_TIMER (40ms -> smooth 25 FPS max on MIPS!) */
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"RVC WND", 0);
        int on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (on && !g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 0); g_hidden_rvc = 1; }
        else if (!on && g_hidden_rvc) {
            F(iShowWindow, int(*)(H, int))(h, 5);
            F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u);
            g_hidden_rvc = 0;
        }
        if (!g_hidden_rvc && !g_dragging) {
            int dirty = 0;
            if (g_auto_spin) {
                g_yaw_q8 = (g_yaw_q8 + 384) & 0xFFFF; /* smooth ~1.5°/tick */
                g_yaw = (g_yaw_q8 >> 8) & 255;
                dirty = 1;
            } else if (g_vel_yaw > 16 || g_vel_yaw < -16) {
                g_yaw_q8 = (g_yaw_q8 + g_vel_yaw) & 0xFFFF;
                g_yaw = (g_yaw_q8 >> 8) & 255;
                g_vel_yaw = (g_vel_yaw * 9) / 10;
                dirty = 1;
            }
            if (dirty) F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        }
        return 0;
    }
    case 0x0002:
        F(iPostQuitMessage, void(*)(int))(0);
        return 0;
    }
    return F(iDefWindowProcW, int(*)(H, U, U, int))(h, msg, wp, lp);
}

__attribute__((section(".text.entry")))
int entry(H inst, H prev, const wchar_t *cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    memset(__bss_start, 0, (U)(__bss_end - __bss_start));
    g_yaw = 36; g_yaw_q8 = 36 * 256;
    g_pitch = 16; g_dist = 675;
    g_paint = 0; g_lights = 1; g_auto_spin = 1; g_wire = 0;

    build_studio_bg();

    H sdc = F(iGetDC, H(*)(H))(0);
    BMI bi; memset(&bi, 0, sizeof(bi));
    bi.size = 40; bi.w = SCR_W; bi.h = -SCR_H; bi.planes = 1; bi.bpp = 16; bi.comp = 3;
    bi.masks[0] = 0xF800; bi.masks[1] = 0x07E0; bi.masks[2] = 0x001F;
    g_bmp = F(iCreateDIBSection, H(*)(H, const BMI *, U, void **, H, U))(sdc, &bi, 0, (void **)&g_dib, 0, 0);
    g_memdc = F(iCreateCompatibleDC, H(*)(H))(sdc);
    F(iReleaseDC, int(*)(H, H))(0, sdc);
    if (!g_bmp || !g_dib || !g_memdc) return 2;
    F(iSelectObject, H(*)(H, H))(g_memdc, g_bmp);

    g_fnt_lbl  = make_font(13, 700);
    g_fnt_tiny = make_font(13, 400);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidCar3D";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidCar3D", u"KWID 3D", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
    );
    if (!g_hwnd) return 3;

    F(iShowWindow, int(*)(H, int))(g_hwnd, 5);
    F(iSetTimer, U(*)(H, U, U, void *))(g_hwnd, 1, 50, 0);

    MSG msg;
    while (g_running) {
        while (F(iPeekMessageW, int(*)(MSG *, H, U, U, U))(&msg, 0, 0, 0, 1)) {
            if (msg.msg == 0x0012) { g_running = 0; break; }
            F(iTranslateMessage, int(*)(const MSG *))(&msg);
            F(iDispatchMessageW, int(*)(const MSG *))(&msg);
        }
        F(iSleep, void(*)(U))(15);
    }

    F(iKillTimer, int(*)(H, U))(g_hwnd, 1);
    F(iDeleteObject, int(*)(H))(g_fnt_lbl);
    F(iDeleteObject, int(*)(H))(g_fnt_tiny);
    F(iDeleteDC, int(*)(H))(g_memdc);
    F(iDeleteObject, int(*)(H))(g_bmp);
    return 0;
}
#endif /* !HOST_PREVIEW */
