/* GUESS: the MS2130S (b30s) object hdmi_input.c, bank 1 (work/link/b30s/groups.txt;
 * src/ms2130s/README.md, src/ms2130s/origin.tsv). Slotted members in definition order
 * (slots 44..56); owns ?XD?HDMI_INPUT (0x1B50..0x1E1C, 717 B, ?C_INITSEG records 89..137)
 * and the absolute path-mode anchor path_mode_reg _at_ 0x1F00.
 *
 * MS2130S video pipeline and differences from src/ms2131s/hdmi_input.c:
 *   - No HDMI TX loop-out or downstream sink EDID passthrough: hpd_poll replaces edid_task,
 *     edid_install omits the TX fallback copy, hdmi_input_start drops TX serial-master init,
 *     pixclk_monitor and input_state_task inline video_mute_byte(1) / F007 &= 0x7F /
 *     video_path_reapply(0) instead of video_out_reapply, and audio_path_apply drops I2S/codec
 *     muxing to write 0xD28E[1:0] = 2 directly.
 *   - No RGB LED chain or splash OSD; win_max/last_area default to 2560x1440.
 *   - Subsystems: RX bring-up and state machine (hdmi_input_start, pixclk_monitor,
 *     input_state_task, hpd_poll), USB descriptor/serial staging (usb_desc_stage), input CSC
 *     (input_colour_format_apply, in_format_enable), Stage-1/Stage-2 scaler and OTG geometry
 *     (scaler_decim_set, scaler_set_size, scaler_ratio_set, scaler_window_apply, otg_*),
 *     3-instance SDRAM window blocks (0xF580/0xF860/0xFE80 via v_1e90, win_path_*_init),
 *     path/clock selection (video_path_select, frame_rate_apply, capture_release,
 *     output_recycle), and picture-processing stage controls.
 *
 * References: work/analysis/90-the-colour-path-between-two-builds.md,
 * work/analysis/91-the-ram-map.md, work/analysis/96-the-registers-without-names.md,
 * work/analysis/97-the-s-parts-first-map.md (s5, s6, s7, s12, s13).
 */
#include <absacc.h>
#include <string.h>
#include <stdlib.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"
#include "dwc3.h"
#include "usb.h"
#include "hdcp_keys.h"

#define SCALER_BLOCK    0xF600  /* scaler geometry, 0xF600-0xF61F */

typedef unsigned char u8;
typedef unsigned int  u16;

/* MEASURED X:0x1F00 (live bench value 0x01 in ms2130s_xdata_0000.bin): absolute 1 B XDATA
 * byte read/written by out_timing_apply and _video_path_select. Named path_mode_reg so it
 * does not shadow the local path_mode in _video_path_select. */
unsigned char xdata path_mode_reg _at_ 0x1F00;

/* MEASURED ?XD?HDMI_INPUT is 0x1B50..0x1E1C (717 B), auto-placed after ?XD?USB_GLOBALS
 * (0x118E..0x1B4F) with no 0x2000 pin. Records 89..137 match src/ms2131s/hdmi_input.c minus
 * the 4 dropped BIT and 10 dropped TX/EDID XDATA variables, with win_max/last_area {2560, 1440}
 * and 20 B uninit pad_1d67_ar[20] at 0x1D67..0x1D7A. */
unsigned char           xdata pix_clk_params[7];                    /* X:0x1DCE */
static struct video_timing xdata meas_timing_rec;                   /* X:0x1CF7 */

static unsigned char   *xdata rx_ksv_ref = 0;                       /* X:0x1D1D, rec 89 */
static unsigned char   *xdata rx_key_ref = 0;                       /* X:0x1D18, rec 90 */
static bit              src_det_last = 0;                           /* 21.1 (0x09), rec 91 */
struct video_timing     xdata hdmi_source_fmt = {0};                /* X:0x1D21, rec 92 */
struct video_timing     xdata out_timing = {0};                     /* X:0x1D39, rec 93 */
unsigned int            xdata prev_hdmi_rate = 0;                   /* X:0x1D86, rec 94 */
bit                     in_is_valid = 0;                            /* 21.2 (0x0A), rec 95 */
bit                     av_muted = 1;                               /* 21.3 (0x0B), rec 96 */
unsigned char           xdata input_valid_ctr = 0;                  /* X:0x1D84, rec 97 */
unsigned int            xdata asp_fault_held = 0;                   /* X:0x1D37, rec 98 */
unsigned char           xdata md_recheck_cnt = 0;                   /* X:0x1D15, rec 99 */
static struct frame_size xdata win_max = {2560, 1440};              /* X:0x1E19, rec 100 */
struct frame_size       xdata last_area = {2560, 1440};             /* X:0x1D0E, rec 101 */
unsigned char           xdata product_name_usb3_str2[64] = {0};     /* X:0x1D8E, rec 102 */
unsigned char           xdata product_name_usb2[64] = {0};          /* X:0x1DD7, rec 103 */
unsigned char           xdata str_audio_ss[64] = {0};               /* X:0x1B56, rec 104 */
unsigned char           xdata str_audio_usb2[64] = {0};             /* X:0x1CB0, rec 105 */
unsigned int            xdata alt_pll_f = 0x4E20;                   /* X:0x1D13, rec 106 */
unsigned int            xdata slot2_start_rate = 0x4E20;            /* X:0x1B54, rec 107 */
unsigned int            xdata spare_2649 = 0x12C0;                  /* X:0x1D8A, rec 108 */
unsigned char           xdata bandwidth_high = 0;                   /* X:0x1D1C, rec 109 */
unsigned char           xdata scaler_differ = 0;                    /* X:0x1D83, rec 110 */
unsigned char           xdata vacant_2173 = 0;                      /* X:0x1CAF, rec 111 */
unsigned char           xdata stream_bw_high = 0;                   /* X:0x1D52, rec 112 */
unsigned char           xdata fixed_video_sel = 0xFF;               /* X:0x1D16, rec 113 */
unsigned char           xdata forced_vid_sel = 0xFF;                /* X:0x1D20, rec 114 */
unsigned char           xdata pic_mute_saved = 0;                   /* X:0x1D82, rec 115 */
unsigned char           xdata in_arg_sts = 0;                       /* X:0x1CF0, rec 116 */
unsigned char           xdata cfg_lut_no = 0;                       /* X:0x1CAE, rec 117 */
unsigned char           xdata own_ksv_val[5] = HDCP_KSV;            /* X:0x1CF2, rec 118 */
unsigned char           xdata hdcp_dkeys[280] = HDCP_KEYS;          /* X:0x1B96, rec 119 */
unsigned char           xdata cell_2644 = 0;                        /* X:0x1D85, rec 120 */
unsigned char           xdata unknown_2409 = 0;                     /* X:0x1D36, rec 121 */
unsigned char           xdata untouched_21b5 = 0;                   /* X:0x1CF1, rec 122 */
static unsigned char    xdata unmute_wait = 0;                      /* X:0x1D1B, rec 123 */
unsigned char           xdata hole_21db = 5;                        /* X:0x1D17, rec 124 */
unsigned char           xdata as_21d6 = 2;                          /* X:0x1D12, rec 125 */
unsigned int            xdata half_2421 = 0;                        /* X:0x1D4E, rec 126 */
unsigned int            xdata idle_2647 = 2;                        /* X:0x1D88, rec 127 */
unsigned int            xdata field_28d6 = 0;                       /* X:0x1E17, rec 128 */
unsigned int            xdata cell_2894 = 0;                        /* X:0x1DD5, rec 129 */
unsigned int            xdata v_264b = 0;                           /* X:0x1D8C, rec 130 */
unsigned int            xdata ax_21d0 = 0;                          /* X:0x1D0C, rec 131 */
unsigned int            xdata gap2_2016 = 0;                        /* X:0x1B52, rec 132 */
unsigned int            xdata sz_2014 = 0xFFFF;                     /* X:0x1B50, rec 133 */
unsigned int            xdata vz_263a = 0x1F;                       /* X:0x1D7B, rec 134 */
unsigned int            xdata uz_263c = 0x1F;                       /* X:0x1D7D, rec 135 */
unsigned int            xdata tz_263e = 0x1F;                       /* X:0x1D7F, rec 136 */
unsigned char           xdata free_2640 = 0;                        /* X:0x1D81, rec 137 */

unsigned int            xdata in_vfreq_x100;                        /* X:0x1D50 */
/* INFERRED layout name: pad_1d67_ar, prev_info and vz_263a all sum to 79 mod 127; declaring
 * pad_1d67_ar after vz_263a and before prev_info puts prev_info at 0x1D53..0x1D66,
 * pad_1d67_ar at 0x1D67..0x1D7A, and vz_263a at 0x1D7B..0x1D7C. */
static unsigned char    xdata pad_1d67_ar[20];                      /* X:0x1D67..0x1D7A */
static struct hdmi_info xdata prev_info;                            /* X:0x1D53..0x1D66 */

#define EDID_EXT_COUNT      126         /* block 0 byte 126, number of extension blocks */
#define SERIAL_SUM_WORDS    0x80        /* ram_block_digits: 256 bytes of config_desc */

void          f600_bit0_set(void);
extern void          hdmirx_hdcp_init(unsigned char *ksv, unsigned char *key); /* slot 17, B0:9935 */
extern void          hdmi_rx_edid_config(unsigned char *buf, unsigned char ext); /* slot 1, B0:9758 */
extern bit           src_detected(void);                                    /* slot 19, B0:9752 */
extern void          hdmirx_hpd_config(bit b_config, unsigned char *edid);  /* slot 24, B0:971B */
extern unsigned char data link_retry;                                       /* D:0x49, main.c */

sfr IE = 0xA8;
sbit EA  = IE ^ 7;
sbit EX0 = IE ^ 0;
sbit EX1 = IE ^ 2;
extern unsigned char xdata str_stock_serial_ss[];    /* 0x102B, string 3 */
extern unsigned char xdata str_stock_serial_usb2[];  /* 0x103D, string 7 */
extern unsigned char xdata stock_capture_ss[32];     /* 0x1073 */
extern unsigned char xdata stock_capture_usb2[32];   /* 0x1093 */
extern unsigned char xdata stock_audio_ss[32];       /* 0x10B3 */
extern unsigned char xdata stock_audio_usb2[20];     /* 0x10ED */
extern unsigned char xdata fh_vend_h;          /* 0x1FD4 */
extern unsigned char xdata fh_vend_l;          /* 0x1FD5 */
extern unsigned char xdata fh_prod_h;          /* 0x1FD6 */
extern unsigned char xdata fh_prod_l;          /* 0x1FD7 */
extern unsigned char xdata fh_video[16];       /* 0x1FE0 */
extern unsigned char xdata fh_sound[16];       /* 0x1FF0 */
extern unsigned char xdata v_1e93;             /* 0x1F6D, ram_1e90.c */
extern unsigned int  xdata v_1e90;             /* 0x1F6A, ram_1e90.c */
extern unsigned char xdata v_1e92;             /* 0x1F6C, ram_1e90.c */
/* MEASURED low byte of v_1e90 read first via pointer cast of the sum. */
#define RXF(reg)        (*(unsigned char volatile xdata *)((reg) + v_1e90))
/* MEASURED X:0x1F00 holds the active path mode flags; win_pll2_rearm and capture_release
 * test two bits of one read without reloading, so path_mode_reg is non-volatile. */
#define VIDEO_PATH_MODE_ADDR    0x1F00
#define VIDEO_PATH_MODE         XBYTE[VIDEO_PATH_MODE_ADDR]
#define PATH_MODE               path_mode_reg
#define PATH_MODE_SLOW          0x01    /* slow / double-buffered (0xF580 dual 1M) */
#define PATH_MODE_SCALER        0x02    /* scaler single buffer (0xF580) */
#define PATH_MODE_DIRECT_DUAL   0x04    /* direct MJPEG dual 1M buffers (0xF860) */
#define PATH_MODE_DIRECT_RING   0x08    /* direct MJPEG single 2M ring (0xF860) */
#define PATH_MODE_NV12          0x10    /* dual-plane NV12 (0xF580 Y + 0xFE80 UV) */
#define PATH_MODE_BYPASS        0x20    /* 1:1 bypass (window blocks off) */
#define PATH_MODE_DIRECT_SCALED 0x40    /* scaled direct MJPEG (genlocked vtotal) */
#define PATH_MODE_MAIN_MASK     (PATH_MODE_SLOW | PATH_MODE_SCALER)

/* Three SDRAM window blocks (0xF580 main/Y, 0xF860 direct MJPEG, 0xFE80 NV12 UV) selected
 * by v_1e90 offset from WIN_BLK_MAIN (note 96, note 97 s5/s13). */
#define WIN_BLK_MAIN            0xF580
#define WIN_BLK_UV              0xFE80
#define WIN_OFF_MAIN            0x0000
#define WIN_OFF_DIRECT          0x02E0  /* 0xF580 + 0x02E0 = 0xF860 */
#define WIN_OFF_UV              0x0900  /* 0xF580 + 0x0900 = 0xFE80 */
#define WIN_REG(off)            ((WIN_BLK_MAIN + (off)) + v_1e90)
#define WIN_UV_REG(off)         ((WIN_BLK_UV + (off)) + v_1e90)
#define WIN_BYTE(off)           RXF(WIN_BLK_MAIN + (off))
#define WIN_UV_BYTE(off)        RXF(WIN_BLK_UV + (off))
#define WIN_CTL1                0x01
#define WIN_CTL2                0x02
#define WIN_CFG_03              0x03
#define WIN_BUF0_END_0          0x04
#define WIN_BUF0_END_1          0x05
#define WIN_BUF0_END_2          0x06
#define WIN_BUF1_END_0          0x07
#define WIN_BUF1_END_1          0x08
#define WIN_BUF1_END_2          0x09
#define WIN_CTL_B               0x0B
#define WIN_CFG_0C              0x0C
#define WIN_FR_CTL              0x0E
#define WIN_BUF0_START_0        0x11
#define WIN_BUF0_START_1        0x12
#define WIN_BUF0_START_2        0x13
#define WIN_BUF1_START_0        0x14
#define WIN_BUF1_START_1        0x15
#define WIN_BUF1_START_2        0x16
#define WIN_IN_STRIDE_L         0x17
#define WIN_IN_STRIDE_H         0x18
#define WIN_OUT_STRIDE_L        0x19
#define WIN_OUT_STRIDE_H        0x1A
#define WIN_CFG_24              0x24
#define WIN_ALT_START_0         0x25
#define WIN_ALT_START_1         0x26
#define WIN_ALT_START_2         0x27
#define WIN_ALT_END_0           0x28
#define WIN_ALT_END_1           0x29
#define WIN_ALT_END_2           0x2A
#define WIN_CFG_35              0x35
#define WIN_CFG_36              0x36
#define WIN_CFG_3D              0x3D
#define WIN_MB_WIDTH            0x3E
#define WIN_CFG_3F              0x3F
#define WIN_CTL1_EN             0x01
#define WIN_CTL1_DUAL_BUF       0x08
#define WIN_CTL1_ACTIVE         0x20
#define WIN_CTL2_ILACE          0x40
#define WIN_CTL2_FR_SYNC        0x80
#define WIN_CTL_B_DUAL_BUF      0x20
#define WIN_CTL_B_EN            0x80
#define WIN_FR_CTL_MASK         0x22
#define WIN_ADDR_HI_MASK        0x1F

/* OTG output windows (0xF640..0xF64F) and stage-2 scaler output size (0xF624/0xF628). */
#define OTG_WIN1_BASE           0xF640
#define OTG_WIN2_BASE           0xF648
#define OTG_WIN_HSTART          0
#define OTG_WIN_HEND            2
#define OTG_WIN_VSTART          4
#define OTG_WIN_VEND            6
#define S2_OUT_W                0xF624
#define S2_OUT_H                0xF628
#define OTG_UPDATE_POLLS        50
#define SCALE_RATIO_UNITY       1000
#define SCALE_Q12_NUM           4096000L
#define DIRECT_PLL_HI_MHZ       80
#define DIRECT_MARGIN_HI        62500
#define DIRECT_MARGIN_LO        31250
#define PIC_MUTE_BIT            0x80    /* video_status_get() bit 7 = VIDEO_MUTE[0] */
extern unsigned char source_scan(void);                                     /* B1:C197 */
extern unsigned char mode_not_in_table(struct video_timing *p);             /* B1:A87D */
extern void          pixel_pll_program(unsigned char inst, unsigned int freq); /* B1:9C18 */
extern void          sharpness_set(bit on);                                 /* B1:A839 */
extern void          ceavid_bit1_apply(bit on);                             /* slot 15, B0:91AF */
extern data unsigned int   frame_count;                     /* D:0x29, housekeeping_and_timer0.c */
extern unsigned char xdata vs_halt_clear_again;             /* 0x12BC, usb_globals.c */
extern void          pll_fixed_program(unsigned char inst); /* B1:9EA2, pixel_clock_pll.c */
extern void          mjpeg_encoder_setup(void);             /* B1:A15F, mjpeg_encoder.c */
extern unsigned int  hdmirx_input_clk_get(void);            /* slot 20, B0:8C5A */
extern unsigned int  rx_bringup(unsigned int freq);         /* slot 12, B0:85E9 */
extern char          rx_phy_default(void);                  /* slot 13, B0:859A */
extern unsigned int  phy_mode_step(unsigned int rate);      /* slot 14, B0:8CED */
extern bit           hdmirx_input_timing_get(struct video_timing *p);       /* slot 21, B0:8B00 */
extern unsigned long hdmirx_interrupt_get_and_clear(unsigned char index, unsigned long flag,
                                                    bit clr);               /* slot 18, B0:91F0 */
