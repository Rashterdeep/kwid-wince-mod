# Kwid MediaNav WinCE 6 Mod (`LAN5200WR2`)

Custom native MIPS32 little-endian WinCE 6 programs and tooling for the **Renault Kwid MediaNav Evolution (`LAN5200WR2`, Part `2811 53582R`, FW `9.1.3`)**, inspired by [`Suoliman/WindowsCE-car-mod`](https://github.com/Suoliman/WindowsCE-car-mod).

> **Safety:** `HELLO.EXE` and `PROBE.EXE` are **100% read-only on internal storage**. They only write log files to your USB stick (`\MD\`). Never flash or modify `\Windows` or `\Storage Card` without a full backup.

## Ready-to-Run Files (`dist/`)

| File | Size | SHA-256 | What it does |
| :--- | :--- | :--- | :--- |
| [`dist/KWIDHOME.EXE`](dist/KWIDHOME.EXE) | 20,480 B | `fb72174398e8ff9f1dea9bc35410d092a3096afbf1c9df4cc4d6ee5e9987bd3c` | Modern 800×480 automotive home screen launcher with `RVC WND` reverse-camera guard, live clock/RAM, app tiles, and read-only `COM4:` GPS probe |
| [`dist/HELLO.EXE`](dist/HELLO.EXE) | 3,584 B | `8ac0640d5b95852d1b7f64c20e298a47461090d09c010fdb408af84941e9504f` | Writes `\MD\HELLO_LOG.TXT` and shows a popup (`Hello from your Kwid!`) |
| [`dist/PROBE.EXE`](dist/PROBE.EXE) | 8,192 B | `79062249ee7498c7cde3ffabc1aaec72a482ae8bf516b124ac1d7212d1c5f4e5` | Dumps OS build, CPU, RAM, screen size, disk free space, folder lists, GPS COM ports, and all window titles/classes to `\MD\PROBE_LOG.TXT` |

## Hardware Confirmed (`LAN5200WR2`, FW `9.1.3`)

- **OS:** Windows Embedded CE 6.0 (MIPS32 LE, R4000 / Au1320)
- **RAM:** ~239 MB total (~203 MB free)
- **Screen:** `800×480`
- **Storage:** `\Storage Card` (55 MB free), `\Storage Card2` (92 MB free), `\Storage Card3` (398 MB free), `\Storage Card4` (**1,849 MB free**), `\MD` (USB)
- **COM Ports:** `COM1:`, `COM4:` (GPS probe runs read-only on `COM4:`)
- **Reverse Camera Window:** `cls="RVC WND" txt="RVC WND"` — `KWIDHOME.EXE` automatically hides when this window becomes visible

## How to Run on MediaNav `9.1.3`

1. Copy **`KWIDHOME.EXE`** (and `HELLO.EXE` / `PROBE.EXE` if needed) to the root of a **FAT32** USB stick (along with an empty file named `mcmtest_activate_4nng.ini`).
2. Plug the USB stick into the MediaNav port (tap **OK** if *"No media files found"* appears).
3. Go to **Settings → System → System version**, tap the 5 hidden test-mode spots, enter **`2383`** → **OK**, clear with backspace, then enter **`9065`** → **OK**.
4. On the Windows CE desktop, double-tap **My Device → MD → `KWIDHOME.EXE`**.
5. Tap **Maps** (or **GPS**) to run a read-only `COM4:` GPS test — logs to `\MD\GPS_LOG.TXT`. Tap **Exit** anytime to return to WinCE, or **Renault** to launch `AppMain.exe`.

## Build From Source (No Windows CE SDK Needed)

Requires `clang`, `lld-18`, `llvm-18`, and `python3`:

```bash
python3 tools/mkpe_mips.py dist/KWIDHOME.EXE apps/home/kwidhome.c \
    CreateFileW ReadFile WriteFile CloseHandle GetLastError \
    GetCommState SetCommState SetCommTimeouts CreateProcessW \
    GetLocalTime GlobalMemoryStatus FindWindowW IsWindowVisible \
    RegisterClassW CreateWindowExW DefWindowProcW ShowWindow \
    SetWindowPos InvalidateRect BeginPaint EndPaint GetDC ReleaseDC \
    CreateCompatibleDC CreateDIBSection SelectObject BitBlt DeleteDC \
    DeleteObject CreateFontIndirectW SetBkMode SetTextColor DrawTextW \
    PeekMessageW TranslateMessage DispatchMessageW PostQuitMessage \
    SetTimer KillTimer Sleep
```

## Repo Structure

- `tools/mkpe_mips.py` — WinCE 6 MIPS32 LE (`0x0166`, subsystem `9`, base `0x10000`) PE32 builder
- `apps/home/kwidhome.c` — 800×480 modern home screen UI + RVC guard + COM4 GPS probe
- `apps/hello/hello.c` — Minimal test popup + USB log
- `apps/probe/probe.c` — Read-only system/window/COM-port probe
- `dist/` — Prebuilt `.EXE` binaries
