/* GUESS: the S object reg32_port.c, bank 1 (work/link/b31s/groups.txt). Members in definition
 * order; of them only those b31s-cal places EXACT, WEAK or RELOC (work/decomp/b31s/cal.tsv),
 * copied from src/ms2131 (reg32_port.c). */
#include "ms213x.h"

#define XBYTE_AT(a)  (*(unsigned char volatile xdata *)(a))
#define LE16_AT(a)   (XBYTE_AT(a) + ((unsigned int)XBYTE_AT((a) + 1) << 8))

unsigned long read32(unsigned int addr);
void write32(unsigned int addr, unsigned long value);
void win_read(unsigned int src, unsigned int n, unsigned char *dst);

/* MEASURED B1:804B, 75 B. MS2131 reg32_port.c:_win_write */
/* MS2131 0xCF44. The mirror of win_read. */
void win_write(unsigned int dst, unsigned int n, unsigned char *src)
{
    unsigned int i;

    for (i = 0; i < n; i++)
        XBYTE_AT(dst + i) = src[i];
}

/* MEASURED B1:8096, 83 B. MS2131 reg32_port.c:_reg_modify32 */
/* MS2131 0xBFC9. Read, clear the mask bits, or in the masked value, write back. The 32 bit twin
 * of regModify.
 *
 * Two statements, not one expression: the firmware stores v between them, the store and
 * reload pair 0xA62B holds. value & mask, not mask & value: the firmware reaches value with
 * a bare INC DPTR off the end of mask, so mask is loaded first. Either change misses. */
void reg_modify32(unsigned int addr, unsigned long mask, unsigned long value)
{
    unsigned long v;

    v = read32(addr);
    v &= ~mask;
    v |= value & mask;
    write32(addr, v);
}

/* MEASURED B1:80E9, 31 B. MS2131 reg32_port.c:_reg_set_bits32 */
/* MS2131 0xE69B. value equals mask, so every masked bit goes to 1. */
void reg_set_bits32(unsigned int addr, unsigned long mask)
{
    reg_modify32(addr, mask, mask);
}

/* MEASURED B1:8649, 32 B. MS2131 reg32_port.c:_reg_clear_bits32 */
/* MS2131 0xE7D2. value is zero, so every masked bit goes to 0. The four 00 bytes at 0xE7E8 are
 * that constant: ?C?LSTKXDATA reads its operand out of the code stream behind the call. */
void reg_clear_bits32(unsigned int addr, unsigned long mask)
{
    reg_modify32(addr, mask, 0UL);
}

/* MEASURED B1:862F, 26 B. MS2131 reg32_port.c:_reg_modify_bool32 */
/* MS2131 0xE4D8. Set or clear by a bit argument. C51 passes it in bit 07H, the JNB at 0xE4E0,
 * which every caller sets just before the call. */
void reg_modify_bool32(unsigned int addr, unsigned long mask, bit on)
{
    if (on)
        reg_set_bits32(addr, mask);
    else
        reg_clear_bits32(addr, mask);
}

/* MEASURED B1:827A, 65 B. MS2131 reg32_port.c:_read32 */
/* MS2131 0xDBB4. Burst four bytes out of the window and assemble them little endian: the byte at
 * the lowest address is the least significant. */
unsigned long read32(unsigned int addr)
{
    unsigned char buf[4];

    win_read(addr, sizeof buf, buf);
    return ((((unsigned long)buf[3] << 8 | buf[2]) << 8 | buf[1]) << 8) | buf[0];
}

/* MEASURED B1:8000, 75 B. MS2131 reg32_port.c:_write32 */
/* MS2131 0xCB62. The mirror of read32. */
void write32(unsigned int addr, unsigned long value)
{
    unsigned char buf[4];

    buf[0] = (unsigned char)value;
    buf[1] = (unsigned char)(value >> 8);
    buf[2] = (unsigned char)(value >> 16);
    buf[3] = (unsigned char)(value >> 24);
    win_write(addr, sizeof buf, buf);
}

/* MEASURED B1:D9E1, 79 B. MS2131 reg32_port.c:_win_read */
/* MS2131 0xCEFA. Copy n bytes out of the XDATA window at src. The index is an unsigned int, as
 * the firmware carries it in a register pair: an unsigned char index loses the 0xA65B entry
 * and the segment. */
void win_read(unsigned int src, unsigned int n, unsigned char *dst)
{
    unsigned int i;

    for (i = 0; i < n; i++)
        dst[i] = XBYTE_AT(src + i);
}

/* REMOVED BY THE LINKER: copied from src/ms2131/reg32_port.c:read32_direct. */
/* MEASURED reproduces b31s Bank 1 dead fall-through prefix P5 B1:DA30 (2 B FF E4) on _win_read. */
unsigned long read32_direct(unsigned int addr)
{
    return ((unsigned long)LE16_AT(addr + 2) << 16) + LE16_AT(addr);
}

/* REMOVED BY THE LINKER: copied from src/ms2131/reg32_port.c:write32_direct. */
void write32_direct(unsigned int addr, unsigned long value)
{
    XBYTE_AT(addr) = (unsigned char)value;
    XBYTE_AT(addr + 1) = (unsigned char)(value >> 8);
    XBYTE_AT(addr + 2) = (unsigned char)(value >> 16);
    XBYTE_AT(addr + 3) = (unsigned char)(value >> 24);
}
