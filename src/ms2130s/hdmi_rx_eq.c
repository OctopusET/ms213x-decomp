/* GUESS: the MS2130S object hdmi_rx_eq.c, bank 1 (work/link/b30s/groups.txt). Members in
 * definition order, copied verbatim from src/ms2131s/hdmi_rx_eq.c (src/ms2130s/origin.tsv;
 * ?C_INITSEG records 78..81 in b30s). RX front-end bring-up and 32-tap equaliser training
 * on 0xF500..0xF5EA (work/analysis/96-the-registers-without-names.md). */
#include <absacc.h>
#include "ms213x.h"
#include "video.h"
#include "ms213x_regs.h"
#include "usb.h"

extern bit  f5e0_probe(void);                   /* B1:CDC9 */
extern bit  rx_eq_train(void);                  /* B1:CCBE */
extern void hdmi_rx_setup(unsigned char fmt, unsigned char mode);  /* B1:CC30 */

/* source_scan's methods, tried in this order */
#define SRC_PROBE       0x01    /* f5e0_probe */
#define SRC_EQ_SWEEP    0x02    /* rx_eq_train */
#define SRC_DEFAULTS    0x04    /* rx_eq_defaults, then the 0xF5C0 verdict */

/* MEASURED ?C_INITSEG records 98 to 101 (0 based), 0x1E97..0x1E94: MS2131's four of this
 * module in order, values and layout (MS2131 0x1163..0x1160). */
static unsigned char xdata src_mask = SRC_EQ_SWEEP | SRC_DEFAULTS;  /* the enabled methods */
static unsigned char xdata source_sel = 0;      /* the method that brought the receiver up */
static unsigned char xdata rx_eq_fallback = 0;  /* the equaliser tap of the defaults */
static unsigned char xdata rx_phy_c2 = 0x20;    /* the 0xF5C2 value of the defaults */

void rx_eq_defaults(void);
void rx_reset_pulse(void);

extern void rx_reset_pulse(void);               /* 0xEBA0, 0xF5CF bit 7 set, delay, clear */

#define RX_EQ_TAPS  32                          /* RX_EQ_TAP[4:0] */

#define RX_EQ_TAP_MAX   0x1F    /* RX_EQ_TAP[4:0] */

/* Forward prototypes for address-order definitions */
unsigned char source_scan(void);
bit rx_eq_train(void);
void hdmi_rx_setup(unsigned char fmt, unsigned char mode);
void rx_eq_set(unsigned char tap);
bit reg_f5c0_bit0(void);
bit f5e0_probe(void);
void f5ed_f5cf_enable(bit on);

/* MEASURED B1:C087, 37 B. MS2131 rx_f5ed_usb_reenum.c:f5ed_f5cf_enable */
/* ---------------------------------------------------------------- MS2131 0xE242, 42 bytes
 * on: 0xF5ED bit 0 set, settle, 0xF5CF bit 5 cleared; off: the reverse, no settle.
 */
void f5ed_f5cf_enable(bit on)
{
    if (on) {
        regSetBits(0xF5ED, 0x01);
        delay_units(200);
        regClearBits(0xF5CF, 0x20);
    } else {
        regSetBits(0xF5CF, 0x20);
        regClearBits(0xF5ED, 0x01);
    }
}

/* MEASURED B1:C197, 106 B (b30s). MS2131 hdmi_rx_eq.c:source_scan, edited for S: opens with
 * the RX front-end power/gate sequence MS2131's hdmi_input_start ran before calling it
 * (UNIT_OFF bit 0 clear, 0xF014 = 0x33 -> 0xF003/0xF00B bit 6 -> 0xF014 = 0x23,
 * hdmi_rx_setup(0, 2), f5ed_f5cf_enable(1); work/analysis/96-the-registers-without-names.md).
 * Called from hdmi_input_start and win_pll2_rearm. */
/* ---- MS2131 0xCF8E. Tries the enabled methods in mask order and latches the first that brings
 * the receiver up; 1 on success. The probe and the sweep return in the carry and load the
 * defaults themselves when they fail. */
