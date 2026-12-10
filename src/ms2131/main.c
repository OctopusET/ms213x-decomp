/* MS2131 firmware, matching reconstruction: main, the firmware's entry point.
 *
 * THE VENDOR'S ENTRY MODULE (round 108 partition, work/analysis/88). Three functions and the
 * common block segment C51 lifts out of them:
 *
 *   0x53A3  main                472 bytes
 *   0x97C8  dev_cfg_defaults    179 bytes
 *   0xF119  usb_hook_nop        1 byte, a RET; only dev_cfg_defaults takes its address
 *   0xD182  Com, 69 bytes, entries 0xD182 0xD199 0xD1A5 0xD1AF 0xD1B6 0xD1BD
 *
 * and ?CO?MAIN, 3136 bytes at 0x001E: the build stamp, the default EDID and the USB tables
 * and descriptors, in image order. Their readers are in other modules; owning them here is
 * parsimony, not proof: an unpinned CONST segment goes to the size sorted tail at 0xF11E.
 *
 * MS2131_LIB2027 (lib 0x525D main 502, 0x9471 dev_cfg_defaults 189, Com 0xD483): a changed
 * bring-up and poll loop, and the extra dev_cfg byte; ?CO?MAIN is 3152 bytes, its stamp, EDID
 * and descriptors under guards. lib adds audio_route_8_set at 0x0006, the vector gap, its one
 * caller main.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, for every row. OMF2 is load
 * bearing: under OMF51 C51 leaves jump widths to the linker and reserves three bytes for
 * edges main takes as SJMP. LARGE is load bearing: dev_cfg_defaults' pointer parameter lives
 * at XDATA 0x1AB0, which the Com entry 0xD199 reloads, and main's frame (hdmi_cfg) at 0x1AA4.
 *
 * RAM. ?XD?MAIN is the 64 byte info block 0x1FC0-0x1FFF, up to ?XD?HDMI_INPUT at 0x2000.
 * iso_mult, D:0x4B, is defined here; main is its only writer.
 *
 * WHAT MAIN DOES:
 *   1. Decode the build stamp, the __DATE__ string at CODE 0x001E, into fwdate_year (mod
 *      100), fwdate_mo_1to12 and fwdate_day, 99 in each when the stamp is the '?'
 *      placeholder. The host reads them back over the vendor command channel.
 *   2. Bring the part up once: GPIO, pads, the HDMI input, the output mode and pin straps,
 *      the default EDID into the descriptor set and the DDC RAM, the HDCP keys, the audio
 *      codec table, the USB descriptors, then interrupts on.
 *   3. Loop forever: pixclk_monitor every pass, input_state_task and plug_detect_poll every
 *      fourth timer tick, stream_state_sync (which tail jumps to housekeeping_pass) last.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY. The stamp decode is two thirds of main and all
 * of its difficulty.
 *   The stamp is the string literal BD indexed in place, not a named code array. C51 folds a
 *       named array's constant index into MOV DPTR,#sym+k, five bytes, under the block
 *       extractor's six byte floor, so the image's date blocks 0xD182..0xD1BD never form;
 *       500 measured builds, none at 472 (work/analysis/78, rounds 72 to 98). Indexed in place
 *       C51 walks the literal's address and emits the image's MOV A,#LOW / ADD A,#k sites.
 *   The month is a ?: ladder testing the fewest characters that separate the twelve month
 *       abbreviations, as the image does. Its artifacts (the doubled register store in seven
 *       arms, the per arm refetch of BD[0]) come only from a conditional expression.
 *   The day digits compare against 0x30, not '0': see there.
 * The per round measurements behind this are in git: git show 8ed2513c:src/ms2131/main.c.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "video.h"
#include "usb.h"

/* 0x001E, the build stamp: the vendor build's __DATE__, copied from the image. */
#ifdef MS2131_LIB2027
#define BD "Dec 05 2025"
#else
#define BD "Dec 16 2023"
#endif

/* 0x002A, the default EDID handed to both the parser and the RAM loader: E-EDID 1.3 block 0
 * and one CTA-861 extension. Each block ends in the byte that makes its sum 0 mod 256. */
#ifdef MS2131_LIB2027
/* lib: the NanoKVM-USB EDID; another ID and name, two more SVDs, DTD 1 with sync flags */
#define EDID_ID(o) \
    o(0x4e) o(0x04) o(0x02) o(0x33) o(0x9e) o(0x00) o(0x00) o(0x00) /* "SPD", product 0x3302, serial */ \
    o(0x02) o(0x24) /* week 2 of 2026 */
