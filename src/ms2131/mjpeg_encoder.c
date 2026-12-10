/* MS2131 firmware, matching reconstruction: MJPEG encoder setup, vendor module M_936E
 * (work/analysis/88).
 *
 *   0x7FA8  mjpeg_encoder_setup   252 bytes
 *   0x000E  mjpeg_head_clear        5 bytes, in a vector gap
 *   0xF0DD  mjpeg_head_set          6 bytes
 *   0x936E  Com, 190 bytes, 14 entries, all produced here in place, no stand-in
 *
 * Vendor code with no SDK or library counterpart: the same module is in the MS2109 mask
 * ROM (0x2DF7 setup, 0x5BD6 Com, 0x0006 / 0x808E head writers) with the register block at
 * 0xF500 instead of 0xF800 (work/scratch/mjpeg/REPORT.md). The hardware emits the JPEG
 * headers and entropy codes; the firmware only programs geometry and fixed bytes here
 * and uploads the quantisation table (lut128_load).
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(9,SPEED) OMF2, no REGFILE. OPTIMIZE(9) is the lowest
 * level that lifts the Com segment; SIZE cuts it differently; without OMF2 C51 takes LJMP
 * at 0x800F where the image has SJMP (work/analysis/65). The memory model does not matter.
 *
 * WRITTEN UNNATURALLY, each load bearing and explained where it appears: every table read
 * is its own if/else, the eight NOPs are written out, the table is extern with no first
 * bound.
 */

#include "ms213x_regs.h"
#include <absacc.h>
#include <intrins.h>
#include "dwc3.h"
#include "usb.h"

/* 128 pixel blocks in one frame, less one; at 4:2:2 a block would be one 16x8 MCU. */
#define BLOCKS(f)  ((unsigned long)(f).width * (f).height / 128 - 1)

#define MJPEG_CTRL_RESET   0x02
#define MJPEG_CTRL_ENABLE  0x01

/* The fixed first two bytes of MJPEG_BLK0 and of MJPEG_BLK1/2. Read as T.81's Hi<<4|Vi,
 * 0x21 and 0x11 would be 4:2:2's luma and chroma sampling; nothing beyond the constants
 * confirms it (work/scratch/mjpeg/REPORT.md). The second bytes are unknown. */
#define BLK0_BYTE0         0x21
#define BLK0_BYTE1         0x10
#define BLK12_BYTE0        0x11
#define BLK12_BYTE1        0x07

/* Clear the four head bytes; the first write after the reset pulse. Meaning unknown.
 * The three shared stores and the INC DPTR are Com entry 0x9421, so each writer is
 * LCALL 0x9421 then its own last byte. */
void mjpeg_head_clear(void)
{
    XBYTE[MJPEG_HEAD] = 0;
    XBYTE[MJPEG_HEAD + 1] = 0;
    XBYTE[MJPEG_HEAD + 2] = 0;
    XBYTE[MJPEG_HEAD + 3] = 0;
}

/* The last write of an encoder setup. */
void mjpeg_head_set(void)
{
    XBYTE[MJPEG_HEAD] = 0;
    XBYTE[MJPEG_HEAD + 1] = 0;
    XBYTE[MJPEG_HEAD + 2] = 0;
    XBYTE[MJPEG_HEAD + 3] = 1;
}

/* Program the encoder for the current UVC frame: reset, height, width and 128 pixel
 * block count, the fixed bytes, then MJPEG_HEAD 00 00 00 01. The frame is
 * frame_sizes[1] at SuperSpeed (2560x1440 in slot 2), frame_sizes[3] otherwise (1600x1200
 * there); the speed byte read is Com entry 0x93F5.
 *
 * Each table read is its own if/else with the writes repeated in both arms: C51 tail
 * merges the arms, and the join label after each if forces the fresh MOV DPTR at
 * MJPEG_CFG_A and MJPEG_CFG_B where straight line code would chain INC DPTR. The Com
 * entries are cut from these arms; 0x93BE is entered with B already holding the element
 * size, which no calling convention does, so it is a lifted run, not a function.
 */
