/* VIDEO.EXE v1.0 — Frosted Glass USB Video Browser & Launcher for Renault Kwid MediaNav
 * Scans \MD\KWID\VIDEO, \MD\VIDEO, \MD\MOVIES, \MD\KWID\MUSIC, and \MD\ for .mp4, .mkv, .avi
 * Launches SnurkPlayer.exe (GPL-3.0, m-a-x-s-e-e-l-i-g/SnurkPlayer v0.3.0) using its exact
 * unquoted UTF-16 path contract: \MD\...\file.mp4
 *
 * ZERO FLICKER (single offscreen DIB BitBlt) + RVC WND 100 ms reverse-camera safety.
 */

typedef unsigned short wchar_t;
typedef unsigned int U;
typedef unsigned short u16;
typedef unsigned char u8;
typedef void *H;

extern void *IAT[];
extern char __bss_start[], __bss_end[];

enum {
    iFindFirstFileW, iFindNextFileW, iFindClose,
    iCreateProcessW, iGetLocalTime,
    iFindWindowW, iIsWindowVisible,
    iRegisterClassW, iCreateWindowExW, iDefWindowProcW,
    iShowWindow, iSetWindowPos, iInvalidateRect,
    iBeginPaint, iEndPaint, iGetDC, iReleaseDC,
    iCreateCompatibleDC, iCreateDIBSection, iSelectObject, iBitBlt,
    iDeleteDC, iDeleteObject,
    iCreateFontIndirectW, iSetBkMode, iSetTextColor, iDrawTextW,
    iPeekMessageW, iTranslateMessage, iDispatchMessageW, iPostQuitMessage,
    iSetTimer, iKillTimer, iSleep,
    iCreateFileW, iReadFile, iCloseHandle,
};

#define F(i, T) ((T)IAT[i])

