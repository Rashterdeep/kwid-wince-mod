/* VIDEO.EXE v3.2 — Modern Cinema Hub + Non-Activating PREV/NEXT Overlay Bar (Auto-Safe Fallback)
 * Target: LAN5200WR2, WinCE 6.0 MIPS32 LE (~500 MHz, ~233 MB RAM), 800x480 single-touch resistive.
 *
 * Key upgrades over v2.0:
 *   - Sleek obsidian-indigo modern Cinema Hub with crisp glowing accent controls & playlist counter
 *   - Large >= 56 px PREV | PLAY | NEXT transport buttons inside the playlist footer
 *   - Live floating always-on-top top mini-bar (KwidVidBarV1, 800x44 at y=0) while SnurkPlayer plays:
 *       [ < LIST ]   filename (1 / N)   [ PREV ]   [ NEXT ]
 *     (Sits cleanly above SnurkPlayer's video/bottom bar; auto-hides immediately on RVC reverse camera!)
 *   - Clear honest speed tip: LAN5200WR2 has zero HW video codecs in \Windows\ (verified PROBE_LOG.TXT),
 *     so software H.264 runs smoothly ONLY at 320x192 / 400x240, 12-15 fps (convert_video_for_kwid.bat).
 *   - Single audio-session handoff (releases PLAYER.EXE & prepares DEV 0 before launching SnurkPlayer).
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
    iGetExitCodeProcess, iTerminateProcess, iWaitForSingleObject,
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
#define BAR_H 46
#define MAX_VIDS 64
#define ROWS_PER_PAGE 5
#define ROW_Y0 92
#define ROW_H  56
#define ROW_STEP 62

static H g_hwnd, g_bar_hwnd, g_memdc, g_bmp, g_snurk_proc;
static u16 *g_dib;
static u16 g_bg[SCR_W * SCR_H];
static int g_bg_ok = 0, g_light = 0, g_dshow_ok = 0;
static H g_fnt_big, g_fnt_mid, g_fnt_sm, g_fnt_tiny;
static int g_running = 1, g_hidden_rvc = 0, g_playing_bar = 0;

static wchar_t g_path[MAX_VIDS][260];
static wchar_t g_name[MAX_VIDS][80];
static U g_size_mb[MAX_VIDS];
static u8 g_ext[MAX_VIDS]; /* 1=MP4, 2=MKV, 3=AVI */
static int g_cnt = 0, g_scroll = 0, g_cur_idx = 0;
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
        if ((fd.attr & 0x10u) || fd.name[0] == '.') continue;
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
    g_cnt = 0; g_scroll = 0; g_cur_idx = 0;
    scan_dir(u"\\MD\\KWID\\VIDEO");
    scan_dir(u"\\MD\\VIDEO");
    scan_dir(u"\\MD\\MOVIES");
    scan_dir(u"\\MD\\KWID\\MUSIC");
    scan_dir(u"\\MD");
    if (g_cnt == 0)
        wcpy(g_status, u"Copy .mp4/.mkv/.avi to \\MD\\KWID\\VIDEO\\", 96);
    else {
        fmt_u_w(g_status, (U)g_cnt);
        wcat(g_status, g_cnt == 1 ? u" video ready" : u" videos ready", 96);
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

static void probe_dshow(void) {
    H q = F(iLoadLibraryW, H(*)(const wchar_t *))(u"quartz.dll");
    if (q) { g_dshow_ok = 1; F(iFreeLibrary, int(*)(H))(q); }
    else g_dshow_ok = 0;
    log_line_to(KWID_VIDEO_LOG_PATH, "VIDEO_DSHOW_QUARTZ", (U)g_dshow_ok);
}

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
            U vol = 0; F(iwaveOutGetVolume, U(*)(H, U *))(th, &vol);
            log_line_to(KWID_AUDIO_LOG_PATH, "VIDEO_PREP_DEV0_PREVOL", vol);
            if (vol == 0) F(iwaveOutSetVolume, U(*)(H, U))(th, 0xFFFFFFFFu);
            F(iwaveOutClose, U(*)(H))(th);
            log_line_to(KWID_AUDIO_LOG_PATH, "VIDEO_PREP_DEV0_CLOSED", 0);
        }
    }
}

