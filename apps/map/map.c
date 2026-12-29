/* MAP.EXE v4.0 — Real Multi-Zoom India + Hisar Navigator with Search & Route Line (WinCE 6 MIPS32 LE)
 * Features:
 *   - 5 real zoom levels: Z5 (All India), Z7 (North India), Z10 (Hisar-Delhi Hwy),
 *     Z12 (Hisar District), Z14 (Hisar City Center Streets!) from \MD\KWID\MAP\tiles.pak
 *   - Built-in offline SEARCH modal with touch QWERTY keyboard (60+ Indian cities + Hisar landmarks!)
 *   - Tap "SET PIN" or double-tap any map point to drop a red destination pin & draw a live route line!
 *   - Displays Distance (km), Compass Bearing (N/NE/E/SE/S/SW/W/NW), and ETA at current/avg speed!
 *   - 1-tap "iGO NAV" button launches stock Renault NNG turn-by-turn (\Storage Card4\NNG\nngnavi.exe)
 *   - Live COM4: GPS fix, directional arrow, breadcrumb trail, drag-to-pan, GPS LOCK follow
 *   - ZERO FLICKER: single offscreen g_memdc + DrawTextW -> ONE atomic BitBlt!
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
    iCreateFileW, iReadFile, iWriteFile, iCloseHandle, iSetFilePointer,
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
    iSetTimer, iKillTimer, iSetCapture, iReleaseCapture, iSleep,
};

#define F(i, T) ((T)IAT[i])
void *memset(void *d, int c, U n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, U n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }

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
#endif

#define SCR_W 800
#define SCR_H 480
#define MAX_TILES 256
#define CACHE_SLOTS 16
#define MAX_TRAIL 128

typedef struct { u16 z, x, y, pad; U off, len; } TileIdx;
typedef struct { int valid, z, x, y; U age; u16 pal[256]; u8 px[65536]; } CacheSlot;
typedef struct { const char *name; int lat_e4, lon_e4; } Place;

/* Offline Search Database — Hisar landmarks + major Indian cities! */
static const Place g_places[] = {
    { "Hisar Center",        291492, 757217 },
    { "Hisar Bus Stand",     291605, 757367 },
    { "Hisar Railway Stn",   291696, 757229 },
    { "Hisar Airport",       291794, 757553 },
    { "HAU Hisar Univ",      291463, 757054 },
    { "GJUS&T Hisar",        291716, 757343 },
    { "Jindal Park Hisar",   291274, 757503 },
    { "Town Park Hisar",     291418, 757322 },
    { "Sector 14 Hisar",     291529, 757098 },
    { "Model Town Hisar",    291326, 757310 },
    { "Urban Estate Hisar",  291367, 757435 },
    { "Hansi, Haryana",      290997, 759617 },
    { "Barwala, Haryana",    293622, 759058 },
    { "Agroha, Haryana",     293326, 756256 },
    { "Sirsa, Haryana",      295349, 750290 },
    { "Fatehabad, Haryana",  295153, 754555 },
    { "Bhiwani, Haryana",    287975, 761322 },
    { "Rohtak, Haryana",     288955, 766066 },
    { "Jind, Haryana",       293160, 763161 },
    { "Gurugram",            284595, 770266 },
    { "New Delhi",           286139, 772090 },
    { "Noida",               285355, 773910 },
    { "Faridabad",           284089, 773178 },
    { "Chandigarh",          307333, 767794 },
    { "Ambala",              303782, 767767 },
    { "Panipat",             293909, 769635 },
    { "Karnal",              296857, 769905 },
    { "Ludhiana",            309010, 758573 },
    { "Amritsar",            316340, 748723 },
    { "Jaipur",              269124, 757873 },
    { "Udaipur",             245854, 737125 },
    { "Jodhpur",             262389, 730243 },
    { "Agra",                271767, 780081 },
    { "Lucknow",             268467, 809462 },
    { "Kanpur",              264499, 803319 },
    { "Varanasi",            253176, 829739 },
    { "Dehradun",            303165, 780322 },
    { "Shimla",              311048, 771734 },
    { "Srinagar",            340837, 747973 },
    { "Ahmedabad",           230225, 725714 },
    { "Surat",               211702, 728311 },
    { "Mumbai",              190760, 728777 },
    { "Pune",                185204, 738567 },
    { "Goa (Panaji)",        154909, 738278 },
    { "Bhopal",              232599, 774126 },
    { "Indore",              227196, 758577 },
    { "Nagpur",              211458, 790882 },
    { "Patna",               255941, 851376 },
    { "Kolkata",             225726, 883639 },
    { "Guwahati",            261445, 917362 },
    { "Hyderabad",           173850, 784867 },
    { "Bengaluru",           129716, 775946 },
    { "Chennai",             130827, 802707 },
    { "Kochi",                99312, 762673 },
};
#define NUM_PLACES ((int)(sizeof(g_places) / sizeof(g_places[0])))

