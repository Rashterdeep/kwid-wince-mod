/* KWIDBOOT.EXE v2.0 — Safe NNGNAVI.EXE Rename-Wrapper & Resident Overlay Launcher (Option A-Overlay)
 * Target: Renault Kwid MediaNav Evolution (LAN5200WR2, FW 9.1.3, WinCE 6.0 MIPS32 LE, 233 MB RAM)
 *
 * Design: Safe NNGNAVI.EXE Hook in \Storage Card4\NNG\ (ZERO changes to \Storage Card\ or AppMain.exe!)
 *   - Stock \Storage Card4\NNG\NNGNAVI.EXE is preserved byte-identical as NNGNAVI_stock.exe.
 *   - Verifies FW == 9.1.3 before activating; on any mismatch, forwards directly to NNGNAVI_stock.exe.
 *   - First launch (at boot if AppMain auto-starts NNGNAVI, or first tap on Nav/Map):
 *       * Starts tiny resident "KWID UI" pill (96x38, top center, SWP_NOACTIVATE | SW_SHOWNA).
 *       * Never steals focus, never opens waveOut, never blocks reverse camera / calls / steering.
 *   - Second launch while already resident (user taps Nav/Map again): opens/raises KWIDHOME.EXE.
 *   - Pass "stocknav" on command line -> launches untouched \Storage Card4\NNG\NNGNAVI_stock.exe.
 *   - Pass "stop" on command line -> cleanly exits resident launcher.
 *   - Persistent 3-strike watchdog (\Storage Card4\KWID\watchdog.txt): after 3 consecutive failed
 *     KWIDHOME starts, disables the overlay pill safely and leaves pure stock MediaNav active.
 *   - Auto-hides pill every 100 ms on RVC WND (reverse camera), BT call popups, and all KWID apps.
 */

typedef unsigned short wchar_t;
typedef unsigned int U;
typedef unsigned short u16;
typedef unsigned char u8;
typedef void *H;

extern void *IAT[];
extern char __bss_start[], __bss_end[];

enum {
    iCreateFileW, iReadFile, iWriteFile, iCloseHandle, iSetFilePointer,
    iFindWindowW, iIsWindowVisible, iEnumWindows, iGetClassNameW, iGetWindowTextW, iGetWindowRect,
    iRegisterClassW, iCreateWindowExW, iDefWindowProcW,
    iShowWindow, iSetWindowPos, iInvalidateRect, iSetForegroundWindow,
    iBeginPaint, iEndPaint, iGetDC, iReleaseDC,
    iCreateCompatibleDC, iCreateDIBSection, iSelectObject, iBitBlt,
    iDeleteDC, iDeleteObject,
    iCreateFontIndirectW, iSetBkMode, iSetTextColor, iDrawTextW,
    iPeekMessageW, iTranslateMessage, iDispatchMessageW, iPostQuitMessage, iPostMessageW,
    iSetTimer, iKillTimer, iSleep, iGetTickCount,
    iCreateProcessW, iGetExitCodeProcess,
    iRegOpenKeyExW, iRegEnumValueW, iRegCloseKey,
    iMessageBoxW, iGetForegroundWindow,
};

#define F(i, T) ((T)IAT[i])

void *memset(void *d, int c, U n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }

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
typedef struct { H proc, thread; U pid, tid; } PROCINFO;

#define HKEY_LOCAL_MACHINE ((H)0x80000002u)
#define PILL_W 96
#define PILL_H 38
#define PILL_X ((800 - PILL_W) / 2)
#define PILL_Y 4
#define MAX_SEEN_CLS 40
#define WATCHDOG_TIMEOUT_MS 8000u
#define WATCHDOG_MAX_FAILS 3
#define LOG_MAX_BYTES 131072u

static const wchar_t *const CLS_CTRL       = u"KwidBootV1";
static const wchar_t *const CLS_PILL       = u"KwidBootPillV1";
static const wchar_t *const CLS_OLD_PILL   = u"KwidPillV1";
static const wchar_t *const CLS_HOME       = u"KwidHomeV5";
static const wchar_t *const CLS_RVC        = u"RVC WND";
static const wchar_t *const CARD4_HOME     = u"\\Storage Card4\\KWID\\KWIDHOME.EXE";
static const wchar_t *const USB_HOME       = u"\\MD\\KWIDHOME.EXE";
static const wchar_t *const STOCK_NNG_EXE  = u"\\Storage Card4\\NNG\\NNGNAVI_stock.exe";
static const wchar_t *const LOG_PATH_CARD4 = u"\\Storage Card4\\KWID\\boot.log";
static const wchar_t *const LOG_PATH_USB   = u"\\MD\\BOOT_LOG.TXT";
static const wchar_t *const WD_PATH_CARD4  = u"\\Storage Card4\\KWID\\watchdog.txt";

