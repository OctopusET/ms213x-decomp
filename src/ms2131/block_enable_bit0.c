/* MS2131 firmware, matching reconstruction: bit 0 of four hardware block base registers.
 *
 * ONE VENDOR MODULE (round 108 partition, block_enable_bit0.c, work/analysis/88). Four
 * functions, each a regSetBits(base, 0x01) tail jump:
 *
 *   0xF060  f600_bit0_set      9   0xF600, scaler geometry
 *   0xF069  rx_f500_bit0_set   9   0xF500, HDMI RX
 *   0xF072  rx_f5c0_bit0_set   9   0xF5C0, HDMI RX, beside RX_EQ_TAP
 *   0xF07B  f620_bit0_set      9   0xF620, the output timing register file
 *
 * Blocks from work/analysis/11-register-map.md. The image writes nothing to these four
 * registers but "set bit 0", and housekeeping_pass's plain store of 1 to 0xF620. 0xF620 and
 * 0xF5C0 are read back after the set, so bit 0 is hardware cleared or hardware reported
 * there; what any of the four starts is unknown, and the names stay at register level until a
 * live read settles it. The four are one module by the map only; their segments are
 * consecutive in the run of 9 byte segments.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE. OPTIMIZE(8) folds the call into the
 * LJMP (at 7 each is 10 bytes); 9 and LARGE build the same.
 *
 * THE NAMES. rx_ is right for 0xF500 and 0xF5C0 only. The callers declare these names and
 * the oracle proves a call operand by the callee's manifest name, so a rename goes with
 * the callers.
 */
#include "ms213x.h"

#define SCALER_BLOCK    0xF600  /* scaler geometry, 0xF600-0xF61F */
#define RX_BLOCK        0xF500  /* HDMI RX, 0xF500-0xF5FF */
#define RX_EQ_BLOCK     0xF5C0  /* RX_EQ_TAP is 0xF5C1 */
#define OTG_BLOCK       0xF620  /* the output timing register file, 0xF620-0xF659 */

/* 0xF060, scaler_window_apply (hdmi_input.c) after it programs the scaler size and ratios,
 * with f620_bit0_set next. */
void f600_bit0_set(void)    { regSetBits(SCALER_BLOCK, 0x01); }

/* 0xF069, video_restart (hdmi_input.c) and the cycle output_recycle_twice runs twice. */
void rx_f500_bit0_set(void) { regSetBits(RX_BLOCK, 0x01); }

/* 0xF072, rx_eq_train and source_scan before they wait RX_READY_WAIT and read the bit
 * back (reg_f5c0_bit0) as the tap's verdict; the veneer stream_kick (0xF10B) jumps here. */
void rx_f5c0_bit0_set(void) { regSetBits(RX_EQ_BLOCK, 0x01); }

/* 0xF07B, scaler_window_apply's tail jump. housekeeping_pass tests the bit before it writes
 * 1 again, which only means something if the hardware clears it. */
void f620_bit0_set(void)    { regSetBits(OTG_BLOCK, 0x01); }
