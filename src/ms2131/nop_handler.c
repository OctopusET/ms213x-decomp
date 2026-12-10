/* MS2131 firmware, matching reconstruction: the empty dispatch handler.
 *
 * ONE VENDOR MODULE (round 113 partition, work/analysis/88-the-partition-map.md, placeholder
 * "unsorted/3346.c"). Com-less, one row:
 *
 *   0xF11C  nop_handler   1  a single RET, reached by LJMP from dwc3_gadget_interrupt
 *                            (0xCB5C, DWC3 device event dispatch in dwc3_devt_dispatch.c)
 *                            for the entries that have nothing to do
 *
 * The callers' prototypes pass the command byte in R7; nothing reads it, and (void) is what
 * the one byte says.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, chosen, the set of the built
 * modules. Nothing can be load bearing for a RET.
 */

/* 0xF11C. The dwc3_gadget_interrupt dispatch entry for events that need no work. */
void nop_handler(void)
{
}
