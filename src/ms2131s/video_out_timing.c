/* GUESS: the S object video_out_timing.c, bank 1 (work/link/b31s/groups.txt). Members in
 * definition order, copied from src/ms2131 (video_out_timing.c): the four picture control
 * bodies. ?C_INITSEG records 75 to 94 (0 based), 0x1106..0x1119; the initialisers are the
 * image's bytes, copied.
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952), no REGFILE. */
/* INFERRED the twenty are MS2131's gains: MS2131 has three sets of four (YUV, MJPEG, the
 * working vo_* set), S five. The first set is MS2131's YUV set: its brightness and tint lie
 * at 0x1109 and 0x110A, between vo_tint and vo_saturation, where the MS2131 names' sums (10
 * and 11, work/analysis/91) put them, and its saturation and contrast at 0x110F and 0x1114
 * likewise (27, 61). */
/* MEASURED the values, 00 80 80 00 three times, F5 94 B4 00, 00 80 80 00; record 92 is
 * vo_contrast by the operand pairs of work/scratch/s3/s-layout. frame_rate_apply (B1:A61E)
 * loads the working set from 0x1110.. when the committed bFormatIndex (DATA 0x30) is 1, from
 * 0x110D.. when it is 3, from 0x1116.. when it is 4, else from 0x1109..; each order b, c, s, t
 * into 0x1107, 0x1113, 0x110C, 0x1108. */
/* MEASURED on the bench dumps (work/analysis/97-the-s-parts-first-map.md:513, 520): S's format 3
 * is NV12, format 4 RGB24; MJPEG 1, YUY2 2 as MS2131. */
/* GUESS the names of the NV12 and RGB24 sets. LAYOUT: C51 orders a module's variables by the
 * sum of the name's characters mod 127, on a tie the later first declaration first
 * (work/analysis/91); video.h declares the vo_* set first. With MS2131's twelve names the
 * eight sort as the image only in these windows: NV12 brightness 26, tint 27, saturation 59,
 * RGB24 saturation 0..8, contrast 12..25, and RGB24 brightness <= NV12 contrast < RGB24
 * tint <= 108. The names are chosen to sort, the sum at each definition. */
/* MEASURED (work/scratch/s14/V3/vo/lay2.py, lay7.py): no names of the form
 * <prefix><field word><suffix> with one field word per field fit both sets, so the words
 * differ. */
/* INFERRED MS2131's first two records here, vo_hactive and vo_htotal, are another module's in
 * S (ram_1e8c.c, records 73 and 74 at 0x1E8C), as are records 95 to 97 (ram_1e90.c): a module
 * has one XDATA segment and one run of records (work/analysis/91). */

#include "ms213x_regs.h"
#include <absacc.h>
#include "ms213x.h"
#include "video.h"
#include "usb.h"

  signed char xdata gain_brightness_yuv = 0;          /* 0x1109, 10 */
unsigned char xdata gain_contrast_yuv = 0x80;        /* 0x1114, 61 */
unsigned char xdata gain_saturation_yuv = 0x80;      /* 0x110F, 27 */
  signed char xdata gain_tint_yuv = 0;               /* 0x110A, 11 */
  signed char xdata gain_brightness_std_nv12 = 0;    /* 0x110D, 26 */
unsigned char xdata gain_cont_nv12 = 0x80;           /* 0x1117, 98 */
unsigned char xdata gain_adj_chroma_nv12 = 0x80;     /* 0x1112, 59 */
  signed char xdata gain_tint_std_nv12 = 0;          /* 0x110E, 27 */
  signed char xdata gain_brightness_rgb = 0;         /* 0x1116, 96 */
unsigned char xdata gain_contrast_rgb = 0x80;        /* 0x110B, 20 */
unsigned char xdata gain_adj_saturation_rgb = 0x80;  /* 0x1106, 3 */
  signed char xdata gain_hue_rgb = 0;                /* 0x1118, 99 */
  signed char xdata gain_brightness_mjpeg = -11;     /* 0x1110, 58 */
unsigned char xdata gain_contrast_mjpeg = 0x94;      /* 0x1119, 109 */
unsigned char xdata gain_saturation_mjpeg = 0xB4;    /* 0x1115, 75 */
  signed char xdata gain_tint_mjpeg = 0;             /* 0x1111, 59 */
  signed char xdata vo_brightness = 0;               /* 0x1107, 8 */
unsigned char xdata vo_contrast = 0x80;              /* 0x1113, 59 */
unsigned char xdata vo_saturation = 0x80;            /* 0x110C, 25 */
  signed char xdata vo_tint = 0;                     /* 0x1108, 9 */