static void log_str_to(const wchar_t *path, const char *tag, const wchar_t *wval) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(path, 0x40000000u, 0, 0, 4, 0x80, 0);
    if (f == (H)-1) return;
    U sz = F(iSetFilePointer, U(*)(H, int, int *, U))(f, 0, 0, 2);
    if (sz > KWID_LOG_MAX_BYTES) F(iSetFilePointer, U(*)(H, int, int *, U))(f, 0, 0, 0);
    char b[240]; int p = 0;
    b[p++] = '[';
    char ts[12]; fmt_u_a(ts, F(iGetTickCount, U(*)(void))());
    for (int i = 0; ts[i] && p < 220; i++) b[p++] = ts[i];
    b[p++] = ']'; b[p++] = ' ';
    for (int i = 0; tag[i] && p < 220; i++) b[p++] = tag[i];
    b[p++] = '=';
    if (wval) for (int i = 0; wval[i] && p < 236; i++) b[p++] = (wval[i] < 128 ? (char)wval[i] : '?');
    b[p++] = '\r'; b[p++] = '\n';
    U w = 0; F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, b, (U)p, &w, 0);
    F(iCloseHandle, int(*)(H))(f);
}

static int g_bar_shown = 0;
static int g_bar_enabled = 1;
static int g_bar_pending = 0;
static U g_launch_tick = 0;
static U g_bar_shown_tick = 0;

static void show_vid_bar(int show) {
    if (!g_bar_hwnd) return;
    if (show) {
        if (!g_bar_enabled) return;
        if (!g_bar_shown) {
            /* CRITICAL: SnurkPlayer calls if (GetForegroundWindow() != window) ui.quit = 1;
               MUST use SWP_NOACTIVATE (0x10) + SW_SHOWNA (8) so we NEVER steal focus! */
            F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(
                g_bar_hwnd, (H)-1, 0, 0, SCR_W, BAR_H, 0x0010u /* SWP_NOACTIVATE */ | 0x0040u /* SWP_SHOWWINDOW */
            );
            F(iShowWindow, int(*)(H, int))(g_bar_hwnd, 8 /* SW_SHOWNA */);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(g_bar_hwnd, 0, 0);
            g_bar_shown = 1;
            g_bar_shown_tick = F(iGetTickCount, U(*)(void))();
            log_line_to(KWID_VIDEO_LOG_PATH, "VIDEO_BAR_SHOWN_NOACTIVATE", 1);
        }
    } else {
        if (g_bar_shown) {
            F(iShowWindow, int(*)(H, int))(g_bar_hwnd, 0);
            g_bar_shown = 0;
        }
        g_bar_shown_tick = 0;
    }
}

static int snurk_is_running(void) {
    if (!g_snurk_proc) return 0;
    U code = 0;
    if (!F(iGetExitCodeProcess, int(*)(H, U *))(g_snurk_proc, &code)) return 0;
    if (code == 259u /* STILL_ACTIVE */) return 1;
    log_line_to(KWID_VIDEO_LOG_PATH, "VIDEO_SNURK_EXIT_CODE", code);
    F(iCloseHandle, int(*)(H))(g_snurk_proc);
    g_snurk_proc = 0;
    return 0;
}

static void close_snurk(void) {
    if (g_snurk_proc) {
        U code = 0;
        if (F(iGetExitCodeProcess, int(*)(H, U *))(g_snurk_proc, &code) && code == 259u) {
            F(iTerminateProcess, int(*)(H, U))(g_snurk_proc, 0);
            F(iWaitForSingleObject, U(*)(H, U))(g_snurk_proc, 800u);
            log_line_to(KWID_VIDEO_LOG_PATH, "VIDEO_SNURK_TERMINATED", 1);
        }
        F(iCloseHandle, int(*)(H))(g_snurk_proc);
        g_snurk_proc = 0;
        F(iSleep, void(*)(U))(180); /* allow waveOut DEV 0 to close cleanly */
    }
}

