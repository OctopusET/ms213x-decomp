/* GUESS: the MS2130S object main.c, common (work/link/b30s/groups.txt), first code C object
 * in COMMON (after L51_BANK.obj). Owns Block A (?CO?MAIN, C:02BC..10D5, 3610 B).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "usb.h"

/* MEASURED b30s has the 64 byte info block at X:1FC0..1FFF (ms2130s_xdata_0000.bin:
 * X:1FC0..1FC3 = 01 19 08 1A = 2025-08-26, X:1FD4..1FDF mirrors the flash header).
 * work/link/b30s/anchors.txt pins ?XD?MAIN at 0x1FC0. */
static xdata unsigned char fwdate_mark;        /* 0x1FC0 */
static xdata unsigned char fwdate_year;        /* 0x1FC1 */
static xdata unsigned char fwdate_mo_1to12;    /* 0x1FC2 */
static xdata unsigned char fwdate_day;         /* 0x1FC3 */
xdata unsigned char fh_rsvd0[16];              /* 0x1FC4 */
xdata unsigned char fh_vend_h;                 /* 0x1FD4 */
xdata unsigned char fh_vend_l;                 /* 0x1FD5 */
xdata unsigned char fh_prod_h;                 /* 0x1FD6 */
xdata unsigned char fh_prod_l;                 /* 0x1FD7 */
xdata unsigned char fh_flags_stamp[8];         /* 0x1FD8 */
xdata unsigned char fh_video[16];              /* 0x1FE0 */
xdata unsigned char fh_sound[16];              /* 0x1FF0 */

/* MEASURED C:02BC, the build stamp: main's string literal, first in ?CO?MAIN; default EDID
 * follows at C:02C8. No trailing local array initialisers (ends at C:10D5, 3610 B). */
#define BD "Aug 26 2025"

/* MEASURED C:02C8..04C7 (512 B): default EDID, E-EDID 1.3 block 0 plus one CTA-861 extension
 * (23 SVDs incl. 2560x1080 VICs 47, 86..90) and 256 zero bytes. */
#define EDID_BLOCK0(o) \
    o(0x00) o(0xff) o(0xff) o(0xff) o(0xff) o(0xff) o(0xff) o(0x00) /* header */ \
    o(0x21) o(0x57) o(0x30) o(0x21) o(0x5b) o(0x00) o(0x35) o(0x01) /* "HJW", product 0x2130, serial */ \
    o(0x1d) o(0x23) /* week 29 of 2025 */ \
    o(0x01) o(0x03) /* version 1.3 */ \
    o(0x80) o(0x3c) o(0x22) o(0x78) o(0x02) /* digital, 60 x 34 cm, gamma 2.2, features */ \
    o(0x28) o(0x95) o(0xa7) o(0x55) o(0x4e) o(0xa3) o(0x26) o(0x0f) /* chromaticity */ \
    o(0x50) o(0x54) \
    o(0x21) o(0x08) o(0x00) /* established timings */ \
    o(0x81) o(0x80) o(0x81) o(0x40) o(0x61) o(0x40) o(0xd1) o(0xc0) /* standard timings */ \
    o(0x01) o(0x00) o(0x01) o(0x00) o(0x01) o(0x00) o(0x01) o(0x00) \
    o(0x02) o(0x3a) o(0x80) o(0x18) o(0x71) o(0x38) o(0x2d) o(0x40) /* 1920x1080 60 Hz, 148.5 MHz */ \
    o(0x58) o(0x2c) o(0x45) o(0x00) o(0xc4) o(0x8e) o(0x21) o(0x00) \
    o(0x00) o(0x1e) \
    o(0x01) o(0x1d) o(0x00) o(0x72) o(0x51) o(0xd0) o(0x1e) o(0x20) /* 1280x720 60 Hz, 74.25 MHz */ \
    o(0x6e) o(0x28) o(0x55) o(0x00) o(0x55) o(0x50) o(0x21) o(0x00) \
    o(0x00) o(0x1e) \
    o(0x00) o(0x00) o(0x00) o(0xfd) o(0x00) o(0x18) o(0x82) o(0x1e) /* range: 24-130 Hz, 30-100 kHz, 300 MHz */ \
    o(0x64) o(0x1e) o(0x00) o(0x0a) o(0x20) o(0x20) o(0x20) o(0x20) \
    o(0x20) o(0x20) \
    o(0x00) o(0x00) o(0x00) o(0xfc) o(0x00) /* "HD TO USB" */ \
    o(0x48) o(0x44) o(0x20) o(0x54) o(0x4f) o(0x20) o(0x55) o(0x53) o(0x42) \
    o(0x0a) o(0x20) o(0x20) o(0x20) \
    o(0x01) /* one extension */
