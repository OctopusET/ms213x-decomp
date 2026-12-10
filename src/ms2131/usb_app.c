/* MS2131 firmware, matching reconstruction: the USB application state.
 *
 * THE VENDOR'S MODULE M_app_desc (round 113 partition, work/analysis/91). Two functions the
 * main loop runs, no common block segment:
 *
 *   0xA9DC  stream_state_sync   133 bytes  follow the host's alternate settings
 *   0xD4DF  plug_detect_poll     63 bytes  the P2.6 plug detect, every fourth tick
 *
 * MS2131_LIB2027 adds gpio0_plug_poll (lib 0xEC53), changes stream_state_sync's pins and
 * drops the codec table.
 *
 * WHY A MODULE OF ITS OWN. Their state is private and initialised: 0x1B8F..0x1B91 (records
 * 11 to 13 of ?C_INITSEG), bits 0x11..0x13 (14 to 16) and 0x1B92 (17). Records 1 to 17 are one
 * module's run, the first in link order, and 0x1B8F..0x1C9C one XDATA segment; the USB
 * descriptors, the strings and the 48 byte codec table at 0x1B93 are records 1 to 10 of it,
 * so they are this module's data too, defined here. hdmi_input.c, usb_ep0_control.c,
 * usb_uvc_stream.c and i2c_bitbang.c read or patch them and declare them extern.
 *
 * The code rules admit main.c and usb_uvc_stream.c as well, and the unit builds of both
 * reproduce their segments; the RAM map rules both out. main.c's own XDATA is the segment at
 * 0x1FC0, apart from this one, and a module has one. usb_uvc_stream.c comes after
 * hdmi_input.c in link order, which the equal size runs fix: hdmi_input.c before
 * spi_master.c (0x9D44 < 0x9DE9), spi_master.c before the T0 module (0xC789 < 0xC7DE), the
 * T0 module before usb_uvc_stream.c (0xE96F < 0xE98D). This run comes before hdmi_input.c's
 * (records 19 to 46).
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(9,SPEED), no REGFILE. Neither function has a parameter
 * or a local, so the memory model and the level change no byte; SMALL is what both rows
 * were matched at, 9 what the built modules share.
 *
 * SCAFFOLDING: NONE. WHERE THE C IS UNNATURAL: plug_detect_poll computes the change as an
 * exclusive or, noted at the function.
 */
#include "video.h"
#include "usb.h"

sfr P2 = 0xA0;
sfr IE = 0xA8;
sbit gpio0_out  = P2 ^ 0;       /* GPIO0, cleared while the stream runs */
sbit plug_det   = P2 ^ 6;       /* the plug detect input (the image's name,
                                   MS2131_LIB_V2_0_27_Demo_GPIO0_PlugDetect) */
sbit EA         = IE ^ 7;
#ifdef MS2131_LIB2027
sbit p27_out    = P2 ^ 7;       /* lib: P2.7, cleared while the stream runs */
sbit gpio0_plug = P2 ^ 0;       /* lib: GPIO0 is an input, a plug detect */
#endif

extern void frame_rate_apply(void);             /* 0x4989 */
extern void video_restart(void);                /* 0x9D44 */
extern void video_path_stop(void);              /* 0xDB7F */
extern void hook_flag_on(void);                 /* 0xF11B, an audio hook; lib: unmute */
extern void hook_state_off(void);               /* 0xF11A, an audio hook; lib: mute */
extern void housekeeping_pass(void);            /* 0xA07B */
#ifdef MS2131_LIB2027
extern void usb_reenumerate(void);              /* lib 0xE926 */
#endif

/* The USB descriptors, their strings and the codec table: the rest of this module's XDATA
 * segment, 0x1B93..0x1C9C in the image. The declaration order is that of ?C_INITSEG records
 * 1 to 10, which follow it. A string is a USB string descriptor (length, type 3, UTF-16LE);
 * the number is the index usb_ep0_control.c serves it under. device_desc_hs is the USB 2.0
 * device descriptor (product string 5, serial 7), device_desc_ss the USB 3.2 one (2, 3).
 * hdmi_input.c's usb_desc_stage patches the ids and the serial digits and copies the
 * stock video and audio names into strings 2, 5 and 4, 6.
 * NAMES CHOSEN FOR LAYOUT: C51 places a module's variables in ascending order of the name's
 * character sum mod 127 (work/analysis/91). The module's fourteen XDATA names (these ten,
 * the three below and plug_in_wait) sum to 0, 1, 5, 12, 14, 16, 39, 51, 62, 73, 96, 101,
 * 119, 124 in the image's address order, 0x1B8F..0x1C77. */
unsigned char xdata str_mfg[26] = {             /* 0x1C5D, string 1 */
    0x1A, 0x03, 'M', 0, 'A', 0, 'C', 0, 'R', 0, 'O', 0, 'S', 0, 'I', 0, 'L', 0, 'I', 0,
    'C', 0, 'O', 0, 'N', 0};