#define EDID_NAME(o) /* "NanoKVM-USB" */ \
    o(0x4e) o(0x61) o(0x6e) o(0x6f) o(0x4b) o(0x56) o(0x4d) o(0x2d) o(0x55) o(0x53) o(0x42) \
    o(0x0a) o(0x20)
#define EDID_CTA(o) \
    o(0x02) o(0x03) o(0x34) o(0x70) /* CTA-861 rev 3, DTDs at 0x34, audio, YCbCr 4:4:4 and 4:2:2 */ \
    o(0x52) o(0x10) o(0x1f) o(0x22) o(0x21) o(0x20) o(0x3f) o(0x40) /* video, 18 SVDs */ \
    o(0x04) o(0x13) o(0x3e) o(0x3d) o(0x3c) o(0x2f) o(0x29) o(0x5f) \
    o(0x64) o(0x05) o(0x14) \
    o(0x23) o(0x09) o(0x07) o(0x07) /* audio, LPCM 2 ch, 32/44.1/48 kHz, 16/20/24 bit */ \
    o(0x83) o(0x01) o(0x00) o(0x00) /* speaker allocation, FL/FR */ \
    o(0x6e) o(0x03) o(0x0c) o(0x00) o(0x10) o(0x00) o(0x00) o(0x3c) /* HDMI VSDB, 00-0C-03, 1.0.0.0 */ \
    o(0x20) o(0x00) o(0x80) o(0x01) o(0x02) o(0x03) o(0x04) \
    o(0xe5) o(0x0e) o(0x61) o(0x60) o(0x66) o(0x65) /* YCbCr 4:2:0 video */ \
    o(0x6a) o(0x5e) o(0x00) o(0xa0) o(0xa0) o(0xa0) o(0x29) o(0x50) /* DTD 2560x1440 60 Hz */ \
    o(0x30) o(0x20) o(0x25) o(0x00) o(0xb0) o(0x13) o(0x32) o(0x00) \
    o(0x00) o(0x18) \
    o(0x19) o(0x64) o(0x00) o(0x80) o(0xa3) o(0xa0) o(0x2c) o(0x50) /* DTD 2560x1440 50 Hz */ \
    o(0xb0) o(0x10) o(0x35) o(0x10) o(0xb0) o(0x13) o(0x32) o(0x00) \
    o(0x00) o(0x00) \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) /* padding */ \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00)
#else
#define EDID_ID(o) \
    o(0x21) o(0x57) o(0x31) o(0x21) o(0x16) o(0xb1) o(0x34) o(0x01) /* "HJW", product 0x2131, serial */ \
    o(0x10) o(0x21) /* week 16 of 2023 */
#define EDID_NAME(o) /* "HDMI TO USB" */ \
    o(0x48) o(0x44) o(0x4d) o(0x49) o(0x20) o(0x54) o(0x4f) o(0x20) o(0x55) o(0x53) o(0x42) \
    o(0x0a) o(0x20)
#define EDID_CTA(o) \
    o(0x02) o(0x03) o(0x32) o(0x72) /* CTA-861 rev 3, DTDs at 0x32, audio, YCbCr 4:4:4 and 4:2:2, 2 native */ \
    o(0x50) o(0x10) o(0x1f) o(0x22) o(0x49) o(0x20) o(0x3f) o(0x40) /* video, 16 SVDs */ \
    o(0x04) o(0x13) o(0x3e) o(0x3d) o(0x3c) o(0x2f) o(0x29) o(0x5f) \
    o(0x64) \
    o(0x23) o(0x09) o(0x07) o(0x07) /* audio, LPCM 2 ch, 32/44.1/48 kHz, 16/20/24 bit */ \
    o(0x83) o(0x01) o(0x00) o(0x00) /* speaker allocation, FL/FR */ \
    o(0x6e) o(0x03) o(0x0c) o(0x00) o(0x10) o(0x00) o(0x00) o(0x3c) /* HDMI VSDB, 00-0C-03, 1.0.0.0 */ \
    o(0x20) o(0x00) o(0x80) o(0x01) o(0x02) o(0x03) o(0x04) \
    o(0xe5) o(0x0e) o(0x61) o(0x60) o(0x66) o(0x65) /* YCbCr 4:2:0 video */ \
    o(0x6a) o(0x5e) o(0x00) o(0xa0) o(0xa0) o(0xa0) o(0x29) o(0x50) /* DTD 2560x1440 60 Hz */ \
    o(0x30) o(0x20) o(0x25) o(0x00) o(0xb0) o(0x13) o(0x32) o(0x00) \
    o(0x00) o(0x00) \
    o(0x19) o(0x64) o(0x00) o(0x80) o(0xa3) o(0xa0) o(0x2c) o(0x50) /* DTD 2560x1440 50 Hz */ \
    o(0xb0) o(0x10) o(0x35) o(0x10) o(0xb0) o(0x13) o(0x32) o(0x00) \
    o(0x00) o(0x00) \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) /* padding */ \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) \
    o(0x00)
