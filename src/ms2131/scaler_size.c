/* MS2131 firmware, matching reconstruction: the scaler size module.
 *
 * THE VENDOR'S MODULE M_D8E7 (round 108 partition, work/analysis/88), not a group of
 * functions. It programs the scaler's input and output size and derives the decimation
 * stage of each axis from their ratio:
 *
 *   0xBEA4  scaler_set_size     98 bytes, the one public entry, called from 0x5C50
 *   0xD068  hscale_decim_set    71 bytes, called only from 0xBEA4
 *   0xD5DA  vscale_decim_set    61 bytes, tail called only from 0xBEA4
 *   0xD8E7  Com, 57 bytes, entries 0xD8E7 0xD8EA 0xD8ED 0xD8F6 0xD8FC (0xBEA4's)
 *                                  0xD902 0xD912 (the decimation pair's)
 *
 * Compiled as one file the three functions cut the image's whole 57 byte Com segment, every
 * entry at its own offset, deficit 0, NO stand-in. Source order does not move it: all six
 * orders of the three functions give the same segment and the same labels.
 *
 * ROWS, all CODE LARGE OPTIMIZE(9,SPEED) OMF2, no register file:
 *
 *   0xBEA4 _scaler_set_size  0xD068 _hscale_decim_set  0xD5DA _vscale_decim_set
 *   0xD8E7 L?0021  0xD8EA L?0022  0xD8ED L?0023  0xD8F6 L?0024  0xD8FC L?0025
 *   0xD902 L?0026  0xD912 L?0027
 *
 * The L? numbers are C51's own counter. Any code change renumbers them; re-read the listing.
 *
 * DIRECTIVES.
 * MEASURED: each part is load bearing (flipped on this file):
 *   LARGE    the frames are in XDATA: 0xBEA4's two pointer parameters at 0x1AED and 0x1AF0
 *            (the entry 0xD8EA reloads the second), the decimation pair's copies at 0x1AF3.
 *            Both members of the pair use 0x1AF3 because their frames are overlaid, which
 *            only automatic variables get. SMALL misses all three rows, COMPACT all three.
 *   OPTIMIZE(9) is where C51 starts cutting common blocks. At 8 there is no Com segment
 *            and 0xBEA4 builds 167 bytes. 10 and 11 give the same bytes as 9.
 *   SPEED    SIZE cuts a 51 byte segment and 0xBEA4 builds 90 bytes.
 *   OMF2     the last ladder arm. The image loads the else value and skips the other,
 *            MOV R3,#30H / JNC +2 / MOV R3,#20H (0xD5DA: 44H, 24H). Without OMF2 C51
 *            branches around both, JNC / MOV R3,#20H / SJMP / MOV R3,#30H, and the
 *            decimation rows build 73 and 63 bytes. 0xBEA4 does not care.
 *
 * SCAFFOLDING: NONE.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY. One place, the head of the decimation pair,
 * three lines that only work together and only in this order:
 *
 *     unsigned int num = src, den = dst;    divide through copies
 *     unsigned char sel = 0;                dead: every ladder arm assigns sel
 *     if (dst == 0) return;                 test the parameter, not the copy
 *
 * The image keeps both operands in an XDATA frame: 0xD912 stores R6:R7 and R4:R5 to 0x1AF3,
 * tests the divisor from R4:R5 with a redundant MOV A,R5 in front of the ORL, and the divide
 * reloads both from the frame. The dead store ahead of the division gives sel R3, the
 * register regModify takes it in, which leaves no register pair for den, so the copies stay
 * in the frame. The store's place between the den copy and the dst test is what keeps the
 * MOV A,R5. Initialisers or statements make no difference: num = src; den = dst; sel = 0;
 * as three statements builds the same bytes.
 * MEASURED: at the module directives:
 *
 *     sel = 0 before the copies         0xD912 is 13 of 14: C51 knows A holds R5 after
 *     sel = 0 after the dst test        the store and drops the reload
 *     sel = 0 after the division        copies in R6:R7 and R2:R3, sel in R6, 59 and 49
 *     no store to sel                   copies in R6:R7 and R2:R3, sel in XDATA, 79 and 64
 *     if (den == 0)                     everything in registers, 53 and 43
 *     no copies                         no frame, 53 and 43
 *
 * The parameters themselves go to the frame when one is used after a call, and neither
 * function has such a use; with an address taken they do too, but then the test reads the
 * frame instead of R4:R5.
 *
 * Everything else is plain: the size registers are little endian byte pairs, so each 16 bit
 * value is written low byte first, and (num - 1) / den is the integer decimation ratio the
 * ladder turns into the stage select. The registers are written through XBYTE because under
 * OMF2 an _at_ object's address is a relocation, which the oracle masks: 8 register address
 * bytes of 0xBEA4 would go unproven.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "usb.h"

#define SCALER_HDECIM 0xF601    /* horizontal decimation stage, bits 5:2 */
#define SCALER_VDECIM 0xF609    /* vertical decimation stage, the whole byte */

