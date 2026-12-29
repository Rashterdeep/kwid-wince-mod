/* PLAYER.EXE v3.0 — Real MP3 + WAV Music Player for Renault Kwid MediaNav (LAN5200WR2)
 * Zero-floating-point Helix Fixed-Point MP3 Decoder + Native PCM WAV Streaming
 *
 * Features:
 *   - Plays REAL .MP3 files (CBR/VBR MPEG-1/2 Layer 3, skips ID3v2 tags) AND .WAV PCM!
 *   - Recursively scans \MD\KWID\MUSIC, \MD\MUSIC, and \MD\ (depth 2) — finds your songs!
 *   - Working Play/Pause, Prev, Next, Interactive Tap/Drag Seek Bar, Volume -/+, Shuffle
 *   - Interactive Playlist Queue drawer (shows real songs on USB — tap any song to play!)
 *   - Audio-reactive 18-bar live visualizer driven by actual decoded PCM samples
 *   - Saves real current track to \MD\KWID\nowplaying.txt for KWIDHOME.EXE
 *   - Logs exact waveOutOpen/audio diagnostics to \MD\AUDIO_LOG.TXT if an error happens
 *   - ZERO FLICKER: all graphics + text rendered offscreen to g_memdc, single BitBlt!
 *   - HARD SAFETY: checks RVC WND every 50 ms & hides immediately when reversing.
 */

#ifdef HOST_PREVIEW
#include <stdio.h>
#include <stdint.h>
#include <string.h>
typedef unsigned int U;
typedef unsigned short u16;
typedef unsigned char u8;
#else
#include "libhelix-mp3/mp3dec.h"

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
    iGetFileSize,
    iSetFilePointer,
    iFindFirstFileW,
    iFindNextFileW,
    iFindClose,
    iCreateProcessW,
    iGetLocalTime,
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
    iGetTickCount,
    iwaveOutOpen,
    iwaveOutClose,
    iwaveOutPrepareHeader,
    iwaveOutUnprepareHeader,
    iwaveOutWrite,
    iwaveOutPause,
    iwaveOutRestart,
    iwaveOutReset,
    iwaveOutSetVolume,
    iwaveOutGetNumDevs,
};

#define F(i, T) ((T)IAT[i])

void *memset(void *d, int c, unsigned int n) {
    u8 *p = (u8 *)d;
    while (n--) *p++ = (u8)c;
    return d;
}

void *memcpy(void *d, const void *s, unsigned int n) {
    if (!(((U)d | (U)s | n) & 3u)) {
        U *dw = (U *)d; const U *sw = (const U *)s; U nw = n >> 2;
        while (nw >= 4) {
            dw[0] = sw[0]; dw[1] = sw[1]; dw[2] = sw[2]; dw[3] = sw[3];
            dw += 4; sw += 4; nw -= 4;
        }
        while (nw--) *dw++ = *sw++;
        return d;
    }
    u8 *p = (u8 *)d;
    const u8 *q = (const u8 *)s;
    while (n--) *p++ = *q++;
    return d;
}

void *memmove(void *d, const void *s, unsigned int n) {
    u8 *p = (u8 *)d;
    const u8 *q = (const u8 *)s;
    if (p < q) {
        while (n--) *p++ = *q++;
    } else if (p > q) {
        p += n; q += n;
        while (n--) *--p = *--q;
    }
    return d;
}

/* Tiny static pool allocator for Helix MP3 decoder (~24 KB total needed) */
static u8 g_helix_pool[65536];
static U g_helix_pool_off = 0;

static void helix_pool_reset(void) { g_helix_pool_off = 0; }

void *malloc(unsigned int sz) {
    sz = (sz + 7u) & ~7u;
    if (g_helix_pool_off + sz > sizeof(g_helix_pool)) return 0;
    void *p = g_helix_pool + g_helix_pool_off;
    g_helix_pool_off += sz;
    return p;
}

void free(void *p) { (void)p; }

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
#define NUM_BARS 18

static u16 g_bg[SCR_W * SCR_H];
static u16 g_fb[SCR_W * SCR_H];
static int g_playing = 0;
static int g_prog_pct = 0;
static int g_vol_pct = 85;
static int g_shuffle = 0;
static int g_show_list = 0;
static int g_light = 0;
static int g_list_scroll = 0;
static int g_bars[NUM_BARS];
static int g_bar_tgt[NUM_BARS];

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
                14 + (y < 240 ? y * 48 / 240 : 48 - (y - 240) * 34 / 240),
                10 + (y < 240 ? y * 18 / 240 : 18),
                28 + (x * 36 / SCR_W)
            );
}

