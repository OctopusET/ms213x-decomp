/* MS2131 firmware, matching reconstruction: the HDMI loop out transmitter. Its DDC master and
 * EDID parser, the transmitter shell (the MS7210 SDK's ms7210drv_hd_tx_shell_*), the
 * InfoFrames, the mode apply 0x95A5, and the serial master that reaches the TX PHY.
 *
 * THE VENDOR MODULE M_3A79 (round 108 partition): 34 functions, three in-function tails
 * (0x5FA9 edid_read, 0x717A ddc_read_seg, 0x7C99 ddc_read) and the Com segment
 * 0x3A79..0x3D4E, 81 entries. All 118 rows match; c51unitfit deficit 0.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2 with hdmi_tx_ddc.reg.
 *   LARGE      parameters and most locals live in XDATA frames.
 *   9          the Com segment exists only from 9 up.
 *   OMF2       without it 0x5E14 0x7055 0x7B9D 0xDD7E 0xE116 0xE78E 0xEB42 0xEC6A 0xEE9C miss.
 *   REGFILE    `$0E0008F0 _regModifyDirect`, its true usage. 0xC2B7 keeps its register number
 *              in R1 across serm_mode_select only with it, and only because serm_mode_select
 *              is defined above it: C51 assumes the worst for a callee defined later. No
 *              _DELAY_UNITS record: 0xD49F reloads DPTR after delay_units, which keeps it.
 *
 * FILE ORDER. C51 breaks ties between equal common blocks by the earlier first site.
 * MEASURED: the image fixes this order: serial master first, then (reverse address order of
 * the tail 0x3CF8..0x3D49) InfoFrames, hdmi_mode_apply, hdmi_vsdb_parse, the DDC reads,
 * cea_ext_parse; hd_tx_shell_set_audio_mode above the InfoFrame senders; mode_area between
 * 0xD49F and hd_tx_shell_set_color_depth; ddc_read_byte and ddc_write_byte above ddc_read;
 * the DDC reads above the packet writers; edid_parse_descriptor above edid_raw_read,
 * edid_parse and edid_read; edid_raw_read and edid_parse above edid_read.
 *
 * REMOVED BY THE LINKER. Fourteen functions LX51 dropped are here because the common blocks
 * need their sites: eleven to be cut at all, three (BY BLOCK ORDER ONLY) to be cut in the
 * image's order. Each is marked where it stands with what it constrains and what is chosen.
 * MEASURED: taking each out alone (rows of 118, Com bytes in place of 726; the blocks that
 * change; work/scratch/r114/M_3A79/abl):
 *   mode_area 116, 714; mode_byte12 115, 720; hdmi_tx_reg06_set 117, 718; ddc_read_byte or
 *   ddc_write_byte 115, 701; hdmi_send_packet40 113, 691; hdmi_send_packet60 113, 699;
 *   edid_raw_read 116, 701; edid_parse 110, 657; cea_header_ok 115, 708;
 *   edid_extensions_fetch 116, 710; edid_block1_peek 117, 701; edid_byte, edid_byte7 118, 718.
 * 0x3C08 (packet40/60) has no caller in any build carrying this module (LIB V2.0.27, MS2131S,
 * MS2130S); 0x3CD6 has three in MS2131S_XSKJ001, which give hdmi_tx_reg06_set its body.
 *
 * WRITTEN UNNATURALLY, each for a row or block the natural form misses:
 *   hd_tx_shell_set_audio_bits overwrites its parameter: 0x9631 loads R7 and the body
 *     tests the constant in R5, as the SDK build tests a constant.
 *   serm_pll_program shifts r06_mid and r10_mid without the cast its other fields have;
 *     the cast reverses the OR in the shared tail 0x3CED.
 *   The DDC FIFO is read through a pointer cast, not XBYTE, for 0x3C62's address in R5.
 *   edid_parse_descriptor reads its parameters through pblk, an alias of its own parameter
 *     block, and discards the descriptor fields it reads (rounds 96, 112, 121).
 *   edid_max_mode adds 0 to i (0x8F9C).
 *   cea_ext_parse tests (len = *blk & 0x1F, pos) + len > end: the comma orders the add as
 *     0x6459 has it (round 94; work/scratch/r114/M_3A79/review/var/nocomma.c).
 *   edid_read_extensions returns 0 from a switch with only a default label: the join keeps
 *     the CLR C at 0x976F, which ordinary returns lose (work/scratch/r113/M_3A79/NOTES.md).
 *
 * MS2131 LIB V2.0.27 (DEFINE(MS2131_LIB2027)) reads the sink EDID over the bit banged bus
 * (i2c_bitbang.c), not the DDC master, whose four functions it lacks; work/analysis/90 reads
 * the colour side (the AVI VIC byte). Each function that differs is under #ifdef. Its Com
 * segment is 0x452B..0x4781 and fixes, by the same tie rules, a different file order:
 * serial_master_timing_apply above serm_read16, and edid_raw_read, edid_parse and edid_read
 * below cea_ext_parse. The removed functions there are CHOSEN as here; each says what it
 * places.
 */
#include <absacc.h>
#include <string.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"

/* The module's XDATA, 0x1026-0x1048 in the image, with the two initialisers its ?C_INITSEG
 * records. C51 places these by name sum mod 127 (note 91): 27, 36, 62, 123. */
unsigned char xdata hdmi_unknown;          /* 0x1026: no code in the image names it */
unsigned char xdata hdmi_bank = 0;         /* the SDK's g_u8_hd_tx_channel, never written */
unsigned char xdata infoframe[32];         /* the SDK's arrInfoFrameBuffer */
unsigned char xdata edid_blocks = 0;       /* EDID blocks read, base block included */

/* r is a bank 0 address, 0xFB00 + the MS7210 SDK's shell offset (HD_TX_* in ms213x_regs.h) */
#define TXREG(r)   ((unsigned int)hdmi_bank * 0x100 + (r))
#define TXBYTE(r)  (*(unsigned char xdata *)TXREG(r))

#define SWAP16(x)      (((x) << 8) | ((x) >> 8))
#define PUT16LE(a, v)  do { XBYTE[a] = (v); XBYTE[(a) + 1] = (v) >> 8; } while (0)

/* Both I2C engines: a transfer is polled up to BUS_POLLS times, delay_units(1) apart, until
 * the status field is non zero; BUS_OK means it completed. */
#define BUS_STATUS_MASK  0x03
#define BUS_OK           2
#define BUS_POLLS        5000
#define SERM_ACK         0x03    /* SERIAL_STATUS_ACK value that clears SERM_STATUS */
#define DDC_ACK          0x0C    /* and DDC_STATUS */

#define SERM_GO_READ     0x01
#define SERM_GO_WRITE    0x10

/* SERM_MODE[1:0] around a block of PHY writes; what the values select is unknown */
#define SERM_MODE_FIELD  0x03
#define SERM_MODE_HOLD   1       /* before */
#define SERM_MODE_RUN0   0       /* after, then RUN */
#define SERM_MODE_RUN    2
#define SERM_RUN_DELAY   10      /* delay_units between RUN0 and RUN in hdmi_mode_apply */

/* The MS7210 SDK's HD_AUDIO_MODE_E, HD_AUDIO_RATE_E (the IEC 60958 byte 3 fs codes) and
 * HD_AUDIO_LENGTH_E (ms7210_typedef.h) */
#define HD_AUD_MODE_AUDIO_SAMPLE  0
#define HD_AUD_MODE_HBR           1
#define HD_AUD_MODE_DSD           2
#define HD_AUD_MODE_DST           3
#define HD_AUD_RATE_32K           0x03
#define HD_AUD_RATE_88K2          0x08
#define HD_AUD_RATE_96K           0x0A
#define HD_AUD_RATE_176K4         0x0C
#define HD_AUD_RATE_192K          0x0E
#define HD_AUD_LENGTH_24BITS      2

/* Transmitter register fields, as the SDK's shell functions use them */
#define MISC_ACLK_SEL        0x03    /* HD_TX_MISC_ACLK[1:0], the audio clock source */
#define MISC_ACLK_I2S        0
#define MISC_ACLK_DSD        1
#define MISC_ACLK_SPDIF      3
#define MISC_RST_BIT2        0x04    /* HD_TX_MISC_RST, set for HBR audio; unknown */
#define MISC_CLK_VIDEO_AUDIO 0x05    /* HD_TX_MISC_CLK; which bit is which is unknown */
#define AUDIO_CFG_SPDIF      0x01    /* HD_TX_AUDIO_CFG: S/PDIF data, else I2S */
#define SHELL_DVI            0x01
#define AVMUTE_VIDEO         0x02
#define AVMUTE_AUDIO         0x04
#define MODE_COLOR_SPACE     0xC0
#define MODE_COLOR_SPACE_SHIFT 6
#define MODE_DEEP_COLOR      0x04
#define MODE_COLOR_DEPTH     0x03
#define AUDIO_CH_MASK        0x0F
#define AUDIO_CH_2_EN        0x01    /* 2-channel slot enable masks (MS7210 SDK) */
#define AUDIO_CH_4_EN        0x03
#define AUDIO_CH_6_EN        0x07
#define AUDIO_CH_8_EN        0x0F
#define AUDIO_I2S_LENGTH     0x30
#define AUDIO_I2S_16BIT      0x10
#define AUDIO_RATE_FIELD     0x7F    /* one hot */
#define AUDIO_RATE_SEL_192K  0x01
#define AUDIO_RATE_SEL_96K   0x02
#define AUDIO_RATE_SEL_48K   0x04    /* 44.1 / 48 kHz default */
#define AUDIO_RATE_SEL_176K4 0x08
#define AUDIO_RATE_SEL_88K2  0x10
#define AUDIO_RATE_SEL_32K   0x40
#define AUDIO_RATE_ENABLE    0x80
#define SHELL_STATUS_HPD     0x01
#define SWRST_AUDIO          0x06    /* HD_TX_SHELL_SWRST bits 2:1 */
#define SWRST_AUDIO_FIFO     0x04
#define SWRST_AUDIO_LOGIC    0x02

extern bit  always_false(void);
extern void hd_tx_phy_init(unsigned int clk);    /* 0xCA76 */
extern void hd_tx_shell_reset_enable(bit enable);   /* 0xEE5F */
extern void regModifyDirect(unsigned int addr, unsigned char mask, unsigned char value);

bit  edid_header_check(unsigned char *p);
bit  edid_block_checksum_ok(unsigned char volatile *block);
void ddc_read(unsigned char slave, unsigned char off, unsigned char n, unsigned char *dst);
void ddc_read_seg(unsigned char slave, unsigned char off, unsigned char n, unsigned char *dst);
#ifdef MS2131_LIB2027
extern bit  ddc_bb_write_ptr(unsigned char dev, unsigned char ptr); /* lib 0xE736: no STOP */
extern void ddc_bb_read_buf(unsigned char dev, unsigned char reg, unsigned int len,
                            unsigned char *buf);                    /* lib 0xB1DB */
#endif
void edid_parse_descriptors(unsigned char *edid, struct edid_info *info);
unsigned char edid_parse_descriptor(unsigned char volatile *p, unsigned char n,
                                    unsigned char mode, struct edid_info *out);
