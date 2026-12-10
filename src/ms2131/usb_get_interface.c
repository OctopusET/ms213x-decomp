/* MS2131 firmware, matching reconstruction: USB GET_INTERFACE, and the veneer to the EP0
 * block transfer.
 *
 * ONE VENDOR MODULE (round 108 partition, usb_get_interface.c, work/analysis/88). Two
 * functions:
 *
 *   0xCBFE  usb_get_interface   78 bytes
 *   0xF114  set_sel_data_thunk   3 bytes, LJMP 0xEF79
 *
 * usb_get_interface is bRequest 10 of usb_setup (0x89DD). It answers only when the device is
 * configured (usb_state 2) and the interface in the low half of wIndex is below
 * bNumInterfaces, byte 4 of the configuration descriptor at 0x1341. The reply is the
 * alternate setting that SET_INTERFACE latched for that interface, video streaming or one of
 * the two audio streaming ones, and 0 for any other; everything else stalls. It mirrors
 * usb_set_interface in usb_ep0_control.c, whose names the interface and alt setting externs
 * take. set_sel_data_thunk is one entry of the three byte run at 0xF0F9..0xF116, the
 * only way to 0xEF79; its one caller is the LJMP at 0xB525 in ep0_setup (0xB519). The two are
 * one module by the map only.
 *
 * RAM. The reply byte is a local: XDATA 0x1A71 lies in the overlay group, in INT0's tree
 * (work/analysis/91, X34), and the function passes it by pointer. Everything else lies in
 * the USB globals (D00, B03, X32, usb_globals.c) or DATA 0x30..0x37 (uvc_controls.c):
 * externs.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(8,SPEED), no REGFILE.
 *   LARGE  puts the reply byte in XDATA; SMALL builds 70 bytes.
 *   8      folds both tail calls; at 7 the two are 85 and 4 bytes. 9 and SIZE build the same.
 *
 * WRITTEN UNNATURALLY, AND WHY. The interface number is copied into the local iface, which
 * lives in R7: the first two compares are CJNE A,AR7 and the third reads DATA 0x0D again,
 * CJNE A,0DH, so the third is written against the packet field.
 * MEASURED: all three against iface build CJNE A,AR7 at +46; none against iface is 77 bytes;
 * the two alt_aud arms joined with || are 76.
 */
#include "ms213x.h"
#include "usb.h"

extern void set_sel_data_drop(void);                                     /* 0xEF79 */

#define USB_CFG_NUM_INTERFACES  4       /* bNumInterfaces' offset in the configuration */

/* GET_INTERFACE, Linux's composite_setup case USB_REQ_GET_INTERFACE: the alternate setting
 * SET_INTERFACE latched for a streaming interface, 0 for the others. */
void usb_get_interface(void)
{
    unsigned char alt;
    unsigned char iface;

    if (usb_state == USB_STATE_CONFIGURED) {
        iface = setup.wIndex.b.lo;
        if (iface < config_desc[USB_CFG_NUM_INTERFACES]) {
            if (dev_config.if_vs == iface)
                alt = alt_video;
            else if (dev_config.if_as_in == iface)
                alt = alt_aud;
            else if (dev_config.if_as_out == setup.wIndex.b.lo)
                alt = alt_aud;
            else
                alt = 0;
            portb_write_block(sizeof(alt), &alt);
            return;
        }
    }
    ep0_stall = 1;
}

/* SET_SEL's data stage (ep0_setup): set_sel_data_drop reads it and drops it, where Linux's
 * dwc3_ep0_set_sel_cmpl keeps the exit latencies */
void set_sel_data_thunk(void)
{
    set_sel_data_drop();
}