/* The stage each axis takes for an integer ratio (src - 1) / dst. The horizontal field rises
 * 1, 2, 4, 8, then 12 with the ratio; the vertical byte takes 0x03 with no reduction, then 0,
 * 0x24 and 0x44. What hardware each value selects is unknown. */
#define HDECIM_MASK   0x3c
#define HDECIM(n)     ((n) << 2)
#define VDECIM_NONE   0x03

/* 0xD068, from scaler_set_size. The horizontal decimation stage (SCALER_HDECIM[5:2], 0xF601)
 * for src pixels in to dst out, keyed on integer ratio = (src - 1) / dst:
 *   ratio < 1 -> 1 (0x04), < 2 -> 2 (0x08), < 4 -> 4 (0x10), < 8 -> 8 (0x20), else 12 (0x30).
 * dst 0 leaves the register alone. */
void hscale_decim_set(unsigned int src, unsigned int dst)
{
    unsigned int num = src, den = dst;
    unsigned char ratio;
    unsigned char sel = 0;

    if (dst == 0)
        return;
    ratio = (num - 1) / den;
    if (ratio < 1) sel = HDECIM(1);             /* <= 1x: 0x04 */
    else if (ratio < 2) sel = HDECIM(2);        /* 1x..2x: 0x08 */
    else if (ratio < 4) sel = HDECIM(4);        /* 2x..4x: 0x10 */
    else if (ratio < 8) sel = HDECIM(8); else sel = HDECIM(12); /* 4x..8x: 0x20, >8x: 0x30 */
    regModify(SCALER_HDECIM, HDECIM_MASK, sel);
}

/* 0xD5DA, tail called from scaler_set_size. The vertical decimation stage (SCALER_VDECIM,
 * 0xF609): ratio < 1 -> 0x03 (none), < 4 -> 0x00, < 8 -> 0x24, >= 8 -> 0x44. */
void vscale_decim_set(unsigned int src, unsigned int dst)
{
    unsigned int num = src, den = dst;
    unsigned char ratio;
    unsigned char sel = 0;

    if (dst == 0)
        return;
    ratio = (num - 1) / den;
    if (ratio < 1) sel = VDECIM_NONE;           /* <= 1x: 0x03 */
    else if (ratio < 4) sel = 0x00;             /* 1x..4x */
    else if (ratio < 8) sel = 0x24; else sel = 0x44;    /* 4x..8x, >8x */
    regModify(SCALER_VDECIM, 0xff, sel);
}

/* 0xBEA4, from hdmi_input.c (0x5C50) before scaler_ratio_set: writes LE16 input/output
 * dimensions (SCALER_IN_W 0xF604, OUT_WIDTH 0xF606, SCALER_IN_H 0xF60C, OUT_HEIGHT 0xF60E;
 * work/analysis/11-register-map.md), then the decimation stage of each axis. */
void scaler_set_size(struct frame_size *in, struct frame_size *out)
{
    XBYTE[SCALER_IN_W]     = in->width;         /* 0xF604:0xF605 LE16 */
    XBYTE[SCALER_IN_W + 1] = in->width >> 8;
    XBYTE[SCALER_IN_H]     = in->height;        /* 0xF60C:0xF60D LE16 */
    XBYTE[SCALER_IN_H + 1] = in->height >> 8;
    XBYTE[OUT_WIDTH]       = out->width;        /* 0xF606:0xF607 LE16 */
    XBYTE[OUT_WIDTH + 1]   = out->width >> 8;
    XBYTE[OUT_HEIGHT]      = out->height;       /* 0xF60E:0xF60F LE16 */
    XBYTE[OUT_HEIGHT + 1]  = out->height >> 8;
    hscale_decim_set(in->width, out->width);
    vscale_decim_set(in->height, out->height);
}
