/* MAP.EXE v9.0 — Offline Google-Maps-Style Vector Navigator for Renault Kwid MediaNav
 * Target: LAN5200WR2, WinCE 6.0 MIPS32 LE (~500 MHz, ~233 MB RAM), 800x480 single-touch resistive.
 *
 * Engine: KVEC v1 spatial binary vector tiles (5 full states: HR, DL, HP, RJ, PB)
 *   - \MD\KWID\MAP\map_5states.kvec  (macro Z5..Z11 + detail Z12..Z16 vector tiles)
 *   - \MD\KWID\MAP\places.idx        (alphabetically sorted O(log N) prefix search index)
 *   - \MD\KWID\MAP\routes.krg        (CSR road graph for offline binary-heap A* routing)
 *   (Falls back to \Storage Card4\KWID\MAP\ if not found on USB \MD\.)
 *
 * Key features:
 *   - Light Google-Maps-style theme: crisp white streets w/ casing, golden NH highways,
 *     soft blue water, green parks, blue route line, red pin, blue GPS dot w/ heading cone.
 *   - Progressive zoom decluttering (Z5..Z16) + collision-free label placement (cities ->
 *     towns -> villages -> highway shields -> POIs -> street names).
 *   - Bounded LRU tile cache (max 64 detail + 16 macro tiles, <= 12 MB heap cap).
 *   - Double-buffered offscreen 16-bit RGB565 DIB; NO idle full-screen repaint loop.
 *   - Offline prefix search (fixed ZXCVBNM row), tap-to-drop-pin + GO, distance + ETA.
 *   - Turn-by-turn banner: next maneuver arrow, distance to turn, road name, route snapping
 *     (<= 60 m), heading-up / north-up rotation, auto-recenter, off-route auto-rerouting.
 *   - HARD SAFETY: checks RVC WND every 100 ms & hides immediately while reversing.
 *     Never modifies stock firmware, registry, or AppMain.exe / NNGNAVI.EXE.
 */

#ifdef HOST_PREVIEW
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
typedef unsigned int U;
typedef unsigned short u16;
typedef unsigned char u8;
typedef int i32;
typedef short i16;
#else
#include "../common/audio_session.h"
typedef unsigned short wchar_t;
typedef unsigned int U;
typedef unsigned short u16;
typedef unsigned char u8;
typedef int i32;
typedef short i16;
typedef void *H;

extern void *IAT[];
extern char __bss_start[], __bss_end[];

enum {
    iCreateFileW, iReadFile, iWriteFile, iCloseHandle, iSetFilePointer, iGetFileSize,
    iLocalAlloc, iLocalFree,
    iCreateProcessW,
    iGetCommState, iSetCommState, iSetCommTimeouts,
    iFindWindowW, iIsWindowVisible,
    iRegisterClassW, iCreateWindowExW, iDefWindowProcW,
    iShowWindow, iSetWindowPos, iInvalidateRect,
    iBeginPaint, iEndPaint, iGetDC, iReleaseDC,
    iCreateCompatibleDC, iCreateDIBSection, iSelectObject, iBitBlt,
    iDeleteDC, iDeleteObject,
    iCreateFontIndirectW, iSetBkMode, iSetTextColor, iDrawTextW,
    iPeekMessageW, iTranslateMessage, iDispatchMessageW, iPostQuitMessage,
    iSetTimer, iKillTimer, iSetCapture, iReleaseCapture, iSleep, iGetTickCount,
};

#define F(i, T) ((T)IAT[i])

void *memset(void *d, int c, U n) { u8 *p = (u8 *)d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, U n) {
    if (!(((U)d | (U)s | n) & 3u)) {
        U *dw = (U *)d; const U *sw = (const U *)s; U nw = n >> 2;
        while (nw >= 4) { dw[0] = sw[0]; dw[1] = sw[1]; dw[2] = sw[2]; dw[3] = sw[3]; dw += 4; sw += 4; nw -= 4; }
        while (nw--) *dw++ = *sw++;
        return d;
    }
    u8 *p = (u8 *)d; const u8 *q = (const u8 *)s; while (n--) *p++ = *q++; return d;
}

typedef struct { int x, y; } PT;
typedef struct { int left, top, right, bottom; } RECT;
typedef struct { H hwnd; U msg; U wp; int lp; U time; PT pt; } MSG;
typedef struct { U style; void *proc; int ce, we; H inst, icon, cur, bg; const wchar_t *menu, *cls; } WNDCLASSW;
typedef struct { H hdc; int erase; RECT rc; int restore, incupd; u8 rgb[32]; } PAINTSTRUCT;
typedef struct { U size; int w, h; u16 planes, bpp; U comp, isz; int xp, yp; U used, imp; U masks[3]; } BMI;
typedef struct {
    int height, width, escapement, orientation, weight;
    u8 italic, underline, strikeout, charset, out_prec, clip_prec, quality, pitch;
    wchar_t face[32];
} LOGFONTW;
typedef struct { U read_interval, read_mult, read_const, write_mult, write_const; } COMMTIMEOUTS;
typedef struct {
    U DCBlength, BaudRate, flags; u16 wReserved, XonLim, XoffLim;
    u8 ByteSize, Parity, StopBits; char XonChar, XoffChar, ErrorChar, EofChar, EvtChar; u16 wReserved1;
} DCB;
typedef struct { H proc, thread; U pid, tid; } PROCINFO;

static void *k_alloc(U sz) { return sz ? F(iLocalAlloc, void *(*)(U, U))(0x0040u, sz) : 0; }
static void  k_free(void *p) { if (p) F(iLocalFree, void *(*)(void *))(p); }
#endif

#ifdef HOST_PREVIEW
static void *k_alloc(U sz) { return sz ? calloc(1, sz) : 0; }
static void  k_free(void *p) { free(p); }
#endif

#define SCR_W 800
#define SCR_H 480
#define MAP_CY (SCR_H / 2)

/* Bounded LRU cache limits: keeps RAM safely <= 12 MB on 233 MB WinCE head unit */
#define MAX_MCACHE 16
#define MAX_DCACHE 64
#define MAX_CACHE_BYTES (12u * 1024u * 1024u)

#define MAX_TRAIL 128
#define MAX_LABELS 96
#define MAX_PATH_N 8192
#define MAX_HEAP 65536
#define MAX_POLY_V 130

/* ---------- Portable Helpers (no libc / no 64-bit divdi3) ---------- */
static U rd_u16(const u8 *b) { return (U)b[0] | ((U)b[1] << 8); }
static U rd_u32(const u8 *b) { return (U)b[0] | ((U)b[1] << 8) | ((U)b[2] << 16) | ((U)b[3] << 24); }
static i32 rd_i32(const u8 *b) { return (i32)rd_u32(b); }
static int iabs(int v) { return v < 0 ? -v : v; }
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void scpy(char *d, const char *s, int m) {
    int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0;
}
static char clow(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int scmp_ci_n(const char *a, const char *b, int n) {
    for (int i = 0; i < n; i++) {
        int ca = (u8)clow(a[i]), cb = (u8)clow(b[i]);
        if (ca != cb) return ca - cb;
        if (!ca) return 0;
    }
    return 0;
}
static void fmt_i_a(char *o, int v) {
    char t[12]; int i = 0, j = 0;
    if (v < 0) { o[j++] = '-'; v = -v; }
    if (!v) { o[j++] = '0'; o[j] = 0; return; }
    while (v) { t[i++] = (char)('0' + (v % 10)); v /= 10; }
    while (i) o[j++] = t[--i];
    o[j] = 0;
}
static void cat_a(char *d, const char *s, int m) {
    int l = slen(d), i = 0;
    while (s[i] && l + i < m - 1) { d[l + i] = s[i]; i++; }
    d[l + i] = 0;
}

/* ---------- Framebuffer + Google-Maps Light Theme Primitives ---------- */
static u16 g_fb[SCR_W * SCR_H];
static inline u16 rgb565(int r, int g, int b) {
    return (u16)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
static inline void set_px(int x, int y, u16 c) {
    if ((U)x < SCR_W && (U)y < SCR_H) g_fb[y * SCR_W + x] = c;
}
static void blend_px(int x, int y, int r, int g, int b, int a) {
    if ((U)x >= SCR_W || (U)y >= SCR_H) return;
    if (a >= 255) { g_fb[y * SCR_W + x] = rgb565(r, g, b); return; }
    if (a <= 0) return;
    u16 dst = g_fb[y * SCR_W + x];
    int dr = (dst >> 11) << 3, dg = ((dst >> 5) & 0x3F) << 2, db = (dst & 0x1F) << 3;
    int ia = 255 - a;
    g_fb[y * SCR_W + x] = rgb565((r * a + dr * ia) >> 8, (g * a + dg * ia) >> 8, (b * a + db * ia) >> 8);
}
static void fill_rect(int x, int y, int w, int h, u16 c) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > SCR_W ? SCR_W : x + w, y1 = y + h > SCR_H ? SCR_H : y + h;
    for (int j = y0; j < y1; j++) {
        u16 *row = &g_fb[j * SCR_W];
        for (int i = x0; i < x1; i++) row[i] = c;
    }
}
static void fill_circle(int cx, int cy, int rad, int r, int g, int b, int a) {
    u16 c = rgb565(r, g, b);
    int r2 = rad * rad;
    int x0 = cx - rad < 0 ? 0 : cx - rad, x1 = cx + rad >= SCR_W ? SCR_W - 1 : cx + rad;
    int y0 = cy - rad < 0 ? 0 : cy - rad, y1 = cy + rad >= SCR_H ? SCR_H - 1 : cy + rad;
    if (a >= 255) {
        for (int y = y0; y <= y1; y++) {
            int dy = y - cy, dy2 = dy * dy;
            u16 *row = &g_fb[y * SCR_W];
            for (int x = x0; x <= x1; x++) {
                int dx = x - cx;
                if (dx * dx + dy2 <= r2) row[x] = c;
            }
        }
    } else {
        for (int y = y0; y <= y1; y++) {
            int dy = y - cy, dy2 = dy * dy;
            for (int x = x0; x <= x1; x++) {
                int dx = x - cx;
                if (dx * dx + dy2 <= r2) blend_px(x, y, r, g, b, a);
            }
        }
    }
}
static void draw_rr(int x, int y, int w, int h, int rad, int r, int g, int b, int a) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > SCR_W ? SCR_W : x + w, y1 = y + h > SCR_H ? SCR_H : y + h;
    int r2 = rad * rad;
    for (int j = y0; j < y1; j++) {
        for (int i = x0; i < x1; i++) {
            int dx = i < x + rad ? (x + rad - i) : (i >= x + w - rad ? (i - (x + w - rad - 1)) : 0);
            int dy = j < y + rad ? (y + rad - j) : (j >= y + h - rad ? (j - (y + h - rad - 1)) : 0);
            if (dx * dx + dy * dy <= r2) blend_px(i, j, r, g, b, a);
        }
    }
}
static void draw_rr_border(int x, int y, int w, int h, int rad, int r, int g, int b, int a) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > SCR_W ? SCR_W : x + w, y1 = y + h > SCR_H ? SCR_H : y + h;
    int r2 = rad * rad, in2 = (rad > 1) ? (rad - 1) * (rad - 1) : 0;
    for (int j = y0; j < y1; j++) {
        for (int i = x0; i < x1; i++) {
            int edge = (i == x || i == x + w - 1 || j == y || j == y + h - 1);
            int dx = i < x + rad ? (x + rad - i) : (i >= x + w - rad ? (i - (x + w - rad - 1)) : 0);
            int dy = j < y + rad ? (y + rad - j) : (j >= y + h - rad ? (j - (y + h - rad - 1)) : 0);
            if (dx || dy) {
                int d2 = dx * dx + dy * dy;
                if (d2 <= r2 && d2 >= in2) blend_px(i, j, r, g, b, a);
            } else if (edge) {
                blend_px(i, j, r, g, b, a);
            }
        }
    }
}

/* Liang-Barsky clip to [-pad..SCR_W+pad, -pad..SCR_H+pad] so long lines never stall MIPS32 */
static int clip_screen(int *x0, int *y0, int *x1, int *y1, int pad) {
    int xmin = -pad, xmax = SCR_W + pad, ymin = -pad, ymax = SCR_H + pad;
    int dx = *x1 - *x0, dy = *y1 - *y0;
    /* Fast accept / reject */
    if ((*x0 < xmin && *x1 < xmin) || (*x0 > xmax && *x1 > xmax)) return 0;
    if ((*y0 < ymin && *y1 < ymin) || (*y0 > ymax && *y1 > ymax)) return 0;
    if (*x0 >= xmin && *x0 <= xmax && *x1 >= xmin && *x1 <= xmax &&
        *y0 >= ymin && *y0 <= ymax && *y1 >= ymin && *y1 <= ymax) return 1;
    int t0 = 0, t1 = 1024;
    int p[4] = { -dx, dx, -dy, dy };
    int q[4] = { *x0 - xmin, xmax - *x0, *y0 - ymin, ymax - *y0 };
    for (int i = 0; i < 4; i++) {
        if (p[i] == 0) { if (q[i] < 0) return 0; }
        else {
            int r = (q[i] * 1024) / p[i];
            if (p[i] < 0) { if (r > t1) return 0; if (r > t0) t0 = r; }
            else { if (r < t0) return 0; if (r < t1) t1 = r; }
        }
    }
    int nx0 = *x0 + (dx * t0) / 1024, ny0 = *y0 + (dy * t0) / 1024;
    int nx1 = *x0 + (dx * t1) / 1024, ny1 = *y0 + (dy * t1) / 1024;
    *x0 = nx0; *y0 = ny0; *x1 = nx1; *y1 = ny1;
    return 1;
}

