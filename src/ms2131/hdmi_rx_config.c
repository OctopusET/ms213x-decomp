/* MS2131 firmware, matching reconstruction: the HDMI receiver bring-up.
 *
 * ONE VENDOR MODULE (round 113 partition, work/analysis/88-the-partition-map.md,
 * "hdmi_rx_config.c"). Com-less: its one lifted run stays in the function's segment behind
 * an L? label. Hardware/SDK refs: MS7200 SDK ms7200drv_hdmi_rx_init,
 * references/vendor-src/dwc-hdmirx/ (DWC HDMI RX bitfields), work/analysis/11-register-map.md,
 * and work/analysis/96-the-registers-without-names.md (0xF060/0xF061/0xF065).
 *
 *   0x7A8C  hdmi_rx_config   264
 *   0x7B94  L?0002             9  MOV R6,#0E0H / LCALL write32 / MOV DPTR,#?_write32?BYTE+02H
 *                                 / RET, called from 0x7AA6 and 0x7AB2
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) CODEPACK(4), no REGFILE, each load bearing.
 *   LARGE      every long argument goes to the callee's XDATA parameter block (write32
 *              0x1B12, reg_modify32 0x1B04/0x1B08, reg_set_bits32 0x1AFE). SMALL builds 261.
 *   9          the level at which C51 lifts runs.
 *   CODEPACK(4) C51's minimum lifted run length. The run occurs for 0xE094, 0xE098 and
 *              0xE080; below the default C51 lifts the first two and leaves the third inline
 *              at 0x7ABE, as the image has it. 3 is the same; 5, 6, 8, 12 and the default
 *              build 274 bytes.
 */
#include "ms213x_regs.h"
#include "ms213x.h"

/* Values the MS7200 SDK's ms7200drv_hdmi_rx_init writes, with its reasons. Field names are
 * the DWC HDMI RX ones of references/vendor-src/dwc-hdmirx at the same offsets: aml for
 * HDMI_CKM_* and AUD_MUTE_CTRL, rk628 for the rest. */
#define EVAL_TIME(x)        ((unsigned long)(x) << 4)       /* HDMI_CKM_EVLTM[15:4] */
#define CKM_MAXFREQ(x)      ((unsigned long)(x) << 16)      /* HDMI_CKM_F[31:16] */
#define MINFREQ(x)          ((unsigned long)(x))            /* HDMI_CKM_F[15:0] */
#define SPIKE_FILTER_EN     (1UL << 18)                     /* HDMI_MODE_RECOVER */
#define DVI_MODE_HYST(x)    ((unsigned long)(x) << 13)      /* [17:13] */
#define GB_DET(x)           ((unsigned long)(x) << 4)       /* [5:4] */
#define CTRL_FILT_SENS(x)   ((unsigned long)(x) << 12)      /* HDMI_ERROR_PROTECT[13:12] */
#define VS_FILT_SENS(x)     ((unsigned long)(x) << 10)      /* [11:10] */
#define HS_FILT_SENS(x)     ((unsigned long)(x) << 8)       /* [9:8] */
#define DE_FILTER_SENS(x)   ((unsigned long)(x) << 3)       /* [4:3] */
#define HS_CLK_ITH(x)       ((unsigned long)(x) << 12)      /* MD_HCTRL2[14:12] */
#define HTOT32_CLK_ITH(x)   ((unsigned long)(x) << 8)       /* [9:8] */
#define VS_ACT_TIME         (1UL << 5)
#define HS_ACT_TIME(x)      ((unsigned long)(x) << 3)       /* [4:3] */
#define H_START_POS(x)      ((unsigned long)(x))            /* [1:0] */
#define VOFS_LIN_ITH(x)     ((unsigned long)(x) << 10)      /* MD_VTH[11:10] */
#define VACT_LIN_ITH(x)     ((unsigned long)(x) << 8)       /* [9:8] */
#define VTOT_LIN_ITH(x)     ((unsigned long)(x) << 6)       /* [7:6] */
#define VS_CLK_ITH(x)       ((unsigned long)(x) << 3)       /* [5:3] */
#define VTOT_CLK_ITH(x)     ((unsigned long)(x))            /* [2:0] */
#define DELTACTS_IRQTRIG    0x0000001CUL                    /* PDEC_ACRM_CTRL[4:2] */
#define AUD_MUTE_SEL        0x00000060UL                    /* AUD_MUTE_CTRL[6:5] */
#define AUD_MUTE_FORCE_UN   0UL
#define DCM_GCP_ZERO_FIELDS 0x0000003CUL                    /* HDMI_DCM_CTRL[5:2] */

