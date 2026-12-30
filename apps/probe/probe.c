/* PROBE.EXE v2.0 — Read-only Phase 0 reconnaissance tool for Renault Kwid MediaNav (LAN5200WR2, FW 9.1.3)
 * Makes ZERO writes to internal storage. Writes ONLY to USB:
 *   \MD\PROBE_LOG.TXT  — OS, CPU, RAM, partitions, recursive System/Card2/3/4/StartUp listings,
 *                        running processes (via toolhelp.dll), version/config text snippets, COM/DLLs, windows
 *   \MD\REG_DUMP.TXT   — Read-only export of HKLM\Init, Ident, Platform, SOFTWARE\{LG,LGE,Renault,Dacia,ULC},
 *                        Run, Shell Folders, StorageManager\Profiles, and Drivers\BuiltIn summary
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
    iMessageBoxW,
    iCreateFileW,
    iReadFile,
    iWriteFile,
    iCloseHandle,
    iGetSystemInfo,
    iGetVersionExW,
    iGlobalMemoryStatus,
    iGetSystemMetrics,
    iGetDiskFreeSpaceExW,
    iEnumWindows,
    iGetWindowTextW,
    iGetClassNameW,
    iIsWindowVisible,
    iGetWindowRect,
    iFindFirstFileW,
    iFindNextFileW,
    iFindClose,
    iGetLastError,
    iLoadLibraryW,
    iFreeLibrary,
    iGetProcAddressW,
    iRegOpenKeyExW,
    iRegEnumValueW,
    iRegEnumKeyExW,
    iRegCloseKey,
};

#define F(i, T) ((T)IAT[i])

#define HKEY_LOCAL_MACHINE ((H)0x80000002u)
#define KEY_READ           0u /* WinCE 6.0 ignores/requires samDesired=0 */

typedef struct {
    u16 arch, reserved;
    U page_size;
    void *min_addr, *max_addr;
    U active_mask, num_cpus, cpu_type, alloc_gran;
    u16 cpu_level, cpu_rev;
} SYSINFO;

typedef struct {
    U size, major, minor, build, platform;
    wchar_t csd[128];
} OSVERSIONINFOW;

typedef struct {
    U length, mem_load, total_phys, avail_phys, total_page, avail_page, total_virt, avail_virt;
} MEMSTAT;

typedef struct { int left, top, right, bottom; } RECT;
typedef struct { U lo, hi; } FT;

typedef struct {
    U attrs;
    FT ft_create, ft_access, ft_write;
    U size_high, size_low, oid;
    wchar_t name[260];
} WIN32_FIND_DATAW;

/* WinCE 6.0 PROCESSENTRY32 includes two trailing DWORDs: th32MemoryBase, th32AccessKey */
typedef struct {
    U dwSize, cntUsage, th32ProcessID, th32DefaultHeapID, th32ModuleID;
    U cntThreads, th32ParentProcessID;
    int pcPriClassBase;
    U dwFlags;
    wchar_t szExeFile[260];
    U th32MemoryBase, th32AccessKey;
} PROCESSENTRY32W;

/* WinCE 6.0 MODULEENTRY32W */
typedef struct {
    U dwSize, th32ModuleID, th32ProcessID, GlblcntUsage, ProccntUsage;
    u8 *modBaseAddr;
    U modBaseSize;
    H hModule;
    wchar_t szModule[256];
    wchar_t szExePath[260];
} MODULEENTRY32W;

void *memset(void *d, int c, U n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, U n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }

static int wlen(const wchar_t *s) { int i = 0; while (s[i]) i++; return i; }
static void wcpy(wchar_t *d, const wchar_t *s, int m) { int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0; }
static void wcat(wchar_t *d, const wchar_t *s, int m) {
    int l = wlen(d), i = 0;
    while (s[i] && l + i < m - 1) { d[l + i] = s[i]; i++; }
    d[l + i] = 0;
}
static int ends_with_i(const wchar_t *s, const wchar_t *sfx) {
    int ls = wlen(s), lx = wlen(sfx);
    if (ls < lx) return 0;
    s += (ls - lx);
    for (int i = 0; i < lx; i++) {
        wchar_t a = (s[i] >= 'A' && s[i] <= 'Z') ? (s[i] + 32) : s[i];
        wchar_t b = (sfx[i] >= 'A' && sfx[i] <= 'Z') ? (sfx[i] + 32) : sfx[i];
        if (a != b) return 0;
    }
    return 1;
}