#endif
#define EDID_BLOCK0(o) \
    o(0x00) o(0xff) o(0xff) o(0xff) o(0xff) o(0xff) o(0xff) o(0x00) /* header */ \
    EDID_ID(o) \
    o(0x01) o(0x03) /* version 1.3 */ \
    o(0x80) o(0x46) o(0x27) o(0x78) o(0x02) /* digital, 70 x 39 cm, gamma 2.2, features */ \
    o(0x28) o(0x95) o(0xa7) o(0x55) o(0x4e) o(0xa3) o(0x26) o(0x0f) /* chromaticity */ \
    o(0x50) o(0x54) \
    o(0x21) o(0x08) o(0x00) /* established timings */ \
    o(0xd1) o(0xc0) o(0x81) o(0xc0) o(0x01) o(0x00) o(0x01) o(0x00) /* standard timings */ \
    o(0x01) o(0x00) o(0x01) o(0x00) o(0x01) o(0x00) o(0x01) o(0x00) \
    o(0x02) o(0x3a) o(0x80) o(0x18) o(0x71) o(0x38) o(0x2d) o(0x40) /* 1920x1080 60 Hz, 148.5 MHz */ \
    o(0x58) o(0x2c) o(0x45) o(0x00) o(0xc4) o(0x8e) o(0x21) o(0x00) \
    o(0x00) o(0x1e) \
    o(0x00) o(0x00) o(0x00) o(0xfd) o(0x00) o(0x18) o(0x90) o(0x1e) /* range limits */ \
    o(0xde) o(0x1e) o(0x00) o(0x0a) o(0x20) o(0x20) o(0x20) o(0x20) \
    o(0x20) o(0x20) \
    o(0x00) o(0x00) o(0x00) o(0xfc) o(0x00) EDID_NAME(o) /* name */ \
    o(0x00) o(0x00) o(0x00) o(0x10) o(0x00) o(0x00) o(0x00) o(0x00) /* dummy */ \
    o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) o(0x00) \
    o(0x00) o(0x00) \
    o(0x01) /* one extension */
#define EDID_BYTE(x) x,
#define EDID_SUM(x) + x

static code unsigned char edid_default[256] = {
    EDID_BLOCK0(EDID_BYTE) (unsigned char)-(0 EDID_BLOCK0(EDID_SUM)),
    EDID_CTA(EDID_BYTE) (unsigned char)-(0 EDID_CTA(EDID_SUM))
};

/* 0x012A, HS isochronous wMaxPacketSize by VS alternate setting 1..3: bits 12:11 the
 * additional transactions per microframe, bits 10:0 the size. */
#define ISO_MPS(n, size) ((((n) - 1) << 11) | (size))
unsigned int code vs_maxpacket[3] = { ISO_MPS(1, 800), ISO_MPS(2, 1024), ISO_MPS(3, 1024) };

/* SuperSpeed frame 2, in frame_sizes and cfg_desc_ss. */
#ifdef MS2131_LIB2027
/* lib: 1600x1200 at the 60 Hz rates, as the others */
#define SS2_W 1600
#define SS2_H 1200
#define SS_FRAME2(sub) FRAME5_60(sub, 2, SS2_W, SS2_H)
#define SS_CFG_LEN      1320
#define SS_VS_LEN       1077
#else
#define SS2_W 2560
#define SS2_H 1440
#define SS_FRAME2(sub) FRAME3(sub, 2, SS2_W, SS2_H, 30, 30, 20, 10)
#define SS_CFG_LEN      1304
#define SS_VS_LEN       1061
#endif

/* 0x0130, the frames of the four VS formats, by bFrameIndex - 1: SS format 2 and 1, HS
 * format 2 and 1. The second frame is the only one that differs by speed. */
