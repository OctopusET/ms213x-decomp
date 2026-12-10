/* MS2131 firmware, matching reconstruction: the two SFR register windows.
 *
 * THE VENDOR MODULE M_51C9 (round 108 partition, work/analysis/88). The 8051 reaches the USB
 * controller through two indirect 32 bit windows in SFR space (work/analysis/27):
 *
 *     window A   data 0xD1..0xD4, address 0xD5:0xD6   controller registers (DCTL, DEPCMD, ...)
 *     window B   data 0xD9..0xDC, address 0xDD:0xDE   auto incrementing: TRBs, EP0 buffers
 *
 * Both little endian. Each member clears EA around the access and restores it, because the
 * address latch is global state.
 *
 * ROWS. Ten functions and the 474 byte common block segment C51 lifts out of the module:
 *
 *     0xE197  reg_write32_b          43     0xC088  portb_read32            95
 *     0xD020  reg_read32_b           72     0xBC48  pb_write_desc          104
 *     0xE1C2  reg_write32            43     0xE54F  portb_write_block       39
 *     0xC3C8  reg_read32             90     0xDEFC  portb_read_block_fb     47
 *     0xE814  hw_store_b             33     0xDFB6  portb_read_block_0      46
 *
 *     0x51C9  Com, 474 bytes, 40 entries, every entry at its image offset (tools/c51unitfit).
 *
 * The _b pair keeps its locals at 0x1153..0x115B, outside the overlay band the plain pair
 * uses (0x1ABE..0x1AC2): the linker would not overlay them, as for a copy called from
 * interrupt context. Same source; only their place in the file decides their blocks.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED), no REGFILE. LARGE: the writers take their long in
 * an XDATA parameter block and the blocks are MOVX; SMALL matches none of the rows. 9: the
 * level that lifts common blocks (work/analysis/57). SIZE builds another segment. OMF2, 10,
 * 11 and C51VER(956/959/960a) build the same.
 *
 * REMOVED BY THE LINKER. LX51 REMOVEUNUSED dropped ten functions of this module and kept the
 * Com segment they share with the members. C51 cuts blocks most bytes saved first, n*(c-3)-
 * (c+1) for n sites of a c byte run, ties to the earliest site (work/analysis/89,
 * tools/c51comsim), so the block order fixes each block's site count. Three kinds:
 *   blocks no caller reaches, reading MOV DPTR,#0000 (data LX51 never placed): 0x5240,
 *       0x5251, 0x5262, sites of portb_store32, portb_write32_raw, trb_fill;
 *   blocks with fewer image sites than their price: 0x5274, 0x530D, 0x5329, 0x5331, 0x539B,
 *       sites of portb_write_block_0, portb_write_block_fb, portb_write64, portb_put_d0;
 *   block order only: portb_read_block_fc, reg_write32_c, xlong_match.
 * MEASURED: each function's comment gives its blocks and what the segment does without it.
 * Chosen, not fixed by the image: every name, how removed sites divide into functions, the
 * window B addresses of the removed loops, the parameter orders of portb_store32 and
 * portb_write32_raw, and their order after the members (74 of 240 random orders build it).
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY.
 *   Member order: reg_read32_b, reg_read32, portb_read32 must be the first, second and third
 *       reader (fused store and reload block 0x52AB, DPTR first accumulate 0x52FB, tail form
 *       0x5343); the writers in the order of their blocks at 0x51C9..0x522F; portb_write_block
 *       before the read loops.
 *   Loops index through *(p + i + 1), not p[i + 1]: the subscript recomputes DPTR per byte.
 *   portb_write_block sets i at its declaration, the read loops in the for header: that puts
 *       CLR A / MOV R7,A / MOV R6,A before (0x530D) or after (0x5364) MOV C,EA.
 *   pb_write_desc and hw_store_b keep the names their outside callers use, or ten proven
 *       bytes become masked.
 */
#include "dwc3.h"

sfr IE = 0xa8;
sbit EA = IE ^ 7;

