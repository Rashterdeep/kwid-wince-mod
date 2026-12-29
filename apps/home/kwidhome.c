/* KWIDHOME.EXE — Modern 800x480 automotive home screen for Renault Kwid MediaNav (LAN5200WR2).
 * Built for WinCE 6.0 MIPS32 LE with no WinCE SDK (clang + ld.lld via tools/mkpe_mips.py).
 *
 * Safety:
 *   - Runs entirely from \MD\KWIDHOME.EXE (modifies ZERO internal files).
 *   - Checks FindWindowW(u"RVC WND", 0) every 100 ms and IMMEDIATELY hides when reversing.
 *   - Big EXIT button returns cleanly to the Windows CE desktop anytime.
 *   - Writes \MD\KWIDHOME_LOG.TXT and optional read-only GPS probe to \MD\GPS_LOG.TXT.
 *
 * Host preview:
 *   cc -O2 -DHOST_PREVIEW apps/home/kwidhome.c -lm -o /tmp/preview && /tmp/preview /tmp/preview.ppm
 */

#ifdef HOST_PREVIEW
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
typedef uint16_t wchar_t_u;
typedef unsigned int U;
typedef unsigned short u16;
typedef unsigned char u8;
#else
typedef unsigned short wchar_t;
typedef unsigned short wchar_t_u;
typedef unsigned int U;
typedef unsigned short u16;
typedef unsigned char u8;
typedef void *H;

extern void *IAT[];
extern char __bss_start[], __bss_end[];

enum {
    iCreateFileW,
    iReadFile,
    iWriteFile,
    iCloseHandle,
    iGetLastError,
    iGetCommState,
    iSetCommState,
    iSetCommTimeouts,
    iCreateProcessW,
    iGetLocalTime,
    iGlobalMemoryStatus,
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
    iSleep,
};

#define F(i, T) ((T)IAT[i])

void *memset(void *d, int c, U n) {
    u8 *p = (u8 *)d;
    while (n--) *p++ = (u8)c;
    return d;
}

void *memcpy(void *d, const void *s, U n) {
    u8 *p = (u8 *)d;
    const u8 *q = (const u8 *)s;
    while (n--) *p++ = *q++;
    return d;
}

typedef struct { int x, y; } PT;
typedef struct { int left, top, right, bottom; } RECT;
typedef struct { H hwnd; U msg; U wp; int lp; U time; PT pt; } MSG;
typedef struct {
    U style; void *proc; int ce, we; H inst, icon, cur, bg;
    const wchar_t *menu, *cls;
} WNDCLASSW;
typedef struct {
    H hdc; int erase; RECT rc; int restore, incupd; u8 rgb[32];
} PAINTSTRUCT;
typedef struct {
    U size; int w, h; u16 planes, bpp; U comp, isz; int xp, yp; U used, imp; U masks[3];
} BMI;
typedef struct {
    u16 year, month, dow, day, hour, minute, second, ms;
} SYSTEMTIME;
typedef struct {
    U length, mem_load, total_phys, avail_phys, total_page, avail_page, total_virt, avail_virt;
} MEMSTAT;
typedef struct {
    int height, width, escapement, orientation, weight;
    u8 italic, underline, strikeout, charset, out_prec, clip_prec, quality, pitch;
    wchar_t face[32];
} LOGFONTW;
typedef struct {
    H proc, thread; U pid, tid;
} PROCINFO;
typedef struct {
    U read_interval;
    U read_mult;
    U read_const;
    U write_mult;
    U write_const;
} COMMTIMEOUTS;
typedef struct {
    U DCBlength;
    U BaudRate;
    U flags;
    u16 wReserved;
    u16 XonLim;
    u16 XoffLim;
    u8 ByteSize;
    u8 Parity;
    u8 StopBits;
    char XonChar, XoffChar, ErrorChar, EofChar, EvtChar;
    u16 wReserved1;
} DCB;
#endif /* !HOST_PREVIEW */

/* ========== Constants & Layout (800x480) ========== */
#define SCR_W 800
#define SCR_H 480

typedef struct {
    int x, y, w, h;
    u8 r, g, b;       /* Accent RGB */
    int id;
    const char *label;
    const char *sub;
} Tile;

enum {
    ID_MUSIC = 1,
    ID_VIDEO,
    ID_MAPS,
    ID_FILES,
    ID_STOCK,
    ID_EXIT,
    ID_PREV,
    ID_PLAY,
    ID_NEXT,
    ID_DOCK_EXPLORER,
    ID_DOCK_GPS,
    ID_DOCK_STOCK,
    ID_DOCK_EXIT,
};

static const Tile g_tiles[6] = {
    { 352,  76, 136, 152,  34, 211, 238, ID_MUSIC, "Music",    "Audio / USB"  },
    { 498,  76, 136, 152, 192, 132, 252, ID_VIDEO, "Video",    "Player"       },
    { 644,  76, 136, 152,  52, 211, 153, ID_MAPS,  "Maps",     "GPS / COM4"   },
    { 352, 244, 136, 152, 251, 191,  36, ID_FILES, "Files",    "Explorer"     },
    { 498, 244, 136, 152, 251, 146,  60, ID_STOCK, "Renault",  "Stock UI"     },
    { 644, 244, 136, 152, 248, 113, 113, ID_EXIT,  "Exit",     "WinCE Desk"   },
};

