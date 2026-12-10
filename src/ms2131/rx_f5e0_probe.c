/* MS2131 firmware, matching reconstruction: a pulse and read back of the HDMI RX register
 * 0xF5E0.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/1fec.c#E856, work/analysis/88):
 *
 *   0xE856  f5e0_probe  32 bytes
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE, the row's history: 7, 9, LARGE and
 * SIZE build the same.
 */
#include <absacc.h>
#include "ms213x.h"
#include "video.h"

/* source_scan's method 1 (0xCF95): 0x80 then 0x81 into 0xF5E0, wait, 0, and success when the
 * low two bits read back set; on failure the RX PHY defaults (rx_eq_defaults) go back in.
 * Matches MS2109 0xF9C0 (-0x3E0) byte for byte (work/analysis/96-the-registers-without-names.md,
 * 11-register-map.md); disabled in src_mask here and bit meanings are unknown. The bit return
 * is C51's carry, the SETB C and CLR C before the two RETs. */
bit f5e0_probe(void)
{
    XBYTE[0xF5E0] = 0x80;
    XBYTE[0xF5E0] = 0x81;
    spin2(10);
    XBYTE[0xF5E0] = 0x00;
    if ((XBYTE[0xF5E0] & 0x03) == 0x03)
        return 1;
    rx_eq_defaults();
    return 0;
}
