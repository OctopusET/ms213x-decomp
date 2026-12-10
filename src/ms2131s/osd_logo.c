/* V3b SPI-flash No-Signal Logo / OSD renderer for MS2131S_ZNXC006 (COMMON + D: overflow).
 *
 * Renders a 10 KiB raw 4bpp greyscale 260x77 splash bitmap stored at SPI flash
 * 0x1A000..0x1C7FF (V3b tail outside the container checksums; src/ms2131s/README.md,
 * work/link/z6/groups.txt, work/analysis/97-the-s-parts-first-map.md section 6).
 *
 * Flow:
 *   1. osd_logo_task() debounces loss of HDMI input (~1 s via logo_tmr0) while streaming
 *      is active, then calls osd_logo_enter() to freeze SDRAM capture writes (0xF582[3],
 *      0xFE82[3]) and reconfigure the output raster for the logo canvas (osd_area).
 *   2. Once the capture clock bit (0xF003[6]) is up, osd_logo_draw_step() advances one
 *      step per main-loop iteration: row 0 mutes video and clears SDRAM via
 *      osd_sdram_fill() (osd_fill_b1.c), rows 1..77 stream one 4bpp line from SPI flash
 *      and blit into SDRAM via the 4 KiB paged window (0x8000, 0xF057/0xF058), and the
 *      final step unmutes video and latches OSD_ROW_DONE.
 *   3. On valid HDMI input return, osd_logo_exit() clears capture-write freeze bits and
 *      restores live audio mute state.
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952).
 */
#ifdef MS2131S_ZNXC006
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "video.h"
#include "usb.h"

#define OSD_FLASH_ADDR      0x0001A000UL
#define OSD_LOGO_W          260
#define OSD_LOGO_H          77
#define OSD_TICK_LIMIT      200         /* Timer0 ticks (~1 s) */
#define OSD_STATE_LIVE      0
#define OSD_STATE_SUPPRESS  1
#define OSD_STATE_NOSIG     3
#define OSD_ROW_DONE        0xFFFFU
#define OSD_UV_WORD_BASE    0x000A0000UL
#define OSD_Y_FILL_WORDS    0x000A0000UL
#define OSD_UV_FILL_WORDS   0x00040000UL
#define OSD_YUY2_FILL_WORDS 0x00100000UL
#define OSD_LUMA_MAX        0xF3
#define OSD_LUMA_FULL       0xFF
#define OSD_NV12_BLACK_Y    0x00000000UL
#define OSD_NV12_NEUTRAL_UV 0x80808080UL
#define OSD_YUY2_BLACK      0x80008000UL
#define OSD_YUY2_NEUTRAL_UV 0x00800080UL
#define OSD_PX_HI_MASK      0xF0
#define OSD_PX_LO_MASK      0x0F
#define OSD_PX_SHIFT        4
#define OSD_FREEZE_BIT      0x08
#define OSD_CAP_CLK_BIT     0x40
#define OSD_UHD_VACTIVE     2160
#define OSD_FMT_NV12        3
#define OSD_SPI_MUX         0
#define OSD_SPI_DIV         2
#define OSD_SPI_MODE        0
#define OSD_NV12_PX_WORD    4
#define OSD_YUY2_PX_WORD    2

#define WIN_BASE            0x8000
#define WIN_WORDS           1024
#define WIN_WORD            4
#define WIN_PAGE_LO         0xF057
#define WIN_PAGE_HI         0xF058
#define WIN_ENABLE          0x80

extern bit in_is_valid;
extern unsigned int data logo_tmr0;             /* housekeeping_and_timer0.c, DATA 0x51 */
extern unsigned char xdata aud_mute_req;        /* new_b1ab12.c, X:1ED0 */
extern unsigned char xdata bandwidth_high;      /* hdmi_input.c, X:21E2 */
extern unsigned char xdata scaler_differ;       /* hdmi_input.c, X:2644 */
extern struct video_timing xdata out_timing;    /* hdmi_input.c, X:240E */