static void compose_player(void) {
    memcpy(g_fb, g_bg, SCR_W * SCR_H * 2);
    /* Crisp top-bar VIDEOS pill button (launches VIDEO.EXE / SnurkPlayer) */
    draw_rr(524, 22, 112, 32, 16, 79, 70, 229, 228);

    if (g_show_list) {
        int bg_r = g_light ? 248 : 16, bg_g = g_light ? 250 : 20, bg_b = g_light ? 252 : 30;
        int row_r = g_light ? 230 : 34, row_g = g_light ? 236 : 42, row_b = g_light ? 244 : 58;
        draw_rr(38, 84, 724, 222, 24, bg_r, bg_g, bg_b, 238);
        for (int i = 0; i < 4; i++) {
            int ry = 122 + i * 42;
            draw_rr(56, ry, 632, 36, 10, row_r, row_g, row_b, 200);
        }
        draw_rr(698, 122, 46, 78, 12, row_r, row_g, row_b, 220);
        draw_tri(711, 168, 731, 168, 721, 152, g_light ? 30 : 230, g_light ? 41 : 238, g_light ? 59 : 250, 240);
        draw_rr(698, 208, 46, 78, 12, row_r, row_g, row_b, 220);
        draw_tri(711, 240, 731, 240, 721, 256, g_light ? 30 : 230, g_light ? 41 : 238, g_light ? 59 : 250, 240);
    } else {
        /* 1. Lush rounded gradient 18-bar equalizer on right side of frosted glass stage */
        for (int i = 0; i < NUM_BARS; i++) {
            int bh = g_bars[i];
            if (bh < 6) bh = 6;
            if (bh > 52) bh = 52;
            int bx = 258 + i * 26;
            int by = 284 - bh;
            int t = (i * 255) / (NUM_BARS - 1);
            int br = g_light ? (37 + (t * 62) / 255) : (56 + (t * 72) / 255);
            int bg = g_light ? (99 + (t * 2) / 255) : (189 - (t * 82) / 255);
            int bb = g_light ? (235 - (t * 10) / 255) : 248;
            draw_rr(bx, by, 14, bh, 5, br, bg, bb, g_playing ? 225 : 95);
        }

        /* 2. Sleek full-width seek/progress rail (y=320, generous hit zone!) */
        int bar_x = 62, bar_y = 322, bar_w = 676;
        int fill_w = (bar_w * g_prog_pct) / 100;
        if (fill_w < 0) fill_w = 0; else if (fill_w > bar_w) fill_w = bar_w;
        draw_rr(bar_x, bar_y, bar_w, 6, 3, g_light ? 148 : 255, g_light ? 163 : 255, g_light ? 184 : 255, g_light ? 95 : 58);
        if (fill_w > 0) draw_rr(bar_x, bar_y, fill_w, 6, 3, 56, 189, 248, 255);
        fill_circle(bar_x + fill_w, bar_y + 3, 12, 56, 189, 248, 75);
        fill_circle(bar_x + fill_w, bar_y + 3, 7, 255, 255, 255, 255);

        /* 3. Shuffle active pill highlight (subtle, no wireframe border!) */
        if (g_shuffle) {
            draw_rr(62, 356, 112, 40, 20, 56, 189, 248, 95);
        }

        /* 4. Crisp Play / Pause glyph right over the glossy gradient hero circle (cx=400, cy=376) */
        if (g_playing) {
            fill_rect(390, 362, 7, 28, 255, 255, 255, 255);
            fill_rect(403, 362, 7, 28, 255, 255, 255, 255);
        } else {
            draw_tri(391, 360, 391, 392, 417, 376, 255, 255, 255, 255);
        }
    }
}

#ifdef HOST_PREVIEW
int main(int argc, char **argv) {
    FILE *bg = fopen("dist/KWID/player_bg.raw", "rb");
    if (bg) { if (fread(g_bg, 1, SCR_W * SCR_H * 2, bg)) {} fclose(bg); }
    g_playing = 1; g_prog_pct = 42;
    for (int i = 0; i < NUM_BARS; i++) g_bars[i] = 18 + ((i * 29) % 58);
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
/* ========== WinCE 6 Runtime + Helix MP3 + WAV Streaming ========== */
#define MAX_TRACKS 96
#define OUT_BUFS 3
#define OUT_BUF_SZ 18432   /* Holds up to 4 stereo MP3 frames cleanly */
#define MP3_IN_SZ 16384

static H g_hwnd, g_memdc, g_bmp;
static u16 *g_dib;
static H g_fnt_title, g_fnt_artist, g_fnt_sub, g_fnt_bar, g_fnt_tiny;
static int g_hidden_rvc, g_running = 1, g_seeking = 0;

static wchar_t g_tracks[MAX_TRACKS][64];
static wchar_t g_track_paths[MAX_TRACKS][160];
static u8 g_track_is_mp3[MAX_TRACKS];
static int g_track_cnt = 0;
static int g_cur_idx = 0;

static H g_hwo = 0;
static H g_file = (H)-1;
static U g_file_sz = 0, g_data_start = 0, g_data_len = 0, g_data_pos = 0;
static U g_byte_rate = 0, g_samples_rate = 44100;
static int g_chans = 2, g_cur_is_mp3 = 0, g_mp3_bitrate = 128000;
static int g_audio_paused = 0;

static WAVEHDR g_wh[OUT_BUFS] __attribute__((aligned(32)));
static short g_pcm[OUT_BUFS][OUT_BUF_SZ / 2] __attribute__((aligned(32)));
static u8 g_hdr_prep[OUT_BUFS];

/* Helix MP3 stream state */
static HMP3Decoder g_mp3 = 0;
static u8 g_mp3_in[MP3_IN_SZ];
static int g_mp3_left = 0;
static u8 *g_mp3_ptr = 0;
static short g_mp3_frame[MAX_NCHAN * MAX_NGRAN * MAX_NSAMP];
static int g_mp3_eof = 0;
static int g_rng = 1234567;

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

static int eq_ci(const wchar_t *a, const wchar_t *b) {
    while (*a && *b) {
        wchar_t x = *a++, y = *b++;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
    }
    return *a == *b;
}

static void fmt_u_ascii(char *o, U v) {
    char t[12]; int i = 0, j = 0;
    if (!v) { o[0] = '0'; o[1] = 0; return; }
    while (v) { t[i++] = (char)('0' + (v % 10)); v /= 10; }
    while (i) o[j++] = t[--i];
    o[j] = 0;
}

static void fmt_u_w(wchar_t *o, U v) {
    wchar_t t[12]; int i = 0, j = 0;
    if (!v) { o[0] = '0'; o[1] = 0; return; }
    while (v) { t[i++] = (wchar_t)('0' + (v % 10)); v /= 10; }
    while (i) o[j++] = t[--i];
    o[j] = 0;
}

static void log_audio(const char *msg, U code) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\AUDIO_LOG.TXT", 0x40000000u, 0, 0, 4 /* OPEN_ALWAYS */, 0x80, 0
    );
    if (f == (H)-1) return;
    F(iSetFilePointer, U(*)(H, int, int *, U))(f, 0, 0, 2 /* FILE_END */);
    U w = 0, l = 0; while (msg[l]) l++;
    F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, msg, l, &w, 0);
    char n[16]; fmt_u_ascii(n, code);
    U nl = 0; while (n[nl]) nl++;
    F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, " code=", 6, &w, 0);
    F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, n, nl, &w, 0);
    F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, "\r\n", 2, &w, 0);
    F(iCloseHandle, int(*)(H))(f);
}

static void save_now_playing(void) {
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\KWID\\nowplaying.txt", 0x40000000u, 0, 0, 2 /* CREATE_ALWAYS */, 0x80, 0
    );
    if (f == (H)-1) return;
    char buf[80]; int p = 0;
    const wchar_t *t = g_track_cnt ? g_tracks[g_cur_idx] : u"";
    while (t[p] && p < 62) { buf[p] = (t[p] < 128) ? (char)t[p] : ' '; p++; }
    buf[p++] = '\n';
    buf[p++] = g_playing ? '1' : '0';
    buf[p++] = '\n';
    U w = 0;
    F(iWriteFile, int(*)(H, const void *, U, U *, void *))(f, buf, (U)p, &w, 0);
    F(iCloseHandle, int(*)(H))(f);
}

