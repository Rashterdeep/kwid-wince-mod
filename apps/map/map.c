/* MAP.EXE v6.0 — Offline Road-Routing Navigator for Renault Kwid MediaNav (WinCE 6 MIPS32 LE)
 * Features:
 *   - Crisp Apple Maps Dark / charcoal-amber tiles (154 tiles, Z5..Z14, \MD\KWID\MAP\tiles.pak)
 *   - REAL offline road-network Dijkstra routing (\MD\KWID\MAP\roads.pak, OSRM-backed NH-9/MDR-108/NH-52/NH-44!)
 *     Draws actual curved highway/road polyline (NOT a straight line!), real road distance, ETA & road name!
 *   - Clean Search Modal (ZERO background HUD overlap!) with prominent emerald GO / ENTER button
 *   - Auto-zooms & centers cleanly to frame both your car and destination after search / GO
 *   - Live COM4: GPS fix, directional arrow, breadcrumb trail, drag-to-pan, GPS LOCK follow
 *   - Fast 32-bit memcpy + single offscreen BitBlt -> ZERO FLICKER & silky-smooth panning
 *   - HARD SAFETY: checks RVC WND every 100 ms & hides immediately when reversing; safe STOCK exit.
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
    iSetTimer, iKillTimer, iSetCapture, iReleaseCapture, iSleep, iGetTickCount,
};

#define F(i, T) ((T)IAT[i])
void *memset(void *d, int c, U n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, U n) {
    if (!(((U)d | (U)s | n) & 3u)) {
        U *dw = (U *)d; const U *sw = (const U *)s; U nw = n >> 2;
        while (nw >= 4) { dw[0] = sw[0]; dw[1] = sw[1]; dw[2] = sw[2]; dw[3] = sw[3]; dw += 4; sw += 4; nw -= 4; }
        while (nw--) *dw++ = *sw++;
        return d;
    }
    u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d;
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
#endif

#define SCR_W 800
#define SCR_H 480
#define MAX_TILES 1024
#define CACHE_SLOTS 24
#define MAX_TRAIL 128
#define MAX_PLACES 128

/* Offline road graph limits (generous headroom for custom user roads.pak!) */
#define MAX_RNODES 128
#define MAX_REDGES 256
#define MAX_RPTS   4096
#define MAX_PATH_E 64

typedef struct { u16 z, x, y, pad; U off, len; } TileIdx;
typedef struct { int valid, z, x, y; U age; u16 pal[256]; u8 px[65536]; } CacheSlot;
typedef struct { const char *name; int lat_e4, lon_e4; } Place;
typedef struct { char name[32]; int lat_e4, lon_e4; } DynPlace;

typedef struct { int lat, lon; char name[32]; } RNode;
typedef struct { u16 u, v, dist_x10, dur_min, pt_off, pt_cnt; char road[24]; } REdge;

/* Built-in Search Database — Hisar landmarks + Haryana junctions + major Indian cities
 * Plus up to 64 custom user entries loaded from \MD\KWID\MAP\places.txt (Name,lat,lon)! */