/* Global framebuffer (800*480*2 = 768 KB) */
static u16 g_fb[SCR_W * SCR_H];

static int isqrt_i(int n) {
    if (n <= 0) return 0;
    int x = n, y = (x + 1) >> 1;
    while (y < x) { x = y; y = (x + n / x) >> 1; }
    return x;
}

static u16 rgb565(int r, int g, int b) {
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;
    return (u16)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

/* Ordered 4x4 Bayer dithering keeps 16-bit gradients smooth on WinCE panels */
static const signed char bayer4[16] = {
    -8,  0, -6,  2,
     4, -4,  6, -2,
    -5,  3, -7,  1,
     7, -1,  5, -3
};

static u16 rgb565_dither(int x, int y, int r, int g, int b) {
    int d = bayer4[((y & 3) << 2) | (x & 3)] >> 1;
    return rgb565(r + d, g + (d >> 1), b + d);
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

static void fill_rect(int x, int y, int w, int h, int r, int g, int b, int a) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            blend_px(i, j, r, g, b, a);
}

static void draw_round_rect(int x, int y, int w, int h, int rad, int r, int g, int b, int a) {
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w) > SCR_W ? SCR_W : (x + w);
    int y1 = (y + h) > SCR_H ? SCR_H : (y + h);
    int r2 = rad * rad;
    for (int j = y0; j < y1; j++) {
        int dy = 0;
        if (j < y + rad) dy = (y + rad) - j;
        else if (j >= y + h - rad) dy = j - (y + h - rad - 1);
        for (int i = x0; i < x1; i++) {
            int dx = 0;
            if (i < x + rad) dx = (x + rad) - i;
            else if (i >= x + w - rad) dx = i - (x + w - rad - 1);
            if (dx > 0 && dy > 0) {
                int d2 = dx * dx + dy * dy;
                if (d2 > r2) continue;
                int edge = r2 - d2;
                int aa = (edge < rad * 2) ? (a * edge / (rad * 2)) : a;
                blend_px(i, j, r, g, b, aa);
            } else {
                blend_px(i, j, r, g, b, a);
            }
        }
    }
}

static void draw_round_border(int x, int y, int w, int h, int rad, int r, int g, int b, int a) {
    int r2 = rad * rad;
    int ri2 = (rad - 1) * (rad - 1);
    for (int j = y; j < y + h; j++) {
        int dy = 0;
        if (j < y + rad) dy = (y + rad) - j;
        else if (j >= y + h - rad) dy = j - (y + h - rad - 1);
        for (int i = x; i < x + w; i++) {
            int dx = 0;
            if (i < x + rad) dx = (x + rad) - i;
            else if (i >= x + w - rad) dx = i - (x + w - rad - 1);
            if (dx > 0 && dy > 0) {
                int d2 = dx * dx + dy * dy;
                if (d2 <= r2 && d2 >= ri2) blend_px(i, j, r, g, b, a);
            } else if (i == x || i == x + w - 1 || j == y || j == y + h - 1) {
                blend_px(i, j, r, g, b, a);
            }
        }
    }
}

static void fill_circle(int cx, int cy, int rad, int r, int g, int b, int a) {
    int r2 = rad * rad;
    for (int dy = -rad; dy <= rad; dy++) {
        for (int dx = -rad; dx <= rad; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= r2) {
                int aa = (r2 - d2 < rad * 2) ? (a * (r2 - d2) / (rad * 2)) : a;
                blend_px(cx + dx, cy + dy, r, g, b, aa);
            }
        }
    }
}

