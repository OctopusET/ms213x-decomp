/* MS2131 firmware, matching reconstruction: the HDMI RX front end module.
 *
 * THE VENDOR'S MODULE M_A38E (round 108 partition, work/analysis/88): two functions that drive
 * the HDMI RX register block at 0xF581-0xF5AA, and the 156 byte common block segment C51 lifts
 * out of the whole module. No reference names this block's registers; it is the MS2109's
 * F920-F94F at -0x3A0 (note 96), 21 bit LE window starts and ends and two 16 bit widths.
 *
 *   0xB0ED  hdmi_rx_front_init  122 bytes
 *   0xED9C  rx_interlace_set     19 bytes
 *   0xA38E  Com, 156 bytes, entries at their offsets, deficit 0:
 *           +00 0xA38E  72  span.pos = span.pos + (span.len - 1), low word back   REMOVED
 *           +48 0xA3D6  23  store that word low byte first, then total >> 16      REMOVED
 *           +5F 0xA3ED  13  store A, then load the generic pointer buf             REMOVED
 *           +6C 0xA3FA  24  load base, add 1, stop before the top byte's carry    REMOVED
 *           +84 0xA412   7  0xFF 0xFF store pair, three sites in hdmi_rx_front_init
 *           +8B 0xA419   7  regModifyBool argument setup (0xF5A4, 0x04)
 *           +92 0xA420  10  bit to R3, argument setup (0xF582, 0x40)
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED), no REGFILE.
 * MEASURED: OPTIMIZE(8) cuts no block; (9,SIZE) cuts a 114 byte segment; SMALL moves 0xA3D6's
 * second store. 10, 11, COMPACT, OMF2 and C51VER(956) give the same 156 bytes.
 *
 * REMOVED BY THE LINKER. Nothing in the image reaches 0xA38E, 0xA3D6, 0xA3ED or 0xA3FA, and
 * every data operand they hold is MOV DPTR,#0000, what LX51 leaves in a reference into a
 * deleted segment. Their callers were vendor code REMOVEUNUSED deleted. span_step is written
 * from those blocks; everything outside them is chosen. Its site counts are not: C51 lays
 * blocks out by what each saves, so 0xA3D6 has four sites, 0xA3ED four and 0xA3FA two.
 * MEASURED: dropping case 2 or case 4, or one buf use, breaks the segment.
 *
 * THE PARTNERS OF 0xA419 AND 0xA420. Both are called once, from rx_interlace_set, and C51
 * never lifts a run it sees once. At the price hdmi_rx_front_init shows (its five byte zero
 * runs stay inline at three sites, the six byte 0xFF run is lifted) the six byte run of
 * 0xA419 needs three sites and the nine byte run of 0xA420 two. So the module had two more
 * 0xA419 sites and one more 0xA420 site in removed functions: the three interlace_site_*
 * below, in round 82's shapes. Without them rx_interlace_set builds 28 bytes against 19.
 * The rule: work/plan/r106/plan.md, round 109 results.
 *
 * WRITTEN UNNATURALLY, AND WHY.
 *   span is a struct: 0xA38E reads len with INC DPTR after pos. Two statics are 8 bytes apart.
 * MEASURED: end0..end3: one end for all cases is spilled to the frame.
 *   Function order: blocks of equal saving go in the order of their first sites.
 *   The partners: interlace_site_other passes another bit and tail calls, so 0xA420 starts
 *       after MOV C and ends on RET; the two 0xF5A4 partners build R3 differently and have a
 *       statement after the call, or they cut a longer block of their own.
 * MEASURED: the bit parameters are volatile; plain, 0xA420 is not cut.
 */
#include <absacc.h>
#include "ms213x.h"

/* Default 16 bit LE widths and 21 bit LE window bounds for 0xF584..0xF5AA (Note 96). */
#define FRONT_WIDTH_DEFAULT 960U        /* (1920 + 1) / 2 = 0x03C0 */
#define FRONT_WIN1_START    0x000000UL
#define FRONT_WIN1_END      0x0FFFFFUL
#define FRONT_WIN2_START    0x100000UL
#define FRONT_WIN2_END      0x1FFFFFUL
#define FRONT_WIN3_START    0x180000UL
#define FRONT_WIN3_END      0x1FFFFFUL

