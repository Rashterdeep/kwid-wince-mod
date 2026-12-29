/* INSTALL.EXE v1.0 — Safe, Non-Bricking Installer for Renault Kwid MediaNav (LAN5200WR2)
 * Copies the KWID suite from \MD\ ONLY into \Storage Card4\KWID\ (~32 MB of 1,849 MB free).
 *
 * SAFETY GUARANTEES:
 *   - NEVER touches \Storage Card\, NK.BIN, NB.BIN, NA.BIN, AppMain.exe, or NNGNAVI.EXE
 *   - Checks free space on \Storage Card4\ before copying (requires >= 64 MB free)
 *   - Verifies byte count of every copied file and logs every step to \MD\INSTALL_LOG.TXT
 *   - Fully reversible in 1 tap using STOCK.EXE ("UNINSTALL + STOCK")
 */

typedef unsigned short wchar_t;
typedef unsigned int U;
typedef unsigned short u16;
typedef unsigned char u8;
typedef unsigned long long U64;
typedef void *H;

extern void *IAT[];
extern char __bss_start[], __bss_end[];

enum {
    iCreateFileW, iReadFile, iWriteFile, iCloseHandle, iSetFilePointer, iGetFileSize,
    iCreateDirectoryW, iFindFirstFileW, iFindNextFileW, iFindClose,
    iGetDiskFreeSpaceExW, iCreateProcessW,
    iFindWindowW, iIsWindowVisible,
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
static int g_running = 1, g_hidden_rvc = 0, g_done = 0, g_ok_cnt = 0, g_err_cnt = 0, g_total = 0;
static U g_free_mb = 0;
static u8 g_buf[32768];
static wchar_t g_status[96], g_cur[96];

static int wlen(const wchar_t *s) { int i = 0; while (s[i]) i++; return i; }
static void wcpy(wchar_t *d, const wchar_t *s, int m) { int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0; }
static void wcat(wchar_t *d, const wchar_t *s, int m) {
    int l = wlen(d), i = 0; while (s[i] && l + i < m - 1) { d[l + i] = s[i]; i++; } d[l + i] = 0;
}
static void fmt_u_w(wchar_t *o, U v) {
    wchar_t t[12]; int i = 0, j = 0; if (!v) { o[0] = '0'; o[1] = 0; return; }
    while (v) { t[i++] = (wchar_t)('0' + (v % 10)); v /= 10; } while (i) o[j++] = t[--i]; o[j] = 0;
}
static void log_w(const wchar_t *s) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\INSTALL_LOG.TXT", 0x40000000u, 0, 0, 4, 0x80, 0);
    if (f == (H)-1) return;
    F(iSetFilePointer, U(*)(H, int, int *, U))(f, 0, 0, 2);
    char b[160]; int i = 0; while (s[i] && i < 156) { b[i] = s[i] < 128 ? (char)s[i] : '?'; i++; }
    b[i++] = '\r'; b[i++] = '\n';
    U w = 0; F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, b, (U)i, &w, 0);
    F(iCloseHandle, int(*)(H))(f);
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

