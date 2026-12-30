/* STOCK.EXE v1.0 — Clean One-Tap Return to Stock Renault MediaNav & Safe Uninstaller
 * Gives 2 clear choices:
 *   1. BACK TO STOCK     -> closes KWID apps and relaunches \Storage Card\System\AppMain.exe
 *   2. UNINSTALL + STOCK -> cleanly deletes ONLY \Storage Card4\KWID\ (strict prefix check!),
 *                           logs to \MD\UNINSTALL_LOG.TXT, and relaunches stock AppMain.exe.
 *
 * NEVER touches \Storage Card\, NK.BIN, AppMain.exe, NNGNAVI.EXE, or any stock Renault file.
 */

typedef unsigned short wchar_t;
typedef unsigned int U;
typedef unsigned short u16;
typedef unsigned char u8;
typedef void *H;

extern void *IAT[];
extern char __bss_start[], __bss_end[];

enum {
    iCreateFileW, iWriteFile, iCloseHandle, iSetFilePointer,
    iFindFirstFileW, iFindNextFileW, iFindClose, iDeleteFileW, iRemoveDirectoryW,
    iCreateProcessW, iFindWindowW, iPostMessageW, iIsWindowVisible,
    iRegisterClassW, iCreateWindowExW, iDefWindowProcW,
    iShowWindow, iSetWindowPos, iInvalidateRect,
    iBeginPaint, iEndPaint, iGetDC, iReleaseDC,
    iCreateCompatibleDC, iCreateDIBSection, iSelectObject, iBitBlt,
    iDeleteDC, iDeleteObject,
    iCreateFontIndirectW, iSetBkMode, iSetTextColor, iDrawTextW,
    iPeekMessageW, iTranslateMessage, iDispatchMessageW, iPostQuitMessage,
    iSetTimer, iKillTimer, iSleep,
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
typedef struct { U lo, hi; } FT;
typedef struct {
    U attr; FT ctime, atime, wtime; U sz_hi, sz_lo, oid;
    wchar_t name[260];
} WIN32_FIND_DATAW;
typedef struct { H proc, thread; U pid, tid; } PROCINFO;

#define SCR_W 800
#define SCR_H 480

static H g_hwnd, g_memdc, g_bmp;
static u16 *g_dib;
static H g_fnt_big, g_fnt_mid, g_fnt_sm;
static int g_running = 1, g_hidden_rvc = 0, g_del_cnt = 0;
static wchar_t g_status[96];

static int wlen(const wchar_t *s) { int i = 0; while (s[i]) i++; return i; }
static void wcpy(wchar_t *d, const wchar_t *s, int m) { int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0; }
static void wcat(wchar_t *d, const wchar_t *s, int m) {
    int l = wlen(d), i = 0; while (s[i] && l + i < m - 1) { d[l + i] = s[i]; i++; } d[l + i] = 0;
}
static int starts_with(const wchar_t *s, const wchar_t *pfx) {
    while (*pfx) { if (*s != *pfx) return 0; s++; pfx++; } return 1;
}
static void fmt_u_w(wchar_t *o, U v) {
    wchar_t t[12]; int i = 0, j = 0; if (!v) { o[0] = '0'; o[1] = 0; return; }
    while (v) { t[i++] = (wchar_t)('0' + (v % 10)); v /= 10; } while (i) o[j++] = t[--i]; o[j] = 0;
}
static void log_w(const wchar_t *s) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\UNINSTALL_LOG.TXT", 0x40000000u, 0, 0, 4, 0x80, 0);
    if (f == (H)-1) return;
    F(iSetFilePointer, U(*)(H, int, int *, U))(f, 0, 0, 2);
    char b[160]; int i = 0; while (s[i] && i < 156) { b[i] = s[i] < 128 ? (char)s[i] : '?'; i++; }
    b[i++] = '\r'; b[i++] = '\n';
    U w = 0; F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, b, (U)i, &w, 0);
    F(iCloseHandle, int(*)(H))(f);
}