static void draw_line(int x0, int y0, int x1, int y1, int thick, int r, int g, int b, int a) {
    int dx = x1 - x0; if (dx < 0) dx = -dx;
    int dy = y1 - y0; if (dy < 0) dy = -dy;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    int rad = thick >> 1;
    for (;;) {
        if (rad <= 0) blend_px(x0, y0, r, g, b, a);
        else fill_circle(x0, y0, rad, r, g, b, a);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

static void draw_triangle(int x0, int y0, int x1, int y1, int x2, int y2, int r, int g, int b, int a) {
    int minx = x0; if (x1 < minx) minx = x1; if (x2 < minx) minx = x2;
    int maxx = x0; if (x1 > maxx) maxx = x1; if (x2 > maxx) maxx = x2;
    int miny = y0; if (y1 < miny) miny = y1; if (y2 < miny) miny = y2;
    int maxy = y0; if (y1 > maxy) maxy = y1; if (y2 > maxy) maxy = y2;
    for (int y = miny; y <= maxy; y++) {
        for (int x = minx; x <= maxx; x++) {
            int d1 = (x - x1) * (y0 - y1) - (x0 - x1) * (y - y1);
            int d2 = (x - x2) * (y1 - y2) - (x1 - x2) * (y - y2);
            int d3 = (x - x0) * (y2 - y0) - (x2 - x0) * (y - y0);
            int has_neg = (d1 < 0) || (d2 < 0) || (d3 < 0);
            int has_pos = (d1 > 0) || (d2 > 0) || (d3 > 0);
            if (!(has_neg && has_pos)) blend_px(x, y, r, g, b, a);
        }
    }
}

static void draw_icon(int id, int cx, int cy, int r, int g, int b) {
    switch (id) {
    case ID_MUSIC:
        /* Stylized double music note */
        fill_circle(cx - 10, cy + 12, 7, r, g, b, 255);
        fill_circle(cx + 12, cy + 8,  7, r, g, b, 255);
        fill_rect(cx - 5, cy - 16, 4, 28, r, g, b, 255);
        fill_rect(cx + 17, cy - 20, 4, 28, r, g, b, 255);
        draw_line(cx - 4, cy - 15, cx + 19, cy - 20, 6, r, g, b, 255);
        break;
    case ID_VIDEO:
        /* Rounded screen frame + play triangle */
        draw_round_border(cx - 21, cy - 15, 42, 30, 6, r, g, b, 255);
        draw_round_border(cx - 20, cy - 14, 40, 28, 5, r, g, b, 220);
        draw_triangle(cx - 6, cy - 9, cx - 6, cy + 9, cx + 10, cy, r, g, b, 255);
        break;
    case ID_MAPS:
        /* Clean GPS map pin */
        fill_circle(cx, cy - 6, 13, r, g, b, 255);
        draw_triangle(cx - 11, cy - 1, cx + 11, cy - 1, cx, cy + 20, r, g, b, 255);
        fill_circle(cx, cy - 6, 5, 18, 28, 40, 255);
        break;
    case ID_FILES:
        /* Folder icon */
        draw_round_rect(cx - 20, cy - 14, 18, 8, 3, r, g, b, 255);
        draw_round_rect(cx - 20, cy - 9, 40, 26, 4, r, g, b, 255);
        fill_rect(cx - 16, cy - 2, 32, 3, 255, 255, 255, 90);
        break;
    case ID_STOCK:
        /* Classic car radio/dashboard diamond badge */
        draw_line(cx, cy - 20, cx + 16, cy, 4, r, g, b, 255);
        draw_line(cx + 16, cy, cx, cy + 20, 4, r, g, b, 255);
        draw_line(cx, cy + 20, cx - 16, cy, 4, r, g, b, 255);
        draw_line(cx - 16, cy, cx, cy - 20, 4, r, g, b, 255);
        draw_line(cx, cy - 10, cx + 8, cy, 3, r, g, b, 200);
        draw_line(cx + 8, cy, cx, cy + 10, 3, r, g, b, 200);
        draw_line(cx, cy + 10, cx - 8, cy, 3, r, g, b, 200);
        draw_line(cx - 8, cy, cx, cy - 10, 3, r, g, b, 200);
        break;
    case ID_EXIT:
        /* Clean power ring + stem */
        for (int dy = -16; dy <= 16; dy++) {
            for (int dx = -16; dx <= 16; dx++) {
                if (dy < -7 && dx >= -5 && dx <= 5) continue;
                int d2 = dx * dx + dy * dy;
                if (d2 <= 16 * 16 && d2 >= 12 * 12) blend_px(cx + dx, cy + 2 + dy, r, g, b, 255);
            }
        }
        draw_round_rect(cx - 2, cy - 18, 5, 16, 2, r, g, b, 255);
        break;
    }
}

static void render_background(void) {
    /* 1. Smooth dark obsidian sky gradient with subtle cyan/amber ambient glows */
    for (int y = 0; y < SCR_H; y++) {
        int base_r = 9 + (y * 8) / SCR_H;
        int base_g = 13 + (y * 10) / SCR_H;
        int base_b = 22 + (y * 14) / SCR_H;
        for (int x = 0; x < SCR_W; x++) {
            /* Cyan radial glow near top-left */
            int dx1 = x - 140, dy1 = y - 120;
            int d1 = isqrt_i(dx1 * dx1 + dy1 * dy1);
            int g1 = d1 < 340 ? (340 - d1) * 26 / 340 : 0;

            /* Subtle warm amber glow near bottom-right */
            int dx2 = x - 690, dy2 = y - 380;
            int d2 = isqrt_i(dx2 * dx2 + dy2 * dy2);
            int g2 = d2 < 320 ? (320 - d2) * 20 / 320 : 0;

            int r = base_r + g2;
            int g = base_g + g1 + (g2 >> 1);
            int b = base_b + (g1 * 3 >> 1);
            g_fb[y * SCR_W + x] = rgb565_dither(x, y, r, g, b);
        }
    }

    /* 2. Top status bar */
    fill_rect(0, 0, SCR_W, 56, 12, 17, 26, 210);
    fill_rect(0, 56, SCR_W, 1, 56, 189, 248, 70);

    /* KWID brand pill */
    draw_round_rect(20, 14, 78, 28, 8, 14, 165, 233, 50);
    draw_round_border(20, 14, 78, 28, 8, 56, 189, 248, 180);

    /* RVC SAFE pill */
    draw_round_rect(108, 14, 104, 28, 8, 16, 185, 129, 38);
    draw_round_border(108, 14, 104, 28, 8, 52, 211, 153, 150);
    fill_circle(122, 28, 4, 52, 211, 153, 255);

    /* RAM pill + GPS pill outlines (right side) */
    draw_round_rect(570, 14, 100, 28, 8, 30, 41, 59, 190);
    draw_round_border(570, 14, 100, 28, 8, 148, 163, 184, 70);
    draw_round_rect(680, 14, 100, 28, 8, 30, 41, 59, 190);
    draw_round_border(680, 14, 100, 28, 8, 52, 211, 153, 110);

    /* 3. Left Hero Card (Clock + Now Playing/System Card) */
    draw_round_rect(20, 76, 318, 320, 20, 18, 26, 40, 220);
    draw_round_border(20, 76, 318, 320, 20, 148, 163, 184, 65);
    /* Accent top strip inside hero card */
    draw_round_rect(44, 76, 120, 3, 1, 56, 189, 248, 220);

    /* Divider line inside hero card */
    fill_rect(44, 246, 270, 1, 148, 163, 184, 50);

    /* Audio/Status mini equalizer bars */
    static const int bar_h[14] = { 10, 18, 26, 14, 30, 22, 12, 28, 20, 15, 24, 16, 12, 8 };
    for (int i = 0; i < 14; i++) {
        int bx = 46 + i * 8;
        int bh = bar_h[i];
        draw_round_rect(bx, 302 - bh, 5, bh, 2, 34, 211, 238, 160 + (i % 3) * 30);
    }

    /* Playback control pills (Prev / Play / Next) */
    draw_round_rect(44,  326, 78, 48, 14, 30, 41, 59, 230);
    draw_round_border(44,  326, 78, 48, 14, 148, 163, 184, 80);
    draw_triangle(88, 342, 88, 358, 75, 350, 226, 232, 240, 255);
    fill_rect(72, 342, 3, 16, 226, 232, 240, 255);

    draw_round_rect(136, 326, 86, 48, 14, 14, 165, 233, 210);
    draw_round_border(136, 326, 86, 48, 14, 125, 211, 252, 220);
    draw_triangle(172, 340, 172, 360, 189, 350, 255, 255, 255, 255);

    draw_round_rect(236, 326, 78, 48, 14, 30, 41, 59, 230);
    draw_round_border(236, 326, 78, 48, 14, 148, 163, 184, 80);
    draw_triangle(268, 342, 268, 358, 281, 350, 226, 232, 240, 255);
    fill_rect(281, 342, 3, 16, 226, 232, 240, 255);

    /* 4. Right 2x3 Modern App Tiles */
    for (int i = 0; i < 6; i++) {
        const Tile *t = &g_tiles[i];
        draw_round_rect(t->x, t->y, t->w, t->h, 18, 20, 28, 43, 225);
        draw_round_border(t->x, t->y, t->w, t->h, 18, t->r, t->g, t->b, 105);
        /* Icon glow circle */
        int icx = t->x + t->w / 2;
        int icy = t->y + 58;
        fill_circle(icx, icy, 34, t->r, t->g, t->b, 38);
        draw_icon(t->id, icx, icy, t->r, t->g, t->b);
    }

    /* 5. Bottom Quick Dock */
    draw_round_rect(20, 414, 760, 50, 16, 15, 23, 36, 230);
    draw_round_border(20, 414, 760, 50, 16, 148, 163, 184, 65);

    /* Dock mini buttons (right side) */
    draw_round_rect(424, 422, 86, 34, 10, 30, 41, 59, 240);
    draw_round_border(424, 422, 86, 34, 10, 251, 191, 36, 120);
    draw_round_rect(518, 422, 82, 34, 10, 30, 41, 59, 240);
    draw_round_border(518, 422, 82, 34, 10, 52, 211, 153, 120);
    draw_round_rect(608, 422, 84, 34, 10, 30, 41, 59, 240);
    draw_round_border(608, 422, 84, 34, 10, 251, 146, 60, 120);
    draw_round_rect(700, 422, 70, 34, 10, 127, 29, 29, 170);
    draw_round_border(700, 422, 70, 34, 10, 248, 113, 113, 150);
}

#ifdef HOST_PREVIEW
int main(int argc, char **argv) {
    render_background();
    const char *out = (argc > 1) ? argv[1] : "preview.ppm";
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
static H g_fnt_clock, g_fnt_date, g_fnt_tile, g_fnt_sub, g_fnt_pill, g_fnt_btn;
static int g_hidden_for_rvc;
static int g_running = 1;
static int g_pressed_tile = -1;
static wchar_t g_status[128];
static wchar_t g_gps_pill[24];
static wchar_t g_hero_line[64];

static void wcpy(wchar_t *d, const wchar_t *s, int maxn) {
    int i = 0;
    while (s[i] && i < maxn - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void wlog(const char *msg) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\KWIDHOME_LOG.TXT", 0x40000000u, 1, 0, 4 /* OPEN_ALWAYS */, 0x80, 0
    );
    if (f == (H)-1) return;
    /* Seek end? Just write latest event if small — keep minimal imports */
    U n = 0;
    const char *p = msg;
    while (*p) p++;
    F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, msg, (U)(p - msg), &n, 0);
    F(iCloseHandle, int(*)(H))(f);
}

static void fmt2(wchar_t *out, U v) {
    out[0] = (wchar_t)('0' + ((v / 10) % 10));
    out[1] = (wchar_t)('0' + (v % 10));
    out[2] = 0;
}

static void fmt_u(wchar_t *out, U v) {
    wchar_t tmp[12];
    int i = 0, j = 0;
    if (v == 0) { out[0] = '0'; out[1] = 0; return; }
    while (v > 0) { tmp[i++] = (wchar_t)('0' + (v % 10)); v /= 10; }
    while (i > 0) out[j++] = tmp[--i];
    out[j] = 0;
}

static H make_font(int h, int weight) {
    LOGFONTW lf;
    memset(&lf, 0, sizeof(lf));
    lf.height = -h;
    lf.weight = weight;
    lf.quality = 4; /* ANTIALIASED_QUALITY */
    wcpy(lf.face, u"Tahoma", 32);
    return F(iCreateFontIndirectW, H(*)(const LOGFONTW *))(&lf);
}

static void draw_text_rc(H dc, H font, int x, int y, int w, int h, const wchar_t *txt, U color, U fmt) {
    RECT rc;
    rc.left = x; rc.top = y; rc.right = x + w; rc.bottom = y + h;
    F(iSelectObject, H(*)(H, H))(dc, font);
    F(iSetTextColor, U(*)(H, U))(dc, color);
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, txt, -1, &rc, fmt);
}

static int file_exists(const wchar_t *path) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        path, 0x80000000u, 3, 0, 3 /* OPEN_EXISTING */, 0, 0
    );
    if (f == (H)-1) return 0;
    F(iCloseHandle, int(*)(H))(f);
    return 1;
}

