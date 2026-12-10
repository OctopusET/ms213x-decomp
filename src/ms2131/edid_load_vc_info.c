/* MS2131 firmware, matching reconstruction: the ROM EDID copy, and the UVC GET_INFO route.
 *
 * ONE VENDOR MODULE (round 113 partition, "video_clock_pattern.c"). Com-less.
 *
 *   0xEF2B  edid_ram_load     13  called once, by main (0x5544), with the ROM EDID at
 *                                 code 0x002A
 *   0xF02C  class_get_info_route  11  reached by LJMP from usb_setup (0x8AAC)
 *
 * The two share no hardware; the map groups them and no measurement splits them.
 * class_get_info_route is one of eight routers of the same shape; see get_min_route.c.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, chosen, the set of the built
 * modules. No part is load bearing: SMALL and LARGE, level 8 and 9, V9.56 and V9.60.7.0
 * give these bytes.
 *
 * RAM. fallback_edid_img, XDATA 0x22F0..0x23EF, is hdmi_input.c's (M_2F65's segment), where
 * it is a byte array; edid_ram_load writes it whole, so it is extern here and public there.
 * The interface number 0x1193 and the setup packet are USB globals, usb_globals.c's.
 */
#include "usb.h"

typedef struct { unsigned char b[256]; } edid_block;
extern edid_block xdata fallback_edid_img;               /* 0x22F0, hdmi_input.c */

extern void uvc_vc_get_info(void);              /* 0xC422 */

/* 0xEF2B. A whole block assignment: ?C?COPY with the destination, its memory type and the
 * length inline, the source generic pointer left in R1:R2:R3. */
void edid_ram_load(edid_block *src)
{
    fallback_edid_img = *src;
}

/* 0xF02C. usb_setup's class request table, GET_INFO: only VideoControl answers it. */
void class_get_info_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)
        uvc_vc_get_info();
}
