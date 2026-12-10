/* MS2131 firmware, matching reconstruction: the bit banged I2C master and the audio codec load.
 *
 * THE VENDOR'S MODULE M_D35B (round 108 partition, work/analysis/88), without 0xEC12/0xEC19:
 * those are the second delay of cpu_clock.c, the module whose Com segment 0xE3BA is cut from
 * them. This driver only calls it. C51 cuts one Com function per unit.
 * MEASURED: this file and cpu_clock.c compiled as one unit give one 155 byte Com that occurs
 * nowhere in the image, which holds the two segments apart, as MS2130-CLEAN-FIRMWARE and
 * ms2130_code.bin do.
 *
 * Each line is a GPIO: P2.n its pin data, P3.n its direction, 1 = input (note 93 2.1).
 * Releasing a line is `dir = 1` and pulling it down is `data = 0; dir = 0`; the ack and the
 * data bits are read from the pin.
 * One half bit period, i2c_half (DATA 0x2F, 5, M_housekeeping's), paces every edge.
 *
 * ROWS. Five functions, the two tails C51 lifts inside them, and the Com segment:
 *
 *     0xCA27  codec_load_init_table   79   24 register writes to the codec at 0x20
 *     0xD51E  i2c_write_reg           56   tail 0xD556, 7
 *     0xB347  i2c_send_byte          104   tail 0xB3AF, 13
 *     0xEB72  i2c_bb_start            23
 *     0xEB89  i2c_bb_stop             23
 *     0xD35B  Com, 65 bytes, every entry at its offset, deficit 0:
 *             +00 0xD35B   9  spill dev, then a 16 bit second argument        7 sites
 *             +09 0xD364  14  load a buffer pointer, post increment it        4 sites
 *             +17 0xD372  12  load a buffer pointer, store R7 through it      3 sites
 *             +23 0xD37E   9  a 16 bit count less one, for a compare          3 sites,
 *                                                                               one inline
 *             +2C 0xD387   7  clock line low, R7 = i2c_half                   3 sites
 *             +33 0xD38E   7  spill a 16 bit third argument                   3 sites
 *             +3A 0xD395   7  spill a byte third argument, zero the next      3 sites
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED), no REGFILE, for every row.
 * MEASURED: on this file:
 *   LARGE    parameters and locals live in the XDATA overlay, which is the image's own
 *            shape: 0xD51E spills dev, reg and val to 0x1AA8, and 0xD35B, 0xD38E and 0xD395
 *            are nothing but such spills. SMALL cuts a 13 byte segment, COMPACT an 85 byte
 *            one, and both miss 0xCA27, 0xD51E and 0xB347.
 *   9        OPTIMIZE(8) cuts no block, and 0xD51E and 0xB347 miss.
 *   SPEED    (9,SIZE) cuts a 64 byte segment and misses both tails. 10, 11, OMF2 and
 *            C51VER(956) build the same 65 bytes and every row; V9.59 and V9.60a miss 0xB347.
 *
 * REMOVED BY THE LINKER. Nine functions below are not in the image. The segment proves that
 * their SITES existed: C51 lifts a run only when it saves bytes, n*(c-3)-(c+1) for n sites of
 * a c byte run, and lays the runs out largest saving first, a tie to the earlier first site.
 * The image's order bounds the site counts.
 * MEASURED: on this file:
 *     0xD387 and 0xD38E and 0xD395 (c 6) need 3 sites each to be cut at all, saving 2, and
 *         tie in that order, so a 0xD387 site comes first and a 0xD38E site before any
 *         0xD395 site;
 *     0xD37E (c 8) must reach 2: 3 sites, 6. 0xD372 (c 12) then 3 sites, 14, and 0xD364
 *         (c 13) at least 3, 16;
 *     0xD364 is cut without the MOV A,R7 / LJMP ?C?CSTPTR that follows it in a read loop,
 *         so at least one of its sites is not a store.
 * The rest follows from the shapes chosen here, not from the image: each buffer read, *buf++
 * in the loop and *buf last, holds a 0xD364 and a 0xD372 site, so 0xD364 has the three
 * reads' sites plus the one that is not a store, 4, saving 26, and 0xD35B (c 8) then needs
 * 7, a tie at 26 won by its earlier first site. One of the three 0xD37E sites, in
 * i2c_read_buf16, is counted by C51 but left inline; see there.
 * The image holds 2 sites of 0xD387 and 1 of 0xD395 and none of the rest.
 *
 * Three of the nine are alive in MS2130-CLEAN-FIRMWARE, whose Com segment is the same 65
 * bytes with 0xD38E and 0xD395 swapped (0xAF16): i2c_recv_byte 0xA72A, i2c_read_reg16
 * 0xAAD0, i2c_write_reg16 0xB120. Compiled in this file all three are byte for byte the
 * MS2130 code apart from link fixups, as are i2c_bb_start, i2c_bb_stop and i2c_write_reg
 * (0xCBDA, 0xCBF1, 0xB5F2). i2c_read_buf is the shape the V2.0.27 library keeps alive for
 * its second bus (0xB1DB in MS2131_LIB_V2_0_27_Demo). The other five are CHOSEN to carry the
 * sites the counts above need, written the way the live functions are: those functions,
 * their names, return values and the transaction around the sites are in no image. The
 * names of all nine are chosen.
 *
 * MEASURED: each removal breaks the segment:
 *     i2c_recv_byte           0xD387 is not cut (2 sites)
 *     i2c_read                0xD37E is not cut
 *     i2c_read_buf            0xD37E and 0xD38E are not cut
 *     i2c_read_buf16          0xD37E and 0xD38E are not cut
 *     i2c_write_buf16         0xD364 fuses with the store into one 17 byte block, 0xD38E
 *                             is not cut
 *     i2c_read_reg16          0xD364 is laid out before 0xD35B
 *     i2c_read_reg16_word     0xD364 is laid out before 0xD35B
 *     i2c_write_reg16         0xD395 is not cut, 0xD364 before 0xD35B
 *     i2c_write_reg16_check   0xD395 is not cut, 0xD364 before 0xD35B
 * The file order is chosen within what the ties need: the send and receive first, the buffer
 * functions before any byte-spilling one.
 * MEASURED: with i2c_write_reg and the codec load ahead of the buffer functions, 0xD395 is
 * laid out before 0xD38E, the order of the three MS2130 images that hold this segment
 * (MS2130-CLEAN-FIRMWARE 0xAF16, ms2130_code.bin 0xAE74, ms2130_sample_20230221 0xADFC).
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY.
 *   i2c_send_byte and i2c_recv_byte declare their counters `data`: the image keeps them in
 *       DATA 0x39.. while the parameter sits in the XDATA overlay (0x1AAC).
 *   The && chain in i2c_write_reg is what makes C51 stop at the first byte not acked, and
 *       lift the MOVX A,@DPTR / MOV R7,A / LCALL / MOV A,R7 tail 0xD556 from two of its three
 *       sends.
 *
 * MS2131_LIB2027: a second bus, the loop out sink's DDC on P0.0/P0.1 (directions P1.0/P1.1),
 * carries the sink EDID read that ours does on the 0xFD8x DDC master (work/analysis/90). Its
 * functions are the ddc_bb_* copies at the end; they alone are linked: ddc_bb_start 0xEDE3,
 * ddc_bb_stop 0xEDFA, ddc_bb_send_byte 0xB437 (tail 0xB49F), ddc_bb_recv_byte 0xC83F,
 * ddc_bb_read_buf 0xB1DB, ddc_bb_write_ptr 0xE736, ddc_bb_bus_clear 0xC997 (tail 0xC9D4), and
 * i2c_half_select 0xF114, whose module is not established. The codec load is gone. Com
 * 0xBE6C, 100 bytes, nine blocks, both buses' sites:
 *             0xBE6C  17  *buf++ = R7, the store now inside the block
 *             0xBE7D  15  spill dev, reg16, len; 0xBE81 the dev, reg, len tail
 *             0xBE8C  12  *buf = R7
 *             0xBE98  15  spill dev, reg16, val, zero the next
 *             0xBEA7   9  len - 1, sites 1 and 2
 *             0xBEB0   9  len - 1, sites 3 and 4; the fifth, ddc_bb_read_buf's, stays inline
 *             0xBEB9   7  P2/P3 clock line low
 *             0xBEC0   9  spill dev, reg, zero the next
 *             0xBEC9   7  P0/P1 clock line low
 * C51 lifts a len - 1 run two sites at a time and leaves the rest inline, so the two equal
 * blocks need five sites. As in ours, the removed functions on both buses are CHOSEN to give
 * this segment byte for byte.
 * MEASURED: (work/scratch/lib2027b/i2c_bitbang_c/exact.py): i2c_read returns its last byte,
 * i2c_read_reg16 and i2c_write_reg16_check give way to i2c_read_reg and i2c_read_reg_word,
 * and the P2/P3 bus gets a bus clear of its own, which ranks its clock-low block before the
 * P0/P1 one.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"

sfr P2 = 0xA0;
sfr P3 = 0xB0;
sbit sda     = P2 ^ 3;
sbit scl     = P2 ^ 4;
sbit sda_dir = P3 ^ 3;
sbit scl_dir = P3 ^ 4;
#ifdef MS2131_LIB2027
sfr P0 = 0x80;
sfr P1 = 0x90;
sbit ddc_sda     = P0 ^ 0;
sbit ddc_scl     = P0 ^ 1;
sbit ddc_sda_dir = P1 ^ 0;
sbit ddc_scl_dir = P1 ^ 1;
#endif

#define I2C_RD          0x01    /* the address byte's R/W bit */
#define I2C_ACK_POLLS   2       /* 1 unit waits for the slave to ack */
#define CODEC_I2C_ADDR  0x20    /* 8 bit write address; the codec is unknown (00-CORRECTIONS B5) */
#define CODEC_GAP       10      /* spin2 counts */
#define PIN_MUX_ALT     0x80    /* pin_mux_select.c: another function of the SPI pads */

