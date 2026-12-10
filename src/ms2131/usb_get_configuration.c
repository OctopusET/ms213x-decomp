/* MS2131 firmware, matching reconstruction: USB GET_CONFIGURATION.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/30e5.c#DFE4, work/analysis/88). One
 * function:
 *
 *   0xDFE4  usb_get_configuration  46 bytes
 *
 * Reached by the LJMP at 0x8A30 in usb_setup (0x89DD), bRequest 8. The device state at
 * DATA 0x10 is 1 when addressed and 2 when configured: the reply is the configuration
 * value 0 or 1, one byte sent through portb_write_block (0xE54F); in any other state the
 * request stalls through bit 0x14.
 *
 * RAM. The reply byte is a local: XDATA 0x1A71 lies in the overlay group, in INT0's tree
 * (work/analysis/91, X34), and this function passes it by pointer. usb_state and ep0_stall
 * lie in the USB globals (D00, B03), usb_globals.c's: externs.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE. OPTIMIZE(7) builds 49 bytes; LARGE
 * and OPTIMIZE(9) the same 46.
 */
#include "ms213x.h"
#include "usb.h"

/* GET_CONFIGURATION, Linux's composite_setup case USB_REQ_GET_CONFIGURATION: 0 when
 * addressed, 1, the one bConfigurationValue, when configured. */
void usb_get_configuration(void)
{
    unsigned char xdata cfg;

    if (usb_state == USB_STATE_ADDRESS) {
        cfg = 0;
        portb_write_block(sizeof(cfg), &cfg);
    } else if (usb_state == USB_STATE_CONFIGURED) {
        cfg = 1;
        portb_write_block(sizeof(cfg), &cfg);
    } else {
        ep0_stall = 1;
    }
}
