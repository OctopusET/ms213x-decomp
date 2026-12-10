/* GUESS: the S object main.c, common (work/link/b31s/groups.txt), first code C object in
 * COMMON (after L51_BANK.obj and data-only ram_118d.c). Members in definition order, copied
 * from src/ms2131 (main.c) and edited for S (origin.tsv).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "usb.h"

#define IF_NONE 0xff    /* no such interface in this build */

/* MEASURED S has MS2131's 64 byte info block at the same addresses: main stores 0x1FC0 to
 * 0x1FC3 (MOV DPTR,# at C:3114, C:3178, C:3222, C:3257) and usb_desc_stage reads 0x1FD4 to
 * 0x1FD7, 0x1FE0 and 0x1FF0 (hdmi_input.c's row binds them); no other MOV DPTR,# names
 * 0x1FC0..0x1FFF. */
/* INFERRED the layout from MS2131's main.c, whose text this is: the names sort by the sum of
 * their characters mod 127 (work/analysis/91), each higher than the one before.
 * work/link/b31s/anchors.txt pins ?XD?MAIN at 0x1FC0. */
static xdata unsigned char fwdate_mark;        /* 0x1FC0 */
static xdata unsigned char fwdate_year;        /* 0x1FC1 */
static xdata unsigned char fwdate_mo_1to12;    /* 0x1FC2 */
static xdata unsigned char fwdate_day;         /* 0x1FC3 */
xdata unsigned char fh_rsvd0[16];              /* 0x1FC4, no reader */
xdata unsigned char fh_vend_h;                 /* 0x1FD4, USB vendor id, 0xFFFF: built in */
xdata unsigned char fh_vend_l;                 /* 0x1FD5 */
xdata unsigned char fh_prod_h;                 /* 0x1FD6, USB product id, the same */
xdata unsigned char fh_prod_l;                 /* 0x1FD7 */
xdata unsigned char fh_flags_stamp[8];         /* 0x1FD8, no reader */
xdata unsigned char fh_video[16];              /* 0x1FE0, length, ASCII; 0xFF: built in */
xdata unsigned char fh_sound[16];              /* 0x1FF0, the audio function's, the same */

sfr P1 = 0x90;
sfr P2 = 0xA0;
sfr P3 = 0xB0;
sfr P1_DIR = 0xA1;
sfr P3_DIR = 0xB1;
sbit p1_5 = P1 ^ 5;
sbit p1_6 = P1 ^ 6;
sbit led_data = P2 ^ 0;         /* the LED chain's data line (ram_1c82.c) */
sbit led_data_dir = P3 ^ 0;
sbit p3_1 = P3 ^ 1;

/* MEASURED C:0343, the build stamp: main's string literal, first in ?CO?MAIN, as MS2131's at
 * 0x001E; the default EDID follows it at C:034F. main's two auto initialisers are the
 * segment's last 7 bytes (C:1393, C:1395), so block A, C:0343..1399, is ?CO?MAIN whole. */
#ifdef MS2131S_ZNXC006
#define BD "May 21 2026"
#else
#define BD "Jul 15 2025"
#endif

/* MEASURED C:034F..054E (512 B): default EDID, E-EDID 1.3 block 0 plus one CTA-861 extension
 * and 256 zero bytes. Each 128-byte block ends in the checksum making its sum 0 mod 256. */
#define EDID_BLOCK0(o) \
    o(0x00) o(0xff) o(0xff) o(0xff) o(0xff) o(0xff) o(0xff) o(0x00) /* header */ \
    o(0x21) o(0x57) o(0x30) o(0x21) o(0xed) o(0xff) o(0x34) o(0x01) /* "HJW", product 0x2130, serial */ \
    o(0x17) o(0x23) /* week 23 of 2025 */ \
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
    o(0x02) o(0x03) o(0x33) o(0x71) /* CTA-861 rev 3, DTDs at 0x33, audio, YCbCr 4:4:4 and 4:2:2, 1 native */ \
    o(0x51) o(0x1f) o(0x22) o(0x21) o(0x20) o(0x13) o(0x3e) o(0x3d) /* video, 17 SVDs */ \
    o(0x3c) o(0x05) o(0x14) o(0x5f) o(0x64) o(0x3f) o(0x02) o(0x11) \
    o(0x90) o(0x04) \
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
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00)
#define EDID_BYTE(x) x,
#define EDID_SUM(x) + x