extern unsigned char data i2c_half;            /* 0x2F, housekeeping_and_timer0.c */

/* 0x1B93, 24 register/value pairs, defined with the USB descriptors in usb_app.c */
extern unsigned char xdata codec_reg_table[24][2];

extern void delay_units_copy(unsigned char n);  /* 0xEC19 */

unsigned char i2c_write_reg(unsigned char dev, unsigned char reg, unsigned char val);
unsigned char i2c_write_reg16(unsigned char dev, unsigned int reg, unsigned char val);
unsigned char i2c_read_reg16(unsigned char dev, unsigned int reg);

/* ---- 0xEB72. START: data pulled down while the clock is high, then the clock down. */
void i2c_bb_start(void)
{
    sda_dir = 1;
    scl_dir = 1;
    delay_units_copy(i2c_half);
    sda = 0;
    sda_dir = 0;
    delay_units_copy(i2c_half);
    scl = 0;
    scl_dir = 0;
}

/* ---- 0xEB89. STOP: data released while the clock is high. */
void i2c_bb_stop(void)
{
    sda = 0;
    sda_dir = 0;
    delay_units_copy(i2c_half);
    scl_dir = 1;
    delay_units_copy(i2c_half);
    sda_dir = 1;
    delay_units_copy(i2c_half);
}