/* Window A (0xD1..0xD6): 32-bit LE DWC3 controller register port (non-incrementing). */
sfr REGA_D0     = 0xd1;             /* byte 0 (LSB) */
sfr REGA_D1     = 0xd2;             /* byte 1 */
sfr REGA_D2     = 0xd3;             /* byte 2 */
sfr REGA_D3     = 0xd4;             /* byte 3 (MSB) */
sfr REGA_ADDR_L = 0xd5;             /* 16-bit controller offset low byte */
sfr REGA_ADDR_H = 0xd6;             /* 16-bit controller offset high byte */

/* Window B (0xD9..0xDE): 32-bit LE USB RAM/TRB port (auto-increments on D3 access).
 * Pages: 0x0000 HID bulk OUT, 0x4000 HID bulk IN (spi_master.c), 0xFB00 EP0 OUT/SETUP,
 * 0xFD00 EP0 IN, 0xFA00.. TRB rings (dwc3.h). */
sfr REGB_D0     = 0xd9;             /* byte 0 (LSB) */
sfr REGB_D1     = 0xda;             /* byte 1 */
sfr REGB_D2     = 0xdb;             /* byte 2 */
sfr REGB_D3     = 0xdc;             /* byte 3 (MSB; commits word and advances address) */
sfr REGB_ADDR_L = 0xdd;             /* 16-bit window B address low byte */
sfr REGB_ADDR_H = 0xde;             /* 16-bit window B address high byte */

#define WIN_WORD    4               /* bytes per window access, D0..D3 */
#define PB_PAGE(a)  ((a) >> 8)      /* the high address byte of a 256 byte aligned buffer */

/* 0xE197. Write a 32 bit controller register through window A with interrupts held off.
 * The _b copy: its frame is outside the overlay band. */
void reg_write32_b(unsigned int addr, unsigned long wb)
{
    unsigned char saved;

    saved = EA;
    EA = 0;
    REGA_ADDR_L = addr;
    REGA_ADDR_H = addr >> 8;
    REGA_D0 = wb;
    REGA_D1 = wb >> 8;
    REGA_D2 = wb >> 16;
    REGA_D3 = wb >> 24;
    EA = saved;
}

/* 0xD020. Read a 32 bit controller register through window A; the _b copy. */
unsigned long reg_read32_b(unsigned int addr)
{
    unsigned long vb;
    unsigned char saved;
#ifdef MS2131_LIB2027
    unsigned char frame_pad;    /* lib: the frame's sixth byte, 0x118D, nothing names it */
#endif

    saved = EA;
    EA = 0;
    REGA_ADDR_L = addr;
    REGA_ADDR_H = addr >> 8;
    vb  = REGA_D0;
    vb |= (unsigned long)REGA_D1 << 8;
    vb |= (unsigned long)REGA_D2 << 16;
    vb |= (unsigned long)REGA_D3 << 24;
    EA = saved;
    return vb;
}

/* 0xE1C2. reg_write32_b's twin with its locals in the overlay band (0x1ABE..0x1AC2). */
void reg_write32(unsigned int addr, unsigned long wa)
{
    unsigned char saved;

    saved = EA;
    EA = 0;
    REGA_ADDR_L = addr;
    REGA_ADDR_H = addr >> 8;
    REGA_D0 = wa;
    REGA_D1 = wa >> 8;
    REGA_D2 = wa >> 16;
    REGA_D3 = wa >> 24;
    EA = saved;
}

/* 0xC3C8. reg_read32_b's twin with its locals in the overlay band. */
unsigned long reg_read32(unsigned int addr)
{
    unsigned long v;
    unsigned char saved;

    saved = EA;
    EA = 0;
    REGA_ADDR_L = addr;
    REGA_ADDR_H = addr >> 8;
    v  = REGA_D0;
    v |= (unsigned long)REGA_D1 << 8;
    v |= (unsigned long)REGA_D2 << 16;
    v |= (unsigned long)REGA_D3 << 24;
    EA = saved;
    return v;
}