#define EDID_CTA(o) \
    o(0x02) o(0x03) o(0x39) o(0x71) /* CTA-861 rev 3, DTDs at 0x39, audio, YCbCr 4:4:4 and 4:2:2, 1 native */ \
    o(0x57) o(0x1f) o(0x22) o(0x21) o(0x20) o(0x13) o(0x3e) o(0x3d) /* video, 23 SVDs */ \
    o(0x3c) o(0x05) o(0x14) o(0x5f) o(0x64) o(0x3f) o(0x02) o(0x11) \
    o(0x90) o(0x04) o(0x2f) o(0x5a) o(0x59) o(0x58) o(0x57) o(0x56) \
    o(0x23) o(0x0f) o(0x7f) o(0x07) /* audio, LPCM 8 ch, 32..192 kHz, 16/20/24 bit */ \
    o(0x83) o(0x01) o(0x00) o(0x00) /* speaker allocation, FL/FR */ \
    o(0x6e) o(0x03) o(0x0c) o(0x00) o(0x10) o(0x00) o(0x00) o(0x3c) /* HDMI VSDB, 00-0C-03, 1.0.0.0 */ \
    o(0x20) o(0x00) o(0x80) o(0x01) o(0x02) o(0x03) o(0x04) \
    o(0xe5) o(0x0e) o(0x61) o(0x60) o(0x66) o(0x65) /* YCbCr 4:2:0 video */ \
    o(0x6a) o(0x5e) o(0x00) o(0xa0) o(0xa0) o(0xa0) o(0x29) o(0x50) /* DTD 2560x1440 60 Hz */ \
    o(0x30) o(0x20) o(0x25) o(0x00) o(0xb0) o(0x13) o(0x32) o(0x00) \
    o(0x00) o(0x18) \
    o(0x19) o(0x64) o(0x00) o(0x80) o(0xa3) o(0xa0) o(0x2c) o(0x50) /* DTD 2560x1440 50 Hz */ \
    o(0xb0) o(0x10) o(0x35) o(0x10) o(0xb0) o(0x13) o(0x32) o(0x00) \
    o(0x00) o(0x18) \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) /* padding */ \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) \
    o(0x00) o(0x00)
#define EDID_BYTE(x) x,
#define EDID_SUM(x) + x

unsigned char code edid_default[512] = {
    EDID_BLOCK0(EDID_BYTE) (unsigned char)-(0 EDID_BLOCK0(EDID_SUM)),
    EDID_CTA(EDID_BYTE) (unsigned char)-(0 EDID_CTA(EDID_SUM))
};

/* MEASURED C:04C8..04CD (6 B): HS isochronous wMaxPacketSize by VS alternate setting 1..3. */
#define ISO_MPS(n, size) ((((n) - 1) << 11) | (size))
unsigned int code vs_maxpacket[3] = { ISO_MPS(1, 800), ISO_MPS(2, 1024), ISO_MPS(3, 1024) };

/* MEASURED C:04CE..0579 (172 B, 43 pairs): per-format frame tables indexed by bFrameIndex - 1
 * in uvc_vs_probe_reply (C:3A2B). */
struct frame_size code frames_yuy2_ss[7] = {
    { 1920, 1080 }, { 1280, 720 }, { 720, 576 }, { 720, 480 }, { 640, 480 },
    { 2560, 1080 }, { 2560, 1440 }
};
struct frame_size code frames_nv12_ss[6] = {
    { 1920, 1080 }, { 1280, 720 }, { 720, 576 }, { 720, 480 }, { 640, 480 },
    { 2560, 1080 }
};
struct frame_size code frames_rgb24_ss[5] = {
    { 1920, 1080 }, { 1280, 720 }, { 720, 576 }, { 720, 480 }, { 640, 480 }
};
struct frame_size code frames_mjpeg_ss[9] = {
    { 1920, 1080 }, { 1280, 720 }, { 720, 576 }, { 720, 480 }, { 640, 480 },
    { 3840, 2160 }, { 2560, 1080 }, { 2560, 1440 }, { 4096, 2160 }
};
struct frame_size code frames_yuy2_hs[4] = {
    { 1280, 720 }, { 720, 576 }, { 720, 480 }, { 640, 480 }
};
struct frame_size code frames_nv12_hs[4] = {
    { 1280, 720 }, { 720, 576 }, { 720, 480 }, { 640, 480 }
};
struct frame_size code frames_rgb24_hs[3] = {
    { 720, 576 }, { 720, 480 }, { 640, 480 }
};
struct frame_size code frames_mjpeg_hs[5] = {
    { 1920, 1080 }, { 1280, 720 }, { 720, 576 }, { 720, 480 }, { 640, 480 }
};

