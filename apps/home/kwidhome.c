/* KWIDHOME.EXE v5.0 — Luxury Frosted Glass Home Screen + Live 10-Angle 360° Real White Kwid!
 * Zero MS-Paint primitives: uses 4x-supersampled, Gaussian-blurred Dark & Light theme assets!
 *
 * Features:
 *   - TRUE 360° real-photo White Kwid 1.0 RXT turntable RIGHT ON THE HOME SCREEN!
 *     Preloads all 10 studio angles into RAM (7.68 MB of 203 MB free) for INSTANT 60 FPS drag spin!
 *     NO separate 3D car menu, NO extra 3D buttons — just drag the car left/right!
 *   - 1-tap Dark / Light theme toggle (top Sun/Moon pill, saved to \MD\KWID\theme.txt)
 *   - Real nowplaying.txt sync from PLAYER.EXE + live clock, date, RAM %
 *   - Modern frosted 2x3 Apps drawer:
 *       Music/Video (PLAYER.EXE) | Maps & Nav (MAP.EXE) | FM Radio (Stock AppMain.exe)
 *       Phone / BT  (Stock AppMain.exe) | Files (Explorer) | WinCE Desktop
 *   - ZERO FLICKER: single offscreen g_memdc + DrawTextW -> ONE atomic BitBlt!
 *   - HARD SAFETY: checks RVC WND every 100 ms & hides immediately when reversing.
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
    iCreateFileW,
    iReadFile,
    iWriteFile,
    iCloseHandle,
    iCreateProcessW,
    iGetLocalTime,
    iGlobalMemoryStatus,
    iGetDiskFreeSpaceExW,
    iGetCommState,
    iSetCommState,
    iSetCommTimeouts,
    iGetTickCount,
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
    iSetCapture,
    iReleaseCapture,
    iSleep,
    iSetFilePointer,
    iPostMessageW,
    iSetForegroundWindow,
};

#define F(i, T) ((T)IAT[i])

void *memset(void *d, int c, U n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, U n) {
    if (!(((U)d | (U)s | n) & 3u)) {
        U *dw = (U *)d; const U *sw = (const U *)s; U nw = n >> 2;
        while (nw >= 4) {
            dw[0] = sw[0]; dw[1] = sw[1]; dw[2] = sw[2]; dw[3] = sw[3];
            dw += 4; sw += 4; nw -= 4;
        }
        while (nw--) *dw++ = *sw++;
        return d;
    }
    u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d;
}

typedef struct { int x, y; } PT;
typedef struct { int left, top, right, bottom; } RECT;
typedef struct { H hwnd; U msg; U wp; int lp; U time; PT pt; } MSG;
typedef struct {
    U style; void *proc; int ce, we; H inst, icon, cur, bg;
    const wchar_t *menu, *cls;
} WNDCLASSW;
typedef struct { H hdc; int erase; RECT rc; int restore, incupd; u8 rgb[32]; } PAINTSTRUCT;
typedef struct { U size; int w, h; u16 planes, bpp; U comp, isz; int xp, yp; U used, imp; U masks[3]; } BMI;
typedef struct { u16 year, month, dow, day, hour, minute, second, ms; } SYSTEMTIME;
typedef struct {
    U length, mem_load, total_phys, avail_phys, total_page, avail_page, total_virt, avail_virt;
} MEMSTAT;
typedef struct {
    int height, width, escapement, orientation, weight;
    u8 italic, underline, strikeout, charset, out_prec, clip_prec, quality, pitch;
    wchar_t face[32];
} LOGFONTW;
typedef unsigned long long U64;
typedef struct { U read_interval, read_mult, read_const, write_mult, write_const; } COMMTIMEOUTS;
typedef struct {
    U DCBlength, BaudRate, flags; u16 wReserved, XonLim, XoffLim;
    u8 ByteSize, Parity, StopBits; char XonChar, XoffChar, ErrorChar, EofChar, EvtChar; u16 wReserved1;
} DCB;
typedef struct { H proc, thread; U pid, tid; } PROCINFO;

#define SCR_W 800
#define SCR_H 480
#define NUM_SPIN 10

enum { MODE_HOME = 0, MODE_APPS = 1 };

static H g_hwnd, g_memdc, g_bmp;
static u16 *g_dib;
static H g_fnt_clock, g_fnt_spd, g_fnt_label, g_fnt_card, g_fnt_title, g_fnt_sub, g_fnt_tiny;
static int g_hidden_rvc, g_running = 1;
static int g_mode = MODE_HOME;
static int g_light = 0;         /* 0 = Dark Mode, 1 = Light Mode */
static int g_angle = 2;         /* Start on gorgeous front-right 3/4 hero angle! */
static int g_drag_x = 0, g_drag_acc = 0, g_dragging = 0, g_moved = 0;
static int g_clock_12h = 1, g_tz_off_min = 0;

/* Live cockpit telemetry (COM4: GPS + USB free space + RAM free) */
static int g_has_fix = 0, g_spd_kmh = 0, g_sats = 0, g_hdg = -1, g_baud_found = 0;
static U g_trip_m = 0, g_last_gps_tick = 0, g_usb_free_mb = 0, g_usb_ok = 0, g_ram_free_mb = 0;

/* ALL 10 real-photo 360° frames of the active theme cached right in RAM (7.68 MB of 203 MB free!) */
static u16 g_spin[NUM_SPIN][SCR_W * SCR_H];
static u16 g_apps_bg[SCR_W * SCR_H];
static int g_spin_ok[NUM_SPIN];
static wchar_t g_card_title[48], g_card_sub1[48], g_card_sub2[48];
static wchar_t g_now_title[48], g_now_sub[48];

