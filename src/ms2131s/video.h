/* MS2131S firmware (b31s / z6 MS2131S_ZNXC006), matching reconstruction: HDMI RX/TX,
 * video timing, EDID, and PHY types (origin.tsv: edited from src/ms2131/video.h).
 *
 * Shared declarations across Bank 0 (ms7200.c, ms7200_drv_hdmi_rx.c, hdmi_tx_ddc.c),
 * Bank 1 (hdmi_input.c, hdmi_rx_eq.c, pixel_clock_pll.c, video_mode_table.c,
 * video_out_timing.c, ram_1e8c.c, new_b1ab12.c), and z6 COMMON (osd_logo.c):
 *   - struct video_timing (VIDEOTIMING_T), struct hdmi_info (HDMI_CONFIG_T + CTA-861
 *     avi_q_yq/avi_it_content), and MS7200/MS7210 SDK colour/audio/IRQ enums
 *     (work/analysis/90-the-colour-path-between-two-builds.md)
 *   - struct edid_info (parsed loop-out sink capabilities, work/analysis/edid.md)
 *   - struct in_mode (input_colour_format_apply staging descriptor)
 *   - Synopsys DWC HDMI RX PHY Gen3 I2CM indirect register numbers and SNPS_PHYG3_CTRL
 *     values (references/vendor-src/dwc-hdmirx/khadas_hdmi_rx_reg.h, rk628_hdmirx.c)
 *
 * S delta vs src/ms2131/video.h: fracpll_enable(inst, on) takes the fractional PLL
 * instance (0..5, base 0xD100 + 0x40 * inst, work/analysis/97-the-s-parts-first-map.md).
 * Inline 0xXXXX address annotations on externs below are carried from src/ms2131/video.h;
 * see src/ms2131s/manifest.tsv and manifest-z6.tsv for banked b31s/z6 addresses.
 */
#ifndef VIDEO_H
#define VIDEO_H

/* The MS7200 SDK's VIDEOTIMING_T (ms7200_typedef.h), 0x15 bytes: hdmirx_input_timing_get
 * fills it from the receiver and mode_lookup from video_mode_table.c. timing_differs compares
 * every field but +0x09 and +0x0B. input_timing_program (hdmi_rx_phy.c) writes it to
 * CEAVID_HCONFIG_LO h_blank:h_active, CEAVID_HCONFIG_HI h_front:h_sync, CEAVID_VCONFIG_LO
 * v_blank:v_active and CEAVID_VCONFIG_HI v_front:v_sync, where h_front = h_blank - hoffset
 * and v_front = v_blank - voffset. */
struct video_timing {
    unsigned char polarity;    /* 0x00, SYNC_* */
    unsigned int  htotal;      /* 0x01 */
    unsigned int  vtotal;      /* 0x03 */
    unsigned int  hactive;     /* 0x05 */
    unsigned int  vactive;     /* 0x07 */
    unsigned int  pixclk;      /* 0x09, 10 kHz */
    unsigned int  vfreq;       /* 0x0B, hundredths of a hertz */
    unsigned int  hoffset;     /* 0x0D, h sync + h back porch */
    unsigned int  voffset;     /* 0x0F, v sync + v back porch */
    unsigned int  hsyncwidth;  /* 0x11 */
    unsigned int  vsyncwidth;  /* 0x13 */
};

/* video_timing.polarity, the SDK's SYNCPOLARITY_E: set for progressive and positive syncs */
#define SYNC_PROGRESSIVE            0x01
#define SYNC_HPOS                   0x02
#define SYNC_VPOS                   0x04

/* The MS7200 SDK's HDMI_CONFIG_T (ms7200_typedef.h) with avi_q_yq and avi_it_content added
 * after colorimetry: hdmi_rx_controller_get_input_config (0x6153, hdmi_rx_phy.c) fills it.
 * input_state_task's cur_mode (0x1AAA in the image) and its copy last_mode_r (0x23F0). The
 * fields take the SDK's names without u8_ and u16_; hdmi_vic and structure_3d are
 * u8_4Kx2K_vic and u8_3D_structure, which C cannot spell without the prefix, and the two added
 * fields, which the SDK does not have, take CTA-861's names. The AVI InfoFrame is
 * PDEC_AVI_PB PB1..PB4 and PDEC_AVI_HB[31:24] PB5 (work/analysis/90). */