#define LE16(x) (unsigned char)(x), (unsigned char)((x) >> 8)
#define LE24(x) (unsigned char)(x), (unsigned char)((x) >> 8), (unsigned char)((x) >> 16)
#define LE32(x) LE24(x), (unsigned char)((unsigned long)(x) >> 24)

/* MEASURED C:057A..057D (4 B): string 0, LANGID 0x0409 English (US). */
unsigned char code str_langid[4] = { 4, 3, LE16(0x0409) };

/* MEASURED C:057E..0593 (22 B): BOS, USB 2.0 extension and SuperSpeed capability. */
unsigned char code bos_desc[22] = {
    5, 0x0F, LE16(22), 2,
    7, 0x10, 0x02, 0x06, 0x00, 0x00, 0x00,
    10, 0x10, 0x03, 0x00, LE16(0x000E), 1, 0, LE16(0)
};

/* MEASURED C:0594..05A7 (20 B): device qualifier and unreferenced second copy. */
#define DEV_QUAL { 10, 6, LE16(0x0200), 0xEF, 0x02, 0x01, 64, 1, 0 }
unsigned char code dev_qual_desc[10] = DEV_QUAL;
unsigned char code dev_qual_desc_copy[10] = DEV_QUAL;

/* MEASURED C:05A8..05BE (23 B): HID report, vendor page 0xFF00, 8-byte feature. */
unsigned char code hid_report_alt[23] = {
    0x06, LE16(0xFF00),         /* Usage Page */
    0x09, 0x01,                 /* Usage */
    0xA1, 0x01,                 /* Collection (Application) */
    0x15, 0x00,                 /* Logical Minimum 0 */
    0x26, LE16(0x00FF),         /* Logical Maximum 255 */
    0x19, 0x01, 0x29, 0x02,     /* Usage Minimum 1, Maximum 2 */
    0x75, 0x08, 0x95, 0x08,     /* Report Size 8, Count 8 */
    0xB1, 0x02,                 /* Feature (Data, Var, Abs) */
    0xC0                        /* End Collection */
};

/* MEASURED C:05BF..05F4 (54 B): HID report, feature reports 1..3 of 8, 63 and 4095 bytes. */
#define HID_VENDOR_FEATURE(id) 0x85, id, 0x15, 0x00, 0x26, LE16(0x00FF), 0x75, 0x08
unsigned char code hid_report_vs[54] = {
    0x06, LE16(0xFF00), 0x09, 0x01, 0xA1, 0x01,
    HID_VENDOR_FEATURE(1), 0x95, 8, 0x09, 0x01, 0xB1, 0x02,
    HID_VENDOR_FEATURE(2), 0x95, 63, 0x09, 0x01, 0xB1, 0x02,
    HID_VENDOR_FEATURE(3), 0x96, LE16(4095), 0x09, 0x01, 0xB1, 0x02,
    0xC0
};

/* MEASURED C:05F5..060F (27 B): HID-only configuration descriptor. */
unsigned char code cfg_desc_hid[27] = {
    9, 2, LE16(27), 1, 1, 0, 0x80, 64,
    9, 4, 0, 0, 0, 3, 0, 0, 0,
    9, 0x21, LE16(0x0110), 0x21, 1, 0x22, LE16(54)
};

/* UVC 1.0: IAD, VideoControl interface 0, camera terminal 1, processing unit 2,
 * output terminal 3, VideoStreaming interface 1. */
