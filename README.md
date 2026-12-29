# Kwid MediaNav WinCE 6 Mod (`LAN5200WR2`)

Custom native MIPS32 little-endian WinCE 6 programs and tooling for the **Renault Kwid MediaNav Evolution (`LAN5200WR2`, Part `2811 53582R`, FW `9.1.3`)**, inspired by [`Suoliman/WindowsCE-car-mod`](https://github.com/Suoliman/WindowsCE-car-mod).

> **Safety:** `HELLO.EXE` and `PROBE.EXE` are **100% read-only on internal storage**. They only write log files to your USB stick (`\MD\`). Never flash or modify `\Windows` or `\Storage Card` without a full backup.

## Ready-to-Run Files (`dist/`)

| File | Size | SHA-256 | What it does |
| :--- | :--- | :--- | :--- |
| [`dist/HELLO.EXE`](dist/HELLO.EXE) | 3,584 B | `8ac0640d5b95852d1b7f64c20e298a47461090d09c010fdb408af84941e9504f` | Writes `\MD\HELLO_LOG.TXT` and shows a popup (`Hello from your Kwid!`) |
| [`dist/PROBE.EXE`](dist/PROBE.EXE) | 8,192 B | `79062249ee7498c7cde3ffabc1aaec72a482ae8bf516b124ac1d7212d1c5f4e5` | Dumps OS build, CPU, RAM, screen size, disk free space, folder lists, GPS COM ports, and all window titles/classes to `\MD\PROBE_LOG.TXT` |

## How to Run on MediaNav `9.1.3`

1. Copy **`HELLO.EXE`** and **`PROBE.EXE`** to the root of a **FAT32** USB stick (along with an empty file named `mcmtest_activate_4nng.ini`).
2. Plug the USB stick into the MediaNav port (tap **OK** if *"No media files found"* appears).
3. Go to **Settings → System → System version**, tap the 5 hidden test-mode spots, enter **`2383`** → **OK**, clear with backspace, then enter **`9065`** → **OK**.
4. On the Windows CE desktop, double-tap **My Device → MD**.
5. Double-tap **`HELLO.EXE`** first — confirm you see the popup **"Hello from your Kwid!"**.
6. Double-tap **`PROBE.EXE`** — confirm **"Probe complete!"**, then turn the unit off (~30 seconds) and send back `\MD\PROBE_LOG.TXT`.

## Build From Source (No Windows CE SDK Needed)

Requires `clang`, `lld-18`, `llvm-18`, and `python3`:

```bash
python3 tools/mkpe_mips.py dist/HELLO.EXE apps/hello/hello.c \
    MessageBoxW CreateFileW WriteFile CloseHandle

python3 tools/mkpe_mips.py dist/PROBE.EXE apps/probe/probe.c \
    MessageBoxW CreateFileW WriteFile CloseHandle GetSystemInfo GetVersionExW \
    GlobalMemoryStatus GetSystemMetrics GetDiskFreeSpaceExW EnumWindows \
    GetWindowTextW GetClassNameW IsWindowVisible GetWindowRect \
    FindFirstFileW FindNextFileW FindClose GetLastError
```

## Repo Structure

- `tools/mkpe_mips.py` — WinCE 6 MIPS32 LE (`0x0166`, subsystem `9`, base `0x10000`) PE32 builder
- `apps/hello/hello.c` — Minimal test popup + USB log
- `apps/probe/probe.c` — Read-only system/window/COM-port probe
- `dist/` — Prebuilt `.EXE` binaries
