/* GUESS: the MS2130S object spi_nor_flash.c, bank 1 (work/link/b30s/groups.txt).
 * Copied from src/ms2131s/spi_nor_flash.c (src/ms2130s/origin.tsv); holds slots 37-42
 * (17 live JEDEC SPI NOR routines plus 7 linker-removed bodies for ?CO? and ?C?LILDXDATA). */

sfr  P2 = 0xA0;
sbit spi_cs = P2 ^ 2;

/* JEDEC SPI NOR opcodes. SPINOR_OP_ names are Linux include/linux/mtd/spi-nor.h's; the
 * NOR_OP_ ones are not in it: 0x35 and 0x15 read status registers 2 and 3 (Winbond; Linux
 * calls 0x35 RDCR), 0x60 is the other chip erase opcode, 0x90 the manufacturer and device id
 * read. */
#define SPINOR_OP_WRSR          0x01
#define SPINOR_OP_PP            0x02    /* page program */
#define SPINOR_OP_READ          0x03
#define SPINOR_OP_WRDI          0x04
#define SPINOR_OP_RDSR          0x05
#define SPINOR_OP_WREN          0x06
#define SPINOR_OP_READ_FAST     0x0B
#define NOR_OP_RDSR3            0x15
#define SPINOR_OP_BE_4K         0x20    /* 4K sector erase */
#define NOR_OP_RDSR2            0x35
#define SPINOR_OP_BE_32K        0x52
#define SPINOR_OP_RDSFDP        0x5A
#define NOR_OP_CHIP_ERASE_60    0x60
#define SPINOR_OP_SRSTEN        0x66    /* reset enable */
#define NOR_OP_REMS             0x90
#define SPINOR_OP_SRST          0x99    /* reset */
#define SPINOR_OP_RDID          0x9F
#define SPINOR_OP_CHIP_ERASE    0xC7
#define SPINOR_OP_SE            0xD8    /* 64K block erase */

#define SR_WIP          0x01            /* status register 1: write in progress */
#define SPI_SR_REG1     1               /* status register 1 (SR1, RDSR 0x05) */
#define SPI_SR_REG2     2               /* status register 2 (SR2, RDSR2 0x35) */
#define SPI_SR_REG3     3               /* status register 3 (SR3, RDSR3 0x15) */
#define SPI_REMS_ID_LEN 2               /* REMS reply length: manufacturer + device ID */
#define SPI_RDID_LEN    3               /* RDID reply length: mfr, memory type, capacity */
#define SPI_SFDP_LEN    2               /* RDSFDP reply length: 1 dummy byte + 1 data byte */
#define ERASE_FAIL      2               /* flash_erase_block_checked: neither 64K nor 32K erased */
#define SPI_NOR_PAGE    0x100           /* page program wraps at a 256 byte page */
#define ERASED          0xFF            /* an erased NOR byte */

/* flash_erase_block's bit 31: erase the 32K block, not the 64K one. */
#define BLOCK_32K       0x80000000UL

/* 24 bit addresses aligned down to a 64K block, a 32K block and a 4K sector. */
#define ALIGN_64K       0x00ff0000UL
#define ALIGN_32K       0x00ff8000UL
#define ALIGN_4K        0x00fff000UL

/* The checked erases first program a non 0xFF byte over an already blank witness byte, so
 * reading 0xFF back after the erase shows the erase ran. Each uses its own marker value. */
#define MARK_BLOCK      0xAA
#define MARK_SECTOR     0x55
#define MARK_CHIP       0x5A

extern void spi_flash_exchange(unsigned char *buf, unsigned int len);
extern void spi_flash_read(unsigned char *buf, unsigned int len);
extern void spi_flash_stream(unsigned int len);

void spi_cs_low(void);
void flash_cs_release(void);

void flash_write_enable(void);
void flash_page_program(unsigned long addr, unsigned int len, unsigned char *buf);
void flash_erase_sector(unsigned long addr);
void flash_erase_block(unsigned long addr);
void flash_erase_chip(unsigned char alt);
void flash_read(unsigned long addr, unsigned int len, unsigned char *buf);
void flash_read_to_usbram(unsigned long addr, unsigned int len);

