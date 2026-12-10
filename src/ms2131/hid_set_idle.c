/* MS2131 firmware, matching reconstruction: HID SET_IDLE, the idle rate store.
 *
 * ONE VENDOR MODULE (round 108 partition, irq_status_mask.c, work/analysis/88). One function:
 *
 *   0xF0D0  wvalue_high_store  7 bytes
 *
 * Its one caller is the LJMP at 0xE338 in hid_class_request (0xE314), the arm for
 * bRequest 0x0A, SET_IDLE. It stores the high byte of wValue, the idle duration, at XDATA
 * 0x12A3, which GET_IDLE (bRequest 0x02, 0xEF86) sends back. wValue is stored high byte
 * first, so `>> 8` is the byte at DATA 0x0A.
 *
 * RAM. Both objects lie in the USB globals, DATA 0x08..0x19 and XDATA 0x118E..0x1949,
 * usb_globals.c's: externs in usb.h.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE, kept from the row's history. Any
 * level from 3 builds the seven bytes, in either model and at SPEED or SIZE; 0 to 2 build 10.
 */
#include "usb.h"

/* 0xF0D0. HID 1.11 7.2.4 SET_IDLE: keep the duration, 4 ms units, for GET_IDLE. */
void wvalue_high_store(void)
{
    hid_idle_4ms = setup.wValue.w >> 8;
}