/* Buffered ASCII log writer */
static H g_log;
static char g_buf[1024];
static U g_pos;
static int g_dir_entries = 0;
static int g_reg_entries = 0;
static int g_win_count = 0;

static void log_flush(void) {
    if (g_log != (H)-1 && g_pos > 0) {
        U w = 0;
        F(iWriteFile, int(*)(H, const void *, U, U *, void *))(g_log, g_buf, g_pos, &w, 0);
        g_pos = 0;
    }
}
static void log_ch(char c) { if (g_pos >= sizeof(g_buf)) log_flush(); g_buf[g_pos++] = c; }
static void log_s(const char *s) { while (*s) log_ch(*s++); }
static void log_w(const wchar_t *s) {
    while (*s) {
        wchar_t ch = *s++;
        log_ch((ch >= 32 && ch < 127) ? (char)ch : '?');
    }
}
static void log_u(U v) {
    char tmp[12]; int i = 0;
    if (v == 0) { log_ch('0'); return; }
    while (v > 0) { tmp[i++] = (char)('0' + (v % 10)); v /= 10; }
    while (i > 0) log_ch(tmp[--i]);
}
static void log_i(int v) { if (v < 0) { log_ch('-'); log_u((U)(-v)); } else log_u((U)v); }
static void log_x(U v) {
    static const char hex[] = "0123456789ABCDEF";
    log_s("0x");
    for (int i = 28; i >= 0; i -= 4) log_ch(hex[(v >> i) & 0xF]);
}
static void log_hex_bytes(const u8 *p, U n) {
    static const char hex[] = "0123456789ABCDEF";
    U lim = n > 64 ? 64 : n;
    for (U i = 0; i < lim; i++) {
        log_ch(hex[(p[i] >> 4) & 0xF]);
        log_ch(hex[p[i] & 0xF]);
        if (i + 1 < lim) log_ch(' ');
    }
    if (n > 64) log_s(" ...");
}
static void log_mb(U64 bytes) { log_u((U)(bytes >> 20)); log_s(" MB"); }
static void log_nl(void) { log_ch('\r'); log_ch('\n'); }
static void log_indent(int n) { for (int i = 0; i < n; i++) { log_ch(' '); log_ch(' '); } }

static int enum_win_cb(H hwnd, int lparam) {
    (void)lparam;
    wchar_t cls[128], txt[128];
    cls[0] = 0; txt[0] = 0;
    F(iGetClassNameW, int(*)(H, wchar_t *, int))(hwnd, cls, 127);
    F(iGetWindowTextW, int(*)(H, wchar_t *, int))(hwnd, txt, 127);
    int vis = F(iIsWindowVisible, int(*)(H))(hwnd);
    RECT r; memset(&r, 0, sizeof(r));
    F(iGetWindowRect, int(*)(H, RECT *))(hwnd, &r);
    log_s("  hwnd="); log_x((U)hwnd);
    log_s(" vis="); log_u((U)(vis ? 1 : 0));
    log_s(" rect=["); log_i(r.left); log_ch(','); log_i(r.top);
    log_ch(','); log_i(r.right); log_ch(','); log_i(r.bottom);
    log_s("] cls=\""); log_w(cls);
    log_s("\" txt=\""); log_w(txt); log_ch('"'); log_nl();
    g_win_count++;
    return 1;
}

static void dump_disk(const wchar_t *path, const char *label) {
    U64 avail = 0, total = 0, freeb = 0;
    int ok = F(iGetDiskFreeSpaceExW, int(*)(const wchar_t *, U64 *, U64 *, U64 *))(path, &avail, &total, &freeb);
    log_s("  "); log_s(label); log_s(": ");
    if (ok) { log_s("total="); log_mb(total); log_s(" free="); log_mb(avail); }
    else { log_s("ERR="); log_u(F(iGetLastError, U(*)(void))()); }
    log_nl();
}

