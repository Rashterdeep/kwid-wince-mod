/* PLAYER.EXE — Full-screen synthwave music player for Renault Kwid MediaNav (LAN5200WR2).
 * Visual design modeled after Suoliman/WindowsCE-car-mod docs/images/music-player.png.
 *
 * Features:
 *   - Full-bleed night-highway background (\MD\KWID\player_bg.raw)
 *   - Top floating glass bar: < HOME | Media | live clock & RAM | status icons
 *   - Giant white track title + cyan artist/format subtitle + animated glowing sine wave
 *   - Full-width cyan progress/scrub bar with glowing thumb + elapsed / remaining time
 *   - Large centered circular Prev / Glowing Cyan Play-Pause / Next controls
 *   - Bottom floating pill dock: Navigation | Phone | Music (active) | All Apps
 *   - REAL USB Audio playback (.WAV 16-bit/8-bit PCM) via COREDLL waveOut* APIs
 *   - Scans \MD\KWID\MUSIC\ and \MD\MUSIC\ automatically
 *   - HARD SAFETY: checks RVC WND every 100 ms & hides immediately when reversing.
 */

#ifdef HOST_PREVIEW
#include <stdio.h>
#include <stdint.h>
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
    iCloseHandle,
    iGetFileSize,
    iSetFilePointer,
    iFindFirstFileW,
    iFindNextFileW,
    iFindClose,
    iCreateProcessW,
    iGetLocalTime,
    iGlobalMemoryStatus,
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
    iwaveOutOpen,
    iwaveOutClose,
    iwaveOutPrepareHeader,
    iwaveOutUnprepareHeader,
    iwaveOutWrite,
    iwaveOutPause,
    iwaveOutRestart,
    iwaveOutReset,
};

#define F(i, T) ((T)IAT[i])

void *memset(void *d, int c, U n) {
    u8 *p = (u8 *)d;
    while (n--) *p++ = (u8)c;
    return d;
}

void *memcpy(void *d, const void *s, U n) {
    u8 *p = (u8 *)d;
    const u8 *q = (const u8 *)s;
    while (n--) *p++ = *q++;
    return d;
}

typedef struct { int x, y; } PT;
typedef struct { int left, top, right, bottom; } RECT;
typedef struct { H hwnd; U msg; U wp; int lp; U time; PT pt; } MSG;
typedef struct {
    U style; void *proc; int ce, we; H inst, icon, cur, bg;
    const wchar_t *menu, *cls;
} WNDCLASSW;
typedef struct {
    H hdc; int erase; RECT rc; int restore, incupd; u8 rgb[32];
} PAINTSTRUCT;
typedef struct {
    U size; int w, h; u16 planes, bpp; U comp, isz; int xp, yp; U used, imp; U masks[3];
} BMI;
typedef struct {
    u16 year, month, dow, day, hour, minute, second, ms;
} SYSTEMTIME;
typedef struct {
    U length, mem_load, total_phys, avail_phys, total_page, avail_page, total_virt, avail_virt;
} MEMSTAT;
typedef struct {
    int height, width, escapement, orientation, weight;
    u8 italic, underline, strikeout, charset, out_prec, clip_prec, quality, pitch;
    wchar_t face[32];
} LOGFONTW;
typedef struct { H proc, thread; U pid, tid; } PROCINFO;
typedef struct {
    U attrs, ftc[2], fta[2], ftw[2], szh, szl, oid;
    wchar_t name[260];
} FINDW;
typedef struct {
    u16 wFormatTag, nChannels;
    U nSamplesPerSec, nAvgBytesPerSec;
    u16 nBlockAlign, wBitsPerSample, cbSize;
} WAVEFORMATEX;
typedef struct {
    char *lpData;
    U dwBufferLength, dwBytesRecorded, dwUser, dwFlags, dwLoops;
    void *lpNext;
    U reserved;
} WAVEHDR;
#endif /* !HOST_PREVIEW */

