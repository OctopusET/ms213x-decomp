/* GUESS: the S object housekeeping_and_timer0.c, common (work/link/b31s/groups.txt). Members in
 * definition order (work/link/b31s/members.tsv), copied from src/ms2131
 * (housekeeping_and_timer0.c, usb_state_reload.c); its bank 1 member housekeeping_pass is
 * housekeeping_and_timer0_b1.c's. ?C_INITSEG records 53 to 59 (0 based); the initialisers are
 * the image's bytes, copied. hk_run and usb_idle_elapsed are public: housekeeping_pass, which
 * reads them, is another object's (housekeeping_and_timer0_b1.c).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952), no REGFILE (upgraded from SMALL O8 in M8-1, V9.52 in M8-4). */
#include <absacc.h>
#include <intrins.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "usb.h"
#include "dwc3.h"

/* INFERRED records 53 to 58 are MS2131's six DATA records of this module: same order and
 * sizes, each one byte higher. MS2131's i2c_half (0x2F) is record 108 in S, outside this run;
 * cpu_mhz is bound at 0x43, outside this module's DATA (records 47 at 0x3B and 108 at 0x2F and
 * the bound 0x30..0x36 lie between). */
/* MEASURED of them only int1_tick_count's address: int1_isr's extern, bound at 0x29
 * (work/link/b31s/00-place.tsv). */
unsigned int data tick_count = 0;               /* 0x2D */
unsigned int data uptime = 0;                   /* 0x27 */
#ifdef MS2131S_ZNXC006
unsigned int data logo_tmr0 = 0;                /* z6 rec 56: DATA 0x51, sum 26 */
#endif
unsigned char data hk_run = 0;                  /* 0x24, housekeeping_pass clears it */
unsigned int data int1_tick_count = 0;          /* 0x29 */
unsigned int data usb_idle_elapsed = 0;         /* 0x25 */
unsigned int data frame_count = 0;              /* 0x2B */

/* GUESS record 59, its owner (any object between this one's DATA records and ram_1c82.c's
 * run) and its name: 29 register, value pairs, the shape of MS2131's codec_reg_table (24); no
 * MOV DPTR names 0x1126. Records 60 to 69 lie in two more modules (ram_1c82.c, ram_1e85.c). */
/* GUESS a byte of this segment at 0x1125 that nothing reads: record 22's byte is 0x1124 and
 * first fit (work/analysis/91) would start a 58 byte segment at 0x1125. Named to sort first
 * (0, codec_reg_table 14). */
unsigned char xdata spare_at_1125;
unsigned char xdata codec_reg_table[29][2] = {  /* 0x1126 */
    {0x01, 0x23}, {0x03, 0x23}, {0x05, 0x7F}, {0x07, 0x7F}, {0x0A, 0x00}, {0x0E, 0x0A},
    {0x10, 0x00}, {0x15, 0x00}, {0x17, 0x00}, {0x18, 0x0F}, {0x1A, 0x0F}, {0x20, 0x00},
    {0x2B, 0xC3}, {0x2D, 0xC3}, {0x2E, 0x00}, {0x30, 0x00}, {0x36, 0x00}, {0x3E, 0x00},
    {0x40, 0x50}, {0x42, 0x50}, {0x45, 0x52}, {0x46, 0x50}, {0x48, 0x52}, {0x4B, 0x50},
    {0x51, 0x79}, {0x53, 0x79}, {0x86, 0x00}, {0x33, 0x7C}, {0x35, 0xF8}};

extern unsigned char xdata b_12a6;              /* usb_globals.c */
extern unsigned int data d_41;                  /* ram_1c82.c */

/* MEASURED S edit: the flag vendor command 0xFC sets is 0x3F02 (C:7036; note 97 s2), MS2131's
 * 0x7F02. */
#define REENUM_FLAG         0x3F02

extern void usb_f2_init(void);
extern unsigned char usb_core_init(void);
extern void dev_cfg_defaults(struct dev_cfg *c);
extern void usb_ram_init(unsigned char ep_pair);
void usb_state_reset(void);

sfr TCON = 0x88;
sbit TR0 = TCON ^ 4;
sbit TR1 = TCON ^ 6;
sbit TF1 = TCON ^ 7;

