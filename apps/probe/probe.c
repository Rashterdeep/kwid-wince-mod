/* Read-only system probe for Renault Kwid MediaNav Evolution (LAN5200WR2, WinCE 6 MIPS32).
 * Logs OS version, CPU info, RAM, screen size, disk free space, all visible/hidden windows
 * (crucial for detecting the reverse camera window so our UI never covers it), and GPS COM ports.
 * Makes ZERO changes to internal storage.
 *
 * Build:
 *   python3 tools/mkpe_mips.py dist/PROBE.EXE apps/probe/probe.c \
 *       MessageBoxW CreateFileW WriteFile CloseHandle GetSystemInfo GetVersionExW \
 *       GlobalMemoryStatus GetSystemMetrics GetDiskFreeSpaceExW EnumWindows \
 *       GetWindowTextW GetClassNameW IsWindowVisible GetWindowRect \
 *       FindFirstFileW FindNextFileW FindClose GetLastError
 */
typedef unsigned short wchar_t;
typedef unsigned int U;
typedef unsigned long long U64;
typedef void *H;

extern void *IAT[];
extern char __bss_start[], __bss_end[];

enum {
    iMessageBoxW,
    iCreateFileW,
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
};

#define F(i, T) ((T)IAT[i])

typedef struct {
    unsigned short arch;
    unsigned short reserved;
    U page_size;
    void *min_addr;
    void *max_addr;
    U active_mask;
    U num_cpus;
    U cpu_type;
    U alloc_gran;
    unsigned short cpu_level;
    unsigned short cpu_rev;
} SYSINFO;

typedef struct {
    U size;
    U major;
    U minor;
    U build;
    U platform;
    wchar_t csd[128];
} OSVERSIONINFOW;

typedef struct {
    U length;
    U mem_load;
    U total_phys;
    U avail_phys;
    U total_page;
    U avail_page;
    U total_virt;
    U avail_virt;
} MEMSTAT;

typedef struct {
    int left, top, right, bottom;
} RECT;

typedef struct {
    U attrs;
    U ft_create[2];
    U ft_access[2];
    U ft_write[2];
    U size_high;
    U size_low;
    U oid;
    wchar_t name[260];
} WIN32_FIND_DATAW;

void *memset(void *d, int c, U n) {
    unsigned char *p = (unsigned char *)d;
    while (n--) *p++ = (unsigned char)c;
    return d;
}

void *memcpy(void *d, const void *s, U n) {
    unsigned char *p = (unsigned char *)d;
    const unsigned char *q = (const unsigned char *)s;
    while (n--) *p++ = *q++;
    return d;
}

/* Tiny ASCII log writer */
static H g_log;
static char g_buf[512];
static U g_pos;

static void log_flush(void) {
    if (g_log != (H)-1 && g_pos > 0) {
        U w = 0;
        F(iWriteFile, int(*)(H, const void *, U, U *, void *))(g_log, g_buf, g_pos, &w, 0);
        g_pos = 0;
    }
}

static void log_ch(char c) {
    if (g_pos >= sizeof(g_buf)) log_flush();
    g_buf[g_pos++] = c;
}

static void log_s(const char *s) {
    while (*s) log_ch(*s++);
}

static void log_w(const wchar_t *s) {
    while (*s) {
        wchar_t ch = *s++;
        log_ch((ch >= 32 && ch < 127) ? (char)ch : '?');
    }
}

static void log_u(U v) {
    char tmp[12];
    int i = 0;
    if (v == 0) { log_ch('0'); return; }
    while (v > 0) {
        tmp[i++] = (char)('0' + (v % 10));
        v /= 10;
    }
    while (i > 0) log_ch(tmp[--i]);
}

static void log_i(int v) {
    if (v < 0) { log_ch('-'); log_u((U)(-v)); }
    else log_u((U)v);
}

static void log_x(U v) {
    static const char hex[] = "0123456789ABCDEF";
    log_s("0x");
    for (int i = 28; i >= 0; i -= 4) log_ch(hex[(v >> i) & 0xF]);
}

static void log_mb(U64 bytes) {
    /* Shift right by 20 for MiB (avoids 64-bit libcall) */
    U mb = (U)(bytes >> 20);
    log_u(mb);
    log_s(" MB");
}

