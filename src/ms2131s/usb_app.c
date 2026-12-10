/* GUESS: the S object usb_app.c, common (work/link/b31s/groups.txt): its data,
 * stream_state_sync, plug_detect_poll, the two status LEDs and the mode key with its flash
 * log. Copied from src/ms2131/usb_app.c where the name exists there (records 0 to 8 by order
 * and value, 19 to 21 by stream_state_sync's use); the initialisers are the image's bytes,
 * copied (circular). */
/* MEASURED ?C_INITSEG records 0 to 21 (0 based) are one run, the first, and their XDATA fills
 * one range, 0x1027..0x1105 (the image's records, work/scratch/s11/b). */
/* INFERRED layout names. C51 orders a module's variables by the sum of the name's characters
 * mod 127, on a tie the later first declaration first (work/analysis/91). Six variables at
 * 0x1026..0x102B (spare_at_1026 and records 12, 13 and 19 to 21) sit below
 * str_stock_serial_ss (16): six rising sums of at most 16 (a tie with 16 sorts first, the
 * later declaration), which the copied names (plug_in_wait 12, v_1028 35, video_acted 0,
 * aud_applied 1, stream_was_up 5) are not; the names here sum to 0, 1, 6, 12, 15 and 16,
 * strm_up tying str_stock_serial_ss; usb_get_descriptor's row binds str_stock_serial_ss at
 * 0x102C. Renamed for the sort, the sum at each definition. */
#include "video.h"
#include "usb.h"

#include <absacc.h>
#include "ms213x_regs.h"
#ifdef MS2131S_ZNXC006
#include "ms213x.h"
#endif

sfr P0 = 0x80;
sfr P2 = 0xA0;
sfr P3 = 0xB0;                  /* P2's direction, 1 = input */
sfr IE = 0xA8;
sbit mode_key    = P2 ^ 1;
sbit out_led     = P2 ^ 6;
sbit out_led_dir = P3 ^ 6;
sbit in_led      = P2 ^ 7;
sbit in_led_dir  = P3 ^ 7;
sbit plug_det = P0 ^ 6;         /* MEASURED MOV C,86H at C:3806; MS2131 P2.6 */
sbit EA       = IE ^ 7;

extern void audio_in_route(unsigned char sel);  /* slot 70, B1:BAAB */

/* GUESS the two names: slot 74 (B1:C082) mutes and runs output_recycle, slot 75 (B1:C6FF)
 * brings the picture back; with frame_rate_apply between them they stand where MS2131 has
 * frame_rate_apply and video_restart. */
extern void video_output_halt(void);
extern void video_output_resume(void);
extern void frame_rate_apply(void);             /* slot 78, B1:A61E */
extern void hook_flag_on(void);                 /* slot 77: audio unmute */
extern void hook_state_off(void);               /* slot 76: audio mute */
extern void housekeeping_pass(void);            /* slot 83, B1:D8D4 */

extern bit in_is_valid;                         /* hdmi_input.c, 0x22.4 */
extern unsigned char data end_byte_0037;        /* uvc_controls.c */
extern unsigned char xdata vs_halt_clear_again; /* usb_globals.c, 0x12BC */
extern unsigned char xdata v_1c89;              /* ram_1c82.c */
extern unsigned char xdata v_1c8A;
extern unsigned char xdata v_1ca0[256];         /* the mode log's sector, read back */

extern bit hd_tx_hpd_api(void);                 /* slot 89 */
extern void pin_mux_select(unsigned char sel);  /* slot 90 */
extern void spi_flash_init_api(void);           /* slot 55 */
extern void flash_read_api(unsigned long addr, unsigned int len, unsigned char *buf);   /* 56 */
extern void flash_write_api(unsigned long addr, unsigned int len, unsigned char *buf);  /* 57 */
extern unsigned char flash_erase_api(unsigned long addr);                               /* 58 */

/* The USB descriptors and their strings, records 0 to 8. A string is a USB string
 * descriptor (length, type 3, UTF-16LE). */
unsigned char xdata str_mfg[26] = {             /* 0x10C6, string 1 */
    0x1A, 0x03, 'M', 0, 'A', 0, 'C', 0, 'R', 0, 'O', 0, 'S', 0, 'I', 0, 'L', 0, 'I', 0,
    'C', 0, 'O', 0, 'N', 0};
