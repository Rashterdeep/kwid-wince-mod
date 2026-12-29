/* KWIDHOME.EXE v2.0 — Warm bronze luxury 800x480 automotive home screen
 * Modeled after Suoliman/WindowsCE-car-mod, built natively for Renault Kwid MediaNav (LAN5200WR2).
 *
 * Features:
 *   - Full-bleed Renault Kwid bronze turntable wallpaper (\MD\KWID\home_bg.raw)
 *   - Giant right-side clock, date, RAM %, and translucent bronze info card
 *   - Bottom-left translucent Now-Playing glass bar (album art + Prev/Play/Next + volume)
 *   - Bottom-right 3 glass buttons: Navigate (MAP.EXE), Call (Stock BT), Apps (modern drawer)
 *   - Interactive Apps drawer: Music (PLAYER.EXE), 3D Car View, Maps, Files, Stock UI, Exit
 *   - Built-in Multi-Angle 3D Car Showcase (car_0..car_3.raw — blue & bronze studio stages!)
 *   - Reads editable \MD\KWID\home.ini (also checks \Storage Card4\KWID\...)
 *   - HARD SAFETY: checks FindWindowW(u"RVC WND", 0) every 100 ms & hides immediately when reversing.
 */

#ifdef HOST_PREVIEW
#include <stdio.h>
#include <stdint.h>
#include <string.h>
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
    iCreateFileW,
    iReadFile,
    iWriteFile,
    iCloseHandle,
    iGetLastError,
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
    iGetTickCount,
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
#endif /* !HOST_PREVIEW */

#define SCR_W 800
#define SCR_H 480

/* View states */
enum {
    MODE_HOME = 0,
    MODE_APPS = 1,
    MODE_CAR3D = 2,
};

/* Hit target IDs */
enum {
    ACT_NONE = 0,
    ACT_NAV,
    ACT_CALL,
    ACT_APPS,
    ACT_MUSIC_PREV,
    ACT_MUSIC_PLAY,
    ACT_MUSIC_NEXT,
    ACT_CAR3D,
    ACT_CLOSE_OVERLAY,
    ACT_APP_MUSIC,
    ACT_APP_CAR3D,
    ACT_APP_MAPS,
    ACT_APP_FILES,
    ACT_APP_STOCK,
    ACT_APP_EXIT,
    ACT_CAR_PREV,
    ACT_CAR_NEXT,
    ACT_CAR_AUTO,
    ACT_CAR_HOME,
};

/* Framebuffers in BSS (RAM: 203 MB free on LAN5200WR2!) */
static u16 g_home_base[SCR_W * SCR_H]; /* 768 KB: raw wallpaper */
static u16 g_fb[SCR_W * SCR_H];        /* 768 KB: composed frame */
static u16 g_art[64 * 64];             /* 8 KB: album art thumbnail */
static u16 g_car_buf[SCR_W * SCR_H];   /* 768 KB: active 3D car angle */
static int g_has_art;
static int g_mode = MODE_HOME;
static int g_car_idx = 0;
static int g_car_auto = 1;
static int g_car_tick = 0;
static int g_clock_12h = 1;
static int g_tz_off_min = 0;

/* ========== RGB565 Drawing Primitives ========== */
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

static void fill_rect(int x, int y, int w, int h, int r, int g, int b, int a) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            blend_px(i, j, r, g, b, a);
}

static void draw_rr(int x, int y, int w, int h, int rad, int r, int g, int b, int a) {
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > SCR_W ? SCR_W : x + w;
    int y1 = y + h > SCR_H ? SCR_H : y + h;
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
                int aa = (r2 - d2 < rad * 2) ? (a * (r2 - d2) / (rad * 2)) : a;
                blend_px(i, j, r, g, b, aa);
            } else {
                blend_px(i, j, r, g, b, a);
            }
        }
    }
}

