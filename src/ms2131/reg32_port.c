/* MS2131 firmware, matching reconstruction: the 32 bit register port.
 *
 * THE VENDOR'S MODULE M_A5FA (round 108 partition, work/analysis/88). 32 bit access to the
 * XDATA register window: two byte copiers, the burst read32 and write32 built on them, the
 * read-modify-write family on top, and the common block segment C51 lifts out of them. The
 * byte wide family, regModify and its wrappers, is declared in ms213x.h and lives elsewhere.
 *
 * ROWS, every one CODE LARGE OPTIMIZE(9,SPEED) with no REGFILE:
 *
 *   0xCEFA  win_read            74      0xBFC9  reg_modify32        96
 *   0xCF44  win_write           74      0xE69B  reg_set_bits32      35
 *   0xDBB4  read32              52      0xE7D2  reg_clear_bits32    33
 *   0xCB62  write32             78      0xE4D8  reg_modify_bool32   40
 *
 *   Com 0xA5FA, 151 bytes, the image's whole segment with every entry at its own offset:
 *
 *   L?0022 a5fa  L?0024 a606  L?0025 a612  L?0026 a61d  L?0028 a62b  L?0029 a634
 *   L?0030 a63f  L?0031 a659  L?0032 a65b  L?0033 a662  L?0034 a66e  L?0035 a67a
 *   L?0036 a686
 *
 *   L?0023 (0xA602) and L?0027 (0xA61F) are entries only the two removed functions call.
 *
 *     tools/c51unitfit src/ms2131/reg32_port.c - CODE LARGE 'OPTIMIZE(9,SPEED)'
 *
 * DIRECTIVES. OPTIMIZE(9) is the level at which C51 cuts common blocks at all
 * (work/analysis/57); 10, 11 and OMF2 give the same segment. LARGE puts the long arguments
 * and the locals in XDATA, which the blocks load and store with MOVX; COMPACT and SMALL cut
 * other blocks. SPEED: under SIZE the segment comes out 126 bytes and wrong from byte 0.
 *
 * TWO FUNCTIONS THE LINKER REMOVED, read32_direct and write32_direct. Nothing in the image
 * calls 0xA5FA, 0xA659 or 0xA662, yet they are entries of this segment: LX51 REMOVEUNUSED
 * dropped the functions that called them and kept the module's Com segment.
 * INFERRED: both bodies follow from the blocks they left; their names are not recovered.
 * Written back, they also make C51 cut 0xA612/0xA61D the image's way round, which read32
 * alone does not.
 *
 * SCAFFOLDING: NONE. Eight functions are firmware at their addresses, two are the removed
 * pair, marked REMOVED BY THE LINKER where they stand.
 *
 * SOURCE ORDER IS LOAD BEARING. The removed pair must come before reg_modify32; placed after
 * it, C51 lays 0xA662 out behind 0xA66E.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY.
 * MEASURED: all of the following in this unit.
 *
 *   Bytes are reached through XBYTE_AT, a cast of the address, and not through Keil's
 *       XBYTE[]. XBYTE indexes from a null pointer and C51 then forms addr + k with
 *       MOV DPL,A or INC DPTR: in the removed pair the segment head does not form at all,
 *       and in win_read 0xA65B is not shared.
 *   read32_direct joins its halves with +. With | the segment ends wrong from 0xA662.
 *   reg_modify32 is two statements, and its operand order is value & mask. See there.
 */
#include "ms213x.h"

#define XBYTE_AT(a)  (*(unsigned char volatile xdata *)(a))
#define LE16_AT(a)   (XBYTE_AT(a) + ((unsigned int)XBYTE_AT((a) + 1) << 8))

/* 0xCEFA. Copy n bytes out of the XDATA window at src. The index is an unsigned int, as
 * the firmware carries it in a register pair: an unsigned char index loses the 0xA65B entry
 * and the segment. */
void win_read(unsigned int src, unsigned int n, unsigned char *dst)
{
    unsigned int i;

    for (i = 0; i < n; i++)
        dst[i] = XBYTE_AT(src + i);
}

/* 0xCF44. The mirror of win_read. */
void win_write(unsigned int dst, unsigned int n, unsigned char *src)
{
    unsigned int i;

    for (i = 0; i < n; i++)
        XBYTE_AT(dst + i) = src[i];
}

/* 0xDBB4. Burst four bytes out of the window and assemble them little endian: the byte at
 * the lowest address is the least significant. */
unsigned long read32(unsigned int addr)
{
    unsigned char buf[4];

    win_read(addr, sizeof buf, buf);
    return ((((unsigned long)buf[3] << 8 | buf[2]) << 8 | buf[1]) << 8) | buf[0];
}

/* 0xCB62. The mirror of read32. */
void write32(unsigned int addr, unsigned long value)
{
    unsigned char buf[4];

    buf[0] = (unsigned char)value;
    buf[1] = (unsigned char)(value >> 8);
    buf[2] = (unsigned char)(value >> 16);
    buf[3] = (unsigned char)(value >> 24);
    win_write(addr, sizeof buf, buf);
}

/* REMOVED BY THE LINKER: left 0xA659 (MOV R7,A / CLR A into 0xA65B) and 0xA662, 12 bytes,
 * and the entry 0xA61F.
 * INFERRED: body follows from those blocks: 0xA659 reads the byte at a 16 bit base in R4:R5
 * plus a small offset, 0xA662 is (hi << 8) + lo with hi already in R6, widened to a long,
 * which is a little endian 16 bit read, done twice and joined with << 16. */
unsigned long read32_direct(unsigned int addr)
{
    return ((unsigned long)LE16_AT(addr + 2) << 16) + LE16_AT(addr);
}

/* REMOVED BY THE LINKER: left 0xA5FA-0xA605, the head of the segment, and the entry 0xA602.
 * INFERRED: body follows from that block: MOV R5,A / CLR A / ADDC A,R2 / MOV DPL,R5 /
 * MOV DPH,A / MOV A,R7 / MOVX @DPTR,A stores a byte at addr + k, then MOV DPTR,#value reloads
 * the long for the next shift. The image holds MOV DPTR,#0000 there: value lived in this
 * function's own parameter segment, which went with it. */
void write32_direct(unsigned int addr, unsigned long value)
{
    XBYTE_AT(addr) = (unsigned char)value;
    XBYTE_AT(addr + 1) = (unsigned char)(value >> 8);
    XBYTE_AT(addr + 2) = (unsigned char)(value >> 16);
    XBYTE_AT(addr + 3) = (unsigned char)(value >> 24);
}

/* 0xBFC9. Read, clear the mask bits, or in the masked value, write back. The 32 bit twin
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

/* 0xE69B. value equals mask, so every masked bit goes to 1. */
void reg_set_bits32(unsigned int addr, unsigned long mask)
{
    reg_modify32(addr, mask, mask);
}

/* 0xE7D2. value is zero, so every masked bit goes to 0. The four 00 bytes at 0xE7E8 are
 * that constant: ?C?LSTKXDATA reads its operand out of the code stream behind the call. */
void reg_clear_bits32(unsigned int addr, unsigned long mask)
{
    reg_modify32(addr, mask, 0UL);
}

/* 0xE4D8. Set or clear by a bit argument. C51 passes it in bit 07H, the JNB at 0xE4E0,
 * which every caller sets just before the call. */
void reg_modify_bool32(unsigned int addr, unsigned long mask, bit on)
{
    if (on)
        reg_set_bits32(addr, mask);
    else
        reg_clear_bits32(addr, mask);
}