/* The UVC picture controls. Each maps a 0..100 setting onto an 8 bit register in two linear
 * segments that meet at 50, where the output is the calibration gain. */
#define PU_MID          50      /* the setting that reproduces the gain */
#define PU_MAX          100
#define U8_TOP          255u    /* unsigned: see uvc_set_contrast in src/ms2131 */
#define S8_TOP          127
#define S8_BIAS         128     /* -128, the signed bottom, as an offset */

/* Forward prototypes for b31s address-order definitions */
void contrast_apply(unsigned char val);
void saturation_apply(unsigned char val);
void brightness_apply(signed char val);
void hue_apply(unsigned char val);

/* MEASURED B1:C85D, 66 B. MS2131 video_out_timing.c:_uvc_set_brightness, edited: renamed, and
 * S takes a signed setting, compared and widened as signed (B1:C861 XRL A,#80H; B1:C86C RLC A,
 * SUBB A,ACC); the copied text misses there, item 1/75 (step 10 round 2 part V). */
/* MEASURED reached only by the jump B1:C9A0 (from B1:A760 and the slot wrapper B1:C9A8). */
/* GUESS the name. */
/* MS2131 0xE06A, UVC PU_BRIGHTNESS_CONTROL SET_CUR. The lower segment is computed from -128 as
 * zero and biased back, which wraps to the signed register value. */
void brightness_apply(signed char val)
{
    if (val < PU_MID)
        XBYTE[BRIGHTNESS] = ((unsigned int)val * (vo_brightness + S8_BIAS) + PU_MID / 2) / PU_MID
                          + S8_BIAS;
    else if (val <= PU_MAX)
        XBYTE[BRIGHTNESS] = vo_brightness
                          + ((unsigned int)(val - PU_MID) * (S8_TOP - vo_brightness) + PU_MID / 2)
                            / PU_MID;
    pu_brightness[0] = val;
}

/* MEASURED B1:C8B1, 51 B. MS2131 video_out_timing.c:_set_hue, edited: renamed. */
/* MEASURED reached only by the jump B1:C9A6 (from B1:A778 and the slot wrapper B1:C9AE). */
/* GUESS the name. */
/* MS2131 0xE095, UVC PU_HUE_CONTROL SET_CUR. As brightness. */
void hue_apply(unsigned char val)
{
    if (val < PU_MID)
        XBYTE[HUE] = ((unsigned int)val * (vo_tint + S8_BIAS) + PU_MID / 2) / PU_MID + S8_BIAS;
    else if (val <= PU_MAX)
        XBYTE[HUE] = vo_tint
                   + ((unsigned int)(val - PU_MID) * (S8_TOP - vo_tint) + PU_MID / 2) / PU_MID;
    pu_hue[0] = val;
}

/* MEASURED B1:C904, 56 B. MS2131 video_out_timing.c:_set_saturation, edited: renamed. */
/* MEASURED reached only by the jump B1:C9A4 (from B1:A770 and the slot wrapper B1:C9AC). */
/* GUESS the name. */
/* MS2131 0xD992, UVC PU_SATURATION_CONTROL SET_CUR. 255u as in contrast_apply. */
void saturation_apply(unsigned char val)
{
    if (val < PU_MID)
        XBYTE[SATURATION] = ((unsigned int)val * vo_saturation + PU_MID / 2) / PU_MID;
    else if (val <= PU_MAX)
        XBYTE[SATURATION] = vo_saturation
                          + ((U8_TOP - vo_saturation) * (val - PU_MID) + PU_MID / 2) / PU_MID;
    pu_sat[0] = val;
}

/* MEASURED B1:C943, 63 B. MS2131 video_out_timing.c:_uvc_set_contrast, edited: renamed. */
/* MEASURED B1:C943 is reached only by the jump B1:C9A2, itself reached from frame_rate_apply
 * (B1:A768) and the slot wrapper B1:C9AA, which int1_isr's row binds as uvc_set_contrast
 * (work/link/b31s/00-place.tsv). */
/* GUESS the name. */
/* MS2131 0xD55D, UVC PU_CONTRAST_CONTROL SET_CUR. */
void contrast_apply(unsigned char val)
{
    if (val < PU_MID)
        XBYTE[CONTRAST] = ((unsigned int)val * vo_contrast * 2 + PU_MID) / PU_MAX;
    else if (val <= PU_MAX)
        XBYTE[CONTRAST] = vo_contrast
                        + ((U8_TOP - vo_contrast) * (val - PU_MID) + PU_MID / 2) / PU_MID;
    pu_contrast[0] = val;
}