/* evaluation time 0xFFF, 1/16 clock good margin; [24:16] unnamed */
#define CKM_EVLTM_INIT      (0x01120000UL | EVAL_TIME(0xFFF))
/* 24 MHz osc: legal clock 12..380 MHz */
#define CKM_F_INIT          (CKM_MAXFREQ(0xFFFF) | MINFREQ(0x0800))
/* The SDK has 0x30110000: the difference is SPIKE_FILTER_EN and GB_DET. Bits 29:28 and 20
 * are unnamed; HDMI_MODE_HYST[12:8] is 0 in both, the SDK's "[12:8] change 2->0". */
#define MODE_RECOVER_INIT   (0x30100000UL | SPIKE_FILTER_EN | DVI_MODE_HYST(8) | GB_DET(2))
/* not in the SDK; DE_MEASURE_MODE and DE_REGEN 0 */
#define ERROR_PROTECT_INIT  (CTRL_FILT_SENS(3) | VS_FILT_SENS(3) | HS_FILT_SENS(3) \
                             | DE_FILTER_SENS(3))
#define MD_IL_CTRL_INIT     (0x11UL << 24)  /* MDT stable without the vblank status */
/* adds the hs and vs active time */
#define MD_HCTRL2_INIT      (HS_CLK_ITH(2) | HTOT32_CLK_ITH(2) | VS_ACT_TIME | HS_ACT_TIME(3) \
                             | H_START_POS(2))
/* the SDK's 3 line vtotal and vactive thresholds */
#define MD_VTH_INIT         (VOFS_LIN_ITH(2) | VACT_LIN_ITH(2) | VTOT_LIN_ITH(2) \
                             | VS_CLK_ITH(2) | VTOT_CLK_ITH(2))
#define ACRM_CTS_TH         (5UL << 2)      /* CTS change interrupt at >= 32 */
#define DCM_CLR_2FRAMES     (2UL << 2)      /* deep colour status clears after 2 frames */
#define PDEC_ERR_FILTER_ALL 0x00000FFFUL

extern void stream_start(void);                                         /* 0xDA39 */
extern void reg_set_bits32(unsigned int addr, unsigned long mask);      /* 0xE69B */
extern void hdmi_rx_audio_output_enable(bit enable);                    /* 0xEC28 */
extern void errdet_read_enable(bit f);                                  /* 0xD9CA */
extern void errdet_clr_swsel(bit f);                                    /* 0xEDD3 */

/* 0x7A8C. Called once, by hdmirx_init (audio_clock.c). From the clock measure on it is the
 * SDK's ms7200drv_hdmi_rx_init in its order, without the audio FIFO threshold write, and
 * with ERROR_PROTECT added; the error detection read enable and clear select are the tail of
 * the SDK's ms7200drv_hdmi_rx_pi_phy_init. Around it, 0xF061[1:0] = 1 first and 0xF060[1:0]
 * plus 0xF065 bit 3 last (all meanings unknown; work/analysis/96-the-registers-without-names.md
 * refutes regmap.md's old DDC/EDID slave label for 0xF061/0xF065). */
void hdmi_rx_config(void)
{
    stream_start();
    regModify(0xF061, 0x03, 0x01);                  /* Note 96: meaning unknown */

    write32(HDMI_CKM_EVLTM, CKM_EVLTM_INIT);
    write32(HDMI_CKM_F, CKM_F_INIT);
    write32(HDMI_MODE_RECOVER, MODE_RECOVER_INIT);
    write32(HDMI_ERROR_PROTECT, ERROR_PROTECT_INIT);

    reg_modify32(MD_IL_CTRL, 0xFF000000UL, MD_IL_CTRL_INIT);

    write32(MD_HCTRL2, MD_HCTRL2_INIT);
    write32(MD_VTH, MD_VTH_INIT);

    reg_modify32(PDEC_ACRM_CTRL, DELTACTS_IRQTRIG, ACRM_CTS_TH);
    reg_modify32(AUD_MUTE_CTRL, AUD_MUTE_SEL, AUD_MUTE_FORCE_UN);

    hdmi_rx_audio_output_enable(1);

    reg_modify32(HDMI_DCM_CTRL, DCM_GCP_ZERO_FIELDS, DCM_CLR_2FRAMES);
    reg_set_bits32(PDEC_ERR_FILTER, PDEC_ERR_FILTER_ALL);

    errdet_read_enable(1);
    errdet_clr_swsel(1);

    regSetBits(0xF060, 0x03);                       /* Note 96: reads 0x03 everywhere; unknown */
    regSetBits(0xF065, 0x08);                       /* Note 96: bit 3 (HD RX audio on S); unknown */
}