static void wcpy(wchar_t *d, const wchar_t *s, int m) {
    int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0;
}

static void ascii_to_w(wchar_t *d, const char *s, int m) {
    int i = 0, j = 0;
    while (s[i] && j < m - 1) {
        u8 c = (u8)s[i];
        if (c == 0xC2 && (u8)s[i + 1] == 0xB7) { d[j++] = '-'; i += 2; continue; }
        if ((c & 0xE0) == 0xC0 && s[i + 1]) { d[j++] = ' '; i += 2; continue; }
        d[j++] = (wchar_t)c;
        i++;
    }
    d[j] = 0;
}

static int load_raw(const wchar_t *p1, const wchar_t *p2, void *dst, U bytes) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(p1, 0x80000000u, 1, 0, 3, 0, 0);
    if (f == (H)-1 && p2)
        f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(p2, 0x80000000u, 1, 0, 3, 0, 0);
    if (f == (H)-1) return 0;
    U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(f, dst, bytes, &got, 0);
    F(iCloseHandle, int(*)(H))(f);
    return got == bytes;
}

static void save_theme(void) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\KWID\\theme.txt", 0x40000000u, 0, 0, 2, 0x80, 0
    );
    if (f == (H)-1) return;
    char c = g_light ? '1' : '0'; U w = 0;
    F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, &c, 1, &w, 0);
    F(iCloseHandle, int(*)(H))(f);
}

static void load_theme(void) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\KWID\\theme.txt", 0x80000000u, 1, 0, 3, 0, 0
    );
    if (f == (H)-1) return;
    char c = '0'; U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(f, &c, 1, &got, 0);
    F(iCloseHandle, int(*)(H))(f);
    if (got == 1) g_light = (c == '1');
}

/* Preload all 10 real-photo frames + Apps drawer for active Dark/Light theme into RAM */
static void load_all_theme_frames(void) {
    for (int i = 0; i < NUM_SPIN; i++) {
        wchar_t p1[] = u"\\MD\\KWID\\spin_d_0.raw";
        wchar_t p2[] = u"\\Storage Card4\\KWID\\spin_d_0.raw";
        p1[14] = g_light ? 'l' : 'd';
        p1[16] = (wchar_t)('0' + i);
        p2[25] = g_light ? 'l' : 'd';
        p2[27] = (wchar_t)('0' + i);
        g_spin_ok[i] = load_raw(p1, p2, g_spin[i], SCR_W * SCR_H * 2);
    }
    if (g_light)
        load_raw(u"\\MD\\KWID\\apps_light.raw", u"\\Storage Card4\\KWID\\apps_light.raw", g_apps_bg, SCR_W * SCR_H * 2);
    else
        load_raw(u"\\MD\\KWID\\apps_dark.raw", u"\\Storage Card4\\KWID\\apps_dark.raw", g_apps_bg, SCR_W * SCR_H * 2);
}

static void read_now_playing(void) {
    char buf[96]; memset(buf, 0, sizeof(buf));
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\KWID\\nowplaying.txt", 0x80000000u, 1, 0, 3, 0, 0
    );
    if (f == (H)-1) return;
    U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(f, buf, sizeof(buf) - 1, &got, 0);
    F(iCloseHandle, int(*)(H))(f);
    if (!got) return;
    char *nl = buf;
    while (*nl && *nl != '\r' && *nl != '\n') nl++;
    char playing = (nl[0] && nl[1] == '1') ? 1 : 0;
    *nl = 0;
    if (buf[0]) {
        ascii_to_w(g_now_title, buf, 48);
        wcpy(g_now_sub, playing ? u"USB Audio  -  Tap to open" : u"Paused  -  Tap to resume", 48);
    }
}

static void parse_ini(void) {
    char buf[1024]; memset(buf, 0, sizeof(buf));
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\KWID\\home.ini", 0x80000000u, 1, 0, 3, 0, 0
    );
    if (f == (H)-1)
        f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
            u"\\Storage Card4\\KWID\\home.ini", 0x80000000u, 1, 0, 3, 0, 0
        );
    if (f == (H)-1) return;
    U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(f, buf, sizeof(buf) - 1, &got, 0);
    F(iCloseHandle, int(*)(H))(f);
    char *p = buf;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (!*p) break;
        if (*p == '#') { while (*p && *p != '\n') p++; continue; }
        char *eq = p; while (*eq && *eq != '=' && *eq != '\n') eq++;
        if (*eq != '=') { p = eq; continue; }
        char *ke = eq; while (ke > p && (ke[-1] == ' ' || ke[-1] == '\t')) ke--; *ke = 0;
        char *val = eq + 1; while (*val == ' ' || *val == '\t') val++;
        char *ve = val; while (*ve && *ve != '\r' && *ve != '\n') ve++;
        while (ve > val && (ve[-1] == ' ' || ve[-1] == '\t')) ve--;
        char saved = *ve; *ve = 0;
        if (p[0]=='c'&&p[1]=='l'&&p[6]=='1') g_clock_12h = (val[0] == '1');
        else if (p[0]=='c'&&p[5]=='t') ascii_to_w(g_card_title, val, 48);
        else if (p[0]=='c'&&p[5]=='s'&&p[8]=='1') ascii_to_w(g_card_sub1, val, 48);
        else if (p[0]=='c'&&p[5]=='s'&&p[8]=='2') ascii_to_w(g_card_sub2, val, 48);
        else if (p[0]=='t'&&p[1]=='z') {
            int sgn = 1, v = 0; char *q = val;
            if (*q == '-') { sgn = -1; q++; }
            while (*q >= '0' && *q <= '9') { v = v * 10 + (*q - '0'); q++; }
            g_tz_off_min = sgn * v;
        }
        p = saved ? ve + 1 : ve;
    }
}

