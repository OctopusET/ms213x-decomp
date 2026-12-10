/* MS2131 firmware, matching reconstruction: the class GET_CUR router, the received AVI VIC
 * and the 0xFD04 bit.
 *
 * THE MODULE hdmi_rx_status_regs.c of the round 113 partition (work/plan/r113/partition.tsv,
 * work/analysis/88-the-partition-map.md), less the two OPTIMIZE(7) members
 * (rx_status_sample.c, split round 117). The three share no hardware; the grouping is the
 * map's.
 *
 *     0xE912  class_get_cur_route  31  UVC/UAC GET_CUR router (work/analysis/usbdesc.md)
 *     0xEE3D  pdec_get_vic         17  AVI InfoFrame PB4 VIC (work/analysis/90-the-colour-path-between-two-builds.md,
 *                                      references/vendor-src/macrosilicon-ms7200-sdk)
 *     0xEEE5  fd04_bit2_apply      14  SERM_MODE 0xFD04 bit 2 (work/analysis/11-register-map.md,
 *                                      work/analysis/96-the-registers-without-names.md)
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE, every row.
 * MEASURED: round 117:
 *   8   load bearing for 0xE912 and 0xEEE5: their tail jumps need it, and at 7 they
 *       overrun by two bytes and one. 9 and LARGE build the same bytes. 0xEE3D builds at
 *       any level.
 *   No REGFILE. With the round 3 one, 0xE912 overruns by two.
 *
 * RAM. The setup packet (DATA 0x08) and the interface numbers (fields of dev_config) are the
 * USB globals, usb_globals.c's (work/analysis/91-the-ram-map.md).
 */
#include "ms213x_regs.h"
#include "ms213x.h"
#include "usb.h"

extern void uvc_vc_get_cur(void);               /* 0x91EB */
extern void uac_get_cur(void);                  /* 0xDCE9 */

/* ---------------------------------------------------------------- 0xE912, 31 bytes
 * GET_CUR, slot 0 of usb_setup's class table (0x8AA0): VideoControl, VideoStreaming or
 * AudioControl by the interface in the low byte of wIndex. else-if, not three ifs: the
 * first two arms tail jump, which C51 does only when nothing follows them. */
void class_get_cur_route(void)
{
    if (dev_config.if_vc == (unsigned char)setup.wIndex.w)
        uvc_vc_get_cur();
    else if (dev_config.if_vs == (unsigned char)setup.wIndex.w)
        uvc_vs_probe_reply();
    else if (dev_config.if_ac == (unsigned char)setup.wIndex.w)
        uac_get_cur();
}

/* ---------------------------------------------------------------- 0xEE3D, 17 bytes
 * The MS7200 SDK's _drv_pdec_get_vic: the VIC from PB4 of the received AVI InfoFrame
 * (work/analysis/90). The one caller, hdmi_rx_controller_get_input_config (0x6169), stores
 * it in struct hdmi_info's vic. */
unsigned char pdec_get_vic(void)
{
    return (unsigned char)(read32(PDEC_AVI_PB) >> 24) & 0x7F;
}

/* ---------------------------------------------------------------- 0xEEE5, 14 bytes
 * 0xFD04 bit 2 = on. The one caller, hdmi_input_start (0x7E21), sets it once at bring-up,
 * after the serial master timing; 0xFD04 is in the serial master block (11-register-map.md),
 * and what bit 2 does is unknown. on is a bit parameter in the bit overlay group
 * (work/analysis/91). */
void fd04_bit2_apply(bit on)
{
    regModifyBool(SERM_MODE, 0x04, on);
}