extern void          hdmirx_video_config(struct hdmi_info *info);           /* slot 25, B0:9161 */
extern unsigned long hdmirx_audio_config(bit clk_change, unsigned int tmds_clk); /* slot 27, B0:94C6 */
extern void          hdmirx_input_infoframe_get(struct hdmi_info *info);    /* slot 22, B0:9BAB */
extern unsigned char hdmirx_audio_fifo_status_get(void);                    /* slot 23, B0:99FB */
extern void          link_reapply(struct hdmi_info *info);                  /* slot 26, B0:918C */
extern unsigned char hdmi_rx_controller_hdcp_get_status(void);              /* slot 5, B0:8C63 */
extern unsigned int  pdec_asp_err_get(void);                                /* slot 6, B0:9950 */
extern bit           hdmi_rx_controller_get_gcp_avmute(void);               /* slot 9, B0:88BC */
extern void          hdmirx_init(unsigned long clk);                        /* slot 16, B0:9141 */
extern signed   char xdata gain_brightness_yuv;        /* 0x1149, video_out_timing.c */
extern unsigned char xdata gain_contrast_yuv;          /* 0x1154 */
extern unsigned char xdata gain_saturation_yuv;        /* 0x114F */
extern signed   char xdata gain_tint_yuv;              /* 0x114A */
extern signed   char xdata gain_brightness_std_nv12;   /* 0x114D */
extern unsigned char xdata gain_cont_nv12;             /* 0x1157 */
extern unsigned char xdata gain_adj_chroma_nv12;       /* 0x1152 */
extern signed   char xdata gain_tint_std_nv12;         /* 0x114E */
extern signed   char xdata gain_brightness_rgb;        /* 0x1156 */
extern unsigned char xdata gain_contrast_rgb;          /* 0x114B */
extern unsigned char xdata gain_adj_saturation_rgb;    /* 0x1146 */
extern signed   char xdata gain_hue_rgb;               /* 0x1158 */
extern signed   char xdata gain_brightness_mjpeg;      /* 0x1150 */
extern unsigned char xdata gain_contrast_mjpeg;        /* 0x1159 */
extern unsigned char xdata gain_saturation_mjpeg;      /* 0x1155 */
extern signed   char xdata gain_tint_mjpeg;            /* 0x1151 */
extern void          mode_lookup(struct video_timing *p);                   /* B1:9F5B */
extern void          out_timing_apply(struct video_timing *t);              /* B1:9AA1 */
extern void          pin_mux_select(unsigned char sel);                     /* B1:BBC5 */
extern void          spi_flash_init_api(void);                              /* B1:BD3B */

/* usb_desc_stage */
#define PU_DEFAULT          50          /* UVC processing unit controls, 16 bit LE */
#define FLASH_BLANK         0xff
#define DD_ID_VENDOR        8           /* device descriptor idVendor, LE */
#define DD_ID_PRODUCT       10
#define SERIAL_FLASH        0x18040L    /* eight serial bytes, one digit each mod 10 */
#define SERIAL_LEN          8
#define TMDS_CLK_MIN        500         /* 10 kHz units, no-signal floor */
#define PLL_INST_USB        1
#define PLL_INST_SDRAM      2           /* PLL2 (0xD180): 200 MHz */
#define PLL_INST_OUT_PIX    3           /* PLL3 (0xD1C0): output raster pixel clock */
#define PLL_INST_YUV420     5           /* PLL5 (0xD240): fixed preset for HDMI YUV420 */
#define UNIT_OFF_0          0x01
#define CAPTURE_RUN         0x03
#define CAPTURE_CTL_STOP_MASK 0x0C
#define CAPTURE_CTL_YUV420  0x10
#define CAPTURE_CTL_HALF_IN 0x20        /* stage-1 input width pre-halving (scaler_differ) */
#define CAPTURE_CTL_HALF_OUT 0x40       /* output width/htotal halving (bandwidth_high) */
#define CAPTURE_CTL_SYNC_EN 0x80        /* cleared on signal loss; set with CAPTURE_RUN on scaler */
#define CAPTURE_CTL_SCALER_RUN (CAPTURE_CTL_SYNC_EN | CAPTURE_RUN)
#define RX_STABLE_TIMEOUT   0x1e
#define RX_RETRY_RESET      0x19
#define ACR_FIELD_MASK      0x000FFFFFUL
#define MDT_RECHECK_POLLS   7
#define UNMUTE_POLLS        0x0f
#define ASP_ERR_LIMIT       0x80
#define ASP_ERR_POLLS       0x28
#define PHY_MODE_STEPPED    0x0100
#define UVC_FMT_MJPEG       1
#define UVC_FMT_YUY2        2
#define UVC_FMT_NV12        3
#define UVC_FMT_RGB24       4
#define FMT_CODE_MJPEG_1TO1 1
#define FMT_CODE_YUV_SCALED 2
#define FMT_CODE_NV12       3
#define FMT_CODE_RGB24      5
#define PIXCLK_INIT_160M    16000
#define PIXCLK_FLOOR_40M    4000
#define PIXCLK_FLOOR_40M_HZ 40000000L
#define PIXCLK_CAP_200M     20000
#define PIXCLK_HI_300M      30000
#define PIXCLK_MAX_600M     60000
#define PIXCLK_MAX_600M_L   60000L
#define PIXCLK_DIFF_290M    29000
#define PIXCLK_DIFF_298M    29800
#define WIDTH_HD            1280
#define HEIGHT_HD           720
#define WIDTH_FHD           1920
#define HEIGHT_FHD          1080
#define WIDTH_QHD           2560
#define WIDTH_UHD           3840
#define HEIGHT_LOW_MAX      600
#define VFREQ_30HZ          3000
#define VFREQ_50HZ          5000
#define VFREQ_60HZ          6000
#define VFREQ_65HZ          6500
#define VFREQ_120HZ         12000
#define VFREQ_MATCH_TOL     30          /* 0.30 Hz match tolerance */
#define VFREQ_NEAR_TOL      90          /* 0.90 Hz near-rate tolerance */
#define VFREQ_ROUND_HALF    50          /* 0.50 Hz rounding offset */

/* ------------------------------------------------------------------ this module */

void output_recycle(void);
void input_colour_format_apply(struct in_mode *cur_mode, struct video_timing *timing);
void in_format_enable(void);
void scaler_picture_defaults(void);
void video_mute_set(bit on);
unsigned char video_status_get(void);
void capture_release(void);
void usb_desc_stage(unsigned char mhz, unsigned char with_serial);
void hdcp_keys_set(unsigned char *ksv, unsigned char *keys);
void pixclk_monitor(void);
void frame_rate_apply(void);
void video_mute_byte(unsigned char on);
void video_path_reapply(bit unmute);
void scaler_decim_set(struct frame_size *in, struct frame_size *out);
void scaler_set_size(struct frame_size *in, struct frame_size *out, unsigned char fmt);
void rx_interlace_set(bit on);
void fc85_bit1_apply(bit on);
void sys_default_hdmi_vendor_specific_config(void);
void sys_default_hdmi_audio_config(void);
void sys_default_hdmi_video_config(void);
void ram_block_digits(unsigned char *out);
bit  timing_differs(struct video_timing *a, struct video_timing *b);
void audio_clk_block_init(void);
void audio_f025_init(void);
void audio_path_apply(unsigned char *cfg);

/* MEASURED B1:D1E3, 9 B. MS2131 block_enable_bit0.c:f600_bit0_set */
/* MS2131 0xF060, scaler_window_apply (hdmi_input.c) after it programs the scaler size and ratios,
 * with f620_bit0_set next. */
void f600_bit0_set(void)    { regSetBits(SCALER_BLOCK, 0x01); }

/* MEASURED B1:D027, 236 B. S only: MS2131 scaler_size.c's hscale_decim_set and
 * vscale_decim_set in one function that takes the two sizes by pointer (scaler_set_size's
 * AJMP at B1:D1BB); nothing is set when the output width or height is 0 (B1:D03B..D04D). The
 * horizontal ratio selects 0xF604 bits 5:2 (B1:D098), MS2131's five values; the vertical one
 * MS2131's 0x03, 0x00, 0x24, 0x44 as two nibbles, the low one into 0xF605 bits 7:4 (B1:D0D7,
 * B1:D125) and the high one into 0xF606 from bit 2 up (B1:D102..D10F). */
/* INFERRED the three register field roles (work/analysis/97-the-s-parts-first-map.md:636-638). */
/* GUESS the names. */
#define S1_HDECIM       0xF604
#define S1_VDECIM_LO    0xF605
#define S1_VDECIM_HI    0xF606
#define S1_HDECIM_MASK      0x3C
#define S1_HDECIM_1X        0x04
#define S1_HDECIM_2X        0x08
#define S1_HDECIM_4X        0x10
#define S1_HDECIM_8X        0x20
#define S1_HDECIM_MAX       0x30
#define S1_VDECIM_LO_MASK   0xF0
#define S1_VDECIM_LO_SHIFT  4
#define S1_VDECIM_HI_MASK   0xFC
#define S1_VDECIM_HI_SHIFT  2

/* MEASURED B1:C9A0..C9A6: four jumps, each to one picture control body of video_out_timing.c,
 * called by frame_rate_apply (B1:A760..A778) after it reloads the working gains and jumped to
 * by the slot wrappers of video_out_timing_api.c (work/scratch/s14/V3/refs_vo.txt). S only. */
/* GUESS the names; the object is members.tsv's (no rule decides). */
extern void brightness_apply(signed char n);
extern void contrast_apply(unsigned char n);
extern void saturation_apply(unsigned char n);
extern void hue_apply(unsigned char n);

/* MEASURED B1:D6F7, 3 B. MS2131 picture_defaults.c:intr_resume: LJMP C:0016, irq_enable. Slot
 * 73, main's call at the end of its bring up (LCALL C:02B1 at C:32A8). */
/* GUESS this object: members.tsv's, by the slot inside its run. */
extern void irq_enable(void);           /* C:0016, irq_enable.c */

/* ---- The two halves stream_state_sync (usb_app.c) puts around frame_rate_apply, where
 * MS2131 calls video_restart. S only, written from the image. */
/* GUESS the function names video_output_mute, video_output_halt and video_output_resume. */
extern unsigned char video_status_get(void);    /* B1:C9B0, video_status.c */

#define MIX_PASS   8       /* mode byte: pass the selected input */
#define MIX_SUM    9       /* mode byte: sum both inputs */
#define MIX_IN_A   0x00    /* select byte */
#define MIX_IN_B   0xFF

#define MIX1_MODE  XBYTE[AUD_MIX1]
#define MIX1_SEL   XBYTE[AUD_MIX1 + 1]
#define MIX2_MODE  XBYTE[AUD_MIX2]
#define MIX2_SEL   XBYTE[AUD_MIX2 + 1]
#define MIX3_MODE  XBYTE[AUD_MIX3]
#define MIX3_SEL   XBYTE[AUD_MIX3 + 1]

/* Forward prototypes for deferred definitions */
void video_output_mute(void);
void win_path_nv12_init(void);
void win_path_slow_init(void);

/* MEASURED the low byte of v_1e90 is read first (MOVX at X:1E91, ADD A,#83H, then X:1E90,
 * ADDC A,#0F5H: blocks B1:9A7F, B1:8606): a pointer cast of the whole sum, as pll_slot in
 * pixel_clock_pll.c. */

/* MEASURED B1:98E0, 196 B. MS2131 hdmi_rx_front.c:hdmi_rx_front_init, edited: every register
 * of the block is offset by v_1e90, and the first value is 0x0D (MOV A,#0DH at B1:8620),
 * MS2131 0x10. */
/* MS2131 0xB0ED. Loads the block's constants, then enables; one caller, hdmi_input_start. */
void hdmi_rx_front_init(void)
{
    WIN_BYTE(WIN_CFG_03) = 0x0d;
    WIN_BYTE(WIN_CFG_0C) = 0x25;
    regSetBits(0xf056, 0x01);

    WIN_BYTE(WIN_IN_STRIDE_L)  = 0xc0;          /* 0x03C0, 960 */
    WIN_BYTE(WIN_IN_STRIDE_H)  = 0x03;
    WIN_BYTE(WIN_OUT_STRIDE_L) = 0xc0;
    WIN_BYTE(WIN_OUT_STRIDE_H) = 0x03;

    WIN_BYTE(WIN_BUF0_START_0) = 0x00;          /* 0x000000 */
    WIN_BYTE(WIN_BUF0_START_1) = 0x00;
    WIN_BYTE(WIN_BUF0_START_2) = 0x00;
    WIN_BYTE(WIN_BUF0_END_0)   = 0xff;          /* 0x0FFFFF */
    WIN_BYTE(WIN_BUF0_END_1)   = 0xff;
    WIN_BYTE(WIN_BUF0_END_2)   = 0x0f;

    WIN_BYTE(WIN_BUF1_START_0) = 0x00;          /* 0x100000 */
    WIN_BYTE(WIN_BUF1_START_1) = 0x00;
    WIN_BYTE(WIN_BUF1_START_2) = 0x10;
    WIN_BYTE(WIN_BUF1_END_0)   = 0xff;          /* 0x1FFFFF */
    WIN_BYTE(WIN_BUF1_END_1)   = 0xff;
    WIN_BYTE(WIN_BUF1_END_2)   = 0x1f;

    WIN_BYTE(WIN_ALT_START_0)  = 0x00;          /* 0x180000 */
    WIN_BYTE(WIN_ALT_START_1)  = 0x00;
    WIN_BYTE(WIN_ALT_START_2)  = 0x18;
    WIN_BYTE(WIN_ALT_END_0)    = 0xff;          /* 0x1FFFFF */
    WIN_BYTE(WIN_ALT_END_1)    = 0xff;
    WIN_BYTE(WIN_ALT_END_2)    = 0x1f;

    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_ACTIVE);
    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regSetBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
}

/* MEASURED B1:8790, 117 B, slot 44. Edited from src/ms2131s/hdmi_input.c:_hdmi_input_start:
 * drops the three HDMI TX serial-master calls (serial_master_timing_apply, fd02_fields_apply,
 * fd04_bit2_apply). Initializes frame-tick defaults, enables all six PLL gates, programs
 * PLL3 (160 MHz) and PLL2 (200 MHz), brings up the HDMI RX controller and front end, loads
 * scaler/picture defaults, mutes video, and enables EX1. */
void hdmi_input_start(unsigned char *cfg)
{
    in_arg_sts = cfg[0];
    cfg_lut_no = cfg[1];
    XBYTE[0xF151] |= 0xFF;                      /* frame-tick block defaults (note 97 s13) */
    XBYTE[0xF150] &= 0x00;
    XBYTE[0xF150] |= 0x40;
    prev_hdmi_rate = 0;
    in_is_valid = 0;
    input_valid_ctr = 0;
    av_muted = 1;
    asp_fault_held = 0;
    md_recheck_cnt = 0;
    XBYTE[0xF005] |= 0x20;
    XBYTE[CLK_GATE] |= 0x3F;                    /* release clock gates for PLL instances 0..5 */
    pixel_pll_program(PLL_INST_OUT_PIX, PIXCLK_INIT_160M); /* PLL3 output pixel clock: 160 MHz initial */
    pixel_pll_program(PLL_INST_SDRAM, slot2_start_rate);   /* PLL2: 200 MHz (0x4E20) */
    hdmirx_init((unsigned long)cpu_mhz * 1000000UL);
    in_format_enable();
    link_retry |= (source_scan() != 0);
    hdmi_rx_front_init();
    scaler_picture_defaults();
    video_mute_set(1);
    EX1 = 1;                                    /* enable external interrupt 1 */
}

/* MEASURED B1:BDF4 (b30s), 10 B. New for S: writes the default 48 kHz preset (40 71 02)
 * to 0xF025..0xF027 (matching 0xF084..0xF086 in audio_path_apply) and sets 0xF00D bit 2. */
void audio_f025_init(void)
{
    XBYTE[0xF025] = 0x40;
    XBYTE[0xF026] = 0x71;
    XBYTE[0xF027] = 0x02;
    XBYTE[0xF00D] |= 0x04;
}

/* MEASURED B1:BE94 (b30s), 98 B. MS2131 streamer_window.c:audio_clk_block_init, edited for S:
 * ORs 10/32/54 into 0xF0B9..0xF0BB, configures 0xF0B1..0xF0B8 watermarks, sets AUD_CTRL
 * 2-ch / 24-bit defaults, and writes 9 to 0xD2A2/D2A4/D2A6 (note 96, note 97 s6, s7). */
/* MS2131 0xCBB0. The power-on values of the 0xF0B0 block; what 0xF0B1..0xF0B8 control is unknown. */
void audio_clk_block_init(void)
{
    XBYTE[0xF0B9] |= 0x10;
    XBYTE[0xF0BA] |= 0x32;
    XBYTE[0xF0BB] |= 0x54;
    XBYTE[0xF0B1] |= 0xF3;
    XBYTE[0xF0B2] = 0x0F;
    XBYTE[0xF0B3] = 0x00;
    XBYTE[0xF0B4] = 0xFF;
    XBYTE[0xF0B5] = XBYTE[0xF0B4] >> 3;         /* an eighth of 0xF0B4 as read back */
    XBYTE[0xF0B6] = XBYTE[0xF0B4] * 7 / 8;      /* seven eighths */
    XBYTE[0xF0B1] &= ~0x02;
    XBYTE[AUD_CTRL] |= 0x01;
    XBYTE[AUD_CTRL] &= 0x3F;
    XBYTE[AUD_CTRL] |= 0x10;
    XBYTE[0xD2A2] = 9;
    XBYTE[0xD2A4] = 9;
    XBYTE[0xD2A6] = 9;
    XBYTE[0xF0B8] = XBYTE[0xF0B4] >> 3;
}

/* MEASURED B1:BE6D, 39 B, slot 45. Edited from src/ms2131s/hdmi_input.c:_audio_path_apply:
 * MS2130S has no I2S/codec/TX audio routing, so it drops pads, serial port, DDC, route
 * tables and UNIT_OFF bit 2, writes the 48 kHz 0xF084/0xF025 presets and 0xF0B0 clock block,
 * and sets 0xD28E[1:0] = 2 directly. Parameter cfg is unused (main passes NULL) but kept for ABI. */
void audio_path_apply(unsigned char *cfg)
{
    cfg = cfg;
    XBYTE[0xF061] |= 0x50;                      /* S-only audio clock bits [6,4] */
    XBYTE[0xF084] = 0x40;                       /* default 48 kHz preset (note 96, note 97 s6) */
    XBYTE[0xF085] = 0x71;
    XBYTE[0xF086] = 0x02;
    XBYTE[0xF061] &= 0xCF;                      /* set 0xF061[5:4] = 2 */
    XBYTE[0xF061] |= 0x20;
    audio_clk_block_init();
    audio_f025_init();
    XBYTE[0xD28E] &= 0xFC;                      /* MS2130S direct RX audio route (0xD28E[1:0] = 2) */
    XBYTE[0xD28E] |= 0x02;
}

