/* GUESS: the S object hdmi_input.c, bank 1 (work/link/b31s/groups.txt). Slotted members in
 * slot definition order (slots 69-82); of them those b31s-cal places EXACT, WEAK or RELOC
 * (work/decomp/b31s/cal.tsv), copied from src/ms2131 (block_enable_bit0.c, hdmi_input.c),
 * and those step 10 (M5, M6) wrote for S (origin.tsv). */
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
#ifdef MS2131S_ZNXC006
#define DTD_HBLANK_MIN  110
/* MEASURED X:0x3C18: HW register cleared on RX bringup/clock-loss and held high on AKSV. */
static unsigned char xdata aksv_3c18_reg _at_ 0x3C18;
#endif

typedef unsigned char u8;
typedef unsigned int  u16;

/* REMOVED BY THE LINKER, KEPT BY ?CO? SEGMENT: unreferenced code-space HDCP 1.x receiver
 * keyset (distinct from hdcp_keys.h, whose keys S places in XDATA as own_ksv_val / hdcp_dkeys
 * and MS2131 keeps in hdcp_strap.c or lib2027 hdmi_input.c); LX51 REMOVEUNUSED keeps
 * ?CO?HDMI_INPUT (321 B with the two 18 B VIC maps) alive as one segment. */
/* MEASURED C:24AE..25CA (285 B: 5 B KSV with popcount 20/40 + 40 x 7 B keys,
 * extracted from the user-supplied ROM into assets/<target>/hdcp_keys.h;
 * non-static so C51 emits them before function-local tables). */
unsigned char code hdcp_ksv[5] = HDCP_CODE_KSV;
unsigned char code hdcp_keys[280] = HDCP_CODE_KEYS;

/* MEASURED ?XD?HDMI_INPUT is 0x2000..0x28DC, 2269 B: records 109 to 167 (0 based) and every
 * MOV DPTR,#, generic pointer and ?C?COPY end into it (work/scratch/s14/H3/s_xref.tsv). */
/* INFERRED layout names. C51 orders a module's variables in each space by the sum of the
 * name's characters mod 127, ascending, on a tie the later first declaration first
 * (work/analysis/91); the names below are chosen to sort as the image's addresses do, and each
 * comment gives the image address. MS2131 names (src/ms2131/hdmi_input.c) where the S object is
 * the same variable and the name sorts. Renamed for the sort, the MS2131 name in the comment:
 * hdmi_source_fmt, input_valid_ctr, prev_hdmi_rate, product_name_usb3_str2; hdcp_dkeys and
 * own_ksv_val are hdcp_keys.h's arrays. Objects no instruction reads or writes are named by
 * address; the word in front of the address only sets their order. meas_timing_rec and
 * pix_clk_params are declared before the records and the other uninitialised objects after
 * them, which decides their ties. The initialised objects follow ?C_INITSEG's record order. */
/* MEASURED records 109 to 167 lie in 0x2000..0x28DC; 103 to 107 (0x1EA6, 0x1E9B) are
 * mjpeg_encoder.c's and ram_1e9b.c's: one XDATA segment per module (work/analysis/91). */
/* INFERRED the MS2131 objects by record order, size, value and readers. unmute_wait is 0x21DF:
 * the block B1:8B89 compares it with UNMUTE_POLLS (SUBB A,#0FH), and it sorts between rx_key_ref
 * and rx_ksv_ref as in MS2131; record 151, 0x2409, which record order alone gave it, has no
 * reader. The two 0x4E20 words both feed PLL slot 2 (LCALL B1:AB73 with R7 = 2):
 * slot2_start_rate in _hdmi_input_start (B1:9893), alt_pll_f in B1:9A92; MS2131 has one,
 * pll_slot2_freq. in_vfreq_x100 is 0x2423: scaler_window_apply stores it (B1:9C97), as
 * MS2131's. */
/* GUESS the names of S's own objects, by their users. */

/* MEASURED out_format_apply (B1:BE54) takes it by pointer and reads bytes 1 and 2
 * (out_format_set(p[1]), 0xF637 bits 2:0 = p[2]); scaler_window_apply sets bytes 1 and 2
 * (B1:9E06). Bytes 0 and 3 to 6 have no reader. */
unsigned char           xdata pix_clk_params[7];        /* 0x268D */
static struct video_timing xdata meas_timing_rec;       /* 0x21BB */

static unsigned char   *xdata rx_ksv_ref = 0;           /* 0x21E1 */
static unsigned char   *xdata rx_key_ref = 0;           /* 0x21DC */
static bit              src_det_last = 0;               /* 0x22.2 */
struct video_timing     xdata hdmi_source_fmt = {0};    /* 0x23E5, MS2131 in_timing */
struct video_timing     xdata out_timing = {0};         /* 0x240C */
/* MEASURED the next five and in_is_valid are not static in S: hdmi_input_start, slot 69
 * (merged from new_b19845.c in M8-3), clears them. */
unsigned int            xdata prev_hdmi_rate = 0;       /* 0x2645, MS2131 prev_rate */
bit                     in_is_valid = 0;                /* 0x22.4 */
bit                     av_muted = 1;                   /* 0x22.7 */
#ifdef MS2131S_ZNXC006
static bit              osd_scl_skip = 0;               /* z6 rec 123: BIT 0x13 (22.3), sum 7 */
#endif
unsigned char           xdata input_valid_ctr = 0;      /* 0x2643, MS2131 input_valid_cnt */
unsigned int            xdata asp_fault_held = 0;       /* 0x240A */
unsigned char           xdata md_recheck_cnt = 0;       /* 0x21D9 */
static struct frame_size xdata win_max = {1920, 1080};  /* 0x28D9 */
/* GUESS the window scaler_window_apply last set (B1:9D3D) */
struct frame_size       xdata last_area = {1920, 1080}; /* 0x21D2 */
unsigned char           xdata product_name_usb3_str2[64] = {0}; /* 0x264D, string 2, MS2131
                                                           product_name_ss */
unsigned char           xdata product_name_usb2[64] = {0}; /* 0x2896, string 5 */
unsigned char           xdata str_audio_ss[64] = {0};   /* 0x201A, string 4 */
unsigned char           xdata str_audio_usb2[64] = {0}; /* 0x2174, string 6 */
unsigned int            xdata alt_pll_f = 0x4E20;       /* 0x21D7 */
unsigned int            xdata slot2_start_rate = 0x4E20; /* 0x2018 */
/* INFERRED MS2131's pixel_clk_rate by record order and value; no reader in S */
unsigned int            xdata spare_2649 = 0x12C0;
/* GUESS B1:D6FD's verdict as frame_rate_apply keeps it (B1:A79B) */
unsigned char           xdata bandwidth_high = 0;       /* 0x21E0 */
/* GUESS B1:D7CD's verdict: 1 unless the received and driven timings agree (B1:A793) */
unsigned char           xdata scaler_differ = 0;        /* 0x2642 */
unsigned char           xdata vacant_2173 = 0;
/* GUESS B1:D6FD's own result (B1:D6FE, B1:D725) */
unsigned char           xdata stream_bw_high = 0;       /* 0x2625 */
/* GUESS two overrides B1:9F0A applies when neither is 0xFF (B1:9F19, B1:9F20) */
unsigned char           xdata fixed_video_sel = 0xFF;   /* 0x21DA */
unsigned char           xdata forced_vid_sel = 0xFF;    /* 0x23E4 */
/* GUESS the video mute state B1:C9B0 reads from 0xFCB9 (B1:8B6D), back to bit 0x04 at B1:DD8C */
unsigned char           xdata pic_mute_saved = 0;       /* 0x2641 */
/* MEASURED _hdmi_input_start's two byte record, MS2131's video status and LUT selector
 * (B1:9848, B1:9852) */
unsigned char           xdata in_arg_sts = 0;           /* 0x21B4 */
unsigned char           xdata cfg_lut_no = 0;           /* 0x2172 */
/* MEASURED equal to hdcp_keys.h, which MS2131 keeps in code; S in XDATA */
unsigned char           xdata own_ksv_val[5] = HDCP_KSV;        /* 0x21B6 */
unsigned char           xdata hdcp_dkeys[280] = HDCP_KEYS;      /* 0x205A */
static bit              hpd_level = 1;                  /* 0x22.6 */
static bit              untouched_flag_2 = 0;           /* 0x23.0 */
static bit              untouched_bit_1 = 0;            /* 0x22.3 */
static bit              untouched_bit_3 = 1;            /* 0x22.5 */
static struct edid_info xdata fallback_info = {        /* 0x23FA */
    1, 0, 2, 0x3A02, 0xFFFFA400, 0x9A, 0xFFFFA400, 0};
static unsigned char    xdata edid_service_state = 0;   /* 0x28D8 */
static struct { unsigned char ext, sum; } xdata edid_written = {0xFF, 0}; /* 0x2000 */
static unsigned char    xdata unplug_timeout = 0x46;    /* 0x2002, MS2131's UNPLUG_POLLS */
static unsigned char    xdata hpd_hold_countdown = 0x0A; /* 0x2003, MS2131's 0x28 */
static unsigned char    xdata edid_stale = 1;           /* 0x2004 */
/* INFERRED MS2131's phy_unlock_polls and the lib2027 branch's phy_steps by record order;
 * no reader in S */
unsigned char           xdata cell_2644 = 0;
unsigned char           xdata unknown_2409 = 0;
unsigned char           xdata untouched_21b5 = 0;
static unsigned char    xdata unmute_wait = 0;          /* 0x21DF */
unsigned char           xdata hole_21db = 5;
unsigned char           xdata as_21d6 = 2;
unsigned int            xdata half_2421 = 0;
unsigned int            xdata idle_2647 = 2;
unsigned int            xdata field_28d6 = 0;
unsigned int            xdata cell_2894 = 0;
unsigned int            xdata v_264b = 0;
unsigned int            xdata ax_21d0 = 0;
unsigned int            xdata gap2_2016 = 0;
unsigned int            xdata sz_2014 = 0xFFFF;
#ifdef MS2131S_ZNXC006
static struct edid_info xdata live_record;              /* z6 0x2007: declared after sz_2014, before aksv_hold_t (sum 23) */
#endif
unsigned int            xdata vz_263a = 0x1F;
unsigned int            xdata uz_263c = 0x1F;
unsigned int            xdata tz_263e = 0x1F;
#ifdef MS2131S_ZNXC006
static unsigned char    xdata aud_fc16_cnt = 0;         /* z6 rec 174: 0x28DC, sum 117 */
static unsigned char    xdata fc16_latched = 0;         /* z6 rec 175: 0x28D8, sum 108 */
static unsigned int     xdata aksv_hold_t = 0;          /* z6 rec 176: 0x2005, sum 23 */
unsigned char           xdata cell_2642 = 0;            /* z6 rec 177: 0x2642, sum 82 */
#else
unsigned char           xdata free_2640 = 0;

static struct edid_info  xdata live_record;             /* 0x2005 */
#endif
static unsigned char     xdata edid_src[512];           /* 0x21E4 */
unsigned int             xdata in_vfreq_x100;           /* 0x2423 */
/* MEASURED 512 B in S, MS2131 256: _edid_install copies 512 B there (?C?COPY, B1:90D7) */
unsigned char            xdata fallback_edid_img[512];  /* 0x2425 */
static struct hdmi_info  xdata prev_info;               /* 0x2626 */
static unsigned char     xdata edid_ram_img[512];       /* 0x2694 */

/* EDID 1.3 and CTA-861 layout */
#define EDID_BLOCK          128
#define EDID_DTD0           54          /* block 0: four 18 byte descriptors from here */
#define EDID_DTD_COUNT      4
#define EDID_EXT_COUNT      126         /* block 0 byte 126, number of extension blocks */
#define EDID_CHECKSUM       127
#define EDID_EXT1           0x80        /* first extension block */
#define EDID_EXT2           0x100
#define EDID_EXT3           0x180
#define EDID_TAG_BLOCK_MAP  0xF0
#define EDID_TAG_CEA        0x02
#define DTD_LEN             18
#define DTD_PIXCLK_HALVE    34000L      /* 10 kHz units: 340 MHz, the HDMI 1.4 TMDS ceiling */
#define DESC_RANGE_LIMITS   0xFD        /* display descriptor tag, byte 3 */
#define RANGE_MAX_PIXCLK    9           /* byte 9 of a range limits descriptor, 10 MHz units */
#define RANGE_PIXCLK_340    0x22
#define RANGE_PIXCLK_300    0x1E
#define CTA_FLAGS           3           /* byte 3: underscan, basic audio, YCbCr, native DTDs */
#define CTA_BASIC_AUDIO     0x40

/* edid_patch_image's mode, which cta_block_filter takes as cta_caps; edid_task passes
 * EDID_FIX_DVI_AUDIO | EDID_FIX_ADD_Y420, MS2131 EDID_FIX_DVI_AUDIO | EDID_FIX_AUDIO_2CH */
#define EDID_FIX_DVI_AUDIO  0x01        /* a DVI sink: one extension, basic audio claimed */
#define EDID_FIX_ADD_Y420   0x20        /* append a YCbCr 4:2:0 VDB for the remapped VICs */
#define EDID_FIX_NO_EXT     0x40        /* drop every extension */

/* Counts of edid_task's polls, whose period is the caller's. */
#define HPD_HOLD_POLLS      0x0A        /* hot plug held low after a new EDID; MS2131 0x28 */
#define UNPLUG_POLLS        0x46        /* sink absence before the ROM EDID takes over */
#define EDID_ST_READ        0           /* edid_service_state */
#define EDID_ST_IDLE        1
#define EDID_ST_HPD_HOLD    2
#define SERIAL_SUM_WORDS    0x80        /* ram_block_digits: 256 bytes of config_desc */
void          f600_bit0_set(void);
extern void          hdmirx_hdcp_init(unsigned char *ksv, unsigned char *key); /* B0:AC94 */
extern void          hdmi_rx_edid_config(unsigned char *buf, unsigned char ext); /* B0:97F6 */
extern bit           edid_read(unsigned char *edid, struct edid_info *info); /* B0:9841 */
extern bit           hd_tx_shell_hpd(void);                                 /* B0:AEDC */
extern bit           src_detected(void);                                    /* B0:ACBC */
extern void          hdmi_rx_controller_hpd_set(bit ready);                 /* B0:A7BC */
extern void          hd_tx_stop(void);                                      /* B0:AE63 */
extern void          hdmi_mode_apply(struct hdmi_info *m);                  /* B0:893F */
extern void          hd_tx_shell_video_mute_enable(bit enable);             /* B0:ADAE */
extern void          hd_tx_shell_audio_mute_enable(bit enable);             /* B0:ADB8 */

/* MEASURED the addresses below are the binds of this file's EXACT rows
 * (work/link/b31s/00-place.tsv). */
sfr IE = 0xA8;
sbit EA  = IE ^ 7;
sbit EX0 = IE ^ 0;
extern unsigned char xdata str_stock_serial_ss[];    /* 0x102C, string 3 */
extern unsigned char xdata str_stock_serial_usb2[];  /* 0x103E, string 7 */
#ifdef MS2131S_ZNXC006
extern unsigned char xdata stock_capture_ss[38];     /* z6 0x1DEE */
extern unsigned char xdata stock_capture_usb2[38];   /* z6 0x1E14 */
extern bit osd_logo_active;                          /* osd_logo.c, BIT 0x1D */
extern struct frame_size xdata osd_area;             /* osd_logo.c, X:28E4 */
extern unsigned int xdata osd_row_idx;               /* osd_logo.c, X:28E1 */
#else
extern unsigned char xdata stock_capture_ss[22];     /* 0x1074 */
extern unsigned char xdata stock_capture_usb2[22];   /* 0x108A */
#endif
extern unsigned char xdata stock_audio_ss[38];       /* 0x10A0 */
extern unsigned char xdata stock_audio_usb2[38];     /* 0x10E0 */
extern unsigned char xdata fh_vend_h;          /* 0x1FD4 */
extern unsigned char xdata fh_vend_l;          /* 0x1FD5 */
extern unsigned char xdata fh_prod_h;          /* 0x1FD6 */
extern unsigned char xdata fh_prod_l;          /* 0x1FD7 */
extern unsigned char xdata fh_video[16];       /* 0x1FE0 */
extern unsigned char xdata fh_sound[16];       /* 0x1FF0 */
/* MEASURED usb_desc_stage stores its first parameter there (B1:AE99); ram_1e90.c's record 97. */
extern unsigned char xdata v_1e93;             /* 0x1E93 */
/* MEASURED ram_1e90.c's records 95 and 96: window block offset from 0xF580 and mode flag. */
extern unsigned int  xdata v_1e90;             /* 0x1E90 */
extern unsigned char xdata v_1e92;             /* 0x1E92 */
/* MEASURED low byte of v_1e90 read first via pointer cast of the sum. */
#define RXF(reg)        (*(unsigned char volatile xdata *)((reg) + v_1e90))
/* MEASURED unallocated XDATA byte 0x1F00 holds the active path mode flags; win_pll2_rearm
 * (B1:9A9A) and capture_release (B1:C1BE) test two bits of one read without reloading, so the
 * pointer cast is non-volatile. */