struct hdmi_info {
    unsigned char hdmi_flag;               /* 0x00 */
    unsigned char vic;                     /* 0x01 */
    unsigned int  video_clk;               /* 0x02, the TMDS clock in 10 kHz */
    unsigned char clk_rpt;                 /* 0x04 */
    unsigned char scan_info;               /* 0x05 */
    unsigned char aspect_ratio;            /* 0x06 */
    unsigned char color_space;             /* 0x07 */
    unsigned char color_depth;             /* 0x08 */
    unsigned char colorimetry;             /* 0x09 */
    unsigned char avi_q_yq;                /* 0x0A */
    unsigned char avi_it_content;          /* 0x0B */
    unsigned char video_format;            /* 0x0C */
    unsigned char hdmi_vic;                /* 0x0D */
    unsigned char structure_3d;            /* 0x0E */
    unsigned char audio_mode;              /* 0x0F */
    unsigned char audio_rate;              /* 0x10 */
    unsigned char audio_bits;              /* 0x11 */
    unsigned char audio_channels;          /* 0x12 */
    unsigned char audio_speaker_locations; /* 0x13 */
};

/* The SDK's HDMI_CONFIG_T field values (ms7200_typedef.h) this firmware stores. */
#define HDMI_X1CLK                  0       /* clk_rpt */
#define HDMI_OVERSCAN               1       /* scan_info */
#define HDMI_16X9                   2       /* aspect_ratio */
#define HDMI_RGB                    0       /* color_space */
#define HDMI_YCBCR422               1
#define HDMI_YCBCR444               2
#define HDMI_YUV420                 3
/* The colour space code of CSC_CTRL and IN_FORMAT_B[1:0]: the MS7210 SDK's
 * ms7210drv_csc_config_output code, which swaps 4:2:2 and 4:4:4 against HDMI_CONFIG_T's. */
#define CSC_RGB                     0
#define CSC_YCBCR444                1
#define CSC_YCBCR422                2
#define CSC_BYPASS                  3
#define HDMI_COLOR_DEPTH_8BIT       0
#define HDMI_NO_ADD_FORMAT          0       /* video_format */
#define HDMI_4Kx2K_30HZ             1       /* hdmi_vic */
#define HDMI_4Kx2K_25HZ             2
#define HDMI_4Kx2K_24HZ             3
#define HDMI_4Kx2K_24HZ_SMPTE       4
#define HDMI_FRAME_PACKING          0       /* structure_3d */
#define HDMI_AUD_MODE_AUDIO_SAMPLE  0
#define HDMI_AUD_RATE_48K           2
#define HDMI_AUD_LENGTH_16BITS      0
#define HDMI_AUD_LENGTH_20BITS      1
#define HDMI_AUD_LENGTH_24BITS      2
#define HDMI_AUD_2CH                1

/* What edid_read (0x5E14, hdmi_tx_ddc.c) learns of the sink, 15 bytes.
 * edid_patch_image takes it by value and forwards it to cta_block_filter. */
struct edid_info {
    unsigned char  hdmi;                /* +0x00, 0 for a DVI sink */
    unsigned char  ycc;                 /* +0x01, CEA byte 3 & 0x30: YCbCr 4:4:4, 4:2:2 */
    unsigned char  blocks;              /* +0x02 */
    unsigned int   pixclk;              /* +0x03 */
    unsigned long  rate;                /* +0x05 */
    unsigned char  max_tmds;            /* +0x09 */
    unsigned long  max_pixels;          /* +0x0A */
    unsigned char  unsupported;         /* +0x0E, a block or format the chip cannot carry */
};

/* What input_colour_format_apply (0x4288, scaler_input_stage.c) takes. The caller at 0x1FB9
 * passes 0x1AC3, whose first three bytes are a generic pointer to a timing record at 0x2094,
 * so the pointer is the first member. */
struct in_mode {
    struct video_timing *timing;
    unsigned char  colour;
    unsigned char  avi_pr;
};