extern void video_output_halt(void);            /* slot 75, B1:AEF3 */
extern void video_output_resume(void);          /* slot 76, B1:C15E */
extern void frame_rate_apply(void);             /* slot 79, B1:AAE1 */
extern void pin_mux_select(unsigned char sel);  /* slot 92, B1:B529 */
extern void spi_flash_cfg_init(unsigned char div, unsigned char mode); /* slot 59, B1:DBBE */
extern void flash_read_api(unsigned long addr, unsigned int len, unsigned char *buf); /* slot 56 */
extern unsigned char osd_sdram_fill(unsigned long fill_word, unsigned long count,
                                    unsigned long base_addr); /* slot 85, B1:DD3B */

/* MEASURED ?C_INITSEG records 70..73 (definition order); Note 91 name sums mod 127
 * sort XDATA ascending: osd_row_idx (42, 0x28E1), osd_delay (59, 0x28E3),
 * osd_area (68, 0x28E4), osd_state (77, 0x28E8), osd_line_buf (114, 0x28E9).
 * 1024 B line buffer (max 2048 px at 4bpp) makes ?XD?OSD_LOGO 0x408 B (> 0x220 B
 * hole X:1DA0..1FBF), placing it after ?XD?HDMI_INPUT at X:28E1 by LX51 first-fit. */
bit osd_logo_active = 0;                                /* rec 70: BIT 0x1D (23.5) */
unsigned char xdata osd_state = 0;                      /* rec 71: X:28E8 */
unsigned char xdata osd_delay = 0;                      /* rec 72: X:28E3 */
struct frame_size xdata osd_area = { 1920, 1080 };      /* rec 73: X:28E4..28E7 */
unsigned int xdata osd_row_idx;                         /* X:28E1..28E2 */
unsigned char xdata osd_line_buf[1024];                 /* X:28E9..2CE8 */

static void osd_win_page_set(unsigned int page);
static void osd_win_write32(unsigned long index, unsigned long val);
void osd_draw_nv12(unsigned int x, unsigned int y, unsigned int w, unsigned int h,
                   unsigned char *buf);
void osd_draw_yuy2(unsigned int x, unsigned int y, unsigned int w, unsigned int h,
                   unsigned char *buf);
void osd_logo_draw_step(unsigned int x, unsigned int y, unsigned int w, unsigned int h,
                        unsigned long flash_addr);

/* MEASURED C:7F4C, 11 B (z6 only; LX51 deduplicates paged_word_window.c:_win_page_set
 * onto this body via LJMP C:7F4C).
 * Maps 4 KiB (1024 x 32-bit word) SDRAM page into XDATA 0x8000..0x8FFF by writing
 * page[7:0] to WIN_PAGE_LO (0xF057) and page[14:8] | WIN_ENABLE (0x80) to WIN_PAGE_HI. */
static void osd_win_page_set(unsigned int page)
{
    XBYTE[WIN_PAGE_LO] = (unsigned char)page;
    XBYTE[WIN_PAGE_HI] = (unsigned char)(page >> 8) | WIN_ENABLE;
}

/* MEASURED C:7F16, 54 B own (64 B folded). Direct 32-bit SDRAM word write via 0x8000 window:
 * selects the 1024-word page, writes one 32-bit BE word at the in-page offset, then closes
 * the window (WIN_PAGE_HI = 0). */
static void osd_win_write32(unsigned long index, unsigned long val)
{
    unsigned int win_addr;

    osd_win_page_set((unsigned int)(index / WIN_WORDS));
    win_addr = WIN_BASE + (unsigned int)((index & (WIN_WORDS - 1)) * WIN_WORD);
    *(unsigned long xdata *)win_addr = val;
    XBYTE[WIN_PAGE_HI] = 0;             /* close paged SDRAM window */
}

/* MEASURED C:399E, 31 B own (45 B folded). Freeze live capture writes and enter logo mode:
 * mutes audio, sets bit 3 of 0xF582 (Y/YUY2 window) and 0xFE82 (NV12 UV window) to freeze
 * incoming SDRAM frame writes, and re-runs halt/frame_rate_apply/resume so scaler_window_apply
 * configures the 1920x1080-capped single-buffer logo canvas (osd_area). */
