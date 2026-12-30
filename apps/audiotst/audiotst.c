/* AUDIOTST.EXE — WinCE 6.0 Audio Device Inspector & Tone Tester for MediaNav (LAN5200WR2)
 * Lists exact names of ALL waveOut devices (dev0, dev1, ...) using waveOutGetDevCapsW,
 * logs them to \MD\AUDIO_DEV.TXT, and lets you play a loud 440 Hz test tone on:
 *   - WAVE_MAPPER
 *   - Device 0 (dev0)
 *   - Device 1 (dev1)
 *   - 44100 Hz vs 48000 Hz toggle
 * This immediately proves which device routes to the car's speakers vs silent/muted!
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
    iCreateFileW, iWriteFile, iCloseHandle, iSetFilePointer,
    iFindWindowW, iIsWindowVisible,
    iRegisterClassW, iCreateWindowExW, iDefWindowProcW,
    iShowWindow, iSetWindowPos, iInvalidateRect,
    iBeginPaint, iEndPaint, iGetDC, iReleaseDC,
    iCreateCompatibleDC, iCreateDIBSection, iSelectObject, iBitBlt,
    iDeleteDC, iDeleteObject,
    iCreateFontIndirectW, iSetBkMode, iSetTextColor, iDrawTextW,
    iPeekMessageW, iTranslateMessage, iDispatchMessageW, iPostQuitMessage,
    iSetTimer, iKillTimer, iSleep,
    iwaveOutGetNumDevs, iwaveOutGetDevCapsW, iwaveOutOpen, iwaveOutClose,
    iwaveOutPrepareHeader, iwaveOutUnprepareHeader, iwaveOutWrite,
    iwaveOutReset, iwaveOutSetVolume, iwaveOutGetVolume, imixerGetNumDevs,
    imessageBeep, iGetTickCount,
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
typedef struct {
    int height, width, escapement, orientation, weight;
    u8 italic, underline, strikeout, charset, out_prec, clip_prec, quality, pitch;
    wchar_t face[32];
} LOGFONTW;
typedef struct {
    u16 wMid, wPid; U vDriverVersion;
    wchar_t szPname[32];
    U dwFormats; u16 wChannels, wReserved1; U dwSupport;
} WAVEOUTCAPSW;
typedef struct {
    u16 wFormatTag, nChannels; U nSamplesPerSec, nAvgBytesPerSec;
    u16 nBlockAlign, wBitsPerSample, cbSize;
} WAVEFORMATEX;
typedef struct {
    char *lpData; U dwBufferLength, dwBytesRecorded, dwUser, dwFlags, dwLoops;
    void *lpNext; U reserved;
} WAVEHDR;

#define SCR_W 800
#define SCR_H 480
#define TONE_SAMPS 48000 /* ~1 sec stereo buffer */

static H g_hwnd, g_memdc, g_bmp;
static u16 *g_dib;
static H g_fnt_big, g_fnt_mid, g_fnt_sm;
static int g_running = 1, g_hidden_rvc = 0;

static U g_num_devs = 0, g_mixer_devs = 0, g_rate = 44100;
static wchar_t g_dev_name[4][40];
static U g_dev_fmt[4], g_dev_sup[4];
static wchar_t g_status[96];

static H g_hwo = 0;
static WAVEHDR g_wh __attribute__((aligned(32)));
static short g_tone[TONE_SAMPS * 2] __attribute__((aligned(32)));
static int g_tone_prep = 0;

