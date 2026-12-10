/* MS2131 firmware, matching reconstruction: the audio mute state, AUD_CTRL_MUTE (video.h).
 *
 * ONE VENDOR MODULE (round 108 partition, spi_flash_probe.c, work/analysis/88). One function:
 *
 *   0xEFE8  audio_mute_get  12 bytes
 *
 * AUD_CTRL bit 2 as a byte, 0 or 1. The one caller is uac_get_cur (0xDCF9 in 0xDCE9), the
 * audio feature unit GET_CUR, which replies with it for control selector 1, MUTE_CONTROL in
 * UAC 1.0. 0xF0B0 is the first register of the audio clock block 0xF0B0..0xF0B8 that
 * audio_clk_block_init programs.
 *
 * The file name is wrong: nothing here touches the SPI flash.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED) OMF2, no REGFILE. OMF2 is load bearing: with it C51
 * emits MOV R7,#0 / JNB / MOV R7,#1, the preset and skip the image has; without it C51 returns
 * from each arm, 13 bytes. The row was recorded OBJECTADVANCED PACK(6), which implies OMF2
 * (as 0x7626 in pixel_clock_pll.c); under OBJECTADVANCED LX51 does not size sort the module
 * and puts it after the CONST tail, 0xF72B, not 0xEFE8.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "video.h"

/* 0xEFE8. The UAC mute state, 1 when muted. */
unsigned char audio_mute_get(void)
{
    return (XBYTE[AUD_CTRL] & AUD_CTRL_MUTE) ? 1 : 0;
}