#define UVC_CONTROL(istr) \
    8, 0x0B, 0, 2, 0x0E, 0x03, 0, istr, \
    9, 0x04, 0, 0, 0, 0x0E, 0x01, 0, istr, \
    13, 0x24, 0x01, LE16(0x0100), LE16(51), LE32(125000000UL), 1, 1, \
    18, 0x24, 0x02, 1, LE16(0x0201), 0, 0, LE16(0), LE16(0), LE16(0), 3, 0, 0, 0, \
    11, 0x24, 0x05, 2, 1, LE16(0x4000), 2, LE16(0x000F), 0, \
    9, 0x24, 0x03, 3, LE16(0x0101), 0, 2, 0, \
    9, 0x04, 1, 0, 1, 0x0E, 0x02, 0, 0

#define IV(f) LE32(10000000UL / (f))
#define BITRATE_BPP(w, h, bpp, f) ((unsigned long)(w) * (h) * (bpp) * (f))
#define FRAME_BPP(n, sub, i, w, h, bpp, fmax, fmin, fdef) \
    26 + 4 * (n), 0x24, sub, i, 0, LE16(w), LE16(h), LE32(BITRATE_BPP(w, h, bpp, fmin)), \
    LE32(BITRATE_BPP(w, h, bpp, fmax)), LE32((unsigned long)(w) * (h) * (bpp) / 8), IV(fdef), n
#define FRAME(n, sub, i, w, h, fmax, fmin, fdef) \
    FRAME_BPP(n, sub, i, w, h, 16, fmax, fmin, fdef)
#define FRAME1(sub, i, w, h, f1) FRAME(1, sub, i, w, h, f1, f1, f1), IV(f1)
#define FRAME2(sub, i, w, h, fmax, f1, f2) FRAME(2, sub, i, w, h, fmax, f2, f1), IV(f1), IV(f2)
#define FRAME3(sub, i, w, h, fmax, f1, f2, f3) \
    FRAME(3, sub, i, w, h, fmax, f3, f1), IV(f1), IV(f2), IV(f3)
#define FRAME4_60(sub, i, w, h) \
    FRAME(4, sub, i, w, h, 60, 25, 60), IV(60), IV(50), IV(30), IV(25)
#define FRAME5_120(sub, i, w, h) \
    FRAME(5, sub, i, w, h, 120, 25, 120), IV(120), IV(60), IV(50), IV(30), IV(25)
#define FRAME6_144(sub, i, w, h) \
    FRAME(6, sub, i, w, h, 144, 25, 144), IV(144), IV(120), IV(60), IV(50), IV(30), IV(25)
#define FRAME7_240(sub, i, w, h) \
    FRAME(7, sub, i, w, h, 240, 25, 240), IV(240), IV(144), IV(120), IV(60), IV(50), IV(30), IV(25)

#define FORMAT_MJPEG(i, nframes) 11, 0x24, 0x06, i, nframes, 1, 1, 0, 0, 0, 0
#define FORMAT_YUY2(i, nframes, fdef) \
    27, 0x24, 0x04, i, nframes, 'Y', 'U', 'Y', '2', 0x00, 0x00, 0x10, 0x00, \
    0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71, 16, fdef, 0, 0, 0, 0
#define FORMAT_NV12(i, nframes, fdef) \
    27, 0x24, 0x04, i, nframes, 'N', 'V', '1', '2', 0x00, 0x00, 0x10, 0x00, \
    0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71, 12, fdef, 0, 0, 0, 0
#define FORMAT_RGB24(i, nframes, fdef) \
    27, 0x24, 0x04, i, nframes, 0x7D, 0xEB, 0x36, 0xE4, 0x4F, 0x52, 0xCE, 0x11, \
    0x9F, 0x53, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70, 24, fdef, 16, 9, 0, 0
#define COLOR_MATCHING 6, 0x24, 0x0D, 1, 1, 1   /* BT.709 */

/* UAC 1.0: IAD, AudioControl interface 2 (IT 3 6-ch, OT 7, FU 11), AudioStreaming interface 3
 * with three PCM alt settings (96k/24b/2ch, 48k/16b/2ch, 48k/16b/6ch) on async IN EP 0x82. */
#define UAC_CONTROL(istr) \
    8, 0x0B, 2, 2, 0x01, 0x02, 0, istr, \
    9, 0x04, 2, 0, 0, 0x01, 0x01, 0, istr, \
    9, 0x24, 0x01, LE16(0x0100), LE16(44), 1, 3, \
    12, 0x24, 0x02, 3, LE16(0x0602), 0, 6, LE16(0x0003), 0, 6, \
    9, 0x24, 0x03, 7, LE16(0x0101), 0, 11, 0, \
    14, 0x24, 0x06, 11, 3, 1, 0x01, 0, 0, 0, 0, 0, 0, 0
