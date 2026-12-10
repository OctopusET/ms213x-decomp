/* MS2131 firmware, matching reconstruction: i2c_bitbang.c's bit period, in lib a module of
 * its own, and DATA 0x3D-0x3F.
 *
 * MS2131 LIB V2.0.27 initialises i2c_half (D:0x3D) with a ?C_INITSEG record of its own
 * between USB_GLOBALS's run and FPS_SERVO_TIMER1's, so its owner links there (lib
 * order.txt). In our build it is housekeeping_and_timer0.c's: the record closes that
 * module's run and the byte is D:0x2F, inside its DATA segment.
 *
 * RAM (work/analysis/91). A 1 byte segment would take the last free DATA byte after every
 * larger one; i2c_half at 0x3D, below 0x3E-0x47, puts it at the base of a larger segment
 * whose other bytes no code in any image reads. 3 bytes is CHOSEN; so is this module as
 * the owner of 0x3D-0x3F in our build. The pad names sort after i2c_half (sum 126 mod 127).
 *
 * DIRECTIVES: none, there is no code.
 */
#ifdef MS2131_LIB2027
unsigned char data i2c_half = 5;
#else
unsigned char data i2c_pad07;
#endif
unsigned char data i2c_pad16;
unsigned char data i2c_pad25;