/* MEASURED B1:B7F1, 686 B, slot 46. Edited from src/ms2131s/hdmi_input.c:_usb_desc_stage:
 * calls spi_flash_init_api() directly (B1:BD3B, its sole caller in b30s). Initialises UVC
 * processing-unit defaults, programs PLL1 (mhz * 100, 150 MHz), patches USB VID/PID and
 * UTF-16LE product/audio strings from the flash header mirror (0x1FD4..0x1FFF), provisions
 * or reads the 8-digit serial at SPI flash 0x18040, starts USB, and enables EX0. */
void usb_desc_stage(unsigned char mhz, unsigned char with_serial)
{
    unsigned char desc_idx;
    unsigned char mux_save;
    unsigned char serial[SERIAL_LEN];

    pu_brightness[0] = PU_DEFAULT;              /* UVC PU defaults: 50 (0x0032 LE16) */
    pu_brightness[1] = 0;
    pu_contrast[0] = PU_DEFAULT;
    pu_contrast[1] = 0;
    pu_sat[0] = PU_DEFAULT;
    pu_sat[1] = 0;
    pu_hue[0] = PU_DEFAULT;
    pu_hue[1] = 0;

    v_1e93 = mhz;                               /* saved for direct-MJPEG frame_ticks */
    pixel_pll_program(PLL_INST_USB, mhz * 100);   /* PLL1 in 10 kHz units (150 MHz) */
    XBYTE[0xF005] &= ~0x40;                     /* S clears bit 6 (MS2131 sets it; note 97 s7) */

    /* Patch SuperSpeed and HighSpeed device descriptors from flash header if non-blank. */
    if (fh_vend_h != FLASH_BLANK || fh_vend_l != FLASH_BLANK) {
        device_desc_ss[DD_ID_VENDOR] = fh_vend_l;
        device_desc_ss[DD_ID_VENDOR + 1] = fh_vend_h;
        device_desc_hs[DD_ID_VENDOR] = fh_vend_l;
        device_desc_hs[DD_ID_VENDOR + 1] = fh_vend_h;
    }
    if (fh_prod_h != FLASH_BLANK || fh_prod_l != FLASH_BLANK) {
        device_desc_ss[DD_ID_PRODUCT] = fh_prod_l;
        device_desc_ss[DD_ID_PRODUCT + 1] = fh_prod_h;
        device_desc_hs[DD_ID_PRODUCT] = fh_prod_l;
        device_desc_hs[DD_ID_PRODUCT + 1] = fh_prod_h;
    }

    /* Stage USB video product strings: stock descriptors if blank, else expand ASCII to UTF-16LE. */
    if (fh_video[0] == FLASH_BLANK) {
        desc_idx = 0;
        while (desc_idx < stock_capture_ss[0]) {
            product_name_usb3_str2[desc_idx] = stock_capture_ss[desc_idx];
            desc_idx++;
        }
        desc_idx = 0;
        while (desc_idx < stock_capture_usb2[0]) {
            product_name_usb2[desc_idx] = stock_capture_usb2[desc_idx];
            desc_idx++;
        }
    } else {
        desc_idx = 1;
        while (desc_idx < fh_video[0]) {
            product_name_usb3_str2[2 * desc_idx] = fh_video[desc_idx];
            product_name_usb3_str2[2 * desc_idx + 1] = 0;
            product_name_usb2[2 * desc_idx] = fh_video[desc_idx];
            product_name_usb2[2 * desc_idx + 1] = 0;
            desc_idx++;
        }
        product_name_usb3_str2[0] = fh_video[0] * 2;
        product_name_usb3_str2[1] = USB_DT_STRING;
        product_name_usb2[0] = fh_video[0] * 2;
        product_name_usb2[1] = USB_DT_STRING;
    }

    /* Stage USB audio product strings: stock descriptors if blank, else expand ASCII to UTF-16LE. */
    if (fh_sound[0] == FLASH_BLANK) {
        desc_idx = 0;
        while (desc_idx < stock_audio_ss[0]) {
            str_audio_ss[desc_idx] = stock_audio_ss[desc_idx];
            desc_idx++;
        }
        desc_idx = 0;
        while (desc_idx < stock_audio_usb2[0]) {
            str_audio_usb2[desc_idx] = stock_audio_usb2[desc_idx];
            desc_idx++;
        }
    } else {
        desc_idx = 1;
        while (desc_idx < fh_sound[0]) {
            str_audio_ss[2 * desc_idx] = fh_sound[desc_idx];
            str_audio_ss[2 * desc_idx + 1] = 0;
            str_audio_usb2[2 * desc_idx] = fh_sound[desc_idx];
            str_audio_usb2[2 * desc_idx + 1] = 0;
            desc_idx++;
        }
        str_audio_ss[0] = fh_sound[0] * 2;
        str_audio_ss[1] = USB_DT_STRING;
        str_audio_usb2[0] = fh_sound[0] * 2;
        str_audio_usb2[1] = USB_DT_STRING;
    }

    /* Optional 8-digit SPI flash serial at 0x18040; blank flash is provisioned from config_desc. */
    if (with_serial) {
        mux_save = XBYTE[PIN_MUX];
        pin_mux_select(0);                      /* route GPIO2..5 to SPI NOR */
        spi_flash_init_api();
        spi_read(SERIAL_FLASH, SERIAL_LEN, serial);
        if (serial[0] == FLASH_BLANK) {
            pin_mux_select(1);
            ram_block_digits(serial);
            pin_mux_select(0);
            flash_write(SERIAL_FLASH, SERIAL_LEN, serial);
            spi_read(SERIAL_FLASH, SERIAL_LEN, serial);
        }

        /* USB3 string takes digits forward; USB2 string takes them in reverse order. */
        desc_idx = 0;
        while (desc_idx < SERIAL_LEN) {
            str_stock_serial_ss[2 + 2 * desc_idx] = serial[desc_idx] % 10 + '0';
            str_stock_serial_usb2[2 + 2 * desc_idx] = serial[SERIAL_LEN - 1 - desc_idx] % 10 + '0';
            desc_idx++;
        }

        XBYTE[PIN_MUX] = mux_save;
    }
    erase_pending = 0;
    hid_only = 0;
    XBYTE[0xF00B] |= 3;                         /* release USB controller reset bits [1:0] */
    usb_start();
    XBYTE[0xF016] |= 0x40;                      /* moved from serial_master_timing_apply on S (note 97 s7) */
    EX0 = 1;                                    /* enable external interrupt 0 (USB) */
}

/* MEASURED B1:B416 (128 B after _scaler_set_size B1:B396 in b30s). S-only Stage-1 decimation
 * preset selector (work/analysis/97-the-s-parts-first-map.md s13): maps (in->width - 1) /
 * out->width across 5 horizontal steps into S1_HDECIM (0xF604[5:2] = 0x04/08/10/20/30) and
 * (in->height - 1) / out->height across 4 vertical steps into S1_VDECIM_LO (0xF605[7:4])
 * and S1_VDECIM_HI (0xF606[7:2]). No-op if out->width or out->height is 0. */
void scaler_decim_set(struct frame_size *in, struct frame_size *out)
{
    unsigned char sel = 0;
    unsigned char ratio = 0;

    if (out->width == 0 || out->height == 0)
        return;
    ratio = (in->width - 1) / out->width;
    if (ratio < 1) sel = S1_HDECIM_1X;
    else if (ratio < 2) sel = S1_HDECIM_2X;
    else if (ratio < 4) sel = S1_HDECIM_4X;
    else if (ratio < 8) sel = S1_HDECIM_8X; else sel = S1_HDECIM_MAX;
    regModify(S1_HDECIM, S1_HDECIM_MASK, sel);
    ratio = (in->height - 1) / out->height;
    if (ratio < 1) {
        sel = 3;
        regModify(S1_VDECIM_LO, S1_VDECIM_LO_MASK, sel << S1_VDECIM_LO_SHIFT);
        sel = 0;
        regModify(S1_VDECIM_HI, S1_VDECIM_HI_MASK, sel << S1_VDECIM_HI_SHIFT);
    } else if (ratio < 4) {
        sel = 0;
        regModify(S1_VDECIM_LO, S1_VDECIM_LO_MASK, sel << S1_VDECIM_LO_SHIFT);
        sel = 0;
        regModify(S1_VDECIM_HI, S1_VDECIM_HI_MASK, sel << S1_VDECIM_HI_SHIFT);
    } else if (ratio < 8) {
        sel = 4;
        regModify(S1_VDECIM_LO, S1_VDECIM_LO_MASK, sel << S1_VDECIM_LO_SHIFT);
        sel = 2;
        regModify(S1_VDECIM_HI, S1_VDECIM_HI_MASK, sel << S1_VDECIM_HI_SHIFT);
    } else {
        sel = 4;
        regModify(S1_VDECIM_LO, S1_VDECIM_LO_MASK, sel << S1_VDECIM_LO_SHIFT);
        sel = 4;
        regModify(S1_VDECIM_HI, S1_VDECIM_HI_MASK, sel << S1_VDECIM_HI_SHIFT);
    }
}

/* MEASURED B1:B396 (b30s), 364 B (includes scaler_decim_set). Programs Stage-1 scaler input
 * and window dimensions (0xF610..0xF617), sets capture mode 0xF618[2:0] and auxiliary flags
 * 0xF06F[2:0] / 0xF11B[0] from fmt (3 = NV12, 2 = YUY2/scaled MJPEG, else RGB24/direct MJPEG;
 * work/analysis/97-the-s-parts-first-map.md s13), mirrors out->width to 0xF11C..0xF11D, and
 * tail-calls scaler_decim_set(in, out). Sole caller: scaler_window_apply. */
void scaler_set_size(struct frame_size *in, struct frame_size *out, unsigned char fmt)
{
    XBYTE[SCALER_IN_W]     = in->width;
    XBYTE[SCALER_IN_W + 1] = in->width >> 8;
    XBYTE[SCALER_IN_H]     = in->height;
    XBYTE[SCALER_IN_H + 1] = in->height >> 8;
    XBYTE[OUT_WIDTH]       = out->width;
    XBYTE[OUT_WIDTH + 1]   = out->width >> 8;
    XBYTE[OUT_HEIGHT]      = out->height;
    XBYTE[OUT_HEIGHT + 1]  = out->height >> 8;
    if (fmt == FMT_CODE_NV12) {                 /* NV12: capture mode 3 + 0xF06F bit 0 */
        regModify(0xF618, 0x07, 3);
        XBYTE[0xF06F] |= 0x01;
    } else if (fmt == FMT_CODE_YUV_SCALED) {    /* YUY2 / scaled MJPEG: mode 1 + 0xF11B bit 0 */
        regModify(0xF618, 0x07, 1);
        XBYTE[0xF06F] &= 0xF8;
        regSetBits(0xF11B, 0x01);
    } else {                                    /* RGB24 / direct MJPEG: mode 0 */
        regModify(0xF618, 0x07, 0);
        XBYTE[0xF06F] &= 0xF8;
        regClearBits(0xF11B, 0x01);
    }
    XBYTE[0xF11C] = out->width;                 /* output width mirror (note 97 s15) */
    XBYTE[0xF11D] = out->width >> 8;
    scaler_decim_set(in, out);
}

/* MEASURED B1:AAFB, 9 B. MS2131 hdmi_rx_front.c:rx_interlace_set, edited: S passes the flag to
 * sharpness_set (LCALL B1:C84F, 0xFC80 bit 0) and clears 0xFC85 bit 1 (CLR 05H at B1:AB02), where
 * MS2131 writes 0xF582 bit 6 and 0xF5A4 bit 2. The second call is a tail call LX51 dropped: its
 * callee follows at B1:AB04, which no call or jump names. */
void rx_interlace_set(bit on)
{
    sharpness_set(on);
    fc85_bit1_apply(0);
}

/* MEASURED B1:A82B, 14 B. S only: regModifyBool(0xFC85, 0x02, on), entered only by falling in
 * from rx_interlace_set, so always with 0. */
/* GUESS the name. */
void fc85_bit1_apply(bit on)
{
    regModifyBool(0xFC85, 0x02, on);
}

/* MEASURED B1:C673, 6 B. Verbatim b31s hdmi_input.c:sys_default_hdmi_vendor_specific_config. */
void sys_default_hdmi_vendor_specific_config(void)
{
    prev_info.video_format = HDMI_NO_ADD_FORMAT;
    prev_info.hdmi_vic = HDMI_4Kx2K_30HZ;
    prev_info.structure_3d = HDMI_FRAME_PACKING;
}

/* MEASURED B1:C679, 13 B. Verbatim b31s hdmi_input.c:sys_default_hdmi_audio_config. */
void sys_default_hdmi_audio_config(void)
{
    prev_info.audio_mode = HDMI_AUD_MODE_AUDIO_SAMPLE;
    prev_info.audio_rate = HDMI_AUD_RATE_48K;
    prev_info.audio_bits = HDMI_AUD_LENGTH_16BITS;
    prev_info.audio_channels = HDMI_AUD_2CH;
    prev_info.audio_speaker_locations = 0;
}

/* MEASURED B1:C657, 20 B. Verbatim b31s hdmi_input.c:sys_default_hdmi_video_config. */
void sys_default_hdmi_video_config(void)
{
    prev_info.vic = 0;
    prev_info.clk_rpt = HDMI_X1CLK;
    prev_info.scan_info = HDMI_OVERSCAN;
    prev_info.aspect_ratio = HDMI_16X9;
    prev_info.color_space = HDMI_RGB;
    prev_info.color_depth = HDMI_COLOR_DEPTH_8BIT;
    prev_info.colorimetry = 2;
}

/* MEASURED B1:B152, 219 B. MS2131 hdmi_input.c:_ram_block_digits */
/* ------------------------------------------------------------------ MS2131 0x8ED3, 201 bytes
 *
 * Sums and exclusive-ors the first 128 unsigned ints of the configuration descriptor
 * buffer and writes each 16 bit result out as four decimal digits: usb_desc_stage's serial
 * number for a blank flash.
 * acc starts from whatever the overlay slot holds; the image has no initialisation.
 */
void ram_block_digits(unsigned char *out)
{
    unsigned char idx;
    unsigned int acc;
    unsigned int *blk;

    blk = (unsigned int *)config_desc;

    for (idx = 0; idx < SERIAL_SUM_WORDS; idx++)
        acc += blk[idx];
    out[0] = acc % 10; acc /= 10;
    out[1] = acc % 10; acc /= 10;
    out[2] = acc % 10; acc /= 10;
    out[3] = acc % 10; acc /= 10;

    for (idx = 0; idx < SERIAL_SUM_WORDS; idx++)
        acc ^= blk[idx];
    out[4] = acc % 10; acc /= 10;
    out[5] = acc % 10; acc /= 10;
    out[6] = acc % 10; acc /= 10;
    out[7] = acc % 10; acc /= 10;
}

/* MEASURED B1:A784, 32 B. New in b30s (replaces edid_task; MS2130S has no HDMI TX or
 * downstream sink EDID passthrough). Polls RX 5V source presence via src_detected() and
 * mirrors changes onto RX HPD through hdmirx_hpd_config(src_det_last, NULL). */
void hpd_poll(void)
{
    bit det;

    det = src_detected();
    if (src_det_last != det) {
        src_det_last = det;
        hdmirx_hpd_config(src_det_last, (void *)0); /* NULL edid: toggle HPD only */
        field_28d6 = 0;
    }
}

/* MEASURED B1:A1A0, 284 B. MS2131 hdmi_input.c:_timing_differs */
/* ------------------------------------------------------------------ MS2131 0x797A, 274 bytes
 *
 * Returns 1 when two timing records differ in any compared field. Written as if/return:
 * `return a || b ...` builds JZ +3 / SETB C / SJMP / CLR C / RET under V9.56 where the
 * image has SETB C / RET / CLR C / RET; the if form builds the image's under both builds.
 */
bit timing_differs(struct video_timing *a, struct video_timing *b)
{
    if (a->polarity != b->polarity
        || a->htotal != b->htotal
        || a->vtotal != b->vtotal
        || a->hactive != b->hactive
        || a->vactive != b->vactive
        || a->hoffset != b->hoffset
        || a->voffset != b->voffset
        || a->hsyncwidth != b->hsyncwidth
        || a->vsyncwidth != b->vsyncwidth)
        return 1;
    return 0;
}

/* MEASURED B1:C0FD, 8 B. S only: video_mute_set with a byte argument, any nonzero mutes (ADD
 * A,#0FFH / MOV 04H,C, then LJMP B1:8B58); called by video_out_reapply (B1:C0AE) and
 * video_path_reapply (B1:C0FA). */
/* GUESS the name. */
void video_mute_byte(unsigned char on)
{
    video_mute_set(on);
}

/* MEASURED B1:8733, 93 B. Verbatim from src/ms2131s/hdmi_input.c:video_path_reapply.
 * Full capture pipeline rebuild: mutes output, waits one stream frame, reapplies input CSC
 * when locked (in_is_valid), recycles/stops the output path, reprograms format/scaler/PLL3
 * via frame_rate_apply, releases capture, waits one input frame plus one stream frame, and
 * unmutes if requested. */
void video_path_reapply(bit unmute)
{
    struct in_mode in_req;

    video_mute_set(1);
    spin2(1000 / stream_fps);                   /* wait 1 output frame for mute to settle */
    if (in_is_valid) {
        in_req.colour = prev_info.color_space;
        in_req.avi_pr = prev_info.clk_rpt;
        in_req.timing = &meas_timing_rec;
        input_colour_format_apply(&in_req, &hdmi_source_fmt);
    }
    output_recycle();
    frame_rate_apply();
    capture_release();
    if (in_vfreq_x100)
        spin2(1000 / (in_vfreq_x100 / 100));    /* wait 1 input frame */
    if (stream_fps)
        spin2(1000 / stream_fps);               /* wait 1 output frame */
    if (unmute)
        video_mute_byte(0);
}