void mjpeg_encoder_setup(void)
{
    /* Reset pulse on 0xF820 (MS2109 0xF520); bit roles read from write order alone. Eight
     * NOPs are the hold delay, emitted verbatim in the image rather than as a loop. */
    XBYTE[MJPEG_CTRL] = MJPEG_CTRL_RESET;
    _nop_(); _nop_(); _nop_(); _nop_();
    _nop_(); _nop_(); _nop_(); _nop_();
    XBYTE[MJPEG_CTRL] = 0;
    XBYTE[MJPEG_CTRL] = MJPEG_CTRL_ENABLE;

    mjpeg_head_clear();                         /* 0xF800..0xF803 = 00 00 00 00 */

    /* Frame height (0xF804:0xF805, BE16): SS uses frame_sizes[1], HS uses frame_sizes[3] */
    if (dwc->speed == USB_SPEED_SUPER) {
        XBYTE[MJPEG_FRAME_HEIGHT] = frame_sizes[1][cur_frame - 1].height >> 8;
        XBYTE[MJPEG_FRAME_HEIGHT + 1] = frame_sizes[1][cur_frame - 1].height;
    } else {
        XBYTE[MJPEG_FRAME_HEIGHT] = frame_sizes[3][cur_frame - 1].height >> 8;
        XBYTE[MJPEG_FRAME_HEIGHT + 1] = frame_sizes[3][cur_frame - 1].height;
    }
    XBYTE[MJPEG_CFG_A] = 1;                     /* 0xF806..0xF809 = 01 E2 00 00; unknown */
    XBYTE[MJPEG_CFG_A + 1] = 0xE2;
    XBYTE[MJPEG_CFG_A + 2] = 0;
    XBYTE[MJPEG_CFG_A + 3] = 0;

    /* 4:2:2 16x8 MCU count minus 1 (0xF80A:0xF80B, BE16) and width (0xF80C:0xF80D, BE16) */
    if (dwc->speed == USB_SPEED_SUPER) {
        XBYTE[MJPEG_FRAME_128PX_LAST] = BLOCKS(frame_sizes[1][cur_frame - 1]) >> 8;
        XBYTE[MJPEG_FRAME_128PX_LAST + 1] = BLOCKS(frame_sizes[1][cur_frame - 1]);
        XBYTE[MJPEG_FRAME_WIDTH] = frame_sizes[1][cur_frame - 1].width >> 8;
        XBYTE[MJPEG_FRAME_WIDTH + 1] = frame_sizes[1][cur_frame - 1].width;
    } else {
        XBYTE[MJPEG_FRAME_128PX_LAST] = BLOCKS(frame_sizes[3][cur_frame - 1]) >> 8;
        XBYTE[MJPEG_FRAME_128PX_LAST + 1] = BLOCKS(frame_sizes[3][cur_frame - 1]);
        XBYTE[MJPEG_FRAME_WIDTH] = frame_sizes[3][cur_frame - 1].width >> 8;
        XBYTE[MJPEG_FRAME_WIDTH + 1] = frame_sizes[3][cur_frame - 1].width;
    }
    /* Fixed constants matching MS2109 0xF50E..0xF51F (work/scratch/mjpeg/REPORT.md).
     * Per-component blocks at 0xF812/0xF816/0xF81A carry 0x21 (2x1 luma) and 0x11 (1x1
     * chroma) in T.81 Hi<<4|Vi form; remaining bytes unknown. */
    XBYTE[MJPEG_CFG_B] = 0;                     /* 0xF80E..0xF811 = 00 01 00 00 */
    XBYTE[MJPEG_CFG_B + 1] = 1;
    XBYTE[MJPEG_CFG_B + 2] = 0;
    XBYTE[MJPEG_CFG_B + 3] = 0;
    XBYTE[MJPEG_BLK0] = BLK0_BYTE0;             /* 0xF812..0xF815 = 21 10 00 00 (Y: 2x1) */
    XBYTE[MJPEG_BLK0 + 1] = BLK0_BYTE1;
    XBYTE[MJPEG_BLK0 + 2] = 0;
    XBYTE[MJPEG_BLK0 + 3] = 0;
    XBYTE[MJPEG_BLK1] = BLK12_BYTE0;            /* 0xF816..0xF819 = 11 07 00 00 (Cb: 1x1) */
    XBYTE[MJPEG_BLK1 + 1] = BLK12_BYTE1;
    XBYTE[MJPEG_BLK1 + 2] = 0;
    XBYTE[MJPEG_BLK1 + 3] = 0;
    XBYTE[MJPEG_BLK2] = BLK12_BYTE0;            /* 0xF81A..0xF81D = 11 07 00 00 (Cr: 1x1) */
    XBYTE[MJPEG_BLK2 + 1] = BLK12_BYTE1;
    XBYTE[MJPEG_BLK2 + 2] = 0;
    XBYTE[MJPEG_BLK2 + 3] = 0;
    XBYTE[MJPEG_CFG_C] = 0;                     /* 0xF81E..0xF81F = 00 01 */
    XBYTE[MJPEG_CFG_C + 1] = 1;

    /* Encoder width/height mirror (0xF821..0xF824): LE16, unlike BE16 at 0xF804/0xF80C */
    if (dwc->speed == USB_SPEED_SUPER) {
        XBYTE[ENC_WIDTH] = frame_sizes[1][cur_frame - 1].width;
        XBYTE[ENC_WIDTH + 1] = frame_sizes[1][cur_frame - 1].width >> 8;
        XBYTE[ENC_HEIGHT] = frame_sizes[1][cur_frame - 1].height;
        XBYTE[ENC_HEIGHT + 1] = frame_sizes[1][cur_frame - 1].height >> 8;
    } else {
        XBYTE[ENC_WIDTH] = frame_sizes[3][cur_frame - 1].width;
        XBYTE[ENC_WIDTH + 1] = frame_sizes[3][cur_frame - 1].width >> 8;
        XBYTE[ENC_HEIGHT] = frame_sizes[3][cur_frame - 1].height;
        XBYTE[ENC_HEIGHT + 1] = frame_sizes[3][cur_frame - 1].height >> 8;
    }

    mjpeg_head_set();                           /* 0xF800..0xF803 = 00 00 00 01; arm encoder */
}
