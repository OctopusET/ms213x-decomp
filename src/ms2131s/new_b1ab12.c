/* GUESS: the S object new_b1ab12.c, bank 1 (work/link/b31s/groups.txt): slot 44, S only; the
 * inventory's name hdmi_rx_front_init was by shape only (members.tsv).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "video.h"
#include "dwc3.h"
#include "usb.h"

#define AUD_RATE_48K            48000
#define AUD_RATE_96K            96000
#define AUD_RATE_192K           192000
#define AUD_RATE_HOLD_BIT       0x04    /* 0xF00D bit 2 */
#define AUD_RATE_192K_BIT       0x02    /* 0xF00A bit 1 */
#define AUD_IN_PULSE_BIT        0x02    /* 0xF0B1 bit 1 */
#define AUD_CTRL_EN             0x01
#define AUD_CTRL_EN_RUN         0x09    /* enable + run bits 3, 0 */
#define AUD_CTRL_6CH            0x40
#define AUD_CTRL_CH_KEEP        0x3F    /* clear bits 7:6 (2-channel) */
#define AUD_CTRL_16BIT_KEEP     0xCF    /* clear bits 5:4 (16-bit) */
#define AUD_CTRL_24BIT          0x10    /* bit 4 (24-bit) */
#define AUD_IN_CH_6             6
#define AUD_IN_BITS_16          16
#define AUD_COEFF_6CH           0
#define AUD_COEFF_2CH           9

#define ASP_MCLK_VAL            0x3C00
#define ASP_DIV0_MASK           0x03    /* ASP_MCLK_RATIO[1:0] */
#define ASP_DIV1_MASK           0x70    /* ASP_MCLK_RATIO[6:4] */
#define ASP_DIV1_SHIFT          4
#define ASP_DIV_48K             2
#define ASP_DIV_96K             1
#define ASP_DIV_192K            0
#define ASP_CH_MASK             0x07    /* ASP_FORMAT[2:0] */
#define ASP_CH_1                0
#define ASP_CH_2                1
#define ASP_CH_6                2
#define ASP_CH_8                3
#define ASP_BITS_MASK           0x70    /* ASP_FORMAT[6:4] */
#define ASP_BITS_8              0x00
#define ASP_BITS_16             0x10
#define ASP_BITS_24             0x20
#define ASP_BITS_32             0x30

static void reg_modify(unsigned int addr, unsigned char mask, unsigned char value);

#ifdef MS2131S_ZNXC006
/* MEASURED z6 X:1ED0: audio mute shadow synced to AUD_CTRL[2] by osd_logo_task. */
unsigned char xdata aud_mute_req;
#endif

/* MEASURED B1:AB12, 97 B. New: usb_set_interface passes dev_config.in_rate through slot 44
 * (C:6D5F LCALL C:2F44, LCALL C:0220): bit 2 of 0xF00D is cleared around three byte settings
 * of 0xF025..0xF027 and 0xF084..0xF086 by rate (the ?C?LCASE table at B1:AB22: 96000, 192000,
 * else), 192000 also sets bit 1 of 0xF00A; the closing 0xF00D |= 4 is the tail B1:A489
 * (work/analysis/96-the-registers-without-names.md, work/analysis/97-the-s-parts-first-map.md s6). */
/* GUESS the name; what the 0xF025/0xF084 triples control in silicon is unknown. */
void audio_in_rate_set(unsigned long rate)
{
    XBYTE[0xF00D] &= ~AUD_RATE_HOLD_BIT; /* hold audio block while updating rate triples */
    switch (rate) {
    case AUD_RATE_96K:
        XBYTE[0xF025] = 0x80;           /* 96 kHz triple -> 0xF025..0xF027 & 0xF084..0xF086 */
        XBYTE[0xF026] = 0x71;
        XBYTE[0xF027] = 0x02;
        XBYTE[0xF084] = 0x80;
        XBYTE[0xF085] = 0x71;
        XBYTE[0xF086] = 0x02;
        break;
    case AUD_RATE_192K:
        XBYTE[0xF025] = 0xFF;           /* 192 kHz triple + 0xF00A[1] */
        XBYTE[0xF026] = 0x6F;
        XBYTE[0xF027] = 0x02;
        XBYTE[0xF00A] |= AUD_RATE_192K_BIT;
        XBYTE[0xF084] = 0xFF;
        XBYTE[0xF085] = 0x6F;
        XBYTE[0xF086] = 0x02;
        break;
    default:
        XBYTE[0xF025] = 0x40;           /* 48 kHz (default) triple */
        XBYTE[0xF026] = 0x71;
        XBYTE[0xF027] = 0x02;
        XBYTE[0xF084] = 0x40;
        XBYTE[0xF085] = 0x71;
        XBYTE[0xF086] = 0x02;
        break;
    }
    XBYTE[0xF00D] |= AUD_RATE_HOLD_BIT; /* release audio block */
}