/* MEASURED B1:B407, 102 B. MS2131 spi_nor_flash.c:_flash_erase_sector_checked */
/* ---- MS2131 0xB2D1. The same proof for one 4K sector with a 0x55 marker. Nonzero on failure. */
unsigned char flash_erase_sector_checked(unsigned long addr)
{
    unsigned char probe;

    probe = 0;
    addr &= ALIGN_4K;
    flash_read(addr, 1, &probe);
    if (probe == ERASED) {
        probe = MARK_SECTOR;
        flash_write_enable();
        flash_page_program(addr, 1, &probe);
    }
    flash_write_enable();
    flash_erase_sector(addr);
    flash_read(addr, 1, &probe);
    return probe != ERASED;
}

/* MEASURED B1:B341, 162 B. MS2131 spi_nor_flash.c:_flash_erase_block_checked */
/* ---- MS2131 0x94EA. Erase a 64K block and prove it, retrying as a 32K block: a block that
 * already reads 0xFF gets an 0xAA marker first, so the read back after the erase means
 * something. Returns 2 when neither size erased, else 1 if the first erase took. */
unsigned char flash_erase_block_checked(unsigned long addr)
{
    unsigned char probe;

    probe = 0;
    if (addr & BLOCK_32K)
        addr &= ALIGN_32K;
    else
        addr &= ALIGN_64K;
    flash_read(addr, 1, &probe);
    if (probe == ERASED) {
        probe = MARK_BLOCK;
        flash_write_enable();
        flash_page_program(addr, 1, &probe);
    }
    flash_write_enable();
    flash_erase_block(addr);
    flash_read(addr, 1, &probe);
    if (probe != ERASED) {
        addr ^= BLOCK_32K;
        flash_write_enable();
        flash_erase_block(addr);
        flash_read(addr, 1, &probe);
        if (probe != ERASED)
            return ERASE_FAIL;
    }
    return (addr & BLOCK_32K) == 0;
}

/* MEASURED B1:B637, 70 B. MS2131 spi_nor_flash.c:_flash_read_status */
/* ---- MS2131 0xD41E. reg 1, 2, 3 read status register 1, 2, 3: opcode 05, 35 or 15. Every
 * caller polls reg 1 for bit 0, write in progress. */
unsigned char flash_read_status(unsigned char reg)
{
    unsigned char cmd[1] = { SPINOR_OP_RDSR };

    switch (reg) {
    case SPI_SR_REG2:
        cmd[0] = NOR_OP_RDSR2;
        break;
    case SPI_SR_REG3:
        cmd[0] = NOR_OP_RDSR3;
        break;
    }
    spi_cs_low();
    spi_flash_exchange(cmd, 1);
    spi_flash_read(cmd, 1);
    flash_cs_release();
    return cmd[0];
}

/* MEASURED REMOVED BY THE LINKER: its constants lie in ?CO?SPI_NOR_FLASH between those of its
 * neighbours in b31s: b31s-cal, with it in the file, binds ?CO?SPI_NOR_FLASH at 27CF for its
 * nine readers. MS2131 spi_nor_flash.c:flash_write_status. */
void flash_write_status(unsigned char sr1, unsigned char sr2)
{
    unsigned char cmd[3] = { SPINOR_OP_WRSR, 0, 0 };

    cmd[1] = sr1;
    cmd[2] = sr2;
    spi_cs_low();
    spi_flash_exchange(cmd, sizeof cmd);
    flash_cs_release();
    while (flash_read_status(SPI_SR_REG1) & SR_WIP)
        ;
}

/* MEASURED B1:B3E9, 30 B. MS2131 spi_nor_flash.c:flash_write_enable */
/* MEASURED defined ahead of flash_erase_chip_checked: the image has this function's one byte
 * frame at 0x1EAF and that one's at 0x1EB0, and LX51 places equal sizes in input order
 * (work/analysis/91). flash_read_status and flash_write_status come with it: their constants
 * lie ahead of this function's in ?CO?SPI_NOR_FLASH. */
/* ---- MS2131 0xEADA. WREN, required before every program and erase. */
void flash_write_enable(void)
{
    unsigned char cmd[1] = { SPINOR_OP_WREN };

    spi_cs_low();
    spi_flash_exchange(cmd, 1);
    flash_cs_release();
}

/* MEASURED B1:822B, 71 B. MS2131 spi_nor_flash.c:flash_erase_chip_checked */
/* ---- MS2131 0xBBDF. The chip wide proof, byte 0 as the witness and 0x5A as the marker, trying
 * both chip erase opcodes. Returns 1 when neither erased; both callers, 0x253E and 0xA10B,
 * treat that as no usable flash. */
