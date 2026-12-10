/* MS2131 firmware, matching reconstruction: the SET_CUR router, by interface.
 *
 * ONE VENDOR MODULE (round 108 partition, reg32_access_evt_ack.c#E8F3, work/analysis/88).
 * One function:
 *
 *   0xE8F3  class_set_cur_route  31 bytes
 *
 * RAM. The setup packet (DATA 0x08) and the interface numbers (XDATA 0x1193..0x1195) lie in
 * the USB globals (work/analysis/91, D00 and X32), usb_globals.c's: externs.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE. At 7 it is 33 bytes; LARGE, 9 and
 * SIZE build the same 31.
 */
#include "usb.h"

extern void uvc_pu_set_cur(void);               /* 0x9129 */
extern void uvc_vs_probe_set(void);             /* 0xABEF */
extern void uac_set_cur(void);                  /* 0xDDAF */

/* ---- 0xE8F3. Called by ep0_setup (0xB57B) for a class SET_CUR, which usb_setup's GET_
 * table does not route (uvc_uac_requests.c): the interface in the low byte of wIndex picks
 * the handler, and any other interface is left for the caller. The first two arms tail jump,
 * the last is LCALL then RET, as in the image. */
void class_set_cur_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)
        uvc_pu_set_cur();
    else if (dev_config.if_vs == setup.wIndex.b.lo)
        uvc_vs_probe_set();
    else if (dev_config.if_ac == setup.wIndex.b.lo)
        uac_set_cur();
}
