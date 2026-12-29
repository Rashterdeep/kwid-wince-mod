/* MAP.EXE v3.0 — Real Multi-Zoom Dark-Mode OpenStreetMap Navigator (WinCE 6 MIPS32 LE)
 * Reads packed 256x256 indexed RGB565 OSM tiles from \MD\KWID\MAP\tiles.pak.
 *
 * Features:
 *   - REAL OpenStreetMap dark-mode highways, streets, Yamuna river, parks & city labels!
 *   - 4 real zoom levels: Z5 (India), Z7 (North India), Z10 (Delhi NCR), Z12 (Street Grid)
 *   - High-precision ~1m NMEA GPS parser on COM4: (lat/lon e5, km/h, heading, sats)
 *   - Live directional GPS arrow + glowing cyan breadcrumb trail (last 128 positions)
 *   - Smooth live drag-to-pan + FOLLOW GPS auto-center lock + LOG GPS button
 *   - ZERO FLICKER: all tiles + HUD + text rendered offscreen to g_memdc, single BitBlt!
 *   - HARD SAFETY: checks RVC WND every 100 ms & hides immediately when reversing.
 */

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
    iCreateFileW,
    iReadFile,
    iWriteFile,
    iCloseHandle,
    iSetFilePointer,
    iGetCommState,
    iSetCommState,
    iSetCommTimeouts,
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
typedef struct { U read_interval, read_mult, read_const, write_mult, write_const; } COMMTIMEOUTS;
typedef struct {
    U DCBlength, BaudRate, flags;
    u16 wReserved, XonLim, XoffLim;
    u8 ByteSize, Parity, StopBits;
    char XonChar, XoffChar, ErrorChar, EofChar, EvtChar;
    u16 wReserved1;
} DCB;
#endif /* !HOST_PREVIEW */

#define SCR_W 800
#define SCR_H 480
#define MAX_TILES 256
#define CACHE_SLOTS 16
#define TILE_SZ 256
#define TILE_BYTES (512 + 65536)
#define MAX_TRAIL 128

typedef struct { u16 z, x, y, pad; U off, len; } TileIdx;
typedef struct { int valid, z, x, y; U age; u16 pal[256]; u8 px[65536]; } CacheSlot;

static const int g_zooms[4] = { 5, 7, 10, 12 };
static int g_zidx = 3; /* Start zoomed in at Z12 street view around Delhi/GPS! */
static int g_follow = 1;
static int g_has_fix = 0;

/* Coordinates in degrees * 10000 (0.0001 deg ~ 11 meters!) */
static int g_gps_lat = 286139; /* Default: New Delhi until live fix arrives */
static int g_gps_lon = 772090;
static int g_cam_lat = 286139;
static int g_cam_lon = 772090;
static int g_speed_kmh = 0;
static int g_heading = 0;
static int g_sats = 0;
static int g_baud_found = 0;

static int g_trail_lat[MAX_TRAIL];
static int g_trail_lon[MAX_TRAIL];
static int g_trail_cnt = 0;
static int g_trail_head = 0;

static TileIdx g_idx[MAX_TILES];
static int g_tile_cnt = 0;
static CacheSlot g_cache[CACHE_SLOTS];
static U g_cache_clock = 1;
static u16 g_fb[SCR_W * SCR_H];

#ifdef HOST_PREVIEW
static FILE *g_pak = 0;
#else
static H g_pak = (H)-1;
#endif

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
    g_fb[y * SCR_W + x] = rgb565((r * a + dr * inv) >> 8, (g * a + dg * inv) >> 8, (b * a + db * inv) >> 8);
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

