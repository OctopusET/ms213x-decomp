/* MS2131 firmware, matching reconstruction: the paged 32 bit word window.
 *
 * THE VENDOR MODULE M_D70B (round 108 partition, work/analysis/88), built as one file. A word
 * index is split into a page, written to 0xF057/0xF058 with bit 15 as the enable, and an
 * offset: the four bytes of the word appear in the xdata window at 0x8000 + (index & 0x3FF) * 4.
 * Clearing 0xF058 closes the window again. Read and write are the same function in the two
 * directions. Their one caller is 0x2039, the host command channel: command 0xD5 reads two
 * consecutive words into the eight byte command block at 0x12B4, 0xD6 writes one from its
 * upper half.
 *
 * ROWS, four segments:
 *
 *     0xB8FB  winWordRead     107
 *     0xB966  winWordWrite    107
 *     0xE8B5  win_page_set     31  common entry code 0xE8B5..0xE8C8, then the function at 0xE8C9
 *     0xD70B  Com, 60 bytes, every entry at its image offset, deficit 0:
 *             +00 0xD70B  MOV DPH,A, falling into 0xD70D       two sites in winWordRead
 *             +02 0xD70D  byte fetch, falling into 0xD712      winWordRead
 *             +07 0xD712  load the generic pointer at 0x1A85   winWordWrite
 *             +10 0xD71B  the window address                   both
 *             +2E 0xD739  store address of bytes 2 and 3       two sites in winWordWrite
 *
 * 0xE8B5 IS NOT A SECOND POOL. Round 108 read it as one, because it is a lifted run heading a
 * 31 byte segment of its own, apart from the Com. It is C51's reuse of common entry code (the
 * level 8 optimisation): both members call win_page_set(index / 1024) with identical setup, so
 * C51 moves that setup, the ?C?ULDIV call included, in front of win_page_set in the function's
 * own segment, as a record FUNCTION L?0009 with no end that falls into it. The callers
 * LCALL 0xE8B5; nothing in the image calls 0xE8C9 itself.
 * MEASURED:
 *   the page store written inline in both members   0xE8B5 is cut into the Com, one 91 byte
 *                                                    segment (the previous file, round 108)
 *   win_page_set defined below its callers           the setup is cut into the Com as a block
 *                                                    ending LJMP ?C?ULDIV, 80 bytes, no entry
 * So win_page_set is defined first. Its name and static are chosen; the image has neither.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED), no REGFILE, for every row.
 * MEASURED: on this file:
 *   LARGE    the parameter blocks are overlayable xdata. Both members address theirs at 0x1A81
 *            because the linker overlaid them; C51 sees two symbols, which is why the
 *            MOV DPTR,#index ahead of each shared call stays inline. SMALL misses every row,
 *            COMPACT builds an 84 byte Com and no entry code.
 *   9        8 emits the entry code but cuts no Com; (9,SIZE) builds a 50 byte Com that is not
 *            in the image. 10 and 11 build the same bytes.
 *   OMF2     the same bytes and the same mask.
 *   C51VER(956), (959) and (960a) build the same bytes; nothing here picks the build.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY.
 *   The window address is an unsigned int, not a pointer. The firmware recomputes w + 1,
 *       w + 2, w + 3 with a full 16 bit add each time; through unsigned char xdata *w C51
 *       loads DPL/DPH once and steps with INC DPTR, which is shorter and wrong.
 *
 * WHAT 0xF057 IS is not established. work/analysis/11-register-map.md has it write only, in the
 * block it labels system control; the MS91xx host header names opcodes 0xD5/0xD6
 * READ/WRITE_SDRAM_DATA (work/analysis/93-the-ms91xx-host-driver.md section 1, unproven on
 * MS2131). The names say page and window because that is what the arithmetic does.
 */

#define WIN_BASE    0x8000  /* the word window in XDATA */
#define WIN_WORDS   1024    /* words per page */
#define WIN_WORD    4       /* bytes per word */
#define WIN_PAGE_LO 0xF057
#define WIN_PAGE_HI 0xF058
#define WIN_ENABLE  0x80    /* in WIN_PAGE_HI; writing 0 closes the window */

/* 0xE8C9. Select and open a window page; entered only through its common entry code at
 * 0xE8B5. */
static void win_page_set(unsigned int page)
{
    *(unsigned char xdata *)WIN_PAGE_LO = (unsigned char)page;
    *(unsigned char xdata *)WIN_PAGE_HI = (unsigned char)(page >> 8) | WIN_ENABLE;
}

/* 0xB8FB, 107 bytes. Read word index into dst[0..3] (host command 0xD5).
 *
 * The first byte is read and stored twice, at 0xB918 and 0xB921: two reads of the same window
 * address and two ?C?CSTPTR calls to the same pointer, so it is in the source. Why is unknown;
 * a discarded first access after opening a window is the usual reason. */
void winWordRead(unsigned long index, unsigned char *dst)
{
    unsigned int w;

    win_page_set((unsigned int)(index / WIN_WORDS));
    w = WIN_BASE + (unsigned int)((index & (WIN_WORDS - 1)) * WIN_WORD);
    dst[0] = *(unsigned char xdata *)w;
    dst[0] = *(unsigned char xdata *)w;
    dst[1] = *(unsigned char xdata *)(w + 1);
    dst[2] = *(unsigned char xdata *)(w + 2);
    dst[3] = *(unsigned char xdata *)(w + 3);
    *(unsigned char xdata *)WIN_PAGE_HI = 0;
}

/* 0xB966, 107 bytes. Write src[0..3] to word index (host command 0xD6); the reader's
 * mirror, without the doubled first access. */
void winWordWrite(unsigned long index, unsigned char *src)
{
    unsigned int w;

    win_page_set((unsigned int)(index / WIN_WORDS));
    w = WIN_BASE + (unsigned int)((index & (WIN_WORDS - 1)) * WIN_WORD);
    *(unsigned char xdata *)w       = src[0];
    *(unsigned char xdata *)(w + 1) = src[1];
    *(unsigned char xdata *)(w + 2) = src[2];
    *(unsigned char xdata *)(w + 3) = src[3];
    *(unsigned char xdata *)WIN_PAGE_HI = 0;
}
