/* BACKUP.EXE v1.0 — Read-Only Pre-Install Backup + SHA-256 Hash Manifest for MediaNav (LAN5200WR2)
 * Copies critical stock files FROM internal storage TO \MD\MEDIANAV_BACKUP\ (read-only on unit!).
 * Generates \MD\MEDIANAV_BACKUP\BACKUP_MANIFEST.TXT with exact SHA-256 + byte size + source path
 * so any future restore can be verified bit-for-bit.
 *
 * Backs up:
 *   - \Storage Card\System\  (recursive: AppMain.exe, MicomManager.exe, Blue.exe, QtCore4.dll,
 *                             UpgradeManager.exe, Version_Info.txt, DATA, FONT, Img, Snd, configs)
 *   - \Storage Card\device.nng, NK.BIN, NB.BIN, NA.BIN
 *   - \Storage Card2\        (recursive: BT pairings, radio presets, user settings)
 *   - \Storage Card4\NNG\    (SYS.TXT, device_checksum.md5, LICENSE\, SYNCTOOL\, UX\)
 *
 * Makes ZERO writes to \Storage Card*, NK.BIN, or registry.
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
    iGetDiskFreeSpaceExW,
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
void *memcpy(void *d, const void *s, U n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }

/* ---- Minimal FIPS 180-4 SHA-256 (zero dependencies, verified vs sha256sum) ---- */
typedef struct {
    U state[8];
    U bitlen_lo, bitlen_hi;
    u8 data[64];
    U datalen;
} SHA256_CTX;

static const U sha_k[64] = {
    0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
    0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
    0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
    0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
    0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
    0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
    0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
    0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
};

#define ROR32(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha256_transform(SHA256_CTX *ctx, const u8 data[64]) {
    U m[64];
    for (int i = 0, j = 0; i < 16; i++, j += 4)
        m[i] = ((U)data[j] << 24) | ((U)data[j+1] << 16) | ((U)data[j+2] << 8) | (U)data[j+3];
    for (int i = 16; i < 64; i++) {
        U s0 = ROR32(m[i-15], 7) ^ ROR32(m[i-15], 18) ^ (m[i-15] >> 3);
        U s1 = ROR32(m[i-2], 17) ^ ROR32(m[i-2], 19) ^ (m[i-2] >> 10);
        m[i] = m[i-16] + s0 + m[i-7] + s1;
    }
    U a=ctx->state[0], b=ctx->state[1], c=ctx->state[2], d=ctx->state[3];
    U e=ctx->state[4], f=ctx->state[5], g=ctx->state[6], h=ctx->state[7];
    for (int i = 0; i < 64; i++) {
        U S1 = ROR32(e, 6) ^ ROR32(e, 11) ^ ROR32(e, 25);
        U ch = (e & f) ^ ((~e) & g);
        U t1 = h + S1 + ch + sha_k[i] + m[i];
        U S0 = ROR32(a, 2) ^ ROR32(a, 13) ^ ROR32(a, 22);
        U maj = (a & b) ^ (a & c) ^ (b & c);
        U t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    ctx->state[0] += a; ctx->state[1] += b; ctx->state[2] += c; ctx->state[3] += d;
    ctx->state[4] += e; ctx->state[5] += f; ctx->state[6] += g; ctx->state[7] += h;
}

static void sha256_init(SHA256_CTX *ctx) {
    ctx->datalen = 0; ctx->bitlen_lo = 0; ctx->bitlen_hi = 0;
    ctx->state[0]=0x6a09e667u; ctx->state[1]=0xbb67ae85u; ctx->state[2]=0x3c6ef372u; ctx->state[3]=0xa54ff53au;
    ctx->state[4]=0x510e527fu; ctx->state[5]=0x9b05688cu; ctx->state[6]=0x1f83d9abu; ctx->state[7]=0x5be0cd19u;
}

