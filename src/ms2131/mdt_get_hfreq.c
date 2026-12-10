/* MS2131 firmware, matching reconstruction: the HDMI RX line rate from the measured period.
 *
 * ONE VENDOR MODULE, split out of round 108's unsorted/30e5.c in round 117
 * (work/analysis/88):
 *
 *   0xE40C  mdt_get_hfreq  41 bytes
 *
 * WHY A MODULE OF ITS OWN. The image calls ?C?ULDIV with LCALL and jumps to the shared RET;
 * from OPTIMIZE(8) up C51 folds that call into an LJMP (39 bytes), so this was compiled at 7
 * or below. Its map neighbour 0xEE7E needs 8 (power_gate_f015.c). c51partcheck admits the
 * split.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(7,SPEED), no REGFILE; LARGE and SIZE build the same.
 *
 * Written as the SDK writes it, one conditional expression.
 * MEASURED: at 7: early returns build 39 bytes, an if/else into a local 61.
 */
#include "ms213x_regs.h"
#include "ms213x.h"

#define MDT_HT_CLK  (16UL * 24000000UL)    /* MD_HT0 counts at 16 x the 24 MHz crystal */

/* 0xE40C. The MS7200 SDK's _drv_mdt_get_hfreq: the line rate in Hz, MD_HT0[31:16] being the
 * line period in MDT_HT_CLK ticks (PRIOR-ART 4.1), 0 while no period is measured. The one
 * caller, hdmi_rx_get_input_timing (hdmi_rx_phy.c), derives vfreq from it. */
unsigned long mdt_get_hfreq(void)
{
    unsigned int n = (unsigned int)(read32(MD_HT0) >> 16);

    return n ? MDT_HT_CLK / n : 0UL;
}