static void draw_line_c(int x0, int y0, int x1, int y1, u16 c) {
    if (!clip_screen(&x0, &y0, &x1, &y1, 2)) return;
    int dx = iabs(x1 - x0), dy = iabs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (;;) {
        set_px(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

/* Fast capsule-free thick line: horizontal/vertical span stamp along Bresenham */
static void draw_line_w(int x0, int y0, int x1, int y1, int w, u16 c) {
    if (w <= 1) { draw_line_c(x0, y0, x1, y1, c); return; }
    if (!clip_screen(&x0, &y0, &x1, &y1, w + 4)) return;
    int dx = iabs(x1 - x0), dy = iabs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    int rad = w >> 1;
    if (w == 2) {
        for (;;) {
            set_px(x0, y0, c); set_px(x0 + 1, y0, c);
            set_px(x0, y0 + 1, c);
            if (x0 == x1 && y0 == y1) break;
            int e2 = err << 1;
            if (e2 > -dy) { err -= dy; x0 += sx; }
            if (e2 < dx)  { err += dx; y0 += sy; }
        }
        return;
    }
    int r2 = rad * rad + (w & 1 ? rad : 0);
    /* Step slightly coarser along long thick lines? No, every 2px keeps smooth fills */
    int step = 0;
    for (;;) {
        if ((step == 0) || (x0 == x1 && y0 == y1) || (step % (rad >= 3 ? 2 : 1) == 0)) {
            int j0 = y0 - rad < 0 ? 0 : y0 - rad;
            int j1 = y0 + rad >= SCR_H ? SCR_H - 1 : y0 + rad;
            int i0 = x0 - rad < 0 ? 0 : x0 - rad;
            int i1 = x0 + rad >= SCR_W ? SCR_W - 1 : x0 + rad;
            for (int j = j0; j <= j1; j++) {
                int oy = j - y0, oy2 = oy * oy;
                u16 *row = &g_fb[j * SCR_W];
                for (int i = i0; i <= i1; i++) {
                    int ox = i - x0;
                    if (ox * ox + oy2 <= r2) row[i] = c;
                }
            }
        }
        step++;
        if (x0 == x1 && y0 == y1) break;
        int e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

static void draw_line_dashed_c(int x0, int y0, int x1, int y1, u16 c) {
    if (!clip_screen(&x0, &y0, &x1, &y1, 2)) return;
    int dx = iabs(x1 - x0), dy = iabs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy, st = 0;
    for (;;) {
        if ((st++ & 7) < 4) set_px(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

/* Fast scanline polygon fill (clipped to screen) for water/parks/airports */
static void fill_poly(const int *px, const int *py, int n, u16 c) {
    if (n < 3) return;
    int ymin = SCR_H, ymax = -1, xmin = SCR_W, xmax = -1;
    for (int i = 0; i < n; i++) {
        if (py[i] < ymin) ymin = py[i];
        if (py[i] > ymax) ymax = py[i];
        if (px[i] < xmin) xmin = px[i];
        if (px[i] > xmax) xmax = px[i];
    }
    if (xmax < 0 || xmin >= SCR_W || ymax < 0 || ymin >= SCR_H) return;
    if (ymin < 0) ymin = 0;
    if (ymax >= SCR_H) ymax = SCR_H - 1;
    int nodes[MAX_POLY_V];
    for (int y = ymin; y <= ymax; y++) {
        int cnt = 0, j = n - 1;
        for (int i = 0; i < n; i++) {
            if ((py[i] < y && py[j] >= y) || (py[j] < y && py[i] >= y)) {
                int dy = py[j] - py[i];
                if (dy && cnt < MAX_POLY_V)
                    nodes[cnt++] = px[i] + ((y - py[i]) * (px[j] - px[i])) / dy;
            }
            j = i;
        }
        /* Insertion sort */
        for (int i = 1; i < cnt; i++) {
            int k = nodes[i], m = i - 1;
            while (m >= 0 && nodes[m] > k) { nodes[m + 1] = nodes[m]; m--; }
            nodes[m + 1] = k;
        }
        u16 *row = &g_fb[y * SCR_W];
        for (int i = 0; i + 1 < cnt; i += 2) {
            int x0 = nodes[i], x1 = nodes[i + 1];
            if (x1 < 0 || x0 >= SCR_W) continue;
            if (x0 < 0) x0 = 0;
            if (x1 >= SCR_W) x1 = SCR_W - 1;
            for (int x = x0; x <= x1; x++) row[x] = c;
        }
    }
}

/* ---------- Compact Crisp 5x7 Bitmap Font (for fast haloed map labels) ---------- */
static const u8 g_font5x7[95][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x08,0x2A,0x1C,0x2A,0x08},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x00,0x08,0x14,0x22,0x41},{0x14,0x14,0x14,0x14,0x14},{0x41,0x22,0x14,0x08,0x00},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x01,0x01},{0x3E,0x41,0x41,0x51,0x32},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x04,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x7F,0x20,0x18,0x20,0x7F},
    {0x63,0x14,0x08,0x14,0x63},{0x03,0x04,0x78,0x04,0x03},{0x61,0x51,0x49,0x45,0x43},{0x00,0x00,0x7F,0x41,0x41},
    {0x02,0x04,0x08,0x10,0x20},{0x41,0x41,0x7F,0x00,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},
    {0x00,0x01,0x02,0x04,0x00},{0x20,0x54,0x54,0x54,0x78},{0x7F,0x48,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x20},
    {0x38,0x44,0x44,0x48,0x7F},{0x38,0x54,0x54,0x54,0x18},{0x08,0x7E,0x09,0x01,0x02},{0x08,0x14,0x54,0x54,0x3C},
    {0x7F,0x08,0x04,0x04,0x78},{0x00,0x44,0x7D,0x40,0x00},{0x20,0x40,0x44,0x3D,0x00},{0x00,0x7F,0x10,0x28,0x44},
    {0x00,0x41,0x7F,0x40,0x00},{0x7C,0x04,0x18,0x04,0x78},{0x7C,0x08,0x04,0x04,0x78},{0x38,0x44,0x44,0x44,0x38},
    {0x7C,0x14,0x14,0x14,0x08},{0x08,0x14,0x14,0x18,0x7C},{0x7C,0x08,0x04,0x04,0x08},{0x48,0x54,0x54,0x54,0x20},
    {0x04,0x3F,0x44,0x40,0x20},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},{0x3C,0x40,0x30,0x40,0x3C},
    {0x44,0x28,0x10,0x28,0x44},{0x0C,0x50,0x50,0x50,0x3C},{0x44,0x64,0x54,0x4C,0x44},{0x00,0x08,0x36,0x41,0x00},
    {0x00,0x00,0x7F,0x00,0x00},{0x00,0x41,0x36,0x08,0x00},{0x08,0x08,0x2A,0x1C,0x08}
};

static void bm_text(int x, int y, const char *s, int scale, u16 fg, u16 halo, int use_halo) {
    int cx = x;
    while (*s) {
        int ch = (u8)*s++;
        if (ch < 32 || ch > 126) ch = '?';
        const u8 *g = g_font5x7[ch - 32];
        if (use_halo) {
            for (int col = 0; col < 5; col++) {
                u8 bits = g[col];
                for (int row = 0; row < 7; row++) {
                    if (bits & (1u << row)) {
                        int px = cx + col * scale, py = y + row * scale;
                        fill_rect(px - 1, py - 1, scale + 2, scale + 2, halo);
                    }
                }
            }
        }
        for (int col = 0; col < 5; col++) {
            u8 bits = g[col];
            for (int row = 0; row < 7; row++) {
                if (bits & (1u << row))
                    fill_rect(cx + col * scale, y + row * scale, scale, scale, fg);
            }
        }
        cx += 6 * scale;
    }
}

/* ---------- 256-entry Fixed-Point Sin/Cos Table (Q10 = ±1024) ---------- */
static const short g_sin64[64] = {
    0, 100, 200, 297, 392, 483, 569, 650, 724, 792, 851, 903, 946, 980, 1004, 1019,
    1024, 1019, 1004, 980, 946, 903, 851, 792, 724, 650, 569, 483, 392, 297, 200, 100,
    0, -100, -200, -297, -392, -483, -569, -650, -724, -792, -851, -903, -946, -980, -1004, -1019,
    -1024, -1019, -1004, -980, -946, -903, -851, -792, -724, -650, -569, -483, -392, -297, -200, -100
};
static int isin_deg(int deg) {
    while (deg < 0) deg += 360;
    int idx = ((deg * 64 + 180) / 360) & 63;
    return g_sin64[idx];
}
static int icos_deg(int deg) { return isin_deg(deg + 90); }

/* Integer atan2 returning true geographic bearing 0..359 deg (0=N, 90=E) */
static int ibearing_deg(int dlat, int dlon) {
    /* Scale longitude delta by cos(28.5 deg) ~= 225/256 for north India aspect ratio */
    dlon = (dlon * 225) >> 8;
    if (dlat == 0 && dlon == 0) return 0;
    int ax = iabs(dlon), ay = iabs(dlat);
    int deg;
    if (ax >= ay) deg = (ay * 45) / (ax ? ax : 1);
    else          deg = 90 - (ax * 45) / (ay ? ay : 1);
    if (dlat >= 0 && dlon >= 0) return deg;
    if (dlat < 0  && dlon >= 0) return 180 - deg;
    if (dlat < 0  && dlon < 0)  return 180 + deg;
    return 360 - deg;
}

/* ---------- KVEC v1 Map Data Structures ---------- */
typedef struct { U off, sz; } KDir;
typedef struct {
    int valid, tid, is_macro;
    U age, sz;
    u8 *data;
    u16 n_ways, n_polys, n_pois;
    U str_off, str_bytes;
} KTileSlot;

#ifdef HOST_PREVIEW
static FILE *g_kvec_f = 0;
#else
static H g_kvec_h = (H)-1;
#endif
static int g_kvec_ok = 0;
static i32 g_lat_min, g_lat_max, g_lon_min, g_lon_max;
static U g_macro_step = 50000, g_detail_step = 5000;
static U g_macro_w, g_macro_h, g_detail_w, g_detail_h;
static KDir *g_macro_dir = 0, *g_detail_dir = 0;
static KTileSlot g_mcache[MAX_MCACHE], g_dcache[MAX_DCACHE];
static U g_cache_clock = 1, g_cache_bytes = 0;

/* ---------- KPLC v1 Offline Search Index ---------- */
#pragma pack(push, 1)
typedef struct {
    i32 lat_e5, lon_e5;
    U name_off;
    u8 cat, prio;
    u16 name_len;
} KPlace;
#pragma pack(pop)
static u8 *g_kplc_buf = 0;
static U g_kplc_cnt = 0;
static const KPlace *g_kplc_ent = 0;
static const char *g_kplc_str = 0;

/* ---------- KRG1 v1 Offline CSR Routing Graph ---------- */
#pragma pack(push, 1)
typedef struct { i32 lat_e5, lon_e5; U first_edge; u16 edge_cnt, pad; } KNode;
typedef struct { U to_node; u16 dist_x10; u8 speed_kmh, pad; U name_off; } KEdge;
#pragma pack(pop)
static u8 *g_krg_buf = 0;
static int g_krg_ver = 1;
static U g_krg_nn = 0, g_krg_ne = 0;
static const KNode *g_krg_nodes = 0;
static const KEdge *g_krg_edges = 0;
static const char *g_krg_str = 0;

/* ---------- A* Workspace (allocated dynamically only if routes.krg loads) ---------- */
static u16 *g_ast_gen = 0;
static u16 g_ast_cur_gen = 0;
static U *g_ast_g = 0;
static i32 *g_ast_from_n = 0;
static i32 *g_ast_from_e = 0;
static U *g_heap_n = 0;
static U *g_heap_f = 0;
static int g_heap_sz = 0;

/* Active route */
static int g_route_ok = 0;
static U g_route_nodes[MAX_PATH_N];
static U g_route_edges[MAX_PATH_N];
static int g_route_ncnt = 0;
static int g_route_dist_x10 = 0;
static int g_route_dur_min = 0;
static char g_route_via[40];
static char g_next_road[32];
static int g_next_turn_deg = 0;
static int g_next_turn_m = 0;
static int g_off_route_ticks = 0;
static int g_snapped_lat = 0, g_snapped_lon = 0, g_is_snapped = 0;

/* ---------- Map State ---------- */
/* Zoom levels Z5..Z16: e5 degrees per screen pixel (lat axis; lon scaled by cos(28.5)=225/256) */
static const int g_e5_per_px[12] = {
    3860, 1930, 965, 482, 241, 121, 60, 30, 15, 8, 4, 2
};
static int g_zidx = 9;          /* Start at Z14 street level */
static int g_zoom_min = 0, g_zoom_max = 11;
static int g_follow = 1;
static int g_heading_up = 0;    /* 0 = North-Up, 1 = Heading-Up */
static int g_has_fix = 0;
static int g_pin_mode = 0, g_pin_pending = 0;
static int g_search_mode = 0;
static char g_query[20];
static int g_qlen = 0;
static int g_match_idx[6];
static int g_match_cnt = 0;

static i32 g_gps_lat = 2914920, g_gps_lon = 7572170; /* Hisar center default (e5) */
static i32 g_cam_lat = 2914920, g_cam_lon = 7572170;
static int g_dest_on = 0;
static i32 g_dest_lat = 0, g_dest_lon = 0;
static char g_dest_name[32];
static int g_speed_kmh = 0, g_heading = 0, g_sats = 0, g_baud_found = 0;
static int g_trail_lat[MAX_TRAIL], g_trail_lon[MAX_TRAIL], g_trail_cnt = 0, g_trail_head = 0;

/* Collision-free label boxes */
typedef struct { short x0, y0, x1, y1; } LRect;
static LRect g_lrects[MAX_LABELS];
static int g_lrect_cnt = 0;

/* Deferred POI/label queues gathered during tile pass */
typedef struct {
    short sx, sy;
    u8 cat, prio;
    const char *name;
} DrawPoi;
typedef struct {
    short sx, sy;
    u8 cls;
    const char *name;
} DrawRoadLbl;
#define MAX_DPOIS 128
#define MAX_DLBLS 64
static DrawPoi g_dpois[MAX_DPOIS];
static int g_dpoi_cnt = 0;
static DrawRoadLbl g_dlbls[MAX_DLBLS];
static int g_dlbl_cnt = 0;

/* ---------- Projection (fast integer math, zero float, optional Heading-Up rotation) ---------- */
static int g_rot_cos = 1024, g_rot_sin = 0;

static void update_rot(void) {
    if (g_heading_up && g_has_fix) {
        /* Rotate map by -heading so driving direction points UP on screen */
        g_rot_cos = icos_deg(g_heading);
        g_rot_sin = isin_deg(g_heading);
    } else {
        g_rot_cos = 1024;
        g_rot_sin = 0;
    }
}

/* Higher-accuracy projection safe against 32-bit overflow across ALL zooms Z5..Z16 */
static void ll_to_scr(i32 lat_e5, i32 lon_e5, int *ox, int *oy) {
    int epp = g_e5_per_px[g_zidx];
    i32 dlat = lat_e5 - g_cam_lat;
    i32 dlon = lon_e5 - g_cam_lon;
    /* Clamp extreme off-bbox deltas so multiply never overflows i32 */
    if (dlat > 2000000) dlat = 2000000;
    if (dlat < -2000000) dlat = -2000000;
    if (dlon > 2000000) dlon = 2000000;
    if (dlon < -2000000) dlon = -2000000;
    i32 rx = ((dlon >> 3) * 225) / (epp << 5);
    if (iabs(dlon) < 8000000) rx = ((dlon / 16) * 225) / (epp * 16);
    if (iabs(dlon) < 400000)  rx = (dlon * 225) / (epp * 256);
    i32 ry = -dlat / epp;
    if (g_rot_sin == 0 && g_rot_cos == 1024) {
        *ox = SCR_W / 2 + rx;
        *oy = MAP_CY + ry;
    } else {
        *ox = SCR_W / 2 + ((rx * g_rot_cos + ry * g_rot_sin) >> 10);
        *oy = MAP_CY + ((-rx * g_rot_sin + ry * g_rot_cos) >> 10);
    }
}

static void scr_to_ll(int sx, int sy, i32 *olat, i32 *olon) {
    int epp = g_e5_per_px[g_zidx];
    int rx = sx - SCR_W / 2;
    int ry = sy - MAP_CY;
    if (g_rot_sin != 0 || g_rot_cos != 1024) {
        int ux = (rx * g_rot_cos - ry * g_rot_sin) >> 10;
        int uy = (rx * g_rot_sin + ry * g_rot_cos) >> 10;
        rx = ux; ry = uy;
    }
    *olat = g_cam_lat - ry * epp;
    *olon = g_cam_lon + (rx * epp * 256) / 225;
}

/* Convert tile-local u16 (0..65535) directly to lat/lon e5 */
static inline void tile_u16_to_ll(i32 lat0, i32 lon0, U step, U lx, U ly, i32 *olat, i32 *olon) {
    /* step is 5000 (detail) or 50000 (macro). Avoid 32-bit overflow:
       (lx * (step/10)) / 6553 would lose tiny precision; instead use:
       step=5000 -> (lx * 5000) <= 327,675,000 (fits easily in u32!)
       step=50000 -> ((lx >> 1) * 25000) / 32767 (exact ~1.5 m!) */
    if (step <= 5000u) {
        *olon = lon0 + (i32)((lx * step) / 65535u);
        *olat = lat0 + (i32)((ly * step) / 65535u);
    } else {
        *olon = lon0 + (i32)(((lx * (step >> 4)) / 4096u));
        *olat = lat0 + (i32)(((ly * (step >> 4)) / 4096u));
    }
}

/* ---------- File Loaders (USB \MD\ primary, \Storage Card4\ fallback) ---------- */
#ifdef HOST_PREVIEW
static u8 *load_whole_file(const char *path, U *out_sz) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return 0; }
    u8 *b = (u8 *)k_alloc((U)sz);
    if (!b) { fclose(f); return 0; }
    if (fread(b, 1, (U)sz, f) != (U)sz) { k_free(b); fclose(f); return 0; }
    fclose(f);
    *out_sz = (U)sz;
    return b;
}
#else
static H open_map_file(const wchar_t *p1, const wchar_t *p2) {
    H h = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(p1, 0x80000000u, 1, 0, 3, 0, 0);
    if (h == (H)-1 && p2)
        h = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(p2, 0x80000000u, 1, 0, 3, 0, 0);
    return h;
}
static u8 *load_whole_file_w(const wchar_t *p1, const wchar_t *p2, U *out_sz) {
    H h = open_map_file(p1, p2);
    if (h == (H)-1) return 0;
    U sz = F(iGetFileSize, U(*)(H, U *))(h, 0);
    if (!sz || sz == 0xFFFFFFFFu || sz > 64u * 1024u * 1024u) { F(iCloseHandle, int(*)(H))(h); return 0; }
    u8 *b = (u8 *)k_alloc(sz);
    if (!b) { F(iCloseHandle, int(*)(H))(h); return 0; }
    U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(h, b, sz, &got, 0);
    F(iCloseHandle, int(*)(H))(h);
    if (got != sz) { k_free(b); return 0; }
    *out_sz = sz;
    return b;
}
#endif

static int open_kvec_init(void) {
    u8 hdr[48];
#ifdef HOST_PREVIEW
    const char *cand[2] = { "dist/KWID/MAP/map_5states.kvec", "/tmp/kvec_out/map_5states.kvec" };
    for (int i = 0; i < 2; i++) { g_kvec_f = fopen(cand[i], "rb"); if (g_kvec_f) break; }
    if (!g_kvec_f) return 0;
    if (fread(hdr, 1, 48, g_kvec_f) != 48) return 0;
#else
    g_kvec_h = open_map_file(u"\\MD\\KWID\\MAP\\map_5states.kvec", u"\\Storage Card4\\KWID\\MAP\\map_5states.kvec");
    if (g_kvec_h == (H)-1) return 0;
    U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_kvec_h, hdr, 48, &got, 0);
    if (got != 48) return 0;
#endif
    if (hdr[0] != 'K' || hdr[1] != 'V' || hdr[2] != 'E' || hdr[3] != 'C') return 0;
    g_lat_min = rd_i32(hdr + 8);
    g_lat_max = rd_i32(hdr + 12);
    g_lon_min = rd_i32(hdr + 16);
    g_lon_max = rd_i32(hdr + 20);
    g_macro_step = rd_u32(hdr + 24);
    g_detail_step = rd_u32(hdr + 28);
    U mdoff = rd_u32(hdr + 32), ddoff = rd_u32(hdr + 36);
    g_macro_w = rd_u16(hdr + 40); g_macro_h = rd_u16(hdr + 42);
    g_detail_w = rd_u16(hdr + 44); g_detail_h = rd_u16(hdr + 46);
    U msz = g_macro_w * g_macro_h * 8u;
    U dsz = g_detail_w * g_detail_h * 8u;
    g_macro_dir = (KDir *)k_alloc(msz);
    g_detail_dir = (KDir *)k_alloc(dsz);
    if (!g_macro_dir || !g_detail_dir) return 0;
#ifdef HOST_PREVIEW
    fseek(g_kvec_f, (long)mdoff, SEEK_SET);
    if (fread(g_macro_dir, 1, msz, g_kvec_f) != msz) return 0;
    fseek(g_kvec_f, (long)ddoff, SEEK_SET);
    if (fread(g_detail_dir, 1, dsz, g_kvec_f) != dsz) return 0;
#else
    U g2 = 0;
    F(iSetFilePointer, U(*)(H, int, int *, U))(g_kvec_h, (int)mdoff, 0, 0);
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_kvec_h, g_macro_dir, msz, &g2, 0);
    if (g2 != msz) return 0;
    F(iSetFilePointer, U(*)(H, int, int *, U))(g_kvec_h, (int)ddoff, 0, 0);
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_kvec_h, g_detail_dir, dsz, &g2, 0);
    if (g2 != dsz) return 0;
