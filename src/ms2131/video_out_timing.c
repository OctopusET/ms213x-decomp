/* MS2131 firmware, matching reconstruction: the output timing and picture control module.
 *
 * THE VENDOR'S MODULE M_9F33 (round 108 partition, work/analysis/88). Six functions and the
 * common block segment C51 lifts out of them:
 *
 *   0x450F  out_timing_apply     581 bytes   output timing generator and its three windows
 *   0xC1A3  scaler_ratio_set      93         the two Q12 scale ratios and the window size
 *   0xD55D  uvc_set_contrast      63         the four UVC picture controls
 *   0xD992  set_saturation        56
 *   0xE06A  uvc_set_brightness    43
 *   0xE095  set_hue               43
 *   0x9F33  Com, 164 bytes, 16 entries, 0x9F33 to 0x9FD6
 *
 * Compiled together the six produce the image's whole Com segment, byte for byte, every entry
 * at its own offset, deficit 0, with NO stand-in. Each entry and the members that call it:
 *
 *   0x9F33  e06a e095            R6:R7 = n - 50, R2 = gain, R4:R5 = 127 - gain; falls into
 *   0x9F4A  d55d d992 e06a e095  multiply, add 25, divide by 50
 *   0x9F5B  c1a3                 store R6:R7 little endian at DPTR; falls into
 *   0x9F60  c1a3                 DPTR = the parameter slot of win; falls into
 *   0x9F63  450f c1a3            load a generic pointer at DPTR into R3:R2:R1
 *   0x9F6C  450f                 MOV R7,A; falls into
 *   0x9F6D  450f                 store the int in B:R7 at DPTR
 *   0x9F74  d55d d992            R4:R5 = n - 50, R2 = gain, R6:R7 = 255 - gain
 *   0x9F89  450f                 shift A:R7 right one and add win[VSTART]
 *   0x9F9B  e06a e095            R4:R5 = sign extended gain + 128, R6:R7 = n
 *   0x9FAD  450f                 store A then R1 at DPTR; falls into
 *   0x9FB0  450f                 store A, then read the low byte of win[V2END]
 *   0x9FB7  d55d d992 e06a e095  R3 = n, CY = n < 50
 *   0x9FBE  450f                 load t->vactive through the generic pointer
 *   0x9FC6  d55d d992            R6:R7 = n * gain
 *   0x9FD1  c1a3                 MOV DPTR,#2 / LJMP ?C?ILDOPTR, load the h field
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED), no REGFILE, for every row. CODE SMALL or COMPACT,
 * OPTIMIZE(9,SIZE) and OPTIMIZE(8) each lose the segment (C51 lifts no run below 9,
 * work/analysis/57); 10 and 11 build the same. LARGE puts the parameters and win[] in XDATA,
 * which 0x9F60, 0x9F89 and 0x9FB0 address. OMF2 and C51VER(956) change nothing.
 *
 * NO REGFILE, and none in the tree's usual 0x8000|clobber form: mask bits 8 and 9 gate DPTR
 * and bits 11 and 13 gate ACC (probe `a = 1; h(); b = 2;`, a and b adjacent: 8000 reuses
 * DPTR and A across the call, 8B00 does not), so 0x8000|clobber asserts the callee keeps
 * both. regModify (0xE4B0) keeps neither, and regClearBits and regSetBits tail jump into it.
 * With 801F records for the three, out_timing_apply misses; with 8B1F or no record, all 22
 * rows build the same.
 *
 * NAMES. set_saturation and set_hue lack the uvc_ prefix because their callers
 * (int1_picture_ctrl.c, hdmi_input.c) and the manifest spell them so, and c51match proves a
 * call operand by name: the prefix costs those two rows 8 proven bytes until the callers
 * move with it.
 *
 * RAM. The module's segment is 0x10C0-0x10CF (work/analysis/91): the two mode words and the
 * three sets of picture gains, declared in the order of their ?C_INITSEG records, 84 to 97.
 * C51 places them by (sum of name chars) mod 127, the later declared first on a tie; the
 * hash is at each definition. The one tie, 59, needs vo_contrast's extern in video.h ahead
 * of the definitions. All are public: 0x4989 (hdmi_input.c) loads the working gains from
 * the YUV or the MJPEG set, 0xC4D3 reads the working gains, fps_servo_timer1.c reads the
 * mode words. The UVC control bytes at 0x1126-0x112D are uvc_controls.c's.
 *
 * WRITTEN UNNATURALLY, both marked at their sites: the six window edges are one array, and
 * the headroom of contrast and saturation is 255u - gain.
 */

#include "ms213x_regs.h"
#include <absacc.h>
#include "ms213x.h"
#include "video.h"
#include "usb.h"