static H g_ctrl_hwnd, g_pill_hwnd, g_memdc, g_bmp, g_fnt;
static u16 *g_dib;
static int g_running = 1;
static int g_pill_shown = 0;
static int g_disabled = 0;
static int g_waiting_home = 0;
static int g_fail_count = 0;
static U g_wait_start_tick = 0;
static U g_last_tick = 0;
static U g_hide_until_tick = 0;
static int g_switch_count = 0;
static int g_was_rvc = 0;
static int g_was_call = 0;
static H g_home_proc = 0;
static int g_tick_div = 0;
static int g_seen_cnt = 0;
static char g_seen_cls[MAX_SEEN_CLS][48];

static void wcpy(wchar_t *d, const wchar_t *s, int m) { int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0; }
static int weq_i(const wchar_t *a, const wchar_t *b) {
    while (*a && *b) {
        wchar_t ca = (*a >= 'A' && *a <= 'Z') ? (*a + 32) : *a;
        wchar_t cb = (*b >= 'A' && *b <= 'Z') ? (*b + 32) : *b;
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == 0 && *b == 0;
}
static int wcontains_i(const wchar_t *hay, const wchar_t *ndl) {
    if (!hay || !ndl || !ndl[0]) return 0;
    for (int i = 0; hay[i]; i++) {
        int j = 0;
        while (hay[i + j] && ndl[j]) {
            wchar_t a = (hay[i + j] >= 'A' && hay[i + j] <= 'Z') ? (hay[i + j] + 32) : hay[i + j];
            wchar_t b = (ndl[j] >= 'A' && ndl[j] <= 'Z') ? (ndl[j] + 32) : ndl[j];
            if (a != b) break;
            j++;
        }
        if (!ndl[j]) return 1;
    }
    return 0;
}
static int aeq(const char *a, const char *b) {
    while (*a && *b) { if (*a != *b) return 0; a++; b++; }
    return *a == 0 && *b == 0;
}
static void fmt_u(char *o, U v) {
    char t[12]; int i = 0, j = 0;
    if (!v) { o[0] = '0'; o[1] = 0; return; }
    while (v) { t[i++] = (char)('0' + (v % 10)); v /= 10; }
    while (i) o[j++] = t[--i];
    o[j] = 0;
}

static void log_to(const wchar_t *path, const char *line) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(path, 0x40000000u, 0, 0, 4, 0x80, 0);
    if (f == (H)-1) return;
    U sz = F(iSetFilePointer, U(*)(H, int, int *, U))(f, 0, 0, 2);
    if (sz > LOG_MAX_BYTES) F(iSetFilePointer, U(*)(H, int, int *, U))(f, 0, 0, 0);
    char b[280]; int p = 0;
    b[p++] = '[';
    char ts[12]; fmt_u(ts, F(iGetTickCount, U(*)(void))());
    for (int i = 0; ts[i] && p < 240; i++) b[p++] = ts[i];
    b[p++] = ']'; b[p++] = ' ';
    for (int i = 0; line[i] && p < 276; i++) b[p++] = line[i];
    b[p++] = '\r'; b[p++] = '\n';
    U w = 0; F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, b, (U)p, &w, 0);
    F(iCloseHandle, int(*)(H))(f);
}

static void log_raw(const char *line) {
    log_to(LOG_PATH_CARD4, line);
    log_to(LOG_PATH_USB, line);
}

static void log_kv(const char *key, U val) {
    char b[160]; int p = 0;
    for (int i = 0; key[i] && p < 140; i++) b[p++] = key[i];
    b[p++] = '=';
    char vs[12]; fmt_u(vs, val);
    for (int i = 0; vs[i] && p < 156; i++) b[p++] = vs[i];
    b[p] = 0;
    log_raw(b);
}

static int file_exists(const wchar_t *p) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(p, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (f == (H)-1) return 0;
    F(iCloseHandle, int(*)(H))(f);
    return 1;
}

