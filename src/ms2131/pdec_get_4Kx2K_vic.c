/* MS2131 firmware, matching reconstruction: two packet decoder reads of the MS7200 SDK.
 *
 * ONE VENDOR MODULE (round 108 partition, usb_fifo_burst.c, work/analysis/88). Two functions:
 *
 *   0xD617  pdec_get_audio_sample_packet  61 bytes
 *   0xE500  pdec_get_4Kx2K_vic            40
 *
 * Both have one caller, hdmi_rx_controller_get_input_config (0x6153, hdmi_rx_phy.c).
 *
 * The RAM map once put 0xD617 in vendor_cmd_channel.c's module for the bytes it reads
 * (work/analysis/91). The link order does not allow it: the 61 byte CODE ties put 0xD617
 * between SCALER_SIZE and SCALER_INPUT_STAGE, and ?C_INITSEG puts VENDOR_CMD_CHANNEL after
 * USB_EP0_CONTROL. This module lies in that window and is its SDK sibling.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(8,SPEED) C51VER(956), no REGFILE.
 *   LARGE        under SMALL 0xD617 builds 59 bytes.
 *   C51VER(956)  V9.59 and later turn 0xE500's three SJMP-to-shared-RET arms into RETs at
 *                OPTIMIZE(8); V9.56 does not. V9.60.7.0 builds 37 bytes.
 *   8            the level at which the duplicate default arm merges. 9 builds the same.
 *
 * WRITTEN AS THE SDK WRITES IT: `case 1` and `default` are two arms with one body, the
 * default last. Written `default: case 1:` C51 drops the case 1 test and emits an SJMP to
 * itself; as two arms it emits the image's ADD A,#3 at +23, and OPTIMIZE(8) merges them.
 */
#include "ms213x_regs.h"
#include "ms213x.h"
#include "video.h"
#include <absacc.h>

/* The MS7200's channel status byte registers, MISC block 0x52..0x54 there. Here these
 * addresses are RAM inside vendor_cmd_channel.c's buf, which nothing else names
 * (work/analysis/91): the port reads bytes the MS2131 has no hardware behind. */
#define REG_MISC_C_BYTE2  0x52
#define REG_MISC_C_BYTE3  0x53
#define REG_MISC_C_BYTE4  0x54

/* IEC 60958-3 channel status byte 4, word length: 0x3 and 0xA are 20 bit, 0xB 24 bit */
#define CS_WORD_20_OF_24  0x03
#define CS_WORD_20_OF_20  0x0a
#define CS_WORD_24_OF_24  0x0b

/* 0xD617. The SDK's _drv_pdec_get_audio_sample_packet_infomation, line for line: fills the
 * SDK's AUDIO_SAMPLE_PACKET_T, mode at +0 left. Its one caller,
 * hdmi_rx_controller_get_input_config (hdmi_rx_phy.c), takes bits and channels as its audio
 * fallbacks. */
void pdec_get_audio_sample_packet(unsigned char *packet)
{
    unsigned char v;

    packet[1] = XBYTE[REG_MISC_C_BYTE3] & 0x0f;     /* rate */
    v = XBYTE[REG_MISC_C_BYTE4] & 0x0f;
    if (v == CS_WORD_20_OF_24 || v == CS_WORD_20_OF_20)
        packet[2] = HDMI_AUD_LENGTH_20BITS;
    else if (v == CS_WORD_24_OF_24)
        packet[2] = HDMI_AUD_LENGTH_24BITS;
    else
        packet[2] = HDMI_AUD_LENGTH_16BITS;
    packet[3] = XBYTE[REG_MISC_C_BYTE2] & 0x0f;     /* channels */
}

/* 0xE500. The SDK's _drv_pdec_get_4Kx2K_vic, case for case: the received HDMI vendor
 * specific InfoFrame's HDMI_VIC, PDEC_VSI_PAYLOAD0[15:8], with anything unknown read as
 * 4Kx2K 30 Hz. Its caller stores it as hdmi_vic. */
unsigned char pdec_get_4Kx2K_vic(void)
{
    unsigned char n = read32(PDEC_VSI_PAYLOAD0) >> 8;

    switch (n) {
    case 1:  n = HDMI_4Kx2K_30HZ; break;
    case 2:  n = HDMI_4Kx2K_25HZ; break;
    case 3:  n = HDMI_4Kx2K_24HZ; break;
    case 4:  n = HDMI_4Kx2K_24HZ_SMPTE; break;
    default: n = HDMI_4Kx2K_30HZ; break;
    }
    return n;
}
