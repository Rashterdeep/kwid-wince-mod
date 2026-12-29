/* MAP.EXE — Offline Dark-Mode India Map & Live COM4 GPS Speedometer for Kwid MediaNav (LAN5200WR2).
 * Modeled after Suoliman/WindowsCE-car-mod guide 07-map.md.
 *
 * Features:
 *   - Loads pre-rendered dark-mode India map (\MD\KWID\MAP\india_map.raw, 800x480 RGB565)
 *   - Read-only NMEA parser on COM4: ($GPRMC / $GPGGA) — auto-tries 9600, 38400, 115200 baud
 *   - Plots glowing live cyan GPS position dot directly onto the map (pan/zoom supported!)
 *   - Translucent glass HUD card showing Live Speed (km/h), Lat/Lon, Satellites, Baud/Status
 *   - Saves raw COM4 NMEA sample to \MD\GPS_LOG.TXT when tapping "LOG"
 *   - Bottom glass dock: HOME | ZOOM- | ZOOM+ | LOG
 *   - HARD SAFETY: checks RVC WND every 100 ms & hides immediately when reversing.
 */

#ifdef HOST_PREVIEW
#include <stdio.h>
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

/* India map bounds matching india_map.raw generator */
#define LON_MIN_X100 6200
#define LON_MAX_X100 10300
#define LAT_MIN_X100 200
#define LAT_MAX_X100 3750

static u16 g_map[SCR_W * SCR_H];
static u16 g_fb[SCR_W * SCR_H];
static int g_zoom = 1;       /* 1x or 2x */
static int g_pan_x = 0, g_pan_y = 0;
static int g_has_fix = 0;
static int g_lat_x100 = 2861, g_lon_x100 = 7721; /* Default marker: New Delhi until GPS locks */
static int g_speed_kmh = 0;
static int g_sats = 0;
static int g_baud_found = 0;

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
            if (d2 <= r2) blend_px(cx + dx, cy + dy, r, g, b, a);
        }
}

static void compose_map(void) {
    if (g_zoom == 1) {
        memcpy(g_fb, g_map, SCR_W * SCR_H * 2);
    } else {
        int src_w = SCR_W / 2, src_h = SCR_H / 2;
        int sx0 = (SCR_W - src_w) / 2 + g_pan_x;
        int sy0 = (SCR_H - src_h) / 2 + g_pan_y;
        if (sx0 < 0) sx0 = 0; if (sx0 > SCR_W - src_w) sx0 = SCR_W - src_w;
        if (sy0 < 0) sy0 = 0; if (sy0 > SCR_H - src_h) sy0 = SCR_H - src_h;
        for (int y = 0; y < SCR_H; y++) {
            const u16 *row = &g_map[(sy0 + (y >> 1)) * SCR_W];
            u16 *dst = &g_fb[y * SCR_W];
            for (int x = 0; x < SCR_W; x++) dst[x] = row[sx0 + (x >> 1)];
        }
    }

    /* Plot GPS marker (pulsing cyan if live fix, amber if awaiting lock) */
    int mx = (g_lon_x100 - LON_MIN_X100) * SCR_W / (LON_MAX_X100 - LON_MIN_X100);
    int my = (LAT_MAX_X100 - g_lat_x100) * SCR_H / (LAT_MAX_X100 - LAT_MIN_X100);
    if (g_zoom == 2) {
        int sx0 = SCR_W / 4 + g_pan_x, sy0 = SCR_H / 4 + g_pan_y;
        if (sx0 < 0) sx0 = 0; if (sx0 > SCR_W / 2) sx0 = SCR_W / 2;
        if (sy0 < 0) sy0 = 0; if (sy0 > SCR_H / 2) sy0 = SCR_H / 2;
        mx = (mx - sx0) * 2;
        my = (my - sy0) * 2;
    }
    if (g_has_fix) {
        fill_circle(mx, my, 18, 34, 211, 238, 65);
        fill_circle(mx, my, 9,  56, 189, 248, 255);
        fill_circle(mx, my, 4, 255, 255, 255, 255);
    } else {
        fill_circle(mx, my, 14, 245, 158, 11, 70);
        fill_circle(mx, my, 6, 251, 191, 36, 230);
    }

    /* Top-left floating HUD: Speedometer + GPS Status */
    draw_rr(18, 18, 196, 138, 20, 12, 18, 30, 210);
    draw_rr_border(18, 18, 196, 138, 20, 56, 189, 248, 140);

    /* Bottom glass control dock */
    draw_rr(18, 412, 764, 50, 16, 12, 18, 30, 215);
    draw_rr_border(18, 412, 764, 50, 16, 56, 189, 248, 110);

    /* Dock pills */
    draw_rr(30, 420, 100, 34, 10, 30, 44, 66, 235);
    draw_rr_border(30, 420, 100, 34, 10, 255, 255, 255, 110);
    draw_rr(476, 420, 88, 34, 10, 24, 36, 56, 235);
    draw_rr_border(476, 420, 88, 34, 10, 56, 189, 248, 120);
    draw_rr(574, 420, 88, 34, 10, 24, 36, 56, 235);
    draw_rr_border(574, 420, 88, 34, 10, 56, 189, 248, 120);
    draw_rr(672, 420, 96, 34, 10, 16, 95, 78, 220);
    draw_rr_border(672, 420, 96, 34, 10, 52, 211, 153, 150);
}

