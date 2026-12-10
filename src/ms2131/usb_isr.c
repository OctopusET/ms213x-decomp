/* MS2131 firmware, matching reconstruction: the INT0 handler, which is the USB event
 * interrupt, and two HDMI path helpers.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/2a46.c, less 0xECBF; work/analysis/88).
 * Three functions:
 *
 *   0xD836  usb_isr            59   interrupt 0: the vector at 0x0003 is LJMP 0xD836
 *   0xEB29  link_reapply       25
 *   0xF04C  hdmi_out_disable   10
 *
 * usb_isr's body is one call, usb_event (0xBD7B); the other 55 bytes are C51's save and
 * restore of ACC, B, DPTR, PSW and bank 0, because the callee's register use is not known
 * to it. The RAM map's INT0 tree (work/analysis/91) is this handler's.
 *
 * link_reapply(info) is hdmirx_video_config (0xD7BF, audio_clock.c) without its pixel clock
 * step. Its one caller is input_state_task (0x1E43).
 *
 * hdmi_out_disable(slot) selects the clock slot (pll_slot_select, 0xF084) and tail calls
 * pll_gate(slot, 0) (0xC312); callers hdmi_input_start (0x7E9F) and video_path_stop (0xDB9C).
 * The three are one module by the map only.
 *
 * SPLIT, round 117: 0xECBF csc_code was a member and is its own module now (swap_mode.c). It
 * matches only at OPTIMIZE(4) or (5), where C51 tests the parameter with MOV A,R7 / CJNE A,#k
 * as the image does, and at 6 and up with CJNE R7,#k, 19 bytes; link_reapply and
 * hdmi_out_disable match only at 8, where the last call becomes the LJMP (one byte longer
 * each at 4 to 7). No one directive set builds all four.
 *
 * RAM. None of its own. The bit arguments are the callees' bit parameters, 0x03 for
 * hdmi_rx_video_fifo_reset and 0x01 for pll_gate, in the bit overlay group (work/analysis/91,
 * B00).
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), REGFILE usb_isr.reg.
 *   8        the level at which the two tail calls fold into LJMP.
 *   REGFILE  LX51's $0E000800 for pll_slot_select gives hdmi_out_disable the image's 10
 *            bytes (MOV R6,AR7 / LCALL / CLR / LJMP); without it 12. pll_gate needs none.
 * OPTIMIZE(9), LARGE and SIZE build the same three.
 */
#include "ms213x.h"
#include "video.h"
extern void usb_event(void);                                /* 0xBD7B */
extern void pll_slot_select(unsigned char slot);            /* 0xF084 */
extern void pll_gate(unsigned char slot, bit on);           /* 0xC312 */

/* 0xD836. Linux's dwc3_interrupt: the controller's interrupt line is INT0. */
void usb_isr(void) interrupt 0
{
    usb_event();
}

/* 0xEB29. The MS7200 SDK's ms7200_hdmirx_video_config from the AVMUTE colour to the FIFO
 * reset. */
void link_reapply(struct hdmi_info *info)
{
    hdmi_rx_set_avmute_black_color(info->color_space);
    hdmi_rx_video_fifo_reset(1);
    delay_units(100);                   /* the SDK's Delay_us(100) */
    hdmi_rx_video_fifo_reset(0);
}

/* 0xF04C. Select the clock slot and gate its PLL off. */
void hdmi_out_disable(unsigned char slot)
{
    pll_slot_select(slot);
    pll_gate(slot, 0);
}
