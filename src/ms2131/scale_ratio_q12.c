/* MS2131 firmware, matching reconstruction: a Q12 ratio.
 *
 * ONE VENDOR MODULE (round 113 partition, work/analysis/88-the-partition-map.md,
 * "scale_ratio_q12.c"). Com-less, one row. Hardware refs: work/analysis/86-the-register-map-reread.md
 * (HSCALE 0xF65B / VSCALE 0xF65D 16-bit LE Q12) and work/analysis/11-register-map.md (V.2 R1):
 *
 *   0xB66B  scale_ratio_q12   111  called twice, by scaler_ratio_set (0xC1C3, 0xC1DE)
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE.
 *   LARGE      load bearing: the parameter block and the local live in XDATA, which is what
 *              the leading MOV DPTR,#0x1AF3 spill encodes. SMALL builds 89 bytes.
 *   9, OMF2    chosen, the set of the built modules. 8 gives the same bytes.
 */

#define Q12_ONE 0x1000          /* 1.0 */

/* 0xB66B. a / b in Q12, 1.0 unless the denominator is strictly larger than the numerator,
 * so the result never exceeds 1.0 (and b = 0 gives 1.0). + (b >> 1) rounds to nearest.
 *
 * b is spilled to the parameter block because ?C?UIMUL and ?C?ULDIV both destroy R4:R5; a
 * stays in R6:R7 and is consumed by the multiply. r sits directly behind the parameter
 * block, which is why C51 merges the spill and the initialiser into one INC DPTR walk. */
unsigned int scale_ratio_q12(unsigned int a, unsigned int b)
{
    unsigned int r = Q12_ONE;

    if (b != 0) {
        if (b > a) {
            r = (unsigned int)(((unsigned long)a * Q12_ONE + (b >> 1)) / b);
        }
    }
    return r;
}