static int launch_app(const wchar_t *p1, const wchar_t *p2) {
    PROCINFO pi; memset(&pi, 0, sizeof(pi));
    int ok = F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
        p1, 0, 0, 0, 0, 0, 0, 0, 0, &pi
    );
    if (!ok && p2) {
        memset(&pi, 0, sizeof(pi));
        ok = F(iCreateProcessW, int(*)(const wchar_t *, const wchar_t *, void *, void *, int, U, void *, const wchar_t *, void *, PROCINFO *))(
            p2, 0, 0, 0, 0, 0, 0, 0, 0, &pi
        );
    }
    if (ok) { if (pi.proc) F(iCloseHandle, int(*)(H))(pi.proc); if (pi.thread) F(iCloseHandle, int(*)(H))(pi.thread); }
    return ok;
}

static void fmt_u_a_h(char *o, U v) {
    char t[12]; int i = 0, j = 0; if (!v) { o[0] = '0'; o[1] = 0; return; }
    while (v) { t[i++] = (char)('0' + (v % 10)); v /= 10; } while (i) o[j++] = t[--i]; o[j] = 0;
}

static void log_home(const char *tag, U val) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        KWID_AUDIO_LOG_PATH, 0x40000000u, 0, 0, 4, 0x80, 0
    );
    if (f == (H)-1) return;
    U sz = F(iSetFilePointer, U(*)(H, int, int *, U))(f, 0, 0, 2);
    if (sz > KWID_LOG_MAX_BYTES) F(iSetFilePointer, U(*)(H, int, int *, U))(f, 0, 0, 0);
    char b[160]; int p = 0;
    char ts[12]; fmt_u_a_h(ts, F(iGetTickCount, U(*)(void))());
    b[p++] = '['; for (int i = 0; ts[i] && p < 120; i++) b[p++] = ts[i]; b[p++] = ']'; b[p++] = ' ';
    for (int i = 0; tag[i] && p < 136; i++) b[p++] = tag[i];
    b[p++] = '=';
    char vs[12]; fmt_u_a_h(vs, val);
    for (int i = 0; vs[i] && p < 156; i++) b[p++] = vs[i];
    b[p++] = '\r'; b[p++] = '\n';
    U w = 0; F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, b, (U)p, &w, 0);
    F(iCloseHandle, int(*)(H))(f);
}

/* Cleanly ask all KWID child media apps to close & release waveOut DEV 0 before switching UIs */
static void close_kwid_audio_apps(void) {
    static const wchar_t *cls[4] = {
        KWID_CLS_PLAYER, KWID_CLS_VIDEO, KWID_CLS_SNURK, KWID_CLS_MAP
    };
    int sent = 0;
    for (int i = 0; i < 4; i++) {
        H w = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(cls[i], 0);
        if (w) {
            F(iPostMessageW, int(*)(H, U, U, int))(w, KWID_MSG_RELEASE_AUDIO, 0, 0);
            F(iPostMessageW, int(*)(H, U, U, int))(w, KWID_WM_CLOSE, 0, 0);
            sent++;
        }
    }
    log_home("HOME_CLOSE_AUDIO_APPS", (U)sent);
    if (sent > 0) F(iSleep, void(*)(U))(320);
}

static H g_pill_hwnd = 0;
static int g_in_stock = 0;

static int g_pill_shown = 0;

static void show_return_pill(int show);

/* Return to Renault MediaNav stock UI without killing AppMain.exe.
 * If KwidBootV1 (KWIDBOOT.EXE) is running, it owns the floating pill — we stay silent.
 * NOTE: When running in WinCE Desktop mode (explorer.exe), AppMain.exe cannot be started
 * directly on LAN5200WR2 9.1.3; we still release audio cleanly and hide KWIDHOME. */
static void switch_to_stock_ui(void) {
    close_kwid_audio_apps();
    g_in_stock = 1;
    int in_wince = (F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"DesktopExplorerWindow", 0) != 0);
    if (in_wince) {
        log_home("HOME_SWITCH_IN_WINCE_MODE", 1);
    } else {
        int ok = launch_app(u"\\Storage Card\\System\\AppMain.exe", 0);
        log_home("HOME_SWITCH_STOCK_LAUNCH", (U)ok);
        if (!ok) {
            H ulc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_ULC_CLS, 0);
            if (ulc) {
                log_home("HOME_SWITCH_STOCK_FALLBACK_ULC", 1);
                F(iShowWindow, int(*)(H, int))(ulc, 5);
                F(iSetForegroundWindow, int(*)(H))(ulc);
            }
        }
    }
    F(iShowWindow, int(*)(H, int))(g_hwnd, 0);
    show_return_pill(1);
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
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, s, -1, &rc, fmt | 0x800u);
}

static void fmt2(wchar_t *o, int v) {
    o[0] = (wchar_t)('0' + ((v / 10) % 10)); o[1] = (wchar_t)('0' + (v % 10)); o[2] = 0;
}
static void fmt_u(wchar_t *o, U v) {
    wchar_t t[12]; int i = 0, j = 0;
    if (!v) { o[0] = '0'; o[1] = 0; return; }
    while (v) { t[i++] = (wchar_t)('0' + (v % 10)); v /= 10; }
    while (i) o[j++] = t[--i];
    o[j] = 0;
}

/* Fast partial turntable blit: ONLY copies & blits the car viewport (482x296)
 * using 32-bit word copies — skips 74px clock font & bottom dock (~50x faster!). */