#define SCR_W 800
#define SCR_H 480

static u16 g_bg[SCR_W * SCR_H];
static u16 g_fb[SCR_W * SCR_H];
static int g_playing = 0;
static int g_phase = 0;
static int g_prog_pct = 58; /* 0..100 */

/* Simple integer sine lookup (32-entry quarter-wave table -> 128-step sine, -100..100) */
static const signed char sin_q[33] = {
     0,  5, 10, 15, 20, 24, 29, 34, 38, 43, 47, 51, 56, 60, 63, 67,
    71, 74, 77, 80, 83, 86, 88, 90, 92, 94, 96, 97, 98, 99, 99, 100, 100
};
static int isin(int idx) {
    idx &= 127;
    if (idx < 32) return sin_q[idx];
    if (idx < 64) return sin_q[64 - idx];
    if (idx < 96) return -sin_q[idx - 64];
    return -sin_q[128 - idx];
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
    g_fb[y * SCR_W + x] = rgb565(
        (r * a + dr * inv) >> 8,
        (g * a + dg * inv) >> 8,
        (b * a + db * inv) >> 8
    );
}

static void fill_rect(int x, int y, int w, int h, int r, int g, int b, int a) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            blend_px(i, j, r, g, b, a);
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
            if (d2 <= r2) {
                int aa = (r2 - d2 < rad * 2) ? (a * (r2 - d2) / (rad * 2)) : a;
                blend_px(cx + dx, cy + dy, r, g, b, aa);
            }
        }
}

static void ring_circle(int cx, int cy, int rad, int thick, int r, int g, int b, int a) {
    int ro2 = rad * rad, ri2 = (rad - thick) * (rad - thick);
    for (int dy = -rad; dy <= rad; dy++)
        for (int dx = -rad; dx <= rad; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= ro2 && d2 >= ri2) blend_px(cx + dx, cy + dy, r, g, b, a);
        }
}

static void draw_tri(int x0, int y0, int x1, int y1, int x2, int y2, int r, int g, int b, int a) {
    int minx = x0 < x1 ? x0 : x1; if (x2 < minx) minx = x2;
    int maxx = x0 > x1 ? x0 : x1; if (x2 > maxx) maxx = x2;
    int miny = y0 < y1 ? y0 : y1; if (y2 < miny) miny = y2;
    int maxy = y0 > y1 ? y0 : y1; if (y2 > maxy) maxy = y2;
    for (int y = miny; y <= maxy; y++)
        for (int x = minx; x <= maxx; x++) {
            int d1 = (x - x1) * (y0 - y1) - (x0 - x1) * (y - y1);
            int d2 = (x - x2) * (y1 - y2) - (x1 - x2) * (y - y2);
            int d3 = (x - x0) * (y2 - y0) - (x2 - x0) * (y - y0);
            if (!(((d1 < 0) || (d2 < 0) || (d3 < 0)) && ((d1 > 0) || (d2 > 0) || (d3 > 0))))
                blend_px(x, y, r, g, b, a);
        }
}

static void fill_fallback_bg(void) {
    for (int y = 0; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++)
            g_bg[y * SCR_W + x] = rgb565(
                18 + (y < 240 ? y * 55 / 240 : 55 - (y - 240) * 40 / 240),
                10 + (y < 240 ? y * 20 / 240 : 20),
                32 + (x * 40 / SCR_W)
            );
}

