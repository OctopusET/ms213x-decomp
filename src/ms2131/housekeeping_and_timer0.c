/* MS2131 firmware, matching reconstruction: the timer 0 tick, the periodic housekeeping pass
 * the main loop runs, and the USB start and state reset that share its counters.
 *
 * THE VENDOR'S MODULE M_housekeeping (round 108 partition; 0xE96F added by work/analysis/91).
 * Four functions, no common block segment:
 *
 *   0xA07B  housekeeping_pass   160 bytes
 *   0xC7DE  timer0_isr           85
 *   0xE218  usb_start            42
 *   0xE96F  usb_state_reset      30
 *
 * WHY ONE MODULE. DATA 0x23..0x2F is this module's: one run of ?C_INITSEG records, 47 to 53.
 * MEASURED: this file alone reproduces those records. spi_flash_size_bytes, usb_event and
 * always_false belong to usb_event_ring.c: with them here c51partcheck finds M_3A79 on both
 * sides of this module.
 *
 * RAM. DATA 0x23..0x2F defined here; tick_count is read by main.c, frame_count by
 * hdmi_input.c, int1_tick_count by the int1 modules, cpu_mhz by cpu_clock.c and
 * hdmi_input.c, i2c_half by i2c_bitbang.c. The USB globals (usb_globals.c), DATA 0x32
 * (uvc_controls.c) and DATA 0x40 and 0x48 are extern (work/analysis/91).
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE, for every row.
 * MEASURED: on this file, OPTIMIZE(9) and above miss housekeeping_pass and timer0_isr,
 * because C51 then lifts the usb_idle_timeout load that timer0_isr, housekeeping_pass and
 * usb_start share into a common block the image does not have. 7 and 8 build every row. The
 * memory model, SPEED or SIZE and OMF2 do not change a byte. SMALL and 8 are chosen from
 * the rows' history.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY.
 *   The names of the DATA objects are chosen: C51 lays a module's variables out by the sum of
 *       each name's characters mod 127 (work/analysis/91), and these give the image's order,
 *       hk_run 0x23 up to i2c_half 0x2F. tick_count, frame_count, cpu_mhz and i2c_half are
 *       the names other modules already use.
 *   housekeeping_pass clears a four byte local it never reads, first thing, at 0x1AA6
 *       through ?C?LSTKXDATA: the base of main's callees' frames in the XDATA overlay group,
 *       so the function's own local.
 *   timer0_isr has no using clause; "using 0" drops the AR6/AR7 pushes the image has.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "usb.h"

extern unsigned char xdata b_12a6;            /* 0x12A6, usb_globals.c; meaning unknown */

unsigned int data tick_count = 0;               /* 0x2C, main polls it every fourth tick */
unsigned int data uptime = 0;                   /* 0x26; lib main polls it */
static unsigned char data hk_run = 0;           /* 0x23, only cleared here; purpose unknown */
unsigned int data int1_tick_count = 0;          /* 0x28 */
static unsigned int data usb_idle_elapsed = 0;  /* 0x24, ticks since the USB state reset */
/* 0x2A, counts ticks, not frames; video_restart and the watchdog clear it */
unsigned int data frame_count = 0;
#ifndef MS2131_LIB2027 /* lib: i2c_half.c's, its record after USB_GLOBALS's run */
unsigned char data i2c_half = 5;                /* 0x2F, i2c_bitbang.c's bit period */
#endif
unsigned char data cpu_mhz;                     /* 0x2E, set by cpu_clock_set */

/* timer0_start (cpu_clock.c) loads cpu_mhz * 5000 / 1024: a 5 ms tick if timer 0 counts the
 * CPU clock / 1024, which is not established (work/analysis/12-code-model.md 12.7). */

/* CAPTURE_CTL bits 1:0: hdmi_input.c sets them when it releases the capture path and clears
 * them when it parks it. */
#define CAPTURE_RUN         0x03

/* XDATA flag, not a register: set to 1 by vendor commands 0xFC and DD FF 5A
 * (vendor_cmd_channel.c's REENUM_FLAG) and by uvc_ep_program on a stuck endpoint; the
 * housekeeping pass then re-enumerates. */
#define REENUM_FLAG         0x7F02

/* link_state bits (DATA 0x40, hdmi_input_regs.c's, owner CHOSEN); hdmi_input_start sets
 * both. */
#define LINK_WATCH          0x01    /* the frame watchdog runs only while set */
#define LINK_STALLED        0x02    /* raised when the watchdog fires, cleared on progress */

/* Watchdog limit in ticks: 400 / stream_fps, rounded; two frame periods if a tick is 5 ms. */
#define FRAME_TIMEOUT       ((stream_fps / 2 + 400) / stream_fps)
#define STALL_POLLS         1428    /* reads of 0xF041 before the stall is believed */

