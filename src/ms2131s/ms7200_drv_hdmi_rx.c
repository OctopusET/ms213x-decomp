/* The MS7200 SDK file ms7200_drv_hdmi_rx.c, bank 0 (work/link/b31s/groups.txt). Members
 * in definition order; of them only those b31s-cal places EXACT, WEAK or RELOC
 * (work/decomp/b31s/cal.tsv), copied from src/ms2131 (rx_reg32_bits.c, hdcp_data_enable.c, hdmi_lane_reg2.c, hdmi_phy_preset.c,
 * hdmi_rx_phy.c, lane_error_probe.c, hdmi_rx_hpd.c, mdt_get_hfreq.c, rx_status_sample.c,
 * hdmi_rx_audio_fifo_reset.c, hdmi_rx_status_regs.c, video_status.c, gcp_avmute_sharpness.c,
 * hdmi_status_get_color_depth.c, pdec_get_4Kx2K_vic.c, rx_mode_search.c, rx_phy_default.c,
 * hdmi_rx_config.c),
 * and those step 10 (M5) edited for S (origin.tsv). */
#include <absacc.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"
#include "usb.h"

#define SAO_OUTPUT_DIS      0x7FE   /* AUD_SAO_CTRL[10:1], the SDK's I2S and S/PDIF disables */
#define ERRDET_CLR          0x8000  /* HDMI20_CONTROL bit 15, the SDK's errdet clear */
#define ERRDET_CLR_SETTLE   10      /* delay_units after the clear pulse */

extern void hdmi_rx_controller_hdcp_init(unsigned char *ksv, unsigned char *keys);

/* HDMI_SYNC_CTRL[29:28], which the SDK writes 1 to pass HDCP data and 2 to block it; the
 * DWC databooks to hand do not name the field. */
#define SYNC_HDCP_DATA_MASK     0x30000000UL
#define SYNC_HDCP_DATA_ON       0x10
#define SYNC_HDCP_DATA_OFF      0x20
#define AIF_CC                  0x07    /* PB1 CC2..CC0, CTA-861: channel count less one */

extern void win_write(unsigned int dst, unsigned int n, unsigned char *src);
extern void reg_clear_bits32(unsigned int addr, unsigned long mask);
extern unsigned long mdt_get_hfreq(void);
void hdmi_phy_preset_write(void);
void phy_eqctrl1_write(bit high);
unsigned char mode_search(unsigned char start, bit swap_en, unsigned int rate);
extern bit errdet_wrong_status(unsigned int error_val);
extern void pdec_get_audio_sample_packet(unsigned char *packet);
extern unsigned char pdec_get_vic(void);
extern unsigned char pdec_get_scan_info(void);
extern unsigned char hdmi_status_get_color_depth(void);
extern unsigned char pdec_get_4Kx2K_vic(void);
extern unsigned char pdec_get_audio_channels(void);
extern unsigned char pdec_get_audio_speaker_locations(void);

/* One byte lane of the indirect port window. */
/* MEASURED volatile is load bearing: without it 0x5FB4 and 0x3861 miss. */
#define PHY(a)    (*(unsigned char volatile xdata *)(a))
#define IREG_WORD_BYTES         4       /* 32-bit LE I2CM_PHYG3 register byte lanes */
#define PHY_EQ_WORD_DEFAULT     0x111F
#define PHY_EQ_WORD_P1          0x011F
#define PHY_EQ_WORD_P2          0x211F
#define PHY_EQ_WORD_P13         0x001F
#define PHY_EQ_WORD_P15_LO      0x411F
#define EQ_PRESET_1             1
#define EQ_PRESET_2             2
#define EQ_PRESET_HOLD          3
#define EQ_PROBE_13             13
#define EQ_PROBE_14             14
#define EQ_PROBE_15             15
#define EQ_PROBE15_TMDS_MHZ     170
#define HDMI_CKM_VALID_SHIFT    17
#define HDMI_CKM_RATE_MASK      0xFFFF
#define HDMI_CKM_REF_10KHZ      2400UL
#define HDMI_CKM_DIV            4095UL
#define HDMI_STS_POL_SHIFT      7
#define HDMI_STS_POL_MASK       6
#define MD_STS_ILACE_SHIFT      3
#define MD_STS_SYNC_VALID       0x1107UL
#define PDEC_STS_DVIDET_SHIFT   28
#define HDCP_STS_ENC_SHIFT      9
#define PDEC_AVI_PR_MASK        0x0F
#define PDEC_AVI_M_SHIFT        12
#define PDEC_AVI_M_MASK         3
#define PDEC_AVI_Y_SHIFT        5
#define PDEC_AVI_Y_MASK         3
#define PDEC_AVI_C_SHIFT        14
#define PDEC_AVI_C_MASK         3
#define PDEC_AVI_C_EXT          3
#define PDEC_AVI_EC_SHIFT       20
#define PDEC_AVI_EC_MASK        7
#define PDEC_AVI_Q_SHIFT        18
#define PDEC_AVI_Q_MASK         0x03
#define PDEC_AVI_YQ_SHIFT       26
#define PDEC_AVI_YQ_MASK        0x30
#define PDEC_AVI_ITC_BIT        0x800000
#define PDEC_AVI_CN_SHIFT       28
#define PDEC_AVI_CN_MASK        3
#define PDEC_GCP_CD_SHIFT       4
#define PDEC_GCP_CD_MASK        0x0F
#define PDEC_AIF_SS_MASK        3
#define PDEC_VSI_VFMT_SHIFT     5
#define PDEC_VSI_VFMT_MASK      7
#define PDEC_VSI_3D_SHIFT       20
#define PDEC_VSI_3D_MASK        0x0F
#define SCDC_ERRDET_EN          1UL
#define HDMI20_ERRDET_EN_MASK   0x0F00UL
#define HDMI20_ERRDET_CLR_MASK  0x1000UL
#define HDMI20_ERRDET_SWSEL     0x4000UL
#define HDMI20_ERRDET_CLR       0x8000UL
#define CEAVID_SWRESET          0x80000000UL
#define CEAVID_HSYNC_POL        0x04
#define CEAVID_VSYNC_POL        0x08
#define CEAVID_INTERLACE        0x10
#define CEAVID_ODD_FIELD        0x20
#define AVMUTE_CHROMA_MID       0x8000
#define PHY_MODE_MASK           0x0F
#define PHY_MODE_HI_MASK        0xF0
#define PHY_MODE_STEP_RET       0x0300
#define EQ_ERR_HI_MASK          0xFF00
#define RX_BRINGUP_HI_MHZ       200
#define RX_BRINGUP_AKSV_POLLS   10
#define AUDIO_RATE_FALLBACK     4800
#define AUD_CLK_MIN_RATE        400     /* 256*fs MCLK in 10 kHz units */
#define AUD_CLK_MAX_RATE        34000
#define AUD_CLK_NUM             200000
#define AUD_CLK_DIV_HI          0x80
#define AUD_CLK_DIV_MID         0x40
#define AUD_CLK_DIV_LO          0x20
#define AUD_FIFO_SEL_HI         6
#define AUD_FIFO_SEL_MID        5
#define AUD_FIFO_SEL_LO         4
#define AUD_PKT_256             0x100
#define AUD_PKT_128             0x80
#define AUD_PKT_64              0x40
#define AUD_BURST_SEL_256       6
#define AUD_BURST_SEL_128       3
#define AUD_BURST_SEL_64        1
#define AUD_BURST_SHIFT         4
#define AUD_BURST_MASK          0xF0
#define AUD_CLK_SETTLE          10
#define HDCP_KEYS       40      /* HDCP 1.x device private keys, 56 bits each */
#define HDCP_KEY_BYTES  7
struct hdcp_word {
    unsigned char hi[3];
    unsigned char pad;
    unsigned char lo[4];
};

bit hdmi_rx_get_input_timing(struct video_timing *p);
unsigned int phy_read(unsigned char addr);
void hdmi_rx_controller_get_input_config(struct hdmi_info *info);
unsigned int phy_eq_train(unsigned int field);
void phy_reg_write(unsigned char addr, unsigned int val);
void audio_clk_div_config(unsigned int rate, bit half_rate);
unsigned int hdmi_rx_audio_config(unsigned int tmds_clk);
void clock_rate_apply(unsigned long clk);
void phy_eq_preset_apply(unsigned char sel, unsigned int val);
unsigned int rx_bringup(unsigned int freq);
bit errdet_counter(unsigned int *out);
void measure_into(struct video_timing *rec);
unsigned int hdmi_reg_read(unsigned char reg);
void hdmi_reg_write(unsigned char reg, unsigned int val);
void hdmi_rx_controller_pixel_clk_config(unsigned char color_depth);
unsigned int phy_mode_step(unsigned int rate);
void hdmi_rx_set_avmute_black_color(unsigned char cs);
void hdmi_rx_edid_config(unsigned char *buf, unsigned char ext);
unsigned char pdec_get_3D_structure(void);
unsigned int hdmi_rx_get_tmds_clk(void);
unsigned char clock_settle_wait(unsigned char tries);
unsigned char pdec_get_colorimetry(void);
void hdmi_reg_update(unsigned char reg, unsigned int mask, unsigned int value);
unsigned long hdmi_rx_hdmi_interrupt_get_status(unsigned long mask);
unsigned long audio_fifo_interrupt_get_status(unsigned long mask);
void errdet_read_enable(bit f);
unsigned int hdmi_rx_get_mdt_interrupt_status(unsigned int mask);
unsigned long hdmi_rx_pdec_interrupt_get_status(unsigned long mask);
void ireg_write_triple(unsigned int a, unsigned int b, unsigned int c);
unsigned char mdt_get_sync_polarity(void);
unsigned char avi_it_content(void);
unsigned char pdec_get_audio_bits(void);
unsigned int hdmi_rx_get_mdt_interrupt_status_ext(unsigned int mask);
unsigned char pdec_get_video_format(void);
bit hdmi_rx_controller_mdt_syncvalid(void);
unsigned long hdmi_rx_pdec_interrupt_get_status_ext(unsigned long mask);
unsigned long hdmi_rx_hdmi_interrupt_get_status_ext(unsigned long mask);
unsigned long audio_fifo_interrupt_get_status_ext(unsigned long mask);
void hdmi_rx_controller_reset(unsigned long module);
void errdet_clr_swsel(bit f);
void hdmi_rx_video_fifo_reset(bit on);
void ceavid_bit1_apply(bit on);
bit hdmi_rx_controller_dvidet(void);
unsigned char hdmi_rx_controller_hdcp_get_status(void);
unsigned char pdec_get_clk_rpt(void);
unsigned char pdec_get_aspect_ratio(void);
unsigned char pdec_get_color_space(void);
void phy_eq_default(void);

#define MDT_MIN         50      /* the SDK's "domain judge": smaller is a bad measurement */
#define VFREQ_MIN       500     /* 5 Hz, in hundredths */
#define VTOTAL_1080I50  625     /* a field of CTA-861 format 39, 1250 lines a frame */

#define PRESET_SETTLE   250     /* delay units, always spent twice */

#define ERRCNT_VALID_SHIFT  15
#define ERRCNT_COUNT        0x7FFF
#define ERRCNT_INVALID      0xFFFF

#define EDID_RAM_SIZE    512    /* four 128 byte blocks */
#define EDID_MAX_EXT     3
#define EDID_BLOCK_SHIFT 7
#define EDID_GATE_OPEN   0x80