#define UAC_AS_ALT(alt, istr, ch, subsz, bits, rate, mps) \
    9, 0x04, 3, alt, 1, 0x01, 0x02, 0, istr, \
    7, 0x24, 0x01, 7, 0, LE16(0x0001), \
    11, 0x24, 0x02, 1, ch, subsz, bits, 1, LE24(rate), \
    9, 0x05, 0x82, 0x05, LE16(mps), 4, 0, 0
#define UAC_ENDPOINT 7, 0x25, 0x01, 0, 0, LE16(0)

#define HID_INTERFACE(n, rlen) \
    9, 0x04, n, 0, 1, 0x03, 0, 0, 0, \
    9, 0x21, LE16(0x0110), 0x21, 1, 0x22, LE16(rlen)
#define HID_ENDPOINT(maxp) 7, 0x05, 0x84, 0x03, LE16(maxp), 16
#define SS_COMPANION(burst, bytes) 6, 0x30, burst, 0, LE16(bytes)

/* MEASURED C:0610..0A41 (1074 B): high speed configuration, bulk IN video EP 3. */
unsigned char code cfg_desc_hs[1074] = {
    9, 0x02, LE16(1074), 5, 1, 0, 0x80, 250,
    UVC_CONTROL(5),
    17, 0x24, 0x01, 4, LE16(764), 0x83, 0, 3, 0, 0, 0, 1, 0, 0, 0, 0,
    FORMAT_MJPEG(1, 5),
    FRAME4_60(0x07, 1, 1920, 1080),
    FRAME4_60(0x07, 2, 1280, 720),
    FRAME4_60(0x07, 3, 720, 576),
    FRAME4_60(0x07, 4, 720, 480),
    FRAME4_60(0x07, 5, 640, 480),
    COLOR_MATCHING,
    FORMAT_YUY2(2, 4, 1),
    FRAME1(0x05, 1, 1280, 720, 25),
    FRAME3(0x05, 2, 720, 576, 50, 50, 30, 25),
    FRAME4_60(0x05, 3, 720, 480),
    FRAME4_60(0x05, 4, 640, 480),
    COLOR_MATCHING,
    FORMAT_NV12(3, 4, 1),
    FRAME_BPP(2, 0x05, 1, 1280, 720, 12, 30, 25, 30), IV(30), IV(25),
    FRAME_BPP(4, 0x05, 2, 720, 576, 12, 60, 25, 60), IV(60), IV(50), IV(30), IV(25),
    FRAME_BPP(4, 0x05, 3, 720, 480, 12, 60, 25, 60), IV(60), IV(50), IV(30), IV(25),
    FRAME_BPP(4, 0x05, 4, 640, 480, 12, 60, 25, 60), IV(60), IV(50), IV(30), IV(25),
    COLOR_MATCHING,
    FORMAT_RGB24(4, 3, 1),
    FRAME_BPP(2, 0x05, 1, 720, 576, 24, 30, 25, 30), IV(30), IV(25),
    FRAME_BPP(2, 0x05, 2, 720, 480, 24, 30, 25, 30), IV(30), IV(25),
    FRAME_BPP(2, 0x05, 3, 640, 480, 24, 30, 25, 30), IV(30), IV(25),
    COLOR_MATCHING,
    7, 0x05, 0x83, 0x02, LE16(512), 0,
    UAC_CONTROL(4),
    9, 0x04, 3, 0, 0, 0x01, 0x02, 0, 4,
    UAC_AS_ALT(1, 4, 2, 3, 24, 96000UL, 576),
    UAC_ENDPOINT,
    UAC_AS_ALT(2, 4, 2, 2, 16, 48000UL, 192),
    UAC_ENDPOINT,
    UAC_AS_ALT(3, 4, 6, 2, 16, 48000UL, 576),
    UAC_ENDPOINT,
    HID_INTERFACE(4, 54),
    HID_ENDPOINT(64)
};

/* MEASURED C:0A42..0A63 (34 B): other speed configuration, HID only. */
unsigned char code other_speed_cfg[34] = {
    9, 0x07, LE16(34), 1, 1, 0, 0x80, 250,
    HID_INTERFACE(0, 23),
    HID_ENDPOINT(4)
};