/* 0xB66B. Two ints in R6:R7 and R4:R5, result in R6:R7. */
extern unsigned int scale_ratio_q12(unsigned int a, unsigned int b);

/* Read back by the frame rate servo, so module scope and not locals. */
unsigned int xdata vo_hactive = 0;      /* 0x10C6, 48 */
unsigned int xdata vo_htotal = 0;       /* 0x10CD, 87 */

/* The six data enable edges of each OTG_WIN block, in register order: the MS7210 SDK's
 * REG_DVIN_HDE_ST, HDE_SP, VDE_OST, VDE_OSP, VDE_EST and VDE_ESP. Ends are exclusive; the
 * second field's pair is 0 when progressive. */
enum { HSTART, HEND, VSTART, VEND, V2START, V2END };
#define EDGE(blk, e)            ((blk) + 2 * (e))       /* LE16 */

#define SYNC_POL_SHIFT          4       /* SYNC_HPOS, SYNC_VPOS to OTG_CTRL bits 6:5 */

/* OTG_CTRL. Bits 6:5 take the inverted H and V polarities, as the MS7210 SDK's
 * REG_DVIN_SYNCOUT_FLIP bits 5:4 take ~u8_polarity: set for a negative sync. */
#define OTG_CTRL_INTERLACED     0x01
#define OTG_CTRL_SYNC_FLIP      0x60

/* 0x450F, one caller at 0x4B5F. Programs the output timing generator from a timing record:
 * polarity and totals, then the six window edges into the three identical register blocks
 * OTG_WIN3, OTG_WIN2 and OTG_WIN1, in that order. The MS7210 SDK's
 * ms7210drv_dvin_timing_config computes the same edges from the same VIDEOTIMING_T; its
 * second field starts at voffset + vtotal / 2 + 1, this one at voffset + (vtotal + 1) / 2.
 *
 * WRITTEN UNNATURALLY: win[] is one array, not six scalars, so both "shift right one, add
 * vstart" runs reload it from XDATA and the blocks at 0x9F89 and 0x9FBE form. As scalars
 * C51 keeps VSTART in R4:R5 across the ?C?ILDOPTR call and neither forms. */