static void wcpy(wchar_t *d, const wchar_t *s, int m) { int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0; }
static int wlen(const wchar_t *s) { int i = 0; while (s[i]) i++; return i; }
static void fmt_u_a(char *o, U v) {
    char t[12]; int i = 0, j = 0; if (!v) { o[0]='0'; o[1]=0; return; }
    while (v) { t[i++] = (char)('0' + (v % 10)); v /= 10; } while (i) o[j++] = t[--i]; o[j] = 0;
}
static void fmt_x_a(char *o, U v) {
    static const char hx[] = "0123456789ABCDEF";
    o[0] = '0'; o[1] = 'x';
    for (int i = 0; i < 8; i++) o[2 + i] = hx[(v >> (28 - i * 4)) & 0xF];
    o[10] = 0;
}
static void fmt_u_w(wchar_t *o, U v) {
    wchar_t t[12]; int i = 0, j = 0; if (!v) { o[0]='0'; o[1]=0; return; }
    while (v) { t[i++] = (wchar_t)('0' + (v % 10)); v /= 10; } while (i) o[j++] = t[--i]; o[j] = 0;
}
static void log_str(const char *s) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\AUDIO_DEV.TXT", 0x40000000u, 0, 0, 4, 0x80, 0);
    if (f == (H)-1) return;
    F(iSetFilePointer, U(*)(H, int, int *, U))(f, 0, 0, 2);
    U w = 0, l = 0; while (s[l]) l++;
    F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, s, l, &w, 0);
    F(iCloseHandle, int(*)(H))(f);
}
static void log_kv(const char *k, U v, int hex) {
    char n[16]; if (hex) fmt_x_a(n, v); else fmt_u_a(n, v);
    log_str(k); log_str("="); log_str(n); log_str("\r\n");
}
static void log_wstr(const char *k, const wchar_t *ws) {
    char b[64]; int i = 0; while (ws[i] && i < 62) { b[i] = ws[i] < 128 ? (char)ws[i] : '?'; i++; } b[i] = 0;
    log_str(k); log_str("="); log_str(b); log_str("\r\n");
}

static void stop_tone(void) {
    if (g_hwo) {
        F(iwaveOutReset, U(*)(H))(g_hwo);
        if (g_tone_prep) {
            F(iwaveOutUnprepareHeader, U(*)(H, WAVEHDR *, U))(g_hwo, &g_wh, sizeof(WAVEHDR));
            g_tone_prep = 0;
        }
        F(iwaveOutClose, U(*)(H))(g_hwo);
        g_hwo = 0;
    }
}

/* Pure integer triangle/square-blend 440 Hz tone (loud & unmistakable, zero float!) */
static void gen_tone(U rate) {
    int period = (int)(rate / 440u);
    if (period < 8) period = 8;
    int half = period / 2;
    for (U i = 0; i < rate && i < TONE_SAMPS; i++) {
        int ph = (int)(i % (U)period);
        int val = (ph < half) ? ((ph * 48000) / half - 24000) : (24000 - ((ph - half) * 48000) / half);
        /* Soft amplitude */
        short s = (short)(val * 3 / 4);
        g_tone[i * 2] = s;
        g_tone[i * 2 + 1] = s;
    }
}

