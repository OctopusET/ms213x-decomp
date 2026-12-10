/* MS2131 firmware, matching reconstruction: the MJPEG quantisation table load, the F015 and
 * F01D pad bring-up, and the SPI flash master bring-up.
 *
 * ONE VENDOR MODULE (round 113 partition, the placeholder "unsorted/25f1.c"). Com-less.
 *
 *   0xE0C0  lut128_load            43  called by hdmi_input_start (0x7E7C)
 *   0xEE1B  pad_f01d_low_init      17  called by main (0x5509)
 *   0xEEC9  spi_flash_master_init  14  called by usb_desc_stage (0x3F66)
 *   0xF11E  lut128                512  ?CO?, the JPEG quantisation tables lut128_load sends
 *
 * The three share no hardware; the map groups them and no measurement splits them.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE.
 *   LARGE      load bearing for 0xE0C0: SMALL builds 42 bytes.
 *   9, OMF2    chosen, the set of the built modules. 8 and V9.56 give the same bytes.
 *
 * RAM: none. 0xEE1B's SETB 01H and CLR 01H are the bit parameters of 0xEE6F and 0xEE7E
 * (bit 0x01 is in the bit overlay group, work/analysis/91; both callees test it with JNB).
 */
#include <absacc.h>
#include "ms213x_regs.h"

sfr P2 = 0xA0;
sfr P3 = 0xB0;
sbit spi_cs     = P2 ^ 2;       /* GPIO2; P2 is pin data (regmap.md 9, note 93 2.1) */
sbit spi_cs_dir = P3 ^ 2;       /* P3 its direction, 1 = input */

sfr SPIM_CFG  = 0xC7;
sfr SPIM_CMD  = 0xC8;           /* C8.7 is the done flag spi_flash_exchange polls */
sfr SPIM_CTRL = 0xCA;

#define SPIM_CFG_ON     0xD0    /* bits 7, 6, 4, as spi_master.c sets them; meaning unknown */
#define SPIM_CTRL_BURST 0xC0    /* mode bits 7:6, burst off at rest */
#define SPIM_CMD_NEXT   0xC0    /* the value spi_master.c writes after every word */

extern void unit2_enable(bit on);                               /* 0xEE6F */
extern void unit4_enable(bit on);                               /* 0xEE7E */
extern void pad_nibble_set(unsigned char sel, unsigned char v); /* 0xB431 */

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
unsigned char code lut128[4][128] = { ROW(75), ROW(55), ROW(35), ROW(25) };  /* 0xF11E */

/* 0xEEC9. Set GPIO2/SPICS output high, enable SPI master config, clear burst mode, ack CMD
 * (same SFR sequence as the MS91xx host flash bring-up, work/analysis/93-the-ms91xx-host-driver.md 2.1). */
void spi_flash_master_init(void)
{
    spi_cs_dir = 0;
    spi_cs = 1;
    SPIM_CFG |= SPIM_CFG_ON;
    SPIM_CTRL &= ~SPIM_CTRL_BURST;
    SPIM_CMD = SPIM_CMD_NEXT;
}

/* 0xEE1B. The two F015 power gates (ann_sysinit.md 4.4), then the low nibble of F01D
 * through pad_nibble_set, selector 1 (overwritten with 0x82 by hdmi_input_start). */
void pad_f01d_low_init(void)
{
    unit2_enable(1);
    unit4_enable(0);
    pad_nibble_set(1, 6);   /* 0xF01D[3:0]; meaning unknown ('drive' unproven, work/analysis/96) */
}

/* 0xE0C0. Load the encoder's quantisation tables at one quality: reset the table index,
 * then stream the row through the data port. The row address is recomputed inside the
 * loop, which is what indexing a two dimensional code array gives. */
void lut128_load(unsigned char row)
{
    unsigned char i;

    XBYTE[MJPEG_QTAB_INDEX] = 0;
    for (i = 0; i < sizeof lut128[0]; i++)
        XBYTE[MJPEG_QTAB_DATA] = lut128[row][i];
}
