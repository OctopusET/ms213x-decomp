/* GUESS: the S object ram_1e8c.c, bank 1 (work/link/b31s/groups.txt), named after its first
 * XDATA address. ?C_INITSEG records 73 and 74 (0 based); the initialisers are the image's
 * bytes, copied (circular).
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

/* MEASURED B1:A491, 382 B. MS2131 video_out_timing.c:_out_timing_apply, edited: S zero-inits
 * a 21-byte local struct otg_timing via ?C?COPY from C:2820..C:2834 (B1:A49D), drops the
 * OTG_CTRL writes and interlaced else arm (B1:A547 JNB skips directly to B1:A59B), extends
 * vtotal by vactive/2 and vend to vstart + (vactive * 3 >> 1) + 7 when XBYTE[0x1F00] & 0x10
 * (NV12, B1:A4C4 and B1:A54A), delegates 0xF638..0xF64F to the 12 OTG leaf setters
 * (B1:C7E3..B1:C846), and writes otg.vend and otg.vtotal - otg.vend LE16 to 0xF65A..0xF65D
 * (B1:A5EA..B1:A60D). Sole caller frame_rate_apply (B1:A958). */
/* GUESS 0xF65A..0xF65B repeat active vertical end and 0xF65C..0xF65D hold vertical blank tail. */
void out_timing_apply(struct video_timing *timing)
{
    struct otg_timing otg = { 0 };

    /* Pol byte is prepared in the local struct as on MS2131 (which wrote OTG_CTRL),
     * though S never emits an OTG_CTRL write. */
    otg.pol = ~(timing->polarity << OTG_POL_SHIFT);
    otg.htotal = timing->htotal;
    /* NV12 (0x1F00 bit 4) packs the 4:2:0 UV plane as vactive/2 extra raster lines
     * (work/analysis/97-the-s-parts-first-map.md section 13). */
    if (VIDEO_PATH_MODE & PATH_MODE_NV12)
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
        /* NV12 active end extends by 1.5x vactive + 7 lines to cover the chroma block */
        if (VIDEO_PATH_MODE & PATH_MODE_NV12)
            otg.vend = otg.vstart + ((timing->vactive * 3) >> 1) + NV12_VEND_PAD;
        else
            otg.vend = otg.vstart + timing->vactive;
        otg.v2start = 0;
        otg.v2end = 0;
    }

    /* Core OTG raster totals and sync widths (0xF638..0xF63F) */
    otg_htotal_set(otg.htotal);
    otg_vtotal_set(otg.vtotal);
    otg_hsync_set(otg.hsync);
    otg_vsync_set(otg.vsync);

    /* Duplicate active display window copies: win2 (0xF648..0xF64F), win1 (0xF640..0xF647) */
    otg_win2_hstart_set(otg.hstart);
    otg_win2_hend_set(otg.hend);
    otg_win2_vstart_set(otg.vstart);
    otg_win2_vend_set(otg.vend);

    otg_win1_hstart_set(otg.hstart);
    otg_win1_hend_set(otg.hend);
    otg_win1_vstart_set(otg.vstart);
    otg_win1_vend_set(otg.vend);

    /* LE16 vertical end and post-active blanking tail (0xF65A..0xF65D; roles open, note 97 s13) */
    XBYTE[0xF65A] = otg.vend;
    XBYTE[0xF65B] = otg.vend >> 8;
    XBYTE[0xF65C] = otg.vtotal - otg.vend;
    XBYTE[0xF65D] = (otg.vtotal - otg.vend) >> 8;
}