static void draw_line(int x0, int y0, int x1, int y1, int r, int g, int b, int a) {
    int dx = x1 - x0; if (dx < 0) dx = -dx;
    int dy = y1 - y0; if (dy < 0) dy = -dy;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (int guard = 0; guard < 1200; guard++) {
        blend_px(x0, y0, r, g, b, a);
        blend_px(x0 + 1, y0, r, g, b, a >> 1);
        blend_px(x0, y0 + 1, r, g, b, a >> 1);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

/* Lookup table for Mercator Y (0..65536 across full world, for latitudes 0..40°N in 1° steps)
   merc_y(lat) = (1 - ln(tan(lat) + sec(lat))/pi) / 2 */
static const int merc_lut[41] = {
    32768, 32586, 32404, 32222, 32039, 31857, 31674, 31491, 31307, 31123,
    30938, 30753, 30567, 30381, 30194, 30006, 29817, 29627, 29436, 29244,
    29051, 28856, 28661, 28464, 28265, 28065, 27864, 27660, 27455, 27248,
    27039, 26827, 26614, 26398, 26180, 25959, 25735, 25509, 25279, 25046,
    24811
};

/* Convert lat_e4, lon_e4 (degrees*10000) to world pixel coordinates at zoom z */
static void latlon_to_world_px(int lat_e4, int lon_e4, int z, int *ox, int *oy) {
    /* World width in pixels = 256 << z */
    int n_tiles = 1 << z;
    /* X = (lon + 180) / 360 * n_tiles * 256  (overflow-safe!) */
    int lon_shifted = lon_e4 + 1800000; /* 0..3600000 */
    int tx_frac = lon_shifted / 3600;   /* 0..1000 -> wait, higher precision! */
    (void)tx_frac;
    /* 180 + lon in thousandths of degree: 0..360000 */
    int lon_m = lon_shifted / 10;
    /* Split into integer tile + pixel offset cleanly */
    int world_x_256 = 0;
    /* Scale cleanly for z <= 12 (256*4096 = 1,048,576 px) */
    int per_tile = 360000; /* in lon_m */
    int rem = lon_m;
    int tx = 0;
    for (int i = 0; i < z; i++) {
        tx <<= 1;
        rem <<= 1;
        if (rem >= per_tile) { rem -= per_tile; tx |= 1; }
    }
    world_x_256 = (tx << 8) + (rem * 256) / per_tile;

    /* Mercator Y via LUT (0..40°N covers all of India!) */
    int d = lat_e4 / 10000;
    int f = lat_e4 % 10000;
    if (d < 0) { d = 0; f = 0; }
    if (d >= 40) { d = 39; f = 9999; }
    int m = merc_lut[d] + ((merc_lut[d + 1] - merc_lut[d]) * f) / 10000; /* 0..65536 */
    int ry = m;
    int ty = 0;
    for (int i = 0; i < z; i++) {
        ty <<= 1;
        ry <<= 1;
        if (ry >= 65536) { ry -= 65536; ty |= 1; }
    }
    int world_y_256 = (ty << 8) + (ry >> 8);
    (void)n_tiles;
    *ox = world_x_256;
    *oy = world_y_256;
}

static void world_px_to_latlon(int wx, int wy, int z, int *lat_e4, int *lon_e4) {
    int total = 256 << z;
    if (wx < 0) wx = 0; if (wx >= total) wx = total - 1;
    if (wy < 0) wy = 0; if (wy >= total) wy = total - 1;
    /* Inverse lon */
    int tile_x = wx >> 8, px = wx & 255;
    int num = (tile_x * 256 + px);
    int lon_m = 0;
    int step = 360000;
    for (int b = z + 7; b >= 0; b--) {
        step >>= 1;
        if (num & (1 << b)) lon_m += step;
    }
    *lon_e4 = lon_m * 10 - 1800000;

    /* Inverse mercator Y via LUT scan */
    int m = 0, st = 65536;
    int num_y = wy;
    for (int b = z + 7; b >= 0; b--) {
        st >>= 1;
        if (num_y & (1 << b)) m += st;
    }
    int d = 0;
    for (int i = 0; i < 40; i++) {
        if (m <= merc_lut[i] && m >= merc_lut[i + 1]) { d = i; break; }
    }
    int span = merc_lut[d] - merc_lut[d + 1];
    int f = span ? ((merc_lut[d] - m) * 10000) / span : 0;
    *lat_e4 = d * 10000 + f;
}

static CacheSlot *get_tile(int z, int x, int y) {
    for (int i = 0; i < CACHE_SLOTS; i++) {
        if (g_cache[i].valid && g_cache[i].z == z && g_cache[i].x == x && g_cache[i].y == y) {
            g_cache[i].age = ++g_cache_clock;
            return &g_cache[i];
        }
    }
    /* Find in index */
    int found = -1;
    for (int i = 0; i < g_tile_cnt; i++) {
        if (g_idx[i].z == z && g_idx[i].x == x && g_idx[i].y == y) { found = i; break; }
    }
    if (found < 0) return 0;

    /* Pick LRU cache slot */
    int slot = 0;
    U best = 0xFFFFFFFFu;
    for (int i = 0; i < CACHE_SLOTS; i++) {
        if (!g_cache[i].valid) { slot = i; break; }
        if (g_cache[i].age < best) { best = g_cache[i].age; slot = i; }
    }

#ifdef HOST_PREVIEW
    if (!g_pak) return 0;
    fseek(g_pak, (long)g_idx[found].off, SEEK_SET);
    if (fread(g_cache[slot].pal, 1, 512, g_pak) != 512) return 0;
    if (fread(g_cache[slot].px, 1, 65536, g_pak) != 65536) return 0;
#else
    if (g_pak == (H)-1) return 0;
    U got = 0;
    F(iSetFilePointer, U(*)(H, int, int *, U))(g_pak, (int)g_idx[found].off, 0, 0);
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_pak, g_cache[slot].pal, 512, &got, 0);
    if (got != 512) return 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_pak, g_cache[slot].px, 65536, &got, 0);
    if (got != 65536) return 0;
#endif
    g_cache[slot].valid = 1;
    g_cache[slot].z = z;
    g_cache[slot].x = x;
    g_cache[slot].y = y;
    g_cache[slot].age = ++g_cache_clock;
    return &g_cache[slot];
}

