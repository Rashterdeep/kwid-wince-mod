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

#include "../common/audio_session.h"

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
    iWriteFile, iSetFilePointer, iGetTickCount,
    iPostMessageW, iSetForegroundWindow,
    iLoadLibraryW, iFreeLibrary,
    iwaveOutGetNumDevs, iwaveOutOpen, iwaveOutClose, iwaveOutGetVolume, iwaveOutSetVolume,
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
typedef struct {
    u16 wFormatTag, nChannels; U nSamplesPerSec, nAvgBytesPerSec;
    u16 nBlockAlign, wBitsPerSample, cbSize;
} WAVEFORMATEX;

#define SCR_W 800
#define SCR_H 480
#define MAX_VIDS 64
#define ROWS_PER_PAGE 5
#define ROW_Y0 94
#define ROW_H  56
#define ROW_STEP 62

static H g_hwnd, g_memdc, g_bmp;
static u16 *g_dib;
static u16 g_bg[SCR_W * SCR_H];
static int g_bg_ok = 0, g_light = 0, g_dshow_ok = 0;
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

static void fmt_u_a(char *o, U v) {
    char t[12]; int i = 0, j = 0; if (!v) { o[0] = '0'; o[1] = 0; return; }
    while (v) { t[i++] = (char)('0' + (v % 10)); v /= 10; }
    while (i) o[j++] = t[--i]; o[j] = 0;
}
static void log_line_to(const wchar_t *path, const char *tag, U val) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(path, 0x40000000u, 0, 0, 4, 0x80, 0);
    if (f == (H)-1) return;
    U sz = F(iSetFilePointer, U(*)(H, int, int *, U))(f, 0, 0, 2);
    if (sz > KWID_LOG_MAX_BYTES) F(iSetFilePointer, U(*)(H, int, int *, U))(f, 0, 0, 0);
    char b[160]; int p = 0;
    b[p++] = '[';
    char ts[12]; fmt_u_a(ts, F(iGetTickCount, U(*)(void))());
    for (int i = 0; ts[i] && p < 140; i++) b[p++] = ts[i];
    b[p++] = ']'; b[p++] = ' ';
    for (int i = 0; tag[i] && p < 140; i++) b[p++] = tag[i];
    b[p++] = '=';
    char vs[12]; fmt_u_a(vs, val);
    for (int i = 0; vs[i] && p < 156; i++) b[p++] = vs[i];
    b[p++] = '\r'; b[p++] = '\n';
    U w = 0; F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, b, (U)p, &w, 0);
    F(iCloseHandle, int(*)(H))(f);
}

/* Check read-only whether quartz.dll (DirectShow) exists on this head unit */
static void probe_dshow(void) {
    H q = F(iLoadLibraryW, H(*)(const wchar_t *))(u"quartz.dll");
    if (q) {
        g_dshow_ok = 1;
        F(iFreeLibrary, int(*)(H))(q);
    } else {
        g_dshow_ok = 0;
    }
    log_line_to(KWID_VIDEO_LOG_PATH, "VIDEO_DSHOW_QUARTZ", (U)g_dshow_ok);
}

/* Single audio-session handoff: release PLAYER.EXE and ensure DEV 0 is unmuted & free */
static void ensure_audio_handoff(void) {
    H pw = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_CLS_PLAYER, 0);
    if (pw) {
        F(iPostMessageW, int(*)(H, U, U, int))(pw, KWID_MSG_RELEASE_AUDIO, 0, 0);
        log_line_to(KWID_AUDIO_LOG_PATH, "VIDEO_SENT_RELEASE_TO_PLAYER", 1);
        F(iSleep, void(*)(U))(250);
    }
    U devs = F(iwaveOutGetNumDevs, U(*)(void))();
    log_line_to(KWID_AUDIO_LOG_PATH, "VIDEO_PREP_NUMDEVS", devs);
    if (devs > 0) {
        WAVEFORMATEX wfx; memset(&wfx, 0, sizeof(wfx));
        wfx.wFormatTag = 1; wfx.nChannels = 2; wfx.nSamplesPerSec = 48000u;
        wfx.wBitsPerSample = 16; wfx.nBlockAlign = 4; wfx.nAvgBytesPerSec = 192000u;
        H th = 0;
        U rc = F(iwaveOutOpen, U(*)(H *, U, const WAVEFORMATEX *, U, U, U))(&th, 0, &wfx, 0, 0, 0);
        log_line_to(KWID_AUDIO_LOG_PATH, "VIDEO_PREP_DEV0_OPEN", rc);
        if (rc == 0 && th) {
            U vol = 0;
            F(iwaveOutGetVolume, U(*)(H, U *))(th, &vol);
            log_line_to(KWID_AUDIO_LOG_PATH, "VIDEO_PREP_DEV0_PREVOL", vol);
            if (vol == 0) {
                U vrc = F(iwaveOutSetVolume, U(*)(H, U))(th, 0xFFFFFFFFu);
                log_line_to(KWID_AUDIO_LOG_PATH, "VIDEO_PREP_UNMUTE_RC", vrc);
            }
            F(iwaveOutClose, U(*)(H))(th);
            log_line_to(KWID_AUDIO_LOG_PATH, "VIDEO_PREP_DEV0_CLOSED", 0);
        }
    }
}

