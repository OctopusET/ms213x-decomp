/* MS2131 firmware, matching reconstruction: the UVC GET_MIN route, two register bit
 * setters and two forwarders.
 *
 * ONE VENDOR MODULE (round 113 partition, the placeholder "unsorted/330f.c"). Com-less.
 *
 *   0xE931  class_get_min_route       31  reached by LJMP from usb_setup (0x8AA3)
 *   0xEEF3  f065_bit3_apply           14  called by hdmi_input.c (0x2031)
 *   0xF09D  audio_mute_set             8  called by input_state_task, pixclk_monitor and
 *                                            uac_set_cur
 *   0xF0AD  ep_stop_active_transfer    7  called by usb_set_interface (0xA4C2)
 *   0xF0F1  hdmirx_input_timing_get    4  called by input_state_task (0x1BBC, 0x1C2A)
 *
 * The five share no hardware; the map groups them and no measurement splits them.
 * class_get_min_route is one of eight routers of the same shape (0xE8F3 0xE912 0xE931
 * 0xE950 0xECD4 0xECE9 0xF02C 0xF037, the first four consecutive in the 31 byte tie run),
 * which the round 113 map puts in eight modules; one module of all eight passes
 * tools/c51partcheck.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2 C51VER(956), no REGFILE.
 *   C51VER     load bearing for 0xF0F1, LCALL then RET: V9.60.7.0 folds the pair into
 *              LJMP from OPTIMIZE(8), V9.56 does not (as for vendor_cmd_unknown.c). At
 *              OPTIMIZE(7), where every build keeps the pair, 0xE931, 0xEEF3 and 0xF0AD
 *              overrun.
 *   9, OMF2    chosen, the set of the built modules. 8 gives the same bytes; the model is
 *              free.
 *
 * RAM. 0xEEF3's flag is its own bit parameter: its caller sets bit 0x03 and calls in, and
 * 0x03 is in the bit overlay group (work/analysis/91). The interface numbers at XDATA
 * 0x1193..0x1195 (VideoControl, VideoStreaming, AudioControl, fields of dev_config) and the
 * setup packet are USB globals, usb_globals.c's.
 */
#include "ms213x.h"
#include "ms213x_regs.h"
#include <absacc.h>
#include "video.h"
#include "dwc3.h"
#include "usb.h"

extern bit hdmi_rx_get_input_timing(struct video_timing *p);           /* 0x5C70 */
extern void vc_get_min(void);                                           /* 0xCC4C */
extern void ac_get_min(void);                                           /* 0xE33E */

/* 0xF09D. Mutes the audio: on the host's FU_MUTE, and from input_state_task while the HDMI
 * input restarts or the source sends AVMUTE; audio_mute_clear (frame_rate_mode.c) undoes it. */
void audio_mute_set(void)
{
    XBYTE[AUD_CTRL] |= AUD_CTRL_MUTE;
}

/* 0xEEF3. 0xF065 bit 3, set by input_state_task once a new input mode is applied, by
 * hdmi_rx_config, and by audio_route_set routes 13/default (cleared by routes 14/15). On S
 * parts bit 3 tracks HD TX audio source = HD RX (work/analysis/92-where-the-microphone-goes.md),
 * though MS2130 sets it too; hardware meaning is unproven and unrelated to DDC
 * (work/analysis/96-the-registers-without-names.md). */
void f065_bit3_apply(bit on)
{
    regModifyBool(0xF065, 0x08, on);
}

/* 0xF0F1. The MS7200 SDK's ms7200_hdmirx_input_timing_get, one call to
 * hdmi_rx_get_input_timing (0x5C70), which stages the pointer at 0x1AE1 and returns a bit;
 * both call sites consume the carry. */
bit hdmirx_input_timing_get(struct video_timing *p)
{
    return hdmi_rx_get_input_timing(p);
}

/* 0xF0AD. Linux's dwc3_stop_active_transfer(dep, true, true) on one endpoint: SET_INTERFACE
 * alt 0 on an audio streaming interface ends its transfer. */
void ep_stop_active_transfer(unsigned char epnum)
{
    dwc3_stop_active_transfer(epnum, 1, 1);
}

/* 0xE931. usb_setup indexes a seven entry LJMP table at 0x8A8B with bRequest - 0x81; slot 1
 * is GET_MIN. The request goes to the handler of the interface wIndex names. An if / else
 * if chain: only the last arm is a call, the first two are tail calls (work/analysis/41). */
void class_get_min_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)      vc_get_min();
    else if (dev_config.if_vs == setup.wIndex.b.lo) uvc_vs_probe_reply();
    else if (dev_config.if_ac == setup.wIndex.b.lo) ac_get_min();
}