static void osd_logo_enter(void)
{
    osd_logo_active = 1;
    osd_row_idx = 0;
    XBYTE[AUD_CTRL] |= AUD_CTRL_MUTE;
    XBYTE[0xF582] |= OSD_FREEZE_BIT;    /* freeze Y / YUY2 SDRAM capture writes */
    XBYTE[0xFE82] |= OSD_FREEZE_BIT;    /* freeze NV12 UV SDRAM capture writes */
    video_output_halt();
    frame_rate_apply();
    video_output_resume();
}

/* MEASURED D:E3A0, 23 B (COMMON overflow). Unfreeze capture writes on valid input return:
 * clears 0xF582[3] and 0xFE82[3], restores 0xF510[3] (cleared in capture_release while
 * osd_logo_active), and clears hardware audio mute (synced next pass with aud_mute_req). */
static void osd_logo_exit(void)
{
    osd_logo_active = 0;
    XBYTE[0xF582] &= ~OSD_FREEZE_BIT;
    XBYTE[0xFE82] &= ~OSD_FREEZE_BIT;
    XBYTE[0xF510] |= OSD_FREEZE_BIT;    /* re-enable RX front-end bit cleared for logo */
    XBYTE[AUD_CTRL] &= ~AUD_CTRL_MUTE;
}

/* MEASURED C:39BD, 235 B own (238 B folded). Main-loop state machine and row pump:
 * - Every OSD_TICK_LIMIT (200) Timer0 ticks (~1 s), counts down osd_delay while streaming
 *   and enters logo mode when osd_state == OSD_STATE_NOSIG.
 * - Tracks in_is_valid transitions (unless OSD_STATE_SUPPRESS) and synchronises the
 *   aud_mute_req shadow to AUD_CTRL[2] whenever logo mode is inactive.
 * - When capture clock 0xF003[6] is active and osd_logo_active is set, renders the
 *   260x77 splash centered inside osd_area at 1 row per main-loop call. */
void osd_logo_task(void)
{
    if (logo_tmr0 >= OSD_TICK_LIMIT) {
        logo_tmr0 = 0;
        if (osd_delay > 0 && stream_live == 1) {
            osd_delay--;
            if (osd_delay == 0) {
                switch (osd_state) {
                case OSD_STATE_NOSIG:
                    osd_logo_enter();
                    break;
                }
            }
        }
    }

    if (osd_state != OSD_STATE_SUPPRESS) {
        if (!in_is_valid) {
            if (osd_state != OSD_STATE_NOSIG) {
                osd_delay = 1;
                osd_state = OSD_STATE_NOSIG;
                osd_logo_active = 0;
            }
        } else if (in_is_valid && osd_state != OSD_STATE_LIVE) {
            osd_state = OSD_STATE_LIVE;
            osd_logo_exit();
        }

        /* Keep live UAC mute shadow (aud_mute_req) aligned with AUD_CTRL[2] */
        if (!osd_logo_active) {
            if (((aud_mute_req << 2) & AUD_CTRL_MUTE) != (XBYTE[AUD_CTRL] & AUD_CTRL_MUTE)) {
                if (aud_mute_req)
                    XBYTE[AUD_CTRL] |= AUD_CTRL_MUTE;
                else
                    XBYTE[AUD_CTRL] &= ~AUD_CTRL_MUTE;
            }
        }
    }

    /* Pump one splash row per pass once capture path bit 0xF003[6] is active */
    if ((XBYTE[0xF003] & OSD_CAP_CLK_BIT) && osd_logo_active) {
        switch (osd_state) {
        case OSD_STATE_NOSIG:
            if (osd_area.width > OSD_LOGO_W) {
                osd_logo_draw_step((osd_area.width - OSD_LOGO_W) >> 1,
                                   (osd_area.height - OSD_LOGO_H) >> 1,
                                   OSD_LOGO_W, OSD_LOGO_H, OSD_FLASH_ADDR);
            }
            break;
        }
    }
}

