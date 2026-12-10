/* MS2131 firmware, matching reconstruction: the DWC3 event dispatcher.
 *
 * THE MODULE usb_event_dispatch.c of the round 113 partition
 * (work/plan/r113/partition.tsv), one function:
 *
 *     0xEFAC  usb_event_dispatch   12   device event or endpoint event, by bit 0
 *
 * The USB interrupt at 0xBD7B latches the DWC3 controller's event word into DATA
 * 0x11..0x14, most significant byte first, so cur_event[3] is event byte 0. Bit 0 set is a
 * device event, decoded by dwc3_gadget_interrupt (0xCB14, DEVT); clear, an endpoint event,
 * decoded by usb_ep_event (0xA2F2, DEPEVT). No register is written here
 * (work/decomp/ms2131/ann_boot.md 8.5). One caller, 0xBDD8.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: round 117: 8 and 9, SMALL and LARGE, give the same 12 bytes; 7 turns the LJMP
 * into LCALL / RET and overruns. The round 3 register file changes no byte.
 *
 * DATA: cur_event is in the USB globals (DATA 0x08..0x19), usb_globals.c's.
 *
 * NOTHING IS WRITTEN UNNATURALLY here. The else arm stays LCALL then RET in the image and
 * in this build alike.
 */
#include "usb.h"

#define DWC3_EVENT_TYPE_DEV_BIT 0x01    /* Linux's dwc3_event_type.is_devspec */

extern void dwc3_gadget_interrupt(void);        /* 0xCB14 */
extern void usb_ep_event(void);                 /* 0xA2F2 */

/* ---------------------------------------------------------------- 0xEFAC, 12 bytes
 *
 * Linux's dwc3_process_event_entry: bit 0 set is a device event, clear an endpoint event.
 */
void usb_event_dispatch(void)
{
    if (cur_event[3] & DWC3_EVENT_TYPE_DEV_BIT)    /* event bits 7..0 */
        dwc3_gadget_interrupt();
    else
        usb_ep_event();
}