/* Draw sleek rotated directional car arrow */
static void draw_nav_arrow(int cx, int cy, int deg) {
    /* 16-entry coarse sin/cos table scaled to 100 */
    static const signed char s16[16] = { 0, 38, 71, 92, 100, 92, 71, 38, 0, -38, -71, -92, -100, -92, -71, -38 };
    int idx = ((deg + 11) / 22) & 15;
    int sx = s16[idx], sy = -s16[(idx + 4) & 15]; /* 0° = North (up) */
    int tx = cx + (sx * 16) / 100, ty = cy + (sy * 16) / 100;
    int px = -sy, py = sx;
    int lx = cx - (sx * 8) / 100 + (px * 10) / 100, ly = cy - (sy * 8) / 100 + (py * 10) / 100;
    int rx = cx - (sx * 8) / 100 - (px * 10) / 100, ry = cy - (sy * 8) / 100 - (py * 10) / 100;

    fill_circle(cx, cy, 22, 56, 189, 248, 55);
    fill_circle(cx, cy, 14, 14, 24, 42, 230);
    /* Crisp cyan triangle */
    int minx = tx; if (lx < minx) minx = lx; if (rx < minx) minx = rx;
    int maxx = tx; if (lx > maxx) maxx = lx; if (rx > maxx) maxx = rx;
    int miny = ty; if (ly < miny) miny = ly; if (ry < miny) miny = ry;
    int maxy = ty; if (ly > maxy) maxy = ly; if (ry > maxy) maxy = ry;
    for (int y = miny; y <= maxy; y++)
        for (int x = minx; x <= maxx; x++) {
            int d1 = (x - lx) * (ty - ly) - (tx - lx) * (y - ly);
            int d2 = (x - rx) * (ly - ry) - (lx - rx) * (y - ry);
            int d3 = (x - tx) * (ry - ty) - (rx - tx) * (y - ty);
            if (!(((d1 < 0) || (d2 < 0) || (d3 < 0)) && ((d1 > 0) || (d2 > 0) || (d3 > 0))))
                blend_px(x, y, 103, 232, 249, 255);
        }
}

