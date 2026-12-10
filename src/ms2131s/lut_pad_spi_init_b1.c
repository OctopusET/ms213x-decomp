/* GUESS: the S object lut_pad_spi_init_b1.c, bank 1 (work/link/b31s/groups.txt). Members in
 * definition order; of them only those b31s-cal places EXACT, WEAK or RELOC
 * (work/decomp/b31s/cal.tsv), copied from src/ms2131 (lut_pad_spi_init.c). */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

/* JPEG quantisation tables: ITU-T T.81 Annex K tables K.1 and K.2, scaled by the IJG
 * quality formula, in zigzag order. One row per quality: luma[64], the chroma table id 1,
 * chroma[0..62]. */
#define QS(q)      ((q) < 50 ? 5000 / (q) : 200 - 2 * (q))
#define QV(v, q)   (((v) * QS(q) + 50) / 100)
#define Q(v, q)    (QV(v, q) < 1 ? 1 : QV(v, q) > 255 ? 255 : QV(v, q))
#define LUMA(q) \
 Q(16,q),Q(11,q),Q(12,q),Q(14,q),Q(12,q),Q(10,q),Q(16,q),Q(14,q),Q(13,q),Q(14,q),Q(18,q),Q(17,q),Q(16,q),Q(19,q),Q(24,q),Q(40,q), \
 Q(26,q),Q(24,q),Q(22,q),Q(22,q),Q(24,q),Q(49,q),Q(35,q),Q(37,q),Q(29,q),Q(40,q),Q(58,q),Q(51,q),Q(61,q),Q(60,q),Q(57,q),Q(51,q), \
 Q(56,q),Q(55,q),Q(64,q),Q(72,q),Q(92,q),Q(78,q),Q(64,q),Q(68,q),Q(87,q),Q(69,q),Q(55,q),Q(56,q),Q(80,q),Q(109,q),Q(81,q),Q(87,q), \
 Q(95,q),Q(98,q),Q(103,q),Q(104,q),Q(103,q),Q(62,q),Q(77,q),Q(113,q),Q(121,q),Q(112,q),Q(100,q),Q(120,q),Q(92,q),Q(101,q),Q(103,q),Q(99,q)
#define CHROMA63(q) \
 Q(17,q),Q(18,q),Q(18,q),Q(24,q),Q(21,q),Q(24,q),Q(47,q),Q(26,q),Q(26,q),Q(47,q),Q(99,q),Q(66,q),Q(56,q),Q(66,q),Q(99,q),Q(99,q), \
 Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q), \
 Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q), \
 Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q)
#define ROW(q) { LUMA(q), 1, CHROMA63(q) }
unsigned char code lut128[4][128] = { ROW(75), ROW(55), ROW(35), ROW(25) };

extern void spi_flash_master_init(void);        /* C:7F95, lut_pad_spi_init.c */

/* MEASURED B1:B7EB, 3 B, slot 55 (C:0257). New: LJMP C:7F95 spi_flash_master_init; called by
 * usb_app.c's three mode log functions (C:3A55 and C:3A8D) and directly inside bank 1 by
 * usb_desc_stage (ACALL at B1:B095). */
/* GUESS the name: the image holds none. */
void spi_flash_init_api(void)
{
    spi_flash_master_init();
}

/* MEASURED B1:CF8A, 43 B. MS2131 lut_pad_spi_init.c:_lut128_load */
/* MS2131 0xE0C0. Load the encoder's quantisation tables at one quality: reset the table index,
 * then stream the row through the data port. The row address is recomputed inside the
 * loop, which is what indexing a two dimensional code array gives. */
void lut128_load(unsigned char row)
{
    unsigned char i;

    XBYTE[MJPEG_QTAB_INDEX] = 0;
    for (i = 0; i < sizeof lut128[0]; i++)
        XBYTE[MJPEG_QTAB_DATA] = lut128[row][i];
}

/* GUESS the function names flash_read_api, flash_write_api and flash_erase_api: the image
 * holds none. */
extern void spi_read(unsigned long addr, unsigned int len, unsigned char *buf);
extern void flash_write(unsigned long addr, unsigned int len, unsigned char *buf);
extern unsigned char flash_erase_sector_checked(unsigned long addr);

/* MEASURED B1:D4F9, 23 B, slot 56 (C:025C). New: bank 1 veneer forwarding to spi_read
 * (len and buf copied from X:1B94 to X:1E67, LJMP B1:B2B4) for usb_app.c mode log reads. */
void flash_read_api(unsigned long addr, unsigned int len, unsigned char *buf)
{
    spi_read(addr, len, buf);
}

/* MEASURED B1:D510, 28 B, slot 57 (C:0261). New: bank 1 veneer forwarding to flash_write
 * (len and buf copied to X:1186, falls into flash_write at B1:D52C). */
void flash_write_api(unsigned long addr, unsigned int len, unsigned char *buf)
{
    flash_write(addr, len, buf);
}