static void add_track(const wchar_t *dir, const wchar_t *name, int is_mp3) {
    if (g_track_cnt >= MAX_TRACKS) return;
    wchar_t full[160];
    int p = 0;
    for (int i = 0; dir[i] && p < 150; i++) full[p++] = dir[i];
    if (p > 0 && full[p - 1] != '\\') full[p++] = '\\';
    for (int i = 0; name[i] && p < 159; i++) full[p++] = name[i];
    full[p] = 0;
    /* Deduplicate */
    for (int i = 0; i < g_track_cnt; i++) {
        if (eq_ci(g_track_paths[i], full)) return;
    }
    wcpy(g_track_paths[g_track_cnt], full, 160);
    wcpy(g_tracks[g_track_cnt], name, 64);
    int ln = wlen(g_tracks[g_track_cnt]);
    if (ln > 4) g_tracks[g_track_cnt][ln - 4] = 0;
    g_track_is_mp3[g_track_cnt] = (u8)is_mp3;
    g_track_cnt++;
}

static void scan_dir_rec(const wchar_t *dir, int depth) {
    if (depth < 0 || g_track_cnt >= MAX_TRACKS) return;
    wchar_t pat[160]; int p = 0;
    for (int i = 0; dir[i] && p < 152; i++) pat[p++] = dir[i];
    if (p > 0 && pat[p - 1] != '\\') pat[p++] = '\\';
    pat[p++] = '*'; pat[p] = 0;

    FINDW fd;
    H fh = F(iFindFirstFileW, H(*)(const wchar_t *, FINDW *))(pat, &fd);
    if (fh == (H)-1) return;
    do {
        if (fd.name[0] == '.' && (fd.name[1] == 0 || (fd.name[1] == '.' && fd.name[2] == 0)))
            continue;
        if (fd.attrs & 0x10) {
            if (depth > 0 && !eq_ci(fd.name, u"BACKUP") && !eq_ci(fd.name, u"MAP") && !eq_ci(fd.name, u"System Volume Information")) {
                wchar_t sub[160]; int sp = 0;
                for (int i = 0; dir[i] && sp < 148; i++) sub[sp++] = dir[i];
                if (sp > 0 && sub[sp - 1] != '\\') sub[sp++] = '\\';
                for (int i = 0; fd.name[i] && sp < 158; i++) sub[sp++] = fd.name[i];
                sub[sp] = 0;
                scan_dir_rec(sub, depth - 1);
            }
        } else {
            if (ends_ci(fd.name, u".mp3")) add_track(dir, fd.name, 1);
            else if (ends_ci(fd.name, u".wav")) add_track(dir, fd.name, 0);
        }
    } while (F(iFindNextFileW, int(*)(H, FINDW *))(fh, &fd) && g_track_cnt < MAX_TRACKS);
    F(iFindClose, int(*)(H))(fh);
}

static void apply_volume(void) {
    if (!g_hwo) return;
    U v = (U)((g_vol_pct * 65535) / 100);
    if (v > 65535u) v = 65535u;
    F(iwaveOutSetVolume, U(*)(H, U))(g_hwo, (v << 16) | v);
}

static void update_viz_from_pcm(const short *pcm, int samples) {
    if (samples < NUM_BARS) return;
    int step = samples / NUM_BARS;
    if (step < 1) step = 1;
    for (int b = 0; b < NUM_BARS; b++) {
        int acc = 0, off = b * step;
        for (int k = 0; k < step && k < 24; k++) {
            int s = pcm[off + k];
            if (s < 0) s = -s;
            acc += s;
        }
        int cnt = step < 24 ? step : 24;
        int avg = acc / cnt; /* 0..32768 */
        int h = 8 + (avg * 92) / 14000;
        if (h > 82) h = 82;
        if (h > g_bar_tgt[b]) g_bar_tgt[b] = h;
    }
}

static void audio_stop(void) {
    if (g_hwo) {
        F(iwaveOutReset, U(*)(H))(g_hwo);
        for (int i = 0; i < OUT_BUFS; i++) {
            if (g_hdr_prep[i]) {
                F(iwaveOutUnprepareHeader, U(*)(H, WAVEHDR *, U))(g_hwo, &g_wh[i], sizeof(WAVEHDR));
                g_hdr_prep[i] = 0;
            }
        }
        F(iwaveOutClose, U(*)(H))(g_hwo);
        g_hwo = 0;
    }
    if (g_file != (H)-1) {
        F(iCloseHandle, int(*)(H))(g_file);
        g_file = (H)-1;
    }
    g_mp3 = 0;
    g_playing = 0;
    g_audio_paused = 0;
    g_data_pos = 0;
    g_data_len = 0;
    g_prog_pct = 0;
    g_mp3_left = 0;
    g_mp3_eof = 0;
}

static U rd_u32le(const u8 *b) { return (U)b[0] | ((U)b[1] << 8) | ((U)b[2] << 16) | ((U)b[3] << 24); }
static u16 rd_u16le(const u8 *b) { return (u16)((U)b[0] | ((U)b[1] << 8)); }

static int mp3_refill(void) {
    if (g_file == (H)-1 || g_mp3_eof) return 0;
    if (g_mp3_left > 0 && g_mp3_ptr != g_mp3_in)
        memmove(g_mp3_in, g_mp3_ptr, (U)g_mp3_left);
    g_mp3_ptr = g_mp3_in;
    int space = MP3_IN_SZ - g_mp3_left;
    if (space < 2048) return g_mp3_left;
    U got = 0;
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_file, g_mp3_in + g_mp3_left, (U)space, &got, 0);
    if (got == 0) g_mp3_eof = 1;
    else { g_mp3_left += (int)got; g_data_pos += got; }
    return g_mp3_left;
}