unsigned char flash_erase_chip_checked(void)
{
    unsigned char blank;

    blank = 0;
    flash_read(0, 1, &blank);
    if (blank == ERASED) {
        blank = MARK_CHIP;
        flash_write_enable();
        flash_page_program(0, 1, &blank);
    }
    flash_write_enable();
    flash_erase_chip(0);
    flash_read(0, 1, &blank);
    if (blank != ERASED) {
        flash_write_enable();
        flash_erase_chip(1);
        flash_read(0, 1, &blank);
        if (blank != ERASED)
            return 1;
    }
    return 0;
}

/* MEASURED B1:B2B4, 47 B. MS2131 spi_nor_flash.c:_spi_read */
/* ---- MS2131 0xDC1C. flash_read that skips the transfer for len 0. */
void spi_read(unsigned long addr, unsigned int len, unsigned char *buf)
{
    if (len)
        flash_read(addr, len, buf);
}

/* MEASURED REMOVED BY THE LINKER: its constants lie in ?CO?SPI_NOR_FLASH between those of its
 * neighbours in b31s: b31s-cal, with it in the file, binds ?CO?SPI_NOR_FLASH at 27CF for its
 * nine readers. MS2131 spi_nor_flash.c:flash_write_disable */
/* REMOVED BY THE LINKER: write disable, template 0xF6CF 04. Its exchange is the second
 * site of 0x8E61, whose only caller in the image is 0xD6CE. */
void flash_write_disable(void)
{
    unsigned char cmd[1] = { SPINOR_OP_WRDI };

    spi_cs_low();
    spi_flash_exchange(cmd, 1);
    flash_cs_release();
}

/* MEASURED B1:B5C9, 3 B. MS2131 spi_nor_flash.c:flash_cs_release */
/* ---- MS2131 0xF105. Deselect; this ends the command. */
void flash_cs_release(void)
{
    spi_cs = 1;
}

/* MEASURED B1:B5CC, 104 B. MS2131 spi_nor_flash.c:_flash_page_program */
/* ---- MS2131 0xBCB0. Program len bytes at addr, within one page, and wait for it. */
void flash_page_program(unsigned long addr, unsigned int len, unsigned char *buf)
{
    unsigned char cmd[4] = { SPINOR_OP_PP, 0, 0, 0 };

    cmd[1] = addr >> 16;
    cmd[2] = addr >> 8;
    cmd[3] = addr;
    spi_cs_low();
    spi_flash_exchange(cmd, sizeof cmd);
    spi_flash_exchange(buf, len);
    flash_cs_release();
    while (flash_read_status(SPI_SR_REG1) & SR_WIP)
        ;
}

/* MEASURED B1:B634, 3 B. MS2131 spi_nor_flash.c:spi_cs_low */
/* ---- MS2131 0xF102. Chip select is active low on P2.2. */
void spi_cs_low(void)
{
    spi_cs = 0;
}

/* MEASURED B1:B67D, 83 B. MS2131 spi_nor_flash.c:_flash_erase_sector */
/* ---- MS2131 0xC733. Erase the 4K sector holding addr and wait for it. */
void flash_erase_sector(unsigned long addr)
{
    unsigned char cmd[4] = { SPINOR_OP_BE_4K, 0, 0, 0 };

    cmd[1] = addr >> 16;
    cmd[2] = addr >> 8;
    cmd[3] = addr;
    spi_cs_low();
    spi_flash_exchange(cmd, sizeof cmd);
    flash_cs_release();
    while (flash_read_status(SPI_SR_REG1) & SR_WIP)
        ;
}

/* MEASURED B1:B491, 102 B. MS2131 spi_nor_flash.c:_flash_erase_block */
/* ---- MS2131 0xB7B6. Bit 31 of the address is not address, it is the half block flag: 0x52 is
 * the 32K block erase, 0xD8 the 64K one. 0x94EA flips it to retry at the other size. */
void flash_erase_block(unsigned long addr)
{
    unsigned char cmd[4] = { SPINOR_OP_SE, 0, 0, 0 };

    cmd[0] = (addr & BLOCK_32K) ? SPINOR_OP_BE_32K : SPINOR_OP_SE;
    cmd[1] = addr >> 16;
    cmd[2] = addr >> 8;
    cmd[3] = addr;
    spi_cs_low();
    spi_flash_exchange(cmd, sizeof cmd);
    flash_cs_release();
    while (flash_read_status(SPI_SR_REG1) & SR_WIP)
        ;
}