unsigned char xdata stock_capture_ss[22] = {    /* 0x1C0B */
    0x16, 0x03, 'U', 0, 'S', 0, 'B', 0, '3', 0, ' ', 0, 'V', 0, 'i', 0, 'd', 0, 'e', 0,
    'o', 0};
unsigned char xdata stock_capture_usb2[22] = {  /* 0x1C21 */
    0x16, 0x03, 'U', 0, 'S', 0, 'B', 0, '2', 0, ' ', 0, 'V', 0, 'i', 0, 'd', 0, 'e', 0,
    'o', 0};
unsigned char xdata stock_audio_ss[38] = {      /* 0x1C37 */
    0x26, 0x03, 'U', 0, 'S', 0, 'B', 0, '3', 0, ' ', 0, 'D', 0, 'i', 0, 'g', 0, 'i', 0,
    't', 0, 'a', 0, 'l', 0, ' ', 0, 'A', 0, 'u', 0, 'd', 0, 'i', 0, 'o', 0};
unsigned char xdata stock_audio_usb2[38] = {    /* 0x1C77 */
    0x26, 0x03, 'U', 0, 'S', 0, 'B', 0, '2', 0, ' ', 0, 'D', 0, 'i', 0, 'g', 0, 'i', 0,
    't', 0, 'a', 0, 'l', 0, ' ', 0, 'A', 0, 'u', 0, 'd', 0, 'i', 0, 'o', 0};
unsigned char xdata str_stock_serial_ss[18] = { /* 0x1BC3, string 3 */
    0x12, 0x03, '2', 0, '0', 0, '2', 0, '1', 0, '0', 0, '6', 0, '2', 0, '3', 0};
unsigned char xdata str_stock_serial_usb2[18] = { /* 0x1BD5, string 7 */
    0x12, 0x03, '2', 0, '0', 0, '2', 0, '1', 0, '0', 0, '6', 0, '2', 0, '1', 0};
unsigned char xdata device_desc_hs[18] = {      /* 0x1BE7 */
    0x12, 0x01, 0x00, 0x02, 0xEF, 0x02, 0x01, 0x40, 0x5F, 0x34, 0x31, 0x21, 0x00, 0x21,
    0x01, 0x05, 0x07, 0x01};
unsigned char xdata device_desc_ss[18] = {      /* 0x1BF9 */
    0x12, 0x01, 0x20, 0x03, 0xEF, 0x02, 0x01, 0x09, 0x5F, 0x34, 0x31, 0x21, 0x00, 0x31,
    0x01, 0x02, 0x03, 0x01};
#ifndef MS2131_LIB2027 /* lib: no codec load */
/* register, value pairs i2c_bitbang.c's codec_load_init_table writes to the codec */
unsigned char xdata codec_reg_table[24][2] = {  /* 0x1B93 */
    {0x00, 0x00}, {0x01, 0x0F}, {0x02, 0x01}, {0x03, 0x20}, {0x04, 0x01}, {0x05, 0x00},
    {0x06, 0x04}, {0x07, 0x00}, {0x10, 0x18}, {0x09, 0x00}, {0x0A, 0x20}, {0x0D, 0x30},
    {0x0E, 0x20}, {0x23, 0x00}, {0x24, 0x00}, {0x0F, 0x17}, {0x08, 0x00}, {0x00, 0x80},
    {0x11, 0x00}, {0x12, 0x1C}, {0x14, 0xA0}, {0x17, 0x3F}, {0x18, 0x04}, {0x19, 0x04}};
#endif

#ifdef MS2131_LIB2027
/* lib: gpio0_plug_poll's state, ?C_INITSEG's first records after the descriptors; GPIO0 is
 * taken as high at reset. The names put them at 0x11..0x13, below plug_detect_poll's. */
static bit p20_was = 1;
static bit p20_lvl = 0;
static bit p20_evt = 0;
#endif

/* The last values stream_state_sync acted on: alt_video, alt_aud and stream_live. The
 * names keep the layout's sums, 0, 1 and 5. */
static unsigned char xdata video_acted = 0;
static unsigned char xdata aud_applied = 0;
static unsigned char xdata stream_was_up = 0;
#ifdef MS2131_LIB2027
static unsigned char xdata gap_dat_1026;        /* lib: new, unnamed by code; sum 0, after video_acted */
#endif

/* ---------------------------------------------------------------- 0xA9DC, 133 bytes
 *
 * Called once per pass of the main loop, and acts on the edges only. The video edge runs with
 * interrupts off. Its restart arm needs stream_live == 1 and its stop arm (alt 0) does not, so a
 * nonzero alt while stream_live is not 1 falls through both, leaves the shadow alone and the
 * next pass retries, which is why the shadow store is written in each arm. frame_rate_apply
 * runs inside the video edge and again below it, gated by vs_dirty. The stream_live edge
 * drives the same pin. While the controller is suspended the audio shadow is cleared, so the
 * audio hook runs again on the next pass.
 */