#ifdef MS2131S_ZNXC006
unsigned char xdata stock_capture_ss[38] = {    /* z6 0x1DEE */
    0x26, 0x03, 'G', 0, 'u', 0, 'e', 0, 'r', 0, 'm', 0, 'o', 0, 'k', 0, ' ', 0,
    'U', 0, 'S', 0, 'B', 0, '3', 0, ' ', 0, 'V', 0, 'i', 0, 'd', 0, 'e', 0, 'o', 0};
unsigned char xdata stock_capture_usb2[38] = {  /* z6 0x1E14 */
    0x26, 0x03, 'G', 0, 'u', 0, 'e', 0, 'r', 0, 'm', 0, 'o', 0, 'k', 0, ' ', 0,
    'U', 0, 'S', 0, 'B', 0, '2', 0, ' ', 0, 'V', 0, 'i', 0, 'd', 0, 'e', 0, 'o', 0};
unsigned char xdata stock_audio_ss[38] = {      /* z6 0x1E3A */
    0x26, 0x03, 'G', 0, 'u', 0, 'e', 0, 'r', 0, 'm', 0, 'o', 0, 'k', 0, ' ', 0,
    'U', 0, 'S', 0, 'B', 0, '3', 0, ' ', 0, 'A', 0, 'u', 0, 'd', 0, 'i', 0, 'o', 0};
unsigned char xdata stock_audio_usb2[38] = {    /* z6 0x1E7A */
    0x26, 0x03, 'G', 0, 'u', 0, 'e', 0, 'r', 0, 'm', 0, 'o', 0, 'k', 0, ' ', 0,
    'U', 0, 'S', 0, 'B', 0, '2', 0, ' ', 0, 'A', 0, 'u', 0, 'd', 0, 'i', 0, 'o', 0};
#else
unsigned char xdata stock_capture_ss[22] = {    /* 0x1074 */
    0x16, 0x03, 'U', 0, 'S', 0, 'B', 0, '3', 0, ' ', 0, 'V', 0, 'i', 0, 'd', 0, 'e', 0,
    'o', 0};
unsigned char xdata stock_capture_usb2[22] = {  /* 0x108A */
    0x16, 0x03, 'U', 0, 'S', 0, 'B', 0, '2', 0, ' ', 0, 'V', 0, 'i', 0, 'd', 0, 'e', 0,
    'o', 0};
unsigned char xdata stock_audio_ss[38] = {      /* 0x10A0 */
    0x26, 0x03, 'U', 0, 'S', 0, 'B', 0, '3', 0, ' ', 0, 'D', 0, 'i', 0, 'g', 0, 'i', 0,
    't', 0, 'a', 0, 'l', 0, ' ', 0, 'A', 0, 'u', 0, 'd', 0, 'i', 0, 'o', 0};
unsigned char xdata stock_audio_usb2[38] = {    /* 0x10E0 */
    0x26, 0x03, 'U', 0, 'S', 0, 'B', 0, '2', 0, ' ', 0, 'D', 0, 'i', 0, 'g', 0, 'i', 0,
    't', 0, 'a', 0, 'l', 0, ' ', 0, 'A', 0, 'u', 0, 'd', 0, 'i', 0, 'o', 0};
#endif
unsigned char xdata str_stock_serial_ss[18] = { /* 0x102C, string 3 */
    0x12, 0x03, '2', 0, '0', 0, '2', 0, '1', 0, '0', 0, '6', 0, '2', 0, '3', 0};
unsigned char xdata str_stock_serial_usb2[18] = { /* 0x103E, string 7 */
    0x12, 0x03, '2', 0, '0', 0, '2', 0, '1', 0, '0', 0, '6', 0, '2', 0, '1', 0};
/* MEASURED idProduct 0x2133, MS2131's 0x2131 */
unsigned char xdata device_desc_hs[18] = {      /* 0x1050 */
    0x12, 0x01, 0x00, 0x02, 0xEF, 0x02, 0x01, 0x40, 0x5F, 0x34, 0x33, 0x21, 0x00, 0x21,
    0x01, 0x05, 0x07, 0x01};
unsigned char xdata device_desc_ss[18] = {      /* 0x1062 */
    0x12, 0x01, 0x20, 0x03, 0xEF, 0x02, 0x01, 0x09, 0x5F, 0x34, 0x33, 0x21, 0x00, 0x31,
    0x01, 0x02, 0x03, 0x01};

