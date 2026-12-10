/* MS2131 firmware, matching reconstruction: the scaler input staging module.
 *
 * THE VENDOR MODULE M_D654 (round 108 partition, work/analysis/88): one C function and the
 * two runs C51 lifts out of it.
 *
 *   0x4288  input_colour_format_apply   633 bytes, one caller (0x1FB9)
 *   0x4501  L?0039                       14 bytes, the abs() range test, right after the
 *                                        function in its own segment. Unlike the Com runs,
 *                                        which call only ?C? helpers, it calls a C function:
 *                                        abs, the library _ABS at 0xEFF4
 *   0xD654  Com, 61 bytes, entries 0xD654 0xD663 0xD665 0xD66A 0xD66D 0xD675 0xD683 0xD68A
 *           0xD68B. It chains by fall through, so entering later performs a suffix
 *
 * Compiled alone the function produces the image's whole Com segment, every entry at its own
 * offset, deficit 0, NO stand-in. Every call into 0x4501 and 0xD654..0xD690 is inside
 * 0x4288..0x4500.
 *
 * ROWS: 0x4288 by name, 0x4501 L?0039, 0xD654 Com001A (the whole segment), 0xD663 L?0029,
 * 0xD665 L?0030, 0xD66A L?0031, 0xD66D L?0032, 0xD675 L?0033, 0xD683 L?0035, 0xD68A L?0037,
 * 0xD68B L?0038.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, for every row.
 *   LARGE        the parameters and locals live in XDATA, below. SMALL misses 9 of 11 rows.
 *   OPTIMIZE(9)  cuts the Com segment. OPTIMIZE(8) cuts none, and 0x4288 overruns to 0x46CC.
 *   SPEED        OPTIMIZE(9,SIZE) builds 0x4288 11 bytes short and cuts the runs differently;
 *                7 of 11 rows miss.
 *   OMF2         load bearing for 0x4288. The 0/1 argument at 0x42DB is MOV R3,#0 / JZ $+2 /
 *                MOV R3,#1 under OMF2; under OMF51 C51 emits JZ / MOV R3,#1 / SJMP / MOV R3,#0,
 *                two bytes longer, and 0x4288 overruns into 0x4511.
 * MEASURED: no spelling tried in rounds 71 to 80 (this file's git history) reaches the image
 * form under OMF51. The Com segment is the same under both.
 *
 * PARAMETERS. cur_mode arrives in R3:R2:R1 and the prologue stores it at the base of the
 * function's XDATA overlay block, 0x1AE1 in the image. out_timing is passed in the block at
 * +3, 0x1AE4: the caller writes 01 22 B3 (XDATA 0x22B3) there at 0x1FA5 before its LCALL.
 * The three locals follow at 0x1AE7..0x1AE9, which is why the prologue walks INC DPTR
 * through them. Every use reads the parameters from XDATA. 0x1AE1 is overlaid: 0xBAA4,
 * 0xCD82 and 0xD7BF store their own parameters there on entry.
 *
 * NAME: work/plan/r103/renames_j3.tsv proposes input_mode_stage, which fits better (the
 * colour format window is one step of five). Not applied: hdmi_input.c calls it by this
 * name and the manifest resolves the call through its func column, so both move together.
 *
 * What it does: copies the detected input timing over the scaler's working copy, doubles
 * every horizontal field when the source is 2160 lines carried at half horizontal rate (4K
 * YCbCr 4:2:0, where the link reports 1920 pixels for 3840), clamps the active width to 4096,
 * programs the input colour format block at 0xF030-0xF03A, and halves both axes, the pixel
 * clock by four, for the fixed 2:1 pre-decimator above 2560x1440 (11-register-map.md V.2 R2).
 * The register fields are work/analysis/90's reading of this function.
 */
#include "ms213x_regs.h"
#include <absacc.h>
#include <stdlib.h>                 /* abs(): the library _ABS, linked at 0xEFF4 */
#include "ms213x.h"
#include "video.h"

typedef unsigned char u8;
typedef unsigned int  u16;