/* MEASURED B1:B6D6, 47 B. MS2131 spi_nor_flash.c:_flash_erase_chip */
/* ---- MS2131 0xD6CE. 0xC7 and 0x60 are the two chip erase opcodes SPI NOR vendors split
 * between; the template holds 0xC7, so alt == 0 means "as templated". */
void flash_erase_chip(unsigned char alt)
{
    unsigned char cmd[1] = { SPINOR_OP_CHIP_ERASE };

    cmd[0] = alt ? NOR_OP_CHIP_ERASE_60    : SPINOR_OP_CHIP_ERASE;
    spi_cs_low();
    spi_flash_exchange(cmd, 1);
    flash_cs_release();
    while (flash_read_status(SPI_SR_REG1) & SR_WIP)
        ;
}

/* MEASURED B1:B2E3, 94 B. MS2131 spi_nor_flash.c:_flash_read */
/* ---- MS2131 0xBF68. Plain read, no dummy byte. */
void flash_read(unsigned long addr, unsigned int len, unsigned char *buf)
{
    unsigned char cmd[4] = { SPINOR_OP_READ, 0, 0, 0 };

    cmd[1] = addr >> 16;
    cmd[2] = addr >> 8;
    cmd[3] = addr;
    spi_cs_low();
    spi_flash_exchange(cmd, sizeof cmd);
    spi_flash_read(buf, len);
    flash_cs_release();
}

/* MEASURED REMOVED BY THE LINKER: its constants lie in ?CO?SPI_NOR_FLASH between those of its
 * neighbours in b31s: b31s-cal, with it in the file, binds ?CO?SPI_NOR_FLASH at 27CF for its
 * nine readers. MS2131 spi_nor_flash.c:flash_fast_read */
/* REMOVED BY THE LINKER: fast read, template 0xF6E1 0B 00 00 00 00, the address and one
 * dummy byte. Its five byte copy and flash_reset's two byte copy are the two sites of
 * 0x8EB0, which leaves the length load at the site because the lengths differ. Its
 * pointer parameter is the third site that makes C51 lift 0x8E7F. */
void flash_fast_read(unsigned long addr, unsigned int len, unsigned char *buf)
{
    unsigned char cmd[5] = { SPINOR_OP_READ_FAST, 0, 0, 0, 0 };

    cmd[1] = addr >> 16;
    cmd[2] = addr >> 8;
    cmd[3] = addr;
    spi_cs_low();
    spi_flash_exchange(cmd, sizeof cmd);
    spi_flash_read(buf, len);
    flash_cs_release();
}

/* MEASURED REMOVED BY THE LINKER: its constants lie in ?CO?SPI_NOR_FLASH between those of its
 * neighbours in b31s: b31s-cal, with it in the file, binds ?CO?SPI_NOR_FLASH at 27CF for its
 * nine readers. MS2131 spi_nor_flash.c:flash_reset */
/* REMOVED BY THE LINKER: reset enable then reset, template 0xF6E6 66 99, each in its own
 * chip select cycle. Its two one byte exchanges are the two sites of 0x8EB9.
 * MEASURED: a busy poll after the reset moves the pair out of the segment. */
void flash_reset(void)
{
    unsigned char cmd[2] = { SPINOR_OP_SRSTEN, SPINOR_OP_SRST };

    spi_cs_low();
    spi_flash_exchange(&cmd[0], 1);
    flash_cs_release();
    spi_cs_low();
    spi_flash_exchange(&cmd[1], 1);
    flash_cs_release();
}

/* MEASURED REMOVED BY THE LINKER: its constants lie in ?CO?SPI_NOR_FLASH between those of its
 * neighbours in b31s: b31s-cal, with it in the file, binds ?CO?SPI_NOR_FLASH at 27CF for its
 * nine readers. MS2131 spi_nor_flash.c:flash_read_mfr_id */
/* REMOVED BY THE LINKER: read manufacturer and device id, template 0xF6E8 90 00 00 00.
 * Its two calls on the one buffer are the two sites of 0x8E58. */
unsigned int flash_read_mfr_id(void)
{
    unsigned char id[4] = { NOR_OP_REMS, 0, 0, 0 };

    spi_cs_low();
    spi_flash_exchange(id, sizeof id);
    spi_flash_read(id, SPI_REMS_ID_LEN);
    flash_cs_release();
    return ((unsigned int)id[0] << 8) | id[1];
}