/* MEASURED B1:A139, 2 B. Verbatim b31s hdmi_input.c:_video_brightness_set. */
void video_brightness_set(signed char val)
{
    brightness_apply(val);
}

/* MEASURED B1:A13B, 2 B. Verbatim b31s hdmi_input.c:_video_contrast_set. */
void video_contrast_set(unsigned char val)
{
    contrast_apply(val);
}

/* MEASURED B1:A13D, 2 B. Verbatim b31s hdmi_input.c:_video_hue_set. */
void video_hue_set(unsigned char val)
{
    hue_apply(val);
}

/* ---- The stage 2 scaler and output format switches, 0xF632..0xF637 (note 97 s13), and the
 * picture stage defaults. S only; each is a few regModify calls, written from the image. */
/* GUESS the names, by the registers and note 97's reading of them; the object: the callers'
 * (scaler_window_apply B1:9D78 and B1:9E2C, capture_release B1:C1FC, B1:A3E7, B1:98D5). */

/* MEASURED B1:BCF0, 66 B. New: two flags from sel (1: h only, 2: v only, 3: neither, else
 * both; the tests at B1:BCF4..B1:BCFE), then bit 7 of 0xF632 and of 0xF633. */
void s2_sizes_mode_set(unsigned char sel)
{
    bit h_en = 1;
    bit v_en = 1;

    switch (sel) {
    case 1: h_en = 1; v_en = 0; break;
    case 2: h_en = 0; v_en = 1; break;
    case 3: h_en = 0; v_en = 0; break;
    default: h_en = 1; v_en = 1; break;
    }
    regModifyBool(0xF632, 0x80, h_en);
    regModifyBool(0xF633, 0x80, v_en);
}

/* MEASURED B1:BDA5, 14 B. New. */
void out_fmt_bit2_set(bit on)
{
    regModifyBool(0xF636, 0x04, on);
}

/* MEASURED B1:BDB3, 16 B. New: the bit is the flag inverted (MOV R3,#0 / JB / MOV R3,#1). */
void out_fmt_bit1_clear(bit on)
{
    regModifyBool(0xF636, 0x02, !on);
}

/* MEASURED B1:A40A, 16 B. New: 0xF632 bit 1, set when the stage's input and output widths are
 * equal (the caller clears the flag on equal words, B1:A3FC..B1:A408). */
void s2_h_scale_enable(bit on)
{
    regModifyBool(0xF632, 0x02, !on);
}

/* MEASURED B1:BD45, 16 B. New: 0xF633 bit 1, the same for the heights (B1:A3D9..B1:A3E7). */
void s2_v_scale_enable(bit on)
{
    regModifyBool(0xF633, 0x02, !on);
}

/* MEASURED B1:BD32, 19 B. New: the last call is a jump LX51 dropped, B1:BD45 follows. */
void s2_defaults(void)
{
    s2_sizes_mode_set(0);
    out_fmt_bit1_clear(0);
    out_fmt_bit2_set(0);
    s2_h_scale_enable(1);
    s2_v_scale_enable(1);
}

/* MEASURED B1:B69D, 16 B. New: active-low LUMA_PROC (0xFC8E) bit 0 bypass (0 enables stage,
 * 1 bypasses). */
void luma_stage0_enable(bit on)
{
    regModifyBool(LUMA_PROC, 0x01, on ? 0 : 1);
}

/* MEASURED B1:B6AD, 6 B. New in b30s: wrapper into luma_stage0_enable (used by
 * frame_rate_apply to bypass picture processing on RGB-to-RGB24 pass-through). */
void video_luma_stage0_enable(bit on)
{
    luma_stage0_enable(on);
}

/* MEASURED B1:B6B3, 16 B. New: active-low LUMA_PROC (0xFC8E) bit 4 bypass (0 enables stage,
 * 1 bypasses). */
void luma_stage4_enable(bit on)
{
    regModifyBool(LUMA_PROC, 0x10, on ? 0 : 1);
}

/* MEASURED B1:B6C3, 6 B. New in b30s: wrapper into luma_stage4_enable (RGB-to-RGB24 bypass). */
void video_luma_stage4_enable(bit on)
{
    luma_stage4_enable(on);
}

/* MEASURED B1:B6C9, 16 B. New: active-low CHROMA_PROC (0xFC8F) bit 0 bypass (0 enables stage,
 * 1 bypasses). */
void chroma_stage0_enable(bit on)
{
    regModifyBool(CHROMA_PROC, 0x01, on ? 0 : 1);
}

/* MEASURED B1:B6D9, 6 B. New in b30s: wrapper into chroma_stage0_enable (RGB-to-RGB24 bypass). */
void video_chroma_stage0_enable(bit on)
{
    chroma_stage0_enable(on);
}

/* MEASURED B1:B658, 16 B. New: active-low CHROMA_PROC (0xFC8F) bit 4 bypass (0 enables stage,
 * 1 bypasses). */
void chroma_stage4_enable(bit on)
{
    regModifyBool(CHROMA_PROC, 0x10, on ? 0 : 1);
}

/* MEASURED B1:B668, 6 B. New in b30s: wrapper into chroma_stage4_enable (RGB-to-RGB24 bypass). */
void video_chroma_stage4_enable(bit on)
{
    chroma_stage4_enable(on);
}

/* MEASURED B1:B644, 20 B. Verbatim b31s hdmi_input.c:picture_proc_defaults. */
void picture_proc_defaults(void)
{
    XBYTE[0xFC84] = 0x7A;
    luma_stage0_enable(1);
    luma_stage4_enable(1);
    chroma_stage0_enable(1);
    chroma_stage4_enable(1);
}

/* MEASURED B1:B62B, 25 B. Verbatim b31s hdmi_input.c:_fcba_low_set. */
void fcba_low_set(unsigned char v)
{
    v = (v & 0x7F) > 0x10 ? 0x10 : v;
    regModify(0xFCBA, 0x1F, v);
}

/* MEASURED B1:B61D, 14 B. Verbatim b31s hdmi_input.c:_scaler_picture_init. */
void scaler_picture_init(unsigned char v)
{
    s2_defaults();
    picture_proc_defaults();
    fcba_low_set(v);
}

/* MEASURED B1:B618, 5 B. Verbatim b31s hdmi_input.c:scaler_picture_defaults. */
void scaler_picture_defaults(void)
{
    scaler_picture_init(in_arg_sts);
}

/* MEASURED B1:BDF3, 89 B. New: 0xF636 bits 5:3 from the format (0: 4, 2: 2, 3: 1, else 0)
 * and bit 6 set for format 4 alone, cleared first for all (B1:BDFC, B1:BE2F). Note 97 s13
 * has 0xF636 0x12 for YUY2 and MJPEG, 0x42 for NV12, 0x0A for RGB24. */
void out_format_set(unsigned char sel)
{
    unsigned char fmt_bits = 0;

    regClearBits(0xF636, 0x40);
    switch (sel) {
    case 0: fmt_bits = 4; break;
    case 2: fmt_bits = 2; break;
    case 3: fmt_bits = 1; break;
    case 4: fmt_bits = 0; regSetBits(0xF636, 0x40); break;
    default: fmt_bits = 0; break;
    }
    regModify(0xF636, 0x38, fmt_bits << 3);
}

/* MEASURED B1:BE74, 11 B. New. */
void out_f637_low_set(unsigned char v)
{
    regModify(0xF637, 0x07, v);
}

/* MEASURED B1:BE54, 32 B. New: bytes 1 and 2 of the block scaler_window_apply fills
 * (pix_clk_params, B1:9E2C); the second call is a jump LX51 dropped, B1:BE74 follows. */
void out_format_apply(unsigned char *params)
{
    out_format_set(params[1]);
    out_f637_low_set(params[2]);
}

/* MEASURED B1:9EB8, 48 B. New: sets 0xF620 bit 0 and waits for the bit to clear, 50 polls a
 * spin2(1) apart; 1 when it did. Note 97: the bit clears itself. */
bit otg_update_wait(void)
{
    bit done = 0;
    unsigned char polls = OTG_UPDATE_POLLS;

    regSetBits(0xF620, 0x01);
    do {
        if (!(XBYTE[0xF620] & 0x01)) {
            done = 1;
            break;
        }
        polls--;
        spin2(1);
    } while (polls);
    return done;
}

/* MEASURED B1:C651 (b30s), 3 B. MS2131 picture_defaults.c:intr_resume (LJMP C:0016
 * irq_enable). Bank-1 entry called at the end of main() bring-up to enable global IRQs. */
void intr_resume(void)
{
    irq_enable();
}

/* MEASURED B1:C083, 2 B, slot 48. Verbatim b31s hdmi_input.c:video_output_halt. */
void video_output_halt(void)
{
    video_output_mute();
    output_recycle();
}

/* MEASURED B1:A6CC, 19 B, slot 49. Verbatim b31s hdmi_input.c:video_output_resume. */
void video_output_resume(void)
{
    capture_release();
    if (in_vfreq_x100) {
        spin2(1000 / (in_vfreq_x100 / 100));
        spin2(1000 / (in_vfreq_x100 / 100));
        spin2(1000 / stream_fps);
    }
    video_mute_set(pic_mute_saved & PIC_MUTE_BIT);
}

/* MEASURED B1:D6FA, 3 B. MS2131 state_hook_off.c:hook_state_off, edited: the lib2027 branch's
 * text (LJMP B1:8B62). Slot 76 (LCALL C:02C0 at C:3949). */
/* GUESS this object for the two hooks: members.tsv's, by their slots inside its run. */
void hook_state_off(void)
{
    audio_mute_set();
}

/* MEASURED B1:B802, 2 B. MS2131 state_hook_on.c:hook_flag_on, edited: the lib2027 branch's
 * text (SJMP B1:B7FA); the MS2131 build's is empty. Slot 77, stream_state_sync's call while
 * alt_aud is nonzero (LCALL C:02C5 at C:3944). */
void hook_flag_on(void)
{
    audio_mute_clear();
}

/* ---- OTG output timing setters (B1:C7E3..B1:C846). S only, written from the image. */
/* GUESS the function names otg_htotal_set through otg_win1_vend_set and the window 2/1
 * numbering (follows out_timing_apply call order 0xF648..0xF64F then 0xF640..0xF647). */

/* MEASURED B1:C7E3, 9 B. New: OTG horizontal total (LE16). */
void otg_htotal_set(unsigned int v)
{
    XBYTE[OTG_HTOTAL] = v;
    XBYTE[OTG_HTOTAL + 1] = v >> 8;
}

/* MEASURED B1:C7EC, 9 B. New: OTG vertical total (LE16). */
void otg_vtotal_set(unsigned int v)
{
    XBYTE[OTG_VTOTAL] = v;
    XBYTE[OTG_VTOTAL + 1] = v >> 8;
}

/* MEASURED B1:C7F5, 9 B. New: OTG horizontal sync width (LE16). */
void otg_hsync_set(unsigned int v)
{
    XBYTE[OTG_HSYNC] = v;
    XBYTE[OTG_HSYNC + 1] = v >> 8;
}

/* MEASURED B1:C7FE, 9 B. New: OTG vertical sync width (LE16). */
void otg_vsync_set(unsigned int v)
{
    XBYTE[OTG_VSYNC] = v;
    XBYTE[OTG_VSYNC + 1] = v >> 8;
}

/* MEASURED B1:C807, 9 B. New: OTG window 2 horizontal start (LE16). */
void otg_win2_hstart_set(unsigned int v)
{
    XBYTE[OTG_WIN2_BASE + OTG_WIN_HSTART]     = v;
    XBYTE[OTG_WIN2_BASE + OTG_WIN_HSTART + 1] = v >> 8;
}

/* MEASURED B1:C810, 9 B. New: OTG window 2 horizontal end (LE16). */
void otg_win2_hend_set(unsigned int v)
{
    XBYTE[OTG_WIN2_BASE + OTG_WIN_HEND]     = v;
    XBYTE[OTG_WIN2_BASE + OTG_WIN_HEND + 1] = v >> 8;
}

/* MEASURED B1:C819, 9 B. New: OTG window 2 vertical start (LE16). */
void otg_win2_vstart_set(unsigned int v)
{
    XBYTE[OTG_WIN2_BASE + OTG_WIN_VSTART]     = v;
    XBYTE[OTG_WIN2_BASE + OTG_WIN_VSTART + 1] = v >> 8;
}

/* MEASURED B1:C822, 9 B. New: OTG window 2 vertical end (LE16). */
void otg_win2_vend_set(unsigned int v)
{
    XBYTE[OTG_WIN2_BASE + OTG_WIN_VEND]     = v;
    XBYTE[OTG_WIN2_BASE + OTG_WIN_VEND + 1] = v >> 8;
}

/* MEASURED B1:C82B, 9 B. New: OTG window 1 horizontal start (LE16). */
void otg_win1_hstart_set(unsigned int v)
{
    XBYTE[OTG_WIN1_BASE + OTG_WIN_HSTART]     = v;
    XBYTE[OTG_WIN1_BASE + OTG_WIN_HSTART + 1] = v >> 8;
}

/* MEASURED B1:C834, 9 B. New: OTG window 1 horizontal end (LE16). */
void otg_win1_hend_set(unsigned int v)
{
    XBYTE[OTG_WIN1_BASE + OTG_WIN_HEND]     = v;
    XBYTE[OTG_WIN1_BASE + OTG_WIN_HEND + 1] = v >> 8;
}

/* MEASURED B1:C83D, 9 B. New: OTG window 1 vertical start (LE16). */
void otg_win1_vstart_set(unsigned int v)
{
    XBYTE[OTG_WIN1_BASE + OTG_WIN_VSTART]     = v;
    XBYTE[OTG_WIN1_BASE + OTG_WIN_VSTART + 1] = v >> 8;
}

/* MEASURED B1:C846, 9 B. New: OTG window 1 vertical end (LE16). */
void otg_win1_vend_set(unsigned int v)
{
    XBYTE[OTG_WIN1_BASE + OTG_WIN_VEND]     = v;
    XBYTE[OTG_WIN1_BASE + OTG_WIN_VEND + 1] = v >> 8;
}

/* ---- Stage-2 scaler size and ratio setters (B1:BFB5..B1:C046). S only, written from the
 * image. */
/* GUESS the function names s2_in_size_set, s2_out_size_set and s2_scale_ratio_set; 0xF624
 * and 0xF628 are paired with SCALE_WIN_W (0xF622) and SCALE_WIN_H (0xF626). */

/* MEASURED B1:BFB5, 37 B. New: stage-2 scaler input size (0=H, 1=V, else both). */
void s2_in_size_set(unsigned char axis, unsigned int val)
{
    switch (axis) {
    case 0:
        XBYTE[SCALE_WIN_W] = val;
        XBYTE[SCALE_WIN_W + 1] = val >> 8;
        break;
    case 1:
        XBYTE[SCALE_WIN_H] = val;
        XBYTE[SCALE_WIN_H + 1] = val >> 8;
        break;
    default:
        XBYTE[SCALE_WIN_W] = val;
        XBYTE[SCALE_WIN_W + 1] = val >> 8;
        XBYTE[SCALE_WIN_H] = val;
        XBYTE[SCALE_WIN_H + 1] = val >> 8;
        break;
    }
}

/* MEASURED B1:BFE1, 37 B. New: stage-2 scaler output size (0=H, 1=V, else both). */
void s2_out_size_set(unsigned char axis, unsigned int val)
{
    switch (axis) {
    case 0:
        XBYTE[S2_OUT_W]     = val;
        XBYTE[S2_OUT_W + 1] = val >> 8;
        break;
    case 1:
        XBYTE[S2_OUT_H]     = val;
        XBYTE[S2_OUT_H + 1] = val >> 8;
        break;
    default:
        XBYTE[S2_OUT_W]     = val;
        XBYTE[S2_OUT_W + 1] = val >> 8;
        XBYTE[S2_OUT_H]     = val;
        XBYTE[S2_OUT_H + 1] = val >> 8;
        break;
    }
}

/* MEASURED B1:C006, 65 B. New: stage-2 Q12 scale ratio from 1000x ratio (4096000L signed
 * divide via ?C?SLDIV). */
void s2_scale_ratio_set(unsigned char axis, unsigned int r1000)
{
    unsigned int q12;

    q12 = SCALE_Q12_NUM / r1000;
    if (axis == 0) {
        XBYTE[HSCALE] = q12;
        XBYTE[HSCALE + 1] = q12 >> 8;
    } else if (axis == 1) {
        XBYTE[VSCALE] = q12;
        XBYTE[VSCALE + 1] = q12 >> 8;
    } else {
        XBYTE[HSCALE] = q12;
        XBYTE[HSCALE + 1] = q12 >> 8;
        XBYTE[VSCALE] = q12;
        XBYTE[VSCALE + 1] = q12 >> 8;
    }
}

/* ---- Window-block HAL leaves and helpers. S only, written from the image. */
/* GUESS the function names win_en_set, win_b7_set, f660_bit0_apply, win_pll2_rearm,
 * win_interlace_set, win_in_stride_set, win_buf_end_set and win_out_stride_set, and the
 * window register bit meanings beyond the active offset v_1e90. */

/* MEASURED B1:99AE, 12 B. New: window block enable bit 0 (0xF581 + v_1e90). */
void win_en_set(bit on)
{
    regModifyBool(WIN_REG(WIN_CTL1), WIN_CTL1_EN, on);
}

/* MEASURED B1:9A88, 10 B. New: window block 0xF58B + v_1e90 bit 7. */
void win_b7_set(bit on)
{
    regModifyBool(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN, on);
}

/* MEASURED B1:8843, 17 B. New: 0xF660 bit 0 control. */
void f660_bit0_apply(bit on)
{
    regModifyBool(0xF660, 0x01, on);
}

/* MEASURED B1:89F8, 36 B. Verbatim b31s hdmi_input.c:win_pll2_rearm. */
void win_pll2_rearm(void)
{
    win_en_set(0);
    win_b7_set(0);
    if ((PATH_MODE & PATH_MODE_DIRECT_DUAL) || (PATH_MODE & PATH_MODE_DIRECT_RING))
        pixel_pll_program(PLL_INST_SDRAM, alt_pll_f);
    else
        pixel_pll_program(PLL_INST_SDRAM, alt_pll_f);
    source_scan();
    rx_f500_bit0_set();
    win_en_set(1);
    win_b7_set(1);
}

