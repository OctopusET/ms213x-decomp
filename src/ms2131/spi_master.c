/* MS2131 firmware, matching reconstruction: the SPI master burst engine.
 *
 * THE VENDOR MODULE M_8650 (round 108 partition, work/analysis/88), built as one file. The
 * SPI master sits on SFRs: 0xC7 a configuration byte whose bits are not established, 0xC8 the
 * command register with the done flag in bit 7, 0xC9 the shift register, 0xCA the mode bits.
 * It moves four bytes per handshake, so every length is split into a word count and a
 * remainder of 0 to 3 that is clocked a byte at a time through 0xF042 or 0xEF38. The only
 * callers are in M_8E08, spi_nor_flash.c.
 *
 *   0x992C  spi_flash_exchange  176 bytes  full duplex burst over buf
 *   0x9DE9  spi_flash_read      165 bytes  receive only burst into buf
 *   0xC789  spi_flash_stream     85 bytes  receive only burst into the USB RAM window
 *   0x8650  Com, 231 bytes, 14 entries, all at their image offsets, deficit 0:
 *     +00 8650 48  the four shift register bytes stored through buf at the offset in R6:A
 *     +30 8680 26  store words and tail = len & 3, carry set when words is 0
 *     +4A 869A 19  store buf, i = 0, len into R6:A with R0 = 2 for the shift
 *     +5D 86AD 49  the four bytes at buf plus the offset pushed to the shift register
 *     +8E 86DE  3  mode bits 7:6 on, falls into 0x86E1
 *     +91 86E1  7  0xC7 bit 6 off, bits 7:4 on
 *     +98 86E8 13  four 0xFF dummy clocks
 *     +A5 86F5  3  MOV DPTR,#i of spi_flash_read (0x1020), falls into 0x86F8
 *     +A8 86F8  7  the int at DPTR into R6:A, R0 = 2 for the shift
 *     +AF 86FF 14  R3:R2:R1 = the pointer at DPTR plus the offset in R6:A
 *     +BD 870D  7  the int at DPTR into R6:R7, carry clear, for a compare
 *     +C4 8714 13  R1:R2 += the index at DPTR, store R5 through the pointer
 *     +D1 8721 11  the index at DPTR into R4:R5, compared with the bound in R6:A
 *     +DC 872C 11  R1:R2 += R4:R5, load through the pointer into R7
 *
 * RAM. spi_flash_read's frame is not overlaid: ?XD?_SPI_FLASH_READ?SPI_MASTER, 9 bytes,
 * buf 0x101D, i 0x1020, words 0x1022, tail 0x1024. First fit would put it elsewhere; it sits
 * at 0x101D in the V2.0.27 lib build too, so it is a vendor fixed object and the link pins
 * it (work/link/anchors.txt, work/analysis/91).
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2 C51VER(956), no REGFILE, for every row.
 *   LARGE     parameters and locals live in XDATA and are reached through DPTR, which is
 *             what every block assumes. COMPACT builds a 249 byte segment of other blocks.
 *   9,SPEED   the common block pass. 10 and 11 build the same bytes; SIZE builds 216.
 *   OMF2      0x992C closes its word loop with SJMP at 0x9994; under OMF51 it is LJMP.
 *   V9.56     0x869A is MOV A,R5 / MOV R6,AR4. V9.59, V9.60a and V9.60.7.0 emit the pair
 *             the other way round, the only three bytes of the module that differ.
 *
 * REMOVED BY THE LINKER. Four entries have one call site each: 0x86AD (0x996A), 0x8714
 * (0x9E7A), 0x8721 (0x99AD) and 0x872C (0x99C5). No LCALL, LJMP, ACALL, AJMP or address word
 * reaches them anywhere else, here or in the four other MS2130 and MS2131 images in
 * work/carve that link this same segment. C51 lifts a run only when it saves bytes,
 * n*(c-3)-(c+1) for n sites of a c byte run, so each had a second site in a function LX51
 * REMOVEUNUSED deleted. The same price fixes how many sites every block had, because C51
 * lays the segment out in order of that saving, a tie going to the run whose first site
 * comes first.
 * MEASURED: against a calibrated probe block, the saving of each block in this file, which
 * is the image's order:
 *
 *     8650 131   8680 62   869A 41 = 86AD 41   86DE 35 = 86E8 35   86F5 28   86FF 26
 *     870D 11    8714 6    8721 3 = 872C 3
 *
 * With the three live functions alone the segment is 145 bytes and 0x869A, at two sites,
 * saves 11 and falls behind the burst begin and the dummy clocks. It has to save 0x86AD's
 * 41, which takes four sites, so there were two more functions with the same prologue.
 * 0x8714, 0x8721 and 0x872C have two sites each: at that price a third would lay any of
 * them out ahead of its image neighbour. The two below are the functions those counts
 * describe. The image fixes the statements of the PAIR that reach a block. Each has the
 * prologue (0x869A, 0x8680), the burst begin and end (0x86DE, 0x86E1), the word loop
 * compare (0x870D), the index loads (0x86F8) and the pull (0x8650). Between them they
 * have one push (0x86AD), one set of dummy clocks (0x86E8), one tail 0x8721 then 0x872C
 * and one tail 0x870D then 0x8714. Which function has which is NOT fixed: giving the push
 * and the first tail to spi_flash_exchange2 and the clocks and the second tail to
 * spi_flash_read2, twins of the live pair, is a choice.
 * MEASURED: with the two tails swapped, or with the dummy clocks moved out of
 * spi_flash_read2 into spi_flash_exchange2 after its push, the segment is the same 231
 * bytes, deficit 0, every entry at its offset, and 0x992C, 0x9DE9 and 0xC789 still MATCH
 * at evidence 140, 131 and 85. Also chosen: the loop steps, the byte helper each tail
 * calls, the done wait in spi_flash_exchange2 (without it the segment is the same) and the
 * names; no caller survives.
 * MEASURED: each removal below changes the segment:
 *
 *     spi_flash_exchange2 dropped           160 bytes, 0x86AD 0x8721 0x872C not cut
 *     spi_flash_read2 dropped               218 bytes, 0x8714 not cut, 0x86AD laid out 2nd
 *     exchange2 without its push            182 bytes, 0x86AD not cut
 *     exchange2 without its pull            0x86FF laid out before 0x86F5
 *     exchange2 without its tail            203 bytes, 0x8721 and 0x872C not cut
 *     read2 without its dummy clocks        0x86E8 laid out after 0x86FF
 *     read2 without its done wait           0x86F8, 0x8700 and 0x8714 off their offsets
 *     read2 without its pull                0x86FF laid out before 0x86F5
 *     read2 without its tail                218 bytes, 0x8714 not cut
 *     either without the burst begin, end   0x86DE laid out after 0x86F5
 *
 * The removed pair is defined after spi_flash_exchange and spi_flash_read. The first two
 * sites of a run take its full entry and later ones enter past a head they keep inline
 * (work/analysis/72); the image's calls are to the full entries 0x8650, 0x8680 and 0x86FF,
 * and 0x86F5 bakes spi_flash_read's i.
 * MEASURED: either removed function ahead of either live one misses 0x992C or 0x9DE9.
 * Where spi_flash_stream sits does not matter. The removed pair's own third and fourth
 * sites enter at 0x8651, 0x8681 and 0x8700, labels C51 emits that the image cannot show,
 * since nothing left calls them and no RET precedes them.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY.
 *   buf[i << 2] then (buf + (i << 2))[1], [2], [3]. The subscript form buf[(i << 2) + k]
 *       keeps the offset in R6:R7 and rebuilds DPTR per access; only the pointer form folds
 *       the offset once and gives 0x8650 and 0x86AD.
 *   The tail index is words, not a fourth local: the image keeps it at the word count's
 *       address, 0x1135 in 0x992C and 0x1022 in 0x9DE9.
 *   i = 0 before the guard as well as in the for. Both stores are in the image, in 0x869A
 *       and at 0x9944.
 *   spi_flash_stream guards with n > 0, not n >= 1: SETB C / SUBB against CLR C / SUBB #1.
 */