/* MEASURED B1:8B62, 8 B. MS2131 get_min_route.c:audio_mute_set */
/* MS2131 0xF09D. Mutes the audio: on the host's FU_MUTE, and from input_state_task while the HDMI
 * input restarts or the source sends AVMUTE; audio_mute_clear (frame_rate_mode.c) undoes it. */
void audio_mute_set(void)
{
#ifdef MS2131S_ZNXC006
    aud_mute_req = 1;
#else
    XBYTE[AUD_CTRL] |= AUD_CTRL_MUTE;
#endif
}

/* MEASURED B1:B7FA, 8 B. MS2131 frame_rate_mode.c:audio_mute_clear */
/* ---- MS2131 0xF0A5. Unmutes the audio; audio_mute_set (get_min_route.c) mutes it. */
void audio_mute_clear(void)
{
#ifdef MS2131S_ZNXC006
    aud_mute_req = 0;
#else
    XBYTE[AUD_CTRL] &= ~AUD_CTRL_MUTE;
#endif
}

/* MEASURED B1:B804, 12 B. MS2131 spi_flash_probe.c:audio_mute_get */
/* MS2131 0xEFE8. The UAC mute state, 1 when muted. */
unsigned char audio_mute_get(void)
{
#ifdef MS2131S_ZNXC006
    return aud_mute_req;
#else
    return (XBYTE[AUD_CTRL] & AUD_CTRL_MUTE) ? 1 : 0;
#endif
}

/* MEASURED B1:B810, 24 B. New: usb_set_interface's audio streaming IN arm passes the alt
 * through slot 48 (LJMP C:0234 at C:6D6A); nonzero pulses bit 1 of 0xF0B1 and sets bits 0 and 3
 * of AUD_CTRL, zero clears bit 0 (work/analysis/96-the-registers-without-names.md 0xF0B1). */
/* GUESS the name; what AUD_CTRL bits 0 and 3 and 0xF0B1 bit 1 do in silicon is unknown. */
void audio_in_enable(unsigned char on)
{
    if (on) {
        XBYTE[0xF0B1] |= AUD_IN_PULSE_BIT;      /* pulse 0xF0B1[1] on stream start */
        XBYTE[0xF0B1] &= ~AUD_IN_PULSE_BIT;
        XBYTE[AUD_CTRL] |= AUD_CTRL_EN_RUN;     /* enable/run bits 3 and 0 */
    } else {
        XBYTE[AUD_CTRL] &= ~AUD_CTRL_EN;        /* stop bit 0 */
    }
}

/* MEASURED B1:B831, 45 B. New: usb_set_interface passes dev_config's IN channels and bits
 * through slot 49 (C:6D54..C:6D5C); 6 channels set bit 6 of AUD_CTRL and write 0 to 0xD2A2,
 * 0xD2A4, 0xD2A6, other counts clear bits 6 and 7 and write 9 (the three stores are the block
 * B1:B85E); 16 bits clear bits 4 and 5, other widths set bit 4
 * (work/analysis/97-the-s-parts-first-map.md section 7). */
/* GUESS the name and the meaning of 0xD2A2..0xD2A6. */
void audio_in_format_set(unsigned char channels, unsigned char bits)
{
    if (channels == AUD_IN_CH_6) {
        XBYTE[AUD_CTRL] |= AUD_CTRL_6CH;        /* 6-channel mode */
        XBYTE[0xD2A2] = AUD_COEFF_6CH;
        XBYTE[0xD2A4] = AUD_COEFF_6CH;
        XBYTE[0xD2A6] = AUD_COEFF_6CH;
    } else {
        XBYTE[AUD_CTRL] &= AUD_CTRL_CH_KEEP;    /* 2-channel mode (bits 7:6 = 0) */
        XBYTE[0xD2A2] = AUD_COEFF_2CH;
        XBYTE[0xD2A4] = AUD_COEFF_2CH;
        XBYTE[0xD2A6] = AUD_COEFF_2CH;
    }
    if (bits == AUD_IN_BITS_16)
        XBYTE[AUD_CTRL] &= AUD_CTRL_16BIT_KEEP; /* 16-bit samples (bits 5:4 = 0) */
    else
        XBYTE[AUD_CTRL] |= AUD_CTRL_24BIT;      /* 24-bit samples (bit 4 set) */
}

/* MEASURED B1:BBE7, 14 B. MS2131 frame_rate_mode.c:f00c_bit5_update */
/* ---- MS2131 0xEF01. 0xF00C bit 5 from the caller's bit: the register's one bool20 site.
 * d0_block_init (hdmi_input.c) sets it after the audio serial port setup and
 * audio_serial_port.c clears it; what the bit does is unknown. */
void f00c_bit5_update(bit on)
{
    regModifyBool(0xF00C, 0x20, on);
}