static void draw_rr_border(int x, int y, int w, int h, int rad, int r, int g, int b, int a) {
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

static void ring_circle(int cx, int cy, int rad, int thick, int r, int g, int b, int a) {
    int ro2 = rad * rad;
    int ri2 = (rad - thick) * (rad - thick);
    for (int dy = -rad; dy <= rad; dy++) {
        for (int dx = -rad; dx <= rad; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= ro2 && d2 >= ri2) blend_px(cx + dx, cy + dy, r, g, b, a);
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

static void draw_tri(int x0, int y0, int x1, int y1, int x2, int y2, int r, int g, int b, int a) {
    int minx = x0; if (x1 < minx) minx = x1; if (x2 < minx) minx = x2;
    int maxx = x0; if (x1 > maxx) maxx = x1; if (x2 > maxx) maxx = x2;
    int miny = y0; if (y1 < miny) miny = y1; if (y2 < miny) miny = y2;
    int maxy = y0; if (y1 > maxy) maxy = y1; if (y2 > maxy) maxy = y2;
    for (int y = miny; y <= maxy; y++) {
        for (int x = minx; x <= maxx; x++) {
            int d1 = (x - x1) * (y0 - y1) - (x0 - x1) * (y - y1);
            int d2 = (x - x2) * (y1 - y2) - (x1 - x2) * (y - y2);
            int d3 = (x - x0) * (y2 - y0) - (x2 - x0) * (y - y0);
            if (!(((d1 < 0) || (d2 < 0) || (d3 < 0)) && ((d1 > 0) || (d2 > 0) || (d3 > 0))))
                blend_px(x, y, r, g, b, a);
        }
    }
}

/* Vector icons matching WindowsCE-car-mod clean thin-white aesthetic */
static void icon_nav(int cx, int cy, int r, int g, int b) {
    draw_tri(cx - 10, cy + 2, cx + 11, cy - 11, cx + 1, cy + 12, r, g, b, 255);
    draw_tri(cx - 10, cy + 2, cx + 1, cy + 12, cx - 2, cy + 2, 32, 22, 18, 220);
}

static void icon_phone(int cx, int cy, int r, int g, int b) {
    draw_line(cx - 8, cy - 8, cx - 4, cy - 2, 5, r, g, b, 255);
    draw_line(cx - 4, cy - 2, cx + 2, cy + 4, 5, r, g, b, 255);
    draw_line(cx + 2, cy + 4, cx + 8, cy + 8, 5, r, g, b, 255);
    fill_circle(cx - 8, cy - 8, 4, r, g, b, 255);
    fill_circle(cx + 8, cy + 8, 4, r, g, b, 255);
}

static void icon_apps(int cx, int cy, int r, int g, int b) {
    draw_rr(cx - 11, cy - 11, 9, 9, 2, r, g, b, 255);
    draw_rr(cx + 2,  cy - 11, 9, 9, 2, r, g, b, 255);
    draw_rr(cx - 11, cy + 2,  9, 9, 2, r, g, b, 255);
    draw_rr(cx + 2,  cy + 2,  9, 9, 2, r, g, b, 255);
}

static void icon_music(int cx, int cy, int r, int g, int b) {
    fill_circle(cx - 7, cy + 9, 5, r, g, b, 255);
    fill_circle(cx + 9, cy + 6, 5, r, g, b, 255);
    fill_rect(cx - 3, cy - 11, 3, 20, r, g, b, 255);
    fill_rect(cx + 12, cy - 14, 3, 20, r, g, b, 255);
    draw_line(cx - 2, cy - 10, cx + 13, cy - 14, 4, r, g, b, 255);
}

static void icon_car(int cx, int cy, int r, int g, int b) {
    draw_rr(cx - 16, cy - 1, 32, 11, 4, r, g, b, 255);
    draw_rr(cx - 10, cy - 9, 20, 10, 4, r, g, b, 230);
    fill_circle(cx - 10, cy + 10, 4, 24, 20, 18, 255);
    fill_circle(cx + 10, cy + 10, 4, 24, 20, 18, 255);
    ring_circle(cx - 10, cy + 10, 4, 2, r, g, b, 255);
    ring_circle(cx + 10, cy + 10, 4, 2, r, g, b, 255);
}

static void icon_folder(int cx, int cy, int r, int g, int b) {
    draw_rr(cx - 14, cy - 10, 13, 6, 2, r, g, b, 255);
    draw_rr(cx - 14, cy - 6, 28, 18, 3, r, g, b, 255);
}

static void icon_power(int cx, int cy, int r, int g, int b) {
    for (int dy = -12; dy <= 12; dy++)
        for (int dx = -12; dx <= 12; dx++) {
            if (dy < -5 && dx >= -4 && dx <= 4) continue;
            int d2 = dx * dx + dy * dy;
            if (d2 <= 144 && d2 >= 81) blend_px(cx + dx, cy + 2 + dy, r, g, b, 255);
        }
    draw_rr(cx - 1, cy - 13, 3, 12, 1, r, g, b, 255);
}

static void icon_bt(int cx, int cy, int r, int g, int b) {
    draw_line(cx, cy - 6, cx, cy + 6, 1, r, g, b, 255);
    draw_line(cx, cy - 6, cx + 4, cy - 3, 1, r, g, b, 255);
    draw_line(cx + 4, cy - 3, cx - 3, cy + 3, 1, r, g, b, 255);
    draw_line(cx, cy + 6, cx + 4, cy + 3, 1, r, g, b, 255);
    draw_line(cx + 4, cy + 3, cx - 3, cy - 3, 1, r, g, b, 255);
}

/* Fallback warm bronze gradient if home_bg.raw isn't found */
static void fill_bronze_fallback(void) {
    for (int y = 0; y < SCR_H; y++) {
        for (int x = 0; x < SCR_W; x++) {
            int r = 24 + (y * 16) / SCR_H + (x < 400 ? (400 - x) * 28 / 400 : 0);
            int g = 14 + (y * 10) / SCR_H + (x < 400 ? (400 - x) * 16 / 400 : 0);
            int b = 10 + (y * 8) / SCR_H;
            g_home_base[y * SCR_W + x] = rgb565(r, g, b);
        }
    }
}

/* Compose current screen chrome into g_fb (text drawn afterwards via WinCE GDI) */
static void compose_home(void) {
    memcpy(g_fb, g_home_base, SCR_W * SCR_H * 2);

    /* Top subtle dark vignette bar for crisp status icons */
    for (int y = 0; y < 44; y++)
        fill_rect(0, y, SCR_W, 1, 10, 7, 5, (44 - y) * 3);

    /* Top-right status icons (Signal bars, Battery/RAM box, Bluetooth, GPS dot) */
    fill_rect(650, 26, 3, 4, 240, 236, 232, 230);
    fill_rect(655, 23, 3, 7, 240, 236, 232, 230);
    fill_rect(660, 19, 3, 11, 240, 236, 232, 230);
    draw_rr_border(710, 18, 22, 12, 2, 240, 236, 232, 210);
    fill_rect(732, 21, 2, 6, 240, 236, 232, 200);
    fill_rect(713, 21, 12, 6, 52, 211, 153, 220);
    icon_bt(748, 24, 240, 236, 232);
    fill_circle(772, 24, 4, 52, 211, 153, 240);

    /* Right side vertical divider next to huge clock (matches reference home-before-after.png) */
    fill_rect(706, 92, 1, 78, 230, 190, 150, 120);

    /* Right translucent warm-bronze info card (mirrors prayer card slot from reference!) */
    draw_rr(492, 196, 286, 106, 22, 34, 22, 16, 175);
    draw_rr_border(492, 196, 286, 106, 22, 222, 165, 118, 125);
    /* Subtle golden horizon accent line inside info card */
    draw_rr(516, 284, 238, 2, 1, 235, 175, 118, 110);

    /* Bottom-left translucent bronze Now-Playing bar */
    draw_rr(22, 360, 464, 96, 22, 24, 16, 12, 205);
    draw_rr_border(22, 360, 464, 96, 22, 222, 165, 118, 130);

    /* Album art 64x64 rounded square */
    if (g_has_art) {
        for (int ay = 0; ay < 64; ay++) {
            for (int ax = 0; ax < 64; ax++) {
                int dx = ax < 8 ? 8 - ax : (ax >= 56 ? ax - 55 : 0);
                int dy = ay < 8 ? 8 - ay : (ay >= 56 ? ay - 55 : 0);
                if (dx * dx + dy * dy <= 64)
                    g_fb[(376 + ay) * SCR_W + (38 + ax)] = g_art[ay * 64 + ax];
            }
        }
    } else {
        draw_rr(38, 376, 64, 64, 10, 168, 85, 160, 220);
        icon_music(70, 408, 255, 255, 255);
    }
    draw_rr_border(38, 376, 64, 64, 10, 255, 210, 170, 120);

    /* Progress bar inside Now Playing bar */
    draw_rr(116, 434, 152, 4, 2, 255, 255, 255, 60);
    draw_rr(116, 434, 68, 4, 2, 240, 178, 112, 240);

    /* Prev / Big Glowing Play-Pause Circle / Next */
    draw_tri(312, 398, 312, 414, 300, 406, 245, 238, 230, 240);
    fill_rect(297, 398, 3, 16, 245, 238, 230, 240);

    fill_circle(362, 406, 28, 44, 29, 21, 200);
    ring_circle(362, 406, 28, 2, 240, 178, 112, 230);
    draw_tri(356, 394, 356, 418, 376, 406, 255, 248, 240, 255);

    draw_tri(410, 398, 410, 414, 422, 406, 245, 238, 230, 240);
    fill_rect(422, 398, 3, 16, 245, 238, 230, 240);

    /* Subtle divider + speaker bar on right edge of music card */
    fill_rect(442, 378, 1, 60, 255, 220, 185, 55);
    fill_rect(456, 402, 5, 8, 240, 230, 220, 220);
    draw_tri(460, 402, 466, 396, 466, 416, 240, 230, 220, 220);
    draw_rr(455, 424, 20, 3, 1, 240, 178, 112, 230);

    /* Bottom-right 3 tall rounded-square glass tiles: Navigate | Call | Apps */
    static const int bx[3] = { 502, 598, 694 };
    for (int i = 0; i < 3; i++) {
        draw_rr(bx[i], 360, 84, 96, 20, 34, 22, 16, 195);
        draw_rr_border(bx[i], 360, 84, 96, 20, 222, 165, 118, 130);
    }
    icon_nav(544, 398, 255, 244, 232);
    icon_phone(640, 398, 255, 244, 232);
    icon_apps(736, 398, 255, 244, 232);
}

static void compose_apps_drawer(void) {
    compose_home();
    /* Dim background + centered glass Apps Drawer */
    fill_rect(0, 0, SCR_W, SCR_H, 8, 6, 5, 165);
    draw_rr(72, 68, 656, 344, 26, 28, 20, 16, 235);
    draw_rr_border(72, 68, 656, 344, 26, 230, 172, 120, 170);

    /* 2x3 big tiles inside drawer */
    static const int tx[3] = { 108, 308, 508 };
    static const int ty[2] = { 130, 266 };
    static const u8 ac[6][3] = {
        { 34, 211, 238 },  /* Music */
        { 56, 189, 248 },  /* 3D Car */
        { 52, 211, 153 },  /* Maps */
        { 251, 191, 36 },  /* Files */
        { 245, 158, 11 },  /* Stock UI */
        { 248, 113, 113 }, /* Exit */
    };
    for (int row = 0; row < 2; row++) {
        for (int col = 0; col < 3; col++) {
            int k = row * 3 + col;
            draw_rr(tx[col], ty[row], 184, 114, 18, 42, 30, 24, 220);
            draw_rr_border(tx[col], ty[row], 184, 114, 18, ac[k][0], ac[k][1], ac[k][2], 145);
            int cx = tx[col] + 92, cy = ty[row] + 44;
            fill_circle(cx, cy, 26, ac[k][0], ac[k][1], ac[k][2], 42);
            switch (k) {
            case 0: icon_music(cx, cy, ac[k][0], ac[k][1], ac[k][2]); break;
            case 1: icon_car(cx, cy, ac[k][0], ac[k][1], ac[k][2]); break;
            case 2: icon_nav(cx, cy, ac[k][0], ac[k][1], ac[k][2]); break;
            case 3: icon_folder(cx, cy, ac[k][0], ac[k][1], ac[k][2]); break;
            case 4: icon_phone(cx, cy, ac[k][0], ac[k][1], ac[k][2]); break;
            case 5: icon_power(cx, cy, ac[k][0], ac[k][1], ac[k][2]); break;
            }
        }
    }
    /* Close pill */
    draw_rr(618, 82, 86, 32, 10, 55, 38, 30, 230);
    draw_rr_border(618, 82, 86, 32, 10, 230, 172, 120, 140);
}

static void compose_car3d(void) {
    memcpy(g_fb, g_car_buf, SCR_W * SCR_H * 2);
    /* Top floating pill */
    draw_rr(22, 18, 120, 38, 14, 10, 20, 34, 200);
    draw_rr_border(22, 18, 120, 38, 14, 56, 189, 248, 160);
    /* Bottom sleek floating control bar (mirrors 3d-car-lighting.jpg bottom glass!) */
    draw_rr(180, 404, 440, 56, 20, 10, 20, 34, 205);
    draw_rr_border(180, 404, 440, 56, 20, 56, 189, 248, 150);

    draw_rr(202, 414, 88, 36, 12, 22, 40, 62, 220);
    draw_rr_border(202, 414, 88, 36, 12, 56, 189, 248, 130);

    draw_rr(304, 414, 192, 36, 12, 14, 116, 144, g_car_auto ? 190 : 90);
    draw_rr_border(304, 414, 192, 36, 12, 125, 211, 252, 170);

    draw_rr(510, 414, 88, 36, 12, 22, 40, 62, 220);
    draw_rr_border(510, 414, 88, 36, 12, 56, 189, 248, 130);
}

#ifdef HOST_PREVIEW
static void load_raw_host(const char *p, u16 *dst, int bytes) {
    FILE *f = fopen(p, "rb");
    if (f) { fread(dst, 1, bytes, f); fclose(f); }
}
int main(int argc, char **argv) {
    const char *mode = (argc > 1) ? argv[1] : "home";
    const char *out  = (argc > 2) ? argv[2] : "/tmp/out.ppm";
    load_raw_host("dist/KWID/home_bg.raw", g_home_base, SCR_W * SCR_H * 2);
    load_raw_host("dist/KWID/art.raw", g_art, 64 * 64 * 2);
    g_has_art = 1;
    load_raw_host("dist/KWID/car_0.raw", g_car_buf, SCR_W * SCR_H * 2);
    if (strcmp(mode, "apps") == 0) compose_apps_drawer();
    else if (strcmp(mode, "car3d") == 0) compose_car3d();
    else compose_home();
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
static u16 *g_dib_bits;
static H g_fnt_clock, g_fnt_temp, g_fnt_date, g_fnt_card, g_fnt_title, g_fnt_sub, g_fnt_tiny;
static int g_hidden_for_rvc, g_running = 1;
static int g_drag_x;
static wchar_t g_card_title[48], g_card_sub1[48], g_card_sub2[48];
static wchar_t g_now_title[48], g_now_sub[48];

static void wcpy(wchar_t *d, const wchar_t *s, int m) {
    int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0;
}

static void ascii_to_w(wchar_t *d, const char *s, int m) {
    int i = 0; while (s[i] && i < m - 1) { d[i] = (wchar_t)(u8)s[i]; i++; } d[i] = 0;
}

static int load_file(const wchar_t *p1, const wchar_t *p2, void *dst, U bytes) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        p1, 0x80000000u, 1, 0, 3, 0, 0
    );
    if (f == (H)-1 && p2) {
        f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
            p2, 0x80000000u, 1, 0, 3, 0, 0
        );
    }
    if (f == (H)-1) return 0;
    U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(f, dst, bytes, &got, 0);
    F(iCloseHandle, int(*)(H))(f);
    return got == bytes;
}

static void parse_ini(void) {
    char buf[1024];
    memset(buf, 0, sizeof(buf));
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\KWID\\home.ini", 0x80000000u, 1, 0, 3, 0, 0
    );
    if (f == (H)-1) {
        f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
            u"\\Storage Card4\\KWID\\home.ini", 0x80000000u, 1, 0, 3, 0, 0
        );
    }
    if (f == (H)-1) return;
    U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(f, buf, sizeof(buf) - 1, &got, 0);
    F(iCloseHandle, int(*)(H))(f);

    char *p = buf;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (!*p) break;
        if (*p == '#') { while (*p && *p != '\n') p++; continue; }
        char *eq = p;
        while (*eq && *eq != '=' && *eq != '\n') eq++;
        if (*eq != '=') { p = eq; continue; }
        char *ke = eq;
        while (ke > p && (ke[-1] == ' ' || ke[-1] == '\t')) ke--;
        *ke = 0;
        char *val = eq + 1;
        while (*val == ' ' || *val == '\t') val++;
        char *ve = val;
        while (*ve && *ve != '\r' && *ve != '\n') ve++;
        while (ve > val && (ve[-1] == ' ' || ve[-1] == '\t')) ve--;
        char saved = *ve;
        *ve = 0;

        /* Match keys */
        if (p[0]=='c'&&p[1]=='l'&&p[6]=='1') g_clock_12h = (val[0] == '1');
        else if (p[0]=='c'&&p[5]=='t') ascii_to_w(g_card_title, val, 48);
        else if (p[0]=='c'&&p[5]=='s'&&p[8]=='1') ascii_to_w(g_card_sub1, val, 48);
        else if (p[0]=='c'&&p[5]=='s'&&p[8]=='2') ascii_to_w(g_card_sub2, val, 48);
        else if (p[0]=='t'&&p[1]=='z') {
            int sgn = 1, v = 0;
            char *q = val;
            if (*q == '-') { sgn = -1; q++; }
            while (*q >= '0' && *q <= '9') { v = v * 10 + (*q - '0'); q++; }
            g_tz_off_min = sgn * v;
        }
        p = saved ? ve + 1 : ve;
    }
}

