/* MS2131 firmware, matching reconstruction: regModify, the register read modify write.
 *
 * ONE VENDOR MODULE (round 113 partition, "unsorted/26b6.c#E4B0"). Com-less, one row:
 *
 *   0xE4B0  regModify   40  40 call sites; ms213x.h declares it
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE.
 *   LARGE      load bearing: SMALL overruns to 45.
 *   9, OMF2    chosen, the set of the built modules. 8 gives the same bytes.
 *
 * WRITTEN UNNATURALLY, AND WHY. The image stores R6:R7 to 0x1AF9, reads the register
 * through the R6 and A the store left, and reloads DPTR from 0x1AF9 for the write. 0x1AF9 is
 * in the XDATA overlay group (work/analysis/91): this function's frame, not a static. The
 * local a is that frame: the read goes through addr, the write through a. Read through a,
 * C51 drops the copy (17 bytes). The plain form spills addr there as the image does but
 * then reloads it for the read too, 47 bytes; a volatile addr (49), a read into a local (45)
 * and an xdata pointer parameter (47) also miss.
 */
#include <absacc.h>

/* 0xE4B0. Read modify write of an XDATA register: clear mask, then or in value & mask. */
void regModify(unsigned int addr, unsigned char mask, unsigned char value)
{
    unsigned int xdata a;

    a = addr;
    XBYTE[a] = (XBYTE[addr] & ~mask) | (value & mask);
}
