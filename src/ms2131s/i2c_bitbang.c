/* GUESS: the S object i2c_bitbang.c, bank 1 (work/link/b31s/groups.txt). Members in definition
 * order; of them only those b31s-cal places EXACT, WEAK or RELOC (work/decomp/b31s/cal.tsv),
 * copied from src/ms2131 (i2c_bitbang.c). */
#include <absacc.h>
#include "ms213x.h"
#include "ms213x_regs.h"

/* Open-drain bit-banged I2C for the external audio codec (CJC8988 at 0x34; note 97 s6):
 * P2 holds pin data (pulled low when driven, sampled on reads), P3 direction (1 = input /
 * release high via pull-up, 0 = output / drive low; note 93 s2.1). */
sfr P2 = 0xA0;
sfr P3 = 0xB0;
sbit sda     = P2 ^ 3;          /* GPIO3: SDA pin data */
sbit scl     = P2 ^ 4;          /* GPIO4: SCL pin data */
sbit sda_dir = P3 ^ 3;          /* GPIO3 direction (1 = release, 0 = drive) */
sbit scl_dir = P3 ^ 4;          /* GPIO4 direction (1 = release, 0 = drive) */
#define I2C_RD          0x01    /* the address byte's R/W bit */
#define I2C_ACK_POLLS   2       /* 1 unit waits for the slave to ack */

/* INFERRED layout name: uvc_controls.c defines i2c_dly (sum 43 < cur_format 58) at DATA 0x2F
 * for MS2131's i2c_half; macro keeps copied function bodies token-equal for tools/s8twin. */
extern unsigned char data i2c_dly;
#define i2c_half i2c_dly

extern void delay_units_copy(unsigned char n);

unsigned char i2c_read_reg(unsigned char dev, unsigned char reg);
unsigned char i2c_write_reg(unsigned char dev, unsigned char reg, unsigned char val);

unsigned char i2c_send_byte(unsigned char byte);
unsigned char i2c_recv_byte(unsigned char last);
void i2c_bb_start(void);
void i2c_bb_stop(void);

/* Forward prototypes for b31s address-order definitions */
void i2c_bus_clear(void);

/* MEASURED B1:D1EC, 34 B. MS2131 i2c_bitbang.c:i2c_bus_clear, edited: the lib2027 branch's
 * text unchanged; the MS2131 build has no such function. */
/* ---- A START, nine clocks with the data line released, a START and a STOP: frees a slave
 * held mid byte. */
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

/* MEASURED B1:D223, 111 B. MS2131 i2c_bitbang.c:_i2c_send_byte */
/* ---- MS2131 0xB347. One byte out MSB first, then the ack: two 1 unit waits for the slave to pull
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

/* MEASURED B1:D2C6, 39 B. MS2131 i2c_bitbang.c:_i2c_read_reg, edited: the lib2027 branch's
 * text unchanged; the MS2131 build has no such function. */
/* ---- Slot 53. START, device, register, START again, device with the read bit, one byte,
 * STOP. 0 when an address byte was not acked. */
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

/* MEASURED B1:D292, 37 B. MS2131 i2c_bitbang.c:_i2c_write_reg */
/* ---- Slot 54. MS2131 0xD51E. START, device, register, value, STOP. 1 when all three were acked. */
unsigned char i2c_write_reg(unsigned char dev, unsigned char reg, unsigned char val)
{
    unsigned char ok = 0;

    i2c_bb_start();
    if (i2c_send_byte(dev) && i2c_send_byte(reg) && i2c_send_byte(val))
        ok = 1;
    i2c_bb_stop();
    return ok;
}

/* MEASURED B1:D2ED, 4 B. MS2131 i2c_bitbang.c:i2c_bb_start */
/* ---- MS2131 0xEB72. START: data pulled down while the clock is high, then the clock down. */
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

/* MEASURED B1:D2F1, 63 B. MS2131 i2c_bitbang.c:_i2c_recv_byte */
/* ---- One byte in, MSB first; ack unless last. MS2131's linker removed it; S links it for
 * i2c_read_reg (ACALL at B1:D2DE). */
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

/* MEASURED B1:D338, 9 B. MS2131 i2c_bitbang.c:i2c_bb_stop */
/* ---- MS2131 0xEB89. STOP: data released while the clock is high. */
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

/* REMOVED BY THE LINKER: copied from src/ms2131/i2c_bitbang.c:i2c_read_reg16. */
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

/* REMOVED BY THE LINKER: copied from src/ms2131/i2c_bitbang.c:i2c_write_reg16. */
unsigned char i2c_write_reg16(unsigned char dev, unsigned int reg, unsigned char val)
{
    unsigned char ok = 0;

    i2c_bb_start();
    if (i2c_send_byte(dev) && i2c_send_byte(reg >> 8) && i2c_send_byte(reg) && i2c_send_byte(val))
        ok = 1;
    i2c_bb_stop();
    return ok;
}

/* REMOVED BY THE LINKER: MS2130 0xB0C7 paged I2C EEPROM write (24C02..24C16); 0x1E54 and
 * 0x1E56 are MS2130 XDATA addresses kept only in removed *DEL* bodies (in b31s those lie in
 * _flash_read's overlay frame 0x1E4C..0x1E58, harmless only via REMOVEUNUSED). */
/* GUESS eeprom_write: invented name for the MS2130 0xB0C7 F14 body. */
void eeprom_write(unsigned int addr, unsigned char val)
{
    if (XBYTE[0x1E54] == 1)
        i2c_write_reg16(XBYTE[0x1E56], addr, val);
    else
        i2c_write_reg(XBYTE[0x1E56] + (unsigned char)((addr & 0xFF00) >> 7), (unsigned char)addr, val);
}

/* REMOVED BY THE LINKER: MS2130 0xBC47 paged I2C EEPROM read (24C02..24C16); uses MS2130 XDATA
 * literals 0x1E54/0x1E56 in removed *DEL* body only. */
/* GUESS eeprom_read: invented name for the MS2130 0xBC47 F14 body. */
unsigned char eeprom_read(unsigned int addr)
{
    if (XBYTE[0x1E54] == 1)
        return i2c_read_reg16(XBYTE[0x1E56], addr);
    else
        return i2c_read_reg(XBYTE[0x1E56] + (unsigned char)((addr & 0xFF00) >> 7), (unsigned char)addr);
}

/* REMOVED BY THE LINKER: MS2130 0xB44F paged EEPROM block write (calls shared helper 0xBEC5). */
/* GUESS eeprom_write_buf: invented name for the MS2130 0xB44F F14 body. */
void eeprom_write_buf(unsigned int addr, unsigned char len, unsigned char *buf)
{
    unsigned char i;

    for (i = 0; i < len; i++)
        eeprom_write(addr + i, buf[i]);
}

/* REMOVED BY THE LINKER: MS2130 0xB984 paged EEPROM block read. */
/* GUESS eeprom_read_buf: invented name for the MS2130 0xB984 F14 body. */
void eeprom_read_buf(unsigned int addr, unsigned char len, unsigned char *buf)
{
    unsigned char i;

    for (i = 0; i < len; i++)
        buf[i] = eeprom_read(addr + i);
}