static int launch_video(int idx) {
    if (g_cnt <= 0) return 0;
    if (idx < 0) idx = g_cnt - 1;
    if (idx >= g_cnt) idx = 0;
    g_cur_idx = idx;
    if (idx < g_scroll) g_scroll = (idx / ROWS_PER_PAGE) * ROWS_PER_PAGE;
    else if (idx >= g_scroll + ROWS_PER_PAGE) g_scroll = (idx / ROWS_PER_PAGE) * ROWS_PER_PAGE;

    /* Cleanly stop any running SnurkPlayer FIRST so DEV 0 is free */
    g_playing_bar = 0;
    g_bar_pending = 0;
    show_vid_bar(0);
    close_snurk();
    ensure_audio_handoff();

    log_str_to(KWID_VIDEO_LOG_PATH, "VIDEO_LAUNCH_FILE", g_path[idx]);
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
    if (ok && pi.proc) {
        if (pi.thread) F(iCloseHandle, int(*)(H))(pi.thread);
        g_snurk_proc = pi.proc;
        wcpy(g_status, u"Playing: ", 96); wcat(g_status, g_name[idx], 96);
        /* Leave g_hwnd behind SnurkPlayer (same as v10.0!) so WinCE Desktop never flashes in between.
           Wait 1500 ms (non-blocking in WM_TIMER) before showing the NOACTIVATE top bar. */
        g_playing_bar = 1;
        g_launch_tick = F(iGetTickCount, U(*)(void))();
        g_bar_pending = g_bar_enabled;
        log_line_to(KWID_VIDEO_LOG_PATH, "VIDEO_BAR_ENABLED", (U)g_bar_enabled);
    } else {
        wcpy(g_status, u"SnurkPlayer.exe missing on \\MD\\ or Storage Card4\\KWID\\", 96);
        g_playing_bar = 0;
        g_bar_pending = 0;
        show_vid_bar(0);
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
    RECT rc = { x, y, x + w, y + h };
    F(iSelectObject, H(*)(H, H))(dc, fnt); F(iSetTextColor, U(*)(H, U))(dc, bgr);
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, s, -1, &rc, fmt | 0x800u);
}
static H make_font(int h, int w) {
    LOGFONTW lf; memset(&lf, 0, sizeof(lf));
    lf.height = -h; lf.weight = w; lf.quality = 4; wcpy(lf.face, u"Tahoma", 32);
    return F(iCreateFontIndirectW, H(*)(const LOGFONTW *))(&lf);
}

