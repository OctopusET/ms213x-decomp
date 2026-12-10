/* MS2131 firmware, matching reconstruction: the C51 library's abs().
 *
 * NOT A VENDOR MODULE. The library module ABS (segment ?PR?_ABS?ABSV in C51S.LIB and
 * C51L.LIB), which the vendor's link pulled in for scaler_input_stage.c's abs() calls
 * (0x43E9, 0x4502). Separated from vendor code by at51 libfind
 * (work/analysis/29-at51-and-whole-image-linking.md, work/analysis/00-CORRECTIONS.md section 12).
 * The library source is not in the install; this C compiles to its 12 bytes.
 *
 *   0xEFF4  abs   12  work/decomp/ms2131_v2/00-library.tsv: _ABS, library
 *
 * tools/c51partcheck --manifest reports the row as "(d) library": a library entry belongs to
 * no vendor module, and none claims it.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, chosen, the set of the built modules. No
 * part is load bearing: SMALL and LARGE, level 8 and 9, V9.56 and V9.60.7.0 give these
 * bytes, so the model of the library the link used is not settled here.
 *
 * WRITTEN UNNATURALLY: the sign is tested with a mask. v < 0 compiles to the signed compare
 * CLR C / XRL A,#80H / SUBB A,#80H instead of the image's JNB ACC.7.
 */

/* 0xEFF4. C library abs(): two's complement negate when the sign bit is set. */
int abs(int v)
{
    if (v & 0x8000)
        v = -v;
    return v;
}