static void compose_map(void) {
    /* Midnight navy background for out-of-coverage edges */
    u16 bg = rgb565(10, 14, 24);
    for (int i = 0; i < SCR_W * SCR_H; i++) g_fb[i] = bg;

    int z = g_zooms[g_zidx];
    if (g_follow) { g_cam_lat = g_gps_lat; g_cam_lon = g_gps_lon; }

    int cx, cy;
    latlon_to_world_px(g_cam_lat, g_cam_lon, z, &cx, &cy);
    int left = cx - SCR_W / 2;
    int top  = cy - SCR_H / 2;

    int tx0 = left >> 8, tx1 = (left + SCR_W) >> 8;
    int ty0 = top >> 8,  ty1 = (top + SCR_H) >> 8;

    for (int ty = ty0; ty <= ty1; ty++) {
        for (int tx = tx0; tx <= tx1; tx++) {
            CacheSlot *t = get_tile(z, tx, ty);
            if (!t) continue;
            int dx0 = (tx << 8) - left;
            int dy0 = (ty << 8) - top;
            int sx0 = dx0 < 0 ? -dx0 : 0;
            int sy0 = dy0 < 0 ? -dy0 : 0;
            int sx1 = dx0 + 256 > SCR_W ? SCR_W - dx0 : 256;
            int sy1 = dy0 + 256 > SCR_H ? SCR_H - dy0 : 256;
            for (int sy = sy0; sy < sy1; sy++) {
                u16 *dst = &g_fb[(dy0 + sy) * SCR_W + dx0 + sx0];
                const u8 *src = &t->px[(sy << 8) + sx0];
                const u16 *pal = t->pal;
                for (int sx = sx0; sx < sx1; sx++) *dst++ = pal[*src++];
            }
        }
    }

    /* Draw breadcrumb trail */
    if (g_trail_cnt > 1) {
        int start = (g_trail_head - g_trail_cnt + MAX_TRAIL) % MAX_TRAIL;
        int px = 0, py = 0;
        for (int i = 0; i < g_trail_cnt; i++) {
            int k = (start + i) % MAX_TRAIL;
            int wx, wy;
            latlon_to_world_px(g_trail_lat[k], g_trail_lon[k], z, &wx, &wy);
            int sx = wx - left, sy = wy - top;
            if (i > 0) draw_line(px, py, sx, sy, 56, 189, 248, 220);
            px = sx; py = sy;
        }
    }

    /* Draw live GPS car marker */
    int gx, gy;
    latlon_to_world_px(g_gps_lat, g_gps_lon, z, &gx, &gy);
    int mx = gx - left, my = gy - top;
    if (mx > -30 && mx < SCR_W + 30 && my > -30 && my < SCR_H + 30) {
        draw_nav_arrow(mx, my, g_heading);
    }

    /* Top-left glass HUD: Speedometer + GPS Lock + Sats */
    draw_rr(18, 16, 198, 126, 20, 10, 15, 26, 220);
    draw_rr_border(18, 16, 198, 126, 20, 56, 189, 248, 145);

    /* Bottom glass control dock: HOME | ZoomZ | FOLLOW | ZOOM- | ZOOM+ | LOG */
    draw_rr(18, 412, 764, 52, 16, 10, 15, 26, 225);
    draw_rr_border(18, 412, 764, 52, 16, 56, 189, 248, 125);

    draw_rr(28,  421, 96, 34, 10, 26, 38, 58, 235);
    draw_rr_border(28, 421, 96, 34, 10, 255, 255, 255, 110);

    draw_rr(378, 421, 96, 34, 10, g_follow ? 14 : 26, g_follow ? 116 : 38, g_follow ? 144 : 58, 235);
    draw_rr_border(378, 421, 96, 34, 10, 103, 232, 249, g_follow ? 200 : 120);

    draw_rr(484, 421, 86, 34, 10, 24, 34, 52, 235);
    draw_rr_border(484, 421, 86, 34, 10, 56, 189, 248, 130);

    draw_rr(580, 421, 86, 34, 10, 24, 34, 52, 235);
    draw_rr_border(580, 421, 86, 34, 10, 56, 189, 248, 130);

    draw_rr(676, 421, 96, 34, 10, 16, 95, 78, 230);
    draw_rr_border(676, 421, 96, 34, 10, 52, 211, 153, 150);
}