/* phy_eq_train's result: the low byte for mode_search, the high byte which check failed */
#define EQ_TRAIN_ERRORS     0x0001  /* start mode_search at preset 1 */
#define EQ_TRAIN_ERR_P13    0x0100
#define EQ_TRAIN_ERR_P15    0x0200
#define EQ_TRAIN_ERR_P14    0x0400
#define EQ_TRAIN_MID_RATE   0x1001  /* clean, 33 to 125 MHz; the callers' use unknown */
#define EQ_TRAIN_NO_LOCK    0x2001  /* no preset of 0..2 ran clean */
#define EQ_TRIES            7
#define EQ_AKSV_TRY_BIAS    2
#define EQ_LOCK_SETTLE      2
#define EQ_PROBE13_SETTLE   6
#define EQ_PROBE15_SETTLE   6
#define EQ_PROBE14_SETTLE   4
#define EQ_MID_RATE_LO_MHZ  33
#define EQ_MID_RATE_HI_MHZ  125

#define ACR_FIELD           0x000FFFFFUL    /* N and CTS are 20 bits */
#define ACR_N_96K           6144            /* the SDK's free run: "fixed to 96KHz" */
#define FS_96K              960             /* 100 Hz units */
#define ACR_CTS_FALLBACK    74250           /* SDK 0x1220A; 48 kHz at 74.25 MHz with ACR_N_96K */

#define HOT_PLUG_DETECT 1UL     /* HDMI_SETUP_CTRL bit 0 */

#define MDT_HT_CLK  (16UL * 24000000UL)    /* MD_HT0 counts at 16 x the 24 MHz crystal */

#define AFIF_INIT       1       /* AUD_FIFO_CTRL bit 0, dwc-hdmirx aml "audio FIFO reset" */

#define AVI_PB1_S   0x03    /* PB1 S1:S0, CTA-861 scan information */

#define GCP_AVMUTE  0x02    /* PDEC_GCP_AVMUTE bit 1, the SDK's AV mute bit */

/* DWC HDMI_STS DCM_CURRENT_MODE, [31:28]: 4, 5, 6, 7 for 24, 30, 36, 48 bit pixels */
#define DCM_CURRENT_MODE_SHIFT  28
#define DCM_MODE_24BIT          4

/* The MS7200's channel status byte registers, MISC block 0x52..0x54 there. Here these
 * addresses are RAM inside vendor_cmd_channel.c's buf, which nothing else names
 * (work/analysis/91): the port reads bytes the MS2131 has no hardware behind. */
#define REG_MISC_C_BYTE2  0x52
#define REG_MISC_C_BYTE3  0x53
#define REG_MISC_C_BYTE4  0x54

/* IEC 60958-3 channel status byte 4, word length: 0x3 and 0xA are 20 bit, 0xB 24 bit */
#define CS_WORD_20_OF_24  0x03
#define CS_WORD_20_OF_20  0x0a
#define CS_WORD_24_OF_24  0x0b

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
/* the SDK's "fixed subpacket_ovr_speaker_allocation_en = 1", AUD_FIFO_CTRL bit 17 */
#define SUBPACKET_OVR_SPK_ALLOC_EN  (1UL << 17)

extern void stream_start(void);                                         /* 0xDA39 */
extern void reg_set_bits32(unsigned int addr, unsigned long mask);      /* 0xE69B */
extern void hdmi_rx_audio_output_enable(bit enable);                    /* 0xEC28 */
extern void errdet_read_enable(bit f);                                  /* 0xD9CA */
extern void errdet_clr_swsel(bit f);                                    /* 0xEDD3 */

#define SETTLE_TRIES    6

/* Forward prototypes for b31s address-order definitions */
void hdmi_rx_config(void);
void hdmi_rx_audio_output_enable(bit enable);
void hdmi_rx_controller_hdcp_data_enable(bit enable);
void errdet_clr(void);
bit errdet_wrong_status(unsigned int error_val);
void hdmi_rx_controller_hpd_set(bit ready);
bit hdmi_rx_controller_hpd_get(void);
void hdmi_rx_controller_hdcp_init(unsigned char *ksv, unsigned char *keys);
unsigned long mdt_get_hfreq(void);
unsigned long pdec_asp_err_get(void);
void hdmi_rx_audio_fifo_reset(bit hold);
unsigned char pdec_get_vic(void);
unsigned char pdec_get_scan_info(void);
bit hdmi_rx_controller_get_gcp_avmute(void);
unsigned char hdmi_status_get_color_depth(void);
unsigned char pdec_get_4Kx2K_vic(void);
unsigned char pdec_get_audio_channels(void);
unsigned char pdec_get_audio_speaker_locations(void);
void pdec_get_audio_sample_packet(unsigned char *packet);
char rx_phy_default(void);

/* Forward prototypes for reordered definitions */
void hdmi_rx_config(void);
void hdmi_reg_write(unsigned char reg, unsigned int val);
void hdmi_phy_preset_write(void);
void clock_rate_apply(unsigned long clk);
void hdmi_rx_controller_hdcp_data_enable(bit enable);
void hdmi_reg_update(unsigned char reg, unsigned int mask, unsigned int value);
void hdmi_rx_set_avmute_black_color(unsigned char cs);
void phy_eq_default(void);
void ireg_write_triple(unsigned int a, unsigned int b, unsigned int c);
void phy_eq_preset_apply(unsigned char sel, unsigned int val);
void errdet_clr(void);
unsigned int phy_eq_train(unsigned int field);
unsigned char clock_settle_wait(unsigned char tries);
void phy_eqctrl1_write(bit high);
void hdmi_rx_controller_get_input_config(struct hdmi_info *info);
unsigned char pdec_get_audio_speaker_locations(void);
unsigned char pdec_get_audio_channels(void);
unsigned char pdec_get_audio_bits(void);
unsigned char pdec_get_4Kx2K_vic(void);
unsigned char pdec_get_3D_structure(void);
bit hdmi_rx_get_input_timing(struct video_timing *p);
void hdmi_rx_audio_output_enable(bit enable);
unsigned int hdmi_rx_audio_config(unsigned int tmds_clk);
void hdmi_rx_audio_fifo_reset(bit hold);
void hdmi_rx_controller_hdcp_init(unsigned char *ksv, unsigned char *keys);
void hdmi_rx_edid_config(unsigned char *buf, unsigned char ext);
unsigned int phy_read(unsigned char addr);
void phy_reg_write(unsigned char addr, unsigned int val);
bit errdet_wrong_status(unsigned int error_val);
void hdmi_rx_controller_hpd_set(bit ready);
unsigned char hdmi_rx_controller_hdcp_get_status(void);
unsigned long pdec_asp_err_get(void);
unsigned int hdmi_rx_get_mdt_interrupt_status(unsigned int mask);
void hdmi_rx_controller_reset(unsigned long module);
bit hdmi_rx_controller_get_gcp_avmute(void);
unsigned long hdmi_rx_hdmi_interrupt_get_status(unsigned long mask);
unsigned long hdmi_rx_hdmi_interrupt_get_status_ext(unsigned long mask);
unsigned int rx_bringup(unsigned int freq);
char rx_phy_default(void);
void measure_into(struct video_timing *rec);
unsigned int hdmi_reg_read(unsigned char reg);
void hdmi_rx_controller_pixel_clk_config(unsigned char color_depth);
unsigned char pdec_get_video_format(void);
void hdmi_rx_video_fifo_reset(bit on);
void errdet_read_enable(bit f);
void errdet_clr_swsel(bit f);
bit errdet_counter(unsigned int *out);
unsigned int phy_mode_step(unsigned int rate);
unsigned char mode_search(unsigned char start, bit swap_en, unsigned int rate);
unsigned char mdt_get_sync_polarity(void);
unsigned int hdmi_rx_get_tmds_clk(void);
bit hdmi_rx_controller_mdt_syncvalid(void);
unsigned char pdec_get_colorimetry(void);
unsigned long mdt_get_hfreq(void);
unsigned int hdmi_rx_get_mdt_interrupt_status_ext(unsigned int mask);
bit hdmi_rx_controller_dvidet(void);
unsigned char hdmi_status_get_color_depth(void);
unsigned char avi_it_content(void);
unsigned char pdec_get_vic(void);
unsigned char pdec_get_clk_rpt(void);
unsigned char pdec_get_scan_info(void);
unsigned char pdec_get_aspect_ratio(void);
unsigned char pdec_get_color_space(void);
void pdec_get_audio_sample_packet(unsigned char *packet);
unsigned long hdmi_rx_pdec_interrupt_get_status(unsigned long mask);
unsigned long hdmi_rx_pdec_interrupt_get_status_ext(unsigned long mask);
unsigned long audio_fifo_interrupt_get_status(unsigned long mask);
unsigned long audio_fifo_interrupt_get_status_ext(unsigned long mask);
void audio_clk_div_config(unsigned int rate, bit half_rate);
void ceavid_bit1_apply(bit on);
bit hdmi_rx_controller_hpd_get(void);
void hdmi_rx_controller_hdcp_key_set(unsigned char *u8RxKey);
bit md_sts_bit8(void);
void errdet_clr_bit(bit f);
unsigned long evt_word_read(unsigned char which);
void input_timing_program(struct video_timing *timing);
bit avi_pb_nonzero(void);

/* MEASURED B0:8000, 275 B. MS2131 hdmi_rx_config.c:hdmi_rx_config, edited: S sets AUD_FIFO_CTRL
 * bit 17 after MD_VTH (B0:807F; note 97 s7), the write the SDK's ms7200drv_hdmi_rx_init has
 * commented out at the same place (see references/vendor-src/macrosilicon-ms7200-sdk/
 * ms7200_source_code/sdk_v1.1.2/hdmi_rx/ms7200_drv_hdmi_rx.c:113-115); the copied text misses
 * there, item 75/143. MS2131's CODEPACK(4) is not needed: this file's directives give the
 * image's lifted run (B0:8183, three callers). */
/* MS2131 0x7A8C. Called once, by hdmirx_init (ms7200.c). From the clock measure on it is the
 * SDK's ms7200drv_hdmi_rx_init in its order, without the audio FIFO threshold write, and
 * with ERROR_PROTECT added; the error detection read enable and clear select are the tail of
 * the SDK's ms7200drv_hdmi_rx_pi_phy_init. Around it, the DDC/EDID slave at 0xF060-0xF065
 * (regmap.md): 0xF061[1:0] = 1 first, 0xF060 bits 1:0 and 0xF065 bit 3 last, all unknown. */
void hdmi_rx_config(void)
{
    stream_start();                             /* AUPLL init + audio clk/DLL release (note 96) */
    regModify(0xF061, 0x03, 0x01);              /* RX control bits [1:0] = 1 (note 96) */

    write32(HDMI_CKM_EVLTM, CKM_EVLTM_INIT);   /* TMDS clock measurement window & thresholds */
    write32(HDMI_CKM_F, CKM_F_INIT);
    write32(HDMI_MODE_RECOVER, MODE_RECOVER_INIT);
    write32(HDMI_ERROR_PROTECT, ERROR_PROTECT_INIT);

    reg_modify32(MD_IL_CTRL, 0xFF000000UL, MD_IL_CTRL_INIT); /* interlace detection skew */

    write32(MD_HCTRL2, MD_HCTRL2_INIT);         /* horizontal / vertical mode-detect thresholds */
    write32(MD_VTH, MD_VTH_INIT);
    reg_set_bits32(AUD_FIFO_CTRL, SUBPACKET_OVR_SPK_ALLOC_EN); /* S delta: 0xE240 bit 17 (note 97 s7) */

    reg_modify32(PDEC_ACRM_CTRL, DELTACTS_IRQTRIG, ACRM_CTS_TH);
    reg_modify32(AUD_MUTE_CTRL, AUD_MUTE_SEL, AUD_MUTE_FORCE_UN);

    hdmi_rx_audio_output_enable(1);

    reg_modify32(HDMI_DCM_CTRL, DCM_GCP_ZERO_FIELDS, DCM_CLR_2FRAMES);
    reg_set_bits32(PDEC_ERR_FILTER, PDEC_ERR_FILTER_ALL);

    errdet_read_enable(1);                      /* SCDC TMDS error counter read + SW clear */
    errdet_clr_swsel(1);

    regSetBits(0xF060, 0x03);                   /* RX bring-up tail (meaning unknown; note 96) */
    regSetBits(0xF065, 0x08);                   /* RX/TX audio-route bit 3 (note 96) */
}

