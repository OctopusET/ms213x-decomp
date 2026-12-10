/* MS2131 firmware, matching reconstruction: PHY_EQCTRL1 of the three HDMI RX PHY channels set
 * to one word.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/2a46.c#DDE0, work/analysis/88): one
 * function and the block C51 lifts out of it:
 *
 *   0xDDE0  phy_eqctrl1_write  36 bytes
 *   0xDE04  L?0004             12 bytes, reload v and call hdmi_reg_write
 *
 * Both block sites are in this function, so C51 parks the block right after it, as the image
 * has it. The label is an allocation counter: any code change renumbers it.
 *
 * RAM. None of its own: high is bit 0x01 and v is XDATA 0x1AB1, both in the overlay groups
 * (work/analysis/91, B00 and X34).
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED), no REGFILE.
 *   LARGE  puts v in XDATA. SMALL builds 42 bytes and no block; SMALL with v xdata builds
 *          the image's.
 *   9      the level at which C51 lifts the block; 10 and SIZE build the same.
 */
#include "video.h"

/* PHY_EQCTRL1 of every channel: 0x4445 above 200 MHz TMDS, else 0x4444. The one caller is
 * rx_bringup (0x9891, hdmi_rx_phy.c), which passes freq > 20000. What the fields select is
 * unknown; no reference programs this register. */
void phy_eqctrl1_write(bit high)
{
    unsigned int v;

    v = high ? 0x4445 : 0x4444;
    hdmi_reg_write(PHY_EQCTRL1_CH0, v);
    hdmi_reg_write(PHY_EQCTRL1_CH1, v);
    hdmi_reg_write(PHY_EQCTRL1_CH2, v);
}
