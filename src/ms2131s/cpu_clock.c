/* GUESS: the S object cpu_clock.c, common (work/link/b31s/groups.txt). Members in definition
 * order; of them only those b31s-cal places EXACT, WEAK or RELOC (work/decomp/b31s/cal.tsv),
 * copied from src/ms2131 (cpu_clock.c). */
#include <absacc.h>
#include <intrins.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"

#define DELAY_PER_SPIN    250       /* four of these per spin2 count */

/* MEASURED cpu_mhz is DATA 0x43 (work/link/b31s/00-place.tsv binds d:cpu_mhz=0043 in six rows). */
/* GUESS two unused DATA bytes at 0x44..0x45 so ?DT?CPU_CLOCK is 3 B (0x43..0x45), tying
 * ?DT?RAM_1C82 (0x40..0x42) in input order (work/analysis/91). */
/* INFERRED layout name: unk_d44 sums to 125 mod 127, after cpu_mhz (123). */
#ifndef MS2131S_ZNXC006
unsigned char data cpu_mhz;
unsigned char data unk_d44[2];
#else
extern unsigned char data cpu_mhz;
#endif

/* MEASURED C:3350, 15 B. MS2131 cpu_clock.c:_delay_units */
/* MS2131 0xEC03. Busy wait: n times cpu_mhz / 12, rounded, turns of a two NOP loop. What a unit is
 * in time is not measured; spin2's callers treat 1000 of them as a millisecond. */
void delay_units(unsigned char n)
{
    unsigned int t = ((unsigned int)(cpu_mhz + 6) / 12) * n;    /* cpu_mhz / 12, rounded */

    do {
        _nop_();
        _nop_();
        t--;
    } while (t);
}

/* MEASURED C:3330, 21 B. MS2131 cpu_clock.c:_spin2 */
/* MS2131 0xF000. n times 1000 delay units. Its callers use n as milliseconds (hdmi_input.c's frame
 * waits), which delay_units does not establish. */
void spin2(unsigned char n)
{
    do {
        delay_units(DELAY_PER_SPIN);
        delay_units(DELAY_PER_SPIN);
        delay_units(DELAY_PER_SPIN);
        delay_units(DELAY_PER_SPIN);
    } while (--n);
}

/* ---- The external CJC8988 audio codec at 8-bit I2C address 0x34 (S only, written from
 * the image; work/analysis/26-s-hardware.md section 6, work/analysis/92-where-the-microphone-goes.md
 * section 6). */
/* GUESS the function names codec_write, codec_read and codec_volume_ramp, and this object for
 * them (members.tsv's, by their call of spin2). */
#define CODEC_I2C_ADDR  0x34

extern unsigned char i2c_write_reg(unsigned char dev, unsigned char reg, unsigned char val);
extern unsigned char i2c_read_reg(unsigned char dev, unsigned char reg);

/* MEASURED C:33D2, 16 B. New: i2c_write_reg(0x34, reg, val) through slot 54, then MOV R7,#0. */
unsigned char codec_write(unsigned char reg, unsigned char val)
{
    i2c_write_reg(CODEC_I2C_ADDR, reg, val);
    return 0;
}

/* MEASURED C:37F0, 7 B. New: MOV R5,AR7, MOV R7,#34H, LJMP C:024D (slot 53, i2c_read_reg). */
unsigned char codec_read(unsigned char reg)
{
    return i2c_read_reg(CODEC_I2C_ADDR, reg);
}

/* MEASURED C:338E, 68 B. New: reads CJC8988 DAC volume register 0x14, then steps L/R DAC
 * volume registers 0x15 and 0x17 together from that value to target, one spin2(1) per step,
 * up or down; the index is a signed int at X:1B8F (XRL A,#80H in block C:33F9). Called by
 * main.c:codec_init with 0xE8 (-11.5 dB, b31s) or 0xE0 (z6). */
void codec_volume_ramp(unsigned char target)
{
    int i;
    unsigned char cur;

    cur = codec_read(0x14);             /* current DAC volume seed */
    if (target > cur) {
        for (i = cur; i <= target; i++) {
            codec_write(0x15, i);       /* L DAC volume + update */
            codec_write(0x17, i);       /* R DAC volume + update */
            spin2(1);
        }
    } else {
        for (i = cur; i >= target; i--) {
            codec_write(0x15, i);
            codec_write(0x17, i);
            spin2(1);
        }
    }
}
