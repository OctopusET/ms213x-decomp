/* MS2131 firmware, matching reconstruction: the USB controller stop before re-enumeration,
 * and the source detect input as a bit.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/1fec.c, work/analysis/88). Two functions:
 *
 *   0xEF0F  soft_disconnect  14 bytes
 *   0xF0BB  src_detected      7 bytes
 *
 * soft_disconnect calls dwc3_gadget_run_stop(0) (0x8567, dwc3_gadget.c) and returns 0: the
 * soft disconnect. Its one caller is usb_reenumerate (0xE678), which then waits and restarts
 * the device. The four MOV Rn,#0 are the long argument.
 *
 * src_detected is src_detect_bit (0xF08D, SRC_DETECT bit 0: 1 while a source is cabled) as a
 * C51 bit; ADD A,#0FFH is how C51 puts non zero into the carry. Its one caller is edid_task
 * (0x6B63). The two are one module by the map only.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE, kept from the rows' history; 7, 9,
 * LARGE and SIZE build the same.
 */
extern unsigned char dwc3_gadget_run_stop(unsigned long is_on);  /* 0x8567 */
extern unsigned char src_detect_bit(void);                            /* 0xF08D */

/* 0xEF0F. Linux's dwc3_gadget_pullup(g, 0) without the locking: run/stop cleared. */
unsigned char soft_disconnect(void)
{
    dwc3_gadget_run_stop(0);
    return 0;
}

/* 0xF0BB. 1 while an HDMI source is cabled to the RX port. */
bit src_detected(void)
{
    return src_detect_bit();
}