unsigned char code edid_default[512] = {
    EDID_BLOCK0(EDID_BYTE) (unsigned char)-(0 EDID_BLOCK0(EDID_SUM)),
    EDID_CTA(EDID_BYTE) (unsigned char)-(0 EDID_CTA(EDID_SUM))
};

/* MEASURED C:054F..0554 (6 B): HS isochronous wMaxPacketSize by VS alternate setting 1..3. */
#define ISO_MPS(n, size) ((((n) - 1) << 11) | (size))
unsigned int code vs_maxpacket[3] = { ISO_MPS(1, 800), ISO_MPS(2, 1024), ISO_MPS(3, 1024) };

/* MEASURED C:0555..0634 (224 B): per-format frame tables indexed by bFrameIndex - 1 in
 * uvc_vs_probe_reply (C:4169). */
struct frame_size code frames_yuy2_ss[10] = {
    { 1920, 1080 }, { 1600, 1200 }, { 1360, 768 }, { 1280, 1024 }, { 1280, 960 },
    { 1280, 720 }, { 1024, 768 }, { 800, 600 }, { 3840, 2160 }, { 2560, 1440 }
};
struct frame_size code frames_nv12_ss[4] = {
    { 1920, 1080 }, { 1280, 720 }, { 3840, 2160 }, { 2560, 1440 }
};
struct frame_size code frames_rgb24_ss[3] = {
    { 1920, 1080 }, { 1280, 720 }, { 800, 600 }
};
struct frame_size code frames_mjpeg_ss[11] = {
    { 1920, 1080 }, { 1600, 1200 }, { 1360, 768 }, { 1280, 1024 }, { 1280, 960 },
    { 1280, 720 }, { 1024, 768 }, { 800, 600 }, { 3840, 2160 }, { 2560, 1440 },
    { 4096, 2160 }
};
struct frame_size code frames_yuy2_hs[11] = {
    { 1920, 1080 }, { 1600, 1200 }, { 1360, 768 }, { 1280, 1024 }, { 1280, 960 },
    { 1280, 720 }, { 1024, 768 }, { 800, 600 }, { 720, 576 }, { 720, 480 }, { 640, 480 }
};
struct frame_size code frames_nv12_hs[3] = {
    { 1920, 1080 }, { 1280, 720 }, { 800, 600 }
};
struct frame_size code frames_rgb24_hs[3] = {
    { 1920, 1080 }, { 1280, 720 }, { 800, 600 }
};
struct frame_size code frames_mjpeg_hs[11] = {
    { 1920, 1080 }, { 1600, 1200 }, { 1360, 768 }, { 1280, 1024 }, { 1280, 960 },
    { 1280, 720 }, { 1024, 768 }, { 800, 600 }, { 720, 576 }, { 720, 480 }, { 640, 480 }
};

#define LE16(x) (unsigned char)(x), (unsigned char)((x) >> 8)
#define LE24(x) (unsigned char)(x), (unsigned char)((x) >> 8), (unsigned char)((x) >> 16)
#define LE32(x) LE24(x), (unsigned char)((unsigned long)(x) >> 24)

/* MEASURED C:0635..0638 (4 B): string 0, LANGID 0x0409 English (US). */
unsigned char code str_langid[4] = { 4, 3, LE16(0x0409) };

/* MEASURED C:0639..064E (22 B): BOS, USB 2.0 extension and SuperSpeed capability. */
unsigned char code bos_desc[22] = {
    5, 0x0F, LE16(22), 2,
    7, 0x10, 0x02, 0x06, 0x00, 0x00, 0x00,
    10, 0x10, 0x03, 0x00, LE16(0x000E), 1, 0, LE16(0)
};

/* MEASURED C:064F..0662 (20 B): device qualifier and unreferenced second copy. */
#define DEV_QUAL { 10, 6, LE16(0x0200), 0xEF, 0x02, 0x01, 64, 1, 0 }
unsigned char code dev_qual_desc[10] = DEV_QUAL;
unsigned char code dev_qual_desc_copy[10] = DEV_QUAL;

/* MEASURED C:0663..0679 (23 B): HID report, vendor page 0xFF00, 8-byte feature. */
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