/* GUESS the names: plug_detect_poll's state, records 9 to 12, three bits 1, 0, 0 and a
 * count, the shape and values of the lib2027 branch's gpio0_plug_poll bits; the count is
 * 20, MS2131's plug_in_wait 100. */
#define PLUG_HOLD_CALLS         20      /* plug_detect_poll's calls */
#define IN_ROUTE_UNPLUGGED      11      /* audio_in_route's cases (streamer_window_b1.c) */
#define IN_ROUTE_PLUGGED        6
static bit p20_was = 1;                         /* 0x21.2 */
static bit p20_lvl = 0;                         /* 0x21.3 */
static bit p20_evt = 0;                         /* 0x21.4 */
static unsigned char xdata plug_in_count = PLUG_HOLD_CALLS;     /* 0x1027, 1 */
/* GUESS a byte of this segment at 0x1026 that nothing reads: the image has the segment's
 * records from 0x1027 on and spi_flash_read's frame up to 0x1025, and LX51's first fit
 * (work/analysis/91) leaves no byte free below a segment it places; the frame one byte
 * longer would do the same. Named to sort first (0). */
#ifndef MS2131S_ZNXC006
unsigned char xdata spare_at_1026;
#else
extern unsigned char xdata vid_wait_tmo;        /* forward decl: sorts between strm_up and str_stock_serial_ss (sum 16) */
#endif

/* MEASURED records 13 to 18: the state of status_led_poll (0x1028, 0x21.5, 0x21.6) and
 * mode_key_poll (0x21.7, 0x22.0, 0x22.1), which makes both this object's. */
/* INFERRED layout names: the bits sum to 12, 102, 115, 118 and 119 above p20_evt's 5, the
 * count to 6 between plug_in_count and vid_up. */
#define OUT_HPD_CALLS           30      /* status_led_poll's calls */
static unsigned char xdata out_hpd_count = 0;   /* 0x1028, 6 */
static bit tx_hpd = 0;                          /* 0x21.5 */
static bit in_seen = 0;                         /* 0x21.6 */
static bit btn_was = 1;                         /* 0x21.7 */
static bit btn_lvl = 0;                         /* 0x22.0 */
static bit btn_evt = 0;                         /* 0x22.1 */

/* INFERRED stream_state_sync (C:38B0) is this object's member, by its data as in MS2131: it
 * alone reads 0x1029..0x102B (work/scratch/s4/modules/initmod_b31s.tsv). */
/* The last values stream_state_sync acted on, records 19 to 21. */
static unsigned char xdata vid_up = 0;          /* 0x1029, 12; MS2131 video_acted */
static unsigned char xdata last_aud_ok = 0;     /* 0x102A, 15; MS2131 aud_applied */
static unsigned char xdata strm_up = 0;         /* 0x102B, 16; MS2131 stream_was_up */
#ifdef MS2131S_ZNXC006
unsigned char xdata vid_wait_tmo = 20;          /* z6 rec 22: 0x1DA5, sum 16 */
#endif

/* ---- The two status LEDs and the mode key. S only, written from the image. The mode is
 * v_1c8A bit 2, kept in a flash log at 0x19000: one byte a change, 0xFD set, 0xFE clear,
 * 0xFF not written yet. */
/* GUESS the function names status_led_poll, mode_key_poll, mode_save, mode_log_valid and
 * mode_load. */
#define MODE_LOG_ADDR           0x19000UL
#define MODE_LOG_SECTOR_SIZE    256
#define MODE_LOG_LAST_IDX       0xFF
#define MODE_LOG_CHECK_LEN      2
#define MODE_SET                0xFD
#define MODE_CLEAR              0xFE
#define MODE_BLANK              0xFF
#define LED_PERIOD_IDLE         100
#define LED_PERIOD_LIVE         20
#define LED_FLAG_IN_VALID       0x01
#define LED_FLAG_STREAMING      0x02
#define LED_MODE_BIT            0x04    /* v_1c8A bit 2: disable RGB LED chain */
#define LED_MODE_CLR_MASK       0xF3    /* clear bits 3:2 (disable + off-latched) */
#define VID_WAIT_TIMEOUT        20
#define VID_WAIT_POLL_MS        100

void mode_save(void);

