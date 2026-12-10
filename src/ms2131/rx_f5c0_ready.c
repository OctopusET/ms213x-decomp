/* MS2131 firmware, matching reconstruction: the receiver's 0xF5C0 bit 0 read back.
 *
 * THE MODULE hdmi_rx_status_regs.c#F0D7 of the round 113 partition (work/plan/r113/
 * partition.tsv; see work/analysis/88-the-partition-map.md). 0xF5C0 matches MS2109 0xF9A0
 * at -0x3E0 (work/analysis/96-the-registers-without-names.md):
 *
 *     0xF0D7  reg_f5c0_bit0   6
 *
 * A module of its own by the map: in hdmi_rx_status_regs.c the tie runs make a cycle (round
 * 117: with 0xE912 0xEE3D 0xEEE5 a four module cycle); joined to rx_status_sample.c it is
 * admitted too, and nothing decides between the two.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE. 7, 8 and 9, SMALL and LARGE build
 * the same six bytes.
 */
#include <absacc.h>

/* 0xF5C0 bit 0, in the carry: the equaliser sweep's per tap verdict. Both callers,
 * rx_eq_train (0x8D67) and source_scan (0xCFC7), set the bit (0xF072), wait 60 delay units
 * and branch on this with JNC. The firmware never clears the bit itself; what the hardware
 * reports in it is unknown, hence the register level name. */
bit reg_f5c0_bit0(void)
{
    return XBYTE[0xF5C0] & 0x01;
}