static int launch_app(const wchar_t *path) {
    PROCINFO pi;
    memset(&pi, 0, sizeof(pi));
    int ok = F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
        path, 0, 0, 0, 0, 0, 0, 0, 0, &pi
    );
    if (ok) {
        if (pi.proc) F(iCloseHandle, int(*)(H))(pi.proc);
        if (pi.thread) F(iCloseHandle, int(*)(H))(pi.thread);
    }
    return ok;
}

/* Safe, read-only GPS probe on COM4 (tries 9600, 38400, 115200 baud) */
static void probe_gps_com4(void) {
    static const U bauds[3] = { 9600, 38400, 115200 };
    char buf[256];
    H logf = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\GPS_LOG.TXT", 0x40000000u, 0, 0, 2 /* CREATE_ALWAYS */, 0x80, 0
    );

    int found = 0;
    for (int bi = 0; bi < 3; bi++) {
        H h = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
            u"COM4:", 0x80000000u, 0, 0, 3 /* OPEN_EXISTING */, 0, 0
        );
        if (h == (H)-1) {
            wcpy(g_status, u"COM4 unavailable (in use or absent)", 128);
            wcpy(g_gps_pill, u"GPS ERR", 24);
            break;
        }
        DCB dcb;
        memset(&dcb, 0, sizeof(dcb));
        dcb.DCBlength = sizeof(dcb);
        if (F(iGetCommState, int(*)(H, DCB *))(h, &dcb)) {
            dcb.BaudRate = bauds[bi];
            dcb.ByteSize = 8;
            dcb.Parity = 0;
            dcb.StopBits = 0;
            F(iSetCommState, int(*)(H, DCB *))(h, &dcb);
        }
        COMMTIMEOUTS to;
        to.read_interval = 100;
        to.read_mult = 0;
        to.read_const = 650;
        to.write_mult = 0;
        to.write_const = 100;
        F(iSetCommTimeouts, int(*)(H, COMMTIMEOUTS *))(h, &to);

        U got = 0;
        memset(buf, 0, sizeof(buf));
        F(iReadFile, int(*)(H, void *, U, U *, void *))(h, buf, 220, &got, 0);
        F(iCloseHandle, int(*)(H))(h);

        if (logf != (H)-1) {
            static const char hdr[] = "--- BAUD TEST ---\r\n";
            U w = 0;
            F(iWriteFile, int(*)(H, const void *, U, U *, void *))(logf, hdr, sizeof(hdr) - 1, &w, 0);
            if (got > 0) {
                F(iWriteFile, int(*)(H, const void *, U, U *, void *))(logf, buf, got, &w, 0);
                F(iWriteFile, int(*)(H, const void *, U, U *, void *))(logf, "\r\n", 2, &w, 0);
            } else {
                F(iWriteFile, int(*)(H, const void *, U, U *, void *))(logf, "(0 bytes)\r\n", 11, &w, 0);
            }
        }

        /* Check for NMEA '$' prefix */
        for (U k = 0; k < got; k++) {
            if (buf[k] == '$') {
                found = 1;
                wcpy(g_gps_pill, u"GPS LIVE", 24);
                wcpy(g_hero_line, u"COM4 NMEA detected! See GPS_LOG.TXT", 64);
                wcpy(g_status, u"GPS live on COM4! Logged to \\MD\\GPS_LOG.TXT", 128);
                break;
            }
        }
        if (found) break;
    }

    if (logf != (H)-1) F(iCloseHandle, int(*)(H))(logf);
    if (!found && g_gps_pill[4] != 'E') {
        wcpy(g_gps_pill, u"NO NMEA", 24);
        wcpy(g_status, u"GPS probe done -> \\MD\\GPS_LOG.TXT", 128);
    }
    F(iInvalidateRect, int(*)(H, const RECT *, int))(g_hwnd, 0, 0);
}

