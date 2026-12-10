/* MS2131 firmware, matching reconstruction: the SPI NOR flash command layer.
 *
 * THE VENDOR MODULE M_8E08 (round 108 partition, work/analysis/88), built as one file. The
 * serial flash hangs off the 8051 with its chip select on P2.2, driven by hand (0xF102
 * CLR P2.2, 0xF105 SETB P2.2); the bytes move through 0x992C (exchange), 0x9DE9 (read into
 * a buffer) and 0xC789 (read into the USB RAM window). Every command copies its opcode out
 * of a CODE template, so the opcodes name the functions:
 *
 *     0xF6CA 05              read status         0xD41E  flash_read_status
 *     0xF6CB 01 00 00        write status        removed flash_write_status
 *     0xF6CE 06              write enable        0xEADA  flash_write_enable
 *     0xF6CF 04              write disable       removed flash_write_disable
 *     0xF6D0 02 00 00 00     page program        0xBCB0  flash_page_program
 *     0xF6D4 20 00 00 00     sector erase 4K     0xC733  flash_erase_sector
 *     0xF6D8 d8 00 00 00     block erase 64K     0xB7B6  flash_erase_block
 *     0xF6DC c7              chip erase          0xD6CE  flash_erase_chip
 *     0xF6DD 03 00 00 00     read                0xBF68  flash_read
 *     0xF6E1 0b 00 00 00 00  fast read           removed flash_fast_read
 *     0xF6E6 66 99           reset               removed flash_reset
 *     0xF6E8 90 00 00 00     manufacturer id     removed flash_read_mfr_id
 *     0xF6EC 9f 00 00        JEDEC id            0xC200  spi_flash_read_id
 *     0xF6EF 5a 00 00        SFDP                removed flash_read_sfdp
 *     0xF6F2 03 00 00 00     read to USB RAM     0xC145  flash_read_to_usbram
 *
 * C51 lays the initialisers down in declaration order, so this table IS the source order
 * of the first fifteen functions, and it accounts for every byte of 0xF6CA..0xF6F5.
 *
 * ROWS. Seventeen functions, three tails C51 lifted inside their own function, and the 203
 * byte common block segment it lifts out of the module:
 *
 *     0xD41E flash_read_status        0xC200 spi_flash_read_id
 *     0xEADA flash_write_enable       0xC145 flash_read_to_usbram
 *     0xBCB0 flash_page_program       0x94EA flash_erase_block_checked, tail 0x9596
 *     0xC733 flash_erase_sector       0xB2D1 flash_erase_sector_checked, tail 0xB338
 *     0xB7B6 flash_erase_block        0xBBDF flash_erase_chip_checked, tail 0xBC31
 *     0xD6CE flash_erase_chip         0x8C67 flash_write
 *     0xBF68 flash_read               0xDC1C spi_read
 *     0xF102 spi_cs_low               0xE727 flash_read_if_any
 *     0xF105 flash_cs_release
 *
 *     0x8E08  Com, 203 bytes, 28 entries, all at their image offsets, deficit 0:
 *             8E08 8E0B 8E17 8E1B 8E22 8E25 8E26 8E2E 8E32 8E39 8E42 8E4D 8E51 8E58
 *             8E61 8E68 8E6F 8E7F 8E88 8E89 8E8F 8E98 8EA1 8EA9 8EB0 8EB9 8EC0 8EC9
 *             and 0x8E46, an entry of 0x8E42 that only the removed flash_read_sfdp called.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, for every row.
 *   LARGE    parameters and locals live in XDATA blocks and callers fill the callee's
 *            block, which is what the image does at every call (0x8C67 writes 0x10FC and
 *            0x10FE, flash_page_program's len and buf). SMALL builds a different segment.
 *   9        the common blocks exist only from 9 up (work/analysis/57); 10 and 11 build the
 *            same segment, 8 builds none. SIZE builds a different segment.
 *   OMF2     0x94EA, 0xB2D1, 0xB7B6 and 0xD6CE miss without it. Under OMF2 a conditional
 *            expression is lowered as preset then skip, MOV R7,#dflt / JZ / MOV R7,#alt,
 *            which is the image's shape at 0xB7D3 and 0xD6E6.
 *   C51VER(956) builds the identical segment; nothing here picks the compiler build.
 *   0xD6CE was recorded CODE SMALL and 0xE727 OPTIMIZE(8,SIZE) before; both match here.
 *
 * REMOVED BY THE LINKER. Six functions below were in the vendor's module and are not in
 * the image: LX51 REMOVEUNUSED dropped them and kept the Com segment and the constant pool
 * they share with the rest. Each is marked on its first line with the blocks it left. What
 * the image fixes about them: the template bytes above, four blocks with no caller at all
 * (0x8E58, 0x8E98, 0x8EB0, 0x8EB9), the missing second site of 0x8E42 and of 0x8E61, and
 * where each block sits in the segment, because C51 cuts blocks in order of the bytes they
 * save, ties to the earlier site.
 * MEASURED: leaving out any one of the six changes the segment. A seventh, flash_addr_next,
 * is last and leaves only the library module it pulls in.
 * MEASURED: not fixed by the image: return expressions, and whether flash_write_status polls
 * busy or takes one int. Those are written the way the module's live functions are written.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY.
 *   flash_write carries a label no one jumps to. It stops C51 folding `if (c) return;`
 *       into a branch to the shared epilogue, which is what the image does not do (round
 *       92, kept at the function).
 *   spi_cs_low and flash_cs_release are defined LAST. Defined above their callers, C51
 *       knows they touch no register and lifts MOVX @DPTR,A / LCALL spi_cs_low /
 *       MOV R3,#1 out of the five command builders, a block the image does not have.
 *   Names: 0xDC1C and 0xE727 keep spi_read and flash_read_if_any, the names every caller
 *       outside this module already uses for them.
 *   The per wrapper scratch byte is a local in each erase wrapper, not one static. The linker
 *       overlays the three back onto 0x1A85 and 0x1177 while C51 treats them as three
 *       objects, which is what cuts 0x8E22 after its constant bytes and leaves the two
 *       pointer immediates inline. An SDCC port would write one static and be right about
 *       the hardware and wrong about the bytes (work/analysis/16 section 20).
 */

