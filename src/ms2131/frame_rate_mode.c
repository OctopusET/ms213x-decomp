/* MS2131 firmware, matching reconstruction: the frame drop pair, the GET_MAX interface
 * router, two single bit register writes and regSetBits.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv, unsorted/4971.c),
 * less 0xF0F5:
 *
 *   0xE576  frame_rate_mode          38 bytes
 *   0xE950  class_get_max_route      31
 *   0xEF01  f00c_bit5_update         14
 *   0xF0A5  audio_mute_clear          8
 *   0xF0B4  regSetBits                7
 *
 * Nothing ties the five but the file they were matched in.
 * MEASURED: c51partcheck admits each alone. 0xF0F5, the map's sixth member, is
 * hdmirx_audio_fifo_status_get.c: it builds only at OPTIMIZE(7) or below, where four of
 * these miss.
 *
 * RAM. f00c_bit5_update's bit is its parameter, bit 0x02 of the bit overlay group
 * (work/analysis/91). The setup packet and interface numbers are usb_globals.c's.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED:
 *   LARGE     regSetBits copies the mask through R4 before R3, the image's AC 05 AB 04;
 *             SMALL gives AB 05. COMPACT builds all five too.
 *   8         a floor; 9 and 10, SPEED or SIZE and OMF2 build every row the same.
 *
 * WRITTEN UNNATURALLY: audio_mute_clear is an XBYTE read-modify-write, not a regClearBits
 * call, because the image has the ANL inline.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "usb.h"
#include "video.h"

extern void vc_get_max(void);
extern void ac_get_max(void);

/* ---- 0xE576. Sets 0xF58E bits 5 and 1 and 0xF582 bit 7 (MS2109 F92E/F922 at -0x3A0,
 * work/analysis/96-the-registers-without-names.md) when the input rate a is above the output
 * rate b (hundredths of a hertz), clears them otherwise. fps_lock_irq (fps_servo_timer1.c,
 * LAG_CTRL) moves the same three bits when the capture falls short of the source; meaning is
 * unknown. Callers: input_state_task and frame_rate_apply with the live rates,
 * scaler_window_apply with (3000, 6000) to clear. SETB C and a two byte SUBB make it a > b,
 * and C51 hoists the first argument pair above the branch. */
void frame_rate_mode(unsigned int a, unsigned int b)
{
    if (a > b) {
        regSetBits(0xF58E, 0x22);
        regSetBits(0xF582, 0x80);
    } else {
        regClearBits(0xF58E, 0x22);
        regClearBits(0xF582, 0x80);
    }
}

/* ---- 0xE950. GET_MAX, reached from the 0x89DD class request table: the low half of wIndex
 * picks the interface. The first two arms tail call, the last does not, which is C51's last
 * arm of an if / else if chain at OPTIMIZE(8). */
void class_get_max_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)
        vc_get_max();
    else if (dev_config.if_vs == setup.wIndex.b.lo)
        uvc_vs_probe_reply();
    else if (dev_config.if_ac == setup.wIndex.b.lo)
        ac_get_max();
}

/* ---- 0xEF01. 0xF00C bit 5 from the caller's bit: the register's one bool20 site.
 * d0_block_init (hdmi_input.c) sets it after the audio serial port setup and
 * audio_serial_port.c clears it; function and polarity unknown
 * (work/analysis/96-the-registers-without-names.md). */
void f00c_bit5_update(bit on)
{
    regModifyBool(0xF00C, 0x20, on);
}

/* ---- 0xF0A5. Unmutes the audio; audio_mute_set (get_min_route.c) mutes it. */
void audio_mute_clear(void)
{
    XBYTE[AUD_CTRL] &= ~AUD_CTRL_MUTE;
}

/* ---- 0xF0B4. regSetBits, the helper ms213x.h declares, 51 call sites: value equals mask. */
void regSetBits(unsigned int addr, unsigned char mask)
{
    regModify(addr, mask, mask);
}
