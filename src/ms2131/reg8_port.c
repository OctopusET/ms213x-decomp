/* MS2131 firmware, matching reconstruction: the plain XDATA byte read and write.
 *
 * ONE VENDOR MODULE, where the round 113 map (work/analysis/88-the-partition-map.md) has two
 * ("unsorted/2655.c" and "unsorted/26b6.c", the batch files each was matched in). Register
 * helper conventions in work/analysis/00-CORRECTIONS.md. The pair is adjacent in the 7
 * byte tie run (0xF0BB 0xF0C2 0xF0C9 0xF0D0), its only caller is regModifyDirect (0xE774
 * and the LJMP at 0xE78B), and tools/c51partcheck admits it. Com-less.
 *
 *   0xF0C2  reg_read    7  mov dpl,r7 / mov dph,r6 / movx a,@dptr / mov r7,a / ret
 *   0xF0C9  xwrite      7  mov dpl,r7 / mov dph,r6 / mov a,r5 / movx @dptr,a / ret
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, chosen, the set of the built modules. No
 * part is load bearing: SMALL and LARGE, level 8 and 9, V9.56 and V9.60.7.0 give these
 * bytes.
 */
#include <absacc.h>

/* 0xF0C2. Read one XDATA byte; regModifyDirect's read half. */
unsigned char reg_read(unsigned int addr)
{
    return XBYTE[addr];
}

/* 0xF0C9. Write one XDATA byte; regModifyDirect's write half. */
void xwrite(unsigned int addr, unsigned char value)
{
    XBYTE[addr] = value;
}