#ifdef HOST_PREVIEW
int main(int argc, char **argv) {
    FILE *m = fopen("dist/KWID/MAP/india_map.raw", "rb");
    if (m) { fread(g_map, 1, SCR_W * SCR_H * 2, m); fclose(m); }
    compose_map();
    const char *out = argc > 1 ? argv[1] : "/tmp/map.ppm";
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
static int g_hidden_rvc, g_running = 1;
static int g_drag_x, g_drag_y;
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

/* Parse decimal integer from ASCII string */
static int p_int(const char *s, int n) {
    int v = 0;
    for (int i = 0; i < n && s[i] >= '0' && s[i] <= '9'; i++) v = v * 10 + (s[i] - '0');
    return v;
}

/* Parse NMEA ddmm.mmmm or dddmm.mmmm -> degrees * 100 */
static int parse_nmea_coord(const char *s, char hemi) {
    const char *dot = s;
    while (*dot && *dot != '.' && *dot != ',') dot++;
    int deg_len = (int)(dot - s) - 2;
    if (deg_len <= 0 || deg_len > 3) return 0;
    int deg = p_int(s, deg_len);
    int min = p_int(s + deg_len, 2);
    int frac = 0;
    if (*dot == '.' && dot[1] >= '0' && dot[1] <= '9') {
        frac = (dot[1] - '0') * 10;
        if (dot[2] >= '0' && dot[2] <= '9') frac += (dot[2] - '0');
    }
    /* Convert minutes (min + frac/100) to hundredths of degree: (min*100+frac)/60 */
    int res = deg * 100 + (min * 100 + frac) / 60;
    if (hemi == 'S' || hemi == 'W') res = -res;
    return res;
}

static void parse_nmea_line(const char *line) {
    /* Split comma-separated fields */
    const char *f[16]; int nf = 0;
    f[nf++] = line;
    for (const char *p = line; *p && nf < 16; p++) {
        if (*p == ',') f[nf++] = p + 1;
        if (*p == '*' || *p == '\r' || *p == '\n') break;
    }
    if (line[0] == '$' && line[3] == 'R' && line[4] == 'M' && line[5] == 'C' && nf >= 8) {
        if (f[2][0] == 'A') {
            g_has_fix = 1;
            g_lat_x100 = parse_nmea_coord(f[3], f[4][0]);
            g_lon_x100 = parse_nmea_coord(f[5], f[6][0]);
            int knots = p_int(f[7], 4);
            g_speed_kmh = (knots * 1852) / 1000;
        }
    } else if (line[0] == '$' && line[3] == 'G' && line[4] == 'G' && line[5] == 'A' && nf >= 8) {
        g_sats = p_int(f[7], 2);
        if (f[6][0] >= '1' && f[6][0] <= '2') {
            g_has_fix = 1;
            g_lat_x100 = parse_nmea_coord(f[2], f[3][0]);
            g_lon_x100 = parse_nmea_coord(f[4], f[5][0]);
        }
    }
}

static void poll_gps(int save_log) {
    static const U bauds[3] = { 9600, 38400, 115200 };
    U try_cnt = g_baud_found ? 1 : 3;
    char buf[384];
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
        if (h == (H)-1) { wcpy(g_gps_txt, u"COM4: busy or missing", 64); break; }
        DCB dcb; memset(&dcb, 0, sizeof(dcb)); dcb.DCBlength = sizeof(dcb);
        if (F(iGetCommState, int(*)(H, DCB *))(h, &dcb)) {
            dcb.BaudRate = b; dcb.ByteSize = 8; dcb.Parity = 0; dcb.StopBits = 0;
            F(iSetCommState, int(*)(H, DCB *))(h, &dcb);
        }
        COMMTIMEOUTS to = { 80, 0, save_log ? 800u : 220u, 0, 100 };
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
    else if (g_baud_found) wcpy(g_gps_txt, u"COM4 NMEA · Searching sats", 64);
    else if (save_log) wcpy(g_gps_txt, u"Saved \\MD\\GPS_LOG.TXT", 64);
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
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, s, -1, &rc, fmt);
}

