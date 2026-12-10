/* MS2131 firmware, matching reconstruction.
 *
 * Prototypes for the recovered register access helpers. The calling convention was
 * established by byte matching, not by reading decompiled C: C51 passes the first int
 * argument in R6:R7, the second char in R5 and the third char in R3, which is exactly the
 * register setup the firmware emits at every call site.
 *
 * See work/analysis/00-CORRECTIONS.md, "The register access helpers were misidentified".
 */
#ifndef MS213X_H
#define MS213X_H

/* 0xE4B0  the core routine: read addr, clear the mask bits, or in value */
extern void regModify(unsigned int addr, unsigned char mask, unsigned char value);

/* 0x0006  clr a ; mov r3,a ; ljmp regModify */
extern void regClearBits(unsigned int addr, unsigned char mask);

/* 0xF0B4  mov r4,0x05 ; mov r3,0x04 ; ljmp regModify, so value equals mask */
extern void regSetBits(unsigned int addr, unsigned char mask);

/* 0xE896  tests R3, then sets or clears */
extern void regModifyBool(unsigned int addr, unsigned char mask, unsigned char flag);

/* 0xDBB4 / 0xCB62  32 bit little endian burst read and write into XDATA */
extern unsigned long read32(unsigned int addr);
extern void write32(unsigned int addr, unsigned long value);

extern unsigned long reg_read32(unsigned int addr);                 /* 0xC3C8 */
extern void reg_write32(unsigned int addr, unsigned long wa);       /* 0xE1C2 */
extern void reg_modify32(unsigned int addr, unsigned long mask, unsigned long value); /* 0xBFC9 */
extern void reg_modify_bool32(unsigned int addr, unsigned long mask, bit on); /* 0xE4D8 */
extern unsigned long reg_read32_b(unsigned int addr);               /* 0xD020 */
extern void reg_write32_b(unsigned int addr, unsigned long wb) large; /* 0xE197 */

extern unsigned long portb_read32(unsigned int addr);               /* 0xC088 */
extern void portb_write_block(unsigned int len_wr, unsigned char *src_wr); /* 0xE54F */
extern void portb_read_block_fb(unsigned int len_fb, unsigned char *dst_fb); /* 0xDEFC */

/* The long address is arg 1 so it rides R4..R7 and the other two go to the xdata parameter
 * block, which is the layout every call site builds by hand. */
extern void flash_write(unsigned long addr, unsigned int len, unsigned char *buf); /* 0x8C67 */
extern void spi_read(unsigned long addr, unsigned int len, unsigned char *buf); /* 0xDC1C */
extern unsigned char flash_erase_chip_checked(void);                /* 0xBBDF */

extern void spin2(unsigned char n);                                 /* 0xF000 */
extern void delay_units(unsigned char n);                           /* 0xEC03 */

/* CPU clock in MHz. XTAL_MHZ is the crystal: cpu_clock_set skips the PLL for it. */
#define XTAL_MHZ 24
extern unsigned char data cpu_mhz;                                  /* DATA 0x2E */
/* housekeeping_and_timer0.c's; int1_isr counts it */
extern unsigned int data int1_tick_count;                           /* DATA 0x28 */
extern bit erase_pending;                                           /* 0x22.6 */

#endif