#endif
    g_kvec_ok = 1;
    return 1;
}

static void load_places_init(void) {
    U sz = 0;
#ifdef HOST_PREVIEW
    g_kplc_buf = load_whole_file("dist/KWID/MAP/places.idx", &sz);
    if (!g_kplc_buf) g_kplc_buf = load_whole_file("/tmp/kvec_out/places.idx", &sz);
#else
    g_kplc_buf = load_whole_file_w(u"\\MD\\KWID\\MAP\\places.idx", u"\\Storage Card4\\KWID\\MAP\\places.idx", &sz);
#endif
    if (!g_kplc_buf || sz < 16) return;
    if (g_kplc_buf[0] != 'K' || g_kplc_buf[1] != 'P' || g_kplc_buf[2] != 'L' || g_kplc_buf[3] != 'C') return;
    g_kplc_cnt = rd_u32(g_kplc_buf + 8);
    U str_off = rd_u32(g_kplc_buf + 12);
    if (16u + g_kplc_cnt * 16u > sz || str_off >= sz) { g_kplc_cnt = 0; return; }
    g_kplc_ent = (const KPlace *)(g_kplc_buf + 16);
    g_kplc_str = (const char *)(g_kplc_buf + str_off);
}

static void load_routing_init(void) {
    U sz = 0;
#ifdef HOST_PREVIEW
    g_krg_buf = load_whole_file("dist/KWID/MAP/routes.krg", &sz);
    if (!g_krg_buf) g_krg_buf = load_whole_file("/tmp/kvec_out/routes.krg", &sz);
#else
    g_krg_buf = load_whole_file_w(u"\\MD\\KWID\\MAP\\routes.krg", u"\\Storage Card4\\KWID\\MAP\\routes.krg", &sz);
#endif
    if (!g_krg_buf || sz < 24) return;
    if (g_krg_buf[0] != 'K' || g_krg_buf[1] != 'R' || g_krg_buf[2] != 'G') return;
    if (g_krg_buf[3] == '2') g_krg_ver = 2;
    else if (g_krg_buf[3] == '1') g_krg_ver = 1;
    else return;
    g_krg_nn = rd_u32(g_krg_buf + 8);
    g_krg_ne = rd_u32(g_krg_buf + 12);
    U eoff = rd_u32(g_krg_buf + 16), soff = rd_u32(g_krg_buf + 20);
    if (24u + g_krg_nn * 16u > sz || eoff + g_krg_ne * 12u > sz || soff > sz) { g_krg_nn = 0; return; }
    g_krg_nodes = (const KNode *)(g_krg_buf + 24);
    g_krg_edges = (const KEdge *)(g_krg_buf + eoff);
    g_krg_str = (const char *)(g_krg_buf + soff);
    /* Allocate A* scratch buffers once */
    g_ast_gen    = (u16 *)k_alloc(g_krg_nn * sizeof(u16));
    g_ast_g      = (U *)k_alloc(g_krg_nn * sizeof(U));
    g_ast_from_n = (i32 *)k_alloc(g_krg_nn * sizeof(i32));
    g_ast_from_e = (i32 *)k_alloc(g_krg_nn * sizeof(i32));
    g_heap_n     = (U *)k_alloc(MAX_HEAP * sizeof(U));
    g_heap_f     = (U *)k_alloc(MAX_HEAP * sizeof(U));
    if (!g_ast_gen || !g_ast_g || !g_ast_from_n || !g_ast_from_e || !g_heap_n || !g_heap_f)
        g_krg_nn = 0;
}

/* ---------- Bounded LRU Tile Cache ---------- */
static void evict_one_tile(int is_macro) {
    KTileSlot *arr = is_macro ? g_mcache : g_dcache;
    int cap = is_macro ? MAX_MCACHE : MAX_DCACHE;
    int victim = -1; U best = 0xFFFFFFFFu;
    for (int i = 0; i < cap; i++) {
        if (arr[i].valid && arr[i].age < best) { best = arr[i].age; victim = i; }
    }
    if (victim >= 0) {
        if (arr[victim].data) { k_free(arr[victim].data); arr[victim].data = 0; }
        if (g_cache_bytes >= arr[victim].sz) g_cache_bytes -= arr[victim].sz;
        else g_cache_bytes = 0;
        arr[victim].valid = 0; arr[victim].sz = 0;
    }
}

static KTileSlot *get_ktile(int is_macro, int tid) {
    if (!g_kvec_ok) return 0;
    KDir *dir = is_macro ? g_macro_dir : g_detail_dir;
    int max_t = is_macro ? (int)(g_macro_w * g_macro_h) : (int)(g_detail_w * g_detail_h);
    if (tid < 0 || tid >= max_t) return 0;
    U off = dir[tid].off, sz = dir[tid].sz;
    if (!off || sz <= 16u || sz > 1024u * 1024u) return 0;

    KTileSlot *arr = is_macro ? g_mcache : g_dcache;
    int cap = is_macro ? MAX_MCACHE : MAX_DCACHE;
    for (int i = 0; i < cap; i++) {
        if (arr[i].valid && arr[i].tid == tid) {
            arr[i].age = ++g_cache_clock;
            return &arr[i];
        }
    }
    while (g_cache_bytes + sz > MAX_CACHE_BYTES) {
        U before = g_cache_bytes;
        evict_one_tile(0);
        if (g_cache_bytes + sz > MAX_CACHE_BYTES) evict_one_tile(1);
        if (g_cache_bytes == before) break;
    }
    int slot = -1; U best = 0xFFFFFFFFu;
    for (int i = 0; i < cap; i++) {
        if (!arr[i].valid) { slot = i; break; }
        if (arr[i].age < best) { best = arr[i].age; slot = i; }
    }
    if (arr[slot].valid && arr[slot].data) {
        k_free(arr[slot].data); arr[slot].data = 0;
        if (g_cache_bytes >= arr[slot].sz) g_cache_bytes -= arr[slot].sz;
        else g_cache_bytes = 0;
        arr[slot].valid = 0;
    }
    u8 *buf = (u8 *)k_alloc(sz);
    if (!buf) return 0;
#ifdef HOST_PREVIEW
    fseek(g_kvec_f, (long)off, SEEK_SET);
    if (fread(buf, 1, sz, g_kvec_f) != sz) { k_free(buf); return 0; }
#else
    U got = 0;
    F(iSetFilePointer, U(*)(H, int, int *, U))(g_kvec_h, (int)off, 0, 0);
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_kvec_h, buf, sz, &got, 0);
    if (got != sz) { k_free(buf); return 0; }
#endif
    U n_w = rd_u16(buf), n_p = rd_u16(buf + 2), n_o = rd_u16(buf + 4);
    U str_bytes = rd_u32(buf + 8), total = rd_u32(buf + 12);
    if (total != sz || str_bytes > sz - 16u) { k_free(buf); return 0; }

    arr[slot].valid = 1;
    arr[slot].tid = tid;
    arr[slot].is_macro = is_macro;
    arr[slot].age = ++g_cache_clock;
    arr[slot].sz = sz;
    arr[slot].data = buf;
    arr[slot].n_ways = (u16)n_w;
    arr[slot].n_polys = (u16)n_p;
    arr[slot].n_pois = (u16)n_o;
    arr[slot].str_bytes = str_bytes;
    arr[slot].str_off = sz - str_bytes;
    g_cache_bytes += sz;
    return &arr[slot];
}

/* ---------- Collision-Free Label Engine ---------- */
static void reset_labels(void) { g_lrect_cnt = 0; g_dpoi_cnt = 0; g_dlbl_cnt = 0; }
static int try_claim_label(int x0, int y0, int x1, int y1) {
    /* Stay clear of top bar, right-edge buttons (x >= 716), and bottom speed/action bar */
    if (x0 < 12 || x1 > SCR_W - 88 || y0 < 72 || y1 > SCR_H - 80) return 0;
    /* Also keep clear of bottom-left speed card */
    if (x0 < 154 && y1 > 398) return 0;
    if (g_lrect_cnt >= MAX_LABELS) return 0;
    for (int i = 0; i < g_lrect_cnt; i++) {
        const LRect *r = &g_lrects[i];
        if (x0 < r->x1 + 8 && x1 > r->x0 - 8 && y0 < r->y1 + 5 && y1 > r->y0 - 5) return 0;
    }
    g_lrects[g_lrect_cnt].x0 = (short)x0;
    g_lrects[g_lrect_cnt].y0 = (short)y0;
    g_lrects[g_lrect_cnt].x1 = (short)x1;
    g_lrects[g_lrect_cnt].y1 = (short)y1;
    g_lrect_cnt++;
    return 1;
}

static void draw_poi_badge(int x, int y, u8 cat) {
    switch (cat) {
    case 1: fill_circle(x, y, 5, 255, 255, 255, 255); fill_circle(x, y, 3, 60, 64, 67, 255); break;
    case 2: fill_circle(x, y, 4, 255, 255, 255, 255); fill_circle(x, y, 2, 95, 99, 104, 255); break;
    case 5: /* Fuel pump — warm orange square */
        fill_rect(x - 6, y - 6, 12, 12, rgb565(255, 255, 255));
        fill_rect(x - 5, y - 5, 10, 10, rgb565(245, 124, 0));
        bm_text(x - 2, y - 3, "F", 1, rgb565(255, 255, 255), 0, 0);
        break;
    case 6: /* Hospital — crisp red cross */
        fill_rect(x - 6, y - 6, 12, 12, rgb565(255, 255, 255));
        fill_rect(x - 5, y - 5, 10, 10, rgb565(217, 48, 37));
        fill_rect(x - 1, y - 3, 3, 7, rgb565(255, 255, 255));
        fill_rect(x - 3, y - 1, 7, 3, rgb565(255, 255, 255));
        break;
    case 7: /* Pharmacy — green cross */
        fill_circle(x, y, 5, 255, 255, 255, 255);
        fill_circle(x, y, 4, 24, 128, 56, 255);
        fill_rect(x - 1, y - 2, 2, 5, rgb565(255, 255, 255));
        fill_rect(x - 2, y - 1, 5, 2, rgb565(255, 255, 255));
        break;
    case 8: fill_circle(x, y, 5, 255, 255, 255, 255); fill_circle(x, y, 4, 0, 137, 123, 255); break;  /* Shop */
    case 9: fill_circle(x, y, 5, 255, 255, 255, 255); fill_circle(x, y, 4, 234, 134, 0, 255); break;  /* Food */
    case 10: fill_circle(x, y, 5, 255, 255, 255, 255); fill_circle(x, y, 4, 26, 115, 232, 255); break;/* Bank */
    case 11: fill_circle(x, y, 5, 255, 255, 255, 255); fill_circle(x, y, 4, 123, 31, 162, 255); break;/* School */
    case 12: fill_circle(x, y, 4, 255, 255, 255, 255); fill_circle(x, y, 3, 141, 110, 99, 255); break;/* Worship */
    case 13:
        fill_rect(x - 5, y - 5, 11, 11, rgb565(26, 115, 232));
        bm_text(x - 2, y - 3, "P", 1, rgb565(255, 255, 255), 0, 0);
        break;
    case 14: fill_circle(x, y, 5, 255, 255, 255, 255); fill_circle(x, y, 4, 48, 63, 159, 255); break;  /* Police */
    case 16: /* Station / Bus */
        fill_rect(x - 5, y - 5, 11, 11, rgb565(255, 255, 255));
        fill_rect(x - 4, y - 4, 9, 9, rgb565(21, 101, 192));
        break;
    default: fill_circle(x, y, 3, 120, 128, 138, 255); break;
    }
}

