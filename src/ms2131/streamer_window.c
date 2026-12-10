/* MS2131 firmware, matching reconstruction: the streamer SFR window mode, and the audio clock
 * block.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/c25c.c, work/analysis/88). Two functions:
 *
 *   0xC25C  streamer_sfr_mode     91 bytes
 *   0xCBB0  audio_clk_block_init  78 bytes
 *
 * streamer_sfr_mode writes four bytes through window B (address port 0xDD:0xDE, data port
 * 0xD9..0xDC, ann_inputfmt.md) at the start of both video buffers, 0x0000 and 0x7800. They
 * read as a UVC payload header (UVC 1.5 2.4.3.3; round 105): byte 0, the length, is 12 or 2,
 * the TRB size the same caller queues, and byte 1 sets PTS and SCR exactly when the length
 * leaves room for them. Bit 6, the spec's ERR, is set unless vs_halted; read as ERR it would
 * mark every frame bad (Linux uvcvideo returns such buffers as errors, or drops them with
 * nodrop=0), so either the hardware rewrites it or it is not ERR: unknown. Callers:
 * uvc_stream_start (0x4DD6), which runs inside CLEAR_FEATURE while vs_halted is 1
 * (usb_ep0_control.c), and usb_ram_init (0xE98D).
 *
 * audio_clk_block_init writes 0xF0B0..0xF0B8; the image's values there are
 * 01 F1 0F 00 FF 1F DF 00 1F (ann_boot.md 6.6). Only AUD_CTRL bit 2, the mute, is known;
 * 0xF0B1..0xF0B8 are unknown, and "clock" in the name is a guess from 0xF0B5, 0xF0B6 and
 * 0xF0B8 being 1/8, 7/8 and 1/8 of 0xF0B4 as read back. Its one caller is audio_init
 * (0xC583). The two are one module by the map only.
 *
 * RAM. vs_halted, XDATA 0x116F, is M_254B's (dwc3_gadget.c defines it): an extern in usb.h.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE. At 7 the two are 95 and 79 bytes;
 * LARGE, 9 and SIZE build the same.
 *
 * WRITTEN UNNATURALLY, AND WHY.
 *   streamer_sfr_mode reads vs_halted into a local before it assigns the default; otherwise
 *     C51 loads the constant ahead of the MOVX and emits an if/else, not load and override.
 *   Its second half assigns through the parameter ep_pair, dead after its last test: that is
 *     what makes the two halves identical but for R6 against R7.
 *   0xF0B6 is XBYTE[0xF0B4] * 7 / 8 on the byte as read; with the byte cast to int first
 *     the function is 77 bytes.
 * MEASURED: all three forms above are load bearing; each other form misses.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "usb.h"

sfr REGB_D0     = 0xD9;
sfr REGB_D1     = 0xDA;
sfr REGB_D2     = 0xDB;
sfr REGB_D3     = 0xDC;
sfr REGB_ADDR_L = 0xDD;
sfr REGB_ADDR_H = 0xDE;

/* UVC payload header, bmHeaderInfo bits (UVC 1.5 2.4.3.3, Linux UVC_STREAM_*) */
#define UVC_STREAM_EOH      0x80
#define UVC_HDR_BIT6        0x40    /* the spec's ERR; see above */
#define UVC_STREAM_SCR      0x08
#define UVC_STREAM_PTS      0x04
#define UVC_HDR_LEN_PTS_SCR 12      /* 2 + 4 byte PTS + 6 byte SCR */
#define UVC_HDR_LEN_BARE    2

#define VIDEO_BUF1_PAGE     0x78    /* the second video buffer, 0x7800 */

/* 0xC25C. The payload header template at the head of both video buffers: with PTS and SCR
 * for ep_pair 0, bare otherwise. Both callers pass dev_config.ep_pair, whose meaning is
 * unknown. */
void streamer_sfr_mode(unsigned char ep_pair)
{
    unsigned char attr, halted_a, halted_b;

    REGB_ADDR_L = 0x00;
    REGB_ADDR_H = 0x00;
    if (ep_pair == 0) {
        REGB_D0 = UVC_HDR_LEN_PTS_SCR;
        halted_a = vs_halted;
        attr = UVC_STREAM_EOH | UVC_HDR_BIT6 | UVC_STREAM_SCR | UVC_STREAM_PTS;
        if (halted_a)
            attr = UVC_STREAM_EOH | UVC_STREAM_SCR | UVC_STREAM_PTS;
        REGB_D1 = attr;
    } else {
        REGB_D0 = UVC_HDR_LEN_BARE;
        halted_a = vs_halted;
        attr = UVC_STREAM_EOH | UVC_HDR_BIT6;
        if (halted_a)
            attr = UVC_STREAM_EOH;
        REGB_D1 = attr;
    }
    REGB_D2 = 0x00;
    REGB_D3 = 0x00;

    REGB_ADDR_L = 0x00;
    REGB_ADDR_H = VIDEO_BUF1_PAGE;
    if (ep_pair == 0) {
        REGB_D0 = UVC_HDR_LEN_PTS_SCR;
        halted_b = vs_halted;
        ep_pair = UVC_STREAM_EOH | UVC_HDR_BIT6 | UVC_STREAM_SCR | UVC_STREAM_PTS;
        if (halted_b)
            ep_pair = UVC_STREAM_EOH | UVC_STREAM_SCR | UVC_STREAM_PTS;
        REGB_D1 = ep_pair;
    } else {
        REGB_D0 = UVC_HDR_LEN_BARE;
        halted_b = vs_halted;
        ep_pair = UVC_STREAM_EOH | UVC_HDR_BIT6;
        if (halted_b)
            ep_pair = UVC_STREAM_EOH;
        REGB_D1 = ep_pair;
    }
    REGB_D2 = 0x00;
    REGB_D3 = 0x00;
}

/* 0xCBB0. Programs 0xF0B0..0xF0B8 once at audio_init (same sequence on MS2130 and S;
 * work/analysis/96-the-registers-without-names.md). Final values: 01 F1 0F 00 FF 1F DF 00 1F.
 * Field meanings for 0xF0B1..0xF0B8 are unknown (1/8 and 7/8 of 0xF0B4 look like watermarks,
 * unproven). */
void audio_clk_block_init(void)
{
    XBYTE[0xF0B1] |= 0xF3;                      /* net 0xF1 after bit 1 clear below */
    XBYTE[0xF0B2] = 0x0F;                       /* fixed 0x0F */
    XBYTE[0xF0B3] = 0x00;                       /* fixed 0x00 */
    XBYTE[0xF0B4] = 0xFF;                       /* read back below for 1/8 and 7/8 thresholds */
    XBYTE[0xF0B5] = XBYTE[0xF0B4] >> 3;         /* 0x1F (1/8 of 0xF0B4) */
    XBYTE[0xF0B6] = XBYTE[0xF0B4] * 7 / 8;      /* 0xDF (7/8 of 0xF0B4) */
    XBYTE[0xF0B1] &= ~0x02;                     /* clears bit 1; S has a separate setter for bit 1 */
    XBYTE[AUD_CTRL] |= 0x01;                    /* 0xF0B0 bit 0, set only here; unknown */
    XBYTE[0xF0B8] = XBYTE[0xF0B4] >> 3;         /* 0x1F (same 1/8 value as 0xF0B5) */
}