/* MEASURED B0:8113, 110 B. MS2131 hdmi_rx_phy.c:_hdmi_reg_write */
/* MS2131 0xAAE6. Writes PHY register reg: rk628_hdmirx.c's hdmirxphy_write with a completion poll.
 * A port that does not complete is not reported. */
void hdmi_reg_write(unsigned char reg, unsigned int val)
{
    unsigned char st;
    unsigned int  n;

    st = 0;
    n = 0;
    write32(IREG_INDEX, reg);
    write32(IREG_WDATA, val);
    write32(IREG_CMD, IREG_CMD_WRITE);
    while (st == 0 && n < IREG_TIMEOUT) {
        delay_units(1);
        n++;
        st = IREG_CODE(read32(HDMI_ISTS));
    }
    write32(HDMI_ICLR, IREG_ISTS_MASK);
}

/* MEASURED B0:818A, 63 B. MS2131 hdmi_phy_preset.c:hdmi_phy_preset_write */
/* PHY_CMU_CONFIG and MPLL_PARAMETERS2..8: the registers rk628_hdmirxphy_enable programs, with
 * other values. The fields are unknown, so the values stay the image's. Called once, from
 * clock_rate_apply (0x9491, hdmi_rx_phy.c), while SNPS_PHYG3_CTRL is raised. */
void hdmi_phy_preset_write(void)
{
    hdmi_reg_write(PHY_CMU_CONFIG, 0x2260);
    hdmi_reg_write(PHY_MPLL_PARAMETERS2, 0x1394);
    hdmi_reg_write(PHY_MPLL_PARAMETERS3, 0x24DA);
    hdmi_reg_write(PHY_MPLL_PARAMETERS4, 0x1291);
    hdmi_reg_write(PHY_MPLL_PARAMETERS5, 0x324A);
    hdmi_reg_write(PHY_MPLL_PARAMETERS6, 0x0002);
    hdmi_reg_write(PHY_MPLL_PARAMETERS7, 0x0100);
    hdmi_reg_write(PHY_MPLL_PARAMETERS8, 0x0000);
}

/* MEASURED B0:81C9, 149 B. MS2131 hdmi_rx_phy.c:_clock_rate_apply */
/* MS2131 0x942C, tail 0x94DE: C51 lifts two of the three (x, 7, 4) updates and pulls MOV R7 out.
 * The PHY init of hdmirx_init (audio_clock.c) from the reference clock clk in Hz: clk in
 * MHz and 1.1 times it to the port's SCL counts, I2CM_PHYG3_SS_CNTS, as rk628_hdmirx.c
 * writes 0x018C01D2, then, with SNPS_PHYG3_CTRL raised, the PHY
 * registers, and the default preset with HDCP data off. What the PHY_OVL_PROT_CTRL bit,
 * the override 0x20 and EQCTRL1[2:0] = 4 select is unknown. */
void clock_rate_apply(unsigned long clk)
{
    unsigned int rate_a;
    unsigned int rate_b;

    rate_a = (unsigned int)(clk / 10000UL * 100UL / 10000UL);
    rate_b = (unsigned int)(clk / 10000UL * 110UL / 10000UL);
    write32(I2CM_PHYG3_SS_CNTS, ((unsigned long)rate_a << 16) | rate_b);
    write32(SNPS_PHYG3_CTRL, PHYG3_CTRL_REPROGRAM);
    spin2(1);
    hdmi_reg_update(PHY_OVL_PROT_CTRL, 2, 2);
    hdmi_phy_preset_write();
    hdmi_reg_write(PHY_MAIN_FSM_OVERRIDE2, 0x20);
    hdmi_reg_update(PHY_EQCTRL1_CH0, 7, 4);
    hdmi_reg_update(PHY_EQCTRL1_CH1, 7, 4);
    hdmi_reg_update(PHY_EQCTRL1_CH2, 7, 4);
    write32(SNPS_PHYG3_CTRL, PHYG3_CTRL_NORMAL);
    phy_eq_default();
    write32(PHY_MODE, 0);
    hdmi_rx_controller_hdcp_data_enable(0);
}

/* MEASURED B0:825E, 38 B. MS2131 hdcp_data_enable.c:hdmi_rx_controller_hdcp_data_enable */
/* MS2131 0xE3E3. The MS7200 SDK's ms7200drv_hdmi_rx_controller_hdcp_data_enable, expression for
 * expression. pixclk_monitor (hdmi_input.c) disables it before a receiver reset and enables
 * it after rx_bringup; clock_rate_apply (hdmi_rx_phy.c) also calls it. */
void hdmi_rx_controller_hdcp_data_enable(bit enable)
{
    reg_modify32(HDMI_SYNC_CTRL, SYNC_HDCP_DATA_MASK,
                 (unsigned long)(enable ? SYNC_HDCP_DATA_ON : SYNC_HDCP_DATA_OFF) << 24);
}

/* MEASURED B0:8284, 64 B. MS2131 hdmi_rx_phy.c:_hdmi_reg_update */
/* MS2131 0xD59C. Read-modify-write of PHY register reg: the bits of mask from value. */
void hdmi_reg_update(unsigned char reg, unsigned int mask, unsigned int value)
{
    unsigned int cur;

    cur = hdmi_reg_read(reg);
    cur &= ~mask;
    cur |= value & mask;
    hdmi_reg_write(reg, cur);
}

/* MEASURED B0:82DA, 83 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_set_avmute_black_color */
/* MS2131 0xBF06. The SDK's ms7200drv_hdmi_rx_controller_set_avmute_black_color: the video mute
 * fill colour for colour space cs (1 YCbCr 4:2:2, 2 4:4:4, 3 4:2:0, else RGB black). The SDK
 * modifies the low half of HDMI_VM_CFG_CH_2; this writes the word. */
void hdmi_rx_set_avmute_black_color(unsigned char cs)
{
    unsigned int ub;
    unsigned int vr;
    unsigned int yg;

    ub = 0;
    yg = 0;
    vr = 0;
    if (cs == HDMI_YCBCR422) {
        ub = 0;
        vr = AVMUTE_CHROMA_MID;
    } else if (cs == HDMI_YCBCR444) {
        ub = AVMUTE_CHROMA_MID;
        yg = 0;
        vr = AVMUTE_CHROMA_MID;
    } else if (cs == HDMI_YUV420) {
        ub = AVMUTE_CHROMA_MID;
        yg = 0;
        vr = 0;
    }
    write32(HDMI_VM_CFG_CH_0_1, ((unsigned long)yg << 16) | ub);
    write32(HDMI_VM_CFG_CH_2, vr);
}

/* MEASURED B0:8398, 5 B. MS2131 hdmi_rx_phy.c:phy_eq_default */
/* MS2131 0xEFDC. Equaliser preset 0, the default: 0x111F to register 0x31 of every channel. */
void phy_eq_default(void)
{
    ireg_write_triple(PHY_EQ_WORD_DEFAULT, PHY_EQ_WORD_DEFAULT, PHY_EQ_WORD_DEFAULT);
}

/* MEASURED B0:83A9, 45 B. MS2131 hdmi_rx_phy.c:_ireg_write_triple */
/* MS2131 0xDC50. Register 0x31 of channels 0, 1 and 2 (channel block + 1), the word the
 * equaliser presets change. No reference names it: the Amlogic header names 0x30 and 0x32
 * to 0x34 of the block, not 0x31. */
void ireg_write_triple(unsigned int a, unsigned int b, unsigned int c)
{
    hdmi_reg_write(0x31, a);
    hdmi_reg_write(0x51, b);
    hdmi_reg_write(0x71, c);
}

/* MEASURED B0:83D6, 148 B. MS2131 hdmi_rx_phy.c:_phy_eq_preset_apply */
/* MS2131 0x965E, tail 0x9706. Writes equaliser preset sel to register 0x31 of every channel, lets
 * it settle and clears the character error counters. The presets differ in bits 14:12 and 8
 * of the word; what those select is unknown. 0 and any unlisted sel are the default, 3
 * writes nothing; 13, 14 and 15 are phy_eq_train's checks, 15 by the TMDS clock val. C51
 * lifts the triple write and the two delays shared by presets 1, 13 and 15 into the tail. */
void phy_eq_preset_apply(unsigned char sel, unsigned int val)
{
    if (sel == EQ_PRESET_1) {
        ireg_write_triple(PHY_EQ_WORD_P1, PHY_EQ_WORD_P1, PHY_EQ_WORD_P1);
        ireg_write_triple(PHY_EQ_WORD_DEFAULT, PHY_EQ_WORD_DEFAULT, PHY_EQ_WORD_DEFAULT);
        delay_units(PRESET_SETTLE);
        delay_units(PRESET_SETTLE);
        ireg_write_triple(PHY_EQ_WORD_P1, PHY_EQ_WORD_P1, PHY_EQ_WORD_P1);
    } else if (sel == EQ_PRESET_2) {
        ireg_write_triple(PHY_EQ_WORD_P2, PHY_EQ_WORD_P2, PHY_EQ_WORD_P2);
    } else if (sel == EQ_PRESET_HOLD) {
        ;
    } else if (sel == EQ_PROBE_13) {
        ireg_write_triple(PHY_EQ_WORD_P13, PHY_EQ_WORD_P13, PHY_EQ_WORD_P13);
        delay_units(PRESET_SETTLE);
        delay_units(PRESET_SETTLE);
    } else if (sel == EQ_PROBE_14) {
        ireg_write_triple(PHY_EQ_WORD_P2, PHY_EQ_WORD_P2, PHY_EQ_WORD_P2);
    } else if (sel == EQ_PROBE_15) {
        if (val < TMDS_CLK_10KHZ(EQ_PROBE15_TMDS_MHZ)) {
            ireg_write_triple(PHY_EQ_WORD_P15_LO, PHY_EQ_WORD_P15_LO, PHY_EQ_WORD_P15_LO);
            delay_units(PRESET_SETTLE);
            delay_units(PRESET_SETTLE);
        } else {
            ireg_write_triple(PHY_EQ_WORD_P2, PHY_EQ_WORD_P2, PHY_EQ_WORD_P2);
        }
    } else {
        phy_eq_default();
    }
    delay_units(PRESET_SETTLE);
    delay_units(PRESET_SETTLE);
    errdet_clr();
}

/* MEASURED B0:846A, 39 B. MS2131 rx_reg32_bits.c:errdet_clr */
/* MS2131 0xE0EB. The SDK's _drv_errdet_clr, a pulse on the character error counters' clear bit,
 * with a delay after that the SDK does not have. Called by phy_eq_preset_apply
 * (hdmi_rx_phy.c) and errdet_wrong_status (lane_error_probe.c). */
void errdet_clr(void)
{
    reg_modify_bool32(HDMI20_CONTROL, ERRDET_CLR, 1);
    reg_modify_bool32(HDMI20_CONTROL, ERRDET_CLR, 0);
    delay_units(ERRDET_CLR_SETTLE);
}

/* MEASURED B0:8491, 255 B. MS2131 hdmi_rx_phy.c:_phy_eq_train */
/* MS2131 0x6CA2, tail 0x6DD3 (preset then settle, from the preset 13 and 15 sites). Finds a preset
 * among 0..2 whose link runs clean, fewer tries once the source has sent its HDCP Aksv, then
 * checks presets 13, 15 and 14 for character errors. SETTLE_CLK_CHANGE when the clock moves.
 * Not in the MS7200 SDK, whose PI PHY trains its EQ gain instead. */
