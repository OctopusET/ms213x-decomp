/* MS2131 firmware, matching reconstruction: the CPU clock, the two timers derived from it and
 * the calibrated busy waits.
 *
 * THE VENDOR'S MODULE M_tick_timer, round 108 option A (work/analysis/88-the-partition-map.md,
 * work/plan/r108/result.json refutations[1]): the map's M_tick_timer, M_util_delay and
 * 0xEC12/0xEC19 are one module. Everything here reads the CPU clock in MHz, cpu_mhz, which
 * cpu_clock_set stores. Hardware refs: work/analysis/14-chip-differences.md (CPU_CLK_SEL),
 * work/analysis/16-firmware-plan.md 4.3 and work/analysis/96-the-registers-without-names.md
 * (MS2109 F002-F006 -> MS2131 F051-F055 timer block map).
 *
 *     0xDA02  cpu_clock_set        55   store the clock, program the PLL, restart both timers
 *     0xDE40  timer0_start         47   the XDATA timer 0 block's reload, from cpu_mhz
 *     0xC47B  timer1_start         88   timer 1, a 32 bit reload of one second at cpu_mhz
 *     0xEBFC  L?0026                7   entry code of delay_units, 22 byte segment
 *     0xEC03  delay_units          15
 *     0xEC12  L?0027                7   entry code of delay_units_copy, 22 byte segment
 *     0xEC19  delay_units_copy     15
 *     0xF000  spin2                11   delay_units(250) four times per count
 *     0xE3BA  Com, 41 bytes, both entries at their offsets, deficit 0:
 *             +00 0xE3BA  17  load the reload, then ?C?ULSHR; its sites are the >>8 and
 *                             >>16 of timer1_start, R0 set by the caller
 *             +11 0xE3CB  24  (cpu_mhz + 6) / 12 * n, the loop count of both delays
 *
 * 0xEBFC and 0xEC12 are C51's FUNCTION L?0026 and L?0027 records, the entry code printed
 * with no END ahead of the function it falls into; tools/c51match addresses such a record by
 * its name and compares the inventory's 7 bytes, both call operands resolved (7 of 7). The
 * numbers are allocation counters: any code change here renumbers them.
 *
 * WHY ONE MODULE. 0xE3BA+41 is one segment (it sits inside the 41 byte tie run 0xE368 ..
 * 0xE45E) holding lifted runs only. 0xE3BA is cut from two sites in 0xC47B and 0xE3CB from
 * one site in each delay, so 0xC47B, 0xEC03 and 0xEC19 were compiled together. 0xEBFC and
 * 0xEC12 are C51's OPTIMIZE(8) common entry code, MOV R7,#0FAH / LCALL f / MOV R7,#0FAH laid
 * in front of f, which C51 builds only for calls in the same unit: 0xF000 for 0xEC03.
 * MS2130-CLEAN-FIRMWARE carries the same module (0xC459 Com, 0xCC4D and 0xCC63 entry code)
 * and so does ms2130_code.bin (0xC32D, 0xCAE5 and 0xCAFB), both again apart from the I2C
 * driver's Com segment.
 *
 * WHY NOT ONE MODULE WITH THE I2C DRIVER. The I2C driver calls 0xEC19, but its lifted runs
 * are a second segment, 0xD35B+65, and C51 cuts one Com function per unit.
 * MEASURED: this file and i2c_bitbang.c compiled as one unit give ONE Com function, 155
 * bytes, with the runs of both mixed in it, found nowhere in the image. The image has the
 * two segments 0x105F bytes apart, MS2130-CLEAN-FIRMWARE 0x1543 (0xAF16, 0xC459) and
 * ms2130_code.bin 0x14B9 (0xAE74, 0xC32D).
 * 0xDA02 and 0xDE40 are members by the map only: they cut no run and move none, compiled
 * here or not.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED), no REGFILE, for every row.
 * MEASURED: on this file:
 *   LARGE    timer1_start keeps its reload in the XDATA overlay (0x1AA6), the address
 *            0xE3BA loads. SMALL and COMPACT miss 0xC47B and cut no 0xE3BA.
 *   9        cuts 0xE3BA and 0xE3CB; OPTIMIZE(8) cuts neither, and 0xC47B, 0xEC03 and
 *            0xEC19 overrun.
 *   SPEED    (9,SIZE) cuts a 30 byte segment and misses 0xC47B. 10, 11, OMF2 and
 *            C51VER(956) build the same 41 bytes and every row.
 *
 * REMOVED BY THE LINKER: spin2_copy. Nothing in the image calls 0xEC12, and C51 lays that
 * entry code down only when the unit holds two calls delay_units_copy(250) /
 * delay_units_copy(250) in a row, twice.
 * MEASURED: one pair, one call, or two single-call sites give no 0xEC12 entry code. spin2
 * at 0xF000 is exactly that for delay_units. So the vendor module held such calls in a
 * function REMOVEUNUSED dropped. That it is spin2's twin is chosen.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY.
 *   The delay loop's two _nop_() are the loop body at 0xEC06; without them it is 2 short.
 *   The timer 1 reload is 0xFFFFFFFF - n, not ~n: ~ calls ?C?LNOT, the image subtracts.
 *   timer0_start writes its reload as two bytes, low first; an int store is high first.
 *   _pll_power_on and _pll_set_freq keep the leading underscore of the names their rows
 *       carry today, so the oracle resolves the two calls.
 *   (unsigned int)cpu_mhz * 100u: without the cast C51 folds the multiply to MUL AB; the
 *       image calls ?C?IMUL with both operands widened.
 */