/* MEASURED C:411E, 387 B own (494 B folded). Incremental splash painter (1 row/call):
 * - OSD_ROW_DONE (0xFFFF): already finished, returns immediately.
 * - Row 0: mutes video, clears SDRAM via osd_sdram_fill (NV12 black Y=0x00000000 + neutral
 *   UV=0x80808080 at 0x0A0000; else YUY2 black 0x80008000), selects SPI pin mux (0) and
 *   SPI divider 2 / mode 0, then advances to row 1.
 * - Rows 1..h: reads one packed 4bpp row (w/2 B) from flash_addr; if bandwidth_high == 1
 *   without stage-1 halving (scaler_differ == 0) below 2160 lines, decimates 2:1 horizontally
 *   in place (keeping even pixels' high nibble, recentering x += w/4, w /= 2) to match the
 *   halved dual-pixel canvas; dispatches to osd_draw_nv12 (cur_format == 3) or osd_draw_yuy2.
 * - After row h: unmutes video (VIDEO_MUTE = 0) and latches OSD_ROW_DONE. */
void osd_logo_draw_step(unsigned int x, unsigned int y, unsigned int w, unsigned int h,
                        unsigned long flash_addr)
{
    unsigned int j;

    if (osd_row_idx == OSD_ROW_DONE)
        return;

    if (osd_row_idx == 0) {
        XBYTE[VIDEO_MUTE] = 1;
        if (cur_format == OSD_FMT_NV12) {
            /* NV12 black background: Y=0x00 (0x0A0000 words), neutral UV=0x80 (0x040000 words) */
            osd_sdram_fill(OSD_NV12_BLACK_Y, OSD_Y_FILL_WORDS, 0x00000000UL);
            osd_sdram_fill(OSD_NV12_NEUTRAL_UV, OSD_UV_FILL_WORDS, OSD_UV_WORD_BASE);
        } else {
            /* YUY2 black background: Y=0x00, U=V=0x80 (0x100000 words) */
            osd_sdram_fill(OSD_YUY2_BLACK, OSD_YUY2_FILL_WORDS, 0x00000000UL);
        }
        pin_mux_select(OSD_SPI_MUX);            /* route GPIO2..5 to SPI master */
        spi_flash_cfg_init(OSD_SPI_DIV, OSD_SPI_MODE);
        osd_row_idx++;
        return;
    }

    if (osd_row_idx <= h) {
        flash_read_api(flash_addr + (unsigned long)(osd_row_idx - 1) * (w >> 1),
                       w >> 1, osd_line_buf);
        /* Dual-pixel output without stage-1 halving halves horizontal resolution: 2:1 drop */
        if (bandwidth_high == 1 && scaler_differ == 0 && out_timing.vactive < OSD_UHD_VACTIVE) {
            x += w >> 2;
            w >>= 1;
            for (j = 0; j < w; j++) {
                osd_line_buf[j] = (osd_line_buf[j << 1] & OSD_PX_HI_MASK) |
                                  ((osd_line_buf[(j << 1) + 1] >> OSD_PX_SHIFT) & OSD_PX_LO_MASK);
            }
        }
        if (cur_format == OSD_FMT_NV12)
            osd_draw_nv12(x, y + (osd_row_idx - 1), w, 1, osd_line_buf);
        else
            osd_draw_yuy2(x, y + (osd_row_idx - 1), w, 1, osd_line_buf);
        osd_row_idx++;
    } else {
        XBYTE[VIDEO_MUTE] = 0;
        osd_row_idx = OSD_ROW_DONE;
    }
}

/* MEASURED C:3AB1, 495 B own (587 B folded). 4bpp -> NV12 planar Y + UV SDRAM blit:
 * unpacks two 4bpp bytes (4 pixels) per 32-bit Y word, replicating each 4-bit nibble to 8-bit
 * and scaling by OSD_LUMA_MAX / 0xFF (0xF3 / 255). Zero words are skipped (black background);
 * on even rows (4:2:0 vertical subsampling), neutral UV 0x80808080 is written at uv_addr. */