extern void audio_route_set(unsigned char m);    /* 0x7EA8 */
extern void rx_f5c0_bit0_set(void);              /* 0xF072 */
extern void hdmi_reg_write(unsigned char reg, unsigned int val); /* 0xAAE6 */
/* MEASURED S's takes the instance first (pixel_clock_pll.c, B1:ADAE); MS2131's, slot 4's
 * gate, takes the flag alone. */
extern void fracpll_enable(unsigned char inst, bit on);
extern void audio_rate_publish(unsigned long rate, unsigned long ref); /* 0xAFF5 */
extern void phy_eq_default(void);                /* 0xEFDC */
extern void f5ed_f5cf_enable(bit on);            /* 0xE242, rx_f5ed_usb_reenum.c */
extern void hdmi_rx_set_avmute_black_color(unsigned char cs); /* 0xBF06 */
extern void errdet_clr(void);                    /* 0xE0EB */
extern void rx_eq_defaults(void);                /* 0xCFD8, the RX PHY defaults */
extern void hdmi_rx_video_fifo_reset(bit on);    /* 0xEDE5 */
extern void rx_eq_set(unsigned char tap);        /* 0xEC95, clamps to 0x1F, 0xF5C1[4:0] */
extern void rx_f500_bit0_set(void);              /* 0xF069 */
extern bit reg_f5c0_bit0(void);                  /* 0xF0D7 */
extern void mix3_route_set(unsigned char mode);   /* 0xF0FC, a jump to audio_route_set */
extern void f00c_bit5_update(bit on);            /* 0xEF01 */
extern void _pll_power_on(unsigned char slot);   /* 0xA8CC */
extern void _pll_set_freq(unsigned char slot, unsigned int clk); /* 0x574B, 10 kHz */
extern unsigned int hdmi_rx_get_mdt_interrupt_status(unsigned int mask); /* 0xDAA7 */
extern bit pll_wait_lock(unsigned char slot);    /* 0xDC83 */
extern unsigned long hdmi_rx_hdmi_interrupt_get_status(unsigned long mask); /* 0xD747 */
extern unsigned long hdmi_rx_hdmi_interrupt_get_status_ext(unsigned long mask); /* 0xEA6E */
extern void hdmi_rx_controller_reset(unsigned long module); /* 0xEC3E */
/* AUD_CTRL bit 2: the audio mute, what the UAC feature unit's FU_MUTE drives */
#define AUD_CTRL_MUTE   0x04
extern void audio_mute_set(void);                /* 0xF09D */
extern void audio_mute_clear(void);              /* 0xF0A5 */
extern unsigned char audio_mute_get(void);       /* 0xEFE8 */
extern void hdmi_rx_controller_hdcp_data_enable(bit enable); /* 0xE3E3 */

extern signed char xdata vo_brightness;          /* 0x10C0 */
extern signed char xdata vo_tint;                /* 0x10C1 */
extern unsigned char xdata vo_saturation;        /* 0x10C4 */
extern unsigned char xdata vo_contrast;          /* 0x10CA */
/* The MS7200 SDK's interrupt and reset flags (ms7200_typedef.h), the ones this firmware
 * passes. PDEC: hdmirx_interrupt_get_and_clear index 0 (RX_INT_INDEX_PDEC). */
#define RX_INT_INDEX_PDEC       0
#define VSI_RCV_ISTS            (1UL << 15)
#define AVI_RCV_ISTS            (1UL << 18)
#define AIF_RCV_ISTS            (1UL << 19)
#define ACR_CTS_CHG_ISTS        (1UL << 22)
#define ACR_N_CHG_ISTS          (1UL << 23)
#define AVI_CKS_CHG_ISTS        (1UL << 24)
#define AIF_CKS_CHG_ISTS        (1UL << 25)
#define VSI_CKS_CHG_ISTS        (1UL << 27)
#define PDEC_ALL_ISTS           0xFFFFFFFFUL
/* HDMI_ISTS */
#define CLK_CHANGE_ISTS         (1UL << 6)
#define AKSV_RCV_ISTS           (1UL << 25)
/* HDMI_ISTS[30:28]: the I2CM_PHYG3 port's completion code, nonzero when a transaction ends.
 * hdmi_reg_read takes the data only on 1; what 2 and 4 report is unknown. */