/* MEASURED C:0A64..10D5 (1650 B): SuperSpeed configuration, bulk IN video EP 3, bursts of 16. */
unsigned char code cfg_desc_ss[1650] = {
    9, 0x02, LE16(1650), 5, 1, 0, 0x80, 64,
    UVC_CONTROL(2),
    17, 0x24, 0x01, 4, LE16(1316), 0x83, 0, 3, 0, 0, 0, 1, 0, 0, 0, 0,
    FORMAT_YUY2(2, 7, 1),
    FRAME4_60(0x05, 1, 1920, 1080),
    FRAME5_120(0x05, 2, 1280, 720),
    FRAME4_60(0x05, 3, 720, 576),
    FRAME4_60(0x05, 4, 720, 480),
    FRAME4_60(0x05, 5, 640, 480),
    FRAME4_60(0x05, 6, 2560, 1080),
    FRAME2(0x05, 7, 2560, 1440, 30, 30, 25),
    COLOR_MATCHING,
    FORMAT_MJPEG(1, 9),
    FRAME7_240(0x07, 1, 1920, 1080),
    FRAME7_240(0x07, 2, 1280, 720),
    FRAME4_60(0x07, 3, 720, 576),
    FRAME4_60(0x07, 4, 720, 480),
    FRAME4_60(0x07, 5, 640, 480),
    FRAME4_60(0x07, 6, 3840, 2160),
    FRAME4_60(0x07, 7, 2560, 1080),
    FRAME6_144(0x07, 8, 2560, 1440),
    FRAME4_60(0x07, 9, 4096, 2160),
    COLOR_MATCHING,
    FORMAT_RGB24(4, 5, 1),
    FRAME_BPP(4, 0x05, 1, 1920, 1080, 24, 60, 25, 60), IV(60), IV(50), IV(30), IV(25),
    FRAME_BPP(5, 0x05, 2, 1280, 720, 24, 120, 25, 120), IV(120), IV(60), IV(50), IV(30), IV(25),
    FRAME_BPP(4, 0x05, 3, 720, 576, 24, 60, 25, 60), IV(60), IV(50), IV(30), IV(25),
    FRAME_BPP(4, 0x05, 4, 720, 480, 24, 60, 25, 60), IV(60), IV(50), IV(30), IV(25),
    FRAME_BPP(4, 0x05, 5, 640, 480, 24, 60, 25, 60), IV(60), IV(50), IV(30), IV(25),
    COLOR_MATCHING,
    FORMAT_NV12(3, 6, 1),
    FRAME_BPP(4, 0x05, 1, 1920, 1080, 12, 60, 25, 60), IV(60), IV(50), IV(30), IV(25),
    FRAME_BPP(5, 0x05, 2, 1280, 720, 12, 120, 25, 120), IV(120), IV(60), IV(50), IV(30), IV(25),
    FRAME_BPP(4, 0x05, 3, 720, 576, 12, 60, 25, 60), IV(60), IV(50), IV(30), IV(25),
    FRAME_BPP(4, 0x05, 4, 720, 480, 12, 60, 25, 60), IV(60), IV(50), IV(30), IV(25),
    FRAME_BPP(4, 0x05, 5, 640, 480, 12, 60, 25, 60), IV(60), IV(50), IV(30), IV(25),
    FRAME_BPP(4, 0x05, 6, 2560, 1080, 12, 60, 25, 60), IV(60), IV(50), IV(30), IV(25),
    COLOR_MATCHING,
    7, 0x05, 0x83, 0x02, LE16(1024), 0,
    SS_COMPANION(15, 0),
    UAC_CONTROL(4),
    9, 0x04, 3, 0, 0, 0x01, 0x02, 0, 4,
    UAC_AS_ALT(1, 4, 2, 3, 24, 96000UL, 576),
    SS_COMPANION(0, 576),
    UAC_ENDPOINT,
    UAC_AS_ALT(2, 4, 2, 2, 16, 48000UL, 192),
    SS_COMPANION(0, 192),
    UAC_ENDPOINT,
    UAC_AS_ALT(3, 4, 6, 2, 16, 48000UL, 576),
    SS_COMPANION(0, 576),
    UAC_ENDPOINT,
    HID_INTERFACE(4, 54),
    HID_ENDPOINT(64),
    SS_COMPANION(0, 64)
};

#define IF_NONE         0xff
#define DATE_UNKNOWN    99
#define SLOW_POLL_TICKS 4

