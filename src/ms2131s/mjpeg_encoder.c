/* GUESS: the S object mjpeg_encoder.c, bank 1 (work/link/b31s/groups.txt). Members in
 * definition order; mjpeg_head_clear copied from src/ms2131 (mjpeg_encoder.c), the rest
 * written or edited for S (origin.tsv).
 *
 * Vendor-original MJPEG hardware block relocated from MS2131 0xF800..0xF827 to
 * 0xFE00..0xFE27, extended on S with 7 extra 8-byte slice descriptor banks at
 * 0xFE30..0xFE67 (slice 0 sits at 0xFE04..0xFE0B; work/scratch/mjpeg/REPORT.md,
 * work/analysis/97-the-s-parts-first-map.md sections 5-6). Hardware emits JPEG headers
 * and Huffman entropy coding; firmware programs geometry, sampling constants, slice MCU
 * counts, and the IJG zigzag quantisation table via lut128_load().
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952), no REGFILE.
 * LARGE places mjpeg_encoder_init's 11-byte local frame in XDATA (X:1BD9..X:1BE3);
 * mjpeg_head_clear, mjpeg_slice_config and mjpeg_encoder_setup have 0 locals and compile
 * identically under LARGE. */
#include <absacc.h>
#include <intrins.h>
#include "ms213x_regs.h"
#include "dwc3.h"
#include "usb.h"

/* INFERRED ?C_INITSEG records 103-104 (0x1EA6..0x1EA7), merged into mjpeg_encoder.c from
 * ram_1ea6.c in M8-3 (work/analysis/91: one XDATA segment per module, a module's records one
 * run): 0x1EA6..0x1EA7 sits ahead of spi_nor_flash.c's two-byte frames and after ram_1ea4.c's
 * record 102 (0x1EA4..0x1EA5). */
/* GUESS v_1ea7 and v_1ea6: named by address; set by mjpeg_slice_config (B1:CFB5) and read
 * by mjpeg_encoder_init (B1:C238). */

unsigned char xdata v_1ea7 = 0;         /* active slice count: 8, 4, 2, or 1 */
unsigned char xdata v_1ea6 = 0;         /* chroma mode: 0 = 4:2:2 (16x8 MCU), nonzero = 4:4:4 (8x8 MCU) */

#define MJPEG_CTRL_RESET    0x02
#define MJPEG_CTRL_ENABLE   0x01

/* Per-component block headers (T.81 Hi<<4|Vi sampling factors; byte 1 unknown, REPORT.md):
 * 4:2:2 uses Y=2x1 (0x21 0x10), 4:4:4 uses Y=1x1 (0x11 0x00), Cb/Cr use 1x1 (0x11 0x07). */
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

extern unsigned char xdata cfg_lut_no;          /* 0x2172, hdmi_input.c */
extern void lut128_load(unsigned char row);     /* B1:CF8A, lut_pad_spi_init_b1.c */

/* Forward prototypes for b31s address-order definitions */
void mjpeg_head_clear(void);
void mjpeg_slice_config(unsigned char slices, unsigned char mode);
void mjpeg_encoder_init(unsigned char qtab_id);
void mjpeg_encoder_setup(void);

/* MEASURED B1:C230, 5 B own (entry B1:C233..B1:C237 with 3 B LX51 call-site prelude
 * B1:C230..B1:C232 MOVX @DPTR,A / CLR EA from capture_release at B1:C1AD and B1:C224). S
 * only wrapper passing cfg_lut_no (X:2172) to mjpeg_encoder_init (dropped tail jump into
 * B1:C238), parallel to scaler_picture_defaults -> scaler_picture_init(in_arg_sts). */
void mjpeg_encoder_setup(void)
{
    mjpeg_encoder_init(cfg_lut_no);
}

