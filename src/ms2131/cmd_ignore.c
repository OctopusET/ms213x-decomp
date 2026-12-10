/* MS2131 firmware, matching reconstruction: SET_ISOCH_DELAY (0x31), accepted and ignored.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/c789.c, work/analysis/88). One function:
 *
 *   0xF11D  cmd_ignore  1 byte, a RET
 *
 * usb_setup (0x89DD, usb_ep0_control.c) peels the USB 3 requests SET_SEL (0x30) and
 * SET_ISOCH_DELAY (0x31) off ahead of its jump table; 0x31 reaches the LJMP at 0x8A3C, which
 * jumps here. An undefined request instead reaches 0x8A3F, which sets the stall bit 0x14, so
 * 0x31 is acknowledged and ignored, where Linux's dwc3_ep0_set_isoch_delay keeps wValue.
 * The module is one entry of the one byte run at 0xF119..0xF11D, five RETs, which LX51
 * laid out in link order; nothing else places it.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE. None is load bearing: an empty
 * function is a RET at every level and model. Kept from the row's history.
 */
void cmd_ignore(void)
{
}