unsigned int phy_eq_train(unsigned int field)
{
    unsigned char eq_try;
    unsigned char eq_step;
    unsigned char eq_try_bias;
    unsigned char status;
    unsigned int  err;
    bit locked;

    eq_try_bias = 0;
    err = 0;
    locked = 0;
    eq_try = 0;

    while (eq_try < EQ_TRIES - eq_try_bias) {
        if (hdmi_rx_hdmi_interrupt_get_status_ext(AKSV_RCV_ISTS))
            eq_try_bias = EQ_AKSV_TRY_BIAS;
        for (eq_step = 0; eq_step < EQ_PRESETS; eq_step++) {
            phy_eq_preset_apply(eq_step, field);
            status = clock_settle_wait(EQ_LOCK_SETTLE);
            if (status & SETTLE_CLK_CHANGE)
                return SETTLE_CLK_CHANGE;
            if (!(status & SETTLE_ERRORS)) {
                locked = 1;
                break;
            }
        }
        if (locked)
            break;
        eq_try++;
    }
    if (!locked)
        return EQ_TRAIN_NO_LOCK;

    phy_eq_preset_apply(EQ_PROBE_13, field);
    status = clock_settle_wait(EQ_PROBE13_SETTLE);
    ireg_write_triple(PHY_EQ_WORD_P1, PHY_EQ_WORD_P1, PHY_EQ_WORD_P1);
    if (status & SETTLE_CLK_CHANGE) {
        phy_eq_default();
        return SETTLE_CLK_CHANGE;
    }
    if (status & SETTLE_ERRORS)
        err |= EQ_TRAIN_ERR_P13;

    phy_eq_preset_apply(EQ_PROBE_15, field);
    status = clock_settle_wait(EQ_PROBE15_SETTLE);
    if (status & SETTLE_CLK_CHANGE)
        return SETTLE_CLK_CHANGE;
    if (status & SETTLE_ERRORS)
        err |= EQ_TRAIN_ERR_P15;
    else if (err)
        return err | EQ_TRAIN_ERRORS;

    phy_eq_preset_apply(EQ_PROBE_14, field);
    status = clock_settle_wait(EQ_PROBE14_SETTLE);
    if (status & SETTLE_CLK_CHANGE)
        return SETTLE_CLK_CHANGE;
    if (status & SETTLE_ERRORS)
        err |= EQ_TRAIN_ERR_P14;
    if (err)
        return err | EQ_TRAIN_ERRORS;

    if (field > TMDS_CLK_10KHZ(EQ_MID_RATE_LO_MHZ) && field < TMDS_CLK_10KHZ(EQ_MID_RATE_HI_MHZ))
        return EQ_TRAIN_MID_RATE;
    return 0;
}

/* MEASURED B0:859B, 57 B. MS2131 hdmi_rx_phy.c:_clock_settle_wait */
/* MS2131 0xD39C. Watches the link for tries polls: SETTLE_CLK_CHANGE (back to the default preset)
 * when the TMDS clock changes, SETTLE_ERRORS at the first character error, 0 when it runs
 * clean. */
unsigned char clock_settle_wait(unsigned char tries)
{
    unsigned char i;

    i = 0;
    while (i < tries) {
        spin2(1);
        if (hdmi_rx_hdmi_interrupt_get_status_ext(CLK_CHANGE_ISTS)) {
            phy_eq_default();
            return SETTLE_CLK_CHANGE;
        }
        if (errdet_wrong_status(1))
            return SETTLE_ERRORS;
        i++;
    }
    return 0;
}

/* MEASURED B0:85E7, 33 B. MS2131 hdmi_lane_reg2.c:phy_eqctrl1_write */
/* PHY_EQCTRL1 of every channel: 0x4445 above 200 MHz TMDS, else 0x4444. The one caller is
 * rx_bringup (0x9891, hdmi_rx_phy.c), which passes freq > 20000. What the fields select is
 * unknown; no reference programs this register. */
void phy_eqctrl1_write(bit high)
{
    unsigned int v;

    v = high ? 0x4445 : 0x4444;
    hdmi_reg_write(PHY_EQCTRL1_CH0, v);
    hdmi_reg_write(PHY_EQCTRL1_CH1, v);
    hdmi_reg_write(PHY_EQCTRL1_CH2, v);
}

/* MEASURED B0:86CD, 444 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_controller_get_input_config */
/* MS2131 0x6153. The SDK's ms7200drv_hdmi_rx_controller_get_input_config, field for field, with
 * avi_q_yq and avi_it_content added, color_depth cleared when the GCP carries no colour
 * depth, and no audio_rate. */
void hdmi_rx_controller_get_input_config(struct hdmi_info *info)
{
    unsigned char packet[4];
    unsigned long gcp;

    info->hdmi_flag    = !hdmi_rx_controller_dvidet();
    info->vic          = pdec_get_vic();
    info->video_clk    = hdmi_rx_get_tmds_clk();
    info->clk_rpt      = pdec_get_clk_rpt();
    info->scan_info    = pdec_get_scan_info();
    info->aspect_ratio = pdec_get_aspect_ratio();
    info->color_space  = pdec_get_color_space();

    gcp = read32(PDEC_GCP_AVMUTE);
    info->color_depth = hdmi_status_get_color_depth();
    if (((gcp >> PDEC_GCP_CD_SHIFT) & PDEC_GCP_CD_MASK) == 0 && info->color_depth)
        info->color_depth = 0;

    info->colorimetry = pdec_get_colorimetry();
    info->avi_q_yq  = (read32(PDEC_AVI_PB) >> PDEC_AVI_Q_SHIFT) & PDEC_AVI_Q_MASK;
    info->avi_q_yq |= (read32(PDEC_AVI_HB) >> PDEC_AVI_YQ_SHIFT) & PDEC_AVI_YQ_MASK;
    info->avi_it_content = avi_it_content();
    info->video_format   = pdec_get_video_format();
    info->hdmi_vic       = pdec_get_4Kx2K_vic();
    info->structure_3d   = pdec_get_3D_structure();

    pdec_get_audio_sample_packet(packet);
    info->audio_mode     = 0;
    info->audio_bits     = pdec_get_audio_bits();
    info->audio_channels = pdec_get_audio_channels();
    if (info->audio_bits == 0)
        info->audio_bits = packet[2];
    if (info->audio_channels == 0)
        info->audio_channels = packet[3];
    info->audio_speaker_locations = pdec_get_audio_speaker_locations();
}

/* MEASURED B0:8891, 8 B. MS2131 rx_mode_search.c:pdec_get_audio_speaker_locations */
/* ---- MS2131 0xEF6C. The MS7200 SDK's _drv_pdec_get_audio_speaker_locations: the audio InfoFrame's
 * CA byte, PDEC_AIF_PB0[31:24]. Its caller, hdmi_rx_controller_get_input_config (0x62D2). */
unsigned char pdec_get_audio_speaker_locations(void)
{
    return read32(PDEC_AIF_PB0) >> 24;
}

/* MEASURED B0:8899, 9 B. MS2131 hdcp_data_enable.c:pdec_get_audio_channels */
/* MS2131 0xEFD0. The SDK's _drv_pdec_get_audio_channels: the received audio InfoFrame's channel
 * count field. Its one caller, hdmi_rx_controller_get_input_config (0x629A), stores it as
 * audio_channels. */
unsigned char pdec_get_audio_channels(void)
{
    return read32(PDEC_AIF_PB0) & AIF_CC;
}

/* MEASURED B0:88A2, 28 B. MS2131 hdmi_rx_phy.c:pdec_get_audio_bits */
/* MS2131 0xE7F3, 33 bytes with 0xE800. The SDK's _drv_pdec_get_audio_bits: the audio InfoFrame's
 * SS as HDMI_AUDIO_LENGTH_E, 0 for 16 bits. */
unsigned char pdec_get_audio_bits(void)
{
    unsigned char v;

    v = (read32(PDEC_AIF_PB0) >> 8) & PDEC_AIF_SS_MASK;
    switch (v) {
    case 1:  v = HDMI_AUD_LENGTH_16BITS; break;
    case 2:  v = HDMI_AUD_LENGTH_20BITS; break;
    case 3:  v = HDMI_AUD_LENGTH_24BITS; break;
    default: v = HDMI_AUD_LENGTH_16BITS; break;
    }
    return v;
}

/* MEASURED B0:88BE, 31 B. MS2131 pdec_get_4Kx2K_vic.c:pdec_get_4Kx2K_vic */
/* MS2131 0xE500. The SDK's _drv_pdec_get_4Kx2K_vic, case for case: the received HDMI vendor
 * specific InfoFrame's HDMI_VIC, PDEC_VSI_PAYLOAD0[15:8], with anything unknown read as
 * 4Kx2K 30 Hz. Its caller stores it as hdmi_vic. */
unsigned char pdec_get_4Kx2K_vic(void)
{
    unsigned char n = read32(PDEC_VSI_PAYLOAD0) >> 8;

    switch (n) {
    case 1:  n = HDMI_4Kx2K_30HZ; break;
    case 2:  n = HDMI_4Kx2K_25HZ; break;
    case 3:  n = HDMI_4Kx2K_24HZ; break;
    case 4:  n = HDMI_4Kx2K_24HZ_SMPTE; break;
    default: n = HDMI_4Kx2K_30HZ; break;
    }
    return n;
}

/* MEASURED B0:88E9, 79 B. MS2131 hdmi_rx_phy.c:pdec_get_3D_structure */
/* MS2131 0xC92F. The SDK's _drv_pdec_get_3D_structure, case for case. The selector assigned first
 * and every arm assigning back to it: the arms load R7 and jump to one shared RET, which only
 * V9.56 does. */
unsigned char pdec_get_3D_structure(void)
{
    unsigned char n = (read32(PDEC_VSI_PAYLOAD0) >> PDEC_VSI_3D_SHIFT) & PDEC_VSI_3D_MASK;

    switch (n) {
    case 0:  n = 0; break;
    case 1:  n = 1; break;
    case 2:  n = 2; break;
    case 3:  n = 3; break;
    case 4:  n = 4; break;
    case 5:  n = 5; break;
    case 8:  n = 8; break;
    default: n = 0; break;
    }
    return n;
}

/* MEASURED B0:8A0A, 410 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_get_input_timing */
/* MS2131 0x5C70, tail 0x5E0B. The SDK's ms7200drv_hdmi_rx_get_input_timing, with the horizontal
 * fields from measure_into and the added htotal < hoffset test. False unless every
 * measurement is plausible. Interlaced counters hold one field: the frame has twice the
 * lines, plus or minus one, and format 39's 1250 is the one even total. */
bit hdmi_rx_get_input_timing(struct video_timing *p)
{
    bit ok = 0;

    if (hdmi_rx_controller_mdt_syncvalid()) {
        p->polarity = mdt_get_sync_polarity();
        p->vtotal   = (unsigned int)read32(MD_VTL);
        p->vactive  = (unsigned int)read32(MD_VAL);
        p->pixclk   = hdmi_rx_get_tmds_clk();
        measure_into(p);

        if (p->htotal < MDT_MIN || p->vtotal < MDT_MIN || p->hactive < MDT_MIN
            || p->vactive < MDT_MIN
            || p->htotal < p->hactive || p->htotal < p->hoffset
            || p->vtotal < p->vactive)
            return 0;

        if (!(p->polarity & 1)) {
            if (p->vtotal & 1) {
                if (p->vtotal == VTOTAL_1080I50)
                    p->vtotal = p->vtotal * 2;
                else
                    p->vtotal = p->vtotal * 2 - 1;
            } else {
                p->vtotal = p->vtotal * 2 + 1;
            }
        }

        p->vfreq = (unsigned int)(mdt_get_hfreq() * 100 / p->vtotal);  /* hundredths */

        if (!(p->polarity & 1)) {
            p->vfreq = p->vfreq * 2;
            p->vactive = p->vactive * 2;
        }

        if (p->vfreq < VFREQ_MIN)
            return 0;

        p->voffset    = (unsigned int)read32(MD_VTIMING3);
        p->vsyncwidth = (unsigned int)(read32(MD_VTIMING2) >> 16);
        p->voffset += p->vsyncwidth;
        ok = 1;
    }
    return ok;
}

