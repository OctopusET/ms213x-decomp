/* MS2131 firmware, matching reconstruction: the transmitter's video and audio reset.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv): one function, no
 * common block segment. The file keeps the module's old name.
 *
 *   0xEE5F  hd_tx_shell_reset_enable   16 bytes
 *
 * The MS7210 SDK's ms7210drv_hd_tx_shell_reset_enable, HAL_ToggleBits(MISC_HD_RST, video |
 * audio, !b_en), with HD_TX_MISC_RST[1:0] for the two bits. The one caller, hdmi_mode_apply
 * (0x95A5), calls it at 0x95D5 with 1 and at 0x9640 with 0, where the SDK's
 * ms7210drv_hd_tx_shell_config calls it with TRUE and FALSE. The bit parameter is bit 0x03, in
 * the bit overlay group (work/analysis/91).
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(9,SPEED) OMF2, no REGFILE.
 * MEASURED: on this file:
 *   OMF2  load bearing: the negated bit is MOV R3,#0 / JB bit,$+5 / MOV R3,#1 only under
 *         OMF2 (work/analysis/59); OMF51 is two bytes longer.
 *   8     a floor, at 7 the row is three bytes longer. 9 and 10 build it the same.
 *   The memory model and SPEED or SIZE do not change a byte.
 */
#include "ms213x.h"
#include "ms213x_regs.h"

/* HD_TX_MISC_RST[1:0], set = released. The SDK's video and audio resets are bits 0 and 4;
 * these two match them by call site only, and which bit is which is unknown. */
#define HD_TX_RST_VIDEO_AUDIO  0x03

/* 0xEE5F. Assert (enable = 1) or release the transmitter's video and audio reset. */
void hd_tx_shell_reset_enable(bit enable)
{
    regModifyBool(HD_TX_MISC_RST, HD_TX_RST_VIDEO_AUDIO, !enable);
}
