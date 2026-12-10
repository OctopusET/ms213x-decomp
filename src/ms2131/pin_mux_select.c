/* MS2131 firmware, matching reconstruction: the SPI pad mux select, and the GET_RES router.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/2003.c, work/analysis/88). Two functions,
 * one module by the map only:
 *
 *   0xE630  pin_mux_select       36 bytes
 *   0xECD4  class_get_res_route  21 bytes
 *
 * RAM. The setup packet (DATA 0x08) and the interface numbers lie in the USB globals
 * (work/analysis/91, D00 and X32), usb_globals.c's: externs.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(8,SPEED), no REGFILE. LARGE is load bearing on
 * pin_mux_select (SMALL builds 34 bytes); the router builds the same in either model once
 * the setup packet is declared data. At 7 the two are 43 and 22 bytes; 9 and SIZE build the
 * same.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "usb.h"

/* PIN_MUX bits 4 and 7, switched as a pair (work/analysis/93 2.1) */
#define PIN_MUX_SPI     0x10    /* GPIO2..5 are the SPI flash pads */
#define PIN_MUX_ALT     0x80    /* another function of the same pads; which is unknown */

extern void vc_get_res(void);                   /* 0xD2D7 */
extern void uac_get_res(void);                  /* 0xE835 */

/* ---- 0xE630. 0 gives the pads to the SPI master, 1 to the other function, anything else to
 * neither. The one caller, usb_desc_stage (0x3F63), saves PIN_MUX, selects 0 to read the
 * serial number out of flash, and restores it; the MS91xx host driver's flash bring-up does
 * the same bit for bit (work/analysis/93 2.1). */
void pin_mux_select(unsigned char sel)
{
    if (sel == 0) {
        XBYTE[PIN_MUX] |= PIN_MUX_SPI;
        XBYTE[PIN_MUX] &= ~PIN_MUX_ALT;
    } else if (sel == 1) {
        XBYTE[PIN_MUX] |= PIN_MUX_ALT;
        XBYTE[PIN_MUX] &= ~PIN_MUX_SPI;
    } else {
        XBYTE[PIN_MUX] &= ~PIN_MUX_SPI;
        XBYTE[PIN_MUX] &= ~PIN_MUX_ALT;
    }
}

/* ---- 0xECD4. GET_RES, reached by the LJMP at 0x8AA9 in usb_setup's class table
 * (uvc_uac_requests.c): VideoControl to vc_get_res, AudioControl to uac_get_res, any other
 * interface left for the caller. */
void class_get_res_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)
        vc_get_res();
    else if (dev_config.if_ac == setup.wIndex.b.lo)
        uac_get_res();
}