/* MEASURED B0:9007, 22 B. MS2131 rx_reg32_bits.c:hdmi_rx_audio_output_enable */
/* MS2131 0xEC28. The SDK's ms7200drv_hdmi_rx_audio_output_enable: clears the output disables to
 * enable. Called by hdmi_rx_config with 1. */
void hdmi_rx_audio_output_enable(bit enable)
{
    reg_modify_bool32(AUD_SAO_CTRL, SAO_OUTPUT_DIS, !enable);
}

/* MEASURED B0:90F3, 283 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_audio_config */
/* MS2131 0x7749, tail 0x7857. The SDK's ms7200drv_hdmi_rx_audio_config without its clock mode
 * argument, a zero TMDS clock standing in for the free run mode. HDMI audio clock
 * regeneration: fs = f_TMDS * N / (128 * CTS), N from 0xE394 and CTS from 0xE390, 20 bits
 * each; the result is in 100 Hz. Without them, the SDK's free run: the N and CTS of 96 kHz
 * at the measured clock, or the SDK's bare fallback CTS when there is none. wide is the
 * SDK's b_dll_128fs, CTS > 2 * (N + N / 100). */
unsigned int hdmi_rx_audio_config(unsigned int tmds_clk)
{
    unsigned long acr_n;
    unsigned long acr_cts;
    unsigned int acr_rate;
    unsigned int rate;
    bit wide;

    acr_rate = 0;
    wide = 0;

    acr_cts = read32(PDEC_ACR_CTS) & ACR_FIELD;
    acr_n = read32(PDEC_ACR_N) & ACR_FIELD;

    if (acr_cts == 0 || acr_n == 0 || tmds_clk == 0) {
        acr_n = ACR_N_96K;
        acr_cts = (unsigned long)tmds_clk * 100 / 128 * acr_n / FS_96K;
        if (acr_cts == 0)
            acr_cts = ACR_CTS_FALLBACK;
        regClearBits(0xFC01, 0x10);
        audio_clk_div_config(AUDIO_RATE_FALLBACK, 1);
    } else {
        acr_rate = (unsigned int)((unsigned long)tmds_clk * 100 / 128 * acr_n / acr_cts);
        if ((acr_n / 100 + acr_n) * 2 < acr_cts)
            wide = 1;
        regModifyBool(EDID_GATE, 0x10, !wide);
        rate = (unsigned int)((unsigned long)acr_rate * 256 / 100);
        audio_clk_div_config(rate, wide);
    }
    return acr_rate;
}

/* MEASURED B0:923E, 37 B. MS2131 hdmi_rx_audio_fifo_reset.c:hdmi_rx_audio_fifo_reset */
/* MS2131 0xE59C. Hold the audio FIFO in reset, or release it; 0xFC3B bit 0 moves the other way. */
void hdmi_rx_audio_fifo_reset(bit hold)
{
    reg_modify_bool32(AUD_FIFO_CTRL, AFIF_INIT, hold);
    regModifyBool(0xFC3B, 0x01, !hold); /* SDK: REG_AUPLL_CFG_CTRL bit 0; same? unknown */
}

/* MEASURED B0:9554, 198 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_controller_hdcp_init */
/* MS2131 0x8901. The SDK's ms7200drv_hdmi_rx_controller_hdcp_init, its bksv_set and key_set in
 * one body: the five byte KSV, then forty seven byte device keys, byte reversed into the
 * window. The 0x89CD tail is the win_write call C51 lifts from the two sites. */
void hdmi_rx_controller_hdcp_init(unsigned char *ksv, unsigned char *keys)
{
    struct hdcp_word kw = { { 0, 0, 0 }, 0, { 0, 0, 0, 0 } };
    unsigned char i;

    kw.hi[0] = ksv[0];
    kw.lo[3] = ksv[1];
    kw.lo[2] = ksv[2];
    kw.lo[1] = ksv[3];
    kw.lo[0] = ksv[4];
    win_write(HDCP_BKSV1, sizeof(kw), (unsigned char *)&kw);

    for (i = 0; i < HDCP_KEYS; i++) {
        kw.hi[2] = keys[i * HDCP_KEY_BYTES];
        kw.hi[1] = keys[i * HDCP_KEY_BYTES + 1];
        kw.hi[0] = keys[i * HDCP_KEY_BYTES + 2];
        kw.lo[3] = keys[i * HDCP_KEY_BYTES + 3];
        kw.lo[2] = keys[i * HDCP_KEY_BYTES + 4];
        kw.lo[1] = keys[i * HDCP_KEY_BYTES + 5];
        kw.lo[0] = keys[i * HDCP_KEY_BYTES + 6];
        win_write(HDCP_KEY1, sizeof(kw), (unsigned char *)&kw);
    }
}

/* MEASURED B0:97F6, 75 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_edid_config */
/* MS2131 0xC8DC. The SDK's ms7200drv_hdmi_rx_edid_config: the EDID the receiver serves on DDC into
 * EDID_RAM with the window open. The SDK writes 256 bytes; this takes the extension count and
 * writes block 0 and ext extensions, at most four blocks, the length the SDK has commented
 * out. The SDK's gate is MISC_RX_PHY_SEL bit 7. */
void hdmi_rx_edid_config(unsigned char *buf, unsigned char ext)
{
    unsigned int len;

    len = (ext > EDID_MAX_EXT) ? EDID_RAM_SIZE : ((ext + 1) << EDID_BLOCK_SHIFT);
    regSetBits(EDID_GATE, EDID_GATE_OPEN);
    win_write(EDID_RAM, len, buf);
    regClearBits(EDID_GATE, EDID_GATE_OPEN);
}

/* MEASURED B0:9D2E, 148 B. MS2131 hdmi_rx_phy.c:_measure_into */
/* MS2131 0xA11B. 0xE198 holds h_active and h_blank, 0xE19C h_front and h_sync. */
void measure_into(struct video_timing *rec)
{
    unsigned long meas_a;
    unsigned long meas_b;
    unsigned int  meas_a_hi;
    unsigned int  meas_b_lo;

    meas_a = read32(MD_HTIMING1_LL);
    meas_b = read32(MD_HTIMING2_LL);
    meas_a_hi = (unsigned int)(meas_a >> 16);
    meas_b_lo = (unsigned int)(meas_b & 0xFFFFuL);
    rec->hactive = (unsigned int)meas_a;
    rec->htotal = meas_a_hi + rec->hactive;
    rec->hsyncwidth = (unsigned int)(meas_b >> 16);
    rec->hoffset = meas_a_hi - meas_b_lo;
}

/* MEASURED B0:9E07, 115 B. MS2131 hdmi_rx_phy.c:_hdmi_reg_read */
/* MS2131 0xA726. Reads PHY register reg: index, read command, poll HDMI_ISTS for the completion
 * code, acknowledge it, take the data on IREG_DONE. rk628_hdmirx.c's hdmirxphy_read, with
 * the completion poll it lacks. 0 when the port does not complete. */
unsigned int hdmi_reg_read(unsigned char reg)
{
    unsigned char st;
    unsigned int  n;
    unsigned int  v;

    st = 0;
    n  = 0;
    v  = 0;
    write32(IREG_INDEX, reg);
    write32(IREG_CMD, IREG_CMD_READ);
    while (st == 0 && n < IREG_TIMEOUT) {
        delay_units(1);
        n++;
        st = IREG_CODE(read32(HDMI_ISTS));
    }
    write32(HDMI_ICLR, IREG_ISTS_MASK);
    if (st == IREG_DONE)
        v = (unsigned int)read32(IREG_RDATA);
    return v;
}

/* MEASURED B0:9EF7, 83 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_controller_pixel_clk_config */
/* MS2131 0xBA3B. The step of ms7200_hdmirx_video_config (hdmirx_video_config, 0xD7BF) that is the
 * SDK's ms7200drv_hdmi_rx_controller_pixel_clk_config(u8_color_depth, ...): the colour depth
 * goes to PHY_SYSTEM_CONFIG[6:5], as rk628_hdmirxphy_set_clrdpt, not to the SDK's PI_RX_CTRL0
 * and MISC_CLK_CTRL0; rx_phy_default clears it back to 8 bit. SNPS_PHYG3_CTRL is raised
 * while it changes. */
/* MEASURED `v = 0` is the image's LCALL 0x396E at 0xBA40 (R6..R4 cleared before R7 is loaded);
 * without it 0xBA3B, 0x396C and 0x396E miss. */
void hdmi_rx_controller_pixel_clk_config(unsigned char color_depth)
{
    unsigned long v = 0;

    v = hdmi_reg_read(PHY_SYSTEM_CONFIG);
    if (((v & PHY_SYSCFG_COLOR_DEPTH) >> PHY_SYSCFG_COLOR_DEPTH_SHIFT) != color_depth) {
        write32(SNPS_PHYG3_CTRL, PHYG3_CTRL_REPROGRAM);
        spin2(1);
        hdmi_reg_update(PHY_SYSTEM_CONFIG, PHY_SYSCFG_COLOR_DEPTH,
                        color_depth * (1 << PHY_SYSCFG_COLOR_DEPTH_SHIFT));
        write32(SNPS_PHYG3_CTRL, PHYG3_CTRL_NORMAL);
    }
}

/* MEASURED B0:9FA6, 25 B. MS2131 hdmi_rx_phy.c:pdec_get_video_format */
/* MS2131 0xE8D4. The SDK's _drv_pdec_get_video_format: 1 4Kx2K, 2 3D, else 0. */
unsigned char pdec_get_video_format(void)
{
    unsigned char format;

    format = (read32(PDEC_VSI_PAYLOAD0) >> PDEC_VSI_VFMT_SHIFT) & PDEC_VSI_VFMT_MASK;
    switch (format) {
    case 1:  format = 1; break;
    case 2:  format = 2; break;
    default: format = 0; break;
    }
    return format;
}

/* MEASURED B0:9FE6, 16 B. MS2131 hdmi_rx_phy.c:hdmi_rx_video_fifo_reset */
/* MS2131 0xEDE5. The SDK's ms7200drv_hdmi_rx_video_fifo_reset: CEAVID_CONFIG bit 31. */
void hdmi_rx_video_fifo_reset(bit on)
{
    reg_modify_bool32(CEAVID_CONFIG, CEAVID_SWRESET, on);
}

/* MEASURED B0:9FF6, 376 B. MS2131 hdmi_rx_phy.c:_phy_read */
/* MS2131 0x5FB4. A PHY register read through the I2CM_PHYG3 port, as hdmi_reg_read, but one byte
 * lane at a time; 0x72B3 is the write half spelled the same way, which is what lets the two
 * share 0x3859, 0x38F3, 0x38A9 and 0x38E1. 0 when the port does not complete. */
unsigned int phy_read(unsigned char addr)
{
    unsigned char status = 0;
    unsigned int timeout = 0;
    unsigned int i = 0;
    unsigned long ev = 0;

    for (i = 0; i < IREG_WORD_BYTES; i++)
        PHY(IREG_INDEX + i) = (unsigned char)((unsigned long)addr >> (i * 8));

    i = 0;
    do {
        PHY(IREG_CMD + i) = (unsigned char)(IREG_CMD_READ >> (i * 8));
        i++;
    } while (i != IREG_WORD_BYTES);

    ev = 0;
    while (status == 0 && timeout < IREG_TIMEOUT) {
        delay_units(1);
        timeout++;
        i = 0;
        do {
            ev |= (unsigned long)PHY(HDMI_ISTS + i) << (i * 8);
            i++;
        } while (i != IREG_WORD_BYTES);
        status = IREG_CODE(ev);
    }

    for (i = 0; i < IREG_WORD_BYTES; i++)
        PHY(HDMI_ICLR + i) = (unsigned char)(IREG_ISTS_MASK >> (i * 8));

    ev = 0;
    if (status == IREG_DONE) {
        timeout = 0;
        do {
            ev |= (unsigned long)PHY(IREG_RDATA + timeout) << (timeout * 8);
            timeout++;
        } while (timeout != IREG_WORD_BYTES);
        i = (unsigned int)ev;
    }
    return i;
}