/* ---------- Distance / Routing Engine (Binary-Heap A* on routes.krg) ---------- */
static U approx_dist_x10(i32 lat1, i32 lon1, i32 lat2, i32 lon2) {
    /* 1 e5 deg lat ~= 1.113 m; cos(28.5) lon ~= 0.98 m -> dist_x10 (100 m units!) */
    int dy = iabs(lat2 - lat1) / 898;      /* 100 m per 898 e5 lat */
    int dx = (iabs(lon2 - lon1) * 225) / (256 * 898);
    int mx = dx > dy ? dx : dy, mn = dx > dy ? dy : dx;
    return (U)(mx + ((mn * 3) >> 3));      /* fast octile approximation (<= 4% err) */
}
static U approx_dist_m(i32 lat1, i32 lon1, i32 lat2, i32 lon2) {
    int dy = (iabs(lat2 - lat1) * 11) / 10;  /* ~1.11 m per e5 lat */
    int dx = (iabs(lon2 - lon1) * 98) / 100; /* ~0.98 m per e5 lon at 28.5 N */
    int mx = dx > dy ? dx : dy, mn = dx > dy ? dy : dx;
    return (U)(mx + ((mn * 3) >> 3));
}

static int find_nearest_node(i32 lat, i32 lon) {
    if (!g_krg_nn) return -1;
    static const int radii[3] = { 6000, 30000, 99999999 };
    for (int ri = 0; ri < 3; ri++) {
        int r = radii[ri];
        int best = -1; U best_d = 0xFFFFFFFFu;
        for (U i = 0; i < g_krg_nn; i++) {
            int dl = iabs(g_krg_nodes[i].lat_e5 - lat);
            if (dl > r) continue;
            int dn = iabs(g_krg_nodes[i].lon_e5 - lon);
            if (dn > r) continue;
            U d = approx_dist_m(lat, lon, g_krg_nodes[i].lat_e5, g_krg_nodes[i].lon_e5);
            if (d < best_d) { best_d = d; best = (int)i; }
        }
        if (best >= 0) return best;
    }
    return -1;
}

static void heap_push(U node, U fscore) {
    if (g_heap_sz >= MAX_HEAP - 1) return;
    int i = g_heap_sz++;
    while (i > 0) {
        int p = (i - 1) >> 1;
        if (g_heap_f[p] <= fscore) break;
        g_heap_n[i] = g_heap_n[p];
        g_heap_f[i] = g_heap_f[p];
        i = p;
    }
    g_heap_n[i] = node;
    g_heap_f[i] = fscore;
}
static U heap_pop(U *out_f) {
    U top = g_heap_n[0];
    *out_f = g_heap_f[0];
    int last = --g_heap_sz;
    if (last <= 0) return top;
    U n = g_heap_n[last], f = g_heap_f[last];
    int i = 0;
    for (;;) {
        int l = (i << 1) + 1;
        if (l >= last) break;
        int r = l + 1;
        int best = (r < last && g_heap_f[r] < g_heap_f[l]) ? r : l;
        if (f <= g_heap_f[best]) break;
        g_heap_n[i] = g_heap_n[best];
        g_heap_f[i] = g_heap_f[best];
        i = best;
    }
    g_heap_n[i] = n;
    g_heap_f[i] = f;
    return top;
}

static void snap_to_segment(i32 px, i32 py, i32 ax, i32 ay, i32 bx, i32 by, i32 *ox, i32 *oy, U *out_d) {
    /* Coordinates passed as (lon, lat); scale dx by cos(28.5 deg) ~= 225/256 */
    i32 dx = ((bx - ax) * 225) >> 8, dy = by - ay;
    i32 vx = ((px - ax) * 225) >> 8, vy = py - ay;
    /* Downshift if segment > ~3 km to prevent 32-bit overflow */
    while (iabs(dx) > 4000 || iabs(dy) > 4000 || iabs(vx) > 4000 || iabs(vy) > 4000) {
        dx >>= 1; dy >>= 1; vx >>= 1; vy >>= 1;
    }
    int l2 = dx * dx + dy * dy;
    int t256 = (l2 > 0) ? ((vx * dx + vy * dy) * 256) / l2 : 0;
    if (t256 < 0) t256 = 0;
    if (t256 > 256) t256 = 256;
    *ox = ax + ((bx - ax) * t256) / 256;
    *oy = ay + ((by - ay) * t256) / 256;
    *out_d = approx_dist_m(py, px, *oy, *ox);
}

static void compute_turn_guidance(i32 car_lat, i32 car_lon) {
    g_next_road[0] = 0; g_next_turn_deg = 0; g_next_turn_m = 0;
    if (!g_route_ok || g_route_ncnt < 2) return;

    /* Find closest SEGMENT A->B on active route for smooth accurate road snapping */
    int best_seg = 0; U best_d = 0xFFFFFFFFu;
    i32 best_slat = g_krg_nodes[g_route_nodes[0]].lat_e5;
    i32 best_slon = g_krg_nodes[g_route_nodes[0]].lon_e5;
    for (int i = 0; i + 1 < g_route_ncnt; i++) {
        const KNode *a = &g_krg_nodes[g_route_nodes[i]];
        const KNode *b = &g_krg_nodes[g_route_nodes[i + 1]];
        i32 slon, slat; U d;
        snap_to_segment(car_lon, car_lat, a->lon_e5, a->lat_e5, b->lon_e5, b->lat_e5, &slon, &slat, &d);
        if (d < best_d) { best_d = d; best_seg = i; best_slat = slat; best_slon = slon; }
    }
    g_snapped_lat = best_slat;
    g_snapped_lon = best_slon;
    g_is_snapped = (best_d <= 60u);

    /* Walk forward from best_seg to find next significant turn (>= 30 deg) */
    U acc_m = approx_dist_m(best_slat, best_slon,
                            g_krg_nodes[g_route_nodes[best_seg + 1]].lat_e5,
                            g_krg_nodes[g_route_nodes[best_seg + 1]].lon_e5);
    int prev_b = ibearing_deg(
        g_krg_nodes[g_route_nodes[best_seg + 1]].lat_e5 - g_krg_nodes[g_route_nodes[best_seg]].lat_e5,
        g_krg_nodes[g_route_nodes[best_seg + 1]].lon_e5 - g_krg_nodes[g_route_nodes[best_seg]].lon_e5
    );
    for (int i = best_seg + 1; i + 1 < g_route_ncnt; i++) {
        const KNode *a = &g_krg_nodes[g_route_nodes[i]];
        const KNode *b = &g_krg_nodes[g_route_nodes[i + 1]];
        U seg_m = approx_dist_m(a->lat_e5, a->lon_e5, b->lat_e5, b->lon_e5);
        /* Skip tiny (< 25 m) intersection/median stubs to prevent quantized fake U-turn angles! */
        if (seg_m < 25u) { acc_m += seg_m; continue; }
        int br = ibearing_deg(b->lat_e5 - a->lat_e5, b->lon_e5 - a->lon_e5);
        int diff = br - prev_b;
        while (diff > 180) diff -= 360;
        while (diff < -180) diff += 360;
        U ei = g_route_edges[i + 1];
        U noff = (ei < g_krg_ne) ? g_krg_edges[ei].name_off : 0xFFFFFFFFu;
        const char *rn = (noff != 0xFFFFFFFFu) ? (g_krg_str + noff) : "";
        if (iabs(diff) >= 32 && acc_m >= 40u) {
            g_next_turn_deg = diff;
            g_next_turn_m = (int)acc_m;
            if (rn[0]) {
                scpy(g_next_road, rn, 32);
            } else if (diff > 150 || diff < -150) {
                scpy(g_next_road, "Make U-turn", 32);
            } else if (diff > 55) {
                scpy(g_next_road, "Turn right ahead", 32);
            } else if (diff > 0) {
                scpy(g_next_road, "Slight right ahead", 32);
            } else if (diff < -55) {
                scpy(g_next_road, "Turn left ahead", 32);
            } else {
                scpy(g_next_road, "Slight left ahead", 32);
            }
            return;
        }
        acc_m += seg_m;
        prev_b = br;
    }
    g_next_turn_deg = 0;
    g_next_turn_m = (int)acc_m;
    scpy(g_next_road, acc_m < 150u ? g_dest_name : "Continue straight", 32);
}

static inline U edge_dist_m(const KEdge *e) {
    return (g_krg_ver >= 2) ? (U)e->dist_x10 : ((U)e->dist_x10 * 100u);
}

static void compute_route(void) {
    g_route_ok = 0; g_route_ncnt = 0; g_route_dist_x10 = 0; g_route_dur_min = 0;
    g_route_via[0] = 0; g_next_road[0] = 0; g_off_route_ticks = 0; g_is_snapped = 0;
    if (!g_dest_on || !g_krg_nn) return;

    int s = find_nearest_node(g_gps_lat, g_gps_lon);
    int t = find_nearest_node(g_dest_lat, g_dest_lon);
    if (s < 0 || t < 0) return;

    g_ast_cur_gen++;
    if (g_ast_cur_gen == 0) { memset(g_ast_gen, 0, g_krg_nn * sizeof(u16)); g_ast_cur_gen = 1; }
    U gen = g_ast_cur_gen;

    i32 tlat = g_krg_nodes[t].lat_e5, tlon = g_krg_nodes[t].lon_e5;
    g_heap_sz = 0;
    g_ast_gen[s] = (u16)gen;
    g_ast_g[s] = 0;
    g_ast_from_n[s] = -1;
    g_ast_from_e[s] = -1;
    /* Cost unit: 0.1-second ticks = (dist_m * 36) / speed_kmh (heuristic uses 90 km/h admissible max!) */
    U h0 = (approx_dist_m(g_krg_nodes[s].lat_e5, g_krg_nodes[s].lon_e5, tlat, tlon) * 36u) / 90u;
    heap_push((U)s, h0);

    int found = 0;
    int expand = 0;
    while (g_heap_sz > 0 && expand < 250000) {
        U uf;
        U u = heap_pop(&uf);
        if ((int)u == t) { found = 1; break; }
        U gu = g_ast_g[u];
        U hu = (approx_dist_m(g_krg_nodes[u].lat_e5, g_krg_nodes[u].lon_e5, tlat, tlon) * 36u) / 90u;
        if (uf > gu + hu + 5u) continue;
        expand++;

        const KNode *nd = &g_krg_nodes[u];
        U fe = nd->first_edge, ec = nd->edge_cnt;
        for (U i = 0; i < ec; i++) {
            U ei = fe + i;
            if (ei >= g_krg_ne) break;
            const KEdge *e = &g_krg_edges[ei];
            U v = e->to_node;
            if (v >= g_krg_nn) continue;
            U spd = e->speed_kmh ? e->speed_kmh : 25u;
            U cost = (edge_dist_m(e) * 36u) / spd;
            if (cost == 0) cost = 1;
            U ng = gu + cost;
            if (g_ast_gen[v] != (u16)gen || ng < g_ast_g[v]) {
                g_ast_gen[v] = (u16)gen;
                g_ast_g[v] = ng;
                g_ast_from_n[v] = (i32)u;
                g_ast_from_e[v] = (i32)ei;
                U hv = (approx_dist_m(g_krg_nodes[v].lat_e5, g_krg_nodes[v].lon_e5, tlat, tlon) * 36u) / 90u;
                heap_push(v, ng + hv);
            }
        }
    }
    if (!found) {
        U dm = approx_dist_x10(g_gps_lat, g_gps_lon, g_dest_lat, g_dest_lon);
        g_route_dist_x10 = (int)dm;
        g_route_dur_min = (int)((dm * 60u) / 450u);
        if (g_route_dur_min < 1) g_route_dur_min = 1;
        return;
    }

    int cnt = 0;
    i32 cur = t;
    while (cur >= 0 && cnt < MAX_PATH_N) {
        g_route_nodes[cnt] = (U)cur;
        g_route_edges[cnt] = (U)g_ast_from_e[cur];
        cnt++;
        cur = g_ast_from_n[cur];
    }
    for (int i = 0; i < cnt / 2; i++) {
        U tn = g_route_nodes[i]; g_route_nodes[i] = g_route_nodes[cnt - 1 - i]; g_route_nodes[cnt - 1 - i] = tn;
        U te = g_route_edges[i]; g_route_edges[i] = g_route_edges[cnt - 1 - i]; g_route_edges[cnt - 1 - i] = te;
    }
    g_route_ncnt = cnt;
    U total_m = 0;
    for (int i = 1; i < cnt; i++) {
        U ei = g_route_edges[i];
        if (ei < g_krg_ne) {
            total_m += edge_dist_m(&g_krg_edges[ei]);
            if (!g_route_via[0] && g_krg_edges[ei].name_off != 0xFFFFFFFFu)
                scpy(g_route_via, g_krg_str + g_krg_edges[ei].name_off, 40);
        }
    }
    total_m += approx_dist_m(g_gps_lat, g_gps_lon, g_krg_nodes[s].lat_e5, g_krg_nodes[s].lon_e5);
    total_m += approx_dist_m(g_krg_nodes[t].lat_e5, g_krg_nodes[t].lon_e5, g_dest_lat, g_dest_lon);
    g_route_dist_x10 = (int)((total_m + 50u) / 100u);
    g_route_dur_min = (int)((g_ast_g[t] + 300u) / 600u);
    if (g_route_dur_min < 1) g_route_dur_min = 1;
    g_route_ok = 1;
    compute_turn_guidance(g_gps_lat, g_gps_lon);
}

static void auto_frame_route(void) {
    if (!g_dest_on) return;
    g_cam_lat = (g_gps_lat + g_dest_lat) / 2;
    g_cam_lon = (g_gps_lon + g_dest_lon) / 2;
    i32 dlat = iabs(g_dest_lat - g_gps_lat);
    i32 dlon = (iabs(g_dest_lon - g_gps_lon) * 225) / 256;
    g_zidx = 0;
    for (int zi = 11; zi >= 0; zi--) {
        int epp = g_e5_per_px[zi];
        if (dlat <= epp * 300 && dlon <= epp * 560) { g_zidx = zi; break; }
    }
    g_follow = 0;
}

