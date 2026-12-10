/* MS2131 firmware, matching reconstruction: the fractional PLL's enable.
 *
 * THE MODULE unsorted/dbe8.c of the round 113 partition (work/plan/r113/partition.tsv), plus
 * fracpll_disable from vector_gap_routines.c (round 120):
 *
 *     0xDBE8  fracpll_enable   52   the fractional PLL's power, slot 4, and two bits with it
 *     0x0016  fracpll_disable   5   fracpll_enable(0), in the gap after external 1
 *
 * One flag drives three fields: FRACPLL_CTL bits 2:0 inverted (set = off), then CLK_GATE bit 0
 * and FRACPLL_CTL1 bit 1 straight, with a settle between on the enabling edge only. The MS7210
 * SDK's ms7210drv_hd_tx_phy_power_enable drives its PLL power field the same way,
 * HAL_ToggleBits(PLL_POWER_REG, MSRT_BITS2_0, !b_enable). pixel_pll_program (pixel_clock_pll.c)
 * calls it with 0 before it writes the divider and with 1 after; fracpll_disable turns the PLL
 * off at the end of hdmi_input.c's input bring up and capture park.
 *
 * The flag is a bit PARAMETER. Every caller writes bit 0x01 and calls: 0x0016
 * (fracpll_disable, CLR 0x01 / LJMP 0xDBE8) and 0x76E2 / 0x773F (pixel_clock_pll.c,
 * fracpll_enable(0) and fracpll_enable(1)). Bit 0x01 lies in the bit overlay group, where
 * C51 passes bit parameters (work/analysis/91).
 *
 * fracpll_disable moved here so the vector gap routines link in image order: with it in
 * vector_gap_routines.c that module sits on both sides of MJPEG_ENCODER (0x0006, 0x000E,
 * 0x0016) and tools/s8order drops the edge.
 * MEASURED: round 117 checked this module admitted by tools/s8order.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(9,SPEED) OMF2, no REGFILE, both rows.
 * MEASURED: round 117:
 *   OMF2      load bearing. Without it C51 materialises !on and on as the branch around
 *             form and the function is 54 bytes; with it, MOV R3,#0 / JB / MOV R3,#1 and
 *             the MOV C,bit / CLR A / RLC A the image has (the 0/1 class of
 *             work/analysis/53 and 61, which OMF2 emits, work/analysis/65; the row
 *             closed in round 85).
 *   8 and 9, SMALL and LARGE, C51VER(956) and the default build: the same 52 bytes.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY: the negation is evaluated inside the argument list.
 * Through a named local C51 builds the branch around form, two bytes more (round 85).
 */
#include "ms213x_regs.h"
#include "ms213x.h"

extern void regModifyBool(unsigned int addr, unsigned char mask, unsigned char flag); /* 0xE896 */

#define FRACPLL_OFF      0x07   /* FRACPLL_CTL[2:0], all set = off */
#define CLK_GATE_BIT0    0x01   /* pll_gate's bit for slot 8; why it follows slot 4 is unknown */
#define FRACPLL_CTL1_B1  0x02
#define FRACPLL_SETTLE   10     /* delay_units */

/* 0xDBE8. Power the fractional PLL on or off, CLK_GATE bit 0 and FRACPLL_CTL1 bit 1 with
 * it; what those two bits do is unknown. */
void fracpll_enable(bit on)
{
    regModifyBool(FRACPLL_CTL, FRACPLL_OFF, !on);
    if (on)
        delay_units(FRACPLL_SETTLE);
    regModifyBool(CLK_GATE, CLK_GATE_BIT0, on);
    regModifyBool(FRACPLL_CTL1, FRACPLL_CTL1_B1, on);
}

/* 0x0016. Power the fractional PLL off; hdmi_input.c's bring up and capture park call
 * it. */
void fracpll_disable(void)
{
    fracpll_enable(0);
}
