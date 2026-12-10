/* MS2131 firmware, matching reconstruction: the HDMI RX equaliser bring up, trained or at the
 * PHY defaults, and the 0xF5CF bit 7 pulse.
 *
 * THE MODULE M_hdmi_rx_eq of the round 113 partition (work/plan/r113/partition.tsv) with
 * 0xEBA0 added (round 117 group C; applied round 118):
 *
 *     0xCF8E  source_scan       74
 *     0xCFD8  rx_eq_defaults    64
 *     0xD018  L?0009             8   its lifted tail, MOV R5,#0x0F / MOV R6,#0xF5 / LCALL
 *                                    regModify / RET, called from 0xCFED and 0xCFF4
 *     0xEBA0  rx_reset_pulse    23
 *
 * WHY 0xEBA0 IS HERE.
 * MEASURED: without it C51 does not cut 0xD018, and 0xCFD8 builds 72 bytes with the tail
 * inline, at OPTIMIZE 9 to 11, SPEED and SIZE, SMALL and LARGE, OMF2, V9.56 and V9.60.7.0
 * (round 117 group C).
 *
 * DATA: the four statics are this module's XDATA segment, X24 0x1160..0x1163 (work/analysis/
 * 91). Their ?C_INITSEG records, 80..83, equal the image's 16 bytes at 0x2EDD but for the
 * four address fixups.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(9,SPEED), no REGFILE. 9 is load bearing: at 8 no tail is
 * cut. LARGE, SIZE and OMF2 build the same.
 *
 * LAYOUT BOUND NAMES: C51 lays a module's variables out by the sum of the name's characters
 * mod 127 (work/analysis/91). rx_phy_c2 (21), rx_eq_fallback (57), source_sel (60) and
 * src_mask (89) give the image's +0..+3.
 */
#include <absacc.h>
#include "ms213x.h"
#include "video.h"

extern bit  f5e0_probe(void);                   /* 0xE856 */
extern bit  rx_eq_train(void);                  /* 0x8D3C */

/* source_scan's methods, tried in this order */
#define SRC_PROBE       0x01    /* f5e0_probe */
#define SRC_EQ_SWEEP    0x02    /* rx_eq_train */
#define SRC_DEFAULTS    0x04    /* rx_eq_defaults, then the 0xF5C0 verdict */

static unsigned char xdata src_mask = SRC_EQ_SWEEP | SRC_DEFAULTS;  /* the enabled methods */
static unsigned char xdata source_sel = 0;      /* the method that brought the receiver up */
static unsigned char xdata rx_eq_fallback = 0;  /* the equaliser tap of the defaults */
static unsigned char xdata rx_phy_c2 = 0x20;    /* the 0xF5C2 value of the defaults */

void rx_eq_defaults(void);
void rx_reset_pulse(void);

/* ---- 0xCF8E. Tries the enabled methods in mask order and latches the first that brings the
 * receiver up; 1 on success. One caller, hdmi_input_start (0x7E4A). The probe and the sweep
 * return in the carry and load the defaults themselves when they fail. */
unsigned char source_scan(void)
{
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

/* ---- 0xCFD8, 64 + 8 bytes. The RX PHY defaults, what runs instead of a trained tap: clears
 * 0xF5E0 bits 6:4, loads 0xF5C2, sets the low nibbles of 0xF5C3, 0xF5D6 and 0xF5CF and the
 * high one of 0xF5D6, sets the fallback tap, then pulses 0xF5CF bit 7. 0xF5C0..0xF5FF maps to
 * MS2109 0xF9A0..0xF9DF at -0x3E0 (work/analysis/96-the-registers-without-names.md); field
 * meanings are unknown and the values are the image's. */
void rx_eq_defaults(void)
{
    regClearBits(0xF5E0, 0x70);     /* 0xF5E0[6:4] = 0 (MS2109 0xF9C0) */
    XBYTE[0xF5C2] = rx_phy_c2;      /* 0x20 (MS2109 0xF9A2; idle dump reads 0x30 on MS213x) */
    regModify(0xF5C3, 0x0F, 0);     /* [3:0] = 0, power-on value */
    regModify(0xF5D6, 0x0F, 3);     /* [7:0] = 0x03, power-on value (MS2109 0xF9B6) */
    regModify(0xF5D6, 0xF0, 0);
    regModify(0xF5CF, 0x0F, 2);     /* [3:0] = 2 (MS2109 0xF9AF; bit 5 driven by f5ed_f5cf_enable) */
    rx_eq_set(rx_eq_fallback);
    rx_reset_pulse();
}

/* ---- 0xEBA0. 0xF5CF bit 7 high for one delay unit (MS2109 0xF9AF bit 7, note 96). Run after
 * every tap change (rx_eq_train) and at the end of the defaults; that it resets the receiver
 * is the name's reading, not established. */
void rx_reset_pulse(void)
{
    regSetBits(0xF5CF, 0x80);
    delay_units(1);
    regClearBits(0xF5CF, 0x80);
}
