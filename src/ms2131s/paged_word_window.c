/* GUESS: the S object paged_word_window.c, bank 1 (work/link/b31s/groups.txt). Members in
 * definition order; of them only those b31s-cal places EXACT, WEAK or RELOC
 * (work/decomp/b31s/cal.tsv), and win_page_set (step 10, M5), copied from src/ms2131
 * (paged_word_window.c). */

#define WIN_BASE    0x8000  /* the word window in XDATA */
#define WIN_WORDS   1024    /* words per page */
#define WIN_WORD    4       /* bytes per word */
#define WIN_PAGE_LO 0xF057
#define WIN_PAGE_HI 0xF058
#define WIN_ENABLE  0x80    /* in WIN_PAGE_HI; writing 0 closes the window */

static void win_page_set(unsigned int page);

/* MEASURED B1:BF1F, 117 B. MS2131 paged_word_window.c:_winWordRead */
/* MS2131 0xB8FB, 107 bytes. Read word index into dst[0..3] (host command 0xD5).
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

/* MEASURED B1:BE95, 103 B. MS2131 paged_word_window.c:_winWordWrite */
/* MS2131 0xB966, 107 bytes. Write src[0..3] to word index (host command 0xD6); the reader's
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

/* MEASURED B1:BF14, 11 B. MS2131 paged_word_window.c:_win_page_set */
/* MS2131 0xE8C9. Select and open a window page. */
static void win_page_set(unsigned int page)
{
    *(unsigned char xdata *)WIN_PAGE_LO = (unsigned char)page;
    *(unsigned char xdata *)WIN_PAGE_HI = (unsigned char)(page >> 8) | WIN_ENABLE;
}