/* MEASURED B1:BBF5, 202 B. New: usb_set_interface's audio streaming OUT arm calls it through slot
 * 50 (C:6DA5): by dev_config.out_rate (?C?LCASE at B1:BC03: 48000, 192000, else) programs
 * ASP_MCLK_RATIO (0xD093[1:0] and [6:4]) and ASP_MCLK_BY_800 (0xD091..0xD092 = 0x3C00); by
 * out_channels (1, 6, 8, else) and out_bits (8, 16, 32, else) programs ASP_FORMAT (0xD096[2:0]
 * and [6:4]; work/analysis/96-the-registers-without-names.md, work/analysis/28-audio-output.md).
 * sel is kept in XDATA (X:1B63) by taking its address, as MS2131's uvc_vs_probe_reply does its
 * loop counter: given a register, C51 builds MOV R1,A at B1:BBF6. */
/* GUESS the name and the field names; div[0] is 0 for every rate. */
void audio_out_apply(void)
{
    unsigned char xdata div[2];
    unsigned int xdata frac;
    unsigned char xdata sel;

    (void)&sel;                     /* in XDATA, X:1B63, not a register */

    sel = 0;
    /* Audio serial port MCLK divider (ASP_MCLK_RATIO 0xD093[6:4]) and ratio word (0x3C00) */
    switch (dev_config.out_rate) {
    case AUD_RATE_48K:
        div[0] = 0;
        div[1] = ASP_DIV_48K;           /* 48 kHz post-divider */
        frac = ASP_MCLK_VAL;
        break;
    case AUD_RATE_192K:
        div[0] = 0;
        div[1] = ASP_DIV_192K;          /* 192 kHz post-divider */
        frac = ASP_MCLK_VAL;
        break;
    default:
        div[0] = 0;
        div[1] = ASP_DIV_96K;           /* 96 kHz (default) post-divider */
        frac = ASP_MCLK_VAL;
        break;
    }
    reg_modify(ASP_MCLK_RATIO, ASP_DIV0_MASK, div[0]);
    reg_modify(ASP_MCLK_RATIO, ASP_DIV1_MASK, div[1] << ASP_DIV1_SHIFT);
    XBYTE[ASP_MCLK_BY_800] = frac;
    XBYTE[ASP_MCLK_BY_800 + 1] = frac >> 8;
    /* ASP_FORMAT (0xD096)[2:0]: 0=1ch, 1=2ch(default), 2=6ch, 3=8ch */
    switch (dev_config.out_channels) {
    case 1:  sel = ASP_CH_1; break;
    case 6:  sel = ASP_CH_6; break;
    case 8:  sel = ASP_CH_8; break;
    default: sel = ASP_CH_2; break;
    }
    reg_modify(ASP_FORMAT, ASP_CH_MASK, sel);
    /* ASP_FORMAT (0xD096)[6:4]: 0=8b, 1=16b, 2=24b(default), 3=32b */
    switch (dev_config.out_bits) {
    case 8:  sel = ASP_BITS_8; break;
    case 16: sel = ASP_BITS_16; break;
    case 32: sel = ASP_BITS_32; break;
    default: sel = ASP_BITS_24; break;
    }
    reg_modify(ASP_FORMAT, ASP_BITS_MASK, sel);
}

/* MEASURED B1:BCC3, 15 B. reg_modify.c's regModify text again, a second copy: audio_out_apply
 * calls it here (B1:BC2F, B1:BC3B through the call site block B1:BCBF; B1:BC83, B1:BCBD), and its
 * local reg_addr is X:1B64, after audio_out_apply's 1B5F..1B63 in the overlay. */
/* GUESS static, this object's helper under a name of its own; the public regModify is
 * reg_modify.c's B1:82C4. */
static void reg_modify(unsigned int addr, unsigned char mask, unsigned char value)
{
    unsigned int xdata reg_addr;

    reg_addr = addr;
    XBYTE[reg_addr] = (XBYTE[addr] & ~mask) | (value & mask);
}

/* MEASURED B1:C84F, 14 B. MS2131 gcp_avmute_sharpness.c:_sharpness_set, edited: S takes a bit
 * (B1:C84F MOV C,05H; the copied text misses there, item 0/5). Its one caller is
 * rx_interlace_set (B1:AAFF). members.tsv's origin, f065_bit3_apply (a bit parameter, 0xF065
 * bit 3), is CONST in all three operands; SHARPNESS bit 0 is sharpness_set's write, and note 97
 * s7 gives FC80 MS2131 sharpness_set's behaviour. */
/* MEASURED no S code writes 0xF065 bit 3 alone (the image scanned for 7F 65 7E F0: B0:810C,
 * hdmi_rx_config's regSetBits only). */
/* MS2131 0xF00B. 0xF6B0 bit 0, sharpness (regmap.md). */
void sharpness_set(bit on)
{
    regModifyBool(SHARPNESS, 0x01, on);
}