static void sha256_update(SHA256_CTX *ctx, const u8 *data, U len) {
    for (U i = 0; i < len; i++) {
        ctx->data[ctx->datalen++] = data[i];
        if (ctx->datalen == 64) {
            sha256_transform(ctx, ctx->data);
            U old = ctx->bitlen_lo;
            ctx->bitlen_lo += 512u;
            if (ctx->bitlen_lo < old) ctx->bitlen_hi++;
            ctx->datalen = 0;
        }
    }
}

static void sha256_final(SHA256_CTX *ctx, u8 hash[32]) {
    U i = ctx->datalen;
    U bits_added = i * 8u;
    U old = ctx->bitlen_lo;
    ctx->bitlen_lo += bits_added;
    if (ctx->bitlen_lo < old) ctx->bitlen_hi++;
    ctx->data[i++] = 0x80;
    if (i > 56) {
        while (i < 64) ctx->data[i++] = 0;
        sha256_transform(ctx, ctx->data);
        i = 0;
    }
    while (i < 56) ctx->data[i++] = 0;
    ctx->data[56]=(u8)(ctx->bitlen_hi>>24); ctx->data[57]=(u8)(ctx->bitlen_hi>>16);
    ctx->data[58]=(u8)(ctx->bitlen_hi>>8);  ctx->data[59]=(u8)(ctx->bitlen_hi);
    ctx->data[60]=(u8)(ctx->bitlen_lo>>24); ctx->data[61]=(u8)(ctx->bitlen_lo>>16);
    ctx->data[62]=(u8)(ctx->bitlen_lo>>8);  ctx->data[63]=(u8)(ctx->bitlen_lo);
    sha256_transform(ctx, ctx->data);
    for (int k = 0; k < 8; k++) {
        hash[k*4+0] = (u8)(ctx->state[k] >> 24);
        hash[k*4+1] = (u8)(ctx->state[k] >> 16);
        hash[k*4+2] = (u8)(ctx->state[k] >> 8);
        hash[k*4+3] = (u8)(ctx->state[k]);
    }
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
typedef struct { U lo, hi; } FT;
typedef struct {
    U attr; FT ctime, atime, wtime; U sz_hi, sz_lo, oid;
    wchar_t name[260];
} WIN32_FIND_DATAW;

#define SCR_W 800
#define SCR_H 480
#define MIN_USB_FREE_MB 256u

static H g_hwnd, g_memdc, g_bmp, g_man;
static u16 *g_dib;
static H g_fnt_big, g_fnt_mid, g_fnt_sm;
static int g_running = 1, g_hidden_rvc = 0, g_ok_cnt = 0, g_err_cnt = 0;
static U g_usb_free_mb = 0, g_kb_ok = 0;
static u8 g_buf[32768];
static wchar_t g_status[112], g_cur[112];

static int wlen(const wchar_t *s) { int i = 0; while (s[i]) i++; return i; }
static void wcpy(wchar_t *d, const wchar_t *s, int m) { int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0; }
static void wcat(wchar_t *d, const wchar_t *s, int m) {
    int l = wlen(d), i = 0; while (s[i] && l + i < m - 1) { d[l + i] = s[i]; i++; } d[l + i] = 0;
}
static const wchar_t *base_name(const wchar_t *p) {
    const wchar_t *b = p; for (; *p; p++) if (*p == '\\') b = p + 1; return b;
}
static void fmt_u_w(wchar_t *o, U v) {
    wchar_t t[12]; int i = 0, j = 0; if (!v) { o[0] = '0'; o[1] = 0; return; }
    while (v) { t[i++] = (wchar_t)('0' + (v % 10)); v /= 10; } while (i) o[j++] = t[--i]; o[j] = 0;
}
static void fmt_u_a(char *o, U v) {
    char t[12]; int i = 0, j = 0; if (!v) { o[0] = '0'; o[1] = 0; return; }
    while (v) { t[i++] = (char)('0' + (v % 10)); v /= 10; } while (i) o[j++] = t[--i]; o[j] = 0;
}

static void man_line(const char *s) {
    if (g_man == (H)-1 || !g_man) return;
    U n = 0; while (s[n]) n++;
    U w = 0; F(iWriteFile, int(*)(H, const void *, U, U *, void *))(g_man, s, n, &w, 0);
    F(iWriteFile, int(*)(H, const void *, U, U *, void *))(g_man, "\r\n", 2, &w, 0);
}

static void man_entry(const u8 hash[32], U size_b, const wchar_t *src) {
    static const char hex[] = "0123456789abcdef";
    char line[360]; int p = 0;
    for (int i = 0; i < 32; i++) { line[p++] = hex[(hash[i] >> 4) & 0xF]; line[p++] = hex[hash[i] & 0xF]; }
    line[p++] = ' '; line[p++] = '|'; line[p++] = ' ';
    char sz[16]; fmt_u_a(sz, size_b);
    for (int i = 0; sz[i] && p < 340; i++) line[p++] = sz[i];
    line[p++] = ' '; line[p++] = '|'; line[p++] = ' ';
    for (int i = 0; src[i] && p < 358; i++) line[p++] = src[i] < 128 ? (char)src[i] : '?';
    line[p] = 0;
    man_line(line);
}

static void ensure_dirs(const wchar_t *path) {
    wchar_t tmp[260]; wcpy(tmp, path, 260);
    for (int i = 4; tmp[i]; i++) {
        if (tmp[i] == '\\') {
            tmp[i] = 0;
            F(iCreateDirectoryW, int(*)(const wchar_t *, void *))(tmp, 0);
            tmp[i] = '\\';
        }
    }
    F(iCreateDirectoryW, int(*)(const wchar_t *, void *))(tmp, 0);
}

static u16 rgb565(int r, int g, int b) { return (u16)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
static void fill_rr(int x, int y, int w, int h, int rad, int r, int g, int b) {
    u16 c = rgb565(r, g, b);
    for (int j = y; j < y + h; j++) {
        if (j < 0 || j >= SCR_H) continue;
        for (int i = x; i < x + w; i++) {
            if (i < 0 || i >= SCR_W) continue;
            int dx = i < x + rad ? (x + rad - i) : (i >= x + w - rad ? (i - (x + w - rad - 1)) : 0);
            int dy = j < y + rad ? (y + rad - j) : (j >= y + h - rad ? (j - (y + h - rad - 1)) : 0);
            if (dx * dx + dy * dy <= rad * rad) g_dib[j * SCR_W + i] = c;
        }
    }
}
static void draw_txt(H dc, H fnt, int x, int y, int w, int h, const wchar_t *s, U bgr, U fmt) {
    RECT rc; rc.left = x; rc.top = y; rc.right = x + w; rc.bottom = y + h;
    F(iSelectObject, H(*)(H, H))(dc, fnt); F(iSetTextColor, U(*)(H, U))(dc, bgr);
    F(iDrawTextW, int(*)(H, const wchar_t *, int, RECT *, U))(dc, s, -1, &rc, fmt | 0x800u);
}
static H make_font(int h, int w) {
    LOGFONTW lf; memset(&lf, 0, sizeof(lf));
    lf.height = -h; lf.weight = w; lf.quality = 4; wcpy(lf.face, u"Tahoma", 32);
    return F(iCreateFontIndirectW, H(*)(const LOGFONTW *))(&lf);
}

static void paint_now(void) {
    u16 bg = rgb565(10, 14, 24);
    for (int i = 0; i < SCR_W * SCR_H; i++) g_dib[i] = bg;

    fill_rr(28, 22, 744, 174, 18, 20, 26, 40);
    fill_rr(28, 212, 744, 80, 16, 18, 24, 36);
    fill_rr(28, 310, 360, 80, 16, 37, 99, 235);
    fill_rr(412, 310, 360, 80, 16, 52, 62, 82);
    fill_rr(28, 408, 744, 50, 14, 20, 26, 38);

    F(iSetBkMode, int(*)(H, int))(g_memdc, 1);
    draw_txt(g_memdc, g_fnt_big, 52, 36, 696, 34, u"MediaNav Phase 0 Read-Only Backup (v1.0)", 0x00FFFFFFu, 0x24);
    draw_txt(g_memdc, g_fnt_sm, 52, 78, 696, 82,
        u"Reads ONLY from internal storage -> saves to \\MD\\MEDIANAV_BACKUP\\ + SHA-256 manifest.\n"
        u"Backs up: \\Storage Card\\System\\, device.nng, NK/NB/NA.BIN, \\Storage Card2\\,\n"
        u"and \\Storage Card4\\NNG\\ (SYS.TXT, checksum, LICENSE, SYNCTOOL, UX).\n"
        u"Makes ZERO changes to the head unit.",
        0x00CBD5E1u, 0x04);

    wchar_t fr[80]; wcpy(fr, u"USB (\\MD\\) Free: ", 80);
    wchar_t fn[12]; fmt_u_w(fn, g_usb_free_mb); wcat(fr, fn, 80); wcat(fr, u" MB", 80);
    draw_txt(g_memdc, g_fnt_sm, 52, 164, 696, 22, fr, g_usb_free_mb >= MIN_USB_FREE_MB ? 0x0099D334u : 0x0024BFFBu, 0x24);

    draw_txt(g_memdc, g_fnt_mid, 52, 212, 696, 80, g_cur, 0x00FFFFFFu, 0x24);
    draw_txt(g_memdc, g_fnt_mid, 28,  310, 360, 80, u"START BACKUP + SHA-256\n(Read-Only to USB)", 0x00FFFFFFu, 0x05);
    draw_txt(g_memdc, g_fnt_mid, 412, 310, 360, 80, u"EXIT", 0x00FFFFFFu, 0x25);
    draw_txt(g_memdc, g_fnt_sm, 44, 408, 712, 50, g_status, g_err_cnt ? 0x0024BFFBu : 0x0099D334u, 0x24);

    H dc = F(iGetDC, H(*)(H))(g_hwnd);
    if (dc) {
        F(iBitBlt, int(*)(H, int, int, int, int, H, int, int, U))(dc, 0, 0, SCR_W, SCR_H, g_memdc, 0, 0, 0x00CC0020u);
        F(iReleaseDC, int(*)(H, H))(g_hwnd, dc);
    }
}

static void backup_file(const wchar_t *src, const wchar_t *dst) {
    const wchar_t *bn = base_name(src);
    wcpy(g_cur, u"Backing up: ", 112); wcat(g_cur, bn, 112);
    paint_now();

    H in = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(src, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (in == (H)-1) {
        g_err_cnt++;
        char m[300]; int p = 0; const char *pfx = "ERR_OPEN | ";
        while (pfx[p]) { m[p] = pfx[p]; p++; }
        for (int i = 0; src[i] && p < 296; i++) m[p++] = src[i] < 128 ? (char)src[i] : '?';
        m[p] = 0; man_line(m);
        return;
    }
    U src_sz = F(iGetFileSize, U(*)(H, U *))(in, 0);
    if (src_sz == 0xFFFFFFFFu) src_sz = 0;

    /* Ensure parent directory exists on USB */
    wchar_t parent[260]; wcpy(parent, dst, 260);
    for (int i = wlen(parent) - 1; i >= 0; i--) { if (parent[i] == '\\') { parent[i] = 0; break; } }
    ensure_dirs(parent);

    H out = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(dst, 0x40000000u, 0, 0, 2, 0x80, 0);
    if (out == (H)-1) {
        F(iCloseHandle, int(*)(H))(in);
        g_err_cnt++;
        man_line("ERR_CREATE_DST");
        return;
    }

    SHA256_CTX sctx; sha256_init(&sctx);
    U total = 0, got = 0, wr = 0, last_mb = 0;
    while (F(iReadFile, int(*)(H, void *, U, U *, void *))(in, g_buf, sizeof(g_buf), &got, 0) && got > 0) {
        if (!F(iWriteFile, int(*)(H, const void *, U, U *, void *))(out, g_buf, got, &wr, 0) || wr != got) {
            F(iCloseHandle, int(*)(H))(in); F(iCloseHandle, int(*)(H))(out);
            g_err_cnt++;
            man_line("ERR_WRITE_DST");
            return;
        }
        sha256_update(&sctx, g_buf, got);
        total += got;
        if (src_sz >= (2u * 1024u * 1024u) && (total >> 20) != last_mb) {
            last_mb = total >> 20;
            wchar_t n[12];
            wcpy(g_cur, u"Backing up: ", 112); wcat(g_cur, bn, 112);
            wcat(g_cur, u" (", 112); fmt_u_w(n, last_mb); wcat(g_cur, n, 112);
            wcat(g_cur, u"/", 112); fmt_u_w(n, (src_sz + 1048575u) >> 20); wcat(g_cur, n, 112);
            wcat(g_cur, u" MB)", 112);
            paint_now();
        }
    }
    F(iCloseHandle, int(*)(H))(in);
    F(iCloseHandle, int(*)(H))(out);

    u8 hash[32]; sha256_final(&sctx, hash);
    if (src_sz > 0 && total != src_sz) {
        g_err_cnt++;
        man_line("ERR_SIZE_MISMATCH");
    } else {
        man_entry(hash, total, src);
        g_kb_ok += (total + 1023u) >> 10;
        g_ok_cnt++;
    }
}

static void backup_dir(const wchar_t *src_dir, const wchar_t *dst_dir, int depth) {
    if (depth > 5) return;
    ensure_dirs(dst_dir);
    wchar_t pat[260]; wcpy(pat, src_dir, 260); wcat(pat, u"\\*.*", 260);
    WIN32_FIND_DATAW fd; memset(&fd, 0, sizeof(fd));
    H h = F(iFindFirstFileW, H(*)(const wchar_t *, WIN32_FIND_DATAW *))(pat, &fd);
    if (h == (H)-1) return;
    do {
        if (fd.name[0] == '.') continue;
        wchar_t sp[260], dp[260];
        wcpy(sp, src_dir, 260); wcat(sp, u"\\", 260); wcat(sp, fd.name, 260);
        wcpy(dp, dst_dir, 260); wcat(dp, u"\\", 260); wcat(dp, fd.name, 260);
        if (fd.attr & 0x10u) backup_dir(sp, dp, depth + 1);
        else backup_file(sp, dp);
    } while (F(iFindNextFileW, int(*)(H, WIN32_FIND_DATAW *))(h, &fd));
    F(iFindClose, int(*)(H))(h);
}

static void check_free(void) {
    U64 avail = 0, total = 0, freeb = 0;
    if (F(iGetDiskFreeSpaceExW, int(*)(const wchar_t *, U64 *, U64 *, U64 *))(u"\\MD\\", &avail, &total, &freeb))
        g_usb_free_mb = (U)(avail >> 20);
    else g_usb_free_mb = 0;
}

static void run_backup(void) {
    check_free();
    if (g_usb_free_mb < MIN_USB_FREE_MB) {
        g_err_cnt = 1;
        wcpy(g_status, u"ERROR: Need >= 256 MB free on USB (\\MD\\)!", 112);
        paint_now(); return;
    }
    ensure_dirs(u"\\MD\\MEDIANAV_BACKUP");
    g_man = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\MEDIANAV_BACKUP\\BACKUP_MANIFEST.TXT", 0x40000000u, 0, 0, 2, 0x80, 0
    );
    man_line("=== MEDIANAV LAN5200WR2 PRE-INSTALL BACKUP MANIFEST (SHA-256) ===");
    man_line("SHA256 | SIZE_BYTES | SOURCE_PATH");

    g_ok_cnt = 0; g_err_cnt = 0; g_kb_ok = 0;
    backup_file(u"\\Storage Card\\device.nng",   u"\\MD\\MEDIANAV_BACKUP\\StorageCard\\device.nng");
    backup_file(u"\\Storage Card\\NK.BIN",       u"\\MD\\MEDIANAV_BACKUP\\StorageCard\\NK.BIN");
    backup_file(u"\\Storage Card\\NB.BIN",       u"\\MD\\MEDIANAV_BACKUP\\StorageCard\\NB.BIN");
    backup_file(u"\\Storage Card\\NA.BIN",       u"\\MD\\MEDIANAV_BACKUP\\StorageCard\\NA.BIN");
    backup_dir (u"\\Storage Card\\System",       u"\\MD\\MEDIANAV_BACKUP\\StorageCard\\System", 0);
    backup_dir (u"\\Storage Card2",              u"\\MD\\MEDIANAV_BACKUP\\StorageCard2", 0);
    backup_file(u"\\Storage Card4\\NNG\\SYS.TXT", u"\\MD\\MEDIANAV_BACKUP\\StorageCard4\\NNG\\SYS.TXT");
    backup_file(u"\\Storage Card4\\NNG\\device_checksum.md5", u"\\MD\\MEDIANAV_BACKUP\\StorageCard4\\NNG\\device_checksum.md5");
    backup_dir (u"\\Storage Card4\\NNG\\LICENSE",  u"\\MD\\MEDIANAV_BACKUP\\StorageCard4\\NNG\\LICENSE", 0);
    backup_dir (u"\\Storage Card4\\NNG\\SYNCTOOL", u"\\MD\\MEDIANAV_BACKUP\\StorageCard4\\NNG\\SYNCTOOL", 0);
    backup_dir (u"\\Storage Card4\\NNG\\UX",       u"\\MD\\MEDIANAV_BACKUP\\StorageCard4\\NNG\\UX", 0);

    wchar_t n[12];
    wcpy(g_status, u"Done! ", 112);
    fmt_u_w(n, (U)g_ok_cnt); wcat(g_status, n, 112);
    wcat(g_status, u" files (", 112);
    fmt_u_w(n, g_kb_ok >> 10); wcat(g_status, n, 112);
    wcat(g_status, u" MB), ", 112);
    fmt_u_w(n, (U)g_err_cnt); wcat(g_status, n, 112);
    wcat(g_status, u" err. Manifest saved to USB.", 112);
    wcpy(g_cur, u"Backup saved to \\MD\\MEDIANAV_BACKUP\\ — keep a copy on your PC!", 112);

    char sum[128]; int p = 0;
    const char *pfx = "=== DONE files="; while (*pfx) sum[p++] = *pfx++;
    char tmp[16]; fmt_u_a(tmp, (U)g_ok_cnt); for (int i=0; tmp[i]; i++) sum[p++] = tmp[i];
    const char *m1 = " mb="; while (*m1) sum[p++] = *m1++;
    fmt_u_a(tmp, g_kb_ok >> 10); for (int i=0; tmp[i]; i++) sum[p++] = tmp[i];
    const char *m2 = " errors="; while (*m2) sum[p++] = *m2++;
    fmt_u_a(tmp, (U)g_err_cnt); for (int i=0; tmp[i]; i++) sum[p++] = tmp[i];
    const char *m3 = " ==="; while (*m3) sum[p++] = *m3++;
    sum[p] = 0;
    man_line(sum);
    if (g_man != (H)-1) { F(iCloseHandle, int(*)(H))(g_man); g_man = (H)-1; }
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
        if (y >= 310 && y < 390) {
            if (x >= 28 && x < 388) run_backup();
            else if (x >= 412 && x < 772) { g_running = 0; F(iPostQuitMessage, void(*)(int))(0); }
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
    g_man = (H)-1;
    check_free();
    wcpy(g_cur, u"Ready. Keep engine running & tap START BACKUP + SHA-256.", 112);
    wcpy(g_status, u"100% read-only on MediaNav. Saves files + hashes to \\MD\\MEDIANAV_BACKUP\\.", 112);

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
    wc.style = 3; wc.proc = (void *)wnd_proc; wc.inst = inst; wc.cls = u"KwidBackupV1";
    F(iRegisterClassW, int(*)(const WNDCLASSW *))(&wc);
    g_hwnd = F(iCreateWindowExW, H(*)(U, const wchar_t *, const wchar_t *, U, int, int, int, int, H, H, H, void *))(
        0, u"KwidBackupV1", u"KWID MediaNav Backup", 0x90000000u, 0, 0, SCR_W, SCR_H, 0, 0, inst, 0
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
