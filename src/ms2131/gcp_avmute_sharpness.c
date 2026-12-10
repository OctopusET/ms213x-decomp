/* MS2131 firmware, matching reconstruction: the received General Control Packet's AV mute,
 * and the sharpness enable.
 *
 * ONE VENDOR MODULE (round 113 partition, work/analysis/88-the-partition-map.md, the
 * placeholder "unsorted/2910.c", less 0xEBA0). Com-less. Hardware/SDK refs:
 * work/analysis/regmap.md (SHARPNESS 0xF6B0) and MS7200 SDK
 * ms7200drv_hdmi_rx_controller_get_gcp_avmute (work/analysis/25-verify-priorart.md 4.1).
 *
 *   0xEE8D  hdmi_rx_controller_get_gcp_avmute  15  called by input_state_task (0x1D74)
 *   0xF00B  sharpness_set                      11  called by frame_rate_apply (0x4BAB)
 *
 * The two share no hardware; the map groups them and no measurement splits them. The map's
 * third member, 0xEBA0 rx_reset_pulse, is in hdmi_rx_eq.c: C51 cuts that module's 0xD018 tail
 * only with it there.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, chosen, the set of the built
 * modules. SMALL and LARGE, level 8 and 9, V9.56 and V9.60.7.0 give these bytes.
 */
#include "ms213x_regs.h"
#include "ms213x.h"

#define GCP_AVMUTE  0x02    /* PDEC_GCP_AVMUTE bit 1, the SDK's AV mute bit */

/* 0xF00B. 0xF6B0 bit 0, sharpness (regmap.md). */
void sharpness_set(unsigned char on)
{
    regModifyBool(SHARPNESS, 0x01, on);
}

/* 0xEE8D. PDEC_GCP_AVMUTE bit 1, the GCP's AV mute: the MS7200 SDK's
 * ms7200drv_hdmi_rx_controller_get_gcp_avmute. The caller branches on the carry. */
bit hdmi_rx_controller_get_gcp_avmute(void)
{
    return (bit)(read32(PDEC_GCP_AVMUTE) & GCP_AVMUTE);
}
