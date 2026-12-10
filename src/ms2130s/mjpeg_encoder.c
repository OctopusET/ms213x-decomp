/* GUESS: the MS2130S object mjpeg_encoder.c, bank 1 (work/link/b30s/groups.txt). Members in
 * definition order, copied verbatim from src/ms2131s/mjpeg_encoder.c (src/ms2130s/origin.tsv;
 * ?C_INITSEG records 83..84 in b30s for v_1ea7 and v_1ea6). Programs the relocated 0xFE00..0xFE67
 * 8-slice MJPEG encoder (MS2131 0xF800 + 0x600 plus 7 extra 8-byte slice banks at 0xFE30..0xFE67;
 * work/analysis/97-the-s-parts-first-map.md s5, s6, s7; ITU-T T.81).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952), no REGFILE.
 * LARGE places mjpeg_encoder_init's 11-byte local frame in XDATA; mjpeg_head_clear,
 * mjpeg_slice_config and mjpeg_encoder_setup have 0 locals and compile identically under LARGE. */
#include <absacc.h>
#include <intrins.h>
#include "ms213x_regs.h"
#include "dwc3.h"
#include "usb.h"

/* INFERRED ?C_INITSEG records 103-104 (0x1EA6..0x1EA7), merged into mjpeg_encoder.c from
 * ram_1ea6.c in M8-3 (work/analysis/91: one XDATA segment per module, a module's records one
 * run): 0x1EA6..0x1EA7 sits ahead of spi_nor_flash.c's two-byte frames and after ram_1ea4.c's
 * record 102 (0x1EA4..0x1EA5). */
/* GUESS v_1ea7 and v_1ea6: named by address; readers B1:C230, B1:C696, B1:C7A5 and B1:CFB5
 * live in hdmi_input.c. */

unsigned char xdata v_1ea7 = 0;
unsigned char xdata v_1ea6 = 0;

#define MJPEG_CTRL_RESET    0x02
#define MJPEG_CTRL_ENABLE   0x01

#define BLK0_422_BYTE0      0x21
#define BLK0_422_BYTE1      0x10
#define BLK0_444_BYTE0      0x11
#define BLK0_444_BYTE1      0x00
#define BLK12_BYTE0         0x11
#define BLK12_BYTE1         0x07

/* Extra slice descriptor banks 1..7 at 0xFE30..0xFE67 (8 B/bank, mirroring bank 0 at 0xFE04..0xFE0B) */
#define MJPEG_SLICE_BASE        0xFE30
#define MJPEG_SLICE_STRIDE      8
#define MJPEG_SLICE_H(s)        (MJPEG_SLICE_BASE + ((s) - 1) * MJPEG_SLICE_STRIDE)
#define MJPEG_SLICE_CFG_A(s)    (MJPEG_SLICE_BASE + ((s) - 1) * MJPEG_SLICE_STRIDE + 2)
#define MJPEG_SLICE_LAST_MCU(s) (MJPEG_SLICE_BASE + ((s) - 1) * MJPEG_SLICE_STRIDE + 6)

#define MJPEG_CFG_A_HI          0x01
#define MJPEG_CFG_A_LO          0xE6    /* S value (MS2131 uses 0xE2; note 97 s7) */
#define MJPEG_MCU_W_422         16      /* 4:2:2: 16x8 pixel MCU */
#define MJPEG_MCU_W_444         8       /* 4:4:4: 8x8 pixel MCU */
#define MJPEG_MCU_H             8
#define MJPEG_SLICE_DEFAULT     8
#define MJPEG_SLICE_MASK        0xC0    /* MJPEG_CTRL[7:6]: 00=8, 01=4, 10=2, 11=1 */
#define MJPEG_SLICE_4           0x40
#define MJPEG_SLICE_2           0x80
#define MJPEG_SLICE_1           0xC0

extern unsigned char xdata cfg_lut_no;          /* 0x1CAE, hdmi_input.c */
extern void lut128_load(unsigned char row);     /* B1:C442, lut_pad_spi_init_b1.c */

/* Forward prototypes for address-order definitions */
void mjpeg_head_clear(void);
void mjpeg_slice_config(unsigned char slices, unsigned char mode);
void mjpeg_encoder_init(unsigned char qtab_id);
void mjpeg_encoder_setup(void);

/* MEASURED B1:A15C, 5 B own (entry B1:A15F..A163 with 3 B LX51 call-site prelude
 * B1:A15C..A15E). Verbatim b31s mjpeg_encoder.c:mjpeg_encoder_setup. */