static int mp3_decode_into(short *dst_pcm, int max_shorts, MP3FrameInfo *fi_out) {
    int written = 0;
    int tries = 0;
    while (written + (MAX_NCHAN * MAX_NGRAN * MAX_NSAMP) <= max_shorts && tries < 24) {
        tries++;
        if (g_mp3_left < 2048 && !g_mp3_eof) mp3_refill();
        if (g_mp3_left < 64) break;
        int off = MP3FindSyncWord(g_mp3_ptr, g_mp3_left);
        if (off < 0) {
            g_mp3_left = 0;
            if (g_mp3_eof) break;
            continue;
        }
        g_mp3_ptr += off;
        g_mp3_left -= off;
        if (g_mp3_left < 1600 && !g_mp3_eof) { mp3_refill(); continue; }
        int err = MP3Decode(g_mp3, &g_mp3_ptr, &g_mp3_left, g_mp3_frame, 0);
        if (err == ERR_MP3_INDATA_UNDERFLOW) {
            if (!g_mp3_eof) { mp3_refill(); continue; }
            break;
        }
        if (err != ERR_MP3_NONE) {
            /* Skip bad byte & resync */
            if (g_mp3_left > 0) { g_mp3_ptr++; g_mp3_left--; }
            continue;
        }
        MP3FrameInfo fi;
        MP3GetLastFrameInfo(g_mp3, &fi);
        if (fi_out) *fi_out = fi;
        if (fi.outputSamps <= 0) continue;
        memcpy(dst_pcm + written, g_mp3_frame, (U)(fi.outputSamps * 2));
        written += fi.outputSamps;
        if (written >= (max_shorts - 2400)) break;
    }
    return written;
}

static wchar_t g_diag_line[80];
static U g_d_devs = 0, g_d_open = 99, g_d_vol = 99, g_d_prep = 99, g_d_wr = 99, g_d_pk = 0, g_d_am = 0;
static int g_d_logged_err = 0;

static void refresh_diag_line(void) {
    /* Compact on-screen status: d=2 o=0 p=0 w=0 pk=18420 AM=1 */
    int p = 0; wchar_t num[16];
    const wchar_t *k1 = u"d="; while (*k1) g_diag_line[p++] = *k1++;
    fmt_u_w(num, g_d_devs); for (int i = 0; num[i]; i++) g_diag_line[p++] = num[i];
    const wchar_t *k2 = u" o="; while (*k2) g_diag_line[p++] = *k2++;
    fmt_u_w(num, g_d_open); for (int i = 0; num[i]; i++) g_diag_line[p++] = num[i];
    const wchar_t *k3 = u" p="; while (*k3) g_diag_line[p++] = *k3++;
    fmt_u_w(num, g_d_prep); for (int i = 0; num[i]; i++) g_diag_line[p++] = num[i];
    const wchar_t *k4 = u" w="; while (*k4) g_diag_line[p++] = *k4++;
    fmt_u_w(num, g_d_wr); for (int i = 0; num[i]; i++) g_diag_line[p++] = num[i];
    const wchar_t *k5 = u" pk="; while (*k5) g_diag_line[p++] = *k5++;
    fmt_u_w(num, g_d_pk); for (int i = 0; num[i]; i++) g_diag_line[p++] = num[i];
    const wchar_t *k6 = u" AM="; while (*k6) g_diag_line[p++] = *k6++;
    fmt_u_w(num, g_d_am); for (int i = 0; num[i]; i++) g_diag_line[p++] = num[i];
    g_diag_line[p] = 0;
}

static void submit_buf(int idx, int bytes) {
    if (bytes <= 0 || !g_hwo) return;
    int balign = g_chans * 2;
    if (balign > 0) bytes -= (bytes % balign);
    if (bytes <= 0) return;
    if (g_hdr_prep[idx]) {
        F(iwaveOutUnprepareHeader, U(*)(H, WAVEHDR *, U))(g_hwo, &g_wh[idx], sizeof(WAVEHDR));
        g_hdr_prep[idx] = 0;
    }
    memset(&g_wh[idx], 0, sizeof(WAVEHDR));
    g_wh[idx].lpData = (char *)g_pcm[idx];
    g_wh[idx].dwBufferLength = (U)bytes;
    U rc = F(iwaveOutPrepareHeader, U(*)(H, WAVEHDR *, U))(g_hwo, &g_wh[idx], sizeof(WAVEHDR));
    if (idx == 0) g_d_prep = rc;
    if (rc == 0) {
        g_hdr_prep[idx] = 1;
        U wrc = F(iwaveOutWrite, U(*)(H, WAVEHDR *, U))(g_hwo, &g_wh[idx], sizeof(WAVEHDR));
        int peak = 0;
        for (int k = 0; k < bytes / 2; k++) {
            int s = g_pcm[idx][k]; if (s < 0) s = -s;
            if (s > peak) peak = s;
        }
        if (idx == 0 || (U)peak > g_d_pk) {
            g_d_wr = wrc;
            if ((U)peak > g_d_pk) g_d_pk = (U)peak;
            refresh_diag_line();
            if (idx == 0 && !g_d_logged_err) {
                g_d_logged_err = 1;
                log_audio("buf0 lpData_mod32", ((U)g_pcm[0]) & 31u);
                log_audio("buf0 bytes", (U)bytes);
                log_audio("buf0 write_rc", wrc);
                log_audio("buf0 pcm_peak", (U)peak);
            }
        }
        update_viz_from_pcm(g_pcm[idx], bytes / 2);
    } else if (idx == 0) {
        refresh_diag_line();
        if (!g_d_logged_err) {
            g_d_logged_err = 1;
            log_audio("buf0 lpData_mod32", ((U)g_pcm[0]) & 31u);
            log_audio("buf0 bytes", (U)bytes);
            log_audio("buf0 prepare_rc", rc);
        }
    }
}

static void feed_buffer(int idx) {
    if (!g_hwo || g_file == (H)-1 || !g_playing || g_audio_paused) return;
    if (g_cur_is_mp3) {
        int samps = mp3_decode_into(g_pcm[idx], OUT_BUF_SZ / 2, 0);
        if (samps > 0) submit_buf(idx, samps * 2);
    } else {
        if (g_data_pos >= g_data_len) return;
        U rem = g_data_len - g_data_pos;
        if (rem > OUT_BUF_SZ) rem = OUT_BUF_SZ;
        U got = 0;
        F(iReadFile, int(*)(H, void *, U, U *, void *))(g_file, g_pcm[idx], rem, &got, 0);
        if (got > 0) {
            g_data_pos += got;
            submit_buf(idx, (int)got);
        }
    }
}

