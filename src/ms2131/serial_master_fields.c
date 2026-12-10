/* MS2131 firmware, matching reconstruction: three transmitter misc fields set from one bit.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv): one function, no
 * common block segment.
 *
 *   0xDF5A  fd02_fields_apply   46 bytes
 *
 * HD_TX_MISC_ACLK bit 4 and the low nibble of 0xFD05 one way, HD_TX_MISC_ACLK bit 2 the
 * other. No other code in any image surveyed touches these bits. The one caller,
 * hdmi_input_start (0x7DA8), passes 0 once at boot, right after serial_master_timing_apply:
 * bit 4 set, bit 2 clear, 0xFD05[3:0] = 0xF. What the bits do is unknown; no MS7210 SDK
 * routine has this shape. The bit parameter is bit 0x01, in the bit overlay group
 * (work/analysis/91).
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(9,SPEED) OMF2, no REGFILE.
 * MEASURED: on this file:
 *   OMF2  load bearing (work/analysis/59): under OMF2 each negated bit is MOV R3,#0 /
 *         JB bit,$+5 / MOV R3,#1, the image's seven bytes; under OMF51 two bytes longer.
 *   8     a floor, at 7 the row is five bytes longer. 9 and 10 build it the same.
 *   The memory model and SPEED or SIZE do not change a byte.
 */
#include "ms213x.h"
#include "ms213x_regs.h"

/* 0xDF5A. on = 0, the only value passed: ACLK bit 4 and 0xFD05[3:0] set, ACLK bit 2 clear. */
void fd02_fields_apply(bit on)
{
    regModifyBool(HD_TX_MISC_ACLK, 0x10, !on);
    regModifyBool(HD_TX_MISC_ACLK, 0x04, on);
    regModifyBool(0xFD05, 0x0F, !on);       /* reads 0x4F on MS2130/MS2131 (note 96); unknown */
}