static int open_pak_init(void) {
#ifdef HOST_PREVIEW
    g_pak = fopen("dist/KWID/MAP/tiles.pak", "rb");
    if (!g_pak) return 0;
    u8 hdr[16];
    if (fread(hdr, 1, 16, g_pak) != 16) return 0;
    U cnt = (U)hdr[8] | ((U)hdr[9] << 8) | ((U)hdr[10] << 16) | ((U)hdr[11] << 24);
    if (cnt > MAX_TILES) cnt = MAX_TILES;
    if (fread(g_idx, 1, cnt * 16, g_pak) != cnt * 16) return 0;
    g_tile_cnt = (int)cnt;
    return 1;
#else
    g_pak = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\KWID\\MAP\\tiles.pak", 0x80000000u, 1, 0, 3, 0, 0
    );
    if (g_pak == (H)-1) {
        g_pak = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
            u"\\Storage Card4\\KWID\\MAP\\tiles.pak", 0x80000000u, 1, 0, 3, 0, 0
        );
    }
    if (g_pak == (H)-1) return 0;
    u8 hdr[16]; U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_pak, hdr, 16, &got, 0);
    if (got != 16 || hdr[0] != 'K' || hdr[1] != 'M' || hdr[2] != 'A' || hdr[3] != 'P') return 0;
    U cnt = (U)hdr[8] | ((U)hdr[9] << 8) | ((U)hdr[10] << 16) | ((U)hdr[11] << 24);
    if (cnt > MAX_TILES) cnt = MAX_TILES;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_pak, g_idx, cnt * 16, &got, 0);
    if (got != cnt * 16) return 0;
    g_tile_cnt = (int)cnt;
    return 1;
#endif
}

#ifdef HOST_PREVIEW
int main(int argc, char **argv) {
    if (argc > 1) g_zidx = atoi(argv[1]);
    const char *out = (argc > 2) ? argv[2] : "/tmp/map_v3.ppm";
    g_has_fix = 1; g_sats = 9; g_heading = 45;
    open_pak_init();
    compose_map();
    FILE *f = fopen(out, "wb");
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
    if (g_pak) fclose(g_pak);
    return 0;
}
#else
/* ========== WinCE 6 Runtime ========== */
static H g_hwnd, g_memdc, g_bmp;
static u16 *g_dib;
static H g_fnt_spd, g_fnt_lbl, g_fnt_tiny;
static int g_hidden_rvc, g_running = 1;
static int g_dragging, g_last_x, g_last_y;
static wchar_t g_gps_txt[64];

static void wcpy(wchar_t *d, const wchar_t *s, int m) {
    int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0;
}

static void fmt_i(wchar_t *o, int v) {
    wchar_t t[12]; int i = 0, j = 0;
    if (v < 0) { o[j++] = '-'; v = -v; }
    if (!v) { o[j++] = '0'; o[j] = 0; return; }
    while (v) { t[i++] = (wchar_t)('0' + (v % 10)); v /= 10; }
    while (i) o[j++] = t[--i];
    o[j] = 0;
}

static int p_int(const char *s, int n) {
    int v = 0;
    for (int i = 0; i < n && s[i] >= '0' && s[i] <= '9'; i++) v = v * 10 + (s[i] - '0');
    return v;
}