/* MEASURED B1:CA43, 41 B. New: window block interlace bit (0xF582[6], plus 0xFE82[6] on
 * PATH_MODE & 0x10). */
void win_interlace_set(bit on)
{
    regModifyBool(WIN_REG(WIN_CTL2), WIN_CTL2_ILACE, on);
    if (VIDEO_PATH_MODE & PATH_MODE_NV12)
        regModifyBool(WIN_UV_REG(WIN_CTL2), WIN_CTL2_ILACE, on);
}

/* MEASURED B1:CA74, 41 B. New: window block input line stride (0xF597..0xF598, plus
 * 0xFE97..0xFE98 on XBYTE[0x1F00] & 0x10). */
void win_in_stride_set(unsigned int width)
{
    WIN_BYTE(WIN_IN_STRIDE_L) = (width + 1) >> 1;
    WIN_BYTE(WIN_IN_STRIDE_H) = ((width + 1) >> 1) >> 8;
    if (VIDEO_PATH_MODE & PATH_MODE_NV12) {
        WIN_UV_BYTE(WIN_IN_STRIDE_L) = (width + 1) >> 1;
        WIN_UV_BYTE(WIN_IN_STRIDE_H) = ((width + 1) >> 1) >> 8;
    }
}

/* MEASURED B1:C9C2, 60 B. New: 21-bit window buffer end address (0xF584..0xF586 + v_1e90),
 * using / 4 (?C?ULDIV) and a 16-bit cast for the low two bytes (block B1:C9FE). */
void win_buf_end_set(unsigned int width, unsigned int h_bytes)
{
    unsigned long end_addr;

    end_addr = ((unsigned long)width * h_bytes + 3) / 4 - 1;
    WIN_BYTE(WIN_BUF0_END_0) = (unsigned int)end_addr;
    WIN_BYTE(WIN_BUF0_END_1) = (unsigned int)end_addr >> 8;
    WIN_BYTE(WIN_BUF0_END_2) = (end_addr >> 16) & WIN_ADDR_HI_MASK;
}

/* MEASURED B1:CA9D, 78 B. New: window block output line stride (0xF599..0xF59A, plus
 * 0xFE99..0xFE9A on XBYTE[0x1F00] & 0x10) and 0xF5BE macroblock width on bit 0x02. */
void win_out_stride_set(unsigned int width)
{
    WIN_BYTE(WIN_OUT_STRIDE_L) = (width + 1) >> 1;
    WIN_BYTE(WIN_OUT_STRIDE_H) = ((width + 1) >> 1) >> 8;
    if (VIDEO_PATH_MODE & PATH_MODE_NV12) {
        WIN_UV_BYTE(WIN_OUT_STRIDE_L) = (width + 1) >> 1;
        WIN_UV_BYTE(WIN_OUT_STRIDE_H) = ((width + 1) >> 1) >> 8;
    }
    if (VIDEO_PATH_MODE & PATH_MODE_SCALER)
        WIN_BYTE(WIN_MB_WIDTH) = (width + 15) >> 4;
}

/* ---- Policy helpers (Cluster E). S only, written from the image. */
/* GUESS the function names scaler_differ_check, bandwidth_high_check, f664_set,
 * direct_mjpeg_vtotal_adjust and video_path_select, their parameter/local names, and the
 * role of 0xF664..0xF665 (unresolved in work/analysis/97-the-s-parts-first-map.md). */

/* MEASURED B1:B54D, 169 B. Edited from src/ms2131s/hdmi_input.c:scaler_differ_check: drops
 * the vfreq diff < 30 guard in both arms, raises the high-refresh vactive floor 720 -> 1080,
 * and adds cur_format != UVC_FMT_YUY2 in the second arm. Returns 1 when Stage-1 input width
 * must be halved (src.width /= 2, CAPTURE_CTL bit 5, 0xF06C bit 1 clear; note 97 s6). */
unsigned char scaler_differ_check(void)
{
    /* High pixel clock (>= 298 MHz, or >= 290 MHz YUV420): halve unless 1:1 non-NV12. */
    if (hdmi_source_fmt.pixclk >= PIXCLK_DIFF_298M ||
        (hdmi_source_fmt.pixclk >= PIXCLK_DIFF_290M && prev_info.color_space == HDMI_YUV420)) {
        if (out_timing.hactive == hdmi_source_fmt.hactive &&
            out_timing.vactive == hdmi_source_fmt.vactive &&
            cur_format != UVC_FMT_NV12)
            return 0;
        return 1;
    }

    /* High refresh (>= 65 Hz progressive >= 1080p -> >= 1280w): halve unless 1:1 MJPEG/RGB24. */
    if (hdmi_source_fmt.vfreq >= VFREQ_65HZ &&
        hdmi_source_fmt.vactive >= HEIGHT_FHD &&
        out_timing.hactive >= WIDTH_HD &&
        (hdmi_source_fmt.polarity & SYNC_PROGRESSIVE)) {
        if (out_timing.hactive == hdmi_source_fmt.hactive &&
            out_timing.vactive == hdmi_source_fmt.vactive &&
            cur_format != UVC_FMT_NV12 &&
            cur_format != UVC_FMT_YUY2)
            return 0;
        return 1;
    }

    return 0;
}

/* MEASURED B1:A8D3, 191 B. Edited from src/ms2131s/hdmi_input.c:bandwidth_high_check: NV12
 * arm drops out_timing.hactive > 1920 (keeps only vfreq > 6000 && hactive == 1920). Sets
 * stream_bw_high and returns 1 when output width/htotal must be halved (CAPTURE_CTL bit 6,
 * 0xF06C bit 2 clear; note 97 s6). */
unsigned char bandwidth_high_check(void)
{
    stream_bw_high = 0;
    /* High-rate MJPEG (>= 2560w or >= 120 fps): flag non-standard or <= 600p input modes. */
    if (cur_format == UVC_FMT_MJPEG &&
        (out_timing.hactive >= WIDTH_QHD || out_timing.vfreq >= VFREQ_120HZ)) {
        stream_bw_high = mode_not_in_table(&hdmi_source_fmt);
        if (hdmi_source_fmt.vactive <= HEIGHT_LOW_MAX)
            stream_bw_high = 1;
    }

    /* >= 65 Hz input into >= 2560w MJPEG: force half-width output and fallback path. */
    if (hdmi_source_fmt.vfreq >= VFREQ_65HZ &&
        out_timing.hactive >= WIDTH_QHD &&
        cur_format == UVC_FMT_MJPEG) {
        stream_bw_high = 1;
        return 1;
    }

    /* 1920w NV12 above 60 fps. */
    if (cur_format == UVC_FMT_NV12 &&
        out_timing.vfreq > VFREQ_60HZ &&
        out_timing.hactive == WIDTH_FHD)
        return 1;

    /* Scaled 4K MJPEG at >= 49.5 Hz input. */
    if (cur_format == UVC_FMT_MJPEG &&
        out_timing.hactive >= WIDTH_UHD &&
        hdmi_source_fmt.vfreq + VFREQ_ROUND_HALF >= VFREQ_50HZ &&
        out_timing.hactive != hdmi_source_fmt.hactive)
        return 1;

    return 0;
}

/* MEASURED B1:B2DA, 9 B. Verbatim from src/ms2131s/hdmi_input.c:_f664_set. Writes LE16
 * direct-MJPEG vertical delay value to 0xF664..0xF665 (role unresolved, note 97 s15). */
void f664_set(unsigned int v)
{
    XBYTE[0xF664] = v;
    XBYTE[0xF665] = v >> 8;
}

/* MEASURED B1:B19C, 318 B. Edited from src/ms2131s/hdmi_input.c:direct_mjpeg_vtotal_adjust:
 * adds the 2560-wide / 720-tall delay_lines = 19 override (B1:B2B7..B2D1). Called on scaled
 * direct-MJPEG paths (XBYTE[0x1F00] & 0x40) to rescale out_timing.vtotal to match the input
 * vertical ratio, clamp voffset within vertical blanking, and program 0xF664..0xF665. */
void direct_mjpeg_vtotal_adjust(void)
{
    unsigned int delay_lines = 0;

    out_timing.vtotal = (unsigned long)out_timing.vactive * hdmi_source_fmt.vtotal
                        / hdmi_source_fmt.vactive;
    if (out_timing.vtotal - out_timing.vactive <= out_timing.voffset + 2)
        out_timing.voffset = (out_timing.vtotal - out_timing.vactive) / 2;

    /* Estimate vertical phase offset between input and output active start, in output lines. */
    delay_lines = (unsigned int)((abs((int)(1000000UL / hdmi_source_fmt.vactive * hdmi_source_fmt.voffset) -
                                      (int)(1000000UL / out_timing.vactive * out_timing.voffset))
                                  / (1000000UL / out_timing.vtotal) + out_timing.vtotal)
                                 % out_timing.vtotal)
                  + out_timing.vactive / hdmi_source_fmt.vactive;

    if (out_timing.vactive >= hdmi_source_fmt.vactive)
        delay_lines += 6;
    else
        delay_lines += 0xAAAAU / (hdmi_source_fmt.hactive < out_timing.hactive
                                  ? hdmi_source_fmt.hactive : out_timing.hactive) - 3;

    if (hdmi_source_fmt.hactive == WIDTH_QHD && out_timing.vactive == HEIGHT_HD)
        delay_lines = 19;                       /* b30s special-case override */

    f664_set(delay_lines);
}

/* MEASURED B1:91DD, 822 B. Edited from src/ms2131s/hdmi_input.c:_video_path_select: MJPEG
 * fallback uses out_t->vactive < 720; NV12 clamps last_area to 1920x1080; RGB24 bypass
 * checks hactive <= 1920 && in_t->vfreq < 6500 (dropping abs < 30); YUY2 clamps last_area
 * to 1920x1080 in path_mode 2 (>30 fps >1080p 1:1 or scaled) and path_mode 1.
 *
 * Returns the path bitmask written to XBYTE[0x1F00] (note 97 s13):
 *   0x01 slow / no-input (0xF580 dual 0x100000) 0x02 scaler single buffer (0xF580)
 *   0x04/0x08 direct MJPEG (0xF860 dual 0x100000 / 0x200000 ring), OR'd with 0x20 (1:1) or 0x40 (scaled)
 *   0x10 NV12 dual-plane (0xF580 Y + 0xFE80 UV)  0x20 bypass (all window blocks off)
 * Sets *fmt_code_out: 1 = MJPEG 1:1, 2 = YUY2 / scaled MJPEG, 3 = NV12, 5 = RGB24. */
unsigned char video_path_select(struct video_timing *in_t,
                                struct video_timing *out_t,
                                unsigned char cur_fmt,
                                unsigned char *fmt_code_out)
{
    unsigned char path_mode = PATH_MODE_SCALER;
    unsigned char mjpeg_fallback = 0;

    if (fixed_video_sel != FLASH_BLANK && forced_vid_sel != FLASH_BLANK) {
        *fmt_code_out = forced_vid_sel;
        return fixed_video_sel;
    }

    if (cur_fmt == UVC_FMT_MJPEG) {
        if (out_t->vactive < HEIGHT_HD ||
            (in_t->polarity & SYNC_PROGRESSIVE) == 0 ||
            stream_bw_high == 1 ||
            in_t->vactive <= HEIGHT_LOW_MAX) {
            mjpeg_fallback = 1;                 /* fall back to YUY2/scaler path below */
        } else {
            if (out_t->hactive == in_t->hactive && out_t->vactive == in_t->vactive) {
                *fmt_code_out = FMT_CODE_MJPEG_1TO1;
                if (abs(in_t->vfreq - out_t->vfreq) < VFREQ_MATCH_TOL && out_t->vactive < HEIGHT_FHD) {
                    path_mode = PATH_MODE_BYPASS; /* 1:1 matched-rate <1080p: bypass */
                } else {
                    if (in_t->vfreq + VFREQ_NEAR_TOL >= out_t->vfreq)
                        path_mode = PATH_MODE_BYPASS | PATH_MODE_DIRECT_RING; /* 1:1 direct MJPEG 2M ring */
                    else
                        path_mode = PATH_MODE_BYPASS | PATH_MODE_DIRECT_DUAL; /* 1:1 direct MJPEG dual 1M */
                }
            } else {
                *fmt_code_out = FMT_CODE_YUV_SCALED;
                if (in_t->vfreq + VFREQ_NEAR_TOL >= out_t->vfreq)
                    path_mode = PATH_MODE_DIRECT_RING; /* scaled direct MJPEG 2M ring */
                else
                    path_mode = PATH_MODE_DIRECT_DUAL; /* scaled direct MJPEG dual 1M */
                path_mode |= PATH_MODE_DIRECT_SCALED;
            }
        }
    }

    if (cur_fmt == UVC_FMT_NV12) {
        *fmt_code_out = FMT_CODE_NV12;
        path_mode = PATH_MODE_NV12;             /* NV12 dual-plane SDRAM windows */
        if (out_t->hactive > WIDTH_FHD)
            last_area.width = WIDTH_FHD;
        if (out_t->vactive > HEIGHT_FHD)
            last_area.height = HEIGHT_FHD;
    }

    if (cur_fmt == UVC_FMT_RGB24) {
        *fmt_code_out = FMT_CODE_RGB24;
        if (out_t->hactive == in_t->hactive &&
            out_t->vactive == in_t->vactive &&
            (in_t->polarity & SYNC_PROGRESSIVE) &&
            out_t->hactive <= WIDTH_FHD &&
            in_t->vfreq < VFREQ_65HZ) {
            path_mode = PATH_MODE_BYPASS;       /* 1:1 <=1920w <65 Hz progressive: bypass */
        } else {
            if (in_t->vfreq + VFREQ_NEAR_TOL >= out_t->vfreq)
                path_mode = PATH_MODE_SCALER;   /* scaler single buffer */
            else
                path_mode = PATH_MODE_SLOW;     /* slow dual 1M buffers */
            if (out_t->hactive > WIDTH_HD)
                last_area.width = WIDTH_HD;
            if (out_t->vactive > HEIGHT_HD)
                last_area.height = HEIGHT_HD;
        }
    }

    if (cur_fmt == UVC_FMT_YUY2 || mjpeg_fallback == 1) {
        *fmt_code_out = FMT_CODE_YUV_SCALED;
        if (in_t->vfreq + VFREQ_NEAR_TOL >= out_t->vfreq) {
            path_mode = PATH_MODE_SCALER;       /* scaler path */
            if (cur_fmt == UVC_FMT_YUY2) {
                if ((out_t->vfreq > VFREQ_30HZ && out_t->vactive > HEIGHT_FHD &&
                     out_t->hactive == in_t->hactive && out_t->vactive == in_t->vactive) ||
                    (out_t->hactive != in_t->hactive || out_t->vactive != in_t->vactive)) {
                    if (out_t->hactive > WIDTH_FHD)
                        last_area.width = WIDTH_FHD;
                    if (out_t->vactive > HEIGHT_FHD)
                        last_area.height = HEIGHT_FHD;
                }
            }
        } else {
            path_mode = PATH_MODE_SLOW;         /* slow path (in_vfreq + 0.9 Hz < out_vfreq) */
            if (cur_fmt == UVC_FMT_YUY2) {
                if (out_t->hactive > WIDTH_FHD)
                    last_area.width = WIDTH_FHD;
                if (out_t->vactive > HEIGHT_FHD)
                    last_area.height = HEIGHT_FHD;
            }
        }
    }

    if (!in_is_valid && (VIDEO_PATH_MODE & PATH_MODE_NV12) == 0)
        path_mode = PATH_MODE_SLOW;             /* no input (non-NV12): force slow path */

    return path_mode;
}

/* MEASURED B1:C085 (b30s), 49 B. MS2131 hdmi_input.c:video_path_stop, edited for S: parks
 * capture and resets S-specific video-path controls (CAPTURE_CTL, 0xF04C, 0xF050, 0xF06C..
 * 0xF06F, 0xF008[2], 0xF065[0], 0xF136[3:2], 0xF660[0]), parks RX front end (0xF014 = 0x32,
 * UNIT_OFF bit 0, f5ed_f5cf_enable(0)), and applies S stop masks 0x07/0x80 to 0xF00B/F00C/
 * F003/F004 (work/analysis/97-the-s-parts-first-map.md s7). Called by video_output_halt and
 * video_path_reapply. */
void output_recycle(void)
{
    XBYTE[CAPTURE_CTL] &= CAPTURE_CTL_STOP_MASK; /* stop capture run / half-width / YUV420 bits */
    XBYTE[0xF04C] &= 0xF8;                      /* clear capture-enable and MJPEG/direct bits */
    XBYTE[0xF050] |= 0x01;                      /* hold capture path */
    XBYTE[0xF06C] &= ~0x01;                     /* reset S-specific path/scaler/CSC controls */
    XBYTE[0xF06C] |= 0x06;
    XBYTE[0xF06D] |= 0x20;
    XBYTE[0xF06E] &= 0xF8;
    XBYTE[0xF06F] &= 0xF0;
    XBYTE[0xF008] &= ~0x04;                     /* clear high-clock MJPEG flag */
    XBYTE[0xF065] &= ~0x01;
    regModify(0xF136, 0x0C, 0x00);
    f660_bit0_apply(0);
    XBYTE[0xF00B] &= ~0x20;
    rx_f5c0_bit0_set();
    XBYTE[0xF014] = 0x32;                       /* idle value before UNIT_OFF bit 0 (note 96) */
    XBYTE[UNIT_OFF] |= UNIT_OFF_0;
    delay_units(5);
    f5ed_f5cf_enable(0);
    XBYTE[0xF00B] &= 0x07;                      /* S stop masks (note 97 s7) */
    XBYTE[0xF00C] &= 0x80;
    XBYTE[0xF003] &= 0x07;
    XBYTE[0xF004] &= 0x80;
}