#define FRAME_SIZES(w2, h2) { \
    { 1920, 1080 }, { w2, h2 }, { 1360, 768 }, { 1280, 1024 }, { 1280, 960 }, { 1280, 720 }, \
    { 1024, 768 }, { 800, 600 }, { 720, 576 }, { 720, 480 }, { 640, 480 } }
struct frame_size code frame_sizes[4][11] = {
    FRAME_SIZES(SS2_W, SS2_H), FRAME_SIZES(SS2_W, SS2_H),
    FRAME_SIZES(1600, 1200), FRAME_SIZES(1600, 1200)
};

#define LE16(x) (unsigned char)(x), (unsigned char)((x) >> 8)

/* 0x01E0, string 0: LANGID 0x0409, English (US) */
unsigned char code str_langid[4] = { 4, 3, LE16(0x0409) };

/* 0x01E4, BOS: USB 2.0 extension (LPM + BESL) and SuperSpeed device capability (FS, HS, SS;
 * full function from FS). */
unsigned char code bos_desc[22] = {
    5, 0x0F, LE16(22), 2,                                       /* BOS header, 2 dev caps */
    7, 0x10, 0x02, 0x06, 0x00, 0x00, 0x00,                      /* USB 2.0 Ext: LPM|BESL (0x06) */
    10, 0x10, 0x03, 0x00, LE16(0x000E), 1, 0, LE16(0)           /* SS Cap: FS|HS|SS (0x0E), U1/U2=0 */
};

/* 0x01FA, device qualifier: USB 2.0, IAD class triple (EF/02/01), 64 byte EP0, 1 config */
#define DEV_QUAL { 10, 6, LE16(0x0200), 0xEF, 0x02, 0x01, 64, 1, 0 }
unsigned char code dev_qual_desc[10] = DEV_QUAL;
/* 0x0204, a second copy nothing reads */
unsigned char code dev_qual_desc_copy[10] = DEV_QUAL;

/* 0x020E, HID report: vendor page 0xFF00, usages 1..2, 8 x 8 bit feature */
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

/* 0x0225, HID report: vendor page 0xFF00, feature reports 1, 2, 3 of 8, 63 and 4095 bytes */
#define HID_VENDOR_FEATURE(id) 0x85, id, 0x15, 0x00, 0x26, LE16(0x00FF), 0x75, 0x08
unsigned char code hid_report_vs[54] = {
    0x06, LE16(0xFF00), 0x09, 0x01, 0xA1, 0x01,
    HID_VENDOR_FEATURE(1), 0x95, 8, 0x09, 0x01, 0xB1, 0x02,
    HID_VENDOR_FEATURE(2), 0x95, 63, 0x09, 0x01, 0xB1, 0x02,
    HID_VENDOR_FEATURE(3), 0x96, LE16(4095), 0x09, 0x01, 0xB1, 0x02,
    0xC0
};

/* 0x025B, configuration: one HID interface, no endpoints, bus powered, 128 mA */
unsigned char code cfg_desc_hid[27] = {
    9, 2, LE16(27), 1, 1, 0, 0x80, 64,
    9, 4, 0, 0, 0, 3, 0, 0, 0,
    9, 0x21, LE16(0x0110), 0x21, 1, 0x22, LE16(54)
};

#define LE24(x) (unsigned char)(x), (unsigned char)((x) >> 8), (unsigned char)((x) >> 16)
#define LE32(x) LE24(x), (unsigned char)((unsigned long)(x) >> 24)

/* UVC 1.0: IAD, VideoControl interface 0, camera terminal 1, processing unit 2
 * (brightness, contrast, hue, saturation), output terminal 3. */
#define UVC_CONTROL(istr) \
    8, 0x0B, 0, 2, 0x0E, 0x03, 0, istr, \
    9, 0x04, 0, 0, 0, 0x0E, 0x01, 0, istr, \
    13, 0x24, 0x01, LE16(0x0100), LE16(51), LE32(125000000UL), 1, 1, \
    18, 0x24, 0x02, 1, LE16(0x0201), 0, 0, LE16(0), LE16(0), LE16(0), 3, 0, 0, 0, \
    11, 0x24, 0x05, 2, 1, LE16(0x4000), 2, LE16(0x000F), 0, \
    9, 0x24, 0x03, 3, LE16(0x0101), 0, 2, 0, \
    9, 0x04, 1, 0, 1, 0x0E, 0x02, 0, 0