static void handle_action(int id) {
    switch (id) {
    case ID_MUSIC:
    case ID_PLAY:
    case ID_PREV:
    case ID_NEXT:
        if (file_exists(u"\\MD\\PLAYER.EXE")) {
            launch_app(u"\\MD\\PLAYER.EXE");
            wcpy(g_status, u"Launched \\MD\\PLAYER.EXE", 128);
        } else {
            wcpy(g_status, u"Drop PLAYER.EXE on \\MD or tap Renault for stock Audio", 128);
            wcpy(g_hero_line, u"Next: native MP3 player coming in v1.1!", 64);
        }
        break;
    case ID_VIDEO:
        if (file_exists(u"\\MD\\VIDEO.EXE")) {
            launch_app(u"\\MD\\VIDEO.EXE");
            wcpy(g_status, u"Launched \\MD\\VIDEO.EXE", 128);
        } else {
            wcpy(g_status, u"Video ready: place MIPS player as \\MD\\VIDEO.EXE", 128);
        }
        break;
    case ID_MAPS:
    case ID_DOCK_GPS:
        wcpy(g_status, u"Probing GPS on COM4 (read-only)...", 128);
        F(iInvalidateRect, int(*)(H, const RECT *, int))(g_hwnd, 0, 0);
        probe_gps_com4();
        break;
    case ID_FILES:
    case ID_DOCK_EXPLORER:
        if (launch_app(u"\\Windows\\explorer.exe"))
            wcpy(g_status, u"Opened Windows CE Explorer", 128);
        else
            wcpy(g_status, u"Could not launch \\Windows\\explorer.exe", 128);
        break;
    case ID_STOCK:
    case ID_DOCK_STOCK:
        if (launch_app(u"\\Storage Card\\System\\AppMain.exe")) {
            wcpy(g_status, u"Launching Renault MediaNav...", 128);
            g_running = 0;
            F(iPostQuitMessage, void(*)(int))(0);
        } else {
            wcpy(g_status, u"Could not launch AppMain.exe (restart unit)", 128);
        }
        break;
    case ID_EXIT:
    case ID_DOCK_EXIT:
        g_running = 0;
        F(iPostQuitMessage, void(*)(int))(0);
        break;
    }
    F(iInvalidateRect, int(*)(H, const RECT *, int))(g_hwnd, 0, 0);
}