static void log_nl(void) { log_ch('\r'); log_ch('\n'); }

static int g_win_count;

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
    log_s("\" txt=\""); log_w(txt); log_ch('"');
    log_nl();
    g_win_count++;
    return 1;
}

static void dump_disk(const wchar_t *path, const char *label) {
    U64 avail = 0, total = 0, freeb = 0;
    int ok = F(iGetDiskFreeSpaceExW, int(*)(const wchar_t *, U64 *, U64 *, U64 *))(
        path, &avail, &total, &freeb
    );
    log_s("  "); log_s(label); log_s(": ");
    if (ok) {
        log_s("total="); log_mb(total);
        log_s(" free="); log_mb(avail);
    } else {
        log_s("ERR="); log_u(F(iGetLastError, U(*)(void))());
    }
    log_nl();
}

static void list_dir(const wchar_t *pattern, const char *label) {
    WIN32_FIND_DATAW fd;
    log_s("--- DIR "); log_s(label); log_s(" ---"); log_nl();
    H fh = F(iFindFirstFileW, H(*)(const wchar_t *, WIN32_FIND_DATAW *))(pattern, &fd);
    if (fh == (H)-1) {
        log_s("  ERR="); log_u(F(iGetLastError, U(*)(void))()); log_nl();
        return;
    }
    do {
        log_s((fd.attrs & 0x10) ? "  [D] " : "  [F] ");
        log_w(fd.name);
        if (!(fd.attrs & 0x10)) {
            log_s(" ("); log_u(fd.size_low); log_s(" B)");
        }
        log_nl();
    } while (F(iFindNextFileW, int(*)(H, WIN32_FIND_DATAW *))(fh, &fd));
    F(iFindClose, int(*)(H))(fh);
}