sfr P3 = 0xB0;
sfr P3_DIR = 0xB1;
sbit p3_1 = P3 ^ 1;

/* INFERRED layout names (Note 91 sum mod 127): pad_d43_ax (30) < link_retry (75) <
 * pad_d4a_x (106) < iso_mult (114), making ?DT?MAIN 9 B (0x43..0x4B) with link_retry at
 * D:0x49, iso_mult at D:0x4B, and ?STACK at 0x4C (SP = 0x4B). */
unsigned char data pad_d43_ax[6];
unsigned char data link_retry;
unsigned char data pad_d4a_x;
unsigned char data iso_mult;

extern unsigned int data tick_count;                /* D:0x2B, housekeeping_and_timer0.c */
extern void cpu_clock_set(unsigned char mhz);       /* slot 43, B1:B730 */
extern void timers_start(void);                     /* slot 63, B1:C6B7 */
extern void hdmi_input_start(unsigned char *cfg);   /* slot 44, B1:8790 */
extern void edid_install(unsigned char *edid);      /* slot 54, B1:C686 */
extern void hdcp_default_keys(void);                /* uvc_uac_requests.c, C:3005 */
extern void usb_desc_stage(unsigned char mhz, unsigned char with_serial); /* slot 46, B1:B7F1 */
extern void audio_path_apply(unsigned char *cfg);   /* slot 45, B1:BE6D */
extern void intr_resume(void);                      /* slot 47, B1:C651 */
extern void pixclk_monitor(void);                   /* slot 55, B1:810F */
extern bit  input_state_task(void);                 /* slot 56, B1:8279 */
extern void stream_state_sync(void);                /* usb_app.c, C:37FD */

void usb_hook_nop(void);
void dev_cfg_defaults(struct dev_cfg *cfg);
void dev_cfg_alt_set(struct dev_cfg *cfg, unsigned char in_alt, unsigned char out_alt);
void board_init(void);
void main(void);

/* MEASURED C:2395, 203 B. MS2131S main.c:_dev_cfg_defaults, edited: if_ac2 = 0xFF and omits
 * if_as_out / out_* audio fields (no USB audio OUT on MS2130S). */
/* Populate struct dev_cfg (usb.h) with MS2130S endpoint/interface numbers (VC=0, VS=1, AC=2,
 * AS_IN=3, HID=4) and default UAC IN alt 1 (96 kHz 2ch 24-bit, 576 B/ms; work/analysis/usbdesc.md). */
void dev_cfg_defaults(struct dev_cfg *cfg)
{
    cfg->ep_num[0] = 1;                 /* EP1..EP4 physical endpoint numbers */
    cfg->ep_num[1] = 2;
    cfg->ep_num[2] = 3;
    cfg->ep_num[3] = 4;
    cfg->if_vc = 0;                     /* UVC VideoControl interface */
    cfg->if_vs = 1;                     /* UVC VideoStreaming interface */
    cfg->if_ac = 2;                     /* UAC AudioControl interface */
    cfg->if_as_in = 3;                  /* UAC AudioStreaming IN interface */
    cfg->if_hid = 4;                    /* HID vendor command channel interface */
    cfg->if_ac2 = IF_NONE;              /* no second AC / audio OUT interface on b30s */
    cfg->if_hid_only = 0;
    cfg->stream_gate = 0;
    cfg->iso_packets = 1;
    cfg->ep_pair = 0;
    cfg->usb_idle_timeout = 0;
    cfg->alt_bytes = 576;               /* 96 kHz * 2 ch * 3 B / 1000 */
    cfg->in_rate = 96000;
    cfg->in_channels = 2;
    cfg->in_bits = 24;
    cfg->high_speed = 0;
    cfg->usb_hook = usb_hook_nop;
    cfg->lib_18 = 0;
}

/* MEASURED C:2806, 90 B. MS2131S main.c:_dev_cfg_alt_set, edited: drops switch (out_alt)
 * while preserving the 3-parameter ABI called by usb_set_interface (C:2909..2911). */
/* Apply UAC IN alternate setting parameters to cfg (alt_bytes = rate * ch * bits / 8 / 1000;
 * note 97 s6): alt 1 = 96 kHz 2ch 24-bit (576 B), alt 2 = 48 kHz 2ch 16-bit (192 B),
 * alt 3 = 48 kHz 6ch 16-bit (576 B). out_alt is unused on MS2130S (no audio OUT). */