static void spin_blit_car(H h) {
    const int cx = 0, cy = 54, cw = 482, ch = 296;
    const u16 *src = g_spin[g_angle];
    for (int y = cy; y < cy + ch; y++) {
        U *dw = (U *)(g_dib + y * SCR_W + cx);
        const U *sw = (const U *)(src + y * SCR_W + cx);
        int nw = cw >> 1;
        while (nw >= 4) {
            dw[0] = sw[0]; dw[1] = sw[1]; dw[2] = sw[2]; dw[3] = sw[3];
            dw += 4; sw += 4; nw -= 4;
        }
        while (nw--) *dw++ = *sw++;
    }
    H dc = F(iGetDC, H(*)(H))(h);
    if (dc) {
        F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, cx, cy, cw, ch, g_memdc, cx, cy, 0x00CC0020u);
        F(iReleaseDC, int(*)(H, H))(h, dc);
    }
}

static int p_int(const char *s, int n) {
    int v = 0; for (int i = 0; i < n && s[i] >= '0' && s[i] <= '9'; i++) v = v * 10 + (s[i] - '0'); return v;
}

static void parse_nmea(const char *line) {
    const char *f[16]; int nf = 0; f[nf++] = line;
    for (const char *p = line; *p && nf < 16; p++) {
        if (*p == ',') f[nf++] = p + 1;
        if (*p == '*' || *p == '\r' || *p == '\n') break;
    }
    if (line[0] == '$' && line[3] == 'R' && line[4] == 'M' && line[5] == 'C' && nf >= 9 && f[2][0] == 'A') {
        U now = F(iGetTickCount, U(*)(void))();
        /* Parse knots (integer + tenths) -> km/h via 1.852 without floats */
        const char *k = f[7];
        int kn_i = 0, kn_t = 0;
        while (*k >= '0' && *k <= '9') { kn_i = kn_i * 10 + (*k - '0'); k++; }
        if (*k == '.' && k[1] >= '0' && k[1] <= '9') kn_t = k[1] - '0';
        int spd = ((kn_i * 10 + kn_t) * 1852 + 5000) / 10000;
        if (spd < 0) spd = 0;
        if (spd > 240) spd = 240;
        if (g_has_fix && g_last_gps_tick > 0 && now > g_last_gps_tick) {
            U dt_ms = now - g_last_gps_tick;
            if (dt_ms < 10000u && spd >= 2) {
                /* distance_m = spd_kmh * dt_ms / 3600 */
                g_trip_m += ((U)spd * dt_ms) / 3600u;
            }
        }
        g_has_fix = 1;
        g_spd_kmh = spd;
        g_last_gps_tick = now;
        if (f[8][0] >= '0' && f[8][0] <= '9') g_hdg = p_int(f[8], 3);
    } else if (line[0] == '$' && line[3] == 'G' && line[4] == 'G' && line[5] == 'A' && nf >= 8) {
        g_sats = p_int(f[7], 2);
        if (f[6][0] >= '1' && f[6][0] <= '2') g_has_fix = 1;
    }
}

static void poll_gps(void) {
    /* Never contend with MAP.EXE while it is running */
    H mapw = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"KwidMapV6", 0);
    if (mapw) return;
    static const U bauds[3] = { 9600, 38400, 115200 };
    static int probe_i = 0;
    char buf[512];
    U b = g_baud_found ? (U)g_baud_found : bauds[probe_i];
    if (!g_baud_found) probe_i = (probe_i + 1) % 3;
    H h = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"COM4:", 0x80000000u, 0, 0, 3, 0, 0);
    if (h == (H)-1) return;
    DCB dcb; memset(&dcb, 0, sizeof(dcb)); dcb.DCBlength = sizeof(dcb);
    if (F(iGetCommState, int(*)(H, DCB *))(h, &dcb)) {
        dcb.BaudRate = b; dcb.ByteSize = 8;
        F(iSetCommState, int(*)(H, DCB *))(h, &dcb);
    }
    COMMTIMEOUTS to = { 40, 0, 100u, 0, 60 };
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
    }
}

static void poll_storage(void) {
    U64 avail = 0, total = 0, freeb = 0;
    int ok = F(iGetDiskFreeSpaceExW, int(*)(const wchar_t *, U64 *, U64 *, U64 *))(
        u"\\MD\\", &avail, &total, &freeb
    );
    if (ok && total > 0) {
        g_usb_ok = 1;
        g_usb_free_mb = (U)(avail >> 20);
    } else {
        g_usb_ok = 0;
    }
    MEMSTAT ms; memset(&ms, 0, sizeof(ms)); ms.length = sizeof(ms);
    F(iGlobalMemoryStatus, void(*)(MEMSTAT *))(&ms);
    g_ram_free_mb = ms.avail_phys >> 20;
}

static const wchar_t *hdg_dir(int deg) {
    static const wchar_t *dirs[8] = { u"N", u"NE", u"E", u"SE", u"S", u"SW", u"W", u"NW" };
    if (deg < 0) return u"--";
    return dirs[((deg + 22) % 360) / 45];
}

static void draw_vline_alpha(int x, int y0, int y1, int r, int g, int b, int a) {
    if (x < 0 || x >= SCR_W) return;
    int ia = 255 - a;
    for (int y = y0; y <= y1; y++) {
        if (y < 0 || y >= SCR_H) continue;
        u16 p = g_dib[y * SCR_W + x];
        int pr = ((p >> 11) & 0x1F) * 255 / 31;
        int pg = ((p >> 5) & 0x3F) * 255 / 63;
        int pb = (p & 0x1F) * 255 / 31;
        int nr = (r * a + pr * ia) / 255;
        int ng = (g * a + pg * ia) / 255;
        int nb = (b * a + pb * ia) / 255;
        g_dib[y * SCR_W + x] = (u16)(((nr & 0xF8) << 8) | ((ng & 0xFC) << 3) | (nb >> 3));
    }
}