void mjpeg_encoder_setup(void)
{
    mjpeg_encoder_init(cfg_lut_no);
}

/* MEASURED B1:A164, 991 B. Verbatim from src/ms2131s/mjpeg_encoder.c:_mjpeg_encoder_init.
 * Programs the 8-slice MJPEG encoder (0xFE00..0xFE67; work/analysis/97-the-s-parts-first-map.md
 * s5..s7, ITU-T T.81) for the committed UVC frame (frames_mjpeg_ss/hs[cur_frame - 1]) and
 * quantisation table qtab_id:
 *   1. Resets and enables MJPEG_CTRL (0xFE20, 8-NOP hold), clears MJPEG_HEAD, configures
 *      8 slices in 4:2:2 via mjpeg_slice_config(8, 0) (v_1ea7 = 8, v_1ea6 = 0).
 *   2. Broadcasts BE16 height and fixed MJPEG_CFG_A (01 E6 00 00; MS2131 uses E2) across
 *      slice bank 0 (0xFE04..0xFE0B) and banks 1..7 (0xFE30 + 8 * (s - 1)).
 *   3. Divides horizontal MCU columns (width / mcu_w, mcu_w = 16 for 4:2:2 or 8 for 4:4:4)
 *      across v_1ea7 slices and assigns blk_plus1 to the first rem slices (1..7) and blk_base
 *      to the rest (BE16 per-slice MCU count minus 1 at +0x06..+0x07 of each 8-byte bank).
 *   4. Writes BE16 MJPEG_FRAME_WIDTH, zero MJPEG_CFG_B, T.81 component sampling factors
 *      MJPEG_BLK0..2 (2x1 Y / 1x1 Cb,Cr for 4:2:2; 1x1 all for 4:4:4), MJPEG_CFG_C (00 01),
 *      uploads the Q-table (lut128_load), mirrors LE16 ENC_WIDTH/ENC_HEIGHT, and arms
 *      MJPEG_HEAD (00 00 00 01). */