/* SPI master SFR block (work/analysis/93-the-ms91xx-host-driver.md 2.1, vendortool.md 4.2):
 *   0xC7 SPIM_CFG   config byte (host writes 0xD1, fw ORs 0xD0; live 0xD0; bits unknown)
 *   0xC8 SPIM_CMD   cmd/status (bit 7 = done flag SPIM_DONE; write 0xC0 to ack each 4B word)
 *   0xC9 SPIM_DATA  4-byte TX/RX shift FIFO in burst mode (1-byte in single-byte mode)
 *   0xCA SPIM_CTRL  burst mode bits 7:6 (0xC0 for 4-byte bursts, 0x00 at rest) */
sfr SPIM_CFG  = 0xC7;
sfr SPIM_CMD  = 0xC8;
sfr SPIM_DATA = 0xC9;
sfr SPIM_CTRL = 0xCA;
sbit SPIM_DONE = SPIM_CMD ^ 7;

/* window B of sfr_reg_window.c (auto-incrementing 32-bit LE port; D3 commits word) */
sfr REGB_D0     = 0xD9;
sfr REGB_D1     = 0xDA;
sfr REGB_D2     = 0xDB;
sfr REGB_D3     = 0xDC;
sfr REGB_ADDR_L = 0xDD;
sfr REGB_ADDR_H = 0xDE;