void osd_draw_nv12(unsigned int x, unsigned int y, unsigned int w, unsigned int h,
                   unsigned char *buf)
{
    unsigned char luma;
    unsigned char k;
    unsigned long y_word;
    unsigned int row;
    unsigned int col;
    unsigned char px_pair;
    unsigned long y_addr;
    unsigned long uv_addr;

    y_addr = ((unsigned long)osd_area.width * y + x) / OSD_NV12_PX_WORD;
    uv_addr = (((unsigned long)osd_area.width * y) / 2 + x) / OSD_NV12_PX_WORD + OSD_UV_WORD_BASE;

    for (row = 0; row < h; row++) {
        for (col = 0; col < (w >> 2); col++) {
            y_word = 0;
            for (k = 0; k < 2; k++) {
                px_pair = buf[row * (w >> 1) + (col << 1) + k];
                /* High nibble -> left pixel (0..15 expanded to 0..255, scaled to 0..0xF3) */
                luma = (px_pair & OSD_PX_HI_MASK) | ((px_pair >> OSD_PX_SHIFT) & OSD_PX_LO_MASK);
                luma = (unsigned char)((unsigned int)luma * OSD_LUMA_MAX / OSD_LUMA_FULL);
                y_word |= (unsigned long)luma << ((3 - (k << 1)) * 8);
                /* Low nibble -> right pixel */
                luma = ((px_pair << OSD_PX_SHIFT) & OSD_PX_HI_MASK) | (px_pair & OSD_PX_LO_MASK);
                luma = (unsigned char)((unsigned int)luma * OSD_LUMA_MAX / OSD_LUMA_FULL);
                y_word |= (unsigned long)luma << ((2 - (k << 1)) * 8);
            }
            if (y_word) {
                osd_win_write32(y_addr, y_word);
                if ((y & 1) == 0)
                    osd_win_write32(uv_addr, OSD_NV12_NEUTRAL_UV); /* neutral chroma, 4:2:0 */
            }
            y_addr++;
            uv_addr++;
        }
        y_addr += (osd_area.width - w) >> 2;
        uv_addr += (osd_area.width - w) >> 2;
    }
}

/* MEASURED D:E233, 263 B own (315 B folded, COMMON overflow). 4bpp -> YUY2 packed blit:
 * unpacks each 4bpp byte (2 pixels) into one 32-bit BE word [Y0, 0x80, Y1, 0x80] scaled to
 * 0..OSD_LUMA_MAX (0xF3) with neutral U=V=0x80; zero pixel pairs are skipped (transparent). */
void osd_draw_yuy2(unsigned int x, unsigned int y, unsigned int w, unsigned int h,
                   unsigned char *buf)
{
    unsigned char luma;
    unsigned long word_val;
    unsigned int row;
    unsigned int col;
    unsigned char px_pair;
    unsigned long word_addr;

    word_addr = ((unsigned long)osd_area.width * y + x) / OSD_YUY2_PX_WORD;

    for (row = 0; row < h; row++) {
        for (col = 0; col < (w >> 1); col++) {
            word_val = OSD_YUY2_NEUTRAL_UV; /* neutral U=V=0x80 template for [Y0, U, Y1, V] */
            px_pair = buf[row * (w >> 1) + col];
            if (px_pair != 0) {
                luma = (px_pair & OSD_PX_HI_MASK) | ((px_pair >> OSD_PX_SHIFT) & OSD_PX_LO_MASK);
                luma = (unsigned char)((unsigned int)luma * OSD_LUMA_MAX / OSD_LUMA_FULL);
                word_val |= (unsigned long)luma << 24;
                luma = ((px_pair << OSD_PX_SHIFT) & OSD_PX_HI_MASK) | (px_pair & OSD_PX_LO_MASK);
                luma = (unsigned char)((unsigned int)luma * OSD_LUMA_MAX / OSD_LUMA_FULL);
                word_val |= (unsigned long)luma << 8;
                osd_win_write32(word_addr, word_val);
            }
            word_addr++;
        }
        word_addr += (osd_area.width - w) >> 1;
    }
}
#endif
