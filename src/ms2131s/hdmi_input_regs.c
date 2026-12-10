/* GUESS: the S object hdmi_input_regs.c, bank 0 (work/link/b31s/groups.txt).
 *
 * Bank-0 XDATA byte read-modify-write helper (regModifyDirect) and its tail-fallthrough
 * byte store (xwrite), copied from src/ms2131 (hdmi_input_regs.c, reg8_port.c).
 * Uses hdmi_input_regs.reg so C51 knows reg_read preserves R5 (mask stays in register).
 * Non-z6 builds carry 2 unused DATA padding bytes (unk_d46) for Note 91 DATA layout
 * (src/ms2131s/README.md, work/analysis/91-the-ram-map.md).
 */
#include <absacc.h>

extern unsigned char reg_read(unsigned int addr);   /* B0:ACC3 */
void xwrite(unsigned int addr, unsigned char value);

/* GUESS two unused DATA bytes at 0x46..0x47 ahead of hdmi_input.c so link_retry lands at 0x49
 * and SP reaches 0x4B (work/analysis/91). */
#ifndef MS2131S_ZNXC006
unsigned char data unk_d46[2];
#endif

/* MEASURED B0:8F97, 26 B, then xwrite's 7. MS2131 hdmi_input_regs.c:regModifyDirect. LX51
 * dropped the tail LJMP to xwrite, placed next: xwrite's own listing matches at B0:8FB1. */
/* ---- MS2131 0xE76C. The read modify write through the plain XDATA accessors, the counterpart
 * of regModify. REGFILE hdmi_input_regs.reg: reg_read leaves R5 alone, so mask is not spilled. */
void regModifyDirect(unsigned int addr, unsigned char mask, unsigned char value)
{
    unsigned char v;

    v = reg_read(addr);
    v &= ~mask;
    v |= value & mask;
    xwrite(addr, v);
}

/* MEASURED B0:8FB1, 7 B. MS2131 reg8_port.c:xwrite. No call or jump names it: regModifyDirect's
 * tail jump runs into it. */
/* GUESS its object: the fall in puts it right after regModifyDirect. */
/* ---- MS2131 0xF0C9. Write one XDATA byte; regModifyDirect's write half. */
void xwrite(unsigned int addr, unsigned char value)
{
    XBYTE[addr] = value;
}