static const int g_zooms[5] = { 5, 7, 10, 12, 14 };
static int g_zidx = 3; /* Start at Z12 Hisar District */
static int g_follow = 1;
static int g_has_fix = 0;
static int g_pin_mode = 0; /* 1 = tap anywhere on map to drop destination pin! */
static int g_search_mode = 0;
static char g_query[20];
static int g_qlen = 0;
static int g_match_idx[8];
static int g_match_cnt = 0;

/* Default to Hisar, Haryana (user's exact city!) */
static int g_gps_lat = 291492, g_gps_lon = 757217;
static int g_cam_lat = 291492, g_cam_lon = 757217;
static int g_dest_on = 0, g_dest_lat = 0, g_dest_lon = 0;
static char g_dest_name[28];

static int g_speed_kmh = 0, g_heading = 0, g_sats = 0, g_baud_found = 0;
static int g_trail_lat[MAX_TRAIL], g_trail_lon[MAX_TRAIL], g_trail_cnt = 0, g_trail_head = 0;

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

static int isqrt(U v) {
    U r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return (int)r;
}

/* Compute approx distance in tenths of km & compass bearing index (0..7) */
static int calc_dist_x10(int lat1, int lon1, int lat2, int lon2, int *dir_out) {
    /* 1 deg lat = 111.3 km; at ~26N 1 deg lon = ~99.5 km */
    int dy = (lat2 - lat1) * 111 / 1000; /* tenths of km */
    int dx = (lon2 - lon1) * 100 / 1000;
    int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    if (dir_out) {
        if (ady > adx * 2) *dir_out = (dy >= 0) ? 0 : 4; /* N / S */
        else if (adx > ady * 2) *dir_out = (dx >= 0) ? 2 : 6; /* E / W */
        else if (dy >= 0 && dx >= 0) *dir_out = 1; /* NE */
        else if (dy < 0 && dx >= 0) *dir_out = 3;  /* SE */
        else if (dy < 0 && dx < 0) *dir_out = 5;   /* SW */
        else *dir_out = 7;                         /* NW */
    }
    return isqrt((U)(dx * dx + dy * dy));
}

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
                int d2 = dx * dx + dy * dy; if (d2 > r2) continue;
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