/* ---- 0xB347. One byte out MSB first, then the ack: two 1 unit waits for the slave to pull
 * the line down. Returns 1 when it did. The clock pulse, half a period either side, is the
 * tail 0xB3AF; the falling edge is 0xD387. */
unsigned char i2c_send_byte(unsigned char byte)
{
    unsigned char data i;
    unsigned char data err;
    unsigned int data polls;

    err = 0;
    for (i = 0; i < 8; i++) {
        if (byte & 0x80) {          /* MSB first */
            sda_dir = 1;
        } else {
            sda = 0;
            sda_dir = 0;
        }
        delay_units_copy(i2c_half);
        scl_dir = 1;
        delay_units_copy(i2c_half);
        scl = 0;
        scl_dir = 0;
        delay_units_copy(i2c_half);
        byte = byte * 2;
    }
    sda_dir = 1;
    delay_units_copy(i2c_half);
    scl_dir = 1;
    delay_units_copy(i2c_half);
    polls = 0;
    while (sda && polls < I2C_ACK_POLLS) {
        polls++;
        delay_units(1);
    }
    if (!sda)
        err = 1;
    scl = 0;
    scl_dir = 0;
    delay_units_copy(i2c_half);
    return err;
}

/* REMOVED BY THE LINKER: one byte in, MSB first; ack unless last. The third site of 0xD387.
 * MS2130-CLEAN-FIRMWARE 0xA72A, byte for byte. Chosen: the name. */