#define SPIM_CTRL_BURST 0xC0    /* SPIM_CTRL[7:6]: enable 4-byte FIFO burst (note 93 2.1) */
#define SPIM_CMD_NEXT   0xC0    /* SPIM_CMD ack after each 4-byte word; bit 7 acks done, bit 6 unknown */
#define SPIM_CFG_B6     0x40    /* cleared then re-set by SPIM_CFG_ON around bursts; purpose unknown */
#define SPIM_CFG_ON     0xD0    /* SPIM_CFG bits 7, 6, 4; bit meanings unknown (note 93 2.1) */
#define SPI_DUMMY       0xFF    /* dummy byte clocked out on MOSI during read bursts */
#define SPIM_WORD_SHIFT 2       /* 4-byte hardware burst word (1 << 2) */
#define SPIM_TAIL_MASK  3       /* 0..3 remainder bytes after 4-byte burst words */

/* C51 lifts these as 0x86DE (falling into 0x86E1), 0x86E1 and 0x86E8. */
#define spi_burst_begin()  { SPIM_CTRL |= SPIM_CTRL_BURST; SPIM_CFG &= ~SPIM_CFG_B6; \
                             SPIM_CFG |= SPIM_CFG_ON; }
#define spi_burst_end()    { SPIM_CTRL &= ~SPIM_CTRL_BURST; SPIM_CFG &= ~SPIM_CFG_B6; \
                             SPIM_CFG |= SPIM_CFG_ON; }
#define spi_clock32()      { SPIM_DATA = SPI_DUMMY; SPIM_DATA = SPI_DUMMY; \
                             SPIM_DATA = SPI_DUMMY; SPIM_DATA = SPI_DUMMY; }

/* spi_flash_stream's target: window B 0x4000, the HID feature IN data stage buffer
 * (HID_FEATURE_IN_BUF, usb_device_ctrl.c). Its first byte is the report ID slot, written 3,
 * HID_REPORT_ID_BULK; report 2 reads come through here too and also get 3. */
#define STREAM_BUF_PAGE     0x40
#define STREAM_REPORT_ID    3

extern unsigned char spi_read_byte(void);               /* 0xEF38 */
extern unsigned char spi_xfer_byte(unsigned char b);    /* 0xF042 */

/* ---- 0x992C. Each pass sends the four bytes at buf[i * 4] and stores the four that came
 * back over them. The tail drops what 0xF042 returns. */