extern void usb_state_reload(void);             /* 0xECFE, usb_state_reload.c */
extern void usb_f2_init(void);                  /* 0xEA1D */
extern unsigned char usb_core_init(void);       /* 0xD920 */
extern void capture_restart(void);              /* 0xE368 */
extern void usb_reenumerate(void);              /* 0xE678 */

/* 0xC7DE, timer 0 interrupt (vector 0x000B). Three free running tick counters, then
 * usb_idle_elapsed, which stops at dev_config.usb_idle_timeout; a zero limit disables it. */
void timer0_isr(void) interrupt 1
{
    tick_count++;
    uptime++;
    frame_count++;
    if (dev_config.usb_idle_timeout != 0 && dev_config.usb_idle_timeout > usb_idle_elapsed)
        usb_idle_elapsed++;
    XBYTE[TIMER0_PEND_CLR] = 0;
}

/* 0xA07B. The background work main runs at the end of every pass, tail jumped from
 * stream_state_sync (0xA9DC); unnamed registers per work/analysis/96-the-registers-without-names.md:
 *   - USB start-up window elapsed: usb_idle_elapsed resets only in usb_state_reset (never on
 *     bus activity), so 0xF21B bits 1:0 drop (0x3F -> 0x3C) after usb_idle_timeout ticks.
 *   - Frame watchdog: while capture runs and LINK_WATCH is set, once frame_count passes
 *     FRAME_TIMEOUT, mark the link stalled and, when 0xF620 bit 0 (MS2109 FD00, -0x6E0) is
 *     set, poll 0xF041 (live input activity, bit layout unknown) up to STALL_POLLS times;
 *     still stalled, restart capture and count link_fault.
 *   - A pending reset request re-enumerates USB; a pending chip erase (vendor command 0xFF)
 *     runs. */
void housekeeping_pass(void)
{
    unsigned long xdata never_read;
    unsigned int i;

    never_read = 0;
    if (dev_config.usb_idle_timeout != 0 && dev_config.usb_idle_timeout <= usb_idle_elapsed)
        XBYTE[0xF21B] = 0x3C;                   /* drop bits 1:0 after startup window (note 96) */
    if (XBYTE[CAPTURE_CTL] & CAPTURE_RUN) {
        if (frame_count > FRAME_TIMEOUT && (link_state & LINK_WATCH)) {
            frame_count = 0;
            link_state |= LINK_STALLED;
            if (XBYTE[0xF620] & 1) {            /* OTG/scaler base flag (MS2109 FD00, note 96) */
                for (i = 0; i != STALL_POLLS; i++) {
                    if (XBYTE[0xF041]) {        /* live input activity status; layout unknown */
                        link_state &= ~LINK_STALLED;
                        break;
                    }
                }
                if (link_state & LINK_STALLED) {
                    capture_restart();
                    link_fault++;
                }
            }
            XBYTE[0xF620] = 1;                  /* re-arm bit 0 (note 96: meaning unknown) */
        }
    }
    if (XBYTE[REENUM_FLAG]) {
#ifdef MS2131_LIB2027
        /* lib: spin2(200) first, unless a SuperSpeed connect asked for it */
        if (!reenum_if_usb2)
            spin2(200);
#endif
        usb_reenumerate();
    }
    if (erase_pending) {
        flash_erase_chip_checked();
        erase_pending = 0;
    }
    if (hk_run >= 1)
        hk_run = 0;
}

/* 0xE96F. Reset the USB software state, from usb_state_reload on the usb_start path: event
 * slot back to the event word at DATA 0x11, stall flag, ring offset, dev_asleep, the reset
 * request, 0x12A6 and the idle count. */
void usb_state_reset(void)
{
    evt_slot_ptr = (unsigned long idata *)cur_event;
    ep0_stall = 0;
    evt_ofs = 0;
    dev_asleep = 0;
    XBYTE[REENUM_FLAG] = 0;
    b_12a6 = 0;
    usb_idle_elapsed = 0;
}

/* 0xE218. Bring the USB device up, from usb_desc_stage (0x3FFA) and again from
 * usb_reenumerate (0xE695). 0xF082 (not part of the 0xF084 triple) and 0xF215 are USB
 * bring-up constants written only here; 0xF21B sets bits 1:0 for the usb_idle_timeout
 * start-up window. Meanings unknown (work/analysis/86, work/analysis/96). */
void usb_start(void)
{
    usb_state_reload();
    usb_f2_init();
    usb_core_init();
    XBYTE[0xF082] = 0;                          /* USB bring-up constant; meaning unknown (note 96) */
    if (dev_config.usb_idle_timeout)
        XBYTE[0xF21B] = 0x3F;                   /* bits 1:0 set for startup window (note 96) */
    XBYTE[0xF215] = 1;                          /* USB bring-up constant; meaning unknown (note 96) */
    XBYTE[ISO_PKT_SIZE16] = 0;
}