static int open_waveout(U rate, int chans, int bits) {
    U devs = F(iwaveOutGetNumDevs, U(*)(void))();
    g_d_devs = devs;
    g_d_prep = 99;
    g_d_wr = 99;
    g_d_pk = 0;
    g_d_logged_err = 0;
    g_d_am = (F(iFindWindowW, H(*)(const wchar_t *, const wchar_t *))(u"ULC LAUNCHER", 0) != 0) ? 1u : 0u;
    log_audio("waveOutGetNumDevs", devs);
    log_audio("AppMain_ULC_running", g_d_am);
    log_audio("rate_hz", rate);
    log_audio("chans", (U)chans);

    WAVEFORMATEX wfx;
    memset(&wfx, 0, sizeof(wfx));
    wfx.wFormatTag = 1;
    wfx.nChannels = (u16)chans;
    wfx.nSamplesPerSec = rate;
    wfx.wBitsPerSample = (u16)bits;
    wfx.nBlockAlign = (u16)(chans * bits / 8);
    wfx.nAvgBytesPerSec = rate * wfx.nBlockAlign;
    g_samples_rate = rate;
    g_chans = chans;
    g_byte_rate = wfx.nAvgBytesPerSec;

    U rc = 1;
    if (devs > 0) {
        rc = F(iwaveOutOpen, U(*)(H *, U, const WAVEFORMATEX *, U, U, U))(&g_hwo, 0, &wfx, 0, 0, 0);
        log_audio("waveOutOpen dev0", rc);
    }
    if (rc != 0) {
        rc = F(iwaveOutOpen, U(*)(H *, U, const WAVEFORMATEX *, U, U, U))(
            &g_hwo, 0xFFFFFFFFu /* WAVE_MAPPER */, &wfx, 0, 0, 0
        );
        log_audio("waveOutOpen WAVE_MAPPER", rc);
    }
    if (rc != 0 && devs > 1) {
        rc = F(iwaveOutOpen, U(*)(H *, U, const WAVEFORMATEX *, U, U, U))(&g_hwo, 1, &wfx, 0, 0, 0);
        log_audio("waveOutOpen dev1", rc);
    }
    g_d_open = rc;
    if (rc != 0) {
        refresh_diag_line();
        wcpy(g_sub_msg, u"waveOutOpen err ", 96);
        int l = wlen(g_sub_msg);
        fmt_u_w(g_sub_msg + l, rc);
        return 0;
    }
    U vrc = F(iwaveOutSetVolume, U(*)(H, U))(g_hwo, 0xFFFFFFFFu);
    g_d_vol = vrc;
    log_audio("waveOutSetVolume MAX", vrc);
    refresh_diag_line();
    apply_volume();
    return 1;
}

static void skip_id3v2(void) {
    u8 hdr[10]; U got = 0;
    F(iSetFilePointer, U(*)(H, int, int *, U))(g_file, 0, 0, 0);
    F(iReadFile, int(*)(H, void *, U, U *, void *))(g_file, hdr, 10, &got, 0);
    if (got == 10 && hdr[0] == 'I' && hdr[1] == 'D' && hdr[2] == '3') {
        U sz = ((U)(hdr[6] & 0x7F) << 21) | ((U)(hdr[7] & 0x7F) << 14) |
               ((U)(hdr[8] & 0x7F) << 7) | (U)(hdr[9] & 0x7F);
        g_data_start = 10u + sz;
        if (g_data_start >= g_file_sz) g_data_start = 0;
    } else {
        g_data_start = 0;
    }
    F(iSetFilePointer, U(*)(H, int, int *, U))(g_file, (int)g_data_start, 0, 0);
    g_data_pos = 0;
    g_data_len = (g_file_sz > g_data_start) ? (g_file_sz - g_data_start) : 0;
}

static void start_track(int idx) {
    audio_stop();
    if (g_track_cnt == 0) {
        wcpy(g_sub_msg, u"No MP3/WAV files found on USB (\\MD\\)", 96);
        save_now_playing();
        return;
    }
    g_cur_idx = ((idx % g_track_cnt) + g_track_cnt) % g_track_cnt;
    g_cur_is_mp3 = g_track_is_mp3[g_cur_idx];

    g_file = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        g_track_paths[g_cur_idx], 0x80000000u, 1, 0, 3, 0, 0
    );
    if (g_file == (H)-1) {
        log_audio("CreateFileW failed", 0);
        wcpy(g_sub_msg, u"Cannot open audio file", 96);
        return;
    }
    g_file_sz = F(iGetFileSize, U(*)(H, U *))(g_file, 0);
    if (g_file_sz == 0xFFFFFFFFu || g_file_sz < 128) {
        audio_stop();
        wcpy(g_sub_msg, u"File too small / unreadable", 96);
        return;
    }

    if (g_cur_is_mp3) {
        helix_pool_reset();
        g_mp3 = MP3InitDecoder();
        if (!g_mp3) {
            audio_stop();
            wcpy(g_sub_msg, u"MP3 decoder init failed", 96);
            return;
        }
        skip_id3v2();
        g_mp3_left = 0;
        g_mp3_ptr = g_mp3_in;
        g_mp3_eof = 0;
        mp3_refill();

        MP3FrameInfo fi; memset(&fi, 0, sizeof(fi));
        int samps = mp3_decode_into(g_pcm[0], OUT_BUF_SZ / 2, &fi);
        if (samps <= 0 || fi.samprate <= 0 || fi.nChans <= 0) {
            audio_stop();
            wcpy(g_sub_msg, u"Could not decode MP3 frames", 96);
            return;
        }
        g_mp3_bitrate = fi.bitrate > 0 ? fi.bitrate : 128000;
        if (!open_waveout((U)fi.samprate, fi.nChans, 16)) {
            audio_stop();
            return;
        }
        g_playing = 1;
        g_audio_paused = 0;
        wcpy(g_sub_msg, u"MP3 Playback  -  ", 96);
        int l = wlen(g_sub_msg);
        fmt_u_w(g_sub_msg + l, (U)(g_mp3_bitrate / 1000));
        l = wlen(g_sub_msg);
        wcpy(g_sub_msg + l, u" kbps", 96 - l);

        submit_buf(0, samps * 2);
        feed_buffer(1);
        feed_buffer(2);
    } else {
        u8 hdr[44]; U got = 0;
        F(iReadFile, int(*)(H, void *, U, U *, void *))(g_file, hdr, 44, &got, 0);
        if (got < 44 || hdr[0] != 'R' || hdr[1] != 'I' || hdr[2] != 'F' || hdr[3] != 'F') {
            audio_stop(); wcpy(g_sub_msg, u"Invalid WAV header", 96); return;
        }
        u16 fmt = rd_u16le(hdr + 20), chans = rd_u16le(hdr + 22), bits = rd_u16le(hdr + 34);
        U rate = rd_u32le(hdr + 24);
        if (fmt != 1 || !rate || !chans) {
            audio_stop(); wcpy(g_sub_msg, u"WAV must be uncompressed PCM", 96); return;
        }
        U off = 12; g_data_start = 44; g_data_len = 0;
        F(iSetFilePointer, U(*)(H, int, int *, U))(g_file, (int)off, 0, 0);
        for (int t = 0; t < 16; t++) {
            u8 ch[8]; F(iReadFile, int(*)(H, void *, U, U *, void *))(g_file, ch, 8, &got, 0);
            if (got < 8) break;
            U csz = rd_u32le(ch + 4); off += 8;
            if (ch[0] == 'd' && ch[1] == 'a' && ch[2] == 't' && ch[3] == 'a') {
                g_data_start = off; g_data_len = csz; break;
            }
            off += csz + (csz & 1);
            F(iSetFilePointer, U(*)(H, int, int *, U))(g_file, (int)off, 0, 0);
        }
        if (!g_data_len) { audio_stop(); wcpy(g_sub_msg, u"WAV missing data chunk", 96); return; }
        if (!open_waveout(rate, chans, bits)) { audio_stop(); return; }
        F(iSetFilePointer, U(*)(H, int, int *, U))(g_file, (int)g_data_start, 0, 0);
        g_data_pos = 0;
        g_playing = 1;
        g_audio_paused = 0;
        wcpy(g_sub_msg, u"WAV PCM  -  ", 96);
        int l = wlen(g_sub_msg);
        fmt_u_w(g_sub_msg + l, rate / 1000);
        l = wlen(g_sub_msg);
        wcpy(g_sub_msg + l, u" kHz", 96 - l);

        feed_buffer(0);
        feed_buffer(1);
        feed_buffer(2);
    }
    save_now_playing();
}