/* MEASURED B1:B7EE, 2 B, slot 58 (C:0266). New: bank 1 veneer (AJMP B1:B407) to
 * flash_erase_sector_checked for COMMON callers (main.c, usb_app.c). */
unsigned char flash_erase_api(unsigned long addr)
{
    return flash_erase_sector_checked(addr);
}

#ifdef MS2131S_ZNXC006
sfr SPIM_CFG  = 0xC7;
sfr SPIM_CTRL = 0xCA;
#define PIN_MUX_SPI             0x10
#define SPIM_CTRL_DIV_KEEP      0xFC    /* keep [7:2], clear divider [1:0] */
#define SPIM_CFG_DIV_MODE_KEEP  0xF0    /* keep [7:4], clear mode [3:2] + divider [1:0] */
#define SPI_DIV_HI_MASK         0x0C
#define SPI_DIV_HI_SHIFT        2
#define SPI_DIV_LO_MASK         0x03
#define SPI_MODE_MASK           0x03
#define SPI_MODE_SHIFT          2
/* INFERRED 1 B XDATA at X:1ED1 between new_b1ab12.c (X:1ED0) and spi_nor_flash.c
 * (flash_write_enable X:1ED2, flash_erase_chip_checked X:1ED3). */
unsigned char xdata spi_cfg_pad_1ed1;

/* MEASURED z6 B1:DBBE, 38 B own (40 B folded), slot 59 (C:026B).
 * Configures the SPI master clock divider and mode for z6 flash OSD reads (note 93 s2.1):
 *   PIN_MUX[4]     = 1          enable SPI pad mux on GPIO2..5
 *   SPIM_CTRL[1:0] = div[3:2]   upper 2 bits of 4-bit clock divider
 *   SPIM_CFG[1:0]  = div[1:0]   lower 2 bits of 4-bit clock divider
 *   SPIM_CFG[3:2]  = mode[1:0]  SPI clock polarity/phase mode
 * Then calls spi_flash_init_api() to raise CS# and finish controller setup. */
void spi_flash_cfg_init(unsigned char div, unsigned char mode)
{
    XBYTE[PIN_MUX] |= PIN_MUX_SPI;              /* route GPIO2..5 to SPI master */
    SPIM_CTRL &= SPIM_CTRL_DIV_KEEP;            /* clear divider bits [3:2] */
    SPIM_CFG  &= SPIM_CFG_DIV_MODE_KEEP;        /* clear mode [3:2] and divider [1:0] */
    SPIM_CTRL |= (div & SPI_DIV_HI_MASK) >> SPI_DIV_HI_SHIFT;
    SPIM_CFG  |= (div & SPI_DIV_LO_MASK);
    SPIM_CFG  |= (mode & SPI_MODE_MASK) << SPI_MODE_SHIFT;
    spi_flash_init_api();
}
#endif

extern void i2c_bus_clear(void);

/* MEASURED B1:D36D, 2 B, slot 59 (C:026B). New: bank 1 veneer (AJMP B1:D1EC i2c_bus_clear);
 * called from COMMON by codec_init (C:3428). */
/* GUESS the name: the image holds none. */
void i2c_bus_clear_api(void)
{
    i2c_bus_clear();
}

extern void timer0_start(void);
extern void timer1_start(void);

/* MEASURED B1:D5F3, 6 B, slot 60 (C:0270). New: bank 1 helper starting both 8051 timers
 * after cpu_clock_set() (LCALL C:7AC0, LJMP C:7AF2); called by board_init (C:30DB). */
/* GUESS the name: the image holds none. */
void timers_start(void)
{
    timer0_start();
    timer1_start();
}

extern unsigned long spi_flash_read_id(void);

/* MEASURED B1:D5F9, 116 B. MS2131 usb_event_ring.c:spi_flash_size_bytes */
/* ---- MS2131 0xB1E0. The SPI NOR size in bytes from the JEDEC RDID capacity byte, log2 of the size:
 * 0x10 to 0x18 are 64 KiB to 16 MiB, anything else 0. Its caller at 0x2477 stores the long at
 * 0x1A7D and keeps (size >> 16) at 0x12B7, the count of 64 KiB erase blocks, which is why this
 * returns bytes. */
unsigned long spi_flash_size_bytes(void)
{
    switch ((unsigned char)spi_flash_read_id()) {
    case 0x10: return 0x00010000UL;   /* 64 KiB */
    case 0x11: return 0x00020000UL;   /* 128 KiB */
    case 0x12: return 0x00040000UL;   /* 256 KiB */
    case 0x13: return 0x00080000UL;   /* 512 KiB */
    case 0x14: return 0x00100000UL;   /* 1 MiB */
    case 0x15: return 0x00200000UL;   /* 2 MiB */
    case 0x16: return 0x00400000UL;   /* 4 MiB */
    case 0x17: return 0x00800000UL;   /* 8 MiB */
    case 0x18: return 0x01000000UL;   /* 16 MiB */
    default:   return 0;
    }
}

