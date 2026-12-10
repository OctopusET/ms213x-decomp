/* MS2131 firmware, matching reconstruction: two one call wrappers built at OPTIMIZE(7).
 *
 * A MODULE SPLIT OUT OF the round 113 partition's hdmi_rx_status_regs.c
 * (work/analysis/88-the-partition-map.md). Hardware/SDK refs:
 * references/vendor-src/dwc-hdmirx/khadas_hdmi_rx_reg.h (DWC_PDEC_ASP_ERR), MS7200 SDK
 * ms7200_hdmirx_input_clk_get.
 * MEASURED: round 117 split admitted by c51partcheck:
 *
 *     0xF095  pdec_asp_err_get       8
 *     0xF0ED  hdmirx_input_clk_get   4
 *
 * WHY A MODULE OF ITS OWN. Both are LCALL then RET where C51 at OPTIMIZE(8) or above tail
 * jumps: they build at 0 to 7 and are one byte short at 8. Two of the map's other members,
 * 0xE912 and 0xEEE5, are tail jumps, which need 8. No one directive set builds all of them,
 * so they are two modules; c51partcheck admits the split. The whole set of OPTIMIZE(7) rows,
 * 0xE40C 0xEF6C 0xF095 0xF0ED 0xF0F1 0xF0F5, is admitted as ONE module too; that is left
 * open. Why the vendor's build left these calls unfolded is unknown.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(7,SPEED), no REGFILE.
 * MEASURED: 0 to 7 the same bytes, LARGE the same, 8 one byte short in each.
 */
#include "ms213x_regs.h"
#include "ms213x.h"

extern unsigned int hdmi_rx_get_tmds_clk(void); /* 0xCE19 */

/* 0xF095. The audio sub packet error word. Its one caller, input_state_task (0x1D2E),
 * compares it against 0x80; what it counts beyond the DWC register name is unknown. */
unsigned long pdec_asp_err_get(void)
{
    return read32(PDEC_ASP_ERR);
}

/* 0xF0ED. The MS7200 SDK's ms7200_hdmirx_input_clk_get (ms7200.c): the TMDS clock in 10 kHz
 * units, from hdmi_rx_get_tmds_clk (hdmi_rx_phy.c). Its one caller is pixclk_monitor's
 * lifted block L?0546 (0x703B), called twice for two samples. */
unsigned int hdmirx_input_clk_get(void)
{
    return hdmi_rx_get_tmds_clk();
}
