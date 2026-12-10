/* MS2131 firmware, matching reconstruction: a veneer in front of the audio route applier.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/c52b.c, work/analysis/88). The file keeps
 * the module's old name. One function:
 *
 *   0xF0FC  mix3_route_set  3 bytes, LJMP 0x7EA8
 *
 * 0x7EA8 is audio_route_set (hdmi_input.c), the applier of the community readme's
 * audio_route_t (work/analysis/92 section 2). Both callers pass a mix3_mode value: main at
 * 0x552A 5 (I2S2 in and HDMI RX), plug_detect_poll at 0xD50A 7 (all three) or 5. Its twin
 * at 0xF0FF, pin_func_select.c's i2s1_route_set, takes the i2s1_mode values. The parameter
 * is a char, so C51 folds the forwarding call into a tail LJMP.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE. The fold into LJMP needs OPTIMIZE(8);
 * the model is free (LARGE OPTIMIZE(9) builds the same 3 bytes).
 */
#include "video.h"

/* 0xF0FC. Sets the MIX3 sources, mix3_mode 1 to 7: a mask of HDMI RX 1, I2S1 in 2, I2S2 in 4. */
void mix3_route_set(unsigned char mode)
{
    audio_route_set(mode);
}
