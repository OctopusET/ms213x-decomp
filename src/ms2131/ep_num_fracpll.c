/* MS2131 firmware, matching reconstruction: a DWC3 endpoint's USB endpoint number, and a short
 * run of the fractional PLL.
 *
 * ONE VENDOR MODULE (round 113 partition, the placeholder "unsorted/2885.c"). Com-less.
 *
 *   0xD294  ep_usb_number       67  called by dwc3_gadget_set_ep_config (0x4FEF)
 *   0xD31A  fracpll_pulse_on    65  called by input_state_task (0x1CFB)
 *
 * The two share no hardware; the map groups them and no measurement splits them.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE.
 *   LARGE      load bearing for both. SMALL folds MOV A,R7 / CJNE A,#3 into CJNE R7,#3 in
 *              0xD294 (63 bytes) and puts 0xD31A's two locals in DATA (55).
 *   9, OMF2    chosen, the set of the built modules. 8 gives the same bytes; V9.56
 *              overruns 0xD31A.
 *
 * RAM. ep_num, the bound endpoint numbers, heads dev_config (0x118F) in the USB globals at
 * 0x118E..0x1949, the segment every USB module reads, usb_globals.c's. 0xD31A's two locals
 * sit in its overlay frame, adjacent, which is what the INC DPTR at 0xD332 reads.
 */
#include "ms213x_regs.h"
#include <absacc.h>
#include "ms213x.h"
#include "usb.h"

#define FRACPLL_OFF      0x07   /* FRACPLL_CTL[2:0], all set = off */
#define CLK_GATE_BIT0    0x01   /* fracpll_enable.c */
#define FRACPLL_PULSE    10     /* spin2 counts */

/* 0xD294. The USB endpoint number bound to DWC3 endpoint sel. dwc3_gadget_set_ep_config puts
 * it, shifted and ORed with the direction, in DEPCFG's EP_NUMBER, so it stands where Linux's
 * dep->number >> 1 does. Physical endpoints 2..7 pair up onto the three bound numbers in
 * dev_config.ep_num, 9 takes the fourth, the rest 0. The inverse of usb_ep_slot (0xBB76). The
 * leading test is "sel <= 1", SETB CY / SUBB A,#1; "sel < 2" compiles to CLR CY / SUBB A,#2.
 */
unsigned char ep_usb_number(unsigned char sel)
{
    if (sel <= 1)
        return 0;
    if (sel == 2 || sel == 3) return dev_config.ep_num[0];
    if (sel == 4 || sel == 5) return dev_config.ep_num[1];
    if (sel == 6 || sel == 7) return dev_config.ep_num[2];
    if (sel == 9)             return dev_config.ep_num[3];
    return 0;
}

/* 0xD31A. Only while the fractional PLL is off and CLK_GATE bit 0 clear: power it on with
 * that bit set for FRACPLL_PULSE, then put both registers back. Unlike fracpll_enable it
 * leaves FRACPLL_CTL1 alone and does not wait to settle. Runs once the transmitter has its
 * mode (hdmi_mode_apply) and is unmuted; why the PLL must run briefly there is unknown. */
void fracpll_pulse_on(void)
{
    unsigned char ctl, gate;

    ctl = XBYTE[FRACPLL_CTL];
    gate = XBYTE[CLK_GATE];
    if ((ctl & FRACPLL_OFF) == 0) return;
    if (gate & CLK_GATE_BIT0) return;
    XBYTE[FRACPLL_CTL] &= ~FRACPLL_OFF;
    XBYTE[CLK_GATE] |= CLK_GATE_BIT0;
    spin2(FRACPLL_PULSE);
    XBYTE[FRACPLL_CTL] = ctl;
    XBYTE[CLK_GATE] = gate;
}