bit  cea_ext_parse(unsigned char *ext, struct edid_info *caps);
bit  edid_read_extensions(unsigned char last, bit mapped, unsigned char *dst,
                          struct edid_info *info);
void edid_max_mode(unsigned char *vics, unsigned char n, struct edid_info *caps);
void hdmi_vsdb_parse(unsigned char *vsdb, unsigned char len, struct edid_info *caps);
unsigned char hdmi_vic_scan(unsigned char *p, unsigned char n);
void hdmi_send_avi_infoframe(struct hdmi_info *m);
void hdmi_send_audio_infoframe(struct hdmi_info *m);
void hdmi_send_vendor_infoframe(struct hdmi_info *m);
void hd_tx_shell_init(void);
void hd_tx_shell_set_audio_rate(unsigned char fs_code);
void hd_tx_shell_set_audio_mode(unsigned char mode);
void hd_tx_shell_set_hd_out(bit on);
void hd_tx_shell_set_audio_bits(unsigned char mode);
void hd_tx_shell_set_audio_channels(unsigned char level);
void hd_tx_shell_set_color_depth(unsigned char v);
void hd_tx_shell_set_color_space(unsigned char v);
void serial_master_mode_apply(bit on);
void serm_mode_select(bit on);
void serm_write16(unsigned char reg, unsigned int val);
void serm_pll_program(unsigned int clk);

/* 0xEC54 serm_mode_select: SERM_MODE[1:0] to HOLD, or to RUN0 then RUN, through
 * regModifyDirect. Defined before serm_write16_muxed, which needs its register usage (see
 * DIRECTIVES). */
void serm_mode_select(bit on)
{
    if (on) {
        regModifyDirect(SERM_MODE, SERM_MODE_FIELD, SERM_MODE_RUN0);
        regModifyDirect(SERM_MODE, SERM_MODE_FIELD, SERM_MODE_RUN);
    } else {
        regModifyDirect(SERM_MODE, SERM_MODE_FIELD, SERM_MODE_HOLD);
    }
}

/* 0xEAA4 serial_master_mode_apply: the same through regModify, with a settle between RUN0 and
 * RUN. It brackets the PHY writes of hdmi_mode_apply where the SDK's phy_config powers the
 * PHY and waits 10 ms before it sets the clock. The shared argument setup of the two calls is
 * what 0x3C3D and 0x3C3F lift. */
void serial_master_mode_apply(bit on)
{
    if (on) {
        regModify(SERM_MODE, SERM_MODE_FIELD, SERM_MODE_RUN0);
        delay_units(SERM_RUN_DELAY);
        regModify(SERM_MODE, SERM_MODE_FIELD, SERM_MODE_RUN);
    } else {
        regModify(SERM_MODE, SERM_MODE_FIELD, SERM_MODE_HOLD);
    }
}

#define SERM_T_HIGH  40UL       /* 4.0 us, I2C standard mode tHIGH minimum */
#define SERM_T_LOW   47UL       /* 4.7 us, tLOW minimum */
#define DDC_T_HIGH   200UL
#define DDC_T_LOW    235UL

#ifdef MS2131_LIB2027
/* lib 0xD28F serial_master_timing_apply: the serial master's timing only; the DDC master's
 * and the 0xF016 bit are gone with it. Defined here, above serm_read16: the PUT16LE block
 * 0x4734 ties with serm_read16's 0x473E and is laid first. */
void serial_master_timing_apply(unsigned long clk)
{
    unsigned int w;

    regClearBits(SERM_CTRL, 0x08);
    w = (unsigned int)(clk / 1000UL * SERM_T_HIGH / 10000UL);
    PUT16LE(SERM_TIMING_A, SWAP16(w));
    w = (unsigned int)(clk / 1000UL * SERM_T_LOW / 10000UL);
    PUT16LE(SERM_TIMING_B, SWAP16(w));

    XBYTE[0xfd06] = 0x55;       /* written once at boot; MS2131 family only (note 96) */
    XBYTE[0xfde0] = 0x55;       /* serial master block base; meaning unknown (note 84, 96) */
    XBYTE[0xfd1f] = 0x0f;       /* matches SERM_ACK (0x03) | DDC_ACK (0x0C) mask (note 96) */
}
#endif

/* 0xB749 serm_read16: read a 16 bit PHY register; 0 on a timeout or failure. SERM_RESULT
 * is big endian, read low address first and swapped. */
unsigned int serm_read16(unsigned char cmd)
{
    unsigned char st = 0;
    unsigned int i = 0;
    unsigned int v = 0;

    XBYTE[SERM_REG] = cmd;
    XBYTE[SERM_GO] = SERM_GO_READ;
    while (st == 0 && i < BUS_POLLS) {
        delay_units(1);
        i++;
        st = XBYTE[SERM_STATUS] & BUS_STATUS_MASK;
    }
    XBYTE[SERIAL_STATUS_ACK] = SERM_ACK;
    if (st == BUS_OK) {
        v = XBYTE[SERM_RESULT];
        v |= (unsigned int)XBYTE[SERM_RESULT + 1] << 8;
    }
    return (v << 8) | (v >> 8);
}

/* 0xD49F serm_write16: write a 16 bit PHY register, big endian; a timeout is not reported. */
void serm_write16(unsigned char reg, unsigned int val)
{
    unsigned char st = 0;
    unsigned int i = 0;

    XBYTE[SERM_REG] = reg;
    XBYTE[SERM_ARG] = val >> 8;
    XBYTE[SERM_ARG + 1] = val;
    XBYTE[SERM_GO] = SERM_GO_WRITE;
    while (st == 0 && i < BUS_POLLS) {
        delay_units(1);
        i++;
        st = XBYTE[SERM_STATUS] & BUS_STATUS_MASK;
    }
    XBYTE[SERIAL_STATUS_ACK] = SERM_ACK;
}

/* 0xC2B7 serm_write16_muxed: the same write with SERM_MODE held across it, as hdmi_mode_apply
 * holds it across hd_tx_phy_init and serm_pll_program. */
void serm_write16_muxed(unsigned char reg, unsigned int val)
{
    unsigned char st = 0;
    unsigned int ms = 0;

    serm_mode_select(0);
    XBYTE[SERM_REG] = reg;
    XBYTE[SERM_ARG] = val >> 8;
    XBYTE[SERM_ARG + 1] = val;
    XBYTE[SERM_GO] = SERM_GO_WRITE;
    while (st == 0 && ms < BUS_POLLS) {
        delay_units(1);
        ms++;
        st = XBYTE[SERM_STATUS] & BUS_STATUS_MASK;
    }
    XBYTE[SERIAL_STATUS_ACK] = SERM_ACK;
    serm_mode_select(1);
}

#define PHY_BAND0_MAX  4625     /* 46.25 MHz */
#define PHY_BAND1_MAX  9250     /* 92.5 MHz */
#define PHY_BAND3_MIN  18500    /* 185 MHz */

/* 0x8478 serm_pll_program: three PHY registers keyed on the TMDS clock (10 kHz), in four
 * octave bands with divider fields that halve per octave; the MS7210 SDK has no counterpart
 * (its PLL runs in hardware auto mode). Field meanings are unknown; the names say where each
 * lands. The dead zero initialisers are what make div_a, div_b and w register candidates. */
void serm_pll_program(unsigned int clk)
{
    unsigned char sel;
    unsigned char div_a;
    unsigned char div_b;
    unsigned int w;
    unsigned char r06_top;
    unsigned char r06_mid;
    unsigned char r10_mid;
    unsigned char r10_low;
    unsigned char band;
    unsigned char range;
    unsigned char r10_gain;
    unsigned char band_lo;

    r06_top = 0;
    r06_mid = 0;
    sel = 0;
    div_a = 0;
    div_b = 0;
    w = 0;
    r10_mid = 2;
    r10_low = 0;
    band = 0;
    range = 0;
    r10_gain = 0;
    band_lo = 0;

    /* Four TMDS octave bands: div_a/div_b step 3 -> 2 -> 1 -> 0 as clk doubles (note 28, 84) */
    if (clk <= PHY_BAND0_MAX) {         /* <= 46.25 MHz */
        div_a = 3;
        div_b = 3;
        band = 0;
        range = 1;
        band_lo = 0;
    } else if (clk <= PHY_BAND1_MAX) {  /* 46.25..92.5 MHz */
        div_a = 2;
        div_b = 2;
        band = 1;
        range = 2;
        band_lo = 1;
    } else if (clk < PHY_BAND3_MIN) {   /* 92.5..185 MHz */
        div_a = 1;
        div_b = 1;
        band = 2;
        range = 2;
        band_lo = 2;
    } else {                            /* >= 185 MHz */
        div_a = 0;
        div_b = 0;
        band = 3;
        range = 1;
        band_lo = 3;
    }

    /* Pack bitfields for TX PHY regs 0x06 ([15:13], [8:7], [6:5], [4:2], [1:0]),
     * 0x10 ([10:9], [8:6], [5:3], [2:0]), and 0x15 ([3:2], [1:0]); field names unknown. */
    w = ((unsigned int)r06_top << 13) | ((unsigned int)div_a << 7)
      | (div_b << 5) | (r06_mid << 2) | sel;
    serm_write16(0x06, w);              /* TX PHY reg 0x06: dividers */

    w = ((unsigned int)range << 9) | ((unsigned int)r10_gain << 6)
      | (r10_mid << 3) | r10_low;
    serm_write16(0x10, w);              /* TX PHY reg 0x10: range / gain */

    w = ((unsigned int)band << 2) | band_lo;
    serm_write16(0x15, w);              /* TX PHY reg 0x15: octave band */
}

#ifndef MS2131_LIB2027
/* 0xB167 serial_master_timing_apply: both I2C engines' SCL high and low times in CPU clocks,
 * from the CPU clock in Hz (hdmi_input_start passes cpu_mhz * 1000000): clk / 1000 * t /
 * 10000 is t tenths of a microsecond. The serial master gets the I2C standard mode minimums,
 * the DDC master five times them, about 23 kHz; the MS7210 SDK's DDC default is 20 kbit/s.
 * Each big endian pair is written as the byte swapped word stored low byte first. The swap
 * is a macro argument, evaluated once per byte: its high byte is the R5 -> R2 -> R6 chain of
 * 0x3B14 and 0x3C71 (serm_read16's return swap compiles the same way); a swapped temporary,
 * and about 600 plain big endian spellings, give MOV R6,AR5. */
void serial_master_timing_apply(unsigned long clk)
{
    unsigned int w;

    regClearBits(SERM_CTRL, 0x08);
    w = (unsigned int)(clk / 1000UL * SERM_T_HIGH / 10000UL);
    PUT16LE(SERM_TIMING_A, SWAP16(w));
    w = (unsigned int)(clk / 1000UL * SERM_T_LOW / 10000UL);
    PUT16LE(SERM_TIMING_B, SWAP16(w));

    regClearBits(DDC_CTRL, 0x08);
    w = (unsigned int)(clk / 1000UL * DDC_T_HIGH / 10000UL);
    PUT16LE(DDC_TIMING_A, SWAP16(w));
    w = (unsigned int)(clk / 1000UL * DDC_T_LOW / 10000UL);
    PUT16LE(DDC_TIMING_B, SWAP16(w));

    XBYTE[0xfd06] = 0x55;       /* written once at boot; MS2131 family only (note 96) */
    XBYTE[0xfde0] = 0x55;       /* serial master block base; meaning unknown (note 84, 96) */
    XBYTE[0xfd1f] = 0x0f;       /* matches SERM_ACK (0x03) | DDC_ACK (0x0C) mask (note 96) */
    regSetBits(0xf016, 0x40);   /* bit 6 set for HW DDC master, cleared in bit-banged lib (note 96) */
}
#endif

