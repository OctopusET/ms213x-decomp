/* MS2131 firmware, matching reconstruction: the receiver's deep colour depth.
 *
 * THE MODULE rx_e0bc_top_excess.c of the round 113 partition
 * (work/analysis/88-the-partition-map.md, work/plan/r113/partition.tsv), one function.
 * Hardware/SDK refs: references/vendor-src/dwc-hdmirx/ (DWC HDMI_STS DCM_CURRENT_MODE),
 * MS7200 SDK _drv_hdmi_status_get_color_depth:
 *
 *     0xEA38  hdmi_status_get_color_depth   27
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(9,SPEED) OMF2, no REGFILE.
 * MEASURED: round 117: OMF2 is load bearing, without it 29 bytes; 8 and 9, SMALL and LARGE
 * build the same 27.
 *
 * The ternary is the SDK's. An if over a preassigned local puts MOV R6,AR7 before the
 * compare, where the image has it between the SUBB and the JC.
 */
#include "ms213x_regs.h"
#include "ms213x.h"

/* DWC HDMI_STS DCM_CURRENT_MODE, [31:28]: 4, 5, 6, 7 for 24, 30, 36, 48 bit pixels */
#define DCM_CURRENT_MODE_SHIFT  28
#define DCM_MODE_24BIT          4

/* 0xEA38. The MS7200 SDK's _drv_hdmi_status_get_color_depth: the current deep colour mode as
 * the SDK's HDMI_COLOR_DEPTH_E, 0 for 8 bits per component up to 3 for 16, and 0 for a
 * mode below 24 bit. One caller, hdmi_rx_controller_get_input_config. */
unsigned char hdmi_status_get_color_depth(void)
{
    unsigned char v;

    v = (unsigned char)(read32(HDMI_STS) >> DCM_CURRENT_MODE_SHIFT);
    return v - ((v >= DCM_MODE_24BIT) ? DCM_MODE_24BIT : v);
}