static void save_watchdog(int fails) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(WD_PATH_CARD4, 0x40000000u, 0, 0, 2, 0x80, 0);
    if (f == (H)-1) return;
    char c = (char)('0' + (fails >= 0 && fails <= 9 ? fails : 9));
    U w = 0; F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, &c, 1, &w, 0);
    F(iCloseHandle, int(*)(H))(f);
}

static int load_watchdog(void) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(WD_PATH_CARD4, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (f == (H)-1) return 0;
    char c = '0'; U g = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(f, &c, 1, &g, 0);
    F(iCloseHandle, int(*)(H))(f);
    if (g == 1 && c >= '0' && c <= '9') return (int)(c - '0');
    return 0;
}

static int check_fw_913(void) {
    H vf = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\Storage Card\\System\\Version_Info.txt", 0x80000000u, 1, 0, 3, 0x80, 0
    );
    if (vf == (H)-1) return 0;
    char vb[32]; memset(vb, 0, sizeof(vb)); U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(vf, vb, 16, &got, 0);
    F(iCloseHandle, int(*)(H))(vf);
    return (got >= 5 && vb[0] == '9' && vb[1] == '.' && vb[2] == '1' && vb[3] == '.' && vb[4] == '3');
}

static int launch_stock_nng(const wchar_t *cmd) {
    if (!file_exists(STOCK_NNG_EXE)) return 0;
    PROCINFO pi; memset(&pi, 0, sizeof(pi));
    int ok = F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
        STOCK_NNG_EXE, cmd, 0, 0, 0, 0, 0, 0, 0, &pi
    );
    if (ok) {
        if (pi.proc) F(iCloseHandle, int(*)(H))(pi.proc);
        if (pi.thread) F(iCloseHandle, int(*)(H))(pi.thread);
    }
    return ok;
}

static int g_call_found = 0;

static int enum_watch_cb(H hwnd, int lp) {
    (void)lp;
    if (!F(iIsWindowVisible, int(*)(H))(hwnd)) return 1;
    wchar_t cls[64], txt[64];
    cls[0] = 0; txt[0] = 0;
    F(iGetClassNameW, int(*)(H, wchar_t *, int))(hwnd, cls, 63);
    F(iGetWindowTextW, int(*)(H, wchar_t *, int))(hwnd, txt, 63);

    if (weq_i(cls, CLS_PILL) || weq_i(cls, CLS_CTRL)) return 1;

    if (wcontains_i(cls, u"call") || wcontains_i(txt, u"incoming") ||
        wcontains_i(txt, u"calling") || wcontains_i(cls, u"btphone") ||
        wcontains_i(cls, u"blue")) {
        RECT r; memset(&r, 0, sizeof(r));
        F(iGetWindowRect, int(*)(H, RECT *))(hwnd, &r);
        if ((r.right - r.left) >= 200 && (r.bottom - r.top) >= 120) {
            g_call_found = 1;
        }
    }

    char c8[48]; int p = 0;
    for (int i = 0; cls[i] && p < 46; i++) c8[p++] = cls[i] < 128 ? (char)cls[i] : '?';
    c8[p] = 0;
    if (!c8[0]) return 1;
    for (int i = 0; i < g_seen_cnt; i++) if (aeq(g_seen_cls[i], c8)) return 1;
    if (g_seen_cnt < MAX_SEEN_CLS) {
        int i = 0; while (c8[i] && i < 47) { g_seen_cls[g_seen_cnt][i] = c8[i]; i++; }
        g_seen_cls[g_seen_cnt][i] = 0;
        g_seen_cnt++;
        RECT r; memset(&r, 0, sizeof(r));
        F(iGetWindowRect, int(*)(H, RECT *))(hwnd, &r);
        char b[240]; int bp = 0;
        const char *pf = "NEW_WIN cls=\""; while (*pf) b[bp++] = *pf++;
        for (int k = 0; c8[k] && bp < 120; k++) b[bp++] = c8[k];
        const char *m1 = "\" txt=\""; while (*m1) b[bp++] = *m1++;
        for (int k = 0; txt[k] && bp < 190; k++) b[bp++] = (txt[k] >= 32 && txt[k] < 127) ? (char)txt[k] : '?';
        b[bp++] = '"'; b[bp++] = ' ';
        char ns[12];
        fmt_u(ns, (U)(r.right - r.left)); for (int k = 0; ns[k] && bp < 220; k++) b[bp++] = ns[k];
        b[bp++] = 'x';
        fmt_u(ns, (U)(r.bottom - r.top)); for (int k = 0; ns[k] && bp < 236; k++) b[bp++] = ns[k];
        b[bp] = 0;
        log_raw(b);
    }
    return 1;
}