/* MEASURED B1:C112, 112 B. MS2131 scaler_input_stage.c:input_colour_format_apply, edited: S
 * drops the 2160-line pre-decimator, H-window, pixel repetition and CAPTURE_CTL mux, writes
 * the 2-bit CSC code to 0xF130[1:0] (LJMP B1:82C4), and in HDMI_YUV420 doubles only
 * out_timing->hactive and sets 0xF131 bit 5. Called by input_state_task and
 * video_path_reapply. */
void input_colour_format_apply(struct in_mode *cur_mode, struct video_timing *out_timing)
{
    u8 fmt_code = 1;

    *out_timing = *cur_mode->timing;
    switch (cur_mode->colour) {
    case HDMI_RGB:
        fmt_code = CSC_RGB;
        break;
    case HDMI_YCBCR444:
        fmt_code = CSC_YCBCR444;
        break;
    case HDMI_YCBCR422:
        fmt_code = CSC_YCBCR422;
        break;
    case HDMI_YUV420:
        fmt_code = CSC_BYPASS;
        out_timing->hactive *= 2;
        regSetBits(0xF131, 0x20);
        break;
    }
    regModify(0xF130, 0x03, fmt_code);
}

/* ---- Window-block path initializers and dispatcher (Cluster F). S only, written from the
 * image. */
/* GUESS the function names win_path_bypass_init, win_path_slow_init, win_path_scaler_init,
 * win_path_nv12_init, win_path_direct_mjpeg_init and video_path_hw_init, local/parameter
 * names, and control register bit roles beyond buffer address bounds. */

/* MEASURED B1:860F, 17 B. S only: disables all three window blocks (0xF860, 0xFE80, 0xF580)
 * and leaves v_1e90 at 0 for bypass paths. Tail-called from video_path_hw_init (B1:CC2D);
 * moved from reg_modify.c where s4 R5 placed it by callee regClearBits. */
void win_path_bypass_init(void)
{
    v_1e90 = WIN_OFF_DIRECT;
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
    v_1e90 = WIN_OFF_UV;
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
    v_1e90 = WIN_OFF_MAIN;
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
}

/* MEASURED B1:CB2C, 169 B. S only: disables 0xF860 and 0xFE80, configures 0xF580 for scaler
 * single-buffer mode (buffer end and enable completed later in scaler_window_apply),
 * branching on v_1e92 for 0xF5A4 / 0xF110..0xF119 setup. Tail-called from video_path_hw_init
 * (B1:CC13) for path 0x02. */
void win_path_scaler_init(void)
{
    v_1e90 = WIN_OFF_DIRECT;
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
    v_1e90 = WIN_OFF_UV;
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
    v_1e90 = WIN_OFF_MAIN;

    WIN_BYTE(WIN_CFG_3F) = 0x00;
    regModifyBool(WIN_REG(WIN_CTL1), WIN_CTL1_DUAL_BUF, 0);
    regModifyBool(WIN_REG(WIN_CTL_B), WIN_CTL_B_DUAL_BUF, 0);
    regModifyBool(WIN_REG(WIN_CFG_24), 0x04, 0);

    WIN_BYTE(WIN_CFG_03) = 0x0D;
    WIN_BYTE(WIN_CFG_0C) = 0x25;

    if (v_1e92 == 0) {
        WIN_BYTE(WIN_CFG_24) = 0x12;
        XBYTE[0xF119] = 0x00;
    } else {
        WIN_BYTE(WIN_CFG_24) = 0x02;
        XBYTE[0xF119] = 0x01;
        XBYTE[0xF112] = 0x27;
        regSetBits(WIN_REG(WIN_CFG_3D), 0x03);
        regClearBits(0xF110, 0x10);
    }

    WIN_BYTE(WIN_CFG_35)       = 0x80;
    WIN_BYTE(WIN_CFG_36)       = 0xF0;
    WIN_BYTE(WIN_BUF0_START_0) = 0x00;
    WIN_BYTE(WIN_BUF0_START_1) = 0x00;
    WIN_BYTE(WIN_BUF0_START_2) = 0x00;

    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_ACTIVE);
    regSetBits(CAPTURE_CTL, 0x01);
}

/* MEASURED B1:83F6, 526 B. S only: programs direct-MJPEG frame timer registers
 * 0xF141..0xF151 from 1000000UL / stream_fps * v_1e93, disables 0xF580 and 0xFE80, switches
 * v_1e90 to 0x02E0 (0xF860), configures either two 1 MB buffers (path bit 0x04) or one 2 MB
 * ring (path bit 0x08), and enables 0xF860 plus 0xF04C[2], 0xF004[4], 0xF00C[2]. Tail-called
 * from video_path_hw_init (B1:CC20). */
void win_path_direct_mjpeg_init(void)
{
    unsigned long frame_ticks = 1000000UL / stream_fps * v_1e93;
    unsigned long active_ticks = 0;
    unsigned int  margin_ticks = 0;

    if (v_1e93 > DIRECT_PLL_HI_MHZ)
        margin_ticks = DIRECT_MARGIN_HI;
    else
        margin_ticks = DIRECT_MARGIN_LO;

    active_ticks = frame_ticks - margin_ticks;

    v_1e90 = WIN_OFF_MAIN;
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
    v_1e90 = WIN_OFF_UV;
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
    v_1e90 = WIN_OFF_DIRECT;

    XBYTE[0xF141] = frame_ticks;
    XBYTE[0xF142] = frame_ticks >> 8;
    XBYTE[0xF143] = frame_ticks >> 16;
    XBYTE[0xF144] = frame_ticks >> 24;

    XBYTE[0xF145] = margin_ticks;
    XBYTE[0xF146] = margin_ticks >> 8;
    XBYTE[0xF147] = 0;
    XBYTE[0xF148] = 0;

    XBYTE[0xF149] = active_ticks;
    XBYTE[0xF14A] = active_ticks >> 8;
    XBYTE[0xF14B] = active_ticks >> 16;
    XBYTE[0xF14C] = active_ticks >> 24;

    XBYTE[0xF151] = 0x10;

    if (VIDEO_PATH_MODE & PATH_MODE_DIRECT_DUAL) {
        regModifyBool(WIN_REG(WIN_CTL1), WIN_CTL1_DUAL_BUF, 1);
        regModifyBool(WIN_REG(WIN_CTL_B), WIN_CTL_B_DUAL_BUF, 1);
        regModifyBool(WIN_REG(WIN_CFG_24), 0x04, 0);

        WIN_BYTE(WIN_CFG_24)       = 0x00;
        WIN_BYTE(WIN_BUF0_START_0) = 0x00;      /* 0x000000..0x0FFFFF */
        WIN_BYTE(WIN_BUF0_START_1) = 0x00;
        WIN_BYTE(WIN_BUF0_START_2) = 0x00;
        WIN_BYTE(WIN_BUF0_END_0)   = 0xFF;
        WIN_BYTE(WIN_BUF0_END_1)   = 0xFF;
        WIN_BYTE(WIN_BUF0_END_2)   = 0x0F;

        WIN_BYTE(WIN_BUF1_START_0) = 0x00;      /* 0x100000..0x1FFFFF */
        WIN_BYTE(WIN_BUF1_START_1) = 0x00;
        WIN_BYTE(WIN_BUF1_START_2) = 0x10;
        WIN_BYTE(WIN_BUF1_END_0)   = 0xFF;
        WIN_BYTE(WIN_BUF1_END_1)   = 0xFF;
        WIN_BYTE(WIN_BUF1_END_2)   = 0x1F;
        XBYTE[0xF14F] = 0x00;
    } else {
        regModifyBool(WIN_REG(WIN_CTL1), WIN_CTL1_DUAL_BUF, 0);
        regModifyBool(WIN_REG(WIN_CTL_B), WIN_CTL_B_DUAL_BUF, 0);
        regModifyBool(WIN_REG(WIN_CFG_24), 0x04, 0);

        WIN_BYTE(WIN_CFG_24)       = 0x00;
        WIN_BYTE(WIN_CFG_35)       = 0x80;
        WIN_BYTE(WIN_CFG_36)       = 0xF0;
        WIN_BYTE(WIN_BUF0_START_0) = 0x00;      /* 0x000000..0x1FFFFF */
        WIN_BYTE(WIN_BUF0_START_1) = 0x00;
        WIN_BYTE(WIN_BUF0_START_2) = 0x00;
        WIN_BYTE(WIN_BUF0_END_0)   = 0xFF;
        WIN_BYTE(WIN_BUF0_END_1)   = 0xFF;
        WIN_BYTE(WIN_BUF0_END_2)   = 0x1F;
        XBYTE[0xF14F] = 0x03;
    }

    WIN_BYTE(WIN_CFG_03) = 0x0D;
    WIN_BYTE(WIN_CFG_0C) = 0x25;
    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_ACTIVE);
    XBYTE[0xF04C] |= 0x04;
    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regSetBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
    XBYTE[0xF004] |= 0x10;
    XBYTE[0xF00C] |= 0x04;
}

/* MEASURED B1:CC01, 47 B. S only: dispatches XBYTE[0x1F00] path_flag to the active
 * window-block hardware initializer via five tail jumps. Called once from
 * scaler_window_apply (B1:9D75). */
void video_path_hw_init(unsigned char path_flag)
{
    if (path_flag & PATH_MODE_SLOW) {
        win_path_slow_init();
    } else if (path_flag & PATH_MODE_SCALER) {
        win_path_scaler_init();
    } else if ((path_flag & PATH_MODE_DIRECT_RING) || (path_flag & PATH_MODE_DIRECT_DUAL)) {
        win_path_direct_mjpeg_init();
    } else if (path_flag & PATH_MODE_NV12) {
        win_path_nv12_init();
    } else {
        win_path_bypass_init();
    }
}

/* MEASURED B1:82EB, 192 B. MS2131 frame_rate_mode.c:_frame_rate_mode, edited: S offsets all
 * window registers by v_1e90 (0xF58E + v_1e90, 0xF582 + v_1e90), adds PATH_MODE override arms
 * ahead of in_vf > out_vf (0x02 branches on v_1e92; 0x04 || 0x08 clears F58E[5,1] and
 * F582[7]; 0x10 clears both F58x and FE8x dual NV12 blocks), and keeps the final in_vf >
 * out_vf check. Called by scaler_window_apply (B1:9E5A) and frame_rate_apply (B1:A7DD). */
/* GUESS 0xF58E[5,1] and 0xF582[7] control window frame drop / sync lock; v_1e92 selects the
 * scaler-path mode. */
void frame_rate_mode(unsigned int in_vf, unsigned int out_vf)
{
    if (PATH_MODE & PATH_MODE_SCALER) {
        if (v_1e92 == 0) {
            regModify(WIN_REG(WIN_FR_CTL), WIN_FR_CTL_MASK, WIN_FR_CTL_MASK);
            regSetBits(WIN_REG(WIN_CTL2), WIN_CTL2_FR_SYNC);
        } else {
            regModify(WIN_REG(WIN_FR_CTL), WIN_FR_CTL_MASK, 0x00);
            regClearBits(WIN_REG(WIN_CTL2), WIN_CTL2_FR_SYNC);
        }
    } else if ((PATH_MODE & PATH_MODE_DIRECT_DUAL) || (PATH_MODE & PATH_MODE_DIRECT_RING)) {
        regModify(WIN_REG(WIN_FR_CTL), 0x20, 0x00);
        regClearBits(WIN_REG(WIN_FR_CTL), 0x02);
        regClearBits(WIN_REG(WIN_CTL2), WIN_CTL2_FR_SYNC);
    } else if (PATH_MODE & PATH_MODE_NV12) {
        regClearBits(WIN_REG(WIN_FR_CTL), WIN_FR_CTL_MASK);
        regClearBits(WIN_REG(WIN_CTL2), WIN_CTL2_FR_SYNC);
        regClearBits(WIN_UV_REG(WIN_FR_CTL), WIN_FR_CTL_MASK);
        regClearBits(WIN_UV_REG(WIN_CTL2), WIN_CTL2_FR_SYNC);
    } else if (in_vf > out_vf) {
        regSetBits(WIN_REG(WIN_FR_CTL), WIN_FR_CTL_MASK);
        regSetBits(WIN_REG(WIN_CTL2), WIN_CTL2_FR_SYNC);
    } else {
        regClearBits(WIN_REG(WIN_FR_CTL), WIN_FR_CTL_MASK);
        regClearBits(WIN_REG(WIN_CTL2), WIN_CTL2_FR_SYNC);
    }
}

/* MEASURED B1:A2BC, 334 B. MS2131 video_out_timing.c:_scaler_ratio_set, edited: S reads stage-2
 * mode bits 0xF632[7] and 0xF633[7] (direct in/out size setters s2_in_size_set/s2_out_size_set
 * when set, else Q12 ratio via s2_scale_ratio_set from two-step ratio = out * 1000; ratio /=
 * in), enables V/H scaling with s2_v_scale_enable and s2_h_scale_enable (tail call dropped by
 * LX51 into B1:A40A). Sole caller scaler_window_apply (B1:9E3F). */
/* GUESS 0xF632[7] and 0xF633[7] select direct in/out size mode over Q12 ratio mode; local
 * variable names h_size_mode, v_size_mode, ratio. */
void scaler_ratio_set(struct frame_size *in, struct frame_size *out)
{
    unsigned long ratio = SCALE_RATIO_UNITY;
    bit h_size_mode;
    bit v_size_mode;

    h_size_mode = (XBYTE[0xF632] & 0x80) >> 7;
    v_size_mode = (XBYTE[0xF633] & 0x80) >> 7;

    if (h_size_mode) {
        s2_in_size_set(0, in->width);
        s2_out_size_set(0, out->width);
    } else {
        if (out->width > in->width) {
            ratio = (unsigned long)out->width * SCALE_RATIO_UNITY;
            ratio /= in->width;
        } else {
            ratio = SCALE_RATIO_UNITY;
        }
        s2_scale_ratio_set(0, (unsigned int)ratio);
    }

    if (v_size_mode) {
        s2_in_size_set(1, in->height);
        s2_out_size_set(1, out->height);
    } else {
        if (out->height > in->height) {
            ratio = (unsigned long)out->height * SCALE_RATIO_UNITY;
            ratio /= in->height;
        } else {
            ratio = SCALE_RATIO_UNITY;
        }
        s2_scale_ratio_set(1, (unsigned int)ratio);
    }

    if (in->height == out->height)
        s2_v_scale_enable(0);
    else
        s2_v_scale_enable(1);
    if (in->width == out->width)
        s2_h_scale_enable(0);
    else
        s2_h_scale_enable(1);
}

/* MEASURED B1:8F81, 556 B. Verbatim from src/ms2131s/hdmi_input.c:scaler_window_apply.
 * Selects and initialises the active SDRAM window path (video_path_select -> XBYTE[0x1F00]
 * -> video_path_hw_init), programs Stage-1 scaler geometry (scaler_set_size), output format
 * (0xF636/0xF637 via out_format_apply), Stage-2 scaler (scaler_ratio_set), interlace and
 * frame-rate mode, per-format window strides (3/2x RGB24, 1/2x NV12, 1x YUY2/MJPEG) and
 * single-buffer end (path 0x02), then latches via f600_bit0_set + otg_update_wait
 * (work/analysis/97-the-s-parts-first-map.md s13). Sole caller: frame_rate_apply. */
void scaler_window_apply(void)
{
    struct frame_size src, dst, win;
    unsigned char fmt_code;
    unsigned char flags;

    fmt_code = FMT_CODE_YUV_SCALED;
    in_vfreq_x100 = hdmi_source_fmt.vfreq;
    flags = hdmi_source_fmt.polarity;
    if ((flags & SYNC_PROGRESSIVE) == 0)        /* interlaced: halve field rate and height */
        in_vfreq_x100 /= 2;

    src.width  = hdmi_source_fmt.hactive;
    src.height = hdmi_source_fmt.vactive;
    dst.width  = out_timing.hactive;
    dst.height = out_timing.vactive;

    if ((flags & SYNC_PROGRESSIVE) == 0)
        src.height /= 2;
    if (scaler_differ)                          /* 2:1 Stage-1 input width pre-halving */
        src.width /= 2;

    /* Intermediate window: min(src, dst), capped at win_max (2560x1440 on b30s). */
    win.width = src.width < dst.width ? src.width : dst.width;
    if (win.width > win_max.width)
        win.width = win_max.width;
    win.height = src.height < dst.height ? src.height : dst.height;
    if (win.height > win_max.height)
        win.height = win_max.height;

    last_area.width  = win.width;
    last_area.height = win.height;

    video_path_hw_init(VIDEO_PATH_MODE = video_path_select(&hdmi_source_fmt, &out_timing, cur_format, &fmt_code));
    scaler_picture_defaults();

    if (PATH_MODE & PATH_MODE_BYPASS) {         /* bypass path */
        XBYTE[0xF06C] |= 0x01;
    } else if (PATH_MODE & PATH_MODE_DIRECT_SCALED) { /* scaled direct MJPEG: unclamp win from win_max */
        XBYTE[0xF065] |= 0x01;
        f660_bit0_apply(1);
        win.width  = src.width < dst.width ? src.width : dst.width;
        win.height = src.height < dst.height ? src.height : dst.height;
    } else {                                    /* apply format-specific last_area cap */
        if (last_area.width < win.width)
            win.width = last_area.width;
        if (last_area.height < win.height)
            win.height = last_area.height;
    }

    scaler_set_size(&src, &win, fmt_code);

    /* Output format registers (0xF636/0xF637): NV12 -> (4,0), RGB24 -> (3,4), YUY2/MJPEG -> (2,1). */
    if (fmt_code == FMT_CODE_NV12) {
        pix_clk_params[1] = 4;
        pix_clk_params[2] = 0;
    } else if (fmt_code == FMT_CODE_RGB24) {
        pix_clk_params[1] = 3;
        pix_clk_params[2] = 4;
    } else {
        pix_clk_params[1] = 2;
        pix_clk_params[2] = 1;
    }
    out_format_apply(pix_clk_params);

    scaler_ratio_set(&win, &dst);
    if ((hdmi_source_fmt.polarity & SYNC_PROGRESSIVE) == 0)
        win_interlace_set(1);
    else
        win_interlace_set(0);
    frame_rate_mode(VFREQ_30HZ, VFREQ_60HZ);

    /* Window strides (in 2-byte units via (w+1)>>1) and single-buffer end for scaler path 0x02. */
    if (fmt_code == FMT_CODE_RGB24) {           /* RGB24: 3 bytes/px */
        win_in_stride_set((win.width / 2) * 3);
        win_out_stride_set((win.width / 2) * 3);
        if (VIDEO_PATH_MODE & PATH_MODE_SCALER) {
            win_buf_end_set(win.width, win.height * 3);
            win_en_set(1);
            win_b7_set(1);
        }
    } else if (fmt_code == FMT_CODE_NV12) {     /* NV12: half-width chroma stride (both Y/UV) */
        win_in_stride_set(win.width / 2);
        win_out_stride_set(win.width / 2);
    } else {                                    /* YUY2 / MJPEG: 2 bytes/px */
        win_in_stride_set(win.width);
        win_out_stride_set(win.width);
        if (VIDEO_PATH_MODE & PATH_MODE_SCALER) {
            win_buf_end_set(win.width, win.height * 2);
            win_en_set(1);
            win_b7_set(1);
        }
    }

    f600_bit0_set();
    otg_update_wait();
}