#define IREG_ISTS_MASK          0x70000000UL
#define IREG_ISTS_SHIFT         28
#define IREG_DONE               1
#define IREG_CMD_WRITE          1       /* I2CM_PHYG3_OPERATION, as rk628_hdmirx.c */
#define IREG_CMD_READ           2
#define IREG_TIMEOUT            5000    /* completion polls, one delay unit each */
#define IREG_CODE(ists)         ((unsigned char)(((ists) >> IREG_ISTS_SHIFT) & 7))
/* HDMI RX PHY registers behind that port: the Synopsys PHY Gen3 numbering of
 * references/vendor-src/dwc-hdmirx/khadas_hdmi_rx_reg.h. rk628_hdmirx.c programs the same
 * numbers (rk628_hdmirxphy_enable), and with it bits 6:5 of PHY_SYSTEM_CONFIG are the colour
 * depth (rk628_hdmirxphy_set_clrdpt: 0 for 8 bit). Channel n's block is at 0x20 * n + 0x30. */
#define TMDS_CHANNELS           3
/* clock_settle_wait's result, which mode_search and phy_eq_train pass on */
#define SETTLE_CLK_CHANGE       0x80    /* CLK_CHANGE_ISTS came up: the TMDS clock moved */
#define SETTLE_ERRORS           0x01    /* a character error count reached the limit */
#define MODE_SEARCH_NONE        0x40    /* mode_search: no preset settled */
#define EQ_PRESETS              3       /* the presets mode_search cycles, 0 the default */
#define TMDS_CLK_10KHZ(mhz)     ((mhz) * 100U)  /* TMDS clocks here are in 10 kHz */
#define RX_READY_WAIT           60      /* delay units from setting 0xF5C0 bit 0 to reading it */
#define PHY_CMU_CONFIG          0x02
#define PHY_SYSTEM_CONFIG       0x03
#define PHY_MAIN_FSM_OVERRIDE2  0x08
#define PHY_OVL_PROT_CTRL       0x0D
#define PHY_MPLL_PARAMETERS2    0x27
#define PHY_MPLL_PARAMETERS3    0x28
#define PHY_MPLL_PARAMETERS4    0x29
#define PHY_MPLL_PARAMETERS5    0x2A
#define PHY_MPLL_PARAMETERS6    0x2B
#define PHY_MPLL_PARAMETERS7    0x2C
#define PHY_MPLL_PARAMETERS8    0x2D
#define PHY_EQCTRL1_CH0         0x32
#define PHY_EQCTRL1_CH1         0x52
#define PHY_EQCTRL1_CH2         0x72
#define PHY_SYSCFG_COLOR_DEPTH  0x0060
#define PHY_SYSCFG_COLOR_DEPTH_SHIFT 5
/* SNPS_PHYG3_CTRL: bit 1 is raised while the PHY is reprogrammed; PORTSELECT[3:2] (rk628) is
 * 0; what bits 6, 4 and 1 do is unknown. */
#define PHYG3_CTRL_REPROGRAM    0x52
#define PHYG3_CTRL_NORMAL       0x50
/* MD_ISTS */
#define MDT_HS_ACT_ISTS         0x0001
#define MDT_DE_ACTIVITY_ISTS    0x0004
#define MDT_HACT_PIX_ISTS       0x0040
#define MDT_USTB_ISTS           0x2000
#define MDT_VALID_ISTS          0xFE6F  /* the SDK's: all but VTOT_CLK, HTOT32_CLK, VS_CLK */
/* AFIFO_ISTS, as hdmirx_audio_fifo_status_get returns it */
#define AFIF_THS_PASS_STS       0x04
#define AFIF_UNDERFL_STS        0x08
#define AFIF_OVERFL_STS         0x10
/* hdmi_rx_controller_reset modules, the SDK's hdmi_rx_reset_ctrl */
#define HDMI_RX_CTRL_MAIN       0x00001UL
#define HDMI_RX_CTRL_MODET      0x00002UL
#define HDMI_RX_CTRL_HDMI       0x00004UL
#define HDMI_RX_CTRL_VID        0x00080UL
#define HDMI_RX_CTRL_HDCP       0x00100UL
#endif