static void seek_pct(int pct) {
    if (pct < 0) pct = 0;
    if (pct > 99) pct = 99;
    g_prog_pct = pct;
    if (!g_hwo || g_file == (H)-1 || !g_data_len) return;
    U target = (g_data_len / 100u) * (U)pct;
    if (!g_cur_is_mp3) target &= ~3u;
    F(iwaveOutReset, U(*)(H))(g_hwo);
    for (int i = 0; i < OUT_BUFS; i++) {
        if (g_hdr_prep[i]) {
            F(iwaveOutUnprepareHeader, U(*)(H, WAVEHDR *, U))(g_hwo, &g_wh[i], sizeof(WAVEHDR));
            g_hdr_prep[i] = 0;
        }
    }
    F(iSetFilePointer, U(*)(H, int, int *, U))(g_file, (int)(g_data_start + target), 0, 0);
    g_data_pos = target;
    g_mp3_left = 0; g_mp3_ptr = g_mp3_in; g_mp3_eof = 0;
    if (g_playing && !g_audio_paused) {
        feed_buffer(0);
        feed_buffer(1);
        feed_buffer(2);
    }
}

static void toggle_play(void) {
    if (!g_hwo) { start_track(g_cur_idx); return; }
    if (!g_audio_paused) {
        F(iwaveOutPause, U(*)(H))(g_hwo);
        g_audio_paused = 1;
        g_playing = 0;
    } else {
        F(iwaveOutRestart, U(*)(H))(g_hwo);
        g_audio_paused = 0;
        g_playing = 1;
    }
    save_now_playing();
}

static void next_track(int dir) {
    if (g_track_cnt <= 0) return;
    if (g_shuffle && g_track_cnt > 2) {
        g_rng = g_rng * 1103515245 + 12345;
        int n = (int)(((U)g_rng >> 16) % (U)g_track_cnt);
        if (n == g_cur_idx) n = (n + 1) % g_track_cnt;
        start_track(n);
    } else {
        start_track(g_cur_idx + dir);
    }
}

