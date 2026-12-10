/* MS2131 firmware, matching reconstruction: the dispatch of a DWC3 device event by its type.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv, named there for the
 * file it came from, unsorted/cb14.c): one function, no common block segment.
 *
 *   0xCB14  dwc3_gadget_interrupt   78 bytes
 *
 * Linux's dwc3_gadget_interrupt (5.10 gadget.c), the device event switch. Reached only by
 * LJMP from usb_event_dispatch (0xEFAC) when bit 0 of the event says device event.
 *
 * RAM: the USB globals, extern, usb_globals.c's.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: on this file, OPTIMIZE(8) is a floor (at 7 the row overruns by three bytes);
 * 9 and 10, both memory models, SPEED or SIZE, and OMF2 build it the same; 8 is chosen.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY. Cases 0, 3 and 0x0E are written as empty cases: they
 * reach the same bare RET as the switch's end, and left out they would take the default and
 * stall.
 *
 * MEASURED: why the handlers are void. Declared taking the request byte, the three
 * handlers need REGFILE records for two of them, or C51 spills the selector to DATA and
 * reloads it in every arm, seven bytes long. Declared void under the names the manifest gives
 * 0x9E8E, 0x881D and 0xF11C, the row builds with no REGFILE, and the oracle compares their
 * three call operands.
 */
#include "usb.h"

/* DEVT event types as Linux 5.10 names them; its gadget.c handles EOPF as the suspend
 * event on cores 2.30a and above. */
#define DWC3_DEVICE_EVENT_DISCONNECT            0
#define DWC3_DEVICE_EVENT_RESET                 1
#define DWC3_DEVICE_EVENT_CONNECT_DONE          2
#define DWC3_DEVICE_EVENT_LINK_STATUS_CHANGE    3
#define DWC3_DEVICE_EVENT_WAKEUP                4
#define DWC3_DEVICE_EVENT_EOPF                  6
#define DWC3_DEVICE_EVENT_OVERFLOW              11
/* Types Linux 5.10 gadget.c has no case for; the vendor gives 8 the no-op handler and
 * ignores 0x0E. */
#define DWC3_DEVICE_EVENT_8                     8
#define DWC3_DEVICE_EVENT_0E                    0x0e

/* The type field, event bits 12..8; Linux's struct dwc3_event_devt has it 4 bits wide. */
#define DWC3_DEVT_TYPE_MASK                     0x1f

extern void dwc3_gadget_reset_interrupt(void);          /* 0x9E8E */
extern void dwc3_gadget_conndone_interrupt(void);       /* 0x881D */
extern void nop_handler(void);                          /* 0xF11C */

/* ---- 0xCB14
 *
 * Reset and connection done go to dwc3_gadget.c; wakeup and suspend track dev_asleep, the
 * suspend only once configured, as Linux 5.10 gadget.c does; last_bus_evt is written and
 * never read. Any type not handled stalls endpoint 0.
 */
void dwc3_gadget_interrupt(void)
{
    unsigned char req;

    req = cur_event[2] & DWC3_DEVT_TYPE_MASK;    /* event bits 15..8 */
    switch (req) {
    case DWC3_DEVICE_EVENT_DISCONNECT:
    case DWC3_DEVICE_EVENT_LINK_STATUS_CHANGE:
    case DWC3_DEVICE_EVENT_0E:
        break;
    case DWC3_DEVICE_EVENT_RESET:
        dwc3_gadget_reset_interrupt();
        break;
    case DWC3_DEVICE_EVENT_CONNECT_DONE:
        dwc3_gadget_conndone_interrupt();
        break;
    case DWC3_DEVICE_EVENT_WAKEUP:
        dev_asleep = 0;
        last_bus_evt = 1;
        break;
    case DWC3_DEVICE_EVENT_EOPF:
        if (usb_state == USB_STATE_CONFIGURED) {
            dev_asleep = 1;
            last_bus_evt = 1;
        }
        break;
    case DWC3_DEVICE_EVENT_8:
    case DWC3_DEVICE_EVENT_OVERFLOW:
        nop_handler();
        break;
    default:
        ep0_stall = 1;
        break;
    }
}