/* REMOVED BY THE LINKER: mode_area: 0x3CC2 (load two adjacent ints into R6:R7 and R4:R5), one
 * image site (0x6B45); a second makes the block, which then ties with 0x3CB6 and 0x3CCE and
 * is defined between their first sites. Chosen: all but the load and the multiply. The pair is
 * a frame local: a static would lie in ?XD?HDMI_TX_DDC, which in the image has no room for it,
 * and LX51 deletes the frame with the function. */
unsigned long mode_area(unsigned int w, unsigned int h)
{
    struct { unsigned int w, h; } xdata mode_size;

    mode_size.w = w;
    mode_size.h = h;
    return (unsigned long)mode_size.w * mode_size.h;
}

/* 0xD0F6 hd_tx_shell_set_audio_mode: the SDK's ms7210drv_hd_tx_shell_set_audio_mode, with
 * the audio clock select the SDK has commented out made, and without its DSD reset. Its two
 * ADD A,#30H sites and hdmi_send_vendor_infoframe's two ADD A,#0FH sites tie for the prefix
 * of 0x3BAB; the image gives it to this function, so it is defined above that one and above
 * the AVI sender (the 0x3BA9 block against 0x3BB3). */
void hd_tx_shell_set_audio_mode(unsigned char audio_mode)
{
    switch (audio_mode) {
    case HD_AUD_MODE_AUDIO_SAMPLE:
        regClearBits(HD_TX_MISC_ACLK, MISC_ACLK_SEL);
        regClearBits(TXREG(HD_TX_AUDIO_CFG), AUDIO_CFG_SPDIF);
        break;
    case HD_AUD_MODE_HBR:
        regSetBits(HD_TX_MISC_RST, MISC_RST_BIT2);
        regSetBits(HD_TX_MISC_ACLK, MISC_ACLK_SPDIF);
        regSetBits(TXREG(HD_TX_AUDIO_CFG), AUDIO_CFG_SPDIF);
        break;
    case HD_AUD_MODE_DSD:
        regModify(HD_TX_MISC_ACLK, MISC_ACLK_SEL, MISC_ACLK_DSD);
        regClearBits(TXREG(HD_TX_AUDIO_CFG), AUDIO_CFG_SPDIF);
        break;
    case HD_AUD_MODE_DST:
        regModify(HD_TX_MISC_ACLK, MISC_ACLK_SEL, MISC_ACLK_DSD);
        regSetBits(TXREG(HD_TX_AUDIO_CFG), AUDIO_CFG_SPDIF);
        break;
    }
}

/* 0xEC6A hd_tx_shell_set_hd_out: the SDK's ms7210drv_hd_tx_shell_set_hd_out: HDMI, or DVI
 * when hd_out is clear. */
void hd_tx_shell_set_hd_out(bit hd_out)
{
    regModifyBool(TXREG(HD_TX_SHELL_DVI), SHELL_DVI, !hd_out);
}

/* 0xED12 hd_tx_shell_video_mute_enable: the SDK's ms7210drv_hd_tx_shell_video_mute_enable,
 * HD_TX_SHELL_AVMUTE bit 1, set = muted; the MS91xx driver's HDMITX_MUTE (note 93 2.3). */
void hd_tx_shell_video_mute_enable(bit enable)
{
    regModifyBool(TXREG(HD_TX_SHELL_AVMUTE), AVMUTE_VIDEO, enable);
}

/* 0xED26 hd_tx_shell_audio_mute_enable: the SDK's ms7210drv_hd_tx_shell_audio_mute_enable,
 * HD_TX_SHELL_AVMUTE bit 2. */
void hd_tx_shell_audio_mute_enable(bit enable)
{
    regModifyBool(TXREG(HD_TX_SHELL_AVMUTE), AVMUTE_AUDIO, enable);
}

/* 0xED3A hd_tx_shell_set_color_space: the SDK's ms7210drv_hd_tx_shell_set_color_space, an
 * HDMI_RGB .. HDMI_YUV420 code (video.h). */
void hd_tx_shell_set_color_space(unsigned char cs)
{
    regModify(TXREG(HD_TX_SHELL_MODE), MODE_COLOR_SPACE, cs << MODE_COLOR_SPACE_SHIFT);
}

/* 0xE116 hd_tx_shell_set_color_depth: the SDK's ms7210drv_hd_tx_shell_set_color_depth: deep
 * colour on for any depth above 8 bits, and the depth code. */
void hd_tx_shell_set_color_depth(unsigned char depth)
{
    regModifyBool(TXREG(HD_TX_SHELL_MODE), MODE_DEEP_COLOR, depth > 0);
    regModify(TXREG(HD_TX_SHELL_MODE), MODE_COLOR_DEPTH, depth);
}

#define HD_AUD_2CH  1
#define HD_AUD_4CH  3
#define HD_AUD_6CH  5

/* 0xDD7E hd_tx_shell_set_audio_channels: the SDK's ms7210drv_hd_tx_shell_set_audio_channels:
 * the channel count code (count - 1, as the audio InfoFrame has it) to a mask of two channel
 * slots. */
void hd_tx_shell_set_audio_channels(unsigned char channels)
{
    if (channels <= HD_AUD_2CH) channels = AUDIO_CH_2_EN;
    else if (channels <= HD_AUD_4CH) channels = AUDIO_CH_4_EN;
    else if (channels <= HD_AUD_6CH) channels = AUDIO_CH_6_EN;
    else channels = AUDIO_CH_8_EN;
    regModify(TXREG(HD_TX_AUDIO_CH_EN), AUDIO_CH_MASK, channels);
}

/* 0xEB42 hd_tx_shell_set_audio_bits: the SDK's ms7210drv_hd_tx_shell_set_audio_bits in its
 * MS7210_AUDIO_SAMPLE_PACKET_192BIT_BYPASS_ENABLE build, which tests the constant
 * HD_AUD_LENGTH_24BITS instead of the argument, so the length field is always cleared. */
void hd_tx_shell_set_audio_bits(unsigned char bits)
{
    bits = HD_AUD_LENGTH_24BITS;
    regModify(TXREG(HD_TX_AUDIO_CFG_I2S), AUDIO_I2S_LENGTH, bits ? 0x00 : AUDIO_I2S_16BIT);
}

/* 0xE26C hd_tx_shell_init: the SDK's ms7210drv_hd_tx_shell_init in its order: the S/PDIF
 * format fix in VOLUME_CFG0, the shell's new design in DC_DBG, the video and audio clocks,
 * then the audio enable. */
void hd_tx_shell_init(void)
{
    regSetBits(TXREG(HD_TX_SHELL_VOLUME_CFG0), 0x01);
    regSetBits(TXREG(HD_TX_SHELL_DC_DBG), 0x01);
    regSetBits(HD_TX_MISC_CLK, MISC_CLK_VIDEO_AUDIO);
    regSetBits(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_ENABLE);
}

/* 0xC833 hd_tx_shell_set_audio_rate: the SDK's ms7210drv_hd_tx_shell_set_audio_rate, in its
 * case order; 44.1 and 48 kHz share the default, the SDK's fix for an unusable 44.1 kHz N. */
void hd_tx_shell_set_audio_rate(unsigned char fs_code)
{
    switch (fs_code) {
    case HD_AUD_RATE_96K:   regModify(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_FIELD, AUDIO_RATE_SEL_96K); break;
    case HD_AUD_RATE_32K:   regModify(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_FIELD, AUDIO_RATE_SEL_32K); break;
    case HD_AUD_RATE_88K2:  regModify(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_FIELD, AUDIO_RATE_SEL_88K2); break;
    case HD_AUD_RATE_176K4: regModify(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_FIELD, AUDIO_RATE_SEL_176K4); break;
    case HD_AUD_RATE_192K:  regModify(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_FIELD, AUDIO_RATE_SEL_192K); break;
    default:                regModify(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_FIELD, AUDIO_RATE_SEL_48K); break;
    }
}

/* 0xEE9C: HD_TX_SHELL_STATUS bit 0, the sink's hot plug: the SDK's ms7210drv_hd_tx_shell_hpd. */
bit hd_tx_shell_hpd(void)
{
    return (TXBYTE(HD_TX_SHELL_STATUS) & SHELL_STATUS_HPD) != 0;
}

/* InfoFrames (CTA-861; type codes as Linux include/linux/hdmi.h). The header goes to the
 * INFO_TYPE, INFO_VER and INFO_LEN registers, then the checksum and payload through
 * INFO_PACK; the checksum starts from the header's sum, so the frame sums to zero. */
#define INFOFRAME_BUF_SIZE     32
#define INFOFRAME_HDR_LEN      4       /* HB0..HB2 + PB0 checksum */
#define INFOFRAME_TYPE_VENDOR  0x81
#define INFOFRAME_TYPE_AVI     0x82
#define INFOFRAME_TYPE_AUDIO   0x84
#define VSIF_VERSION   1
#define VSIF_LENGTH    0x1B
#define VSIF_VFMT_SHIFT 5
#define AVI_VERSION    2
#define AVI_LENGTH     13
#define AIF_VERSION    1
#define AIF_LENGTH     10
#define HDMI_OUI_0     0x03    /* IEEE OUI 00-0C-03, HDMI Licensing, least significant first */
#define HDMI_OUI_1     0x0C
#define HDMI_OUI_2     0x00
#define CTRL_AVI_EN    0x40    /* HD_TX_SHELL_CTRL */
#define CTRL_AUDIO_EN  0x20
#define CFG_VSIF_EN    0x01    /* HD_TX_SHELL_CFG */

/* 0xB3BC hdmi_send_vendor_infoframe: the SDK's
 * ms7210drv_hd_tx_shell_set_vendor_specific_infoframe: the HDMI VSIF with HDMI_Video_Format
 * and HDMI_VIC; infoframe is the SDK's arrInfoFrameBuffer, header at [0..2]. */