/* A frame descriptor, subtype 0x05 (uncompressed) or 0x07 (MJPEG), with n discrete rates,
 * the first the default and the last the lowest. Bit rates count 16 bits a pixel. */
#define IV(f) LE32(10000000UL / (f))
#define BITRATE(w, h, f) ((unsigned long)(w) * (h) * 16 * (f))
#define FRAME(n, sub, i, w, h, fmax, fmin, fdef) \
    26 + 4 * (n), 0x24, sub, i, 0, LE16(w), LE16(h), LE32(BITRATE(w, h, fmin)), \
    LE32(BITRATE(w, h, fmax)), LE32((unsigned long)(w) * (h) * 2), IV(fdef), n
#define FRAME2(sub, i, w, h, fmax, f1, f2) FRAME(2, sub, i, w, h, fmax, f2, f1), IV(f1), IV(f2)
#define FRAME3(sub, i, w, h, fmax, f1, f2, f3) \
    FRAME(3, sub, i, w, h, fmax, f3, f1), IV(f1), IV(f2), IV(f3)
#define FRAME4(sub, i, w, h, fmax, f1, f2, f3, f4) \
    FRAME(4, sub, i, w, h, fmax, f4, f1), IV(f1), IV(f2), IV(f3), IV(f4)
#define FRAME5(sub, i, w, h, fmax, f1, f2, f3, f4, f5) \
    FRAME(5, sub, i, w, h, fmax, f5, f1), IV(f1), IV(f2), IV(f3), IV(f4), IV(f5)
#define FRAME5_60(sub, i, w, h) FRAME5(sub, i, w, h, 60, 60, 50, 30, 20, 10)

#define FORMAT_MJPEG(i, nframes) 11, 0x24, 0x06, i, nframes, 1, 1, 0, 0, 0, 0
#define FORMAT_YUY2(i, nframes, fdef) \
    27, 0x24, 0x04, i, nframes, 'Y', 'U', 'Y', '2', 0x00, 0x00, 0x10, 0x00, \
    0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71, 16, fdef, 0, 0, 0, 0
#ifdef MS2131_LIB2027
/* lib: matrix coefficients BT.709, and the audio endpoint asynchronous */
#define CM_MATRIX       1
#define UAC_EP_ATTR     0x05
#else
#define CM_MATRIX       4       /* SMPTE 170M */
#define UAC_EP_ATTR     0x0D    /* isochronous, synchronous */
#endif
#define COLOR_MATCHING 6, 0x24, 0x0D, 1, 1, CM_MATRIX

/* UAC 1.0: IAD, AudioControl interface 2, input terminal 1 (digital audio interface),
 * feature unit 2 (mute), output terminal 3; AudioStreaming interface 3, alt 1 PCM, 2 ch,
 * 16 bit, 48 kHz on isochronous IN endpoint 2. */
#define UAC_CONTROL(istr) \
    8, 0x0B, 2, 2, 0x01, 0x02, 0, istr, \
    9, 0x04, 2, 0, 0, 0x01, 0x01, 0, istr, \
    9, 0x24, 0x01, LE16(0x0100), LE16(38), 1, 3, \
    12, 0x24, 0x02, 1, LE16(0x0602), 0, 2, LE16(0x0003), 0, 0, \
    8, 0x24, 0x06, 2, 1, 1, 0x01, 0, \
    9, 0x24, 0x03, 3, LE16(0x0101), 0, 2, 0
#define UAC_STREAMING(istr) \
    9, 0x04, 3, 0, 0, 0x01, 0x02, 0, istr, \
    9, 0x04, 3, 1, 1, 0x01, 0x02, 0, istr, \
    7, 0x24, 0x01, 3, 0, LE16(0x0001), \
    11, 0x24, 0x02, 1, 2, 2, 16, 1, LE24(48000UL), \
    9, 0x05, 0x82, UAC_EP_ATTR, LE16(192), 4, 0, 0
#define UAC_ENDPOINT 7, 0x25, 0x01, 0, 0, LE16(0)

/* HID interface n, report descriptor hid_report_alt; interrupt IN endpoint 4. */
#define HID_INTERFACE(n) \
    9, 0x04, n, 0, 1, 0x03, 0, 0, 0, \
    9, 0x21, LE16(0x0110), 0x21, 1, 0x22, LE16(23)
#define HID_ENDPOINT(maxp) 7, 0x05, 0x84, 0x03, LE16(maxp), 16