static int kwid_app_in_front(void) {
    /* CRITICAL FIX v2.1: check GetForegroundWindow(), NOT just IsWindowVisible()!
       When USB is inserted or Reverse Camera exits, Stock AppMain jumps to foreground
       WITHOUT hiding KwidHome/Player/Map underneath — old code hid the pill forever! */
    H fg = F(iGetForegroundWindow, H(*)(void))();
    if (!fg) return 0;
    if (fg == g_pill_hwnd || fg == g_ctrl_hwnd) return 0;
    wchar_t cls[64]; cls[0] = 0;
    F(iGetClassNameW, int(*)(H, wchar_t *, int))(fg, cls, 63);
    if (weq_i(cls, u"KwidHomeV5") || weq_i(cls, u"KwidPlayerV3") ||
        weq_i(cls, u"KwidMapV6")  || weq_i(cls, u"KwidVideoV1")  ||
        weq_i(cls, u"KwidVidBarV1"))
        return 1;
    /* Also keep pill hidden while SnurkPlayer is actively playing (KwidVidBarV1 visible) */
    H vb = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"KwidVidBarV1", 0);
    if (vb && F(iIsWindowVisible, int(*)(H))(vb)) return 1;
    return 0;
}

static void reassert_pill_topmost(void) {
    if (!g_pill_hwnd || !g_pill_shown || g_disabled) return;
    /* SWP_NOSIZE (0x01) | SWP_NOMOVE (0x02) | SWP_NOACTIVATE (0x10) = 0x13:
       raises pill above AppMain/USB popups with ZERO focus steal and ZERO flicker! */
    F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(g_pill_hwnd, (H)-1, 0, 0, 0, 0, 0x0013u);
}

static void show_pill(int show) {
    if (!g_pill_hwnd) return;
    H oldp = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(CLS_OLD_PILL, 0);
    if (oldp && F(iIsWindowVisible, int(*)(H))(oldp)) F(iShowWindow, int(*)(H, int))(oldp, 0);

    if (show && !g_disabled) {
        /* Self-heal if WinCE/AppMain externally hid our pill window */
        if (g_pill_shown && !F(iIsWindowVisible, int(*)(H))(g_pill_hwnd)) {
            g_pill_shown = 0;
            log_raw("PILL_SELF_HEAL_REVEAL=1");
        }
        if (!g_pill_shown) {
            F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(
                g_pill_hwnd, (H)-1, PILL_X, PILL_Y, PILL_W, PILL_H, 0x0010u | 0x0040u
            );
            F(iShowWindow, int(*)(H, int))(g_pill_hwnd, 8 /* SW_SHOWNA */);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(g_pill_hwnd, 0, 0);
            g_pill_shown = 1;
        }
    } else if (g_pill_shown) {
        F(iShowWindow, int(*)(H, int))(g_pill_hwnd, 0);
        g_pill_shown = 0;
    }
}