/* IN_FORMAT_A */
#define IN_FMT_A_UHD        0x01    /* the 2160 line or 4:2:0 path */
#define IN_FMT_A_422        0x02    /* YCbCr 4:2:2 on that path */
#define IN_FMT_A_420        0x20    /* YCbCr 4:2:0 on that path */
#define IN_FMT_A_MASK       (IN_FMT_A_UHD | IN_FMT_A_422 | IN_FMT_A_420)
/* IN_FORMAT_B: bits 7, 5 and 2 always set, unknown; [1:0] a CSC_* code */
#define IN_FMT_B_BASE       0xA4
/* IN_COLOUR_CTRL */
#define IN_COLOUR_YCBCR     0x02
#define IN_COLOUR_LINE_X2   0x20    /* the doubled 1920 pixel line */
/* IN_WIN_CTRL */
#define IN_WIN_CUSTOM       0x80    /* use IN_HSYNC, IN_HWIN_END, IN_HWIN_START */
/* IN_PIXEL_REP */
#define IN_PR_MASK          0xF0
#define IN_PR_SHIFT         4
/* CAPTURE_CTL[6:4], the pixel mux; what each value selects is unknown */
#define CAPTURE_MUX_MASK    0x70
#define CAPTURE_MUX_NORMAL  0x00
#define CAPTURE_MUX_LINE_X2 0x20
#define CAPTURE_MUX_UHD     0x70

/* CTA-861 3840x2160 (VIC 93 to 95): h sync 88 + h back porch 296 = 384 */
#define UHD_LINES           2160
#define UHD_WIDTH           3840
#define UHD_HOFFSET         384
#define UHD_HALF_WIDTH      1920    /* a 3840 line at half horizontal rate */
#define IN_WIDTH_MAX        4096
#define WIDTH_SLACK         10      /* pixels either side still taken as the nominal width */
#define HOFFSET_SLACK       3

/* 0x4288, one caller at 0x1FB9 (input_state_task in hdmi_input.c).
 *
 * Stages the detected HDMI input timing into out_timing and programs the capture input
 * colour-format block (0xF030-0xF03A) and pixel mux (CAPTURE_CTL[6:4], 0xF007)
 * (work/analysis/90-the-colour-path-between-two-builds.md, work/analysis/11-register-map.md
 * V.2 R2):
 *   1. Copies *cur_mode->timing to *out_timing, writes AVI pixel repetition PR into
 *      IN_PIXEL_REP[7:4] (0xF03A), and sets IN_COLOUR_CTRL bit 1 (0xF038) for non-RGB input.
 *   2. UHD / 4:2:0 branch (vactive == 2160 or colour == HDMI_YUV420):
 *      - Selects IN_FORMAT_A[5,1,0] = 0x01 | (4:2:2 ? 0x02 : 0) | (4:2:0 ? 0x20 : 0) and
 *        IN_FORMAT_B = 0xA4 | (colour != HDMI_RGB).
 *      - If hactive is within 1920 +/- 10 (half-rate 4K) or colour is 4:2:0, raises
 *        IN_COLOUR_CTRL bit 5, picks CAPTURE_MUX_LINE_X2 (0x20), and doubles all horizontal
 *        timing fields + pixclk; else clears bit 5 and picks CAPTURE_MUX_UHD (0x70).
 *      - Clamps hactive <= 4096; programs custom IN_HSYNC/IN_HWIN_END/IN_HWIN_START and sets
 *        IN_WIN_CTRL bit 7 whenever hoffset/hactive depart from CTA-861 3840x2160 (384/3840).
 *      - Halves both axes (pixclk >>= 2) for the fixed 2:1 pre-decimator and forces +H/+V.
 *   3. Standard branch (< 2160 lines and not 4:2:0):
 *      - Leaves IN_FORMAT_A[5,1,0] = 0, selects CAPTURE_MUX_NORMAL (0x00), and sets
 *        IN_FORMAT_B[1:0] to the MS7210 CSC_* code (0 RGB, 2 4:2:2, 1 4:4:4, 3 bypass).
 *   4. Commits IN_FORMAT_A (0xF030), IN_FORMAT_B (0xF039), and CAPTURE_CTL[6:4] (0xF007).
 */