#define VIDEO_PATH_MODE_ADDR    0x1F00
#define VIDEO_PATH_MODE         XBYTE[VIDEO_PATH_MODE_ADDR]
#define PATH_MODE               (*(unsigned char xdata *)VIDEO_PATH_MODE_ADDR)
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
extern unsigned char source_scan(void);                                     /* B1:C719 */
extern unsigned char mode_not_in_table(struct video_timing *p);             /* B1:D990 */
extern void          pixel_pll_program(unsigned char inst, unsigned int freq); /* B1:AB7A */
extern void          video_mute_set(bit on);                                /* B1:8B58 */
extern void          sharpness_set(bit on);                                 /* B1:C84F */
extern void          ceavid_bit1_apply(bit on);                             /* B0:AC7C */
extern data unsigned int   frame_count;                     /* 0x2B, housekeeping_and_timer0.c */
extern unsigned char xdata vs_halt_clear_again;             /* 0x12BC, usb_globals.c */
extern unsigned char xdata iec958_fs_code;                  /* 0x1EAE, ms7200.c */
extern void          pll_fixed_program(unsigned char inst); /* B1:CE82, pixel_clock_pll.c */
extern void          mjpeg_encoder_setup(void);             /* B1:C233, mjpeg_encoder.c */
/* GUESS the name capture_release (B1:C182, step 10 round 2 part H). */
void                 capture_release(void);                                 /* B1:C182 */
extern unsigned int  hdmirx_input_clk_get(void);
extern unsigned int  rx_bringup(unsigned int freq);
extern char          rx_phy_default(void);
extern unsigned int  phy_mode_step(unsigned int rate);                      /* B0:A696 */
extern bit           hdmirx_input_timing_get(struct video_timing *p);       /* B0:8FEE */
extern unsigned long hdmirx_interrupt_get_and_clear(unsigned char index, unsigned long flag,
                                                    bit clr);               /* B0:926F */
extern void          hdmirx_video_config(struct hdmi_info *info);           /* B0:9FC6 */
extern unsigned long hdmirx_audio_config(bit clk_change, unsigned int tmds_clk); /* B0:9020 */
extern void          hdmirx_input_infoframe_get(struct hdmi_info *info);    /* B0:901D */
extern unsigned char hdmi_rx_get_audio_fifo_status(void);                   /* B0:9263 */
extern void          link_reapply(struct hdmi_info *info);                  /* B0:ACB1 */
extern void          csc_config(unsigned char cs_in, unsigned char cs_out,
                                unsigned char clk_rpt);                     /* B0:AE8F */
extern void          iec_fs_apply(unsigned char fs);                        /* B0:8FF0 */
extern unsigned char hdmi_rx_controller_hdcp_get_status(void);              /* B0:A7F6 */
/* MEASURED pdec_asp_err_get is declared unsigned int: the compare at B1:8885 is 16-bit (R6:R7),
 * as MS2131 hdmi_input.c. */
extern unsigned int  pdec_asp_err_get(void);                                /* B0:A872 */
extern bit           hdmi_rx_controller_get_gcp_avmute(void);               /* B0:A9DA */
extern signed   char xdata gain_brightness_yuv;        /* 0x1109, video_out_timing.c */
extern unsigned char xdata gain_contrast_yuv;          /* 0x1114 */
extern unsigned char xdata gain_saturation_yuv;        /* 0x110F */
extern signed   char xdata gain_tint_yuv;              /* 0x110A */
extern signed   char xdata gain_brightness_std_nv12;   /* 0x110D */
extern unsigned char xdata gain_cont_nv12;             /* 0x1117 */
extern unsigned char xdata gain_adj_chroma_nv12;       /* 0x1112 */
extern signed   char xdata gain_tint_std_nv12;         /* 0x110E */
extern signed   char xdata gain_brightness_rgb;        /* 0x1116 */
extern unsigned char xdata gain_contrast_rgb;          /* 0x110B */
extern unsigned char xdata gain_adj_saturation_rgb;    /* 0x1106 */
extern signed   char xdata gain_hue_rgb;               /* 0x1118 */
extern signed   char xdata gain_brightness_mjpeg;      /* 0x1110 */
extern unsigned char xdata gain_contrast_mjpeg;        /* 0x1119 */
extern unsigned char xdata gain_saturation_mjpeg;      /* 0x1115 */
extern signed   char xdata gain_tint_mjpeg;            /* 0x1111 */
extern void          mode_lookup(struct video_timing *p);                   /* B1:D91B */
extern void          out_timing_apply(struct video_timing *t);              /* B1:A491 */
extern void          pin_mux_select(unsigned char sel);                     /* B1:B263 */
extern void          spi_flash_master_init(void);                           /* C:7F95 */

/* vic is the mode the sink advertises, sub the one this chip substitutes for it. */
struct vic_sub { u8 vic, sub, seen; };

#define CTA_DTD_OFFSET      2           /* CTA block byte 2: where the DTDs start */
#define CTA_Y444            0x20
#define CTA_Y422            0x10
#define CTA_YCC             (CTA_Y444 | CTA_Y422)
#define CTA_DATA            4           /* first data block */
#define CTA_DTD_MAX         6
#define CTA_TAG_MASK        0xe0        /* data block header: tag in [7:5], length in [4:0] */
#define CTA_TAG_SHIFT       5
#define CTA_LEN_MASK        0x1f
#define CTA_TAG_AUDIO       1
#define CTA_TAG_VIDEO       2
#define CTA_TAG_VENDOR      3
#define CTA_TAG_SPEAKER     4
#define CTA_TAG_VESA_DTC    5
#define CTA_TAG_EXTENDED    7
#define CTA_EXT_VIDEO_CAP   0           /* extended tag codes, CTA-861 */
#define CTA_EXT_VSVDB       1
#define CTA_EXT_COLORIMETRY 5
#define CTA_EXT_MISC_AUDIO  16          /* reserved for CTA miscellaneous audio fields */
#define CTA_EXT_VSADB       17          /* vendor specific audio */
#define CTA_EXT_Y420_VDB    0x0e        /* YCbCr 4:2:0 video data block */
#define SAD_FMT_MASK        0x78        /* SAD byte 0: [6:3] audio format code */
#define SAD_FMT_LPCM        0x08
#define SAD_MAX_CH_KEEP     0xf8        /* SAD byte 1: [2:0] max channels less one */
#define SAD_LEN             3           /* CTA-861 Short Audio Descriptor size */
#define VIC_SUB_COUNT       6           /* 4K50/60 -> 4K25/30 substitution entries */
#define VIC_NATIVE_MASK     0x7f        /* SVD bit 7 flags a native VIC 1..64 */
#define VIC_SVD_PLAIN       64
#define VIC_LAST_KEPT       95          /* 3840x2160p30; the 4K p50 and p60 VICs follow */
#define HDMI_OUI_0          0x03        /* IEEE OUI 00-0C-03, HDMI Licensing, LSB first */
#define HDMI_OUI_1          0x0c
#define HDMI_OUI_2          0x00
#define VSDB_DC_FLAGS       6           /* AI, DC_48/36/30bit, DC_Y444, ..., DVI_Dual */
#define VSDB_DC_KEEP        0x87        /* drops DC_48bit, DC_36bit, DC_30bit, DC_Y444 */
#define VSDB_MAX_TMDS       7           /* 5 MHz units */
#define VSDB_TMDS_340       0x44
#define VSDB_TMDS_300       0x3c
#define EDID_FIX_AUDIO_2CH  0x02        /* first SAD capped at 2 channels */
#define EDID_FIX_AUDIO_6CH  0x04
#define EDID_FIX_AUDIO_8CH  0x08
#define EDID_FIX_NO_DC      0x10        /* drop the VSDB deep colour flags */

/* usb_desc_stage */
#define PU_DEFAULT          50          /* UVC processing unit controls, 16 bit LE */
#define FLASH_BLANK         0xff
#define DD_ID_VENDOR        8           /* device descriptor idVendor, LE */
#define DD_ID_PRODUCT       10
/* MEASURED S reads and writes the serial at 0x18040 (R4..R7 = 00 01 80 40 through the blocks
 * B1:B2B0 and B1:B28B), MS2131 at 0xFC40. */
#define SERIAL_FLASH        0x18040L    /* eight serial bytes, one digit each mod 10 */
#define SERIAL_LEN          8
#define TMDS_CLK_MIN        500         /* 10 kHz units, the SDK sample's no-signal floor */
/* MEASURED the PLL instance usb_desc_stage programs (MOV R7,#01H at B1:AEA5). */
#define PLL_INST_USB        1
#define PLL_INST_SDRAM      2           /* PLL2 (0xD180): 200 MHz */
#define PLL_INST_OUT_PIX    3           /* PLL3 (0xD1C0): output raster pixel clock */
#define PLL_INST_YUV420     5           /* PLL5 (0xD240): fixed preset for HDMI YUV420 */
#define UNIT_OFF_0          0x01
#define UNIT_OFF_2          0x04
#define UNIT_OFF_4          0x10
#define CAPTURE_RUN         0x03
#define CAPTURE_CTL_STOP_MASK 0x0C
#define CAPTURE_CTL_YUV420  0x10
#define CAPTURE_CTL_HALF_IN 0x20        /* stage-1 input width pre-halving (scaler_differ) */
#define CAPTURE_CTL_HALF_OUT 0x40       /* output width/htotal halving (bandwidth_high) */
#define CAPTURE_CTL_SYNC_EN 0x80        /* cleared on signal loss; set with CAPTURE_RUN on scaler */
#define CAPTURE_CTL_SCALER_RUN (CAPTURE_CTL_SYNC_EN | CAPTURE_RUN)
#define PIN_MUX_ASP_KEEP    0x9F        /* clear PIN_MUX[6:5] */
#define PIN_MUX_I2S_OUT     0x40        /* PIN_MUX[6]: I2S output mux for USB OUT */
#define ASP_DIV0_MASK       0x03
#define ASP_DIV1_MASK       0x70
#define ASP_MCLK_DIV_128    0x10        /* ASP_MCLK_RATIO[6:4] = 1 (128 fs) */
#define ASP_MCLK_VAL_LO     0x00        /* ASP_MCLK_BY_800 = 0x3C00 (LE16) */
#define ASP_MCLK_VAL_HI     0x3C
#define ASP_CH_MASK         0x07
#define ASP_CH_2            0x01
#define ASP_BITS_MASK       0x70
#define ASP_BITS_24         0x20
#define AUD_MUX_FIELD_MASK  3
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

void usb_desc_stage(unsigned char mhz, unsigned char with_serial);
void hdcp_keys_set(unsigned char *ksv, unsigned char *keys);
void pixclk_monitor(void);
void video_out_reapply(void);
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
void cta_block_filter(u8 *edid, struct edid_info cfg, u16 cta_base, u16 cta_caps);
bit  edid_patch_image(unsigned char *p, struct edid_info rec, unsigned int mode);
bit  timing_differs(struct video_timing *a, struct video_timing *b);

sbit EX1 = IE ^ 2;

extern void          pixel_pll_program(unsigned char inst, unsigned int freq); /* B1:AB7A */
extern void          in_format_enable(void);                                /* B1:D010 */
extern void          hdmirx_init(unsigned long clk);                        /* slot 17 */
extern void          serial_master_timing_apply(unsigned long clk);         /* slot 29 */
extern void          fd02_fields_apply(bit on);                             /* slot 40 */
extern void          fd04_bit2_apply(bit on);                               /* slot 32 */
extern unsigned char source_scan(void);                                     /* B1:C719 */
extern void          scaler_picture_defaults(void);                         /* B1:BD55 */
extern void          video_mute_set(bit on);                                /* B1:8B58 */

/* hdmi_input.c's */

/* GUESS one unused DATA byte at 0x48 so ?DT?HDMI_INPUT is 2 B (0x48..0x49) and link_retry
 * lands at 0x49 (work/analysis/91). */
/* INFERRED layout name: d_48 sums to 49 mod 127, before link_retry (75). */
unsigned char data d_48;
/* MEASURED DATA 0x49, ORL 49H,A at B1:98D1, its one site: MS2131's link_retry at the same
 * address, there hdmi_input.c's; S does not clear it and has no link_fault or link_state. */
unsigned char data link_retry;                  /* 0x49 */

extern unsigned int xdata v_1e90;       /* ram_1e90.c: the block's offset from 0xF580 */

/* MEASURED audio_pad_route is EXACT under V9.52/V9.56 only (V9.60 misses at B1:B954, MOV R6,AR4
 * before MOV A,R5); the other rows build the same under both. LARGE: the route setters keep
 * their mixer byte at X:1B90. */
/* GUESS the names, by the registers: 0xD284..0xD289 are MIX1..MIX3 (merged from f0a0_mode.c),
 * 0xD090..0xD0AC MS2131's audio serial port (src/ms2131/audio_serial_port.c), and 0xD28D/0xD28E
 * hold six 2-bit audio mux selectors decoded in work/analysis/92-where-the-microphone-goes.md s2:
 *   0xD28D[2:1] MUX1, [4:3] MUX2, [6:5] MUX3 (0=I2SIN1, 1=I2SIN2, 2=I2SIN3)
 *   0xD28E[1:0] MUX4 capture (0=ch/data convert, 1=MIX2, 2=HD RX direct)
 *   0xD28E[3:2] MUX5 I2S out (0=HD RX, 1=MIX3, 2=USB OUT)
 *   0xD28E[5:4] HD TX audio  (0=ASRC1, 1=ASRC2, 2=HD RX) */

extern void audio_mix_apply(unsigned char sel);         /* B1:B8D8 */
extern void f00c_bit5_update(bit on);                   /* frame_rate_mode.c */

void audio_pad_route(unsigned int route_mask);
void audio_clk_block_init(void);
bit  audio_serial_port_init(void);
void audio_pads_init(void);
void ddc_f065_bit4_set(unsigned char on);
void audio_f025_init(void);
void audio_out_route(unsigned char sel);
void audio_i2s_route(unsigned char sel);

/* Forward prototypes for b31s address-order definitions */
void audio_in_route(unsigned char sel);
void audio_path_apply(unsigned char *cfg);

/* MEASURED B1:D1E3, 9 B. MS2131 block_enable_bit0.c:f600_bit0_set */
/* MS2131 0xF060, scaler_window_apply (hdmi_input.c) after it programs the scaler size and ratios,
 * with f620_bit0_set next. */
void f600_bit0_set(void)    { regSetBits(SCALER_BLOCK, 0x01); }

/* INFERRED stage-1 decimation register roles (work/analysis/97-the-s-parts-first-map.md s13):
 * 0xF604[5:2] H decimation, 0xF605[7:4] V decimation low nibble, 0xF606[7:2] V high nibble. */
/* GUESS the register macro names. */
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

extern void irq_enable(void);           /* C:0016, housekeeping_and_timer0.c */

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
    /* Active window instance is 0xF580 + v_1e90 (0x0000 here; note 96, note 97 s5/s13) */
    WIN_BYTE(WIN_CFG_03) = 0x0d;                /* MS2131 writes 0x10; S uses 0x0D */
    WIN_BYTE(WIN_CFG_0C) = 0x25;
    regSetBits(0xf056, 0x01);

    /* Default input/output line half-widths: 960 (= 1920 / 2, LE16) */
    WIN_BYTE(WIN_IN_STRIDE_L)  = 0xc0;          /* in stride: 0x03C0 (960) */
    WIN_BYTE(WIN_IN_STRIDE_H)  = 0x03;
    WIN_BYTE(WIN_OUT_STRIDE_L) = 0xc0;          /* out stride: 0x03C0 (960) */
    WIN_BYTE(WIN_OUT_STRIDE_H) = 0x03;

    /* SDRAM buffer 0: 21-bit LE start 0x000000, end 0x0FFFFF (1M words) */
    WIN_BYTE(WIN_BUF0_START_0) = 0x00;
    WIN_BYTE(WIN_BUF0_START_1) = 0x00;
    WIN_BYTE(WIN_BUF0_START_2) = 0x00;
    WIN_BYTE(WIN_BUF0_END_0)   = 0xff;
    WIN_BYTE(WIN_BUF0_END_1)   = 0xff;
    WIN_BYTE(WIN_BUF0_END_2)   = 0x0f;

    /* SDRAM buffer 1: 21-bit LE start 0x100000, end 0x1FFFFF (1M words) */
    WIN_BYTE(WIN_BUF1_START_0) = 0x00;
    WIN_BYTE(WIN_BUF1_START_1) = 0x00;
    WIN_BYTE(WIN_BUF1_START_2) = 0x10;
    WIN_BYTE(WIN_BUF1_END_0)   = 0xff;
    WIN_BYTE(WIN_BUF1_END_1)   = 0xff;
    WIN_BYTE(WIN_BUF1_END_2)   = 0x1f;

    /* Alternate (interlaced) buffer: start 0x180000, end 0x1FFFFF (note 96 0xF5A5/F5A8) */
    WIN_BYTE(WIN_ALT_START_0)  = 0x00;
    WIN_BYTE(WIN_ALT_START_1)  = 0x00;
    WIN_BYTE(WIN_ALT_START_2)  = 0x18;
    WIN_BYTE(WIN_ALT_END_0)    = 0xff;
    WIN_BYTE(WIN_ALT_END_1)    = 0xff;
    WIN_BYTE(WIN_ALT_END_2)    = 0x1f;

    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_ACTIVE);
    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN); /* window enable */
    regSetBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
}

