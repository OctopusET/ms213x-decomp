/* GUESS: the MS2130S object uvc_controls.c, bank 1 (work/link/b30s/groups.txt), data only.
 * Owns 11 B ?DT?UVC_CONTROLS (D:0x2E..0x38) and 10 B ?XD?UVC_CONTROLS (X:0x1F33..0x1F3C);
 * 0 ?C_INITSEG records (record 85 i2c_dly lives in i2c_dly.c).
 *
 * DIRECTIVES: LARGE C51VER(952). */
#include "ms213x.h"
#include "usb.h"

/* INFERRED layout name: pad_d2e sums to 20 mod 127 (< cur_format 58). */
unsigned char data pad_d2e[2];                  /* D:0x2E..0x2F */
unsigned char data cur_format;                  /* D:0x30 */
unsigned char data cur_frame;                   /* D:0x31 */
unsigned char data stream_fps;                  /* D:0x32 */
unsigned char data alt_video;                   /* D:0x33 */
unsigned char data alt_aud;                     /* D:0x34 */
unsigned char data pu_dirty;                    /* D:0x35 */
unsigned char data vs_dirty;                    /* D:0x36 */
unsigned char data end_byte_0037;               /* D:0x37 */
unsigned char data alt_out;                     /* D:0x38 */

unsigned char xdata pu_brightness[2];           /* X:0x1F33 */
unsigned char xdata pu_hue[2];                  /* X:0x1F35 */
unsigned char xdata pu_sat[2];                  /* X:0x1F37 */
unsigned char xdata pu_contrast[2];             /* X:0x1F39 */
unsigned char xdata never_touched_112e[2];      /* X:0x1F3B */