/* 0xE814. Write 32 bits through window B; the vendor channel's 0xB8 command uses it. */
void hw_store_b(unsigned int addr, unsigned long wp)
{
    unsigned char saved;

    saved = EA;
    EA = 0;
    REGB_ADDR_L = addr;
    REGB_ADDR_H = addr >> 8;
    REGB_D0 = wp;
    REGB_D1 = wp >> 8;
    REGB_D2 = wp >> 16;
    REGB_D3 = wp >> 24;
    EA = saved;
}

/* 0xC088. Read 32 bits through window B; the vendor channel's 0xB7 command uses it. */
unsigned long portb_read32(unsigned int addr)
{
    unsigned long vp;
    unsigned char saved;

    saved = EA;
    EA = 0;
    REGB_ADDR_L = addr;
    REGB_ADDR_H = addr >> 8;
    vp  = REGB_D0;
    vp |= (unsigned long)REGB_D1 << 8;
    vp |= (unsigned long)REGB_D2 << 16;
    vp |= (unsigned long)REGB_D3 << 24;
    EA = saved;
    return vp;
}

/* 0xBC48. Pushes the four word TRB through window B, which auto increments, so the
 * address is set once and the sixteen bytes follow. Written out: the image writes them out,
 * and which runs C51 lifts from them is what fixes 0x51FC..0x522F and 0x5329..0x5337.
 * blk is passed by value: addr in R6:R7, blk in the XDATA parameter block at +2, after a
 * slot for addr that nothing writes. blk is the image's 0x10B0..0x10BF. Four ?C?COPY sites
 * fill it before calling here: dwc3_ep0_prepare_one_trb (usb_device_ctrl.c) at 0xA067, and
 * dwc3_gadget.c's __dwc3_prepare_one_trb (0x557B) and __dwc3_gadget_ep_enable (0x5906, twice)
 * through its Com block 0x295F. */
void pb_write_desc(unsigned int addr, struct dwc3_trb blk)
{
    unsigned char saved;

    saved = EA;
    EA = 0;
    REGB_ADDR_L = addr;
    REGB_ADDR_H = addr >> 8;
    REGB_D0 = blk.bpl;
    REGB_D1 = blk.bpl >> 8;
    REGB_D2 = blk.bpl >> 16;
    REGB_D3 = blk.bpl >> 24;
    REGB_D0 = blk.bph;
    REGB_D1 = blk.bph >> 8;
    REGB_D2 = blk.bph >> 16;
    REGB_D3 = blk.bph >> 24;
    REGB_D0 = blk.size;
    REGB_D1 = blk.size >> 8;
    REGB_D2 = blk.size >> 16;
    REGB_D3 = blk.size >> 24;
    REGB_D0 = blk.ctrl;
    REGB_D1 = blk.ctrl >> 8;
    REGB_D2 = blk.ctrl >> 16;
    REGB_D3 = blk.ctrl >> 24;
    EA = saved;
}

/* 0xE54F. The endpoint 0 IN burst: window B address 0xFD00, four bytes a pass, the
 * bound compared against the caller's byte count. uvc_vs_probe.c calls it ep0_send. */
void portb_write_block(unsigned int len_wr, unsigned char *src_wr)
{
    unsigned int i = 0;
    unsigned char saved_wr;

    saved_wr = EA;
    EA = 0;
    REGB_ADDR_L = 0;
    REGB_ADDR_H = PB_PAGE(0xFD00);
    while (i < len_wr) {
        REGB_D0 = *(src_wr + i);
        REGB_D1 = *(src_wr + i + 1);
        REGB_D2 = *(src_wr + i + 2);
        REGB_D3 = *(src_wr + i + 3);
        i += WIN_WORD;
    }
    EA = saved_wr;
}

/* 0xDEFC. The endpoint 0 OUT burst from window B address 0xFB00; uvc_vs_probe.c calls
 * it ep0_recv. The caller's pointer is generic: every access goes through ?C?CSTOPTR. */