/* Forward prototypes for b31s address-order definitions */
void stream_state_sync(void);
void plug_detect_poll(void);
void status_led_poll(void);
void mode_key_poll(void);
bit mode_log_valid(void);
void mode_load(void);

/* MEASURED C:3806, 63 B. MS2131 usb_app.c:plug_detect_poll, edited: the input is P0.6, the
 * debounced level is the low one (JB 0BH at C:3815 takes the reload arm), the count is 20,
 * and the two arms set the audio input route through slot 70 (MOV R7,#0BH and #06H, LCALL
 * C:02A2), MS2131 mix3_route_set(7) and (5). */
/* MEASURED LARGE, where MS2131's object is SMALL: the mode log functions keep their locals in
 * XDATA (X:1B8D..1B8F); this function's bytes are the same under both. */
/* ---- MS2131 0xD4DF. Debounces the plug detect input: a changed low level has to hold for
 * PLUG_HOLD_CALLS calls before the route follows; a changed high level sets its route at
 * once and reloads the count. The change is the exclusive or of the two bits, which keeps
 * the value in CY across the test, as the image does. */
void plug_detect_poll(void)
{
    p20_lvl = plug_det;
    p20_evt = p20_lvl ^ p20_was;
    if (p20_evt) {
        if (!p20_lvl) {
            if (plug_in_count > 0) {
                plug_in_count--;
                return;
            }
            audio_in_route(IN_ROUTE_UNPLUGGED);
        } else {
            plug_in_count = PLUG_HOLD_CALLS;
            audio_in_route(IN_ROUTE_PLUGGED);
        }
        p20_was = p20_lvl;
    } else if (plug_in_count != PLUG_HOLD_CALLS) {
        plug_in_count = PLUG_HOLD_CALLS;
    }
}

/* MEASURED C:3845, 100 B. New: on a change of in_is_valid, v_1c89 is 100, or 20 while a valid
 * input streams, v_1c8A bit 0 follows it, P2.7 is driven low while valid and released
 * otherwise; P2.6 is driven low after 30 calls with the sink's hot plug high and released
 * when it drops. */
void status_led_poll(void)
{
    /* Input-valid edge: update RGB LED cadence/mode and active-low input LED on P2.7 */
    if (in_is_valid ^ in_seen) {
        in_seen = in_is_valid;
        v_1c89 = LED_PERIOD_IDLE;                       /* idle LED period (timer 0 ticks) */
        if (in_seen) {
            if (stream_live != 0)
                v_1c89 = LED_PERIOD_LIVE;               /* fast LED period while streaming */
            v_1c8A |= LED_FLAG_IN_VALID;                /* bit 0: valid HDMI input */
            in_led = 0;                                 /* drive P2.7 low (output enable P3.7=0) */
            in_led_dir = 0;
        } else {
            v_1c8A &= ~LED_FLAG_IN_VALID;
            in_led_dir = 1;                             /* release P2.7 (hi-Z input, LED off) */
        }
    }
    /* HDMI TX loop-out HPD debounce: 30 consecutive high polls before lighting P2.6 */
    tx_hpd = hd_tx_hpd_api();
    if (tx_hpd) {
        out_hpd_count++;
        if (out_hpd_count < OUT_HPD_CALLS)
            return;
        if (tx_hpd && out_led) {
            out_led = 0;                                /* drive P2.6 low (output enable P3.6=0) */
            out_led_dir = 0;
        }
    } else {
        if (out_led && out_hpd_count == 0)
            return;
        out_led_dir = 1;                                /* release P2.6 immediately on HPD drop */
    }
    out_hpd_count = 0;
}

/* MEASURED C:38B0, 173 B. MS2131 usb_app.c:stream_state_sync, edited (the bytes named are
 * the image's): the video edge also fires on end_byte_0037 or vs_halt_clear_again (C:38B7..
 * C:38BF); the restart arm reapplies only when vs_dirty or vs_halt_clear_again (C:38D5..
 * C:38E2), as halt, frame_rate_apply, resume (block C:396D), then sets v_1c8A bit 1, loads
 * v_1c89 with 20 while the input is valid, clears 0xF01D bits 1:0 and end_byte_0037; the
 * stop arm halts, clears v_1c8A bit 1, loads v_1c89 with 100 and sets 0xF01D bits 2:1 (block
 * C:3976). The vs_dirty pass waits for stream_live (C:390B..C:390F) and runs with
 * interrupts off. The stream_live edge does the two v_1c8A arms where MS2131 drives GPIO0,
 * and comes before the audio edge. A sleeping controller clears both shadows (C:3953..
 * C:3959). */