void hdmi_send_vendor_infoframe(struct hdmi_info *m)
{
    unsigned char i;

    regClearBits(TXREG(HD_TX_SHELL_CFG), CFG_VSIF_EN);
    memset(infoframe, 0, INFOFRAME_BUF_SIZE);
    /* CTA-861 HDMI VSIF: [0..2] HB0..HB2, [3] PB0 checksum, [4..6] OUI 00-0C-03, [7] PB4, [8] PB5 */
    infoframe[0] = INFOFRAME_TYPE_VENDOR;
    infoframe[1] = VSIF_VERSION;
    infoframe[2] = VSIF_LENGTH;
    infoframe[3] = INFOFRAME_TYPE_VENDOR + VSIF_VERSION + VSIF_LENGTH;
    infoframe[4] = HDMI_OUI_0;
    infoframe[5] = HDMI_OUI_1;
    infoframe[6] = HDMI_OUI_2;
    infoframe[7] = m->video_format << VSIF_VFMT_SHIFT; /* PB4[7:5]: HDMI_Video_Format (1=4Kx2K, 2=3D) */
    infoframe[8] = m->hdmi_vic;                 /* PB5: HDMI_VIC (1..4) */
    for (i = INFOFRAME_HDR_LEN; i < INFOFRAME_HDR_LEN + VSIF_LENGTH; i++)
        infoframe[3] += infoframe[i];
    infoframe[3] = -infoframe[3];               /* CTA-861 PB0 checksum: total sums to 0 mod 256 */
    TXBYTE(HD_TX_SHELL_INFO_TYPE) = infoframe[0];
    TXBYTE(HD_TX_SHELL_INFO_VER) = infoframe[1];
    TXBYTE(HD_TX_SHELL_INFO_LEN) = infoframe[2];
    for (i = 3; i < INFOFRAME_HDR_LEN + VSIF_LENGTH; i++)
        TXBYTE(HD_TX_SHELL_INFO_PACK) = infoframe[i];
    regSetBits(TXREG(HD_TX_SHELL_CFG), CFG_VSIF_EN);
}

/* 0xBD17 hdmi_send_audio_infoframe: the SDK's ms7210drv_hd_tx_shell_set_audio_infoframe: the
 * channel count and speaker allocation, coding type and sample size from the stream
 * (CTA-861 Audio InfoFrame, work/analysis/28-audio-output.md 2.2). */
void hdmi_send_audio_infoframe(struct hdmi_info *m)
{
    unsigned char i;

    regClearBits(TXREG(HD_TX_SHELL_CTRL), CTRL_AUDIO_EN);
    memset(infoframe, 0, INFOFRAME_HDR_LEN + AIF_LENGTH);
    /* CTA-861 Audio InfoFrame: [0..2] HB0..HB2 (0x84, 1, 10), [3] PB0 checksum (seed 0x8F) */
    infoframe[0] = INFOFRAME_TYPE_AUDIO;
    infoframe[1] = AIF_VERSION;
    infoframe[2] = AIF_LENGTH;
    infoframe[3] = INFOFRAME_TYPE_AUDIO + AIF_VERSION + AIF_LENGTH;
    infoframe[4] = m->audio_channels;           /* PB1[2:0] CC (CT=0: refer to stream header) */
    infoframe[5] = 0;                           /* PB2 SF/SS = 0: refer to stream header */
    infoframe[7] = m->audio_speaker_locations;  /* PB4 CA: speaker channel allocation */
    for (i = INFOFRAME_HDR_LEN; i < INFOFRAME_HDR_LEN + AIF_LENGTH; i++)
        infoframe[3] += infoframe[i];
    infoframe[3] = -infoframe[3];
    TXBYTE(HD_TX_SHELL_INFO_TYPE) = infoframe[0];
    TXBYTE(HD_TX_SHELL_INFO_VER)  = infoframe[1];
    TXBYTE(HD_TX_SHELL_INFO_LEN)  = infoframe[2];
    for (i = 3; i < INFOFRAME_HDR_LEN + AIF_LENGTH; i++)
        TXBYTE(HD_TX_SHELL_INFO_PACK) = infoframe[i];
    regSetBits(TXREG(HD_TX_SHELL_CTRL), CTRL_AUDIO_EN);
}

#define AVI_PB1_Y_SHIFT       5       /* Y1:Y0 color space */
#define AVI_PB1_Y_MASK        0x60
#define AVI_PB1_AFI_PRESENT   0x10    /* A0: R3..R0 valid */
#define AVI_PB1_S_MASK        0x03    /* S1:S0 scan info */
#define AVI_C_601             1       /* colorimetry C codes */
#define AVI_C_709             2
#define AVI_C_EXTENDED        3
#define AVI_PB2_C_601         0x40    /* C1:C0 colorimetry */
#define AVI_PB2_C_709         0x80
#define AVI_PB2_C_EXTENDED    0xC0
#define HDMI_4X3              1       /* the SDK's HD_4X3 */
#define AVI_PB2_M_4X3         0x10    /* M1:M0 picture aspect */
#define AVI_PB2_M_16X9        0x20
#define AVI_PB2_R_AS_PICTURE  0x08    /* R3..R0: active format as the picture */
#define AVI_PB3_ITC           0x80
#define AVI_PB3_EC_SHIFT      4       /* EC2:EC0 extended colorimetry */
#define AVI_PB3_EC_MASK       0x70
#define AVI_PB3_Q_MASK        0x0C    /* Q1:Q0 RGB quantization range */
#define AVI_PB5_PR_MASK       0x0F    /* PR3:PR0 pixel repetition */
#define AVI_PB5_CN_SHIFT      4       /* CN1:CN0 IT content type */
#define AVI_PB5_CN_MASK       0x30
#define AVI_PB5_YQ_MASK       0xC0    /* YQ1:YQ0 YCC quantization range */
#define AVI_Q_SHIFT           2
#define AVI_VIC_VESA          0x40    /* the SDK takes VIC 64 and up as VESA, sent as 0 */

/* 0x6746 hdmi_send_avi_infoframe: the SDK's ms7210drv_hd_tx_shell_set_video_infoframe, with
 * colorimetry taken as CTA-861's C code (3 and up: extended, EC = code - 3) and the
 * quantisation range and IT content fields, which the SDK on hand lacks. infoframe[0] is the
 * checksum, [1..13] PB1..PB13. */
void hdmi_send_avi_infoframe(struct hdmi_info *m)
{
    unsigned char i;
#ifdef MS2131_LIB2027
    unsigned char vic;
#endif

    regClearBits(TXREG(HD_TX_SHELL_CTRL), CTRL_AVI_EN);
    memset(infoframe, 0, 1 + AVI_LENGTH);

    infoframe[1] = (m->color_space << AVI_PB1_Y_SHIFT) & AVI_PB1_Y_MASK;
    infoframe[1] |= AVI_PB1_AFI_PRESENT;
    infoframe[1] |= m->scan_info & AVI_PB1_S_MASK;

    if (m->colorimetry == AVI_C_601)
        infoframe[2] = AVI_PB2_C_601;
    else if (m->colorimetry == AVI_C_709)
        infoframe[2] = AVI_PB2_C_709;
    else if (m->colorimetry != 0) {
        infoframe[2] = AVI_PB2_C_EXTENDED;
        infoframe[3] = ((m->colorimetry - AVI_C_EXTENDED) << AVI_PB3_EC_SHIFT) & AVI_PB3_EC_MASK;
    }

    if (m->aspect_ratio == HDMI_4X3)
        infoframe[2] |= AVI_PB2_M_4X3;
    else if (m->aspect_ratio == HDMI_16X9)
        infoframe[2] |= AVI_PB2_M_16X9;
    infoframe[2] |= AVI_PB2_R_AS_PICTURE;

#ifdef MS2131_LIB2027
    /* lib: VIC 64 and 79 are sent as 1 and 4; 129 cannot occur (a 7 bit field) */
    vic = m->vic;
    if (vic >= AVI_VIC_VESA) {
        if (vic == 64)
            infoframe[4] = 1;
        else if (vic == 79)
            infoframe[4] = 4;
        else if (vic == 129)
            infoframe[4] = 16;
        else
            infoframe[4] = 0;
    } else
        infoframe[4] = vic;
#else
    if (m->vic >= AVI_VIC_VESA)
        infoframe[4] = 0;
    else
        infoframe[4] = m->vic;
#endif

    infoframe[5] = m->clk_rpt & AVI_PB5_PR_MASK;

    if (m->avi_it_content != 0) {
        infoframe[3] |= AVI_PB3_ITC;
        infoframe[5] |= ((m->avi_it_content - 1) << AVI_PB5_CN_SHIFT) & AVI_PB5_CN_MASK;
    }

    infoframe[3] |= (m->avi_q_yq << AVI_Q_SHIFT) & AVI_PB3_Q_MASK;
    infoframe[5] |= (m->avi_q_yq << AVI_Q_SHIFT) & AVI_PB5_YQ_MASK;

    /* CTA-861 AVI checksum: seed = 0x82 + 0x02 + 0x0D = 0x91, negated after adding PB1..PB13 */
    infoframe[0] = INFOFRAME_TYPE_AVI + AVI_VERSION + AVI_LENGTH;
    for (i = 1; i < 1 + AVI_LENGTH; i++)
        infoframe[0] += infoframe[i];
    infoframe[0] = -infoframe[0];

    TXBYTE(HD_TX_SHELL_INFO_TYPE) = INFOFRAME_TYPE_AVI;
    TXBYTE(HD_TX_SHELL_INFO_VER) = AVI_VERSION;
    TXBYTE(HD_TX_SHELL_INFO_LEN) = AVI_LENGTH;
    for (i = 0; i < 1 + AVI_LENGTH; i++)
        TXBYTE(HD_TX_SHELL_INFO_PACK) = infoframe[i];

    regSetBits(TXREG(HD_TX_SHELL_CTRL), CTRL_AVI_EN);
}

/* 0x95A5 hdmi_mode_apply: bring the transmitter up on one input config record. The first
 * five calls stand where the SDK's ms7210drv_hd_tx_phy_config powers and clocks the PHY,
 * with the PHY behind the serial master. From the reset on it is the SDK's
 * ms7210drv_hd_tx_shell_config call for call, except that the audio mode call, which the
 * SDK has commented out, is made (work/analysis/28-audio-output.md 2.3). */
void hdmi_mode_apply(struct hdmi_info *m)
{
    serial_master_mode_apply(0);
    regModify(0xf005, 0x04, 0x04);      /* 0xF005 bit 2; paired with 0xF00D bit 2 (note 96) */
    hd_tx_phy_init(m->video_clk);
    serm_pll_program(m->video_clk);
    serial_master_mode_apply(1);
    hd_tx_shell_reset_enable(1);
    hd_tx_shell_init();
    hd_tx_shell_set_hd_out(m->hdmi_flag);
    /* YCbCr 4:2:2 with deep color: MS7210 SDK sets shell color space to 0 (HDMI_RGB) */
    if (m->color_space == HDMI_YCBCR422 && m->color_depth != 0)
        hd_tx_shell_set_color_space(HDMI_RGB);
    else
        hd_tx_shell_set_color_space(m->color_space);
    hd_tx_shell_set_color_depth(m->color_depth);
    hd_tx_shell_set_audio_mode(m->audio_mode);
    hd_tx_shell_set_audio_rate(m->audio_rate);
    hd_tx_shell_set_audio_bits(m->audio_bits);
    hd_tx_shell_set_audio_channels(m->audio_channels);
    hd_tx_shell_reset_enable(0);
    hdmi_send_avi_infoframe(m);
    hdmi_send_audio_infoframe(m);
    if (m->video_format != 0)
        hdmi_send_vendor_infoframe(m);
}

/* REMOVED BY THE LINKER: mode_byte12: 0x3D10 (MOV DPTR,#12H / LJMP ?C?CLDOPTR), two image
 * sites, same price as 0x3D43. Without it 0x3D10 is not produced. Chosen: all but the read. */
unsigned char mode_byte12(unsigned char *p) { return p[0x12]; }