sfr  P2 = 0xA0;
sbit spi_cs = P2 ^ 2;

/* JEDEC SPI NOR opcodes. SPINOR_OP_ names are Linux include/linux/mtd/spi-nor.h's; the
 * NOR_OP_ ones are not in it: 0x35 and 0x15 read status registers 2 and 3 (Winbond; Linux
 * calls 0x35 RDCR), 0x60 is the other chip erase opcode, 0x90 the manufacturer and device id
 * read. */
#define SPINOR_OP_WRSR          0x01    /* write status registers 1..2 (WRSR) */
#define SPINOR_OP_PP            0x02    /* page program (up to 256 B within one page) */
#define SPINOR_OP_READ          0x03    /* read data bytes (24-bit addr, no dummy byte) */
#define SPINOR_OP_WRDI          0x04    /* write disable (WRDI) */
#define SPINOR_OP_RDSR          0x05    /* read status register 1 (SR1; bit 0 = WIP) */
#define SPINOR_OP_WREN          0x06    /* write enable (WREN; required before program/erase) */
#define SPINOR_OP_READ_FAST     0x0B    /* fast read (24-bit addr + 1 dummy byte) */
#define NOR_OP_RDSR3            0x15    /* read status register 3 (Winbond RDSR3) */
#define SPINOR_OP_BE_4K         0x20    /* 4 KB sector erase */
#define NOR_OP_RDSR2            0x35    /* read status register 2 (Winbond RDSR2 / RDCR) */
#define SPINOR_OP_BE_32K        0x52    /* 32 KB half-block erase */
#define SPINOR_OP_RDSFDP        0x5A    /* read SFDP table (24-bit addr + 1 dummy byte) */
#define NOR_OP_CHIP_ERASE_60    0x60    /* alternate chip erase opcode */
#define SPINOR_OP_SRSTEN        0x66    /* software reset enable (must precede 0x99) */
#define NOR_OP_REMS             0x90    /* read manufacturer + device ID (REMS) */
#define SPINOR_OP_SRST          0x99    /* software reset (separate CS# cycle after 0x66) */
#define SPINOR_OP_RDID          0x9F    /* read 3-byte JEDEC ID (mfr, type, log2 size) */
#define SPINOR_OP_CHIP_ERASE    0xC7    /* chip erase */
#define SPINOR_OP_SE            0xD8    /* 64 KB block erase */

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

extern void spi_flash_exchange(unsigned char *buf, unsigned int len); /* 0x992C */
extern void spi_flash_read(unsigned char *buf, unsigned int len);   /* 0x9DE9 */
extern void spi_flash_stream(unsigned int len);                     /* 0xC789 */