static void load_car_angle(int idx) {
    g_car_idx = ((idx % 4) + 4) % 4;
    wchar_t p1[] = u"\\MD\\KWID\\car_0.raw";
    wchar_t p2[] = u"\\Storage Card4\\KWID\\car_0.raw";
    p1[13] = (wchar_t)('0' + g_car_idx);
    p2[24] = (wchar_t)('0' + g_car_idx);
    if (!load_file(p1, p2, g_car_buf, SCR_W * SCR_H * 2)) {
        memcpy(g_car_buf, g_home_base, SCR_W * SCR_H * 2);
    }
}

static void rebuild_surface(void) {
    if (g_mode == MODE_APPS) compose_apps_drawer();
    else if (g_mode == MODE_CAR3D) compose_car3d();
    else compose_home();
    if (g_dib_bits) memcpy(g_dib_bits, g_fb, SCR_W * SCR_H * 2);
}

static int launch_app(const wchar_t *p1, const wchar_t *p2) {
    PROCINFO pi;
    memset(&pi, 0, sizeof(pi));
    int ok = F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
        p1, 0, 0, 0, 0, 0, 0, 0, 0, &pi
    );
    if (!ok && p2) {
        memset(&pi, 0, sizeof(pi));
        ok = F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
            p2, 0, 0, 0, 0, 0, 0, 0, 0, &pi
        );
    }
    if (ok) {
        if (pi.proc) F(iCloseHandle, int(*)(H))(pi.proc);
        if (pi.thread) F(iCloseHandle, int(*)(H))(pi.thread);
    }
    return ok;
}