/* REMOVED BY THE LINKER: hdmi_tx_reg06_set: 0x3CD6 (TX register 0x06 address) has no caller in the
 * image; its place prices it at three sites. MS2131S_XSKJ001 has the three: its copy of the
 * block, 2406FFEE34FBFE22 at 0xA90C, is called at 0xA8BA, 0xA8F6 and 0xA905 in one live
 * function, 0xA8B1 (work/scratch/r114/M_3A79/review/xskj001_3cd6.txt):
 *     regSetBits(TXREG(HD_TX_SHELL_SWRST), 0x06); ...;
 *     regClearBits(TXREG(HD_TX_SHELL_SWRST), 0x04);
 *     delay_units(100); regClearBits(TXREG(HD_TX_SHELL_SWRST), 0x02);
 * Chosen: the name, and the boundary: the calls between the first two sites are left out. */
void hdmi_tx_reg06_set(void)
{
    regSetBits(TXREG(HD_TX_SHELL_SWRST), SWRST_AUDIO);
    regClearBits(TXREG(HD_TX_SHELL_SWRST), SWRST_AUDIO_FIFO);
    delay_units(100);                   /* XSKJ001's value */
    regClearBits(TXREG(HD_TX_SHELL_SWRST), SWRST_AUDIO_LOGIC);
}

/* DDC master commands, written to DDC_CMD last. READ8 and SEG_READ8 fill DDC_FIFO, the
 * single byte reads DDC_DATA; the SEG_ forms go through the E-DDC segment pointer. WRITE1 is
 * only in a removed stand-in, its value chosen. */
#define DDC_CMD_READ1      1
#define DDC_CMD_SEG_READ1  2
#define DDC_CMD_WRITE1     3
#define DDC_CMD_READ8      4
#define DDC_CMD_SEG_READ8  8
#define DDC_BURST          8
#define EDDC_SEGPTR_SLAVE  0x60    /* VESA E-DDC segment pointer, 8 bit form */

#ifndef MS2131_LIB2027                  /* lib: no DDC master reads */
/* REMOVED BY THE LINKER: ddc_read_byte: 0x3C57 (a two byte zero store and the slave write) has
 * no caller and 0x3C5A one; the block needs two full sites. This and ddc_write_byte are them,
 * and their polls are the two more sites 0x3BFA and 0x3C01 each need to lie ahead of 0x3C08.
 * MEASURED: timeout is declared before status; status first makes their zeroing a moved load
 * site of 0x3B93 instead of a 0x3C57 site.
 * Chosen: the commands, the name. */
unsigned char ddc_read_byte(unsigned char slave, unsigned char off)
{
    unsigned int timeout;
    volatile unsigned char status;

    status = 0;
    timeout = 0;
    XBYTE[DDC_SLAVE] = slave >> 1;
    XBYTE[DDC_OFFSET] = off;
    XBYTE[DDC_CMD] = DDC_CMD_READ1;
    while (status == 0 && timeout < BUS_POLLS) {
        delay_units(1);
        timeout++;
        status = XBYTE[DDC_STATUS] & BUS_STATUS_MASK;
    }
    XBYTE[SERIAL_STATUS_ACK] = DDC_ACK;
    return XBYTE[DDC_DATA];
}

/* REMOVED BY THE LINKER: ddc_write_byte: the second full site of 0x3C57, see ddc_read_byte. */
void ddc_write_byte(unsigned char slave, unsigned char off, unsigned char v)
{
    unsigned int timeout;
    volatile unsigned char status;

    status = 0;
    timeout = 0;
    XBYTE[DDC_SLAVE] = slave >> 1;
    XBYTE[DDC_OFFSET] = off;
    XBYTE[DDC_DATA] = v;
    XBYTE[DDC_CMD] = DDC_CMD_WRITE1;
    while (status == 0 && timeout < BUS_POLLS) {
        delay_units(1);
        timeout++;
        status = XBYTE[DDC_STATUS] & BUS_STATUS_MASK;
    }
    XBYTE[SERIAL_STATUS_ACK] = DDC_ACK;
}

/* 0x7B9D ddc_read: read n bytes from offset off of an I2C slave (8 bit address) on the loop
 * out's DDC: 8 byte bursts while 8 remain, then single bytes; stops at the first failure.
 * status is volatile: the image rereads it after every acknowledge. */
void ddc_read(unsigned char slave, unsigned char off, unsigned char n,
              unsigned char *dst)
{
    volatile unsigned char status;
    unsigned int  timeout;
    unsigned char i;

    status = 0;
    timeout = 0;
    XBYTE[DDC_SLAVE] = slave >> 1;

    while (n >= DDC_BURST) {
        XBYTE[DDC_OFFSET] = off;
        XBYTE[DDC_CMD] = DDC_CMD_READ8;
        status = 0;
        timeout = 0;
        while (status == 0 && timeout < BUS_POLLS) {
            delay_units(1);
            timeout++;
            status = XBYTE[DDC_STATUS] & BUS_STATUS_MASK;
        }
        XBYTE[SERIAL_STATUS_ACK] = DDC_ACK;
        if (status == BUS_OK) {
            i = 0;
            do {
                dst[i] = *(unsigned char volatile xdata *)(DDC_FIFO + i);
                i++;
            } while (i != DDC_BURST);
            n -= DDC_BURST;
            off += DDC_BURST;
            if (n > 0)
                dst += DDC_BURST;
        } else {
            n = 0;
            break;
        }
    }

    i = 0;
    while (i < n) {
        XBYTE[DDC_OFFSET] = off++;
        XBYTE[DDC_CMD] = DDC_CMD_READ1;
        status = 0;
        timeout = 0;
        while (status == 0 && timeout < BUS_POLLS) {
            delay_units(1);
            timeout++;
            status = XBYTE[DDC_STATUS] & BUS_STATUS_MASK;
        }
        XBYTE[SERIAL_STATUS_ACK] = DDC_ACK;
        if (status != BUS_OK)
            break;
        *dst = XBYTE[DDC_DATA];
        if (i + 1 != n)
            dst++;
        i++;
    }
}

/* 0x7055 ddc_read_seg: the same read in E-DDC segment 1, set before every burst; the single
 * byte tail does not set it again. st is volatile, as ddc_read's status: the image rereads it
 * after the acknowledge, and only then does C51 give 0x3B93 its moved MOV DPTR,#status
 * (0x3B97) with this function's first zeroing entering at 0x3B9A and its loop zeroings left
 * for 0x3C8D. */
void ddc_read_seg(unsigned char slave, unsigned char off, unsigned char n, unsigned char *dst)
{
    volatile unsigned char st;
    unsigned int t;
    unsigned char i;

    st = 0;
    t = 0;
    i = 0;

    while (n >= DDC_BURST) {
        XBYTE[DDC_SEG_POINTER] = EDDC_SEGPTR_SLAVE >> 1;
        XBYTE[DDC_SEG_INDEX] = 1;
        XBYTE[DDC_SLAVE] = slave >> 1;
        XBYTE[DDC_OFFSET] = off;
        XBYTE[DDC_CMD] = DDC_CMD_SEG_READ8;
        st = 0;
        t = 0;
        while (st == 0 && t < BUS_POLLS) {
            delay_units(1);
            t++;
            st = XBYTE[DDC_STATUS] & BUS_STATUS_MASK;
        }
        XBYTE[SERIAL_STATUS_ACK] = DDC_ACK;
        if (st == BUS_OK) {
            i = 0;
            do {
                dst[i] = *(unsigned char volatile xdata *)(DDC_FIFO + i);
                i++;
            } while (i != DDC_BURST);
            n -= DDC_BURST;
            off += DDC_BURST;
            if (n > 0)
                dst += DDC_BURST;
        } else {
            n = 0;
            break;
        }
    }

    i = 0;
    while (i < n) {
        XBYTE[DDC_OFFSET] = off++;
        XBYTE[DDC_CMD] = DDC_CMD_SEG_READ1;
        st = 0;
        t = 0;
        while (st == 0 && t < BUS_POLLS) {
            delay_units(1);
            t++;
            st = XBYTE[DDC_STATUS] & BUS_STATUS_MASK;
        }
        XBYTE[SERIAL_STATUS_ACK] = DDC_ACK;
        if (st != BUS_OK)
            return;
        *dst = XBYTE[DDC_DATA];
        if (i + 1 != n)
            dst++;
        i++;
    }
}
#endif

/* REMOVED BY THE LINKER: hdmi_send_packet40: 0x3C08 (TX register 0xFB40 + i = infoframe[i]) has
 * no caller in the image; its place between 0x3C01 and 0x3C1B prices it at two sites. The
 * spelling *(unsigned char xdata *)(TXREG(0xFB40) + i) is the only one of nine that compiles
 * to its bytes (toy/pkt). The two sites must differ right after the store, hence a counting-up
 * and a counting-down loop. Its HD_TX_SHELL_CTRL set is the fifth such site 0x3BF2 needs to
 * precede 0x3BFA (a sixth puts it ahead of 0x3BCD). With 0x3CD6's callers these sites also put
 * 0x3ABB ahead of 0x3ACE. Chosen: registers 0xFB40 and 0xFB60, 28 bytes, mask 0x10, the names. */
void hdmi_send_packet40(void)
{
    unsigned char i;

    for (i = 0; i < 0x1C; i++)          /* chosen, as the registers and the mask */
        *(unsigned char xdata *)(TXREG(0xFB40) + i) = infoframe[i];
    regSetBits(TXREG(HD_TX_SHELL_CTRL), 0x10);
}

/* REMOVED BY THE LINKER: hdmi_send_packet60: the second site of 0x3C08, see hdmi_send_packet40. */
void hdmi_send_packet60(void)
{
    unsigned char i;

    i = 0x1C;                           /* chosen */
    do {
        i--;
        *(unsigned char xdata *)(TXREG(0xFB60) + i) = infoframe[i];
    } while (i);
}

/* EDID (VESA E-EDID 1.3) and its CTA-861 extension; names as Linux drm_edid where it has
 * them */