void out_timing_apply(struct video_timing *t)
{
    unsigned char pol;
    unsigned int htotal, vtotal, hsync, vsync;
    unsigned int win[6];

    pol = ~(t->polarity << SYNC_POL_SHIFT);
    htotal = t->htotal;
    vtotal = t->vtotal;
    hsync = t->hsyncwidth;
    vsync = t->vsyncwidth;
    win[HSTART] = t->hoffset;
    win[HEND] = win[HSTART] + t->hactive;
    win[VSTART] = t->voffset;
    vo_hactive = t->hactive;
    vo_htotal = t->htotal;

    if (t->polarity & SYNC_PROGRESSIVE) {
        win[VEND] = win[VSTART] + t->vactive;
        win[V2START] = 0;
        win[V2END] = 0;
        regClearBits(OTG_CTRL, OTG_CTRL_INTERLACED);
    } else {
        win[VEND] = win[VSTART] + (t->vactive >> 1);
        win[V2START] = win[VSTART] + ((t->vtotal + 1) >> 1);
        win[V2END] = win[V2START] + (t->vactive >> 1);
        regSetBits(OTG_CTRL, OTG_CTRL_INTERLACED);
    }

    regModify(OTG_CTRL, OTG_CTRL_SYNC_FLIP, pol);

    XBYTE[OTG_HTOTAL] = htotal;
    XBYTE[OTG_HTOTAL + 1] = htotal >> 8;
    XBYTE[OTG_VTOTAL] = vtotal;
    XBYTE[OTG_VTOTAL + 1] = vtotal >> 8;
    XBYTE[OTG_HSYNC] = hsync;
    XBYTE[OTG_HSYNC + 1] = hsync >> 8;
    XBYTE[OTG_VSYNC] = vsync;
    XBYTE[OTG_VSYNC + 1] = vsync >> 8;

    XBYTE[EDGE(OTG_WIN3, HSTART)] = win[HSTART];
    XBYTE[EDGE(OTG_WIN3, HSTART) + 1] = win[HSTART] >> 8;
    XBYTE[EDGE(OTG_WIN3, HEND)] = win[HEND];
    XBYTE[EDGE(OTG_WIN3, HEND) + 1] = win[HEND] >> 8;
    XBYTE[EDGE(OTG_WIN3, VSTART)] = win[VSTART];
    XBYTE[EDGE(OTG_WIN3, VSTART) + 1] = win[VSTART] >> 8;
    XBYTE[EDGE(OTG_WIN3, VEND)] = win[VEND];
    XBYTE[EDGE(OTG_WIN3, VEND) + 1] = win[VEND] >> 8;
    XBYTE[EDGE(OTG_WIN3, V2START)] = win[V2START];
    XBYTE[EDGE(OTG_WIN3, V2START) + 1] = win[V2START] >> 8;
    XBYTE[EDGE(OTG_WIN3, V2END)] = win[V2END];
    XBYTE[EDGE(OTG_WIN3, V2END) + 1] = win[V2END] >> 8;

    XBYTE[EDGE(OTG_WIN2, HSTART)] = win[HSTART];
    XBYTE[EDGE(OTG_WIN2, HSTART) + 1] = win[HSTART] >> 8;
    XBYTE[EDGE(OTG_WIN2, HEND)] = win[HEND];
    XBYTE[EDGE(OTG_WIN2, HEND) + 1] = win[HEND] >> 8;
    XBYTE[EDGE(OTG_WIN2, VSTART)] = win[VSTART];
    XBYTE[EDGE(OTG_WIN2, VSTART) + 1] = win[VSTART] >> 8;
    XBYTE[EDGE(OTG_WIN2, VEND)] = win[VEND];
    XBYTE[EDGE(OTG_WIN2, VEND) + 1] = win[VEND] >> 8;
    XBYTE[EDGE(OTG_WIN2, V2START)] = win[V2START];
    XBYTE[EDGE(OTG_WIN2, V2START) + 1] = win[V2START] >> 8;
    XBYTE[EDGE(OTG_WIN2, V2END)] = win[V2END];
    XBYTE[EDGE(OTG_WIN2, V2END) + 1] = win[V2END] >> 8;

    XBYTE[EDGE(OTG_WIN1, HSTART)] = win[HSTART];
    XBYTE[EDGE(OTG_WIN1, HSTART) + 1] = win[HSTART] >> 8;
    XBYTE[EDGE(OTG_WIN1, HEND)] = win[HEND];
    XBYTE[EDGE(OTG_WIN1, HEND) + 1] = win[HEND] >> 8;
    XBYTE[EDGE(OTG_WIN1, VSTART)] = win[VSTART];
    XBYTE[EDGE(OTG_WIN1, VSTART) + 1] = win[VSTART] >> 8;
    XBYTE[EDGE(OTG_WIN1, VEND)] = win[VEND];
    XBYTE[EDGE(OTG_WIN1, VEND) + 1] = win[VEND] >> 8;
    XBYTE[EDGE(OTG_WIN1, V2START)] = win[V2START];
    XBYTE[EDGE(OTG_WIN1, V2START) + 1] = win[V2START] >> 8;
    XBYTE[EDGE(OTG_WIN1, V2END)] = win[V2END];
    XBYTE[EDGE(OTG_WIN1, V2END) + 1] = win[V2END] >> 8;
}

/* 0xC1A3, one caller at 0x5C67 (hdmi_input.c, after scaler_set_size). Writes the window
 * the scaler delivers and its Q12 ratio to the requested UVC frame size, which is the
 * upscale the last stage still applies, 1.0 at most (11-register-map.md V.2 R1).
 *
 * Two generic pointers. The first arrives in R1:R2:R3 and is spilled to the parameter block;
 * the caller writes the second there directly above it, so it is read back and never
 * stored. Every field is re-read through the pointer, which puts the pointer reload right
 * after each result store and folds the two into the blocks at 0x9F5B and 0x9F60. */
void scaler_ratio_set(struct frame_size *win, struct frame_size *req)
{
    unsigned int hr, vr;

    hr = scale_ratio_q12(win->width, req->width);
    XBYTE[HSCALE] = hr;
    XBYTE[HSCALE + 1] = hr >> 8;
    vr = scale_ratio_q12(win->height, req->height);
    XBYTE[VSCALE] = vr;
    XBYTE[VSCALE + 1] = vr >> 8;
    XBYTE[SCALE_WIN_W] = win->width;
    XBYTE[SCALE_WIN_W + 1] = win->width >> 8;
    XBYTE[SCALE_WIN_H] = win->height;
    XBYTE[SCALE_WIN_H + 1] = win->height >> 8;
}

/* The UVC picture controls. Each maps a 0..100 setting onto an 8 bit register in two linear
 * segments that meet at 50, where the output is the per part calibration gain. Below 50 the
 * setting scales up from the bottom of the range to the gain; above 50 it spreads the headroom
 * left above the gain over the upper half. Contrast doubles its lower segment, so its lower
 * half spans the whole gain. Brightness and hue (tint) are signed controls, their gains
 * signed chars, their range -128..127 and their headroom 127. A setting above 100 only
 * updates the shadow the UVC GET_CUR returns. Each divide rounds to nearest. */