static void paint_now(void) {
    u16 bg = rgb565(12, 16, 24);
    for (int i = 0; i < SCR_W * SCR_H; i++) g_dib[i] = bg;

    fill_rr(28, 24, 744, 152, 18, 22, 28, 42);
    fill_rr(28, 194, 744, 96, 16, 18, 24, 36);
    /* Progress track */
    fill_rr(52, 250, 696, 20, 10, 38, 46, 62);
    if (g_total > 0) {
        int pw = (696 * (g_ok_cnt + g_err_cnt)) / g_total;
        if (pw > 696) pw = 696;
        if (pw > 20) fill_rr(52, 250, pw, 20, 10, g_err_cnt ? 234 : 16, g_err_cnt ? 179 : 185, g_err_cnt ? 8 : 129);
    }

    fill_rr(28,  312, 236, 78, 16, 16, 148, 112);   /* INSTALL */
    fill_rr(282, 312, 236, 78, 16, 37, 99, 235);    /* LAUNCH INSTALLED */
    fill_rr(536, 312, 236, 78, 16, 190, 52, 68);    /* EXIT */
    fill_rr(28,  408, 744, 48, 14, 20, 26, 38);

    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);
    draw_txt(g_memdc, g_fnt_big, 52, 38, 696, 34, u"KWID MediaNav Safe Installer", 0x00FFFFFFu, 0x24);
    draw_txt(g_memdc, g_fnt_sm, 52, 80, 696, 62,
        u"Target: \\Storage Card4\\KWID\\  (safe user space, ~32 MB)\n"
        u"NEVER modifies \\Storage Card\\, NK.BIN, AppMain.exe, or NNGNAVI.EXE.\n"
        u"To revert cleanly at any time, run STOCK.EXE -> UNINSTALL + STOCK.",
        0x00CBD5E1u, 0x04);
    wchar_t fr[40]; wcpy(fr, u"Free space on Storage Card4: ", 40);
    wchar_t fn[12]; fmt_u_w(fn, g_free_mb); wcat(fr, fn, 40); wcat(fr, u" MB", 40);
    draw_txt(g_memdc, g_fnt_sm, 52, 146, 696, 22, fr, g_free_mb >= 64 ? 0x0099D334u : 0x0024BFFBu, 0x24);

    draw_txt(g_memdc, g_fnt_mid, 52, 208, 696, 32, g_cur, 0x00FFFFFFu, 0x24);

    draw_txt(g_memdc, g_fnt_mid, 28,  312, 236, 78, u"INSTALL SUITE\n(Safe Copy)", 0x00FFFFFFu, 0x05);
    draw_txt(g_memdc, g_fnt_mid, 282, 312, 236, 78, u"LAUNCH KWID\nFROM STORAGE", 0x00FFFFFFu, 0x05);
    draw_txt(g_memdc, g_fnt_mid, 536, 312, 236, 78, u"EXIT", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_sm, 44, 408, 712, 48, g_status, g_err_cnt ? 0x0024BFFBu : 0x0099D334u, 0x24);

    H dc = F(iGetDC, H(*)(H))(g_hwnd);
    if (dc) {
        F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
        F(iReleaseDC, int(*)(H, H))(g_hwnd, dc);
    }
}