#define EDID_SLAVE         0xA0    /* DDC address, 8 bit form */
#define EDID_LENGTH        128
#define EDID_HEADER_LEN    8
#define EDID_HEADER_END    7       /* header bytes 0 and 7 are 0x00, bytes 1..6 are 0xFF */
#define EDID_HEADER_FILL   0xFF
#define EDID_EXT_COUNT     0x7E    /* base block byte: extension blocks that follow */
#define EDID_BUF_LEN       512     /* the base block and up to three extensions */
#define EDID_EXT_MASK      3       /* this firmware reads at most three */
#define EDID_DESC_LEN      18
#define EDID_DTD_COUNT     4       /* four 18-byte descriptors in base block */
#define EDID_DTD_FIRST     0x36    /* first descriptor, the preferred timing */
#define EDID_DESC_TAG_OFF  3       /* display descriptor tag byte offset */
#define EDID_DESC_NAME_LEN 13      /* product name ASCII field length */
#define EDID_DESC_TAG_NAME   0xFC  /* display descriptor: product name, 13 characters */
#define EDID_DESC_TAG_RANGE  0xFD  /* display range limits */
/* VESA E-EDID 1.4 18-byte Detailed Timing Descriptor (DTD) byte offsets */
#define DTD_PIXCLK_HI        1     /* [1:0] pixel clock in 10 kHz LE */
#define DTD_HACTIVE_LO       2     /* H active pixels [7:0] */
#define DTD_HBLANK_LO        3     /* H blanking pixels [7:0] */
#define DTD_HACTIVE_HI       4     /* [7:4] H active [11:8], [3:0] H blank [11:8] */
#define DTD_VACTIVE_LO       5     /* V active lines [7:0] */
#define DTD_VBLANK_LO        6     /* V blanking lines [7:0] */
#define DTD_VACTIVE_HI       7     /* [7:4] V active [11:8], [3:0] V blank [11:8] */
#define DTD_HSYNC_OFF_LO     8     /* H front porch [7:0] */
#define DTD_HSYNC_PW_LO      9     /* H sync pulse width [7:0] */
#define DTD_VSYNC_LO         10    /* [7:4] V front porch [3:0], [3:0] V sync width [3:0] */
#define DTD_SYNC_HI          11    /* upper 2-bit extensions for H/V sync offsets and widths */
#define DTD_HSIZE_LO         12    /* H image size mm [7:0] */
#define DTD_VSIZE_LO         13    /* V image size mm [7:0] */
#define DTD_SIZE_HI          14    /* [7:4] H size [11:8], [3:0] V size [11:8] */
#define DTD_HBORDER          15    /* H border pixels */
#define DTD_VBORDER          16    /* V border lines */
#define DTD_FLAGS            17    /* interlace / stereo / sync flags */
#define EDID_BLOCK_MAP     0xF0    /* extension tag: block map (E-EDID 1.3) */
#define CTA_EXT            0x02    /* extension tag */
#define CTA_EXT_REV3       3
#define CTA_YCC_MASK       0x30    /* byte 3: YCbCr 4:4:4 (bit 5) and 4:2:2 (bit 4) */
#define CTA_DB_OFFSET      4       /* first data block */
#define CTA_DB_LEN_MASK    0x1F
#define CTA_DB_AUDIO       1
#define CTA_DB_VIDEO       2
#define CTA_DB_VENDOR      3
#define CTA_DB_EXTENDED_TAG 7
#define CTA_SAD_LEN        3
#define CTA_SAD_FORMAT     0x78    /* audio format code, bits 6:3 */
#define CTA_SAD_LPCM       0x08    /* code 1 */
#define CTA_SVD_VIC        0x7F    /* bit 7 is the native flag */
/* extended tag codes (CTA-861) */
#define CTA_EXT_DB_VIDEO_CAP        0x00
#define CTA_EXT_DB_VENDOR_VIDEO     0x01
#define CTA_EXT_DB_COLORIMETRY      0x05
#define CTA_EXT_DB_MISC_AUDIO       0x10    /* reserved for CTA miscellaneous audio fields */
#define CTA_EXT_DB_VENDOR_AUDIO     0x11
/* the record's values for no timing seen */
#define EDID_NO_PIXCLK     0xFFFF
#define EDID_NO_RATE       0xFFFFFFFF

#define VSDB_MAX_TMDS      7
#define VSDB_FLAGS         8
#define VSDB_LATENCY       0xC0    /* Latency_Fields_Present, I_Latency_Fields_Present */
#define VSDB_VIC_LEN_AT    10      /* HDMI_VIC_LEN byte with no latency fields */
#define HDMI_VIC_UHD       0x01    /* hdmi_vic_scan: a 3840x2160 HDMI_VIC */
#define HDMI_VIC_DCI       0x10    /* a 4096x2160 one */
#define PIXELS_2560X1080   (2560UL * 1080)
#define PIXELS_3840X2160   (3840UL * 2160)
#define PIXELS_4096X2160   (4096UL * 2160)

/* 0x7CA5 hdmi_vsdb_parse: the HDMI 1.4 vendor specific data block: Max_TMDS_Clock (byte 7,
 * 5 MHz units) and, past the latency fields byte 8 says are present, the HDMI_VICs, as the
 * pixel count of the largest 4K mode listed. */
void hdmi_vsdb_parse(unsigned char *vsdb, unsigned char len, struct edid_info *caps)
{
    unsigned char vlen;
    unsigned char nvic;
    unsigned long pixels;
    unsigned char vics;

    if (len >= VSDB_MAX_TMDS)
        caps->max_tmds = vsdb[VSDB_MAX_TMDS];
    if (len < VSDB_FLAGS)
        return;
    if ((vsdb[VSDB_FLAGS] & VSDB_LATENCY) == 0)
        vlen = VSDB_VIC_LEN_AT;
    else if ((vsdb[VSDB_FLAGS] & VSDB_LATENCY) == VSDB_LATENCY)
        vlen = VSDB_VIC_LEN_AT + 4;     /* both latency pairs */
    else
        vlen = VSDB_VIC_LEN_AT + 2;     /* one */
    if (len < vlen)
        return;
    nvic = vsdb[vlen] >> 5;             /* HDMI_VIC_LEN */
    if (len < vlen + nvic)
        return;
    vics = hdmi_vic_scan(vsdb + (vlen + 1), nvic);
    pixels = 0;
    if (vics & HDMI_VIC_DCI)
        pixels = PIXELS_4096X2160;
    else if (vics & HDMI_VIC_UHD)
        pixels = PIXELS_3840X2160;
    caps->max_pixels = caps->max_pixels < pixels ? pixels : caps->max_pixels;
}

#define VIC_2560X1080_FIRST   86    /* 86..92 2560x1080, 64:27 */
#define VIC_3840X2160_FIRST   93    /* 93..97 3840x2160 */
#define VIC_4096X2160_FIRST   98    /* 98..102 4096x2160 */
#define VIC_3840X2160W_FIRST  103   /* 103..107 3840x2160, 64:27 */
#define VIC_4K_END            108

/* 0x8F9C edid_max_mode: the largest frame among the short video descriptors of a CTA video
 * data block (vics[0] is its header), as a pixel count; only the 4K and 2560x1080 VICs of
 * CTA-861-F count. The i += 0 is load bearing: without it 0x8F9C misses. */
void edid_max_mode(unsigned char *vics, unsigned char n, struct edid_info *caps)
{
    unsigned char i;
    unsigned long pixels;
    unsigned char vic;

    i = 0;
    while (i < n) {
        pixels = 0;
        i++;
        vic = vics[i] & CTA_SVD_VIC;
        if (vic < VIC_2560X1080_FIRST) {
            i += 0;
            continue;
        }
        if (vic < VIC_3840X2160_FIRST)
            pixels = PIXELS_2560X1080;
        else if (vic < VIC_4096X2160_FIRST)
            pixels = PIXELS_3840X2160;
        else if (vic < VIC_3840X2160W_FIRST)
            pixels = PIXELS_4096X2160;
        else if (vic < VIC_4K_END)
            pixels = PIXELS_3840X2160;
        caps->max_pixels = (pixels > caps->max_pixels) ? pixels : caps->max_pixels;
    }
}

/* pblk is edid_parse_descriptor's own parameter block (p at 0x1AF1, n at 0x1AF4) under a
 * second name, absolute inside _XDATA_GROUP_ (pinned in work/link/anchors.txt); a relocatable
 * static adds 4 bytes to ?XD?HDMI_TX_DDC. */
static struct {
    unsigned char volatile *ep;
    unsigned char volatile of;
#ifdef MS2131_LIB2027
} xdata pblk _at_ 0x19D8;       /* lib: the group starts 0x194B, INT0's tree 12 bytes longer */
#else
} xdata pblk _at_ 0x1AF1;
#endif

/* 0x6A0B edid_parse_descriptor: one 18 byte descriptor of the base block at offset n. In mode
 * 0 the first detailed timing (at EDID_DTD_FIRST) is kept as its pixel clock and h_active *
 * v_active; display descriptors are looked at and nothing is kept. The clock, h_active and
 * v_active pass through the one temporary clk: then the pixel_clock store enters the shared
 * store 0x3C1B at 0x3C20, its MOVX. With a separate temporary for h_active and v_active,
 * V9.60.7 moves MOV A,R7 above INC DPTR in 0x3C1B and enters the pixel_clock store below it. */
unsigned char edid_parse_descriptor(unsigned char volatile *p, unsigned char n,
                                    unsigned char mode, struct edid_info *out)
{
    unsigned char i, tag, b, o2;
    unsigned int o;
    unsigned int h_active, v_active;
    unsigned int pixel_clock;
    unsigned int clk;

    /* VESA E-EDID 1.4 18 byte descriptor: [0..1] pixel clock in 10 kHz LE (0 = display descriptor) */
    pblk.of = n;
    pblk.ep = p;
    b = pblk.of;
    clk = (pblk.ep[b + DTD_PIXCLK_HI] << 8) + pblk.ep[b];
    if (clk == 0) {
        if (mode == 0) {
            tag = pblk.ep[pblk.of + EDID_DESC_TAG_OFF];
            if (tag == EDID_DESC_TAG_NAME) {
                i = 0;
                do {
                    i++;
                } while (i != EDID_DESC_NAME_LEN); /* 13 byte ASCII product name, read nowhere */
            } else if (tag == EDID_DESC_TAG_RANGE) {
                i = 0;
            }
        } else if (mode == 1) {
            return 0;
        }
    } else {
        /* Detailed Timing Descriptor (DTD): 12 bit active counts combine [2]/[5] with [4]/[7][7:4] */
        pixel_clock = clk;
        clk = ((unsigned int)(pblk.ep[pblk.of + DTD_HACTIVE_HI] >> 4) << 8) + pblk.ep[pblk.of + DTD_HACTIVE_LO];
        h_active = clk;
        (void)pblk.ep[(clk = pblk.of) + DTD_HACTIVE_HI];  (void)pblk.ep[(clk = pblk.of) + DTD_HBLANK_LO];
        clk = ((unsigned int)(pblk.ep[pblk.of + DTD_VACTIVE_HI] >> 4) << 8) + pblk.ep[pblk.of + DTD_VACTIVE_LO];
        v_active = clk;
        /* Remaining DTD fields loaded and discarded (kept for byte match): */
        (void)pblk.ep[pblk.of + DTD_VACTIVE_HI]; (void)pblk.ep[pblk.of + DTD_VBLANK_LO];
        (void)pblk.ep[pblk.of + DTD_SYNC_HI];    (void)pblk.ep[pblk.of + DTD_HSYNC_OFF_LO];
        (void)pblk.ep[pblk.of + DTD_SYNC_HI];    (void)pblk.ep[pblk.of + DTD_HSYNC_PW_LO];
        (void)pblk.ep[pblk.of + DTD_SYNC_HI];    (void)pblk.ep[pblk.of + DTD_VSYNC_LO];
        (void)pblk.ep[pblk.of + DTD_SYNC_HI];    (void)pblk.ep[pblk.of + DTD_VSYNC_LO];
        (void)pblk.ep[pblk.of + DTD_SIZE_HI];    (void)pblk.ep[pblk.of + DTD_HSIZE_LO];
        (void)pblk.ep[pblk.of + DTD_SIZE_HI];    (void)pblk.ep[pblk.of + DTD_VSIZE_LO];
        o = pblk.of;
        (void)pblk.ep[o + DTD_HBORDER];
        (void)pblk.ep[o + DTD_VBORDER];
        o2 = o;
        (void)pblk.ep[pblk.of + DTD_FLAGS];

        if (mode == 0 && o2 == EDID_DTD_FIRST) {                   /* keep preferred DTD 0 at 0x36 */
            out->pixclk = pixel_clock;
            out->rate = (unsigned long)h_active * v_active;
        }
    }
    return 1;
}