/* timer 1 reload, 32 bits, low byte first */
sfr T1_BC = 0xBC;
sfr T1_BD = 0xBD;
sfr T1_BE = 0xBE;
sfr T1_BF = 0xBF;
#define HZ_PER_MHZ 1000000UL

extern unsigned char data cpu_mhz;              /* cpu_clock.c */

#define DWC3_EVENT_TYPE_DEV_BIT 0x01    /* Linux's dwc3_event_type.is_devspec */

extern void dwc3_gadget_interrupt(void);
extern void usb_ep_event(void);
void usb_event_dispatch(void);

extern unsigned char dwc3_gadget_run_stop(unsigned long is_on);

sfr IE = 0xA8;
sbit ET0 = IE ^ 1;
sbit ET1 = IE ^ 3;
sbit EA = IE ^ 7;

unsigned char soft_disconnect(void);

/* Forward prototypes for b31s address-order definitions */
void usb_state_reload(void);
void usb_start(void);
void usb_event(void);
void usb_reenumerate(void);
void irq_enable(void);

/* MEASURED C:0016, 3 B. MS2131 irq_enable.c:irq_enable */
/* MS2131 0xF108, 3 bytes. Enable interrupts globally (EA); main runs it once, through
 * intr_resume, after bring up. */
void irq_enable(void)
{
    EA = 1;
}

/* MEASURED C:5F83, 47 B. MS2131 housekeeping_and_timer0.c:usb_start, edited: S sets 0xF73C bit 1
 * last (C:5FAA; note 97 s7); the copied text misses there, item 21/22. */
/* MS2131 0xE218. Bring the USB device up. 0xF082 and 0xF215 are one-shot USB bring-up constants
 * written only here, and 0xF21B bits 1:0 stay set for dev_config.usb_idle_timeout ticks after
 * USB start (note 96). S adds 0xF73C bit 1 in the relocated USB/streamer page (note 97 s7). */
void usb_start(void)
{
    usb_state_reload();
    usb_f2_init();
    usb_core_init();
    XBYTE[0xF082] = 0;                  /* USB bring-up constant (meaning unknown; note 96) */
    if (dev_config.usb_idle_timeout)
        XBYTE[0xF21B] = 0x3F;           /* start-up window bits 1:0 (cleared to 0x3C later) */
    XBYTE[0xF215] = 1;                  /* USB bring-up constant (meaning unknown; note 96) */
    XBYTE[ISO_PKT_SIZE16] = 0;          /* clear stale ISO packet size before stream start */
    XBYTE[0xF73C] |= 0x02;              /* S-only USB/streamer bit (meaning unknown; note 97 s7) */
}

/* MEASURED C:5FB2, 29 B. MS2131 usb_state_reload.c:usb_state_reload, edited: S then sets 0xF73D
 * bits 1:0 (C:5FC6, through the bank 1 regSetBits; note 97 s7); the copied text misses there,
 * item 8/9, its tail jump to usb_ram_init. */
/* MS2131 0xECFE. Called only from usb_start: reset the USB state, reload the defaults into
 * dev_config, rerun the RAM initialisation for the endpoint pair, and set S-only 0xF73D[1:0]. */
void usb_state_reload(void)
{
    usb_state_reset();
    dev_cfg_defaults(&dev_config);
    usb_ram_init(dev_config.ep_pair);
    regSetBits(0xF73D, 0x03);           /* S-only USB/streamer bits (meaning unknown; note 97 s7) */
}

/* MEASURED C:5FDD, 7 B. MS2131 gadget_stop_src_detect.c:soft_disconnect */
/* MS2131 0xEF0F. Linux's dwc3_gadget_pullup(g, 0) without the locking: run/stop cleared. */
unsigned char soft_disconnect(void)
{
    dwc3_gadget_run_stop(0);
    return 0;
}

/* MEASURED C:6739, 10 B. MS2131 usb_event_dispatch.c:usb_event_dispatch */
/* ---------------------------------------------------------------- MS2131 0xEFAC, 12 bytes
 *
 * Linux's dwc3_process_event_entry: bit 0 set is a device event, clear an endpoint event.
 */