/* MEASURED B1:C238, 1029 B. MS2131 mjpeg_encoder.c:mjpeg_encoder_setup, edited: S takes the
 * quantisation table index qtab_id in R7 (spilled to X:1BD9 at B1:C238..C23C, fallen into
 * from mjpeg_encoder_setup B1:C233..C237), compiles LARGE with locals at X:1BD9..X:1BE3,
 * calls mjpeg_slice_config(8, 0) (B1:C26E), programs all 8 hardware slice descriptor banks
 * (0xFE04..0xFE0B + 0xFE30..0xFE67) in reverse chained assignment order, changes MJPEG_CFG_A
 * from 01 E2 00 00 to 01 E6 00 00 (zeroing +3 before +2, B1:C31D..C35D), splits width/mcu_w
 * across v_1ea7 slices via a 7-entry jump table switch on rem (B1:C41F..C5A2), changes
 * MJPEG_CFG_B from 00 01 00 00 to 00 00 00 00 (B1:C5C2), selects MJPEG_BLK0 21 10 (4:2:2)
 * or 11 00 (4:4:4) on v_1ea6 (B1:C5CA), calls lut128_load(qtab_id) inline (B1:C5F6), and
 * inlines the trailing MJPEG_HEAD 00 00 00 01 writes (B1:C633..C63C). */
/* GUESS the function and local variable names mjpeg_encoder_init, qtab_id, rem, mcu_w,
 * blk_base, blk_plus1; the meaning of 0x01E6 in MJPEG_CFG_A is unknown. */
