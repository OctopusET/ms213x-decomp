/* MS2131 firmware, matching reconstruction: the video mute, bit 0 of VIDEO_MUTE (0xF6E9).
 *
 * ONE VENDOR MODULE (round 113 partition, "scaler.c"). Com-less, one row:
 *
 *   0xF016  video_mute_set   11  nine call sites, in hdmi_input.c
 *
 * A video mute by its callers: every audio_mute_set in hdmi_input.c comes with
 * video_mute_set(1) and the one audio_mute_clear with video_mute_set(0), the pair the
 * input's av_muted flag tracks; video_restart sets it across the restart and puts back what
 * it read. It reads 1 without a signal and 0 when locked (11-register-map.md W.3), which is
 * why ms213x-status takes 0 as signal present. What a muted capture shows is unmeasured.
 * The file keeps its old name, the module name of the link order.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, chosen, the set of the built
 * modules. No part is load bearing: SMALL and LARGE, level 8 and 9, V9.56 and V9.60.7.0
 * give these bytes.
 */
#include "ms213x_regs.h"
#include "ms213x.h"

/* 0xF016. A tail call into regModifyBool; any nonzero on mutes. */
void video_mute_set(unsigned char on)
{
    regModifyBool(VIDEO_MUTE, 0x01, on);
}