static void compose_player(void) {
    memcpy(g_fb, g_bg, SCR_W * SCR_H * 2);

    /* Subtle dark wash on bottom & left for high text contrast */
    for (int y = 260; y < SCR_H; y++)
        fill_rect(0, y, SCR_W, 1, 6, 8, 16, (y - 260) * 160 / 220);

    /* 1. Top floating glass bar (exact music-player.png layout) */
    draw_rr(18, 16, 764, 48, 14, 16, 18, 28, 160);
    draw_rr_border(18, 16, 764, 48, 14, 255, 255, 255, 65);

    /* < HOME pill inside top bar */
    draw_rr(28, 23, 98, 34, 9, 40, 44, 58, 180);
    draw_rr_border(28, 23, 98, 34, 9, 255, 255, 255, 85);
    /* Home icon mini house */
    draw_tri(40, 40, 47, 32, 54, 40, 255, 255, 255, 240);
    fill_rect(42, 40, 10, 7, 255, 255, 255, 240);

    /* Top-right status icons */
    fill_rect(672, 42, 3, 4, 240, 244, 250, 220);
    fill_rect(677, 39, 3, 7, 240, 244, 250, 220);
    fill_rect(682, 35, 3, 11, 240, 244, 250, 220);
    draw_rr_border(702, 34, 22, 12, 2, 240, 244, 250, 210);
    fill_rect(705, 37, 13, 6, 52, 211, 153, 220);

    /* 2. Soft glowing sine-wave line next to artist subtitle */
    for (int x = 330; x < 640; x++) {
        int env = 100;
        if (x < 390) env = (x - 330) * 100 / 60;
        else if (x > 560) env = (640 - x) * 100 / 80;
        int wy = 218 + (isin(((x - 330) >> 2) + g_phase) * 14 * env) / 10000;
        blend_px(x, wy - 1, 130, 225, 250, 80);
        blend_px(x, wy,     180, 242, 255, 190);
        blend_px(x, wy + 1, 130, 225, 250, 80);
    }

    /* 3. Full-width cyan scrub / progress bar with glowing circular thumb */
    int bar_x = 68, bar_y = 312, bar_w = 664;
    int fill_w = bar_w * g_prog_pct / 100;
    if (fill_w < 0) fill_w = 0; else if (fill_w > bar_w) fill_w = bar_w;
    draw_rr(bar_x, bar_y, bar_w, 5, 2, 255, 255, 255, 70);
    if (fill_w > 0) draw_rr(bar_x, bar_y, fill_w, 5, 2, 103, 232, 249, 255);
    fill_circle(bar_x + fill_w, bar_y + 2, 12, 103, 232, 249, 85);
    fill_circle(bar_x + fill_w, bar_y + 2, 7, 207, 250, 254, 255);

    /* 4. Centered circular playback buttons */
    /* Prev */
    fill_circle(324, 376, 22, 18, 22, 34, 195);
    ring_circle(324, 376, 22, 1, 255, 255, 255, 110);
    draw_tri(331, 368, 331, 384, 319, 376, 255, 255, 255, 250);
    fill_rect(316, 368, 3, 16, 255, 255, 255, 250);

    /* Center BIG glowing cyan Play / Pause circle */
    fill_circle(400, 376, 33, 56, 189, 248, 55);
    fill_circle(400, 376, 28, 16, 24, 38, 225);
    ring_circle(400, 376, 29, 2, 125, 232, 255, 250);
    if (g_playing) {
        fill_rect(391, 364, 6, 24, 255, 255, 255, 255);
        fill_rect(403, 364, 6, 24, 255, 255, 255, 255);
    } else {
        draw_tri(393, 362, 393, 390, 415, 376, 255, 255, 255, 255);
    }

    /* Next */
    fill_circle(476, 376, 22, 18, 22, 34, 195);
    ring_circle(476, 376, 22, 1, 255, 255, 255, 110);
    draw_tri(469, 368, 469, 384, 481, 376, 255, 255, 255, 250);
    fill_rect(481, 368, 3, 16, 255, 255, 255, 250);

    /* 5. Bottom floating pill dock: Navigation | Phone | Music | All Apps */
    draw_rr(210, 424, 380, 40, 14, 16, 18, 28, 195);
    draw_rr_border(210, 424, 380, 40, 14, 255, 255, 255, 65);
    /* Active indicator pill behind Music */
    draw_rr(398, 428, 86, 32, 10, 103, 232, 249, 45);
    draw_rr_border(398, 428, 86, 32, 10, 103, 232, 249, 120);
}