static void close_kwid_apps(void) {
    static const wchar_t *cls[9] = {
        u"KwidBootPillV1", u"KwidBootV1", u"KwidPillV1", u"KwidVidBarV1",
        u"KwidHomeV5", u"KwidPlayerV3", u"KwidMapV6", u"KwidVideoV1", u"SnurkPlayer"
    };
    for (int i = 0; i < 9; i++) {
        H w = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(cls[i], 0);
        if (w) {
            F(iPostMessageW, int(*)(H, U, U, int))(w, 0x8001u /* release audio */, 0, 0);
            F(iPostMessageW, int(*)(H, U, U, int))(w, 0x0010u /* WM_CLOSE */, 0, 0);
        }
    }
    F(iSleep, void(*)(U))(320);
}

/* Hard safety guard: strictly refuses to delete anything outside \Storage Card4\KWID */
static void remove_dir_safe(const wchar_t *dir) {
    if (!starts_with(dir, u"\\Storage Card4\\KWID")) return;
    wchar_t pat[260]; wcpy(pat, dir, 260); wcat(pat, u"\\*.*", 260);
    WIN32_FIND_DATAW fd; memset(&fd, 0, sizeof(fd));
    H h = F(iFindFirstFileW, H(*)(const wchar_t *, WIN32_FIND_DATAW *))(pat, &fd);
    if (h != (H)-1) {
        do {
            if (fd.name[0] == '.') continue;
            wchar_t p[260]; wcpy(p, dir, 260); wcat(p, u"\\", 260); wcat(p, fd.name, 260);
            if (!starts_with(p, u"\\Storage Card4\\KWID\\")) continue;
            if (fd.attr & 0x10u) remove_dir_safe(p);
            else {
                if (F(iDeleteFileW, int(*)(const wchar_t *))(p)) g_del_cnt++;
            }
        } while (F(iFindNextFileW, int(*)(H, WIN32_FIND_DATAW *))(h, &fd));
        F(iFindClose, int(*)(H))(h);
    }
    F(iRemoveDirectoryW, int(*)(const wchar_t *))(dir);
}

static void launch_stock(void) {
    PROCINFO pi; memset(&pi, 0, sizeof(pi));
    if (F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
        u"\\Storage Card\\System\\AppMain.exe", 0, 0, 0, 0, 0, 0, 0, 0, &pi)) {
        if (pi.proc) F(iCloseHandle, int(*)(H))(pi.proc);
        if (pi.thread) F(iCloseHandle, int(*)(H))(pi.thread);
    }
}

static u16 rgb565(int r, int g, int b) { return (u16)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
static void fill_rr(int x, int y, int w, int h, int rad, int r, int g, int b) {
    u16 c = rgb565(r, g, b);
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) {
            int dx = i < x + rad ? (x + rad - i) : (i >= x + w - rad ? (i - (x + w - rad - 1)) : 0);
            int dy = j < y + rad ? (y + rad - j) : (j >= y + h - rad ? (j - (y + h - rad - 1)) : 0);
            if (dx * dx + dy * dy <= rad * rad) g_dib[j * SCR_W + i] = c;
        }
}
static void draw_txt(H dc, H fnt, int x, int y, int w, int h, const wchar_t *s, U bgr, U fmt) {
    RECT rc; rc.left = x; rc.top = y; rc.right = x + w; rc.bottom = y + h;
    F(iSelectObject, H(*)(H, H))(dc, fnt); F(iSetTextColor, U(*)(H, U))(dc, bgr);
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, s, -1, &rc, fmt | 0x800u);
}
static H make_font(int h, int w) { LOGFONTW lf; memset(&lf, 0, sizeof(lf)); lf.height = -h; lf.weight = w; lf.quality = 4; wcpy(lf.face, u"Tahoma", 32); return F(iCreateFontIndirectW, H(*)(const LOGFONTW *))(&lf); }