static int copy_file_checked(const wchar_t *src, const wchar_t *dst) {
    wcpy(g_cur, u"Copying: ", 96); wcat(g_cur, dst, 96);
    paint_now();

    H in = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(src, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (in == (H)-1) { g_err_cnt++; log_w(u"ERR open src:"); log_w(src); return 0; }
    U src_sz = F(iGetFileSize, U(*)(H, U *))(in, 0);
    H out = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(dst, 0x40000000u, 0, 0, 2, 0x80, 0);
    if (out == (H)-1) { F(iCloseHandle, int(*)(H))(in); g_err_cnt++; log_w(u"ERR open dst:"); log_w(dst); return 0; }
    U total = 0, got = 0, wr = 0;
    while (F(iReadFile, int(*)(H, void *, U, U *, void *))(in, g_buf, sizeof(g_buf), &got, 0) && got > 0) {
        if (!F(iWriteFile, int(*)(H, const void *, U, U *, void *))(out, g_buf, got, &wr, 0) || wr != got) {
            F(iCloseHandle, int(*)(H))(in); F(iCloseHandle, int(*)(H))(out);
            g_err_cnt++; log_w(u"ERR write:"); log_w(dst); return 0;
        }
        total += got;
    }
    F(iCloseHandle, int(*)(H))(in);
    F(iCloseHandle, int(*)(H))(out);
    if (src_sz != 0xFFFFFFFFu && total != src_sz) {
        g_err_cnt++; log_w(u"ERR size mismatch:"); log_w(dst); return 0;
    }
    g_ok_cnt++;
    return 1;
}

static void count_dir(const wchar_t *src_dir, int *cnt) {
    wchar_t pat[260]; wcpy(pat, src_dir, 260); wcat(pat, u"\\*.*", 260);
    WIN32_FIND_DATAW fd; memset(&fd, 0, sizeof(fd));
    H h = F(iFindFirstFileW, H(*)(const wchar_t *, WIN32_FIND_DATAW *))(pat, &fd);
    if (h == (H)-1) return;
    do {
        if (fd.name[0] == '.') continue;
        wchar_t sp[260]; wcpy(sp, src_dir, 260); wcat(sp, u"\\", 260); wcat(sp, fd.name, 260);
        if (fd.attr & 0x10u) count_dir(sp, cnt);
        else (*cnt)++;
    } while (F(iFindNextFileW, int(*)(H, WIN32_FIND_DATAW *))(h, &fd));
    F(iFindClose, int(*)(H))(h);
}

static void copy_dir(const wchar_t *src_dir, const wchar_t *dst_dir) {
    F(iCreateDirectoryW, int(*)(const wchar_t *, void *))(dst_dir, 0);
    wchar_t pat[260]; wcpy(pat, src_dir, 260); wcat(pat, u"\\*.*", 260);
    WIN32_FIND_DATAW fd; memset(&fd, 0, sizeof(fd));
    H h = F(iFindFirstFileW, H(*)(const wchar_t *, WIN32_FIND_DATAW *))(pat, &fd);
    if (h == (H)-1) return;
    do {
        if (fd.name[0] == '.') continue;
        wchar_t sp[260], dp[260];
        wcpy(sp, src_dir, 260); wcat(sp, u"\\", 260); wcat(sp, fd.name, 260);
        wcpy(dp, dst_dir, 260); wcat(dp, u"\\", 260); wcat(dp, fd.name, 260);
        if (fd.attr & 0x10u) copy_dir(sp, dp);
        else copy_file_checked(sp, dp);
    } while (F(iFindNextFileW, int(*)(H, WIN32_FIND_DATAW *))(h, &fd));
    F(iFindClose, int(*)(H))(h);
}

static void check_free(void) {
    U64 avail = 0, total = 0, freeb = 0;
    if (F(iGetDiskFreeSpaceExW, int(*)(const wchar_t *, U64 *, U64 *, U64 *))(u"\\Storage Card4\\", &avail, &total, &freeb))
        g_free_mb = (U)(avail >> 20);
    else
        g_free_mb = 0;
}

static void run_install(void) {
    check_free();
    if (g_free_mb < 64) {
        wcpy(g_status, u"ERROR: Need at least 64 MB free on \\Storage Card4\\!", 96);
        paint_now(); return;
    }
    H lf = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\INSTALL_LOG.TXT", 0x40000000u, 0, 0, 2, 0x80, 0);
    if (lf != (H)-1) F(iCloseHandle, int(*)(H))(lf);
    log_w(u"=== KWID SAFE INSTALL TO \\Storage Card4\\KWID\\ ===");

    static const wchar_t *exes[7] = {
        u"KWIDHOME.EXE", u"PLAYER.EXE", u"MAP.EXE",
        u"VIDEO.EXE", u"SnurkPlayer.exe", u"AUDIOTST.EXE", u"STOCK.EXE"
    };
    g_ok_cnt = 0; g_err_cnt = 0; g_total = 7;
    count_dir(u"\\MD\\KWID", &g_total);
    F(iCreateDirectoryW, int(*)(const wchar_t *, void *))(u"\\Storage Card4\\KWID", 0);

    for (int i = 0; i < 7; i++) {
        wchar_t sp[128], dp[128];
        wcpy(sp, u"\\MD\\", 128); wcat(sp, exes[i], 128);
        wcpy(dp, u"\\Storage Card4\\KWID\\", 128); wcat(dp, exes[i], 128);
        copy_file_checked(sp, dp);
    }
    copy_dir(u"\\MD\\KWID", u"\\Storage Card4\\KWID");

    g_done = 1;
    wcpy(g_cur, g_err_cnt == 0 ? u"Install complete & verified! Stock OS untouched." : u"Completed with errors — check \\MD\\INSTALL_LOG.TXT", 96);
    wcpy(g_status, u"Copied ", 96);
    wchar_t n[12]; fmt_u_w(n, (U)g_ok_cnt); wcat(g_status, n, 96);
    wcat(g_status, u" files OK, ", 96);
    fmt_u_w(n, (U)g_err_cnt); wcat(g_status, n, 96);
    wcat(g_status, u" errors. Log: \\MD\\INSTALL_LOG.TXT", 96);
    log_w(g_status);
    paint_now();
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    (void)wp;
    switch (msg) {
    case 0x0014: return 1;
    case 0x000F: {
        PAINTSTRUCT ps; H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        (void)dc; F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps); paint_now(); return 0;
    }
    case 0x0201: {
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        if (y >= 312 && y < 390) {
            if (x >= 28 && x < 264) run_install();
            else if (x >= 282 && x < 518) {
                PROCINFO pi; memset(&pi, 0, sizeof(pi));
                if (F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
                    u"\\Storage Card4\\KWID\\KWIDHOME.EXE", 0, 0, 0, 0, 0, 0, 0, 0, &pi)) {
                    if (pi.proc) F(iCloseHandle, int(*)(H))(pi.proc);
                    if (pi.thread) F(iCloseHandle, int(*)(H))(pi.thread);
                    g_running = 0; F(iPostQuitMessage, void(*)(int))(0);
                } else {
                    wcpy(g_status, u"Run INSTALL SUITE first (KWIDHOME.EXE not found yet).", 96);
                    paint_now();
                }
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
    check_free();
    wcpy(g_cur, u"Ready. Tap INSTALL SUITE to copy safely to \\Storage Card4\\KWID\\.", 96);
    wcpy(g_status, u"100% reversible — never overwrites stock MediaNav firmware files.", 96);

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
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidInstallV1";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidInstallV1", u"KWID Installer", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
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