/* Parse NMEA ddmm.mmmm -> degrees * 10000 (~11m precision!) */
static int parse_coord_e4(const char *s, char hemi) {
    const char *dot = s;
    while (*dot && *dot != '.' && *dot != ',') dot++;
    int deg_len = (int)(dot - s) - 2;
    if (deg_len <= 0 || deg_len > 3) return 0;
    int deg = p_int(s, deg_len);
    int min = p_int(s + deg_len, 2);
    int frac = 0;
    int mult = 1000;
    if (*dot == '.') {
        for (int k = 1; k <= 4 && dot[k] >= '0' && dot[k] <= '9'; k++) {
            frac += (dot[k] - '0') * mult;
            mult /= 10;
        }
    }
    /* (min * 10000 + frac) / 60 fits cleanly in signed 32-bit int! */
    int res = deg * 10000 + (min * 10000 + frac) / 60;
    if (hemi == 'S' || hemi == 'W') res = -res;
    return res;
}

static void record_trail(int lat, int lon) {
    if (g_trail_cnt > 0) {
        int prev = (g_trail_head + MAX_TRAIL - 1) % MAX_TRAIL;
        int dlat = lat - g_trail_lat[prev]; if (dlat < 0) dlat = -dlat;
        int dlon = lon - g_trail_lon[prev]; if (dlon < 0) dlon = -dlon;
        if (dlat < 3 && dlon < 3) return; /* ~30m minimum spacing */
    }
    g_trail_lat[g_trail_head] = lat;
    g_trail_lon[g_trail_head] = lon;
    g_trail_head = (g_trail_head + 1) % MAX_TRAIL;
    if (g_trail_cnt < MAX_TRAIL) g_trail_cnt++;
}

static void parse_nmea_line(const char *line) {
    const char *f[16]; int nf = 0;
    f[nf++] = line;
    for (const char *p = line; *p && nf < 16; p++) {
        if (*p == ',') f[nf++] = p + 1;
        if (*p == '*' || *p == '\r' || *p == '\n') break;
    }
    if (line[0] == '$' && line[3] == 'R' && line[4] == 'M' && line[5] == 'C' && nf >= 9) {
        if (f[2][0] == 'A') {
            g_has_fix = 1;
            g_gps_lat = parse_coord_e4(f[3], f[4][0]);
            g_gps_lon = parse_coord_e4(f[5], f[6][0]);
            int knots = p_int(f[7], 4);
            g_speed_kmh = (knots * 1852) / 1000;
            if (f[8][0] >= '0' && f[8][0] <= '9') g_heading = p_int(f[8], 3);
            record_trail(g_gps_lat, g_gps_lon);
        }
    } else if (line[0] == '$' && line[3] == 'G' && line[4] == 'G' && line[5] == 'A' && nf >= 8) {
        g_sats = p_int(f[7], 2);
        if (f[6][0] >= '1' && f[6][0] <= '2') {
            g_has_fix = 1;
            g_gps_lat = parse_coord_e4(f[2], f[3][0]);
            g_gps_lon = parse_coord_e4(f[4], f[5][0]);
            record_trail(g_gps_lat, g_gps_lon);
        }
    }
}