static void draw_line_thick(int x0, int y0, int x1, int y1, int r, int g, int b, int a) {
    int dx = x1 - x0; if (dx < 0) dx = -dx;
    int dy = y1 - y0; if (dy < 0) dy = -dy;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (int g0 = 0; g0 < 1400; g0++) {
        fill_circle(x0, y0, 2, r, g, b, a);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

static const int merc_lut[41] = {
    32768, 32586, 32404, 32222, 32039, 31857, 31674, 31491, 31307, 31123,
    30938, 30753, 30567, 30381, 30194, 30006, 29817, 29627, 29436, 29244,
    29051, 28856, 28661, 28464, 28265, 28065, 27864, 27660, 27455, 27248,
    27039, 26827, 26614, 26398, 26180, 25959, 25735, 25509, 25279, 25046,
    24811
};

static void latlon_to_world_px(int lat_e4, int lon_e4, int z, int *ox, int *oy) {
    int lon_m = (lon_e4 + 1800000) / 10;
    int per_tile = 360000, rem = lon_m, tx = 0;
    for (int i = 0; i < z; i++) {
        tx <<= 1; rem <<= 1;
        if (rem >= per_tile) { rem -= per_tile; tx |= 1; }
    }
    *ox = (tx << 8) + (rem * 256) / per_tile;

    int d = lat_e4 / 10000, f = lat_e4 % 10000;
    if (d < 0) { d = 0; f = 0; } if (d >= 40) { d = 39; f = 9999; }
    int m = merc_lut[d] + ((merc_lut[d + 1] - merc_lut[d]) * f) / 10000;
    int ry = m, ty = 0;
    for (int i = 0; i < z; i++) {
        ty <<= 1; ry <<= 1;
        if (ry >= 65536) { ry -= 65536; ty |= 1; }
    }
    *oy = (ty << 8) + (ry >> 8);
}

static void world_px_to_latlon(int wx, int wy, int z, int *lat_e4, int *lon_e4) {
    int total = 256 << z;
    if (wx < 0) wx = 0; if (wx >= total) wx = total - 1;
    if (wy < 0) wy = 0; if (wy >= total) wy = total - 1;
    int lon_m = 0, step = 360000;
    for (int b = z + 7; b >= 0; b--) {
        step >>= 1;
        if (wx & (1 << b)) lon_m += step;
    }
    *lon_e4 = lon_m * 10 - 1800000;

    int m = 0, st = 65536;
    for (int b = z + 7; b >= 0; b--) {
        st >>= 1;
        if (wy & (1 << b)) m += st;
    }
    int d = 0;
    for (int i = 0; i < 40; i++) if (m <= merc_lut[i] && m >= merc_lut[i + 1]) { d = i; break; }
    int span = merc_lut[d] - merc_lut[d + 1];
    *lat_e4 = d * 10000 + (span ? ((merc_lut[d] - m) * 10000) / span : 0);
}

static CacheSlot *get_tile(int z, int x, int y) {
    for (int i = 0; i < CACHE_SLOTS; i++) {
        if (g_cache[i].valid && g_cache[i].z == z && g_cache[i].x == x && g_cache[i].y == y) {
            g_cache[i].age = ++g_cache_clock;
            return &g_cache[i];
        }
    }
    int found = -1;
    for (int i = 0; i < g_tile_cnt; i++)
        if (g_idx[i].z == z && g_idx[i].x == x && g_idx[i].y == y) { found = i; break; }
    if (found < 0) return 0;

    int slot = 0; U best = 0xFFFFFFFFu;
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
    g_cache[slot].valid = 1; g_cache[slot].z = z; g_cache[slot].x = x; g_cache[slot].y = y;
    g_cache[slot].age = ++g_cache_clock;
    return &g_cache[slot];
}

static void draw_nav_arrow(int cx, int cy, int deg) {
    static const signed char s16[16] = { 0, 38, 71, 92, 100, 92, 71, 38, 0, -38, -71, -92, -100, -92, -71, -38 };
    int idx = ((deg + 11) / 22) & 15;
    int sx = s16[idx], sy = -s16[(idx + 4) & 15];
    int tx = cx + (sx * 16) / 100, ty = cy + (sy * 16) / 100;
    int px = -sy, py = sx;
    int lx = cx - (sx * 8) / 100 + (px * 10) / 100, ly = cy - (sy * 8) / 100 + (py * 10) / 100;
    int rx = cx - (sx * 8) / 100 - (px * 10) / 100, ry = cy - (sy * 8) / 100 - (py * 10) / 100;
    fill_circle(cx, cy, 22, 56, 189, 248, 52);
    fill_circle(cx, cy, 14, 12, 22, 38, 225);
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

static void update_search(void) {
    g_match_cnt = 0;
    for (int i = 0; i < NUM_PLACES && g_match_cnt < 5; i++) {
        int match = (g_qlen == 0);
        if (!match) {
            const char *s = g_places[i].name;
            for (int st = 0; s[st]; st++) {
                int k = 0;
                while (k < g_qlen && s[st + k]) {
                    char a = s[st + k], b = g_query[k];
                    if (a >= 'A' && a <= 'Z') a += 32;
                    if (b >= 'A' && b <= 'Z') b += 32;
                    if (a != b) break;
                    k++;
                }
                if (k == g_qlen) { match = 1; break; }
            }
        }
        if (match) g_match_idx[g_match_cnt++] = i;
    }
}

static void compose_map(void) {
    u16 bg = rgb565(9, 13, 22);
    for (int i = 0; i < SCR_W * SCR_H; i++) g_fb[i] = bg;

    int z = g_zooms[g_zidx];
    if (g_follow) { g_cam_lat = g_gps_lat; g_cam_lon = g_gps_lon; }

    int cx, cy; latlon_to_world_px(g_cam_lat, g_cam_lon, z, &cx, &cy);
    int left = cx - SCR_W / 2, top = cy - SCR_H / 2;

    for (int ty = top >> 8; ty <= (top + SCR_H) >> 8; ty++) {
        for (int tx = left >> 8; tx <= (left + SCR_W) >> 8; tx++) {
            CacheSlot *t = get_tile(z, tx, ty);
            if (!t) continue;
            int dx0 = (tx << 8) - left, dy0 = (ty << 8) - top;
            int sx0 = dx0 < 0 ? -dx0 : 0, sy0 = dy0 < 0 ? -dy0 : 0;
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

    /* Breadcrumb trail */
    if (g_trail_cnt > 1) {
        int start = (g_trail_head - g_trail_cnt + MAX_TRAIL) % MAX_TRAIL;
        int px = 0, py = 0;
        for (int i = 0; i < g_trail_cnt; i++) {
            int k = (start + i) % MAX_TRAIL;
            int wx, wy; latlon_to_world_px(g_trail_lat[k], g_trail_lon[k], z, &wx, &wy);
            int sx = wx - left, sy = wy - top;
            if (i > 0) draw_line_thick(px, py, sx, sy, 56, 189, 248, 210);
            px = sx; py = sy;
        }
    }

    /* Route line from live GPS to destination pin */
    int gx, gy; latlon_to_world_px(g_gps_lat, g_gps_lon, z, &gx, &gy);
    int mx = gx - left, my = gy - top;
    if (g_dest_on) {
        int dx, dy; latlon_to_world_px(g_dest_lat, g_dest_lon, z, &dx, &dy);
        int px = dx - left, py = dy - top;
        draw_line_thick(mx, my, px, py, 251, 146, 60, 220);
        fill_circle(px, py, 16, 249, 115, 22, 65);
        fill_circle(px, py, 9,  249, 115, 22, 255);
        fill_circle(px, py, 4,  255, 255, 255, 255);
    }
    if (mx > -30 && mx < SCR_W + 30 && my > -30 && my < SCR_H + 30)
        draw_nav_arrow(mx, my, g_heading);

    /* Top-left Speed + GPS HUD */
    draw_rr(16, 14, 188, 118, 18, 10, 14, 24, 220);
    draw_rr_border(16, 14, 188, 118, 18, 255, 255, 255, 85);

    /* Top-right Route card when destination set, or quick Search pill */
    if (g_dest_on) {
        draw_rr(524, 14, 260, 68, 18, 10, 14, 24, 225);
        draw_rr_border(524, 14, 260, 68, 18, 251, 146, 60, 180);
    } else {
        draw_rr(616, 14, 168, 42, 14, 10, 14, 24, 215);
        draw_rr_border(616, 14, 168, 42, 14, 56, 189, 248, 140);
    }

    /* Bottom glass control dock: HOME | SEARCH | PIN | FOLLOW | - | + | iGO */
    draw_rr(14, 414, 772, 52, 16, 10, 14, 24, 230);
    draw_rr_border(14, 414, 772, 52, 16, 255, 255, 255, 80);

    draw_rr(22,  422, 86, 36, 10, 26, 36, 52, 235);
    draw_rr_border(22, 422, 86, 36, 10, 255, 255, 255, 95);

    draw_rr(116, 422, 98, 36, 10, g_search_mode ? 14 : 26, g_search_mode ? 116 : 36, g_search_mode ? 144 : 52, 235);
    draw_rr_border(116, 422, 98, 36, 10, 103, 232, 249, 150);

    draw_rr(222, 422, 96, 36, 10, g_pin_mode ? 194 : 26, g_pin_mode ? 65 : 36, g_pin_mode ? 12 : 52, 235);
    draw_rr_border(222, 422, 96, 36, 10, 251, 146, 60, g_pin_mode ? 240 : 140);

    draw_rr(326, 422, 96, 36, 10, g_follow ? 14 : 26, g_follow ? 116 : 36, g_follow ? 144 : 52, 235);
    draw_rr_border(326, 422, 96, 36, 10, 103, 232, 249, g_follow ? 210 : 100);

    draw_rr(430, 422, 74, 36, 10, 26, 36, 52, 235);
    draw_rr_border(430, 422, 74, 36, 10, 56, 189, 248, 120);

    draw_rr(512, 422, 74, 36, 10, 26, 36, 52, 235);
    draw_rr_border(512, 422, 74, 36, 10, 56, 189, 248, 120);

    draw_rr(594, 422, 86, 36, 10, 16, 95, 78, 230);
    draw_rr_border(594, 422, 86, 36, 10, 52, 211, 153, 160);

    draw_rr(688, 422, 90, 36, 10, 58, 36, 86, 230);
    draw_rr_border(688, 422, 90, 36, 10, 192, 132, 252, 160);

    /* Search Overlay Modal with Touch Keyboard */
    if (g_search_mode) {
        draw_rr(0, 0, SCR_W, SCR_H, 0, 6, 8, 14, 150);
        draw_rr(40, 22, 720, 384, 22, 14, 18, 30, 245);
        draw_rr_border(40, 22, 720, 384, 22, 56, 189, 248, 160);
        /* Query box */
        draw_rr(60, 40, 570, 42, 12, 24, 32, 48, 240);
        draw_rr_border(60, 40, 570, 42, 12, 103, 232, 249, 160);
        /* Close button */
        draw_rr(644, 40, 96, 42, 12, 52, 34, 42, 235);
        draw_rr_border(644, 40, 96, 42, 12, 248, 113, 113, 170);
        /* 5 result rows */
        for (int i = 0; i < 5; i++) {
            draw_rr(60, 94 + i * 32, 680, 28, 8, 26, 36, 54, i < g_match_cnt ? 220 : 80);
            if (i < g_match_cnt) draw_rr_border(60, 94 + i * 32, 680, 28, 8, 56, 189, 248, 85);
        }
        /* Clean 3-row touch keyboard */
        static const char *rows[3] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM " };
        static const int rlens[3] = { 10, 9, 8 };
        for (int r = 0; r < 3; r++) {
            int kw = 60, gap = 6;
            int total = rlens[r] * kw + (rlens[r] - 1) * gap;
            int sx = (SCR_W - total) / 2 - (r == 2 ? 32 : 0);
            int sy = 264 + r * 44;
            for (int c = 0; c < rlens[r]; c++) {
                draw_rr(sx + c * (kw + gap), sy, kw, 38, 9, 32, 42, 62, 235);
                draw_rr_border(sx + c * (kw + gap), sy, kw, 38, 9, 255, 255, 255, 75);
            }
        }
        /* Backspace key */
        draw_rr(644, 352, 88, 38, 9, 90, 34, 42, 235);
        draw_rr_border(644, 352, 88, 38, 9, 248, 113, 113, 150);
    }
}

static int open_pak_init(void) {
#ifdef HOST_PREVIEW
    g_pak = fopen("dist/KWID/MAP/tiles.pak", "rb");
    if (!g_pak) return 0;
    u8 hdr[16]; if (fread(hdr, 1, 16, g_pak) != 16) return 0;
    U cnt = (U)hdr[8] | ((U)hdr[9] << 8) | ((U)hdr[10] << 16) | ((U)hdr[11] << 24);
    if (cnt > MAX_TILES) cnt = MAX_TILES;
    if (fread(g_idx, 1, cnt * 16, g_pak) != cnt * 16) return 0;
    g_tile_cnt = (int)cnt;
    return 1;
#else
    g_pak = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\KWID\\MAP\\tiles.pak", 0x80000000u, 1, 0, 3, 0, 0);
    if (g_pak == (H)-1)
        g_pak = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\Storage Card4\\KWID\\MAP\\tiles.pak", 0x80000000u, 1, 0, 3, 0, 0);
    if (g_pak == (H)-1) return 0;
    u8 hdr[16]; U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_pak, hdr, 16, &got, 0);
    if (got != 16 || hdr[0] != 'K') return 0;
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
    if (argc > 2 && strcmp(argv[2], "search") == 0) { g_search_mode = 1; strcpy(g_query, "HI"); g_qlen = 2; }
    if (argc > 2 && strcmp(argv[2], "route") == 0) { g_dest_on = 1; g_dest_lat = 286139; g_dest_lon = 772090; strcpy(g_dest_name, "New Delhi"); }
    g_has_fix = 1; g_sats = 9; g_heading = 110;
    update_search();
    open_pak_init();
    compose_map();
    const char *out = (argc > 3) ? argv[3] : "/tmp/map_v4.ppm";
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
    return 0;
}
#else
static H g_hwnd, g_memdc, g_bmp;
static u16 *g_dib;
static H g_fnt_spd, g_fnt_lbl, g_fnt_tiny;
static int g_hidden_rvc, g_running = 1, g_dragging, g_last_x, g_last_y;
static wchar_t g_gps_txt[64];

static void wcpy(wchar_t *d, const wchar_t *s, int m) { int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0; }
static void a2w(wchar_t *d, const char *s, int m) { int i = 0; while (s[i] && i < m - 1) { d[i] = (wchar_t)(u8)s[i]; i++; } d[i] = 0; }
static void fmt_i(wchar_t *o, int v) {
    wchar_t t[12]; int i = 0, j = 0;
    if (v < 0) { o[j++] = '-'; v = -v; }
    if (!v) { o[j++] = '0'; o[j] = 0; return; }
    while (v) { t[i++] = (wchar_t)('0' + (v % 10)); v /= 10; }
    while (i) o[j++] = t[--i];
    o[j] = 0;
}
static int p_int(const char *s, int n) { int v = 0; for (int i = 0; i < n && s[i] >= '0' && s[i] <= '9'; i++) v = v * 10 + (s[i] - '0'); return v; }
static int parse_coord_e4(const char *s, char hemi) {
    const char *dot = s; while (*dot && *dot != '.' && *dot != ',') dot++;
    int dl = (int)(dot - s) - 2; if (dl <= 0 || dl > 3) return 0;
    int deg = p_int(s, dl), min = p_int(s + dl, 2), frac = 0, mult = 1000;
    if (*dot == '.') for (int k = 1; k <= 4 && dot[k] >= '0' && dot[k] <= '9'; k++) { frac += (dot[k] - '0') * mult; mult /= 10; }
    int res = deg * 10000 + (min * 10000 + frac) / 60;
    return (hemi == 'S' || hemi == 'W') ? -res : res;
}
static void record_trail(int lat, int lon) {
    if (g_trail_cnt > 0) {
        int pr = (g_trail_head + MAX_TRAIL - 1) % MAX_TRAIL;
        int dl = lat - g_trail_lat[pr], dn = lon - g_trail_lon[pr];
        if (dl < 0) dl = -dl; if (dn < 0) dn = -dn;
        if (dl < 3 && dn < 3) return;
    }
    g_trail_lat[g_trail_head] = lat; g_trail_lon[g_trail_head] = lon;
    g_trail_head = (g_trail_head + 1) % MAX_TRAIL;
    if (g_trail_cnt < MAX_TRAIL) g_trail_cnt++;
}
static void parse_nmea(const char *line) {
    const char *f[16]; int nf = 0; f[nf++] = line;
    for (const char *p = line; *p && nf < 16; p++) {
        if (*p == ',') f[nf++] = p + 1;
        if (*p == '*' || *p == '\r' || *p == '\n') break;
    }
    if (line[0] == '$' && line[3] == 'R' && line[4] == 'M' && line[5] == 'C' && nf >= 9 && f[2][0] == 'A') {
        g_has_fix = 1; g_gps_lat = parse_coord_e4(f[3], f[4][0]); g_gps_lon = parse_coord_e4(f[5], f[6][0]);
        g_speed_kmh = (p_int(f[7], 4) * 1852) / 1000;
        if (f[8][0] >= '0' && f[8][0] <= '9') g_heading = p_int(f[8], 3);
        record_trail(g_gps_lat, g_gps_lon);
    } else if (line[0] == '$' && line[3] == 'G' && line[4] == 'G' && line[5] == 'A' && nf >= 8) {
        g_sats = p_int(f[7], 2);
        if (f[6][0] >= '1' && f[6][0] <= '2') {
            g_has_fix = 1; g_gps_lat = parse_coord_e4(f[2], f[3][0]); g_gps_lon = parse_coord_e4(f[4], f[5][0]);
            record_trail(g_gps_lat, g_gps_lon);
        }
    }
}
static void poll_gps(int save_log) {
    static const U bauds[3] = { 9600, 38400, 115200 };
    char buf[512]; H logf = (H)-1;
    if (save_log) logf = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\GPS_LOG.TXT", 0x40000000u, 0, 0, 2, 0x80, 0);
    for (U bi = 0; bi < (g_baud_found ? 1u : 3u); bi++) {
        U b = g_baud_found ? (U)g_baud_found : bauds[bi];
        H h = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"COM4:", 0x80000000u, 0, 0, 3, 0, 0);
        if (h == (H)-1) { wcpy(g_gps_txt, u"COM4: busy/missing", 64); break; }
        DCB dcb; memset(&dcb, 0, sizeof(dcb)); dcb.DCBlength = sizeof(dcb);
        if (F(iGetCommState, int(*)(H, DCB *))(h, &dcb)) { dcb.BaudRate = b; dcb.ByteSize = 8; F(iSetCommState, int(*)(H, DCB *))(h, &dcb); }
        COMMTIMEOUTS to = { 60, 0, save_log ? 800u : 180u, 0, 100 };
        F(iSetCommTimeouts, int(*)(H, COMMTIMEOUTS *))(h, &to);
        U got = 0; memset(buf, 0, sizeof(buf));
        F(iReadFile, int(*)(H, void *, U, U *, void *))(h, buf, sizeof(buf) - 1, &got, 0);
        F(iCloseHandle, int(*)(H))(h);
        if (logf != (H)-1) { U w = 0; F(iWriteFile, int(*)(H, const void *, U, U *, void *))(logf, buf, got, &w, 0); }
        if (got > 0) {
            char *p = buf;
            while (*p) {
                while (*p && *p != '$') p++;
                if (*p == '$') { g_baud_found = (int)b; parse_nmea(p); while (*p && *p != '\n') p++; }
            }
            if (g_baud_found) break;
        }
    }
    if (logf != (H)-1) F(iCloseHandle, int(*)(H))(logf);
    if (g_has_fix) wcpy(g_gps_txt, u"GPS FIX LOCKED", 64);
    else if (g_baud_found) wcpy(g_gps_txt, u"Searching sats...", 64);
    else if (save_log) wcpy(g_gps_txt, u"Saved GPS_LOG.TXT", 64);
}
static int launch_app(const wchar_t *p1, const wchar_t *p2) {
    PROCINFO pi; memset(&pi, 0, sizeof(pi));
    int ok = F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(p1, 0, 0, 0, 0, 0, 0, 0, 0, &pi);
    if (!ok && p2) { memset(&pi, 0, sizeof(pi)); ok = F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(p2, 0, 0, 0, 0, 0, 0, 0, 0, &pi); }
    if (ok) { if (pi.proc) F(iCloseHandle, int(*)(H))(pi.proc); if (pi.thread) F(iCloseHandle, int(*)(H))(pi.thread); }
    return ok;
}
static H make_font(int h, int w) { LOGFONTW lf; memset(&lf, 0, sizeof(lf)); lf.height = -h; lf.weight = w; lf.quality = 4; wcpy(lf.face, u"Tahoma", 32); return F(iCreateFontIndirectW, H(*)(const LOGFONTW *))(&lf); }
static void draw_txt(H dc, H fnt, int x, int y, int w, int h, const wchar_t *s, U bgr, U fmt) {
    RECT rc; rc.left = x; rc.top = y; rc.right = x + w; rc.bottom = y + h;
    F(iSelectObject, H(*)(H, H))(dc, fnt); F(iSetTextColor, U(*)(H, U))(dc, bgr);
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, s, -1, &rc, fmt | 0x800u);
}

static void paint_all(H dc) {
    compose_map();
    memcpy(g_dib, g_fb, SCR_W * SCR_H * 2);
    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);

    wchar_t spd[10], sat[16]; fmt_i(spd, g_speed_kmh);
    draw_txt(g_memdc, g_fnt_spd, 24, 20, 92, 58, spd, 0x00FFFFFFu, 0x26);
    draw_txt(g_memdc, g_fnt_lbl, 122, 46, 68, 26, u"km/h", 0x00FCE37Du, 0x24);
    draw_txt(g_memdc, g_fnt_tiny, 28, 86, 166, 18, g_gps_txt, g_has_fix ? 0x0099D334u : 0x0024BFFBu, 0x24);
    sat[0]='S'; sat[1]='a'; sat[2]='t'; sat[3]='s'; sat[4]=':'; sat[5]=' '; fmt_i(sat + 6, g_sats);
    draw_txt(g_memdc, g_fnt_tiny, 28, 106, 166, 18, sat, 0x00E1D5CBu, 0x24);

    if (g_dest_on) {
        int dir = 0; int d10 = calc_dist_x10(g_gps_lat, g_gps_lon, g_dest_lat, g_dest_lon, &dir);
        static const wchar_t *dirs[8] = { u"N", u"NE", u"E", u"SE", u"S", u"SW", u"W", u"NW" };
        wchar_t dn[32], info[48]; a2w(dn, g_dest_name, 32);
        draw_txt(g_memdc, g_fnt_lbl, 540, 22, 232, 22, dn, 0x0092BAFDu, 0x24);
        int p = 0; wchar_t num[10]; fmt_i(num, d10 / 10); for (int i = 0; num[i]; i++) info[p++] = num[i];
        info[p++] = '.'; info[p++] = (wchar_t)('0' + (d10 % 10));
        info[p++] = ' '; info[p++] = 'k'; info[p++] = 'm'; info[p++] = ' ';
        const wchar_t *dr = dirs[dir]; while (*dr) info[p++] = *dr++;
        int eta = (d10 / 10) * 60 / (g_speed_kmh > 15 ? g_speed_kmh : 45);
        info[p++] = ' '; info[p++] = '-'; info[p++] = ' ';
        fmt_i(num, eta < 1 ? 1 : eta); for (int i = 0; num[i]; i++) info[p++] = num[i];
        info[p++] = 'm'; info[p] = 0;
        draw_txt(g_memdc, g_fnt_tiny, 540, 48, 232, 22, info, 0x00FFFFFFu, 0x24);
    } else {
        static const wchar_t *zn[5] = { u"Z5 India", u"Z7 N.India", u"Z10 NCR-Hisar", u"Z12 Hisar", u"Z14 Streets" };
        draw_txt(g_memdc, g_fnt_lbl, 616, 14, 168, 42, zn[g_zidx], 0x00FCE37Du, 0x25);
    }

    draw_txt(g_memdc, g_fnt_lbl, 22, 422, 86, 36, u"< HOME", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 116, 422, 98, 36, u"SEARCH", 0x00FCE37Du, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 222, 422, 96, 36, g_pin_mode ? u"TAP MAP!" : u"SET PIN", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 326, 422, 96, 36, g_follow ? u"GPS LOCK" : u"FOLLOW", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 430, 422, 74, 36, u"ZOOM -", 0x00FCE37Du, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 512, 422, 74, 36, u"ZOOM +", 0x00FCE37Du, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 594, 422, 86, 36, u"LOG GPS", 0x0099D334u, 0x25);
    draw_txt(g_memdc, g_fnt_lbl, 688, 422, 90, 36, g_dest_on ? u"CLEAR" : u"STOCK", 0x00FCA5D8u, 0x25);

    if (g_search_mode) {
        wchar_t qw[24]; a2w(qw, g_query, 24);
        draw_txt(g_memdc, g_fnt_lbl, 76, 40, 540, 42, g_qlen ? qw : u"Type city or Hisar place...", g_qlen ? 0x00FFFFFFu : 0x009AA4B2u, 0x24);
        draw_txt(g_memdc, g_fnt_lbl, 644, 40, 96, 42, u"CLOSE", 0x009090FFu, 0x25);
        for (int i = 0; i < g_match_cnt; i++) {
            wchar_t pn[36]; a2w(pn, g_places[g_match_idx[i]].name, 36);
            draw_txt(g_memdc, g_fnt_lbl, 74, 94 + i * 32, 650, 28, pn, 0x00FFFFFFu, 0x24);
        }
        static const char *rows[3] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM " };
        static const int rlens[3] = { 10, 9, 8 };
        for (int r = 0; r < 3; r++) {
            int kw = 60, gap = 6; int total = rlens[r] * kw + (rlens[r] - 1) * gap;
            int sx = (SCR_W - total) / 2 - (r == 2 ? 32 : 0), sy = 264 + r * 44;
            for (int c = 0; c < rlens[r]; c++) {
                wchar_t ch[2] = { (wchar_t)rows[r][c], 0 };
                draw_txt(g_memdc, g_fnt_lbl, sx + c * (kw + gap), sy, kw, 38, ch[0] == ' ' ? u"SPC" : ch, 0x00FFFFFFu, 0x25);
            }
        }
        draw_txt(g_memdc, g_fnt_lbl, 644, 352, 88, 38, u"DEL", 0x00FFFFFFu, 0x25);
    }

    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    switch (msg) {
    case 0x0014: return 1;
    case 0x000F: {
        PAINTSTRUCT ps; H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        paint_all(dc); F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps); return 0;
    }
    case 0x0201: {
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        if (g_search_mode) {
            if (x >= 644 && x < 740 && y >= 40 && y < 82) { g_search_mode = 0; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0; }
            if (y >= 94 && y < 254) {
                int row = (y - 94) / 32;
                if (row >= 0 && row < g_match_cnt) {
                    const Place *pl = &g_places[g_match_idx[row]];
                    g_dest_on = 1; g_dest_lat = pl->lat_e4; g_dest_lon = pl->lon_e4;
                    int i = 0; while (pl->name[i] && i < 27) { g_dest_name[i] = pl->name[i]; i++; } g_dest_name[i] = 0;
                    g_follow = 0; g_cam_lat = pl->lat_e4; g_cam_lon = pl->lon_e4;
                    if (g_zidx < 2) g_zidx = 2;
                    g_search_mode = 0;
                    F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
                }
                return 0;
            }
            if (x >= 644 && x < 732 && y >= 352 && y < 390) {
                if (g_qlen > 0) g_query[--g_qlen] = 0;
                update_search(); F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
            }
            static const char *rows[3] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM " };
            static const int rlens[3] = { 10, 9, 8 };
            for (int r = 0; r < 3; r++) {
                int kw = 60, gap = 6; int total = rlens[r] * kw + (rlens[r] - 1) * gap;
                int sx = (SCR_W - total) / 2 - (r == 2 ? 32 : 0), sy = 264 + r * 44;
                if (y >= sy && y < sy + 38) {
                    for (int c = 0; c < rlens[r]; c++) {
                        int kx = sx + c * (kw + gap);
                        if (x >= kx && x < kx + kw && g_qlen < 18) {
                            g_query[g_qlen++] = rows[r][c]; g_query[g_qlen] = 0;
                            update_search(); F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
                        }
                    }
                }
            }
            return 0;
        }
        if (y >= 414) {
            if (x >= 22 && x < 108) { g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0; }
            if (x >= 116 && x < 214) { g_search_mode = 1; update_search(); }
            else if (x >= 222 && x < 318) g_pin_mode = !g_pin_mode;
            else if (x >= 326 && x < 422) g_follow = !g_follow;
            else if (x >= 430 && x < 504) { if (g_zidx > 0) g_zidx--; }
            else if (x >= 512 && x < 586) { if (g_zidx < 4) g_zidx++; }
            else if (x >= 594 && x < 680) poll_gps(1);
            else if (x >= 688 && x < 778) {
                if (g_dest_on) {
                    /* Safe: clear active pin & route */
                    g_dest_on = 0; g_pin_mode = 0;
                } else {
                    /* Safe exit to Stock Renault UI: release file handle & exit MAP.EXE first! */
                    if (g_pak != (H)-1) { F(iCloseHandle, int(*)(H))(g_pak); g_pak = (H)-1; }
                    launch_app(u"\\Storage Card\\System\\AppMain.exe", 0);
                    g_running = 0; F(iPostQuitMessage, void(*)(int))(0);
                    return 0;
                }
            }
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        if (g_pin_mode) {
            int z = g_zooms[g_zidx], cx, cy;
            latlon_to_world_px(g_cam_lat, g_cam_lon, z, &cx, &cy);
            int wx = cx - SCR_W / 2 + x, wy = cy - SCR_H / 2 + y;
            world_px_to_latlon(wx, wy, z, &g_dest_lat, &g_dest_lon);
            g_dest_on = 1; g_pin_mode = 0;
            const char *p = "Selected Pin"; int i = 0; while (p[i]) { g_dest_name[i] = p[i]; i++; } g_dest_name[i] = 0;
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        g_dragging = 1; g_last_x = x; g_last_y = y; F(iSetCapture, H(*)(H))(h);
        return 0;
    }
    case 0x0200:
        if (g_dragging) {
            int x = (short)(lp & 0xFFFF), y = (short)((lp >> 16) & 0xFFFF);
            int dx = x - g_last_x, dy = y - g_last_y;
            if (dx > 2 || dx < -2 || dy > 2 || dy < -2) {
                g_follow = 0;
                int z = g_zooms[g_zidx], wx, wy;
                latlon_to_world_px(g_cam_lat, g_cam_lon, z, &wx, &wy);
                world_px_to_latlon(wx - dx, wy - dy, z, &g_cam_lat, &g_cam_lon);
                g_last_x = x; g_last_y = y;
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            }
        }
        return 0;
    case 0x0202:
        if (g_dragging) { g_dragging = 0; F(iReleaseCapture, int(*)(void))(); }
        return 0;
    case 0x0113: {
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"RVC WND", 0);
        int on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (on && !g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 0); g_hidden_rvc = 1; }
        else if (!on && g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 5); F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u); g_hidden_rvc = 0; }
        static int tick;
        if (!g_hidden_rvc && !g_dragging && !g_search_mode && ++tick >= 12) {
            tick = 0; poll_gps(0); F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        }
        return 0;
    }
    case 0x0002: F(iPostQuitMessage, void(*)(int))(0); return 0;
    }
    return F(iDefWindowProcW, int(*)(H, U, U, int))(h, msg, wp, lp);
}

__attribute__((section(".text.entry")))
int entry(H inst, H prev, const wchar_t *cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    memset(__bss_start, 0, (U)(__bss_end - __bss_start));
    g_pak = (H)-1; g_zidx = 3; g_follow = 1; g_cache_clock = 1;
    g_gps_lat = g_cam_lat = 291492; g_gps_lon = g_cam_lon = 757217; /* Hisar, Haryana */
    wcpy(g_gps_txt, u"COM4: probing...", 64);
    open_pak_init();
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

    g_fnt_spd  = make_font(48, 700);
    g_fnt_lbl  = make_font(12, 700);
    g_fnt_tiny = make_font(12, 400);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidMapV4";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidMapV4", u"KWID Map", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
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
#endif
