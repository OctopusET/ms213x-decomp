/* MS2131 firmware, matching reconstruction: the receiver's F5ED/F5CF switch and the USB
 * re-enumeration.
 *
 * THE MODULE unsorted/28da.c of the round 113 partition (work/plan/r113/partition.tsv), two
 * functions that share no hardware:
 *
 *     0xE242  f5ed_f5cf_enable   42   one of two exclusive receiver states, by the flag
 *     0xE678  usb_reenumerate    35   drop off the bus and start the USB device again
 *
 * The map keeps them together because round 108 found nothing to part them: no rule of
 * tools/c51partcheck decides it, and both build at one directive set. The grouping is
 * CHOSEN, the map's, and nothing else is claimed by it.
 *
 * 0xE242 steers the HDMI receiver between 0xF5ED bit 0 (MS2109 0xF9CD) and 0xF5CF bit 5
 * (MS2109 0xF9AF, the register the RX reset pulse 0xEBA0 also drives), setting one before
 * clearing the other, with a 200 unit settle on the way in (matching MS2109 D7's 200 unit
 * settle; work/analysis/96-the-registers-without-names.md). What either bit does is unknown:
 * no SDK or note names them. Its flag is a bit PARAMETER: every caller (hdmi_input.c's input
 * start, restart and path stop, output_recycle.c's two passes) writes bit 0x01 and calls,
 * and bit 0x01 lies in the bit overlay group (work/analysis/91-the-ram-map.md).
 *
 * 0xE678 stops the controller (soft_disconnect, 0xEF0F: dwc3_gadget_run_stop(0)), waits,
 * zeroes the USB device state, writes 0xF21E = 0x58 (the only write site to 0xF21E in any
 * image; work/analysis/96-the-registers-without-names.md), and restarts the USB device
 * (0xE218) with interrupts off. Its one caller is housekeeping_pass, the LCALL at 0xA105.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE, both rows.
 * MEASURED: round 117 in this file: the round 102 register file changes no byte.
 *
 * DATA: usb_state (DATA 0x10) and stream_live (XDATA 0x12A2) are the USB globals,
 * usb_globals.c's.
 *
 * NOTHING IS WRITTEN UNNATURALLY here.
 */
#include <absacc.h>
#include "ms213x.h"
#include "usb.h"

sfr IE = 0xA8;
sbit EA = IE ^ 7;

extern unsigned char soft_disconnect(void);     /* 0xEF0F */

/* ---------------------------------------------------------------- 0xE242, 42 bytes
 * on: 0xF5ED bit 0 set, 200-unit settle, 0xF5CF bit 5 cleared; off: the reverse, no settle.
 * Maps to MS2109 0xF9CD / 0xF9AF (-0x3E0); bit functions unknown (work/analysis/96).
 */
void f5ed_f5cf_enable(bit on)
{
    if (on) {
        regSetBits(0xF5ED, 0x01);       /* MS2109 0xF9CD bit 0; role unknown */
        delay_units(200);
        regClearBits(0xF5CF, 0x20);     /* MS2109 0xF9AF bit 5; role unknown */
    } else {
        regSetBits(0xF5CF, 0x20);
        regClearBits(0xF5ED, 0x01);
    }
}

/* ---------------------------------------------------------------- 0xE678, 35 bytes
 * Drop off the bus long enough for the host to see a disconnect, then come back as a new
 * device: Linux's pullup off, wait, pullup on, with the device state reset in between.
 */
void usb_reenumerate(void)
{
    soft_disconnect();
    spin2(200);                         /* ~200 ms disconnect hold (two calls = ~400 ms) */
    spin2(200);
    usb_state = USB_STATE_DEFAULT;
    XBYTE[0xF21E] = 0x58;               /* sole write site in all images; role unknown (note 96) */
    EA = 0;
    stream_live = 0;
    usb_start();
    EA = 1;
}
