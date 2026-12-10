/* GUESS: the MS2130S object ram_1e8c.c, bank 1 (work/link/b30s/groups.txt), named after its
 * MS2131S XDATA address. Owns ?C_INITSEG records 53..54 in b30s (vo_hactive X:0x1F66,
 * vo_htotal X:0x1F68) and out_timing_apply (B1:9AA1), copied verbatim from
 * src/ms2131s/ram_1e8c.c (src/ms2130s/origin.tsv, work/analysis/91-the-ram-map.md,
 * work/analysis/97-the-s-parts-first-map.md s13).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952), no REGFILE. */
/* INFERRED a module of their own (work/analysis/91: one XDATA segment per module, a module's
 * records one run): 0x1E8C..0x1E8F is apart from video_out_timing.c's gains, records 75 to 94
 * at 0x1106..0x1119 (record 22, 0x1124, and the bound segments above it lie between), and the
 * run puts them after hdmi_tx_ddc.c's 72 and before the gains. */
/* MEASURED out_timing_apply (B1:A491) is the sole writer of vo_hactive and vo_htotal and
 * copies its 21-byte zero struct otg_timing initialiser from the standalone 21-byte CONST
 * segment at C:2820..C:2834 (?CO?RAM_1E8C, between 37 B ?CO?PIXEL_CLOCK_PLL and 20 B
 * ?CO?USB_DEVICE_CTRL). Placing it in hdmi_input.c would merge 21 B into ?CO?HDMI_INPUT. */
/* GUESS the module name ram_1e8c.c; vo_hactive and vo_htotal take MS2131 video_out_timing.c's
 * first two record names, and struct otg_timing is named from its OTG register targets. */

#include <absacc.h>
#include "ms213x_regs.h"
#include "video.h"

#define VIDEO_PATH_MODE_ADDR    0x1F00
#define VIDEO_PATH_MODE         XBYTE[VIDEO_PATH_MODE_ADDR]
#define PATH_MODE_NV12          0x10
#define OTG_POL_SHIFT           4
#define NV12_VEND_PAD           7

unsigned int xdata vo_hactive = 0;              /* 0x1E8C */
unsigned int xdata vo_htotal = 0;               /* 0x1E8E */

extern void otg_htotal_set(unsigned int v);
extern void otg_vtotal_set(unsigned int v);
extern void otg_hsync_set(unsigned int v);
extern void otg_vsync_set(unsigned int v);
extern void otg_win2_hstart_set(unsigned int v);
extern void otg_win2_hend_set(unsigned int v);
extern void otg_win2_vstart_set(unsigned int v);
extern void otg_win2_vend_set(unsigned int v);
extern void otg_win1_hstart_set(unsigned int v);
extern void otg_win1_hend_set(unsigned int v);
extern void otg_win1_vstart_set(unsigned int v);
extern void otg_win1_vend_set(unsigned int v);

struct otg_timing {
    unsigned char pol;
    unsigned int  htotal;
    unsigned int  vtotal;
    unsigned int  hsync;
    unsigned int  vsync;
    unsigned int  hstart;
    unsigned int  hend;
    unsigned int  vstart;
    unsigned int  vend;
    unsigned int  v2start;
    unsigned int  v2end;
};

/* MEASURED B1:9AA1 (b30s), 368 B. MS2131 video_out_timing.c:_out_timing_apply, edited for S:
 * zero-inits 21-byte struct otg_timing from ?CO?RAM_1E8C, drops OTG_CTRL and interlaced arm,
 * extends vtotal by vactive / 2 and vend to vstart + vactive * 3 / 2 + 7 when XBYTE[0x1F00] &
 * 0x10 (NV12 UV plane carried as extra raster lines; work/analysis/97-the-s-parts-first-map.md
 * s13), delegates 0xF638..0xF64F to the 12 OTG setters in hdmi_input.c, and writes otg.vend
 * and otg.vtotal - otg.vend (LE16) to 0xF65A..0xF65D. Sole caller: frame_rate_apply. */
/* GUESS 0xF65A..0xF65B repeat active vertical end and 0xF65C..0xF65D hold vertical blank tail. */
void out_timing_apply(struct video_timing *timing)
{
    struct otg_timing otg = { 0 };

    otg.pol = ~(timing->polarity << OTG_POL_SHIFT);
    otg.htotal = timing->htotal;
    if (VIDEO_PATH_MODE & PATH_MODE_NV12)       /* NV12 path: add vactive/2 lines for UV plane */
        otg.vtotal = (timing->vactive >> 1) + timing->vtotal;
    else
        otg.vtotal = timing->vtotal;
    otg.hsync = timing->hsyncwidth;
    otg.vsync = timing->vsyncwidth;
    otg.hstart = timing->hoffset;
    otg.hend = otg.hstart + timing->hactive;
    otg.vstart = timing->voffset;
    vo_hactive = timing->hactive;
    vo_htotal = timing->htotal;

    if (timing->polarity & SYNC_PROGRESSIVE) {
        if (VIDEO_PATH_MODE & PATH_MODE_NV12)   /* NV12 active window: 1.5 * vactive + 7 lines */
            otg.vend = otg.vstart + ((timing->vactive * 3) >> 1) + NV12_VEND_PAD;
        else
            otg.vend = otg.vstart + timing->vactive;
        otg.v2start = 0;
        otg.v2end = 0;
    }

    otg_htotal_set(otg.htotal);                 /* 0xF638..0xF63F: raster totals and syncs */
    otg_vtotal_set(otg.vtotal);
    otg_hsync_set(otg.hsync);
    otg_vsync_set(otg.vsync);

    otg_win2_hstart_set(otg.hstart);            /* 0xF648..0xF64F: active window copy 2 */
    otg_win2_hend_set(otg.hend);
    otg_win2_vstart_set(otg.vstart);
    otg_win2_vend_set(otg.vend);

    otg_win1_hstart_set(otg.hstart);            /* 0xF640..0xF647: active window copy 1 */
    otg_win1_hend_set(otg.hend);
    otg_win1_vstart_set(otg.vstart);
    otg_win1_vend_set(otg.vend);

    XBYTE[0xF65A] = otg.vend;                   /* 0xF65A..0xF65D: vend and (vtotal - vend) LE16 */
    XBYTE[0xF65B] = otg.vend >> 8;
    XBYTE[0xF65C] = otg.vtotal - otg.vend;
    XBYTE[0xF65D] = (otg.vtotal - otg.vend) >> 8;
}
