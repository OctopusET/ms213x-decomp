/* GUESS: the MS2130S object vendor_cmd_unknown.c, common (work/link/b30s/groups.txt). Copied
 * from src/ms2131s (vendor_cmd_unknown.c) for cmd_unknown (C:0006, 3 B LJMP ?C?CLDPTR).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */

/* MEASURED C:0006, 3 B. MS2131S vendor_cmd_unknown.c:_cmd_unknown (02 11 CC, LJMP ?C?CLDPTR,
 * in the vector gap C:0006..0008 ahead of usb_hook_nop C:0009 and cmd_ignore C:000A). */
/* An opcode with no case: the block goes back unchanged. */
void cmd_unknown(unsigned char volatile *buf)
{
    *buf;
    return;
}
