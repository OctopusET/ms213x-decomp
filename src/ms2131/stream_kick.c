/* MS2131 firmware, matching reconstruction: a veneer in front of the 0xF5C0 bit 0 set.
 *
 * ONE VENDOR MODULE (round 108 partition, hdmi_rx_init.c, work/analysis/88):
 *
 *   0xF10B  stream_kick  3 bytes, LJMP 0xF072
 *
 * The module is one entry of the three byte run at 0xF0F9..0xF116, in link order.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE. The fold into LJMP needs 8.
 */
#include "video.h"

/* Sets 0xF5C0 bit 0 (block_enable_bit0.c), as rx_eq_train does before its ready read. Both
 * callers, 0xC660 and video_path_stop (0xDB85, hdmi_input.c), clear 0xF00B bit 5 just before.
 * What the bit starts is unknown. */
void stream_kick(void)
{
    rx_f5c0_bit0_set();
}