unsigned char source_scan(void)
{
    XBYTE[UNIT_OFF] &= ~0x01;                   /* UNIT_OFF bit 0 clear: power RX path */
    XBYTE[0xF014] = 0x33;                       /* pre-gate value (note 96) */
    XBYTE[0xF003] |= 0x40;                      /* RX gate/reset pair bit 6 */
    XBYTE[0xF00B] |= 0x40;
    XBYTE[0xF014] = 0x23;                       /* active-path value */
    hdmi_rx_setup(0, 2);
    f5ed_f5cf_enable(1);
    if ((src_mask & SRC_PROBE) && f5e0_probe()) {
        source_sel = SRC_PROBE;
        return 1;
    }
    if ((src_mask & SRC_EQ_SWEEP) && rx_eq_train()) {
        source_sel = SRC_EQ_SWEEP;
        return 1;
    }
    if (src_mask & SRC_DEFAULTS) {
        rx_eq_defaults();
        rx_f5c0_bit0_set();
        delay_units(RX_READY_WAIT);
        if (reg_f5c0_bit0()) {
            source_sel = SRC_DEFAULTS;
            return 1;
        }
    }
    return 0;
}

/* MEASURED B1:C786, 6 B. MS2131 rx_f5c0_ready.c:reg_f5c0_bit0 */
/* MS2131 0xF5C0 bit 0, in the carry: the equaliser sweep's per tap verdict. Both callers,
 * rx_eq_train (0x8D67) and source_scan (0xCFC7), set the bit (0xF072), wait 60 delay units
 * and branch on this with JNC. The firmware never clears the bit itself; what the hardware
 * reports in it is unknown, hence the register level name. */
bit reg_f5c0_bit0(void)
{
    return XBYTE[0xF5C0] & 0x01;
}

/* MEASURED B1:CC30, 114 B. MS2131 hdmi_rx_setup.c:_hdmi_rx_setup */
/* MS2131 0xAF79. Programs the receiver front end, 0xF507..0xF5EA (11-register-map.md, "HDMI RX"):
 * fmt into 0xF5EA[2:1], mode 3 into 0xF508[6:4], mode != 0 into 0xF507 bit 2, then fixed
 * values into 0xF5E5, 0xF510, 0xF513 and 0xF514. What each field and value selects is
 * unknown; no SDK has these registers. The MS2109 ROMs run the same sequence on FA00-FA1F and
 * F9A0-F9DF (note 96). The one caller, hdmi_input_start, passes (0, 2). */
void hdmi_rx_setup(unsigned char fmt, unsigned char mode)
{
    regModify(0xF5EA, 0x06, fmt << 1);
    XBYTE[0xF5E5] = 0x51;
    if (mode == 3)
        regModify(0xF508, 0x70, 0x10);
    else
        regClearBits(0xF508, 0x70);
    if (mode == 0)
        regClearBits(0xF507, 0x04);
    else
        regSetBits(0xF507, 0x04);
    regModify(0xF513, 0x3F, 0x32);
    regModify(0xF510, 0x07, 0x01);
    regModify(0xF513, 0x0F, 0x00);
    regSetBits(0xF510, 0x08);
    regClearBits(0xF514, 0x02);
}

/* MEASURED B1:CCA9, 21 B. MS2131 payload_size_rx_eq.c:_rx_eq_set */
/* MS2131 0xEC95. Set RX_EQ_TAP[4:0], clamped to the top tap. The clamp is dead for two of the
 * three callers, which mask to 0x1F themselves. */
void rx_eq_set(unsigned char tap)
{
    unsigned char t;

    t = (tap > RX_EQ_TAP_MAX) ? RX_EQ_TAP_MAX : tap;
    regModify(RX_EQ_TAP, RX_EQ_TAP_MAX, t);
}

/* MEASURED B1:CCBE, 182 B. MS2131 hdmi_rx_eq_train.c:rx_eq_train */
/* ---- MS2131 0x8D3C. Sweeps the 32 equaliser taps and settles on the middle of the longest run that
 * came up ready (0xF5C0 bit 0, reg_f5c0_bit0); with none, reloads the RX PHY defaults. The
 * sweep wraps: head_run counts the run that starts at tap 0, so a run still open at the top
 * tap joins it, and the chosen tap is taken modulo 32. source_scan's method 2 (0xCFA9),
 * returned in the carry. */
