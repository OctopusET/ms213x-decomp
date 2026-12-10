/* MS2131 firmware, matching reconstruction: regModifyBool, set or clear register bits by a
 * flag.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/2003.c#E896, work/analysis/88). One
 * function:
 *
 *   0xE896  regModifyBool  31 bytes
 *
 * The helper ms213x.h declares: regSetBits(addr, mask) when flag is non zero, else
 * regClearBits(addr, mask). 27 call sites (LCALL and LJMP); of the C functions only
 * regSetBits, read32, regModify, regClearBits, delay_units and write32 have more.
 *
 * RAM. addr is kept in its parameter slot, XDATA 0x1AF3, in the overlay group
 * (work/analysis/91, X34); mask stays in R5 and flag in R3.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(8,SPEED), REGFILE reg_modify_bool.reg.
 *   REGFILE  the records for regSetBits and regClearBits decide what C51 keeps in
 *            registers across the call; the image keeps addr in XDATA, reloads it in each
 *            arm, and holds mask and flag in R5 and R3. The file holds LX51's $0E0008D8
 *            (written once frame_rate_mode.c and vector_gap_routines.c take a REGFILE).
 *            MEASURED: BL51 form: 80FF and 80FE build the 31 bytes, 8000, 803F and 807F 18,
 *            801F 24; no REGFILE 40.
 *   LARGE    puts addr's slot in XDATA; SMALL builds 18.
 * At 7 it is 35 bytes; 9 and SIZE build the same.
 */
#include "ms213x.h"

/* 0xE896. Set the mask bits when flag is nonzero, else clear them. */
void regModifyBool(unsigned int addr, unsigned char mask, unsigned char flag)
{
    if (flag)
        regSetBits(addr, mask);
    else
        regClearBits(addr, mask);
}