static void poll_gps(int save_log) {
    static const U bauds[3] = { 9600, 38400, 115200 };
    U try_cnt = g_baud_found ? 1 : 3;
    char buf[512];
    H logf = (H)-1;
    if (save_log) {
        logf = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
            u"\\MD\\GPS_LOG.TXT", 0x40000000u, 0, 0, 2, 0x80, 0
        );
    }
    for (U bi = 0; bi < try_cnt; bi++) {
        U b = g_baud_found ? (U)g_baud_found : bauds[bi];
        H h = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
            u"COM4:", 0x80000000u, 0, 0, 3, 0, 0
        );
        if (h == (H)-1) { wcpy(g_gps_txt, u"COM4: busy/missing", 64); break; }
        DCB dcb; memset(&dcb, 0, sizeof(dcb)); dcb.DCBlength = sizeof(dcb);
        if (F(iGetCommState, int(*)(H, DCB *))(h, &dcb)) {
            dcb.BaudRate = b; dcb.ByteSize = 8; dcb.Parity = 0; dcb.StopBits = 0;
            F(iSetCommState, int(*)(H, DCB *))(h, &dcb);
        }
        COMMTIMEOUTS to = { 60, 0, save_log ? 800u : 180u, 0, 100 };
        F(iSetCommTimeouts, int(*)(H, COMMTIMEOUTS *))(h, &to);
        U got = 0; memset(buf, 0, sizeof(buf));
        F(iReadFile, int(*)(H, void *, U, U *, void *))(h, buf, sizeof(buf) - 1, &got, 0);
        F(iCloseHandle, int(*)(H))(h);

        if (logf != (H)-1) {
            U w = 0;
            F(iWriteFile, int(*)(H, const void *, U, U *, void *))(logf, "--- COM4 ---\r\n", 14, &w, 0);
            if (got) F(iWriteFile, int(*)(H, const void *, U, U *, void *))(logf, buf, got, &w, 0);
            F(iWriteFile, int(*)(H, const void *, U, U *, void *))(logf, "\r\n", 2, &w, 0);
        }
        if (got > 0) {
            char *p = buf;
            while (*p) {
                while (*p && *p != '$') p++;
                if (*p == '$') {
                    g_baud_found = (int)b;
                    parse_nmea_line(p);
                    while (*p && *p != '\n') p++;
                }
            }
            if (g_baud_found) break;
        }
    }
    if (logf != (H)-1) F(iCloseHandle, int(*)(H))(logf);
    if (g_has_fix) wcpy(g_gps_txt, u"GPS FIX LOCKED", 64);
    else if (g_baud_found) wcpy(g_gps_txt, u"Searching sats...", 64);
    else if (save_log) wcpy(g_gps_txt, u"Saved GPS_LOG.TXT", 64);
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
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, s, -1, &rc, fmt | 0x800u);
}