static void open_kwid_home(void) {
    if (g_disabled) return;
    g_switch_count++;
    log_kv("PILL_TAP_SWITCH_NUM", (U)g_switch_count);

    H existing = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(CLS_HOME, 0);
    if (existing) {
        g_hide_until_tick = F(iGetTickCount, U(*)(void))() + 600u;
        show_pill(0);
        F(iShowWindow, int(*)(H, int))(existing, 5);
        F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(existing, (H)-2 /* HWND_NOTOPMOST */, 0, 0, 800, 480, 0x40u);
        F(iSetForegroundWindow, int(*)(H))(existing);
        g_fail_count = 0; save_watchdog(0);
        g_waiting_home = 0;
        log_raw("SWITCH_RAISED_EXISTING_HOME");
        return;
    }

    g_hide_until_tick = F(iGetTickCount, U(*)(void))() + 600u;
    show_pill(0);
    /* Internal Card4 preferred (no USB needed!), falls back to USB \MD\ for testing */
    PROCINFO pi; memset(&pi, 0, sizeof(pi));
    int ok = F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
        CARD4_HOME, 0, 0, 0, 0, 0, 0, 0, 0, &pi
    );
    if (!ok) {
        memset(&pi, 0, sizeof(pi));
        ok = F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
            USB_HOME, 0, 0, 0, 0, 0, 0, 0, 0, &pi
        );
    }
    if (ok) {
        if (pi.thread) F(iCloseHandle, int(*)(H))(pi.thread);
        if (g_home_proc) F(iCloseHandle, int(*)(H))(g_home_proc);
        g_home_proc = pi.proc;
        g_waiting_home = 1;
        g_wait_start_tick = F(iGetTickCount, U(*)(void))();
        log_raw("SWITCH_LAUNCHED_KWIDHOME");
    } else {
        g_fail_count++; save_watchdog(g_fail_count);
        log_kv("WATCHDOG_LAUNCH_ERR_COUNT", (U)g_fail_count);
        if (g_fail_count >= WATCHDOG_MAX_FAILS) {
            g_disabled = 1;
            log_raw("WATCHDOG_TRIPPED_SAFE_MODE=1");
            F(iMessageBoxW, int(*)(H, const wchar_t *, const wchar_t *, U))(
                0, u"KWID UI paused after 3 failed starts.\nStock MediaNav remains active.", u"KWID Watchdog", 0x30u
            );
        }
    }
}

static u16 rgb565(int r, int g, int b) { return (u16)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }

static void render_pill(H dc) {
    u16 border = rgb565(56, 189, 248);
    u16 fill   = rgb565(18, 28, 48);
    u16 glow   = rgb565(30, 58, 108);
    int rad = 11;
    for (int j = 0; j < PILL_H; j++) {
        for (int i = 0; i < PILL_W; i++) {
            int dx = i < rad ? (rad - i) : (i >= PILL_W - rad ? (i - (PILL_W - rad - 1)) : 0);
            int dy = j < rad ? (rad - j) : (j >= PILL_H - rad ? (j - (PILL_H - rad - 1)) : 0);
            int d2 = dx * dx + dy * dy;
            if (d2 > rad * rad) g_dib[j * PILL_W + i] = rgb565(6, 10, 18);
            else if (i <= 1 || i >= PILL_W - 2 || j <= 1 || j >= PILL_H - 2 || d2 >= (rad - 2) * (rad - 2))
                g_dib[j * PILL_W + i] = border;
            else if (j < PILL_H / 2) g_dib[j * PILL_W + i] = glow;
            else g_dib[j * PILL_W + i] = fill;
        }
    }
    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, PILL_W, PILL_H, g_memdc, 0, 0, 0x00CC0020u);
    F(iSetBkMode, int(*)(H, int))(dc, 1);
    F(iSelectObject, H(*)(H, H))(dc, g_fnt);
    F(iSetTextColor, U(*)(H, U))(dc, 0x00FFFFFFu);
    RECT rc = { 0, 0, PILL_W, PILL_H };
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, u"KWID UI", -1, &rc, 0x25u);
}

static int pill_wnd_proc(H h, U msg, U wp, int lp) {
    (void)wp; (void)lp;
    switch (msg) {
    case 0x0014: return 1;
    case 0x000F: {
        PAINTSTRUCT ps; H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        render_pill(dc);
        F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps);
        return 0;
    }
    case 0x0021: return 3; /* MA_NOACTIVATE */
    case 0x0201: open_kwid_home(); return 0;
    case 0x0010: return 0;
    }
    return F(iDefWindowProcW, int(*)(H, U, U, int))(h, msg, wp, lp);
}

static void watchdog_step(U now) {
    if (!g_waiting_home) return;
    H hw = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(CLS_HOME, 0);
    if (hw && F(iIsWindowVisible, int(*)(H))(hw)) {
        g_waiting_home = 0;
        g_fail_count = 0; save_watchdog(0);
        log_raw("WATCHDOG_HOME_OK");
        return;
    }
    int exited = 0;
    if (g_home_proc) {
        U code = 0;
        if (F(iGetExitCodeProcess, int(*)(H, U *))(g_home_proc, &code) && code != 259u) {
            exited = 1;
            log_kv("WATCHDOG_HOME_EARLY_EXIT_CODE", code);
            F(iCloseHandle, int(*)(H))(g_home_proc);
            g_home_proc = 0;
        }
    }
    if (exited || (now - g_wait_start_tick) >= WATCHDOG_TIMEOUT_MS) {
        g_waiting_home = 0;
        g_fail_count++; save_watchdog(g_fail_count);
        log_kv("WATCHDOG_FAIL_COUNT", (U)g_fail_count);
        if (g_fail_count >= WATCHDOG_MAX_FAILS) {
            g_disabled = 1;
            show_pill(0);
            log_raw("WATCHDOG_TRIPPED_SAFE_MODE=1");
            F(iMessageBoxW, int(*)(H, const wchar_t *, const wchar_t *, U))(
                0, u"KWID UI paused after 3 failed starts.\nStock MediaNav remains active.", u"KWID Watchdog", 0x30u
            );
        }
    }
}