/* GUESS what 0xF01D bits 2:0 are: stream_state_sync holds the image's only two 0xF01D sites
 * (C:395D, C:3983). ram_1c82.c's led_task (C:7C42) reads v_1c89 and v_1c8A as the LED chain
 * delay and mode. */
/* ---- MS2131 0xA9DC. Called once per pass of the main loop, and acts on the edges only. The
 * video edge runs with interrupts off. Its restart arm needs stream_live == 1 and its stop
 * arm (alt 0) does not, so a nonzero alt while stream_live is not 1 falls through both,
 * leaves the shadow alone and the next pass retries, which is why the shadow store is
 * written in each arm. */
void stream_state_sync(void)
{
    /* 1. Video alt / halt-clear edge: start or stop capture pipeline atomically under EA=0 */
    if (vid_up != alt_video || end_byte_0037 != 0 || vs_halt_clear_again != 0) {
        EA = 0;
        if (alt_video != 0 && stream_live == 1) {
            vid_up = alt_video;
            if (vs_dirty != 0 || vs_halt_clear_again != 0) {
                vs_dirty = 0;
                video_output_halt();
                frame_rate_apply();
                video_output_resume();
            }
            v_1c8A |= LED_FLAG_STREAMING;               /* bit 1: USB video stream active */
            if (in_is_valid)
                v_1c89 = LED_PERIOD_LIVE;
            XBYTE[0xF01D] &= 0xFC;                      /* clear bits 1:0 (Note 96: meaning unknown) */
            end_byte_0037 = 0;
        } else if (alt_video == 0) {
            vid_up = alt_video;
            video_output_halt();
            v_1c8A &= ~LED_FLAG_STREAMING;
            v_1c89 = LED_PERIOD_IDLE;
            XBYTE[0xF01D] |= 0x06;                      /* set bits 2:1 on stop (Note 96) */
        }
        EA = 1;
    }
    /* 2. Pending format/frame/fps change while video alt is active */
    if (vs_dirty != 0 && alt_video != 0) {
#ifdef MS2131S_ZNXC006
        /* z6 bounds the stream_live wait to 20 * spin2(100) (~2 s, Note 97 s8) */
        while (stream_live == 0 && vid_wait_tmo--)
            spin2(VID_WAIT_POLL_MS);
        vid_wait_tmo = VID_WAIT_TIMEOUT;
#else
        /* b31s spins until USB ISR raises stream_live (no timeout, Note 97 s8) */
        while (stream_live == 0)
            ;
#endif
        vs_dirty = 0;
        EA = 0;
        video_output_halt();
        frame_rate_apply();
        video_output_resume();
        EA = 1;
    }
    /* 3. stream_live edge: keep LED mode bit 1, cadence, and 0xF01D in sync */
    if (strm_up != stream_live) {
        strm_up = stream_live;
        if (stream_live != 0) {
            v_1c8A |= LED_FLAG_STREAMING;
            if (in_is_valid)
                v_1c89 = LED_PERIOD_LIVE;
            XBYTE[0xF01D] &= 0xFC;
        } else {
            v_1c8A &= ~LED_FLAG_STREAMING;
            v_1c89 = LED_PERIOD_IDLE;
            XBYTE[0xF01D] |= 0x06;
        }
    }
    /* 4. Audio streaming IN alt edge: unmute on nonzero alt, mute on alt 0 */
    if (last_aud_ok != alt_aud) {
        last_aud_ok = alt_aud;
        if (alt_aud != 0)
            hook_flag_on();
        else
            hook_state_off();
    }
    /* 5. USB suspend: clear shadows so resume re-applies video and audio state */
    if (dev_asleep == 1) {
        vid_up = 0;
        last_aud_ok = 0;
    }
    housekeeping_pass();
}

/* MEASURED C:398B, 39 B. New: a rising edge of P2.1 flips v_1c8A bit 2 (clearing bit 3 with
 * it, ANL A,#0F3H in the block C:3B22) and logs it. */
