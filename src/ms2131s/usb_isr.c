/* GUESS: the S object usb_isr.c, common (work/link/b31s/groups.txt). Members in definition
 * order; of them only those b31s-cal places EXACT, WEAK or RELOC (work/decomp/b31s/cal.tsv),
 * copied from src/ms2131 (usb_isr.c). */
#include "ms213x.h"
#include "video.h"

extern void usb_event_api(void);

/* MEASURED C:799F, 59 B. MS2131 usb_isr.c:usb_isr, edited: b31s calls usb_event through the
 * bank 1 wrapper usb_event_api (LCALL C:02FC, slot 88, at C:79BC) */
/* MS2131 0xD836. Linux's dwc3_interrupt: the controller's interrupt line is INT0. */
void usb_isr(void) interrupt 0
{
    usb_event_api();
}
