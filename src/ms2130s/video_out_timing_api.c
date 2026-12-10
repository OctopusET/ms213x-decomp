/* GUESS: the MS2130S object video_out_timing_api.c, bank 1 (work/link/b30s/groups.txt):
 * slots 58..63 in definition order (UVC PU brightness/contrast/saturation/hue wrappers,
 * usb_event_api, timers_start) plus unslotted pin_mux_select (src/ms2130s/origin.tsv,
 * work/analysis/93).
 *
 * DIRECTIVES: video_out_timing.c's. */
#include "usb.h"
#include <absacc.h>
#include "ms213x_regs.h"

extern void video_brightness_set(signed char val);
extern void video_contrast_set(unsigned char val);
extern void saturation_apply(unsigned char val);
extern void video_hue_set(unsigned char val);
extern void usb_event(void);
extern void timer0_start(void);
extern void timer1_start(void);

/* MEASURED B1:A13F, 2 B, slot 58: SJMP B1:A139 video_brightness_set. */
void uvc_set_brightness(unsigned char val)
{
    video_brightness_set(val);
}

/* MEASURED B1:A141, 2 B, slot 59: SJMP B1:A13B video_contrast_set. */
void uvc_set_contrast(unsigned char val)
{
    video_contrast_set(val);
}

/* MEASURED B1:B7E7, 3 B, slot 60: LJMP B1:9FF4 _saturation_apply directly (no
 * video_saturation_set middle wrapper in b30s). */
void set_saturation(unsigned char val)
{
    saturation_apply(val);
}

/* MEASURED B1:A143, 2 B, slot 61: SJMP B1:A13D video_hue_set. */
void set_hue(unsigned char val)
{
    video_hue_set(val);
}

/* MEASURED B1:C6B4, 3 B, slot 62: LJMP C:669F usb_event (called by usb_isr at C:6FB9). */
void usb_event_api(void)
{
    usb_event();
}

/* MEASURED B1:C6B7, 6 B, slot 63: LCALL C:70B5 timer0_start, LJMP C:70E7 timer1_start. */
void timers_start(void)
{
    timer0_start();
    timer1_start();
}

/* PIN_MUX bits 4 and 7, switched as a pair (work/analysis/93 2.1) */
#define PIN_MUX_SPI     0x10    /* GPIO2..5 are the SPI flash pads */
#define PIN_MUX_ALT     0x80    /* another function of the same pads; which is unknown */

/* MEASURED B1:BBC5, 33 B. MS2131 pin_mux_select.c:_pin_mux_select (verbatim from
 * src/ms2131s/video_out_timing_api.c). Switches GPIO2..5 pad mux on PIN_MUX (0xF01F):
 * sel == 0 selects SPI flash pads (bit 4), sel == 1 selects alt mux (bit 7), else clears both. */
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