unsigned char i2c_recv_byte(unsigned char last)
{
    unsigned char data i;
    unsigned char data v;

    v = 0;
    sda_dir = 1;
    for (i = 0; i < 8; i++) {
        v = v * 2;
        scl_dir = 1;
        delay_units_copy(i2c_half);
        v |= sda;
        scl = 0;
        scl_dir = 0;
        delay_units_copy(i2c_half);
    }
    if (!last) {
        sda = 0;
        sda_dir = 0;
    } else {
        sda_dir = 1;
    }
    delay_units_copy(i2c_half);
    scl_dir = 1;
    delay_units_copy(i2c_half);
    scl = 0;
    scl_dir = 0;
    sda_dir = 1;
    delay_units_copy(i2c_half);
    return v;
}

/* REMOVED BY THE LINKER: sites of 0xD35B (dev, len spill), 0xD37E, 0xD364 and 0xD372. A
 * read with no register address. Chosen: the function, its name and its transaction. */
#ifdef MS2131_LIB2027
/* lib: the last byte is returned, not stored, so 0xBE8C ranks below the spill 0xBE7D */
unsigned char i2c_read(unsigned char dev, unsigned int len, unsigned char *buf)
{
    unsigned int i;
    unsigned char v = 0;

    i2c_bb_start();
    if (i2c_send_byte(dev | I2C_RD)) {
        for (i = 0; i < len - 1; i++)
            *buf++ = i2c_recv_byte(0);
        v = i2c_recv_byte(1);
    }
    i2c_bb_stop();
    return v;
}
#else
/* Non-lib build: stores the final NACKed byte into *buf instead of returning it (site of 0xD372). */
void i2c_read(unsigned char dev, unsigned int len, unsigned char *buf)
{
    unsigned int i;

    i2c_bb_start();
    if (i2c_send_byte(dev | I2C_RD)) {
        for (i = 0; i < len - 1; i++)
            *buf++ = i2c_recv_byte(0);
        *buf = i2c_recv_byte(1);
    }
    i2c_bb_stop();
}
#endif

/* REMOVED BY THE LINKER: sites of 0xD38E (dev, reg, len spill), 0xD37E, 0xD364 and 0xD372.
 * The shape of the library's second bus read at 0xB1DB in MS2131_LIB_V2_0_27_Demo. Chosen:
 * the name. */
void i2c_read_buf(unsigned char dev, unsigned char reg, unsigned int len, unsigned char *buf)
{
    unsigned int i;

    i2c_bb_start();
    if (i2c_send_byte(dev) && i2c_send_byte(reg)) {
        i2c_bb_start();
        if (i2c_send_byte(dev | I2C_RD)) {
            for (i = 0; i < len - 1; i++)
                *buf++ = i2c_recv_byte(0);
            *buf = i2c_recv_byte(1);
        }
    }
    i2c_bb_stop();
}

/* REMOVED BY THE LINKER: sites of 0xD35B and 0xD38E (dev, reg16, len spill), 0xD37E, 0xD364
 * and 0xD372. Chosen: the function, its name and its transaction, i2c_read_buf with a 16 bit
 * register address as i2c_write_reg16 is to i2c_write_reg.
 *
 * Its 0xD37E site is counted but not called: the listing keeps this len - 1 inline, MOVX /
 * ADD / MOV R7,A / MOV DPTR,#len, and the two LCALLs of 0xD37E are in i2c_read and
 * i2c_read_buf.
 * MEASURED: this loop alone written for (i = 1; i < len; i++) and C51 no longer cuts
 * 0xD37E, a 56 byte segment. */