static int hit_test(int x, int y) {
    for (int i = 0; i < 6; i++) {
        const Tile *t = &g_tiles[i];
        if (x >= t->x && x < t->x + t->w && y >= t->y && y < t->y + t->h) return t->id;
    }
    if (y >= 326 && y < 374) {
        if (x >= 44 && x < 122) return ID_PREV;
        if (x >= 136 && x < 222) return ID_PLAY;
        if (x >= 236 && x < 314) return ID_NEXT;
    }
    if (y >= 418 && y < 460) {
        if (x >= 424 && x < 510) return ID_DOCK_EXPLORER;
        if (x >= 518 && x < 600) return ID_DOCK_GPS;
        if (x >= 608 && x < 692) return ID_DOCK_STOCK;
        if (x >= 700 && x < 770) return ID_DOCK_EXIT;
    }
    return 0;
}

static void paint_ui(H dc) {
    /* Blit pre-rendered RGB565 background */
    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
    F(iSetBkMode, int(*)(H, int))(dc, 1 /* TRANSPARENT */);

    /* Top bar labels */
    draw_text_rc(dc, g_fnt_pill, 20, 14, 78, 28, u"KWID", 0x00FCE37Du, 0x25 /* CENTER|VCENTER|SINGLELINE */);
    draw_text_rc(dc, g_fnt_pill, 130, 14, 78, 28, u"RVC SAFE", 0x0099D334u, 0x24 /* VCENTER|SINGLELINE */);

    SYSTEMTIME st;
    memset(&st, 0, sizeof(st));
    F(iGetLocalTime, void(*)(SYSTEMTIME *))(&st);

    static const wchar_t *dow_names[7] = {
        u"Sun", u"Mon", u"Tue", u"Wed", u"Thu", u"Fri", u"Sat"
    };
    static const wchar_t *mon_names[12] = {
        u"Jan", u"Feb", u"Mar", u"Apr", u"May", u"Jun",
        u"Jul", u"Aug", u"Sep", u"Oct", u"Nov", u"Dec"
    };

    wchar_t clk[8], d1[4], d2[4];
    fmt2(d1, st.hour); fmt2(d2, st.minute);
    clk[0] = d1[0]; clk[1] = d1[1]; clk[2] = ':'; clk[3] = d2[0]; clk[4] = d2[1]; clk[5] = 0;

    wchar_t date_buf[32];
    int p = 0;
    const wchar_t *dw = dow_names[st.dow % 7];
    while (*dw) date_buf[p++] = *dw++;
    date_buf[p++] = ','; date_buf[p++] = ' ';
    wchar_t day_s[4]; fmt_u(day_s, st.day);
    for (int i = 0; day_s[i]; i++) date_buf[p++] = day_s[i];
    date_buf[p++] = ' ';
    const wchar_t *mn = mon_names[(st.month >= 1 && st.month <= 12) ? (st.month - 1) : 0];
    while (*mn) date_buf[p++] = *mn++;
    date_buf[p] = 0;

    /* Top center date (BGR: #CBD5E1 -> 0x00E1D5CB) */
    draw_text_rc(dc, g_fnt_sub, 224, 14, 332, 28, date_buf, 0x00E1D5CBu, 0x25);

    /* RAM pill (#E2E8F0 -> 0x00F0E8E2) */
    MEMSTAT ms;
    memset(&ms, 0, sizeof(ms));
    ms.length = sizeof(ms);
    F(iGlobalMemoryStatus, void(*)(MEMSTAT *))(&ms);
    wchar_t ram_s[20], num_s[8];
    ram_s[0] = 'R'; ram_s[1] = 'A'; ram_s[2] = 'M'; ram_s[3] = ' ';
    fmt_u(num_s, ms.mem_load);
    int k = 4;
    for (int i = 0; num_s[i]; i++) ram_s[k++] = num_s[i];
    ram_s[k++] = '%'; ram_s[k] = 0;
    draw_text_rc(dc, g_fnt_pill, 570, 14, 100, 28, ram_s, 0x00F0E8E2u, 0x25);

    /* GPS pill */
    draw_text_rc(dc, g_fnt_pill, 680, 14, 100, 28, g_gps_pill, 0x0099D334u, 0x25);

    /* Hero card: Big Clock + Metadata */
    draw_text_rc(dc, g_fnt_clock, 42, 96, 278, 86, clk, 0x00FCFAF8u, 0x24 /* LEFT|VCENTER|SINGLELINE */);
    draw_text_rc(dc, g_fnt_date,  44, 180, 270, 30, date_buf, 0x00EED322u, 0x24);
    draw_text_rc(dc, g_fnt_sub,   44, 212, 270, 24, u"LAN5200WR2  ·  WinCE 6.0 MIPS", 0x00B8A394u, 0x24);

    /* Hero status / audio line */
    draw_text_rc(dc, g_fnt_btn, 166, 264, 152, 42, g_hero_line, 0x00F0E8E2u, 0x10 /* WORDBREAK */);

    /* Tile labels (WinCE COLORREF is BGR: 0x00BBGGRR!) */
    static const wchar_t *t_names[6] = { u"Music", u"Video", u"Maps", u"Files", u"Renault", u"Exit" };
    static const wchar_t *t_subs[6]  = { u"Audio / USB", u"Media Player", u"GPS / COM4", u"Explorer", u"Stock UI", u"WinCE Desk" };
    for (int i = 0; i < 6; i++) {
        const Tile *t = &g_tiles[i];
        U accent_bgr = ((U)t->b << 16) | ((U)t->g << 8) | (U)t->r;
        U lbl_col = (g_pressed_tile == t->id) ? accent_bgr : 0x00FCFAF8u;
        draw_text_rc(dc, g_fnt_tile, t->x + 6, t->y + 98, t->w - 12, 26, t_names[i], lbl_col, 0x25);
        draw_text_rc(dc, g_fnt_sub,  t->x + 6, t->y + 122, t->w - 12, 20, t_subs[i], 0x00B8A394u, 0x25);
    }

    /* Bottom Dock */
    draw_text_rc(dc, g_fnt_btn, 36, 422, 376, 34, g_status, 0x00F0E8E2u, 0x24);
    draw_text_rc(dc, g_fnt_pill, 424, 422, 86, 34, u"FILES",   0x0024BFFBu, 0x25);
    draw_text_rc(dc, g_fnt_pill, 518, 422, 82, 34, u"GPS",     0x0099D334u, 0x25);
    draw_text_rc(dc, g_fnt_pill, 608, 422, 84, 34, u"STOCK",   0x003C92FBu, 0x25);
    draw_text_rc(dc, g_fnt_pill, 700, 422, 70, 34, u"EXIT",    0x007171F8u, 0x25);
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    switch (msg) {
    case 0x000F: { /* WM_PAINT */
        PAINTSTRUCT ps;
        H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        paint_ui(dc);
        F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps);
        return 0;
    }
    case 0x0201: { /* WM_LBUTTONDOWN */
        int x = lp & 0xFFFF;
        int y = (lp >> 16) & 0xFFFF;
        g_pressed_tile = hit_test(x, y);
        F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        return 0;
    }
    case 0x0202: { /* WM_LBUTTONUP */
        int x = lp & 0xFFFF;
        int y = (lp >> 16) & 0xFFFF;
        int id = hit_test(x, y);
        g_pressed_tile = -1;
        if (id != 0) handle_action(id);
        else F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        return 0;
    }
    case 0x0113: { /* WM_TIMER */
        /* Reverse Camera Safety Check — NEVER cover RVC WND! */
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"RVC WND", 0);
        int rvc_on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (rvc_on && !g_hidden_for_rvc) {
            F(iShowWindow, int(*)(H, int))(h, 0 /* SW_HIDE */);
            g_hidden_for_rvc = 1;
        } else if (!rvc_on && g_hidden_for_rvc) {
            F(iShowWindow, int(*)(H, int))(h, 5 /* SW_SHOW */);
            F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0 /* HWND_TOP */, 0, 0, SCR_W, SCR_H, 0x40u);
            g_hidden_for_rvc = 0;
        }
        /* Refresh clock every ~10 ticks (1s) */
        static int tick;
        if (++tick >= 10 && !g_hidden_for_rvc) {
            tick = 0;
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        }
        return 0;
    }
    case 0x0002: /* WM_DESTROY */
        F(iPostQuitMessage, void(*)(int))(0);
        return 0;
    }
    return F(iDefWindowProcW, int(*)(H, U, U, int))(h, msg, wp, lp);
}