void mjpeg_encoder_init(unsigned char qtab_id)
{
    unsigned char rem = 0;
    unsigned char mcu_w = 1;
    unsigned long blk_base = 0;
    unsigned long blk_plus1 = 0;

    /* Reset pulse on MJPEG_CTRL (0xFE20); 8 explicit NOPs match vendor hold timing */
    XBYTE[MJPEG_CTRL] = MJPEG_CTRL_RESET;
    _nop_(); _nop_(); _nop_(); _nop_();
    _nop_(); _nop_(); _nop_(); _nop_();
    XBYTE[MJPEG_CTRL] = 0;
    XBYTE[MJPEG_CTRL] = MJPEG_CTRL_ENABLE;

    mjpeg_head_clear();
    mjpeg_slice_config(MJPEG_SLICE_DEFAULT, 0); /* 8 slices, 4:2:2 (16x8 MCU) */

    /* Frame height (BE16) replicated across slice 0 (0xFE04) and slices 1..7 (0xFE30 + 8*k) */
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

    /* MJPEG_CFG_A across all 8 slice banks = 01 E6 00 00 (MS2131 writes 01 E2 00 00; note 97 s7) */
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

    if (v_1ea6 == 0)
        mcu_w = MJPEG_MCU_W_422;        /* 4:2:2: 16x8 pixel MCU */
    else
        mcu_w = MJPEG_MCU_W_444;        /* 4:4:4: 8x8 pixel MCU */

    /* Split horizontal MCU columns across v_1ea7 slices; first rem slices get +1 MCU column */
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

    /* Per-slice last-MCU index (BE16): slices 0..rem-1 take blk_plus1, rest take blk_base */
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

    /* Frame width (BE16, 0xFE0C..0xFE0D) */
    if (dwc->speed == USB_SPEED_SUPER) {
        XBYTE[MJPEG_FRAME_WIDTH] = frames_mjpeg_ss[cur_frame - 1].width >> 8;
        XBYTE[MJPEG_FRAME_WIDTH + 1] = frames_mjpeg_ss[cur_frame - 1].width;
    } else {
        XBYTE[MJPEG_FRAME_WIDTH] = frames_mjpeg_hs[cur_frame - 1].width >> 8;
        XBYTE[MJPEG_FRAME_WIDTH + 1] = frames_mjpeg_hs[cur_frame - 1].width;
    }

    /* MJPEG_CFG_B = 00 00 00 00 (MS2131 writes 00 01 00 00); component blocks & CFG_C */
    XBYTE[MJPEG_CFG_B] = 0;
    XBYTE[MJPEG_CFG_B + 1] = 0;
    XBYTE[MJPEG_CFG_B + 2] = 0;
    XBYTE[MJPEG_CFG_B + 3] = 0;

    if (v_1ea6 == 0) {
        XBYTE[MJPEG_BLK0] = BLK0_422_BYTE0;     /* Y: 2x1 (4:2:2) */
        XBYTE[MJPEG_BLK0 + 1] = BLK0_422_BYTE1;
    } else {
        XBYTE[MJPEG_BLK0] = BLK0_444_BYTE0;     /* Y: 1x1 (4:4:4) */
        XBYTE[MJPEG_BLK0 + 1] = BLK0_444_BYTE1;
    }
    XBYTE[MJPEG_BLK0 + 2] = 0;
    XBYTE[MJPEG_BLK0 + 3] = 0;
    XBYTE[MJPEG_BLK1] = BLK12_BYTE0;            /* Cb: 1x1 */
    XBYTE[MJPEG_BLK1 + 1] = BLK12_BYTE1;
    XBYTE[MJPEG_BLK1 + 2] = 0;
    XBYTE[MJPEG_BLK1 + 3] = 0;
    XBYTE[MJPEG_BLK2] = BLK12_BYTE0;            /* Cr: 1x1 */
    XBYTE[MJPEG_BLK2 + 1] = BLK12_BYTE1;
    XBYTE[MJPEG_BLK2 + 2] = 0;
    XBYTE[MJPEG_BLK2 + 3] = 0;
    XBYTE[MJPEG_CFG_C] = 0;
    XBYTE[MJPEG_CFG_C + 1] = 1;

    lut128_load(qtab_id);               /* upload 128-byte IJG zigzag Q-table (0xFE26/0xFE27) */

    /* Encoder width/height mirror (LE16, 0xFE21..0xFE24, unlike BE16 at 0xFE04/0xFE0C) */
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

    /* Arm encoder (0xFE00..0xFE03 = 00 00 00 01; inlined form of removed mjpeg_head_set) */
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

/* MEASURED B1:CFB5, 91 B. S only: configures MJPEG_CTRL[7:6] slice count (8->00, 4->01,
 * 2->10, default->11), records the active slice count in v_1ea7 (0x1EA7), and sets the 4:4:4
 * chroma flag v_1ea6 (0x1EA6). Called once from mjpeg_encoder_init (B1:C26E) with (8, 0). */
/* GUESS the function and parameter names mjpeg_slice_config, slices, mode. */
void mjpeg_slice_config(unsigned char slices, unsigned char mode)
{
    /* MJPEG_CTRL[7:6] slice-count code: 00 = 8, 01 = 4, 10 = 2, 11 = 1 */
    switch (slices) {
    case 8:
        v_1ea7 = 8;
        XBYTE[MJPEG_CTRL] &= ~MJPEG_SLICE_MASK;
        break;
    case 4:
        v_1ea7 = 4;
        XBYTE[MJPEG_CTRL] &= ~MJPEG_SLICE_2;
        XBYTE[MJPEG_CTRL] |= MJPEG_SLICE_4;
        break;
    case 2:
        v_1ea7 = 2;
        XBYTE[MJPEG_CTRL] &= ~MJPEG_SLICE_4;
        XBYTE[MJPEG_CTRL] |= MJPEG_SLICE_2;
        break;
    default:
        v_1ea7 = 1;
        XBYTE[MJPEG_CTRL] |= MJPEG_SLICE_1;
        break;
    }

    if (mode == 0)
        v_1ea6 = 0;                     /* 4:2:2 (16x8 MCU) */
    else
        v_1ea6 = 1;                     /* 4:4:4 (8x8 MCU) */
}

/* REMOVED BY THE LINKER: MS2131 mjpeg_encoder.c:mjpeg_head_set (F14). */
void mjpeg_head_set(void)
{
    XBYTE[MJPEG_HEAD] = 0;
    XBYTE[MJPEG_HEAD + 1] = 0;
    XBYTE[MJPEG_HEAD + 2] = 0;
    XBYTE[MJPEG_HEAD + 3] = 1;
}
