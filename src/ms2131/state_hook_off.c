/* MS2131 firmware, matching reconstruction: the empty hook for the path state going to
 * zero.
 *
 * THE MODULE unsorted/f11a.c of the round 113 partition (work/plan/r113/partition.tsv,
 * work/analysis/88-the-partition-map.md; DATA 0x34 in work/analysis/91-the-ram-map.md), one
 * function:
 *
 *     0xF11A  hook_state_off   1   RET
 *
 * 0xA9DC shadows DATA 0x34 into XDATA 0x1B90 and picks between two empty hooks:
 *
 *     aa2f  MOV A,0x34 / MOVX @DPTR,A / JZ aa39
 *     aa34  LCALL 0xF11B / SJMP aa3c              DATA 0x34 nonzero, state_hook_on.c
 *     aa39  LCALL 0xF11A                          DATA 0x34 zero, this
 *
 * The identical block beside it at 0xAA41 drives a register instead, so these are hooks
 * the vendor left unimplemented. dwc3_gadget_reset_interrupt (0x9E8E) clears DATA 0x34
 * with the other path state bytes, so the zero arm is the one taken with the video path
 * down; what the byte means when nonzero is not established.
 *
 * MS2131_LIB2027 fills both hooks: this one jumps to audio_mute_set (lib 0xF397), the
 * other to audio_mute_clear (0xF39A), so lib mutes audio while alt_aud (DATA 0x34, the
 * host's audio alternate setting) is zero. Off before on, as here, in the 3 byte run.
 *
 * WHY A MODULE OF ITS OWN: the map's. 0xF11A..0xF11D are four one byte RETs in four
 * modules; joined with 0xF11B it is admitted as well (tools/c51partcheck, round 117), and
 * nothing decides between the two.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE, the row's. A RET matches under any
 * setting.
 */

#include "video.h"

#ifdef MS2131_LIB2027
/* lib 0xF397, 3 bytes, LJMP audio_mute_set: mute while alt_aud (DATA 0x34) is zero. */
void hook_state_off(void)
{
    audio_mute_set();
}
#else
/* 0xF11A, 1 byte. Called when the path state byte (DATA 0x34) is zero; the vendor left it
 * empty. */
void hook_state_off(void)
{
}
#endif