void usb_event_dispatch(void)
{
    if (cur_event[3] & DWC3_EVENT_TYPE_DEV_BIT)    /* event bits 7..0 */
        dwc3_gadget_interrupt();
    else
        usb_ep_event();
}

/* MEASURED C:7025, 32 B. MS2131 housekeeping_and_timer0.c:usb_state_reset, edited: S clears
 * vs_dirty last (C:7042); the copied text misses there, item 15/16. */
/* MS2131 0xE96F. Reset the USB software state, from usb_state_reload on the usb_start path:
 * event slot back to the event word at DATA 0x11, stall flag, ring offset, dev_asleep, the
 * reset request (0x3F02), 0x12A6, the start-up tick counter, and S's vs_dirty flag. */
void usb_state_reset(void)
{
    evt_slot_ptr = (unsigned long idata *)cur_event;
    ep0_stall = 0;
    evt_ofs = 0;
    dev_asleep = 0;
    XBYTE[REENUM_FLAG] = 0;             /* clear pending re-enumeration request (0x3F02) */
    b_12a6 = 0;
    usb_idle_elapsed = 0;
    vs_dirty = 0;                       /* S addition: drop pending VS probe/commit apply */
}

/* MEASURED C:753E, 96 B. MS2131 usb_event_ring.c:usb_event */
/* ---- MS2131 0xBD7B. Linux's dwc3_check_event_buf and dwc3_process_event_buf in one, reached from
 * usb_isr: read the pending byte count, acknowledge it all at once with EHB set, then drain the
 * ring an event at a time into the IDATA event word and dispatch each. A count that is not a
 * whole number of events is dropped. The EHB + count write is what C51 builds as ADD on the
 * low byte and CLR A / RLC A for the two above it. */
void usb_event(void)
{
    unsigned char xdata pending;
    unsigned char n;

    n = reg_read32_b(DWC3_GEVNTCOUNT0);
    pending = n;
    reg_write32_b(DWC3_GEVNTCOUNT0, DWC3_GEVNTCOUNT_EHB + n);
    if (pending & (DWC3_EVENT_SIZE - 1))
        return;
    while (pending > 0) {
        *evt_slot_ptr = portb_read32(DWC3_EVENT_BUF_DMA + evt_ofs);
        evt_ofs = (evt_ofs + DWC3_EVENT_SIZE) & (DWC3_EVENT_BUF_LEN - DWC3_EVENT_SIZE);
        pending -= DWC3_EVENT_SIZE;
        usb_event_dispatch();
    }
}

/* MEASURED C:759E, 35 B. MS2131 rx_f5ed_usb_reenum.c:usb_reenumerate */
/* ---------------------------------------------------------------- MS2131 0xE678, 35 bytes
 * Drop off the bus long enough for the host to see a disconnect, then come back as a new
 * device: Linux's pullup off, wait, pullup on, with the device state reset in between.
 */
void usb_reenumerate(void)
{
    soft_disconnect();
    spin2(200);
    spin2(200);
    usb_state = USB_STATE_DEFAULT;
    XBYTE[0xF21E] = 0x58;               /* written only here; meaning unknown (note 96) */
    EA = 0;
    stream_live = 0;
    usb_start();
    EA = 1;
}

/* MEASURED C:79DA, 88 B. MS2131 housekeeping_and_timer0.c:timer0_isr, edited: S counts d_41 too,
 * after uptime (C:79F9); the copied text misses there, item 15/47. z6 adds logo_tmr0++. */
/* MS2131 0xC7DE, timer 0 interrupt (vector 0x000B, ~5 ms tick from timer0_start). Increments
 * free-running poll/animation timers, then advances usb_idle_elapsed up to usb_idle_timeout
 * (0 disables), and clears the XDATA timer 0 interrupt latch. */
void timer0_isr(void) interrupt 1
{
    tick_count++;                       /* slow main-loop poll cadence (input_state_task) */
    uptime++;                           /* LED/plug/key poll cadence (10 ticks in main) */
    d_41++;                             /* WS2812 RGB LED step timer (ram_1c82.c) */
#ifdef MS2131S_ZNXC006
    logo_tmr0++;                        /* z6 no-signal OSD logo delay timer (osd_logo.c) */
#endif
    frame_count++;                      /* capture timing / cadence counter */
    if (dev_config.usb_idle_timeout != 0 && dev_config.usb_idle_timeout > usb_idle_elapsed)
        usb_idle_elapsed++;
    XBYTE[TIMER0_PEND_CLR] = 0;
}

