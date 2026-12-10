/* MS2131 firmware, matching reconstruction: the input colour format block's three enable bits.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/analysis/88-the-partition-map.md,
 * work/plan/r113/partition.tsv, unsorted/2626.c#EABF): one function, no common block segment.
 *
 *   0xEABF  in_format_enable   27 bytes
 *
 * A module of its own because the size sort puts it apart from the file it was matched in:
 * with it in unsorted/2626.c's module (video_status.c), c51partcheck finds M_37A0 both before
 * that module (27 byte run, 0xEA53 < 0xEABF) and after it (18, 0xEDC1 < 0xEDD3).
 *
 * The three bits are in the input colour format block (0xF030-0xF03A,
 * work/analysis/11-register-map.md, work/analysis/90-the-colour-path-between-two-builds.md),
 * set only here; what each enables is unknown. A live read of the block before and after
 * hdmi_input_start's call would say whether they are reset defaults the firmware only reasserts.
 *
 * RAM: none.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: on this file: OPTIMIZE(8) is a floor, at 7 the last call is LCALL / RET where
 * the image has LJMP; 9 and 10, both memory models, SPEED or SIZE and OMF2 build it the same.
 * SMALL is chosen.
 */
#include "ms213x_regs.h"
#include "ms213x.h"

/* 0xEABF, once, from hdmi_input_start (hdmi_input.c) right after hdmirx_init. */
void in_format_enable(void)
{
    regSetBits(IN_WIN_CTRL, 0x01);
    regSetBits(IN_FORMAT_A, 0x10);
    regSetBits(IN_PIXEL_REP, 0x0A);         /* bits 3 and 1, below the PR field */
}