static void list_dir_flat(const wchar_t *pattern, const char *label) {
    WIN32_FIND_DATAW fd;
    log_s("--- DIR "); log_s(label); log_s(" ---"); log_nl();
    H fh = F(iFindFirstFileW, H(*)(const wchar_t *, WIN32_FIND_DATAW *))(pattern, &fd);
    if (fh == (H)-1) { log_s("  ERR="); log_u(F(iGetLastError, U(*)(void))()); log_nl(); return; }
    do {
        log_s((fd.attrs & 0x10) ? "  [D] " : "  [F] ");
        log_w(fd.name);
        if (!(fd.attrs & 0x10)) { log_s(" ("); log_u(fd.size_low); log_s(" B)"); }
        log_nl();
    } while (F(iFindNextFileW, int(*)(H, WIN32_FIND_DATAW *))(fh, &fd));
    F(iFindClose, int(*)(H))(fh);
}

static void list_dir_rec(const wchar_t *dir, int depth, int max_depth) {
    if (depth > max_depth || g_dir_entries > 1200) return;
    wchar_t pat[260]; wcpy(pat, dir, 260); wcat(pat, u"\\*.*", 260);
    WIN32_FIND_DATAW fd;
    H fh = F(iFindFirstFileW, H(*)(const wchar_t *, WIN32_FIND_DATAW *))(pat, &fd);
    if (fh == (H)-1) {
        if (depth == 0) { log_indent(depth + 1); log_s("ERR="); log_u(F(iGetLastError, U(*)(void))()); log_nl(); }
        return;
    }
    do {
        if (fd.name[0] == '.') continue;
        if (++g_dir_entries > 1200) { log_indent(depth + 1); log_s("... (truncated at 1200 entries)"); log_nl(); break; }
        log_indent(depth + 1);
        log_s((fd.attrs & 0x10) ? "[D] " : "[F] ");
        log_w(fd.name);
        if (!(fd.attrs & 0x10)) { log_s(" ("); log_u(fd.size_low); log_s(" B)"); }
        log_nl();
        if ((fd.attrs & 0x10) && depth < max_depth) {
            wchar_t sub[260]; wcpy(sub, dir, 260); wcat(sub, u"\\", 260); wcat(sub, fd.name, 260);
            list_dir_rec(sub, depth + 1, max_depth);
        }
    } while (F(iFindNextFileW, int(*)(H, WIN32_FIND_DATAW *))(fh, &fd));
    F(iFindClose, int(*)(H))(fh);
}