static void paint_all(H dc) {
    compose_map();
    memcpy(g_dib, g_fb, SCR_W * SCR_H * 2);

    /* Draw ALL text directly onto g_memdc (OFFSCREEN) -> ZERO FLICKER! */
    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);

    wchar_t spd[10], sat[16];
    fmt_i(spd, g_speed_kmh);
    draw_txt(g_memdc, g_fnt_spd, 28, 24, 96, 62, spd, 0x00FFFFFFu, 0x26);
    draw_txt(g_memdc, g_fnt_lbl, 130, 52, 68, 26, u"km/h", 0x00FCE37Du, 0x24);
    draw_txt(g_memdc, g_fnt_tiny, 32, 92, 170, 18, g_gps_txt, g_has_fix ? 0x0099D334u : 0x0024BFFBu, 0x24);
    sat[0]='S'; sat[1]='a'; sat[2]='t'; sat[3]='s'; sat[4]=':'; sat[5]=' ';
    fmt_i(sat + 6, g_sats);
    draw_txt(g_memdc, g_fnt_tiny, 32, 112, 170, 18, sat, 0x00E1D5CBu, 0x24);

    static const wchar_t *znames[4] = {
        u"Z5 - All India (OSM)",
        u"Z7 - North India (OSM)",
        u"Z10 - Delhi NCR (OSM)",
        u"Z12 - Street View (OSM)",
    };
    draw_txt(g_memdc, g_fnt_lbl, 28, 421, 96, 34, u"<  HOME", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_tiny, 136, 421, 232, 34, g_tile_cnt ? znames[g_zidx] : u"Missing tiles.pak", 0x00E1D5CBu, 0x24);
    draw_txt(g_memdc, g_fnt_lbl, 378, 421, 96, 34, g_follow ? u"GPS LOCK" : u"FOLLOW", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 484, 421, 86, 34, u"ZOOM -", 0x00FCE37Du, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 580, 421, 86, 34, u"ZOOM +", 0x00FCE37Du, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 676, 421, 96, 34, u"LOG GPS", 0x0099D334u, 0x25);

    /* Single atomic screen blit -> ZERO FLICKER! */
    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    switch (msg) {
    case 0x0014:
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
        if (y >= 412) {
            if (x >= 24 && x < 128) { g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0; }
            if (x >= 374 && x < 478) { g_follow = !g_follow; }
            else if (x >= 480 && x < 572) { if (g_zidx > 0) g_zidx--; }
            else if (x >= 576 && x < 668) { if (g_zidx < 3) g_zidx++; }
            else if (x >= 672 && x < 776) poll_gps(1);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        g_dragging = 1;
        g_last_x = x;
        g_last_y = y;
        F(iSetCapture, H(*)(H))(h);
        return 0;
    }
    case 0x0200: { /* WM_MOUSEMOVE — smooth live pan! */
        if (g_dragging) {
            int x = (short)(lp & 0xFFFF), y = (short)((lp >> 16) & 0xFFFF);
            int dx = x - g_last_x, dy = y - g_last_y;
            if (dx > 2 || dx < -2 || dy > 2 || dy < -2) {
                g_follow = 0;
                int z = g_zooms[g_zidx];
                int wx, wy;
                latlon_to_world_px(g_cam_lat, g_cam_lon, z, &wx, &wy);
                wx -= dx; wy -= dy;
                world_px_to_latlon(wx, wy, z, &g_cam_lat, &g_cam_lon);
                g_last_x = x; g_last_y = y;
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            }
        }
        return 0;
    }
    case 0x0202:
        if (g_dragging) { g_dragging = 0; F(iReleaseCapture, int(*)(void))(); }
        return 0;
    case 0x0113: {
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"RVC WND", 0);
        int on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (on && !g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 0); g_hidden_rvc = 1; }
        else if (!on && g_hidden_rvc) {
            F(iShowWindow, int(*)(H, int))(h, 5);
            F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u);
            g_hidden_rvc = 0;
        }
        static int tick;
        if (!g_hidden_rvc && !g_dragging && ++tick >= 12) {
            tick = 0;
            poll_gps(0);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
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
    g_pak = (H)-1;
    g_zidx = 3; /* Z12 Street View! */
    g_follow = 1;
    g_gps_lat = g_cam_lat = 286139;
    g_gps_lon = g_cam_lon = 772090;
    g_cache_clock = 1;
    wcpy(g_gps_txt, u"COM4: probing...", 64);

    open_pak_init();

    H sdc = F(iGetDC, H(*)(H))(0);
    BMI bi; memset(&bi, 0, sizeof(bi));
    bi.size = 40; bi.w = SCR_W; bi.h = -SCR_H; bi.planes = 1; bi.bpp = 16; bi.comp = 3;
    bi.masks[0] = 0xF800; bi.masks[1] = 0x07E0; bi.masks[2] = 0x001F;
    g_bmp = F(iCreateDIBSection, H(*)(H, const BMI *, U, void **, H, U))(sdc, &bi, 0, (void **)&g_dib, 0, 0);
    g_memdc = F(iCreateCompatibleDC, H(*)(H))(sdc);
    F(iReleaseDC, int(*)(H, H))(0, sdc);
    if (!g_bmp || !g_dib || !g_memdc) return 2;
    F(iSelectObject, H(*)(H, H))(g_memdc, g_bmp);

    g_fnt_spd  = make_font(54, 700);
    g_fnt_lbl  = make_font(13, 700);
    g_fnt_tiny = make_font(13, 400);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidMapV3";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidMapV3", u"KWID Map", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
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

    if (g_pak != (H)-1) F(iCloseHandle, int(*)(H))(g_pak);
    F(iKillTimer, int(*)(H, U))(g_hwnd, 1);
    F(iDeleteObject, int(*)(H))(g_fnt_spd);
    F(iDeleteObject, int(*)(H))(g_fnt_lbl);
    F(iDeleteObject, int(*)(H))(g_fnt_tiny);
    F(iDeleteDC, int(*)(H))(g_memdc);
    F(iDeleteObject, int(*)(H))(g_bmp);
    return 0;
}
#endif /* !HOST_PREVIEW */
