/* MS2131 firmware, matching reconstruction: the HDMI RX PHY clock unit and MPLL preset.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv, unsorted/3c3f.c;
 * see work/analysis/88-the-partition-map.md): one function, no common block segment.
 * Synopsys PHY Gen3 register numbers from references/vendor-src/dwc-hdmirx/khadas_hdmi_rx_reg.h
 * and rockchip-linux_rk628_hdmirx.c.
 *
 *   0xD0AF  hdmi_phy_preset_write   71 bytes
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: 8 is a floor; at 7 the last call is LCALL / RET where the image has LJMP; 9, 10,
 * both memory models, SIZE and OMF2 build the same.
 */
#include "video.h"

/* PHY_CMU_CONFIG and MPLL_PARAMETERS2..8: the registers rk628_hdmirxphy_enable programs, with
 * other values. The fields are unknown, so the values stay the image's. Called once, from
 * clock_rate_apply (0x9491, hdmi_rx_phy.c), while SNPS_PHYG3_CTRL is raised. */
void hdmi_phy_preset_write(void)
{
    hdmi_reg_write(PHY_CMU_CONFIG, 0x2260);
    hdmi_reg_write(PHY_MPLL_PARAMETERS2, 0x1394);
    hdmi_reg_write(PHY_MPLL_PARAMETERS3, 0x24DA);
    hdmi_reg_write(PHY_MPLL_PARAMETERS4, 0x1291);
    hdmi_reg_write(PHY_MPLL_PARAMETERS5, 0x324A);
    hdmi_reg_write(PHY_MPLL_PARAMETERS6, 0x0002);
    hdmi_reg_write(PHY_MPLL_PARAMETERS7, 0x0100);
    hdmi_reg_write(PHY_MPLL_PARAMETERS8, 0x0000);
}