/* MEASURED B1:9845, 155 B, slot 69. MS2131 hdmi_input.c:_hdmi_input_start, edited by the
 * bytes: S keeps both bytes of the record (B1:9848, B1:9852), sets 0xF151 to 0xFF and 0xF150
 * to 0x40 through read, modify, write pairs, sets 0xF005 bit 5 and CLK_GATE bits 5:0,
 * programs PLL instance 3 with 16000 and instance 2 with slot2_start_rate, and ends after
 * the mute: no pad setup, no hdmi_rx_setup, no video status, LUT, scaler window or output
 * recycle. */
/* MS2131 0x7DA8. The HDMI input bring up, run once from main with a two byte record. */
void hdmi_input_start(unsigned char *cfg)
{
    in_arg_sts = cfg[0];
    cfg_lut_no = cfg[1];
    XBYTE[0xF151] |= 0xFF;
    XBYTE[0xF150] &= 0x00;
    XBYTE[0xF150] |= 0x40;
    prev_hdmi_rate = 0;
    in_is_valid = 0;
    input_valid_ctr = 0;
    av_muted = 1;
    asp_fault_held = 0;
    md_recheck_cnt = 0;
    XBYTE[0xF005] |= 0x20;
    XBYTE[CLK_GATE] |= 0x3F;                    /* ungate all 6 fractional PLL instances (note 97 s5) */
    pixel_pll_program(PLL_INST_OUT_PIX, PIXCLK_INIT_160M); /* PLL3 (0xD1C0): 160 MHz initial output pixel clock */
    pixel_pll_program(PLL_INST_SDRAM, slot2_start_rate);   /* PLL2 (0xD180): 200 MHz (0x4E20) */
    hdmirx_init((unsigned long)cpu_mhz * 1000000UL);
#ifdef MS2131S_ZNXC006
    aksv_3c18_reg = 0;
#endif
    in_format_enable();
    serial_master_timing_apply((unsigned long)cpu_mhz * 1000000UL);
    fd02_fields_apply(0);
    fd04_bit2_apply(1);
    link_retry |= (source_scan() != 0);
    hdmi_rx_front_init();
    scaler_picture_defaults();
    video_mute_set(1);
    EX1 = 1;
}

/* MEASURED B1:A486, 11 B. New: the three bytes audio_path_apply writes to 0xF084 (block
 * B1:AD33), here to 0xF025, then 0xF00D bit 2. */
void audio_f025_init(void)
{
    XBYTE[0xF025] = 0x40;
    XBYTE[0xF026] = 0x71;
    XBYTE[0xF027] = 0x02;
    XBYTE[0xF00D] |= 0x04;
}

/* MEASURED B1:AD49, 101 B. MS2131 streamer_window.c:audio_clk_block_init, edited: S first
 * sets bits in 0xF0B9..0xF0BB (B1:AD49..B1:AD59), after AUD_CTRL bit 0 clears its bits 7:6
 * and sets bit 4 (B1:AD90..B1:AD97), and writes 9 to 0xD2A2, 0xD2A4 and 0xD2A6 (B1:AD98,
 * block B1:B85E). */
/* MS2131 0xCBB0. The power-on values of the 0xF0B0 block; what 0xF0B1..0xF0B8 control is unknown. */
void audio_clk_block_init(void)
{
    XBYTE[0xF0B9] |= 0x10;                      /* S-only 0xF0B9..0xF0BB init (note 97 s6) */
    XBYTE[0xF0BA] |= 0x32;
    XBYTE[0xF0BB] |= 0x54;
    XBYTE[0xF0B1] |= 0xF3;
    XBYTE[0xF0B2] = 0x0F;
    XBYTE[0xF0B3] = 0x00;
    XBYTE[0xF0B4] = 0xFF;
    XBYTE[0xF0B5] = XBYTE[0xF0B4] >> 3;         /* 1/8 of 0xF0B4 as read back */
    XBYTE[0xF0B6] = XBYTE[0xF0B4] * 7 / 8;      /* 7/8 of 0xF0B4 */
    XBYTE[0xF0B1] &= ~0x02;
    XBYTE[AUD_CTRL] |= 0x01;
    XBYTE[AUD_CTRL] &= 0x3F;                    /* 2-channel default (bits 7:6 = 0) */
#ifdef MS2131S_ZNXC006
    XBYTE[AUD_CTRL] &= 0xCF;                    /* z6: 16-bit 48 kHz single UAC alt */
#else
    XBYTE[AUD_CTRL] |= 0x10;                    /* b31s: 24-bit default (alt 1 is 96k/24b) */
#endif
    XBYTE[0xD2A2] = 9;                          /* 2-channel audio path coefficients (note 97 s7) */
    XBYTE[0xD2A4] = 9;
    XBYTE[0xD2A6] = 9;
    XBYTE[0xF0B8] = XBYTE[0xF0B4] >> 3;
}

/* MEASURED B1:B90F, 33 B. New: selects HD TX audio source in 0xD28E[5:4]
 * (work/analysis/92-where-the-microphone-goes.md s2-s3). */
void audio_out_route(unsigned char sel)
{
    unsigned int route_mask = 0x0FFF;
    unsigned char mix = 0x18;

    switch (sel) {
    case 0: route_mask = 0x0BFF; break;         /* HD TX = HD RX (field 5 = 2, F065[3]=1) */
    case 1: route_mask = 0x03FF; break;         /* HD TX = ASRC1 (field 5 = 0) */
    case 2: route_mask = 0x07F7; break;         /* HD TX = ASRC2 + MUX2 = I2SIN2 */
    }
    audio_pad_route(route_mask);
    audio_mix_apply(mix);
}

/* MEASURED B1:BA65, 59 B. New: selects I2S output (MUX5 0xD28E[3:2] + MIX3); case bodies in
 * image order (0 at B1:BA7A, 3/4 at B1:BA85, 1/2 at B1:BA8B, 5 at B1:BA91; note 92 s3). */
void audio_i2s_route(unsigned char sel)
{
    unsigned int route_mask = 0x0FFF;
    unsigned char mix = 0x18;

    switch (sel) {
    case 0: route_mask = 0x0DFF; mix = 0; break;    /* MUX5 = MIX3, MIX3 = pass A (capture mix) */
    case 3:
    case 4: route_mask = 0x0EFF; break;             /* MUX5 = USB Audio OUT */
    case 1:
    case 2: route_mask = 0x0CFF; break;             /* MUX5 = HD RX direct (z6 default: sel=1) */
    case 5: route_mask = 0x0DFF; mix = 0x10; break; /* MUX5 = MIX3, MIX3 = sum A + B (capture + USB) */
    }
    audio_pad_route(route_mask);
    audio_mix_apply(mix);
}

/* MEASURED B1:BAAB, 152 B. New: slot 70. Thirteen USB capture audio routes (jump table at
 * B1:BABB; work/analysis/92-where-the-microphone-goes.md s3): packs MUX1..MUX4 into 12-bit
 * route_mask (3 = leave unchanged) and MIX1/MIX2 mode into mix[2:0] (mix[4:3] = 3 keeps MIX3). */
/* MEASURED the mixer byte is an XDATA local (X:1B90, block B1:BB53): audio_pad_route is
 * defined after its callers; defined before them C51 keeps the byte in a register across the
 * call (MISS item 2 at B1:BB57). */
void audio_in_route(unsigned char sel)
{
    unsigned int route_mask = 0x0FFF;
    unsigned char mix = 0x18;

    switch (sel) {
    case 0:  route_mask = 0x0FBF; break;              /* MUX4 = HD RX direct */
    case 1:  route_mask = 0x0F3C; break;              /* MUX1 = I2SIN1, MUX4 = ch convert (raw) */
    case 2:  route_mask = 0x0F77; mix = 0x1A; break;  /* MUX2 = I2SIN2 -> MIX2 (mode 2) */
    case 3:  route_mask = 0x0F6F; mix = 0x1C; break;  /* MUX3 = I2SIN3 -> MIX2 (mode 4) */
    case 4:  route_mask = 0x0F67; mix = 0x1E; break;  /* I2SIN2 + I2SIN3 (mode 6) */
    case 5:  route_mask = 0x0F24; break;              /* MUX1..3 = I2SIN1..3, MUX4 = 6ch raw */
    case 6:  route_mask = 0x0F77; mix = 0x1B; break;  /* I2SIN2 (line) + HDMI (mode 3; boot default) */
    case 7:  route_mask = 0x0F6F; mix = 0x1D; break;  /* I2SIN3 + HDMI (mode 5) */
    case 8:  route_mask = 0x0F67; mix = 0x1F; break;  /* I2SIN2 + I2SIN3 + HDMI (mode 7) */
    case 9:  route_mask = 0x0F47; mix = 0x1E; break;  /* I2SIN2 + I2SIN1 (mode 6) */
    case 10: route_mask = 0x0F63; mix = 0x1E; break;  /* I2SIN1 + I2SIN3 (mode 6) */
    case 11: route_mask = 0x0F47; mix = 0x1F; break;  /* I2SIN2 + I2SIN1 (mic) + HDMI (P0.6 low) */
    case 12: route_mask = 0x0F63; mix = 0x1F; break;  /* I2SIN1 + I2SIN3 + HDMI (mode 7) */
    }
    audio_pad_route(route_mask);
    audio_mix_apply(mix);
}

/* MEASURED B1:ADFD, 127 B. New: slot 71. cfg[0..4] is the 5-byte route record from main():
 * [0] capture route, [1] I2S out route, [2] HD TX route, [3] 0xF065[4], [4] !UNIT_OFF[2]
 * (work/analysis/92-where-the-microphone-goes.md s3). */
void audio_path_apply(unsigned char *cfg)
{
    XBYTE[0xF061] |= 0x50;
    XBYTE[0xF084] = 0x40;                       /* default 48 kHz triple (note 96 0xF084) */
    XBYTE[0xF085] = 0x71;
    XBYTE[0xF086] = 0x02;
    XBYTE[0xF061] &= 0xCF;
    XBYTE[0xF061] |= 0x20;
    audio_pads_init();
    audio_clk_block_init();
    audio_serial_port_init();
    audio_f025_init();
    ddc_f065_bit4_set(cfg[3]);
    audio_in_route(cfg[0]);
    audio_i2s_route(cfg[1]);
    audio_out_route(cfg[2]);
    if (cfg[4])
        XBYTE[UNIT_OFF] &= ~UNIT_OFF_2;         /* UNIT_OFF[2] = (cfg[4] == 0) */
    else
        XBYTE[UNIT_OFF] |= UNIT_OFF_2;
}

/* MEASURED B1:BB5F, 122 B. New: brings up the 0xD090..0xD0AC audio serial port block at
 * 96 kHz / 12.288 MHz (128 fs: ASP_MCLK_RATIO[6:4] = 1, ASP_MCLK_BY_800 = 0x3C00,
 * ASP_FORMAT = 0x21: 2ch 24-bit; work/analysis/28-audio-output.md s1.3, note 96 0xD090..0xD0AC),
 * clearing PIN_MUX[6:5] and 0xF00C[5] and setting 0xF004[5].
 * Returns a bit that is never set (CLR 01H at B1:BB5F); caller drops it. */
bit audio_serial_port_init(void)
{
    bit err = 0;

    XBYTE[PIN_MUX] &= PIN_MUX_ASP_KEEP;         /* PIN_MUX[6:5] = 0 */
    regClearBits(0xD095, 0x20);
    XBYTE[0xD0AB] = 0x03;
    XBYTE[0xD0AC] = 0x00;
    XBYTE[0xD0AA] = 0x01;
    XBYTE[0xD09B] = 0xFF;
    XBYTE[0xD0A8] = 0x30;
    XBYTE[0xD0A9] = 0x20;
    regModify(0xD0A7, 0xF0, 0xB0);
    f00c_bit5_update(0);
    regSetBits(0xF004, 0x20);
    regSetBits(0xD090, 0x02);                   /* ASP control: set bit 1, clear bit 0 */
    regClearBits(0xD090, 0x01);
    regModify(ASP_MCLK_RATIO, ASP_DIV0_MASK, 0x00);         /* ASP_MCLK_RATIO[1:0] = 0 */
    regModify(ASP_MCLK_RATIO, ASP_DIV1_MASK, ASP_MCLK_DIV_128); /* ASP_MCLK_RATIO[6:4] = 1 */
    XBYTE[ASP_MCLK_BY_800]     = ASP_MCLK_VAL_LO;           /* ASP_MCLK_BY_800 = 0x3C00 (LE16) */
    XBYTE[ASP_MCLK_BY_800 + 1] = ASP_MCLK_VAL_HI;
    regModify(ASP_FORMAT, ASP_CH_MASK, ASP_CH_2);           /* ASP_FORMAT[2:0] = 1 (2ch) */
    regModify(ASP_FORMAT, ASP_BITS_MASK, ASP_BITS_24);      /* ASP_FORMAT[6:4] = 2 (24-bit) */
    return err;
}

/* MEASURED B1:D6A8, 16 B. MS2131 hdmi_input.c:_ddc_f065_bit4_set, edited: S's set arm does
 * not set 0xF005 bit 4 (RET at B1:D6B2 after the store to 0xF065). Note 96: 0xF065 belongs to
 * audio routing (route record [3] != 0), not DDC; name kept from MS2131. */
void ddc_f065_bit4_set(unsigned char on)
{
    if (on) {
        XBYTE[0xF065] |= 0x10;
    } else {
        XBYTE[0xF065] &= ~0x10;
    }
}

/* MEASURED B1:D6B8, 63 B. New: clears audio pad nibbles 0xF018[7:4] and 0xF01A[3:0] and
 * UNIT_OFF[4], raises 0xF005/0xF00A/0xF00D enables, then enables 0xD280..0xD282[0] and
 * 0xD292 = 0xFF (note 92 s3/s8, note 96). */
void audio_pads_init(void)
{
    XBYTE[0xF018] &= 0x0F;
    XBYTE[0xF01A] &= 0xF0;
    XBYTE[UNIT_OFF] &= ~UNIT_OFF_4;             /* UNIT_OFF[4] clear */
    XBYTE[0xF005] |= 0x18;
    XBYTE[0xF00A] |= 0x08;
    XBYTE[0xF00D] |= 0x08;
    XBYTE[0xD280] |= 0x01;
    XBYTE[0xD281] |= 0x01;
    XBYTE[0xD282] |= 0x01;
    XBYTE[0xD292] = 0xFF;
}

/* MEASURED B1:B930, 255 B. New: unpacks six 2-bit audio mux fields from route_mask into 0xD28D
 * and 0xD28E (work/analysis/92-where-the-microphone-goes.md s2): field value 3 leaves that mux
 * unchanged; MUX5 = 2 (USB OUT) also sets PIN_MUX[6] and clears 0xF016[7]; HD TX = 2 (HD RX)
 * sets 0xF065[3] (0/1 clear it). */
/* MEASURED each field goes through the local: switched on directly, the first field is read
 * from R5 where the image reads R7 and stores the masked byte back (B1:B934..B1:B937). */
void audio_pad_route(unsigned int route_mask)
{
    unsigned char field;

    /* Field 0 -> 0xD28D[2:1] MUX1: 0=I2SIN1, 1=I2SIN2, 2=I2SIN3 */
    field = route_mask & AUD_MUX_FIELD_MASK;
    switch (field) {
    case 0: XBYTE[0xD28D] &= ~0x06; break;
    case 1: XBYTE[0xD28D] &= ~0x06; XBYTE[0xD28D] |= 0x02; break;
    case 2: XBYTE[0xD28D] &= ~0x06; XBYTE[0xD28D] |= 0x04; break;
    }
    /* Field 1 -> 0xD28D[4:3] MUX2: 0=I2SIN1, 1=I2SIN2, 2=I2SIN3 */
    field = (route_mask >> 2) & AUD_MUX_FIELD_MASK;
    switch (field) {
    case 0: XBYTE[0xD28D] &= ~0x18; break;
    case 1: XBYTE[0xD28D] &= ~0x18; XBYTE[0xD28D] |= 0x08; break;
    case 2: XBYTE[0xD28D] &= ~0x18; XBYTE[0xD28D] |= 0x10; break;
    }
    /* Field 2 -> 0xD28D[6:5] MUX3: 0=I2SIN1, 1=I2SIN2, 2=I2SIN3 */
    field = (route_mask >> 4) & AUD_MUX_FIELD_MASK;
    switch (field) {
    case 0: XBYTE[0xD28D] &= ~0x60; break;
    case 1: XBYTE[0xD28D] &= ~0x60; XBYTE[0xD28D] |= 0x20; break;
    case 2: XBYTE[0xD28D] &= ~0x60; XBYTE[0xD28D] |= 0x40; break;
    }
    /* Field 3 -> 0xD28E[1:0] MUX4 (USB capture): 0=ch convert, 1=MIX2, 2=HD RX direct */
    field = (route_mask >> 6) & AUD_MUX_FIELD_MASK;
    switch (field) {
    case 0: XBYTE[0xD28E] &= ~0x03; break;
    case 1: XBYTE[0xD28E] &= ~0x03; XBYTE[0xD28E] |= 0x01; break;
    case 2: XBYTE[0xD28E] &= ~0x03; XBYTE[0xD28E] |= 0x02; break;
    }
    /* Field 4 -> 0xD28E[3:2] MUX5 (I2S out): 0=HD RX, 1=MIX3, 2=USB OUT (+PIN_MUX[6], ~F016[7]) */
    field = (route_mask >> 8) & AUD_MUX_FIELD_MASK;
    switch (field) {
    case 0:
        XBYTE[PIN_MUX] &= ~PIN_MUX_I2S_OUT;
        XBYTE[0xD28E] &= ~0x0C;
        break;
    case 1:
        XBYTE[PIN_MUX] &= ~PIN_MUX_I2S_OUT;
        XBYTE[0xD28E] &= ~0x0C;
        XBYTE[0xD28E] |= 0x04;
        break;
    case 2:
        XBYTE[PIN_MUX] |= PIN_MUX_I2S_OUT;
        XBYTE[0xD28E] &= ~0x0C;
        XBYTE[0xD28E] |= 0x08;
        XBYTE[0xF016] &= ~0x80;
        break;
    }
    /* Field 5 -> 0xD28E[5:4] HD TX audio: 0=ASRC1, 1=ASRC2, 2=HD RX (sets 0xF065[3]) */
    field = (route_mask >> 10) & AUD_MUX_FIELD_MASK;
    switch (field) {
    case 0:
        XBYTE[0xD28E] &= ~0x30;
        XBYTE[0xF065] &= ~0x08;
        break;
    case 1:
        XBYTE[0xD28E] &= ~0x30;
        XBYTE[0xD28E] |= 0x10;
        XBYTE[0xF065] &= ~0x08;
        break;
    case 2:
        XBYTE[0xD28E] &= ~0x30;
        XBYTE[0xD28E] |= 0x20;
        XBYTE[0xF065] |= 0x08;
        break;
    }
}

