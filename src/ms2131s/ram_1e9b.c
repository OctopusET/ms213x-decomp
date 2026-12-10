/* GUESS: the S object ram_1e9b.c, bank 1 (work/link/b31s/groups.txt), data only, named after
 * its first XDATA address. ?C_INITSEG records 105 to 107 (0 based); the initialisers are the
 * image's bytes, copied (circular).
 *
 * DIRECTIVES: LARGE (work/link/b31s/groups.txt, data only, eliminates L14 mismatch). */
/* INFERRED a module of their own (work/analysis/91: one XDATA segment per module, a module's
 * records one run): 0x1E9B..0x1E9D is apart from records 103 and 104 (0x1EA6) and from
 * hdmi_input.c's 0x2000..0x28DC; the run puts them after mjpeg_encoder.c's and before 108. */
/* GUESS which object it is: nothing in the image reads them
 * (work/scratch/s4/modules/initmod_b31s.tsv). The names, values and layout are MS2131's
 * usb_ep0_control.c statics at 0x1167..0x1169, but S's usb_ep0_control.c is common and the run
 * puts these among bank 1's. */

unsigned char xdata ctl_value0 = 0x00;
unsigned char xdata ctl_value2 = 0xA0;
unsigned char xdata ctl_value1 = 0x06;