void i2c_read_buf16(unsigned char dev, unsigned int reg, unsigned int len, unsigned char *buf)
{
    unsigned int i;

    i2c_bb_start();
    if (i2c_send_byte(dev) && i2c_send_byte(reg >> 8) && i2c_send_byte(reg)) {
        i2c_bb_start();
        if (i2c_send_byte(dev | I2C_RD)) {
            for (i = 0; i < len - 1; i++)
                *buf++ = i2c_recv_byte(0);
            *buf = i2c_recv_byte(1);
        }
    }
    i2c_bb_stop();
}

/* REMOVED BY THE LINKER: sites of 0xD35B and 0xD38E (dev, reg16, len spill) and of 0xD364
 * followed by a load, not a store. Chosen: the function, its name and its transaction, the
 * write twin of i2c_read_buf16. */
unsigned char i2c_write_buf16(unsigned char dev, unsigned int reg, unsigned int len, unsigned char *buf)
{
    unsigned int i;

    i2c_bb_start();
    if (!i2c_send_byte(dev) || !i2c_send_byte(reg >> 8) || !i2c_send_byte(reg)) {
        i2c_bb_stop();
        return 0;
    }
    for (i = 0; i < len; i++)
        if (!i2c_send_byte(*buf++))
            break;
    i2c_bb_stop();
    return i == len;
}

#ifndef MS2131_LIB2027 /* lib: replaced by i2c_read_reg, an 8 bit register address */
/* REMOVED BY THE LINKER: site of 0xD35B. MS2130-CLEAN-FIRMWARE 0xAAD0, byte for byte, with
 * its send tail. Chosen: the name. */
unsigned char i2c_read_reg16(unsigned char dev, unsigned int reg)
{
    unsigned char val = 0;

    i2c_bb_start();
    if (i2c_send_byte(dev) && i2c_send_byte(reg >> 8) && i2c_send_byte(reg)) {
        i2c_bb_start();
        if (i2c_send_byte(dev | I2C_RD))
            val = i2c_recv_byte(1);
    }
    i2c_bb_stop();
    return val;
}
#endif

/* REMOVED BY THE LINKER: a site of 0xD35B, one of the seven its rank needs. Chosen: the
 * function, its name and its transaction, a 16 bit value from a 16 bit register. */
unsigned int i2c_read_reg16_word(unsigned char dev, unsigned int reg)
{
    unsigned int val = 0;

    i2c_bb_start();
    if (i2c_send_byte(dev) && i2c_send_byte(reg >> 8) && i2c_send_byte(reg)) {
        i2c_bb_start();
        if (i2c_send_byte(dev | I2C_RD)) {
            val = i2c_recv_byte(0) << 8;
            val |= i2c_recv_byte(1);
        }
    }
    i2c_bb_stop();
    return val;
}

/* ---- 0xD51E. START, device, register, value, STOP. 1 when all three were acked. */
unsigned char i2c_write_reg(unsigned char dev, unsigned char reg, unsigned char val)
{
    unsigned char ok = 0;

    i2c_bb_start();
    if (i2c_send_byte(dev) && i2c_send_byte(reg) && i2c_send_byte(val))
        ok = 1;
    i2c_bb_stop();
    return ok;
}

/* REMOVED BY THE LINKER: sites of 0xD35B and 0xD395. MS2130-CLEAN-FIRMWARE 0xB120, byte for
 * byte, with its send tail. Chosen: the name. */
unsigned char i2c_write_reg16(unsigned char dev, unsigned int reg, unsigned char val)
{
    unsigned char ok = 0;

    i2c_bb_start();
    if (i2c_send_byte(dev) && i2c_send_byte(reg >> 8) && i2c_send_byte(reg) && i2c_send_byte(val))
        ok = 1;
    i2c_bb_stop();
    return ok;
}

#ifndef MS2131_LIB2027 /* lib: replaced by i2c_read_reg_word */
/* REMOVED BY THE LINKER: sites of 0xD35B and 0xD395, a second (dev, reg16, byte) function
 * with its first local zeroed. Chosen: the function, its name and what it does. */