/* MEASURED C:067A..06AF (54 B): HID report, feature reports 1..3 of 8, 63 and 4095 bytes. */
#define HID_VENDOR_FEATURE(id) 0x85, id, 0x15, 0x00, 0x26, LE16(0x00FF), 0x75, 0x08
unsigned char code hid_report_vs[54] = {
    0x06, LE16(0xFF00), 0x09, 0x01, 0xA1, 0x01,
    HID_VENDOR_FEATURE(1), 0x95, 8, 0x09, 0x01, 0xB1, 0x02,
    HID_VENDOR_FEATURE(2), 0x95, 63, 0x09, 0x01, 0xB1, 0x02,
    HID_VENDOR_FEATURE(3), 0x96, LE16(4095), 0x09, 0x01, 0xB1, 0x02,
    0xC0
};

/* MEASURED C:06B0..06CA (27 B): HID-only configuration descriptor. */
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
#define FRAME2(sub, i, w, h, fmax, f1, f2) FRAME(2, sub, i, w, h, fmax, f2, f1), IV(f1), IV(f2)
#define FRAME3(sub, i, w, h, fmax, f1, f2, f3) \
    FRAME(3, sub, i, w, h, fmax, f3, f1), IV(f1), IV(f2), IV(f3)
#define FRAME4(sub, i, w, h, fmax, f1, f2, f3, f4) \
    FRAME(4, sub, i, w, h, fmax, f4, f1), IV(f1), IV(f2), IV(f3), IV(f4)
#define FRAME5(sub, i, w, h, fmax, f1, f2, f3, f4, f5) \
    FRAME(5, sub, i, w, h, fmax, f5, f1), IV(f1), IV(f2), IV(f3), IV(f4), IV(f5)
#define FRAME5_60(sub, i, w, h) FRAME5(sub, i, w, h, 60, 60, 50, 30, 20, 10)
#define FRAME6(sub, i, w, h, fmax, fmin, f1, f2, f3, f4, f5, f6) \
    FRAME(6, sub, i, w, h, fmax, fmin, f1), IV(f1), IV(f2), IV(f3), IV(f4), IV(f5), IV(f6)
#define FRAME7(sub, i, w, h, fmax, fmin, f1, f2, f3, f4, f5, f6, f7) \
    FRAME(7, sub, i, w, h, fmax, fmin, f1), IV(f1), IV(f2), IV(f3), IV(f4), IV(f5), IV(f6), IV(f7)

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
#ifdef MS2131S_ZNXC006
#define UAC_CONTROL(istr) \
    8, 0x0B, 2, 2, 0x01, 0x02, 0, istr, \
    9, 0x04, 2, 0, 0, 0x01, 0x01, 0, istr, \
    9, 0x24, 0x01, LE16(0x0100), LE16(38), 1, 3, \
    12, 0x24, 0x02, 3, LE16(0x0602), 0, 2, LE16(0x0003), 0, 0, \
    9, 0x24, 0x03, 7, LE16(0x0101), 0, 11, 0, \
    8, 0x24, 0x06, 11, 3, 1, 0x01, 0
#else
#define UAC_CONTROL(istr) \
    8, 0x0B, 2, 2, 0x01, 0x02, 0, istr, \
    9, 0x04, 2, 0, 0, 0x01, 0x01, 0, istr, \
    9, 0x24, 0x01, LE16(0x0100), LE16(44), 1, 3, \
    12, 0x24, 0x02, 3, LE16(0x0602), 0, 6, LE16(0x0003), 0, 0, \
    9, 0x24, 0x03, 7, LE16(0x0101), 0, 11, 0, \
    14, 0x24, 0x06, 11, 3, 1, 0x01, 0, 0, 0, 0, 0, 0, 0
#endif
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

