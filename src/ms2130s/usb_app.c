/* GUESS: the MS2130S object usb_app.c, common (work/link/b30s/groups.txt). Owns ?C_INITSEG
 * records 0..12 (?XD?USB_APP 0x1026..0x1100, 219 B) and stream_state_sync (C:37FD).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */
#include "ms213x.h"
#include "video.h"
#include "usb.h"

sfr P2 = 0xA0;
sfr P3 = 0xB0;
sfr IE = 0xA8;
sbit strm_led     = P2 ^ 0;     /* CLR 0xA0 at C:3831, C:3889 */
sbit strm_led_dir = P3 ^ 0;     /* CLR/SETB 0xB0 at C:3833, C:3847, C:388B, C:388F */
sbit EA           = IE ^ 7;

extern void video_output_halt(void);            /* slot 48, B1:C083 */
extern void video_output_resume(void);          /* slot 49, B1:A6CC */
extern void frame_rate_apply(void);             /* slot 52, B1:96C3 */
extern void hook_flag_on(void);                 /* slot 51, B1:BF5F */
extern void hook_state_off(void);               /* slot 50, B1:C654 */
extern void housekeeping_pass(void);            /* slot 57, B1:A721 */

extern unsigned char data end_byte_0037;        /* uvc_controls.c, 0x37 */
extern unsigned char xdata vs_halt_clear_again; /* usb_globals.c, 0x12BC */

/* MEASURED ?C_INITSEG records 0..8: USB descriptors and UTF-16LE strings (PID 0x2132). */
/* INFERRED layout names (Note 91 sum mod 127): 0 < 1 < 3 < 5 < 7 < 16 < 39 < 51 < 62 < 73 <
 * 96 < 101 < 119 < 124 (strictly rising, zero ties). */
unsigned char xdata str_mfg[26] = {                 /* 0x10D3, sum 119, rec 0 */
    0x1A, 0x03, 'M', 0, 'A', 0, 'C', 0, 'R', 0, 'O', 0, 'S', 0, 'I', 0, 'L', 0, 'I', 0,
    'C', 0, 'O', 0, 'N', 0};
unsigned char xdata stock_capture_ss[32] = {        /* 0x1073, sum 73, rec 1 */
    0x20, 0x03, 'U', 0, 'S', 0, 'B', 0, '3', 0, ' ', 0, 'P', 0, 'L', 0, 'U', 0, 'S', 0,
    ' ', 0, 'V', 0, 'i', 0, 'd', 0, 'e', 0, 'o', 0};
unsigned char xdata stock_capture_usb2[32] = {      /* 0x1093, sum 96, rec 2 */
    0x20, 0x03, 'U', 0, 'S', 0, 'B', 0, '3', 0, ' ', 0, 'P', 0, 'L', 0, 'U', 0, 'S', 0,
    ' ', 0, 'V', 0, 'i', 0, 'd', 0, 'e', 0, 'o', 0};
unsigned char xdata stock_audio_ss[32] = {          /* 0x10B3, sum 101, rec 3 */
    0x20, 0x03, 'U', 0, 'S', 0, 'B', 0, '3', 0, ' ', 0, 'P', 0, 'L', 0, 'U', 0, 'S', 0,
    ' ', 0, 'A', 0, 'u', 0, 'd', 0, 'i', 0, 'o', 0};
unsigned char xdata stock_audio_usb2[20] = {        /* 0x10ED, sum 124, rec 4 */
    0x14, 0x03, 'U', 0, 'S', 0, 'B', 0, ' ', 0, 'A', 0, 'u', 0, 'd', 0, 'i', 0, 'o', 0};
unsigned char xdata str_stock_serial_ss[18] = {     /* 0x102B, sum 16, rec 5 */
    0x12, 0x03, '2', 0, '0', 0, '2', 0, '1', 0, '0', 0, '6', 0, '2', 0, '9', 0};
unsigned char xdata str_stock_serial_usb2[18] = {   /* 0x103D, sum 39, rec 6 */
    0x12, 0x03, '2', 0, '0', 0, '2', 0, '1', 0, '0', 0, '6', 0, '2', 0, '9', 0};