unsigned char i2c_write_reg16_check(unsigned char dev, unsigned int reg, unsigned char val)
{
    unsigned char ok = 0;

    if (i2c_write_reg16(dev, reg, val) && i2c_read_reg16(dev, reg) == val)
        ok = 1;
    return ok;
}
#endif

#ifndef MS2131_LIB2027 /* lib: no codec load, main does not call it */
/* ---- 0xCA27. 0xF01F bit 7 cleared, a second function of the SPI pads whose meaning is not
 * established (note 93 2.1); then every register/value pair goes to the codec at 0x20,
 * CODEC_GAP spin2 counts apart. */
void codec_load_init_table(void)
{
    unsigned char i, n;

    XBYTE[PIN_MUX] &= ~PIN_MUX_ALT;
    n = sizeof(codec_reg_table) / sizeof(codec_reg_table[0]);
    for (i = 0; i < n; i++) {
        i2c_write_reg(CODEC_I2C_ADDR, codec_reg_table[i][0], codec_reg_table[i][1]);
        spin2(CODEC_GAP);
    }
}
#endif

#ifdef MS2131_LIB2027
/* lib only, REMOVED BY THE LINKER: i2c_read_reg and i2c_read_reg_word are the sites of 0xBEC0
 * (dev, reg, zero the next). Chosen: the functions and their names. */
unsigned char i2c_read_reg(unsigned char dev, unsigned char reg)
{
    unsigned char val = 0;

    i2c_bb_start();
    if (i2c_send_byte(dev) && i2c_send_byte(reg)) {
        i2c_bb_start();
        if (i2c_send_byte(dev | I2C_RD))
            val = i2c_recv_byte(1);
    }
    i2c_bb_stop();
    return val;
}

/* lib only, REMOVED BY THE LINKER: read a 16 bit big-endian register value from an 8 bit
 * register address (ACK high byte, NACK low byte). Second site of 0xBEC0 (dev, reg, zero
 * the next); function and name chosen. */
unsigned int i2c_read_reg_word(unsigned char dev, unsigned char reg)
{
    unsigned int val = 0;

    i2c_bb_start();
    if (i2c_send_byte(dev) && i2c_send_byte(reg)) {
        i2c_bb_start();
        if (i2c_send_byte(dev | I2C_RD)) {
            val = i2c_recv_byte(0) << 8;
            val |= i2c_recv_byte(1);
        }
    }
    i2c_bb_stop();
    return val;
}

/* lib only, REMOVED BY THE LINKER: ddc_bb_bus_clear on this bus. Its clock-low site ties
 * 0xBEB9 with 0xBEC9 at four sites, and the earlier first site lays 0xBEB9 first. */
void i2c_bus_clear(void)
{
    unsigned char data i;

    i = 0;
    scl_dir = 1;
    sda_dir = 1;
    delay_units_copy(i2c_half);
    sda = 0;
    sda_dir = 0;
    delay_units_copy(i2c_half);
    scl = 0;
    scl_dir = 0;
    delay_units_copy(i2c_half);
    sda_dir = 1;
    delay_units_copy(i2c_half);
    for (i = 0; i < 9; i++) {
        scl_dir = 1;
        delay_units_copy(i2c_half);
        scl = 0;
        scl_dir = 0;
        delay_units_copy(i2c_half);
    }
    scl_dir = 1;
    delay_units_copy(i2c_half);
    sda = 0;
    sda_dir = 0;
    delay_units_copy(i2c_half);
    scl = 0;
    scl_dir = 0;
    delay_units_copy(i2c_half);
    scl_dir = 1;
    delay_units_copy(i2c_half);
    sda_dir = 1;
    delay_units_copy(i2c_half);
}

/* ---- The sink DDC bus: the functions above on the P0/P1 pins. ddc_bb_read_buf16,
 * ddc_bb_write_reg and ddc_bb_write_reg16 are REMOVED BY THE LINKER, CHOSEN for their sites:
 * 0xBE7D, 0xBE98, the fourth len - 1 site. */

/* lib 0xEDE3. Sink DDC (P0.0/P0.1) START condition: release both lines, pull SDA low while
 * SCL is high, then pull SCL low (mirror of i2c_bb_start). */