void spi_flash_exchange(unsigned char *buf, unsigned int len)
{
    unsigned int i;
    unsigned int words;
    unsigned int tail;

    i = 0;
    words = len >> SPIM_WORD_SHIFT;     /* 4-byte hardware burst words */
    tail = len & SPIM_TAIL_MASK;        /* 0..3 trailing bytes sent via spi_xfer_byte */
    if (words > 0) {
        spi_burst_begin();
        for (i = 0; i < words; i++) {
            /* Push 4 TX bytes into shift FIFO, wait for done, ack, drain 4 RX bytes. */
            SPIM_DATA = buf[i << SPIM_WORD_SHIFT];
            SPIM_DATA = (buf + (i << SPIM_WORD_SHIFT))[1];
            SPIM_DATA = (buf + (i << SPIM_WORD_SHIFT))[2];
            SPIM_DATA = (buf + (i << SPIM_WORD_SHIFT))[3];
            while (!SPIM_DONE)
                ;
            SPIM_CMD = SPIM_CMD_NEXT;
            buf[i << SPIM_WORD_SHIFT] = SPIM_DATA;
            (buf + (i << SPIM_WORD_SHIFT))[1] = SPIM_DATA;
            (buf + (i << SPIM_WORD_SHIFT))[2] = SPIM_DATA;
            (buf + (i << SPIM_WORD_SHIFT))[3] = SPIM_DATA;
        }
        spi_burst_end();
    }
    for (words = 0; words < tail; words++)
        spi_xfer_byte((buf + (i << SPIM_WORD_SHIFT))[words]);
}

/* ---- 0x9DE9. i keeps the word count when the loop ends and the tail indexes from it. */
void spi_flash_read(unsigned char *buf, unsigned int len)
{
    unsigned int i;
    unsigned int words;
    unsigned int tail;

    i = 0;
    words = len >> SPIM_WORD_SHIFT;     /* 4-byte burst words */
    tail = len & SPIM_TAIL_MASK;        /* 0..3 trailing bytes read via spi_read_byte */
    if (words > 0) {
        spi_burst_begin();
        for (i = 0; i < words; i++) {
            spi_clock32();              /* 4x 0xFF dummy clocks -> 4 RX bytes */
            while (!SPIM_DONE)
                ;
            SPIM_CMD = SPIM_CMD_NEXT;
            buf[i << SPIM_WORD_SHIFT] = SPIM_DATA;
            (buf + (i << SPIM_WORD_SHIFT))[1] = SPIM_DATA;
            (buf + (i << SPIM_WORD_SHIFT))[2] = SPIM_DATA;
            (buf + (i << SPIM_WORD_SHIFT))[3] = SPIM_DATA;
        }
        spi_burst_end();
    }
    for (words = 0; words < tail; words++)
        (buf + (i << SPIM_WORD_SHIFT))[words] = spi_read_byte();
}

/* ---- 0xC789. Called from 0xC19D with the length from the int at 0x1A7B, interrupts
 * closed. Every other window B writer stores D0..D3 in order, so D3 likely commits the
 * word: then the report ID and three data bytes make the first word, every later word is
 * shifted by one byte, and len / 4 + 1 words cover len + 1 bytes. */
void spi_flash_stream(unsigned int len)
{
    unsigned int i;
    unsigned int n;

    i = 0;
    n = (len >> SPIM_WORD_SHIFT) + 1;   /* ceil((len + 1) / 4): 1 report-ID byte + payload */
    REGB_ADDR_L = 0;
    REGB_ADDR_H = STREAM_BUF_PAGE;      /* window B 0x4000 (HID_FEATURE_IN_BUF) */
    REGB_D0 = STREAM_REPORT_ID;         /* byte 0 = report ID 3; D1..D3 fill first word */
    if (n > 0) {
        spi_burst_begin();
        for (i = 0; i < n; i++) {
            spi_clock32();
            while (!SPIM_DONE)
                ;
            SPIM_CMD = SPIM_CMD_NEXT;
            REGB_D1 = SPIM_DATA;        /* bytes 1..3 complete current word (D3 commits) */
            REGB_D2 = SPIM_DATA;
            REGB_D3 = SPIM_DATA;
            REGB_D0 = SPIM_DATA;        /* byte 4 starts next word at D0 */
        }
        spi_burst_end();
    }
}

