/* MS2131 firmware, matching reconstruction: regClearBits, the routine the linker put in the
 * gap after the external 0 vector.
 *
 * THE MODULE vector_gap_routines.c of the round 113 partition (work/plan/r113/partition.tsv),
 * one function:
 *
 *     0x0006  regClearBits      5   regModify with the value zero: clear the bits of mask
 *
 * An 8051 vector is eight bytes, so a routine of five bytes or fewer fits in the gap after
 * one and LX51 puts it there: 0x0006 after external 0 at 0x0003, 0x000E (mjpeg_encoder.c)
 * after timer 0 at 0x000B, 0x0016 (fracpll_enable.c) after external 1 at 0x0013. No rule of
 * tools/c51partcheck decides the module (round 113 lists it among the unconstrained entries).
 *
 * 0x0016 fracpll_disable was here until round 120. With it here the module sits on both
 * sides of MJPEG_ENCODER in the gap order (0x0006, 0x000E, 0x0016), and the whole link
 * (tools/s8link, s8order) cannot put the three in image order; in fracpll_enable.c it can.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: OPTIMIZE(7) turns the tail jump into LCALL / RET and overruns by one byte; 9
 * and OMF2 build the same bytes, and so does LARGE.
 *
 * NOTHING IS WRITTEN UNNATURALLY here.
 */
#include "ms213x.h"
#include "video.h"

/* 0x0006, 5 bytes. Clear the mask bits of an XDATA register: regModify with value 0. */
void regClearBits(unsigned int addr, unsigned char mask)
{
    regModify(addr, mask, 0);
}