#ifndef MS2131_LIB2027      /* lib: the first three stand below cea_ext_parse; no block1_peek */
/* REMOVED BY THE LINKER: edid_raw_read: 0x3A85 and the 0x3A93 hoist. 0x3A85 (load a pointer,
 * add 0x80, store it as ddc_read's dst) has one image site, edid_read's, and a block needs two:
 * this is the second. Its first call is an XCH A,R1 store of the pointer into ddc_read's dst
 * ahead of edid_read: C51 pairs it with 0x3A85's MOV A,R3 and hoists both above
 * MOV DPTR,#1AECH, which is why 0x3A92 reads MOV A,R3 before the DPTR load, and 0x3A93 is an
 * entry with no surviving caller. Without it edid_block1_peek still makes 0x3A85 a block, but
 * behind 0x3AB3, and edid_read's first ddc_read takes the 0x3A93 entry: 0x5E14 misses.
 * Chosen, not evidenced: that both reads are in one function, the lengths, the name. */
void edid_raw_read(unsigned char *p)
{
    ddc_read(EDID_SLAVE, 0, EDID_LENGTH, p);
    ddc_read(EDID_SLAVE, EDID_LENGTH, EDID_LENGTH, p + EDID_LENGTH);
}

/* REMOVED BY THE LINKER: edid_parse: edid_read's record handling without the DDC reads: the
 * record clears are the third and fourth full sites of 0x3B33 and 0x3BC2 (the image has two
 * each, and 0x3B33 lies ahead of 0x3B4F, 0x3BC2 ahead of 0x3BCD) and order sites of 0x3BEB,
 * which is cut without them but out of place; blocks = 1 is the second full site of 0x3C29,
 * blocks = 2 and 3 are its moved load sites, the first of which takes the 0x3C2B entry that
 * edid_read's blocks = 2 leaves inline in the image (so this function stands above
 * edid_read); edid + 0x80 twice is the third and fourth site of 0x3CAF. Without it 110 rows
 * match, 657 of 726 bytes are in place, and 0x5E14 0x6459 0x6A0B 0x7CA5 miss; without only
 * blocks = 3, 0x3C29 is cut 2 + 6. Chosen: that these sites are one function, the control
 * flow around them, the name. */
bit edid_parse(unsigned char *edid, struct edid_info *info)
{
    unsigned char ext;
    bit ok;

    ok = 1;
    info->hdmi = 0;
    info->ycc = 0;
    info->blocks = 0;
    info->pixclk = EDID_NO_PIXCLK;
    info->rate = EDID_NO_RATE;
    info->max_tmds = 0;
    info->max_pixels = 0;
    info->unsupported = 0;

    if (!edid_header_check(edid) || !edid_block_checksum_ok(edid)) {
        ok = 0;
        goto done;
    }
    info->blocks = 1;
    ext = edid[EDID_EXT_COUNT] & EDID_EXT_MASK;
    edid_parse_descriptors(edid, info);
    if (ext) {
        info->blocks = 2;
        if (!edid_block_checksum_ok(edid + EDID_LENGTH)) {
            ok = 0;
            goto done;
        }
        cea_ext_parse(edid + EDID_LENGTH, info);
        if (ext >= 2)
            info->blocks = 3;
    }
done:
    if (!ok) {
        info->hdmi = 1;
        info->ycc = 0;
        info->blocks = 0;
        info->pixclk = EDID_NO_PIXCLK;
        info->rate = EDID_NO_RATE;
        info->max_tmds = 0;
        info->max_pixels = 0;
        info->unsupported = 0;
    }
    return ok;
}