bit rx_eq_train(void)
{
    unsigned char xdata try_tap;        /* tap under test, then the chosen tap */
    unsigned char xdata best_start;     /* first tap of the longest ready run */
    unsigned char xdata head_run;       /* ready taps in the run that starts at 0 */
    unsigned char xdata best_run;       /* length of the longest ready run */
    unsigned char xdata run_start;      /* first tap of the run in progress */
    unsigned char xdata run_len;        /* length of the run in progress */
    bit in_run;

    in_run = 0;
    best_start = 0;
    head_run = 0;
    best_run = 0;
    run_start = 0;
    run_len = 0;

    for (try_tap = 0; try_tap < RX_EQ_TAPS; try_tap++) {
        rx_eq_set(try_tap);
        rx_reset_pulse();
        rx_f5c0_bit0_set();
        delay_units(RX_READY_WAIT);
        if (reg_f5c0_bit0()) {
            if (run_start == 0)
                head_run++;
            run_len++;
            in_run = 1;
        } else {
            if (run_len > best_run) {
                best_start = run_start;
                best_run = run_len;
            }
            run_start = try_tap + 1;
            run_len = 0;
            in_run = 0;
        }
    }

    if (in_run) {
        if (head_run + run_len > best_run) {
            best_start = run_start;
            best_run = run_len + head_run;
        }
    }

    if (best_run == 0) {
        rx_eq_defaults();
        rx_reset_pulse();
        return 0;
    }

    try_tap = (best_start + (best_run >> 1)) & (RX_EQ_TAPS - 1);
    rx_eq_set(try_tap);
    rx_reset_pulse();
    return 1;
}

/* MEASURED B1:CD74, 18 B. MS2131 hdmi_rx_eq.c:rx_reset_pulse */
/* ---- MS2131 0xEBA0. 0xF5CF bit 7 high for one delay unit. Run after every tap change (rx_eq_train)
 * and at the end of the defaults; that it resets the receiver is the name's reading, not
 * established. */
void rx_reset_pulse(void)
{
    regSetBits(0xF5CF, 0x80);
    delay_units(1);
    regClearBits(0xF5CF, 0x80);
}

/* MEASURED B1:CD86, 60 B. MS2131 hdmi_rx_eq.c:rx_eq_defaults */
/* ---- MS2131 0xCFD8, 64 + 8 bytes. The RX PHY defaults, what runs instead of a trained tap: clears
 * 0xF5E0 bits 6:4, loads 0xF5C2, sets the low nibbles of 0xF5C3, 0xF5D6 and 0xF5CF and the
 * high one of 0xF5D6, sets the fallback tap, then pulses 0xF5CF bit 7. No reference names
 * these 0xF5xx fields; the values are the image's. */
void rx_eq_defaults(void)
{
    regClearBits(0xF5E0, 0x70);
    XBYTE[0xF5C2] = rx_phy_c2;
    regModify(0xF5C3, 0x0F, 0);
    regModify(0xF5D6, 0x0F, 3);
    regModify(0xF5D6, 0xF0, 0);
    regModify(0xF5CF, 0x0F, 2);
    rx_eq_set(rx_eq_fallback);
    rx_reset_pulse();
}

/* MEASURED B1:CDC9, 31 B. MS2131 rx_f5e0_probe.c:f5e0_probe */
/* source_scan's method 1 (0xCF95): 0x80 then 0x81 into 0xF5E0, wait, 0, and success when the
 * low two bits read back set; on failure the RX PHY defaults (rx_eq_defaults) go back in. The
 * register map has only this sequence for 0xF5E0 (11-register-map.md); what the bits mean is
 * unknown. The bit return is C51's carry, the SETB C and CLR C before the two RETs. */
bit f5e0_probe(void)
{
    XBYTE[0xF5E0] = 0x80;
    XBYTE[0xF5E0] = 0x81;
    spin2(10);
    XBYTE[0xF5E0] = 0x00;
    if ((XBYTE[0xF5E0] & 0x03) == 0x03)
        return 1;
    rx_eq_defaults();
    return 0;
}
