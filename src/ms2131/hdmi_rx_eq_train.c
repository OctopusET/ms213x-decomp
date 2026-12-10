/* MS2131 firmware, matching reconstruction: HDMI RX equaliser training.
 *
 * THE MODULE hdmi_rx_eq_train.c of the round 113 partition (work/plan/r113/partition.tsv):
 *
 *     0x8D3C  rx_eq_train   204
 *
 * A module of its own by the round 113 map; round 108 put it with its only caller in
 * M_hdmi_rx_eq. No rule decides.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(9,SPEED), no REGFILE.
 * MEASURED: round 117: 8, 9, SIZE, OMF2 and LARGE build the same 204 bytes; the row's set is
 * kept.
 *
 * DATA: the six counters are XDATA locals, main's overlay tree at 0x1AA9..0x1AAE
 * (work/analysis/91), in declaration order. The layout is load bearing: the five zero stores
 * fold into one INC DPTR chain only while the objects are adjacent and ascending, and 0x8DC6
 * and 0x8DD3 walk head_run to best_run to run_start with INC DPTR. in_run is bit 0x01 of the
 * bit overlay group. A struct of the six builds the chain but loses a common load, two bytes
 * long at 0x8D98 (round 3). head_run + run_len is int arithmetic, which is the 16 bit signed
 * compare at 0x8DC9.
 */
#include "ms213x.h"
#include "video.h"

extern void rx_reset_pulse(void);               /* 0xEBA0, 0xF5CF bit 7 set, delay, clear */

#define RX_EQ_TAPS  32                          /* RX_EQ_TAP[4:0] */

/* ---- 0x8D3C. Sweeps the 32 equaliser taps and settles on the middle of the longest run that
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
