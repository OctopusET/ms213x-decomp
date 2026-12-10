/* GUESS: the MS2130S object usb_isr.c, common (work/link/b30s/groups.txt). Copied from
 * src/ms2131s/usb_isr.c (same in src/ms2130s/origin.tsv).
 *
 * External interrupt 0 (INT0, vector C:0003) handler for the Synopsys DWC3 USB 3.0 controller
 * (Linux's dwc3_interrupt). Lives in COMMON so interrupts arriving while BANK0 or BANK1 is
 * mapped safely enter here and dispatch across banks via LX51 interbank slot 62 (usb_event_api,
 * B1:C6B4; work/analysis/97-the-s-parts-first-map.md s3).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */
#include "ms213x.h"
#include "video.h"

extern void usb_event_api(void);

/* MEASURED C:6F9C, 59 B, vector C:0003. Calls usb_event through slot 62 (B1:C6B4). */
void usb_isr(void) interrupt 0
{
    usb_event_api();
}