/* 0x0276, high speed configuration: video on bulk IN endpoint 3 */
unsigned char code cfg_desc_hs[1198] = {
    9, 0x02, LE16(1198), 5, 1, 0, 0x80, 250,
    UVC_CONTROL(5),
    15, 0x24, 0x01, 2, LE16(973), 0x83, 0, 3, 0, 0, 0, 1, 0, 0,
    FORMAT_MJPEG(1, 11),
    FRAME5(0x07, 1, 1920, 1080, 60, 50, 30, 25, 20, 10),
    FRAME5(0x07, 2, 1600, 1200, 60, 50, 30, 25, 20, 10),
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
    FRAME2(0x05, 6, 1280, 720, 20, 20, 10),
    FRAME2(0x05, 7, 1024, 768, 20, 20, 10),
    FRAME3(0x05, 8, 800, 600, 30, 30, 20, 10),
    FRAME4(0x05, 9, 720, 576, 50, 50, 25, 20, 10),
    FRAME4(0x05, 10, 720, 480, 60, 60, 30, 20, 10),
    FRAME4(0x05, 11, 640, 480, 60, 60, 30, 20, 10),
    COLOR_MATCHING,
    7, 0x05, 0x83, 0x02, LE16(512), 0,
    UAC_CONTROL(6),
    UAC_STREAMING(6),
    UAC_ENDPOINT,
    HID_INTERFACE(4),
    HID_ENDPOINT(64)
};

/* 0x0724, other speed configuration: HID only */
unsigned char code other_speed_cfg[34] = {
    9, 0x07, LE16(34), 1, 1, 0, 0x80, 250,
    HID_INTERFACE(0),
    HID_ENDPOINT(4)
};

#define SS_COMPANION(burst, bytes) 6, 0x30, burst, 0, LE16(bytes)
#define SS_FRAMES(sub) \
    FRAME5_60(sub, 1, 1920, 1080), \
    SS_FRAME2(sub), \
    FRAME5_60(sub, 3, 1360, 768), \
    FRAME5_60(sub, 4, 1280, 1024), \
    FRAME5_60(sub, 5, 1280, 960), \
    FRAME5_60(sub, 6, 1280, 720), \
    FRAME5_60(sub, 7, 1024, 768), \
    FRAME5_60(sub, 8, 800, 600), \
    FRAME5_60(sub, 9, 720, 576), \
    FRAME5_60(sub, 10, 720, 480), \
    FRAME5_60(sub, 11, 640, 480)

/* 0x0746, SuperSpeed configuration: 512 mA, video on bulk IN endpoint 3, bursts of 16 */
unsigned char code cfg_desc_ss[SS_CFG_LEN] = {
    9, 0x02, LE16(SS_CFG_LEN), 5, 1, 0, 0x80, 64,
    UVC_CONTROL(2),
    15, 0x24, 0x01, 2, LE16(SS_VS_LEN), 0x83, 0, 3, 0, 0, 0, 1, 0, 0,
    FORMAT_YUY2(2, 11, 1),
    SS_FRAMES(0x05),
    COLOR_MATCHING,
    FORMAT_MJPEG(1, 11),
    SS_FRAMES(0x07),
    COLOR_MATCHING,
    7, 0x05, 0x83, 0x02, LE16(1024), 0,
    SS_COMPANION(15, 0),
    UAC_CONTROL(4),
    UAC_STREAMING(4),
    SS_COMPANION(0, 192),
    UAC_ENDPOINT,
    HID_INTERFACE(4),
    HID_ENDPOINT(64),
    SS_COMPANION(0, 64)
};

/* ?XD?MAIN, the 64 byte info block at 0x1FC0 (anchors.txt pins it): the build stamp main
 * publishes for the host, then the mirror of the 0x30 byte flash header that the boot path
 * places at 0x1FD0 (work/analysis/10-container-spec.md 5.1, 7.2). STARTUP clears only IDATA,
 * so none has an initialiser. C51 orders them by the sum of the name's characters mod 127
 * (work/analysis/91); each name sums higher than the one before it, so a rename must keep
 * the order (fwdate_mo_1to12 23, fh_flags_stamp 73). */
