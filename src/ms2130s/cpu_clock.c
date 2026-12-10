/* GUESS: the MS2130S object cpu_clock.c, common (work/link/b30s/groups.txt). Holds only
 * delay_units (C:31ED) and spin2 (C:31DE) in definition order, copied from
 * src/ms2131s/cpu_clock.c (src/ms2130s/origin.tsv; MS2130S has no external audio codec). */
#include <absacc.h>
#include <intrins.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"

#define DELAY_PER_SPIN    250       /* four of these per spin2 count */

/* MEASURED cpu_mhz is DATA 0x1C in b30s (defined in pixel_clock_pll.c, 24 MHz on bench
 * b30s; work/link/b30s/groups.txt, work/analysis/97-the-s-parts-first-map.md s6). */
extern unsigned char data cpu_mhz;              /* pixel_clock_pll.c, D:0x1C */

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

/* Retained unused macro and externs from the src/ms2131s/cpu_clock.c copy; MS2130S has
 * no external I2C audio codec and omits codec_write / codec_read / codec_volume_ramp. */
#define CODEC_I2C_ADDR  0x34

extern unsigned char i2c_write_reg(unsigned char dev, unsigned char reg, unsigned char val);
extern unsigned char i2c_read_reg(unsigned char dev, unsigned char reg);