__attribute__((section(".text.entry")))
int entry(H inst, H prev, const wchar_t *cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    memset(__bss_start, 0, (U)(__bss_end - __bss_start));

    wcpy(g_status, u"Ready · RVC guard on · tap Maps for GPS", 128);
    wcpy(g_gps_pill, u"GPS IDLE", 24);
    wcpy(g_hero_line, u"Audio & Apps\nTap any tile", 64);

    render_background();

    H sdc = F(iGetDC, H(*)(H))(0);
    BMI bi;
    memset(&bi, 0, sizeof(bi));
    bi.size = 40;
    bi.w = SCR_W;
    bi.h = -SCR_H; /* top-down */
    bi.planes = 1;
    bi.bpp = 16;
    bi.comp = 3;   /* BI_BITFIELDS */
    bi.masks[0] = 0xF800;
    bi.masks[1] = 0x07E0;
    bi.masks[2] = 0x001F;

    u16 *bits = 0;
    g_bmp = F(iCreateDIBSection, H(*)(H, const BMI *, U, void **, H, U))(sdc, &bi, 0, (void **)&bits, 0, 0);
    g_memdc = F(iCreateCompatibleDC, H(*)(H))(sdc);
    F(iReleaseDC, int(*)(H, H))(0, sdc);
    if (!g_bmp || !bits || !g_memdc) {
        wlog("ERR: CreateDIBSection failed\r\n");
        return 2;
    }
    F(iSelectObject, H(*)(H, H))(g_memdc, g_bmp);
    memcpy(bits, g_fb, SCR_W * SCR_H * 2);

    g_fnt_clock = make_font(76, 700);
    g_fnt_date  = make_font(20, 600);
    g_fnt_tile  = make_font(22, 700);
    g_fnt_sub   = make_font(14, 400);
    g_fnt_pill  = make_font(13, 700);
    g_fnt_btn   = make_font(15, 600);

    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.style = 3; /* CS_HREDRAW | CS_VREDRAW */
    wc.proc = (void *)wnd_proc;
    wc.inst = inst;
    wc.cls = u"KwidHomeUI";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);

    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidHomeUI", u"KWID Home", 0x90000000u /* WS_POPUP | WS_VISIBLE */,
        0, 0, SCR_W, SCR_H, 0, 0, inst, 0
    );
    if (!g_hwnd) {
        wlog("ERR: CreateWindowExW failed\r\n");
        return 3;
    }

    F(iShowWindow, int(*)(H, int))(g_hwnd, 5);
    F(iSetTimer, U(*)(H, U, U, void *))(g_hwnd, 1, 100, 0);
    wlog("OK: KWIDHOME started\r\n");

    MSG msg;
    while (g_running) {
        while (F(iPeekMessageW, int(*)(MSG *, H, U, U, U))(&msg, 0, 0, 0, 1)) {
            if (msg.msg == 0x0012 /* WM_QUIT */) { g_running = 0; break; }
            F(iTranslateMessage, int(*)(const MSG *))(&msg);
            F(iDispatchMessageW, int(*)(const MSG *))(&msg);
        }
        F(iSleep, void(*)(U))(25);
    }

    F(iKillTimer, int(*)(H, U))(g_hwnd, 1);
    if (g_fnt_clock) F(iDeleteObject, int(*)(H))(g_fnt_clock);
    if (g_fnt_date)  F(iDeleteObject, int(*)(H))(g_fnt_date);
    if (g_fnt_tile)  F(iDeleteObject, int(*)(H))(g_fnt_tile);
    if (g_fnt_sub)   F(iDeleteObject, int(*)(H))(g_fnt_sub);
    if (g_fnt_pill)  F(iDeleteObject, int(*)(H))(g_fnt_pill);
    if (g_fnt_btn)   F(iDeleteObject, int(*)(H))(g_fnt_btn);
    if (g_memdc)     F(iDeleteDC, int(*)(H))(g_memdc);
    if (g_bmp)       F(iDeleteObject, int(*)(H))(g_bmp);
    wlog("OK: KWIDHOME exited cleanly\r\n");
    return 0;
}
#endif /* !HOST_PREVIEW */