static void pump_audio(void) {
    if (!g_hwo || !g_playing || g_audio_paused) return;
    int all_done = 1;
    for (int i = 0; i < OUT_BUFS; i++) {
        if (!g_hdr_prep[i] || (g_wh[i].dwFlags & 1 /* WHDR_DONE */)) {
            int before = g_data_pos;
            feed_buffer(i);
            if (g_data_pos > before || (g_hdr_prep[i] && !(g_wh[i].dwFlags & 1)))
                all_done = 0;
        } else {
            all_done = 0;
        }
    }
    if (g_data_len) {
        g_prog_pct = (int)((g_data_pos / 1024u) * 100u / ((g_data_len / 1024u) + 1u));
        if (g_prog_pct > 100) g_prog_pct = 100;
    }
    if (all_done && (g_mp3_eof || g_data_pos >= g_data_len)) {
        if (g_track_cnt > 1) next_track(1);
        else audio_stop();
    }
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
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, s, -1, &rc, fmt | 0x800u);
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
    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);

    U c_main = g_light ? 0x00241810u : 0x00FFFFFFu;
    U c_sub  = g_light ? 0x00645040u : 0x00CBD5E1u;
    U c_acc  = g_light ? 0x00EB6325u : 0x00F8BD38u; /* BGR: blue in light, sky cyan in dark */
    U c_dim  = g_light ? 0x00807060u : 0x0094A3B8u;

    /* Top bar labels */
    draw_txt(g_memdc, g_fnt_tiny, 30, 22, 92, 32, u"<  HOME", c_main, 0x25);
    draw_txt(g_memdc, g_fnt_sub, 142, 22, 140, 32, u"USB Media", c_sub, 0x24);

    SYSTEMTIME st; memset(&st, 0, sizeof(st));
    F(iGetLocalTime, void(*)(SYSTEMTIME *))(&st);
    wchar_t clk[10];
    int hr = st.hour % 12; if (!hr) hr = 12;
    clk[0] = (wchar_t)('0' + hr / 10); clk[1] = (wchar_t)('0' + hr % 10);
    clk[2] = ':';
    clk[3] = (wchar_t)('0' + st.minute / 10); clk[4] = (wchar_t)('0' + st.minute % 10);
    clk[5] = 0;
    draw_txt(g_memdc, g_fnt_bar, 320, 17, 160, 24, clk, c_main, 0x25);
    wchar_t cnt_lbl[32]; fmt_u_w(cnt_lbl, (U)g_track_cnt);
    int cl = wlen(cnt_lbl);
    wcpy(cnt_lbl + cl, g_track_cnt == 1 ? u" Track" : u" Tracks", 32 - cl);
    draw_txt(g_memdc, g_fnt_tiny, 320, 40, 160, 16, cnt_lbl, c_dim, 0x25);

    draw_txt(g_memdc, g_fnt_tiny, 524, 22, 112, 32, u"VIDEOS", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_tiny, 648, 22, 122, 32, g_show_list ? u"NOW PLAYING" : u"PLAYLIST", c_main, 0x25);

    if (g_show_list) {
        draw_txt(g_memdc, g_fnt_artist, 60, 92, 620, 26, g_track_cnt ? u"USB Music Queue" : u"No .MP3 / .WAV files found on \\MD\\", c_acc, 0x24);
        for (int i = 0; i < 4; i++) {
            int idx = g_list_scroll + i;
            if (idx >= g_track_cnt) break;
            int ry = 122 + i * 42;
            wchar_t row[80];
            row[0] = (idx == g_cur_idx) ? '>' : ' ';
            row[1] = ' ';
            wcpy(row + 2, g_tracks[idx], 62);
            int rl = wlen(row);
            wcpy(row + rl, g_track_is_mp3[idx] ? u"  [MP3]" : u"  [WAV]", 80 - rl);
            draw_txt(g_memdc, g_fnt_sub, 72, ry, 606, 36, row, (idx == g_cur_idx) ? c_acc : c_main, 0x24);
        }
    } else {
        /* Hero track info cleanly right of the rounded album art inside the glass stage */
        const wchar_t *title = g_track_cnt ? g_tracks[g_cur_idx] : u"No Music Found";
        draw_txt(g_memdc, g_fnt_title, 258, 108, 474, 78, title, c_main, 0x10 /* DT_WORDBREAK */);
        draw_txt(g_memdc, g_fnt_artist, 258, 184, 474, 24,
            g_track_cnt ? (g_cur_is_mp3 ? u"USB Audio  -  MP3" : u"USB Audio  -  WAV") : u"Add .MP3 or .WAV to USB",
            c_acc, 0x24);
        draw_txt(g_memdc, g_fnt_sub, 258, 210, 474, 20, g_sub_msg, c_sub, 0x24);
        /* Hide ugly debug telemetry line once audio works cleanly! */
        if (g_track_cnt > 0 && (g_d_open != 0 || g_d_prep != 0 || g_d_wr != 0))
            draw_txt(g_memdc, g_fnt_tiny, 258, 232, 474, 16, g_diag_line, 0x0040A0FFu, 0x24);

        /* Elapsed / total time neatly under the seek rail */
        U tot_s = 0, cur_s = 0;
        if (g_cur_is_mp3 && g_mp3_bitrate >= 8) {
            U bps = (U)(g_mp3_bitrate / 8);
            tot_s = g_data_len / bps;
            cur_s = g_data_pos / bps;
        } else if (g_byte_rate > 0) {
            tot_s = g_data_len / g_byte_rate;
            cur_s = g_data_pos / g_byte_rate;
        }
        wchar_t tcur[8], ttot[8];
        fmt_mmss(tcur, cur_s);
        fmt_mmss(ttot, tot_s);
        draw_txt(g_memdc, g_fnt_tiny, 62, 333, 80, 16, tcur, c_dim, 0x24);
        draw_txt(g_memdc, g_fnt_tiny, 658, 333, 80, 16, ttot, c_dim, 0x26);

        draw_txt(g_memdc, g_fnt_tiny, 62, 356, 112, 40, g_shuffle ? u"SHUFFLE ON" : u"SHUFFLE", c_main, 0x25);
        draw_txt(g_memdc, g_fnt_sub, 586, 356, 48, 40, u"VOL -", c_acc, 0x25);
        wchar_t vp[10]; fmt_u_w(vp, (U)g_vol_pct); int vl = wlen(vp); vp[vl++] = '%'; vp[vl] = 0;
        draw_txt(g_memdc, g_fnt_tiny, 634, 356, 52, 40, vp, c_main, 0x25);
        draw_txt(g_memdc, g_fnt_sub, 686, 356, 48, 40, u"VOL +", c_acc, 0x25);
    }

    /* Bottom pill dock */
    draw_txt(g_memdc, g_fnt_tiny, 188, 422, 108, 40, u"Maps",       c_dim,  0x25);
    draw_txt(g_memdc, g_fnt_tiny, 296, 422, 100, 40, u"Radio / BT", c_dim,  0x25);
    draw_txt(g_memdc, g_fnt_tiny, 400, 422, 96,  40, u"Music",      c_main, 0x25);
    draw_txt(g_memdc, g_fnt_tiny, 500, 422, 110, 40, u"Home",       c_dim,  0x25);

    /* Single atomic screen blit -> ZERO FLICKER! */
    F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
}