void spi_cs_low(void);
void flash_cs_release(void);

/* ---- 0xD41E. reg 1, 2, 3 read status register 1, 2, 3: opcode 05, 35 or 15. Every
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

/* REMOVED BY THE LINKER: write status, template 0xF6CB 01 00 00. Its three byte copy is
 * the second site of 0x8E42, whose only caller in the image is 0xC200. */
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

/* ---- 0xEADA. WREN, required before every program and erase. */
void flash_write_enable(void)
{
    unsigned char cmd[1] = { SPINOR_OP_WREN };

    spi_cs_low();
    spi_flash_exchange(cmd, 1);
    flash_cs_release();
}

/* REMOVED BY THE LINKER: write disable, template 0xF6CF 04. Its exchange is the second
 * site of 0x8E61, whose only caller in the image is 0xD6CE. */
void flash_write_disable(void)
{
    unsigned char cmd[1] = { SPINOR_OP_WRDI };

    spi_cs_low();
    spi_flash_exchange(cmd, 1);
    flash_cs_release();
}

/* ---- 0xBCB0. Program len bytes at addr, within one page, and wait for it. */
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

/* ---- 0xC733. Erase the 4K sector holding addr and wait for it. */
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

/* ---- 0xB7B6. Bit 31 of the address is not address, it is the half block flag: 0x52 is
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

/* ---- 0xD6CE. 0xC7 and 0x60 are the two chip erase opcodes SPI NOR vendors split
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

/* ---- 0xBF68. Plain read, no dummy byte. */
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

/* ---- 0xC200. JEDEC RDID (0x9F): returns (mfr << 24) | (mem_type << 16) | cap_code
 * (capacity in bytes = 1UL << cap_code; see spi_flash_probe.c). */
unsigned long spi_flash_read_id(void)
{
    unsigned char id[3] = { SPINOR_OP_RDID, 0, 0 };

    spi_cs_low();
    spi_flash_exchange(id, 1);
    spi_flash_read(id, SPI_RDID_LEN);
    flash_cs_release();
    return ((unsigned long)id[0] << 24) | ((unsigned long)id[1] << 16) | id[2];
}

/* REMOVED BY THE LINKER: one byte of the SFDP table, template 0xF6EF 5A 00 00, the opcode
 * and the high address bytes. The low address byte goes out on its own and the read takes
 * the dummy byte (cmd[0]) with the data (cmd[1]). Its two calls on the one buffer are the
 * two sites of 0x8E98; its three byte copy enters 0x8E42 at 0x8E46, an entry no live code
 * calls. */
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

/* ---- 0xC145. The read command again, with the data going to the USB RAM window. */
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

/* ---- 0x94EA. Erase a 64K block and prove it, retrying as a 32K block: a block that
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

/* ---- 0xB2D1. The same proof for one 4K sector with a 0x55 marker. Nonzero on failure. */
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

/* ---- 0xBBDF. The chip wide proof, byte 0 as the witness and 0x5A as the marker, trying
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

/* ---- 0x8C67. Page splitting write: the first chunk is what is left of the current 256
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

/* ---- 0xDC1C. flash_read that skips the transfer for len 0. */
void spi_read(unsigned long addr, unsigned int len, unsigned char *buf)
{
    if (len)
        flash_read(addr, len, buf);
}

/* ---- 0xE727. flash_read_to_usbram that skips the transfer for len 0. */
void flash_read_if_any(unsigned long addr, unsigned int len)
{
    if (len)
        flash_read_to_usbram(addr, len);
}

/* ---- 0xF102. Chip select is active low on P2.2. */
void spi_cs_low(void)
{
    spi_cs = 0;
}

/* ---- 0xF105. Deselect; this ends the command. */
void flash_cs_release(void)
{
    spi_cs = 1;
}

/* REMOVED BY THE LINKER: the one reader of ?C?LILDXDATA (0x11AE, 53 bytes), which the image
 * keeps with no LCALL or LJMP to any entry, here and in 7 sister images. ++ on an XDATA long
 * is what emits it. Chosen: the file (one of the modules with removed long code), the name,
 * and that the long is an address advanced through a pointer.
 * MEASURED: it is a site of no common block; the segment is the same with or without it. */
unsigned long flash_addr_next(unsigned long xdata *addr)
{
    return ++*addr;
}