static const Place g_builtin_places[] = {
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
    { "Azad Nagar Hisar",    291260, 757120 },
    { "Satrod Kalan",        291180, 757880 },
    { "Satrod Khurd",        291290, 757760 },
    { "Hisar Cantt",         291430, 758150 },
    { "Mayyar NH-9",         291100, 758250 },
    { "Dabra Chowk",         291045, 757420 },
    { "Dabra Village",       290950, 757410 },
    { "Kaimri",              290900, 757540 },
    { "Gangwa",              290780, 757090 },
    { "Ladwa",               290610, 758070 },
    { "Mirzapur",            291720, 758070 },
    { "Raipur",              291960, 757860 },
    { "Sultanpur",           290730, 758520 },
    { "Kharar Alipur",       290680, 758910 },
    { "Dhansu",              292210, 757510 },
    { "Talwandi Rana",       292160, 757970 },
    { "Umra / MDR-108",      290980, 758780 },
    { "Hansi, Haryana",      290997, 759617 },
    { "Barwala, Haryana",    293622, 759058 },
    { "Agroha, Haryana",     293326, 756256 },
    { "Tosham",              288680, 759020 },
    { "Siwani",              289180, 756180 },
    { "Narnaund",            292240, 761400 },
    { "Sirsa, Haryana",      295349, 750290 },
    { "Fatehabad, Haryana",  295153, 754555 },
    { "Bhiwani, Haryana",    287975, 761322 },
    { "Rohtak, Haryana",     288955, 766066 },
    { "Jind, Haryana",       293160, 763161 },
    { "Bahadurgarh",         286920, 769350 },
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
#define NUM_BUILTIN_PLACES ((int)(sizeof(g_builtin_places) / sizeof(g_builtin_places[0])))
static DynPlace g_places[MAX_PLACES];
static int g_place_cnt = 0;

static const int g_zooms[6] = { 5, 7, 10, 12, 13, 14 };
static int g_zidx = 3; /* Start at Z12 Hisar District */
static int g_follow = 1;
static int g_has_fix = 0;
static int g_pin_mode = 0;
static int g_pin_pending = 0;   /* 1 = pin dropped on map, awaiting GO press! */
static int g_search_mode = 0;
static char g_query[20];
static int g_qlen = 0;
static int g_match_idx[6];
static int g_match_cnt = 0;

static int g_gps_lat = 291492, g_gps_lon = 757217;
static int g_cam_lat = 291492, g_cam_lon = 757217;
static int g_dest_on = 0, g_dest_lat = 0, g_dest_lon = 0;
static char g_dest_name[28];

static int g_speed_kmh = 0, g_heading = 0, g_sats = 0, g_baud_found = 0;
static int g_trail_lat[MAX_TRAIL], g_trail_lon[MAX_TRAIL], g_trail_cnt = 0, g_trail_head = 0;
static U g_last_tap_tick = 0;
static int g_last_tap_x = 0, g_last_tap_y = 0, g_did_drag = 0;

/* Loaded offline road graph */
static RNode g_rnodes[MAX_RNODES];
static REdge g_redges[MAX_REDGES];
static int g_rlat[MAX_RPTS], g_rlon[MAX_RPTS];
static int g_rnode_cnt = 0, g_redge_cnt = 0, g_rpt_cnt = 0;

/* Active computed route (Dijkstra shortest path along real roads!) */
static int g_route_ok = 0;
static int g_route_edges[MAX_PATH_E];
static u8  g_route_rev[MAX_PATH_E];
static int g_route_ecnt = 0;
static int g_route_dist_x10 = 0;
static int g_route_dur_min = 0;
static int g_snap_s_d10 = 0, g_snap_d_d10 = 0;
static char g_route_via[48];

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

static int calc_dist_x10(int lat1, int lon1, int lat2, int lon2, int *dir_out) {
    int dy = (lat2 - lat1) * 111 / 1000;
    int dx = (lon2 - lon1) * 100 / 1000;
    int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    if (dir_out) {
        if (ady > adx * 2) *dir_out = (dy >= 0) ? 0 : 4;
        else if (adx > ady * 2) *dir_out = (dx >= 0) ? 2 : 6;
        else if (dy >= 0 && dx >= 0) *dir_out = 1;
        else if (dy < 0 && dx >= 0) *dir_out = 3;
        else if (dy < 0 && dx < 0) *dir_out = 5;
        else *dir_out = 7;
    }
    return isqrt((U)(dx * dx + dy * dy));
}

static int nearest_rnode(int lat, int lon, int *best_d10) {
    int best = -1, bd = 0x7FFFFFFF;
    for (int i = 0; i < g_rnode_cnt; i++) {
        int d = calc_dist_x10(lat, lon, g_rnodes[i].lat, g_rnodes[i].lon, 0);
        if (d < bd) { bd = d; best = i; }
    }
    if (best_d10) *best_d10 = bd;
    return best;
}

static void scpy(char *d, const char *s, int m) {
    int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0;
}

/* Compute REAL shortest-path road route using Dijkstra over g_redges,
 * with strict snap-distance & detour-ratio guards so local off-graph trips
 * NEVER shoot straight off-screen to a distant highway node! */
static void compute_route(void) {
    g_route_ok = 0;
    g_route_ecnt = 0;
    g_route_dist_x10 = 0;
    g_route_dur_min = 0;
    g_snap_s_d10 = 0;
    g_snap_d_d10 = 0;
    g_route_via[0] = 0;
    if (!g_dest_on) return;

    int direct_d10 = calc_dist_x10(g_gps_lat, g_gps_lon, g_dest_lat, g_dest_lon, 0);
    if (g_rnode_cnt == 0 || g_redge_cnt == 0) {
        g_route_dist_x10 = direct_d10;
        g_route_dur_min = (direct_d10 * 6) / 45; if (g_route_dur_min < 1) g_route_dur_min = 1;
        scpy(g_route_via, "Direct (no roads.pak)", sizeof(g_route_via));
        return;
    }

    int sd = 0, dd = 0;
    int s = nearest_rnode(g_gps_lat, g_gps_lon, &sd);
    int t = nearest_rnode(g_dest_lat, g_dest_lon, &dd);
    int max_snap = (direct_d10 <= 120) ? 35 : 150; /* 3.5 km for local, 15 km for highway */
    if (s < 0 || t < 0 || s == t || sd > max_snap || dd > max_snap) {
        g_route_dist_x10 = direct_d10;
        g_route_dur_min = (direct_d10 * 6) / 40; if (g_route_dur_min < 1) g_route_dur_min = 1;
        scpy(g_route_via, "Direct (off road graph)", sizeof(g_route_via));
        return;
    }

    int dist[MAX_RNODES], prev_n[MAX_RNODES], prev_e[MAX_RNODES];
    u8 used[MAX_RNODES], prev_rev[MAX_RNODES];
    for (int i = 0; i < g_rnode_cnt; i++) { dist[i] = 0x3FFFFFFF; prev_n[i] = -1; prev_e[i] = -1; used[i] = 0; prev_rev[i] = 0; }
    dist[s] = 0;

    for (int step = 0; step < g_rnode_cnt; step++) {
        int u = -1, best = 0x3FFFFFFF;
        for (int i = 0; i < g_rnode_cnt; i++)
            if (!used[i] && dist[i] < best) { best = dist[i]; u = i; }
        if (u < 0 || u == t) break;
        used[u] = 1;
        for (int e = 0; e < g_redge_cnt; e++) {
            int v = -1; u8 rev = 0;
            if (g_redges[e].u == u) { v = g_redges[e].v; rev = 0; }
            else if (g_redges[e].v == u) { v = g_redges[e].u; rev = 1; }
            if (v < 0 || used[v]) continue;
            int nd = dist[u] + (int)g_redges[e].dist_x10;
            if (nd < dist[v]) { dist[v] = nd; prev_n[v] = u; prev_e[v] = e; prev_rev[v] = rev; }
        }
    }
    if (prev_n[t] < 0) return;

    int tmp_e[MAX_PATH_E]; u8 tmp_r[MAX_PATH_E]; int n = 0;
    for (int cur = t; cur != s && n < MAX_PATH_E; cur = prev_n[cur]) {
        tmp_e[n] = prev_e[cur];
        tmp_r[n] = prev_rev[cur];
        n++;
    }
    int rdist = 0, rdur = 0;
    for (int i = 0; i < n; i++) {
        int ei = tmp_e[n - 1 - i];
        g_route_edges[i] = ei;
        g_route_rev[i] = tmp_r[n - 1 - i];
        rdist += g_redges[ei].dist_x10;
        rdur += g_redges[ei].dur_min;
    }
    int total_d10 = rdist + sd + dd;
    /* Reject absurd detours (local <=12 km: max 1.6x + 1.5 km; highway: max 2.5x + 3 km) */
    int max_detour = (direct_d10 <= 120) ? ((direct_d10 * 16) / 10 + 15) : ((direct_d10 * 25) / 10 + 30);
    if (total_d10 > max_detour) {
        g_route_dist_x10 = direct_d10;
        g_route_dur_min = (direct_d10 * 6) / 40; if (g_route_dur_min < 1) g_route_dur_min = 1;
        scpy(g_route_via, "Direct (off road graph)", sizeof(g_route_via));
        return;
    }
    g_route_ecnt = n;
    g_route_dist_x10 = total_d10;
    g_route_dur_min = rdur + (sd + dd) * 6 / 35;
    if (g_route_dur_min < 1) g_route_dur_min = 1;
    g_snap_s_d10 = sd;
    g_snap_d_d10 = dd;

    /* Build crisp "Via NH9 > MDR108" label using first distinct road names */
    int p = 0;
    const char *vpref = "Via ";
    while (*vpref && p < 46) g_route_via[p++] = *vpref++;
    int added = 0;
    char last_r[24]; last_r[0] = 0;
    for (int i = 0; i < n && added < 2; i++) {
        const char *rn = g_redges[g_route_edges[i]].road;
        if (!rn[0]) continue;
        int same = 1; for (int k = 0; ; k++) { if (rn[k] != last_r[k]) { same = 0; break; } if (!rn[k]) break; }
        if (same) continue;
        if (added > 0 && p < 43) { g_route_via[p++] = ' '; g_route_via[p++] = '>'; g_route_via[p++] = ' '; }
        for (int k = 0; rn[k] && p < 46; k++) g_route_via[p++] = rn[k];
        scpy(last_r, rn, 24);
        added++;
    }
    g_route_via[p] = 0;
    g_route_ok = 1;
}

static void auto_frame_route(void) {
    if (!g_dest_on) return;
    g_follow = 0;
    g_cam_lat = (g_gps_lat + g_dest_lat) / 2;
    g_cam_lon = (g_gps_lon + g_dest_lon) / 2;
    int d10 = calc_dist_x10(g_gps_lat, g_gps_lon, g_dest_lat, g_dest_lon, 0);
    if (d10 < 50) g_zidx = 5;        /* < 5 km -> Z14 streets */
    else if (d10 < 120) g_zidx = 4;  /* < 12 km -> Z13 village roads */
    else if (d10 < 280) g_zidx = 3;  /* < 28 km -> Z12 Hisar district */
    else if (d10 < 1200) g_zidx = 2; /* < 120 km -> Z10 regional */
    else if (d10 < 6000) g_zidx = 1; /* < 600 km -> Z7 North India */
    else g_zidx = 0;                 /* All India */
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
    if (cx < -rad || cx >= SCR_W + rad || cy < -rad || cy >= SCR_H + rad) return;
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

static void draw_line_rad(int x0, int y0, int x1, int y1, int rad, int r, int g, int b, int a) {
    if ((x0 < -60 && x1 < -60) || (x0 > SCR_W + 60 && x1 > SCR_W + 60)) return;
    if ((y0 < -60 && y1 < -60) || (y0 > SCR_H + 60 && y1 > SCR_H + 60)) return;
    int dx = x1 - x0; if (dx < 0) dx = -dx;
    int dy = y1 - y0; if (dy < 0) dy = -dy;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (int g0 = 0; g0 < 1600; g0++) {
        fill_circle(x0, y0, rad, r, g, b, a);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

/* 2^22-scaled Web Mercator LUT -> 1 px precision even at Z14 (fixes 20-35 px route drift!) */
static const int merc_lut[41] = {
    2097152, 2085501, 2073846, 2062183, 2050511, 2038824, 2027119, 2015392,
    2003641, 1991861, 1980048, 1968198, 1956308, 1944374, 1932392, 1920358,
    1908267, 1896116, 1883899, 1871614, 1859254, 1846815, 1834292, 1821681,
    1808977, 1796173, 1783264, 1770245, 1757110, 1743852, 1730466, 1716944,
    1703279, 1689464, 1675492, 1661355, 1647043, 1632549, 1617863, 1602976,
    1587876,
};

static void latlon_to_world_px(int lat_e4, int lon_e4, int z, int *ox, int *oy) {
    int lon_m = lon_e4 + 1800000;
    int per_tile = 3600000, rem = lon_m, tx = 0;
    for (int i = 0; i < z; i++) {
        tx <<= 1; rem <<= 1;
        if (rem >= per_tile) { rem -= per_tile; tx |= 1; }
    }
    *ox = (tx << 8) + (int)(((U)rem << 8) / (U)per_tile);

    int d = lat_e4 / 10000, f = lat_e4 % 10000;
    if (d < 0) { d = 0; f = 0; }
    if (d >= 40) { d = 39; f = 9999; }
    int m = merc_lut[d] + ((merc_lut[d + 1] - merc_lut[d]) * f) / 10000;
    int ry = m, ty = 0;
    for (int i = 0; i < z; i++) {
        ty <<= 1; ry <<= 1;
        if (ry >= 4194304) { ry -= 4194304; ty |= 1; }
    }
    *oy = (ty << 8) + (ry >> 14);
}

static void world_px_to_latlon(int wx, int wy, int z, int *lat_e4, int *lon_e4) {
    int total = 256 << z;
    if (wx < 0) wx = 0;
    if (wx >= total) wx = total - 1;
    if (wy < 0) wy = 0;
    if (wy >= total) wy = total - 1;
    int lon_m = 0, step = 3600000;
    for (int b = z + 7; b >= 0; b--) {
        step >>= 1;
        if (wx & (1 << b)) lon_m += step;
    }
    *lon_e4 = lon_m - 1800000;

    int m = 0, st = 4194304;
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
    int tx = cx + (sx * 15) / 100, ty = cy + (sy * 15) / 100;
    int px = -sy, py = sx;
    int lx = cx - (sx * 8) / 100 + (px * 10) / 100, ly = cy - (sy * 8) / 100 + (py * 10) / 100;
    int rx = cx - (sx * 8) / 100 - (px * 10) / 100, ry = cy - (sy * 8) / 100 - (py * 10) / 100;
    fill_circle(cx, cy, 24, 56, 189, 248, 42);
    fill_circle(cx, cy, 15, 16, 22, 34, 240);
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
                blend_px(x, y, 56, 189, 248, 255);
        }
}

static void update_search(void) {
    g_match_cnt = 0;
    for (int i = 0; i < g_place_cnt && g_match_cnt < 5; i++) {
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

static void select_place(int place_idx) {
    if (place_idx < 0 || place_idx >= g_place_cnt) return;
    const DynPlace *pl = &g_places[place_idx];
    g_dest_on = 1; g_dest_lat = pl->lat_e4; g_dest_lon = pl->lon_e4;
    scpy(g_dest_name, pl->name, 28);
    g_search_mode = 0;
    g_pin_mode = 0;
    g_pin_pending = 0;
    compute_route();
    auto_frame_route();
}

static void draw_line_dashed(int x0, int y0, int x1, int y1, int rad, int r, int g, int b, int a) {
    if ((x0 < -60 && x1 < -60) || (x0 > SCR_W + 60 && x1 > SCR_W + 60)) return;
    if ((y0 < -60 && y1 < -60) || (y0 > SCR_H + 60 && y1 > SCR_H + 60)) return;
    int dx = x1 - x0; if (dx < 0) dx = -dx;
    int dy = y1 - y0; if (dy < 0) dy = -dy;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy, step = 0;
    for (int g0 = 0; g0 < 1600; g0++) {
        if ((step++ / 8) % 2 == 0) fill_circle(x0, y0, rad, r, g, b, a);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

static void draw_route_layer(int z, int left, int top) {
    if (!g_dest_on) return;
    int gx, gy; latlon_to_world_px(g_gps_lat, g_gps_lon, z, &gx, &gy);
    int mx = gx - left, my = gy - top;
    int dx, dy; latlon_to_world_px(g_dest_lat, g_dest_lon, z, &dx, &dy);
    int ex = dx - left, ey = dy - top;

    if (g_pin_pending) {
        /* Preview pin dropped — waiting for user to tap GO */
        fill_circle(ex, ey, 22, 245, 158, 11, 65);
        fill_circle(ex, ey, 11, 245, 158, 11, 255);
        fill_circle(ex, ey, 5,  255, 255, 255, 255);
        return;
    }

    if (g_route_ok && g_route_ecnt > 0) {
        /* Find first & last graph vertex screen coordinates */
        const REdge *fe = &g_redges[g_route_edges[0]];
        int fidx = g_route_rev[0] ? (fe->pt_off + fe->pt_cnt - 1) : fe->pt_off;
        int fx, fy; latlon_to_world_px(g_rlat[fidx], g_rlon[fidx], z, &fx, &fy);
        fx -= left; fy -= top;

        const REdge *le = &g_redges[g_route_edges[g_route_ecnt - 1]];
        int lidx = g_route_rev[g_route_ecnt - 1] ? le->pt_off : (le->pt_off + le->pt_cnt - 1);
        int lx, ly; latlon_to_world_px(g_rlat[lidx], g_rlon[lidx], z, &lx, &ly);
        lx -= left; ly -= top;

        /* Dotted approach connectors if off-node (>0.5 km) so driver sees honest snap */
        if (g_snap_s_d10 > 5) draw_line_dashed(mx, my, fx, fy, 2, 251, 191, 36, 220);
        else                  draw_line_rad(mx, my, fx, fy, 3, 56, 189, 248, 255);

        /* Pass 1: dark casing outline for crisp road contrast */
        int px = fx, py = fy;
        for (int i = 0; i < g_route_ecnt; i++) {
            const REdge *e = &g_redges[g_route_edges[i]];
            int rev = g_route_rev[i];
            for (int k = 0; k < e->pt_cnt; k++) {
                int idx = rev ? (e->pt_off + e->pt_cnt - 1 - k) : (e->pt_off + k);
                int wx, wy; latlon_to_world_px(g_rlat[idx], g_rlon[idx], z, &wx, &wy);
                int sx = wx - left, sy = wy - top;
                draw_line_rad(px, py, sx, sy, 5, 10, 26, 48, 220);
                px = sx; py = sy;
            }
        }
        /* Pass 2: vibrant glowing blue-cyan road ribbon */
        px = fx; py = fy;
        for (int i = 0; i < g_route_ecnt; i++) {
            const REdge *e = &g_redges[g_route_edges[i]];
            int rev = g_route_rev[i];
            for (int k = 0; k < e->pt_cnt; k++) {
                int idx = rev ? (e->pt_off + e->pt_cnt - 1 - k) : (e->pt_off + k);
                int wx, wy; latlon_to_world_px(g_rlat[idx], g_rlon[idx], z, &wx, &wy);
                int sx = wx - left, sy = wy - top;
                draw_line_rad(px, py, sx, sy, 3, 56, 189, 248, 255);
                px = sx; py = sy;
            }
        }
        if (g_snap_d_d10 > 5) draw_line_dashed(lx, ly, ex, ey, 2, 251, 191, 36, 220);
        else                  draw_line_rad(lx, ly, ex, ey, 3, 56, 189, 248, 255);
    } else {
        draw_line_dashed(mx, my, ex, ey, 2, 251, 146, 60, 235);
    }

    /* Crisp glowing destination pin */
    fill_circle(ex, ey, 16, 249, 115, 22, 65);
    fill_circle(ex, ey, 9,  249, 115, 22, 255);
    fill_circle(ex, ey, 4,  255, 255, 255, 255);
}

/* Draw exact tile (z, tx, ty), or smoothly upscale closest parent tile if missing -> ZERO black holes! */
static void draw_tile_or_fallback(int z, int tx, int ty, int left, int top) {
    int dx0 = (tx << 8) - left, dy0 = (ty << 8) - top;
    int sx0 = dx0 < 0 ? -dx0 : 0, sy0 = dy0 < 0 ? -dy0 : 0;
    int sx1 = dx0 + 256 > SCR_W ? SCR_W - dx0 : 256;
    int sy1 = dy0 + 256 > SCR_H ? SCR_H - dy0 : 256;
    if (sx0 >= sx1 || sy0 >= sy1) return;

    CacheSlot *t = get_tile(z, tx, ty);
    if (t) {
        for (int sy = sy0; sy < sy1; sy++) {
            u16 *dst = &g_fb[(dy0 + sy) * SCR_W + dx0 + sx0];
            const u8 *src = &t->px[(sy << 8) + sx0];
            const u16 *pal = t->pal;
            for (int sx = sx0; sx < sx1; sx++) *dst++ = pal[*src++];
        }
        return;
    }
    /* Walk up zoom levels to find nearest parent tile & upscale cleanly */
    for (int zi = g_zidx - 1; zi >= 0; zi--) {
        int pz = g_zooms[zi];
        int shift = z - pz;
        if (shift <= 0 || shift > 8) continue;
        int ptx = tx >> shift, pty = ty >> shift;
        CacheSlot *pt = get_tile(pz, ptx, pty);
        if (!pt) continue;
        int sub = 1 << shift;
        int ox = (tx & (sub - 1)) * (256 >> shift);
        int oy = (ty & (sub - 1)) * (256 >> shift);
        const u16 *pal = pt->pal;
        for (int sy = sy0; sy < sy1; sy++) {
            int psy = oy + (sy >> shift);
            if ((U)psy >= 256u) continue;
            u16 *dst = &g_fb[(dy0 + sy) * SCR_W + dx0 + sx0];
            const u8 *row = &pt->px[psy << 8];
            for (int sx = sx0; sx < sx1; sx++) {
                int psx = ox + (sx >> shift);
                *dst++ = pal[row[psx & 255]];
            }
        }
        return;
    }
}

static void compose_map(void) {
    u16 bg = rgb565(20, 24, 30);
    for (int i = 0; i < SCR_W * SCR_H; i++) g_fb[i] = bg;

    int z = g_zooms[g_zidx];
    if (g_follow) { g_cam_lat = g_gps_lat; g_cam_lon = g_gps_lon; }

    int cx, cy; latlon_to_world_px(g_cam_lat, g_cam_lon, z, &cx, &cy);
    int left = cx - SCR_W / 2, top = cy - SCR_H / 2;

    for (int ty = top >> 8; ty <= (top + SCR_H) >> 8; ty++)
        for (int tx = left >> 8; tx <= (left + SCR_W) >> 8; tx++)
            draw_tile_or_fallback(z, tx, ty, left, top);

    /* Breadcrumb trail */
    if (g_trail_cnt > 1) {
        int start = (g_trail_head - g_trail_cnt + MAX_TRAIL) % MAX_TRAIL;
        int px = 0, py = 0;
        for (int i = 0; i < g_trail_cnt; i++) {
            int k = (start + i) % MAX_TRAIL;
            int wx, wy; latlon_to_world_px(g_trail_lat[k], g_trail_lon[k], z, &wx, &wy);
            int sx = wx - left, sy = wy - top;
            if (i > 0) draw_line_rad(px, py, sx, sy, 2, 168, 224, 255, 165);
            px = sx; py = sy;
        }
    }

    /* Real road-following route + destination pin */
    draw_route_layer(z, left, top);

    int gx, gy; latlon_to_world_px(g_gps_lat, g_gps_lon, z, &gx, &gy);
    int mx = gx - left, my = gy - top;
    if (mx > -30 && mx < SCR_W + 30 && my > -30 && my < SCR_H + 30)
        draw_nav_arrow(mx, my, g_heading);

    if (!g_search_mode) {
        /* Sleek Apple Maps-style dark frosted HUD cards (whisper-thin hairline border, NO bright neon outlines!) */
        draw_rr(16, 14, 152, 92, 18, 16, 20, 28, 228);
        draw_rr_border(16, 14, 152, 92, 18, 255, 255, 255, 42);

        if (g_dest_on) {
            draw_rr(464, 14, 320, 84, 18, 16, 20, 28, 232);
            if (g_pin_pending) draw_rr_border(464, 14, 320, 84, 18, 251, 191, 36, 155);
            else               draw_rr_border(464, 14, 320, 84, 18, 56, 189, 248, 105);
        } else {
            draw_rr(622, 14, 162, 38, 16, 16, 20, 28, 222);
            draw_rr_border(622, 14, 162, 38, 16, 255, 255, 255, 42);
        }

        /* Sleek floating bottom pill dock — 7 generous, clean buttons (NO wireframe boxes!) */
        draw_rr(18, 414, 764, 52, 22, 16, 20, 28, 232);
        draw_rr_border(18, 414, 764, 52, 22, 255, 255, 255, 46);

        draw_rr(26,  421, 92,  38, 15, 255, 255, 255, 24);
        draw_rr(126, 421, 118, 38, 15, 37,  99,  235, 210); /* Primary Search pill */
        draw_rr(252, 421, 104, 38, 15, g_pin_mode ? 234 : 255, g_pin_mode ? 88 : 255, g_pin_mode ? 12 : 255, g_pin_mode ? 225 : 24);
        draw_rr(364, 421, 110, 38, 15, g_follow ? 14 : 255, g_follow ? 116 : 255, g_follow ? 144 : 255, g_follow ? 220 : 24);
        draw_rr(482, 421, 78,  38, 15, 255, 255, 255, 24);
        draw_rr(568, 421, 78,  38, 15, 255, 255, 255, 24);
        if (g_pin_pending) draw_rr(654, 421, 120, 38, 15, 16, 160, 128, 245);
        else               draw_rr(654, 421, 120, 38, 15, g_dest_on ? 190 : 255, g_dest_on ? 52 : 255, g_dest_on ? 68 : 255, g_dest_on ? 205 : 24);
    } else {
        /* FULL clean Search Modal — hides background HUD completely (ZERO text overlap!) */
        draw_rr(0, 0, SCR_W, SCR_H, 0, 10, 12, 18, 210);
        draw_rr(26, 18, 748, 444, 24, 20, 24, 34, 248);
        draw_rr_border(26, 18, 748, 444, 24, 255, 255, 255, 48);

        /* Search query box + GO + X close button */
        draw_rr(44, 34, 514, 44, 14, 32, 38, 52, 245);
        draw_rr_border(44, 34, 514, 44, 14, 56, 189, 248, 125);
        draw_rr(568, 34, 96, 44, 14, 16, 160, 128, 245);  /* Emerald GO button right beside query! */
        draw_rr(674, 34, 82, 44, 14, 255, 255, 255, 34);  /* Close button */

        /* 5 clean suggestion rows */
        for (int i = 0; i < 5; i++) {
            draw_rr(44, 90 + i * 38, 712, 34, 10, i < g_match_cnt ? 34 : 26, i < g_match_cnt ? 42 : 30, i < g_match_cnt ? 58 : 42, i < g_match_cnt ? 235 : 95);
            if (i == 0 && g_match_cnt > 0) draw_rr_border(44, 90 + i * 38, 712, 34, 10, 56, 189, 248, 110);
        }

        /* Generous, modern 3-row touch keyboard with BIG GO / ENTER + DEL keys */
        static const int rlens[3] = { 10, 9, 7 };
        for (int r = 0; r < 3; r++) {
            int kw = 64, gap = 6;
            int total = rlens[r] * kw + (rlens[r] - 1) * gap;
            int sx = (r == 2) ? 46 : (SCR_W - total) / 2;
            int sy = 294 + r * 52;
            for (int c = 0; c < rlens[r]; c++)
                draw_rr(sx + c * (kw + gap), sy, kw, 44, 10, 42, 50, 68, 240);
        }
        /* Row 3 right side: SPC | DEL | ENTER */
        draw_rr(536, 398, 60, 44, 10, 42, 50, 68, 240);   /* SPC */
        draw_rr(602, 398, 66, 44, 10, 180, 56, 70, 235);  /* DEL */
        draw_rr(674, 398, 82, 44, 10, 16, 160, 128, 245); /* GO / ENTER */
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

static U rd_u16(const u8 *b) { return (U)b[0] | ((U)b[1] << 8); }
static U rd_u32(const u8 *b) { return (U)b[0] | ((U)b[1] << 8) | ((U)b[2] << 16) | ((U)b[3] << 24); }
static int rd_i32(const u8 *b) { return (int)rd_u32(b); }

static int parse_dec_e4(const char *s) {
    int sgn = 1; while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { sgn = -1; s++; }
    int ip = 0, fp = 0, mul = 1000;
    while (*s >= '0' && *s <= '9') { ip = ip * 10 + (*s - '0'); s++; }
    if (*s == '.') { s++; while (*s >= '0' && *s <= '9' && mul >= 1) { fp += (*s - '0') * mul; mul /= 10; s++; } }
    return sgn * (ip * 10000 + fp);
}

static void load_places_init(void) {
    g_place_cnt = 0;
    for (int i = 0; i < NUM_BUILTIN_PLACES && g_place_cnt < MAX_PLACES; i++) {
        scpy(g_places[g_place_cnt].name, g_builtin_places[i].name, 32);
        g_places[g_place_cnt].lat_e4 = g_builtin_places[i].lat_e4;
        g_places[g_place_cnt].lon_e4 = g_builtin_places[i].lon_e4;
        g_place_cnt++;
    }
    char buf[8192]; U got = 0;
#ifdef HOST_PREVIEW
    FILE *pf = fopen("dist/KWID/MAP/places.txt", "rb");
    if (!pf) return;
    got = (U)fread(buf, 1, sizeof(buf) - 1, pf);
    fclose(pf);
#else
    H pf = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\KWID\\MAP\\places.txt", 0x80000000u, 1, 0, 3, 0, 0);
    if (pf == (H)-1)
        pf = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\Storage Card4\\KWID\\MAP\\places.txt", 0x80000000u, 1, 0, 3, 0, 0);
    if (pf == (H)-1) return;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(pf, buf, sizeof(buf) - 1, &got, 0);
    F(iCloseHandle, int(*)(H))(pf);
#endif
    buf[got] = 0;
    char *p = buf;
    while (*p && g_place_cnt < MAX_PLACES) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (!*p) break;
        if (*p == '#') { while (*p && *p != '\n') p++; continue; }
        char *c1 = p; while (*c1 && *c1 != ',' && *c1 != '\n' && *c1 != '\r') c1++;
        if (*c1 != ',') { p = c1; continue; }
        *c1 = 0;
        char *c2 = c1 + 1; while (*c2 && *c2 != ',' && *c2 != '\n' && *c2 != '\r') c2++;
        if (*c2 != ',') { p = c2; continue; }
        *c2 = 0;
        int lat = parse_dec_e4(c1 + 1), lon = parse_dec_e4(c2 + 1);
        if (p[0] && lat > 60000 && lat < 380000 && lon > 670000 && lon < 980000) {
            scpy(g_places[g_place_cnt].name, p, 32);
            g_places[g_place_cnt].lat_e4 = lat;
            g_places[g_place_cnt].lon_e4 = lon;
            g_place_cnt++;
        }
        p = c2 + 1; while (*p && *p != '\n') p++;
    }
}

static void load_roads_init(void) {
    static u8 buf[32768]; U got = 0;
#ifdef HOST_PREVIEW
    FILE *rf = fopen("dist/KWID/MAP/roads.pak", "rb");
    if (!rf) return;
    got = (U)fread(buf, 1, sizeof(buf), rf);
    fclose(rf);
#else
    H rf = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\KWID\\MAP\\roads.pak", 0x80000000u, 1, 0, 3, 0, 0);
    if (rf == (H)-1)
        rf = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\Storage Card4\\KWID\\MAP\\roads.pak", 0x80000000u, 1, 0, 3, 0, 0);
    if (rf == (H)-1) return;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(rf, buf, sizeof(buf), &got, 0);
    F(iCloseHandle, int(*)(H))(rf);
#endif
    if (got < 16 || buf[0] != 'K' || buf[1] != 'R' || buf[2] != 'T' || buf[3] != 'S') return;
    U nn = rd_u32(buf + 8), ne = rd_u32(buf + 12);
    if (nn > MAX_RNODES) nn = MAX_RNODES;
    if (ne > MAX_REDGES) ne = MAX_REDGES;
    U off = 16;
    for (U i = 0; i < nn && off + 40 <= got; i++) {
        g_rnodes[i].lat = rd_i32(buf + off);
        g_rnodes[i].lon = rd_i32(buf + off + 4);
        memcpy(g_rnodes[i].name, buf + off + 8, 32);
        g_rnodes[i].name[31] = 0;
        off += 40;
    }
    g_rnode_cnt = (int)nn;
    g_rpt_cnt = 0;
    int e_ok = 0;
    for (U i = 0; i < ne && off + 34 <= got; i++) {
        u16 u = (u16)rd_u16(buf + off);
        u16 v = (u16)rd_u16(buf + off + 2);
        u16 dx10 = (u16)rd_u16(buf + off + 4);
        u16 dmin = (u16)rd_u16(buf + off + 6);
        u16 npts = (u16)rd_u16(buf + off + 8);
        memcpy(g_redges[e_ok].road, buf + off + 10, 24);
        g_redges[e_ok].road[23] = 0;
        off += 34;
        if (off + (U)npts * 8u > got || g_rpt_cnt + npts > MAX_RPTS) break;
        g_redges[e_ok].u = u; g_redges[e_ok].v = v;
        g_redges[e_ok].dist_x10 = dx10; g_redges[e_ok].dur_min = dmin;
        g_redges[e_ok].pt_off = (u16)g_rpt_cnt; g_redges[e_ok].pt_cnt = npts;
        for (int k = 0; k < npts; k++) {
            g_rlat[g_rpt_cnt] = rd_i32(buf + off);
            g_rlon[g_rpt_cnt] = rd_i32(buf + off + 4);
            g_rpt_cnt++;
            off += 8;
        }
        e_ok++;
    }
    g_redge_cnt = e_ok;
}

#ifdef HOST_PREVIEW
int main(int argc, char **argv) {
    open_pak_init();
    load_places_init();
    load_roads_init();
    /* Test from user's REAL car location near Satrod/MDR-108 (29.105, 75.808)! */
    g_gps_lat = 291050; g_gps_lon = 758080;
    g_cam_lat = 291050; g_cam_lon = 758080;
    g_has_fix = 1; g_sats = 5; g_heading = 285;
    if (argc > 1 && strcmp(argv[1], "search") == 0) {
        g_search_mode = 1; strcpy(g_query, "HI"); g_qlen = 2; update_search();
    } else if (argc > 1 && strcmp(argv[1], "hansi") == 0) {
        select_place(28); /* Hansi, Haryana */
    } else if (argc > 1 && strcmp(argv[1], "hisar") == 0) {
        select_place(0); /* Hisar Center */
    } else if (argc > 1 && strcmp(argv[1], "local_pin") == 0) {
        /* Test short pin drop matching photo-5.jpg (west of Satrod near MDR-108)! */
        g_dest_on = 1; g_dest_lat = 291140; g_dest_lon = 757760;
        scpy(g_dest_name, "Selected Pin", 28);
        compute_route();
        auto_frame_route();
    } else if (argc > 1 && strcmp(argv[1], "z14_satrod") == 0) {
        g_zidx = 5; g_cam_lat = 291180; g_cam_lon = 757880;
    }
    printf("roads: %d nodes, %d edges, %d pts | route_ok=%d dist=%.1fkm dur=%dm via='%s'\n",
           g_rnode_cnt, g_redge_cnt, g_rpt_cnt, g_route_ok, g_route_dist_x10/10.0, g_route_dur_min, g_route_via);
    compose_map();
    const char *out = (argc > 2) ? argv[2] : "/tmp/map_v6.ppm";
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
static H g_fnt_spd, g_fnt_lbl, g_fnt_sub, g_fnt_tiny;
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
static void poll_gps(void) {
    static const U bauds[3] = { 9600, 38400, 115200 };
    char buf[512];
    for (U bi = 0; bi < (g_baud_found ? 1u : 3u); bi++) {
        U b = g_baud_found ? (U)g_baud_found : bauds[bi];
        H h = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"COM4:", 0x80000000u, 0, 0, 3, 0, 0);
        if (h == (H)-1) { wcpy(g_gps_txt, u"COM4: busy", 64); break; }
        DCB dcb; memset(&dcb, 0, sizeof(dcb)); dcb.DCBlength = sizeof(dcb);
        if (F(iGetCommState, int(*)(H, DCB *))(h, &dcb)) { dcb.BaudRate = b; dcb.ByteSize = 8; F(iSetCommState, int(*)(H, DCB *))(h, &dcb); }
        COMMTIMEOUTS to = { 60, 0, 180u, 0, 100 };
        F(iSetCommTimeouts, int(*)(H, COMMTIMEOUTS *))(h, &to);
        U got = 0; memset(buf, 0, sizeof(buf));
        F(iReadFile, int(*)(H, void *, U, U *, void *))(h, buf, sizeof(buf) - 1, &got, 0);
        F(iCloseHandle, int(*)(H))(h);
        if (got > 0) {
            char *p = buf;
            while (*p) {
                while (*p && *p != '$') p++;
                if (*p == '$') { g_baud_found = (int)b; parse_nmea(p); while (*p && *p != '\n') p++; }
            }
            if (g_baud_found) break;
        }
    }
    if (g_has_fix) wcpy(g_gps_txt, u"GPS Locked", 64);
    else if (g_baud_found) wcpy(g_gps_txt, u"Searching...", 64);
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

    if (!g_search_mode) {
        wchar_t spd[10], sat[24]; fmt_i(spd, g_speed_kmh);
        draw_txt(g_memdc, g_fnt_spd, 22, 18, 76, 48, spd, 0x00FFFFFFu, 0x26);
        draw_txt(g_memdc, g_fnt_lbl, 102, 42, 56, 20, u"km/h", 0x00F8BD38u, 0x24);
        draw_txt(g_memdc, g_fnt_tiny, 28, 70, 126, 16, g_gps_txt, g_has_fix ? 0x0081B910u : 0x0024BFFBu, 0x24);
        sat[0]='S'; sat[1]='a'; sat[2]='t'; sat[3]='s'; sat[4]=':'; sat[5]=' '; fmt_i(sat + 6, g_sats);
        draw_txt(g_memdc, g_fnt_tiny, 28, 86, 126, 16, sat, 0x00B8C2CCu, 0x24);

        if (g_dest_on) {
            if (g_pin_pending) {
                int dir = 0;
                int d10 = calc_dist_x10(g_gps_lat, g_gps_lon, g_dest_lat, g_dest_lon, &dir);
                wchar_t info[48], num[10];
                draw_txt(g_memdc, g_fnt_lbl, 480, 22, 290, 22, u"Pin dropped  -  Tap GO", 0x0024BFFBu, 0x24);
                int p = 0; fmt_i(num, d10 / 10); for (int i = 0; num[i]; i++) info[p++] = num[i];
                info[p++] = '.'; info[p++] = (wchar_t)('0' + (d10 % 10));
                const wchar_t *ku = u" km away (straight)"; while (*ku) info[p++] = *ku++;
                info[p] = 0;
                draw_txt(g_memdc, g_fnt_sub, 480, 46, 290, 20, info, 0x00FFFFFFu, 0x24);
                draw_txt(g_memdc, g_fnt_tiny, 480, 68, 290, 18, u"Tap green GO for road route", 0x00CBD5E1u, 0x24);
            } else {
                int dir = 0;
                int d10 = g_route_ok ? g_route_dist_x10 : calc_dist_x10(g_gps_lat, g_gps_lon, g_dest_lat, g_dest_lon, &dir);
                int eta = g_route_ok ? g_route_dur_min : ((d10 * 6) / (g_speed_kmh > 15 ? g_speed_kmh * 10 : 450));
                if (eta < 1) eta = 1;
                wchar_t dn[32], info[48], viaw[52], num[10];
                a2w(dn, g_dest_name, 32);
                draw_txt(g_memdc, g_fnt_lbl, 480, 22, 290, 22, dn, 0x00FFFFFFu, 0x24);
                int p = 0; fmt_i(num, d10 / 10); for (int i = 0; num[i]; i++) info[p++] = num[i];
                info[p++] = '.'; info[p++] = (wchar_t)('0' + (d10 % 10));
                const wchar_t *ku = u" km  -  "; while (*ku) info[p++] = *ku++;
                fmt_i(num, eta); for (int i = 0; num[i]; i++) info[p++] = num[i];
                const wchar_t *mu = u" min"; while (*mu) info[p++] = *mu++;
                info[p] = 0;
                draw_txt(g_memdc, g_fnt_sub, 480, 46, 290, 20, info, 0x00F8BD38u, 0x24);
                a2w(viaw, g_route_via[0] ? g_route_via : "Direct bearing", 52);
                draw_txt(g_memdc, g_fnt_tiny, 480, 68, 290, 18, viaw, 0x00CBD5E1u, 0x24);
            }
        } else {
            static const wchar_t *zn[6] = { u"Z5  All India", u"Z7  N. India", u"Z10  Hisar-Delhi", u"Z12  Hisar Dist", u"Z13  Villages", u"Z14  Streets" };
            draw_txt(g_memdc, g_fnt_lbl, 622, 14, 162, 38, zn[g_zidx], 0x00F8BD38u, 0x25);
        }

        draw_txt(g_memdc, g_fnt_lbl, 26,  421, 92,  38, u"< Home",   0x00FFFFFFu, 0x25);
        draw_txt(g_memdc, g_fnt_lbl, 126, 421, 118, 38, u"Search",   0x00FFFFFFu, 0x25);
        draw_txt(g_memdc, g_fnt_lbl, 252, 421, 104, 38, g_pin_mode ? u"Tap Map" : u"Pin", 0x00FFFFFFu, 0x25);
        draw_txt(g_memdc, g_fnt_lbl, 364, 421, 110, 38, g_follow ? u"GPS Lock" : u"Follow", 0x00FFFFFFu, 0x25);
        draw_txt(g_memdc, g_fnt_lbl, 482, 421, 78,  38, u"Zoom -",   0x00FFFFFFu, 0x25);
        draw_txt(g_memdc, g_fnt_lbl, 568, 421, 78,  38, u"Zoom +",   0x00FFFFFFu, 0x25);
        draw_txt(g_memdc, g_fnt_lbl, 654, 421, 120, 38, g_pin_pending ? u"GO" : (g_dest_on ? u"Clear" : u"Stock Nav"), 0x00FFFFFFu, 0x25);
    } else {
        wchar_t qw[24]; a2w(qw, g_query, 24);
        draw_txt(g_memdc, g_fnt_sub, 60, 34, 486, 44, g_qlen ? qw : u"Type city or Hisar place...", g_qlen ? 0x00FFFFFFu : 0x0094A3B8u, 0x24);
        draw_txt(g_memdc, g_fnt_lbl, 568, 34, 96, 44, u"GO", 0x00FFFFFFu, 0x25);
        draw_txt(g_memdc, g_fnt_lbl, 674, 34, 82, 44, u"CLOSE", 0x00CBD5E1u, 0x25);

        for (int i = 0; i < g_match_cnt; i++) {
            wchar_t pn[40]; a2w(pn, g_places[g_match_idx[i]].name, 40);
            draw_txt(g_memdc, g_fnt_sub, 62, 90 + i * 38, 600, 34, pn, 0x00FFFFFFu, 0x24);
            if (i == 0) draw_txt(g_memdc, g_fnt_tiny, 672, 90, 70, 34, u"TOP MATCH", 0x00F8BD38u, 0x26);
        }

        static const char *rows[3] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
        static const int rlens[3] = { 10, 9, 7 };
        for (int r = 0; r < 3; r++) {
            int kw = 64, gap = 6; int total = rlens[r] * kw + (rlens[r] - 1) * gap;
            int sx = (r == 2) ? 46 : (SCR_W - total) / 2, sy = 294 + r * 52;
            for (int c = 0; c < rlens[r]; c++) {
                wchar_t ch[2] = { (wchar_t)rows[r][c], 0 };
                draw_txt(g_memdc, g_fnt_sub, sx + c * (kw + gap), sy, kw, 44, ch, 0x00FFFFFFu, 0x25);
            }
        }
        draw_txt(g_memdc, g_fnt_lbl, 536, 398, 60, 44, u"SPC",   0x00FFFFFFu, 0x25);
        draw_txt(g_memdc, g_fnt_lbl, 602, 398, 66, 44, u"DEL",   0x00FFFFFFu, 0x25);
        draw_txt(g_memdc, g_fnt_lbl, 674, 398, 82, 44, u"ENTER", 0x00FFFFFFu, 0x25);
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
            /* Top bar: GO | CLOSE */
            if (x >= 568 && x < 664 && y >= 34 && y < 78) {
                if (g_match_cnt > 0) select_place(g_match_idx[0]);
                else g_search_mode = 0;
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
            }
            if (x >= 674 && x < 756 && y >= 34 && y < 78) {
                g_search_mode = 0; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
            }
            /* Result rows */
            if (y >= 90 && y < 280) {
                int row = (y - 90) / 38;
                if (row >= 0 && row < g_match_cnt) select_place(g_match_idx[row]);
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
            }
            /* Row 3 right controls: SPC | DEL | ENTER (only x >= 536 so Z..M fall through!) */
            if (y >= 398 && y < 442 && x >= 536) {
                if (x >= 536 && x < 596 && g_qlen < 18) { g_query[g_qlen++] = ' '; g_query[g_qlen] = 0; update_search(); }
                else if (x >= 602 && x < 668) { if (g_qlen > 0) g_query[--g_qlen] = 0; update_search(); }
                else if (x >= 674 && x < 756) {
                    if (g_match_cnt > 0) select_place(g_match_idx[0]);
                    else g_search_mode = 0;
                }
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
            }
            /* Letter keys */
            static const char *rows[3] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
            static const int rlens[3] = { 10, 9, 7 };
            for (int r = 0; r < 3; r++) {
                int kw = 64, gap = 6; int total = rlens[r] * kw + (rlens[r] - 1) * gap;
                int sx = (r == 2) ? 46 : (SCR_W - total) / 2, sy = 294 + r * 52;
                if (y >= sy && y < sy + 44) {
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
            if (x >= 26 && x < 118) { g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0; }
            if (x >= 126 && x < 244) { g_search_mode = 1; g_pin_mode = 0; update_search(); }
            else if (x >= 252 && x < 356) {
                if (g_pin_pending) { g_pin_pending = 0; g_dest_on = 0; g_pin_mode = 1; }
                else g_pin_mode = !g_pin_mode;
            }
            else if (x >= 364 && x < 474) g_follow = !g_follow;
            else if (x >= 482 && x < 560) { if (g_zidx > 0) g_zidx--; }
            else if (x >= 568 && x < 646) { if (g_zidx < 5) g_zidx++; }
            else if (x >= 654 && x < 774) {
                if (g_pin_pending) {
                    g_pin_pending = 0;
                    compute_route();
                    auto_frame_route();
                } else if (g_dest_on) {
                    g_dest_on = 0; g_pin_mode = 0; g_pin_pending = 0;
                    g_route_ok = 0; g_route_ecnt = 0;
                } else {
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
            g_dest_on = 1; g_pin_pending = 1; g_pin_mode = 0;
            g_route_ok = 0; g_route_ecnt = 0;
            scpy(g_dest_name, "Selected Pin", 28);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        g_dragging = 1; g_did_drag = 0; g_last_x = x; g_last_y = y; F(iSetCapture, H(*)(H))(h);
        return 0;
    }
    case 0x0200:
        if (g_dragging) {
            int x = (short)(lp & 0xFFFF), y = (short)((lp >> 16) & 0xFFFF);
            int dx = x - g_last_x, dy = y - g_last_y;
            if (dx > 2 || dx < -2 || dy > 2 || dy < -2) {
                g_follow = 0; g_did_drag = 1;
                int z = g_zooms[g_zidx], wx, wy;
                latlon_to_world_px(g_cam_lat, g_cam_lon, z, &wx, &wy);
                world_px_to_latlon(wx - dx, wy - dy, z, &g_cam_lat, &g_cam_lon);
                g_last_x = x; g_last_y = y;
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            }
        }
        return 0;
    case 0x0202:
        if (g_dragging) {
            int x = (short)(lp & 0xFFFF), y = (short)((lp >> 16) & 0xFFFF);
            g_dragging = 0; F(iReleaseCapture, int(*)(void))();
            if (!g_did_drag && !g_search_mode && !g_pin_mode && y < 414) {
                U now = F(iGetTickCount, U(*)(void))();
                int dx = x - g_last_tap_x, dy = y - g_last_tap_y;
                if (dx < 0) dx = -dx;
                if (dy < 0) dy = -dy;
                if (g_last_tap_tick && (now - g_last_tap_tick) < 350u && dx < 36 && dy < 36) {
                    /* Double-tap zooms IN centered right on the tapped spot */
                    if (g_zidx < 5) {
                        int z = g_zooms[g_zidx], cx, cy;
                        latlon_to_world_px(g_cam_lat, g_cam_lon, z, &cx, &cy);
                        world_px_to_latlon(cx - SCR_W / 2 + x, cy - SCR_H / 2 + y, z, &g_cam_lat, &g_cam_lon);
                        g_follow = 0;
                        g_zidx++;
                        F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
                    }
                    g_last_tap_tick = 0;
                } else {
                    g_last_tap_tick = now;
                    g_last_tap_x = x; g_last_tap_y = y;
                }
            }
        }
        return 0;
    case 0x0113: {
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"RVC WND", 0);
        int on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (on && !g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 0); g_hidden_rvc = 1; }
        else if (!on && g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 5); F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u); g_hidden_rvc = 0; }
        static int tick;
        if (!g_hidden_rvc && !g_dragging && !g_search_mode && ++tick >= 12) {
            tick = 0; poll_gps();
            if (g_dest_on && !g_pin_pending && g_has_fix) compute_route();
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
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
    g_gps_lat = g_cam_lat = 291492; g_gps_lon = g_cam_lon = 757217;
    wcpy(g_gps_txt, u"COM4: probing...", 64);
    open_pak_init();
    load_places_init();
    load_roads_init();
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

    g_fnt_spd  = make_font(42, 700);
    g_fnt_lbl  = make_font(13, 700);
    g_fnt_sub  = make_font(14, 600);
    g_fnt_tiny = make_font(11, 600);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidMapV6";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidMapV6", u"KWID Map", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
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
    F(iDeleteObject, int(*)(H))(g_fnt_sub);
    F(iDeleteObject, int(*)(H))(g_fnt_tiny);
    F(iDeleteDC, int(*)(H))(g_memdc);
    F(iDeleteObject, int(*)(H))(g_bmp);
    return 0;
}
#endif
