/* GUESS: the MS2130S object new_b1ab12.c, bank 1 (work/link/b30s/groups.txt, slots 28..33).
 * Audio capture rate/enable/format control, UAC mute accessors, and sharpness_set; copied
 * verbatim from src/ms2131s/new_b1ab12.c minus audio_out_apply (MS2130S has no audio OUT;
 * src/ms2130s/origin.tsv, work/analysis/96-the-registers-without-names.md,
 * work/analysis/97-the-s-parts-first-map.md s6).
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

/* MEASURED B1:BE0D (b30s), 96 B. New for S: called by usb_set_interface with
 * dev_config.in_rate (work/analysis/97-the-s-parts-first-map.md s6,
 * work/analysis/96-the-registers-without-names.md 0xF084..0xF086). Holds 0xF00D bit 2 low
 * while writing matching 3-byte rate presets to 0xF025..0xF027 and 0xF084..0xF086 (96 kHz:
 * 80 71 02; 192 kHz: FF 6F 02 plus 0xF00A bit 1; default 48 kHz: 40 71 02). */
/* GUESS the name; exact hardware field meaning of 0xF025..0xF027 / 0xF084..0xF086 is unknown. */
void audio_in_rate_set(unsigned long rate)
{
    XBYTE[0xF00D] &= ~AUD_RATE_HOLD_BIT;        /* hold audio rate block */
    switch (rate) {
    case AUD_RATE_96K:
        XBYTE[0xF025] = 0x80;                   /* 96 kHz preset: 80 71 02 */
        XBYTE[0xF026] = 0x71;
        XBYTE[0xF027] = 0x02;
        XBYTE[0xF084] = 0x80;
        XBYTE[0xF085] = 0x71;
        XBYTE[0xF086] = 0x02;
        break;
    case AUD_RATE_192K:
        XBYTE[0xF025] = 0xFF;                   /* 192 kHz preset: FF 6F 02 + 0xF00A bit 1 */
        XBYTE[0xF026] = 0x6F;
        XBYTE[0xF027] = 0x02;
        XBYTE[0xF00A] |= AUD_RATE_192K_BIT;
        XBYTE[0xF084] = 0xFF;
        XBYTE[0xF085] = 0x6F;
        XBYTE[0xF086] = 0x02;
        break;
    default:
        XBYTE[0xF025] = 0x40;                   /* default 48 kHz preset: 40 71 02 */
        XBYTE[0xF026] = 0x71;
        XBYTE[0xF027] = 0x02;
        XBYTE[0xF084] = 0x40;
        XBYTE[0xF085] = 0x71;
        XBYTE[0xF086] = 0x02;
        break;
    }
    XBYTE[0xF00D] |= AUD_RATE_HOLD_BIT;         /* release audio rate block */
}

/* MEASURED B1:8721 (b30s), 8 B. MS2131 get_min_route.c:audio_mute_set */
/* MS2131 0xF09D. Mutes the audio: on the host's FU_MUTE, and from input_state_task while the HDMI
 * input restarts or the source sends AVMUTE; audio_mute_clear undoes it. */
void audio_mute_set(void)
{
    XBYTE[AUD_CTRL] |= AUD_CTRL_MUTE;
}

/* MEASURED B1:BF57 (b30s), 8 B. MS2131 frame_rate_mode.c:audio_mute_clear */
/* ---- MS2131 0xF0A5. Unmutes the audio; audio_mute_set mutes it. */
void audio_mute_clear(void)
{
    XBYTE[AUD_CTRL] &= ~AUD_CTRL_MUTE;
}

/* MEASURED B1:BF61 (b30s), 12 B. MS2131 spi_flash_probe.c:audio_mute_get */
/* MS2131 0xEFE8. The UAC mute state, 1 when muted. */
unsigned char audio_mute_get(void)
{
    return (XBYTE[AUD_CTRL] & AUD_CTRL_MUTE) ? 1 : 0;
}

/* MEASURED B1:BF12 (b30s), 24 B. New for S: usb_set_interface's audio streaming IN arm passes
 * the alt setting; nonzero pulses 0xF0B1 bit 1 and sets AUD_CTRL bits 3 and 0, zero clears
 * AUD_CTRL bit 0 (work/analysis/96-the-registers-without-names.md 0xF0B1). */
/* GUESS the name; exact role of AUD_CTRL bits 0 and 3 is unknown. */
void audio_in_enable(unsigned char on)
{
    if (on) {
        XBYTE[0xF0B1] |= AUD_IN_PULSE_BIT;      /* pulse audio block bit 1 */
        XBYTE[0xF0B1] &= ~AUD_IN_PULSE_BIT;
        XBYTE[AUD_CTRL] |= AUD_CTRL_EN_RUN;     /* enable + run bits 3,0 */
    } else {
        XBYTE[AUD_CTRL] &= ~AUD_CTRL_EN;        /* stop audio IN */
    }
}

/* MEASURED B1:BF2A (b30s), 45 B. New for S: usb_set_interface passes dev_config's IN channel
 * count and bit depth; 6ch sets AUD_CTRL bit 6 and clears 0xD2A2/D2A4/D2A6 to 0 (else clears
 * AUD_CTRL[7:6] and writes 9); 16-bit clears AUD_CTRL[5:4] (else sets bit 4 for 24-bit;
 * work/analysis/97-the-s-parts-first-map.md s6, s7). */
/* GUESS the name and the meaning of 0xD2A2..0xD2A6. */
void audio_in_format_set(unsigned char channels, unsigned char bits)
{
    if (channels == AUD_IN_CH_6) {
        XBYTE[AUD_CTRL] |= AUD_CTRL_6CH;        /* 6-channel mode */
        XBYTE[0xD2A2] = AUD_COEFF_6CH;
        XBYTE[0xD2A4] = AUD_COEFF_6CH;
        XBYTE[0xD2A6] = AUD_COEFF_6CH;
    } else {
        XBYTE[AUD_CTRL] &= AUD_CTRL_CH_KEEP;    /* 2-channel mode */
        XBYTE[0xD2A2] = AUD_COEFF_2CH;
        XBYTE[0xD2A4] = AUD_COEFF_2CH;
        XBYTE[0xD2A6] = AUD_COEFF_2CH;
    }
    if (bits == AUD_IN_BITS_16)
        XBYTE[AUD_CTRL] &= AUD_CTRL_16BIT_KEEP; /* 16-bit samples */
    else
        XBYTE[AUD_CTRL] |= AUD_CTRL_24BIT;      /* 24-bit samples */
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
