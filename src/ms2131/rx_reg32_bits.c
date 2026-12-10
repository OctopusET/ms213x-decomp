/* MS2131 firmware, matching reconstruction: four single purpose HDMI RX register helpers,
 * two of them through the 32 bit read-modify-write reg_modify_bool32.
 *
 * ONE VENDOR MODULE (round 108 partition, reg32_access_evt_ack.c, work/analysis/88):
 *
 *   0xE0EB  errdet_clr                   43
 *   0xE5C1  hdmirx_hdcp_init             37
 *   0xEC28  hdmi_rx_audio_output_enable  22
 *   0xF08D  src_detect_bit                8
 *
 * The four are one module by the map only.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(8,SPEED), no REGFILE.
 *   LARGE  hdmirx_hdcp_init reads key from its XDATA parameter block (0x1AAF), and every
 *          reg_modify_bool32 call writes the mask to its block (0x1AF8). SMALL builds 41,
 *          17 and 23 bytes.
 *   8      folds the tail calls; at 7 the other three are one byte longer each.
 *   SPEED  at SIZE hdmirx_hdcp_init is 32 bytes.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"

#define SRC_DETECT_5V       0x01    /* SRC_DETECT bit 0, 1 while a source is cabled */
#define SAO_OUTPUT_DIS      0x7FE   /* AUD_SAO_CTRL[10:1], the SDK's I2S and S/PDIF disables */
#define ERRDET_CLR          0x8000  /* HDMI20_CONTROL bit 15, the SDK's errdet clear */
#define ERRDET_CLR_SETTLE   10      /* delay_units after the clear pulse */

extern void hdmi_rx_controller_hdcp_init(unsigned char *ksv, unsigned char *keys); /* 0x8901 */
extern void hdmi_rx_hdcp_encryption_enable(bit on);                             /* 0xECAA */

/* 0xF08D. The source detect bit, for src_detected (0xF0BB). The MS7200 SDK's
 * ms7200drv_hdmi_rx_5v_det reads its own REG_MISC_5V_DET the same way. */
unsigned char src_detect_bit(void)
{
    return XBYTE[SRC_DETECT] & SRC_DETECT_5V;
}

/* 0xEC28. The SDK's ms7200drv_hdmi_rx_audio_output_enable: clears the output disables to
 * enable. Called by hdmi_rx_config with 1. */
void hdmi_rx_audio_output_enable(bit enable)
{
    reg_modify_bool32(AUD_SAO_CTRL, SAO_OUTPUT_DIS, !enable);
}

/* 0xE0EB. The SDK's _drv_errdet_clr, a pulse on the character error counters' clear bit,
 * with a delay after that the SDK does not have. Called by phy_eq_preset_apply
 * (hdmi_rx_phy.c) and errdet_wrong_status (lane_error_probe.c). */
void errdet_clr(void)
{
    reg_modify_bool32(HDMI20_CONTROL, ERRDET_CLR, 1);
    reg_modify_bool32(HDMI20_CONTROL, ERRDET_CLR, 0);
    delay_units(ERRDET_CLR_SETTLE);
}

/* 0xE5C1. The SDK's ms7200_hdmirx_hdcp_init (ms7200.c): load the KSV and keys, then turn
 * encryption on. Reached from hdcp_keys_set (hdmi_input.c). */
void hdmirx_hdcp_init(unsigned char *ksv, unsigned char *key)
{
    hdmi_rx_controller_hdcp_init(ksv, key);
    hdmi_rx_hdcp_encryption_enable(1);
}