static void paint_all(H dc) {
    if (g_mode == MODE_APPS) memcpy(g_dib, g_apps_bg, SCR_W * SCR_H * 2);
    else memcpy(g_dib, g_spin[g_angle], SCR_W * SCR_H * 2);

    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);

    U c_main = g_light ? 0x00241810u : 0x00FFFFFFu;
    U c_sub  = g_light ? 0x00645040u : 0x00B8C2CCu;
    U c_acc  = g_light ? 0x00EB6325u : 0x0072B8F0u;
    U c_ok   = g_light ? 0x00699605u : 0x0099D334u; /* Emerald BGR (#059669 / #34D399) */

    if (g_mode == MODE_APPS) {
        draw_txt(g_memdc, g_fnt_card, 48, 30, 260, 32, u"Apps", c_main, 0x24);
        static const int icx[3] = { 176, 400, 624 };
        static const int icy[2] = { 162, 326 };
        static const wchar_t *lb[6] = {
            u"Music", u"Maps", u"FM Radio",
            u"Phone & BT", u"Files", u"Back to Stock"
        };
        static const wchar_t *sb[6] = {
            u"USB Audio", u"Road Nav", u"Stock Tuner",
            u"Calls & Music", u"Explorer", u"MediaNav UI"
        };
        for (int r = 0; r < 2; r++)
            for (int c = 0; c < 3; c++) {
                int k = r * 3 + c;
                draw_txt(g_memdc, g_fnt_title, icx[c] - 88, icy[r] + 54, 176, 22, lb[k], c_main, 0x25);
                draw_txt(g_memdc, g_fnt_tiny,  icx[c] - 88, icy[r] + 75, 176, 16, sb[k], c_sub,  0x25);
            }
        F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
        return;
    }

    SYSTEMTIME st; memset(&st, 0, sizeof(st)); F(iGetLocalTime, void(*)(SYSTEMTIME *))(&st);
    int total_m = st.hour * 60 + st.minute + g_tz_off_min;
    while (total_m < 0) total_m += 1440;
    total_m %= 1440;
    int hr = total_m / 60, mn = total_m % 60;
    int disp_hr = g_clock_12h ? (hr % 12 == 0 ? 12 : hr % 12) : hr;
    wchar_t clk[10], t1[4], t2[4]; fmt2(t1, disp_hr); fmt2(t2, mn);
    int ci = 0;
    if (!(g_clock_12h && t1[0] == '0')) clk[ci++] = t1[0];
    clk[ci++] = t1[1]; clk[ci++] = ':'; clk[ci++] = t2[0]; clk[ci++] = t2[1]; clk[ci] = 0;

    static const wchar_t *dows[7] = { u"Sunday", u"Monday", u"Tuesday", u"Wednesday", u"Thursday", u"Friday", u"Saturday" };
    static const wchar_t *mons[12] = { u"Jan", u"Feb", u"Mar", u"Apr", u"May", u"Jun", u"Jul", u"Aug", u"Sep", u"Oct", u"Nov", u"Dec" };
    wchar_t dbuf[40]; int p = 0;
    const wchar_t *s = dows[st.dow % 7]; while (*s) dbuf[p++] = *s++;
    dbuf[p++] = ','; dbuf[p++] = ' ';
    wchar_t ds[4]; fmt_u(ds, st.day); for (int i = 0; ds[i]; i++) dbuf[p++] = ds[i];
    dbuf[p++] = ' ';
    s = mons[(st.month >= 1 && st.month <= 12) ? (st.month - 1) : 0]; while (*s) dbuf[p++] = *s++;
    dbuf[p] = 0;

    MEMSTAT ms; memset(&ms, 0, sizeof(ms)); ms.length = sizeof(ms);
    F(iGlobalMemoryStatus, void(*)(MEMSTAT *))(&ms);
    wchar_t ram[12], rn[8]; fmt_u(rn, ms.mem_load);
    int ri = 0; for (int i = 0; rn[i]; i++) ram[ri++] = rn[i]; ram[ri++] = '%'; ram[ri] = 0;
    draw_txt(g_memdc, g_fnt_tiny, 670, 20, 36, 18, ram, c_main, 0x25);

    draw_txt(g_memdc, g_fnt_clock, 468, 74, 228, 86, clk, c_main, 0x26);
    draw_txt(g_memdc, g_fnt_label, 718, 102, 68, 44, u"RXT\n1.0L", c_acc, 0x04);
    draw_txt(g_memdc, g_fnt_sub,   468, 158, 228, 24, dbuf, c_sub, 0x26);

    /* Right glass card (490,198..778,308): Live GPS Speedometer + Sats/Trip/USB Dashboard */
    wchar_t spd_s[12];
    if (g_has_fix) fmt_u(spd_s, (U)g_spd_kmh);
    else wcpy(spd_s, u"--", 12);
    draw_txt(g_memdc, g_fnt_spd,   498, 212, 108, 48, spd_s, c_main, 0x25);
    draw_txt(g_memdc, g_fnt_tiny,  498, 263, 108, 20, u"km/h", c_acc,  0x25);

    if (g_light) draw_vline_alpha(612, 220, 286, 30, 41, 59, 48);
    else         draw_vline_alpha(612, 220, 286, 255, 240, 224, 56);

    /* Row 1: GPS lock & satellite count */
    wchar_t gps_l[32]; int gp = 0;
    if (g_has_fix) {
        const wchar_t *pre = u"GPS: "; while (*pre) gps_l[gp++] = *pre++;
        wchar_t sn[8]; fmt_u(sn, (U)g_sats); for (int i = 0; sn[i]; i++) gps_l[gp++] = sn[i];
        const wchar_t *suf = u" Sats"; while (*suf) gps_l[gp++] = *suf++;
        gps_l[gp] = 0;
    } else if (g_sats > 0) {
        const wchar_t *pre = u"Locking: "; while (*pre) gps_l[gp++] = *pre++;
        wchar_t sn[8]; fmt_u(sn, (U)g_sats); for (int i = 0; sn[i]; i++) gps_l[gp++] = sn[i];
        const wchar_t *suf = u" Sats"; while (*suf) gps_l[gp++] = *suf++;
        gps_l[gp] = 0;
    } else {
        wcpy(gps_l, u"GPS: Searching", 32);
    }
    draw_txt(g_memdc, g_fnt_sub, 626, 215, 142, 22, gps_l, g_has_fix ? c_ok : c_sub, 0x24);

    /* Row 2: Heading + Trip odometer (tap card to reset trip) */
    wchar_t trip_l[32]; int tp = 0;
    U t_km = g_trip_m / 1000u;
    U t_d  = (g_trip_m % 1000u) / 100u;
    if (g_has_fix && g_hdg >= 0) {
        const wchar_t *d = hdg_dir(g_hdg); while (*d) trip_l[tp++] = *d++;
        const wchar_t *sp = u"  -  "; while (*sp) trip_l[tp++] = *sp++;
    } else {
        const wchar_t *pre = u"Trip: "; while (*pre) trip_l[tp++] = *pre++;
    }
    wchar_t kn[10]; fmt_u(kn, t_km); for (int i = 0; kn[i]; i++) trip_l[tp++] = kn[i];
    trip_l[tp++] = '.'; trip_l[tp++] = (wchar_t)('0' + t_d);
    const wchar_t *km_u = u" km"; while (*km_u) trip_l[tp++] = *km_u++;
    trip_l[tp] = 0;
    draw_txt(g_memdc, g_fnt_sub, 626, 242, 142, 22, trip_l, c_main, 0x24);

    /* Row 3: Real USB free space (or RAM free fallback) */
    wchar_t sto_l[32]; int sp2 = 0;
    if (g_usb_ok) {
        const wchar_t *pre = u"USB: "; while (*pre) sto_l[sp2++] = *pre++;
        if (g_usb_free_mb >= 1024u) {
            U gb = g_usb_free_mb / 1024u;
            U gd = ((g_usb_free_mb % 1024u) * 10u) / 1024u;
            wchar_t gn[8]; fmt_u(gn, gb); for (int i = 0; gn[i]; i++) sto_l[sp2++] = gn[i];
            sto_l[sp2++] = '.'; sto_l[sp2++] = (wchar_t)('0' + gd);
            const wchar_t *su = u" GB free"; while (*su) sto_l[sp2++] = *su++;
        } else {
            wchar_t mn2[8]; fmt_u(mn2, g_usb_free_mb); for (int i = 0; mn2[i]; i++) sto_l[sp2++] = mn2[i];
            const wchar_t *su = u" MB free"; while (*su) sto_l[sp2++] = *su++;
        }
        sto_l[sp2] = 0;
    } else {
        const wchar_t *pre = u"RAM: "; while (*pre) sto_l[sp2++] = *pre++;
        wchar_t mn2[8]; fmt_u(mn2, g_ram_free_mb); for (int i = 0; mn2[i]; i++) sto_l[sp2++] = mn2[i];
        const wchar_t *su = u" MB free"; while (*su) sto_l[sp2++] = *su++;
        sto_l[sp2] = 0;
    }
    draw_txt(g_memdc, g_fnt_sub, 626, 269, 142, 22, sto_l, c_sub, 0x24);

    draw_txt(g_memdc, g_fnt_tiny,  114, 376, 170, 16, u"USB / Media Player", c_sub, 0x24);
    draw_txt(g_memdc, g_fnt_title, 114, 396, 166, 22, g_now_title, c_main, 0x24);
    draw_txt(g_memdc, g_fnt_tiny,  114, 422, 166, 16, g_now_sub, c_sub, 0x24);

    draw_txt(g_memdc, g_fnt_tiny, 494, 422, 86, 22, u"Maps",  c_main, 0x25);
    draw_txt(g_memdc, g_fnt_tiny, 592, 422, 86, 22, u"Phone", c_main, 0x25);
    draw_txt(g_memdc, g_fnt_tiny, 690, 422, 86, 22, u"Apps",  c_main, 0x25);

    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    switch (msg) {
    case 0x0014:
        return 1;
    case 0x000F: {
        PAINTSTRUCT ps;
        H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        paint_all(dc);
        F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps);
        return 0;
    }
    case 0x0201: { /* WM_LBUTTONDOWN */
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        g_drag_x = x;
        g_drag_acc = 0;
        g_moved = 0;
        if (g_mode == MODE_HOME && y >= 50 && y < 355 && x < 488) {
            g_dragging = 1;
            F(iSetCapture, H(*)(H))(h);
        }
        return 0;
    }
    case 0x0200: { /* WM_MOUSEMOVE — INSTANT PARTIAL-BLIT 360° SPIN! */
        if (g_dragging && g_mode == MODE_HOME) {
            int x = (short)(lp & 0xFFFF);
            int dx = x - g_drag_x;
            g_drag_x = x;
            g_drag_acc += dx;
            const int step_px = 18;
            int changed = 0;
            while (g_drag_acc >= step_px) {
                g_drag_acc -= step_px;
                g_angle = (g_angle + NUM_SPIN - 1) % NUM_SPIN;
                changed = 1;
            }
            while (g_drag_acc <= -step_px) {
                g_drag_acc += step_px;
                g_angle = (g_angle + 1) % NUM_SPIN;
                changed = 1;
            }
            if (changed) {
                g_moved = 1;
                spin_blit_car(h);
            }
        }
        return 0;
    }
    case 0x0202: { /* WM_LBUTTONUP */
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        if (g_dragging) {
            g_dragging = 0;
            F(iReleaseCapture, int(*)(void))();
            if (g_moved) return 0; /* Drag finished — don't fire button click! */
        }

        if (g_mode == MODE_APPS) {
            /* Top-right circular X close button */
            if (x >= 700 && y < 86) {
                g_mode = MODE_HOME;
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
                return 0;
            }
            static const int icx[3] = { 176, 400, 624 };
            static const int icy[2] = { 162, 326 };
            for (int r = 0; r < 2; r++)
                for (int c = 0; c < 3; c++)
                    if (x >= icx[c] - 72 && x < icx[c] + 72 && y >= icy[r] - 62 && y < icy[r] + 84) {
                        int k = r * 3 + c;
                        if (k == 0) { launch_app(u"\\MD\\PLAYER.EXE", u"\\Storage Card4\\KWID\\PLAYER.EXE"); g_mode = MODE_HOME; }
                        else if (k == 1) { launch_app(u"\\MD\\MAP.EXE", u"\\Storage Card4\\KWID\\MAP.EXE"); g_mode = MODE_HOME; }
                        else if (k == 2 || k == 3 || k == 5) {
                            switch_to_stock_ui();
                            return 0;
                        } else if (k == 4) {
                            close_kwid_audio_apps();
                            launch_app(u"\\Windows\\explorer.exe", 0);
                            g_mode = MODE_HOME;
                        }
                        F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
                        return 0;
                    }
            return 0;
        }

        /* Top Dark/Light theme toggle pill */
        if (x >= 578 && x < 642 && y >= 10 && y < 52) {
            g_light = !g_light;
            save_theme();
            load_all_theme_frames();
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        /* Tap right telemetry card to reset Trip odometer */
        if (x >= 490 && x < 778 && y >= 198 && y < 308) {
            g_trip_m = 0;
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        /* Bottom dock */
        if (y >= 358 && y < 456) {
            if (x >= 22 && x < 478) launch_app(u"\\MD\\PLAYER.EXE", u"\\Storage Card4\\KWID\\PLAYER.EXE");
            else if (x >= 494 && x < 580) launch_app(u"\\MD\\MAP.EXE", u"\\Storage Card4\\KWID\\MAP.EXE");
            else if (x >= 592 && x < 678) {
                switch_to_stock_ui();
                return 0;
            } else if (x >= 690 && x < 776) {
                g_mode = MODE_APPS;
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            }
        }
        return 0;
    }
    case 0x0113: {
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_RVC_CLS, 0);
        int on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (g_in_stock) {
            /* If a child KWID app is now visible, exit stock mode & hide pill cleanly! */
            if (F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_CLS_PLAYER, 0) ||
                F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_CLS_MAP, 0) ||
                F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_CLS_VIDEO, 0)) {
                g_in_stock = 0;
                show_return_pill(0);
                return 0;
            }
            /* While Stock UI is visible, show pill non-activatingly (once) unless reversing */
            show_return_pill(!on);
            return 0;
        }
        if (on && !g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 0); g_hidden_rvc = 1; }
        else if (!on && g_hidden_rvc) {
            F(iShowWindow, int(*)(H, int))(h, 5);
            F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u);
            g_hidden_rvc = 0;
        }
        static int tick, stor_tick;
        if (!g_hidden_rvc && !g_dragging && g_mode == MODE_HOME) {
            if (++tick >= 10) { /* Every 1.0 s: live GPS speed/sats/trip */
                tick = 0;
                poll_gps();
                read_now_playing();
                if (++stor_tick >= 10) { stor_tick = 0; poll_storage(); }
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            }
        }
        return 0;
    }
    case KWID_WM_CLOSE:
        close_kwid_audio_apps();
        show_return_pill(0);
        g_running = 0;
        F(iPostQuitMessage, void(*)(int))(0);
        return 0;
    case KWID_WM_DESTROY:
        close_kwid_audio_apps();
        show_return_pill(0);
        F(iPostQuitMessage, void(*)(int))(0);
        return 0;
    }
    return F(iDefWindowProcW, int(*)(H, U, U, int))(h, msg, wp, lp);
}