/* REMOVED BY THE LINKER: a site of 0x869A, 0x8680, 0x86DE, 0x86E1, 0x870D, 0x86F8, 0x8650
 * and 0x86FF, and as written the second site of 0x86AD, 0x8721 and 0x872C; the counts are
 * the segment's order, see the header. The image fixes that the removed pair has one more
 * push and one more 0x8721, 0x872C tail, not that this one has them. Chosen: that split,
 * which makes this the twin of 0x992C, the name, the done wait, the loop steps and 0xF042
 * as the tail's byte helper. */
void spi_flash_exchange2(unsigned char *buf, unsigned int len)
{
    unsigned int i;
    unsigned int words;
    unsigned int tail;

    i = 0;
    words = len >> SPIM_WORD_SHIFT;
    tail = len & SPIM_TAIL_MASK;
    if (words > 0) {
        spi_burst_begin();
        for (i = 0; i < words; i++) {
            SPIM_DATA = buf[i << SPIM_WORD_SHIFT];
            SPIM_DATA = (buf + (i << SPIM_WORD_SHIFT))[1];
            SPIM_DATA = (buf + (i << SPIM_WORD_SHIFT))[2];
            SPIM_DATA = (buf + (i << SPIM_WORD_SHIFT))[3];
            while (!SPIM_DONE)
                ;
            SPIM_CMD = SPIM_CMD_NEXT;
            buf[i << SPIM_WORD_SHIFT] = SPIM_DATA;
            (buf + (i << SPIM_WORD_SHIFT))[1] = SPIM_DATA;
            (buf + (i << SPIM_WORD_SHIFT))[2] = SPIM_DATA;
            (buf + (i << SPIM_WORD_SHIFT))[3] = SPIM_DATA;
        }
        spi_burst_end();
    }
    for (words = 0; words < tail; words++)
        spi_xfer_byte((buf + (i << SPIM_WORD_SHIFT))[words]);
}

/* REMOVED BY THE LINKER: a site of 0x869A, 0x8680, 0x86DE, 0x86E1, 0x870D, 0x86F8, 0x8650
 * and 0x86FF, and as written the third site of 0x86E8 and a tail 0x870D then 0x8714,
 * the second site of 0x8714; the counts are the segment's order, see the header. The
 * image fixes that the removed pair has one more set of dummy clocks and one more 0x870D,
 * 0x8714 tail, not that this one has them. Evidenced: the done wait, see the header.
 * Chosen: that split, which makes this the twin of 0x9DE9, the name, the loop steps and
 * 0xEF38 as the tail's byte helper. */
void spi_flash_read2(unsigned char *buf, unsigned int len)
{
    unsigned int i;
    unsigned int words;
    unsigned int tail;

    i = 0;
    words = len >> SPIM_WORD_SHIFT;
    tail = len & SPIM_TAIL_MASK;
    if (words > 0) {
        spi_burst_begin();
        for (i = 0; i < words; i++) {
            spi_clock32();
            while (!SPIM_DONE)
                ;
            SPIM_CMD = SPIM_CMD_NEXT;
            buf[i << SPIM_WORD_SHIFT] = SPIM_DATA;
            (buf + (i << SPIM_WORD_SHIFT))[1] = SPIM_DATA;
            (buf + (i << SPIM_WORD_SHIFT))[2] = SPIM_DATA;
            (buf + (i << SPIM_WORD_SHIFT))[3] = SPIM_DATA;
        }
        spi_burst_end();
    }
    for (words = 0; words < tail; words++)
        (buf + (i << SPIM_WORD_SHIFT))[words] = spi_read_byte();
}
