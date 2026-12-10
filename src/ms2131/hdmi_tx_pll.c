/* MS2131 firmware, matching reconstruction: the transmitter PHY's fixed setup.
 *
 * ONE VENDOR MODULE (round 113 partition, the placeholder "unsorted/274b.c"). The file keeps
 * the module's old name. Com-less, one row:
 *
 *   0xCA76  hd_tx_phy_init   79  called once, by hdmi_mode_apply (hdmi_tx_ddc.c, 0x95C2),
 *                                with the mode's TMDS clock in 10 kHz units
 *
 * It clears SERM_MODE bit 3 (meaning unknown) and writes four fixed words to registers of the
 * device behind the serial master (serm_write16). That device is the HDMI PHY by the vendor's
 * own command names (work/analysis/93, READ/WRITE_HDMI_PHY_REG) and the transmitter's by
 * where hdmi_mode_apply uses it (work/analysis/92 section 7). Named for its place: it is the
 * first call where the MS7210 SDK's ms7210drv_hd_tx_phy_config calls
 * ms7210drv_hd_tx_phy_init(u16_video_clk), which also takes the clock in 10 kHz and splits
 * on it. The four registers and their values are unknown.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE.
 *   LARGE      load bearing: clk and band live in this function's XDATA frame, 0x1AE4 and
 *              0x1AE6, inside the overlay group (work/analysis/91). SMALL puts them in DATA,
 *              68 bytes.
 *   9, OMF2    chosen, the set of the built modules. 8 and V9.56 give the same bytes.
 *
 * band is stored and never read; the store is in the image (0xCA94..0xCAA0), so the vendor's
 * source had it.
 */
#include "ms213x.h"
#include "ms213x_regs.h"

extern void serm_write16(unsigned char reg, unsigned int val);        /* 0xD49F */

/* 10 kHz units. 165 MHz is the DVI and HDMI 1.0-1.2 TMDS limit; why it is the cut here is
 * unknown (ms7210drv_hd_tx_phy_init splits at 20000). */
#define TMDS_165MHZ  16500

/* 0xCA76. Fixed PHY setup ahead of serm_pll_program; clk only feeds the dead band. */
void hd_tx_phy_init(unsigned int clk)
{
    unsigned char band;

    regClearBits(SERM_MODE, 0x08);
    if (clk <= TMDS_165MHZ)
        band = 1;
    else
        band = 2;
    serm_write16(0x17, 0x0006);         /* PHY register and value unknown, as below */
    serm_write16(0x0e, 0x018c);
    serm_write16(0x09, 0x8039);
    serm_write16(0x19, 0x0003);
}
