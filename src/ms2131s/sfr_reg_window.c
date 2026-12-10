/* GUESS: the S object sfr_reg_window.c, common (work/link/b31s/groups.txt). Members in
 * definition order; of them only those b31s-cal places EXACT, WEAK or RELOC
 * (work/decomp/b31s/cal.tsv), copied from src/ms2131 (sfr_reg_window.c). */
#include "dwc3.h"

sfr IE = 0xa8;
sbit EA = IE ^ 7;

sfr REGA_D0     = 0xd1;
sfr REGA_D1     = 0xd2;
sfr REGA_D2     = 0xd3;
sfr REGA_D3     = 0xd4;
sfr REGA_ADDR_L = 0xd5;
sfr REGA_ADDR_H = 0xd6;

sfr REGB_D0     = 0xd9;
sfr REGB_D1     = 0xda;
sfr REGB_D2     = 0xdb;
sfr REGB_D3     = 0xdc;
sfr REGB_ADDR_L = 0xdd;
sfr REGB_ADDR_H = 0xde;

#define WIN_WORD    4               /* bytes per window access, D0..D3 */
#define PB_PAGE(a)  ((a) >> 8)      /* the high address byte of a 256 byte aligned buffer */

/* Forward prototypes for b31s address-order definitions */
unsigned long reg_read32_b(unsigned int addr);
void reg_write32(unsigned int addr, unsigned long wa);
unsigned long reg_read32(unsigned int addr);
void reg_write32_b(unsigned int addr, unsigned long wb);
unsigned long portb_read32(unsigned int addr);
void pb_write_desc(unsigned int addr, struct dwc3_trb blk);
void portb_write_block(unsigned int len_wr, unsigned char *src_wr);
void portb_read_block_fb(unsigned int len_fb, unsigned char *dst_fb);

/* MEASURED C:2F50, 119 B. MS2131 sfr_reg_window.c:_pb_write_desc */
/* MS2131 0xBC48. Pushes the four word TRB through window B, which auto increments, so the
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

/* MEASURED C:2FC7, 48 B. MS2131 sfr_reg_window.c:_reg_write32_b */
/* MS2131 0xE197. Write a 32 bit controller register through window A with interrupts held off.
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

/* MEASURED C:3E30, 86 B. MS2131 sfr_reg_window.c:_reg_read32_b */
/* MS2131 0xD020. Read a 32 bit controller register through window A; the _b copy. */
unsigned long reg_read32_b(unsigned int addr)
{
    unsigned long vb;
    unsigned char saved;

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

/* MEASURED C:3E93, 86 B. MS2131 sfr_reg_window.c:_portb_read32 */
/* MS2131 0xC088. Read 32 bits through window B; the vendor channel's 0xB7 command uses it. */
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

/* MEASURED C:455F, 49 B. MS2131 sfr_reg_window.c:_portb_write_block */
/* MS2131 0xE54F. The endpoint 0 IN burst: window B address 0xFD00, four bytes a pass, the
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

/* MEASURED C:55D8, 50 B. MS2131 sfr_reg_window.c:_portb_read_block_fb */
/* MS2131 0xDEFC. The endpoint 0 OUT burst from window B address 0xFB00; uvc_vs_probe.c calls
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

/* MEASURED C:5A95, 38 B. MS2131 sfr_reg_window.c:_reg_write32 */
/* MS2131 0xE1C2. reg_write32_b's twin with its locals in the overlay band (0x1ABE..0x1AC2). */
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

/* MEASURED C:5ABF, 93 B. MS2131 sfr_reg_window.c:_reg_read32 */
/* MS2131 0xC3C8. reg_read32_b's twin with its locals in the overlay band. */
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

/* REMOVED BY THE LINKER: copied from src/ms2131/sfr_reg_window.c (9 functions). */
/* MEASURED under LX51_952 (95fe0dd6 over P2 b7ba730b), restoring these 9 MS2131 removed
 * bodies (originally 10 before reg_write32_c was pruned) moves Bank 1 top B1:DB68 -> B1:DC23
 * (+187 B), drops total differ 58634 -> 57441 (-1193 B), and lifts orphans 6/15 -> 8/15
 * (cumulative M8-4 -> M9-1: B1 DB93 -> DC23 +144 B, differ -888 B, s8cmp in_place 29 -> 39;
 * _pb_write_desc stays 103 B). */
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

/* REMOVED BY THE LINKER: copied from src/ms2131/sfr_reg_window.c:portb_write_block_fb. */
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

/* REMOVED BY THE LINKER: copied from src/ms2131/sfr_reg_window.c:portb_read_block_fc. */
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

/* REMOVED BY THE LINKER: copied from src/ms2131/sfr_reg_window.c:portb_store32. */
void portb_store32(unsigned long v, unsigned int addr)
{
    REGB_ADDR_L = addr;
    REGB_ADDR_H = addr >> 8;
    REGB_D0 = v;
    REGB_D1 = v >> 8;
    REGB_D2 = v >> 16;
    REGB_D3 = v >> 24;
}

/* REMOVED BY THE LINKER: copied from src/ms2131/sfr_reg_window.c:portb_write32_raw. */
void portb_write32_raw(unsigned int addr, unsigned long v)
{
    REGB_ADDR_L = addr;
    REGB_ADDR_H = addr >> 8;
    REGB_D0 = v;
    REGB_D1 = v >> 8;
    REGB_D2 = v >> 16;
    REGB_D3 = v >> 24;
}

/* REMOVED BY THE LINKER: copied from src/ms2131/sfr_reg_window.c:portb_write64. */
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

/* REMOVED BY THE LINKER: copied from src/ms2131/sfr_reg_window.c:trb_fill. */
void trb_fill(unsigned long v)
{
    struct dwc3_trb t;

    t.bph = v;
    t.size = v;
    t.ctrl = v;
    pb_write_desc(0, t);
}

/* REMOVED BY THE LINKER: copied from src/ms2131/sfr_reg_window.c:xlong_match. */
bit xlong_match(void)
{
    unsigned long xdata c1, c2, c3;

    return c1 == c2 || c3 == c2;
}

/* REMOVED BY THE LINKER: copied from src/ms2131/sfr_reg_window.c:portb_put_d0. */
void portb_put_d0(void)
{
    unsigned long xdata d0_src;

    REGB_D0 = d0_src;
}