void portb_read_block_fb(unsigned int len_fb, unsigned char *dst_fb)
{
    unsigned int i;
    unsigned char saved_fb;

    saved_fb = EA;
    EA = 0;
    REGB_ADDR_L = 0;
    REGB_ADDR_H = PB_PAGE(0xFB00);
    for (i = 0; i < len_fb; i += WIN_WORD) {
        *(dst_fb + i)     = REGB_D0;
        *(dst_fb + i + 1) = REGB_D1;
        *(dst_fb + i + 2) = REGB_D2;
        *(dst_fb + i + 3) = REGB_D3;
    }
    EA = saved_fb;
}

/* 0xDFB6. The same burst read from window B address 0x0000. HID feature reports 2 and 3
 * (flash data, up to 4095 bytes) arrive through it; report 1 and the UVC requests through
 * 0xFB00. Why two receive buffers is unknown. */
void portb_read_block_0(unsigned int len_0, unsigned char *dst_0)
{
    unsigned int i;
    unsigned char saved_0;

    saved_0 = EA;
    EA = 0;
    REGB_ADDR_L = 0;
    REGB_ADDR_H = 0;
    for (i = 0; i < len_0; i += WIN_WORD) {
        *(dst_0 + i)     = REGB_D0;
        *(dst_0 + i + 1) = REGB_D1;
        *(dst_0 + i + 2) = REGB_D2;
        *(dst_0 + i + 3) = REGB_D3;
    }
    EA = saved_0;
}

/* REMOVED BY THE LINKER: a site of 0x530D (the write prologue) and of 0x5274 (the write loop
 * body), each of which keeps one site in the image, 0xE552 and 0xE568 in 0xE54F, where a cut
 * needs two. Body: portb_write_block's, the second site of both runs. Chosen: the window B
 * address, 0x0000 after portb_read_block_0.
 * MEASURED: without it (or without portb_write_block_fb): 0x5274 and 0x530D are not cut,
 * Com 475 bytes, 10 of 24 blocks in place, 0xDEFC 41, 0xDFB6 40, 0xE54F 45. */
void portb_write_block_0(unsigned int len_w0, unsigned char *src_w0)
{
    unsigned int i = 0;
    unsigned char saved_w0;

    saved_w0 = EA;
    EA = 0;
    REGB_ADDR_L = 0;
    REGB_ADDR_H = 0;
    while (i < len_w0) {
        REGB_D0 = *(src_w0 + i);
        REGB_D1 = *(src_w0 + i + 1);
        REGB_D2 = *(src_w0 + i + 2);
        REGB_D3 = *(src_w0 + i + 3);
        i += WIN_WORD;
    }
    EA = saved_w0;
}

/* REMOVED BY THE LINKER: the third site of 0x5274 and of 0x530D. The image keeps one site of
 * each, so they had removed sites; the block order fixes three. 0x5274, with the three read
 * loops entering its tail at 0x52A3, is worth 59 with two write loops and 110 with three, and
 * the image cuts it ahead of 0x52AB, worth 106.
 * MEASURED: with two write loops, the prologue of the three read loops is cut as one 26 byte
 * block and neither 0x530D nor 0x5274 is cut as in the image. Chosen: the address 0xFB00,
 * after portb_read_block_fb. */