#ifdef MS2131_LIB2027
/* lib: the video edge leaves GPIO0 alone and the stream edge drives P2.7. */
void stream_state_sync(void)
{
    if (video_acted != alt_video) {
        EA = 0;
        if (alt_video != 0 && stream_live == 1) {
            video_acted = alt_video;
            if (vs_dirty != 0) {
                vs_dirty = 0;
                frame_rate_apply();
            }
            video_restart();
        } else if (alt_video == 0) {
            video_acted = alt_video;
            video_path_stop();
        }
        EA = 1;
    }
    if (vs_dirty != 0 && alt_video != 0) {
        vs_dirty = 0;
        frame_rate_apply();
    }
    if (aud_applied != alt_aud) {
        aud_applied = alt_aud;
        if (alt_aud != 0)
            hook_flag_on();
        else
            hook_state_off();
    }
    if (stream_was_up != stream_live) {
        stream_was_up = stream_live;
        if (stream_live != 0)
            p27_out = 0;
        else
            p27_out = 1;
    }
    if (dev_asleep == 1)
        aud_applied = 0;
    housekeeping_pass();
}
#else
/* Non-lib build: drives GPIO0 (P2.0) low on video/stream start and high on stop. */
void stream_state_sync(void)
{
    if (video_acted != alt_video) {
        EA = 0;
        if (alt_video != 0 && stream_live == 1) {
            video_acted = alt_video;
            if (vs_dirty != 0) {
                vs_dirty = 0;
                frame_rate_apply();
            }
            video_restart();
            gpio0_out = 0;
        } else if (alt_video == 0) {
            video_acted = alt_video;
            video_path_stop();
            gpio0_out = 1;
        }
        EA = 1;
    }
    if (vs_dirty != 0 && alt_video != 0) {
        vs_dirty = 0;
        frame_rate_apply();
    }
    if (aud_applied != alt_aud) {
        aud_applied = alt_aud;
        if (alt_aud != 0)
            hook_flag_on();
        else
            hook_state_off();
    }
    if (stream_was_up != stream_live) {
        stream_was_up = stream_live;
        if (stream_live != 0)
            gpio0_out = 0;
        else
            gpio0_out = 1;
    }
    if (dev_asleep == 1)
        aud_applied = 0;
    housekeeping_pass();
}
#endif

/* plug_detect_poll's state. The bit names are chosen for the layout: C51 lays them out in
 * ascending order of the name's character sum mod 127 (hdmi_input.c), and these give p26_was
 * 0x11, p26_now 0x12, p26_edge 0x13, the image's order. All are initialised statics, not
 * locals: ?C_INITSEG clears 0x11, 0x12 and 0x13. */
#define PLUG_HOLD_CALLS         100     /* plug_detect_poll's calls, every fourth tick */
#define MIX3_HDMI_I2S1_I2S2     7       /* mix3_mode while P2.6 is high (work/analysis/92) */
#define MIX3_HDMI_I2S2          5       /* and while it is low */

static bit p26_was = 0;
static bit p26_now = 0;
static bit p26_edge = 0;
static unsigned char xdata plug_in_wait = PLUG_HOLD_CALLS;

/* ---------------------------------------------------------------- 0xD4DF, 63 bytes
 *
 * Debounces the plug detect input P2.6: a high level has to hold for PLUG_HOLD_CALLS calls
 * before output mode request 7; a low level requests 5 at once and reloads the count: the
 * audio route's mix3_mode 7, all three sources, or 5, I2S2 IN and HDMI RX (audio_route_set,
 * hdmi_input.c; work/analysis/92).
 *
 * WRITTEN UNNATURALLY: p26_edge is the exclusive or of the two bits, not an assignment
 * followed by a conditional complement; only the xor keeps the value in CY across the test,
 * as the image does.
 */
void plug_detect_poll(void)
{
    p26_now = plug_det;
    p26_edge = p26_now ^ p26_was;
    if (p26_edge) {
        if (p26_now) {
            if (plug_in_wait > 0) {
                plug_in_wait--;
                return;
            }
            mix3_route_set(MIX3_HDMI_I2S1_I2S2);
        } else {
            plug_in_wait = PLUG_HOLD_CALLS;
            mix3_route_set(MIX3_HDMI_I2S2);
        }
        p26_was = p26_now;
    } else if (plug_in_wait != PLUG_HOLD_CALLS) {
        plug_in_wait = PLUG_HOLD_CALLS;
    }
}

#ifdef MS2131_LIB2027
/* lib 0xEC53, 29 bytes, from main every 10 uptime ticks. Any change of GPIO0 re-enumerates
 * USB, and the next configuration below SuperSpeed re-enumerates again (usb_ep0_control.c). */
void gpio0_plug_poll(void)
{
    p20_lvl = gpio0_plug;
    p20_evt = p20_lvl ^ p20_was;
    p20_was = p20_lvl;
    if (p20_evt) {
        reenum_if_usb2 = 1;
        usb_reenumerate();
    }
}
#endif
