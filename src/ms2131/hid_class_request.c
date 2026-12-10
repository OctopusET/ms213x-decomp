/* MS2131 firmware, matching reconstruction: the USB HID class request handler.
 *
 * ONE VENDOR MODULE (round 113 partition, "unsorted/a54c.c#E314"). Com-less, one row:
 *
 *   0xE314  hid_class_request   42  reached by LJMP from usb_setup (0x8A64) once the
 *                                   standard request dispatcher has matched the interface
 *
 * The four cases are GET_REPORT, GET_IDLE, SET_REPORT and SET_IDLE. Written 1, 2, 9, 0x0A,
 * C51 emits the compare chain 2, 9, 0x0A, 1 and places the case 1 body inline, as the image
 * has it; any other of the 24 orders moves the displacements.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, chosen, the set of the built
 * modules. No part is load bearing: SMALL and LARGE, level 8 and 9, V9.56 and V9.60.7.0
 * give these bytes.
 *
 * RAM. The setup packet (DATA 0x08), 0x119C and the two bits 0x22.4 and 0x22.5 are USB
 * globals, usb_globals.c's; the bit names are usb_ep0_control.c's.
 * 0x119C, dev_config.if_hid_only, is the interface number of the HID only configuration
 * (0x025B): it is compared with wIndex here and at 0x8A5E before this handler is reached.
 */
#include "usb.h"

extern void hid_feature_in(void);               /* 0x9063 */
extern void ep0_send_status(void);              /* 0xF056, sends the 8 byte command block */
extern void wvalue_high_store(void);            /* 0xF0D0, hid_idle_4ms = wValue >> 8 */
extern void hid_get_idle(void);                 /* 0xEF86 */

/* 0xE314. HID 1.11 7.2 class requests to the HID interface. GET_REPORT in HID only mode
 * on the HID only interface is the vendor channel's IN half; otherwise it returns the
 * command block. SET_REPORT is served by hid_class_req (hid_set_report.c), so its arm is
 * empty. Any other request stalls. */
void hid_class_request(void)
{
    switch (setup.bRequest) {
    case HID_REQ_GET_REPORT:
        if (dev_config.if_hid_only == setup.wIndex.b.lo && hid_only)
            hid_feature_in();
        else
            ep0_send_status();
        break;
    case HID_REQ_GET_IDLE:
        hid_get_idle();
        break;
    case HID_REQ_SET_REPORT:
        break;
    case HID_REQ_SET_IDLE:
        wvalue_high_store();
        break;
    default:
        ep0_stall = 1;
        break;
    }
}