unsigned char xdata device_desc_hs[18] = {          /* 0x104F, sum 51, rec 7 */
    0x12, 0x01, 0x00, 0x02, 0xEF, 0x02, 0x01, 0x40, 0x5F, 0x34, 0x32, 0x21, 0x00, 0x21,
    0x01, 0x05, 0x07, 0x01};
unsigned char xdata device_desc_ss[18] = {          /* 0x1061, sum 62, rec 8 */
    0x12, 0x01, 0x20, 0x03, 0xEF, 0x02, 0x01, 0x09, 0x5F, 0x34, 0x32, 0x21, 0x00, 0x31,
    0x01, 0x02, 0x03, 0x01};

/* Uninitialised leading byte + ?C_INITSEG records 9..12 (stream_state_sync state). */
unsigned char xdata spare_at_1026;                  /* 0x1026, sum 0 */
static unsigned char xdata vid_ok = 0;              /* 0x1027, sum 1, rec 9 */
static unsigned char xdata aud_up = 0;              /* 0x1028, sum 3, rec 10 */
static unsigned char xdata stream_was_up = 0;       /* 0x1029, sum 5, rec 11 */
#define VID_WAIT_TIMEOUT        20
#define VID_WAIT_POLL_MS        100

static unsigned char xdata wait_n = VID_WAIT_TIMEOUT; /* 0x102A, sum 7, rec 12 */

/* MEASURED C:37FD, 186 B (+ 9 B local helper C:38B7..38BF). MS2131S usb_app.c:stream_state_sync,
 * edited: drives P2.0/P3.0 directly (no RGB LED chain or 0xF01D writes) and bounds the vs_dirty
 * wait on wait_n (20 * spin2(100), Note 97 s8). */
/* Called once per main-loop pass; acts on edges of alt_video, vs_dirty, stream_live, and
 * alt_aud, clears shadows on USB suspend, and finishes with housekeeping_pass(). */
void stream_state_sync(void)
{
    /* 1. Video alt / halt-clear edge: start or stop capture pipeline atomically under EA=0 */
    if (vid_ok != alt_video || end_byte_0037 != 0 || vs_halt_clear_again != 0) {
        EA = 0;
        if (alt_video != 0 && stream_live == 1) {
            vid_ok = alt_video;
            if (vs_dirty != 0 || vs_halt_clear_again != 0) {
                vs_dirty = 0;
                video_output_halt();
                frame_rate_apply();
                video_output_resume();
            }
            strm_led = 0;                               /* drive active-low P2.0 streaming LED */
            strm_led_dir = 0;
            end_byte_0037 = 0;
        } else if (alt_video == 0) {
            vid_ok = alt_video;
            video_output_halt();
            strm_led_dir = 1;                           /* release P2.0 (hi-Z input, LED off) */
        }
        EA = 1;
    }
    /* 2. Pending format/frame/fps change: wait up to 20 * spin2(100) for stream_live */
    if (vs_dirty != 0 && alt_video != 0) {
        while (stream_live == 0 && wait_n--)
            spin2(VID_WAIT_POLL_MS);
        wait_n = VID_WAIT_TIMEOUT;
        vs_dirty = 0;
        EA = 0;
        video_output_halt();
        frame_rate_apply();
        video_output_resume();
        EA = 1;
    }
    /* 3. stream_live edge: mirror active-low streaming LED on P2.0 */
    if (stream_was_up != stream_live) {
        stream_was_up = stream_live;
        if (stream_live != 0) {
            strm_led = 0;
            strm_led_dir = 0;
        } else {
            strm_led_dir = 1;
        }
    }
    /* 4. Audio streaming IN alt edge: unmute on nonzero alt, mute on alt 0 */
    if (aud_up != alt_aud) {
        aud_up = alt_aud;
        if (alt_aud != 0)
            hook_flag_on();
        else
            hook_state_off();
    }
    /* 5. USB suspend: clear shadows so resume re-applies video and audio state */
    if (dev_asleep == 1) {
        vid_ok = 0;
        aud_up = 0;
    }
    housekeeping_pass();
}
