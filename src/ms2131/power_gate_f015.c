/* MS2131 firmware, matching reconstruction: bit 4 of UNIT_OFF (0xF015).
 *
 * ONE VENDOR MODULE, split out of round 108's unsorted/30e5.c in round 117
 * (work/analysis/88). One function:
 *
 *   0xEE7E  unit4_enable  15 bytes
 *
 * UNIT_OFF bits switch something off when set (ann_sysinit.md 4.4, ms213x-names.tsv); bit 4
 * is cleared by audio route cases (work/analysis/28). What it switches
 * is unknown. The one caller is pad_f01d_low_init (0xEE1B), which runs 0xEE6F, the same
 * shape on bit 2, first.
 *
 * WHY A MODULE OF ITS OWN. It builds the image's bytes only from OPTIMIZE(8), where C51
 * hoists the MOV DPTR / MOVX both arms share (at 7, 19 bytes). Its map neighbour 0xE40C needs
 * 7 or below (mdt_get_hfreq.c). c51partcheck admits the split.
 *
 * RAM. on is bit 0x01, the bit parameter, in the bit overlay group (work/analysis/91, B00).
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE; 9, LARGE and SIZE build the same.
 */
#include <absacc.h>
#include "ms213x_regs.h"

#define UNIT_OFF_4  0x10

/* 0xEE7E. on: clear the off bit, the unit runs. */
void unit4_enable(bit on)
{
    if (on)
        XBYTE[UNIT_OFF] &= ~UNIT_OFF_4;
    else
        XBYTE[UNIT_OFF] |= UNIT_OFF_4;
}