/* ---------- O(log N) Prefix Search on places.idx ---------- */
static void update_search(void) {
    g_match_cnt = 0;
    if (!g_kplc_cnt || !g_kplc_ent) return;
    if (g_qlen == 0) {
        /* Show top major cities & towns by priority when empty */
        for (U i = 0; i < g_kplc_cnt && g_match_cnt < 5; i++) {
            if (g_kplc_ent[i].cat == 1 && g_kplc_ent[i].prio == 0)
                g_match_idx[g_match_cnt++] = (int)i;
        }
        return;
    }
    /* Binary search lower bound */
    U lo = 0, hi = g_kplc_cnt;
    while (lo < hi) {
        U mid = (lo + hi) >> 1;
        const char *nm = g_kplc_str + g_kplc_ent[mid].name_off;
        if (scmp_ci_n(nm, g_query, g_qlen) < 0) lo = mid + 1;
        else hi = mid;
    }
    /* Scan prefix block (up to 400 rows) keeping best 5 by priority & category */
    int best_i[5]; int best_s[5]; int cnt = 0;
    for (U i = lo; i < g_kplc_cnt && i < lo + 400u; i++) {
        const char *nm = g_kplc_str + g_kplc_ent[i].name_off;
        if (scmp_ci_n(nm, g_query, g_qlen) != 0) break;
        int score = (int)g_kplc_ent[i].prio * 10 + (int)g_kplc_ent[i].cat;
        if (cnt < 5) { best_i[cnt] = (int)i; best_s[cnt] = score; cnt++; }
        else {
            int worst = 0;
            for (int k = 1; k < 5; k++) if (best_s[k] > best_s[worst]) worst = k;
            if (score < best_s[worst]) { best_i[worst] = (int)i; best_s[worst] = score; }
        }
    }
    /* Sort the 5 results by score ascending */
    for (int i = 0; i < cnt; i++) {
        for (int j = i + 1; j < cnt; j++) {
            if (best_s[j] < best_s[i]) {
                int ts = best_s[i]; best_s[i] = best_s[j]; best_s[j] = ts;
                int ti = best_i[i]; best_i[i] = best_i[j]; best_i[j] = ti;
            }
        }
    }
    for (int i = 0; i < cnt; i++) g_match_idx[i] = best_i[i];
    g_match_cnt = cnt;
}

static void select_place(int idx) {
    if (idx < 0 || (U)idx >= g_kplc_cnt) return;
    const KPlace *pl = &g_kplc_ent[idx];
    g_dest_on = 1;
    g_dest_lat = pl->lat_e5;
    g_dest_lon = pl->lon_e5;
    scpy(g_dest_name, g_kplc_str + pl->name_off, 32);
    g_search_mode = 0;
    g_pin_mode = 0;
    g_pin_pending = 0;
    compute_route();
    auto_frame_route();
}

/* ---------- Vector Map Compositor (Google-Maps Light Theme) ---------- */
static void compose_map(void) {
    /* 1. Soft Google-Maps daylight land base (#F1F3F4) */
    u16 land = rgb565(241, 243, 244);
    for (int i = 0; i < SCR_W * SCR_H; i++) g_fb[i] = land;

    reset_labels();
    if (g_follow) { g_cam_lat = g_gps_lat; g_cam_lon = g_gps_lon; }
    update_rot();

    int z = 5 + g_zidx;             /* 5..16 */
    int use_macro = (z <= 11);
    U step = use_macro ? g_macro_step : g_detail_step;
    U gw = use_macro ? g_macro_w : g_detail_w;
    U gh = use_macro ? g_macro_h : g_detail_h;

    /* Compute visible lat/lon bbox across all 4 screen corners (handles Heading-Up rotation!) */
    i32 vlat0 = 20000000, vlat1 = -20000000, vlon0 = 20000000, vlon1 = -20000000;
    int cx_list[4] = { 0, SCR_W, 0, SCR_W }, cy_list[4] = { 0, 0, SCR_H, SCR_H };
    for (int c = 0; c < 4; c++) {
        i32 clat, clon; scr_to_ll(cx_list[c], cy_list[c], &clat, &clon);
        if (clat < vlat0) vlat0 = clat;
        if (clat > vlat1) vlat1 = clat;
        if (clon < vlon0) vlon0 = clon;
        if (clon > vlon1) vlon1 = clon;
    }

    int tx0 = (vlon0 > g_lon_min) ? (int)((U)(vlon0 - g_lon_min) / step) : 0;
    int tx1 = (vlon1 > g_lon_min) ? (int)((U)(vlon1 - g_lon_min) / step) : -1;
    int ty0 = (vlat0 > g_lat_min) ? (int)((U)(vlat0 - g_lat_min) / step) : 0;
    int ty1 = (vlat1 > g_lat_min) ? (int)((U)(vlat1 - g_lat_min) / step) : -1;
    if (tx0 < 0) tx0 = 0;
    if (tx1 >= (int)gw) tx1 = (int)gw - 1;
    if (ty0 < 0) ty0 = 0;
    if (ty1 >= (int)gh) ty1 = (int)gh - 1;
    /* Guard extreme zoom-out tile loops */
    if (tx1 - tx0 > 12) tx1 = tx0 + 12;
    if (ty1 - ty0 > 12) ty1 = ty0 + 12;

    /* Collect visible tiles (capped to keep render fast) */
    KTileSlot *vtiles[48];
    i32 vlat_o[48], vlon_o[48];
    int vcnt = 0;
    if (g_kvec_ok) {
        for (int ty = ty0; ty <= ty1 && vcnt < 48; ty++) {
            for (int tx = tx0; tx <= tx1 && vcnt < 48; tx++) {
                KTileSlot *t = get_ktile(use_macro, ty * (int)gw + tx);
                if (t) {
                    vtiles[vcnt] = t;
                    vlat_o[vcnt] = g_lat_min + ty * (i32)step;
                    vlon_o[vcnt] = g_lon_min + tx * (i32)step;
                    vcnt++;
                }
            }
        }
    }

    /* Palette (Google-Maps Light!) */
    u16 col_park   = rgb565(200, 230, 201);
    u16 col_water  = rgb565(157, 212, 245);
    u16 col_air    = rgb565(232, 234, 237);
    u16 col_rail   = rgb565(176, 184, 193);
    u16 c_case[7]  = {
        rgb565(180, 83, 9),    /* 0 motorway */
        rgb565(217, 130, 11),  /* 1 trunk / NH */
        rgb565(227, 169, 54),  /* 2 primary */
        rgb565(220, 196, 86),  /* 3 secondary / SH */
        rgb565(206, 212, 218), /* 4 tertiary */
        rgb565(218, 220, 224), /* 5 residential */
        rgb565(226, 229, 233), /* 6 service/unclass */
    };
    u16 c_fill[7]  = {
        rgb565(245, 158, 11),  /* 0 motorway */
        rgb565(251, 192, 45),  /* 1 trunk / NH */
        rgb565(253, 226, 147), /* 2 primary */
        rgb565(255, 245, 157), /* 3 secondary / SH */
        rgb565(255, 255, 255), /* 4 tertiary */
        rgb565(255, 255, 255), /* 5 residential */
        rgb565(255, 255, 255), /* 6 service/unclass */
    };
    /* Road widths per class at current zoom */
    int rw[7];
    rw[0] = z >= 14 ? 9 : (z >= 11 ? 6 : 4);
    rw[1] = z >= 14 ? 8 : (z >= 11 ? 5 : 3);
    rw[2] = z >= 14 ? 7 : (z >= 12 ? 4 : 2);
    rw[3] = z >= 14 ? 6 : (z >= 12 ? 4 : 2);
    rw[4] = z >= 15 ? 6 : (z >= 13 ? 4 : 2);
    rw[5] = z >= 15 ? 5 : (z >= 14 ? 3 : 1);
    rw[6] = z >= 15 ? 3 : 1;

    int max_cls = (z <= 8) ? 2 : (z <= 11 ? 3 : (z == 12 ? 4 : (z == 13 ? 5 : 6)));

    /* Helper offsets computed on the fly inside tile byte stream */
    /* Pass 1: Polygons (parks/airports, then water on top) */
    for (int t = 0; t < vcnt; t++) {
        KTileSlot *kt = vtiles[t];
        const u8 *p = kt->data + 16;
        /* Skip ways */
        for (int i = 0; i < kt->n_ways; i++) {
            U np = rd_u16(p + 4);
            p += 6 + np * 4;
        }
        int pxs[MAX_POLY_V], pys[MAX_POLY_V];
        for (int i = 0; i < kt->n_polys; i++) {
            u8 pcls = p[0];
            U np = rd_u16(p + 4);
            p += 6;
            if (np >= 3 && np <= MAX_POLY_V) {
                for (U k = 0; k < np; k++) {
                    i32 la, lo;
                    tile_u16_to_ll(vlat_o[t], vlon_o[t], step, rd_u16(p + k * 4), rd_u16(p + k * 4 + 2), &la, &lo);
                    ll_to_scr(la, lo, &pxs[k], &pys[k]);
                }
                u16 col = (pcls == 0) ? col_water : (pcls == 2 ? col_air : col_park);
                fill_poly(pxs, pys, (int)np, col);
            }
            p += np * 4;
        }
    }

    /* Pass 2: Rivers (cls=7) & Railways (cls=8) */
    for (int t = 0; t < vcnt; t++) {
        KTileSlot *kt = vtiles[t];
        const u8 *p = kt->data + 16;
        for (int i = 0; i < kt->n_ways; i++) {
            u8 cls = p[0];
            U np = rd_u16(p + 4);
            p += 6;
            if (cls == 7 || (cls == 8 && z >= 12)) {
                int ox = 0, oy = 0;
                for (U k = 0; k < np; k++) {
                    i32 la, lo;
                    tile_u16_to_ll(vlat_o[t], vlon_o[t], step, rd_u16(p + k * 4), rd_u16(p + k * 4 + 2), &la, &lo);
                    int sx, sy; ll_to_scr(la, lo, &sx, &sy);
                    if (k > 0) {
                        if (cls == 7) draw_line_w(ox, oy, sx, sy, z >= 12 ? 4 : 2, col_water);
                        else draw_line_dashed_c(ox, oy, sx, sy, col_rail);
                    }
                    ox = sx; oy = sy;
                }
            }
            p += np * 4;
        }
    }

    /* Pass 3: Roads (2-pass casing -> fill, minor classes first so NH sits cleanly on top!) */
    for (int pass = 0; pass < 2; pass++) {
        for (int c_cur = max_cls; c_cur >= 0; c_cur--) {
            /* Skip casing on ultra-thin 1px residential/service lanes to save CPU */
            if (pass == 0 && rw[c_cur] <= 1 && c_cur >= 5) continue;
            int w_draw = (pass == 0) ? (rw[c_cur] + 2) : rw[c_cur];
            u16 col = (pass == 0) ? c_case[c_cur] : c_fill[c_cur];
            for (int t = 0; t < vcnt; t++) {
                KTileSlot *kt = vtiles[t];
                const u8 *p = kt->data + 16;
                const char *strs = (const char *)(kt->data + kt->str_off);
                for (int i = 0; i < kt->n_ways; i++) {
                    u8 cls = p[0];
                    U noff = rd_u16(p + 2);
                    U np = rd_u16(p + 4);
                    p += 6;
                    if (cls == (u8)c_cur && np >= 2) {
                        int ox = 0, oy = 0, best_len = 0, mx = 0, my = 0;
                        for (U k = 0; k < np; k++) {
                            i32 la, lo;
                            tile_u16_to_ll(vlat_o[t], vlon_o[t], step, rd_u16(p + k * 4), rd_u16(p + k * 4 + 2), &la, &lo);
                            int sx, sy; ll_to_scr(la, lo, &sx, &sy);
                            if (k > 0) {
                                draw_line_w(ox, oy, sx, sy, w_draw, col);
                                if (pass == 1 && noff != 0xFFFFu && noff < kt->str_bytes) {
                                    int sl = iabs(sx - ox) + iabs(sy - oy);
                                    if (sl > best_len && sx > 40 && sx < SCR_W - 40 && sy > 70 && sy < SCR_H - 80) {
                                        best_len = sl; mx = (ox + sx) >> 1; my = (oy + sy) >> 1;
                                    }
                                }
                            }
                            ox = sx; oy = sy;
                        }
                        /* Queue named highways/streets for decluttered label pass */
                        if (pass == 1 && best_len >= 48 && noff != 0xFFFFu && g_dlbl_cnt < MAX_DLBLS) {
                            if ((cls <= 2 && z >= 7) || (cls <= 4 && z >= 12) || (cls == 5 && z >= 14)) {
                                g_dlbls[g_dlbl_cnt].sx = (short)mx;
                                g_dlbls[g_dlbl_cnt].sy = (short)my;
                                g_dlbls[g_dlbl_cnt].cls = cls;
                                g_dlbls[g_dlbl_cnt].name = strs + noff;
                                g_dlbl_cnt++;
                            }
                        }
                    }
                    p += np * 4;
                }
            }
        }
    }

    /* Pass 4: Gather visible POIs for priority-sorted label decluttering */
    for (int t = 0; t < vcnt; t++) {
        KTileSlot *kt = vtiles[t];
        const u8 *p = kt->data + 16;
        const char *strs = (const char *)(kt->data + kt->str_off);
        for (int i = 0; i < kt->n_ways; i++) { p += 6 + rd_u16(p + 4) * 4; }
        for (int i = 0; i < kt->n_polys; i++) { p += 6 + rd_u16(p + 4) * 4; }
        for (int i = 0; i < kt->n_pois && g_dpoi_cnt < MAX_DPOIS; i++) {
            u8 cat = p[0], prio = p[1];
            U lx = rd_u16(p + 2), ly = rd_u16(p + 4), noff = rd_u16(p + 6);
            p += 8;
            /* Progressive zoom decluttering! */
            int show = 0;
            if (cat == 1) show = 1;
            else if (cat == 2 && z >= 8) show = 1;
            else if ((cat == 3 || cat == 4) && z >= 12) show = 1;
            else if (cat == 16 && z >= 13) show = 1;
            else if ((cat == 5 || cat == 6) && z >= 14) show = 1;
            else if (z >= 15) show = 1;
            if (!show) continue;
            i32 la, lo; tile_u16_to_ll(vlat_o[t], vlon_o[t], step, lx, ly, &la, &lo);
            int sx, sy; ll_to_scr(la, lo, &sx, &sy);
            if (sx < 16 || sx > SCR_W - 92 || sy < 76 || sy > SCR_H - 80) continue;
            g_dpois[g_dpoi_cnt].sx = (short)sx;
            g_dpois[g_dpoi_cnt].sy = (short)sy;
            g_dpois[g_dpoi_cnt].cat = cat;
            g_dpois[g_dpoi_cnt].prio = prio;
            g_dpois[g_dpoi_cnt].name = (noff != 0xFFFFu && noff < kt->str_bytes) ? (strs + noff) : "";
            g_dpoi_cnt++;
        }
    }

    /* Pass 5: GPS breadcrumb trail */
    if (g_trail_cnt > 1) {
        int st = (g_trail_head - g_trail_cnt + MAX_TRAIL) % MAX_TRAIL;
        int ox = 0, oy = 0;
        for (int i = 0; i < g_trail_cnt; i++) {
            int k = (st + i) % MAX_TRAIL;
            int sx, sy; ll_to_scr(g_trail_lat[k], g_trail_lon[k], &sx, &sy);
            if (i > 0) draw_line_w(ox, oy, sx, sy, 2, rgb565(96, 165, 250));
            ox = sx; oy = sy;
        }
    }

    /* Pass 6: Active Route Line (crisp Google-Maps Blue!) */
    if (g_dest_on) {
        if (g_route_ok && g_route_ncnt >= 2) {
            u16 r_out = rgb565(21, 87, 176);
            u16 r_in  = rgb565(26, 115, 232);
            for (int pass = 0; pass < 2; pass++) {
                int w = pass == 0 ? 9 : 5;
                u16 c = pass == 0 ? r_out : r_in;
                int x0, y0, x1, y1;
                ll_to_scr(g_gps_lat, g_gps_lon, &x0, &y0);
                ll_to_scr(g_krg_nodes[g_route_nodes[0]].lat_e5, g_krg_nodes[g_route_nodes[0]].lon_e5, &x1, &y1);
                draw_line_w(x0, y0, x1, y1, w, c);
                for (int i = 0; i + 1 < g_route_ncnt; i++) {
                    ll_to_scr(g_krg_nodes[g_route_nodes[i]].lat_e5, g_krg_nodes[g_route_nodes[i]].lon_e5, &x0, &y0);
                    ll_to_scr(g_krg_nodes[g_route_nodes[i + 1]].lat_e5, g_krg_nodes[g_route_nodes[i + 1]].lon_e5, &x1, &y1);
                    draw_line_w(x0, y0, x1, y1, w, c);
                }
                ll_to_scr(g_krg_nodes[g_route_nodes[g_route_ncnt - 1]].lat_e5, g_krg_nodes[g_route_nodes[g_route_ncnt - 1]].lon_e5, &x0, &y0);
                ll_to_scr(g_dest_lat, g_dest_lon, &x1, &y1);
                draw_line_w(x0, y0, x1, y1, w, c);
            }
        } else {
            /* Honest dashed bearing line when route graph is missing / disconnected */
            int x0, y0, x1, y1;
            ll_to_scr(g_gps_lat, g_gps_lon, &x0, &y0);
            ll_to_scr(g_dest_lat, g_dest_lon, &x1, &y1);
            draw_line_dashed_c(x0, y0, x1, y1, rgb565(234, 88, 12));
        }
    }

    /* Pass 7: Decluttered Map Labels & POI Badges */
    u16 halo = rgb565(255, 255, 255);
    /* 7a. Cities & Towns first */
    for (int prio_pass = 0; prio_pass < 3; prio_pass++) {
        for (int i = 0; i < g_dpoi_cnt; i++) {
            const DrawPoi *d = &g_dpois[i];
            int match = (prio_pass == 0 && d->cat == 1) ||
                        (prio_pass == 1 && (d->cat == 2 || d->cat == 3)) ||
                        (prio_pass == 2 && d->cat >= 4);
            if (!match) continue;
            int sc = (d->cat == 1 && z <= 10) ? 2 : 1;
            int tw = slen(d->name) * 6 * sc;
            int lx = d->sx + 8, ly = d->sy - (3 * sc);
            int bx0 = d->sx - 7, by0 = d->sy - 7, bx1 = lx + tw, by1 = d->sy + 7;
            if (d->cat == 1 || d->cat == 2) {
                lx = d->sx - tw / 2; ly = d->sy - 7 - 7 * sc;
                bx0 = lx < d->sx - 6 ? lx : d->sx - 6;
                bx1 = (lx + tw) > d->sx + 6 ? (lx + tw) : d->sx + 6;
                by0 = ly; by1 = d->sy + 6;
            }
            if (d->name[0] && try_claim_label(bx0, by0, bx1, by1)) {
                draw_poi_badge(d->sx, d->sy, d->cat);
                u16 fg = (d->cat <= 2) ? rgb565(32, 33, 36) :
                         (d->cat == 5 ? rgb565(194, 65, 12) :
                         (d->cat == 6 ? rgb565(185, 28, 28) : rgb565(75, 85, 99)));
                bm_text(lx, ly, d->name, sc, fg, halo, 1);
            }
        }
    }
    /* 7b. Highway Shields & Street Names */
    for (int i = 0; i < g_dlbl_cnt; i++) {
        const DrawRoadLbl *dl = &g_dlbls[i];
        int nl = slen(dl->name);
        if (!nl) continue;
        int tw = nl * 6;
        int x0 = dl->sx - tw / 2, y0 = dl->sy - 4;
        if (dl->cls <= 2 && nl <= 8) {
            /* Crisp green/amber NH shield badge */
            if (try_claim_label(x0 - 4, y0 - 3, x0 + tw + 4, y0 + 10)) {
                u16 bg = dl->cls == 0 ? rgb565(24, 128, 56) : rgb565(249, 171, 0);
                fill_rect(x0 - 4, y0 - 3, tw + 8, 13, rgb565(255, 255, 255));
                fill_rect(x0 - 3, y0 - 2, tw + 6, 11, bg);
                bm_text(x0, y0, dl->name, 1, dl->cls == 0 ? rgb565(255, 255, 255) : rgb565(32, 33, 36), 0, 0);
            }
        } else {
            if (try_claim_label(x0, y0, x0 + tw, y0 + 8))
                bm_text(x0, y0, dl->name, 1, rgb565(95, 99, 104), halo, 1);
        }
    }

    /* Pass 8: Destination Red Pin */
    if (g_dest_on) {
        int px, py; ll_to_scr(g_dest_lat, g_dest_lon, &px, &py);
        if (px > -20 && px < SCR_W + 20 && py > -20 && py < SCR_H + 20) {
            fill_circle(px, py - 14, 11, g_pin_pending ? 245 : 234, g_pin_pending ? 158 : 67, g_pin_pending ? 11 : 53, 255);
            draw_line_w(px - 6, py - 8, px, py, 3, g_pin_pending ? rgb565(245, 158, 11) : rgb565(234, 67, 53));
            draw_line_w(px + 6, py - 8, px, py, 3, g_pin_pending ? rgb565(245, 158, 11) : rgb565(234, 67, 53));
            fill_circle(px, py - 14, 4, 255, 255, 255, 255);
        }
    }

    /* Pass 9: Blue GPS Dot with Heading Cone (snapped cleanly to route while navigating!) */
    {
        i32 glat = (g_route_ok && g_is_snapped) ? g_snapped_lat : g_gps_lat;
        i32 glon = (g_route_ok && g_is_snapped) ? g_snapped_lon : g_gps_lon;
        int gx, gy; ll_to_scr(glat, glon, &gx, &gy);
        if (gx > -30 && gx < SCR_W + 30 && gy > -30 && gy < SCR_H + 30) {
            int draw_hdg = g_heading_up ? 0 : g_heading;
            int sx = isin_deg(draw_hdg), sy = -icos_deg(draw_hdg);
            /* Soft blue accuracy halo */
            fill_circle(gx, gy, 22, 26, 115, 232, 42);
            /* White ring + blue core */
            fill_circle(gx, gy, 11, 255, 255, 255, 255);
            fill_circle(gx, gy, 8, 26, 115, 232, 255);
            /* Crisp heading pointer nose */
            int nx = gx + (sx * 16) / 1024, ny = gy + (sy * 16) / 1024;
            draw_line_w(gx, gy, nx, ny, 3, rgb565(26, 115, 232));
            fill_circle(nx, ny, 2, 255, 255, 255, 255);
        }
    }

    /* Pass 10: Clean Google-Maps Chrome UI (big >= 56 px resistive touch targets!) */
    if (!g_search_mode) {
        if (g_dest_on && !g_pin_pending && g_route_ok) {
            /* Turn-by-Turn dark-emerald Navigation Banner */
            draw_rr(16, 10, 682, 58, 16, 15, 118, 72, 242);
            draw_rr_border(16, 10, 682, 58, 16, 255, 255, 255, 60);
            /* Back Home pill (top right) */
            draw_rr(708, 10, 76, 58, 16, 255, 255, 255, 244);
            draw_rr_border(708, 10, 76, 58, 16, 218, 220, 224, 255);
        } else {
            /* Light Search Bar + Home pill */
            draw_rr(16, 10, 682, 58, 28, 255, 255, 255, 246);
            draw_rr_border(16, 10, 682, 58, 28, 210, 214, 220, 255);
            draw_rr(708, 10, 76, 58, 18, 255, 255, 255, 246);
            draw_rr_border(708, 10, 76, 58, 18, 210, 214, 220, 255);
        }

        /* Right-edge floating >= 56 px map control pills: +, -, N/H, Recenter, Pin */
        int rx = 724;
        for (int i = 0; i < 5; i++) {
            int ry = 82 + i * 64;
            int act = (i == 2 && g_heading_up) || (i == 3 && g_follow) || (i == 4 && g_pin_mode);
            if (act) {
                draw_rr(rx, ry, 60, 56, 16, i == 4 ? 234 : 26, i == 4 ? 88 : 115, i == 4 ? 12 : 232, 242);
            } else {
                draw_rr(rx, ry, 60, 56, 16, 255, 255, 255, 242);
                draw_rr_border(rx, ry, 60, 56, 16, 210, 214, 220, 255);
            }
        }

        /* Bottom-left Speed + GPS status pill */
        draw_rr(16, 404, 128, 62, 18, 255, 255, 255, 244);
        draw_rr_border(16, 404, 128, 62, 18, 210, 214, 220, 255);

        /* Bottom-center Action Card (when pin dropped OR route active) */
        if (g_dest_on) {
            draw_rr(156, 404, 556, 62, 18, 255, 255, 255, 246);
            draw_rr_border(156, 404, 556, 62, 18, 210, 214, 220, 255);
            if (g_pin_pending) {
                draw_rr(524, 410, 96, 50, 14, 15, 157, 88, 255);   /* GO */
                draw_rr(628, 410, 76, 50, 14, 234, 67, 53, 255);   /* CLR */
            } else {
                draw_rr(596, 410, 108, 50, 14, 234, 67, 53, 255);  /* STOP */
            }
        } else if (!g_kvec_ok) {
            draw_rr(156, 408, 456, 54, 16, 254, 243, 199, 245);
            draw_rr_border(156, 408, 456, 54, 16, 217, 119, 6, 255);
        }
        /* Compact STOCK NAV pill bottom-right (safe return to Renault nav!) */
        draw_rr(720, 404, 64, 62, 16, 255, 255, 255, 242);
        draw_rr_border(720, 404, 64, 62, 16, 210, 214, 220, 255);
    } else {
        /* Full-screen Clean Light Search Modal (with fixed ZXCVBNM row!) */
        draw_rr(0, 0, SCR_W, SCR_H, 0, 241, 243, 244, 240);
        draw_rr(20, 14, 760, 452, 22, 255, 255, 255, 255);
        draw_rr_border(20, 14, 760, 452, 22, 210, 214, 220, 255);

        /* Query box + GO + Close */
        draw_rr(38, 28, 520, 48, 24, 241, 243, 244, 255);
        draw_rr_border(38, 28, 520, 48, 24, 26, 115, 232, 255);
        draw_rr(568, 28, 96, 48, 14, 15, 157, 88, 255);
        draw_rr(674, 28, 86, 48, 14, 232, 234, 237, 255);

        /* 5 result rows */
        for (int i = 0; i < 5; i++) {
            draw_rr(38, 86 + i * 38, 724, 34, 10, i < g_match_cnt ? 248 : 244, i < g_match_cnt ? 249 : 245, i < g_match_cnt ? 250 : 246, 255);
            if (i == 0 && g_match_cnt > 0) draw_rr_border(38, 86 + i * 38, 724, 34, 10, 26, 115, 232, 200);
        }

        /* 3-row keyboard (ZXCVBNM guaranteed disjoint from SPC/DEL/GO!) */
        static const int rlens[3] = { 10, 9, 7 };
        for (int r = 0; r < 3; r++) {
            int kw = 64, gap = 6;
            int total = rlens[r] * kw + (rlens[r] - 1) * gap;
            int sx = (r == 2) ? 40 : (SCR_W - total) / 2;
            int sy = 290 + r * 56;
            for (int c = 0; c < rlens[r]; c++) {
                draw_rr(sx + c * (kw + gap), sy, kw, 48, 10, 232, 234, 237, 255);
                draw_rr_border(sx + c * (kw + gap), sy, kw, 48, 10, 200, 204, 210, 255);
            }
        }
        draw_rr(532, 402, 62, 48, 10, 224, 227, 231, 255);  /* SPC */
        draw_rr(600, 402, 70, 48, 10, 234, 67, 53, 240);    /* DEL */
        draw_rr(676, 402, 86, 48, 10, 15, 157, 88, 255);    /* GO */
    }
}