/* ---- 0xB0ED. Front end bring up: MS2109 0xF920..0xF94F relocated by -0x3A0
 * (work/analysis/96-the-registers-without-names.md): two 16 bit LE widths (960 = 1920 / 2),
 * three 21 bit LE start/end window pairs (window 3 overlaps window 2 for the interlaced case),
 * then enables. What the address space represents is unknown; the values are the image's.
 * One caller, at init.
 *
 * The store order is the image's and decides which pairs C51 sees as repeats: the three
 * 0xFF 0xFF pairs become LCALL 0xA412, and the 0x00 0x00 pairs stay inline because a block
 * there would only break even. */
void hdmi_rx_front_init(void)
{
    XBYTE[0xf583] = 0x10;                       /* MS2109 0xF923 = 0x10; meaning unknown */
    XBYTE[0xf58c] = 0x25;                       /* MS2109 0xF92C; meaning unknown */
    regSetBits(0xf056, 0x01);                   /* 0xF056 bit 0, set once here; unknown */

    /* Two 16 bit LE widths (MS2109 0xF937, 0xF939 = (w + 1) / 2; 960 for 1920x1080) */
    XBYTE[0xf597]     = (unsigned char)FRONT_WIDTH_DEFAULT;         /* 0xF597..0xF598 */
    XBYTE[0xf597 + 1] = (unsigned char)(FRONT_WIDTH_DEFAULT >> 8);
    XBYTE[0xf599]     = (unsigned char)FRONT_WIDTH_DEFAULT;         /* 0xF599..0xF59A */
    XBYTE[0xf599 + 1] = (unsigned char)(FRONT_WIDTH_DEFAULT >> 8);

    /* Window 1: 21 bit LE start 0xF591..0xF593 (0x000000), end 0xF584..0xF586 (0x0FFFFF) */
    XBYTE[0xf591]     = (unsigned char)FRONT_WIN1_START;            /* MS2109 0xF931..0xF933 */
    XBYTE[0xf591 + 1] = (unsigned char)(FRONT_WIN1_START >> 8);
    XBYTE[0xf591 + 2] = (unsigned char)(FRONT_WIN1_START >> 16);
    XBYTE[0xf584]     = (unsigned char)FRONT_WIN1_END;              /* MS2109 0xF924..0xF926; 0xFF 0xFF -> LCALL 0xA412 */
    XBYTE[0xf584 + 1] = (unsigned char)(FRONT_WIN1_END >> 8);
    XBYTE[0xf584 + 2] = (unsigned char)(FRONT_WIN1_END >> 16);

    /* Window 2 (contiguous after window 1): start 0xF594..0xF596 (0x100000), end 0xF587..0xF589 (0x1FFFFF) */
    XBYTE[0xf594]     = (unsigned char)FRONT_WIN2_START;            /* MS2109 0xF934..0xF936 */
    XBYTE[0xf594 + 1] = (unsigned char)(FRONT_WIN2_START >> 8);
    XBYTE[0xf594 + 2] = (unsigned char)(FRONT_WIN2_START >> 16);
    XBYTE[0xf587]     = (unsigned char)FRONT_WIN2_END;              /* MS2109 0xF927..0xF929; 0xFF 0xFF -> LCALL 0xA412 */
    XBYTE[0xf587 + 1] = (unsigned char)(FRONT_WIN2_END >> 8);
    XBYTE[0xf587 + 2] = (unsigned char)(FRONT_WIN2_END >> 16);

    /* Window 3 (overlaps window 2; MS2109 selects via 0xF944.2 = 0xF5A4.2 when interlaced) */
    XBYTE[0xf5a5]     = (unsigned char)FRONT_WIN3_START;            /* 0xF5A5..0xF5A7 (MS2109 0xF945..0xF947) */
    XBYTE[0xf5a5 + 1] = (unsigned char)(FRONT_WIN3_START >> 8);
    XBYTE[0xf5a5 + 2] = (unsigned char)(FRONT_WIN3_START >> 16);
    XBYTE[0xf5a8]     = (unsigned char)FRONT_WIN3_END;              /* 0xF5A8..0xF5AA (MS2109 0xF948..0xF94A) */
    XBYTE[0xf5a8 + 1] = (unsigned char)(FRONT_WIN3_END >> 8);
    XBYTE[0xf5a8 + 2] = (unsigned char)(FRONT_WIN3_END >> 16);

    regSetBits(0xf581, 0x20);                   /* MS2109 0xF921 bits 5, 0; idle reads 0x2B */
    regSetBits(0xf581, 0x01);
    regSetBits(0xf58b, 0x80);                   /* MS2109 0xF92B bit 7; idle reads 0xA0 */
}

extern unsigned char video_status_get(void);                             /* 0xEDC1 */