static H make_font(int h, int w) {
    LOGFONTW lf;
    memset(&lf, 0, sizeof(lf));
    lf.height = -h;
    lf.weight = w;
    lf.quality = 4;
    wcpy(lf.face, u"Tahoma", 32);
    return F(iCreateFontIndirectW, H(*)(const LOGFONTW *))(&lf);
}

static void draw_txt(H dc, H fnt, int x, int y, int w, int h, const wchar_t *s, U bgr, U fmt) {
    RECT rc; rc.left = x; rc.top = y; rc.right = x + w; rc.bottom = y + h;
    F(iSelectObject, H(*)(H, H))(dc, fnt);
    F(iSetTextColor, U(*)(H, U))(dc, bgr);
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, s, -1, &rc, fmt);
}

static void fmt2(wchar_t *o, int v) {
    o[0] = (wchar_t)('0' + ((v / 10) % 10));
    o[1] = (wchar_t)('0' + (v % 10));
    o[2] = 0;
}

static void fmt_u(wchar_t *o, U v) {
    wchar_t t[12]; int i = 0, j = 0;
    if (!v) { o[0] = '0'; o[1] = 0; return; }
    while (v) { t[i++] = (wchar_t)('0' + (v % 10)); v /= 10; }
    while (i) o[j++] = t[--i];
    o[j] = 0;
}