static void play_on_dev(U dev_id, const wchar_t *lbl) {
    stop_tone();
    gen_tone(g_rate);
    WAVEFORMATEX wfx; memset(&wfx, 0, sizeof(wfx));
    wfx.wFormatTag = 1; wfx.nChannels = 2; wfx.nSamplesPerSec = g_rate;
    wfx.wBitsPerSample = 16; wfx.nBlockAlign = 4; wfx.nAvgBytesPerSec = g_rate * 4;

    U rc = F(iwaveOutOpen, U(*)(H *, U, const WAVEFORMATEX *, U, U, U))(&g_hwo, dev_id, &wfx, 0, 0, 0);
    log_str("--- PLAY "); log_wstr("dev", lbl); log_kv("rate", g_rate, 0); log_kv("open_rc", rc, 0);
    if (rc != 0) {
        wcpy(g_status, u"waveOutOpen failed rc=", 96);
        fmt_u_w(g_status + wlen(g_status), rc);
        return;
    }
    U vpre = 0;
    U gvrc = F(iwaveOutGetVolume, U(*)(H, U *))(g_hwo, &vpre);
    log_kv("tick_ms", F(iGetTickCount, U(*)(void))(), 0);
    log_kv("pre_getVol_rc", gvrc, 0); log_kv("pre_getVol", vpre, 1);
    U vrc = F(iwaveOutSetVolume, U(*)(H, U))(g_hwo, 0xFFFFFFFFu);
    U vget = 0; F(iwaveOutGetVolume, U(*)(H, U *))(g_hwo, &vget);
    log_kv("setVol_rc", vrc, 0); log_kv("getVol", vget, 1);

    memset(&g_wh, 0, sizeof(WAVEHDR));
    g_wh.lpData = (char *)g_tone;
    g_wh.dwBufferLength = (g_rate < TONE_SAMPS ? g_rate : TONE_SAMPS) * 4u;
    U prc = F(iwaveOutPrepareHeader, U(*)(H, WAVEHDR *, U))(g_hwo, &g_wh, sizeof(WAVEHDR));
    U wrc = 999;
    if (prc == 0) {
        g_tone_prep = 1;
        wrc = F(iwaveOutWrite, U(*)(H, WAVEHDR *, U))(g_hwo, &g_wh, sizeof(WAVEHDR));
    }
    log_kv("prep_rc", prc, 0); log_kv("write_rc", wrc, 0);

    wcpy(g_status, lbl, 96);
    int p = wlen(g_status);
    wcpy(g_status + p, u": open=", 96 - p); p = wlen(g_status);
    fmt_u_w(g_status + p, rc); p = wlen(g_status);
    wcpy(g_status + p, u" prep=", 96 - p); p = wlen(g_status);
    fmt_u_w(g_status + p, prc); p = wlen(g_status);
    wcpy(g_status + p, u" wr=", 96 - p); p = wlen(g_status);
    fmt_u_w(g_status + p, wrc); p = wlen(g_status);
    wcpy(g_status + p, u" (Playing 1s 440Hz beep!)", 96 - p);
}

static void log_win(const char *label, const wchar_t *cls) {
    H w = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(cls, 0);
    int vis = w ? F(iIsWindowVisible, int(*)(H))(w) : 0;
    log_str(label); log_str(w ? (vis ? "=PRESENT_VIS\r\n" : "=PRESENT_HIDDEN\r\n") : "=ABSENT\r\n");
}

