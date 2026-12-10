/* MS2131 firmware, matching reconstruction: the receiver's HDCP data enable, a pad bit and
 * the received audio InfoFrame's channel count.
 *
 * THE MODULE unsorted/25a8.c of the round 113 partition (work/plan/r113/partition.tsv):
 *
 *     0xE3E3  hdmi_rx_controller_hdcp_data_enable   41
 *     0xEE6F  unit2_enable                          15
 *     0xEFD0  pdec_get_audio_channels               12
 *
 * Both flags are bit parameters, passed in bit 0x01 of the bit overlay group
 * (work/analysis/91).
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: round 117: LARGE is load bearing for 0xE3E3, whose two longs go to
 * reg_modify32's XDATA parameter block (0x1B04, 0x1B08); under SMALL it builds 43 bytes.
 * OPTIMIZE(9) builds the same.
 */
#include "ms213x_regs.h"
#include <absacc.h>
#include "ms213x.h"

/* HDMI_SYNC_CTRL[29:28], which the SDK writes 1 to pass HDCP data and 2 to block it; the
 * DWC databooks to hand do not name the field. */
#define SYNC_HDCP_DATA_MASK     0x30000000UL
#define SYNC_HDCP_DATA_ON       0x10
#define SYNC_HDCP_DATA_OFF      0x20

#define UNIT_OFF_2              0x04
#define AIF_CC                  0x07    /* PB1 CC2..CC0, CTA-861: channel count less one */

/* 0xE3E3. The MS7200 SDK's ms7200drv_hdmi_rx_controller_hdcp_data_enable, expression for
 * expression. pixclk_monitor (hdmi_input.c) disables it before a receiver reset and enables
 * it after rx_bringup; clock_rate_apply (hdmi_rx_phy.c) also calls it. */
void hdmi_rx_controller_hdcp_data_enable(bit enable)
{
    reg_modify32(HDMI_SYNC_CTRL, SYNC_HDCP_DATA_MASK,
                 (unsigned long)(enable ? SYNC_HDCP_DATA_ON : SYNC_HDCP_DATA_OFF) << 24);
}

/* 0xEE6F. power_gate_f015.c's unit4_enable on UNIT_OFF bit 2: on clears the off bit. Its one
 * caller, pad_f01d_low_init (0xEE1B), passes 1. What bit 2 switches is unknown. */
void unit2_enable(bit on)
{
    if (on)
        XBYTE[UNIT_OFF] &= ~UNIT_OFF_2;
    else
        XBYTE[UNIT_OFF] |= UNIT_OFF_2;
}

/* 0xEFD0. The SDK's _drv_pdec_get_audio_channels: the received audio InfoFrame's channel
 * count field. Its one caller, hdmi_rx_controller_get_input_config (0x629A), stores it as
 * audio_channels. */
unsigned char pdec_get_audio_channels(void)
{
    return read32(PDEC_AIF_PB0) & AIF_CC;
}