static void paint_all(H dc) {
    u16 bg = rgb565(12, 16, 24);
    for (int i = 0; i < SCR_W * SCR_H; i++) g_dib[i] = bg;

    fill_rr(28, 24, 744, 152, 18, 22, 28, 42);
    fill_rr(28, 206, 236, 128, 18, 37, 99, 235);    /* BACK TO STOCK */
    fill_rr(282, 206, 236, 128, 18, 190, 52, 68);   /* UNINSTALL + STOCK */
    fill_rr(536, 206, 236, 128, 18, 52, 60, 78);    /* CANCEL */
    fill_rr(28, 368, 744, 72, 14, 20, 26, 38);

    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);
    draw_txt(g_memdc, g_fnt_big, 52, 42, 696, 36, u"Return to Stock Renault MediaNav", 0x00FFFFFFu, 0x24);
    draw_txt(g_memdc, g_fnt_sm, 52, 92, 696, 64,
        u"Stock firmware files (\\Storage Card\\, NK.BIN, AppMain.exe, NNGNAVI.EXE)\n"
        u"were NEVER modified. Choose whether to just switch back to stock or\n"
        u"also remove \\Storage Card4\\KWID\\ from internal storage.",
        0x00CBD5E1u, 0x04);

    draw_txt(g_memdc, g_fnt_mid, 38,  206, 216, 128, u"BACK TO\nSTOCK MEDIANAV\n(Keep Installed)", 0x00FFFFFFu, 0x05);
    draw_txt(g_memdc, g_fnt_mid, 292, 206, 216, 128, u"UNINSTALL +\nBACK TO STOCK\n(Clean Card4)", 0x00FFFFFFu, 0x05);
    draw_txt(g_memdc, g_fnt_mid, 546, 206, 216, 128, u"CANCEL\n(Exit Tool)", 0x00FFFFFFu, 0x05);
    draw_txt(g_memdc, g_fnt_sm, 44, 368, 712, 72, g_status, 0x0099D334u, 0x24);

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
        if (y >= 206 && y < 334) {
            if (x >= 28 && x < 264) {
                close_kwid_apps();
                launch_stock();
                g_running = 0; F(iPostQuitMessage, void(*)(int))(0);
            } else if (x >= 282 && x < 518) {
                close_kwid_apps();
                g_del_cnt = 0;
                H lf = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\UNINSTALL_LOG.TXT", 0x40000000u, 0, 0, 2, 0x80, 0);
                if (lf != (H)-1) F(iCloseHandle, int(*)(H))(lf);
                remove_dir_safe(u"\\Storage Card4\\KWID");
                wcpy(g_status, u"Removed ", 96);
                wchar_t n[12]; fmt_u_w(n, (U)g_del_cnt); wcat(g_status, n, 96);
                wcat(g_status, u" files from \\Storage Card4\\KWID\\.", 96);
                log_w(g_status);
                launch_stock();
                g_running = 0; F(iPostQuitMessage, void(*)(int))(0);
            } else if (x >= 536 && x < 772) {
                g_running = 0; F(iPostQuitMessage, void(*)(int))(0);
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
    wcpy(g_status, u"Tip: You can also unplug the USB drive & restart ignition to boot stock.", 96);

    H sdc = F(iGetDC, H(*)(H))(0);
    BMI bi; memset(&bi, 0, sizeof(bi));
    bi.size = 40; bi.w = SCR_W; bi.h = -SCR_H; bi.planes = 1; bi.bpp = 16; bi.comp = 3;
    bi.masks[0] = 0xF800; bi.masks[1] = 0x07E0; bi.masks[2] = 0x001F;
    g_bmp = F(iCreateDIBSection, H(*)(H, const BMI *, U, void **, H, U))(sdc, &bi, 0, (void **)&g_dib, 0, 0);
    g_memdc = F(iCreateCompatibleDC, H(*)(H))(sdc);
    F(iReleaseDC, int(*)(H, H))(0, sdc);
    if (!g_bmp || !g_dib || !g_memdc) return 2;
    F(iSelectObject, H(*)(H, H))(g_memdc, g_bmp);

    g_fnt_big = make_font(22, 700);
    g_fnt_mid = make_font(16, 600);
    g_fnt_sm  = make_font(13, 400);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidStockV1";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidStockV1", u"KWID Return to Stock", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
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
    F(iDeleteDC, int(*)(H))(g_memdc);
    F(iDeleteObject, int(*)(H))(g_bmp);
    return 0;
}
