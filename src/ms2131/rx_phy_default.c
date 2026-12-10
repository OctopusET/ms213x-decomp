/* MS2131 firmware, matching reconstruction: the HDMI RX PHY returned to its default when the
 * input clock is lost.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/32c1.c, work/analysis/88):
 *
 *   0xD20C  rx_phy_default  68 bytes
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(8,SPEED), no REGFILE. LARGE is load bearing: write32's
 * long goes through its XDATA parameter block (MOV DPTR,#1B12H, ?C?LSTKXDATA); SMALL builds
 * 67 bytes. 7, 9 and SIZE build the same.
 */
#include "ms213x_regs.h"
#include "ms213x.h"
#include "video.h"

extern void hdmi_reg_update(unsigned char reg, unsigned int mask, unsigned int value); /* 0xD59C */

/* The tail of the PHY bring up (clock_rate_apply, hdmi_rx_phy.c) run on its own, with the
 * colour depth back to 8 bit. One caller, pixclk_monitor (0x7028, hdmi_input.c), when the
 * pixel clock falls below 500 after being above it. The caller discards the char result. */
char rx_phy_default(void)
{
    hdmi_reg_update(PHY_SYSTEM_CONFIG, PHY_SYSCFG_COLOR_DEPTH, 0);
    write32(SNPS_PHYG3_CTRL, PHYG3_CTRL_REPROGRAM);
    write32(SNPS_PHYG3_CTRL, PHYG3_CTRL_NORMAL);
    phy_eq_default();
    write32(PHY_MODE, 0);
    return 0;
}