void dev_cfg_alt_set(struct dev_cfg *cfg, unsigned char in_alt, unsigned char out_alt)
{
    (void)out_alt;
    switch (in_alt) {
    case 1:
        cfg->in_bits = 24;
        cfg->in_channels = 2;
        cfg->in_rate = 96000;
        cfg->alt_bytes = 576;
        break;
    case 2:
        cfg->in_bits = 16;
        cfg->in_channels = 2;
        cfg->in_rate = 48000;
        cfg->alt_bytes = 192;
        break;
    case 3:
        cfg->in_bits = 16;
        cfg->in_channels = 6;
        cfg->in_rate = 48000;
        cfg->alt_bytes = 576;
        break;
    }
}

/* MEASURED C:2FF7, 14 B. MS2131S main.c:board_init, edited: 24 MHz CPU clock and P3.1 only
 * (no RGB LED or codec pins on MS2130S). */
void board_init(void)
{
    cpu_clock_set(24);                  /* 24 MHz XTAL on b30s (skips PLL inst 0; note 97 s6) */
    timers_start();                     /* S cpu_clock_set does not restart timers */
    p3_1 = 1;
    P3_DIR |= 0x02;
}

/* MEASURED C:3018, 420 B. MS2131S main.c:main, edited: uninitialized hdmi_cfg[2], passes
 * NULL to audio_path_apply, drops codec_init, mode_log_valid, mode_load, and LED polls. */
/* Decode BD ("Mmm dd yyyy") into X:1FC0..1FC3, bring up clocks/HDMI RX/USB, and run the
 * foreground poll loop (no HDMI TX, external codec, RGB LED, or flash mode log on b30s). */
void main(void)
{
    char day_ch;
    unsigned char hdmi_cfg[2];

    fwdate_mark = 1;                    /* b30s firmware marker at X:1FC0 */

    /* BD is "Mmm dd yyyy": month at 0..2, day at 4..5, year at 7..10. */
    fwdate_year = (BD[0] == '?' ? DATE_UNKNOWN :
               (unsigned int)((BD[7] - '0') * 1000 + (BD[8] - '0') * 100
                              + (BD[9] - '0') * 10 + (BD[10] - '0'))) % 100;

    fwdate_mo_1to12 = BD[0] == '?' ? DATE_UNKNOWN :
              BD[0] == 'J' && BD[1] == 'a' ? 1 :
              BD[0] == 'F' ? 2 :
              BD[1] == 'a' && BD[2] == 'r' ? 3 :
              BD[0] == 'A' && BD[1] == 'p' ? 4 :
              BD[2] == 'y' ? 5 :
              BD[1] == 'u' && BD[2] == 'n' ? 6 :
              BD[1] == 'u' && BD[2] == 'l' ? 7 :
              BD[0] == 'A' && BD[1] == 'u' ? 8 :
              BD[0] == 'S' ? 9 :
              BD[0] == 'O' ? 10 :
              BD[0] == 'N' ? 11 :
              BD[0] == 'D' ? 12 : DATE_UNKNOWN;

    /* 0x30 int constant keeps the day tens comparison signed in C51 (src/ms2131/main.c). */
    fwdate_day = BD[0] == '?' ? DATE_UNKNOWN :
             (unsigned char)(((day_ch = BD[4]) >= 0x30 ? (unsigned char)((day_ch - 0x30) * 10) : 0)
                             + (unsigned char)(BD[5] - 0x30));

    board_init();
    hdmi_cfg[1] = 0;
    hdmi_cfg[0] = 0;
    hdmi_input_start(hdmi_cfg);
    edid_install(edid_default);
    hdcp_default_keys();
    spin2(200);
    spin2(100);
    iso_mult = 16;                      /* 16 KiB UVC bulk/ISO payload multiplier */
    usb_desc_stage(150, 0);             /* PLL inst 1 = 150 MHz, no flash serial at 0x18040 */
    audio_path_apply(0);                /* NULL route record on b30s (no external audio mux) */
    intr_resume();                      /* enable global interrupts (EA = 1) */

    for (;;) {
        pixclk_monitor();
        if (tick_count >= SLOW_POLL_TICKS) {
            input_state_task();
            tick_count = 0;
        }
        stream_state_sync();
    }
}

/* MEASURED C:0009, 1 B. RET placed by LX51 in the vector gap; dev_cfg_defaults stores FF:0009. */
void usb_hook_nop(void)
{
}
