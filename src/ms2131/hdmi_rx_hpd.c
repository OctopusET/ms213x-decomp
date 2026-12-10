/* MS2131 firmware, matching reconstruction: the HDMI receiver's hot plug.
 *
 * THE MODULE hdmi_rx_phy_timing.c of the round 113 partition (work/plan/r113/partition.tsv):
 *
 *     0xE6BE  hdmi_rx_controller_hpd_set   35
 *
 * Both flags are bit PARAMETERS in the bit overlay group (work/analysis/91): edid_task writes
 * bit 0x06 and calls, and this writes bit 0x07, reg_modify_bool32's, before its tail jump.
 * The long mask goes to reg_modify_bool32's XDATA parameter block at 0x1AF8.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: round 117: LARGE sends the mask to the callee's XDATA block; SMALL is one byte
 * short unless the prototype carries `large`. LARGE is chosen: the callee is a LARGE module's.
 *
 * MS2131_LIB2027 (lib 0xCC38, 82 bytes): dropping hot plug also pulses SCDC_CONFIG bit 1
 * (work/analysis/90, "out_enable_apply").
 */
#include "ms213x_regs.h"
#include "ms213x.h"

#define HOT_PLUG_DETECT 1UL     /* HDMI_SETUP_CTRL bit 0 */

/* The MS7200 SDK's ms7200drv_hdmi_rx_controller_hpd_set: the EDID side first, where the SDK
 * releases the EDID reset (MISC_RST_CTRL1 bit 2), here 0xF063 bit 3 (hsdaoh gates EDID I2C
 * access on it; work/analysis/96-the-registers-without-names.md); then HDMI_SETUP_CTRL bit 0,
 * HOT_PLUG_DETECT in both dwc-hdmirx headers.
 * edid_task (hdmi_input.c) drops it while a new EDID goes in and raises it after. */
#ifdef MS2131_LIB2027
/* lib: hot plug low also pulses SCDC_CONFIG bit 1 for ten delay units */
void hdmi_rx_controller_hpd_set(bit ready)
{
    regModifyBool(0xF063, 0x08, ready);
    reg_modify_bool32(HDMI_SETUP_CTRL, HOT_PLUG_DETECT, ready);
    if (!ready) {
        reg_modify_bool32(SCDC_CONFIG, 2UL, 1);
        delay_units(10);
        reg_modify_bool32(SCDC_CONFIG, 2UL, 0);
    }
}
#else
/* Non-lib build: drives 0xF063 bit 3 and HOT_PLUG_DETECT only (no SCDC_CONFIG pulse). */
void hdmi_rx_controller_hpd_set(bit ready)
{
    regModifyBool(0xF063, 0x08, ready);
    reg_modify_bool32(HDMI_SETUP_CTRL, HOT_PLUG_DETECT, ready);
}
#endif