/* MEASURED B1:96C3, 958 B, slot 52. Edited from src/ms2131s/hdmi_input.c:frame_rate_apply:
 * drops YUY2 3840 30->25 fps cap, calls saturation_apply directly, restores 0xF130[1:0] from
 * prev_info.color_space after out_timing_apply, adds RGB24 + HDMI_RGB + in_is_valid bypass
 * (0xF136[3:2]=3, 0xF130[1:0]=1, disables all four luma/chroma stages and sharpness), and
 * clears 0xF136[3:2] in the YUY2/NV12 arm (work/analysis/97-the-s-parts-first-map.md s12, s13). */
void frame_rate_apply(void)
{
    unsigned int  pixclk = 0;
    unsigned long pclk_hz = 0;
    unsigned char csc = 1;

    /* Look up committed UVC frame dimensions and load format-specific PU gain set. */
    if (cur_format == UVC_FMT_MJPEG) {
        if (dwc->speed == USB_SPEED_SUPER) {
            out_timing.hactive = frames_mjpeg_ss[cur_frame - 1].width;
            out_timing.vactive = frames_mjpeg_ss[cur_frame - 1].height;
        } else {
            out_timing.hactive = frames_mjpeg_hs[cur_frame - 1].width;
            out_timing.vactive = frames_mjpeg_hs[cur_frame - 1].height;
        }
        vo_brightness = gain_brightness_mjpeg;
        vo_contrast   = gain_contrast_mjpeg;
        vo_saturation = gain_saturation_mjpeg;
        vo_tint       = gain_tint_mjpeg;
    } else if (cur_format == UVC_FMT_NV12) {
        if (dwc->speed == USB_SPEED_SUPER) {
            out_timing.hactive = frames_nv12_ss[cur_frame - 1].width;
            out_timing.vactive = frames_nv12_ss[cur_frame - 1].height;
        } else {
            out_timing.hactive = frames_nv12_hs[cur_frame - 1].width;
            out_timing.vactive = frames_nv12_hs[cur_frame - 1].height;
        }
        vo_brightness = gain_brightness_std_nv12;
        vo_contrast   = gain_cont_nv12;
        vo_saturation = gain_adj_chroma_nv12;
        vo_tint       = gain_tint_std_nv12;
    } else if (cur_format == UVC_FMT_RGB24) {
        if (dwc->speed == USB_SPEED_SUPER) {
            out_timing.hactive = frames_rgb24_ss[cur_frame - 1].width;
            out_timing.vactive = frames_rgb24_ss[cur_frame - 1].height;
        } else {
            out_timing.hactive = frames_rgb24_hs[cur_frame - 1].width;
            out_timing.vactive = frames_rgb24_hs[cur_frame - 1].height;
        }
        vo_brightness = gain_brightness_rgb;
        vo_contrast   = gain_contrast_rgb;
        vo_saturation = gain_adj_saturation_rgb;
        vo_tint       = gain_hue_rgb;
    } else {
        if (dwc->speed == USB_SPEED_SUPER) {
            out_timing.hactive = frames_yuy2_ss[cur_frame - 1].width;
            out_timing.vactive = frames_yuy2_ss[cur_frame - 1].height;
        } else {
            out_timing.hactive = frames_yuy2_hs[cur_frame - 1].width;
            out_timing.vactive = frames_yuy2_hs[cur_frame - 1].height;
        }
        vo_brightness = gain_brightness_yuv;
        vo_contrast   = gain_contrast_yuv;
        vo_saturation = gain_saturation_yuv;
        vo_tint       = gain_tint_yuv;
    }

    video_brightness_set(pu_brightness[0]);
    video_contrast_set(pu_contrast[0]);
    saturation_apply(pu_sat[0]);
    video_hue_set(pu_hue[0]);
    mode_lookup(&out_timing);
    out_timing.vfreq = stream_fps * 100;

    /* Determine input/output 2:1 half-width flags (CAPTURE_CTL bits 5,6 / 0xF06C bits 1,2). */
    scaler_differ = scaler_differ_check();
    bandwidth_high = bandwidth_high_check();
    if (bandwidth_high) {
        XBYTE[0xF06C] &= ~0x04;
        out_timing.hactive /= 2;
        XBYTE[CAPTURE_CTL] |= CAPTURE_CTL_HALF_OUT;
    }
    if (scaler_differ) {
        XBYTE[0xF06C] &= ~0x02;
        XBYTE[CAPTURE_CTL] |= CAPTURE_CTL_HALF_IN;
    }

    scaler_window_apply();
    frame_rate_mode(in_vfreq_x100, out_timing.vfreq);

    /* Compute PLL3 output pixel clock (Hz -> 10 kHz units; note 97 s12). */
    if (cur_format == UVC_FMT_NV12) {
        pclk_hz = (unsigned long)(out_timing.vtotal + out_timing.vactive / 2)
                  * out_timing.htotal * stream_fps;
    } else if (VIDEO_PATH_MODE & PATH_MODE_DIRECT_SCALED) { /* scaled direct MJPEG: track source vfreq */
        direct_mjpeg_vtotal_adjust();
        pclk_hz = (unsigned long)out_timing.htotal * out_timing.vtotal
                  * ((hdmi_source_fmt.vfreq + VFREQ_ROUND_HALF) / 100);
    } else {
        pclk_hz = (unsigned long)out_timing.htotal * out_timing.vtotal
                  * (out_timing.vfreq / 100);
    }

    pixclk = pclk_hz / 10000;
    /* 200 MHz ceiling for stream_bw_high or interlaced MJPEG. */
    if (pixclk > PIXCLK_CAP_200M && (stream_bw_high == 1 ||
        ((hdmi_source_fmt.polarity & SYNC_PROGRESSIVE) == 0 && cur_format == UVC_FMT_MJPEG)))
        pixclk = PIXCLK_CAP_200M;

    /* 40 MHz floor for MJPEG: widen htotal on slow/scaler (0x03) or direct-scaled (0x40) paths. */
    if (pixclk <= PIXCLK_FLOOR_40M && cur_format == UVC_FMT_MJPEG) {
        if (VIDEO_PATH_MODE & PATH_MODE_MAIN_MASK) {
            out_timing.htotal = PIXCLK_FLOOR_40M_HZ / stream_fps / out_timing.vtotal;
            pixclk = PIXCLK_FLOOR_40M;
        } else if (VIDEO_PATH_MODE & PATH_MODE_DIRECT_SCALED) {
            out_timing.htotal *= 2;
            pixclk = (unsigned long)out_timing.htotal * out_timing.vtotal
                     * ((hdmi_source_fmt.vfreq + VFREQ_ROUND_HALF) / 100) / 10000;
        }
    }

    if (pixclk > PIXCLK_MAX_600M_L)             /* 600 MHz PLL3 ceiling */
        pixclk = PIXCLK_MAX_600M;

    pixel_pll_program(PLL_INST_OUT_PIX, pixclk);
    if (bandwidth_high)
        out_timing.htotal /= 2;

    /* S-only 0xF008 bit 2 for high-clock MJPEG (>= 300 MHz, or >= 200 MHz 4:2:0 bypass; note 97 s7). */
    if (cur_format == UVC_FMT_MJPEG &&
        (((VIDEO_PATH_MODE & PATH_MODE_BYPASS) && prev_info.color_space == HDMI_YUV420 &&
          hdmi_source_fmt.pixclk >= PIXCLK_CAP_200M) ||
         pixclk >= PIXCLK_HI_300M)) {
        XBYTE[0xF008] |= 0x04;
    }

    out_timing_apply(&out_timing);

    /* b30s restores 0xF130[1:0] input colour code before output-format tweaks (note 97 s13). */
    switch (prev_info.color_space) {
    case HDMI_RGB:
        csc = CSC_RGB;
        break;
    case HDMI_YCBCR444:
        csc = CSC_YCBCR444;
        break;
    case HDMI_YCBCR422:
        csc = CSC_YCBCR422;
        break;
    case HDMI_YUV420:
        csc = CSC_BYPASS;
        break;
    }
    regModify(0xF130, 0x03, csc);

    if (cur_format == UVC_FMT_MJPEG) {
        XBYTE[0xF04C] |= 0x02;                  /* MJPEG output select */
        regModify(0xF136, 0x0C, 0x00);
        rx_interlace_set(0);
    } else {
        XBYTE[0xF04C] &= ~0x02;
        rx_interlace_set(1);
        if (cur_format == UVC_FMT_RGB24) {
            XBYTE[0xF06D] &= ~0x20;
            XBYTE[0xF06E] &= ~0x07;
            XBYTE[0xF06E] |= 0x02;
            if (prev_info.color_space == HDMI_RGB && in_is_valid) {
                /* b30s RGB-to-RGB24 direct pass-through: bypass CSC and luma/chroma stages. */
                regModify(0xF136, 0x0C, 0x0C);
                regModify(0xF130, 0x03, 0x01);
                video_luma_stage0_enable(0);
                video_luma_stage4_enable(0);
                video_chroma_stage0_enable(0);
                video_chroma_stage4_enable(0);
                rx_interlace_set(0);
            } else {
                regModify(0xF136, 0x0C, 0x08);
            }
        } else {
            regModify(0xF136, 0x0C, 0x00);
        }
    }
}

/* MEASURED B1:A5E9, 171 B. Verbatim from src/ms2131s/hdmi_input.c:capture_release.
 * Releases S capture clock/reset gates (0xF003/F004/F00B/F00C, 0xF050[0]), sets up the
 * MJPEG encoder with interrupts masked, raises CAPTURE_CTL run/YUV420 bits (plus fixed PLL5
 * for 4:2:0; note 97 s7, s12), waits input+output frame periods, latches OTG, sets 0xF04C[0]
 * and rearms PLL2/window (win_pll2_rearm), and re-arms MJPEG if streaming without input. */
void capture_release(void)
{
    unsigned char ea_saved;

    XBYTE[0xF003] |= 0xFC;                      /* S restart gate/reset masks (note 97 s7) */
    XBYTE[0xF004] |= 0x6F;
    XBYTE[0xF00B] |= 0xFC;
    XBYTE[0xF00C] |= 0x7B;
    XBYTE[0xF050] &= ~0x01;                     /* release capture path hold */

    if (cur_format == UVC_FMT_MJPEG) {
        ea_saved = EA;
        EA = 0;
        mjpeg_encoder_setup();
        EA = ea_saved;
    }

    if (!av_muted && (VIDEO_PATH_MODE & PATH_MODE_SCALER))
        XBYTE[CAPTURE_CTL] |= CAPTURE_CTL_SCALER_RUN; /* scaler path: unmuted capture enable */
    if ((PATH_MODE & PATH_MODE_SLOW) || (PATH_MODE & PATH_MODE_NV12))
        XBYTE[CAPTURE_CTL] |= CAPTURE_RUN;      /* slow or NV12 path: start capture */

    if (prev_info.color_space == HDMI_YUV420) {
        XBYTE[CAPTURE_CTL] |= CAPTURE_CTL_YUV420; /* 4:2:0 path flag + PLL5 fixed preset (note 97 s6) */
        pll_fixed_program(PLL_INST_YUV420);
    }

    if (in_vfreq_x100)
        spin2(1000 / (in_vfreq_x100 / 100));
    if (in_vfreq_x100)
        spin2(1000 / stream_fps);

    frame_count = 0;
    otg_update_wait();
    vs_halt_clear_again = 0;
    XBYTE[0xF04C] |= 0x01;                      /* enable capture stream output */
    win_pll2_rearm();

    if (cur_format == UVC_FMT_MJPEG && !in_is_valid) {
        /* No-signal MJPEG: re-arm encoder cleanly with 0xF04C[2:0] toggled off then on. */
        ea_saved = EA;
        XBYTE[0xF04C] &= 0xF8;
        EA = 0;
        mjpeg_encoder_setup();
        XBYTE[0xF04C] |= 0x03;
        EA = ea_saved;
    }
}

/* MEASURED B1:A999, 103 B, slot 53. Verbatim from src/ms2131s/hdmi_input.c:_hdcp_keys_set.
 * Loads built-in HDCP_KSV/HDCP_KEYS if either pointer is NULL, then initializes RX HDCP. */
void hdcp_keys_set(unsigned char *ksv, unsigned char *keys)
{
    if (ksv == (void *)0 || keys == (void *)0) {
        rx_ksv_ref = own_ksv_val;
        rx_key_ref = hdcp_dkeys;
    } else {
        rx_ksv_ref = ksv;
        rx_key_ref = keys;
    }
    hdmirx_hdcp_init(rx_ksv_ref, rx_key_ref);
}

/* MEASURED B1:C686, 24 B, slot 54. Edited from src/ms2131s/hdmi_input.c:_edid_install: drops
 * the fallback_edid_img copy (no TX EDID passthrough in MS2130S). */
void edid_install(unsigned char *edid)
{
    hdmi_rx_edid_config(edid, edid[EDID_EXT_COUNT]);
}

/* MEASURED B1:810F, 269 B, slot 55. Edited from src/ms2131s/hdmi_input.c:pixclk_monitor: on
 * signal loss inlines video_mute_byte(1) / XBYTE[0xF007] &= 0x7F / video_path_reapply(0)
 * instead of calling video_out_reapply (no HDMI TX in MS2130S). Polls CLK_CHANGE_ISTS,
 * samples the TMDS clock twice for 2% stability, runs rx_bringup on a valid clock (>= 5 MHz),
 * or tears down capture and restores default PHY settings on signal loss. */
void pixclk_monitor(void)
{
    unsigned int rate_now;
    unsigned int rate_prev;
    unsigned int bringup_state;

    if (!hdmi_rx_hdmi_interrupt_get_status(CLK_CHANGE_ISTS))
        return;

    audio_mute_set();
    video_mute_set(1);
    in_is_valid = 0;
    av_muted = 1;
    input_valid_ctr = 0;

    md_recheck_cnt = 0;
    memset(&hdmi_source_fmt, 0, sizeof hdmi_source_fmt);
    delay_units(250);
    delay_units(250);
    rate_prev = hdmirx_input_clk_get();
    delay_units(250);
    delay_units(250);
    rate_now = hdmirx_input_clk_get();

    if (rate_prev >= TMDS_CLK_MIN || rate_now >= TMDS_CLK_MIN) {
        if ((rate_now > rate_prev ? rate_now - rate_prev
                                  : rate_prev - rate_now) > rate_now / 50) {     /* 2 % */
            /* 1 and 2 are below TMDS_CLK_MIN (500): defer bring-up until clock settles. */
            if (hdmi_rx_hdmi_interrupt_get_status_ext(CLK_CHANGE_ISTS)) {
                rate_now = 1;
            } else {
                rate_now = 2;
                hdmi_rx_controller_reset(HDMI_RX_CTRL_MODET);
            }
        }
    }

    if (rate_now >= TMDS_CLK_MIN) {
        hdmi_rx_controller_hdcp_data_enable(0);
        ceavid_bit1_apply(0);
        hdmi_rx_controller_reset(HDMI_RX_CTRL_HDCP);
        bringup_state = rx_bringup(rate_now);
        /* 0x1001 is EQ_TRAIN_MID_RATE (clean 33..125 MHz link). */
        if ((bringup_state & SETTLE_CLK_CHANGE) == 0) {
            hdmi_rx_controller_hdcp_data_enable(1);
        }
        if (bringup_state != 0 && bringup_state != 0x1001) {
            /* Empty in vendor build; kept so C51 emits the surviving compare chain. */
        }
    } else {
        /* Signal lost / unstable: mute, clear CAPTURE_CTL bit 7, rebuild no-signal path. */
        video_mute_byte(1);
        XBYTE[CAPTURE_CTL] &= ~CAPTURE_CTL_SYNC_EN;
        video_path_reapply(0);
        hdmi_rx_controller_hdcp_data_enable(0);
        ceavid_bit1_apply(0);
        if (prev_hdmi_rate >= TMDS_CLK_MIN) {
            hdmi_rx_hdmi_interrupt_get_status(AKSV_RCV_ISTS);
            hdmi_rx_controller_reset(HDMI_RX_CTRL_HDMI);
            rx_phy_default();
        }
    }

    prev_hdmi_rate = rate_now;
}

/* MEASURED B1:8279, 1069 B, slot 56. Edited from src/ms2131s/hdmi_input.c:input_state_task:
 * calls hpd_poll() instead of edid_task(), drops TX CSC/HDMI mode/hd_tx_stop/iec958_fs_code,
 * uses video_path_reapply(0) on video InfoFrame changes, splits the 4-field audio InfoFrame
 * check after the PDEC checksum guard, and polls audio FIFO via hdmirx_audio_fifo_status_get
 * (slot 23). Main-loop HDMI RX state machine: returns 0 until a valid TMDS clock is settled,
 * 1 otherwise. */