/* MEASURED B0:A19E, 256 B. MS2131 hdmi_rx_phy.c:_phy_reg_write */
/* MS2131 0x72B3. A PHY register write, as hdmi_reg_write, one byte lane at a time. */
void phy_reg_write(unsigned char addr, unsigned int val)
{
    unsigned char i = 0;
    unsigned char status = 0;
    unsigned int timeout = 0;
    unsigned long ev = 0;

    for (i = 0; i < IREG_WORD_BYTES; i++)
        PHY(IREG_INDEX + i) = (unsigned char)((unsigned long)addr >> (i * 8));

    for (i = 0; i < IREG_WORD_BYTES; i++)
        PHY(IREG_WDATA + i) = (unsigned char)((unsigned long)val >> (i * 8));

    i = 0;
    do {
        PHY(IREG_CMD + i) = (unsigned char)(IREG_CMD_WRITE >> (i * 8));
        i++;
    } while (i != IREG_WORD_BYTES);

    ev = 0;
    while (status == 0 && timeout < IREG_TIMEOUT) {
        delay_units(1);
        timeout++;
        i = 0;
        do {
            ev |= (unsigned long)PHY(HDMI_ISTS + i) << (i * 8);
            i++;
        } while (i != IREG_WORD_BYTES);
        status = IREG_CODE(ev);
    }

    for (i = 0; i < IREG_WORD_BYTES; i++)
        PHY(HDMI_ICLR + i) = (unsigned char)(IREG_ISTS_MASK >> (i * 8));
}

/* MEASURED B0:A519, 54 B. MS2131 hdmi_rx_phy.c:errdet_read_enable */
/* MS2131 0xD9CA. The SDK's _drv_errdet_read_enable, with HDMI20_CONTROL bit 12 always cleared where
 * the SDK sets bits 12:8 with the flag. */
void errdet_read_enable(bit f)
{
    reg_modify_bool32(SCDC_CONFIG, SCDC_ERRDET_EN, f);
    reg_modify_bool32(HDMI20_CONTROL, HDMI20_ERRDET_EN_MASK, f);
    reg_clear_bits32(HDMI20_CONTROL, HDMI20_ERRDET_CLR_MASK);
}

/* MEASURED B0:A556, 21 B. MS2131 hdmi_rx_phy.c:errdet_clr_swsel */
/* MS2131 0xEDD3. The SDK's _drv_errdet_clr_swsel. */
void errdet_clr_swsel(bit f)
{
    reg_modify_bool32(HDMI20_CONTROL, HDMI20_ERRDET_SWSEL, f);
}

/* MEASURED B0:A56B, 162 B. MS2131 hdmi_rx_phy.c:_errdet_counter */
/* MS2131 0x9C97. The SDK's _drv_errdet_counter: the three channels' character error counts from
 * SCDC_REGS1 and SCDC_REGS2. A count without its valid bit 15 is forced to 0xFFFF (the SDK:
 * 0x7FFF) and flagged, and the result is 1 where the SDK returns false for three flags. */
bit errdet_counter(unsigned int *out)
{
    unsigned char bad;
    unsigned long raw;
    unsigned char i;

    bad = 0;
    out[0] = (unsigned int)(read32(SCDC_REGS1) >> 16);
    raw = read32(SCDC_REGS2);
    out[1] = (unsigned int)raw;
    out[2] = (unsigned int)(raw >> 16);
    for (i = 0; i < TMDS_CHANNELS; i++) {
        bad <<= 1;
        if (out[i] >> ERRCNT_VALID_SHIFT) {
            out[i] &= ERRCNT_COUNT;
        } else {
            out[i] = ERRCNT_INVALID;
            bad |= 1;
        }
    }
    return 1;
}

/* MEASURED B0:A61A, 116 B. MS2131 lane_error_probe.c:_errdet_wrong_status */
/* The MS7200 SDK's ms7200drv_errdet_wrong_status: 1 when any channel's character error count
 * is at least error_val. The SDK clears the counters every time; this only when a count is
 * nonzero. errdet_counter returns 1 on every path, so the !ok return is dead. Callers:
 * phy_mode_step (0xBAC0), which steps PHY_MODE on 1, and clock_settle_wait (0xD3CA). */
bit errdet_wrong_status(unsigned int error_val)
{
    unsigned char i;
    unsigned char ok;
    unsigned int counts[TMDS_CHANNELS];

    ok = errdet_counter(counts);
    if (counts[0] > 0 || counts[1] > 0 || counts[2] > 0)
        errdet_clr();
    if (!ok)
        return 0;
    for (i = 0; i < TMDS_CHANNELS; i++)
        if (counts[i] >= error_val)
            return 1;
    return 0;
}

/* MEASURED B0:A6E5, 168 B. MS2131 rx_mode_search.c:_mode_search */
/* ---- MS2131 0x9A8C. Tries the three equaliser presets in turn from start and returns the first
 * whose link runs clean for SETTLE_TRIES polls; preset 1 gets one retry. With swap_en and a
 * start of 1, presets 0 and 2 trade places; what for is unknown. A clock change is passed
 * straight back; when none settles preset 0, phy_eq_default, goes back in unless it was the
 * last tried. Callers: rx_bringup (0x9903) and phy_mode_step (0xBAEB), hdmi_rx_phy.c. */
unsigned char mode_search(unsigned char start, bit swap_en, unsigned int rate)
{
    unsigned char idx;
    unsigned char mode;
    unsigned char swap;
    unsigned char retried;
    unsigned char r;

    swap = 0;
    retried = 0;
    if (swap_en && start == 1)
        swap = 1;

    idx = start;
    while (idx < start + EQ_PRESETS) {
        mode = idx % EQ_PRESETS;
        if (swap == 1) {
            if (mode == 2)
                mode = 0;
            else if (mode == 0)
                mode = 2;
        }
        phy_eq_preset_apply(mode, rate);
        r = clock_settle_wait(SETTLE_TRIES);
        if (r & SETTLE_CLK_CHANGE)
            return SETTLE_CLK_CHANGE;
        if (r == 0)
            return mode;
        if (mode == 1 && retried == 0) {
            retried = 1;
            idx--;
        }
        idx++;
    }
    if (mode != 0)
        phy_eq_default();
    return MODE_SEARCH_NONE;
}

/* MEASURED B0:A7BC, 30 B. MS2131 hdmi_rx_hpd.c:hdmi_rx_controller_hpd_set */
/* The MS7200 SDK's ms7200drv_hdmi_rx_controller_hpd_set: the EDID side first, where the SDK
 * releases the EDID reset (MISC_RST_CTRL1 bit 2), here 0xF063 bit 3 of the DDC/EDID slave
 * block (regmap.md 0xF060-0xF065, bit unknown); then HDMI_SETUP_CTRL bit 0, HOT_PLUG_DETECT
 * in both dwc-hdmirx headers.
 * edid_task (hdmi_input.c) drops it while a new EDID goes in and raises it after. */
void hdmi_rx_controller_hpd_set(bit ready)
{
    regModifyBool(0xF063, 0x08, ready);
    reg_modify_bool32(HDMI_SETUP_CTRL, HOT_PLUG_DETECT, ready);
}

/* MEASURED B0:A7F6, 10 B. MS2131 hdmi_rx_phy.c:hdmi_rx_controller_hdcp_get_status */
/* MS2131 0xEED7. The SDK's ms7200drv_hdmi_rx_controller_hdcp_get_status: HDCP_STS bit 9,
 * HDCP_ENC_STATE (rk628; aml ENCRYPTED_STATUS). */
unsigned char hdmi_rx_controller_hdcp_get_status(void)
{
    return (unsigned char)((read32(HDCP_STS) >> HDCP_STS_ENC_SHIFT) & 1);
}

/* MEASURED B0:A872, 7 B. MS2131 rx_status_sample.c:pdec_asp_err_get */
/* MS2131 0xF095. The audio sub packet error word. Its one caller, input_state_task (0x1D2E),
 * compares it against 0x80; what it counts beyond the DWC register name is unknown. */
unsigned long pdec_asp_err_get(void)
{
    return read32(PDEC_ASP_ERR);
}

/* MEASURED B0:A90E, 46 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_get_mdt_interrupt_status */
/* MS2131 0xDAA7. The SDK's ms7200drv_hdmi_rx_get_mdt_interrupt_status. */
unsigned int hdmi_rx_get_mdt_interrupt_status(unsigned int mask)
{
    unsigned int st;

    st = (unsigned int)(read32(MD_ISTS) & MDT_VALID_ISTS);
    if (st & mask)
        write32(MD_ICLR, st & mask);
    return st & mask;
}

/* MEASURED B0:835F, 21 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_controller_reset */
/* MS2131 0xEC3E. The SDK's ms7200drv_hdmi_rx_controller_reset: the module mask to SW_RST. */
void hdmi_rx_controller_reset(unsigned long module)
{
    write32(SW_RST, module);
}

/* MEASURED B0:A9DA, 11 B. MS2131 gcp_avmute_sharpness.c:hdmi_rx_controller_get_gcp_avmute */
/* MS2131 0xEE8D. PDEC_GCP_AVMUTE bit 1, the GCP's AV mute: the MS7200 SDK's
 * ms7200drv_hdmi_rx_controller_get_gcp_avmute. The caller branches on the carry. */
bit hdmi_rx_controller_get_gcp_avmute(void)
{
    return (bit)(read32(PDEC_GCP_AVMUTE) & GCP_AVMUTE);
}

/* MEASURED B0:AADB, 55 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_hdmi_interrupt_get_status */
/* MS2131 0xD747. The SDK's ms7200drv_hdmi_rx_controller_hdmi_interrupt_get_status. */
unsigned long hdmi_rx_hdmi_interrupt_get_status(unsigned long mask)
{
    unsigned long status = read32(HDMI_ISTS);

    if (status & mask)
        write32(HDMI_ICLR, status & mask);
    return status & mask;
}

/* MEASURED B0:869C, 34 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_hdmi_interrupt_get_status_ext */
/* MS2131 0xEA6E, as hdmi_rx_pdec_interrupt_get_status_ext. */
unsigned long hdmi_rx_hdmi_interrupt_get_status_ext(unsigned long mask)
{
    unsigned long status = read32(HDMI_ISTS);

    return status & mask;
}

/* MEASURED B0:8608, 148 B. MS2131 hdmi_rx_phy.c:_rx_bringup */
/* MS2131 0x987B. Brings the PHY up for a TMDS clock of freq: PHY_EQCTRL1 by rate, the default
 * preset, up to ten polls for the source's HDCP Aksv, the training, then the preset search,
 * from preset 1 when the training saw errors. The preset goes to PHY_MODE. Returns the
 * training's high byte and the search's result. One caller, pixclk_monitor (hdmi_input.c). */
unsigned int rx_bringup(unsigned int freq)
{
    unsigned int n;
    unsigned char m;

    phy_eqctrl1_write(freq > TMDS_CLK_10KHZ(RX_BRINGUP_HI_MHZ));
    phy_eq_default();
    n = 0;
    while (n++ < RX_BRINGUP_AKSV_POLLS) {
        if (hdmi_rx_hdmi_interrupt_get_status_ext(CLK_CHANGE_ISTS)) return SETTLE_CLK_CHANGE;
        if (hdmi_rx_hdmi_interrupt_get_status_ext(AKSV_RCV_ISTS)) break;
        spin2(1);
    }
    n = phy_eq_train(freq);
    m = n;
    if (!(m & SETTLE_CLK_CHANGE))
        m = mode_search(m != 0, 1, freq);
    write32(PHY_MODE, m & PHY_MODE_MASK);
    return (n & EQ_ERR_HI_MASK) | m;
}