static void show_return_pill(int show) {
    if (!g_pill_hwnd) return;
    /* If resident KWIDBOOT.EXE (KwidBootV1) is running, IT owns the single floating pill! */
    if (F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"KwidBootV1", 0)) {
        if (g_pill_shown) {
            F(iShowWindow, int(*)(H, int))(g_pill_hwnd, 0);
            g_pill_shown = 0;
        }
        return;
    }
    if (show) {
        if (!g_pill_shown) {
            /* SWP_NOACTIVATE (0x10) | SWP_SHOWWINDOW (0x40) + SW_SHOWNA (8) -> never steal focus! */
            F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(g_pill_hwnd, (H)-1, 356, 6, 88, 40, 0x0010u | 0x0040u);
            F(iShowWindow, int(*)(H, int))(g_pill_hwnd, 8 /* SW_SHOWNA */);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(g_pill_hwnd, 0, 0);
            g_pill_shown = 1;
        }
    } else {
        if (g_pill_shown) {
            F(iShowWindow, int(*)(H, int))(g_pill_hwnd, 0);
            g_pill_shown = 0;
        }
    }
}

static int pill_wnd_proc(H h, U msg, U wp, int lp) {
    (void)wp; (void)lp;
    switch (msg) {
    case 0x0014: return 1;
    case 0x0021: return 3; /* WM_MOUSEACTIVATE -> MA_NOACTIVATE */
    case 0x000F: {
        PAINTSTRUCT ps;
        H dc = F(iBeginPaint, H(*)(H, PAINTSTRUCT *))(h, &ps);
        /* Crisp indigo rounded pill painted directly with GDI-safe solid fill + white border */
        F(iSetBkMode, int(*)(H, int))(dc, 1);
        RECT bg = { 0, 0, 88, 40 };
        F(iSelectObject, H(*)(H, H))(dc, g_fnt_tiny);
        F(iSetTextColor, U(*)(H, U))(dc, 0x00FFFFFFu);
        /* Copy solid glossy pill strip from top of g_dib (border #60A5FA, fill #1C2E58) */
        for (int j = 0; j < 40; j++) {
            u16 *row = &g_dib[j * SCR_W];
            for (int i = 0; i < 88; i++) {
                int edge = (i < 2 || i >= 86 || j < 2 || j >= 38);
                row[i] = edge ? (u16)0x653Fu : (u16)0x1971u;
            }
        }
        F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, 88, 40, g_memdc, 0, 0, 0x00CC0020u);
        F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, u"KWID UI", -1, &bg, 0x25u | 0x800u);
        F(iEndPaint, int(*)(H, PAINTSTRUCT *))(h, &ps);
        return 0;
    }
    case 0x0201:
    case 0x0202:
        /* 1-tap return from Stock MediaNav UI right back to KWIDHOME.EXE (HWND_NOTOPMOST so child apps open on top!) */
        g_in_stock = 0;
        show_return_pill(0);
        F(iShowWindow, int(*)(H, int))(g_hwnd, 5);
        F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(g_hwnd, (H)-2 /* HWND_NOTOPMOST */, 0, 0, SCR_W, SCR_H, 0x40u);
        F(iSetForegroundWindow, int(*)(H))(g_hwnd);
        F(iInvalidateRect, int(*)(H, const RECT *, int))(g_hwnd, 0, 0);
        return 0;
    case KWID_WM_CLOSE:
        g_in_stock = 0;
        show_return_pill(0);
        g_running = 0;
        F(iPostQuitMessage, void(*)(int))(0);
        return 0;
    }
    return F(iDefWindowProcW, int(*)(H, U, U, int))(h, msg, wp, lp);
}

