/* GUESS: z6 (MS2131S_ZNXC006) 1-byte DATA object for i2c_dly (D:0x2D, ?C_INITSEG rec 114;
 * work/link/z6/groups.txt, src/ms2131s/README.md, work/analysis/91-the-ram-map.md).
 * Split from uvc_controls.c because cur_format..alt_out sits at vendor-anchored D:0x30.
 *
 * DIRECTIVES: LARGE C51VER(952).
 */
#ifdef MS2131S_ZNXC006
unsigned char data i2c_dly = 5;                 /* D:0x2D, rec 114 */
#endif