#include <intrins.h>
#include <absacc.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"

sfr TCON = 0x88;
sfr IE   = 0xA8;
sbit TR0 = TCON ^ 4;
sbit TR1 = TCON ^ 6;
sbit ET0 = IE ^ 1;
sbit ET1 = IE ^ 3;

/* timer 1 reload, 32 bits, low byte first */
sfr T1_BC = 0xBC;
sfr T1_BD = 0xBD;
sfr T1_BE = 0xBE;
sfr T1_BF = 0xBF;

#define PLL_SLOT_CPU      0
#define CPU_CLK_FROM_PLL  0x01      /* CPU_CLK_SEL bit 0 */
#define HZ_PER_MHZ        1000000UL
#define DELAY_PER_SPIN    250       /* four of these per spin2 count */

void timer0_start(void);
void timer1_start(void);

/* 0xDA02. Run the CPU at mhz. Off the crystal, PLL slot 0 is brought up at mhz in 10 kHz
 * units and the CPU switched over to it; four NOPs let the switch settle. Then both timers
 * are reloaded for the new clock. Its one caller, gpio_init, passes XTAL_MHZ, so the PLL
 * branch never runs in this image. */
void cpu_clock_set(unsigned char mhz)
{
    cpu_mhz = mhz;
    if (cpu_mhz != XTAL_MHZ) {
        _pll_power_on(PLL_SLOT_CPU);
        _pll_set_freq(PLL_SLOT_CPU, (unsigned int)cpu_mhz * 100u);   /* 10 kHz units */
        pll_wait_lock(PLL_SLOT_CPU);
        XBYTE[CPU_CLK_SEL] |= CPU_CLK_FROM_PLL;
        _nop_();
        _nop_();
        _nop_();
        _nop_();
    }
    timer0_start();
    timer1_start();
}

/* 0xDE40. Load the XDATA timer 0 block's reload and restart it, then enable timer 0 and its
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

/* 0xC47B. Timer 1 counts up from the reload, so cpu_mhz * HZ_PER_MHZ counts are one second if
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

/* 0xEC03. Busy wait: n times cpu_mhz / 12, rounded, turns of a two NOP loop. What a unit is
 * in time is unmeasured; spin2's callers treat 1000 of them as a millisecond. */
void delay_units(unsigned char n)
{
    unsigned int t = ((unsigned int)(cpu_mhz + 6) / 12) * n;    /* cpu_mhz / 12, rounded */

    do {
        _nop_();
        _nop_();
        t--;
    } while (t);
}

/* 0xEC19. The same wait, a second function: the I2C driver's clock edges use this one. */
void delay_units_copy(unsigned char n)
{
    unsigned int t = ((unsigned int)(cpu_mhz + 6) / 12) * n;    /* cpu_mhz / 12, rounded */

    do {
        _nop_();
        _nop_();
        t--;
    } while (t);
}

/* 0xF000. n times 1000 delay units. Its callers use n as milliseconds (hdmi_input.c's frame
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

/* REMOVED BY THE LINKER: spin2 on the second delay. Its two call pairs are the only reason
 * for the entry code 0xEC12 in front of 0xEC19, which nothing in the image calls. Evidenced:
 * two delay_units_copy(250) pairs in this unit. Chosen: the name, and the rest of the body,
 * which is spin2's. */
void spin2_copy(unsigned char n)
{
    do {
        delay_units_copy(DELAY_PER_SPIN);
        delay_units_copy(DELAY_PER_SPIN);
        delay_units_copy(DELAY_PER_SPIN);
        delay_units_copy(DELAY_PER_SPIN);
    } while (--n);
}