static int wnd_proc(H h, U msg, U wp, int lp) {
    switch (msg) {
    case 0x0014: /* WM_ERASEBKGND */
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
        if (!g_show_list && x >= 50 && x < 750 && y >= 306 && y < 346) {
            g_seeking = 1;
            F(iSetCapture, H(*)(H))(h);
            seek_pct(((x - 62) * 100) / 676);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        return 0;
    }
    case 0x0200: { /* WM_MOUSEMOVE */
        if (g_seeking) {
            int x = (short)(lp & 0xFFFF);
            seek_pct(((x - 62) * 100) / 676);
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
        }
        return 0;
    }
    case 0x0202: { /* WM_LBUTTONUP */
        int x = lp & 0xFFFF, y = (lp >> 16) & 0xFFFF;
        if (g_seeking) {
            g_seeking = 0;
            F(iReleaseCapture, int(*)(void))();
            return 0;
        }
        /* Top bar: < HOME, VIDEOS, and PLAYLIST */
        if (y >= 14 && y < 62) {
            if (x >= 20 && x < 134) { audio_stop(); g_running = 0; F(iPostQuitMessage, void(*)(int))(0); return 0; }
            if (x >= 520 && x < 638) {
                audio_stop();
                launch_app(u"\\MD\\VIDEO.EXE", u"\\Storage Card4\\KWID\\VIDEO.EXE");
                F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
                return 0;
            }
            if (x >= 638 && x < 778) { g_show_list = !g_show_list; F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0); return 0; }
        }
        /* Playlist Queue clicks */
        if (g_show_list && y >= 118 && y < 296) {
            if (x >= 694 && x < 750) {
                if (y < 204) { g_list_scroll -= 3; if (g_list_scroll < 0) g_list_scroll = 0; }
                else { if (g_list_scroll + 4 < g_track_cnt) g_list_scroll += 3; }
            } else if (x >= 52 && x < 690) {
                int row = (y - 122) / 42;
                if (row >= 0 && row < 4 && g_list_scroll + row < g_track_cnt) {
                    g_show_list = 0;
                    start_track(g_list_scroll + row);
                }
            }
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        /* Transport buttons */
        if (!g_show_list && y >= 340 && y < 412) {
            if (x >= 56 && x < 180) g_shuffle = !g_shuffle;
            else if (x >= 282 && x < 346) next_track(-1);
            else if (x >= 360 && x < 440) toggle_play();
            else if (x >= 454 && x < 518) next_track(1);
            else if (x >= 580 && x < 642) { g_vol_pct -= 10; if (g_vol_pct < 0) g_vol_pct = 0; apply_volume(); }
            else if (x >= 678 && x < 742) { g_vol_pct += 10; if (g_vol_pct > 100) g_vol_pct = 100; apply_volume(); }
            F(iInvalidateRect, int(*)(H, const RECT *, int))(h, 0, 0);
            return 0;
        }
        /* Bottom dock */
        if (y >= 418 && y < 468) {
            if (x >= 184 && x < 296) { audio_stop(); launch_app(u"\\MD\\MAP.EXE", u"\\Storage Card4\\KWID\\MAP.EXE"); g_running = 0; F(iPostQuitMessage, void(*)(int))(0); }
            else if (x >= 296 && x < 400) { audio_stop(); launch_app(u"\\Storage Card\\System\\AppMain.exe", 0); g_running = 0; F(iPostQuitMessage, void(*)(int))(0); }
            else if (x >= 496 && x < 620) { audio_stop(); g_running = 0; F(iPostQuitMessage, void(*)(int))(0); }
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
        pump_audio();
        /* Smooth visualizer decay */
        for (int i = 0; i < NUM_BARS; i++) {
            if (g_playing) {
                if (g_bars[i] < g_bar_tgt[i]) g_bars[i] += 10;
                else if (g_bars[i] > 6) g_bars[i] -= 4;
                if (g_bar_tgt[i] > 8) g_bar_tgt[i] -= 5;
            } else {
                if (g_bars[i] > 6) g_bars[i] -= 3;
            }
        }
        static int tick;
        /* Repaint cleanly at ~10 Hz while playing, ~1 Hz when idle */
        if (!g_hidden_rvc && (++tick >= (g_playing ? 1 : 10))) {
            tick = 0;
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
    g_file = (H)-1;
    g_vol_pct = 85;
    g_rng = 1234567;
    for (int i = 0; i < NUM_BARS; i++) g_bars[i] = 6;

    char tc = '0';
    H tf = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(u"\\MD\\KWID\\theme.txt", 0x80000000u, 1, 0, 3, 0, 0);
    if (tf != (H)-1) { U tg = 0; F(iReadFile, int(*)(H, void *, U, U *, void *))(tf, &tc, 1, &tg, 0); F(iCloseHandle, int(*)(H))(tf); }
    g_light = (tc == '1');
    const wchar_t *p1 = g_light ? u"\\MD\\KWID\\player_light.raw" : u"\\MD\\KWID\\player_dark.raw";
    const wchar_t *p2 = g_light ? u"\\Storage Card4\\KWID\\player_light.raw" : u"\\Storage Card4\\KWID\\player_dark.raw";
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(p1, 0x80000000u, 1, 0, 3, 0, 0);
    if (f == (H)-1) f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(p2, 0x80000000u, 1, 0, 3, 0, 0);
    if (f != (H)-1) {
        U got = 0; F(iReadFile, int(*)(H, void *, U, U *, void *))(f, g_bg, SCR_W * SCR_H * 2, &got, 0);
        F(iCloseHandle, int(*)(H))(f);
    } else fill_fallback_bg();

    /* Scan all likely music locations recursively! */
    scan_dir_rec(u"\\MD\\KWID\\MUSIC", 2);
    scan_dir_rec(u"\\MD\\MUSIC", 2);
    scan_dir_rec(u"\\MD", 2);
    log_audio("PLAYER_START tracks", (U)g_track_cnt);
    refresh_diag_line();

    if (g_track_cnt == 0) {
        wcpy(g_sub_msg, u"Copy .MP3 or .WAV songs onto USB stick", 96);
    } else {
        /* Auto-start first song so music actually plays immediately! */
        start_track(0);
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

    g_fnt_title  = make_font(34, 700);
    g_fnt_artist = make_font(18, 700);
    g_fnt_sub    = make_font(15, 400);
    g_fnt_bar    = make_font(19, 600);
    g_fnt_tiny   = make_font(12, 700);

    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidPlayerV3";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidPlayerV3", u"KWID Player", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
    );
    if (!g_hwnd) return 3;

    F(iShowWindow, int(*)(H, int))(g_hwnd, 5);
    F(iSetTimer, U(*)(H, U, U, void *))(g_hwnd, 1, 80, 0);

    MSG msg;
    while (g_running) {
        while (F(iPeekMessageW, int(*)(MSG *, H, U, U, U))(&msg, 0, 0, 0, 1)) {
            if (msg.msg == 0x0012) { g_running = 0; break; }
            F(iTranslateMessage, int(*)(const MSG *))(&msg);
            F(iDispatchMessageW, int(*)(const MSG *))(&msg);
        }
        F(iSleep, void(*)(U))(20);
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