void mjpeg_encoder_init(unsigned char qtab_id)
{
    unsigned char rem = 0;
    unsigned char mcu_w = 1;
    unsigned long blk_base = 0;
    unsigned long blk_plus1 = 0;

    /* Reset pulse on MJPEG_CTRL (0xFE20); 8 NOPs hold reset before enabling. */
    XBYTE[MJPEG_CTRL] = MJPEG_CTRL_RESET;
    _nop_(); _nop_(); _nop_(); _nop_();
    _nop_(); _nop_(); _nop_(); _nop_();
    XBYTE[MJPEG_CTRL] = 0;
    XBYTE[MJPEG_CTRL] = MJPEG_CTRL_ENABLE;

    mjpeg_head_clear();
    mjpeg_slice_config(MJPEG_SLICE_DEFAULT, 0); /* 8 slices (v_1ea7 = 8), 4:2:2 (v_1ea6 = 0) */

    /* Broadcast BE16 frame height to bank 0 (0xFE04..0xFE05) and banks 1..7 (0xFE30 + 8*k). */
    if (dwc->speed == USB_SPEED_SUPER) {
        XBYTE[MJPEG_FRAME_HEIGHT] = XBYTE[MJPEG_SLICE_H(1)] = XBYTE[MJPEG_SLICE_H(2)] =
        XBYTE[MJPEG_SLICE_H(3)] = XBYTE[MJPEG_SLICE_H(4)] = XBYTE[MJPEG_SLICE_H(5)] =
        XBYTE[MJPEG_SLICE_H(6)] = XBYTE[MJPEG_SLICE_H(7)] =
            frames_mjpeg_ss[cur_frame - 1].height >> 8;
        XBYTE[MJPEG_FRAME_HEIGHT + 1] = XBYTE[MJPEG_SLICE_H(1) + 1] = XBYTE[MJPEG_SLICE_H(2) + 1] =
        XBYTE[MJPEG_SLICE_H(3) + 1] = XBYTE[MJPEG_SLICE_H(4) + 1] = XBYTE[MJPEG_SLICE_H(5) + 1] =
        XBYTE[MJPEG_SLICE_H(6) + 1] = XBYTE[MJPEG_SLICE_H(7) + 1] =
            frames_mjpeg_ss[cur_frame - 1].height;
    } else {
        XBYTE[MJPEG_FRAME_HEIGHT] = XBYTE[MJPEG_SLICE_H(1)] = XBYTE[MJPEG_SLICE_H(2)] =
        XBYTE[MJPEG_SLICE_H(3)] = XBYTE[MJPEG_SLICE_H(4)] = XBYTE[MJPEG_SLICE_H(5)] =
        XBYTE[MJPEG_SLICE_H(6)] = XBYTE[MJPEG_SLICE_H(7)] =
            frames_mjpeg_hs[cur_frame - 1].height >> 8;
        XBYTE[MJPEG_FRAME_HEIGHT + 1] = XBYTE[MJPEG_SLICE_H(1) + 1] = XBYTE[MJPEG_SLICE_H(2) + 1] =
        XBYTE[MJPEG_SLICE_H(3) + 1] = XBYTE[MJPEG_SLICE_H(4) + 1] = XBYTE[MJPEG_SLICE_H(5) + 1] =
        XBYTE[MJPEG_SLICE_H(6) + 1] = XBYTE[MJPEG_SLICE_H(7) + 1] =
            frames_mjpeg_hs[cur_frame - 1].height;
    }

    /* Fixed 4-byte bank config 01 E6 00 00 across all 8 banks (+2..+5; S uses 0xE6 vs MS2131 0xE2). */
    XBYTE[MJPEG_CFG_A] = XBYTE[MJPEG_SLICE_CFG_A(1)] = XBYTE[MJPEG_SLICE_CFG_A(2)] =
    XBYTE[MJPEG_SLICE_CFG_A(3)] = XBYTE[MJPEG_SLICE_CFG_A(4)] = XBYTE[MJPEG_SLICE_CFG_A(5)] =
    XBYTE[MJPEG_SLICE_CFG_A(6)] = XBYTE[MJPEG_SLICE_CFG_A(7)] = MJPEG_CFG_A_HI;
    XBYTE[MJPEG_CFG_A + 1] = XBYTE[MJPEG_SLICE_CFG_A(1) + 1] = XBYTE[MJPEG_SLICE_CFG_A(2) + 1] =
    XBYTE[MJPEG_SLICE_CFG_A(3) + 1] = XBYTE[MJPEG_SLICE_CFG_A(4) + 1] = XBYTE[MJPEG_SLICE_CFG_A(5) + 1] =
    XBYTE[MJPEG_SLICE_CFG_A(6) + 1] = XBYTE[MJPEG_SLICE_CFG_A(7) + 1] = MJPEG_CFG_A_LO;
    XBYTE[MJPEG_CFG_A + 3] = XBYTE[MJPEG_SLICE_CFG_A(1) + 3] = XBYTE[MJPEG_SLICE_CFG_A(2) + 3] =
    XBYTE[MJPEG_SLICE_CFG_A(3) + 3] = XBYTE[MJPEG_SLICE_CFG_A(4) + 3] = XBYTE[MJPEG_SLICE_CFG_A(5) + 3] =
    XBYTE[MJPEG_SLICE_CFG_A(6) + 3] = XBYTE[MJPEG_SLICE_CFG_A(7) + 3] = 0x00;
    XBYTE[MJPEG_CFG_A + 2] = XBYTE[MJPEG_SLICE_CFG_A(1) + 2] = XBYTE[MJPEG_SLICE_CFG_A(2) + 2] =
    XBYTE[MJPEG_SLICE_CFG_A(3) + 2] = XBYTE[MJPEG_SLICE_CFG_A(4) + 2] = XBYTE[MJPEG_SLICE_CFG_A(5) + 2] =
    XBYTE[MJPEG_SLICE_CFG_A(6) + 2] = XBYTE[MJPEG_SLICE_CFG_A(7) + 2] = 0x00;

    /* MCU width: 16 px for 4:2:2 (v_1ea6 == 0), 8 px for 4:4:4; height is always 8 px. */
    if (v_1ea6 == 0)
        mcu_w = MJPEG_MCU_W_422;
    else
        mcu_w = MJPEG_MCU_W_444;

    /* Per-slice MCU count minus 1: first rem slices take +1 MCU column (blk_plus1). */
    if (dwc->speed == USB_SPEED_SUPER) {
        blk_base = (unsigned long)(frames_mjpeg_ss[cur_frame - 1].width / mcu_w / v_1ea7)
                   * (frames_mjpeg_ss[cur_frame - 1].height / MJPEG_MCU_H) - 1;
        blk_plus1 = (unsigned long)(frames_mjpeg_ss[cur_frame - 1].width / mcu_w / v_1ea7 + 1)
                    * (frames_mjpeg_ss[cur_frame - 1].height / MJPEG_MCU_H) - 1;
        rem = (frames_mjpeg_ss[cur_frame - 1].width / mcu_w) % v_1ea7;
    } else {
        blk_base = (unsigned long)(frames_mjpeg_hs[cur_frame - 1].width / mcu_w / v_1ea7)
                   * (frames_mjpeg_hs[cur_frame - 1].height / MJPEG_MCU_H) - 1;
        blk_plus1 = (unsigned long)(frames_mjpeg_hs[cur_frame - 1].width / mcu_w / v_1ea7 + 1)
                    * (frames_mjpeg_hs[cur_frame - 1].height / MJPEG_MCU_H) - 1;
        rem = (frames_mjpeg_hs[cur_frame - 1].width / mcu_w) % v_1ea7;
    }

    /* Distribute remainder columns across slice banks 0..7 (BE16 at 0xFE0A and 0xFE36 + 8*k). */
    switch (rem) {
    case 1:
        XBYTE[MJPEG_FRAME_128PX_LAST] = blk_plus1 >> 8;
        XBYTE[MJPEG_FRAME_128PX_LAST + 1] = blk_plus1;
        XBYTE[MJPEG_SLICE_LAST_MCU(1)] = XBYTE[MJPEG_SLICE_LAST_MCU(2)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(3)] = XBYTE[MJPEG_SLICE_LAST_MCU(4)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(5)] = XBYTE[MJPEG_SLICE_LAST_MCU(6)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(7)] = blk_base >> 8;
        XBYTE[MJPEG_SLICE_LAST_MCU(1) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(2) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(3) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(4) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(5) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(6) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(7) + 1] = blk_base;
        break;
    case 2:
        XBYTE[MJPEG_FRAME_128PX_LAST] = XBYTE[MJPEG_SLICE_LAST_MCU(1)] = blk_plus1 >> 8;
        XBYTE[MJPEG_FRAME_128PX_LAST + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(1) + 1] = blk_plus1;
        XBYTE[MJPEG_SLICE_LAST_MCU(2)] = XBYTE[MJPEG_SLICE_LAST_MCU(3)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(4)] = XBYTE[MJPEG_SLICE_LAST_MCU(5)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(6)] = XBYTE[MJPEG_SLICE_LAST_MCU(7)] = blk_base >> 8;
        XBYTE[MJPEG_SLICE_LAST_MCU(2) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(3) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(4) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(5) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(6) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(7) + 1] = blk_base;
        break;
    case 3:
        XBYTE[MJPEG_FRAME_128PX_LAST] = XBYTE[MJPEG_SLICE_LAST_MCU(1)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(2)] = blk_plus1 >> 8;
        XBYTE[MJPEG_FRAME_128PX_LAST + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(1) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(2) + 1] = blk_plus1;
        XBYTE[MJPEG_SLICE_LAST_MCU(3)] = XBYTE[MJPEG_SLICE_LAST_MCU(4)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(5)] = XBYTE[MJPEG_SLICE_LAST_MCU(6)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(7)] = blk_base >> 8;
        XBYTE[MJPEG_SLICE_LAST_MCU(3) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(4) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(5) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(6) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(7) + 1] = blk_base;
        break;
    case 4:
        XBYTE[MJPEG_FRAME_128PX_LAST] = XBYTE[MJPEG_SLICE_LAST_MCU(1)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(2)] = XBYTE[MJPEG_SLICE_LAST_MCU(3)] = blk_plus1 >> 8;
        XBYTE[MJPEG_FRAME_128PX_LAST + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(1) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(2) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(3) + 1] = blk_plus1;
        XBYTE[MJPEG_SLICE_LAST_MCU(4)] = XBYTE[MJPEG_SLICE_LAST_MCU(5)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(6)] = XBYTE[MJPEG_SLICE_LAST_MCU(7)] = blk_base >> 8;
        XBYTE[MJPEG_SLICE_LAST_MCU(4) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(5) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(6) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(7) + 1] = blk_base;
        break;
    case 5:
        XBYTE[MJPEG_FRAME_128PX_LAST] = XBYTE[MJPEG_SLICE_LAST_MCU(1)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(2)] = XBYTE[MJPEG_SLICE_LAST_MCU(3)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(4)] = blk_plus1 >> 8;
        XBYTE[MJPEG_FRAME_128PX_LAST + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(1) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(2) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(3) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(4) + 1] = blk_plus1;
        XBYTE[MJPEG_SLICE_LAST_MCU(5)] = XBYTE[MJPEG_SLICE_LAST_MCU(6)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(7)] = blk_base >> 8;
        XBYTE[MJPEG_SLICE_LAST_MCU(5) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(6) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(7) + 1] = blk_base;
        break;
    case 6:
        XBYTE[MJPEG_FRAME_128PX_LAST] = XBYTE[MJPEG_SLICE_LAST_MCU(1)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(2)] = XBYTE[MJPEG_SLICE_LAST_MCU(3)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(4)] = XBYTE[MJPEG_SLICE_LAST_MCU(5)] = blk_plus1 >> 8;
        XBYTE[MJPEG_FRAME_128PX_LAST + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(1) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(2) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(3) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(4) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(5) + 1] = blk_plus1;
        XBYTE[MJPEG_SLICE_LAST_MCU(6)] = XBYTE[MJPEG_SLICE_LAST_MCU(7)] = blk_base >> 8;
        XBYTE[MJPEG_SLICE_LAST_MCU(6) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(7) + 1] = blk_base;
        break;
    case 7:
        XBYTE[MJPEG_FRAME_128PX_LAST] = XBYTE[MJPEG_SLICE_LAST_MCU(1)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(2)] = XBYTE[MJPEG_SLICE_LAST_MCU(3)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(4)] = XBYTE[MJPEG_SLICE_LAST_MCU(5)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(6)] = blk_plus1 >> 8;
        XBYTE[MJPEG_FRAME_128PX_LAST + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(1) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(2) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(3) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(4) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(5) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(6) + 1] = blk_plus1;
        XBYTE[MJPEG_SLICE_LAST_MCU(7)] = blk_base >> 8;
        XBYTE[MJPEG_SLICE_LAST_MCU(7) + 1] = blk_base;
        break;
    default:
        XBYTE[MJPEG_FRAME_128PX_LAST] = XBYTE[MJPEG_SLICE_LAST_MCU(1)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(2)] = XBYTE[MJPEG_SLICE_LAST_MCU(3)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(4)] = XBYTE[MJPEG_SLICE_LAST_MCU(5)] =
        XBYTE[MJPEG_SLICE_LAST_MCU(6)] = XBYTE[MJPEG_SLICE_LAST_MCU(7)] = blk_base >> 8;
        XBYTE[MJPEG_FRAME_128PX_LAST + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(1) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(2) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(3) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(4) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(5) + 1] =
        XBYTE[MJPEG_SLICE_LAST_MCU(6) + 1] = XBYTE[MJPEG_SLICE_LAST_MCU(7) + 1] = blk_base;
        break;
    }

    /* Frame width (BE16 at 0xFE0C..0xFE0D). */
    if (dwc->speed == USB_SPEED_SUPER) {
        XBYTE[MJPEG_FRAME_WIDTH] = frames_mjpeg_ss[cur_frame - 1].width >> 8;
        XBYTE[MJPEG_FRAME_WIDTH + 1] = frames_mjpeg_ss[cur_frame - 1].width;
    } else {
        XBYTE[MJPEG_FRAME_WIDTH] = frames_mjpeg_hs[cur_frame - 1].width >> 8;
        XBYTE[MJPEG_FRAME_WIDTH + 1] = frames_mjpeg_hs[cur_frame - 1].width;
    }

    XBYTE[MJPEG_CFG_B] = 0;                     /* 0xFE0E..0xFE11 = 00 00 00 00 */
    XBYTE[MJPEG_CFG_B + 1] = 0;
    XBYTE[MJPEG_CFG_B + 2] = 0;
    XBYTE[MJPEG_CFG_B + 3] = 0;

    /* T.81 component sampling blocks: Y (0x21 2x1 for 4:2:2, 0x11 1x1 for 4:4:4), Cb/Cr (0x11). */
    if (v_1ea6 == 0) {
        XBYTE[MJPEG_BLK0] = BLK0_422_BYTE0;
        XBYTE[MJPEG_BLK0 + 1] = BLK0_422_BYTE1;
    } else {
        XBYTE[MJPEG_BLK0] = BLK0_444_BYTE0;
        XBYTE[MJPEG_BLK0 + 1] = BLK0_444_BYTE1;
    }
    XBYTE[MJPEG_BLK0 + 2] = 0;
    XBYTE[MJPEG_BLK0 + 3] = 0;
    XBYTE[MJPEG_BLK1] = BLK12_BYTE0;
    XBYTE[MJPEG_BLK1 + 1] = BLK12_BYTE1;
    XBYTE[MJPEG_BLK1 + 2] = 0;
    XBYTE[MJPEG_BLK1 + 3] = 0;
    XBYTE[MJPEG_BLK2] = BLK12_BYTE0;
    XBYTE[MJPEG_BLK2 + 1] = BLK12_BYTE1;
    XBYTE[MJPEG_BLK2 + 2] = 0;
    XBYTE[MJPEG_BLK2 + 3] = 0;
    XBYTE[MJPEG_CFG_C] = 0;
    XBYTE[MJPEG_CFG_C + 1] = 1;

    lut128_load(qtab_id);

    /* Encoder mirror dimensions (LE16 at 0xFE21..0xFE24, opposite byte order to 0xFE04/0xFE0C). */
    if (dwc->speed == USB_SPEED_SUPER) {
        XBYTE[ENC_WIDTH] = frames_mjpeg_ss[cur_frame - 1].width;
        XBYTE[ENC_WIDTH + 1] = frames_mjpeg_ss[cur_frame - 1].width >> 8;
        XBYTE[ENC_HEIGHT] = frames_mjpeg_ss[cur_frame - 1].height;
        XBYTE[ENC_HEIGHT + 1] = frames_mjpeg_ss[cur_frame - 1].height >> 8;
    } else {
        XBYTE[ENC_WIDTH] = frames_mjpeg_hs[cur_frame - 1].width;
        XBYTE[ENC_WIDTH + 1] = frames_mjpeg_hs[cur_frame - 1].width >> 8;
        XBYTE[ENC_HEIGHT] = frames_mjpeg_hs[cur_frame - 1].height;
        XBYTE[ENC_HEIGHT + 1] = frames_mjpeg_hs[cur_frame - 1].height >> 8;
    }

    /* Arm encoder (0xFE00..0xFE03 = 00 00 00 01). */
    XBYTE[MJPEG_HEAD] = 0;
    XBYTE[MJPEG_HEAD + 1] = 0;
    XBYTE[MJPEG_HEAD + 2] = 0;
    XBYTE[MJPEG_HEAD + 3] = 1;
}