static void paint_all(H dc) {
    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
    F(iSetBkMode, int(*)(H, int))(dc, 1);

    if (g_mode == MODE_CAR3D) {
        static const wchar_t *ang[4] = {
            u"Front 3/4 · Blue Studio",
            u"Front 3/4 (R) · Blue Studio",
            u"Rear 3/4 · Bronze Stage",
            u"Rear 3/4 (R) · Bronze Stage",
        };
        draw_txt(dc, g_fnt_sub, 22, 18, 120, 38, u"<  HOME", 0x00F5EFEAu, 0x25);
        draw_txt(dc, g_fnt_sub, 202, 414, 88, 36, u"< PREV", 0x00FCE37Du, 0x25);
        draw_txt(dc, g_fnt_sub, 304, 414, 192, 36, g_car_auto ? u"AUTO SPIN: ON" : u"AUTO SPIN: OFF", 0x00FFFFFFu, 0x25);
        draw_txt(dc, g_fnt_sub, 510, 414, 88, 36, u"NEXT >", 0x00FCE37Du, 0x25);
        draw_txt(dc, g_fnt_tiny, 220, 378, 360, 22, ang[g_car_idx], 0x00E8D5C4u, 0x25);
        return;
    }

    /* Compute clock + date */
    SYSTEMTIME st;
    memset(&st, 0, sizeof(st));
    F(iGetLocalTime, void(*)(SYSTEMTIME *))(&st);
    int total_m = st.hour * 60 + st.minute + g_tz_off_min;
    while (total_m < 0) total_m += 1440;
    total_m %= 1440;
    int hr = total_m / 60, mn = total_m % 60;
    int disp_hr = g_clock_12h ? (hr % 12 == 0 ? 12 : hr % 12) : hr;
    wchar_t clk[10], t1[4], t2[4];
    fmt2(t1, disp_hr); fmt2(t2, mn);
    int ci = 0;
    if (!(g_clock_12h && t1[0] == '0')) clk[ci++] = t1[0];
    clk[ci++] = t1[1]; clk[ci++] = ':'; clk[ci++] = t2[0]; clk[ci++] = t2[1]; clk[ci] = 0;

    static const wchar_t *dows[7] = { u"Sunday", u"Monday", u"Tuesday", u"Wednesday", u"Thursday", u"Friday", u"Saturday" };
    static const wchar_t *mons[12] = { u"Jan", u"Feb", u"Mar", u"Apr", u"May", u"Jun", u"Jul", u"Aug", u"Sep", u"Oct", u"Nov", u"Dec" };
    wchar_t dbuf[40]; int p = 0;
    const wchar_t *s = dows[st.dow % 7]; while (*s) dbuf[p++] = *s++;
    dbuf[p++] = ','; dbuf[p++] = ' ';
    wchar_t ds[4]; fmt_u(ds, st.day); for (int i = 0; ds[i]; i++) dbuf[p++] = ds[i];
    dbuf[p++] = ' ';
    s = mons[(st.month >= 1 && st.month <= 12) ? (st.month - 1) : 0]; while (*s) dbuf[p++] = *s++;
    dbuf[p] = 0;

    /* RAM % readout in top status bar */
    MEMSTAT ms; memset(&ms, 0, sizeof(ms)); ms.length = sizeof(ms);
    F(iGlobalMemoryStatus, void(*)(MEMSTAT *))(&ms);
    wchar_t ram[12], rn[8]; fmt_u(rn, ms.mem_load);
    int ri = 0; for (int i = 0; rn[i]; i++) ram[ri++] = rn[i]; ram[ri++] = '%'; ram[ri] = 0;
    draw_txt(dc, g_fnt_tiny, 668, 15, 40, 18, ram, 0x00EAECEFu, 0x25);

    /* Huge clock + date + right label */
    draw_txt(dc, g_fnt_clock, 468, 72, 228, 86, clk, 0x00FFFFFFu, 0x26 /* RIGHT|VCENTER|SINGLELINE */);
    draw_txt(dc, g_fnt_temp,  714, 96, 72, 54, u"KWID", 0x00C8E4F6u, 0x24);
    draw_txt(dc, g_fnt_date,  468, 154, 228, 26, dbuf, 0x00B6BDC9u, 0x26);

    /* Warm bronze glass info card */
    draw_txt(dc, g_fnt_card, 514, 210, 246, 26, g_card_title, 0x00FFFFFFu, 0x24);
    draw_txt(dc, g_fnt_sub,  514, 238, 246, 20, g_card_sub1, 0x00B6BDC9u, 0x24);
    draw_txt(dc, g_fnt_sub,  514, 258, 246, 20, g_card_sub2, 0x0096B8E5u, 0x24);

    /* Bottom-left Now Playing bar text */
    draw_txt(dc, g_fnt_tiny,  116, 374, 174, 16, u"USB / Bluetooth Audio", 0x00B6BDC9u, 0x24);
    draw_txt(dc, g_fnt_title, 116, 391, 174, 22, g_now_title, 0x00FFFFFFu, 0x24);
    draw_txt(dc, g_fnt_tiny,  116, 413, 174, 16, g_now_sub, 0x00B6BDC9u, 0x24);
    draw_txt(dc, g_fnt_tiny,  116, 440, 48, 14, u"0:42", 0x00A4B0C0u, 0x24);
    draw_txt(dc, g_fnt_tiny,  228, 440, 42, 14, u"3:18", 0x00A4B0C0u, 0x26);

    /* Bottom-right 3 glass buttons */
    draw_txt(dc, g_fnt_tiny, 502, 424, 84, 20, u"Navigate", 0x00F5EFEAu, 0x25);
    draw_txt(dc, g_fnt_tiny, 598, 424, 84, 20, u"Call",     0x00F5EFEAu, 0x25);
    draw_txt(dc, g_fnt_tiny, 694, 424, 84, 20, u"Apps",     0x00F5EFEAu, 0x25);

    if (g_mode == MODE_APPS) {
        draw_txt(dc, g_fnt_card, 108, 82, 300, 32, u"Apps & Controls", 0x00FFFFFFu, 0x24);
        draw_txt(dc, g_fnt_sub,  618, 82, 86, 32, u"CLOSE", 0x00D8E8F8u, 0x25);
        static const int tx[3] = { 108, 308, 508 };
        static const int ty[2] = { 130, 266 };
        static const wchar_t *lb[6] = { u"Music Player", u"3D Car View", u"Offline Maps", u"Files", u"Renault Stock", u"Exit to WinCE" };
        for (int r = 0; r < 2; r++)
            for (int c = 0; c < 3; c++)
                draw_txt(dc, g_fnt_title, tx[c], ty[r] + 76, 184, 26, lb[r * 3 + c], 0x00FFFFFFu, 0x25);
    }
}

