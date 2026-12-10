/* GUESS: the S object spi_master.c, bank 1 (work/link/b31s/groups.txt). Members in definition
 * order; of them only those b31s-cal places EXACT, WEAK or RELOC (work/decomp/b31s/cal.tsv),
 * copied from src/ms2131 (spi_master.c). */

#include "usb.h"
#include "ms213x.h"
#include "ms213x_regs.h"

sfr SPIM_CFG  = 0xC7;
sfr SPIM_CMD  = 0xC8;
sfr SPIM_DATA = 0xC9;
sfr SPIM_CTRL = 0xCA;
sbit SPIM_DONE = SPIM_CMD ^ 7;

/* window B of sfr_reg_window.c */
sfr REGB_D0     = 0xD9;
sfr REGB_D1     = 0xDA;
sfr REGB_D2     = 0xDB;
sfr REGB_D3     = 0xDC;
sfr REGB_ADDR_L = 0xDD;
sfr REGB_ADDR_H = 0xDE;

#define SPIM_CTRL_BURST 0xC0    /* mode bits 7:6, set for a four byte burst */
#define SPIM_CMD_NEXT   0xC0    /* written after every word; bit 7 acks done, bit 6 unknown */
#define SPIM_CFG_B6     0x40    /* cleared then set again by SPIM_CFG_ON; why is unknown */
#define SPIM_CFG_ON     0xD0    /* bits 7, 6, 4; what they do is unknown (note 93 2.1) */
#define SPI_DUMMY       0xFF    /* clocked out to read */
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

unsigned char spi_read_byte(void);
unsigned char spi_xfer_byte(unsigned char b);

/* Forward prototypes for b31s address-order definitions */
void spi_flash_exchange(unsigned char *buf, unsigned int len);
void spi_flash_read(unsigned char *buf, unsigned int len);
void spi_flash_stream(unsigned int len);

/* MEASURED B1:B4F7, 204 B. MS2131 spi_master.c:_spi_flash_exchange */
/* ---- MS2131 0x992C. Each pass sends the four bytes at buf[i * 4] and stores the four that came
 * back over them. The tail drops what 0xF042 returns. */
void spi_flash_exchange(unsigned char *buf, unsigned int len)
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

/* MEASURED B1:D36F, 13 B. MS2131 regbank_base.c:spi_read_byte */
/* ---- MS2131 0xEF38. The single byte leg of spi_flash_read (0x9DE9): clock out a dummy 0xFF, wait
 * for the done flag, acknowledge it, take the byte. v is set to 0 and then overwritten: the
 * image has the dead CLR A / MOV R7,A. */
unsigned char spi_read_byte(void)
{
    unsigned char v = 0;

    SPIM_DATA = 0xFF;
    while (!SPIM_DONE)
        ;
    SPIM_DONE = 1;
    v = SPIM_DATA;
    return v;
}

/* MEASURED B1:D381, 184 B. MS2131 spi_master.c:_spi_flash_read */
/* ---- MS2131 0x9DE9. i keeps the word count when the loop ends and the tail indexes from it. */
void spi_flash_read(unsigned char *buf, unsigned int len)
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

/* MEASURED B1:D49B, 84 B. MS2131 spi_master.c:_spi_flash_stream */
/* ---- MS2131 0xC789. Called from 0xC19D with the length from the int at 0x1A7B, interrupts
 * closed. Every other window B writer stores D0..D3 in order, so D3 likely commits the
 * word: then the report ID and three data bytes make the first word, every later word is
 * shifted by one byte, and len / 4 + 1 words cover len + 1 bytes. */
void spi_flash_stream(unsigned int len)
{
    unsigned int i;
    unsigned int n;

    i = 0;
    n = (len >> SPIM_WORD_SHIFT) + 1;
    REGB_ADDR_L = 0;
    REGB_ADDR_H = STREAM_BUF_PAGE;
    REGB_D0 = STREAM_REPORT_ID;
    if (n > 0) {
        spi_burst_begin();
        for (i = 0; i < n; i++) {
            spi_clock32();
            while (!SPIM_DONE)
                ;
            SPIM_CMD = SPIM_CMD_NEXT;
            REGB_D1 = SPIM_DATA;
            REGB_D2 = SPIM_DATA;
            REGB_D3 = SPIM_DATA;
            REGB_D0 = SPIM_DATA;
        }
        spi_burst_end();
    }
}

/* MEASURED B1:D4EF, 10 B. MS2131 spi_xfer_hid_idle.c:_spi_xfer_byte */
/* MS2131 0xF042. SFRs C8 and C9 with chip select on P2.2 (ann_logic.md 4.4). spi_flash_exchange's
 * tail loop writes C9, waits for C8.7 and sets it again; the read back of C9 is the return
 * value, which that caller ignores. */
unsigned char spi_xfer_byte(unsigned char b)
{
    SPIM_DATA = b;
    while (!SPIM_DONE)
        ;
    SPIM_DONE = 1;
    return SPIM_DATA;
}

/* REMOVED BY THE LINKER: copied from src/ms2131/spi_master.c:spi_flash_exchange2. */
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

/* REMOVED BY THE LINKER: copied from src/ms2131/spi_master.c:spi_flash_read2. */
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