#ifdef HOST_PREVIEW
int main(int argc, char **argv) {
    FILE *bg = fopen("dist/KWID/player_bg.raw", "rb");
    if (bg) { fread(g_bg, 1, SCR_W * SCR_H * 2, bg); fclose(bg); }
    g_playing = 1;
    g_prog_pct = 62;
    compose_player();
    const char *out = argc > 1 ? argv[1] : "/tmp/player.ppm";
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
/* ========== WinCE 6 Runtime + Real WAV Audio Streaming ========== */
#define MAX_TRACKS 32
#define BUF_SZ 32768

static H g_hwnd, g_memdc, g_bmp;
static u16 *g_dib;
static H g_fnt_title, g_fnt_artist, g_fnt_sub, g_fnt_bar, g_fnt_tiny;
static int g_hidden_rvc, g_running = 1;

static wchar_t g_tracks[MAX_TRACKS][64];
static wchar_t g_track_paths[MAX_TRACKS][128];
static int g_track_is_wav[MAX_TRACKS];
static int g_track_cnt = 0;
static int g_cur_idx = 0;

static H g_hwo = 0;
static H g_wav_file = (H)-1;
static U g_data_start, g_data_len, g_data_pos, g_byte_rate;
static WAVEHDR g_wh[2];
static char g_pcm[2][BUF_SZ];
static int g_hdr_prep[2];
static wchar_t g_sub_msg[96];

static void wcpy(wchar_t *d, const wchar_t *s, int m) {
    int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0;
}

static int wlen(const wchar_t *s) { int i = 0; while (s[i]) i++; return i; }

static int ends_ci(const wchar_t *s, const wchar_t *ext) {
    int ls = wlen(s), le = wlen(ext);
    if (ls < le) return 0;
    for (int i = 0; i < le; i++) {
        wchar_t a = s[ls - le + i], b = ext[i];
        if (a >= 'A' && a <= 'Z') a += 32;
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return 0;
    }
    return 1;
}

static void scan_dir(const wchar_t *dir, const wchar_t *pat) {
    FINDW fd;
    H fh = F(iFindFirstFileW, H(*)(const wchar_t *, FINDW *))(pat, &fd);
    if (fh == (H)-1) return;
    do {
        if ((fd.attrs & 0x10) || g_track_cnt >= MAX_TRACKS) continue;
        int is_wav = ends_ci(fd.name, u".wav");
        int is_mp3 = ends_ci(fd.name, u".mp3");
        if (!is_wav && !is_mp3) continue;
        wcpy(g_tracks[g_track_cnt], fd.name, 64);
        /* Strip extension for clean title display */
        int ln = wlen(g_tracks[g_track_cnt]);
        if (ln > 4) g_tracks[g_track_cnt][ln - 4] = 0;
        /* Uppercase for clean synthwave hero title */
        for (int i = 0; g_tracks[g_track_cnt][i]; i++)
            if (g_tracks[g_track_cnt][i] >= 'a' && g_tracks[g_track_cnt][i] <= 'z')
                g_tracks[g_track_cnt][i] -= 32;
        int p = 0;
        for (int i = 0; dir[i] && p < 120; i++) g_track_paths[g_track_cnt][p++] = dir[i];
        g_track_paths[g_track_cnt][p++] = '\\';
        for (int i = 0; fd.name[i] && p < 127; i++) g_track_paths[g_track_cnt][p++] = fd.name[i];
        g_track_paths[g_track_cnt][p] = 0;
        g_track_is_wav[g_track_cnt] = is_wav;
        g_track_cnt++;
    } while (F(iFindNextFileW, int(*)(H, FINDW *))(fh, &fd));
    F(iFindClose, int(*)(H))(fh);
}

static void audio_stop(void) {
    if (g_hwo) {
        F(iwaveOutReset, U(*)(H))(g_hwo);
        for (int i = 0; i < 2; i++) {
            if (g_hdr_prep[i]) {
                F(iwaveOutUnprepareHeader, U(*)(H, WAVEHDR *, U))(g_hwo, &g_wh[i], sizeof(WAVEHDR));
                g_hdr_prep[i] = 0;
            }
        }
        F(iwaveOutClose, U(*)(H))(g_hwo);
        g_hwo = 0;
    }
    if (g_wav_file != (H)-1) {
        F(iCloseHandle, int(*)(H))(g_wav_file);
        g_wav_file = (H)-1;
    }
    g_playing = 0;
    g_data_pos = 0;
    g_data_len = 0;
}

static U rd_u32le(const u8 *b) {
    return (U)b[0] | ((U)b[1] << 8) | ((U)b[2] << 16) | ((U)b[3] << 24);
}
static u16 rd_u16le(const u8 *b) {
    return (u16)((U)b[0] | ((U)b[1] << 8));
}

static void feed_buffer(int idx) {
    if (!g_hwo || g_wav_file == (H)-1 || !g_playing) return;
    if (g_data_pos >= g_data_len) return;
    U rem = g_data_len - g_data_pos;
    if (rem > BUF_SZ) rem = BUF_SZ;
    U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_wav_file, g_pcm[idx], rem, &got, 0);
    if (!got) return;
    g_data_pos += got;
    if (g_hdr_prep[idx]) {
        F(iwaveOutUnprepareHeader, U(*)(H, WAVEHDR *, U))(g_hwo, &g_wh[idx], sizeof(WAVEHDR));
        g_hdr_prep[idx] = 0;
    }
    memset(&g_wh[idx], 0, sizeof(WAVEHDR));
    g_wh[idx].lpData = g_pcm[idx];
    g_wh[idx].dwBufferLength = got;
    if (F(iwaveOutPrepareHeader, U(*)(H, WAVEHDR *, U))(g_hwo, &g_wh[idx], sizeof(WAVEHDR)) == 0) {
        g_hdr_prep[idx] = 1;
        F(iwaveOutWrite, U(*)(H, WAVEHDR *, U))(g_hwo, &g_wh[idx], sizeof(WAVEHDR));
    }
}