static int hit_test(int x, int y) {
    if (g_mode == MODE_CAR3D) {
        if (x >= 22 && x < 142 && y >= 18 && y < 56) return ACT_CAR_HOME;
        if (y >= 410 && y < 454) {
            if (x >= 202 && x < 290) return ACT_CAR_PREV;
            if (x >= 304 && x < 496) return ACT_CAR_AUTO;
            if (x >= 510 && x < 598) return ACT_CAR_NEXT;
        }
        return ACT_NONE;
    }
    if (g_mode == MODE_APPS) {
        if (x >= 618 && x < 704 && y >= 82 && y < 114) return ACT_CLOSE_OVERLAY;
        static const int tx[3] = { 108, 308, 508 };
        static const int ty[2] = { 130, 266 };
        static const int ids[6] = { ACT_APP_MUSIC, ACT_APP_CAR3D, ACT_APP_MAPS, ACT_APP_FILES, ACT_APP_STOCK, ACT_APP_EXIT };
        for (int r = 0; r < 2; r++)
            for (int c = 0; c < 3; c++)
                if (x >= tx[c] && x < tx[c] + 184 && y >= ty[r] && y < ty[r] + 114)
                    return ids[r * 3 + c];
        if (x < 72 || x >= 728 || y < 68 || y >= 412) return ACT_CLOSE_OVERLAY;
        return ACT_NONE;
    }
    /* HOME mode */
    if (x >= 502 && x < 586 && y >= 360 && y < 456) return ACT_NAV;
    if (x >= 598 && x < 682 && y >= 360 && y < 456) return ACT_CALL;
    if (x >= 694 && x < 778 && y >= 360 && y < 456) return ACT_APPS;
    if (x >= 22  && x < 486 && y >= 360 && y < 456) return ACT_MUSIC_PLAY;
    /* Tapping the Kwid on the turntable opens 3D Car View! */
    if (x >= 20  && x < 460 && y >= 110 && y < 350) return ACT_CAR3D;
    return ACT_NONE;
}