void ddc_bb_start(void)
{
    ddc_sda_dir = 1;
    ddc_scl_dir = 1;
    delay_units_copy(i2c_half);
    ddc_sda = 0;
    ddc_sda_dir = 0;
    delay_units_copy(i2c_half);
    ddc_scl = 0;
    ddc_scl_dir = 0;
}

/* lib 0xEDFA. Sink DDC (P0.0/P0.1) STOP condition: pull SDA low, release SCL high, then
 * release SDA high (mirror of i2c_bb_stop). */
void ddc_bb_stop(void)
{
    ddc_sda = 0;
    ddc_sda_dir = 0;
    delay_units_copy(i2c_half);
    ddc_scl_dir = 1;
    delay_units_copy(i2c_half);
    ddc_sda_dir = 1;
    delay_units_copy(i2c_half);
}

/* lib 0xB437, tail 0xB49F. Clock one byte out MSB first on the sink DDC bus (P0.0/P0.1),
 * release SDA, and poll up to I2C_ACK_POLLS for slave ACK (low). Returns 1 if acked
 * (mirror of i2c_send_byte). */
unsigned char ddc_bb_send_byte(unsigned char byte)
{
    unsigned char data i;
    unsigned char data err;
    unsigned int data polls;

    err = 0;
    for (i = 0; i < 8; i++) {
        if (byte & 0x80) {
            ddc_sda_dir = 1;
        } else {
            ddc_sda = 0;
            ddc_sda_dir = 0;
        }
        delay_units_copy(i2c_half);
        ddc_scl_dir = 1;
        delay_units_copy(i2c_half);
        ddc_scl = 0;
        ddc_scl_dir = 0;
        delay_units_copy(i2c_half);
        byte = byte * 2;
    }
    ddc_sda_dir = 1;
    delay_units_copy(i2c_half);
    ddc_scl_dir = 1;
    delay_units_copy(i2c_half);
    polls = 0;
    while (ddc_sda && polls < I2C_ACK_POLLS) {
        polls++;
        delay_units(1);
    }
    if (!ddc_sda)
        err = 1;
    ddc_scl = 0;
    ddc_scl_dir = 0;
    delay_units_copy(i2c_half);
    return err;
}

/* lib 0xC83F. Clock one byte in MSB first on the sink DDC bus (P0.0/P0.1); drive ACK low
 * when last == 0 or leave SDA released (NACK) when last != 0 (mirror of i2c_recv_byte). */
unsigned char ddc_bb_recv_byte(unsigned char last)
{
    unsigned char data i;
    unsigned char data v;

    v = 0;
    ddc_sda_dir = 1;
    for (i = 0; i < 8; i++) {
        v = v * 2;
        ddc_scl_dir = 1;
        delay_units_copy(i2c_half);
        v |= ddc_sda;
        ddc_scl = 0;
        ddc_scl_dir = 0;
        delay_units_copy(i2c_half);
    }
    if (!last) {
        ddc_sda = 0;
        ddc_sda_dir = 0;
    } else {
        ddc_sda_dir = 1;
    }
    delay_units_copy(i2c_half);
    ddc_scl_dir = 1;
    delay_units_copy(i2c_half);
    ddc_scl = 0;
    ddc_scl_dir = 0;
    ddc_sda_dir = 1;
    delay_units_copy(i2c_half);
    return v;
}

/* lib only, REMOVED BY THE LINKER: read len bytes from a 16 bit big-endian register on the
 * sink DDC bus (ACK bytes 0..len-2, NACK last). Chosen for its Com sites (0xBE7D spill,
 * fourth len - 1 site 0xBEB0, *buf++ = R7 0xBE6C, *buf = R7 0xBE8C). */
void ddc_bb_read_buf16(unsigned char dev, unsigned int reg, unsigned int len, unsigned char *buf)
{
    unsigned int i;

    ddc_bb_start();
    if (ddc_bb_send_byte(dev) && ddc_bb_send_byte(reg >> 8) && ddc_bb_send_byte(reg)) {
        ddc_bb_start();
        if (ddc_bb_send_byte(dev | I2C_RD)) {
            for (i = 0; i < len - 1; i++)
                *buf++ = ddc_bb_recv_byte(0);
            *buf = ddc_bb_recv_byte(1);
        }
    }
    ddc_bb_stop();
}

