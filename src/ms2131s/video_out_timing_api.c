/* GUESS: the S object video_out_timing_api.c, bank 1 (work/link/b31s/groups.txt): the four
 * picture control entries int1_isr calls through the interbank slots 84 to 87. S only.
 *
 * DIRECTIVES: video_out_timing.c's. */
#include "usb.h"
#include <absacc.h>
#include "ms213x_regs.h"

/* MEASURED each is one SJMP to the next layer, B1:C9A0..C9A6, which jumps on to the bodies in
 * video_out_timing.c; frame_rate_apply (B1:A760..A778) calls the middle layer directly
 * (work/scratch/s14/V3/refs_vo.txt). A function whose body is one call, a tail jump C51 emits
 * as LJMP and LX51 shortens. */
/* GUESS the middle layer's names; it is hdmi_input.c's by members.tsv (no rule decides). */
extern void video_brightness_set(signed char val);
extern void video_contrast_set(unsigned char val);
extern void video_saturation_set(unsigned char val);
extern void video_hue_set(unsigned char val);

/* MEASURED B1:C9A8, 2 B. New: SJMP B1:C9A0; slot 84. The name is the one int1_isr's row binds
 * here (work/link/b31s/00-place.tsv). */
void uvc_set_brightness(unsigned char val)
{
    video_brightness_set(val);
}

/* MEASURED B1:C9AA, 2 B. New: SJMP B1:C9A2; slot 85. */
void uvc_set_contrast(unsigned char val)
{
    video_contrast_set(val);
}

/* MEASURED B1:C9AC, 2 B. New: SJMP B1:C9A4; slot 86. */
void set_saturation(unsigned char val)
{
    video_saturation_set(val);
}

/* MEASURED B1:C9AE, 2 B. New: SJMP B1:C9A6; slot 87. */
void set_hue(unsigned char val)
{
    video_hue_set(val);
}

extern void usb_event(void);

/* MEASURED B1:D918, 3 B, slot 88 (C:02FC). S only: LJMP C:753E usb_event; the one reference
 * to C:02FC is usb_isr's LCALL at C:79BC. */
/* GUESS the name: the image holds none. */
void usb_event_api(void)
{
    usb_event();
}

extern bit hd_tx_shell_hpd(void);

/* MEASURED B1:9EF8, 3 B, slot 89 (C:0301). New: LJMP C:0216, slot 42, hd_tx_shell_hpd in bank
 * 0 (B0:AEDC); the one reference to C:0301 is status_led_poll's LCALL at C:3878. */
/* GUESS the name: the image holds none. */
bit hd_tx_hpd_api(void)
{
    return hd_tx_shell_hpd();
}

/* PIN_MUX bits 4 and 7, switched as a pair (work/analysis/93 2.1) */
#define PIN_MUX_SPI     0x10    /* GPIO2..5 are the SPI flash pads */
#define PIN_MUX_ALT     0x80    /* another function of the same pads; which is unknown */

/* MEASURED B1:B263, 33 B. MS2131 pin_mux_select.c:_pin_mux_select */
/* ---- MS2131 0xE630. 0 gives the pads to the SPI master, 1 to the other function, anything else to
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

