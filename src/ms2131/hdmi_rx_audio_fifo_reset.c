/* MS2131 firmware, matching reconstruction: the audio FIFO reset.
 *
 * ONE VENDOR MODULE (round 113 partition, "audio_meas_gate.c"). Com-less, one row:
 *
 *   0xE59C  hdmi_rx_audio_fifo_reset   37  called twice by hdmirx_audio_config (0x8743,
 *                                          0x8764), which sets bit 0x04 before the first
 *                                          call and clears it before the second
 *
 * The MS7200 SDK's ms7200drv_hdmi_rx_audio_fifo_reset, which its ms7200_hdmirx_audio_config
 * calls with TRUE and FALSE around the rate measurement as hdmirx_audio_config does:
 * AUD_FIFO_CTRL bit 0, the SDK's audio FIFO reset, follows the flag through
 * reg_modify_bool32, and 0xFC3B bit 0, in the audio block hdmi_rx_phy.c programs at
 * FC00..FC10, follows its inverse, where the SDK's second write goes to REG_AUPLL_CFG_CTRL.
 * That 0xFC3B is that register is not established.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE.
 *   LARGE      load bearing: reg_modify_bool32 takes its mask in its XDATA parameter block
 *              (MOV DPTR,#1AF8H). SMALL stores it to DATA.
 *   OMF2       load bearing: without it !hold is the jump over form, 39 bytes, not the
 *              image's MOV R3,#0 / JB / MOV R3,#1.
 *   9          chosen, the set of the built modules. 8 gives the same bytes.
 *
 * RAM: none. hold is the bit parameter the caller sets (bit 0x04), and the image's MOV 07H,C
 * is reg_modify_bool32's (bit 0x07); both are in the bit overlay group, work/analysis/91.
 */
#include "ms213x_regs.h"
#include "ms213x.h"

#define AFIF_INIT       1       /* AUD_FIFO_CTRL bit 0, dwc-hdmirx aml "audio FIFO reset" */

/* 0xE59C. Hold the audio FIFO in reset, or release it; 0xFC3B bit 0 moves the other way. */
void hdmi_rx_audio_fifo_reset(bit hold)
{
    reg_modify_bool32(AUD_FIFO_CTRL, AFIF_INIT, hold);
    regModifyBool(0xFC3B, 0x01, !hold); /* SDK: REG_AUPLL_CFG_CTRL bit 0; same? unknown */
}