/* MEASURED B1:B789, 79 B. MS2131 spi_nor_flash.c:spi_flash_read_id */
/* ---- MS2131 0xC200. JEDEC id: manufacturer, memory type, capacity. */
unsigned long spi_flash_read_id(void)
{
    unsigned char id[3] = { SPINOR_OP_RDID, 0, 0 };

    spi_cs_low();
    spi_flash_exchange(id, 1);
    spi_flash_read(id, SPI_RDID_LEN);
    flash_cs_release();
    return ((unsigned long)id[0] << 24) | ((unsigned long)id[1] << 16) | id[2];
}

/* MEASURED REMOVED BY THE LINKER: its constants lie in ?CO?SPI_NOR_FLASH between those of its
 * neighbours in b31s: b31s-cal, with it in the file, binds ?CO?SPI_NOR_FLASH at 27CF for its
 * nine readers. MS2131 spi_nor_flash.c:flash_read_sfdp */
/* REMOVED BY THE LINKER: one byte of the SFDP table, template 0xF6EF 5A 00 00, the opcode
 * and the high address bytes. The low address byte goes out on its own and the read takes
 * the dummy byte with the data. Its two calls on the one buffer are the two sites of
 * 0x8E98; its three byte copy enters 0x8E42 at 0x8E46, an entry no live code calls. */
unsigned char flash_read_sfdp(unsigned char addr)
{
    unsigned char cmd[3] = { SPINOR_OP_RDSFDP, 0, 0 };

    spi_cs_low();
    spi_flash_exchange(cmd, sizeof cmd);
    spi_flash_exchange(&addr, 1);
    spi_flash_read(cmd, SPI_SFDP_LEN);
    flash_cs_release();
    return cmd[1];
}

/* MEASURED B1:B70B, 92 B. MS2131 spi_nor_flash.c:_flash_read_to_usbram */
/* ---- MS2131 0xC145. The read command again, with the data going to the USB RAM window. */
void flash_read_to_usbram(unsigned long addr, unsigned int len)
{
    unsigned char cmd[4] = { SPINOR_OP_READ, 0, 0, 0 };

    cmd[1] = addr >> 16;
    cmd[2] = addr >> 8;
    cmd[3] = addr;
    spi_cs_low();
    spi_flash_exchange(cmd, sizeof cmd);
    spi_flash_stream(len);
    flash_cs_release();
}

/* MEASURED B1:D52C, 190 B. MS2131 spi_nor_flash.c:_flash_write */
/* ---- MS2131 0x8C67. Page splitting write: the first chunk is what is left of the current 256
 * byte page, every later one a whole page.
 *
 * The mask, not a cast, is load bearing in the first statement: 0x100 - (addr & 0xff)
 * gives CLR A / CLR C, 0x100 - (unsigned char)addr gives CLR C / CLR A. */
void flash_write(unsigned long addr, unsigned int len, unsigned char *buf)
{
    unsigned int n;

    n = SPI_NOR_PAGE - (addr & (SPI_NOR_PAGE - 1));
    if (len <= n)
        n = len;
    for (;;) {
        flash_write_enable();
        flash_page_program(addr, n, buf);
        if (len == n) {
            /* ROUND 92. The label is never branched to and emits nothing. It stops C51
             * folding `if (c) return;` into the inverted test that jumps to the shared
             * epilogue, so the return stays inline and the 16 bit equality gets
             * CJNE A,AR6 / CJNE A,AR7 / RET as the image has it, where every other spelling
             * (rounds 71 to 91, all C51 builds, OPTIMIZE 0 to 11) gives XRL / JNZ / XRL / JZ. */
        no_fold:
            return;
        }
        buf += n;
        addr += n;
        len -= n;
        if (len > SPI_NOR_PAGE)
            n = SPI_NOR_PAGE;
        else
            n = len;
    }
}

/* MEASURED B1:D66D, 29 B. MS2131 spi_nor_flash.c:_flash_read_if_any */
/* ---- MS2131 0xE727. flash_read_to_usbram that skips the transfer for len 0. */
void flash_read_if_any(unsigned long addr, unsigned int len)
{
    if (len)
        flash_read_to_usbram(addr, len);
}

/* REMOVED BY THE LINKER, KEPT FOR ?C?LILDXDATA: MS2131 spi_nor_flash.c:flash_addr_next. */
/* MEASURED sole pull-in of ?C?LILDXDATA (C:1626..165A, 53 B) in b30s, which C51L.LIB
 * keeps with no live caller; LX51 REMOVEUNUSED deletes flash_addr_next after pulling the
 * library module. */
unsigned long flash_addr_next(unsigned long xdata *addr)
{
    return ++*addr;
}
