/* MS2131 firmware, matching reconstruction: a veneer in front of the audio route applier.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv, named there for the
 * file it came from, unsorted/1f2f.c): one function, no common block segment.
 *
 *   0xF0FF  i2s1_route_set   3 bytes
 *
 * One of the two LJMP veneers in front of audio_route_set (0x7EA8, hdmi_input.c): main calls
 * this one with 9 (0x552F), its only caller, an i2s1_mode value (work/analysis/92), and the
 * one at 0xF0FC with 5, a mix3_mode value. The file keeps the module's old name; the
 * function was pin_func_select, which work/analysis/92 section 9 corrects.
 *
 * RAM: none.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: on this file: OPTIMIZE(8) is a floor, at 7 the call is LCALL / RET; 9 and 10,
 * both memory models, SPEED or SIZE and OMF2 build it the same. SMALL is chosen.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY: nowhere.
 */
#include "video.h"

/* ---- 0xF0FF. Sets the I2S1 output source, i2s1_mode 9 to 12. */
void i2s1_route_set(unsigned char n)
{
    audio_route_set(n);
}
