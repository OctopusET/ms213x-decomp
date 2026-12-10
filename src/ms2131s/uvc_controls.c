/* GUESS: the S object uvc_controls.c, bank 1 (work/link/b31s/groups.txt), data only: the
 * definitions of src/ms2131/uvc_controls.c, the UVC class state, without its lib2027 guard and
 * without its first XDATA byte, plus ?C_INITSEG record 108 (DATA 0x2F = 5). The names are
 * MS2131's, worded there for the sum rule (work/analysis/91); never_touched_112e names an MS2131
 * address.
 *
 * DIRECTIVES: LARGE (work/link/b31s/groups.txt, data only, eliminates L14 mismatch). */
/* MEASURED the rows bind cur_format 0x30, cur_frame 0x31, pu_dirty 0x35 and vs_dirty 0x36,
 * MS2131's addresses, and pu_brightness, pu_hue, pu_sat, pu_contrast at 0x1E59, 0x1E5B, 0x1E5D,
 * 0x1E5F (work/link/b31s/00-place.tsv); ?XD?_SPI_READ?SPI_NOR_FLASH is bound at 0x1E63. */
/* MEASURED the XDATA segment is ten bytes from 0x1E59, MS2131's eleven less the first:
 * flash_read's thirteen byte frame is bound at 0x1E4C and reads its last byte, 0x1E58, at
 * B1:B323. */
/* INFERRED the processing unit controls are not uvc_uac_requests.c's: its segment is bound at
 * 0x1123 (pu_error at 0x1124), and a module has one XDATA segment. */
#include "ms213x.h"
#include "usb.h"

/* MEASURED ?C_INITSEG record 108: DATA 0x2F = 5, i2c_bitbang.c's bit period (i2c_half). */
/* INFERRED layout name: i2c_dly sums to 43 mod 127, before cur_format (58), placing record
 * 108 at +0 (0x2F) and cur_format..alt_out at 0x30..0x38 (work/analysis/91). */
#ifndef MS2131S_ZNXC006
unsigned char data i2c_dly = 5;
#endif
unsigned char data cur_format;
unsigned char data cur_frame;
unsigned char data stream_fps;
unsigned char data alt_video;
unsigned char data alt_aud;
unsigned char data pu_dirty;
unsigned char data vs_dirty;
unsigned char data end_byte_0037;
/* MEASURED S only: DATA 0x38 is the audio streaming OUT alternate setting, which
 * usb_set_interface stores (C:6D75) and passes on to dev_cfg_alt_set (block C:6DB2); MS2131
 * keeps one alt_aud for both audio interfaces. */
/* INFERRED this segment's tenth byte: a one byte segment of its own would go after every
 * larger one (work/analysis/91), not between this run and vendor_cmd_channel.c's at 0x39;
 * alt_out sums to 125, after end_byte_0037's 123. */
unsigned char data alt_out;

unsigned char xdata pu_brightness[2];
unsigned char xdata pu_hue[2];
unsigned char xdata pu_sat[2];
unsigned char xdata pu_contrast[2];
unsigned char xdata never_touched_112e[2];
