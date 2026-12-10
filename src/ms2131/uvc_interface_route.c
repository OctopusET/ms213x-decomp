/* MS2131 firmware, matching reconstruction: a UVC class request route by interface.
 *
 * ONE VENDOR MODULE (round 113 partition, "uvc_interface_route.c"). Com-less, one row:
 *
 *   0xECE9  class_get_def_route  21  reached by LJMP from usb_setup's table (0x8AB2)
 *
 * The request goes to the VideoControl or the VideoStreaming handler by the interface
 * number in wIndex. The MS2130 firmware carries the same function at 0xCB7C. It is one of
 * eight routers of the same shape; see get_min_route.c.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, chosen, the set of the built
 * modules. No part is load bearing: SMALL and LARGE, level 8 and 9, V9.56 and V9.60.7.0
 * give these bytes.
 *
 * RAM. The setup packet (DATA 0x08) and the interface numbers at XDATA 0x1193 and 0x1194
 * are USB globals, usb_globals.c's.
 */
#include "usb.h"

extern void uvc_pu_get_def(void);               /* 0xCC9A */
extern void uvc_vs_get(void);                   /* 0xE296 */

/* 0xECE9. An if / else if chain: the first arm is a tail call, the last a call. */
void class_get_def_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)
        uvc_pu_get_def();
    else if (dev_config.if_vs == setup.wIndex.b.lo)
        uvc_vs_get();
}
