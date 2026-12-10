/* MS2131 firmware, matching reconstruction: the external interrupt 1 handler, which counts
 * its ticks and applies the UVC picture controls the host has changed.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv, named there for the
 * file it came from, usb_dwc3_core.c, which it has nothing to do with): one function, no
 * common block segment.
 *
 *   0xB823  int1_isr   108 bytes
 *
 * MEASURED: c51partcheck also admits this function in M_housekeeping, whose DATA segment
 * holds the count it keeps; the map's module is kept.
 *
 * RAM. int1_tick_count, DATA 0x28, is M_housekeeping's (housekeeping_and_timer0.c). pu_dirty
 * and the processing unit controls are uvc_controls.c's; uvc_uac_requests.c writes them.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED), no REGFILE.
 * MEASURED: on this file, the memory model, OPTIMIZE 7 to 10, SPEED or SIZE and OMF2 all
 * build the row the same; the row's history is chosen.
 */
#include <absacc.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "usb.h"

/* ---- 0xB823. Vector 0x0013. What raises INT1 is not established; fps_lock_irq (timer 1)
 * reads the count as frames per period. The picture controls are applied here, in the
 * interrupt, not in the SET_CUR handler, and all four at once whichever changed; only the
 * low byte of each goes to the setter. */
void int1_isr(void) interrupt 2
{
    XBYTE[INT1_PEND_CLR] = 0;
    int1_tick_count++;
    if (pu_dirty) {
        uvc_set_brightness(pu_brightness[0]);
        uvc_set_contrast(pu_contrast[0]);
        set_saturation(pu_sat[0]);
        set_hue(pu_hue[0]);
        pu_dirty = 0;
    }
}
