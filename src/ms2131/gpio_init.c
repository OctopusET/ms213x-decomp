/* MS2131 firmware, matching reconstruction: the boot clock and the GPIO port set up.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/2a46.c#ED76, work/analysis/88). One
 * function:
 *
 *   0xED76  gpio_init  19 bytes
 *
 * cpu_clock_set(XTAL_MHZ) (0xDA02, cpu_clock.c) runs the CPU from the 24 MHz crystal, PLL
 * skipped, and starts both timers; then GPIO 0 is driven high as an output, GPIO 1 gets its
 * 0xB1 bit, and GPIO 1, 6 and 7 become inputs. SFR 0xA0 is the GPIO state port, 0xB0 the
 * direction port (1 = input) and 0xB1 a per pin register written with the direction, the
 * pull-up enable by work/analysis/regmap.md 9's reading, unmeasured (note 93 2.1). The one
 * caller is main (0x5506). What the pins are wired to is not established.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE, kept from the row's history; none is
 * load bearing (OPTIMIZE(0), (7), LARGE OPTIMIZE(9) and SIZE build the same 19 bytes).
 *
 * MS2131_LIB2027 (lib 0xEE6D, 22 bytes): GPIO 0 is the plug detect input (usb_app.c's
 * gpio0_plug_poll) and GPIO 7 the output driven high, the pin stream_state_sync drives.
 */
#include "ms213x.h"

sfr P2      = 0xA0;
sfr P3      = 0xB0;
sfr P3_CFG  = 0xB1;    /* pull-up enable by regmap.md 9, unmeasured */

sbit gpio0_out = P2 ^ 0;
sbit gpio7_out = P2 ^ 7;
sbit gpio0_dir = P3 ^ 0;
sbit gpio1_dir = P3 ^ 1;
sbit gpio6_dir = P3 ^ 6;
sbit gpio7_dir = P3 ^ 7;

#define GPIO0   0x01
#define GPIO1   0x02

extern void cpu_clock_set(unsigned char mhz);   /* 0xDA02 */

/* 0xED76. The boot clock, then the GPIO pins main relies on. */
#ifdef MS2131_LIB2027
/* lib: GPIO 0 an input without its 0xB1 bit, GPIO 7 an output driven high */
void gpio_init(void)
{
    cpu_clock_set(XTAL_MHZ);
    P3_CFG &= ~GPIO0;
    gpio0_dir = 1;
    gpio7_out = 1;
    gpio7_dir = 0;
    P3_CFG |= GPIO1;
    gpio1_dir = 1;
    gpio6_dir = 1;
}
#else
/* Non-lib build: GPIO 0 is driven high as an output and GPIO 7 stays an input. */
void gpio_init(void)
{
    cpu_clock_set(XTAL_MHZ);
    gpio0_out = 1;
    gpio0_dir = 0;
    P3_CFG |= GPIO1;
    gpio1_dir = 1;
    gpio6_dir = 1;
    gpio7_dir = 1;
}
#endif