static int ctrl_wnd_proc(H h, U msg, U wp, int lp) {
    (void)wp; (void)lp;
    switch (msg) {
    case 0x0113: {
        U now = F(iGetTickCount, U(*)(void))();
        if (g_last_tick && (now - g_last_tick) > 4000u) log_kv("STANDBY_RESUME_GAP_MS", now - g_last_tick);
        g_last_tick = now;

        watchdog_step(now);

        static H g_last_fg = 0;
        static int g_zorder_div = 0;

        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(CLS_RVC, 0);
        int rvc_on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        int rvc_ended = (g_was_rvc && !rvc_on);
        if (rvc_on != g_was_rvc) { log_kv("RVC_VISIBLE", (U)rvc_on); g_was_rvc = rvc_on; }

        H fg = F(iGetForegroundWindow, H(*)(void))();
        int fg_changed = (fg != g_last_fg);
        g_last_fg = fg;

        int kw_on = kwid_app_in_front();
        if (kw_on) g_hide_until_tick = now + 350u;

        if (!kw_on && ++g_tick_div >= 5) {
            g_tick_div = 0;
            g_call_found = 0;
            F(iEnumWindows, int(*)(int(*)(H, int), int))(enum_watch_cb, 0);
            if (g_call_found != g_was_call) { log_kv("CALL_POPUP_VISIBLE", (U)g_call_found); g_was_call = g_call_found; }
        }

        int in_hyst = (g_hide_until_tick != 0) && ((int)(g_hide_until_tick - now) > 0);
        if (rvc_on || g_was_call || kw_on || g_waiting_home || g_disabled || in_hyst) {
            show_pill(0);
            g_zorder_div = 0;
        } else {
            show_pill(1);
            /* Re-raise pill above AppMain / USB popups / post-RVC screen with ZERO flicker/activation! */
            if (rvc_ended || fg_changed || ++g_zorder_div >= 10) {
                g_zorder_div = 0;
                reassert_pill_topmost();
            }
        }
        return 0;
    }
    case 0x8002: /* Custom trigger: second NNGNAVI launch opens KWIDHOME immediately */
        open_kwid_home();
        return 0;
    case 0x8001:
        return 0;
    case 0x0010:
    case 0x0002:
        log_raw("KWIDBOOT_STOPPED_CLEANLY");
        show_pill(0);
        g_running = 0;
        F(iPostQuitMessage, void(*)(int))(0);
        return 0;
    }
    return F(iDefWindowProcW, int(*)(H, U, U, int))(h, msg, wp, lp);
}

