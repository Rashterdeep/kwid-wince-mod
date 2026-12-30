/* Shared single audio-session discipline definitions for KWID MediaNav suite
 * (LAN5200WR2, WinCE 6.0 MIPS32 little-endian).
 *
 * Ensures only one KWID process ever owns waveOut device 0 (wavedev2_i2s.dll) at a time,
 * and standardizes timestamped logging to \MD\AUDIO_LOG.TXT (auto-truncated > 128 KB).
 */
#ifndef KWID_AUDIO_SESSION_H
#define KWID_AUDIO_SESSION_H

#define KWID_CLS_HOME    u"KwidHomeV5"
#define KWID_CLS_PILL    u"KwidPillV1"
#define KWID_CLS_PLAYER  u"KwidPlayerV3"
#define KWID_CLS_VIDEO   u"KwidVideoV1"
#define KWID_CLS_VIDBAR  u"KwidVidBarV1"
#define KWID_CLS_MAP     u"KwidMapV6"
#define KWID_CLS_STOCK   u"KwidStockV1"
#define KWID_CLS_SNURK   u"SnurkPlayer"

#define KWID_ULC_CLS     u"ULC LAUNCHER"
#define KWID_MCM_CLS     u"MGRMCM"
#define KWID_RVC_CLS     u"RVC WND"
#define KWID_DESK_CLS    u"DesktopExplorerWindow"

/* WM_APP + 1: politely asks another KWID process to close its waveOut handle immediately */
#define KWID_MSG_RELEASE_AUDIO 0x8001u

/* Common Win32 window lifecycle message IDs */
#define KWID_WM_DESTROY         0x0002u
#define KWID_WM_ACTIVATE        0x0006u
#define KWID_WM_CLOSE           0x0010u
#define KWID_WM_QUERYENDSESSION 0x0011u
#define KWID_WM_ENDSESSION      0x0016u
#define KWID_WM_ACTIVATEAPP     0x001Cu

#define KWID_AUDIO_LOG_PATH u"\\MD\\AUDIO_LOG.TXT"
#define KWID_VIDEO_LOG_PATH u"\\MD\\VIDEO_LOG.TXT"

/* Helper to keep log files bounded on FAT32 USB sticks (128 KB cap) */
#define KWID_LOG_MAX_BYTES 131072u

#endif /* KWID_AUDIO_SESSION_H */