static void dump_text_file(const wchar_t *path, const char *label) {
    log_s("--- FILE "); log_s(label); log_s(" ---"); log_nl();
    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(path, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (f == (H)-1) { log_s("  MISSING (err="); log_u(F(iGetLastError, U(*)(void))()); log_ch(')'); log_nl(); return; }
    u8 buf[1024]; U got = 0;
    if (F(iReadFile, int(*)(H, void *, U, U *, void *))(f, buf, sizeof(buf) - 1, &got, 0) && got > 0) {
        log_s("  ("); log_u(got); log_s(" B read): ");
        /* Handle UTF-16LE BOM transparently */
        if (got >= 2 && buf[0] == 0xFF && buf[1] == 0xFE) {
            for (U i = 2; i + 1 < got; i += 2) {
                char c = (buf[i] >= 32 && buf[i] < 127) ? (char)buf[i] : (buf[i] == '\n' ? '|' : ' ');
                log_ch(c);
            }
        } else {
            for (U i = 0; i < got; i++) {
                char c = (buf[i] >= 32 && buf[i] < 127) ? (char)buf[i] : (buf[i] == '\n' ? '|' : (buf[i] == '\r' ? 0 : '.'));
                if (c) log_ch(c);
            }
        }
        log_nl();
    } else {
        log_s("  (empty)"); log_nl();
    }
    F(iCloseHandle, int(*)(H))(f);
}

static void dump_system_configs(const wchar_t *dir) {
    wchar_t pat[260]; wcpy(pat, dir, 260); wcat(pat, u"\\*.*", 260);
    WIN32_FIND_DATAW fd;
    H fh = F(iFindFirstFileW, H(*)(const wchar_t *, WIN32_FIND_DATAW *))(pat, &fd);
    if (fh == (H)-1) return;
    do {
        if ((fd.attrs & 0x10) || fd.name[0] == '.' || fd.size_low > 8192u) continue;
        if (ends_with_i(fd.name, u".txt") || ends_with_i(fd.name, u".ini") ||
            ends_with_i(fd.name, u".cfg") || ends_with_i(fd.name, u".xml") ||
            ends_with_i(fd.name, u".md5")) {
            wchar_t full[260]; wcpy(full, dir, 260); wcat(full, u"\\", 260); wcat(full, fd.name, 260);
            char lbl[128]; int i = 0;
            for (; full[i] && i < 126; i++) lbl[i] = full[i] < 128 ? (char)full[i] : '?';
            lbl[i] = 0;
            dump_text_file(full, lbl);
        }
    } while (F(iFindNextFileW, int(*)(H, WIN32_FIND_DATAW *))(fh, &fd));
    F(iFindClose, int(*)(H))(fh);
}

/* Safely enumerate running processes using toolhelp.dll loaded dynamically */
static void dump_processes(void) {
    log_s("--- RUNNING PROCESSES (toolhelp.dll) ---"); log_nl();
    H th = F(iLoadLibraryW, H(*)(const wchar_t *))(u"toolhelp.dll");
    if (!th) { log_s("  toolhelp.dll load failed err="); log_u(F(iGetLastError, U(*)(void))()); log_nl(); return; }

    H (*fn_snap)(U, U) = F(iGetProcAddressW, void *(*)(H, const wchar_t *))(th, u"CreateToolhelp32Snapshot");
    int (*fn_pfirst)(H, PROCESSENTRY32W *) = F(iGetProcAddressW, void *(*)(H, const wchar_t *))(th, u"Process32First");
    int (*fn_pnext)(H, PROCESSENTRY32W *) = F(iGetProcAddressW, void *(*)(H, const wchar_t *))(th, u"Process32Next");
    int (*fn_mfirst)(H, MODULEENTRY32W *) = F(iGetProcAddressW, void *(*)(H, const wchar_t *))(th, u"Module32First");
    int (*fn_close)(H) = F(iGetProcAddressW, void *(*)(H, const wchar_t *))(th, u"CloseToolhelp32Snapshot");

    if (!fn_snap || !fn_pfirst || !fn_pnext) {
        log_s("  toolhelp symbols missing"); log_nl();
        F(iFreeLibrary, int(*)(H))(th);
        return;
    }

    /* TH32CS_SNAPPROCESS (0x2) | TH32CS_SNAPNOHEAPS (0x40000000) saves RAM on WinCE */
    H snap = fn_snap(0x40000002u, 0);
    if (snap == (H)-1) {
        log_s("  snapshot err="); log_u(F(iGetLastError, U(*)(void))()); log_nl();
        F(iFreeLibrary, int(*)(H))(th);
        return;
    }

    PROCESSENTRY32W pe; memset(&pe, 0, sizeof(pe)); pe.dwSize = sizeof(pe);
    int cnt = 0;
    if (fn_pfirst(snap, &pe)) {
        do {
            cnt++;
            log_s("  pid="); log_x(pe.th32ProcessID);
            log_s(" thr="); log_u(pe.cntThreads);
            log_s(" pri="); log_i(pe.pcPriClassBase);
            log_s(" exe=\""); log_w(pe.szExeFile); log_ch('"');
            /* Try to resolve full path of main module */
            if (fn_mfirst) {
                H ms = fn_snap(0x00000008u /* TH32CS_SNAPMODULE */, pe.th32ProcessID);
                if (ms != (H)-1) {
                    MODULEENTRY32W me; memset(&me, 0, sizeof(me)); me.dwSize = sizeof(me);
                    if (fn_mfirst(ms, &me)) {
                        log_s(" path=\""); log_w(me.szExePath); log_ch('"');
                    }
                    if (fn_close) fn_close(ms); else F(iCloseHandle, int(*)(H))(ms);
                }
            }
            log_nl();
            pe.dwSize = sizeof(pe);
        } while (fn_pnext(snap, &pe) && cnt < 80);
    }
    log_s("Total processes: "); log_i(cnt); log_nl();
    if (fn_close) fn_close(snap); else F(iCloseHandle, int(*)(H))(snap);
    F(iFreeLibrary, int(*)(H))(th);
}

static void check_com_ports(void) {
    log_s("--- COM PORTS (probe open read-only) ---"); log_nl();
    wchar_t name[16]; name[0] = 'C'; name[1] = 'O'; name[2] = 'M'; name[4] = ':'; name[5] = 0;
    for (int i = 0; i <= 9; i++) {
        name[3] = (wchar_t)('0' + i);
        H h = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(name, 0x80000000u, 0, 0, 3, 0, 0);
        if (h != (H)-1) { log_s("  COM"); log_u((U)i); log_s(": PRESENT & OPENABLE"); log_nl(); F(iCloseHandle, int(*)(H))(h); }
        else {
            U err = F(iGetLastError, U(*)(void))();
            if (err == 5 || err == 32 || err == 31) {
                log_s("  COM"); log_u((U)i); log_s(": EXISTS (err="); log_u(err); log_ch(')'); log_nl();
            }
        }
    }
}

static void probe_dll(const wchar_t *name, const char *label, const wchar_t *sym) {
    H mod = F(iLoadLibraryW, H(*)(const wchar_t *))(name);
    log_s("  "); log_s(label); log_s(": ");
    if (mod) {
        log_s("PRESENT");
        if (sym) {
            void *p = F(iGetProcAddressW, void *(*)(H, const wchar_t *))(mod, sym);
            log_s(p ? " (sym OK)" : " (sym missing)");
        }
        F(iFreeLibrary, int(*)(H))(mod);
    } else {
        log_s("MISSING (err="); log_u(F(iGetLastError, U(*)(void))()); log_ch(')');
    }
    log_nl();
}

static void check_media_dlls(void) {
    log_s("--- MEDIA / DIRECTSHOW / CODEC PROBE ---"); log_nl();
    probe_dll(u"quartz.dll",       "quartz.dll (DirectShow)", u"DllGetClassObject");
    probe_dll(u"ddraw.dll",        "ddraw.dll (DirectDraw)",  u"DirectDrawCreate");
    probe_dll(u"ole32.dll",        "ole32.dll (COM)",         u"CoCreateInstance");
    probe_dll(u"wmadmod.dll",      "wmadmod.dll (WMA dec)",   0);
    probe_dll(u"wavedev2_i2s.dll", "wavedev2_i2s.dll",        0);
    probe_dll(u"wavedev2_i2s2.dll","wavedev2_i2s2.dll",       0);
    list_dir_flat(u"\\Windows\\*wave*", "\\Windows\\*wave*");
}

/* Read-only recursive registry dumper (writes to g_log pointing to \MD\REG_DUMP.TXT) */
static void dump_reg_key(const wchar_t *subkey, int depth, int max_depth, int builtin_filter) {
    if (depth > max_depth || g_reg_entries > 1200) return;
    H hk = 0;
    int rc = F(iRegOpenKeyExW, int(*)(H, const wchar_t *, U, U, H *))(HKEY_LOCAL_MACHINE, subkey, 0, KEY_READ, &hk);
    if (rc != 0 || !hk) {
        if (depth == 0) { log_s("[HKLM\\"); log_w(subkey); log_s("] (not present, rc="); log_u((U)rc); log_ch(')'); log_nl(); }
        return;
    }
    log_s("[HKLM\\"); log_w(subkey); log_ch(']'); log_nl();

    /* Enumerate values */
    for (U idx = 0; idx < 128 && g_reg_entries < 1200; idx++) {
        wchar_t vname[128]; U vlen = 127; U vtype = 0;
        u8 vdata[256]; U dlen = 255;
        memset(vdata, 0, sizeof(vdata));
        int er = F(iRegEnumValueW, int(*)(H, U, wchar_t *, U *, U *, U *, u8 *, U *))(
            hk, idx, vname, &vlen, 0, &vtype, vdata, &dlen
        );
        if (er != 0) break;
        if (builtin_filter && depth == 1) {
            /* Keep BuiltIn output concise: Dll, Order, Prefix, Index */
            if (!(vname[0] == 'D' && vname[1] == 'l') && !(vname[0] == 'O' && vname[1] == 'r') &&
                !(vname[0] == 'P' && vname[1] == 'r') && !(vname[0] == 'I' && vname[1] == 'n'))
                continue;
        }
        g_reg_entries++;
        log_s("  \""); log_w(vname); log_s("\" = ");
        if (vtype == 1 || vtype == 2) {
            log_s("REG_SZ:\""); log_w((const wchar_t *)vdata); log_ch('"');
        } else if (vtype == 4 && dlen >= 4) {
            U val = *(U *)vdata;
            log_s("DWORD:"); log_x(val); log_s(" ("); log_u(val); log_ch(')');
        } else if (vtype == 7) {
            log_s("MULTI_SZ:\"");
            const wchar_t *p = (const wchar_t *)vdata;
            const wchar_t *end = (const wchar_t *)(vdata + dlen);
            int first = 1;
            while (p < end && *p) {
                if (!first) log_s(" | ");
                log_w(p);
                while (p < end && *p) p++;
                p++;
                first = 0;
            }
            log_ch('"');
        } else {
            log_s("BIN("); log_u(vtype); log_s(","); log_u(dlen); log_s("):");
            log_hex_bytes(vdata, dlen);
        }
        log_nl();
    }

    /* Enumerate subkeys */
    if (depth < max_depth) {
        for (U idx = 0; idx < 128 && g_reg_entries < 1200; idx++) {
            wchar_t kname[128]; U klen = 127;
            int er = F(iRegEnumKeyExW, int(*)(H, U, wchar_t *, U *, U *, wchar_t *, U *, FT *))(
                hk, idx, kname, &klen, 0, 0, 0, 0
            );
            if (er != 0) break;
            wchar_t child[260]; wcpy(child, subkey, 260); wcat(child, u"\\", 260); wcat(child, kname, 260);
            dump_reg_key(child, depth + 1, max_depth, builtin_filter);
        }
    }
    F(iRegCloseKey, int(*)(H))(hk);
}

__attribute__((section(".text.entry")))
int entry(H inst, H prev, const wchar_t *cmd, int show) {
    (void)inst; (void)prev; (void)cmd; (void)show;
    memset(__bss_start, 0, (U)(__bss_end - __bss_start));

    /* ---- Part 1: \MD\PROBE_LOG.TXT ---- */
    g_log = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\PROBE_LOG.TXT", 0x40000000u, 0, 0, 2 /* CREATE_ALWAYS */, 0x80, 0
    );
    if (g_log == (H)-1) {
        F(iMessageBoxW, int(*)(H, const wchar_t *, const wchar_t *, U))(
            0, u"Failed to open \\MD\\PROBE_LOG.TXT", u"PROBE v2.0", 0x10u
        );
        return 1;
    }

    log_s("=== KWID MEDIANAV LAN5200WR2 PROBE v2.0 (PHASE 0 RECON) ==="); log_nl();

    OSVERSIONINFOW ov; memset(&ov, 0, sizeof(ov)); ov.size = sizeof(ov);
    if (F(iGetVersionExW, int(*)(OSVERSIONINFOW *))(&ov)) {
        log_s("OS: WinCE "); log_u(ov.major); log_ch('.'); log_u(ov.minor);
        log_s(" build "); log_u(ov.build); log_s(" plat="); log_u(ov.platform);
        log_s(" csd=\""); log_w(ov.csd); log_ch('"'); log_nl();
    }

    SYSINFO si; memset(&si, 0, sizeof(si));
    F(iGetSystemInfo, void(*)(SYSINFO *))(&si);
    log_s("CPU: arch="); log_u(si.arch); log_s(" type="); log_u(si.cpu_type);
    log_s(" cpus="); log_u(si.num_cpus); log_s(" level="); log_u(si.cpu_level);
    log_s(" rev="); log_u(si.cpu_rev); log_s(" page="); log_u(si.page_size); log_nl();

    MEMSTAT ms; memset(&ms, 0, sizeof(ms)); ms.length = sizeof(ms);
    F(iGlobalMemoryStatus, void(*)(MEMSTAT *))(&ms);
    log_s("RAM: total="); log_u(ms.total_phys / 1024u);
    log_s(" KB  avail="); log_u(ms.avail_phys / 1024u);
    log_s(" KB  load="); log_u(ms.mem_load); log_ch('%'); log_nl();

    int sw = F(iGetSystemMetrics, int(*)(int))(0);
    int sh = F(iGetSystemMetrics, int(*)(int))(1);
    log_s("SCREEN: "); log_i(sw); log_ch('x'); log_i(sh); log_nl();

    log_s("--- STORAGE ---"); log_nl();
    dump_disk(u"\\Storage Card",  "Storage Card");
    dump_disk(u"\\Storage Card2", "Storage Card2");
    dump_disk(u"\\Storage Card3", "Storage Card3");
    dump_disk(u"\\Storage Card4", "Storage Card4");
    dump_disk(u"\\MD",            "MD (USB)");

    dump_text_file(u"\\Storage Card\\System\\Version_Info.txt", "\\Storage Card\\System\\Version_Info.txt");
    dump_text_file(u"\\Storage Card4\\NNG\\SYS.TXT", "\\Storage Card4\\NNG\\SYS.TXT");
    dump_text_file(u"\\Storage Card4\\NNG\\device_checksum.md5", "\\Storage Card4\\NNG\\device_checksum.md5");
    dump_system_configs(u"\\Storage Card\\System");

    g_dir_entries = 0;
    log_s("--- TREE \\Storage Card (depth 1) ---"); log_nl();
    list_dir_rec(u"\\Storage Card", 0, 0);

    g_dir_entries = 0;
    log_s("--- TREE \\Storage Card\\System (recursive depth 2) ---"); log_nl();
    list_dir_rec(u"\\Storage Card\\System", 0, 2);

    g_dir_entries = 0;
    log_s("--- TREE \\Storage Card2 (recursive depth 2) ---"); log_nl();
    list_dir_rec(u"\\Storage Card2", 0, 2);

    g_dir_entries = 0;
    log_s("--- TREE \\Storage Card3 (recursive depth 2) ---"); log_nl();
    list_dir_rec(u"\\Storage Card3", 0, 2);

    g_dir_entries = 0;
    log_s("--- TREE \\Storage Card4 (recursive depth 2) ---"); log_nl();
    list_dir_rec(u"\\Storage Card4", 0, 2);

    g_dir_entries = 0;
    log_s("--- TREE \\Windows\\StartUp ---"); log_nl();
    list_dir_rec(u"\\Windows\\StartUp", 0, 1);

    dump_processes();
    check_com_ports();
    check_media_dlls();

    log_s("--- WINDOWS ---"); log_nl();
    g_win_count = 0;
    F(iEnumWindows, int(*)(int(*)(H, int), int))(enum_win_cb, 0);
    log_s("Total windows: "); log_i(g_win_count); log_nl();

    log_s("=== DONE PROBE v2.0 ==="); log_nl();
    log_flush();
    F(iCloseHandle, int(*)(H))(g_log);

    /* ---- Part 2: \MD\REG_DUMP.TXT (read-only registry snapshot) ---- */
    g_log = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\REG_DUMP.TXT", 0x40000000u, 0, 0, 2 /* CREATE_ALWAYS */, 0x80, 0
    );
    if (g_log != (H)-1) {
        g_reg_entries = 0;
        log_s("=== KWID MEDIANAV HKLM REGISTRY DUMP (READ-ONLY) ==="); log_nl();
        dump_reg_key(u"Init", 0, 1, 0);
        dump_reg_key(u"Ident", 0, 1, 0);
        dump_reg_key(u"Platform", 0, 1, 0);
        dump_reg_key(u"System\\Explorer\\Shell Folders", 0, 1, 0);
        dump_reg_key(u"System\\StorageManager\\Profiles", 0, 2, 0);
        dump_reg_key(u"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", 0, 1, 0);
        dump_reg_key(u"SOFTWARE\\LG", 0, 3, 0);
        dump_reg_key(u"SOFTWARE\\LGE", 0, 3, 0);
        dump_reg_key(u"SOFTWARE\\Renault", 0, 3, 0);
        dump_reg_key(u"SOFTWARE\\Dacia", 0, 3, 0);
        dump_reg_key(u"SOFTWARE\\ULC", 0, 3, 0);
        dump_reg_key(u"Drivers\\BuiltIn", 0, 1, 1);
        log_s("=== DONE REG DUMP (entries="); log_i(g_reg_entries); log_s(") ==="); log_nl();
        log_flush();
        F(iCloseHandle, int(*)(H))(g_log);
    }

    F(iMessageBoxW, int(*)(H, const wchar_t *, const wchar_t *, U))(
        0,
        u"Phase 0 Probe v2.0 complete!\n\nSaved to USB:\n  \\MD\\PROBE_LOG.TXT\n  \\MD\\REG_DUMP.TXT\n\nZERO changes were made to internal storage.",
        u"Kwid Phase 0 Probe",
        0x40u
    );
    return 0;
}