static void start_track(int idx) {
    audio_stop();
    if (g_track_cnt == 0) {
        wcpy(g_sub_msg, u"Add .WAV files to \\MD\\KWID\\MUSIC\\", 96);
        return;
    }
    g_cur_idx = ((idx % g_track_cnt) + g_track_cnt) % g_track_cnt;
    if (!g_track_is_wav[g_cur_idx]) {
        wcpy(g_sub_msg, u"MP3 detected — use .WAV (PCM) for native audio", 96);
        return;
    }
    g_wav_file = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        g_track_paths[g_cur_idx], 0x80000000u, 1, 0, 3, 0, 0
    );
    if (g_wav_file == (H)-1) { wcpy(g_sub_msg, u"Could not open WAV file", 96); return; }

    u8 hdr[44];
    U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_wav_file, hdr, 44, &got, 0);
    if (got < 44 || hdr[0] != 'R' || hdr[1] != 'I' || hdr[2] != 'F' || hdr[3] != 'F') {
        audio_stop();
        wcpy(g_sub_msg, u"Invalid WAV header", 96);
        return;
    }
    /* Parse fmt + data chunks cleanly */
    u16 fmt_tag = rd_u16le(hdr + 20);
    u16 chans   = rd_u16le(hdr + 22);
    U rate      = rd_u32le(hdr + 24);
    U brate     = rd_u32le(hdr + 28);
    u16 align   = rd_u16le(hdr + 32);
    u16 bits    = rd_u16le(hdr + 34);
    if (fmt_tag != 1 || !rate || !chans) {
        audio_stop();
        wcpy(g_sub_msg, u"WAV must be uncompressed PCM", 96);
        return;
    }
    U off = 12;
    g_data_start = 44; g_data_len = 0;
    F(iSetFilePointer, U(*)(H, int, int *, U))(g_wav_file, (int)off, 0, 0);
    for (int tries = 0; tries < 12; tries++) {
        u8 ch[8];
        F(iReadFile, int(*)(H, void *, U, U *, void *))(g_wav_file, ch, 8, &got, 0);
        if (got < 8) break;
        U csz = rd_u32le(ch + 4);
        off += 8;
        if (ch[0] == 'd' && ch[1] == 'a' && ch[2] == 't' && ch[3] == 'a') {
            g_data_start = off;
            g_data_len = csz;
            break;
        }
        off += csz + (csz & 1);
        F(iSetFilePointer, U(*)(H, int, int *, U))(g_wav_file, (int)off, 0, 0);
    }
    if (!g_data_len) { audio_stop(); wcpy(g_sub_msg, u"WAV missing data chunk", 96); return; }

    WAVEFORMATEX wfx;
    memset(&wfx, 0, sizeof(wfx));
    wfx.wFormatTag = 1;
    wfx.nChannels = chans;
    wfx.nSamplesPerSec = rate;
    wfx.nAvgBytesPerSec = brate ? brate : (rate * chans * bits / 8);
    wfx.nBlockAlign = align ? align : (u16)(chans * bits / 8);
    wfx.wBitsPerSample = bits;
    g_byte_rate = wfx.nAvgBytesPerSec;

    if (F(iwaveOutOpen, U(*)(H *, U, const WAVEFORMATEX *, U, U, U))(&g_hwo, 0xFFFFFFFFu /* WAVE_MAPPER */, &wfx, 0, 0, 0) != 0) {
        audio_stop();
        wcpy(g_sub_msg, u"waveOutOpen failed (audio busy?)", 96);
        return;
    }

    F(iSetFilePointer, U(*)(H, int, int *, U))(g_wav_file, (int)g_data_start, 0, 0);
    g_data_pos = 0;
    g_playing = 1;
    wcpy(g_sub_msg, u"USB Audio  ·  PCM WAV Playback", 96);
    feed_buffer(0);
    feed_buffer(1);
}

