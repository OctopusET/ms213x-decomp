/* GUESS: the S object ram_118d.c, common (work/link/b31s/groups.txt), data only: one byte of
 * XDATA at 0x118D and one byte of DATA at 0x4A that nothing reads.
 *
 * DIRECTIVES: LARGE (work/link/b31s/groups.txt, so LX51 selects C51L.LIB). */
/* INFERRED a one byte segment ahead of dwc3_gadget.c in input order (work/analysis/91: largest
 * first, ties in input order, first fit): flash_write's eleven byte frame leaves 0x118D free
 * below ?XD?USB_GLOBALS, and the image has the first one byte frame,
 * dwc3_gadget_ep_get_transfer_index's, at 0x1EAC, not there. */
/* GUESS its object and its name; a twelfth byte of flash_write's frame would do the same. */

/* GUESS one unused DATA byte at 0x4A ahead of main.c so iso_mult lands at 0x4B and SP reaches
 * 0x4B (work/analysis/91). */
unsigned char data unk_d4a;
#ifndef MS2131S_ZNXC006
unsigned char xdata gap_118d;
#endif