static void run_action(int act) {
    switch (act) {
    case ACT_NAV:
    case ACT_APP_MAPS:
        launch_app(u"\\MD\\MAP.EXE", u"\\Storage Card4\\KWID\\MAP.EXE");
        g_mode = MODE_HOME;
        break;
    case ACT_MUSIC_PLAY:
    case ACT_APP_MUSIC:
        launch_app(u"\\MD\\PLAYER.EXE", u"\\Storage Card4\\KWID\\PLAYER.EXE");
        g_mode = MODE_HOME;
        break;
    case ACT_APPS:
        g_mode = MODE_APPS;
        break;
    case ACT_CLOSE_OVERLAY:
    case ACT_CAR_HOME:
        g_mode = MODE_HOME;
        break;
    case ACT_CAR3D:
    case ACT_APP_CAR3D:
        load_car_angle(g_car_idx);
        g_mode = MODE_CAR3D;
        break;
    case ACT_CAR_PREV:
        g_car_auto = 0;
        load_car_angle(g_car_idx - 1);
        break;
    case ACT_CAR_NEXT:
        g_car_auto = 0;
        load_car_angle(g_car_idx + 1);
        break;
    case ACT_CAR_AUTO:
        g_car_auto = !g_car_auto;
        break;
    case ACT_APP_FILES:
        launch_app(u"\\Windows\\explorer.exe", 0);
        g_mode = MODE_HOME;
        break;
    case ACT_CALL:
    case ACT_APP_STOCK:
        if (launch_app(u"\\Storage Card\\System\\AppMain.exe", 0)) {
            g_running = 0;
            F(iPostQuitMessage, void(*)(int))(0);
        }
        break;
    case ACT_APP_EXIT:
        g_running = 0;
        F(iPostQuitMessage, void(*)(int))(0);
        break;
    }
    rebuild_surface();
    F(iInvalidateRect, int(*)(H, const RECT *, int))(g_hwnd, 0, 0);
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    switch (msg) {
    case 0x000F: {
        PAINTSTRUCT ps;
        H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        paint_all(dc);
        F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps);
        return 0;
    }
    case 0x0201:
        g_drag_x = lp & 0xFFFF;
        return 0;
    case 0x0202: {
        int x = lp & 0xFFFF;
        int y = (lp >> 16) & 0xFFFF;
        if (g_mode == MODE_CAR3D) {
            int dx = x - g_drag_x;
            if (dx > 50) { g_car_auto = 0; load_car_angle(g_car_idx + 1); rebuild_surface(); F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0; }
            if (dx < -50) { g_car_auto = 0; load_car_angle(g_car_idx - 1); rebuild_surface(); F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0; }
        }
        int act = hit_test(x, y);
        if (act != ACT_NONE) run_action(act);
        return 0;
    }
    case 0x0113: {
        /* Hard Safety Rule: NEVER cover RVC WND reverse camera */
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"RVC WND", 0);
        int rvc_on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (rvc_on && !g_hidden_for_rvc) {
            F(iShowWindow, int(*)(H, int))(h, 0);
            g_hidden_for_rvc = 1;
        } else if (!rvc_on && g_hidden_for_rvc) {
            F(iShowWindow, int(*)(H, int))(h, 5);
            F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u);
            g_hidden_for_rvc = 0;
        }
        static int tick;
        if (!g_hidden_for_rvc) {
            if (g_mode == MODE_CAR3D && g_car_auto && ++g_car_tick >= 20) {
                g_car_tick = 0;
                load_car_angle(g_car_idx + 1);
                rebuild_surface();
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            }
            if (++tick >= 10) {
                tick = 0;
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            }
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

    wcpy(g_card_title, u"Renault Kwid", 48);
    wcpy(g_card_sub1,  u"LAN5200WR2  ·  WinCE 6.0", 48);
    wcpy(g_card_sub2,  u"Tap car for 3D · Apps for menu", 48);
    wcpy(g_now_title,  u"Midnight Player", 48);
    wcpy(g_now_sub,    u"Tap to play USB MP3 / WAV", 48);
    g_car_auto = 1;

    parse_ini();

    if (!load_file(u"\\MD\\KWID\\home_bg.raw", u"\\Storage Card4\\KWID\\home_bg.raw", g_home_base, SCR_W * SCR_H * 2))
        fill_bronze_fallback();
    g_has_art = load_file(u"\\MD\\KWID\\art.raw", u"\\Storage Card4\\KWID\\art.raw", g_art, 64 * 64 * 2);

    H sdc = F(iGetDC, H(*)(H))(0);
    BMI bi; memset(&bi, 0, sizeof(bi));
    bi.size = 40; bi.w = SCR_W; bi.h = -SCR_H; bi.planes = 1; bi.bpp = 16; bi.comp = 3;
    bi.masks[0] = 0xF800; bi.masks[1] = 0x07E0; bi.masks[2] = 0x001F;
    g_bmp = F(iCreateDIBSection, H(*)(H, const BMI *, U, void **, H, U))(sdc, &bi, 0, (void **)&g_dib_bits, 0, 0);
    g_memdc = F(iCreateCompatibleDC, H(*)(H))(sdc);
    F(iReleaseDC, int(*)(H, H))(0, sdc);
    if (!g_bmp || !g_dib_bits || !g_memdc) return 2;
    F(iSelectObject, H(*)(H, H))(g_memdc, g_bmp);

    g_fnt_clock = make_font(74, 400);
    g_fnt_temp  = make_font(22, 600);
    g_fnt_date  = make_font(17, 400);
    g_fnt_card  = make_font(20, 600);
    g_fnt_title = make_font(16, 700);
    g_fnt_sub   = make_font(14, 400);
    g_fnt_tiny  = make_font(12, 400);

    rebuild_surface();

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidHomeV2";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidHomeV2", u"KWID Home", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
    );
    if (!g_hwnd) return 3;

    F(iShowWindow, int(*)(H, int))(g_hwnd, 5);
    F(iSetTimer, U(*)(H, U, U, void *))(g_hwnd, 1, 100, 0);

    MSG msg;
    while (g_running) {
        while (F(iPeekMessageW, int(*)(MSG *, H, U, U, U))(&msg, 0, 0, 0, 1)) {
            if (msg.msg == 0x0012) { g_running = 0; break; }
            F(iTranslateMessage, int(*)(const MSG *))(&msg);
            F(iDispatchMessageW, int(*)(const MSG *))(&msg);
        }
        F(iSleep, void(*)(U))(25);
    }

    F(iKillTimer, int(*)(H, U))(g_hwnd, 1);
    F(iDeleteObject, int(*)(H))(g_fnt_clock);
    F(iDeleteObject, int(*)(H))(g_fnt_temp);
    F(iDeleteObject, int(*)(H))(g_fnt_date);
    F(iDeleteObject, int(*)(H))(g_fnt_card);
    F(iDeleteObject, int(*)(H))(g_fnt_title);
    F(iDeleteObject, int(*)(H))(g_fnt_sub);
    F(iDeleteObject, int(*)(H))(g_fnt_tiny);
    F(iDeleteDC, int(*)(H))(g_memdc);
    F(iDeleteObject, int(*)(H))(g_bmp);
    return 0;
}
#endif /* !HOST_PREVIEW */
