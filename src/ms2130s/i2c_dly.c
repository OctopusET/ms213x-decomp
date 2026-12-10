/* GUESS: the MS2130S object i2c_dly.c, bank 1 (work/link/b30s/groups.txt), data only.
 * ?C_INITSEG record 85 (D:0x1B = 5, 1 B ?DT?I2C_DLY, 0 B XDATA), split from uvc_controls.c
 * because D:0x1B is separated from D:0x2E..0x38 by cpu_mhz (0x1C), _DATA_GROUP_ (0x1D),
 * BIT space (0x20..0x21), and ?DT?HOUSEKEEPING_AND_TIMER0 (0x22..0x2D).
 *
 * DIRECTIVES: LARGE C51VER(952). */

unsigned char data i2c_dly = 5;                 /* D:0x1B, rec 85 */