void *memset(void *d, int c, U n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, U n) {
    if (!(((U)d | (U)s | n) & 3u)) {
        U *dw = (U *)d; const U *sw = (const U *)s; U nw = n >> 2;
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
typedef struct { u16 year, month, dow, day, hour, minute, second, ms; } SYSTEMTIME;
typedef struct {
    int height, width, escapement, orientation, weight;
    u8 italic, underline, strikeout, charset, out_prec, clip_prec, quality, pitch;
    wchar_t face[32];
} LOGFONTW;
typedef struct { U lo, hi; } FT;
typedef struct {
    U attr; FT ctime, atime, wtime; U sz_hi, sz_lo, oid;
    wchar_t name[260];
} WIN32_FIND_DATAW;
typedef struct { H proc, thread; U pid, tid; } PROCINFO;

#define SCR_W 800
#define SCR_H 480
#define MAX_VIDS 64
#define ROWS_PER_PAGE 6

static H g_hwnd, g_memdc, g_bmp;
static u16 *g_dib;
static u16 g_bg[SCR_W * SCR_H];
static int g_bg_ok = 0, g_light = 0;
static H g_fnt_big, g_fnt_mid, g_fnt_sm, g_fnt_tiny;
static int g_running = 1, g_hidden_rvc = 0;

static wchar_t g_path[MAX_VIDS][260];
static wchar_t g_name[MAX_VIDS][80];
static U g_size_mb[MAX_VIDS];
static u8 g_ext[MAX_VIDS]; /* 1=MP4, 2=MKV, 3=AVI */
static int g_cnt = 0, g_scroll = 0;
static wchar_t g_status[96];

static int wlen(const wchar_t *s) { int i = 0; while (s[i]) i++; return i; }
static void wcpy(wchar_t *d, const wchar_t *s, int m) { int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0; }
static void wcat(wchar_t *d, const wchar_t *s, int m) {
    int l = wlen(d), i = 0;
    while (s[i] && l + i < m - 1) { d[l + i] = s[i]; i++; }
    d[l + i] = 0;
}
static void fmt_u_w(wchar_t *o, U v) {
    wchar_t t[12]; int i = 0, j = 0; if (!v) { o[0] = '0'; o[1] = 0; return; }
    while (v) { t[i++] = (wchar_t)('0' + (v % 10)); v /= 10; }
    while (i) o[j++] = t[--i]; o[j] = 0;
}
static int weq_i(const wchar_t *a, const wchar_t *b) {
    while (*a && *b) {
        wchar_t ca = (*a >= 'A' && *a <= 'Z') ? (*a + 32) : *a;
        wchar_t cb = (*b >= 'A' && *b <= 'Z') ? (*b + 32) : *b;
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == 0 && *b == 0;
}
static int get_vid_ext(const wchar_t *fn) {
    int l = wlen(fn);
    if (l < 5 || fn[l - 4] != '.') return 0;
    wchar_t e0 = fn[l - 3] | 32, e1 = fn[l - 2] | 32, e2 = fn[l - 1] | 32;
    if (e0 == 'm' && e1 == 'p' && e2 == '4') return 1;
    if (e0 == 'm' && e1 == 'k' && e2 == 'v') return 2;
    if (e0 == 'a' && e1 == 'v' && e2 == 'i') return 3;
    return 0;
}

static int already_added(const wchar_t *p) {
    for (int i = 0; i < g_cnt; i++) if (weq_i(g_path[i], p)) return 1;
    return 0;
}

static void scan_dir(const wchar_t *dir) {
    if (g_cnt >= MAX_VIDS) return;
    wchar_t pat[260]; wcpy(pat, dir, 260); wcat(pat, u"\\*.*", 260);
    WIN32_FIND_DATAW fd; memset(&fd, 0, sizeof(fd));
    H h = F(iFindFirstFileW, H(*)(const wchar_t *, WIN32_FIND_DATAW *))(pat, &fd);
    if (h == (H)-1) return;
    do {
        if (fd.attr & 0x10u) continue;
        if (fd.name[0] == '.') continue;
        int ext = get_vid_ext(fd.name);
        if (!ext) continue;
        wchar_t full[260]; wcpy(full, dir, 260); wcat(full, u"\\", 260); wcat(full, fd.name, 260);
        if (wlen(full) >= 258 || already_added(full)) continue;
        if (g_cnt >= MAX_VIDS) break;
        wcpy(g_path[g_cnt], full, 260);
        wcpy(g_name[g_cnt], fd.name, 80);
        g_size_mb[g_cnt] = (fd.sz_hi << 12) | (fd.sz_lo >> 20);
        if (g_size_mb[g_cnt] == 0 && fd.sz_lo > 0) g_size_mb[g_cnt] = 1;
        g_ext[g_cnt] = (u8)ext;
        g_cnt++;
    } while (F(iFindNextFileW, int(*)(H, WIN32_FIND_DATAW *))(h, &fd));
    F(iFindClose, int(*)(H))(h);
}

static void rescan_videos(void) {
    g_cnt = 0; g_scroll = 0;
    scan_dir(u"\\MD\\KWID\\VIDEO");
    scan_dir(u"\\MD\\VIDEO");
    scan_dir(u"\\MD\\MOVIES");
    scan_dir(u"\\MD\\KWID\\MUSIC");
    scan_dir(u"\\MD");
    if (g_cnt == 0)
        wcpy(g_status, u"Copy .mp4, .mkv, or .avi videos to \\MD\\KWID\\VIDEO\\", 96);
    else {
        fmt_u_w(g_status, (U)g_cnt);
        wcat(g_status, g_cnt == 1 ? u" video ready  -  Tap any row to play (SnurkPlayer)" : u" videos ready  -  Tap any row to play (SnurkPlayer)", 96);
    }
}

static void load_theme_and_bg(void) {
    H tf = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\KWID\\theme.txt", 0x80000000u, 1, 0, 3, 0, 0);
    if (tf != (H)-1) {
        char c = '0'; U g = 0; F(iReadFile, int(*)(H, void *, U, U *, void *))(tf, &c, 1, &g, 0);
        F(iCloseHandle, int(*)(H))(tf); if (g == 1) g_light = (c == '1');
    }
    const wchar_t *p1 = g_light ? u"\\MD\\KWID\\apps_light.raw" : u"\\MD\\KWID\\apps_dark.raw";
    const wchar_t *p2 = g_light ? u"\\Storage Card4\\KWID\\apps_light.raw" : u"\\Storage Card4\\KWID\\apps_dark.raw";
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(p1, 0x80000000u, 1, 0, 3, 0, 0);
    if (f == (H)-1) f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(p2, 0x80000000u, 1, 0, 3, 0, 0);
    if (f != (H)-1) {
        U got = 0;
        F(iReadFile, int(*)(H, void *, U, U *, void *))(f, g_bg, SCR_W * SCR_H * 2, &got, 0);
        F(iCloseHandle, int(*)(H))(f);
        g_bg_ok = (got == SCR_W * SCR_H * 2);
    }
}

static int launch_video(int idx) {
    if (idx < 0 || idx >= g_cnt) return 0;
    /* SnurkPlayer requires unquoted raw UTF-16 path starting with \MD\ */
    PROCINFO pi; memset(&pi, 0, sizeof(pi));
    int ok = F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
        u"\\MD\\SnurkPlayer.exe", g_path[idx], 0, 0, 0, 0, 0, 0, 0, &pi
    );
    if (!ok) {
        memset(&pi, 0, sizeof(pi));
        ok = F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
            u"\\Storage Card4\\KWID\\SnurkPlayer.exe", g_path[idx], 0, 0, 0, 0, 0, 0, 0, &pi
        );
    }
    if (ok) {
        if (pi.proc) F(iCloseHandle, int(*)(H))(pi.proc);
        if (pi.thread) F(iCloseHandle, int(*)(H))(pi.thread);
        wcpy(g_status, u"Playing: ", 96); wcat(g_status, g_name[idx], 96);
    } else {
        wcpy(g_status, u"SnurkPlayer.exe missing on \\MD\\ or Storage Card4\\KWID\\", 96);
    }
    return ok;
}

static u16 rgb565(int r, int g, int b) { return (u16)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
static void draw_rr(int x, int y, int w, int h, int rad, int r, int g, int b, int a) {
    int ia = 255 - a;
    for (int j = y; j < y + h; j++) {
        if (j < 0 || j >= SCR_H) continue;
        for (int i = x; i < x + w; i++) {
            if (i < 0 || i >= SCR_W) continue;
            int dx = i < x + rad ? (x + rad - i) : (i >= x + w - rad ? (i - (x + w - rad - 1)) : 0);
            int dy = j < y + rad ? (y + rad - j) : (j >= y + h - rad ? (j - (y + h - rad - 1)) : 0);
            if (dx * dx + dy * dy <= rad * rad) {
                if (a >= 250) { g_dib[j * SCR_W + i] = rgb565(r, g, b); continue; }
                u16 p = g_dib[j * SCR_W + i];
                int pr = ((p >> 11) & 0x1F) * 255 / 31;
                int pg = ((p >> 5) & 0x3F) * 255 / 63;
                int pb = (p & 0x1F) * 255 / 31;
                g_dib[j * SCR_W + i] = rgb565((r * a + pr * ia) / 255, (g * a + pg * ia) / 255, (b * a + pb * ia) / 255);
            }
        }
    }
}
static void draw_rr_border(int x, int y, int w, int h, int rad, int r, int g, int b, int a) {
    int r2 = rad * rad, ri2 = (rad - 1) * (rad - 1);
    for (int j = y; j < y + h; j++) {
        if (j < 0 || j >= SCR_H) continue;
        int dy = j < y + rad ? (y + rad - j) : (j >= y + h - rad ? (j - (y + h - rad - 1)) : 0);
        for (int i = x; i < x + w; i++) {
            if (i < 0 || i >= SCR_W) continue;
            int dx = i < x + rad ? (x + rad - i) : (i >= x + w - rad ? (i - (x + w - rad - 1)) : 0);
            int d2 = dx * dx + dy * dy;
            int edge = (dx == 0 && dy == 0) ? (i == x || i == x + w - 1 || j == y || j == y + h - 1) : (d2 <= r2 && d2 >= ri2);
            if (!edge) continue;
            u16 p = g_dib[j * SCR_W + i];
            int ia = 255 - a;
            int pr = ((p >> 11) & 0x1F) * 255 / 31;
            int pg = ((p >> 5) & 0x3F) * 255 / 63;
            int pb = (p & 0x1F) * 255 / 31;
            g_dib[j * SCR_W + i] = rgb565((r * a + pr * ia) / 255, (g * a + pg * ia) / 255, (b * a + pb * ia) / 255);
        }
    }
}
static void draw_txt(H dc, H fnt, int x, int y, int w, int h, const wchar_t *s, U bgr, U fmt) {
    RECT rc; rc.left = x; rc.top = y; rc.right = x + w; rc.bottom = y + h;
    F(iSelectObject, H(*)(H, H))(dc, fnt); F(iSetTextColor, U(*)(H, U))(dc, bgr);
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, s, -1, &rc, fmt | 0x800u);
}
static H make_font(int h, int w) { LOGFONTW lf; memset(&lf, 0, sizeof(lf)); lf.height = -h; lf.weight = w; lf.quality = 4; wcpy(lf.face, u"Tahoma", 32); return F(iCreateFontIndirectW, H(*)(const LOGFONTW *))(&lf); }

static void paint_all(H dc) {
    if (g_bg_ok) {
        memcpy(g_dib, g_bg, SCR_W * SCR_H * 2);
        /* Strong matte overlay so underlying Apps Drawer icons never bleed through */
        draw_rr(0, 0, SCR_W, SCR_H, 0, g_light ? 236 : 11, g_light ? 240 : 14, g_light ? 246 : 22, g_light ? 238 : 236);
    } else {
        u16 bg = rgb565(g_light ? 236 : 11, g_light ? 240 : 14, g_light ? 246 : 22);
        for (int i = 0; i < SCR_W * SCR_H; i++) g_dib[i] = bg;
    }

    int card_r = g_light ? 255 : 20, card_g = g_light ? 255 : 26, card_b = g_light ? 255 : 38;
    int card_a = g_light ? 242 : 238;
    int br_r = g_light ? 190 : 255, br_g = g_light ? 202 : 255, br_b = g_light ? 218 : 255, br_a = g_light ? 90 : 38;
    U c_main = g_light ? 0x00241810u : 0x00FFFFFFu;
    U c_sub  = g_light ? 0x00645040u : 0x00B8C5D6u;
    U c_acc  = g_light ? 0x00EB6325u : 0x00F8BD38u;

    /* Header bar */
    draw_rr(24, 16, 752, 56, 18, card_r, card_g, card_b, card_a);
    draw_rr_border(24, 16, 752, 56, 18, br_r, br_g, br_b, br_a);
    draw_rr(36, 26, 108, 36, 12, g_light ? 226 : 42, g_light ? 232 : 52, g_light ? 240 : 72, 245);
    draw_rr(654, 26, 108, 36, 12, 37, 99, 235, 240);

    /* Main video list */
    draw_rr(24, 84, 752, 328, 20, card_r, card_g, card_b, card_a);
    draw_rr_border(24, 84, 752, 328, 20, br_r, br_g, br_b, br_a);
    if (g_cnt == 0) {
        draw_rr(110, 174, 580, 140, 18, g_light ? 240 : 30, g_light ? 244 : 38, g_light ? 250 : 54, 242);
        draw_rr_border(110, 174, 580, 140, 18, br_r, br_g, br_b, br_a);
    } else {
        for (int i = 0; i < ROWS_PER_PAGE; i++) {
            int idx = g_scroll + i;
            if (idx >= g_cnt) break;
            int ry = 100 + i * 50;
            draw_rr(40, ry, 720, 44, 12, g_light ? 238 : 32, g_light ? 242 : 40, g_light ? 248 : 56, 242);
            draw_rr_border(40, ry, 720, 44, 12, br_r, br_g, br_b, g_light ? 70 : 28);
            int br = 37, bg = 99, bb = 235;
            if (g_ext[idx] == 2) { br = 124; bg = 58; bb = 237; }
            else if (g_ext[idx] == 3) { br = 16; bg = 160; bb = 128; }
            draw_rr(52, ry + 10, 52, 24, 8, br, bg, bb, 250);
            /* Emerald PLAY pill on right of each row */
            draw_rr(692, ry + 9, 56, 26, 10, 16, 160, 128, 240);
        }
    }

    /* Footer controls */
    draw_rr(24, 424, 466, 40, 14, card_r, card_g, card_b, card_a);
    draw_rr_border(24, 424, 466, 40, 14, br_r, br_g, br_b, br_a);
    draw_rr(502, 424, 86, 40, 14, g_light ? 226 : 42, g_light ? 232 : 52, g_light ? 240 : 72, 245);
    draw_rr(598, 424, 86, 40, 14, g_light ? 226 : 42, g_light ? 232 : 52, g_light ? 240 : 72, 245);
    draw_rr(694, 424, 82, 40, 14, 190, 52, 68, 240);

    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);
    draw_txt(g_memdc, g_fnt_sm, 36, 26, 108, 36, u"< Back", c_main, 0x25);
    draw_txt(g_memdc, g_fnt_big, 158, 19, 484, 30, u"USB Video Player", c_main, 0x25);
    draw_txt(g_memdc, g_fnt_tiny, 158, 47, 484, 18, u"Tip: Convert to 400x240 Baseline MP4 for smooth 24 fps playback", c_acc, 0x25);
    draw_txt(g_memdc, g_fnt_sm, 654, 26, 108, 36, u"Refresh", 0x00FFFFFFu, 0x25);

    if (g_cnt == 0) {
        draw_txt(g_memdc, g_fnt_mid, 130, 198, 540, 32, u"No videos found on USB drive (\\MD\\)", c_main, 0x25);
        draw_txt(g_memdc, g_fnt_sm, 130, 238, 540, 44, u"Copy .mp4, .mkv, or .avi files into \\MD\\KWID\\VIDEO\\\nUse 400x240 H.264 Baseline (no B-frames) for smooth playback.", c_sub, 0x05);
    } else {
        for (int i = 0; i < ROWS_PER_PAGE; i++) {
            int idx = g_scroll + i;
            if (idx >= g_cnt) break;
            int ry = 100 + i * 50;
            const wchar_t *ext_s = g_ext[idx] == 1 ? u"MP4" : (g_ext[idx] == 2 ? u"MKV" : u"AVI");
            draw_txt(g_memdc, g_fnt_tiny, 52, ry + 10, 52, 24, ext_s, 0x00FFFFFFu, 0x25);
            draw_txt(g_memdc, g_fnt_mid, 118, ry, 492, 44, g_name[idx], c_main, 0x24);
            wchar_t sz[20]; fmt_u_w(sz, g_size_mb[idx]); wcat(sz, u" MB", 20);
            draw_txt(g_memdc, g_fnt_tiny, 612, ry, 72, 44, sz, c_sub, 0x26);
            draw_txt(g_memdc, g_fnt_tiny, 692, ry + 9, 56, 26, u"PLAY >", 0x00FFFFFFu, 0x25);
        }
    }

    draw_txt(g_memdc, g_fnt_tiny, 38, 424, 440, 40, g_status, c_sub, 0x24);
    draw_txt(g_memdc, g_fnt_sm, 502, 424, 86, 40, u"Up", c_main, 0x25);
    draw_txt(g_memdc, g_fnt_sm, 598, 424, 86, 40, u"Down", c_main, 0x25);
    draw_txt(g_memdc, g_fnt_sm, 694, 424, 82, 40, u"Close", 0x00FFFFFFu, 0x25);

    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    (void)wp;
    switch (msg) {
    case 0x0014: return 1;
    case 0x000F: {
        PAINTSTRUCT ps; H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        paint_all(dc); F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps); return 0;
    }
    case 0x0201: {
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        if (y >= 24 && y < 68) {
            if (x >= 32 && x < 148) { g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0; }
            if (x >= 650 && x < 766) { rescan_videos(); F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0; }
        }
        if (y >= 424 && y < 464) {
            if (x >= 502 && x < 588) { if (g_scroll >= ROWS_PER_PAGE) g_scroll -= ROWS_PER_PAGE; else g_scroll = 0; }
            else if (x >= 598 && x < 684) { if (g_scroll + ROWS_PER_PAGE < g_cnt) g_scroll += ROWS_PER_PAGE; }
            else if (x >= 694 && x < 776) { g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0; }
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
        }
        if (y >= 100 && y < 100 + ROWS_PER_PAGE * 50 && x >= 40 && x < 760) {
            int row = (y - 100) / 50;
            int idx = g_scroll + row;
            if (idx >= 0 && idx < g_cnt) {
                launch_video(idx);
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            }
        }
        return 0;
    }
    case 0x0113: {
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"RVC WND", 0);
        int on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (on && !g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 0); g_hidden_rvc = 1; }
        else if (!on && g_hidden_rvc) {
            F(iShowWindow, int(*)(H, int))(h, 5);
            F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u);
            g_hidden_rvc = 0;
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
    load_theme_and_bg();
    rescan_videos();

    H sdc = F(iGetDC, H(*)(H))(0);
    BMI bi; memset(&bi, 0, sizeof(bi));
    bi.size = 40; bi.w = SCR_W; bi.h = -SCR_H; bi.planes = 1; bi.bpp = 16; bi.comp = 3;
    bi.masks[0] = 0xF800; bi.masks[1] = 0x07E0; bi.masks[2] = 0x001F;
    g_bmp = F(iCreateDIBSection, H(*)(H, const BMI *, U, void **, H, U))(sdc, &bi, 0, (void **)&g_dib, 0, 0);
    g_memdc = F(iCreateCompatibleDC, H(*)(H))(sdc);
    F(iReleaseDC, int(*)(H, H))(0, sdc);
    if (!g_bmp || !g_dib || !g_memdc) return 2;
    F(iSelectObject, H(*)(H, H))(g_memdc, g_bmp);

    g_fnt_big  = make_font(20, 700);
    g_fnt_mid  = make_font(16, 600);
    g_fnt_sm   = make_font(13, 600);
    g_fnt_tiny = make_font(11, 600);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidVideoV1";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidVideoV1", u"KWID Videos", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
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
        F(iSleep, void(*)(U))(20);
    }
    F(iKillTimer, int(*)(H, U))(g_hwnd, 1);
    F(iDeleteObject, int(*)(H))(g_fnt_big);
    F(iDeleteObject, int(*)(H))(g_fnt_mid);
    F(iDeleteObject, int(*)(H))(g_fnt_sm);
    F(iDeleteObject, int(*)(H))(g_fnt_tiny);
    F(iDeleteDC, int(*)(H))(g_memdc);
    F(iDeleteObject, int(*)(H))(g_bmp);
    return 0;
}