/* MEASURED B1:CF81, 9 B. MS2131 mjpeg_encoder.c:mjpeg_head_clear */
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

/* MEASURED B1:C46D (b30s), 91 B. S only: configures MJPEG_CTRL[7:6] slice count (8->00,
 * 4->01, 2->10, default 1->11), records the active slice count in v_1ea7, and sets the
 * chroma flag v_1ea6 (0 = 4:2:2, 1 = 4:4:4). Called once from mjpeg_encoder_init with (8, 0). */
/* GUESS the function and parameter names mjpeg_slice_config, slices, mode. */
void mjpeg_slice_config(unsigned char slices, unsigned char mode)
{
    switch (slices) {
    case 8:                                     /* MJPEG_CTRL[7:6] = 00: 8 slices */
        v_1ea7 = 8;
        XBYTE[MJPEG_CTRL] &= ~MJPEG_SLICE_MASK;
        break;
    case 4:                                     /* MJPEG_CTRL[7:6] = 01: 4 slices */
        v_1ea7 = 4;
        XBYTE[MJPEG_CTRL] &= ~MJPEG_SLICE_2;
        XBYTE[MJPEG_CTRL] |= MJPEG_SLICE_4;
        break;
    case 2:                                     /* MJPEG_CTRL[7:6] = 10: 2 slices */
        v_1ea7 = 2;
        XBYTE[MJPEG_CTRL] &= ~MJPEG_SLICE_4;
        XBYTE[MJPEG_CTRL] |= MJPEG_SLICE_2;
        break;
    default:                                    /* MJPEG_CTRL[7:6] = 11: 1 slice */
        v_1ea7 = 1;
        XBYTE[MJPEG_CTRL] |= MJPEG_SLICE_1;
        break;
    }

    if (mode == 0)
        v_1ea6 = 0;                             /* 4:2:2 (16x8 MCU) */
    else
        v_1ea6 = 1;                             /* 4:4:4 (8x8 MCU) */
}