/* MEASURED C:06CB..0C78 (1454 B; z6 C:06D5..0C26, 1362 B): high speed configuration, bulk IN video EP 3. */
#ifdef MS2131S_ZNXC006
unsigned char code cfg_desc_hs[1362] = {
    9, 0x02, LE16(1362), 5, 1, 0, 0x80, 250,
#else
unsigned char code cfg_desc_hs[1454] = {
    9, 0x02, LE16(1454), 5, 1, 0, 0x80, 250,
#endif
    UVC_CONTROL(5),
    16, 0x24, 0x01, 3, LE16(1144), 0x83, 0, 3, 0, 0, 0, 1, 0, 0, 0,
    FORMAT_MJPEG(1, 11),
    FRAME5_60(0x07, 1, 1920, 1080),
    FRAME5_60(0x07, 2, 1600, 1200),
    FRAME5_60(0x07, 3, 1360, 768),
    FRAME5_60(0x07, 4, 1280, 1024),
    FRAME5_60(0x07, 5, 1280, 960),
    FRAME5_60(0x07, 6, 1280, 720),
    FRAME5_60(0x07, 7, 1024, 768),
    FRAME5_60(0x07, 8, 800, 600),
    FRAME5_60(0x07, 9, 720, 576),
    FRAME5_60(0x07, 10, 720, 480),
    FRAME5_60(0x07, 11, 640, 480),
    COLOR_MATCHING,
    FORMAT_YUY2(2, 11, 6),
    FRAME2(0x05, 1, 1920, 1080, 10, 10, 5),
    FRAME2(0x05, 2, 1600, 1200, 10, 10, 5),
    FRAME2(0x05, 3, 1360, 768, 15, 15, 8),
    FRAME2(0x05, 4, 1280, 1024, 15, 15, 8),
    FRAME2(0x05, 5, 1280, 960, 15, 15, 8),
    FRAME2(0x05, 6, 1280, 720, 25, 25, 10),
    FRAME2(0x05, 7, 1024, 768, 25, 25, 10),
    FRAME3(0x05, 8, 800, 600, 30, 30, 20, 10),
    FRAME4(0x05, 9, 720, 576, 50, 50, 25, 20, 10),
    FRAME4(0x05, 10, 720, 480, 60, 60, 30, 20, 10),
    FRAME4(0x05, 11, 640, 480, 60, 60, 30, 20, 10),
    COLOR_MATCHING,
    FORMAT_NV12(3, 3, 1),
    FRAME_BPP(3, 0x05, 1, 1920, 1080, 12, 15, 5, 15), IV(15), IV(10), IV(5),
    FRAME_BPP(5, 0x05, 2, 1280, 720, 12, 30, 5, 30), IV(30), IV(25), IV(20), IV(10), IV(5),
    FRAME_BPP(5, 0x05, 3, 800, 600, 12, 60, 10, 60), IV(60), IV(50), IV(30), IV(20), IV(10),
    COLOR_MATCHING,
    7, 0x05, 0x83, 0x02, LE16(512), 0,
    UAC_CONTROL(6),
    9, 0x04, 3, 0, 0, 0x01, 0x02, 0, 6,
#ifdef MS2131S_ZNXC006
    UAC_AS_ALT(1, 6, 2, 2, 16, 48000UL, 192),
    UAC_ENDPOINT,
#else
    UAC_AS_ALT(1, 6, 2, 3, 24, 96000UL, 576),
    UAC_ENDPOINT,
    UAC_AS_ALT(2, 6, 2, 2, 16, 48000UL, 192),
    UAC_ENDPOINT,
    UAC_AS_ALT(3, 6, 6, 2, 16, 48000UL, 576),
    UAC_ENDPOINT,
#endif
    HID_INTERFACE(4, 54),
    HID_ENDPOINT(64)
};

/* MEASURED C:0C79..0C9A (34 B): other speed configuration, HID only. */
unsigned char code other_speed_cfg[34] = {
    9, 0x07, LE16(34), 1, 1, 0, 0x80, 250,
    HID_INTERFACE(0, 23),
    HID_ENDPOINT(4)
};

/* MEASURED C:0C9B..1392 (1784 B; z6 C:0C49..12D8, 1680 B): SuperSpeed configuration, bulk IN video EP 3, bursts of 16. */
#ifdef MS2131S_ZNXC006
unsigned char code cfg_desc_ss[1680] = {
    9, 0x02, LE16(1680), 5, 1, 0, 0x80, 64,
#else
unsigned char code cfg_desc_ss[1784] = {
    9, 0x02, LE16(1784), 5, 1, 0, 0x80, 64,
#endif
    UVC_CONTROL(2),
    17, 0x24, 0x01, 4, LE16(1437), 0x83, 0, 3, 0, 0, 0, 1, 0, 0, 0, 0,
    FORMAT_YUY2(2, 10, 1),
    FRAME5_60(0x05, 1, 1920, 1080),
    FRAME5_60(0x05, 2, 1600, 1200),
    FRAME5_60(0x05, 3, 1360, 768),
    FRAME5_60(0x05, 4, 1280, 1024),
    FRAME5_60(0x05, 5, 1280, 960),
    FRAME5_60(0x05, 6, 1280, 720),
    FRAME5_60(0x05, 7, 1024, 768),
    FRAME5_60(0x05, 8, 800, 600),
    FRAME6(0x05, 9, 3840, 2160, 30, 5, 30, 25, 20, 15, 10, 5),
    FRAME5(0x05, 10, 2560, 1440, 50, 50, 30, 20, 15, 10),
    COLOR_MATCHING,
    FORMAT_MJPEG(1, 11),
    FRAME7(0x07, 1, 1920, 1080, 240, 10, 240, 144, 120, 60, 50, 30, 10),
    FRAME5_60(0x07, 2, 1600, 1200),
    FRAME5_60(0x07, 3, 1360, 768),
    FRAME5_60(0x07, 4, 1280, 1024),
    FRAME(5, 0x07, 5, 1280, 960, 60, 10, 60), IV(60), IV(30), IV(20), IV(10), IV(6),
    FRAME5_60(0x07, 6, 1280, 720),
    FRAME5_60(0x07, 7, 1024, 768),
    FRAME5_60(0x07, 8, 800, 600),
    FRAME(5, 0x07, 9, 3840, 2160, 60, 6, 60), IV(60), IV(50), IV(30), IV(25), IV(15),
    FRAME7(0x07, 10, 2560, 1440, 144, 10, 144, 120, 60, 30, 20, 10, 6),
    FRAME5_60(0x07, 11, 4096, 2160),
    COLOR_MATCHING,
    FORMAT_RGB24(4, 3, 1),
    FRAME_BPP(5, 0x05, 1, 1920, 1080, 24, 60, 10, 60), IV(60), IV(30), IV(25), IV(20), IV(10),
    FRAME_BPP(5, 0x05, 2, 1280, 720, 24, 60, 10, 60), IV(60), IV(50), IV(30), IV(20), IV(10),
    FRAME_BPP(5, 0x05, 3, 800, 600, 24, 60, 10, 60), IV(60), IV(50), IV(30), IV(20), IV(10),
    COLOR_MATCHING,
    FORMAT_NV12(3, 4, 1),
    FRAME_BPP(6, 0x05, 1, 1920, 1080, 12, 120, 10, 120), IV(120), IV(60), IV(30), IV(20), IV(10), IV(6),
    FRAME_BPP(5, 0x05, 2, 1280, 720, 12, 60, 10, 60), IV(60), IV(50), IV(30), IV(20), IV(10),
    FRAME_BPP(3, 0x05, 3, 3840, 2160, 12, 30, 10, 30), IV(30), IV(20), IV(10),
    FRAME_BPP(5, 0x05, 4, 2560, 1440, 12, 60, 10, 60), IV(60), IV(50), IV(30), IV(20), IV(10),
    COLOR_MATCHING,
    7, 0x05, 0x83, 0x02, LE16(1024), 0,
    SS_COMPANION(15, 0),
    UAC_CONTROL(4),
    9, 0x04, 3, 0, 0, 0x01, 0x02, 0, 6,
#ifdef MS2131S_ZNXC006
    UAC_AS_ALT(1, 6, 2, 2, 16, 48000UL, 192),
    SS_COMPANION(0, 192),
    UAC_ENDPOINT,
#else
    UAC_AS_ALT(1, 6, 2, 3, 24, 96000UL, 576),
    SS_COMPANION(0, 576),
    UAC_ENDPOINT,
    UAC_AS_ALT(2, 6, 2, 2, 16, 48000UL, 192),
    SS_COMPANION(0, 192),
    UAC_ENDPOINT,
    UAC_AS_ALT(3, 6, 6, 2, 16, 48000UL, 576),
    SS_COMPANION(0, 576),
    UAC_ENDPOINT,
#endif
    HID_INTERFACE(4, 54),
    HID_ENDPOINT(64),
    SS_COMPANION(0, 64)
};

#define DATE_UNKNOWN    99      /* each stamp field when __DATE__ was "???" */
#define SLOW_POLL_TICKS 4       /* timer 0 ticks */
#define LED_POLL_TICKS  10
#define MODE_LOG_ADDR   0x19000UL       /* the mode log's flash sector (usb_app.c) */

extern data unsigned int tick_count;                /* housekeeping_and_timer0.c */
extern data unsigned int uptime;

/* The UVC probe reply's dwMaxPayloadTransferSize is iso_packets * iso_mult * 1024 bytes. */
unsigned char data iso_mult;                        /* 0x4B */

extern void cpu_clock_set(unsigned char mhz);       /* slot 68, B1:D68A */
extern void timers_start(void);                     /* slot 60 */
extern void hdmi_input_start(unsigned char *cfg);   /* slot 69, B1:9845 */
extern void edid_install(unsigned char *edid);      /* slot 80 */
extern void usb_desc_stage(unsigned char mhz, unsigned char with_serial);       /* slot 72 */
extern void audio_path_apply(unsigned char *cfg);   /* slot 71 */
extern void intr_resume(void);                      /* slot 73 */
extern void pixclk_monitor(void);                   /* slot 81 */
extern bit input_state_task(void);                  /* slot 82, B1:8696 */
extern void i2c_bus_clear_api(void);                /* slot 59 */
extern void pin_mux_select(unsigned char sel);      /* slot 90 */
extern unsigned char flash_erase_api(unsigned long addr);       /* slot 58 */
extern void codec_volume_ramp(unsigned char target);
extern void plug_detect_poll(void);                 /* usb_app.c */
extern void stream_state_sync(void);
extern void status_led_poll(void);
extern void mode_key_poll(void);
extern bit mode_log_valid(void);
extern void mode_load(void);
extern void led_task(void);                         /* ram_1c82.c */
#ifdef MS2131S_ZNXC006
extern unsigned char xdata osd_state;               /* osd_logo.c */
extern void osd_logo_task(void);                    /* osd_logo.c */
#endif
extern void hdcp_default_keys(void);                /* uvc_uac_requests.c */
extern void codec_load_init_table(void);            /* usb_uvc_stream.c */

/* ---- S only, written from the image. */
/* GUESS the function names board_init and codec_init. */

/* Forward prototypes for b31s address-order definitions */
void usb_hook_nop(void);
void dev_cfg_defaults(struct dev_cfg *cfg);
void dev_cfg_alt_set(struct dev_cfg *cfg, unsigned char in_alt, unsigned char out_alt);
void board_init(void);
void codec_init(void);
void main(void);

/* MEASURED C:2851, 225 B. MS2131 main.c:_dev_cfg_defaults, edited: S stores if_hid before
 * if_ac2 (C:289C), if_ac2 is 2 (C:28A7), usb_idle_timeout 0 (C:28CA), alt_bytes 576 (block
 * C:30CD) and fills the fields S adds, alt_bytes_out 192, in_rate 96000, in_channels 2,
 * in_bits 24, out_rate 48000, out_channels 2, out_bits 16 (C:28D9..C:2904), as C:2FFD's IN alt 1
 * and OUT alt 1; lib_18 is stored last, 0 (C:292B), lib2027 1. */
/* MS2131 0x97C8. Populate struct dev_cfg (42 B on S; usb.h) with this build's endpoint map,
 * interface numbers (VC=0, VS=1, AC=2, AS_IN=3, HID=4; no AS_OUT), and initial UAC format:
 * b31s defaults to alt 1 (96 kHz 2ch 24-bit, 576 B/ms), z6 to 48 kHz 2ch 16-bit (192 B/ms). */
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
    cfg->if_ac2 = 2;
    cfg->if_as_out = IF_NONE;           /* no USB audio OUT streaming interface */
    cfg->if_hid_only = 0;
    cfg->stream_gate = 0;
    cfg->iso_packets = 1;
    cfg->ep_pair = 0;
    cfg->usb_idle_timeout = 0;          /* start-up window disabled on S */
#ifdef MS2131S_ZNXC006
    cfg->alt_bytes = 192;               /* z6: 48 kHz * 2 ch * 2 B / 1000 */
    cfg->alt_bytes_out = 192;
    cfg->in_rate = 48000;
    cfg->in_channels = 2;
    cfg->in_bits = 16;
#else
    cfg->alt_bytes = 576;               /* b31s: 96 kHz * 2 ch * 3 B / 1000 */
    cfg->alt_bytes_out = 192;
    cfg->in_rate = 96000;
    cfg->in_channels = 2;
    cfg->in_bits = 24;
#endif
    cfg->out_rate = 48000;              /* 48 kHz * 2 ch * 2 B / 1000 = 192 B */
    cfg->out_channels = 2;
    cfg->out_bits = 16;
    cfg->high_speed = 0;
    cfg->usb_hook = usb_hook_nop;
    cfg->lib_18 = 0;
}

/* MEASURED C:2FFD, 156 B. New: usb_set_interface's per alternate setting audio format, both
 * arms (C:6D32, C:6D83). Placed as def#1 after dev_cfg_defaults so LX51 opens COMMON Page 1
 * with it.
 * GUESS: function name and main.c placement.
 * Apply UAC IN/OUT alternate setting parameters to cfg (each alt_bytes = rate * ch * bits /
 * 8 / 1000, bytes per 1 ms UAC frame; note 97 s6, work/analysis/usbdesc.md):
 *   b31s IN:  alt 1 = 96 kHz 2ch 24-bit (576 B), alt 2 = 48 kHz 2ch 16-bit (192 B),
 *             alt 3 = 48 kHz 6ch 16-bit (576 B).
 *   z6   IN:  all three alts collapse to 48 kHz 2ch 16-bit (192 B).
 *   OUT:      alt 1 = 48 kHz 2ch 16-bit (192 B), alt 2 = 48 kHz 6ch 16-bit (576 B),
 *             alt 3 = 96 kHz 2ch 24-bit (576 B). */
void dev_cfg_alt_set(struct dev_cfg *cfg, unsigned char in_alt, unsigned char out_alt)
{
    switch (in_alt) {
    case 1:
#ifdef MS2131S_ZNXC006
        cfg->in_bits = 16;
        cfg->in_channels = 2;
        cfg->in_rate = 48000;
        cfg->alt_bytes = 192;
#else
        cfg->in_bits = 24;
        cfg->in_channels = 2;
        cfg->in_rate = 96000;
        cfg->alt_bytes = 576;
#endif
        break;
    case 2:
        cfg->in_bits = 16;
        cfg->in_channels = 2;
        cfg->in_rate = 48000;
        cfg->alt_bytes = 192;
        break;
    case 3:
        cfg->in_bits = 16;
#ifdef MS2131S_ZNXC006
        cfg->in_channels = 2;
        cfg->in_rate = 48000;
        cfg->alt_bytes = 192;
#else
        cfg->in_channels = 6;
        cfg->in_rate = 48000;
        cfg->alt_bytes = 576;
#endif
        break;
    }
    switch (out_alt) {
    case 1:
        cfg->out_rate = 48000;
        cfg->out_channels = 2;
        cfg->out_bits = 16;
        cfg->alt_bytes_out = 192;
        break;
    case 2:
        cfg->out_rate = 48000;
        cfg->out_channels = 6;
        cfg->out_bits = 16;
        cfg->alt_bytes_out = 576;
        break;
    case 3:
        cfg->out_rate = 96000;
        cfg->out_channels = 2;
        cfg->out_bits = 24;
        cfg->alt_bytes_out = 576;
        break;
    }
}

/* MEASURED C:30D6, 28 B. New: set CPU clock to 48 MHz (slot 68), start timer 0 and timer 1
 * (slot 60; note 97 s6), then initialise board GPIOs: P1.5/P1.6 and P3.1 high/input with
 * SFR A1/B1 bits set, and P2.0/P3.0 low/output for the WS2812 LED data pin. */
/* GUESS what P1.5, P1.6 and P3.1 wire to on the board; P2.0/P3.0 is the LED line (ram_1c82.c). */
void board_init(void)
{
    cpu_clock_set(48);                  /* 48 MHz via PLL instance 0 + SFR 0xFC = 1 (note 97 s6) */
    timers_start();                     /* S cpu_clock_set does not restart timers */
    p1_5 = 1;
    P1_DIR |= 0x20;
    p1_6 = 1;
    P1_DIR |= 0x40;
    led_data_dir = 0;                   /* P3.0 output, P2.0 low idle for WS2812 LED strip */
    led_data = 0;
    p3_1 = 1;
    P3_DIR |= 0x02;
}

/* MEASURED C:30F2, 524 B. MS2131 main.c:main, edited by the bytes: fwdate_mark is 1 (b31s,
 * C:3117) or 11 (z6); both locals have initialisers (?C?COPY of 2 and 5 bytes from C:1393 and
 * C:1395); bring-up is board_init, hdmi_input_start, edid_install, hdcp_default_keys, delays,
 * iso_mult 16 (C:3284), usb_desc_stage(150, 0), audio_path_apply({6, 0/1, 0, 0, 0}), 0xD2A1
 * bit 2 cleared, interrupts on, 500 units wait, codec_init, then flash mode log load/erase.
 * Main loop runs pixclk_monitor (gated on osd_state != 1 in z6), input_state_task every 4
 * ticks, status_led/plug_detect/mode_key every 10 uptime ticks, stream_state_sync, led_task,
 * and (z6) osd_logo_task while TIMER0_EN is nonzero. */
/* MS2131 0x53A3. Decode the build stamp into X:1FC0..1FC3, bring up clocks/HDMI/USB/codec,
 * and run the foreground poll loop; src/ms2131/main.c documents the stamp decode idioms. */
void main(void)
{
    char day_ch;
    unsigned char hdmi_cfg[2] = { 0, 0 };   /* X:1B86 */
    unsigned char path[5] = { 0, 0, 0, 0, 0 };      /* X:1B88 */

#ifdef MS2131S_ZNXC006
    fwdate_mark = 11;                   /* z6 firmware variant marker at X:1FC0 */
#else
    fwdate_mark = 1;                    /* b31s firmware marker at X:1FC0 */
#endif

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

    /* 0x30, not '0': C51 gives a character constant char type and the comparison then
     * comes out unsigned. The firmware compares signed, so the stamp characters are
     * signed char and the constant is an int. */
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
    path[0] = 6;                        /* S audio route record (note 92) */
#ifdef MS2131S_ZNXC006
    path[1] = 1;
#else
    path[1] = 0;
#endif
    path[2] = 0;
    path[3] = 0;
    path[4] = 0;
    audio_path_apply(path);
    XBYTE[0xD2A1] &= ~0x04;             /* codec builds only; bit 2 meaning unknown (note 92) */
    intr_resume();                      /* enable global interrupts (EA = 1) */
    spin2(250);
    spin2(250);
    codec_init();                       /* CJC8988 I2C init + volume ramp */
    if (!mode_log_valid())
        flash_erase_api(MODE_LOG_ADDR); /* wipe invalid LED/mode log sector at 0x19000 */
    else
        mode_load();                    /* restore saved LED/mode state from flash 0x19000 */

    for (;;) {
#ifdef MS2131S_ZNXC006
        if (osd_state != 1)             /* skip pixclk_monitor when OSD_STATE_SUPPRESS (1) */
            pixclk_monitor();
#else
        pixclk_monitor();
#endif
        if (tick_count >= SLOW_POLL_TICKS) {
            input_state_task();
            tick_count = 0;
        }
        if (uptime >= LED_POLL_TICKS) {
            status_led_poll();
            plug_detect_poll();
            mode_key_poll();
            uptime = 0;
        }
        stream_state_sync();
        led_task();
#ifdef MS2131S_ZNXC006
        if (XBYTE[TIMER0_EN] != 0)      /* suspended by host flash tool via 0xF051 = 0 */
            osd_logo_task();
#endif
    }
}

/* MEASURED C:3425, 27 B. New: save PIN_MUX (X:1B8D), clear the bit-banged I2C bus (slot 59),
 * switch pads to codec I2C (pin_mux_select(2)), load the 29-pair CJC8988 register table,
 * ramp output volume regs 0x15/0x17 to 0xE8 (b31s) or 0xE0 (z6), then restore PIN_MUX. */
void codec_init(void)
{
    unsigned char mux = XBYTE[PIN_MUX];

    i2c_bus_clear_api();
    pin_mux_select(2);                  /* mux GPIO2..5 away from SPI for bit-banged codec I2C */
    codec_load_init_table();
#ifdef MS2131S_ZNXC006
    codec_volume_ramp(0xE0);            /* z6 target gain */
#else
    codec_volume_ramp(0xE8);            /* b31s target gain */
#endif
    XBYTE[PIN_MUX] = mux;
}

/* MEASURED C:0009, 1 B. MS2131 main.c:usb_hook_nop: a RET LX51 puts in the vector gap, as
 * cmd_ignore at C:000A; dev_cfg_defaults stores its address (FF:0009, C:290D). */
/* MS2131 0xF119. The default usb_hook: nothing. */
void usb_hook_nop(void)
{
}
