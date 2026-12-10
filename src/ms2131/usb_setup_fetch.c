/* MS2131 firmware, matching reconstruction: the SETUP packet fetch from the USB controller
 * window.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/cdce.c, work/analysis/88). One function:
 *
 *   0xCDCE  usb_setup_fetch  75 bytes
 *
 * SFR 0xD9..0xDC are window B's data and 0xDD:0xDE its address (sfr_reg_window.c), set to
 * DWC3_EP0_OUT_BUF, the buffer dwc3_ep0_out_start's Control-Setup TRB fills. The
 * one caller, dwc3_ep0_inspect_setup at 0xBE43, tests wLength against zero, the no data
 * stage test, and bit 7 of bmRequestType, the direction; so this fills the setup packet at
 * DATA 0x08.
 * The packet is eight bytes and the window four, so the last two fields come from a second
 * read of the same SFRs: the code assumes the window advances once all four lanes are read.
 *
 * RAM. The setup packet lies in the USB globals, DATA 0x08..0x19, usb_globals.c's: an
 * extern in usb.h.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE, kept from the row's history. LARGE,
 * OPTIMIZE(7) and (9), and SIZE build the same 75 bytes.
 *
 * WRITTEN UNNATURALLY, AND WHY. wIndex and wLength go through the int t, in two statements
 * each. wValue is one expression, and C51 folds the zero low byte of the shift into a
 * CLR A; the image does that for wValue only. For the other two it materialises MOV R7,#0,
 * reads it back and adds against memory, which is what the temporary in R6:R7 gives.
 * MEASURED: written like wValue the function is 57 bytes; as `+= REGB_D1 << 8` without t,
 * 71.
 */
#include "usb.h"
#include "dwc3.h"

sfr REGB_D0     = 0xD9;
sfr REGB_D1     = 0xDA;
sfr REGB_D2     = 0xDB;
sfr REGB_D3     = 0xDC;
sfr REGB_ADDR_L = 0xDD;
sfr REGB_ADDR_H = 0xDE;

/* 0xCDCE. Copy the SETUP packet out of the controller's memory into DATA for
 * dwc3_ep0_inspect_setup; Linux reads it in place from DMA memory. */
void usb_setup_fetch(void)
{
    unsigned int t;

    REGB_ADDR_L = (unsigned char)DWC3_EP0_OUT_BUF;
    REGB_ADDR_H = DWC3_EP0_OUT_BUF >> 8;

    setup.bmRequestType = REGB_D0;
    setup.bRequest      = REGB_D1;
    setup.wValue.w      = ((unsigned int)REGB_D3 << 8) + REGB_D2;

    setup.wIndex.w = REGB_D0;
    t = REGB_D1 << 8;
    setup.wIndex.w += t;

    setup.wLength = REGB_D2;
    t = REGB_D3 << 8;
    setup.wLength += t;
}