static xdata unsigned char fwdate_mark;        /* 0x1FC0, FWDATE_MARK; meaning unknown */
static xdata unsigned char fwdate_year;        /* 0x1FC1, year mod 100 */
static xdata unsigned char fwdate_mo_1to12;    /* 0x1FC2 */
static xdata unsigned char fwdate_day;         /* 0x1FC3 */
xdata unsigned char fh_rsvd0[16];              /* 0x1FC4, never read; ends in header magic */
xdata unsigned char fh_vend_h;                 /* 0x1FD4, USB vendor id, 0xFFFF: built in */
xdata unsigned char fh_vend_l;                 /* 0x1FD5 */
xdata unsigned char fh_prod_h;                 /* 0x1FD6, USB product id, the same */
xdata unsigned char fh_prod_l;                 /* 0x1FD7 */
xdata unsigned char fh_flags_stamp[8];         /* 0x1FD8, header flags, stamp; never read */
xdata unsigned char fh_video[16];              /* 0x1FE0, length, ASCII; 0xFF: built in */
xdata unsigned char fh_sound[16];              /* 0x1FF0, the audio function's, the same */

#ifdef MS2131_LIB2027
#define FWDATE_MARK     0       /* lib writes 0 */
#else
#define FWDATE_MARK     0x22    /* other builds write 6 (10-container-spec.md V6) */
#endif
#define DATE_UNKNOWN    99      /* each stamp field when __DATE__ was "???" */
#define SLOW_POLL_TICKS 4       /* timer 0 ticks; 20 ms if a tick is 5 ms */

/* housekeeping_and_timer0.c's, advanced by its timer interrupt. */
extern data unsigned int tick_count;           /* 0x2C */

/* The UVC probe reply's dwMaxPayloadTransferSize is iso_packets * iso_mult * 1024 bytes. */
unsigned char data iso_mult;                   /* 0x4B */

extern void gpio_init(void);                        /* 0xED76 */
extern void pad_f01d_low_init(void);                /* 0xEE1B */
extern void hdmi_input_start(unsigned char *cfg);    /* 0x7DA8 */
extern void audio_init(unsigned char mode);        /* 0xC583 */
extern void ddc_f065_bit4_set(unsigned char on);              /* 0xEDAF */
extern void i2s1_route_set(unsigned char n);        /* 0xF0FF */
extern void edid_install(unsigned char *edid);      /* 0xE9E6 */
extern void hdcp_strap_load(void);             /* 0xEA02 */
extern void edid_ram_load(unsigned char *src);      /* 0xEF2B */
extern void codec_load_init_table(void);            /* 0xCA27 */
extern void usb_desc_stage(void);                          /* 0x3D4F */
extern void intr_resume(void);                      /* 0xF0F9 */
extern void pixclk_monitor(void);                          /* 0x6F23 */
extern bit input_state_task(void);                           /* 0x1B03 */
extern void plug_detect_poll(void);                 /* 0xD4DF */
extern void stream_state_sync(void);                /* 0xA9DC */
#ifdef MS2131_LIB2027
#define PLUG_POLL_TICKS 10
extern data unsigned int uptime;                    /* housekeeping_and_timer0.c */
extern bit in_is_valid;                             /* hdmi_input.c */
extern void hook_flag_on(void);                     /* lib 0xF39A, audio unmute */
void audio_route_8_set(void);                       /* lib 0x0006, below */
extern void gpio0_plug_poll(void);                  /* lib 0xEC53, usb_app.c */
#endif

/* 0x53A3, 472 bytes. Decode the build stamp, bring the part up, run the poll loop; the
 * header says why the stamp decode is written as it is. */