void input_colour_format_apply(struct in_mode *cur_mode, struct video_timing *out_timing)
{
    u8 pixel_mux, format_a, format_b;

    pixel_mux = CAPTURE_MUX_NORMAL;
    format_a = 0;
    format_b = IN_FMT_B_BASE;

    *out_timing = *cur_mode->timing;

    regModify(IN_PIXEL_REP, IN_PR_MASK, cur_mode->avi_pr << IN_PR_SHIFT);
    regModifyBool(IN_COLOUR_CTRL, IN_COLOUR_YCBCR, cur_mode->colour != HDMI_RGB);

    if (cur_mode->timing->vactive == UHD_LINES || cur_mode->colour == HDMI_YUV420) {
        format_a = IN_FMT_A_UHD;
        switch (cur_mode->colour) {
        case HDMI_YCBCR444:                           format_b |= CSC_YCBCR444; break;
        case HDMI_YCBCR422: format_a |= IN_FMT_A_422; format_b |= CSC_YCBCR444; break;
        case HDMI_YUV420:   format_a |= IN_FMT_A_420; format_b |= CSC_YCBCR444; break;
        }

        /* 4K carried as 1920 active pixels per line: recover the real horizontal timing. */
        if (abs(cur_mode->timing->hactive - UHD_HALF_WIDTH) <= WIDTH_SLACK
            || cur_mode->colour == HDMI_YUV420) {
            regSetBits(IN_COLOUR_CTRL, IN_COLOUR_LINE_X2);
            pixel_mux = CAPTURE_MUX_LINE_X2;
            out_timing->pixclk     *= 2;
            out_timing->htotal     *= 2;
            out_timing->hactive    *= 2;
            out_timing->hoffset    *= 2;
            out_timing->hsyncwidth *= 2;
        } else {
            regClearBits(IN_COLOUR_CTRL, IN_COLOUR_LINE_X2);
            pixel_mux = CAPTURE_MUX_UHD;
        }

        if (out_timing->hactive > IN_WIDTH_MAX)
            out_timing->hactive = IN_WIDTH_MAX;

        /* The window registers are left at their reset values for a standard 4K line. */
        regClearBits(IN_WIN_CTRL, IN_WIN_CUSTOM);
        if (abs(out_timing->hoffset - UHD_HOFFSET) > HOFFSET_SLACK
            || abs(out_timing->hactive - UHD_WIDTH) > WIDTH_SLACK) {
            XBYTE[IN_HSYNC] = (u8)out_timing->hsyncwidth;
            XBYTE[IN_HSYNC + 1] = (u8)(out_timing->hsyncwidth >> 8);
            XBYTE[IN_HWIN_END] = (u8)(out_timing->hoffset + out_timing->hactive);
            XBYTE[IN_HWIN_END + 1] = (u8)((out_timing->hoffset + out_timing->hactive) >> 8);
            XBYTE[IN_HWIN_START] = (u8)out_timing->hoffset;
            XBYTE[IN_HWIN_START + 1] = (u8)(out_timing->hoffset >> 8);
            regSetBits(IN_WIN_CTRL, IN_WIN_CUSTOM);
        }

        /* 2:1 in each axis, so the clock drops by four. The syncs become positive. */
        out_timing->polarity   |= SYNC_HPOS | SYNC_VPOS;
        out_timing->pixclk     >>= 2;
        out_timing->htotal     >>= 1;
        out_timing->hactive    >>= 1;
        out_timing->hoffset    >>= 1;
        out_timing->hsyncwidth >>= 1;
        out_timing->vtotal     >>= 1;
        out_timing->vactive    >>= 1;
        out_timing->voffset    >>= 1;
        out_timing->vsyncwidth >>= 1;
    } else {
        pixel_mux = CAPTURE_MUX_NORMAL;
        switch (cur_mode->colour) {
        case HDMI_RGB:                              break;
        case HDMI_YCBCR422: format_b |= CSC_YCBCR422; break;
        case HDMI_YCBCR444: format_b |= CSC_YCBCR444; break;
        default:            format_b |= CSC_BYPASS;   break;
        }
    }

    regModify(IN_FORMAT_A, IN_FMT_A_MASK, format_a);
    XBYTE[IN_FORMAT_B] = format_b;
    regModify(CAPTURE_CTL, CAPTURE_MUX_MASK, pixel_mux);
}