static void paint_all(H dc) {
    compose_map();
    memcpy(g_dib, g_fb, SCR_W * SCR_H * 2);
    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
    F(iSetBkMode, int(*)(H, int))(dc, 1);

    wchar_t spd[10], sat[16];
    fmt_i(spd, g_speed_kmh);
    draw_txt(dc, g_fnt_spd, 30, 28, 92, 62, spd, 0x00FFFFFFu, 0x26);
    draw_txt(dc, g_fnt_lbl, 128, 56, 66, 26, u"km/h", 0x00FCE37Du, 0x24);
    draw_txt(dc, g_fnt_tiny, 34, 96, 166, 20, g_gps_txt, g_has_fix ? 0x0099D334u : 0x0024BFFBu, 0x24);
    sat[0]='S'; sat[1]='a'; sat[2]='t'; sat[3]='s'; sat[4]=':'; sat[5]=' ';
    fmt_i(sat + 6, g_sats);
    draw_txt(dc, g_fnt_tiny, 34, 118, 166, 20, sat, 0x00E1D5CBu, 0x24);

    draw_txt(dc, g_fnt_lbl, 30, 420, 100, 34, u"<  HOME", 0x00FFFFFFu, 0x25);
    draw_txt(dc, g_fnt_tiny, 148, 420, 316, 34, g_zoom == 2 ? u"2× Zoom · Drag map to pan" : u"India Offline Map · COM4 GPS", 0x00E1D5CBu, 0x24);
    draw_txt(dc, g_fnt_lbl, 476, 420, 88, 34, u"ZOOM -", 0x00FCE37Du, 0x25);
    draw_txt(dc, g_fnt_lbl, 574, 420, 88, 34, u"ZOOM +", 0x00FCE37Du, 0x25);
    draw_txt(dc, g_fnt_lbl, 672, 420, 96, 34, u"LOG GPS", 0x0099D334u, 0x25);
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
        g_drag_y = (lp >> 16) & 0xFFFF;
        return 0;
    case 0x0202: {
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        if (y >= 412) {
            if (x >= 30 && x < 130) { g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0; }
            if (x >= 476 && x < 564) { g_zoom = 1; g_pan_x = g_pan_y = 0; }
            else if (x >= 574 && x < 662) g_zoom = 2;
            else if (x >= 672 && x < 768) poll_gps(1);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        if (g_zoom == 2) {
            g_pan_x -= (x - g_drag_x) / 2;
            g_pan_y -= (y - g_drag_y) / 2;
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        }
        return 0;
    }
    case 0x0113: {
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"RVC WND", 0);
        int on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (on && !g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 0); g_hidden_rvc = 1; }
        else if (!on && g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 5); F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u); g_hidden_rvc = 0; }
        static int tick;
        if (!g_hidden_rvc && ++tick >= 12) {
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
    g_zoom = 1;
    g_lat_x100 = 2861; g_lon_x100 = 7721;
    wcpy(g_gps_txt, u"COM4: probing...", 64);

    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\KWID\\MAP\\india_map.raw", 0x80000000u, 1, 0, 3, 0, 0);
    if (f == (H)-1) f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\Storage Card4\\KWID\\MAP\\india_map.raw", 0x80000000u, 1, 0, 3, 0, 0);
    if (f != (H)-1) {
        U got = 0; F(iReadFile, int(*)(H, void *, U, U *, void *))(f, g_map, SCR_W * SCR_H * 2, &got, 0);
        F(iCloseHandle, int(*)(H))(f);
    }

    H sdc = F(iGetDC, H(*)(H))(0);
    BMI bi; memset(&bi, 0, sizeof(bi));
    bi.size = 40; bi.w = SCR_W; bi.h = -SCR_H; bi.planes = 1; bi.bpp = 16; bi.comp = 3;
    bi.masks[0] = 0xF800; bi.masks[1] = 0x07E0; bi.masks[2] = 0x001F;
    g_bmp = F(iCreateDIBSection, H(*)(H, const BMI *, U, void **, H, U))(sdc, &bi, 0, (void **)&g_dib, 0, 0);
    g_memdc = F(iCreateCompatibleDC, H(*)(H))(sdc);
    F(iReleaseDC, int(*)(H, H))(0, sdc);
    if (!g_bmp || !g_dib || !g_memdc) return 2;
    F(iSelectObject, H(*)(H, H))(g_memdc, g_bmp);

    g_fnt_spd  = make_font(56, 700);
    g_fnt_lbl  = make_font(14, 700);
    g_fnt_tiny = make_font(13, 400);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidMap";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidMap", u"KWID Map", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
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
        F(iSleep, void(*)(U))(30);
    }

    F(iKillTimer, int(*)(H, U))(g_hwnd, 1);
    F(iDeleteObject, int(*)(H))(g_fnt_spd);
    F(iDeleteObject, int(*)(H))(g_fnt_lbl);
    F(iDeleteObject, int(*)(H))(g_fnt_tiny);
    F(iDeleteDC, int(*)(H))(g_memdc);
    F(iDeleteObject, int(*)(H))(g_bmp);
    return 0;
}
#endif /* !HOST_PREVIEW */