__attribute__((section(".text.entry")))
int entry(H inst, H prev, const wchar_t *cmd, int show) {
    (void)prev; (void)show;
    memset(__bss_start, 0, (U)(__bss_end - __bss_start));

    if (cmd && wcontains_i(cmd, u"stocknav")) {
        launch_stock_nng(0);
        return 0;
    }
    H existing = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(CLS_CTRL, 0);
    if (cmd && wcontains_i(cmd, u"stop")) {
        if (existing) F(iPostMessageW, int(*)(H, U, U, int))(existing, 0x0010u, 0, 0);
        return 0;
    }
    if (existing) {
        /* Second launch (e.g. user tapped Stock Nav/Map button again) -> open KWIDHOME! */
        F(iPostMessageW, int(*)(H, U, U, int))(existing, 0x8002u, 0, 0);
        return 0;
    }

    /* Firmware safety guard: ONLY run on MN2 9.1.3; otherwise forward straight to untouched stock iGO */
    if (!check_fw_913()) {
        log_raw("FW_MISMATCH_ABORT_FORWARD_STOCK_NNG");
        launch_stock_nng(cmd);
        return 1;
    }

    log_raw("=== KWIDBOOT v2.1 START (SAFE NNGNAVI WRAPPER, Z-ORDER SELF-HEAL) ===");
    log_kv("HAS_CARD4_KWIDHOME", (U)file_exists(CARD4_HOME));
    log_kv("HAS_USB_KWIDHOME", (U)file_exists(USB_HOME));
    log_kv("HAS_STOCK_NNGNAVI", (U)file_exists(STOCK_NNG_EXE));

    g_fail_count = load_watchdog();
    if (g_fail_count >= WATCHDOG_MAX_FAILS) {
        g_disabled = 1;
        log_raw("WATCHDOG_PERSISTED_SAFE_MODE=1");
        /* Even in safe mode, forward cleanly to untouched stock iGO if user tapped Nav */
        launch_stock_nng(cmd);
        return 0;
    }

    H sdc = F(iGetDC, H(*)(H))(0);
    BMI bi; memset(&bi, 0, sizeof(bi));
    bi.size = 40; bi.w = PILL_W; bi.h = -PILL_H; bi.planes = 1; bi.bpp = 16; bi.comp = 3;
    bi.masks[0] = 0xF800; bi.masks[1] = 0x07E0; bi.masks[2] = 0x001F;
    g_bmp = F(iCreateDIBSection, H(*)(H, const BMI *, U, void **, H, U))(sdc, &bi, 0, (void **)&g_dib, 0, 0);
    g_memdc = F(iCreateCompatibleDC, H(*)(H))(sdc);
    F(iReleaseDC, int(*)(H, H))(0, sdc);
    if (!g_bmp || !g_dib || !g_memdc) { log_raw("ERR_DIB_CREATE"); launch_stock_nng(cmd); return 2; }
    F(iSelectObject, H(*)(H, H))(g_memdc, g_bmp);

    LOGFONTW lf; memset(&lf, 0, sizeof(lf));
    lf.height = -13; lf.weight = 700; lf.quality = 4; wcpy(lf.face, u"Tahoma", 32);
    g_fnt = F(iCreateFontIndirectW, H(*)(const LOGFONTW *))(&lf);

    WNDCLASSW cc; memset(&cc, 0, sizeof(cc));
    cc.proc = (void *)ctrl_wnd_proc; cc.inst = inst; cc.cls = CLS_CTRL;
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&cc);
    g_ctrl_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, CLS_CTRL, u"KWID Boot", 0x80000000u, -20, -20, 4, 4, 0, 0, inst, 0
    );
    if (!g_ctrl_hwnd) { log_raw("ERR_CTRL_WND"); launch_stock_nng(cmd); return 3; }

    WNDCLASSW pc; memset(&pc, 0, sizeof(pc));
    pc.style = 3; pc.proc = (void *)pill_wnd_proc; pc.inst = inst; pc.cls = CLS_PILL;
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&pc);
    g_pill_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0x08u /* WS_EX_TOPMOST */, CLS_PILL, u"KWID UI", 0x80000000u, PILL_X, PILL_Y, PILL_W, PILL_H, 0, 0, inst, 0
    );
    if (!g_pill_hwnd) { log_raw("ERR_PILL_WND"); launch_stock_nng(cmd); return 4; }

    g_last_tick = F(iGetTickCount, U(*)(void))();
    F(iSetTimer, U(*)(H, U, U, void *))(g_ctrl_hwnd, 1, 100, 0);
    log_raw("KWIDBOOT_V2_READY");

    MSG msg;
    while (g_running) {
        while (F(iPeekMessageW, int(*)(MSG *, H, U, U, U))(&msg, 0, 0, 0, 1)) {
            if (msg.msg == 0x0012) { g_running = 0; break; }
            F(iTranslateMessage, int(*)(const MSG *))(&msg);
            F(iDispatchMessageW, int(*)(const MSG *))(&msg);
        }
        F(iSleep, void(*)(U))(30);
    }

    F(iKillTimer, int(*)(H, U))(g_ctrl_hwnd, 1);
    if (g_home_proc) F(iCloseHandle, int(*)(H))(g_home_proc);
    F(iDeleteObject, int(*)(H))(g_fnt);
    F(iDeleteDC, int(*)(H))(g_memdc);
    F(iDeleteObject, int(*)(H))(g_bmp);
    return 0;
}