static void probe_devs(void) {
    /* Truncate log fresh */
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\AUDIO_DEV.TXT", 0x40000000u, 0, 0, 2, 0x80, 0);
    if (f != (H)-1) F(iCloseHandle, int(*)(H))(f);

    g_num_devs = F(iwaveOutGetNumDevs, U(*)(void))();
    g_mixer_devs = F(imixerGetNumDevs, U(*)(void))();
    log_str("=== AUDIOTST STATE DUMP ===\r\n");
    log_kv("tick_ms", F(iGetTickCount, U(*)(void))(), 0);
    log_kv("waveOutGetNumDevs", g_num_devs, 0);
    log_kv("mixerGetNumDevs", g_mixer_devs, 0);
    log_win("win_ULC_LAUNCHER", u"ULC LAUNCHER");
    log_win("win_MGRMCM", u"MGRMCM");
    log_win("win_Desktop", u"DesktopExplorerWindow");
    log_win("win_KwidHome", u"KwidHomeV5");
    log_win("win_KwidPlayer", u"KwidPlayerV3");
    log_win("win_KwidVideo", u"KwidVideoV1");
    log_win("win_SnurkPlayer", u"SnurkPlayer");

    for (U i = 0; i < g_num_devs && i < 4; i++) {
        WAVEOUTCAPSW caps; memset(&caps, 0, sizeof(caps));
        U rc = F(iwaveOutGetDevCapsW, U(*)(U, WAVEOUTCAPSW *, U))(i, &caps, sizeof(caps));
        log_kv("dev_id", i, 0);
        log_kv("caps_rc", rc, 0);
        log_wstr("szPname", caps.szPname);
        log_kv("dwFormats", caps.dwFormats, 1);
        log_kv("wChannels", caps.wChannels, 0);
        log_kv("dwSupport", caps.dwSupport, 1);
        wcpy(g_dev_name[i], caps.szPname[0] ? caps.szPname : u"(unnamed)", 40);
        g_dev_fmt[i] = caps.dwFormats;
        g_dev_sup[i] = caps.dwSupport;
        /* Read current device volume without mutating it first */
        WAVEFORMATEX wfx; memset(&wfx, 0, sizeof(wfx));
        wfx.wFormatTag = 1; wfx.nChannels = 2; wfx.nSamplesPerSec = (i == 0) ? 48000u : 8000u;
        if (i == 1) wfx.nChannels = 1;
        wfx.wBitsPerSample = 16; wfx.nBlockAlign = (u16)(wfx.nChannels * 2); wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;
        H th = 0;
        U orc = F(iwaveOutOpen, U(*)(H *, U, const WAVEFORMATEX *, U, U, U))(&th, i, &wfx, 0, 0, 0);
        log_kv("probe_open_rc", orc, 0);
        if (orc == 0 && th) {
            U vol = 0; U vrc = F(iwaveOutGetVolume, U(*)(H, U *))(th, &vol);
            log_kv("probe_getVol_rc", vrc, 0);
            log_kv("probe_curVol", vol, 1);
            F(iwaveOutClose, U(*)(H))(th);
        }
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

static void paint_all(H dc) {
    u16 bg = rgb565(12, 16, 24);
    for (int i = 0; i < SCR_W * SCR_H; i++) g_dib[i] = bg;

    fill_rr(28, 20, 744, 150, 18, 22, 28, 42);
    /* Big device test buttons */
    fill_rr(28,  196, 232, 92, 16, 37, 99, 235);   /* DEV 0 */
    fill_rr(284, 196, 232, 92, 16, 16, 160, 128);  /* DEV 1 */
    fill_rr(540, 196, 232, 92, 16, 124, 58, 237);  /* WAVE_MAPPER */

    fill_rr(28,  312, 232, 74, 16, 44, 52, 72);    /* 44.1/48 kHz toggle */
    fill_rr(284, 312, 232, 74, 16, 217, 119, 6);   /* MessageBeep(0) */
    fill_rr(540, 312, 232, 74, 16, 190, 52, 68);   /* EXIT */

    fill_rr(28, 404, 744, 56, 14, 20, 26, 38);

    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);
    draw_txt(g_memdc, g_fnt_big, 48, 30, 560, 34, u"MediaNav Audio Device Tester", 0x00FFFFFFu, 0x24);

    wchar_t line[96];
    for (U i = 0; i < g_num_devs && i < 2; i++) {
        wcpy(line, i == 0 ? u"DEV 0: " : u"DEV 1: ", 96);
        int p = wlen(line);
        wcpy(line + p, g_dev_name[i], 96 - p);
        draw_txt(g_memdc, g_fnt_mid, 48, 74 + (int)i * 30, 700, 26, line, 0x00F8BD38u, 0x24);
    }
    wcpy(line, u"waveOut devs: ", 96); fmt_u_w(line + wlen(line), g_num_devs);
    wcpy(line + wlen(line), u"   |   mixer devs: ", 96 - wlen(line)); fmt_u_w(line + wlen(line), g_mixer_devs);
    draw_txt(g_memdc, g_fnt_sm, 48, 138, 700, 24, line, 0x00CBD5E1u, 0x24);

    draw_txt(g_memdc, g_fnt_big, 28,  212, 232, 34, u"TEST DEV 0",    0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_sm,  28,  248, 232, 24, u"440 Hz Beep",   0x00E0F2FEu, 0x25);
    draw_txt(g_memdc, g_fnt_big, 284, 212, 232, 34, u"TEST DEV 1",    0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_sm,  284, 248, 232, 24, u"440 Hz Beep",   0x00D1FAE5u, 0x25);
    draw_txt(g_memdc, g_fnt_big, 540, 212, 232, 34, u"TEST MAPPER",   0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_sm,  540, 248, 232, 24, u"WAVE_MAPPER",   0x00EDE9FEu, 0x25);

    draw_txt(g_memdc, g_fnt_mid, 28,  326, 232, 46, g_rate == 44100 ? u"RATE: 44.1 kHz" : u"RATE: 48.0 kHz", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_mid, 284, 326, 232, 46, u"SYSTEM BEEP", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_mid, 540, 326, 232, 46, u"EXIT",        0x00FFFFFFu, 0x25);

    draw_txt(g_memdc, g_fnt_sm, 44, 412, 712, 40, g_status, 0x0099D334u, 0x24);
    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    switch (msg) {
    case 0x0014: return 1;
    case 0x000F: {
        PAINTSTRUCT ps; H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        paint_all(dc); F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps); return 0;
    }
    case 0x0202: {
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        if (y >= 196 && y < 288) {
            if (x >= 28 && x < 260) play_on_dev(0, u"DEV 0");
            else if (x >= 284 && x < 516) play_on_dev(1, u"DEV 1");
            else if (x >= 540 && x < 772) play_on_dev(0xFFFFFFFFu, u"MAPPER");
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        } else if (y >= 312 && y < 386) {
            if (x >= 28 && x < 260) g_rate = (g_rate == 44100) ? 48000 : 44100;
            else if (x >= 284 && x < 516) {
                F(imessageBeep, int(*)(U))(0);
                log_str("MessageBeep(0) called\r\n");
                wcpy(g_status, u"Called MessageBeep(0) — did you hear a chime?", 96);
            } else if (x >= 540 && x < 772) {
                stop_tone(); g_running = 0; F(iPostQuitMessage, void(*)(int))(0);
            }
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        }
        return 0;
    }
    case 0x0113: {
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"RVC WND", 0);
        int on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (on && !g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 0); g_hidden_rvc = 1; }
        else if (!on && g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 5); F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u); g_hidden_rvc = 0; }
        return 0;
    }
    case 0x0002: F(iPostQuitMessage, void(*)(int))(0); return 0;
    }
    return F(iDefWindowProcW, int(*)(H, U, U, int))(h, msg, wp, lp);
}

