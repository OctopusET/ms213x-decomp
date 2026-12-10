/* MS2131 firmware, matching reconstruction: the UVC class state.
 *
 * Data only: DATA 0x30..0x37 and XDATA 0x1125..0x112F, X16 in work/analysis/91. The format,
 * frame, rate and alternate settings the host chose and the processing unit controls,
 * written by usb_ep0_control.c, uvc_vs_probe.c, usb_uvc_stream.c, fps_select.c,
 * uvc_uac_requests.c and int1_picture_ctrl.c; pu_dirty ties the two segments together. No
 * ?C_INITSEG record covers them. The 8 byte DATA segment is what puts _DATA_GROUP_ at 0x38;
 * X16 is placed by link order, after SPI_NOR_FLASH.
 *
 * LAYOUT. C51 places each object by its name's character sum mod 127 (usb_globals.c, note
 * 91), so the names are chosen to sort as the image's offsets do. end_byte_0037,
 * nothing_touches_1125 and never_touched_112e are bytes nothing in the image addresses;
 * their wording is picked for the sum (123, 8 and 80). nothing_touches_1125 ties
 * pu_brightness and keeps its place by declaration order.
 *
 * DIRECTIVES: none, there is no code.
 */
#include "ms213x.h"
#include "usb.h"

unsigned char data cur_format;
unsigned char data cur_frame;
unsigned char data stream_fps;
unsigned char data alt_video;
unsigned char data alt_aud;
unsigned char data pu_dirty;
unsigned char data vs_dirty;
unsigned char data end_byte_0037;

#ifndef MS2131_LIB2027 /* lib: gone, the segment is 10 bytes */
unsigned char xdata nothing_touches_1125;
#endif
unsigned char xdata pu_brightness[2];
unsigned char xdata pu_hue[2];
unsigned char xdata pu_sat[2];
unsigned char xdata pu_contrast[2];
unsigned char xdata never_touched_112e[2];