/* REMOVED BY THE LINKER: every site of 0xA38E, 0xA3D6, 0xA3ED and 0xA3FA. Their operands are
 * one function's frame, which LX51 deleted with it (MOV DPTR,#0000). 0xA38E is entered with
 * DPTR on the select and the value in R7: MOV A,R7 / ANL A,#1F / MOVX @DPTR,A, then the add,
 * the ?C?LSTXDATA store and the low word back in R6:A. 0xA3D6 takes that word in A and R6 and
 * stores it low byte first, then tail calls ?C?ULSHR on total with a count of 16. 0xA3ED
 * stores A and loads buf into R3:R2:R1. 0xA3FA loads base, adds one and stops on CLR A; case 3
 * finishes the carry in 0xA38E's tail at 0xA3C4, which stores span.pos and hands its low word
 * to 0xA3D6.
 * MEASURED: a select passed as a parameter is spilled to the frame and 0xA38E is not cut. */
unsigned int span_step(unsigned char op)
{
    struct { unsigned long pos; unsigned long len; } xdata span;
    unsigned long xdata total;
    unsigned long xdata base;
    unsigned char *xdata buf;
    unsigned int xdata total_hi[4];
    unsigned char xdata peek[2];
    unsigned char xdata sel_reg[4];
    unsigned char xdata end_reg[4][2];
    unsigned char xdata mark_reg[4];
    unsigned int end0, end1, end2, end3;

    switch (op) {
    case 0:
        /* Cases 0..2: three sites of 0xA38E (5 bit select mask + pos += len - 1), 0xA3D6
         * (LE16 end store + total >> 16), and 0xA3ED (mark store + buf reload). */
        sel_reg[0] = video_status_get() & 0x1f;
        span.pos = span.pos + (span.len - 1);
        end0 = (unsigned int)span.pos;
        end_reg[0][0] = end0;
        end_reg[0][1] = end0 >> 8;
        total_hi[0] = total >> 16;
        mark_reg[0] = 0x01;
        *buf = 1;
        break;
    case 1:
        sel_reg[1] = video_status_get() & 0x1f;
        span.pos = span.pos + (span.len - 1);
        end1 = (unsigned int)span.pos;
        end_reg[1][0] = end1;
        end_reg[1][1] = end1 >> 8;
        total_hi[1] = total >> 16;
        mark_reg[1] = 0;
        peek[0] = *buf;
        break;
    case 2:
        sel_reg[2] = video_status_get() & 0x1f;
        span.pos = span.pos + (span.len - 1);
        end2 = (unsigned int)span.pos;
        end_reg[2][0] = end2;
        end_reg[2][1] = end2 >> 8;
        total_hi[2] = total >> 16;
        mark_reg[2] = 0x55;
        peek[1] = buf[1];
        break;
    case 3:
        /* Cases 3..4: two sites of 0xA3FA (base + 1); case 3 also supplies site 4 of 0xA3D6/0xA3ED */
        span.pos = base + 1;
        end3 = (unsigned int)span.pos;
        end_reg[3][0] = end3;
        end_reg[3][1] = end3 >> 8;
        total_hi[3] = total >> 16;
        mark_reg[3] = 0x80;
        buf[2] = 0;
        break;
    case 4:
        span.pos = base + 1;
        return (unsigned int)span.pos;
    }
    return 0;
}

/* REMOVED BY THE LINKER: a third site of 0xA419 (header). */
void interlace_site_ram(void)
{
    unsigned char xdata arg;

    regModifyBool(0xF5A4, 0x04, arg);
    arg = 0;
}

/* REMOVED BY THE LINKER: a second site of 0xA420 (header). */
void interlace_site_other(volatile bit on)
{
    regModifyBool(0xF582, 0x40, on);
}

/* REMOVED BY THE LINKER: a second site of 0xA419 (header). */
void interlace_site_const(void)
{
    unsigned char xdata arg;

    regModifyBool(0xF5A4, 0x04, 7);
    arg = 1;
}

/* ---- 0xED9C. 0xF582 bit 6 and 0xF5A4 bit 2 follow the input's interlace: the one caller,
 * scaler_window_apply (0x5B2A, hdmi_input.c), passes 1 for an interlaced input and 0 for a
 * progressive one. What the two bits do is unknown. on is bit 0x03 in the image, shared with
 * hdmi_tx_ddc.c's bit parameters. Each call's argument setup is a block, 0xA420 then 0xA419;
 * the bit to char widening stays inline at the second because not every 0xA419 site starts
 * from a bit. */
void rx_interlace_set(volatile bit on)
{
    regModifyBool(0xF582, 0x40, on);
    regModifyBool(0xF5A4, 0x04, on);
}