/* ---------- Host Preview Build ---------- */
#ifdef HOST_PREVIEW
static void save_ppm(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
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
}

static void draw_host_chrome_text(void) {
    if (g_search_mode) {
        bm_text(54, 46, g_qlen ? g_query : "Search places, streets, fuel...", 2, rgb565(32, 33, 36), 0, 0);
        bm_text(602, 45, "GO", 2, rgb565(255, 255, 255), 0, 0);
        bm_text(694, 45, "X", 2, rgb565(60, 64, 67), 0, 0);
        for (int i = 0; i < g_match_cnt; i++) {
            const KPlace *pl = &g_kplc_ent[g_match_idx[i]];
            bm_text(56, 98 + i * 38, g_kplc_str + pl->name_off, 1, rgb565(32, 33, 36), 0, 0);
        }
        static const char *rows[3] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
        static const int rlens[3] = { 10, 9, 7 };
        for (int r = 0; r < 3; r++) {
            int kw = 64, gap = 6, total = rlens[r] * kw + (rlens[r] - 1) * gap;
            int sx = (r == 2) ? 40 : (SCR_W - total) / 2, sy = 290 + r * 56;
            for (int c = 0; c < rlens[r]; c++) {
                char ch[2] = { rows[r][c], 0 };
                bm_text(sx + c * (kw + gap) + 27, sy + 18, ch, 2, rgb565(32, 33, 36), 0, 0);
            }
        }
        bm_text(546, 420, "SPC", 1, rgb565(32, 33, 36), 0, 0);
        bm_text(618, 420, "DEL", 1, rgb565(255, 255, 255), 0, 0);
        bm_text(704, 419, "GO", 2, rgb565(255, 255, 255), 0, 0);
        return;
    }
    if (g_dest_on && !g_pin_pending && g_route_ok) {
        char tb[64];
        scpy(tb, g_next_road[0] ? g_next_road : g_dest_name, 36);
        bm_text(34, 24, tb, 2, rgb565(255, 255, 255), 0, 0);
        char dm[32];
        if (g_next_turn_m >= 1000) {
            char n[12]; fmt_i_a(n, g_next_turn_m / 1000); scpy(dm, n, 32); cat_a(dm, ".", 32);
            fmt_i_a(n, (g_next_turn_m % 1000) / 100); cat_a(dm, n, 32); cat_a(dm, " km ahead", 32);
        } else {
            fmt_i_a(dm, g_next_turn_m); cat_a(dm, " m ahead", 32);
        }
        bm_text(34, 48, dm, 1, rgb565(200, 255, 220), 0, 0);
    } else {
        bm_text(38, 32, "Search Hisar, Delhi, Fuel, Hospital...", 2, rgb565(95, 99, 104), 0, 0);
    }
    bm_text(722, 32, "HOME", 1, rgb565(60, 64, 67), 0, 0);
    bm_text(749, 102, "+", 2, rgb565(60, 64, 67), 0, 0);
    bm_text(749, 166, "-", 2, rgb565(60, 64, 67), 0, 0);
    bm_text(740, 231, g_heading_up ? "H^" : "N^", 2, g_heading_up ? rgb565(255,255,255) : rgb565(60,64,67), 0, 0);
    bm_text(740, 297, "GPS", 1, g_follow ? rgb565(255,255,255) : rgb565(60,64,67), 0, 0);
    bm_text(740, 361, "PIN", 1, g_pin_mode ? rgb565(255,255,255) : rgb565(60,64,67), 0, 0);
    char sp[16]; fmt_i_a(sp, g_speed_kmh);
    bm_text(34, 418, sp, 2, rgb565(32, 33, 36), 0, 0);
    bm_text(82, 424, "km/h", 1, rgb565(95, 99, 104), 0, 0);
    char zt[20]; scpy(zt, "Z", 20); char zn[8]; fmt_i_a(zn, 5 + g_zidx); cat_a(zt, zn, 20); cat_a(zt, " KVEC", 20);
    bm_text(34, 446, zt, 1, rgb565(26, 115, 232), 0, 0);
    if (g_dest_on) {
        bm_text(174, 418, g_dest_name, 2, rgb565(32, 33, 36), 0, 0);
        char info[48]; info[0] = 0; char n[12];
        fmt_i_a(n, g_route_dist_x10 / 10); cat_a(info, n, 48); cat_a(info, ".", 48);
        fmt_i_a(n, g_route_dist_x10 % 10); cat_a(info, n, 48); cat_a(info, " km  |  ", 48);
        fmt_i_a(n, g_route_dur_min); cat_a(info, n, 48); cat_a(info, " min", 48);
        bm_text(174, 444, info, 1, rgb565(95, 99, 104), 0, 0);
        if (g_pin_pending) {
            bm_text(558, 428, "GO", 2, rgb565(255, 255, 255), 0, 0);
            bm_text(648, 428, "CLR", 1, rgb565(255, 255, 255), 0, 0);
        } else {
            bm_text(628, 428, "STOP", 2, rgb565(255, 255, 255), 0, 0);
        }
    }
    bm_text(730, 430, "NAV", 1, rgb565(60, 64, 67), 0, 0);
}