#define PU_MID          50      /* the setting that reproduces the gain */
#define PU_MAX          100
#define U8_TOP          255u    /* unsigned: see WRITTEN UNNATURALLY at uvc_set_contrast */
#define S8_TOP          127
#define S8_BIAS         128     /* -128, the signed bottom, as an offset */

/* Per part calibration gains: the register value that a setting of 50 reproduces. The
 * working set vo_* is loaded from the MJPEG set when the committed bFormatIndex is 1, from
 * the YUV set otherwise. The nonzero values are the image's ?C_INITSEG bytes, copied. */
  signed char xdata gain_brightness_yuv = 0;        /* 0x10C2, 10 */
unsigned char xdata gain_contrast_yuv = 0x80;       /* 0x10CB, 61 */
unsigned char xdata gain_saturation_yuv = 0x80;     /* 0x10C5, 27 */
  signed char xdata gain_tint_yuv = 0;              /* 0x10C3, 11 */
  signed char xdata gain_brightness_mjpeg = -11;    /* 0x10C8, 58, 0xF5 */
unsigned char xdata gain_contrast_mjpeg = 0x94;     /* 0x10CF, 109 */
unsigned char xdata gain_saturation_mjpeg = 0xB4;   /* 0x10CC, 75 */
  signed char xdata gain_tint_mjpeg = 0;            /* 0x10C9, 59 */
  signed char xdata vo_brightness = 0;              /* 0x10C0, 8 */
unsigned char xdata vo_contrast = 0x80;             /* 0x10CA, 59 */
unsigned char xdata vo_saturation = 0x80;           /* 0x10C4, 25 */
  signed char xdata vo_tint = 0;                    /* 0x10C1, 9 */

/* 0xD55D, UVC PU_CONTRAST_CONTROL SET_CUR.
 *
 * WRITTEN UNNATURALLY: 255u - gain, not (unsigned int)(255 - gain). With the cast C51
 * evaluates 255 - gain first and 0x9F74 comes out 20 bytes in the other order; with 255u it
 * evaluates n - 50 first, as the image does, and the divide stays unsigned. */
void uvc_set_contrast(unsigned char n)
{
    if (n < PU_MID)
        XBYTE[CONTRAST] = ((unsigned int)n * vo_contrast * 2 + PU_MID) / PU_MAX;
    else if (n <= PU_MAX)
        XBYTE[CONTRAST] = vo_contrast
                        + ((U8_TOP - vo_contrast) * (n - PU_MID) + PU_MID / 2) / PU_MID;
    pu_contrast[0] = n;
}

/* 0xD992, UVC PU_SATURATION_CONTROL SET_CUR. 255u as in uvc_set_contrast. */
void set_saturation(unsigned char n)
{
    if (n < PU_MID)
        XBYTE[SATURATION] = ((unsigned int)n * vo_saturation + PU_MID / 2) / PU_MID;
    else if (n <= PU_MAX)
        XBYTE[SATURATION] = vo_saturation
                          + ((U8_TOP - vo_saturation) * (n - PU_MID) + PU_MID / 2) / PU_MID;
    pu_sat[0] = n;
}

/* 0xE06A, UVC PU_BRIGHTNESS_CONTROL SET_CUR. The lower segment is computed from -128 as
 * zero and biased back, which wraps to the signed register value. */
void uvc_set_brightness(unsigned char n)
{
    if (n < PU_MID)
        XBYTE[BRIGHTNESS] = ((unsigned int)n * (vo_brightness + S8_BIAS) + PU_MID / 2) / PU_MID
                          + S8_BIAS;
    else if (n <= PU_MAX)
        XBYTE[BRIGHTNESS] = vo_brightness
                          + ((unsigned int)(n - PU_MID) * (S8_TOP - vo_brightness) + PU_MID / 2)
                            / PU_MID;
    pu_brightness[0] = n;
}

/* 0xE095, UVC PU_HUE_CONTROL SET_CUR, called from 0x4A72 and 0xB86E. As brightness. */
void set_hue(unsigned char n)
{
    if (n < PU_MID)
        XBYTE[HUE] = ((unsigned int)n * (vo_tint + S8_BIAS) + PU_MID / 2) / PU_MID + S8_BIAS;
    else if (n <= PU_MAX)
        XBYTE[HUE] = vo_tint
                   + ((unsigned int)(n - PU_MID) * (S8_TOP - vo_tint) + PU_MID / 2) / PU_MID;
    pu_hue[0] = n;
}
