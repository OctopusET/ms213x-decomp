/* MS2131 firmware, matching reconstruction: the colour space converter's two colour spaces.
 *
 * ONE VENDOR MODULE (round 113 partition, work/analysis/88-the-partition-map.md,
 * "video_mode_apply.c"). Com-less, one row. Hardware/SDK refs:
 * work/analysis/90-the-colour-path-between-two-builds.md (loop-out CSC),
 * work/analysis/96-the-registers-without-names.md (0xF005/0xF00D bit 5), and MS7210 SDK
 * ms7210drv_csc_config_input / _output:
 *
 *   0xCD82  csc_config   76  called from hdmi_input.c (0x1FFB)
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, REGFILE video_mode_apply.reg.
 *   LARGE      load bearing: clk_rpt is spilled to its XDATA parameter block, the first
 *              thing the function does. SMALL builds 68 bytes.
 *   REGFILE    load bearing, one record, LX51's $180008C0 _csc_code: the second call
 *              reloads its argument from R5 and the first result is kept in R4, so
 *              csc_code spares R5 and destroys R7 and R6. Without it, 93 bytes.
 *   9, OMF2    chosen, the set of the built modules. 8 gives the same bytes.
 */
#include "ms213x_regs.h"
#include "ms213x.h"

extern unsigned char csc_code(unsigned char cs);       /* 0xECBF, swap_mode.c */

#define CSC_OUT_SHIFT       2
#define PIXEL_REP_SHIFT     4
#define PIXEL_REP_MASK      0xF8    /* [7:4] and bit 3 */
#define PIXEL_REP_BIT3      0x08    /* always set; unknown */

/* 0xCD82. The MS7210 SDK's ms7210drv_csc_config_input and _output in one: two HDMI_CONFIG_T
 * colour spaces into CSC_CTRL [1:0] and [3:2], the caller's second one already cut back to
 * what the sink takes, then the pixel repetition. */
void csc_config(unsigned char cs_in, unsigned char cs_out, unsigned char clk_rpt)
{
    unsigned char m;

    cs_in = csc_code(cs_in);
    m = cs_in | (csc_code(cs_out) << CSC_OUT_SHIFT);
    /* Bit 5 of 0xF005/0xF00D set in order before CSC_CTRL; hdmi_input.c sets bit 3 of the
     * same pair in audio_route_set (work/analysis/96-the-registers-without-names.md, unknown). */
    regSetBits(0xF005, 0x20);
    regSetBits(0xF00D, 0x20);
    regModify(CSC_CTRL, 0x0F, m);                       /* [1:0] in, [3:2] out */
    regModify(PIXEL_REP_CTRL, PIXEL_REP_MASK, (clk_rpt << PIXEL_REP_SHIFT) | PIXEL_REP_BIT3);
}