void main(void)
{
    char c;
    unsigned char hdmi_cfg[2];      /* video status, LUT selector: main's frame, 0x1AA4 */

    fwdate_mark = FWDATE_MARK;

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
             (unsigned char)(((c = BD[4]) >= 0x30 ? (unsigned char)((c - 0x30) * 10) : 0)
                             + (unsigned char)(BD[5] - 0x30));

#ifdef MS2131_LIB2027
    /* lib: audio routed through MIX3, no codec table, unmute without input, GPIO0 plug poll */
    gpio_init();
    pad_f01d_low_init();
    hdmi_cfg[1] = 0;                            /* MJPEG LUT row 0 (Q75) */
    hdmi_cfg[0] = 0;                            /* 0xF6EA[4:0] initial status (note 96) */
    hdmi_input_start(hdmi_cfg);
    audio_init(0);                              /* mode 0: 0xF084..86 = 40 71 02 (note 96) */
    ddc_f065_bit4_set(1);                       /* 0xF005.4 + 0xF065.4; not DDC (note 96) */
    mix3_route_set(7);          /* mix3_mode HDMI RX, I2S1 IN and I2S2 IN */
    i2s1_route_set(11);         /* i2s1_mode MIX3 */
    audio_route_8_set();
    edid_install(edid_default);
    hdcp_strap_load();
    edid_ram_load(edid_default);
    spin2(200);                                 /* ~300 ms settle (200 + 100) */
    spin2(100);
    iso_mult = 15;                              /* 15360 byte payload at 1 pkt/interval */
    usb_desc_stage();
    intr_resume();

    for (;;) {
        pixclk_monitor();
        if (tick_count >= SLOW_POLL_TICKS) {
            input_state_task();
            plug_detect_poll();
            if (!in_is_valid && !(XBYTE[UNIT_OFF] & 0x10))     /* audio route on */
                hook_flag_on();
            tick_count = 0;
        }
        if (uptime >= PLUG_POLL_TICKS) {
            gpio0_plug_poll();
            uptime = 0;
        }
        stream_state_sync();
    }
#else
    gpio_init();
    pad_f01d_low_init();
    hdmi_cfg[1] = 0;                            /* MJPEG LUT row 0 (Q75) */
    hdmi_cfg[0] = 0;                            /* 0xF6EA[4:0] initial status (note 96) */
    hdmi_input_start(hdmi_cfg);
    audio_init(0);                              /* mode 0: 0xF084..86 = 40 71 02 (note 96) */
    ddc_f065_bit4_set(1);                       /* 0xF005.4 + 0xF065.4; not DDC (note 96) */
    mix3_route_set(5);          /* mix3_mode I2S2 IN and HDMI RX */
    i2s1_route_set(9);          /* audio_route_set: i2s1_mode HDMI RX (work/analysis/92) */
    edid_install(edid_default);
    hdcp_strap_load();
    edid_ram_load(edid_default);
    spin2(200);                 /* about 300 ms if delay_units counts microseconds */
    spin2(100);
    iso_mult = 15;              /* 15360 byte payload at one packet */
    codec_load_init_table();
    usb_desc_stage();
    intr_resume();

    for (;;) {
        pixclk_monitor();
        if (tick_count >= SLOW_POLL_TICKS) {
            input_state_task();
            plug_detect_poll();
            tick_count = 0;
        }
        stream_state_sync();
    }
#endif
}

/* 0xF119. The default usb_hook, which usb_f2_init calls: nothing to do in this build. */
void usb_hook_nop(void)
{
}

#define IF_NONE 0xff    /* no such interface in this build */

/* 0x97C8. Fill the USB device configuration with this build's defaults: the endpoint and
 * interface numbers of the descriptors at 0x0276 and 0x0746, no audio OUT, bulk video. */
void dev_cfg_defaults(struct dev_cfg *c)
{
    c->ep_num[0] = 1;               /* EP1 unused/reserved slot */
    c->ep_num[1] = 2;               /* EP2 IN (0x82): UAC isochronous audio */
    c->ep_num[2] = 3;               /* EP3 IN (0x83): UVC bulk video */
    c->ep_num[3] = 4;               /* EP4 IN (0x84): HID interrupt */
    c->if_vc = 0;                   /* Interface 0: VideoControl */
    c->if_vs = 1;                   /* Interface 1: VideoStreaming */
    c->if_ac = 2;                   /* Interface 2: AudioControl */
    c->if_as_in = 3;                /* Interface 3: AudioStreaming IN */
    c->if_ac2 = IF_NONE;
    c->if_as_out = IF_NONE;
    c->if_hid = 4;                  /* Interface 4: HID vendor command channel */
    c->if_hid_only = 0;             /* Interface 0 in HID-only upgrade config (0x025B) */
    c->stream_gate = 0;
    c->iso_packets = 1;
    c->ep_pair = 0;
    c->usb_idle_timeout = 100;      /* timer 0 ticks; 500 ms if a tick is 5 ms */
    c->alt_bytes = 192;             /* 48 kHz, 2 ch, 16 bit: 192 bytes a millisecond */
    c->high_speed = 0;
    c->usb_hook = usb_hook_nop;
#ifdef MS2131_LIB2027
    c->lib_18 = 1;                  /* lib: one more field, stored last */
#endif
}

#ifdef MS2131_LIB2027
/* lib 0x0006, 5 bytes, in the vector gap: audio_route_set's selector 8 (d0_block_init,
 * UNIT_OFF bit 4 on, 0xF005 bit 4), what it routes is unknown. main is the only caller. */
void audio_route_8_set(void)
{
    audio_route_set(8);
}
#endif
