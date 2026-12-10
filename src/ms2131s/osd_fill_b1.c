/* SDRAM solid-fill DMA engine driver for MS2131S_ZNXC006 (BANK1, slot 85).
 *
 * Drives the S-series 32-bit SDRAM solid-fill DMA block at 0xF120..0xF12A (Logo builds
 * only: src/ms2131s/README.md, work/link/z6/groups.txt, work/analysis/97-the-s-parts-first-map.md
 * section 6). Used by osd_logo.c (osd_logo_draw_step row 0) to clear NV12 Y/UV or YUY2
 * frame buffers before blitting the no-signal splash bitmap.
 *
 * Register map (little-endian 24-bit word count/base and 32-bit fill pattern):
 *   0xF120        ctrl/status (write 0x03 to start, poll bit 1 busy, write 0x00 to clear)
 *   0xF121..F123  24-bit count of 32-bit SDRAM words to fill
 *   0xF124..F126  24-bit starting 32-bit word address in SDRAM
 *   0xF127..F12A  32-bit fill data word (bytes 0..3)
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952).
 */
#ifdef MS2131S_ZNXC006
#include <absacc.h>
#include "ms213x.h"

#define SDRAM_FILL_CTRL     0xF120
#define SDRAM_FILL_CNT_0    0xF121
#define SDRAM_FILL_CNT_1    0xF122
#define SDRAM_FILL_CNT_2    0xF123
#define SDRAM_FILL_ADDR_0   0xF124
#define SDRAM_FILL_ADDR_1   0xF125
#define SDRAM_FILL_ADDR_2   0xF126
#define SDRAM_FILL_DATA_0   0xF127
#define SDRAM_FILL_DATA_1   0xF128
#define SDRAM_FILL_DATA_2   0xF129
#define SDRAM_FILL_DATA_3   0xF12A

#define SDRAM_FILL_START       0x03
#define SDRAM_FILL_BUSY        0x02
#define SDRAM_FILL_TIMEOUT     250      /* spin2(1) polls (~250 ms) */
#define SDRAM_FILL_CNT_MASK    0x00FFFFFFUL
#define SDRAM_FILL_OK          0
#define SDRAM_FILL_ERR_ZERO    1
#define SDRAM_FILL_ERR_TIMEOUT 2

/* MEASURED B1:DD3B, 210 B own (213 B folded), slot 85 (C:02ED).
 * Fills count 32-bit SDRAM words starting at base_addr with fill_word (LE bytes).
 * Returns 0 on success, 1 if 24-bit count is zero, 2 on busy poll timeout. */
unsigned char osd_sdram_fill(unsigned long fill_word, unsigned long count,
                             unsigned long base_addr)
{
    unsigned char timeout;

    timeout = 0;
    if ((count & SDRAM_FILL_CNT_MASK) == 0)     /* hardware count field is 24-bit */
        return SDRAM_FILL_ERR_ZERO;

    /* 32-bit fill pattern (LE byte order: Y0/U/Y1/V or Y0..Y3 / U0..V1) */
    XBYTE[SDRAM_FILL_DATA_0] = (unsigned char)fill_word;
    XBYTE[SDRAM_FILL_DATA_1] = (unsigned char)(fill_word >> 8);
    XBYTE[SDRAM_FILL_DATA_2] = (unsigned char)(fill_word >> 16);
    XBYTE[SDRAM_FILL_DATA_3] = (unsigned char)(fill_word >> 24);

    /* 24-bit transfer length in 32-bit words */
    XBYTE[SDRAM_FILL_CNT_0]  = (unsigned char)count;
    XBYTE[SDRAM_FILL_CNT_1]  = (unsigned char)(count >> 8);
    XBYTE[SDRAM_FILL_CNT_2]  = (unsigned char)(count >> 16);

    /* 24-bit destination base in 32-bit words */
    XBYTE[SDRAM_FILL_ADDR_0] = (unsigned char)base_addr;
    XBYTE[SDRAM_FILL_ADDR_1] = (unsigned char)(base_addr >> 8);
    XBYTE[SDRAM_FILL_ADDR_2] = (unsigned char)(base_addr >> 16);

    /* Kick DMA and wait for busy bit 1 to clear; clear ctrl on completion */
    XBYTE[SDRAM_FILL_CTRL] = SDRAM_FILL_START;
    while (XBYTE[SDRAM_FILL_CTRL] & SDRAM_FILL_BUSY) {
        spin2(1);
        timeout++;
        if (timeout > SDRAM_FILL_TIMEOUT)
            return SDRAM_FILL_ERR_TIMEOUT;
    }
    XBYTE[SDRAM_FILL_CTRL] = 0;
    return SDRAM_FILL_OK;
}
#endif