static void paint_all(H dc) {
    /* Rich obsidian-midnight cinema gradient backdrop */
    if (g_bg_ok) {
        memcpy(g_dib, g_bg, SCR_W * SCR_H * 2);
        draw_rr(0, 0, SCR_W, SCR_H, 0, 8, 12, 22, 240);
    } else {
        for (int j = 0; j < SCR_H; j++) {
            u16 c = rgb565(8 + (j * 8) / SCR_H, 12 + (j * 10) / SCR_H, 24 + (j * 18) / SCR_H);
            u16 *row = &g_dib[j * SCR_W];
            for (int i = 0; i < SCR_W; i++) row[i] = c;
        }
    }

    /* Modern header card */
    draw_rr(18, 10, 764, 68, 18, 18, 24, 38, 242);
    draw_rr_border(18, 10, 764, 68, 18, 96, 165, 250, 62);
    draw_rr(28, 18, 112, 52, 14, 36, 46, 68, 248);       /* Back */
    draw_rr(654, 18, 118, 52, 14, 37, 99, 235, 248);     /* Refresh */

    /* Main playlist card */
    draw_rr(18, 84, 764, 318, 20, 16, 22, 34, 240);
    draw_rr_border(18, 84, 764, 318, 20, 255, 255, 255, 34);

    if (g_cnt == 0) {
        draw_rr(76, 152, 648, 178, 20, 26, 34, 52, 242);
        draw_rr_border(76, 152, 648, 178, 20, 96, 165, 250, 52);
    } else {
        for (int i = 0; i < ROWS_PER_PAGE; i++) {
            int idx = g_scroll + i;
            if (idx >= g_cnt) break;
            int ry = ROW_Y0 + i * ROW_STEP;
            int active = (idx == g_cur_idx);
            draw_rr(30, ry, 740, ROW_H, 14, active ? 28 : 26, active ? 46 : 34, active ? 76 : 50, 245);
            draw_rr_border(30, ry, 740, ROW_H, 14, active ? 56 : 255, active ? 189 : 255, active ? 248 : 255, active ? 165 : 26);
            int br = 29, bg = 78, bb = 216;
            if (g_ext[idx] == 2) { br = 109; bg = 40; bb = 217; }
            else if (g_ext[idx] == 3) { br = 5; bg = 150; bb = 105; }
            draw_rr(42, ry + 13, 56, 30, 8, br, bg, bb, 255);
            draw_rr(676, ry + 8, 82, 40, 12, 16, 185, 129, 250);
        }
    }

    /* Modern bottom transport dock: PREV | PLAY | NEXT | UP | DN */
    draw_rr(18, 408, 764, 62, 18, 18, 24, 38, 246);
    draw_rr_border(18, 408, 764, 62, 18, 255, 255, 255, 38);
    draw_rr(28,  414, 122, 50, 14, 42, 54, 78, 250);     /* PREV */
    draw_rr(158, 414, 150, 50, 14, 16, 185, 129, 255);   /* PLAY */
    draw_rr(316, 414, 122, 50, 14, 42, 54, 78, 250);     /* NEXT */
    draw_rr(596, 414, 84,  50, 14, 36, 46, 68, 248);     /* UP */
    draw_rr(688, 414, 84,  50, 14, 36, 46, 68, 248);     /* DN */

    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);
    draw_txt(g_memdc, g_fnt_mid, 28, 18, 112, 52, u"< Back", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_big, 150, 14, 496, 30, u"KWID Cinema Player", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_tiny, 150, 44, 496, 22,
        g_status[0] ? g_status
                    : (g_dshow_ok ? u"Convert HD/720p videos to 320x192 15fps MP4 or MJPEG AVI for smooth play"
                                  : u"No HW video codec - convert to 320x192 15fps MP4 or MJPEG AVI"),
        0x0080D8FFu, 0x25);
    draw_txt(g_memdc, g_fnt_mid, 654, 18, 118, 52, u"Refresh", 0x00FFFFFFu, 0x25);

    if (g_cnt == 0) {
        draw_txt(g_memdc, g_fnt_big, 96, 178, 608, 36, u"No videos found on USB drive (\\MD\\)", 0x00FFFFFFu, 0x25);
        draw_txt(g_memdc, g_fnt_sm, 96, 222, 608, 86,
            u"Copy .mp4, .mkv, or .avi files into \\MD\\KWID\\VIDEO\\\n\n"
            u"TIP: Your MediaNav has NO hardware H.264 decoder (500 MHz MIPS32).\n"
            u"Run tools\\convert_video_for_kwid.bat on PC (320x192 / 400x240, 12-15 fps)\n"
            u"to jump from ~5 fps laggy video to smooth playback.",
            0x00CBD5E1u, 0x05);
    } else {
        for (int i = 0; i < ROWS_PER_PAGE; i++) {
            int idx = g_scroll + i;
            if (idx >= g_cnt) break;
            int ry = ROW_Y0 + i * ROW_STEP;
            const wchar_t *ext_s = g_ext[idx] == 1 ? u"MP4" : (g_ext[idx] == 2 ? u"MKV" : u"AVI");
            draw_txt(g_memdc, g_fnt_tiny, 42, ry + 13, 56, 30, ext_s, 0x00FFFFFFu, 0x25);
            draw_txt(g_memdc, g_fnt_mid, 112, ry, 488, ROW_H, g_name[idx], 0x00FFFFFFu, 0x24);
            wchar_t sz[20]; fmt_u_w(sz, g_size_mb[idx]); wcat(sz, u" MB", 20);
            draw_txt(g_memdc, g_fnt_sm, 602, ry, 68, ROW_H, sz, 0x00B8C5D6u, 0x26);
            draw_txt(g_memdc, g_fnt_sm, 676, ry + 8, 82, 40, u"PLAY >", 0x000A140Eu, 0x25);
        }
    }

    draw_txt(g_memdc, g_fnt_mid, 28,  414, 122, 50, u"|<< PREV", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_mid, 158, 414, 150, 50, u"PLAY >", 0x000A140Eu, 0x25);
    draw_txt(g_memdc, g_fnt_mid, 316, 414, 122, 50, u"NEXT >>|", 0x00FFFFFFu, 0x25);
    if (g_cnt > 0) {
        wchar_t pg[32]; fmt_u_w(pg, (U)(g_cur_idx + 1)); wcat(pg, u" / ", 32);
        wchar_t tot[12]; fmt_u_w(tot, (U)g_cnt); wcat(pg, tot, 32);
        draw_txt(g_memdc, g_fnt_sm, 444, 414, 144, 50, pg, 0x00CBD5E1u, 0x25);
    }
    draw_txt(g_memdc, g_fnt_sm, 596, 414, 84, 50, u"PAGE UP", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_sm, 688, 414, 84, 50, u"PAGE DN", 0x00FFFFFFu, 0x25);

    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
}

/* Floating top overlay bar shown ONLY while SnurkPlayer is playing:
 * [ < LIST ]  title (i/N)  [ |<< PREV ]  [ NEXT >>| ] */