/* MEASURED B0:8334, 43 B. MS2131 rx_phy_default.c:rx_phy_default */
/* The tail of the PHY bring up (clock_rate_apply, hdmi_rx_phy.c) run on its own, with the
 * colour depth back to 8 bit. One caller, pixclk_monitor (0x7028, hdmi_input.c), when the
 * pixel clock falls below 500 after being above it. The caller discards the char result. */
char rx_phy_default(void)
{
    hdmi_reg_update(PHY_SYSTEM_CONFIG, PHY_SYSCFG_COLOR_DEPTH, 0);
    write32(SNPS_PHYG3_CTRL, PHYG3_CTRL_REPROGRAM);
    write32(SNPS_PHYG3_CTRL, PHYG3_CTRL_NORMAL);
    phy_eq_default();
    write32(PHY_MODE, 0);
    return 0;
}

/* MEASURED B0:A696, 79 B. MS2131 hdmi_rx_phy.c:_phy_mode_step */
/* MS2131 0xBAA4. While the link shows character errors, steps to the next preset and searches from
 * it; returns 0x0300 | the search's result then, else the running preset. hdmi_input.c reads
 * 0x0100 as PHY_MODE_STEPPED. */
unsigned int phy_mode_step(unsigned int rate)
{
    unsigned char mode;

    mode = read32(PHY_MODE) & ~PHY_MODE_HI_MASK;
    if (!errdet_wrong_status(1))
        return mode;

    mode = (mode == 1) ? 0 : mode + 1;

    mode = mode_search(mode, 0, rate);
    write32(PHY_MODE, mode & PHY_MODE_MASK);
    return PHY_MODE_STEP_RET | mode;
}

/* MEASURED B0:A807, 41 B. MS2131 hdmi_rx_phy.c:mdt_get_sync_polarity */
/* MS2131 0xDE6F. The SDK's _drv_mdt_get_sync_polarity: HDMI_STS bits 9:8 into bits 2:1, MD_STS bit
 * 3, ILACE, inverted into bit 0, e_RxMdtPol's progressive bit. */
unsigned char mdt_get_sync_polarity(void)
{
    unsigned char temp;

    temp = (unsigned char)((read32(HDMI_STS) >> HDMI_STS_POL_SHIFT) & HDMI_STS_POL_MASK);
    return (unsigned char)(((~read32(MD_STS) >> MD_STS_ILACE_SHIFT) & 1) | temp);
}

/* MEASURED B0:A830, 64 B. MS2131 hdmi_rx_phy.c:hdmi_rx_get_tmds_clk */
/* MS2131 0xCE19. The SDK's ms7200drv_hdmi_rx_get_tmds_clk: bit 17 of HDMI_CKM_RESULT is the stable
 * flag, and the low 16 bits scale by 2400/4095 to 10 kHz units. aml names them CLOCK_IN_RANGE
 * and CLKRATE. */
unsigned int hdmi_rx_get_tmds_clk(void)
{
    unsigned long v;
    unsigned char valid;

    v = read32(HDMI_CKM_RESULT);
    valid = (unsigned char)((v >> HDMI_CKM_VALID_SHIFT) & 1);
    if (valid) {
        v &= HDMI_CKM_RATE_MASK;
        return (unsigned int)(v * HDMI_CKM_REF_10KHZ / HDMI_CKM_DIV);
    }
    return 0;
}

/* MEASURED B0:A887, 25 B. MS2131 hdmi_rx_phy.c:hdmi_rx_controller_mdt_syncvalid */
/* MS2131 0xE9AB. The SDK's ms7200drv_hdmi_rx_controller_mdt_syncvalid: all five MD_STS bits of
 * 0x1107, not any. */
bit hdmi_rx_controller_mdt_syncvalid(void)
{
    return (read32(MD_STS) & MD_STS_SYNC_VALID) == MD_STS_SYNC_VALID;
}

/* MEASURED B0:A8AD, 58 B. MS2131 hdmi_rx_phy.c:pdec_get_colorimetry */
/* MS2131 0xD45F. The AVI InfoFrame's C, or EC + 3 when C is 3: the SDK's _drv_pdec_get_colorimetry
 * reads the same fields and maps them to its own enum. */
unsigned char pdec_get_colorimetry(void)
{
    unsigned long pb;
    unsigned char c;

    pb = read32(PDEC_AVI_PB);
    c = (unsigned char)((pb >> PDEC_AVI_C_SHIFT) & PDEC_AVI_C_MASK);
    switch (c) {
    case 1:
        c = 1;
        break;
    case 2:
        c = 2;
        break;
    case PDEC_AVI_C_EXT:
        c = (unsigned char)((pb >> PDEC_AVI_EC_SHIFT) & PDEC_AVI_EC_MASK) + PDEC_AVI_C_EXT;
        break;
    default:
        c = 0;
        break;
    }
    return c;
}

/* MEASURED B0:A8E7, 29 B. MS2131 mdt_get_hfreq.c:mdt_get_hfreq */
/* MS2131 0xE40C. The MS7200 SDK's _drv_mdt_get_hfreq: the line rate in Hz, MD_HT0[31:16] being the
 * line period in MDT_HT_CLK ticks (PRIOR-ART 4.1), 0 while no period is measured. The one
 * caller, hdmi_rx_get_input_timing (hdmi_rx_phy.c), derives vfreq from it. */
unsigned long mdt_get_hfreq(void)
{
    unsigned int n = (unsigned int)(read32(MD_HT0) >> 16);

    return n ? MDT_HT_CLK / n : 0UL;
}

/* MEASURED B0:A95A, 20 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_get_mdt_interrupt_status_ext */
/* MS2131 0xE876. The SDK's ms7200drv_hdmi_rx_get_mdt_interrupt_status_ext. */
unsigned int hdmi_rx_get_mdt_interrupt_status_ext(unsigned int mask)
{
    return (unsigned int)(read32(MD_ISTS) & MDT_VALID_ISTS & mask);
}

/* MEASURED B0:A96E, 12 B. MS2131 hdmi_rx_phy.c:hdmi_rx_controller_dvidet */
/* MS2131 0xEE2C. The SDK's ms7200drv_hdmi_rx_controller_dvidet: PDEC_STS bit 28, DVI_DET (rk628;
 * aml DVIDET). */
bit hdmi_rx_controller_dvidet(void)
{
    return (read32(PDEC_STS) >> PDEC_STS_DVIDET_SHIFT) & 1;
}

/* MEASURED B0:A984, 21 B. MS2131 hdmi_status_get_color_depth.c:hdmi_status_get_color_depth */
/* MS2131 0xEA38. The MS7200 SDK's _drv_hdmi_status_get_color_depth: the current deep colour mode as
 * the SDK's HDMI_COLOR_DEPTH_E, 0 for 8 bits per component up to 3 for 16, and 0 for a
 * mode below 24 bit. One caller, hdmi_rx_controller_get_input_config. */
unsigned char hdmi_status_get_color_depth(void)
{
    unsigned char v;

    v = (unsigned char)(read32(HDMI_STS) >> DCM_CURRENT_MODE_SHIFT);
    return v - ((v >= DCM_MODE_24BIT) ? DCM_MODE_24BIT : v);
}

/* MEASURED B0:A999, 28 B. MS2131 hdmi_rx_phy.c:avi_it_content */
/* MS2131 0xE6E1. The AVI InfoFrame's IT content: 0 unless ITC (PB3 bit 7, PDEC_AVI_PB bit 23) is
 * set, else CN1:CN0 (PB5 bits 5:4, PDEC_AVI_HB[29:28]) plus one. Not in the MS7200 SDK. */
unsigned char avi_it_content(void)
{
    if (read32(PDEC_AVI_PB) & PDEC_AVI_ITC_BIT)
        return (unsigned char)(((read32(PDEC_AVI_HB) >> PDEC_AVI_CN_SHIFT) & PDEC_AVI_CN_MASK) + 1);
    return 0;
}

/* MEASURED B0:A9B5, 7 B. MS2131 hdmi_rx_status_regs.c:pdec_get_vic */
/* ---------------------------------------------------------------- MS2131 0xEE3D, 17 bytes
 * The MS7200 SDK's _drv_pdec_get_vic: the VIC from PB4 of the received AVI InfoFrame
 * (work/analysis/90). The one caller, hdmi_rx_controller_get_input_config (0x6169), stores
 * it in struct hdmi_info's vic. */
unsigned char pdec_get_vic(void)
{
    return (unsigned char)(read32(PDEC_AVI_PB) >> 24) & 0x7F;
}

/* MEASURED B0:A9C4, 7 B. MS2131 hdmi_rx_phy.c:pdec_get_clk_rpt */
/* MS2131 0xEF45. The SDK's _drv_pdec_get_clk_rpt: the AVI InfoFrame's PR, pixel repetition. */
unsigned char pdec_get_clk_rpt(void)
{
    return (read32(PDEC_AVI_HB) >> 24) & PDEC_AVI_PR_MASK;
}

/* MEASURED B0:A9CB, 8 B. MS2131 video_status.c:pdec_get_scan_info */
/* ---- MS2131 0xEFC4. The MS7200 SDK's _drv_pdec_get_scan_info: the received AVI InfoFrame's scan
 * information, for hdmi_rx_controller_get_input_config. */
unsigned char pdec_get_scan_info(void)
{
    return read32(PDEC_AVI_PB) & AVI_PB1_S;
}

/* MEASURED B0:A9E5, 17 B. MS2131 hdmi_rx_phy.c:pdec_get_aspect_ratio */
/* MS2131 0xEF52. The SDK's _drv_pdec_get_aspect_ratio: the AVI InfoFrame's M, picture aspect. */
unsigned char pdec_get_aspect_ratio(void)
{
    return (read32(PDEC_AVI_PB) >> PDEC_AVI_M_SHIFT) & PDEC_AVI_M_MASK;
}

/* MEASURED B0:A9F6, 17 B. MS2131 hdmi_rx_phy.c:pdec_get_color_space */
/* MS2131 0xEF5F. The SDK's _drv_pdec_get_color_space: the AVI InfoFrame's Y, RGB or YCbCr. */
unsigned char pdec_get_color_space(void)
{
    return (read32(PDEC_AVI_PB) >> PDEC_AVI_Y_SHIFT) & PDEC_AVI_Y_MASK;
}

/* MEASURED B0:AA07, 61 B. MS2131 pdec_get_4Kx2K_vic.c:_pdec_get_audio_sample_packet */
/* MS2131 0xD617. The SDK's _drv_pdec_get_audio_sample_packet_infomation, line for line: fills the
 * SDK's AUDIO_SAMPLE_PACKET_T, mode at +0 left. Its one caller,
 * hdmi_rx_controller_get_input_config (hdmi_rx_phy.c), takes bits and channels as its audio
 * fallbacks. */
void pdec_get_audio_sample_packet(unsigned char *packet)
{
    unsigned char v;

    packet[1] = XBYTE[REG_MISC_C_BYTE3] & 0x0f;     /* rate */
    v = XBYTE[REG_MISC_C_BYTE4] & 0x0f;
    if (v == CS_WORD_20_OF_24 || v == CS_WORD_20_OF_20)
        packet[2] = HDMI_AUD_LENGTH_20BITS;
    else if (v == CS_WORD_24_OF_24)
        packet[2] = HDMI_AUD_LENGTH_24BITS;
    else
        packet[2] = HDMI_AUD_LENGTH_16BITS;
    packet[3] = XBYTE[REG_MISC_C_BYTE2] & 0x0f;     /* channels */
}

/* MEASURED B0:AA44, 53 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_pdec_interrupt_get_status */
/* MS2131 0xDADD. The SDK's ms7200drv_hdmi_rx_controller_pdec_interrupt_get_status: read, clear
 * what is set under the mask, return it. First of the three with a PDEC, HDMI or AFIFO
 * clear: 0x37AD, the MOV DPTR,#mask prefix of 0x37B0, goes to the earliest of them in the
 * file. */