/* MEASURED B1:AE7C, 715 B. MS2131 hdmi_input.c:usb_desc_stage, edited: S takes two register
 * parameters. The first (R7) is kept in v_1e93 and programs PLL instance 1 in one call,
 * pixel_pll_program(1, mhz * 100) (B1:AE99..AEA7: MUL AB by 100), where MS2131 powers the PLL
 * on, sets 250 MHz and waits for lock; 0xF005 bit 6 is cleared, not set (ANL A,#0BFH at
 * B1:AEAD). The second (R5, X:1B8D) gates the whole serial number stage (B1:B085..B08B). In it
 * S selects pin mux 1 around ram_block_digits (B1:B0A8, B1:B0B4) and the serial lies at
 * 0x18040. After usb_start S sets 0xF016 bit 6 (B1:B13D). */
/* GUESS the parameter names: main's two arguments are not read here beyond these uses. */
/* Stages the USB string and device descriptors: UVC control defaults; the vendor and
 * product ids of the flash header (0x1FD4) into both device descriptors; the video and
 * audio names (strings 2, 5 and 4, 6) from the header, or their defaults when it holds
 * none; and an eight digit serial number read from flash, derived by ram_block_digits and
 * written back when that page is blank, into strings 3 and 7. str_stock_serial_ss and
 * str_stock_serial_usb2 are extern without a size: with [18] C51 forms the offset in 8 bits
 * (ADD A,ACC / CLR A), where the image multiplies (MUL AB at B1:B0F5). */
