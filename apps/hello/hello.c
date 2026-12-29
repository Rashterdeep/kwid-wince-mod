/* Minimal harmless WinCE 6 MIPS32 test program for Renault Kwid MediaNav (LAN5200WR2).
 * Does ZERO modifications to internal storage. Writes \MD\HELLO_LOG.TXT and pops a MessageBox.
 *
 * Build:
 *   python3 tools/mkpe_mips.py dist/HELLO.EXE apps/hello/hello.c \
 *       MessageBoxW CreateFileW WriteFile CloseHandle
 */
typedef unsigned short wchar_t;
typedef unsigned int U;
typedef void *H;

extern void *IAT[];
extern char __bss_start[], __bss_end[];

enum {
    iMessageBoxW,
    iCreateFileW,
    iWriteFile,
    iCloseHandle,
};

#define F(i, T) ((T)IAT[i])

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

__attribute__((section(".text.entry")))
int entry(H inst, H prev, const wchar_t *cmd, int show) {
    (void)inst; (void)prev; (void)cmd; (void)show;

    memset(__bss_start, 0, (U)(__bss_end - __bss_start));

    const wchar_t *log_path = u"\\MD\\HELLO_LOG.TXT";
    const char msg[] = "HELLO FROM KWID LAN5200WR2 (WinCE 6 MIPS32)!\r\n"
                       "No internal files were modified.\r\n";

    H f = F(iCreateFileW, H(*)(const wchar_t *, U, U, void *, U, U, H))(
        log_path, 0x40000000u /* GENERIC_WRITE */, 0, 0, 2 /* CREATE_ALWAYS */, 0x80, 0
    );
    if (f != (H)-1) {
        U written = 0;
        F(iWriteFile, int(*)(H, const void *, U, U *, void *))(
            f, msg, (U)(sizeof(msg) - 1), &written, 0
        );
        F(iCloseHandle, int(*)(H))(f);
    }

    F(iMessageBoxW, int(*)(H, const wchar_t *, const wchar_t *, U))(
        0,
        u"Hello from your Kwid!\n\nCustom MIPS32 WinCE code works!\nLog saved to \\MD\\HELLO_LOG.TXT",
        u"Kwid WinCE Mod",
        0x40u /* MB_OK | MB_ICONINFORMATION */
    );
    return 0;
}
