/* MS2131 firmware, matching reconstruction: has the character error count reached a limit.
 *
 * THE MODULE lane_error_probe.c of the round 113 partition (work/plan/r113/partition.tsv):
 *
 *     0xB259  errdet_wrong_status   120
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: round 117: LARGE is load bearing; error_val, ok and counts are the frame in XDATA,
 * main's overlay tree at 0x1AED..0x1AF5 (work/analysis/91), in declaration order; SMALL builds
 * 85 bytes. 7, 8 and 9 build the same. i is in R7 and takes no frame byte.
 */
#include "video.h"

extern bit  errdet_counter(unsigned int *out);  /* 0x9C97 */

/* The MS7200 SDK's ms7200drv_errdet_wrong_status: 1 when any channel's character error count
 * is at least error_val. The SDK clears the counters every time; this only when a count is
 * nonzero. errdet_counter returns 1 on every path, so the !ok return is dead. Callers:
 * phy_mode_step (0xBAC0), which steps PHY_MODE on 1, and clock_settle_wait (0xD3CA). */
bit errdet_wrong_status(unsigned int error_val)
{
    unsigned char i;
    unsigned char ok;
    unsigned int counts[TMDS_CHANNELS];

    ok = errdet_counter(counts);
    if (counts[0] > 0 || counts[1] > 0 || counts[2] > 0)
        errdet_clr();
    if (!ok)
        return 0;
    for (i = 0; i < TMDS_CHANNELS; i++)
        if (counts[i] >= error_val)
            return 1;
    return 0;
}