int main(int argc, char **argv) {
    open_kvec_init();
    load_places_init();
    load_routing_init();
    g_has_fix = 1; g_sats = 7; g_speed_kmh = 42; g_heading = 110;
    const char *mode = (argc > 1) ? argv[1] : "hisar14";
    const char *out  = (argc > 2) ? argv[2] : "/tmp/map_v9.ppm";

    if (strcmp(mode, "hisar14") == 0) {
        g_zidx = 9; g_gps_lat = g_cam_lat = 2914920; g_gps_lon = g_cam_lon = 7572170; g_follow = 1;
    } else if (strcmp(mode, "satrod15") == 0) {
        g_zidx = 10; g_gps_lat = g_cam_lat = 2911800; g_gps_lon = g_cam_lon = 7578800; g_follow = 1;
    } else if (strcmp(mode, "delhi14") == 0) {
        g_zidx = 9; g_gps_lat = g_cam_lat = 2861390; g_gps_lon = g_cam_lon = 7720900; g_follow = 1;
    } else if (strcmp(mode, "jaipur12") == 0) {
        g_zidx = 7; g_gps_lat = g_cam_lat = 2691240; g_gps_lon = g_cam_lon = 7578730; g_follow = 1;
    } else if (strcmp(mode, "shimla12") == 0) {
        g_zidx = 7; g_gps_lat = g_cam_lat = 3110480; g_gps_lon = g_cam_lon = 7717340; g_follow = 1;
    } else if (strcmp(mode, "amritsar13") == 0) {
        g_zidx = 8; g_gps_lat = g_cam_lat = 3163400; g_gps_lon = g_cam_lon = 7487230; g_follow = 1;
    } else if (strcmp(mode, "route_hansi") == 0) {
        g_gps_lat = 2910500; g_gps_lon = 7580800;
        g_dest_on = 1; g_dest_lat = 2909970; g_dest_lon = 7596170; scpy(g_dest_name, "Hansi", 32);
        compute_route(); auto_frame_route();
    } else if (strcmp(mode, "route_delhi") == 0) {
        g_gps_lat = 2914920; g_gps_lon = 7572170;
        g_dest_on = 1; g_dest_lat = 2861390; g_dest_lon = 7720900; scpy(g_dest_name, "New Delhi", 32);
        compute_route(); auto_frame_route();
    } else if (strcmp(mode, "search") == 0) {
        g_search_mode = 1; strcpy(g_query, "HIS"); g_qlen = 3; update_search();
    }

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    compose_map();
    draw_host_chrome_text();
    clock_gettime(CLOCK_MONOTONIC, &t1);
    long ms = (t1.tv_sec - t0.tv_sec) * 1000L + (t1.tv_nsec - t0.tv_nsec) / 1000000L;
    printf("mode=%s kvec=%d places=%u rnodes=%u redges=%u route_ok=%d dist=%.1fkm dur=%dm via='%s' render=%ldms cache=%uKB\n",
           mode, g_kvec_ok, g_kplc_cnt, g_krg_nn, g_krg_ne, g_route_ok,
           g_route_dist_x10 / 10.0, g_route_dur_min, g_route_via, ms, g_cache_bytes / 1024u);
    save_ppm(out);
    return 0;
}
#else
/* ---------- WinCE 6.0 GUI & GPS Runtime ---------- */
static H g_hwnd, g_memdc, g_bmp;
static u16 *g_dib;
static H g_fnt_big, g_fnt_mid, g_fnt_sm;
static int g_running = 1, g_hidden_rvc = 0, g_dragging = 0, g_did_drag = 0;
static int g_last_x = 0, g_last_y = 0, g_last_tap_x = 0, g_last_tap_y = 0;
static U g_last_tap_tick = 0;
static int g_dirty = 1;
static wchar_t g_gps_txt[48];

static void wcpy(wchar_t *d, const wchar_t *s, int m) { int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0; }
static void a2w(wchar_t *d, const char *s, int m) { int i = 0; while (s[i] && i < m - 1) { d[i] = (wchar_t)(u8)s[i]; i++; } d[i] = 0; }
static void wcat(wchar_t *d, const wchar_t *s, int m) {
    int l = 0; while (d[l]) l++;
    int i = 0; while (s[i] && l + i < m - 1) { d[l + i] = s[i]; i++; } d[l + i] = 0;
}
static H make_font(int h, int w) {
    LOGFONTW lf; memset(&lf, 0, sizeof(lf));
    lf.height = -h; lf.weight = w; lf.quality = 4; wcpy(lf.face, u"Tahoma", 32);
    return F(iCreateFontIndirectW, H(*)(const LOGFONTW *))(&lf);
}
static void draw_txt(H dc, H fnt, int x, int y, int w, int h, const wchar_t *s, U bgr, U fmt) {
    RECT rc = { x, y, x + w, y + h };
    F(iSelectObject, H(*)(H, H))(dc, fnt);
    F(iSetTextColor, U(*)(H, U))(dc, bgr);
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, s, -1, &rc, fmt | 0x800u);
}

static int p_int(const char *s, int n) {
    int v = 0; for (int i = 0; i < n && s[i] >= '0' && s[i] <= '9'; i++) v = v * 10 + (s[i] - '0'); return v;
}
/* Full e5 degree precision (1.1 m resolution) */
static i32 parse_coord_e5(const char *s, char hemi) {
    const char *dot = s; while (*dot && *dot != '.' && *dot != ',') dot++;
    int dl = (int)(dot - s) - 2; if (dl <= 0 || dl > 3) return 0;
    int deg = p_int(s, dl), mn = p_int(s + dl, 2), frac = 0, mult = 10000;
    if (*dot == '.') for (int k = 1; k <= 5 && dot[k] >= '0' && dot[k] <= '9'; k++) { frac += (dot[k] - '0') * mult; mult /= 10; }
    i32 res = deg * 100000 + (mn * 100000 + frac) / 60;
    return (hemi == 'S' || hemi == 'W') ? -res : res;
}
static void record_trail(i32 lat, i32 lon) {
    if (g_trail_cnt > 0) {
        int pr = (g_trail_head + MAX_TRAIL - 1) % MAX_TRAIL;
        if (iabs(lat - g_trail_lat[pr]) < 20 && iabs(lon - g_trail_lon[pr]) < 20) return;
    }
    g_trail_lat[g_trail_head] = lat; g_trail_lon[g_trail_head] = lon;
    g_trail_head = (g_trail_head + 1) % MAX_TRAIL;
    if (g_trail_cnt < MAX_TRAIL) g_trail_cnt++;
}
static int parse_nmea(const char *line) {
    const char *f[16]; int nf = 0; f[nf++] = line;
    for (const char *p = line; *p && nf < 16; p++) {
        if (*p == ',') f[nf++] = p + 1;
        if (*p == '*' || *p == '\r' || *p == '\n') break;
    }
    if (line[0] == '$' && line[3] == 'R' && line[4] == 'M' && line[5] == 'C' && nf >= 9 && f[2][0] == 'A') {
        i32 la = parse_coord_e5(f[3], f[4][0]), lo = parse_coord_e5(f[5], f[6][0]);
        if (la > 500000 && lo > 6500000) {
            g_has_fix = 1; g_gps_lat = la; g_gps_lon = lo;
            g_speed_kmh = (p_int(f[7], 4) * 1852) / 1000;
            if (f[8][0] >= '0' && f[8][0] <= '9') g_heading = p_int(f[8], 3);
            record_trail(la, lo);
            return 1;
        }
    } else if (line[0] == '$' && line[3] == 'G' && line[4] == 'G' && line[5] == 'A' && nf >= 8) {
        g_sats = p_int(f[7], 2);
        if (f[6][0] >= '1' && f[6][0] <= '2') {
            i32 la = parse_coord_e5(f[2], f[3][0]), lo = parse_coord_e5(f[4], f[5][0]);
            if (la > 500000 && lo > 6500000) {
                g_has_fix = 1; g_gps_lat = la; g_gps_lon = lo;
                record_trail(la, lo);
                return 1;
            }
        }
    }
    return 0;
}
static int poll_gps(void) {
    static const U bauds[3] = { 9600, 38400, 115200 };
    char buf[512]; int changed = 0;
    for (U bi = 0; bi < (g_baud_found ? 1u : 3u); bi++) {
        U b = g_baud_found ? (U)g_baud_found : bauds[bi];
        H h = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"COM4:", 0x80000000u, 0, 0, 3, 0, 0);
        if (h == (H)-1) { wcpy(g_gps_txt, u"GPS busy", 48); break; }
        DCB dcb; memset(&dcb, 0, sizeof(dcb)); dcb.DCBlength = sizeof(dcb);
        if (F(iGetCommState, int(*)(H, DCB *))(h, &dcb)) { dcb.BaudRate = b; dcb.ByteSize = 8; F(iSetCommState, int(*)(H, DCB *))(h, &dcb); }
        COMMTIMEOUTS to = { 40, 0, 120u, 0, 80 };
        F(iSetCommTimeouts, int(*)(H, COMMTIMEOUTS *))(h, &to);
        U got = 0; memset(buf, 0, sizeof(buf));
        F(iReadFile, int(*)(H, void *, U, U *, void *))(h, buf, sizeof(buf) - 1, &got, 0);
        F(iCloseHandle, int(*)(H))(h);
        if (got > 0) {
            char *p = buf;
            while (*p) {
                while (*p && *p != '$') p++;
                if (*p == '$') { g_baud_found = (int)b; if (parse_nmea(p)) changed = 1; while (*p && *p != '\n') p++; }
            }
            if (g_baud_found) break;
        }
    }
    if (g_has_fix) wcpy(g_gps_txt, u"GPS Lock", 48);
    else if (g_baud_found) wcpy(g_gps_txt, u"Searching", 48);
    else wcpy(g_gps_txt, u"No GPS", 48);
    return changed;
}

static void launch_stock_nav(void) {
    PROCINFO pi; memset(&pi, 0, sizeof(pi));
    if (F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
        u"\\Storage Card\\System\\AppMain.exe", 0, 0, 0, 0, 0, 0, 0, 0, &pi)) {
        if (pi.proc) F(iCloseHandle, int(*)(H))(pi.proc);
        if (pi.thread) F(iCloseHandle, int(*)(H))(pi.thread);
    }
}

static const wchar_t *cat_label_w(u8 cat) {
    switch (cat) {
    case 1: return u"CITY"; case 2: return u"TOWN"; case 3: return u"VILL";
    case 4: return u"AREA"; case 5: return u"FUEL"; case 6: return u"HOSP";
    case 7: return u"PHAR"; case 8: return u"SHOP"; case 9: return u"FOOD";
    case 10: return u"BANK"; case 11: return u"SCHL"; case 16: return u"STN";
    case 17: return u"ROAD"; default: return u"POI";
    }
}

