/* MS2131 firmware, matching reconstruction: a receiver restart sequence, run twice.
 *
 * THE MODULE M_C631 of the round 113 partition (work/plan/r113/partition.tsv), one function
 * and the run C51 lifts out of it:
 *
 *     0xC631  output_recycle_twice   10   MOV DPTR,#0xF003, the run twice, RET
 *     0xC63B  L?0002                 76   one pass, lifted; called from 0xC634 and 0xC637
 *
 * One pass repeats the system control writes hdmi_input_start makes around its receiver
 * bring up: 0xF003 and 0xF00B bit 6 set, 0xF014 = 0x23, f5ed_f5cf_enable(1), later 0xF014 =
 * 0x32 with 0xF015 bit 0 and f5ed_f5cf_enable(0); here with the RX block start
 * (rx_f500_bit0_set), stream_kick and a settle in between, and the two bit 6 gates closed
 * again. The one caller is hdmi_input_start at 0x7E82. What 0xF003, 0xF00B, 0xF014 and 0xF015
 * control is unknown (11-register-map.md: system control, F014 write only, 0x23, 0x32, 0x33).
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(9,SPEED), no REGFILE, both rows.
 * MEASURED: round 117:
 *   9     load bearing: C51 lifts the run only from 9 (work/analysis/57); at 8 the function
 *         is 154 bytes and there is no label.
 *   SIZE, OMF2 and LARGE build the same 86 bytes.
 *
 * The pass is written out twice, not looped: a loop would emit a counter and lift nothing.
 * The MOV DPTR,#0xF003 in front of the first call is there because the run ends with DPTR
 * back on 0xF003 and C51 tracks that.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "video.h"
#include "usb.h"

/* DATA 0x4A, read by no code in any image. A 1 byte segment linked before MAIN, and only
 * this module is; CHOSEN (work/analysis/91). */
unsigned char data recycle_pad;

#define SETTLE_UNITS  5     /* delay_units before the state is switched off */
#define UNIT_OFF_0    0x01  /* UNIT_OFF bit 0: set at stream stop, cleared at start */

/* 0xC631, 10 + 76 bytes. The pass twice; see the header and
 * work/analysis/96-the-registers-without-names.md for 0xF003/0xF00B/0xF014. */
void output_recycle_twice(void)
{
    XBYTE[0xF003] |= 0x40;      /* bit 6 set just before 0xF00B.6, cleared after it (note 96) */
    XBYTE[0xF00B] |= 0x40;
    f5ed_f5cf_enable(1);
    XBYTE[0xF014] = 0x23;       /* write-only, 0x23 paired with UNIT_OFF.0 clear (path up) */
    XBYTE[UNIT_OFF] &= ~UNIT_OFF_0;
    rx_f500_bit0_set();
    XBYTE[0xF00B] &= ~0x20;     /* bit 5 cleared alone ahead of stream_kick, as video_path_stop */
    stream_kick();
    XBYTE[0xF014] = 0x32;       /* write-only, 0x32 paired with UNIT_OFF.0 set (path idle) */
    XBYTE[UNIT_OFF] |= UNIT_OFF_0;
    delay_units(SETTLE_UNITS);
    f5ed_f5cf_enable(0);
    XBYTE[0xF00B] &= ~0x40;     /* reverse order of bring-up: 0xF00B.6 cleared before 0xF003.6 */
    XBYTE[0xF003] &= ~0x40;

    /* the same pass again */
    XBYTE[0xF003] |= 0x40;
    XBYTE[0xF00B] |= 0x40;
    f5ed_f5cf_enable(1);
    XBYTE[0xF014] = 0x23;       /* as above */
    XBYTE[UNIT_OFF] &= ~UNIT_OFF_0;
    rx_f500_bit0_set();
    XBYTE[0xF00B] &= ~0x20;     /* as above */
    stream_kick();
    XBYTE[0xF014] = 0x32;       /* as above */
    XBYTE[UNIT_OFF] |= UNIT_OFF_0;
    delay_units(SETTLE_UNITS);
    f5ed_f5cf_enable(0);
    XBYTE[0xF00B] &= ~0x40;
    XBYTE[0xF003] &= ~0x40;
}