static int launch_video(int idx) {
    if (idx < 0 || idx >= g_cnt) return 0;
    ensure_audio_handoff();
    /* Close any prior SnurkPlayer window so it releases DEV 0 cleanly */
    H old_sp = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_CLS_SNURK, 0);
    if (old_sp) {
        F(iPostMessageW, int(*)(H, U, U, int))(old_sp, KWID_WM_CLOSE, 0, 0);
        F(iSleep, void(*)(U))(250);
    }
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
    log_line_to(KWID_VIDEO_LOG_PATH, "VIDEO_LAUNCH_SNURK_OK", (U)ok);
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

    /* Header bar (>= 56 px tall buttons for resistive touch accuracy) */
    draw_rr(20, 12, 760, 68, 18, card_r, card_g, card_b, card_a);
    draw_rr_border(20, 12, 760, 68, 18, br_r, br_g, br_b, br_a);
    draw_rr(28, 18, 118, 56, 14, g_light ? 226 : 42, g_light ? 232 : 52, g_light ? 240 : 72, 245);
    draw_rr(654, 18, 118, 56, 14, 37, 99, 235, 240);

    /* Main video list — 5 large 56 px tall rows */
    draw_rr(20, 86, 760, 322, 20, card_r, card_g, card_b, card_a);
    draw_rr_border(20, 86, 760, 322, 20, br_r, br_g, br_b, br_a);
    if (g_cnt == 0) {
        draw_rr(96, 168, 608, 150, 18, g_light ? 240 : 30, g_light ? 244 : 38, g_light ? 250 : 54, 242);
        draw_rr_border(96, 168, 608, 150, 18, br_r, br_g, br_b, br_a);
    } else {
        for (int i = 0; i < ROWS_PER_PAGE; i++) {
            int idx = g_scroll + i;
            if (idx >= g_cnt) break;
            int ry = ROW_Y0 + i * ROW_STEP;
            draw_rr(32, ry, 736, ROW_H, 14, g_light ? 238 : 32, g_light ? 242 : 40, g_light ? 248 : 56, 242);
            draw_rr_border(32, ry, 736, ROW_H, 14, br_r, br_g, br_b, g_light ? 70 : 28);
            int br = 37, bg = 99, bb = 235;
            if (g_ext[idx] == 2) { br = 124; bg = 58; bb = 237; }
            else if (g_ext[idx] == 3) { br = 16; bg = 160; bb = 128; }
            draw_rr(46, ry + 14, 56, 28, 8, br, bg, bb, 250);
            /* Emerald PLAY pill (>= 40 px inner badge inside 56 px row) */
            draw_rr(680, ry + 8, 76, 40, 12, 16, 160, 128, 240);
        }
    }

    /* Footer controls — 56 px tall touch targets */
    draw_rr(20, 414, 468, 56, 16, card_r, card_g, card_b, card_a);
    draw_rr_border(20, 414, 468, 56, 16, br_r, br_g, br_b, br_a);
    draw_rr(496, 414, 90, 56, 14, g_light ? 226 : 42, g_light ? 232 : 52, g_light ? 240 : 72, 245);
    draw_rr(594, 414, 90, 56, 14, g_light ? 226 : 42, g_light ? 232 : 52, g_light ? 240 : 72, 245);
    draw_rr(692, 414, 88, 56, 14, 190, 52, 68, 240);

    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);
    draw_txt(g_memdc, g_fnt_mid, 28, 18, 118, 56, u"< Back", c_main, 0x25);
    draw_txt(g_memdc, g_fnt_big, 156, 18, 488, 30, u"USB Video Player", c_main, 0x25);
    draw_txt(g_memdc, g_fnt_tiny, 156, 48, 488, 20,
        g_dshow_ok ? u"Convert videos to 400x240 Baseline MP4 for smooth playback (DS: found)"
                   : u"Convert videos to 400x240 Baseline MP4 for smooth playback (DS: absent)",
        c_acc, 0x25);
    draw_txt(g_memdc, g_fnt_mid, 654, 18, 118, 56, u"Refresh", 0x00FFFFFFu, 0x25);

    if (g_cnt == 0) {
        draw_txt(g_memdc, g_fnt_big, 112, 192, 576, 36, u"No videos found on USB drive (\\MD\\)", c_main, 0x25);
        draw_txt(g_memdc, g_fnt_sm, 112, 236, 576, 54,
            u"Copy .mp4, .mkv, or .avi files into \\MD\\KWID\\VIDEO\\\n"
            u"Use tools\\convert_video_for_kwid.bat on PC (400x240 H.264 Baseline)\n"
            u"for smooth 20-24 fps playback on this head unit.",
            c_sub, 0x05);
    } else {
        for (int i = 0; i < ROWS_PER_PAGE; i++) {
            int idx = g_scroll + i;
            if (idx >= g_cnt) break;
            int ry = ROW_Y0 + i * ROW_STEP;
            const wchar_t *ext_s = g_ext[idx] == 1 ? u"MP4" : (g_ext[idx] == 2 ? u"MKV" : u"AVI");
            draw_txt(g_memdc, g_fnt_tiny, 46, ry + 14, 56, 28, ext_s, 0x00FFFFFFu, 0x25);
            draw_txt(g_memdc, g_fnt_mid, 114, ry, 488, ROW_H, g_name[idx], c_main, 0x24);
            wchar_t sz[20]; fmt_u_w(sz, g_size_mb[idx]); wcat(sz, u" MB", 20);
            draw_txt(g_memdc, g_fnt_sm, 606, ry, 68, ROW_H, sz, c_sub, 0x26);
            draw_txt(g_memdc, g_fnt_sm, 680, ry + 8, 76, 40, u"PLAY >", 0x00FFFFFFu, 0x25);
        }
    }

    draw_txt(g_memdc, g_fnt_sm, 36, 414, 438, 56, g_status, c_sub, 0x24);
    draw_txt(g_memdc, g_fnt_mid, 496, 414, 90, 56, u"Up", c_main, 0x25);
    draw_txt(g_memdc, g_fnt_mid, 594, 414, 90, 56, u"Down", c_main, 0x25);
    draw_txt(g_memdc, g_fnt_mid, 692, 414, 88, 56, u"Close", 0x00FFFFFFu, 0x25);

    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    switch (msg) {
    case 0x0014: return 1;
    case KWID_MSG_RELEASE_AUDIO: {
        H sp = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_CLS_SNURK, 0);
        if (sp) F(iPostMessageW, int(*)(H, U, U, int))(sp, KWID_WM_CLOSE, 0, 0);
        log_line_to(KWID_AUDIO_LOG_PATH, "VIDEO_RECV_RELEASE_AUDIO", 1);
        return 0;
    }
    case KWID_WM_ACTIVATE:
        log_line_to(KWID_VIDEO_LOG_PATH, "VIDEO_WM_ACTIVATE", wp & 0xFFFFu);
        return 0;
    case 0x000F: {
        PAINTSTRUCT ps; H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        paint_all(dc); F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps); return 0;
    }
    case 0x0201: {
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        if (y >= 12 && y < 80) {
            if (x >= 20 && x < 152) { g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0; }
            if (x >= 648 && x < 780) { rescan_videos(); F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0; }
        }
        if (y >= 414 && y < 474) {
            if (x >= 496 && x < 588) { if (g_scroll >= ROWS_PER_PAGE) g_scroll -= ROWS_PER_PAGE; else g_scroll = 0; }
            else if (x >= 594 && x < 686) { if (g_scroll + ROWS_PER_PAGE < g_cnt) g_scroll += ROWS_PER_PAGE; }
            else if (x >= 692 && x < 780) { g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0; }
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0;
        }
        if (y >= ROW_Y0 && y < ROW_Y0 + ROWS_PER_PAGE * ROW_STEP && x >= 32 && x < 768) {
            int row = (y - ROW_Y0) / ROW_STEP;
            int idx = g_scroll + row;
            if (idx >= 0 && idx < g_cnt) {
                launch_video(idx);
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            }
        }
        return 0;
    }
    case 0x0113: {
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_RVC_CLS, 0);
        int on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (on && !g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 0); g_hidden_rvc = 1; }
        else if (!on && g_hidden_rvc) {
            F(iShowWindow, int(*)(H, int))(h, 5);
            F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u);
            g_hidden_rvc = 0;
        }
        return 0;
    }
    case KWID_WM_CLOSE:
        g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0;
    case KWID_WM_DESTROY:
        F(iPostQuitMessage, void(*)(int))(0); return 0;
    }
    return F(iDefWindowProcW, int(*)(H, U, U, int))(h, msg, wp, lp);
}

__attribute__((section(".text.entry")))
int entry(H inst, H prev, const wchar_t *cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    memset(__bss_start, 0, (U)(__bss_end - __bss_start));

    /* Single-instance guard: bring existing VIDEO.EXE window forward instead of duplicating */
    H existing = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_CLS_VIDEO, 0);
    if (existing) {
        F(iShowWindow, int(*)(H, int))(existing, 5);
        F(iSetForegroundWindow, int(*)(H))(existing);
        return 0;
    }

    probe_dshow();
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
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = KWID_CLS_VIDEO;
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, KWID_CLS_VIDEO, u"KWID Videos", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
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