static void paint_all(H hdc) {
    compose_map();
    memcpy(g_dib, g_fb, SCR_W * SCR_H * 2u);
    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);

    if (g_search_mode) {
        wchar_t q[32];
        if (g_qlen) a2w(q, g_query, 32);
        else wcpy(q, u"Search Hisar, Delhi, Fuel, Hospital...", 32);
        draw_txt(g_memdc, g_fnt_mid, 56, 28, 490, 48, q, g_qlen ? 0x00242120u : 0x0068635Fu, 0x24);
        draw_txt(g_memdc, g_fnt_mid, 568, 28, 96, 48, u"GO", 0x00FFFFFFu, 0x25);
        draw_txt(g_memdc, g_fnt_mid, 674, 28, 86, 48, u"CLOSE", 0x0043403Cu, 0x25);

        for (int i = 0; i < g_match_cnt; i++) {
            const KPlace *pl = &g_kplc_ent[g_match_idx[i]];
            wchar_t wn[40]; a2w(wn, g_kplc_str + pl->name_off, 40);
            draw_txt(g_memdc, g_fnt_mid, 54, 86 + i * 38, 600, 34, wn, 0x00242120u, 0x24);
            draw_txt(g_memdc, g_fnt_sm, 670, 86 + i * 38, 78, 34, cat_label_w(pl->cat), 0x00E8731Au, 0x26);
        }
        static const char *rows[3] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
        static const int rlens[3] = { 10, 9, 7 };
        for (int r = 0; r < 3; r++) {
            int kw = 64, gap = 6, total = rlens[r] * kw + (rlens[r] - 1) * gap;
            int sx = (r == 2) ? 40 : (SCR_W - total) / 2, sy = 290 + r * 56;
            for (int c = 0; c < rlens[r]; c++) {
                wchar_t ch[2] = { (wchar_t)rows[r][c], 0 };
                draw_txt(g_memdc, g_fnt_mid, sx + c * (kw + gap), sy, kw, 48, ch, 0x00242120u, 0x25);
            }
        }
        draw_txt(g_memdc, g_fnt_sm, 532, 402, 62, 48, u"SPC", 0x00242120u, 0x25);
        draw_txt(g_memdc, g_fnt_sm, 600, 402, 70, 48, u"DEL", 0x00FFFFFFu, 0x25);
        draw_txt(g_memdc, g_fnt_mid, 676, 402, 86, 48, u"GO", 0x00FFFFFFu, 0x25);
    } else {
        if (g_dest_on && !g_pin_pending && g_route_ok) {
            const wchar_t *arrow = u"\x2191";
            if (g_next_turn_deg > 60) arrow = u"\x21B1";
            else if (g_next_turn_deg > 30) arrow = u"\x2197";
            else if (g_next_turn_deg < -60) arrow = u"\x21B0";
            else if (g_next_turn_deg < -30) arrow = u"\x2196";
            draw_txt(g_memdc, g_fnt_big, 28, 12, 54, 54, arrow, 0x00FFFFFFu, 0x25);
            wchar_t roadw[40]; a2w(roadw, g_next_road[0] ? g_next_road : g_dest_name, 40);
            draw_txt(g_memdc, g_fnt_mid, 86, 14, 580, 30, roadw, 0x00FFFFFFu, 0x24);
            char mb[48];
            if (g_next_turn_m >= 1000) {
                char n[12]; fmt_i_a(n, g_next_turn_m / 1000); scpy(mb, n, 48); cat_a(mb, ".", 48);
                fmt_i_a(n, (g_next_turn_m % 1000) / 100); cat_a(mb, n, 48); cat_a(mb, " km  |  ", 48);
            } else {
                fmt_i_a(mb, g_next_turn_m); cat_a(mb, " m  |  ", 48);
            }
            cat_a(mb, g_route_via[0] ? g_route_via : "Active route", 48);
            wchar_t mw[48]; a2w(mw, mb, 48);
            draw_txt(g_memdc, g_fnt_sm, 86, 42, 580, 22, mw, 0x00DCFCE7u, 0x24);
        } else {
            draw_txt(g_memdc, g_fnt_mid, 38, 10, 640, 58, u"Search Hisar, Delhi, Fuel, Hospital...", 0x0068635Fu, 0x24);
        }
        draw_txt(g_memdc, g_fnt_sm, 708, 10, 76, 58, u"HOME", 0x0043403Cu, 0x25);

        /* Right control pills */
        draw_txt(g_memdc, g_fnt_big, 724, 82, 60, 56, u"+", 0x00242120u, 0x25);
        draw_txt(g_memdc, g_fnt_big, 724, 146, 60, 56, u"-", 0x00242120u, 0x25);
        draw_txt(g_memdc, g_fnt_sm, 724, 210, 60, 56, g_heading_up ? u"HDG" : u"N\x2191", g_heading_up ? 0x00FFFFFFu : 0x00242120u, 0x25);
        draw_txt(g_memdc, g_fnt_sm, 724, 274, 60, 56, u"GPS", g_follow ? 0x00FFFFFFu : 0x00242120u, 0x25);
        draw_txt(g_memdc, g_fnt_sm, 724, 338, 60, 56, u"PIN", g_pin_mode ? 0x00FFFFFFu : 0x00242120u, 0x25);

        /* Speed badge */
        char sp[12]; fmt_i_a(sp, g_speed_kmh);
        wchar_t spw[16]; a2w(spw, sp, 16);
        draw_txt(g_memdc, g_fnt_big, 24, 406, 64, 38, spw, 0x00242120u, 0x24);
        draw_txt(g_memdc, g_fnt_sm, 86, 418, 52, 22, u"km/h", 0x0068635Fu, 0x24);
        wchar_t sb[48]; wcpy(sb, g_gps_txt, 48);
        if (g_has_fix && g_sats > 0) {
            char sn[8]; fmt_i_a(sn, g_sats); wchar_t sw[8]; a2w(sw, sn, 8);
            wcat(sb, u" ", 48); wcat(sb, sw, 48); wcat(sb, u"s", 48);
        }
        draw_txt(g_memdc, g_fnt_sm, 24, 444, 114, 18, sb, g_has_fix ? 0x00589D0Fu : 0x00E8731Au, 0x24);

        if (g_dest_on) {
            wchar_t dn[36]; a2w(dn, g_dest_name, 36);
            draw_txt(g_memdc, g_fnt_mid, 174, 408, 342, 30, dn, 0x00242120u, 0x24);
            char ib[48]; ib[0] = 0; char n[12];
            fmt_i_a(n, g_route_dist_x10 / 10); cat_a(ib, n, 48); cat_a(ib, ".", 48);
            fmt_i_a(n, g_route_dist_x10 % 10); cat_a(ib, n, 48); cat_a(ib, " km  -  ", 48);
            fmt_i_a(n, g_route_dur_min); cat_a(ib, n, 48); cat_a(ib, " min", 48);
            if (g_pin_pending) scpy(ib, "Tap GO for road route", 48);
            else if (!g_route_ok) cat_a(ib, " (direct)", 48);
            wchar_t iw[52]; a2w(iw, ib, 52);
            draw_txt(g_memdc, g_fnt_sm, 174, 438, 342, 22, iw, g_pin_pending ? 0x000B82D9u : 0x0068635Fu, 0x24);
            if (g_pin_pending) {
                draw_txt(g_memdc, g_fnt_mid, 524, 410, 96, 50, u"GO", 0x00FFFFFFu, 0x25);
                draw_txt(g_memdc, g_fnt_sm, 628, 410, 76, 50, u"CLR", 0x00FFFFFFu, 0x25);
            } else {
                draw_txt(g_memdc, g_fnt_mid, 596, 410, 108, 50, u"STOP", 0x00FFFFFFu, 0x25);
            }
        } else if (!g_kvec_ok) {
            draw_txt(g_memdc, g_fnt_sm, 168, 408, 432, 54,
                     u"Missing \\MD\\KWID\\MAP\\map_5states.kvec", 0x000653B4u, 0x25);
        }
        draw_txt(g_memdc, g_fnt_sm, 720, 404, 64, 62, u"STOCK\nNAV", 0x0043403Cu, 0x05);
    }
    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(hdc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    switch (msg) {
    case 0x0014: return 1;
    case 0x000F: {
        PAINTSTRUCT ps; H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        paint_all(dc); F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps);
        g_dirty = 0; return 0;
    }
    case 0x0201: {
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        if (g_search_mode) {
            if (x >= 568 && x < 664 && y >= 28 && y < 76) {
                if (g_match_cnt > 0) select_place(g_match_idx[0]);
                else g_search_mode = 0;
                g_dirty = 1; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
            }
            if (x >= 674 && x < 760 && y >= 28 && y < 76) {
                g_search_mode = 0; g_dirty = 1; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
            }
            if (y >= 86 && y < 276) {
                int row = (y - 86) / 38;
                if (row >= 0 && row < g_match_cnt) select_place(g_match_idx[row]);
                g_dirty = 1; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
            }
            if (y >= 402 && y < 450 && x >= 532) {
                if (x < 594 && g_qlen < 18) { g_query[g_qlen++] = ' '; g_query[g_qlen] = 0; update_search(); }
                else if (x >= 600 && x < 670) { if (g_qlen > 0) g_query[--g_qlen] = 0; update_search(); }
                else if (x >= 676 && x < 762) {
                    if (g_match_cnt > 0) select_place(g_match_idx[0]);
                    else g_search_mode = 0;
                }
                g_dirty = 1; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
            }
            static const char *rows[3] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
            static const int rlens[3] = { 10, 9, 7 };
            for (int r = 0; r < 3; r++) {
                int kw = 64, gap = 6, total = rlens[r] * kw + (rlens[r] - 1) * gap;
                int sx = (r == 2) ? 40 : (SCR_W - total) / 2, sy = 290 + r * 56;
                if (y >= sy && y < sy + 48) {
                    for (int c = 0; c < rlens[r]; c++) {
                        int kx = sx + c * (kw + gap);
                        if (x >= kx && x < kx + kw && g_qlen < 18) {
                            g_query[g_qlen++] = rows[r][c]; g_query[g_qlen] = 0;
                            update_search(); g_dirty = 1;
                            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
                        }
                    }
                }
            }
            return 0;
        }
        /* Top bar: Search | HOME */
        if (y >= 10 && y < 68) {
            if (x >= 708) { g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0; }
            if (x >= 16 && x < 698) {
                g_search_mode = 1; g_pin_mode = 0; update_search();
                g_dirty = 1; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
            }
        }
        /* Right floating controls: +, -, HDG, GPS, PIN */
        if (x >= 720 && y >= 82 && y < 398) {
            int btn = (y - 82) / 64;
            if (btn == 0) { if (g_zidx < g_zoom_max) g_zidx++; }
            else if (btn == 1) { if (g_zidx > g_zoom_min) g_zidx--; }
            else if (btn == 2) g_heading_up = !g_heading_up;
            else if (btn == 3) { g_follow = 1; g_cam_lat = g_gps_lat; g_cam_lon = g_gps_lon; }
            else if (btn == 4) g_pin_mode = !g_pin_mode;
            g_dirty = 1; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
        }
        /* Bottom bar: GO / CLR / STOP / STOCK NAV */
        if (y >= 404) {
            if (x >= 720) {
                launch_stock_nav(); g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0;
            }
            if (g_dest_on && g_pin_pending) {
                if (x >= 524 && x < 620) { g_pin_pending = 0; compute_route(); auto_frame_route(); }
                else if (x >= 628 && x < 704) { g_pin_pending = 0; g_dest_on = 0; g_route_ok = 0; g_route_ncnt = 0; }
            } else if (g_dest_on && x >= 596 && x < 712) {
                g_dest_on = 0; g_route_ok = 0; g_route_ncnt = 0; g_is_snapped = 0;
            }
            g_dirty = 1; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
        }
        /* Drop a pin by tapping the map */
        if (g_pin_mode) {
            scr_to_ll(x, y, &g_dest_lat, &g_dest_lon);
            g_dest_on = 1; g_pin_pending = 1; g_pin_mode = 0;
            g_route_ok = 0; g_route_ncnt = 0; scpy(g_dest_name, "Dropped Pin", 32);
            g_dirty = 1; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
        }
        g_dragging = 1; g_did_drag = 0; g_last_x = x; g_last_y = y; F(iSetCapture, H(*)(H))(h);
        return 0;
    }
    case 0x0200:
        if (g_dragging) {
            int x = (short)(lp & 0xFFFF), y = (short)((lp >> 16) & 0xFFFF);
            int dx = x - g_last_x, dy = y - g_last_y;
            if (iabs(dx) > 4 || iabs(dy) > 4) {
                g_follow = 0; g_did_drag = 1;
                i32 nl, no; scr_to_ll(SCR_W / 2 - dx, MAP_CY - dy, &nl, &no);
                g_cam_lat = nl; g_cam_lon = no;
                g_last_x = x; g_last_y = y;
                g_dirty = 1; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            }
        }
        return 0;
    case 0x0202:
        if (g_dragging) {
            int x = (short)(lp & 0xFFFF), y = (short)((lp >> 16) & 0xFFFF);
            g_dragging = 0; F(iReleaseCapture, int(*)(void))();
            if (!g_did_drag && !g_search_mode && !g_pin_mode && y >= 68 && y < 404 && x < 720) {
                U now = F(iGetTickCount, U(*)(void))();
                if (g_last_tap_tick && (now - g_last_tap_tick) < 380u &&
                    iabs(x - g_last_tap_x) < 36 && iabs(y - g_last_tap_y) < 36) {
                    if (g_zidx < g_zoom_max) {
                        i32 nl, no; scr_to_ll(x, y, &nl, &no);
                        g_cam_lat = nl; g_cam_lon = no; g_follow = 0; g_zidx++;
                        g_dirty = 1; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
                    }
                    g_last_tap_tick = 0;
                } else { g_last_tap_tick = now; g_last_tap_x = x; g_last_tap_y = y; }
            }
        }
        return 0;
    case 0x0113: {
        /* Hard safety: yield immediately when reverse camera opens */
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_RVC_CLS, 0);
        int on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (on && !g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 0); g_hidden_rvc = 1; }
        else if (!on && g_hidden_rvc) {
            F(iShowWindow, int(*)(H, int))(h, 5);
            F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u);
            g_hidden_rvc = 0; g_dirty = 1;
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        }
        static int tick;
        if (!g_hidden_rvc && !g_dragging && !g_search_mode && ++tick >= 10) {
            tick = 0;
            if (poll_gps()) {
                if (g_dest_on && !g_pin_pending && g_route_ok) {
                    compute_turn_guidance(g_gps_lat, g_gps_lon);
                    /* Auto-reroute if car leaves the active route by > 300 m for 3 consecutive ticks */
                    U min_d = approx_dist_m(g_gps_lat, g_gps_lon, g_snapped_lat, g_snapped_lon);
                    if (min_d > 300u) {
                        if (++g_off_route_ticks >= 3) { compute_route(); g_off_route_ticks = 0; }
                    } else g_off_route_ticks = 0;
                }
                g_dirty = 1;
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            }
        }
        return 0;
    }
    case KWID_WM_CLOSE:
    case KWID_WM_DESTROY:
        g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0;
    }
    return F(iDefWindowProcW, int(*)(H, U, U, int))(h, msg, wp, lp);
}

__attribute__((section(".text.entry")))
int entry(H inst, H prev, const wchar_t *cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    memset(__bss_start, 0, (U)(__bss_end - __bss_start));

    /* Single-instance guard: bring existing MAP window to front if already running */
    H existing = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_CLS_MAP, 0);
    if (existing) {
        F(iShowWindow, int(*)(H, int))(existing, 5);
        F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(existing, 0, 0, 0, SCR_W, SCR_H, 0x40u);
        return 0;
    }

    g_kvec_h = (H)-1; g_zidx = 9; g_follow = 1; g_cache_clock = 1;
    g_gps_lat = g_cam_lat = 2914920; g_gps_lon = g_cam_lon = 7572170;
    wcpy(g_gps_txt, u"GPS init", 48);

    open_kvec_init();
    load_places_init();
    load_routing_init();
    update_search();

    H sdc = F(iGetDC, H(*)(H))(0);
    BMI bi; memset(&bi, 0, sizeof(bi));
    bi.size = 40; bi.w = SCR_W; bi.h = -SCR_H; bi.planes = 1; bi.bpp = 16; bi.comp = 3;
    bi.masks[0] = 0xF800; bi.masks[1] = 0x07E0; bi.masks[2] = 0x001F;
    g_bmp = F(iCreateDIBSection, H(*)(H, const BMI *, U, void **, H, U))(sdc, &bi, 0, (void **)&g_dib, 0, 0);
    g_memdc = F(iCreateCompatibleDC, H(*)(H))(sdc);
    F(iReleaseDC, int(*)(H, H))(0, sdc);
    if (!g_bmp || !g_dib || !g_memdc) return 2;
    F(iSelectObject, H(*)(H, H))(g_memdc, g_bmp);

    g_fnt_big = make_font(26, 700);
    g_fnt_mid = make_font(17, 700);
    g_fnt_sm  = make_font(13, 600);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = KWID_CLS_MAP;
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, KWID_CLS_MAP, u"KWID Map", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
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
    if (g_kvec_h != (H)-1) F(iCloseHandle, int(*)(H))(g_kvec_h);
    for (int i = 0; i < MAX_MCACHE; i++) if (g_mcache[i].data) k_free(g_mcache[i].data);
    for (int i = 0; i < MAX_DCACHE; i++) if (g_dcache[i].data) k_free(g_dcache[i].data);
    k_free(g_macro_dir); k_free(g_detail_dir);
    k_free(g_kplc_buf); k_free(g_krg_buf);
    k_free(g_ast_gen); k_free(g_ast_g); k_free(g_ast_from_n); k_free(g_ast_from_e);
    k_free(g_heap_n); k_free(g_heap_f);
    F(iDeleteObject, int(*)(H))(g_fnt_big);
    F(iDeleteObject, int(*)(H))(g_fnt_mid);
    F(iDeleteObject, int(*)(H))(g_fnt_sm);
    F(iDeleteDC, int(*)(H))(g_memdc);
    F(iDeleteObject, int(*)(H))(g_bmp);
    return 0;
}
#endif
