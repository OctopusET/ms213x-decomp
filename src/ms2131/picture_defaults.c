/* MS2131 firmware, matching reconstruction: the picture processing defaults, and the one line
 * interrupt enable wrapper the partition puts with them.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv,
 * work/analysis/88-the-partition-map.md; named there for the file the two came from,
 * unsorted/c4d3.c). Register evidence in work/analysis/96-the-registers-without-names.md,
 * work/analysis/11-register-map.md and work/analysis/regmap.md. Two functions, no common
 * block segment:
 *
 *   0xC4D3  scaler_picture_defaults   88 bytes
 *   0xF0F9  intr_resume                3
 *
 * WHY THESE TWO. Nothing ties them but the fence they were matched in.
 * MEASURED: c51partcheck admits each alone, so the grouping is the map's placeholder, kept.
 * The file is named for the larger.
 *
 * RAM. The four gains are M_9F33's calibration bytes, defined in video_out_timing.c; extern
 * here.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: on this file, OPTIMIZE(8) is a floor, at 7 intr_resume is LCALL / RET where the
 * image has LJMP; the memory model, SPEED or SIZE and OMF2 build both rows the same. SMALL
 * is chosen.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY. The second call is regModify with value 0, not
 * regClearBits: the image has CLR A / MOV R3,A and LCALL 0xE4B0 there, where regClearBits
 * would be LCALL 0x0006.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "video.h"

extern void irq_enable(void);                   /* 0xF108, SETB EA */

/* Bits 0 and 4 of LUMA_PROC and CHROMA_PROC disable that processing stage (hsdaoh writes
 * 0x11 to turn it off; work/analysis/regmap.md). */
#define PROC_DISABLE 0x11

/* 0xC4D3. Put the picture path in its default state: four scaler and picture quality
 * fields set to fixed values, luma and chroma processing on, and the four UVC picture
 * controls loaded from the gains (the values a UVC setting of 50 gives, video_out_timing.c).
 * What the fields of 0xF65F, 0xF65A (MS2109 -0x6E0: FD3F, FD3A) and 0xF6B5, 0xF6B4 (MS2109
 * FD95, FD94; S relocates to FC85, FC84) do is unknown (work/analysis/96). */
void scaler_picture_defaults(void)
{
    regModify(0xF65F, 0x3F, 0x06);              /* bits 5:0 = 6 (MS2109 FD3F; unknown, note 96) */
    regModify(0xF65A, 0x7E, 0x00);              /* bits 6:1 = 0 (MS2109 FD3A; unknown, note 96) */
    regClearBits(0xF6B5, 0x02);                 /* clear bit 1 (S FC85; unknown, note 96) */
    XBYTE[0xF6B4] = 0x7A;                       /* bits 1:0 = 2 in MS2109 FD94 (S FC84, note 96) */
    regClearBits(LUMA_PROC, PROC_DISABLE);
    regClearBits(CHROMA_PROC, PROC_DISABLE);
    XBYTE[BRIGHTNESS] = vo_brightness;
    XBYTE[CONTRAST] = vo_contrast;
    XBYTE[SATURATION] = vo_saturation;
    XBYTE[HUE] = vo_tint;
}

/* 0xF0F9. Enable interrupts at the end of main's bring up: LJMP irq_enable. The three bytes
 * prove the callee, not the name. */
void intr_resume(void)
{
    irq_enable();
}