static void check_com_ports(void) {
    log_s("--- COM PORTS (probe open read-only) ---"); log_nl();
    wchar_t name[16];
    name[0] = 'C'; name[1] = 'O'; name[2] = 'M'; name[4] = ':'; name[5] = 0;
    for (int i = 0; i <= 9; i++) {
        name[3] = (wchar_t)('0' + i);
        H h = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
            name, 0x80000000u /* GENERIC_READ */, 0, 0, 3 /* OPEN_EXISTING */, 0, 0
        );
        if (h != (H)-1) {
            log_s("  COM"); log_u((U)i); log_s(": PRESENT & OPENABLE"); log_nl();
            F(iCloseHandle, int(*)(H))(h);
        } else {
            U err = F(iGetLastError, U(*)(void))();
            /* ERROR_ACCESS_DENIED (5) or ERROR_SHARING_VIOLATION (32) means port exists and is in use */
            if (err == 5 || err == 32 || err == 31) {
                log_s("  COM"); log_u((U)i); log_s(": EXISTS (err="); log_u(err); log_s(")"); log_nl();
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
    probe_dll(u"quartz.dll",    "quartz.dll (DirectShow)", u"DllGetClassObject");
    probe_dll(u"ddraw.dll",     "ddraw.dll (DirectDraw)",  u"DirectDrawCreate");
    probe_dll(u"ole32.dll",     "ole32.dll (COM)",         u"CoCreateInstance");
    probe_dll(u"msacm32.dll",   "msacm32.dll (ACM)",       0);
    probe_dll(u"wmvcore.dll",   "wmvcore.dll (WMV)",       0);
    probe_dll(u"wmadmod.dll",   "wmadmod.dll (WMA dec)",   0);
    probe_dll(u"wmvdmod.dll",   "wmvdmod.dll (WMV dec)",   0);
    probe_dll(u"mp4sdmod.dll",  "mp4sdmod.dll (MPEG4)",    0);
    probe_dll(u"wavedev2_i2s.dll",  "wavedev2_i2s.dll",    0);
    probe_dll(u"wavedev2_i2s2.dll", "wavedev2_i2s2.dll",   0);
    list_dir(u"\\Windows\\*quartz*", "\\Windows\\*quartz*");
    list_dir(u"\\Windows\\*mp*",     "\\Windows\\*mp*");
    list_dir(u"\\Windows\\*wave*",   "\\Windows\\*wave*");
    list_dir(u"\\Windows\\*vid*",    "\\Windows\\*vid*");
}

__attribute__((section(".text.entry")))
int entry(H inst, H prev, const wchar_t *cmd, int show) {
    (void)inst; (void)prev; (void)cmd; (void)show;
    memset(__bss_start, 0, (U)(__bss_end - __bss_start));

    g_log = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        u"\\MD\\PROBE_LOG.TXT", 0x40000000u, 0, 0, 2 /* CREATE_ALWAYS */, 0x80, 0
    );
    if (g_log == (H)-1) {
        F(iMessageBoxW, int(*)(H, const wchar_t *, const wchar_t *, U))(
            0, u"Failed to open \\MD\\PROBE_LOG.TXT", u"PROBE", 0x10u
        );
        return 1;
    }

    log_s("=== KWID MEDIANAV LAN5200WR2 PROBE ==="); log_nl();

    OSVERSIONINFOW ov; memset(&ov, 0, sizeof(ov)); ov.size = sizeof(ov);
    if (F(iGetVersionExW, int(*)(OSVERSIONINFOW *))(&ov)) {
        log_s("OS: WinCE "); log_u(ov.major); log_ch('.'); log_u(ov.minor);
        log_s(" build "); log_u(ov.build); log_s(" plat="); log_u(ov.platform);
        log_s(" csd=\""); log_w(ov.csd); log_ch('"'); log_nl();
    }

    SYSINFO si; memset(&si, 0, sizeof(si));
    F(iGetSystemInfo, void(*)(SYSINFO *))(&si);
    log_s("CPU: arch="); log_u(si.arch);
    log_s(" type="); log_u(si.cpu_type);
    log_s(" cpus="); log_u(si.num_cpus);
    log_s(" level="); log_u(si.cpu_level);
    log_s(" rev="); log_u(si.cpu_rev);
    log_s(" page="); log_u(si.page_size); log_nl();

    MEMSTAT ms; memset(&ms, 0, sizeof(ms)); ms.length = sizeof(ms);
    F(iGlobalMemoryStatus, void(*)(MEMSTAT *))(&ms);
    log_s("RAM: total="); log_u(ms.total_phys / 1024u);
    log_s(" KB  avail="); log_u(ms.avail_phys / 1024u);
    log_s(" KB  load="); log_u(ms.mem_load); log_ch('%'); log_nl();

    int sw = F(iGetSystemMetrics, int(*)(int))(0);
    int sh = F(iGetSystemMetrics, int(*)(int))(1);
    log_s("SCREEN: "); log_i(sw); log_ch('x'); log_i(sh); log_nl();

    log_s("--- STORAGE ---"); log_nl();
    dump_disk(u"\\Storage Card", "Storage Card");
    dump_disk(u"\\Storage Card2", "Storage Card2");
    dump_disk(u"\\Storage Card3", "Storage Card3");
    dump_disk(u"\\Storage Card4", "Storage Card4");
    dump_disk(u"\\MD", "MD (USB)");

    list_dir(u"\\Storage Card\\*", "\\Storage Card");
    list_dir(u"\\Storage Card\\System\\*", "\\Storage Card\\System");
    list_dir(u"\\Storage Card4\\*", "\\Storage Card4");
    list_dir(u"\\Storage Card4\\NNG\\*", "\\Storage Card4\\NNG");

    check_com_ports();
    check_media_dlls();

    log_s("--- WINDOWS ---"); log_nl();
    g_win_count = 0;
    F(iEnumWindows, int(*)(int(*)(H, int), int))(enum_win_cb, 0);
    log_s("Total windows: "); log_i(g_win_count); log_nl();

    log_s("=== DONE ==="); log_nl();
    log_flush();
    F(iCloseHandle, int(*)(H))(g_log);

    F(iMessageBoxW, int(*)(H, const wchar_t *, const wchar_t *, U))(
        0,
        u"Probe complete!\n\nLog saved to \\MD\\PROBE_LOG.TXT\nUnplug USB and send that file back.",
        u"Kwid WinCE Probe",
        0x40u
    );
    return 0;
}