static int bar_wnd_proc(H h, U msg, U wp, int lp) {
    (void)wp;
    switch (msg) {
    case 0x0014: return 1;
    case 0x000F: {
        PAINTSTRUCT ps; H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        for (int j = 0; j < BAR_H; j++) {
            u16 *row = &g_dib[j * SCR_W];
            u16 bg = (j >= BAR_H - 1) ? rgb565(56, 189, 248) : rgb565(12, 18, 32);
            for (int i = 0; i < SCR_W; i++) row[i] = bg;
        }
        draw_rr(8,   5, 108, 36, 10, 44, 56, 82, 255);     /* < LIST */
        draw_rr(564, 5, 110, 36, 10, 37, 99, 235, 255);    /* PREV */
        draw_rr(682, 5, 110, 36, 10, 16, 185, 129, 255);   /* NEXT */
        F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, BAR_H, g_memdc, 0, 0, 0x00CC0020u);
        F(iSetBkMode, int(*)(H, int))(dc, 1);
        draw_txt(dc, g_fnt_sm, 8, 5, 108, 36, u"< LIST", 0x00FFFFFFu, 0x25);
        wchar_t ttl[96];
        if (g_cnt > 0) {
            wcpy(ttl, g_name[g_cur_idx], 64); wcat(ttl, u"  (", 96);
            wchar_t n[12]; fmt_u_w(n, (U)(g_cur_idx + 1)); wcat(ttl, n, 96); wcat(ttl, u"/", 96);
            fmt_u_w(n, (U)g_cnt); wcat(ttl, n, 96); wcat(ttl, u")", 96);
        } else wcpy(ttl, u"Video Player", 96);
        draw_txt(dc, g_fnt_sm, 126, 5, 428, 36, ttl, 0x00FFFFFFu, 0x24);
        draw_txt(dc, g_fnt_sm, 564, 5, 110, 36, u"|<< PREV", 0x00FFFFFFu, 0x25);
        draw_txt(dc, g_fnt_sm, 682, 5, 110, 36, u"NEXT >>|", 0x000A140Eu, 0x25);
        F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps);
        return 0;
    }
    case 0x0201: {
        int x = lp & 0xFFFF;
        if (x < 124) {
            /* Back to modern Video Playlist */
            g_playing_bar = 0; g_bar_pending = 0; show_vid_bar(0); close_snurk();
            F(iShowWindow, int(*)(H, int))(g_hwnd, 5);
            F(iSetForegroundWindow, int(*)(H))(g_hwnd);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(g_hwnd, 0, 0);
        } else if (x >= 560 && x < 678) {
            launch_video(g_cur_idx - 1);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        } else if (x >= 680) {
            launch_video(g_cur_idx + 1);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        }
        return 0;
    }
    case 0x0021: /* WM_MOUSEACTIVATE -> MA_NOACTIVATE (3) so taps never kill SnurkPlayer */
        return 3;
    case KWID_WM_CLOSE:
        g_playing_bar = 0; g_bar_pending = 0; show_vid_bar(0); return 0;
    }
    return F(iDefWindowProcW, int(*)(H, U, U, int))(h, msg, wp, lp);
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    switch (msg) {
    case 0x0014: return 1;
    case KWID_MSG_RELEASE_AUDIO:
        g_playing_bar = 0; g_bar_pending = 0; show_vid_bar(0); close_snurk();
        log_line_to(KWID_AUDIO_LOG_PATH, "VIDEO_RECV_RELEASE_AUDIO", 1);
        return 0;
    case KWID_WM_ACTIVATE:
        log_line_to(KWID_VIDEO_LOG_PATH, "VIDEO_WM_ACTIVATE", wp & 0xFFFFu);
        return 0;
    case 0x000F: {
        PAINTSTRUCT ps; H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        paint_all(dc); F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps); return 0;
    }
    case 0x0201: {
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        if (y >= 10 && y < 78) {
            if (x >= 18 && x < 146) {
                g_playing_bar = 0; g_bar_pending = 0; show_vid_bar(0); close_snurk();
                g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0;
            }
            if (x >= 648 && x < 780) { rescan_videos(); F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0; }
        }
        if (y >= 408) {
            if (x >= 28 && x < 150) { if (g_cnt > 0) { g_cur_idx = (g_cur_idx + g_cnt - 1) % g_cnt; launch_video(g_cur_idx); } }
            else if (x >= 158 && x < 308) { if (g_cnt > 0) launch_video(g_cur_idx); }
            else if (x >= 316 && x < 438) { if (g_cnt > 0) { g_cur_idx = (g_cur_idx + 1) % g_cnt; launch_video(g_cur_idx); } }
            else if (x >= 596 && x < 680) { if (g_scroll >= ROWS_PER_PAGE) g_scroll -= ROWS_PER_PAGE; else g_scroll = 0; }
            else if (x >= 688 && x < 774) { if (g_scroll + ROWS_PER_PAGE < g_cnt) g_scroll += ROWS_PER_PAGE; }
            if (!g_playing_bar) F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        if (y >= ROW_Y0 && y < ROW_Y0 + ROWS_PER_PAGE * ROW_STEP && x >= 30 && x < 770) {
            int row = (y - ROW_Y0) / ROW_STEP;
            int idx = g_scroll + row;
            if (idx >= 0 && idx < g_cnt) {
                launch_video(idx);
                if (!g_playing_bar) F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            }
        }
        return 0;
    }
    case 0x0113: {
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_RVC_CLS, 0);
        int on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (g_playing_bar) {
            U now = F(iGetTickCount, U(*)(void))();
            if (!snurk_is_running()) {
                U elapsed = g_launch_tick ? (now - g_launch_tick) : 0u;
                log_line_to(KWID_VIDEO_LOG_PATH, "VIDEO_LAUNCH_ELAPSED_MS", elapsed);
                /* If SnurkPlayer died right after showing the top bar, WinCE 6.0 stole focus.
                   Disable the overlay bar for this session and relaunch identically to v10.0! */
                if (g_bar_enabled && g_bar_shown && g_bar_shown_tick && (now - g_bar_shown_tick) < 2000u) {
                    log_line_to(KWID_VIDEO_LOG_PATH, "VIDEO_BAR_CONFLICT_FALLBACK", 1);
                    g_bar_enabled = 0;
                    g_bar_pending = 0;
                    show_vid_bar(0);
                    launch_video(g_cur_idx);
                    return 0;
                }
                if (g_bar_pending) {
                    log_line_to(KWID_VIDEO_LOG_PATH, "VIDEO_SNURK_DIED_BEFORE_BAR", 1);
                }
                /* SnurkPlayer exited -> hide overlay bar & return cleanly to list! */
                g_playing_bar = 0; g_bar_pending = 0; show_vid_bar(0);
                if (!on) {
                    F(iShowWindow, int(*)(H, int))(h, 5);
                    F(iSetForegroundWindow, int(*)(H))(h);
                    F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
                }
            } else if (on) {
                show_vid_bar(0);
            } else if (g_bar_enabled && g_bar_pending) {
                if ((now - g_launch_tick) >= 1500u) {
                    g_bar_pending = 0;
                    show_vid_bar(1);
                }
            } else if (g_bar_enabled && !g_bar_pending) {
                /* Only show once if returning from reverse camera; never steal focus! */
                show_vid_bar(1);
            }
            return 0;
        }
        if (on && !g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 0); g_hidden_rvc = 1; }
        else if (!on && g_hidden_rvc) {
            F(iShowWindow, int(*)(H, int))(h, 5);
            F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u);
            g_hidden_rvc = 0;
        }
        return 0;
    }
    case KWID_WM_CLOSE:
        g_playing_bar = 0; g_bar_pending = 0; show_vid_bar(0); close_snurk();
        g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0;
    case KWID_WM_DESTROY:
        g_playing_bar = 0; g_bar_pending = 0; show_vid_bar(0);
        F(iPostQuitMessage, void(*)(int))(0); return 0;
    }
    return F(iDefWindowProcW, int(*)(H, U, U, int))(h, msg, wp, lp);
}

__attribute__((section(".text.entry")))
int entry(H inst, H prev, const wchar_t *cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    memset(__bss_start, 0, (U)(__bss_end - __bss_start));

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
    g_fnt_mid  = make_font(16, 700);
    g_fnt_sm   = make_font(13, 600);
    g_fnt_tiny = make_font(11, 600);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = KWID_CLS_VIDEO;
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, KWID_CLS_VIDEO, u"KWID Videos", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
    );
    if (!g_hwnd) return 3;

    /* Hidden floating PREV/NEXT overlay bar shown only while SnurkPlayer plays */
    WNDCLASSW bc; memset(&bc, 0, sizeof(bc));
    bc.style = 3; bc.proc = (void *)bar_wnd_proc; bc.inst = inst; bc.cls = KWID_CLS_VIDBAR;
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&bc);
    g_bar_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0x08u /* WS_EX_TOPMOST */, KWID_CLS_VIDBAR, u"KWID Video Controls", 0x80000000u, 0, 0, SCR_W, BAR_H, 0, 0, inst, 0
    );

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