void portb_write_block_fb(unsigned int len_wf, unsigned char *src_wf)
{
    unsigned int i = 0;
    unsigned char saved_wf;

    saved_wf = EA;
    EA = 0;
    REGB_ADDR_L = 0;
    REGB_ADDR_H = PB_PAGE(0xFB00);
    while (i < len_wf) {
        REGB_D0 = *(src_wf + i);
        REGB_D1 = *(src_wf + i + 1);
        REGB_D2 = *(src_wf + i + 2);
        REGB_D3 = *(src_wf + i + 3);
        i += WIN_WORD;
    }
    EA = saved_wf;
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: a site of 0x52CC (the read loop body), 0x5364
 * (the read prologue), 0x5320 and 0x52A3. The image fixes only the order of those blocks:
 * each has two callers in the image, enough to be cut without this one, and none holds
 * MOV DPTR,#0000 or a pool constant. Under work/analysis/89's counting, two read loops make
 * 0x52CC worth 40, below the DPTR first accumulate 0x52FB at 74 that it precedes in the
 * image, and 0x5364 worth 10, below the 16 of 0x5376 that it precedes; three make 0x52CC
 * worth 84.
 * MEASURED without it: 0x52CC, 0x52FB, 0x530D and 0x5364 are cut in another order; the ten
 * members still match. Chosen: everything outside those sites, the address 0xFC00
 * included. */
void portb_read_block_fc(unsigned int len_fc, unsigned char *dst_fc)
{
    unsigned int i;
    unsigned char saved_fc;

    saved_fc = EA;
    EA = 0;
    REGB_ADDR_L = 0;
    REGB_ADDR_H = PB_PAGE(0xFC00);
    for (i = 0; i < len_fc; i += WIN_WORD) {
        *(dst_fc + i)     = REGB_D0;
        *(dst_fc + i + 1) = REGB_D1;
        *(dst_fc + i + 2) = REGB_D2;
        *(dst_fc + i + 3) = REGB_D3;
    }
    EA = saved_fc;
}

/* REMOVED BY THE LINKER: both sites of 0x5240, the load and shift block of its parameter v
 * (MOV DPTR,#0000 in the image), a site of 0x5331 (the D0 store) and of 0x539B (v >> 16 to
 * D2 from the bare load).
 * MEASURED: no EA guard (with one, its epilogue is a site of 0x535C and 0x5355 is cut ahead
 * of 0x5343). Without it (or without portb_write32_raw): 0x5240 and 0x5251 are not cut,
 * Com 448 bytes, 7 of 24 in place.
 * Chosen: the parameter order, and which shifts go through 0x5240 (>> 8 and >> 24 here):
 * the image keeps only the load and the tail jump, and the counts were at the removed call
 * sites. */
void portb_store32(unsigned long v, unsigned int addr)
{
    REGB_ADDR_L = addr;
    REGB_ADDR_H = addr >> 8;
    REGB_D0 = v;
    REGB_D1 = v >> 8;
    REGB_D2 = v >> 16;
    REGB_D3 = v >> 24;
}

/* REMOVED BY THE LINKER: both sites of 0x5251, the load and shift block of its parameter v
 * (MOV DPTR,#0000 in the image), and a site of 0x5331.
 * MEASURED: no EA guard (with one, its prologue is a site of 0x5381, and 0x5381 and 0x5355
 * are cut ahead of 0x5364).
 * Chosen: the parameter order, and which shifts go through 0x5251 (>> 8 and >> 16 here),
 * as for 0x5240. */
void portb_write32_raw(unsigned int addr, unsigned long v)
{
    REGB_ADDR_L = addr;
    REGB_ADDR_H = addr >> 8;
    REGB_D0 = v;
    REGB_D1 = v >> 8;
    REGB_D2 = v >> 16;
    REGB_D3 = v >> 24;
}

/* REMOVED BY THE LINKER: the second site of 0x5329, lo >> 24 to D3 and then hi's D0 through
 * the same DPTR, which 0xBC48 has once (0xBC7D) and a cut needs twice; also a site of 0x5381,
 * 0x5331, 0x5355 and 0x539B. lo and hi land in consecutive parameter bytes, which is what
 * lets DPTR run from one into the next. Chosen: the name.
 * MEASURED: without it, 0x5329 is not cut, Com 426 bytes, 0xBC48 113. */
void portb_write64(unsigned int addr, unsigned long lo, unsigned long hi)
{
    unsigned char saved;

    saved = EA;
    EA = 0;
    REGB_ADDR_L = addr;
    REGB_ADDR_H = addr >> 8;
    REGB_D0 = lo;
    REGB_D1 = lo >> 8;
    REGB_D2 = lo >> 16;
    REGB_D3 = lo >> 24;
    REGB_D0 = hi;
    REGB_D1 = hi >> 8;
    REGB_D2 = hi >> 16;
    REGB_D3 = hi >> 24;
    EA = saved;
}

/* REMOVED BY THE LINKER: all three sites of 0x5262, LCALL ?C?LSTXDATA / MOV DPTR,#v / load v
 * into R4..R7: v arrives in R4..R7, is spilled to its XDATA home (the MOV DPTR,#0000 at
 * 0x5265) and reloaded after the spill and the first two stores.
 * MEASURED: with two stores the segment is 507 bytes and two more load and shift blocks are
 * cut ahead of 0x5262; with four it has no 0x5262. Without it 0x5262 is not cut: Com 532
 * bytes, 0xE197 38, 0xE1C2 40, 0xE814 31, 0xBC48 92. Chosen: the destinations, a local TRB
 * sent to window B address 0; a module static in their place builds the same segment. */
void trb_fill(unsigned long v)
{
    struct dwc3_trb t;

    t.bph = v;
    t.size = v;
    t.ctrl = v;
    pb_write_desc(0, t);
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: no block of its own; a site of 0x5268 and
 * 0x5393, which have ten and two (and two more through 0x538E) callers in the image and are
 * cut without it. The image fixes only the order of the blocks: its three shifted loads of
 * v are tails of 0x5240 and 0x5251, and with them the compiler ranks both ahead of 0x5262.
 * tools/c51comsim does not reproduce that order even with them, so the evidence is the
 * compile.
 * MEASURED: without it, neither is cut and the segment is 448 bytes; the ten members still
 * match. Without both it and trb_fill, both are cut in place: they pay for themselves, and
 * this function only keeps them ahead of 0x5262. Chosen: everything outside those sites, the
 * name included, and that D0 is a separate byte, chosen only to avoid a block.
 * MEASURED: a full window A writer is a third site of the window A D0 store
 * (0xE19A..0xE1A2 in 0xE197), which then cuts a 7 byte block the image does not have and
 * takes 0xE197 and 0xE1C2 to 40 bytes. */
void reg_write32_c(unsigned int addr, unsigned char c, unsigned long v)
{
    unsigned char saved;

    saved = EA;
    EA = 0;
    REGA_ADDR_L = addr;
    REGA_ADDR_H = addr >> 8;
    REGA_D0 = c;
    REGA_D1 = v >> 8;
    REGA_D2 = v >> 16;
    REGA_D3 = v >> 24;
    EA = saved;
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: two sites of 0x52C0, a long loaded into R0..R3
 * (and two of 0x5268). 0x52C0 has six callers in the image and 0x5268 ten, both cut without
 * it; the image fixes only the order of the blocks, and through it which reader takes which
 * form.
 * MEASURED: the three readers alone give the fused store and reload block 0x52AB to the LAST
 * reader and the tail form 0x5343 to none, in all six orders.
 * Under work/analysis/89's counting, two more R0..R3 loads make the fused block worth 106
 * (90 without them), above the first reader's DPTR first block at 98, so the first reader,
 * 0xD020, takes it, the second the DPTR first form and the third the tail, as in the image.
 * MEASURED: its two tails of 0x5262 also keep 0x5262 ahead of two more ULSHR reorder blocks;
 * without it the compiler cuts those first and the segment is 516 bytes.
 * MEASURED: with one compare 0xC3C8, 0xD020 and 0xC088 miss (87, 84, 80); with three every
 * member matches but the segment is 465 bytes. Chosen: that the loads are compares, and the
 * operands. */
bit xlong_match(void)
{
    unsigned long xdata c1, c2, c3;

    return c1 == c2 || c3 == c2;
}

/* REMOVED BY THE LINKER: a site of 0x5331, the D0 store. The image keeps two sites of that
 * six byte run, which do not pay, so it had removed sites; the block order fixes how many:
 * 0x5329 is cut ahead of 0x5338 in the image.
 * MEASURED: without it, 0x5338 is cut first and the two swap. Chosen: the variable, and that
 * the statement is a function of its own (in xlong_match or trb_fill it builds the same
 * segment). */
void portb_put_d0(void)
{
    unsigned long xdata d0_src;

    REGB_D0 = d0_src;
}
