/* GUESS: the S object ram_1e90.c, bank 1 (work/link/b31s/groups.txt), data only, named after
 * its first XDATA address. ?C_INITSEG records 95 to 97 (0 based), 0x1E90..0x1E93; the
 * initialisers are the image's bytes, copied (circular).
 *
 * DIRECTIVES: LARGE (work/link/b31s/groups.txt, data only, eliminates L14 mismatch). */
/* INFERRED a module of their own (work/analysis/91: one XDATA segment per module, a module's
 * records one run): the run puts them after video_out_timing.c's gains (0x1106..0x1119) and
 * before hdmi_rx_eq.c's 98 (0x1E94); ram_1e8c.c's 0x1E8C next to them is records 73 and 74,
 * before the gains. */
/* GUESS which object it is. Its readers (work/scratch/s4/modules/initmod_b31s.tsv) are
 * hdmi_input.c members (scaler_window_apply, usb_desc_stage, B1:82EB, B1:83F6, B1:98E0,
 * B1:CB2C and more) and reg_modify.c's B1:83AB, B1:860F, objects the slot order
 * puts after record 102. The names are by address. */

unsigned char xdata v_1e92 = 0;         /* scaler-path mode flag (win_path_scaler_init, frame_rate_mode) */
unsigned int xdata v_1e90 = 0;          /* active window block offset from 0xF580: 0, 0x02E0, 0x0900 */
unsigned char xdata v_1e93 = 0x18;      /* PLL1 clock MHz (set to 150 in usb_desc_stage; direct MJPEG ticks) */