/* 0x5E14 edid_read: read and parse the sink EDID into the record; any failure resets it. */
bit edid_read(unsigned char *edid, struct edid_info *info)
{
    unsigned char blk_no;
    unsigned char ext;
    bit ok;
    bit mapped;

    blk_no = 0;
    ext = 0;
    ok = 1;
    mapped = 0;

    info->hdmi = 0;
    info->ycc = 0;
    info->blocks = 0;
    info->pixclk = EDID_NO_PIXCLK;
    info->rate = EDID_NO_RATE;
    info->max_tmds = 0;
    info->max_pixels = 0;
    info->unsupported = 0;

    memset(edid, 0, EDID_BUF_LEN);

    if (always_false()) {
        ok = 0;
        goto done;
    }
    ddc_read(EDID_SLAVE, 0, EDID_HEADER_LEN, edid);
    if (!edid_header_check(edid)) {
        ok = 0;
        goto done;
    }
    ddc_read(EDID_SLAVE, 0, EDID_LENGTH, edid);
    if (!edid_block_checksum_ok(edid)) {
        ok = 0;
        goto done;
    }
    info->blocks = 1;
    ext = edid[EDID_EXT_COUNT] & EDID_EXT_MASK;
    edid_blocks = ext + 1;
    edid_parse_descriptors(edid, info);

    if (ext) {
        info->blocks = 2;
        ddc_read(EDID_SLAVE, EDID_LENGTH, EDID_LENGTH, edid + EDID_LENGTH);
        if (!edid_block_checksum_ok(edid + EDID_LENGTH)) {
            ok = 0;
            goto done;
        }
        if (ext >= 2 && edid[EDID_LENGTH] == EDID_BLOCK_MAP)
            mapped = 1;
        else if (!cea_ext_parse(edid + EDID_LENGTH, info))
            goto done;
    }
    if (ext >= 2 && !edid_read_extensions(ext, mapped, edid + 2 * EDID_LENGTH, info))
        ok = 0;

done:
    if (!ok) {
        info->hdmi = 1;
        info->ycc = 0;
        info->blocks = 0;
        info->pixclk = EDID_NO_PIXCLK;
        info->rate = EDID_NO_RATE;
        info->max_tmds = 0;
        info->max_pixels = 0;
        info->unsupported = 0;
    }
    return ok;
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: edid_block1_peek: a third full site of 0x3A85
 * (see edid_raw_read), which puts the block ahead of 0x3A9E, 0x3AAD and 0x3AB3, where the
 * image has it. Without it the block is still cut, the image's 17 bytes, but behind 0x3AB3:
 * 117 rows (0x3A85's, by place), 701 of 726 bytes in place.
 * MEASURED: the length differs from edid_read's 0x80 because the same MOV R3,#80H /
 * MOV R5,#80H / MOV R7,#0A0H tail at two more sites makes a block the image does not have.
 * Chosen: the length, the name. */
void edid_block1_peek(unsigned char *p)
{
    ddc_read(EDID_SLAVE, EDID_LENGTH, 32, p + EDID_LENGTH);    /* length chosen */
}
#endif

/* REMOVED BY THE LINKER: cea_header_ok: 0x3C37, 0x3D43 and 0x3D49 (p[1], p[2], p[3] through
 * ?C?CLDOPTR). 0x3D43 and 0x3D49 have two image sites each, a six byte jump block at two
 * sites saves nothing, and without this neither is produced; 0x3C37 needs a fifth site to lie
 * ahead of 0x3C3D. Chosen: the tests, the name. */
bit cea_header_ok(unsigned char *p)
{
    if (p[0] != CTA_EXT || p[1] != CTA_EXT_REV3)
        return 0;
    return p[2] >= CTA_DB_OFFSET && (p[3] & CTA_YCC_MASK);
}

/* 0x6459 cea_ext_parse: one CEA-861 extension block: video, audio, vendor and extended tag
 * data blocks. */
bit cea_ext_parse(unsigned char *ext, struct edid_info *caps)
{
    unsigned char type;
    unsigned char len;
    unsigned char i;
    unsigned char end;
    unsigned char *blk;
    unsigned char j;
    int pos;
    int off;
    bit hdmi;

    /* CTA-861 rev 3 header: [0]=0x02 tag, [1]=3 rev, [2]=d (DTD start), [3][5:4]=YCbCr 444/422 */
    hdmi = 0;
    end = 0;
    blk = ext;
    if (*blk != CTA_EXT)
        return 1;
    if (blk[1] != CTA_EXT_REV3)
        return 1;
    caps->ycc = blk[3] & CTA_YCC_MASK;
    i = 0;
    end = blk[2];                       /* d: byte offset where detailed timings start */
    /* Walk Data Block Collection at ext[4..d-1]; each header byte is (tag << 5) | payload_len */
    while (i < end) {
        pos = i;
        off = i + CTA_DB_OFFSET;
        off &= EDID_LENGTH - 1;
        blk = ext + off;
        type = *blk >> 5;               /* tag code, bits 7:5 */
        if ((len = *blk & CTA_DB_LEN_MASK, pos) + len > end)
            return 1;
        switch (type) {
        case CTA_DB_VIDEO:              /* Short Video Descriptors (SVDs) */
            edid_max_mode(blk, len, caps);
            break;
        case CTA_DB_AUDIO:              /* 3 byte Short Audio Descriptors (SADs); flag non-LPCM */
            for (j = 1; j <= len; j += CTA_SAD_LEN)
                if ((blk[j] & CTA_SAD_FORMAT) != CTA_SAD_LPCM)
                    caps->unsupported = 1;
            break;
        case CTA_DB_EXTENDED_TAG:       /* blk[1] = extended tag code; allowlist known tags */
            switch (blk[1]) {
            case CTA_EXT_DB_VIDEO_CAP:
            case CTA_EXT_DB_VENDOR_VIDEO:
            case CTA_EXT_DB_COLORIMETRY:
            case CTA_EXT_DB_MISC_AUDIO:
            case CTA_EXT_DB_VENDOR_AUDIO:
                break;
            default:
                caps->unsupported = 1;
                break;
            }
            break;
        case CTA_DB_VENDOR:             /* HDMI 1.4 VSDB: IEEE OUI 00-0C-03 (03 0C 00 LE) */
            if (blk[1] == HDMI_OUI_0 && blk[2] == HDMI_OUI_1 && blk[3] == HDMI_OUI_2) {
                caps->hdmi = 1;
                hdmi = 1;
                hdmi_vsdb_parse(blk, len, caps);
            } else {
                caps->unsupported = 1;
            }
            break;
        }
        i += len;
        i++;
    }
    return hdmi;
}

#ifdef MS2131_LIB2027
/* REMOVED BY THE LINKER (lib): edid_raw_read: the base block read alone. Without it 0x4537
 * is laid behind the descriptor block 0x4552. Chosen: the name, the read. */
void edid_raw_read(unsigned char *p)
{
    ddc_bb_read_buf(EDID_SLAVE, 0, EDID_LENGTH, p);
}

/* REMOVED BY THE LINKER (lib): edid_parse: as above, with edid_read's two reads. Its three
 * edid + 0x80 sites tie with edid_read's three and, defined first, own the block 0x45F4, whose
 * MOV DPTR,#0 is this removed frame; edid_read enters at 0x45F7. Chosen: the reads' places. */
bit edid_parse(unsigned char *edid, struct edid_info *info)
{
    unsigned char ext;
    bit ok;

    ok = 1;
    info->hdmi = 0;
    info->ycc = 0;
    info->blocks = 0;
    info->pixclk = EDID_NO_PIXCLK;
    info->rate = EDID_NO_RATE;
    info->max_tmds = 0;
    info->max_pixels = 0;
    info->unsupported = 0;

    ddc_bb_read_buf(EDID_SLAVE, 0, EDID_LENGTH, edid);
    if (!edid_header_check(edid) || !edid_block_checksum_ok(edid)) {
        ok = 0;
        goto done;
    }
    info->blocks = 1;
    ext = edid[EDID_EXT_COUNT] & EDID_EXT_MASK;
    edid_parse_descriptors(edid, info);
    if (ext) {
        info->blocks = 2;
        ddc_bb_read_buf(EDID_SLAVE, EDID_LENGTH, EDID_LENGTH, edid + EDID_LENGTH);
        if (!edid_block_checksum_ok(edid + EDID_LENGTH)) {
            ok = 0;
            goto done;
        }
        cea_ext_parse(edid + EDID_LENGTH, info);
        if (ext >= 2)
            info->blocks = 3;
    }
done:
    if (!ok) {
        info->hdmi = 1;
        info->ycc = 0;
        info->blocks = 0;
        info->pixclk = EDID_NO_PIXCLK;
        info->rate = EDID_NO_RATE;
        info->max_tmds = 0;
        info->max_pixels = 0;
        info->unsupported = 0;
    }
    return ok;
}

/* lib 0x5F16 edid_read: the same over the bit banged bus. It stands below cea_ext_parse: the
 * first such site in file order decides the moved load of 0x4537, and only cea_ext_parse's
 * moves MOV DPTR,#buf above the add (0x4541); edid_read's XCH A,R1 store would move MOV A,R3
 * instead and lose the 0x4549 entry. */
bit edid_read(unsigned char *edid, struct edid_info *info)
{
    unsigned char blk_no;
    unsigned char ext;
    bit ok;
    bit mapped;

    blk_no = 0;
    ext = 0;
    ok = 1;
    mapped = 0;

    info->hdmi = 0;
    info->ycc = 0;
    info->blocks = 0;
    info->pixclk = EDID_NO_PIXCLK;
    info->rate = EDID_NO_RATE;
    info->max_tmds = 0;
    info->max_pixels = 0;
    info->unsupported = 0;

    memset(edid, 0, EDID_BUF_LEN);

    if (always_false()) {
        ok = 0;
        goto done;
    }
    ddc_bb_read_buf(EDID_SLAVE, 0, EDID_HEADER_LEN, edid);
    if (!edid_header_check(edid)) {
        ok = 0;
        goto done;
    }
    ddc_bb_read_buf(EDID_SLAVE, 0, EDID_LENGTH, edid);
    if (!edid_block_checksum_ok(edid)) {
        ok = 0;
        goto done;
    }
    info->blocks = 1;
    ext = edid[EDID_EXT_COUNT] & EDID_EXT_MASK;
    edid_blocks = ext + 1;
    edid_parse_descriptors(edid, info);

    if (ext) {
        info->blocks = 2;
        ddc_bb_read_buf(EDID_SLAVE, EDID_LENGTH, EDID_LENGTH, edid + EDID_LENGTH);
        if (!edid_block_checksum_ok(edid + EDID_LENGTH)) {
            ok = 0;
            goto done;
        }
        if (ext >= 2 && edid[EDID_LENGTH] == EDID_BLOCK_MAP)
            mapped = 1;
        else if (!cea_ext_parse(edid + EDID_LENGTH, info))
            goto done;
    }
    if (ext >= 2 && !edid_read_extensions(ext, mapped, edid + 2 * EDID_LENGTH, info))
        ok = 0;

done:
    if (!ok) {
        info->hdmi = 1;
        info->ycc = 0;
        info->blocks = 0;
        info->pixclk = EDID_NO_PIXCLK;
        info->rate = EDID_NO_RATE;
        info->max_tmds = 0;
        info->max_pixels = 0;
        info->unsupported = 0;
    }
    return ok;
}
#endif

#ifdef MS2131_LIB2027
/* lib 0xA0AE edid_read_extensions: the same over the bit banged bus, which selects segment 1
 * by writing the E-DDC segment pointer before each block, whatever dst is. */
bit edid_read_extensions(unsigned char last, bit mapped, unsigned char *dst,
                         struct edid_info *info)
{
    unsigned char blk;
    unsigned char off;
    unsigned char scratch[EDID_LENGTH];
    unsigned char i;

    off = 0;
    for (blk = 2; blk <= last; blk++) {
        ddc_bb_write_ptr(EDDC_SEGPTR_SLAVE, 1);
        if (dst != (unsigned char *)0) {
            ddc_bb_read_buf(EDID_SLAVE, off, EDID_LENGTH, dst + off);
            for (i = 0; i < EDID_LENGTH; i++)
                ;
            if (!edid_block_checksum_ok(dst + off)) {
                switch (last) {
                default:
                    return 0;
                }
            }
            if (mapped) {
                if (!cea_ext_parse(dst + off, info))
                    return 0;
            }
        } else {
            ddc_bb_read_buf(EDID_SLAVE, off, EDID_LENGTH, scratch);
        }
        off += EDID_LENGTH;
    }
    return 1;
}
#else
/* 0x9714 edid_read_extensions: extension blocks 2..last over E-DDC, each checksummed and, when
 * mapped, parsed. The null test compares with (unsigned char *)0: the image tests all three
 * pointer bytes (0x3B73 / ORL A,R2 / ORL A,R3). The switch is the join 0x976F needs (see the
 * header). */
bit edid_read_extensions(unsigned char last, bit mapped, unsigned char *dst,
                         struct edid_info *info)
{
    unsigned char blk;
    unsigned char off;
    unsigned char scratch[EDID_LENGTH];
    unsigned char i;

    off = 0;
    for (blk = 2; blk <= last; blk++) {     /* blocks 2 and 3, segment 1 */
        if (dst != (unsigned char *)0) {
            ddc_read_seg(EDID_SLAVE, off, EDID_LENGTH, dst + off);
            for (i = 0; i < EDID_LENGTH; i++)
                ;
            if (!edid_block_checksum_ok(dst + off)) {
                switch (last) {
                default:
                    return 0;
                }
            }
            if (mapped) {
                if (!cea_ext_parse(dst + off, info))
                    return 0;
            }
        } else {
            ddc_read_seg(EDID_SLAVE, off, EDID_LENGTH, scratch);
        }
        off += EDID_LENGTH;
    }
    return 1;
}
#endif

/* REMOVED BY THE LINKER: edid_extensions_fetch: 0x3B83. The pointer plus offset of
 * edid_read_extensions (0x9745) is lifted with MOV DPTR,#dst hoisted above MOV R5,A: a
 * reordered pair, whose second member has another pointer; and 0x3B83 lies between 0x3B7B and
 * 0x3B93, which with the image's own sites it cannot reach. The second p + off is a 0x3B89
 * site. Without it 0x3B83 is not produced. Chosen: the loop, the checksum call, the name. */
#ifdef MS2131_LIB2027
/* lib: the pair of 0x4537 with edid_read_extensions, and a scratch read: the second site of
 * 0x4778 and 0x46F2. Chosen: the else branch. */
void edid_extensions_fetch(unsigned char n, unsigned char *p)
{
    unsigned char off;
    unsigned char scratch[EDID_LENGTH];

    off = 0;
    while (n--) {
        if (p != (unsigned char *)0) {
            ddc_bb_read_buf(EDID_SLAVE, off, EDID_LENGTH, p + off);
            edid_block_checksum_ok(p + off);
        } else {
            ddc_bb_read_buf(EDID_SLAVE, off, EDID_LENGTH, scratch);
        }
        off += EDID_LENGTH;
    }
}
#else
/* Non-lib build: reads segment 1 extension blocks via hardware ddc_read_seg (no scratch branch). */
void edid_extensions_fetch(unsigned char n, unsigned char *p)
{
    unsigned char off;

    off = 0;
    while (n--) {
        if (p != (unsigned char *)0) {
            ddc_read_seg(EDID_SLAVE, off, EDID_LENGTH, p + off);
            edid_block_checksum_ok(p + off);
        }
        off += EDID_LENGTH;
    }
}
#endif

/* 0xD1C7 edid_parse_descriptors: the base block's four 18 byte descriptors, from 0x36. */
void edid_parse_descriptors(unsigned char *edid, struct edid_info *info)
{
    unsigned char row;
    unsigned char y;

    for (row = 0; row < EDID_DTD_COUNT; row++) {
        y = row * EDID_DESC_LEN + EDID_DTD_FIRST;
        edid_parse_descriptor(edid, y, 0, info);
    }
}

/* 0xD3DD hdmi_vic_scan: which HDMI_VICs (HDMI 1.4) a VSDB lists: 1 to 3 are
 * 3840x2160 at 30, 25 and 24 Hz, 4 is 4096x2160 at 24 Hz. */
unsigned char hdmi_vic_scan(unsigned char *p, unsigned char n)
{
    unsigned char i;
    unsigned char tags;

    tags = 0;
    for (i = 0; i < n; i++) {
        if (p[i] > 0 && p[i] < HDMI_4Kx2K_24HZ_SMPTE)
            tags |= HDMI_VIC_UHD;
        else if (p[i] == HDMI_4Kx2K_24HZ_SMPTE)
            tags |= HDMI_VIC_DCI;
    }
    return tags;
}

/* 0xDE10 edid_header_check: the EDID header, 00 FF FF FF FF FF FF 00. */
bit edid_header_check(unsigned char *p)
{
    unsigned char i;

    if (p[0] || p[EDID_HEADER_END])
        return 0;
    for (i = 1; i < EDID_HEADER_END; i++)
        if (p[i] != EDID_HEADER_FILL)   /* bytes 1..6 */
            return 0;
    return 1;
}

/* 0xE78E edid_block_checksum_ok: one 128 byte EDID block sums to zero. */
bit edid_block_checksum_ok(unsigned char volatile *block)
{
    unsigned char i, sum;

    sum = 0;
    i = 0;
    do {
        sum += block[i];
    } while (++i != EDID_LENGTH);
    return sum == 0;
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: edid_byte: 0x3B7B (MOV DPL,R7 in front of 0x3B7D)
 * has two image sites, cea_ext_parse and edid_header_check, and is cut without this. This and
 * edid_byte7 are two more, which put it ahead of 0x3B83 and 0x3B89, where the image has it.
 * Without it 0x3B7B is byte identical but behind 0x3B89: 118 rows, 718 of 726 bytes in
 * place. Chosen: all but the read. */
unsigned char edid_byte(unsigned char n, unsigned char *p) { return p[n]; }

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: edid_byte7: the fourth site of 0x3B7B, see
 * edid_byte; without it the same: 0x3B7B behind 0x3B89, 118 rows, 718 bytes. Chosen: the mask,
 * the name. */
unsigned char edid_byte7(unsigned char n, unsigned char *p) { return p[n] & 0x7F; }

#ifdef MS2131_LIB2027
/* REMOVED BY THE LINKER (lib), BY BLOCK ORDER ONLY: edid_byte_at: a fifth full site of the
 * MOV DPL,R7 block 0x4605, which puts it ahead of the serial master's clock load 0x460D, where
 * the lib image has it. Chosen: all but the read. */
unsigned char edid_byte_at(unsigned char n, unsigned char *p) { return p[n]; }
#endif
