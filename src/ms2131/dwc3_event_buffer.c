/* MS2131 firmware, matching reconstruction: the DWC3 event buffer allocation.
 *
 * ONE VENDOR MODULE (round 113 partition, M_EE09). Com-less, one row:
 *
 *   0xEE09  init_pair   18  called once, by usb_core_init (dwc3_core.c, 0xD93C)
 *
 * It sets the event buffer usb_core_init passes, &dwc->ev_buf, to its fixed place,
 * what Linux's dwc3_alloc_one_event_buffer records. The name is the manifest's; dwc3_core.c
 * calls it by it. The inventory splits the function at 0xEE13, the second store; this row
 * covers both.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, chosen, the set of the built modules. No
 * part is load bearing: SMALL and LARGE, level 8 and 9, V9.56 and V9.60.7.0 give these
 * bytes.
 * Both stores go through ?C?LSTKOPTR and ?C?LSTKPTR with the constant inline behind the
 * call; length is stored first, as the image has it.
 *
 * tools/c51partcheck prints "(b) caller 0xE800 (M_37A0, block) called from 0xEE09": the
 * constant 00 00 01 00 behind the first call decodes as AJMP 0xE800. Not a call.
 */
#include "dwc3.h"

/* 0xEE09. Linux's dwc3_alloc_one_event_buffer, with nothing to allocate. */
void init_pair(struct dwc3_event_buffer *evt)
{
    evt->length = DWC3_EVENT_BUF_LEN;
    evt->dma = DWC3_EVENT_BUF_DMA;
}