unsigned long hdmi_rx_pdec_interrupt_get_status(unsigned long mask)
{
    unsigned long status = read32(PDEC_ISTS);

    if (status & mask)
        write32(PDEC_ICLR, status & mask);
    return status & mask;
}

/* MEASURED B0:AA82, 19 B. MS2131 hdmi_rx_phy.c:_hdmi_rx_pdec_interrupt_get_status_ext */
/* MS2131 0xEA53. The SDK's ms7200drv_hdmi_rx_controller_pdec_interrupt_get_status_ext. */
/* MEASURED the named local is load bearing here and in the HDMI and AFIFO _ext forms:
 * `return read32(0xEF80) & mask;` builds 21 bytes against 27; it is what makes 0x37B0 stream
 * the parameter and the local through one DPTR. */
unsigned long hdmi_rx_pdec_interrupt_get_status_ext(unsigned long mask)
{
    unsigned long cur = read32(PDEC_ISTS);

    return cur & mask;
}

/* MEASURED B0:AAA8, 51 B. MS2131 hdmi_rx_phy.c:_audio_fifo_interrupt_get_status */
/* MS2131 0xD783. The SDK's ms7200drv_hdmi_rx_controller_audio_fifo_interrupt_get_status. */
unsigned long audio_fifo_interrupt_get_status(unsigned long mask)
{
    unsigned long pending;

    pending = read32(AFIFO_ISTS);
    if (pending & mask)
        write32(AFIFO_ICLR, pending & mask);
    return pending & mask;
}

/* MEASURED B0:AB12, 17 B. MS2131 hdmi_rx_phy.c:_audio_fifo_interrupt_get_status_ext */
/* MS2131 0xEA89, as hdmi_rx_pdec_interrupt_get_status_ext. */
unsigned long audio_fifo_interrupt_get_status_ext(unsigned long mask)
{
    unsigned long status = read32(AFIFO_ISTS);

    return status & mask;
}

/* MEASURED B0:AB56, 287 B. MS2131 hdmi_rx_phy.c:_audio_clk_div_config, edited: S clears
 * 0xFC07 bit 5 after the 0xFC05 select (B0:AC45; note 97 s7, s12); the copied text
 * misses there, MOV DPTR,#0FC0FH against the image's MOV R5,#20H */
/* MS2131 0x73DB. Programs the 0xFC00..0xFC10 audio clock generator from rate (256*fs MCLK in
 * 10 kHz units, e.g. 1228 for 48 kHz via acr_rate * 256 / 100, or AUDIO_RATE_FALLBACK = 4800
 * for 48.00 MHz without ACR; note 96, note 97 s12). Rates outside 400..34000 are ignored.
 * base_words = (200000 / rate) truncated to uint8 (wraps for 400..781), quantized down to
 * 0x80/0x40/0x20 with 0xFC05 = 6/5/4 so pkt_size / 2^(FC05+1) stays 2 (half_rate=1) or 4
 * (half_rate=0); 0xFC08 receives the low byte (unsigned char)pkt_size. Not in the MS7200 SDK. */
void audio_clk_div_config(unsigned int rate, bit half_rate)
{
    unsigned char base_words;
    unsigned char fifo_sel;
    unsigned int  pkt_size;
    unsigned char burst_sel;

    if (rate < AUD_CLK_MIN_RATE || rate > AUD_CLK_MAX_RATE)
        return;

    base_words = AUD_CLK_NUM / rate;    /* 8-bit truncation; wraps for 400..781 (note 96) */
    if (base_words >= AUD_CLK_DIV_HI) {
        base_words = AUD_CLK_DIV_HI;
        fifo_sel = AUD_FIFO_SEL_HI;     /* post-divider exponent select -> 0xFC05 */
    } else if (base_words >= AUD_CLK_DIV_MID) {
        base_words = AUD_CLK_DIV_MID;
        fifo_sel = AUD_FIFO_SEL_MID;
    } else {
        base_words = AUD_CLK_DIV_LO;
        fifo_sel = AUD_FIFO_SEL_LO;
    }

    pkt_size = base_words * 2 * (half_rate ? 1 : 2);
    switch (pkt_size) {                 /* 0x200 (base_words=0x80, half_rate=0) hits default: burst_sel uninit */
    case AUD_PKT_256: burst_sel = AUD_BURST_SEL_256; break;
    case AUD_PKT_128: burst_sel = AUD_BURST_SEL_128; break;
    case AUD_PKT_64:  burst_sel = AUD_BURST_SEL_64; break;
    default: break;
    }

    regClearBits(0xfc01, 0x40);         /* note 96: reset 0x44 -> clear bit 6 */
    regSetBits(0xfc00, 0x07);           /* park 0xFC00[2:0] = 7 while reprogramming */
    regClearBits(0xf063, 0x04);         /* hold audio clock block bit 2 (note 96) */
    regClearBits(0xfc01, 0x02);         /* clear run/enable bit 1 during update */
    XBYTE[0xfc08] = (unsigned char)pkt_size;
    regModify(0xfc00, AUD_BURST_MASK, burst_sel << AUD_BURST_SHIFT);
    XBYTE[0xfc03] = 0x20;               /* reset 0x24 -> clear bit 2, keep bit 5 (note 96) */
    XBYTE[0xfc05] = fifo_sel;
    regClearBits(0xfc07, 0x20);         /* S delta: clear 0xFC07 bit 5 (note 97 s7, s12) */
    XBYTE[0xfc0f] = 0;
    regClearBits(0xfc00, 0x07);         /* release 0xFC00[2:0] */
    delay_units(AUD_CLK_SETTLE);
    regSetBits(0xf063, 0x14);           /* release 0xF063 bits 4 and 2 (note 96) */
    regSetBits(0xfc01, 0x02);           /* enable updated clock config */
    XBYTE[0xfc10] = 1;                  /* update/apply strobe (note 96) */
}

/* MEASURED B0:AC7C, 15 B. MS2131 hdmi_rx_phy.c:ceavid_bit1_apply */
/* MS2131 0xEDF7. CEAVID_CONFIG bit 1, which no MS7200 SDK function writes; what it does is not
 * established. */
void ceavid_bit1_apply(bit on)
{
    reg_modify_bool32(CEAVID_CONFIG, 2UL, on);
}

/* REMOVED BY THE LINKER: ms7200drv_hdmi_rx_controller_hpd_get (SDK line 1088). Returns
 * current RX HPD output state (HDMI_SETUP_CTRL bit 0); only hdmirx_hpd_config calls it. */
/* GUESS this removed body and placement; a removed body can leave a block live code calls. */
bit hdmi_rx_controller_hpd_get(void)
{
    return (read32(HDMI_SETUP_CTRL) & 1UL) != 0;
}

/* REMOVED BY THE LINKER: MS7200 SDK hdmi_rx_controller_hdcp_key_set and 5 verbatim MS2131
 * hdmi_rx_phy.c bodies below; REMOVEUNUSED deletes their ?PR? segments after LX51 code
 * packing. */

/* REMOVED BY THE LINKER: MS7200 SDK ms7200drv_hdmi_rx_controller_hdcp_key_set
 * (sdk_v1.1.2/hdmi_rx/ms7200_drv_hdmi_rx.c:1124-1136). Loads 40 x 56-bit (7-byte) HDCP 1.x
 * receiver device private keys into the HDCP_KEY1 (0xE0D8..0xE0DF) write-only key port:
 * bytes [0..2] into HDCP_KEY1[23:0], bytes [3..6] into HDCP_KEY1+4[31:0]. */
void hdmi_rx_controller_hdcp_key_set(unsigned char *u8RxKey)
{
    unsigned char i;
    unsigned int u16KeyNum;

    for (i = 0; i < HDCP_KEYS; i++) {
        u16KeyNum = HDCP_KEY_BYTES * i;
        write32(HDCP_KEY1, ((unsigned long)u8RxKey[u16KeyNum + 0] << 16)
            | ((unsigned long)u8RxKey[u16KeyNum + 1] << 8)
            | (unsigned long)u8RxKey[u16KeyNum + 2]);
        write32(HDCP_KEY1 + 4, ((unsigned long)u8RxKey[u16KeyNum + 3] << 24)
            | ((unsigned long)u8RxKey[u16KeyNum + 4] << 16)
            | ((unsigned long)u8RxKey[u16KeyNum + 5] << 8)
            | (unsigned long)u8RxKey[u16KeyNum + 6]);
    }
}

/* REMOVED BY THE LINKER: copied from src/ms2131/hdmi_rx_phy.c:md_sts_bit8 */
bit md_sts_bit8(void)
{
    return (read32(MD_STS) & 0x0100UL) != 0;
}

/* REMOVED BY THE LINKER: copied from src/ms2131/hdmi_rx_phy.c:errdet_clr_bit */
void errdet_clr_bit(bit f)
{
    reg_modify_bool32(HDMI20_CONTROL, HDMI20_ERRDET_CLR, f);
}

/* REMOVED BY THE LINKER: copied from src/ms2131/hdmi_rx_phy.c:evt_word_read */
unsigned long evt_word_read(unsigned char which)
{
    unsigned int reg;

    switch (which) {
    case 0: reg = PDEC_ISTS; break;
    case 1: reg = MD_ISTS; break;
    case 2: reg = HDMI_ISTS; break;
    default: reg = AFIFO_ISTS; break;
    }
    return read32(reg);
}

/* REMOVED BY THE LINKER: copied from src/ms2131/hdmi_rx_phy.c:input_timing_program */
void input_timing_program(struct video_timing *timing)
{
    /* CTA-861 1920x1080p (VIC 16) as the defaults, all overwritten from timing */
    unsigned char mode = 7;
    unsigned int h_active = 1920;
    unsigned int h_blank = 280;
    unsigned int h_sync = 44;
    unsigned int h_front = 88;
    unsigned int v_active = 1080;
    unsigned int v_blank = 45;
    unsigned int v_sync = 5;
    unsigned int v_front = 4;
    unsigned int v_total = 1125;
    bit field = 0;
    unsigned char shift = 0;
    unsigned int word;

    if (!(timing->polarity & 1)) {
        field = 1;
        if (timing->vtotal == VTOTAL_1080I50 * 2)
            field = 0;
        shift = 1;
    }
    mode = timing->polarity;
    h_active = timing->hactive;
    word = timing->htotal - timing->hactive;
    h_blank = word;
    h_sync = timing->hsyncwidth;
    h_front = word - timing->hoffset;
    v_active = timing->vactive >> shift;
    v_blank = (timing->vtotal - timing->vactive) >> shift;
    v_sync = timing->vsyncwidth;
    v_front = ((timing->vtotal - timing->vactive) >> shift) - timing->voffset;
    reg_modify_bool32(CEAVID_CONFIG, CEAVID_INTERLACE, (mode & SYNC_PROGRESSIVE) ? 0 : 1);
    reg_modify_bool32(CEAVID_CONFIG, CEAVID_VSYNC_POL, (mode & SYNC_VPOS) ? 1 : 0);
    reg_modify_bool32(CEAVID_CONFIG, CEAVID_HSYNC_POL, (mode & SYNC_HPOS) ? 1 : 0);
    reg_modify_bool32(CEAVID_CONFIG, CEAVID_ODD_FIELD, field);
    write32(CEAVID_HCONFIG_LO, ((unsigned long)h_blank << 16) + h_active);
    write32(CEAVID_HCONFIG_HI, ((unsigned long)h_front << 16) + h_sync);
    write32(CEAVID_VCONFIG_LO, ((unsigned long)v_blank << 16) + v_active);
    write32(CEAVID_VCONFIG_HI, ((unsigned long)v_front << 16) + v_sync);
}

/* REMOVED BY THE LINKER: copied from src/ms2131/hdmi_rx_phy.c:avi_pb_nonzero */
bit avi_pb_nonzero(void)
{
    unsigned long v;

    v = read32(PDEC_AVI_PB);
    if (v == 0)
        return 0;
    return 1;
}
