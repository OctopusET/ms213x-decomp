/* GUESS: the MS2130S object lut_pad_spi_init_b1.c, bank 1 (work/link/b30s/groups.txt).
 * Copied from src/ms2131s/lut_pad_spi_init_b1.c (src/ms2130s/origin.tsv); holds 512 B raster
 * JPEG quantisation tables (lut128), spi_flash_init_api (b30s B1:BD3B), lut128_load (B1:C442),
 * and slot 36 spi_flash_size_bytes (B1:C5DF). */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

/* JPEG quantisation tables: ITU-T T.81 Annex K tables K.1 and K.2 in raster (row-major)
 * order, scaled by the IJG quality formula. Row 0 uses a custom high-quality 64-byte luma
 * table paired with Q=80 chroma; rows 1..3 are standard K.1 + K.2 at Q=80, Q=65, Q=50. */
#define QS(q)      ((q) < 50 ? 5000 / (q) : 200 - 2 * (q))
#define QV(v, q)   (((v) * QS(q) + 50) / 100)
#define Q(v, q)    (QV(v, q) < 1 ? 1 : QV(v, q) > 255 ? 255 : QV(v, q))

#define LUMA_ROW0 \
     8,  5,  5,  6,  5,  6,  7,  7, \
     7,  7,  7,  7,  9,  8,  9,  9, \
     9,  9,  9,  9,  9,  9,  9,  9, \
     9, 10, 10, 10, 11, 11, 11, 10, \
    10, 10,  9,  9, 10, 10, 11, 11, \
    11, 11, 12, 13, 12, 12, 12, 11, \
    12, 13, 13, 13, 13, 13, 16, 16, \
    16, 16, 19, 19, 20, 24, 24, 29

#define LUMA_RASTER(q) \
    Q(16,q),Q(11,q),Q(10,q),Q(16,q),Q(24,q),Q(40,q),Q(51,q),Q(61,q), \
    Q(12,q),Q(12,q),Q(14,q),Q(19,q),Q(26,q),Q(58,q),Q(60,q),Q(55,q), \
    Q(14,q),Q(13,q),Q(16,q),Q(24,q),Q(40,q),Q(57,q),Q(69,q),Q(56,q), \
    Q(14,q),Q(17,q),Q(22,q),Q(29,q),Q(51,q),Q(87,q),Q(80,q),Q(62,q), \
    Q(18,q),Q(22,q),Q(37,q),Q(56,q),Q(68,q),Q(109,q),Q(103,q),Q(77,q), \
    Q(24,q),Q(35,q),Q(55,q),Q(64,q),Q(81,q),Q(104,q),Q(113,q),Q(92,q), \
    Q(49,q),Q(64,q),Q(78,q),Q(87,q),Q(103,q),Q(121,q),Q(120,q),Q(101,q), \
    Q(72,q),Q(92,q),Q(95,q),Q(98,q),Q(112,q),Q(100,q),Q(103,q),Q(99,q)

#define CHROMA_RASTER(q) \
    Q(17,q),Q(18,q),Q(24,q),Q(47,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q), \
    Q(18,q),Q(21,q),Q(26,q),Q(66,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q), \
    Q(24,q),Q(26,q),Q(56,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q), \
    Q(47,q),Q(66,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q), \
    Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q), \
    Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q), \
    Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q), \
    Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q),Q(99,q)

#define ROW(q) { LUMA_RASTER(q), CHROMA_RASTER(q) }

unsigned char code lut128[4][128] = {
    { LUMA_ROW0, CHROMA_RASTER(80) },
    ROW(80),
    ROW(65),
    ROW(50)
};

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

extern void i2c_bus_clear(void);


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