void usb_desc_stage(unsigned char mhz, unsigned char with_serial)
{
    unsigned char desc_idx;
    unsigned char mux_save;
    unsigned char serial[SERIAL_LEN];

    pu_brightness[0] = PU_DEFAULT;
    pu_brightness[1] = 0;
    pu_contrast[0] = PU_DEFAULT;
    pu_contrast[1] = 0;
    pu_sat[0] = PU_DEFAULT;
    pu_sat[1] = 0;
    pu_hue[0] = PU_DEFAULT;
    pu_hue[1] = 0;

    v_1e93 = mhz;
    pixel_pll_program(PLL_INST_USB, mhz * 100);   /* 10 kHz units */
    XBYTE[0xF005] &= ~0x40;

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

    /* The header strings are 8 bit, [0] the length; a string descriptor is [0] bLength,
     * [1] USB_DT_STRING, then UTF-16LE. */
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

    if (with_serial) {
        mux_save = XBYTE[PIN_MUX];
        pin_mux_select(0);
        spi_flash_master_init();
        spi_read(SERIAL_FLASH, SERIAL_LEN, serial);
        if (serial[0] == FLASH_BLANK) {
            pin_mux_select(1);
            ram_block_digits(serial);
            pin_mux_select(0);
            flash_write(SERIAL_FLASH, SERIAL_LEN, serial);
            spi_read(SERIAL_FLASH, SERIAL_LEN, serial);
        }

        /* the USB 2 string holds the digits in reverse order */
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
    XBYTE[0xF00B] |= 3;
    usb_start();
    XBYTE[0xF016] |= 0x40;
    EX0 = 1;
}

/* MEASURED B1:D027, 236 B. S only: combines MS2131 scaler_size.c hscale_decim_set and
 * vscale_decim_set into one routine tail-called by scaler_set_size (AJMP B1:D027). No-op when
 * out->width or out->height is 0. Maps horizontal downscale ratio (in-1)/out to S1_HDECIM
 * (0xF604[5:2]: 0x04/0x08/0x10/0x20/0x30) and vertical ratio to S1_VDECIM_LO (0xF605[7:4]) +
 * S1_VDECIM_HI (0xF606[7:2]) nibble pairs (3,0), (0,0), (4,2), (4,4) (note 97 s13). */
/* GUESS the function name scaler_decim_set. */
void scaler_decim_set(struct frame_size *in, struct frame_size *out)
{
    unsigned char sel = 0;
    unsigned char ratio = 0;

    if (out->width == 0 || out->height == 0)
        return;
    /* Horizontal decimation thresholds: <=1x, <=2x, <=4x, <=8x, >8x */
    ratio = (in->width - 1) / out->width;
    if (ratio < 1) sel = S1_HDECIM_1X;
    else if (ratio < 2) sel = S1_HDECIM_2X;
    else if (ratio < 4) sel = S1_HDECIM_4X;
    else if (ratio < 8) sel = S1_HDECIM_8X; else sel = S1_HDECIM_MAX;
    regModify(S1_HDECIM, S1_HDECIM_MASK, sel);
    /* Vertical decimation thresholds: <=1x (0x03), <=4x (0x00), <=8x (0x24), >8x (0x44) */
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

/* MEASURED B1:D13C, 129 B. MS2131 scaler_size.c:scaler_set_size, edited: S takes the output
 * format as a third parameter (X:1BF1; scaler_window_apply's call at B1:9DFB) and sets the
 * capture mode by it: 3 puts 3 in 0xF618 bits 2:0 and sets 0xF06F bit 0 (B1:D172..D183), 2 puts
 * 1 there and sets 0xF11B bit 0, anything else 0 and clears it, both clearing 0xF06F bits 2:0
 * (block B1:D1CC); it copies the output width to 0xF11C (B1:D1A5) and ends in one call for
 * both decimations, taking the two sizes by pointer (AJMP B1:D027). */
/* INFERRED 0xF618 bits 2:0 are the capture mode (3 NV12), and NV12 sets 0xF06F
 * (work/analysis/97-the-s-parts-first-map.md:641, 664). */
/* GUESS the parameter's name and scaler_decim_set's. */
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
    if (fmt == FMT_CODE_NV12) {
        regModify(0xF618, 0x07, 3);
        XBYTE[0xF06F] |= 0x01;
    } else if (fmt == FMT_CODE_YUV_SCALED) {
        regModify(0xF618, 0x07, 1);
        XBYTE[0xF06F] &= 0xF8;
        regSetBits(0xF11B, 0x01);
    } else {
        regModify(0xF618, 0x07, 0);
        XBYTE[0xF06F] &= 0xF8;
        regClearBits(0xF11B, 0x01);
    }
    XBYTE[0xF11C] = out->width;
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

/* MEASURED B1:AB04, 14 B. S only: regModifyBool(0xFC85, 0x02, on), entered only by falling in
 * from rx_interlace_set, so always with 0. */
/* GUESS the name. */
void fc85_bit1_apply(bit on)
{
    regModifyBool(0xFC85, 0x02, on);
}

/* MEASURED B1:D8BB, 12 B. MS2131 hdmi_input.c:sys_default_hdmi_vendor_specific_config */
/* ------------------------------------------------------------------ MS2131 0xEFA0, 12 bytes
 *
 * The SDK sample's sys_default_hdmi_vendor_specific_config (ms7200_to_ms7210.c): no
 * additional format, 4Kx2K 30 Hz, frame packing. It has to stand above input_state_task
 * (DIRECTIVES); sys_default_hdmi_audio_config builds the same here or last.
 */
void sys_default_hdmi_vendor_specific_config(void)
{
    prev_info.video_format = HDMI_NO_ADD_FORMAT;
    prev_info.hdmi_vic = HDMI_4Kx2K_30HZ;
    prev_info.structure_3d = HDMI_FRAME_PACKING;
}

/* MEASURED B1:D8C7, 13 B. MS2131 hdmi_input.c:sys_default_hdmi_audio_config */
/* ------------------------------------------------------------------ MS2131 0xED89, 19 bytes
 *
 * The SDK sample's sys_default_hdmi_audio_config: audio sample packets, 48 kHz, 16 bits,
 * 2 channels, speaker allocation 0. Unlike the sample, input_state_task never calls it; its
 * one caller is the tail jump of audio_init (0xC583, out_mode.c).
 */
void sys_default_hdmi_audio_config(void)
{
    prev_info.audio_mode = HDMI_AUD_MODE_AUDIO_SAMPLE;
    prev_info.audio_rate = HDMI_AUD_RATE_48K;
    prev_info.audio_bits = HDMI_AUD_LENGTH_16BITS;
    prev_info.audio_channels = HDMI_AUD_2CH;
    prev_info.audio_speaker_locations = 0;
}

/* MEASURED B1:D8A5, 22 B. MS2131 hdmi_input.c:sys_default_hdmi_video_config */
/* ------------------------------------------------------------------ MS2131 0xEC80, 21 bytes
 *
 * The SDK sample's sys_default_hdmi_video_config, for a source that sends no AVI InfoFrame,
 * but for colorimetry: 2 where the sample has HDMI_COLORIMETRY_709, 1. In the SDK at hand 2
 * is HDMI_COLORIMETRY_656; which enum this build's SDK had is unknown.
 * Before edid_patch_image: 0x31C0, the store run it shares with d0_block_init, ties 0x31C8
 * at 20 and is laid out first. Before input_state_task: C51 then knows it and drops the
 * dead INC DPTR pair of the AVI_RCV_ISTS test in front of the call, which is what 0x33F2
 * is cut from.
 */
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

/* MEASURED B1:90F8, 1503 B. MS2131 hdmi_input.c:cta_block_filter, edited: the MS2131 branch's
 * text with two pieces of the lib2027 branch's: SADs other than LPCM are zeroed (the loop at
 * B1:918C..91D5) and a YCbCr 4:2:0 VDB is kept (extended tag 14 in the chain at B1:93F0..9404).
 * The rest of that branch is not in the image: no capability map case and no y420_cmdb (the
 * first store after the map's copy is cnt, B1:910D), no blanking widening (B1:9469 tests
 * cfg.unsupported right after the loop), no basic audio claim. */
/* Rewrites one 128 byte CTA extension block of the sink's EDID in place so that it only
 * advertises what this capture path can carry: it repacks the data blocks, drops the VICs
 * the chip cannot take and substitutes their lower rate twins, caps the HDMI vendor block,
 * appends a YCbCr 4:2:0 capability block, halves the pixel clock of descriptors above
 * 340 MHz and moves the descriptors down over the freed space, then fixes the checksum. */
void cta_block_filter(u8 *edid, struct edid_info cfg, u16 cta_base, u16 cta_caps)
{
    u16 j;
    u16 k;
    u16 dtd;
    u8  nd;
    u16 clk;
    u16 i;
    u16 write_pos;
    u8  tag;
    u8  len;
#ifdef MS2131S_ZNXC006
    u16 hblank;
#endif
    struct vic_sub map[VIC_SUB_COUNT] = { /* 4K p50 and p60 to their p25 and p30 twins */
        { 96, 94, 0 }, { 97, 95, 0 }, { 101, 99, 0 },
        { 102, 100, 0 }, { 106, 104, 0 }, { 107, 105, 0 }
    };
    u8  cnt;
    bit cta_drop;

    cnt = 0;
    dtd = cta_base + edid[cta_base + CTA_DTD_OFFSET];
    write_pos = i = cta_base + CTA_DATA; /* i reads, write_pos writes; they repack in place */

    while (i < dtd) {
        tag = (edid[i] & CTA_TAG_MASK) >> CTA_TAG_SHIFT;
        len = edid[i] & CTA_LEN_MASK;
        switch (tag) {
        case CTA_TAG_AUDIO:
            /* Zero non-LPCM 3-byte Short Audio Descriptors; cap first SAD channels (n - 1) */
            for (j = i + 1; j <= i + len; j += SAD_LEN) {
                if ((edid[j] & SAD_FMT_MASK) != SAD_FMT_LPCM) {
                    edid[j] = 0;
                    edid[j + 1] = 0;
                    edid[j + 2] = 0;
                }
            }
            cta_drop = 0;
            if (cta_caps & EDID_FIX_AUDIO_2CH) { edid[i + 1] &= SAD_MAX_CH_KEEP; edid[i + 1] |= 1; }
            if (cta_caps & EDID_FIX_AUDIO_6CH) { edid[i + 1] &= SAD_MAX_CH_KEEP; edid[i + 1] |= 5; }
            if (cta_caps & EDID_FIX_AUDIO_8CH) { edid[i + 1] &= SAD_MAX_CH_KEEP; edid[i + 1] |= 7; }
            break;
        case CTA_TAG_VIDEO:
            /* Downmap 4K50/60 SVDs (> VIC 95) to 4K25/30 twins; track them for Y420VDB */
            cta_drop = 0;
            if (cfg.unsupported == 0)
                break;
            for (j = i + 1; j <= i + len; j++) {
                if ((edid[j] & VIC_NATIVE_MASK) > VIC_SVD_PLAIN && edid[j] > VIC_LAST_KEPT) {
                    for (k = 0; k < VIC_SUB_COUNT; k++) {
                        if (edid[j] == map[k].vic) {
                            edid[j] = map[k].sub;
                            if (map[k].seen == 0)
                                cnt++;
                            map[k].seen = 1;
                            break;
                        }
                    }
                }
            }
            if (cta_drop) {                     /* squeeze the zeroed VICs out */
                k = write_pos;
                for (j = i; j <= i + len; j++)
                    if (edid[j])
                        edid[write_pos++] = edid[j];
                edid[k] = (edid[k] & CTA_TAG_MASK) | (write_pos - k - 1);
            }
            break;
        case CTA_TAG_SPEAKER:
        case CTA_TAG_VESA_DTC:
            cta_drop = 0;
            break;
        case CTA_TAG_VENDOR:
            if (edid[i + 1] == HDMI_OUI_0 && edid[i + 2] == HDMI_OUI_1 && edid[i + 3] == HDMI_OUI_2) {
                if ((cta_caps & EDID_FIX_NO_DC) && len >= VSDB_DC_FLAGS)
                    edid[i + VSDB_DC_FLAGS] &= VSDB_DC_KEEP;
                if (cfg.unsupported && len >= VSDB_MAX_TMDS &&
                    edid[i + VSDB_MAX_TMDS] >= VSDB_TMDS_340)
                    edid[i + VSDB_MAX_TMDS] = VSDB_TMDS_300;
                cta_drop = 0;
            } else {
                cta_drop = 1;                   /* not the HDMI 1.4 VSDB, drop it */
            }
            break;
        case CTA_TAG_EXTENDED:
            /* Kept: the ones listed. Dropped: HDR metadata, the sink's own 4:2:0 blocks (lib
             * keeps the VDB, drops the capability map) and the rest. */
            switch (edid[i + 1]) {
            case CTA_EXT_VIDEO_CAP:
            case CTA_EXT_VSVDB:
            case CTA_EXT_COLORIMETRY:
            case CTA_EXT_Y420_VDB:
            case CTA_EXT_MISC_AUDIO:
            case CTA_EXT_VSADB:
                cta_drop = 0;
                break;
            default:
                cta_drop = 1;
                break;
            }
            break;
        default:
            cta_drop = 1;
            break;
        }
        if (cfg.unsupported && !cta_drop) {
            if (i != write_pos)
                memcpy(edid + write_pos, edid + i, len + 1);
            write_pos += len + 1;
        }
        i += len + 1;
    }

#ifdef MS2131S_ZNXC006
    /* z6: enforce minimum 110-pixel H-blanking on CTA extension DTDs */
    if (dtd != EDID_BLOCK) {
        nd = CTA_DTD_MAX;
        len = DTD_LEN;
        for (j = 0; j < nd; j++) {
            if (edid[dtd] == 0)
                break;
            if (dtd >= cta_base + EDID_CHECKSUM)
                break;
            hblank = ((edid[dtd + 4] & 0x0f) << 8) + edid[dtd + 3];
            if (hblank < DTD_HBLANK_MIN) {
                hblank = DTD_HBLANK_MIN;
                edid[dtd + 3] = hblank;
                edid[dtd + 4] &= 0xf0;
                edid[dtd + 4] |= hblank >> 8;
            }
            dtd += len;
        }
        dtd = cta_base + edid[cta_base + CTA_DTD_OFFSET];
    }
#endif

    if (cfg.unsupported) {
        /* Append CTA-861 YCbCr 4:2:0 VDB (ext tag 0x0E) for each remapped 4K50/60 VIC */
        if ((cta_caps & EDID_FIX_ADD_Y420) && cnt) {
            tag = CTA_TAG_EXTENDED;
            len = cnt + 1;
            edid[write_pos++] = (tag << CTA_TAG_SHIFT) | len;
            edid[write_pos++] = CTA_EXT_Y420_VDB;
            for (j = 0; j < VIC_SUB_COUNT; j++)
                if (map[j].seen)
                    edid[write_pos++] = map[j].vic;
        }
        /* dtd is 128 only for the block at EDID_EXT1 with DTD offset 0: no data blocks
           and no DTDs. */
        if (dtd != EDID_BLOCK) {
            nd = CTA_DTD_MAX;
            len = DTD_LEN;
            for (j = 0; j < nd; j++) {
                if (edid[dtd] == 0)
                    break;
                if (dtd >= cta_base + EDID_CHECKSUM)
                    break;
                clk = edid[dtd] + ((u16)edid[dtd + 1] << 8);
                if (clk >= DTD_PIXCLK_HALVE) {
                    clk >>= 1;
                    /* MEASURED: the mask is cta_base + 127, not 0xFF. It compiles to
                       ANL A,R7 with R7 = low(cta_base) + 0x7F. */
                    edid[dtd] = clk & (cta_base + 127);
                    edid[dtd + 1] = clk >> 8;
                }
                dtd += len;
            }
            dtd = cta_base + edid[cta_base + CTA_DTD_OFFSET];
            if (write_pos != dtd) {             /* move the DTDs down over the hole */
                edid[cta_base + CTA_DTD_OFFSET] = write_pos - cta_base;
                memcpy(edid + write_pos, edid + dtd, (int)j * (int)len);
            }
            write_pos += j * len;
        }
        memset(edid + write_pos, 0, cta_base + EDID_BLOCK - write_pos);
    }
    if ((edid[cta_base + CTA_FLAGS] & CTA_YCC) != cfg.ycc) {
        edid[cta_base + CTA_FLAGS] &= ~CTA_YCC;
        edid[cta_base + CTA_FLAGS] |= cfg.ycc & CTA_YCC;
    }
#ifdef MS2131S_ZNXC006
    if ((edid[cta_base + CTA_FLAGS] & CTA_BASIC_AUDIO) == 0)
        edid[cta_base + CTA_FLAGS] |= CTA_BASIC_AUDIO;
#endif
    edid[cta_base + EDID_CHECKSUM] = 0;
    for (j = cta_base; j < cta_base + EDID_CHECKSUM; j++)
        edid[cta_base + EDID_CHECKSUM] -= edid[j];
}

/* MEASURED B1:8D17, 935 B. MS2131 hdmi_input.c:_edid_patch_image */
/* ------------------------------------------------------------------ MS2131 0x344B, 853 bytes
 *
 * Rewrites the 512 byte EDID image the chip presents on its own DDC: block 0 fixups,
 * descriptor retiming, and each CTA extension through cta_block_filter, whether the
 * extensions follow block 0 directly or sit behind a block map. vic_half and nvic are dead
 * here; C51 still emits the 18 byte copy from code, and so does the image.
 *
 * lib: for a DVI sink the extension it writes is a whole CTA block with an HDMI VSDB, not
 * only the basic audio flag.
 */
bit edid_patch_image(unsigned char *p, struct edid_info rec, unsigned int mode)
{
    unsigned int i;
    unsigned int off;
    unsigned char ndtd;
    unsigned int pixclk;
    unsigned char dtdlen;
    unsigned char vic_half[6][3] = {    /* cta_block_filter's map */
        {  96,  94, 0 }, {  97,  95, 0 }, { 101,  99, 0 },
        { 102, 100, 0 }, { 106, 104, 0 }, { 107, 105, 0 }
    };
    unsigned char nvic = 0;
#ifdef MS2131S_ZNXC006
    unsigned char tag;
#endif

    if (rec.hdmi == 0) {
        if (mode & EDID_FIX_DVI_AUDIO) {
            p[EDID_EXT_COUNT] = 1;
            p[EDID_CHECKSUM] = 0;
            for (i = 0; i < EDID_CHECKSUM; i++)
                p[EDID_CHECKSUM] -= p[i];
#ifdef MS2131S_ZNXC006
            memset(p + EDID_EXT1, 0, EDID_BLOCK);
            p[EDID_EXT1] = EDID_TAG_CEA;
            p[EDID_EXT1 + 1] = 3;
            p[EDID_EXT1 + CTA_DTD_OFFSET] = CTA_DATA;
#endif
            p[EDID_EXT1 + CTA_FLAGS] = CTA_BASIC_AUDIO;     /* and no native DTDs */
#ifdef MS2131S_ZNXC006
            tag = CTA_TAG_VENDOR;
            dtdlen = 5;
            p[EDID_EXT1 + CTA_DTD_OFFSET] += dtdlen + 1;
            p[EDID_EXT1 + CTA_DATA] = (tag << CTA_TAG_SHIFT) | dtdlen;
            p[EDID_EXT1 + CTA_DATA + 1] = HDMI_OUI_0;
            p[EDID_EXT1 + CTA_DATA + 2] = HDMI_OUI_1;
            p[EDID_EXT1 + CTA_DATA + 3] = HDMI_OUI_2;
            p[EDID_EXT1 + CTA_DATA + 4] = 0;
            p[EDID_EXT1 + CTA_DATA + 5] = 0;
#endif
            p[EDID_EXT1 + EDID_CHECKSUM] = 0;
            for (i = EDID_EXT1; i < EDID_EXT1 + EDID_CHECKSUM; i++)
                p[EDID_EXT1 + EDID_CHECKSUM] -= p[i];
        }
        return 1;
    }

    if (mode & EDID_FIX_NO_EXT) {
        p[EDID_EXT_COUNT] = 0;
        p[EDID_CHECKSUM] = 0;
        for (i = 0; i < EDID_CHECKSUM; i++)
            p[EDID_CHECKSUM] -= p[i];
        return 1;
    }

    if (rec.unsupported) {
        off = EDID_DTD0;
        ndtd = EDID_DTD_COUNT;
        dtdlen = DTD_LEN;
        for (i = 0; i < ndtd; i++) {
            pixclk = (p[off + 1] << 8) + p[off];
            if (pixclk >= DTD_PIXCLK_HALVE) {
                pixclk >>= 1;
                p[off] = pixclk;
                p[off + 1] = pixclk >> 8;
            } else if (p[off] == 0 && p[off + 1] == 0 && p[off + 2] == 0 &&
                       p[off + 3] == DESC_RANGE_LIMITS &&
                       p[off + RANGE_MAX_PIXCLK] >= RANGE_PIXCLK_340) {
                p[off + RANGE_MAX_PIXCLK] = RANGE_PIXCLK_300;
            }
            off += dtdlen;
        }
        p[EDID_CHECKSUM] = 0;
        for (i = 0; i < EDID_CHECKSUM; i++)
            p[EDID_CHECKSUM] -= p[i];
    }

    /* MEASURED: one trailing return, not a return per arm. The image jumps from the memset
     * arm to the SETB C at 0x379E instead of emitting those two bytes inline, which is what
     * an arm of an else-if chain does and what an arm holding its own return never does. */
    if (p[EDID_EXT1] != EDID_TAG_BLOCK_MAP) {
        cta_block_filter(p, rec, EDID_EXT1, mode);
    /* Block 1 is an extension block map: its bytes 1 and 2 name the tags of blocks 2 and 3. */
    } else if (p[EDID_EXT1 + 1] != EDID_TAG_CEA && p[EDID_EXT1 + 2] != EDID_TAG_CEA) {
        p[EDID_EXT_COUNT] = 0;
        p[EDID_CHECKSUM] = 0;
        for (i = 0; i < EDID_CHECKSUM; i++)
            p[EDID_CHECKSUM] -= p[i];
        memset(p + EDID_EXT1, 0, 3 * EDID_BLOCK);
    } else if (p[EDID_EXT1 + 1] == EDID_TAG_CEA && p[EDID_EXT1 + 2] != EDID_TAG_CEA) {
        p[EDID_EXT_COUNT] = 1;
        p[EDID_CHECKSUM] = 0;
        for (i = 0; i < EDID_CHECKSUM; i++)
            p[EDID_CHECKSUM] -= p[i];
        memcpy(p + EDID_EXT1, p + EDID_EXT2, EDID_BLOCK);
        memset(p + EDID_EXT2, 0, 2 * EDID_BLOCK);
        cta_block_filter(p, rec, EDID_EXT1, mode);
    } else if (p[EDID_EXT1 + 1] != EDID_TAG_CEA && p[EDID_EXT1 + 2] == EDID_TAG_CEA) {
        p[EDID_EXT_COUNT] = 1;
        p[EDID_CHECKSUM] = 0;
        for (i = 0; i < EDID_CHECKSUM; i++)
            p[EDID_CHECKSUM] -= p[i];
        memcpy(p + EDID_EXT1, p + EDID_EXT3, EDID_BLOCK);
        memset(p + EDID_EXT2, 0, 2 * EDID_BLOCK);
        cta_block_filter(p, rec, EDID_EXT1, mode);
    } else {
        /* Both are CEA: keep the map and patch each block where it stands. */
        cta_block_filter(p, rec, EDID_EXT2, mode);
        cta_block_filter(p, rec, EDID_EXT3, mode);
    }
    return 1;
}

/* MEASURED B1:8BC1, 342 B. MS2131 hdmi_input.c:edid_task, edited: the lib2027 branch's text
 * (the retry after spin2(100), the mute arms that block B1:99DC holds, hd_tx_stop on unplug)
 * but its i2c_half_select, which S does not call. S copies the EDID into edid_ram_img and
 * patches the copy (?C?COPY at B1:8C10, _edid_patch_image on 0x2694 at B1:8C31), passes
 * EDID_FIX_ADD_Y420 for EDID_FIX_AUDIO_2CH (B1:8C28) and holds hot plug 10 polls (B1:8C5E).
 * The MS2131 branch's text missed at item 6/232 on the layout, then item 29/232 at B1:8BF0. */
void edid_task(void)
{
    bit hpd      = hpd_level;
    bit sink_hpd = hd_tx_shell_hpd();
    bit src_det  = src_detected();

    switch (edid_service_state) {
    case EDID_ST_READ:
        if (sink_hpd) {
            if (!edid_read(edid_src, &live_record)) {
                spin2(100);
                if (!edid_read(edid_src, &live_record)) {
                    memcpy(edid_ram_img, fallback_edid_img, 2 * EDID_BLOCK);
                    live_record = fallback_info;
                } else {
                    memcpy(edid_ram_img, edid_src, 4 * EDID_BLOCK);
                    edid_patch_image(edid_ram_img, live_record,
                                     EDID_FIX_DVI_AUDIO | EDID_FIX_ADD_Y420);
                }
            } else {
                memcpy(edid_ram_img, edid_src, 4 * EDID_BLOCK);
                edid_patch_image(edid_ram_img, live_record,
                                 EDID_FIX_DVI_AUDIO | EDID_FIX_ADD_Y420);
            }
            hdmi_rx_edid_config(edid_ram_img, edid_ram_img[EDID_EXT_COUNT]);
            if (edid_written.ext != edid_ram_img[EDID_EXT_COUNT]
                || edid_written.sum != edid_ram_img[EDID_CHECKSUM]
                || edid_stale != 0) {
                edid_written.ext = edid_ram_img[EDID_EXT_COUNT];
                edid_written.sum = edid_ram_img[EDID_CHECKSUM];
                hdmi_rx_controller_hpd_set(0);
                hpd_hold_countdown = HPD_HOLD_POLLS;
                edid_service_state = EDID_ST_HPD_HOLD;
            } else {
                hdmi_mode_apply(&prev_info);
                hd_tx_shell_video_mute_enable(0);
                hd_tx_shell_audio_mute_enable(0);
                edid_service_state = EDID_ST_IDLE;
                unplug_timeout = UNPLUG_POLLS;
            }
        }
        break;

    case EDID_ST_HPD_HOLD:
        hpd_hold_countdown--;
        if (hpd_hold_countdown == 0 || !sink_hpd) {
            hdmi_rx_controller_hpd_set((hpd || sink_hpd) && src_det);
            hdmi_mode_apply(&prev_info);
            hd_tx_shell_video_mute_enable(0);
            hd_tx_shell_audio_mute_enable(0);
            edid_service_state = EDID_ST_IDLE;
            unplug_timeout = UNPLUG_POLLS;
            edid_stale = 0;
        }
        break;

    case EDID_ST_IDLE:
        if (!sink_hpd) {
            if (unplug_timeout > 0) {
                unplug_timeout--;
                if (unplug_timeout == 0) {
                    hd_tx_stop();
                    hd_tx_shell_video_mute_enable(1);
                    hd_tx_shell_audio_mute_enable(1);
                    memcpy(edid_ram_img, fallback_edid_img, 2 * EDID_BLOCK);
                    live_record = fallback_info;
                    hdmi_rx_edid_config(fallback_edid_img, fallback_edid_img[EDID_EXT_COUNT]);
                }
            } else {
                edid_service_state = EDID_ST_READ;
                edid_stale = 1;
            }
        } else if (unplug_timeout != UNPLUG_POLLS) {
            edid_service_state = EDID_ST_READ;
        }
        break;
    }

    if (src_det_last != src_det) {
        src_det_last = src_det;
        if ((edid_written.ext != edid_ram_img[EDID_EXT_COUNT]
             || edid_written.sum != edid_ram_img[EDID_CHECKSUM]) && src_det_last) {
            edid_written.ext = edid_ram_img[EDID_EXT_COUNT];
            edid_written.sum = edid_ram_img[EDID_CHECKSUM];
        }
        hdmi_rx_controller_hpd_set((hpd || sink_hpd) && src_det);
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

/* MEASURED B1:C0AC, 13 B. S only, called by pixclk_monitor when the clock is gone (B1:81DE) and
 * by input_state_task (B1:879E): mute, 0xF007 bit 7 off, then video_path_reapply(0), a tail
 * call LX51 dropped: the callee follows at B1:C0B9 (CLR 03H at B1:C0B7 is its argument). */
/* GUESS the name. */
void video_out_reapply(void)
{
    video_mute_byte(1);
    XBYTE[CAPTURE_CTL] &= ~CAPTURE_CTL_SYNC_EN;
    video_path_reapply(0);
}

/* MEASURED B1:C0B9, 68 B. S only, called by input_state_task (LCALL at B1:8826) and fallen into
 * from video_out_reapply: mute, a frame time's wait (1000 / stream_fps through the block
 * B1:C105), the input colour format again when the input is valid (prev_info's colour space
 * and repetition, meas_timing_rec), then output_recycle, frame_rate_apply, capture_release, a
 * wait of one input frame (C:331C, 1000 / (in_vfreq_x100 / 100)) and one stream frame, and
 * the mute off when the argument asks (JNB 03H at B1:C0F5). */
/* GUESS the names of the function, its parameter, output_recycle and capture_release. */
void video_path_reapply(bit unmute)
{
    struct in_mode in_req;

    video_mute_set(1);
    spin2(1000 / stream_fps);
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
        spin2(1000 / (in_vfreq_x100 / 100));
    if (stream_fps)
        spin2(1000 / stream_fps);
    if (unmute)
        video_mute_byte(0);
}

/* MEASURED B1:C9A0, 2 B. New: AJMP B1:C85D. */
void video_brightness_set(signed char val)
{
    brightness_apply(val);
}

/* MEASURED B1:C9A2, 2 B. New: SJMP B1:C943. */
void video_contrast_set(unsigned char val)
{
    contrast_apply(val);
}

/* MEASURED B1:C9A4, 2 B. New: AJMP B1:C904. */
void video_saturation_set(unsigned char val)
{
    saturation_apply(val);
}

/* MEASURED B1:C9A6, 2 B. New: AJMP B1:C8B1. */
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

/* MEASURED B1:BDC3, 16 B. New: LUMA_PROC bit 0 cleared when on (MOV R3,#1 / JNB / MOV R3,#0);
 * MS2131 picture_defaults.c: bits 0 and 4 of LUMA_PROC and CHROMA_PROC disable a stage. */
void luma_stage0_enable(bit on)
{
    regModifyBool(LUMA_PROC, 0x01, on ? 0 : 1);
}

/* MEASURED B1:BDD3, 16 B. New. */
void luma_stage4_enable(bit on)
{
    regModifyBool(LUMA_PROC, 0x10, on ? 0 : 1);
}

/* MEASURED B1:BDE3, 16 B. New. */
void chroma_stage0_enable(bit on)
{
    regModifyBool(CHROMA_PROC, 0x01, on ? 0 : 1);
}

/* MEASURED B1:BD95, 16 B. New. */
void chroma_stage4_enable(bit on)
{
    regModifyBool(CHROMA_PROC, 0x10, on ? 0 : 1);
}

/* MEASURED B1:BD81, 20 B. New: the picture half of MS2131 scaler_picture_defaults
 * (picture_defaults.c), 0x7A to 0xFC84 (MS2131 0xF6B4) and the four stages on, a call each;
 * the last is a jump LX51 dropped, B1:BD95 follows. */
void picture_proc_defaults(void)
{
    XBYTE[0xFC84] = 0x7A;
    luma_stage0_enable(1);
    luma_stage4_enable(1);
    chroma_stage0_enable(1);
    chroma_stage4_enable(1);
}

/* MEASURED B1:BD68, 25 B. New: 0xFCBA bits 4:0 = v, 16 when v without its bit 7 is above 16.
 * The result goes through the parameter (MOV R6,AR7 / JC / MOV R6,#10H / MOV R7,AR6 / MOV
 * R3,AR7). */
void fcba_low_set(unsigned char v)
{
    v = (v & 0x7F) > 0x10 ? 0x10 : v;
    regModify(0xFCBA, 0x1F, v);
}

/* MEASURED B1:BD5A, 14 B. New: fcba_low_set is a jump LX51 dropped, B1:BD68 follows. */
void scaler_picture_init(unsigned char v)
{
    s2_defaults();
    picture_proc_defaults();
    fcba_low_set(v);
}

/* MEASURED B1:BD55, 5 B. MS2131 picture_defaults.c:scaler_picture_defaults, edited: S's
 * defaults are the functions above, and 0xFCBA takes in_arg_sts (MOV DPTR,#21B4H); the call
 * is a jump LX51 dropped, B1:BD5A follows. S does not load the four picture controls here. */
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

/* MEASURED B1:D6F7, 3 B, slot 73. MS2131 picture_defaults.c:intr_resume: LJMP C:0016
 * irq_enable; called by main() at the end of bring-up (LCALL C:02B1 at C:32A8). */
void intr_resume(void)
{
    irq_enable();
}

/* MEASURED B1:8B6A, 12 B. New: the status byte kept (X:2641), then the picture muted, a jump
 * back to video_mute_set (SJMP B1:8B58). input_state_task calls it too (ACALL at B1:89A2). */
void video_output_mute(void)
{
    pic_mute_saved = video_status_get();
    video_mute_set(1);
}

/* MEASURED B1:C082, 5 B. New: slot 74. */
void video_output_halt(void)
{
    video_output_mute();
    output_recycle();
}

/* MEASURED B1:C6FF, 17 B. New: slot 75. With an input rate known, two input frame times
 * (block C:32FE, the wait written twice: C:3312 calls spin2, C:3314 loads the rate again)
 * and one stream frame time; then the mute bit the status byte held, its bit 7 (block
 * B1:DD8C, RLC A / MOV 04H,C). */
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

/* MEASURED B1:C047, 10 B. New: 0xF660 bit 0 control. */
void f660_bit0_apply(bit on)
{
    regModifyBool(0xF660, 0x01, on);
}

/* MEASURED B1:9A92, 35 B. New: rearm window block, PLL2 (alt_pll_f), source_scan and RX
 * 0xF500 bit 0. Both arms of the PATH_MODE 0x04/0x08 test call pixel_pll_program(2,
 * alt_pll_f); C51 cross-jumps the if arm onto the else arm, leaving JB/JNB/SJMP $+0 at
 * B1:9A9E..B1:9AA5. */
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

/* MEASURED B1:D7CD, 184 B. S only: returns 1 when the input is high pixel clock (>= 298 MHz,
 * or >= 290 MHz on YCbCr 4:2:0) or high frame rate progressive (>= 65 Hz, vactive >= 720,
 * output hactive >= 1280) and cannot pass 1:1 to the output (size mismatch, |vfreq diff| >=
 * 0.30 Hz, or NV12 output); returns 0 otherwise. frame_rate_apply stores the result in
 * scaler_differ (X:2642). */
unsigned char scaler_differ_check(void)
{
    if (hdmi_source_fmt.pixclk >= PIXCLK_DIFF_298M ||
        (hdmi_source_fmt.pixclk >= PIXCLK_DIFF_290M && prev_info.color_space == HDMI_YUV420)) {
        if (out_timing.hactive == hdmi_source_fmt.hactive &&
            out_timing.vactive == hdmi_source_fmt.vactive &&
            abs(hdmi_source_fmt.vfreq - out_timing.vfreq) < VFREQ_MATCH_TOL &&
            cur_format != UVC_FMT_NV12)
            return 0;
        return 1;
    }

    if (hdmi_source_fmt.vfreq >= VFREQ_65HZ &&
        hdmi_source_fmt.vactive >= HEIGHT_HD &&
        out_timing.hactive >= WIDTH_HD &&
        (hdmi_source_fmt.polarity & SYNC_PROGRESSIVE)) {
        if (out_timing.hactive == hdmi_source_fmt.hactive &&
            out_timing.vactive == hdmi_source_fmt.vactive &&
            abs(hdmi_source_fmt.vfreq - out_timing.vfreq) < VFREQ_MATCH_TOL &&
            cur_format != UVC_FMT_NV12)
            return 0;
        return 1;
    }

    return 0;
}

/* MEASURED B1:D6FD, 194 B. S only: sets stream_bw_high (X:2625) when MJPEG output >= 2560
 * wide or >= 120 Hz receives a non-table or <= 600-line source, and returns 1 for dual-pixel
 * output modes: MJPEG >= 2560 wide from a >= 65 Hz source (also setting stream_bw_high),
 * NV12 > 1920 wide or 1920 wide above 60 Hz, or MJPEG >= 3840 wide from a >= 49.50 Hz source
 * whose hactive differs from output hactive. frame_rate_apply stores the result in
 * bandwidth_high (X:21E0). */
unsigned char bandwidth_high_check(void)
{
    stream_bw_high = 0;
    if (cur_format == UVC_FMT_MJPEG &&
        (out_timing.hactive >= WIDTH_QHD || out_timing.vfreq >= VFREQ_120HZ)) {
        stream_bw_high = mode_not_in_table(&hdmi_source_fmt);
        if (hdmi_source_fmt.vactive <= HEIGHT_LOW_MAX)
            stream_bw_high = 1;
    }

    if (hdmi_source_fmt.vfreq >= VFREQ_65HZ &&
        out_timing.hactive >= WIDTH_QHD &&
        cur_format == UVC_FMT_MJPEG) {
        stream_bw_high = 1;
        return 1;
    }

    if (cur_format == UVC_FMT_NV12 &&
        (out_timing.hactive > WIDTH_FHD ||
         (out_timing.vfreq > VFREQ_60HZ && out_timing.hactive == WIDTH_FHD)))
        return 1;

    if (cur_format == UVC_FMT_MJPEG &&
        out_timing.hactive >= WIDTH_UHD &&
        hdmi_source_fmt.vfreq + VFREQ_ROUND_HALF >= VFREQ_50HZ &&
        out_timing.hactive != hdmi_source_fmt.hactive)
        return 1;

    return 0;
}

/* MEASURED B1:AAE9, 9 B. S only: writes 0xF664..0xF665 (LE16); tail-called by
 * direct_mjpeg_vtotal_adjust (B1:A9C2), which falls straight into it after LX51 drops the
 * tail jump. */
void f664_set(unsigned int v)
{
    XBYTE[0xF664] = v;
    XBYTE[0xF665] = v >> 8;
}

/* MEASURED B1:A9C2, 295 B. S only: rescales out_timing.vtotal to match the input active/total
 * ratio, re-centers out_timing.voffset when vertical blanking is <= voffset + 2, computes the
 * vertical sync delay line count from the input/output voffset time difference plus scale
 * buffer margin (+6 for >= 1:1, or +(0xAAAA / min_hactive - 3) when downscaling vertically),
 * and tail-calls f664_set (B1:AAE9, dropped tail jump). Called by frame_rate_apply (B1:A80F)
 * on XBYTE[0x1F00] & 0x40. */
void direct_mjpeg_vtotal_adjust(void)
{
    unsigned int delay_lines = 0;

    out_timing.vtotal = (unsigned long)out_timing.vactive * hdmi_source_fmt.vtotal
                        / hdmi_source_fmt.vactive;
    if (out_timing.vtotal - out_timing.vactive <= out_timing.voffset + 2)
        out_timing.voffset = (out_timing.vtotal - out_timing.vactive) / 2;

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

    f664_set(delay_lines);
}

/* MEASURED B1:9F0A, 637 B. S only: selects the video window path flag returned for
 * XBYTE[0x1F00] (0x01 slow/no-input, 0x02 scaler, 0x10 NV12, 0x20 1:1 bypass, 0x24/0x28 1:1
 * direct MJPEG, 0x44/0x48 scaled direct MJPEG) and outputs the stage-1/output format code
 * (1, 2, 3, 5) to *fmt_code_out. Honors fixed_video_sel/forced_vid_sel overrides when both
 * are not 0xFF, and caps last_area (X:21D2..21D5) to 1280x720 for non-bypass RGB24. Sole
 * caller scaler_window_apply (B1:9D6E). */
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

    /* MJPEG: <=1080p60, interlaced, high-bw, or <=600p fall back to scaler path (1/2);
     * high-res/high-fps progressive uses direct MJPEG window 0xF860 (0x20/0x24/0x28 or 0x44/0x48) */
    if (cur_fmt == UVC_FMT_MJPEG) {
        if ((out_t->vactive <= HEIGHT_FHD && out_t->vfreq <= VFREQ_60HZ) ||
            (in_t->polarity & SYNC_PROGRESSIVE) == 0 ||
            stream_bw_high == 1 ||
            in_t->vactive <= HEIGHT_LOW_MAX) {
            mjpeg_fallback = 1;
        } else {
            if (out_t->hactive == in_t->hactive && out_t->vactive == in_t->vactive) {
                *fmt_code_out = FMT_CODE_MJPEG_1TO1;
                if (abs(in_t->vfreq - out_t->vfreq) < VFREQ_MATCH_TOL && out_t->vactive < HEIGHT_FHD) {
                    path_mode = PATH_MODE_BYPASS; /* 1:1 bypass */
                } else {
                    if (in_t->vfreq + VFREQ_NEAR_TOL >= out_t->vfreq)
                        path_mode = PATH_MODE_BYPASS | PATH_MODE_DIRECT_RING; /* 1:1 direct MJPEG, 2M ring */
                    else
                        path_mode = PATH_MODE_BYPASS | PATH_MODE_DIRECT_DUAL; /* 1:1 direct MJPEG, dual 1M */
                }
            } else {
                *fmt_code_out = FMT_CODE_YUV_SCALED;
                if (in_t->vfreq + VFREQ_NEAR_TOL >= out_t->vfreq)
                    path_mode = PATH_MODE_DIRECT_RING;
                else
                    path_mode = PATH_MODE_DIRECT_DUAL;
                path_mode |= PATH_MODE_DIRECT_SCALED; /* scaled direct MJPEG (genlocked vtotal) */
            }
        }
    }

    if (cur_fmt == UVC_FMT_NV12) {
        *fmt_code_out = FMT_CODE_NV12;
        path_mode = PATH_MODE_NV12;             /* dual-plane NV12 (0xF580 Y + 0xFE80 UV) */
    }

    if (cur_fmt == UVC_FMT_RGB24) {
        *fmt_code_out = FMT_CODE_RGB24;
        if (out_t->hactive == in_t->hactive &&
            out_t->vactive == in_t->vactive &&
            abs(in_t->vfreq - out_t->vfreq) < VFREQ_MATCH_TOL &&
            (in_t->polarity & SYNC_PROGRESSIVE)) {
            path_mode = PATH_MODE_BYPASS;       /* 1:1 RGB24 bypass */
        } else {
            if (in_t->vfreq + VFREQ_NEAR_TOL >= out_t->vfreq)
                path_mode = PATH_MODE_SCALER;
            else
                path_mode = PATH_MODE_SLOW;
            /* Non-bypass RGB24 caps intermediate window to 1280x720 */
            if (out_t->hactive > WIDTH_HD)
                last_area.width = WIDTH_HD;
            if (out_t->vactive > HEIGHT_HD)
                last_area.height = HEIGHT_HD;
        }
    }

    if (cur_fmt == UVC_FMT_YUY2 || mjpeg_fallback == 1) {
        *fmt_code_out = FMT_CODE_YUV_SCALED;
        if (in_t->vfreq + VFREQ_NEAR_TOL >= out_t->vfreq)
            path_mode = PATH_MODE_SCALER;       /* scaler path (in >= out - 0.90 Hz) */
        else
            path_mode = PATH_MODE_SLOW;         /* slow / double-buffered path */
    }

    /* No valid HDMI input forces slow path (0x01) unless staying on NV12 (0x10) */
    if (!in_is_valid && (VIDEO_PATH_MODE & PATH_MODE_NV12) == 0)
        path_mode = PATH_MODE_SLOW;

    return path_mode;
}

/* MEASURED B1:C051, 49 B. MS2131 hdmi_input.c:video_path_stop, edited: S replaces F04D/F007/
 * F04C stop masks with F007 &= 0x0C and F04C &= 0xF8 (block C:6DC1), resets F06C..F06F,
 * F008[2], F065[0], F136[3:2] and F660[0] (f660_bit0_apply(0)), calls rx_f5c0_bit0_set, drops
 * hdmi_out_disable/pll_power_off/fracpll_disable, and ends with stop masks 0x07/0x80 on
 * F00B/F00C/F003/F004 (LJMP C:6A7B). Called by video_output_halt and video_path_reapply. */
/* GUESS the function name output_recycle. */
void output_recycle(void)
{
    /* Park capture path and clear path-specific bits (note 96, note 97 s7) */
    XBYTE[CAPTURE_CTL] &= CAPTURE_CTL_STOP_MASK;
    XBYTE[0xF04C] &= 0xF8;
    XBYTE[0xF050] |= 0x01;                      /* hold capture path */
    XBYTE[0xF06C] &= ~0x01;                     /* clear 1:1 bypass bit */
    XBYTE[0xF06C] |= 0x06;                      /* restore single-pixel stage-1/output bits */
    XBYTE[0xF06D] |= 0x20;
    XBYTE[0xF06E] &= 0xF8;
    XBYTE[0xF06F] &= 0xF0;                      /* clear NV12 flag */
    XBYTE[0xF008] &= ~0x04;                     /* clear high-rate MJPEG flag */
    XBYTE[0xF065] &= ~0x01;                     /* clear direct-MJPEG flag */
    regModify(0xF136, 0x0C, 0x00);
    f660_bit0_apply(0);
    XBYTE[0xF00B] &= ~0x20;
    rx_f5c0_bit0_set();
    XBYTE[0xF014] = 0x32;                       /* idle marker before UNIT_OFF[0] (note 96) */
    XBYTE[UNIT_OFF] |= UNIT_OFF_0;
    delay_units(5);
    f5ed_f5cf_enable(0);
    /* S stop masks: keep F00B/F003[2:0] and F00C/F004[7] (MS2131: 0x03/0xFE) */
    XBYTE[0xF00B] &= 0x07;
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
#ifdef MS2131S_ZNXC006
    WIN_BYTE(WIN_CFG_3F) = 0;
#endif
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
 * v_1e90 to 0x02E0 (0xF860), configures either two 1M-word buffers (path bit 0x04) or one
 * 2M-word ring (path bit 0x08), and enables 0xF860 plus 0xF04C[2], 0xF004[4], 0xF00C[2]. Tail-called
 * from video_path_hw_init (B1:CC20). */
void win_path_direct_mjpeg_init(void)
{
    /* Frame period in PLL1 (v_1e93 = 150 MHz) ticks (note 97 s12/s13) */
    unsigned long frame_ticks = 1000000UL / stream_fps * v_1e93;
    unsigned long active_ticks = 0;
    unsigned int  margin_ticks = 0;

    if (v_1e93 > DIRECT_PLL_HI_MHZ)
        margin_ticks = DIRECT_MARGIN_HI;        /* ~417 us margin at 150 MHz */
    else
        margin_ticks = DIRECT_MARGIN_LO;

    active_ticks = frame_ticks - margin_ticks;

    /* Disable 0xF580 and 0xFE80; switch active window base to 0xF860 (0xF580 + 0x02E0) */
    v_1e90 = WIN_OFF_MAIN;
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
    v_1e90 = WIN_OFF_UV;
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);
    v_1e90 = WIN_OFF_DIRECT;

    /* Direct-MJPEG frame tick block (0xF141..0xF151, LE32 counts; note 97 s13) */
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

    /* Path bit 0x04: dual 1M-word buffers (0xF14F = 0); bit 0x08: single 2M-word ring (0xF14F = 3) */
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

/* MEASURED B1:9C8A, 558 B. MS2131 hdmi_input.c:scaler_window_apply, edited: S drops the
 * PIXEL_BUDGET and 2560x1440 special cases, halves src.width on scaler_differ (B1:9CEB), saves
 * win to last_area (B1:9D36), selects and programs the window path via video_path_select /
 * video_path_hw_init (B1:9D6E..9D75, chained store to 0x1F00), calls scaler_picture_defaults
 * and branches on PATH_MODE 0x20/0x40 (bypass F06C[0], direct high-res F065[0]+F660[0] without
 * cap, else last_area clamp), configures 3-arg scaler_set_size, pix_clk_params +
 * out_format_apply, scaler_ratio_set, win_interlace_set, frame_rate_mode(3000, 6000), per-fmt
 * window strides/buf_end/en/b7, f600_bit0_set, and falls through into otg_update_wait
 * (B1:9EB8). Sole caller frame_rate_apply (B1:A7CA). */
/* GUESS local variable name fmt_code. */
void scaler_window_apply(void)
{
    struct frame_size src, dst, win;
    unsigned char fmt_code;
    unsigned char flags;

    fmt_code = FMT_CODE_YUV_SCALED;
    in_vfreq_x100 = hdmi_source_fmt.vfreq;
    flags = hdmi_source_fmt.polarity;
    if ((flags & SYNC_PROGRESSIVE) == 0)
        in_vfreq_x100 /= 2;

    src.width  = hdmi_source_fmt.hactive;
    src.height = hdmi_source_fmt.vactive;
    dst.width  = out_timing.hactive;
    dst.height = out_timing.vactive;

    if ((flags & SYNC_PROGRESSIVE) == 0)
        src.height /= 2;
    if (scaler_differ)
        src.width /= 2;

    win.width = src.width < dst.width ? src.width : dst.width;
    if (win.width > win_max.width)
        win.width = win_max.width;
    win.height = src.height < dst.height ? src.height : dst.height;
    if (win.height > win_max.height)
        win.height = win_max.height;

    last_area.width  = win.width;
    last_area.height = win.height;

#ifdef MS2131S_ZNXC006
    VIDEO_PATH_MODE = video_path_select(&hdmi_source_fmt, &out_timing, cur_format, &fmt_code);
    if (osd_logo_active && !osd_scl_skip) {
        if (cur_format != UVC_FMT_NV12) {
            fmt_code = FMT_CODE_YUV_SCALED;
            VIDEO_PATH_MODE = PATH_MODE_SLOW;
            stream_bw_high = 1;
        } else {
            fmt_code = FMT_CODE_NV12;
            VIDEO_PATH_MODE = PATH_MODE_NV12;
        }
        osd_row_idx = 0;
        XBYTE[VIDEO_MUTE] = 1;
    }
    video_path_hw_init(VIDEO_PATH_MODE);
#else
    video_path_hw_init(VIDEO_PATH_MODE = video_path_select(&hdmi_source_fmt, &out_timing, cur_format, &fmt_code));
#endif
    scaler_picture_defaults();

    if (PATH_MODE & PATH_MODE_BYPASS) {
        XBYTE[0xF06C] |= 0x01;                  /* 1:1 bypass enable */
    } else if (PATH_MODE & PATH_MODE_DIRECT_SCALED) {
        XBYTE[0xF065] |= 0x01;                  /* scaled direct-MJPEG path */
        f660_bit0_apply(1);
        win.width  = src.width < dst.width ? src.width : dst.width;
        win.height = src.height < dst.height ? src.height : dst.height;
    } else {
        if (last_area.width < win.width)
            win.width = last_area.width;
        if (last_area.height < win.height)
            win.height = last_area.height;
    }
#ifdef MS2131S_ZNXC006
    /* z6 logo mode: cap canvas to 1920x1080 and switch window(s) to single-buffer */
    if (osd_logo_active && !osd_scl_skip) {
        win.width = dst.width < WIDTH_FHD ? dst.width : WIDTH_FHD;
        win.height = dst.height < HEIGHT_FHD ? dst.height : HEIGHT_FHD;
        osd_area.width = win.width;
        osd_area.height = win.height;
        XBYTE[WIN_BLK_MAIN + WIN_CTL1]  &= ~WIN_CTL1_DUAL_BUF;
        XBYTE[WIN_BLK_MAIN + WIN_CTL_B] &= ~WIN_CTL_B_DUAL_BUF;
        if (cur_format == UVC_FMT_NV12) {
            XBYTE[WIN_BLK_MAIN + WIN_CFG_3F] &= 0xF8;
            XBYTE[WIN_BLK_UV + WIN_CTL1]     &= ~WIN_CTL1_DUAL_BUF;
            XBYTE[WIN_BLK_UV + WIN_CTL_B]    &= ~WIN_CTL_B_DUAL_BUF;
            XBYTE[WIN_BLK_UV + WIN_CTL1]     |= WIN_CTL1_EN;
            XBYTE[WIN_BLK_UV + WIN_CTL_B]    |= WIN_CTL_B_EN;
        }
    }
#endif

    scaler_set_size(&src, &win, fmt_code);

    /* Output format codes -> 0xF636/0xF637 (note 97 s13): NV12 4/0, RGB24 3/4, YUY2/MJPEG 2/1 */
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
#ifdef MS2131S_ZNXC006
    /* Clear interlace flags and force progressive polarity while drawing OSD splash */
    if (osd_logo_active && !osd_scl_skip) {
        XBYTE[WIN_BLK_MAIN + WIN_CFG_24] &= ~0x04;
        XBYTE[WIN_BLK_MAIN + WIN_CTL2]   &= ~WIN_CTL2_ILACE;
        hdmi_source_fmt.polarity = 7;
    }
    osd_scl_skip = 0;
#endif
    frame_rate_mode(VFREQ_30HZ, VFREQ_60HZ);

    /* Line strides and scaler buffer end: RGB24 3 B/px, NV12 half-width, YUY2/MJPEG 2 B/px */
    if (fmt_code == FMT_CODE_RGB24) {
        win_in_stride_set((win.width / 2) * 3);
        win_out_stride_set((win.width / 2) * 3);
        if (VIDEO_PATH_MODE & PATH_MODE_SCALER) {
            win_buf_end_set(win.width, win.height * 3);
            win_en_set(1);
            win_b7_set(1);
        }
    } else if (fmt_code == FMT_CODE_NV12) {
        win_in_stride_set(win.width / 2);
        win_out_stride_set(win.width / 2);
    } else {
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

/* MEASURED B1:A61E, 886 B. MS2131 hdmi_input.c:frame_rate_apply, edited (slot 78): S removes
 * the F004[0] park/release/MJPEG wrappers (moved to output_recycle and capture_release),
 * selects across 4 UVC formats x 2 speeds (8 frame tables) and 4 gain sets with a 3840x2160
 * YUY2 30->25 fps cap (B1:A747), evaluates scaler_differ_check and bandwidth_high_check for
 * dual-pixel F06C/CAPTURE_CTL setup (B1:A790..A7C9), replaces the 960 MHz divider loop with
 * direct PLL instance 3 programming (pixel_pll_program(3, pixclk)) supporting NV12
 * vtotal+vactive/2, direct_mjpeg_vtotal_adjust genlock, 200 MHz ceiling, 40 MHz MJPEG floor
 * and 600 MHz cap (B1:A7E0..A918), adds high-rate MJPEG F008[2] (B1:A919), and updates
 * F04C[1]/F136[3:2]/rx_interlace_set plus RGB24 F06D/F06E/F136 tail (B1:A95B..A993). Called
 * by stream_state_sync (slot 78) and video_path_reapply (B1:C0E5). */
/* GUESS local variable names pixclk, pclk_hz. */
void frame_rate_apply(void)
{
    unsigned int  pixclk = 0;
    unsigned long pclk_hz = 0;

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
        if (out_timing.hactive == WIDTH_UHD && stream_fps == 30)
            stream_fps = 25;                    /* cap 4K YUY2 to 25 fps */
    }

    video_brightness_set(pu_brightness[0]);
    video_contrast_set(pu_contrast[0]);
    video_saturation_set(pu_sat[0]);
    video_hue_set(pu_hue[0]);
    mode_lookup(&out_timing);
    out_timing.vfreq = stream_fps * 100;

    /* Dual-pixel switches (note 97 s6): bandwidth_high halves output hactive/htotal,
     * scaler_differ halves stage-1 input width in scaler_window_apply */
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

    /* Output raster pixel clock for PLL instance 3 (10 kHz units; note 97 s12) */
    if (cur_format == UVC_FMT_NV12) {
        pclk_hz = (unsigned long)(out_timing.vtotal + out_timing.vactive / 2)
                  * out_timing.htotal * stream_fps;
    } else if (VIDEO_PATH_MODE & PATH_MODE_DIRECT_SCALED) {
        direct_mjpeg_vtotal_adjust();           /* genlock vtotal to input frame rate */
        pclk_hz = (unsigned long)out_timing.htotal * out_timing.vtotal
                  * ((hdmi_source_fmt.vfreq + VFREQ_ROUND_HALF) / 100);
    } else {
        pclk_hz = (unsigned long)out_timing.htotal * out_timing.vtotal
                  * (out_timing.vfreq / 100);
    }

    pixclk = pclk_hz / 10000;
    /* 200 MHz ceiling for high-bw / interlaced MJPEG; 40 MHz MJPEG floor; 600 MHz PLL cap */
    if (pixclk > PIXCLK_CAP_200M && (stream_bw_high == 1 ||
        ((hdmi_source_fmt.polarity & SYNC_PROGRESSIVE) == 0 && cur_format == UVC_FMT_MJPEG)))
        pixclk = PIXCLK_CAP_200M;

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

    if (pixclk > PIXCLK_MAX_600M_L)
        pixclk = PIXCLK_MAX_600M;

    pixel_pll_program(PLL_INST_OUT_PIX, pixclk);
    if (bandwidth_high)
        out_timing.htotal /= 2;

    /* High-rate MJPEG flag 0xF008[2] (note 97 s7): 4:2:0 bypass >= 200 MHz or PLL3 >= 300 MHz */
    if (cur_format == UVC_FMT_MJPEG &&
        (((VIDEO_PATH_MODE & PATH_MODE_BYPASS) && prev_info.color_space == HDMI_YUV420 &&
          hdmi_source_fmt.pixclk >= PIXCLK_CAP_200M) ||
         pixclk >= PIXCLK_HI_300M)) {
        XBYTE[0xF008] |= 0x04;
    }

    out_timing_apply(&out_timing);

    /* Output mux: MJPEG sets 0xF04C[1] and disables sharpness; RGB24 sets 0xF06D/E and 0xF136 */
    if (cur_format == UVC_FMT_MJPEG) {
        XBYTE[0xF04C] |= 0x02;
        regModify(0xF136, 0x0C, 0x00);
        rx_interlace_set(0);
    } else {
        XBYTE[0xF04C] &= ~0x02;
        rx_interlace_set(1);
        if (cur_format == UVC_FMT_RGB24) {
            XBYTE[0xF06D] &= ~0x20;
            XBYTE[0xF06E] &= ~0x07;
            XBYTE[0xF06E] |= 0x02;
            regModify(0xF136, 0x0C, 0x08);
        }
    }
}

/* MEASURED B1:C182, 174 B. MS2131 hdmi_input.c:video_restart, edited: S replaces the 0xF004/
 * 0xF00C release masks with 0x6F/0x7B (B1:C189..C198), runs mjpeg_encoder_setup under EA = 0
 * when cur_format == UVC_FMT_MJPEG (B1:C1AD ACALL B1:C230 with 3 B prelude, B1:C1AF ACALL
 * B1:C6EA restore), drives CAPTURE_CTL |= 0x83 when !av_muted && 0x1F00[1] and |= 0x03 when
 * PATH_MODE & (0x01|0x10), enables CAPTURE_CTL[4] + pll_fixed_program(5) for HDMI_YUV420,
 * waits input and stream frames under two separate in_vfreq_x100 guards (B1:C1E2..C1F6),
 * resets frame_count/otg_update_wait/vs_halt_clear_again, sets F04C[0], calls win_pll2_rearm,
 * and re-runs mjpeg_encoder_setup around F04C &= 0xF8 / |= 0x03 when MJPEG has !in_is_valid
 * (B1:C20E..C22F). Called via LX51 block B1:C6F3 from video_path_reapply and
 * video_output_resume. */
/* GUESS the function name capture_release and local name ea_saved. */
void capture_release(void)
{
    unsigned char ea_saved;

    /* Release S capture clocks/resets and clear hold 0xF050[0] (note 97 s7) */
    XBYTE[0xF003] |= 0xFC;
    XBYTE[0xF004] |= 0x6F;
    XBYTE[0xF00B] |= 0xFC;
    XBYTE[0xF00C] |= 0x7B;
    XBYTE[0xF050] &= ~0x01;

    if (cur_format == UVC_FMT_MJPEG) {
        ea_saved = EA;
        EA = 0;
        mjpeg_encoder_setup();
        EA = ea_saved;
    }

    /* Release capture path by PATH_MODE; 4:2:0 input also sets bit 4 and loads PLL5 preset */
    if (!av_muted && (VIDEO_PATH_MODE & PATH_MODE_SCALER))
        XBYTE[CAPTURE_CTL] |= CAPTURE_CTL_SCALER_RUN;
    if ((PATH_MODE & PATH_MODE_SLOW) || (PATH_MODE & PATH_MODE_NV12))
        XBYTE[CAPTURE_CTL] |= CAPTURE_RUN;

    if (prev_info.color_space == HDMI_YUV420) {
        XBYTE[CAPTURE_CTL] |= CAPTURE_CTL_YUV420;
        pll_fixed_program(PLL_INST_YUV420);
    }

    if (in_vfreq_x100)
        spin2(1000 / (in_vfreq_x100 / 100));
    if (in_vfreq_x100)
        spin2(1000 / stream_fps);

    frame_count = 0;
    otg_update_wait();
    vs_halt_clear_again = 0;
    XBYTE[0xF04C] |= 0x01;
    win_pll2_rearm();
#ifdef MS2131S_ZNXC006
    if (osd_logo_active)
        XBYTE[0xF510] &= ~0x08;                 /* suppress RX front-end while drawing OSD */
#endif

    /* Re-arm MJPEG encoder after win_pll2_rearm when streaming without live HDMI input */
    if (cur_format == UVC_FMT_MJPEG && !in_is_valid) {
        ea_saved = EA;
        XBYTE[0xF04C] &= 0xF8;
        EA = 0;
        mjpeg_encoder_setup();
        XBYTE[0xF04C] |= 0x03;
        EA = ea_saved;
    }
}

/* MEASURED B1:97D4, 103 B. MS2131 hdmi_input.c:hdcp_keys_set, edited: the lib2027 branch's text,
 * a null KSV or key pointer selecting the built in pair, here own_ksv_val and hdcp_dkeys in
 * XDATA (B1:97EC, B1:97FA: generic pointers 01 21B6 and 01 205A). The MS2131 branch's text
 * misses at item 0/53, B1:97D4. */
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

/* MEASURED B1:90BE, 45 B. MS2131 hdmi_input.c:edid_install, edited: S keeps the image it pushes
 * as fallback_edid_img, 512 B (?C?COPY to 0x2425 at B1:90E8); the MS2131 text misses at item
 * 25/26, B1:90D4. */
void edid_install(unsigned char *edid)
{
    hdmi_rx_edid_config(edid, edid[EDID_EXT_COUNT]);
    memcpy(fallback_edid_img, edid, 4 * EDID_BLOCK);
}

/* MEASURED B1:8108, 257 B. MS2131 hdmi_input.c:pixclk_monitor, edited: S clears
 * hdmi_source_fmt after md_recheck_cnt (?C?MEMSET of 21 B at 0x23E5, B1:8123..812A) and, when
 * the clock is below TMDS_CLK_MIN, calls video_out_reapply first (LCALL B1:C0AC at B1:81DE). */
/* The input clock monitor: two pixel clock samples a second apart; a jump of more than two
 * percent is a mode change, which restarts the receiver through rx_bringup. */
void pixclk_monitor(void)
{
    unsigned int rate_now;
    unsigned int rate_prev;
    unsigned int bringup_state;

    if (!hdmi_rx_hdmi_interrupt_get_status(CLK_CHANGE_ISTS))
        return;

    audio_mute_set();
    video_mute_set(1);
#ifdef MS2131S_ZNXC006
    aksv_3c18_reg = 0;
#endif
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
            /* 1 and 2 are below TMDS_CLK_MIN: no bring-up this pass */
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
        /* 0x1001 is phy_eq_train's EQ_TRAIN_MID_RATE, a clean link at 33 to 125 MHz */
        if ((bringup_state & SETTLE_CLK_CHANGE) == 0) {
            hdmi_rx_controller_hdcp_data_enable(1);
        }
        if (bringup_state != 0 && bringup_state != 0x1001) {
            /* MEASURED: empty in the vendor build. The compare chain at 0x7000..0x700C
             * survives with no body, which is why 0x7008 xors the high byte and then
             * jumps unconditionally. */
        }
    } else {
        video_out_reapply();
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

/* MEASURED B1:8696, 1169 B, slot 82. MS2131 hdmi_input.c:input_state_task, edited: S calls
 * hook_flag_on() when !in_is_valid && !(UNIT_OFF & UNIT_OFF_4) (B1:86B0..86BC), resets
 * md_recheck_cnt to 1 after MDT_RECHECK_POLLS (B1:8750), calls video_out_reapply() on
 * mode_restart when in_is_valid (B1:879E), enables sys_default_hdmi_audio_config() on missing
 * AIF_RCV_ISTS (B1:87F6..8803, as lib2027), replaces inline colour/scaler/wait/rate setup on
 * lock with video_path_reapply(0) (B1:8824..8828) while dropping audio_rate_publish,
 * f065_bit3_apply(1), hd_tx_shell_*_mute_enable(0) and fracpll_pulse_on(), adds CAPTURE_CTL
 * |= 0x83 (when 0x1F00[1]) and md_recheck_cnt = 1 on unmute (B1:88DC..88EF), expands the
 * InfoFrame-change test from 4 to 7 fields by adding audio_channels/audio_rate/audio_bits
 * (B1:894C..899F), saves/restores mute
 * via video_output_mute()/video_mute_set(pic_mute_saved & 0x80) instead of local scaler_ctl
 * (B1:89A2, B1:89D4) with in_vfreq_x100 guard on the two spin2 waits (B1:89CC..89D3), uses
 * the 2% ACR frequency deviation check (B1:8A0B..8AF1, as lib2027), and drops MS2131's
 * trailing 0xFC16 poll while leaving dead polled_byte = 0 at X:1BAE (B1:86A0). Frame is 70 B
 * (X:1B8D..1BD2) plus 2 local bits (20.1, 20.2). */
bit input_state_task(void)
{
    unsigned long         vid_status;
    struct hdmi_info      cur_mode;
    unsigned long         fs_hz;
    struct in_mode        in_req;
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
    edid_task();
#ifdef MS2131S_ZNXC006
    /* z6: latch HW reg 0x3C18 high for 0x5F90 polls after HDCP AKSV write */
    if (hdmi_rx_hdmi_interrupt_get_status(AKSV_RCV_ISTS)) {
        aksv_hold_t = 0x5F90;
        aksv_3c18_reg = 1;
    } else if (aksv_hold_t > 0) {
        aksv_hold_t--;
    } else if (aksv_3c18_reg != 0) {
        aksv_3c18_reg = 0;
    }
#endif
    if (!in_is_valid && !(XBYTE[UNIT_OFF] & UNIT_OFF_4))
        hook_flag_on();

    /* Phase 1: bail out if no TMDS clock or clock change pending */
    if (prev_hdmi_rate < TMDS_CLK_MIN) {
        hd_tx_stop();
        md_recheck_cnt = 0;
        return 0;
    }
    if (hdmi_rx_hdmi_interrupt_get_status_ext(CLK_CHANGE_ISTS))
        return 0;

    phy_mode = phy_mode_step(prev_hdmi_rate);
    if ((phy_mode & PHY_MODE_STEPPED) != 0 && !in_is_valid) {
        if (input_valid_ctr >= RX_RETRY_RESET)
            input_valid_ctr = 0;
    }
    if ((phy_mode & SETTLE_CLK_CHANGE) != 0)
        return 0;
    if (!in_is_valid)
        md_recheck_cnt = 0;

    /* Phase 2: mode-detection instability check and periodic MDT timing re-verification */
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

    /* Phase 3: tear down loop-out TX and capture path on timing change / instability */
    if (mode_restart) {
        hd_tx_stop();
        audio_mute_set();
        video_mute_set(1);
        ceavid_bit1_apply(0);
        hdmirx_interrupt_get_and_clear(RX_INT_INDEX_PDEC, PDEC_ALL_ISTS, 1);
        av_muted = 1;
        input_valid_ctr = 0;
        if (in_is_valid) {
            in_is_valid = 0;
            video_out_reapply();
        }
    }

    /* Phase 4: debounce stable input, read InfoFrames, bring up capture + loop-out TX */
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

            if (!(vid_status & AVI_RCV_ISTS))
                sys_default_hdmi_video_config();
            if (!(vid_status & AIF_RCV_ISTS))
                sys_default_hdmi_audio_config();
            if (!(vid_status & VSI_RCV_ISTS))
                sys_default_hdmi_vendor_specific_config();

            hdmirx_video_config(&cur_mode);
            fs_hz = hdmirx_audio_config(1, prev_hdmi_rate);
            cur_mode.audio_rate = iec958_fs_code;
            video_path_reapply(0);
            unmute_wait = 0;

            /* Loop-out sink colour fallback: force RGB if sink EDID lacks YCbCr (note 90) */
            if (cur_mode.color_space == HDMI_YCBCR444 && (live_record.ycc & CTA_Y444) == 0) {
                cur_mode.color_space = HDMI_RGB;
                cur_mode.colorimetry = 0;
                cur_mode.avi_q_yq = 0;
            }
            if (cur_mode.color_space == HDMI_YCBCR422 && (live_record.ycc & CTA_Y422) == 0) {
                cur_mode.color_space = HDMI_RGB;
                cur_mode.colorimetry = 0;
                cur_mode.avi_q_yq = 0;
            }
            csc_config(prev_info.color_space, cur_mode.color_space, cur_mode.clk_rpt);
            if (live_record.hdmi == 0)
                cur_mode.hdmi_flag = 0;
            prev_info = cur_mode;
            hdmi_mode_apply(&cur_mode);
        } else {
            input_valid_ctr = 0;
        }
    }

    /* Phase 5: HDCP ASP-error & GCP AVMUTE watchdog; release mute after UNMUTE_POLLS */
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

    /* Phase 6: live InfoFrame change re-apply, ACR 2% drift tracking, and audio FIFO check */
    if (in_is_valid) {
        vid_status = hdmirx_interrupt_get_and_clear(RX_INT_INDEX_PDEC, PDEC_ALL_ISTS, 1);
        if (vid_status & (AVI_CKS_CHG_ISTS | AIF_CKS_CHG_ISTS | VSI_CKS_CHG_ISTS)) {
            hdmirx_input_infoframe_get(&cur_mode);
            cur_mode.video_clk = prev_hdmi_rate;
            if (prev_info.hdmi_vic != cur_mode.hdmi_vic &&
                cur_mode.hdmi_vic == HDMI_4Kx2K_30HZ) {
                hdmi_vic_raw = (unsigned char)(read32(PDEC_VSI_PAYLOAD0) >> 8);
                if (hdmi_vic_raw != 0 && hdmi_vic_raw != 1)
                    cur_mode.hdmi_vic = hdmi_vic_raw;
            }
            if (cur_mode.clk_rpt != prev_info.clk_rpt ||
                cur_mode.color_space != prev_info.color_space ||
                cur_mode.avi_q_yq != prev_info.avi_q_yq ||
                cur_mode.colorimetry != prev_info.colorimetry ||
                cur_mode.audio_channels != prev_info.audio_channels ||
                cur_mode.audio_rate != prev_info.audio_rate ||
                cur_mode.audio_bits != prev_info.audio_bits) {
                prev_info = cur_mode;
                video_output_mute();
                link_reapply(&cur_mode);

                fs_hz = hdmirx_audio_config(1, prev_hdmi_rate);
                cur_mode.audio_rate = iec958_fs_code;
                in_req.colour = cur_mode.color_space;
                in_req.avi_pr = cur_mode.clk_rpt;
                in_req.timing = &meas_timing_rec;
                input_colour_format_apply(&in_req, &hdmi_source_fmt);

                if (in_vfreq_x100) {
                    spin2(1000 / (in_vfreq_x100 / 100));
                    spin2(1000 / (in_vfreq_x100 / 100));
                }

                video_mute_set(pic_mute_saved & PIC_MUTE_BIT);

                if (cur_mode.color_space == HDMI_YCBCR444 &&
                    (live_record.ycc & CTA_Y444) == 0) {
                    cur_mode.color_space = HDMI_RGB;
                    cur_mode.colorimetry = 0;
                    cur_mode.avi_q_yq = 0;
                }
                if (cur_mode.color_space == HDMI_YCBCR422 &&
                    (live_record.ycc & CTA_Y422) == 0) {
                    cur_mode.color_space = HDMI_RGB;
                    cur_mode.colorimetry = 0;
                    cur_mode.avi_q_yq = 0;
                }
                csc_config(prev_info.color_space, cur_mode.color_space, cur_mode.clk_rpt);
                if (live_record.hdmi == 0)
                    cur_mode.hdmi_flag = 0;
                prev_info = cur_mode;
                hdmi_mode_apply(&cur_mode);
            }
        }
        if (vid_status & (ACR_CTS_CHG_ISTS | ACR_N_CHG_ISTS)) {
            acr_cts = read32(PDEC_ACR_CTS) & ACR_FIELD_MASK;
            acr_n = read32(PDEC_ACR_N) & ACR_FIELD_MASK;
            fs_acr = (unsigned long)prev_hdmi_rate * 100 / 128 * acr_n / acr_cts;
            if ((fs_acr > fs_hz ? fs_acr - fs_hz : fs_hz - fs_acr) > fs_hz / 50 ||
                (vid_status & ACR_N_CHG_ISTS)) {
                fs_hz = hdmirx_audio_config(1, prev_hdmi_rate);
                cur_mode.audio_rate = iec958_fs_code;
                iec_fs_apply(iec958_fs_code);
            }
        } else {
            vid_status = hdmi_rx_get_audio_fifo_status();
            if ((vid_status & AFIF_THS_PASS_STS) &&
                (vid_status & (AFIF_UNDERFL_STS | AFIF_OVERFL_STS))) {
                hdmirx_audio_config(0, prev_hdmi_rate);
            }
        }
    }
#ifdef MS2131S_ZNXC006
    /* z6: audio clock lock watchdog (0xFC16[1:0] != 3 -> pulse 0xF063[4], note 96) */
    polled_byte = XBYTE[0xFC16];
    if ((polled_byte & 0x03) != 0x03) {
        if (aud_fc16_cnt < 50 && !fc16_latched) {
            regClearBits(0xF063, 0x10);
            regSetBits(0xF063, 0x10);
        }
        if (aud_fc16_cnt < 255) {
            aud_fc16_cnt++;
        } else {
            fc16_latched = 1;
            aud_fc16_cnt = 0;
        }
    }
#endif

    return 1;
}

/* MEASURED B1:9AEB, 259 B. S only: disables 0xF860, configures 0xF580 (Y plane:
 * 0x000000..0x09FFFF and 0x100000..0x19FFFF) and 0xFE80 (UV plane: 0x0A0000..0x0FFFFF and
 * 0x1A0000..0x1FFFFF), then restores v_1e90 to 0. Tail-called from video_path_hw_init
 * (B1:CC2A) for path 0x10 (NV12). */
void win_path_nv12_init(void)
{
    /* Disable direct-MJPEG window (0xF860) */
    v_1e90 = WIN_OFF_DIRECT;
    regClearBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regClearBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);

    /* Configure Y-plane window (0xF580, dual 640K-word buffers) */
    v_1e90 = WIN_OFF_MAIN;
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
    WIN_BYTE(WIN_CFG_03) = 0x0D;
    WIN_BYTE(WIN_CFG_0C) = 0x25;
    WIN_BYTE(WIN_CFG_24) = 0x00;
    WIN_BYTE(WIN_CFG_3F) = 0x07;
    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regSetBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);

    /* Configure UV-plane window (0xFE80 = 0xF580 + 0x0900, dual 384K-word buffers) */
    v_1e90 = WIN_OFF_UV;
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
    WIN_BYTE(WIN_CFG_03) = 0x0D;
    WIN_BYTE(WIN_CFG_0C) = 0x25;
    regSetBits(WIN_REG(WIN_CFG_3D), 0x10);
    regSetBits(WIN_REG(WIN_CTL1), WIN_CTL1_EN);
    regSetBits(WIN_REG(WIN_CTL_B), WIN_CTL_B_EN);

    v_1e90 = WIN_OFF_MAIN;
}

/* MEASURED B1:9BEE, 156 B. S only: disables 0xF860 and 0xFE80, configures 0xF580 with two
 * 1M-word frame buffers (0x000000..0x0FFFFF and 0x100000..0x1FFFFF), and enables the block and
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

/* MEASURED B1:B868, 83 B. MS2131 f0a0_mode.c:_mix3_mode_apply, edited: S takes the mode in bits
 * 2:0 of sel (ANL A,#07H at B1:B869), MS2131 in bits 6:4. The seven cases are MS2131's, case 4
 * before case 3 (the jump table at B1:B87B). */
/* ---- MS2131 0xB6DA. Route the MIX3 sources: a mask of HDMI RX 1, I2S1 in 2 and I2S2 in 4. A
 * mixer a case leaves alone keeps its value; mode 0 writes nothing. C51 emits case bodies in
 * source order, so case 4 precedes case 3 as the table's entry for 4 does. */
void mix3_mode_apply(unsigned char sel)
{
    unsigned char mode = sel & 7;

    switch (mode) {
    case 1: MIX2_MODE = MIX_PASS; MIX2_SEL = MIX_IN_B; break;
    case 2: MIX1_MODE = MIX_PASS; MIX1_SEL = MIX_IN_A; MIX2_MODE = MIX_PASS; MIX2_SEL = MIX_IN_A; break;
    case 4: MIX1_MODE = MIX_PASS; MIX1_SEL = MIX_IN_B; MIX2_MODE = MIX_PASS; MIX2_SEL = MIX_IN_A; break;
    case 3: MIX1_MODE = MIX_PASS; MIX1_SEL = MIX_IN_A; MIX2_MODE = MIX_SUM; break;
    case 5: MIX1_MODE = MIX_PASS; MIX1_SEL = MIX_IN_B; MIX2_MODE = MIX_SUM; break;
    case 6: MIX1_MODE = MIX_SUM; MIX2_MODE = MIX_PASS; MIX2_SEL = MIX_IN_A; break;
    case 7: MIX1_MODE = MIX_SUM; MIX2_MODE = MIX_SUM; break;
    }
}

/* MEASURED B1:B8DE, 49 B. New: MIX3 from bits 4:3 of sel (0 passes A, 1 passes B, 2 sums; 3
 * writes nothing), then 0xF00D bit 5 set. */
/* GUESS the names of this and the next. */
void mix3_route_apply(unsigned char sel)
{
    switch ((sel >> 3) & 3) {
    case 0: MIX3_MODE = MIX_PASS; MIX3_SEL = MIX_IN_A; break;
    case 1: MIX3_MODE = MIX_PASS; MIX3_SEL = MIX_IN_B; break;
    case 2: MIX3_MODE = MIX_SUM; break;
    }
    XBYTE[0xF00D] |= 0x20;
}

/* MEASURED B1:B8D8, 6 B. New: both mixer halves of a route byte; streamer_window_b1.c's route
 * setters jump here (AJMP at B1:B92E, B1:BA9E, B1:BB41). sel waits in R6 across the first call
 * (MOV R6,AR7 / ACALL / MOV R7,AR6), which C51 does for a callee of its own unit; the second
 * call is a jump LX51 dropped, B1:B8DE follows. */
void audio_mix_apply(unsigned char sel)
{
    mix3_mode_apply(sel);
    mix3_route_apply(sel);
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

/* REMOVED BY THE LINKER: copied from src/ms2131/hdmi_input.c:pad_nibble_set. */
void pad_nibble_set(unsigned char sel, unsigned char v)
{
    switch (sel) {
    case 1: XBYTE[0xF01D] = (XBYTE[0xF01D] & 0xF0) | v; break;
    case 2: XBYTE[0xF017] = (XBYTE[0xF017] & 0xF0) | v; break;
    case 3: XBYTE[0xF017] = (XBYTE[0xF017] & 0x0F) | (v << 4); break;
    case 4: XBYTE[0xF018] = (XBYTE[0xF018] & 0xF0) | v; break;
    case 5: XBYTE[0xF018] = (XBYTE[0xF018] & 0x0F) | (v << 4); break;
    case 6: XBYTE[0xF019] = (XBYTE[0xF019] & 0xF0) | v; break;
    case 7: XBYTE[0xF019] = (XBYTE[0xF019] & 0x0F) | (v << 4); break;
    case 8: XBYTE[0xF01A] = (XBYTE[0xF01A] & 0xF0) | v; break;
    case 9: XBYTE[0xF01A] = (XBYTE[0xF01A] & 0x0F) | (v << 4); break;
    }
}

/* REMOVED BY THE LINKER: copied from src/ms2131/hdmi_input.c:capture_restart. */
void capture_restart(void)
{
    unsigned char ea_saved;

    XBYTE[0xF04D] &= 0x9F;
    XBYTE[CAPTURE_CTL] &= ~CAPTURE_RUN;
    XBYTE[0xF04C] &= 0xFE;
    XBYTE[0xF050] |= 0x01;
    XBYTE[0xF00B] &= 0x7F;
    XBYTE[0xF00C] &= 0xFE;
    XBYTE[0xF050] &= 0xFE;
    XBYTE[0xF00B] |= 0x80;
    XBYTE[0xF00C] |= 0x01;
    if (cur_format == UVC_FMT_MJPEG) {
        ea_saved = EA;
        EA = 0;
        mjpeg_encoder_setup();
        EA = ea_saved;
    }
    XBYTE[0xF04C] |= 0x01;
    XBYTE[CAPTURE_CTL] |= CAPTURE_RUN;
    XBYTE[0xF04D] |= 0x60;
}

/* Constants for linker-removed MS2131 pixclk_set_divider (960 MHz / div, 48..340 MHz). */
#define PIXCLK_SRC          96000L
#define PIXCLK_MIN          4800
#define PIXCLK_MAX          34000L

extern unsigned char pixclk_wait_ready(void);

/* REMOVED BY THE LINKER: MS2131 hdmi_input.c:pixclk_set_divider, edited for S.
 * Sets 0xF006 = 0xF0, programs PLL instance 1 to 960 MHz / div clamped to 48..340 MHz
 * (saved in spare_2649), waits for lock, then writes div - 1 to 0xF006. Live S firmware
 * replaced this path with direct PLL instance 3 programming in frame_rate_apply
 * (work/analysis/96 0xF006, work/analysis/97 s12). */
/* GUESS adapted for S: uses spare_2649 (MS2131 pixel_clk_rate) and pixel_pll_program(1, ...). */
void pixclk_set_divider(unsigned char div)
{
    unsigned int rate_10k;

    XBYTE[0xF006] = 0xF0;
    rate_10k = PIXCLK_SRC / div;
    spare_2649 = rate_10k;
    if (rate_10k < PIXCLK_MIN)
        spare_2649 = PIXCLK_MIN;
    if (spare_2649 > PIXCLK_MAX)
        spare_2649 = PIXCLK_MAX;
    pixel_pll_program(1, spare_2649);
    pixclk_wait_ready();
    XBYTE[0xF006] = div - 1;
}
