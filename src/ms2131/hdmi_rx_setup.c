/* MS2131 firmware, matching reconstruction: the HDMI receiver front end set up for a format
 * and a mode.
 *
 * ONE VENDOR MODULE (round 108 partition, hdmi_rx_edid_ram.c, work/analysis/88):
 *
 *   0xAF79  hdmi_rx_setup  116 bytes
 *   0xAFED  L?0006           8 bytes, the argument setup of the two regModify(0xF513, ...)
 *
 * C51 puts the lifted block right after the function, where the image has it; the label
 * number is an allocation counter.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED), no REGFILE.
 *   LARGE  mode is read after calls, so it stays in its parameter slot, XDATA 0x1AA9
 *          (work/analysis/91). SMALL builds 117 bytes, COMPACT 121.
 *   9      the level at which C51 lifts the block; at 8 the function misses.
 *
 * WRITTEN UNNATURALLY: the second test is `mode == 0` with the clear first; the image jumps
 * over the clear with JNZ.
 * MEASURED: `mode != 0` with the set first misses.
 */
#include <absacc.h>
#include "ms213x.h"

/* DATA 0x46-0x47, read by no code in any image. A 2 byte segment linked before HDMI_INPUT;
 * this owner is CHOSEN (work/analysis/91). */
unsigned char data rx_setup_pad0, rx_setup_pad1;

/* 0xAF79. Programs the receiver front end, 0xF507..0xF5EA (work/analysis/11-register-map.md,
 * work/analysis/96-the-registers-without-names.md): fmt into 0xF5EA[2:1], mode 3 into
 * 0xF508[6:4], mode != 0 into 0xF507 bit 2, then fixed values into 0xF5E5, 0xF510, 0xF513
 * and 0xF514. What each field and value selects is unknown; no SDK has these registers.
 * The MS2109 ROMs run the same sequence on FA00-FA1F (-0x500) and F9A0-F9DF (-0x3E0).
 * The one caller, hdmi_input_start, passes (0, 2). */
void hdmi_rx_setup(unsigned char fmt, unsigned char mode)
{
    regModify(0xF5EA, 0x06, fmt << 1);      /* MS2109 F9CA: [2:1]=fmt (always 0); idle 0xA0 */
    XBYTE[0xF5E5] = 0x51;                   /* MS2109 F9C5: nibbles (5,1), idle 0x51; unknown */
    if (mode == 3)                          /* MS2109 FA08: [6:4]=1 for mode 3 (unused here) */
        regModify(0xF508, 0x70, 0x10);
    else
        regClearBits(0xF508, 0x70);         /* idle 0x00 on all parts */
    if (mode == 0)                          /* MS2109 FA07: bit 2 set when mode != 0; idle 0x04 */
        regClearBits(0xF507, 0x04);
    else
        regSetBits(0xF507, 0x04);
    regModify(0xF513, 0x3F, 0x32);          /* MS2109 FA13: [5:4]=3, [3:0]=2 (then 0 below) */
    regModify(0xF510, 0x07, 0x01);          /* MS2109 FA10: [2:0]=1 */
    regModify(0xF513, 0x0F, 0x00);          /* MS213x-only clear of [3:0]; net 0x30 vs 0x32 */
    regSetBits(0xF510, 0x08);               /* MS2109 D7 FA10.3; idle 0x19 (bit 4 reset 1) */
    regClearBits(0xF514, 0x02);             /* MS2109 FA14.1 clear; never set, meaning unknown */
}