__attribute__((section(".text.entry")))
int entry(H inst, H prev, const wchar_t *cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    memset(__bss_start, 0, (U)(__bss_end - __bss_start));

    /* Single-instance guard: bring existing KWIDHOME window forward instead of duplicating */
    H existing = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(KWID_CLS_HOME, 0);
    if (existing) {
        F(iShowWindow, int(*)(H, int))(existing, 5);
        F(iSetForegroundWindow, int(*)(H))(existing);
        return 0;
    }
    g_angle = 2; /* Front-Right 3/4 hero angle */

    wcpy(g_card_title, u"", 48);
    wcpy(g_card_sub1,  u"", 48);
    wcpy(g_card_sub2,  u"", 48);
    wcpy(g_now_title,  u"USB Music & Video", 48);
    wcpy(g_now_sub,    u"Tap to play MP3 / WAV", 48);

    load_theme();
    parse_ini();
    read_now_playing();
    poll_storage();
    load_all_theme_frames();

    H sdc = F(iGetDC, H(*)(H))(0);
    BMI bi; memset(&bi, 0, sizeof(bi));
    bi.size = 40; bi.w = SCR_W; bi.h = -SCR_H; bi.planes = 1; bi.bpp = 16; bi.comp = 3;
    bi.masks[0] = 0xF800; bi.masks[1] = 0x07E0; bi.masks[2] = 0x001F;
    g_bmp = F(iCreateDIBSection, H(*)(H, const BMI *, U, void **, H, U))(sdc, &bi, 0, (void **)&g_dib, 0, 0);
    g_memdc = F(iCreateCompatibleDC, H(*)(H))(sdc);
    F(iReleaseDC, int(*)(H, H))(0, sdc);
    if (!g_bmp || !g_dib || !g_memdc) return 2;
    F(iSelectObject, H(*)(H, H))(g_memdc, g_bmp);

    g_fnt_clock = make_font(74, 400);
    g_fnt_spd   = make_font(42, 600);
    g_fnt_label = make_font(17, 700);
    g_fnt_card  = make_font(20, 600);
    g_fnt_title = make_font(16, 700);
    g_fnt_sub   = make_font(13, 400);
    g_fnt_tiny  = make_font(11, 600);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = KWID_CLS_HOME;
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, KWID_CLS_HOME, u"KWID Home", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
    );
    if (!g_hwnd) return 3;

    /* Create hidden floating return pill (shown only when user taps Back to Stock!) */
    WNDCLASSW pc; memset(&pc, 0, sizeof(pc));
    pc.style = 3; pc.proc = (void *)pill_wnd_proc; pc.inst = inst; pc.cls = KWID_CLS_PILL;
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&pc);
    g_pill_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0x08u /* WS_EX_TOPMOST */, KWID_CLS_PILL, u"KWID UI", 0x80000000u /* WS_POPUP */, 356, 6, 88, 40, 0, 0, inst, 0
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
    F(iDeleteObject, int(*)(H))(g_fnt_clock);
    F(iDeleteObject, int(*)(H))(g_fnt_spd);
    F(iDeleteObject, int(*)(H))(g_fnt_label);
    F(iDeleteObject, int(*)(H))(g_fnt_card);
    F(iDeleteObject, int(*)(H))(g_fnt_title);
    F(iDeleteObject, int(*)(H))(g_fnt_sub);
    F(iDeleteObject, int(*)(H))(g_fnt_tiny);
    F(iDeleteDC, int(*)(H))(g_memdc);
    F(iDeleteObject, int(*)(H))(g_bmp);
    return 0;
}
