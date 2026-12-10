/* MS2131 firmware, matching reconstruction: the wait for the fractional-N generator.
 *
 *   0xE012  pixclk_wait_ready  44 bytes (round 96 job b2, round 103)
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 *
 * RAM. retries and poll_val are xdata locals, the frame 0x1AA9-0x1AAA in the XDATA overlay
 * group (work/analysis/tables/rammap, X34).
 *
 * WRITTEN UNNATURALLY, AND WHY; it is the only reason the row closes. The sampled byte at
 * 0x1AAA is written through poll_val and read back through link_sts, a second object at
 * poll_val's frame address. C51 tracks DPTR by object: two returns of the object just
 * stored fold to three inline bytes and never share, while two returns of another object
 * emit the same four instructions, which C51 shares, and the CJNE A,#07H test survives (an
 * if whose body is only a jump becomes XRL A,#07H / JZ). link_sts sits inside
 * _XDATA_GROUP_, so the link pins the group (work/link/anchors.txt, LX51 L30). Do not carry
 * the split into any port.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"

#define FRACPLL_READY   7
#define READY_POLLS     100

/* poll_val's frame byte under a second name */
#ifdef MS2131_LIB2027
static volatile unsigned char xdata link_sts _at_ 0x1985;  /* lib: the group starts 0x194B */
#else
static volatile unsigned char xdata link_sts _at_ 0x1AAA;
#endif

static volatile unsigned char xdata fracpll_status _at_ FRACPLL_STATUS;

/* 0xE012. After pixel_pll_program, polls FRACPLL_STATUS[2:0] until all three bits are set,
 * at most READY_POLLS times ten delay units apart, and returns the last sample. Callers
 * ignore the result. */
unsigned char pixclk_wait_ready(void)
{
    unsigned char xdata retries;
    volatile unsigned char xdata poll_val;

    retries = 0;
    do {
        poll_val = fracpll_status & FRACPLL_READY;
        if (poll_val == FRACPLL_READY)
            return link_sts;
        delay_units(10);
        retries++;
    } while (retries < READY_POLLS);
    return link_sts;
}