static void toggle_play(void) {
    if (!g_hwo) { start_track(g_cur_idx); return; }
    if (g_playing) {
        F(iwaveOutPause, U(*)(H))(g_hwo);
        g_playing = 0;
    } else {
        F(iwaveOutRestart, U(*)(H))(g_hwo);
        g_playing = 1;
    }
}

static void pump_audio(void) {
    if (!g_hwo || !g_playing) return;
    for (int i = 0; i < 2; i++) {
        if (!g_hdr_prep[i] || (g_wh[i].dwFlags & 1 /* WHDR_DONE */)) {
            if (g_data_pos < g_data_len) feed_buffer(i);
            else if (i == 0 && (g_wh[1].dwFlags & 1)) {
                /* Track finished — auto advance! */
                if (g_track_cnt > 1) start_track(g_cur_idx + 1);
                else audio_stop();
                break;
            }
        }
    }
    if (g_data_len) g_prog_pct = (int)((g_data_pos / 1024u) * 100u / ((g_data_len / 1024u) + 1u));
}

static void fmt_mmss(wchar_t *o, U sec) {
    U m = sec / 60u, s = sec % 60u;
    o[0] = (wchar_t)('0' + ((m / 10) % 10));
    o[1] = (wchar_t)('0' + (m % 10));
    o[2] = ':';
    o[3] = (wchar_t)('0' + ((s / 10) % 10));
    o[4] = (wchar_t)('0' + (s % 10));
    o[5] = 0;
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

static void paint_all(H dc) {
    compose_player();
    memcpy(g_dib, g_fb, SCR_W * SCR_H * 2);
    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
    F(iSetBkMode, int(*)(H, int))(dc, 1);

    /* Top bar labels */
    draw_txt(dc, g_fnt_tiny, 62, 23, 60, 34, u"HOME >", 0x00FFFFFFu, 0x24);
    draw_txt(dc, g_fnt_sub, 142, 23, 120, 34, u"Media", 0x00E5DCE0u, 0x24);

    SYSTEMTIME st; memset(&st, 0, sizeof(st));
    F(iGetLocalTime, void(*)(SYSTEMTIME *))(&st);
    wchar_t clk[10];
    int hr = st.hour % 12; if (!hr) hr = 12;
    clk[0] = (wchar_t)('0' + hr / 10); clk[1] = (wchar_t)('0' + hr % 10);
    clk[2] = ':';
    clk[3] = (wchar_t)('0' + st.minute / 10); clk[4] = (wchar_t)('0' + st.minute % 10);
    clk[5] = 0;
    draw_txt(dc, g_fnt_bar, 320, 22, 160, 26, clk, 0x00FFFFFFu, 0x25);
    draw_txt(dc, g_fnt_tiny, 320, 44, 160, 14, u"USB Audio Player", 0x00CBD5E1u, 0x25);

    /* Track hero text */
    const wchar_t *title = g_track_cnt ? g_tracks[g_cur_idx] : u"MIDNIGHT HORIZON";
    draw_txt(dc, g_fnt_title, 68, 152, 660, 56, title, 0x00FFFFFFu, 0x24);
    draw_txt(dc, g_fnt_artist, 68, 206, 660, 28, g_track_cnt ? u"USB MUSIC LIBRARY" : u"KWID AUDIO PLAYER", 0x00F9E867u, 0x24);
    draw_txt(dc, g_fnt_sub, 68, 238, 660, 22, g_sub_msg, 0x00CBD5E1u, 0x24);

    /* Time stamps */
    wchar_t tcur[8], ttot[8];
    U cur_s = (g_byte_rate ? g_data_pos / g_byte_rate : 0);
    U tot_s = (g_byte_rate ? g_data_len / g_byte_rate : 0);
    fmt_mmss(tcur, cur_s);
    fmt_mmss(ttot, tot_s);
    draw_txt(dc, g_fnt_tiny, 68, 322, 80, 18, tcur, 0x00D8DEE9u, 0x24);
    draw_txt(dc, g_fnt_tiny, 652, 322, 80, 18, ttot, 0x00D8DEE9u, 0x26);

    /* Bottom pill dock */
    draw_txt(dc, g_fnt_tiny, 218, 424, 90, 40, u"Navigation", 0x00CBD5E1u, 0x25);
    draw_txt(dc, g_fnt_tiny, 314, 424, 78, 40, u"Phone",      0x00CBD5E1u, 0x25);
    draw_txt(dc, g_fnt_tiny, 398, 424, 86, 40, u"Music",      0x00FFFFFFu, 0x25);
    draw_txt(dc, g_fnt_tiny, 492, 424, 90, 40, u"All Apps",   0x00CBD5E1u, 0x25);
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
    case 0x0202: {
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        /* < HOME pill */
        if (x >= 24 && x < 130 && y >= 18 && y < 62) { audio_stop(); g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0; }
        /* Prev / Play / Next */
        if (y >= 342 && y < 412) {
            if (x >= 294 && x < 354) start_track(g_cur_idx - 1);
            else if (x >= 364 && x < 436) toggle_play();
            else if (x >= 446 && x < 506) start_track(g_cur_idx + 1);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        /* Bottom dock */
        if (y >= 420 && y < 468) {
            if (x >= 218 && x < 308) { audio_stop(); launch_app(u"\\MD\\MAP.EXE", u"\\Storage Card4\\KWID\\MAP.EXE"); g_running = 0; F(iPostQuitMessage, void(*)(int))(0); }
            else if (x >= 314 && x < 392) { audio_stop(); launch_app(u"\\Storage Card\\System\\AppMain.exe", 0); g_running = 0; F(iPostQuitMessage, void(*)(int))(0); }
            else if (x >= 492 && x < 584) { audio_stop(); g_running = 0; F(iPostQuitMessage, void(*)(int))(0); }
        }
        return 0;
    }
    case 0x0113: {
        H rvc = F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"RVC WND", 0);
        int on = (rvc != 0) && F(iIsWindowVisible, int(*)(H))(rvc);
        if (on && !g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 0); g_hidden_rvc = 1; }
        else if (!on && g_hidden_rvc) { F(iShowWindow, int(*)(H, int))(h, 5); F(iSetWindowPos, int(*)(H, H, int, int, int, int, U))(h, 0, 0, 0, SCR_W, SCR_H, 0x40u); g_hidden_rvc = 0; }
        pump_audio();
        g_phase = (g_phase + (g_playing ? 4 : 1)) & 127;
        if (!g_hidden_rvc) F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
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

    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\KWID\\player_bg.raw", 0x80000000u, 1, 0, 3, 0, 0);
    if (f == (H)-1) f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\Storage Card4\\KWID\\player_bg.raw", 0x80000000u, 1, 0, 3, 0, 0);
    if (f != (H)-1) {
        U got = 0; F(iReadFile, int(*)(H, void *, U, U *, void *))(f, g_bg, SCR_W * SCR_H * 2, &got, 0);
        F(iCloseHandle, int(*)(H))(f);
    } else fill_fallback_bg();

    scan_dir(u"\\MD\\KWID\\MUSIC", u"\\MD\\KWID\\MUSIC\\*");
    scan_dir(u"\\MD\\MUSIC", u"\\MD\\MUSIC\\*");
    if (g_track_cnt == 0) wcpy(g_sub_msg, u"Copy .WAV songs into \\MD\\KWID\\MUSIC\\ to play", 96);
    else wcpy(g_sub_msg, u"Ready — tap Play to start USB audio", 96);

    H sdc = F(iGetDC, H(*)(H))(0);
    BMI bi; memset(&bi, 0, sizeof(bi));
    bi.size = 40; bi.w = SCR_W; bi.h = -SCR_H; bi.planes = 1; bi.bpp = 16; bi.comp = 3;
    bi.masks[0] = 0xF800; bi.masks[1] = 0x07E0; bi.masks[2] = 0x001F;
    g_bmp = F(iCreateDIBSection, H(*)(H, const BMI *, U, void **, H, U))(sdc, &bi, 0, (void **)&g_dib, 0, 0);
    g_memdc = F(iCreateCompatibleDC, H(*)(H))(sdc);
    F(iReleaseDC, int(*)(H, H))(0, sdc);
    if (!g_bmp || !g_dib || !g_memdc) return 2;
    F(iSelectObject, H(*)(H, H))(g_memdc, g_bmp);

    g_fnt_title  = make_font(42, 700);
    g_fnt_artist = make_font(20, 700);
    g_fnt_sub    = make_font(15, 400);
    g_fnt_bar    = make_font(19, 600);
    g_fnt_tiny   = make_font(12, 600);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidPlayer";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidPlayer", u"KWID Player", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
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

    audio_stop();
    F(iKillTimer, int(*)(H, U))(g_hwnd, 1);
    F(iDeleteObject, int(*)(H))(g_fnt_title);
    F(iDeleteObject, int(*)(H))(g_fnt_artist);
    F(iDeleteObject, int(*)(H))(g_fnt_sub);
    F(iDeleteObject, int(*)(H))(g_fnt_bar);
    F(iDeleteObject, int(*)(H))(g_fnt_tiny);
    F(iDeleteDC, int(*)(H))(g_memdc);
    F(iDeleteObject, int(*)(H))(g_bmp);
    return 0;
}
#endif /* !HOST_PREVIEW */
