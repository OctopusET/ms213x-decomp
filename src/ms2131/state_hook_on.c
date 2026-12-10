/* MS2131 firmware, matching reconstruction: the empty hook for the path state going
 * nonzero.
 *
 * THE MODULE unsorted/f11b.c of the round 113 partition (work/plan/r113/partition.tsv,
 * work/analysis/88-the-partition-map.md; DATA 0x34 in work/analysis/91-the-ram-map.md), one
 * function:
 *
 *     0xF11B  hook_flag_on   1   RET
 *
 * The other arm of 0xA9DC's state change on DATA 0x34 (state_hook_off.c has the call
 * sites): called when the byte just shadowed into XDATA 0x1B90 is nonzero. Empty, like its
 * twin; the identical block at 0xAA41 drives a register instead, so this is a hook the
 * vendor left unimplemented.
 *
 * MS2131_LIB2027: the hook jumps to audio_mute_clear (lib 0xF39A); state_hook_off.c has
 * the pair.
 *
 * WHY A MODULE OF ITS OWN: the map's; joined with 0xF11A it is admitted as well
 * (tools/c51partcheck, round 117), and nothing decides between the two.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE, the row's. A RET matches at
 * OPTIMIZE 7, 8 and 9, SIZE and SPEED, SMALL and LARGE, with and without OMF2 (round 103).
 */

#include "video.h"

#ifdef MS2131_LIB2027
/* lib 0xF39A, 3 bytes, LJMP audio_mute_clear: unmute while alt_aud (DATA 0x34) is
 * nonzero. */
void hook_flag_on(void)
{
    audio_mute_clear();
}
#else
/* 0xF11B, 1 byte. Called when the path state byte (DATA 0x34) is nonzero; the vendor left
 * it empty. */
void hook_flag_on(void)
{
}
#endif