/* MEASURED C:7A3A, 108 B. MS2131 int1_picture_ctrl.c:int1_isr */
/* ---- MS2131 0xB823. Vector 0x0013. What raises INT1 is not established; fps_lock_irq (timer 1)
 * reads the count as frames per period. The picture controls are applied here, in the
 * interrupt, not in the SET_CUR handler, and all four at once whichever changed; only the
 * low byte of each goes to the setter. */
void int1_isr(void) interrupt 2
{
    XBYTE[INT1_PEND_CLR] = 0;
    int1_tick_count++;
    if (pu_dirty) {
        uvc_set_brightness(pu_brightness[0]);
        uvc_set_contrast(pu_contrast[0]);
        set_saturation(pu_sat[0]);
        set_hue(pu_hue[0]);
        pu_dirty = 0;
    }
}

/* MEASURED C:7AA6, 26 B, vector C:001B. MS2131 fps_servo_timer1.c:fps_lock_irq, edited: S drops
 * the htotal servo and capture-lag check (note 97 s4). What remains is the dead local init
 * (X:1B84 cleared at C:7AAC, preserving the compiler frame), TF1 clear, and int1_tick_count
 * reset; ACC and DPTR are all C51 saves. */
/* MS2131 0x62DF, timer 1 interrupt (~1 s period). Resets the INT1 counter each second. */
void fps_lock_irq(void) interrupt 3
{
    unsigned int cur = 0;               /* dead local kept from MS2131 servo; zeroed in XDATA */

    TF1 = 0;
    int1_tick_count = 0;
}

/* MEASURED C:7AC0, 43 B. MS2131 cpu_clock.c:timer0_start */
/* MS2131 0xDE40. Load the XDATA timer 0 block's reload and restart it, then enable timer 0 and its
 * interrupt (timer0_isr clears TIMER0_PEND_CLR). cpu_mhz * 5000 / 1024 is 5 ms if the block
 * counts the CPU clock divided by 1024, which is not established. ?C?LIMUL then ?C?ULDIV: a
 * 16 by 16 multiply into 32 bits, then a 32 bit divide. */
void timer0_start(void)
{
    unsigned int reload = (unsigned int)((unsigned long)cpu_mhz * 5000UL / 1024UL);

    XBYTE[TIMER0_RELOAD] = (unsigned char)reload;
    XBYTE[TIMER0_RELOAD + 1] = (unsigned char)(reload >> 8);
    XBYTE[TIMER0_EN] = 0;
    XBYTE[TIMER0_PEND_CLR] = 0;
    XBYTE[TIMER0_EN] = 1;
    TR0 = 1;
    ET0 = 1;
}

/* MEASURED C:7AF2, 83 B. MS2131 cpu_clock.c:timer1_start */
/* MS2131 0xC47B. Timer 1 counts up from the reload, so cpu_mhz * HZ_PER_MHZ counts are one second if
 * it counts the CPU clock. The reload is written before the timer and its interrupt are
 * enabled, the only order that cannot fire early. */
void timer1_start(void)
{
    unsigned long reload;

    reload = 0xFFFFFFFFUL - cpu_mhz * HZ_PER_MHZ;     /* overflows after that many counts */
    T1_BC = (unsigned char)reload;
    T1_BD = (unsigned char)(reload >> 8);
    T1_BE = (unsigned char)(reload >> 16);
    T1_BF = (unsigned char)(reload >> 24);
    TR1 = 1;
    ET1 = 1;
}

/* MEASURED C:7B54, 14 B. MS2131 cpu_clock.c:_delay_units_copy */
/* MS2131 0xEC19. The same wait, a second function: the I2C driver's clock edges use this one. */
void delay_units_copy(unsigned char n)
{
    unsigned int t = ((unsigned int)(cpu_mhz + 6) / 12) * n;    /* cpu_mhz / 12, rounded */

    do {
        _nop_();
        _nop_();
        t--;
    } while (t);
}