/* lib 0xB1DB: the sink EDID read, hdmi_tx_ddc.c. The last len - 1 site, left inline. */
void ddc_bb_read_buf(unsigned char dev, unsigned char reg, unsigned int len, unsigned char *buf)
{
    unsigned int i;

    ddc_bb_start();
    if (ddc_bb_send_byte(dev) && ddc_bb_send_byte(reg)) {
        ddc_bb_start();
        if (ddc_bb_send_byte(dev | I2C_RD)) {
            for (i = 0; i < len - 1; i++)
                *buf++ = ddc_bb_recv_byte(0);
            *buf = ddc_bb_recv_byte(1);
        }
    }
    ddc_bb_stop();
}

/* lib only, REMOVED BY THE LINKER: write one byte to an 8 bit register on the sink DDC bus;
 * returns 1 when all three bytes are acked. Chosen for its 0xBE9C Com tail site (0xBE98). */
unsigned char ddc_bb_write_reg(unsigned char dev, unsigned char reg, unsigned char val)
{
    unsigned char ok = 0;

    ddc_bb_start();
    if (ddc_bb_send_byte(dev) && ddc_bb_send_byte(reg) && ddc_bb_send_byte(val))
        ok = 1;
    ddc_bb_stop();
    return ok;
}

/* lib only, REMOVED BY THE LINKER: write one byte to a 16 bit big-endian register on the
 * sink DDC bus; returns 1 when all four bytes are acked. Chosen for its 0xBE98 Com site. */
unsigned char ddc_bb_write_reg16(unsigned char dev, unsigned int reg, unsigned char val)
{
    unsigned char ok = 0;

    ddc_bb_start();
    if (ddc_bb_send_byte(dev) && ddc_bb_send_byte(reg >> 8) && ddc_bb_send_byte(reg)
        && ddc_bb_send_byte(val))
        ok = 1;
    ddc_bb_stop();
    return ok;
}

/* lib 0xE736: START, device, one byte, no STOP; the E-DDC segment pointer before the read's
 * repeated START. 1 when both were acked. */
bit ddc_bb_write_ptr(unsigned char dev, unsigned char ptr)
{
    bit ok = 0;

    ddc_bb_start();
    if (ddc_bb_send_byte(dev) && ddc_bb_send_byte(ptr))
        ok = 1;
    return ok;
}

/* lib 0xC997, tail 0xC9D4: START, nine clock pulses with the data line released, STOP; frees
 * a sink that holds the data line low mid byte. usb_desc_stage calls it once. */
void ddc_bb_bus_clear(void)
{
    unsigned char data i;

    i = 0;
    ddc_scl_dir = 1;
    ddc_sda_dir = 1;
    delay_units_copy(i2c_half);
    ddc_sda = 0;
    ddc_sda_dir = 0;
    delay_units_copy(i2c_half);
    ddc_scl = 0;
    ddc_scl_dir = 0;
    delay_units_copy(i2c_half);
    ddc_sda_dir = 1;
    delay_units_copy(i2c_half);
    for (i = 0; i < 9; i++) {
        ddc_scl_dir = 1;
        delay_units_copy(i2c_half);
        ddc_scl = 0;
        ddc_scl_dir = 0;
        delay_units_copy(i2c_half);
    }
    ddc_scl_dir = 1;
    delay_units_copy(i2c_half);
    ddc_sda = 0;
    ddc_sda_dir = 0;
    delay_units_copy(i2c_half);
    ddc_scl = 0;
    ddc_scl_dir = 0;
    delay_units_copy(i2c_half);
    ddc_scl_dir = 1;
    delay_units_copy(i2c_half);
    ddc_sda_dir = 1;
    delay_units_copy(i2c_half);
}

/* lib 0xF114: the half bit period for both buses, 15 (sel 0) or 3 (sel 1) delay units. */
void i2c_half_select(unsigned char sel)
{
    switch (sel) {
    case 0:
        i2c_half = 15;
        break;
    case 1:
        i2c_half = 3;
        break;
    }
}
#endif
