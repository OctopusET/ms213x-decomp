/* MS2131 firmware, matching reconstruction: the packed video status byte, and the received
 * AVI InfoFrame's scan information.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/analysis/88-the-partition-map.md,
 * work/plan/r113/partition.tsv, unsorted/2626.c). Hardware/SDK refs:
 * work/analysis/96-the-registers-without-names.md (0xF6EA),
 * work/analysis/90-the-colour-path-between-two-builds.md (AVI PB1 S[1:0]), and MS7200 SDK
 * _drv_pdec_get_scan_info:
 *
 *   0xEDC1  video_status_get     18 bytes
 *   0xEFC4  pdec_get_scan_info   12
 *
 * Nothing ties the two but the file they were matched in.
 * MEASURED: c51partcheck admits each alone. 0xEABF, matched in the same file, is
 * in_format_enable.c.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: 8 is a floor, at 7 each row is a byte longer; 9, 10, both models, SIZE and OMF2
 * build the same.
 */
#include "ms213x_regs.h"
#include <absacc.h>
#include "ms213x.h"

#define AVI_PB1_S   0x03    /* PB1 S1:S0, CTA-861 scan information */

/* ---- 0xEDC1. VIDEO_MUTE bit 0, the flag video_mute_set writes, in bit 7 over 0xF6EA[4:0],
 * the field video_status_set writes. video_restart saves the byte across its restart and
 * puts both back. The shift by 7 is why C51 emits
 * SWAP A and three RLC A rather than a rotate. */
unsigned char video_status_get(void)
{
    return (XBYTE[VIDEO_MUTE] << 7) | (XBYTE[0xF6EA] & 0x1F);
}

/* ---- 0xEFC4. The MS7200 SDK's _drv_pdec_get_scan_info: the received AVI InfoFrame's scan
 * information, for hdmi_rx_controller_get_input_config. */
unsigned char pdec_get_scan_info(void)
{
    return read32(PDEC_AVI_PB) & AVI_PB1_S;
}