static H make_font(int h, int w) { LOGFONTW lf; memset(&lf, 0, sizeof(lf)); lf.height = -h; lf.weight = w; lf.quality = 4; wcpy(lf.face, u"Tahoma", 32); return F(iCreateFontIndirectW, H(*)(const LOGFONTW *))(&lf); }

__attribute__((section(".text.entry")))
int entry(H inst, H prev, const wchar_t *cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    memset(__bss_start, 0, (U)(__bss_end - __bss_start));
    g_rate = 44100;
    wcpy(g_status, u"Tap DEV 0, DEV 1, MAPPER, or SYSTEM BEEP. Logs to \\MD\\AUDIO_DEV.TXT", 96);
    probe_devs();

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
    g_fnt_mid = make_font(16, 700);
    g_fnt_sm  = make_font(13, 600);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidAudioTst";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidAudioTst", u"Audio Test", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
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
    stop_tone();
    F(iKillTimer, int(*)(H, U))(g_hwnd, 1);
    F(iDeleteObject, int(*)(H))(g_fnt_big);
    F(iDeleteObject, int(*)(H))(g_fnt_mid);
    F(iDeleteObject, int(*)(H))(g_fnt_sm);
    F(iDeleteDC, int(*)(H))(g_memdc);
    F(iDeleteObject, int(*)(H))(g_bmp);
    return 0;
}