bit input_state_task(void)
{
    unsigned long         vid_status;
    struct hdmi_info      cur_mode;
    unsigned long         fs_hz;
    unsigned char         polled_byte;
    unsigned int          phy_mode;
    struct video_timing   rx_timing;
    unsigned char         hdmi_vic_raw;
    unsigned long         acr_n;
    unsigned long         acr_cts;
    unsigned long         fs_acr;
    bit                   timing_ok;
    bit                   mode_restart;

    vid_status = 0;
    polled_byte = 0;
    timing_ok = 0;
    mode_restart = 0;
    hdmi_vic_raw = 0;
    hpd_poll();

    if (prev_hdmi_rate < TMDS_CLK_MIN) {
        md_recheck_cnt = 0;
        return 0;
    }
    if (hdmi_rx_hdmi_interrupt_get_status_ext(CLK_CHANGE_ISTS))
        return 0;

    /* Step RX PHY EQ preset on character errors; abort pass if clock moved. */
    phy_mode = phy_mode_step(prev_hdmi_rate);
    if ((phy_mode & PHY_MODE_STEPPED) != 0 && !in_is_valid) {
        if (input_valid_ctr >= RX_RETRY_RESET)
            input_valid_ctr = 0;
    }
    if ((phy_mode & SETTLE_CLK_CHANGE) != 0)
        return 0;
    if (!in_is_valid)
        md_recheck_cnt = 0;

    /* Watch MDT timing-change interrupts and run periodic timing recheck while locked. */
    vid_status = hdmi_rx_get_mdt_interrupt_status(MDT_USTB_ISTS | MDT_HACT_PIX_ISTS |
                                                  MDT_DE_ACTIVITY_ISTS | MDT_HS_ACT_ISTS);
    if (vid_status) {
        if (in_is_valid && !av_muted && (phy_mode & PHY_MODE_STEPPED) != 0 &&
            md_recheck_cnt == 0)
            md_recheck_cnt = 1;
        if (md_recheck_cnt == 0)
            mode_restart = 1;
    }

    if (md_recheck_cnt >= 1) {
        md_recheck_cnt++;
        if (md_recheck_cnt >= MDT_RECHECK_POLLS) {
            md_recheck_cnt = 1;
            if (hdmirx_input_timing_get(&rx_timing)) {
                if (timing_differs(&meas_timing_rec, &rx_timing))
                    mode_restart = 1;
            } else {
                mode_restart = 1;
            }
        }
    }

    /* Timing changed or lost: mute, clear PDEC events, and tear down active lock. */
    if (mode_restart) {
        audio_mute_set();
        video_mute_set(1);
        ceavid_bit1_apply(0);
        hdmirx_interrupt_get_and_clear(RX_INT_INDEX_PDEC, PDEC_ALL_ISTS, 1);
        av_muted = 1;
        input_valid_ctr = 0;
        if (in_is_valid) {
            in_is_valid = 0;
            video_mute_byte(1);
            XBYTE[CAPTURE_CTL] &= ~CAPTURE_CTL_SYNC_EN; /* clear CAPTURE_CTL bit 7 */
            video_path_reapply(0);
        }
    }

    /* Acquire initial lock after RX_STABLE_TIMEOUT clean polls. */
    if (!in_is_valid) {
        if (input_valid_ctr < RX_STABLE_TIMEOUT) {
            input_valid_ctr++;
            return 0;
        }
        timing_ok = hdmirx_input_timing_get(&meas_timing_rec);
        if (timing_ok) {
            in_is_valid = 1;
            av_muted = 1;
            asp_fault_held = 0;
            unmute_wait = 0;
            input_valid_ctr = 0;
            ceavid_bit1_apply(0);
            vid_status = hdmirx_interrupt_get_and_clear(RX_INT_INDEX_PDEC, PDEC_ALL_ISTS, 1);
            hdmirx_input_infoframe_get(&cur_mode);
            cur_mode.video_clk = prev_hdmi_rate;
            prev_info = cur_mode;

            /* Substitute SDK defaults for any InfoFrame not yet received. */
            if (!(vid_status & AVI_RCV_ISTS))
                sys_default_hdmi_video_config();
            if (!(vid_status & AIF_RCV_ISTS))
                sys_default_hdmi_audio_config();
            if (!(vid_status & VSI_RCV_ISTS))
                sys_default_hdmi_vendor_specific_config();

            hdmirx_video_config(&cur_mode);
            fs_hz = hdmirx_audio_config(1, prev_hdmi_rate);
            video_path_reapply(0);
            unmute_wait = 0;
        } else {
            input_valid_ctr = 0;
        }
    }

    /* Mute/unmute gate: hold muted on HDCP ASP errors or GCP AVMUTE; unmute after UNMUTE_POLLS. */
    if (in_is_valid) {
        if (unmute_wait < UNMUTE_POLLS)
            unmute_wait++;
        if ((hdmi_rx_hdmi_interrupt_get_status_ext(AKSV_RCV_ISTS) ||
             hdmi_rx_controller_hdcp_get_status()) &&
            pdec_asp_err_get() > ASP_ERR_LIMIT) {
            if (!av_muted) {
                av_muted = 1;
                audio_mute_set();
                video_mute_set(1);
            }
            if (asp_fault_held < ASP_ERR_POLLS) {
                asp_fault_held++;
                if (asp_fault_held == ASP_ERR_POLLS)
                    hdmi_rx_controller_reset(HDMI_RX_CTRL_VID);
            }
        } else {
            asp_fault_held = 0;
            if (hdmi_rx_controller_get_gcp_avmute()) {
                if (!av_muted) {
                    av_muted = 1;
                    audio_mute_set();
                    video_mute_set(1);
                }
            } else if (unmute_wait >= UNMUTE_POLLS && av_muted) {
                av_muted = 0;
                if (VIDEO_PATH_MODE & PATH_MODE_SCALER)
                    XBYTE[CAPTURE_CTL] |= CAPTURE_CTL_SCALER_RUN;
                video_mute_set(0);
                md_recheck_cnt = 1;
                audio_mute_clear();
            }
        }
    } else {
        unmute_wait = 0;
    }

    /* Track PDEC InfoFrame, ACR N/CTS, and audio FIFO status changes while locked. */
    if (in_is_valid) {
        vid_status = hdmirx_interrupt_get_and_clear(RX_INT_INDEX_PDEC, PDEC_ALL_ISTS, 1);
        if (vid_status & (AVI_CKS_CHG_ISTS | AIF_CKS_CHG_ISTS | VSI_CKS_CHG_ISTS)) {
            hdmirx_input_infoframe_get(&cur_mode);
            cur_mode.video_clk = prev_hdmi_rate;
            if (prev_info.hdmi_vic != cur_mode.hdmi_vic &&
                cur_mode.hdmi_vic == HDMI_4Kx2K_30HZ) {
                hdmi_vic_raw = (unsigned char)((read32(PDEC_VSI_PAYLOAD0) >> 8) & 0xFFUL);
                if (hdmi_vic_raw != 0 && hdmi_vic_raw != 1)
                    cur_mode.hdmi_vic = hdmi_vic_raw;
            }
            if (cur_mode.clk_rpt != prev_info.clk_rpt ||
                cur_mode.color_space != prev_info.color_space ||
                cur_mode.avi_q_yq != prev_info.avi_q_yq ||
                cur_mode.colorimetry != prev_info.colorimetry) {
                prev_info = cur_mode;
                video_output_mute();
                link_reapply(&cur_mode);
                fs_hz = hdmirx_audio_config(1, prev_hdmi_rate);
                video_path_reapply(0);
                video_mute_set(pic_mute_saved & PIC_MUTE_BIT);
            }
        }
        /* Separate audio InfoFrame change check (b30s splits this out of the CKS_CHG guard). */
        if (cur_mode.audio_channels != prev_info.audio_channels ||
            cur_mode.audio_rate != prev_info.audio_rate ||
            cur_mode.audio_bits != prev_info.audio_bits ||
            cur_mode.audio_speaker_locations != prev_info.audio_speaker_locations) {
            prev_info.audio_channels = cur_mode.audio_channels;
            prev_info.audio_rate = cur_mode.audio_rate;
            prev_info.audio_bits = cur_mode.audio_bits;
            prev_info.audio_speaker_locations = cur_mode.audio_speaker_locations;
            fs_hz = hdmirx_audio_config(1, prev_hdmi_rate);
        }
        if (vid_status & (ACR_CTS_CHG_ISTS | ACR_N_CHG_ISTS)) {
            acr_cts = read32(PDEC_ACR_CTS) & ACR_FIELD_MASK;
            acr_n = read32(PDEC_ACR_N) & ACR_FIELD_MASK;
            fs_acr = (unsigned long)prev_hdmi_rate * 100 / 128 * acr_n / acr_cts;
            if ((fs_acr > fs_hz ? fs_acr - fs_hz : fs_hz - fs_acr) > fs_hz / 50 ||
                (vid_status & ACR_N_CHG_ISTS)) {
                fs_hz = hdmirx_audio_config(1, prev_hdmi_rate);
            }
        } else {
            /* No ACR change: reset audio FIFO if threshold passed with underflow/overflow. */
            vid_status = hdmirx_audio_fifo_status_get();
            if ((vid_status & AFIF_THS_PASS_STS) &&
                (vid_status & (AFIF_UNDERFL_STS | AFIF_OVERFL_STS))) {
                hdmirx_audio_config(0, prev_hdmi_rate);
            }
        }
    }

    return 1;
}

/* MEASURED B1:8879, 229 B. Edited from src/ms2131s/hdmi_input.c:win_path_nv12_init: programs
 * RXF(0xF583) = 0x0A (was 0x0D) and RXF(0xF58C) = 0x2A (was 0x25) in both Y (0xF580) and UV
 * (0xFE80) window blocks (work/analysis/97-the-s-parts-first-map.md s5, s13). Disables
 * 0xF860, configures dual Y/UV SDRAM ring buffers, and restores v_1e90 = 0. */
void win_path_nv12_init(void)
{
    v_1e90 = WIN_OFF_DIRECT;                    /* disable direct-MJPEG window (0xF860) */
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);

    v_1e90 = WIN_OFF_MAIN;                      /* Y plane: window block 0xF580 */
    regModifyBool(WIN_REG(WIN_CTL1), WIN_CTL1_DUAL_BUF, 1);
    regModifyBool(WIN_REG(WIN_CTL_B), WIN_CTL_B_DUAL_BUF, 1);

    WIN_BYTE(WIN_BUF0_START_0) = 0x00;          /* Y buf 0: 0x000000..0x09FFFF */
    WIN_BYTE(WIN_BUF0_START_1) = 0x00;
    WIN_BYTE(WIN_BUF0_START_2) = 0x00;
    WIN_BYTE(WIN_BUF0_END_0)   = 0xFF;
    WIN_BYTE(WIN_BUF0_END_1)   = 0xFF;
    WIN_BYTE(WIN_BUF0_END_2)   = 0x09;

    WIN_BYTE(WIN_BUF1_START_0) = 0x00;          /* Y buf 1: 0x100000..0x19FFFF */
    WIN_BYTE(WIN_BUF1_START_1) = 0x00;
    WIN_BYTE(WIN_BUF1_START_2) = 0x10;
    WIN_BYTE(WIN_BUF1_END_0)   = 0xFF;
    WIN_BYTE(WIN_BUF1_END_1)   = 0xFF;
    WIN_BYTE(WIN_BUF1_END_2)   = 0x19;

    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_ACTIVE);
    WIN_BYTE(WIN_CFG_03) = 0x0A;                /* b30s NV12 tuning (MS2131S uses 0x0D/0x25) */
    WIN_BYTE(WIN_CFG_0C) = 0x2A;
    WIN_BYTE(WIN_CFG_24) = 0x00;
    WIN_BYTE(WIN_CFG_3F) = 0x07;
    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regSetBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);

    v_1e90 = WIN_OFF_UV;                        /* UV plane: window block 0xFE80 */
    regModifyBool(WIN_REG(WIN_CTL1), WIN_CTL1_DUAL_BUF, 1);
    regModifyBool(WIN_REG(WIN_CTL_B), WIN_CTL_B_DUAL_BUF, 1);

    WIN_BYTE(WIN_BUF0_START_0) = 0x00;          /* UV buf 0: 0x0A0000..0x0FFFFF */
    WIN_BYTE(WIN_BUF0_START_1) = 0x00;
    WIN_BYTE(WIN_BUF0_START_2) = 0x0A;
    WIN_BYTE(WIN_BUF0_END_0)   = 0xFF;
    WIN_BYTE(WIN_BUF0_END_1)   = 0xFF;
    WIN_BYTE(WIN_BUF0_END_2)   = 0x0F;

    WIN_BYTE(WIN_BUF1_START_0) = 0x00;          /* UV buf 1: 0x1A0000..0x1FFFFF */
    WIN_BYTE(WIN_BUF1_START_1) = 0x00;
    WIN_BYTE(WIN_BUF1_START_2) = 0x1A;
    WIN_BYTE(WIN_CFG_24)       = 0x01;
    WIN_BYTE(WIN_BUF1_END_0)   = 0xFF;
    WIN_BYTE(WIN_BUF1_END_1)   = 0xFF;
    WIN_BYTE(WIN_BUF1_END_2)   = 0x1F;

    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_ACTIVE);
    WIN_BYTE(WIN_CFG_03) = 0x0A;
    WIN_BYTE(WIN_CFG_0C) = 0x2A;
    regSetBits(WIN_REG(WIN_CFG_3D), 0x10);
    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regSetBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);

    v_1e90 = WIN_OFF_MAIN;                      /* restore default 0xF580 window base */
}

/* MEASURED B1:9BEE, 156 B. S only: disables 0xF860 and 0xFE80, configures 0xF580 with two
 * 1 MB frame buffers (0x000000..0x0FFFFF and 0x100000..0x1FFFFF), and enables the block and
 * CAPTURE_CTL bit 0. Tail-called from video_path_hw_init (B1:CC09) for path 0x01. */
void win_path_slow_init(void)
{
    v_1e90 = WIN_OFF_DIRECT;
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
    v_1e90 = WIN_OFF_UV;
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
    v_1e90 = WIN_OFF_MAIN;

    WIN_BYTE(WIN_CFG_3F) = 0x00;
    regModifyBool(WIN_REG(WIN_CTL1), WIN_CTL1_DUAL_BUF, 1);
    regModifyBool(WIN_REG(WIN_CTL_B), WIN_CTL_B_DUAL_BUF, 1);

    WIN_BYTE(WIN_CFG_03) = 0x0D;
    WIN_BYTE(WIN_CFG_0C) = 0x25;
    WIN_BYTE(WIN_CFG_24) = 0x00;

    WIN_BYTE(WIN_BUF0_START_0) = 0x00;          /* 0x000000 */
    WIN_BYTE(WIN_BUF0_START_1) = 0x00;
    WIN_BYTE(WIN_BUF0_START_2) = 0x00;
    WIN_BYTE(WIN_BUF0_END_0)   = 0xFF;          /* 0x0FFFFF */
    WIN_BYTE(WIN_BUF0_END_1)   = 0xFF;
    WIN_BYTE(WIN_BUF0_END_2)   = 0x0F;

    WIN_BYTE(WIN_BUF1_START_0) = 0x00;          /* 0x100000 */
    WIN_BYTE(WIN_BUF1_START_1) = 0x00;
    WIN_BYTE(WIN_BUF1_START_2) = 0x10;
    WIN_BYTE(WIN_BUF1_END_0)   = 0xFF;          /* 0x1FFFFF */
    WIN_BYTE(WIN_BUF1_END_1)   = 0xFF;
    WIN_BYTE(WIN_BUF1_END_2)   = 0x1F;

    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_ACTIVE);
    regSetBits(CAPTURE_CTL, 0x01);
    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regSetBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
}

/* MEASURED B1:C9B0, 18 B. MS2131 video_status.c:video_status_get, edited: the field register 0xF6EA is 0xFCBA in S, beside VIDEO_MUTE
 * (0xF6E9 -> 0xFCB9); with 0xF6EA C51 loads DPTR where b31s has INC DPTR */
/* ---- MS2131 0xEDC1. VIDEO_MUTE bit 0, the flag video_mute_set writes, in bit 7 over 0xF6EA[4:0],
 * the field video_status_set writes. video_restart saves the byte across its restart and
 * puts both back. The shift by 7 is why C51 emits
 * SWAP A and three RLC A rather than a rotate. */
unsigned char video_status_get(void)
{
    return (XBYTE[VIDEO_MUTE] << 7) | (XBYTE[0xFCBA] & 0x1F);
}

/* MEASURED B1:D010, 23 B. MS2131 in_format_enable.c:in_format_enable, edited: S sets 0xF131 bit
 * 3, 0xF130 bit 4 and 0xF135 bit 3 where MS2131 sets 0xF031 bit 0, 0xF030 bit 4 and 0xF03A bits
 * 3 and 1 (B1:D010-D024). Note 97 s5 gives F030 -> F130, F031 -> F131, F03A -> F135 from this
 * call pair alone and F131 bit 5 the 4:2:0 flag MS2131 keeps in F030, so MS2131's names stay
 * off these addresses. */
/* ---- MS2131 0xEABF. Once, from hdmi_input_start right after hdmirx_init; what each bit enables
 * is unknown. */
void in_format_enable(void)
{
    regSetBits(0xF131, 0x08);
    regSetBits(0xF130, 0x10);
    regSetBits(0xF135, 0x08);
}

/* MEASURED B1:8B58, 10 B. MS2131 scaler_f6e9_flag.c:_video_mute_set, edited: S takes a bit
 * (MOV C,04H / CLR A / RLC A in the block B1:DD65, SETB 04H at its callers B1:8B56 and
 * B1:C0B9); VIDEO_MUTE is 0xFCB9 in S (ms213x_regs.h). */
/* MS2131 0xF016. A tail call into regModifyBool; any nonzero on mutes. */
void video_mute_set(bit on)
{
    regModifyBool(VIDEO_MUTE, 0x01, on);
}

/* MEASURED B1:C285, 12 B. Verbatim b31s hdmi_input.c:video_output_mute. Stands below
 * input_state_task so C51 keeps the dead CLR A at B1:84DF after the long mask on
 * PDEC_VSI_PAYLOAD0. */
void video_output_mute(void)
{
    pic_mute_saved = video_status_get();
    video_mute_set(1);
}
