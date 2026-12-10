/* MS2131 firmware, matching reconstruction: the audio path's boot setup.
 *
 * THE MODULE unsorted/c583.c of the round 113 partition (work/plan/r113/partition.tsv). The
 * file keeps the module's old name. One function:
 *
 *     0xC583  audio_init   87   (work/decomp/ms2131/ann_boot.md 6.6)
 *
 * The audio clock block (audio_clk_block_init, 0xF0B0-0xF0B8), the mixer preset, three
 * enable bits whose meaning is unknown, the 48 kHz rate published to the UAC side
 * (audio_rate_publish, audio_rate_shadow.c), the 0xF084 triple per mode, and the SDK
 * sample's default HDMI audio config. One caller, main at 0x5520, which passes 0.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: round 117:
 *   LARGE   load bearing. mode lives in main's overlay tree at 0x1AA6 (work/analysis/91),
 *           and audio_rate_publish's second long goes to that LARGE function's XDATA
 *           parameter block at 0x1AE5 through ?C?LSTKXDATA. SMALL builds 84 bytes.
 *   8, 9, SIZE the same 87 bytes; 7 is 97.
 *
 * The tail is a switch, not an if chain: an if chain tests mode with CJNE, where the image has
 * the switch compare chain DEC A / JZ / INC A / JNZ.
 */
#include <absacc.h>
#include "video.h"

extern void audio_clk_block_init(void);                              /* 0xCBB0 */
extern void audio_mix_preset(void);                                  /* 0xEBCE */
extern void sys_default_hdmi_audio_config(void);                    /* 0xED89 */

#define AUDIO_INIT_RATE  48000UL     /* Hz, the UAC sample rate published at boot */
#define AUDIO_RATE2      192000UL    /* AUD_RATE2_HZ, every caller's; meaning unknown */

/* 0xF084..0xF086 are written only here, one triple per mode (work/analysis/96: mode 0 writes
 * 40 71 02, mode 1 writes 80 71 02; S parts mirror the triple to 0xF025..0xF027; meaning
 * unknown). C51 reaches 0xF085 and 0xF086 by INC DPTR. */

/* 0xC583, 87 bytes. Boot setup of the audio path; mode 0 is the only value passed. */
void audio_init(unsigned char mode)
{
    audio_clk_block_init();
    audio_mix_preset();
    XBYTE[0xF00D] |= 0x04;      /* bit 2 set here; 0xF005 bit 2 comes later in hdmi_mode_apply (note 96) */
    XBYTE[0xF061] |= 0x40;      /* bit 6, only writer in non-S; reads 0x4D locked (note 96) */
    XBYTE[0xF098] |= 0x11;      /* bits 4, 0, only writer; reads 0x11 everywhere, absent on S (note 96) */
    audio_rate_publish(AUDIO_INIT_RATE, AUDIO_RATE2);
    switch (mode) {
    case 0:
        XBYTE[0xF084] = 0x40;   /* mode 0 triple: 40 71 02 (note 96; meaning unknown) */
        XBYTE[0xF085] = 0x71;
        XBYTE[0xF086] = 0x02;
        break;
    case 1:
        XBYTE[0xF084] = 0x80;   /* mode 1 triple: 80 71 02 (unused by main) */
        XBYTE[0xF085] = 0x71;
        XBYTE[0xF086] = 0x02;
        break;
    }
    sys_default_hdmi_audio_config();
}