void mode_key_poll(void)
{
    btn_lvl = mode_key;
    btn_evt = (btn_lvl ^ btn_was) & btn_lvl;            /* rising-edge detect on P2.1 */
    btn_was = btn_lvl;
    if (btn_evt) {
        if (!(v_1c8A & LED_MODE_BIT))
            v_1c8A |= LED_MODE_BIT;                     /* bit 2 set: disable RGB LED chain */
        else
            v_1c8A &= LED_MODE_CLR_MASK;                /* clear bit 2 (disable) + bit 3 (off-latched) */
        mode_save();
    }
}

/* MEASURED C:39B2, 145 B. New: reads the log's 256 bytes, writes the mode's mark over the
 * first blank byte, and when none is left (i > 0xFF, never true of the byte index at
 * X:1B8F: SETB C, SUBB A,#0FFH, JC at C:3A17) erases the sector and writes byte 0. The pin
 * mux is saved and put back around it. */
/* MEASURED the blank test is an int compare: CPL A, JNZ at C:39E5 with i kept in R7; the
 * byte compare builds CJNE A,#0FFH (20 spellings, work/scratch/s15/D4/t/ua_*.c). */
void mode_save(void)
{
    unsigned char mark;
    unsigned char mux;
    unsigned char i;

    i = 0;
    mux = XBYTE[PIN_MUX];                               /* switch PIN_MUX to SPI NOR temporarily */
    pin_mux_select(0);
    spi_flash_init_api();
    flash_read_api(MODE_LOG_ADDR, MODE_LOG_SECTOR_SIZE, v_1ca0); /* read 256 B wear-level log at 0x19000 */
    mark = (v_1c8A & LED_MODE_BIT) ? MODE_SET : MODE_CLEAR;      /* 0xFD = LED off, 0xFE = LED on */
    for (; i <= MODE_LOG_LAST_IDX; i++) {
        if ((unsigned int)v_1ca0[i] == MODE_BLANK) {    /* append into first erased 0xFF slot */
            flash_write_api(MODE_LOG_ADDR + i, 1, &mark);
            v_1ca0[i] = mark;
            break;
        }
    }
    if (i > MODE_LOG_LAST_IDX) {                        /* unreachable on u8 i; sector-full reset */
        mark = MODE_CLEAR;
        flash_erase_api(MODE_LOG_ADDR);
        flash_write_api(MODE_LOG_ADDR, 1, &mark);
        v_1ca0[0] = mark;
    }
    XBYTE[PIN_MUX] = mux;
}

/* MEASURED C:3A85, 69 B. New: reads the log's first two bytes; each has to be blank or a
 * mark. main erases the sector otherwise. */
bit mode_log_valid(void)
{
    unsigned char mux = XBYTE[PIN_MUX];

    pin_mux_select(0);
    spi_flash_init_api();
    flash_read_api(MODE_LOG_ADDR, MODE_LOG_CHECK_LEN, v_1ca0); /* check first 2 bytes of 0x19000 log */
    XBYTE[PIN_MUX] = mux;
    if ((v_1ca0[0] == MODE_BLANK || v_1ca0[0] == MODE_CLEAR || v_1ca0[0] == MODE_SET) &&
        (v_1ca0[1] == MODE_BLANK || v_1ca0[1] == MODE_CLEAR || v_1ca0[1] == MODE_SET))
        return 1;
    return 0;
}

/* MEASURED C:3ACA, 88 B. New: reads the log and takes the mode from its last mark, searching
 * down from byte 255. */
void mode_load(void)
{
    unsigned int idx = MODE_LOG_SECTOR_SIZE;
    unsigned char mux = XBYTE[PIN_MUX];

    pin_mux_select(0);
    spi_flash_init_api();
    flash_read_api(MODE_LOG_ADDR, MODE_LOG_SECTOR_SIZE, v_1ca0);
    while (idx > 0) {                                   /* scan backwards for newest non-0xFF mark */
        if (v_1ca0[idx - 1] == MODE_CLEAR) {
            v_1c8A &= LED_MODE_CLR_MASK;                /* restore LED enabled (clear bits 3:2) */
            break;
        }
        if (v_1ca0[idx - 1] == MODE_SET) {
            v_1c8A |= LED_MODE_BIT;                     /* restore LED disabled (set bit 2) */
            break;
        }
        idx--;
    }
    XBYTE[PIN_MUX] = mux;
}
