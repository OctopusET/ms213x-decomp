/* MS2131 firmware, matching reconstruction: the HDMI input module.
 *
 * THE VENDOR MODULE M_2F65 (round 108 partition, work/analysis/88), one file. It follows the
 * HDMI input from EDID to a running capture: patches the sink's EDID into the image the chip
 * presents on its own DDC, polls the input from no signal to lock as the MS7200 SDK's sample
 * ms7200_media_service does, restarts the receiver when the timing moves, and programs the
 * scaler, pixel clock and output timing for the frame rate. It also stages the USB strings.
 *
 *     0x1528 cta_block_filter    1499    0x7DA8 hdmi_input_start         256
 *     0x1B03 input_state_task    1068    0x7EA8 audio_route_set          217, tail 0x7F81
 *            tails 0x1F2F 0x1F6E 0x1FBD  0x8ED3 ram_block_digits         201
 *                  0x1FDB 0x1FEC 0x2003  0x9D44 video_restart            165
 *                  0x2011 0x2024 0x202F  0xB431 pad_nibble_set           116
 *     0x344B edid_patch_image     853    0xC029 pixclk_set_divider        95
 *     0x3D4F usb_desc_stage       689    0xDB7F video_path_stop           53
 *     0x4989 frame_rate_apply     560    0xDD1C d0_block_init             49
 *     0x5AC1 scaler_window_apply  431    0xE368 capture_restart           41
 *     0x6B5A edid_task            328    0xE391 hdcp_keys_set             41
 *     0x6F23 pixclk_monitor       280    0xE9E6 edid_install              28
 *            tails 0x703B 0x704A         0xEC80 sys_default_hdmi_video_config            21
 *     0x797A timing_differs       274    0xED89 sys_default_hdmi_audio_config            19
 *                                        0xEDAF ddc_f065_bit4_set         18
 *                                        0xEFA0 sys_default_hdmi_vendor_specific_config  12
 *     0x2F65  Com, 1254 bytes, 133 entries, 0x2F65..0x344A, deficit 0.
 * The three sys_default functions are members by their data: they write prev_info, this
 * module's (work/analysis/91).
 *
 * REGISTERS. 0xF003..0xF0A6 are the system control file (11-register-map.md), named only
 * where the evidence names them. The fields used here are unknown beyond what the code shows:
 * 0xF004 bit 0 is set by video_restart and cleared by video_path_stop (ann_boot.md 7.8's
 * stream start and stop); video_path_stop parks the capture path through 0xF04D[6:5],
 * 0xF007[1:0], 0xF04C bit 0 and 0xF050 bit 0, and video_restart releases it the same way.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2 C51VER(956), no REGFILE, every row.
 * MEASURED: rows matching of 169:
 *   LARGE        SMALL 6, COMPACT 4.
 *   9            8 cuts no block; 10 and 11 build the same.
 *   SPEED        SIZE 11.
 *   OMF2         without it 165: jumps are sized before the blocks are cut.
 *   C51VER(956)  V9.60.7.0 168, V9.59 and V9.60a 129.
 *   no REGFILE   sys_default_hdmi_vendor_specific_config stands above input_state_task, so
 *                C51 knows the callee touches only A and DPTR (0x33F2, input_state_task).
 *
 * THE ORDER OF FUNCTIONS is C51's block layout. It lifts repeated runs in order of the bytes
 * each saves, a run of c bytes at n full sites saving n*(c-3) - (c+1) (overlapping
 * occurrences count), and a tie goes to the block whose first full site comes first in the
 * file.
 * MEASURED: the order that forces:
 *   sys_default_hdmi_video_config before edid_patch_image   0x31C0 ties 0x31C8 at 20
 *   hdmi_input_start before usb_desc_stage                  0x33FD ties 0x3404 at 2
 *   usb_desc_stage, frame_rate_apply, video_restart         0x30E5 ties 0x30FB at 32,
 *     before cta_block_filter                               0x310B 0x3116 at 29, ...
 *   video_path_stop between video_restart and               0x3249 between 0x3240 and
 *     scaler_window_apply                                   0x3253, all at 11
 *   pad_nibble_set before edid_patch_image                  0x31ED ties 0x31F8 at 17
 *   sys_default_hdmi_vendor_specific_config first           0x33F2, see DIRECTIVES
 *   cta_block_filter, edid_patch_image, edid_task, then pixclk_monitor and input_state_task
 *
 * REMOVED BY THE LINKER. Sixteen functions below are not in the image: LX51 REMOVEUNUSED
 * dropped them and kept the Com blocks their sites shaped. A 6 or 7 byte run is cut only at
 * three sites, a 14 byte one at two, so the price proves some; the others only the block's
 * place asks for (BY BLOCK ORDER ONLY). Each says what breaks without it and what is chosen.
 *
 * RAM. Nothing is placed with _at_: locals and parameters are in the overlay area
 * (0x1AA6..0x1AE5), the rest in this module's segments or extern.
 * MEASURED: no unmasked immediate holds a RAM address; those below 0x0100 are record offsets.
 *
 * WRITTEN UNNATURALLY, AND WHY.
 *   The order of functions, above.
 *   The variable names. C51 lays a module's variables out by name sum mod 127, the later
 *     declaration first on a tie (work/analysis/91); the XDATA names sort as the image,
 *     12 at 0x2000 to 120 at 0x268B, and the uninitialised objects come last for three ties.
 *   pdec_asp_err_get is declared unsigned int: the compare at 0x1D2E is 16 bit, R6:R7; with
 *     rx_status_sample.c's long 0x1B03 and its nine tails miss.
 *   hdcp_keys_set reads rx_key_ref back through a second lvalue; see the function.
 *
 * MS2131 LIB V2.0.27 (DEFINE(MS2131_LIB2027)): each function that differs there is under
 * #ifdef, whole or in part; work/analysis/90 reads the colour side of the changes. edid_task's
 * two sink EDID reads are one Com block (lib 0x6253) inside its segment: a function there would
 * be its own 24 byte segment and land among those. The lib Com segment is 0x2263..0x278D.
 */
#include "ms213x_regs.h"
#include <absacc.h>
#include <string.h>
#include "ms213x.h"
#include "video.h"
#include "dwc3.h"
#include "usb.h"
#include "hdcp_keys.h"

typedef unsigned char u8;
typedef unsigned int  u16;

sfr IE = 0xA8;
sbit EA  = IE ^ 7;
sbit EX1 = IE ^ 2;
sbit EX0 = IE ^ 0;
#ifdef MS2131_LIB2027
sfr P3     = 0xB0;
sfr P3_CFG = 0xB1;
#endif

/* ------------------------------------------------------------------ direct page
 *
 * frame_count is in the T0 housekeeping module's segment, DATA 0x23..0x2F in the image
 * (work/analysis/91). link_fault and link_retry are this module's DATA segment, 0x48..0x49:
 * hdmi_input_start zeroes both, nothing else names link_retry, and the housekeeping segment
 * is full. Placed by the allocation rule into the hole the anchors leave; the names sum to
 * 49 and 75, so they sort as the image does. housekeeping_pass counts link_fault.
 */
extern data unsigned int  frame_count;      /* 0x2A */
unsigned char data link_fault;              /* 0x48 */
unsigned char data link_retry;              /* 0x49 */

/* ------------------------------------------------------------------ records */

/* vic is the mode the sink advertises, sub the one this chip substitutes for it. */
struct vic_sub { u8 vic, sub, seen; };

/* Counts of the polls of edid_task and input_state_task, whose period is the caller's. */
#define HPD_HOLD_POLLS      0x28        /* hot plug held low after a new EDID */
#define UNPLUG_POLLS        0x46        /* sink absence before the ROM EDID takes over */
#define RX_STABLE_TIMEOUT   0x1e        /* the SDK sample's, which waits 2 polls of 100 ms */
#define RX_RETRY_RESET      0x19        /* restarts input_valid_cnt on a PHY step; unknown */
#define RX_RETRY_REINIT     5           /* lib: the same, and counts to rx_phy_reinit */
#define ACR_CTS_REG         0xE390      /* lib reads the received ACR, 20 bit fields */
#define ACR_N_REG           0xE394
#define ACR_FIELD_MASK      0x000FFFFFUL
#define MDT_RECHECK_POLLS   7
#define UNMUTE_POLLS        0x0f
#define ASP_ERR_LIMIT       0x80
#define ASP_ERR_POLLS       0x28        /* then a video reset */
#define PHY_UNLOCK_POLLS    0x32
#define PHY_MODE_STEPPED    0x0100      /* phy_mode_step: errors seen, the mode moved */

/* ------------------------------------------------------------------ this module's data
 *
 * The module's XDATA segment, 0x2000..0x268E in the image, and its bit segment,
 * 0x21.2..0x22.0 (work/analysis/91). The comments give each object's image address. The
 * initialised objects are declared in the order of their ?C_INITSEG records, 19..46,
 * which follow the declaration. A record is one object: 0x2000 and 0x268B are one 2 and
 * one 4 byte record where 0x1B8F..0x1B91 are three 1 byte records, so edid_written and
 * win_max are one object each. No instruction in the image touches 0x21.3, 0x21.5 or
 * 0x22.0; their records are all that is left of them.
 * C51 places these by name sum mod 127 (WRITTEN UNNATURALLY, above), so several names
 * are worded for their sum: in_is_valid 10, av_muted 91, input_valid_cnt 79,
 * asp_fault_held 70, md_recheck_cnt 52, unmute_wait 59, meas_timing_rec 50, and the
 * untouched bits 9, 11 and 101.
 * The four strings are the USB string descriptors 2, 4, 5 and 6 that usb_ep0_control.c
 * serves (0x4000), each staged here from its default or from the flash header;
 * fps_servo_timer1.c (0xE539) reads in_vfreq_x100. The rest only this module names.
 */
static bit              src_det_last = 0;               /* 0x21.2, record 19 */
static unsigned int     xdata prev_rate = 0;            /* 0x2405, record 20, TMDS clock */
bit                     in_is_valid = 0;                /* 0x21.4, record 21, the SDK
                                                           sample's g_b_input_valid; lib main reads it */
static bit              av_muted = 1;                   /* 0x21.7, record 22 */
static unsigned char    xdata input_valid_cnt = 0;      /* 0x2404, record 23, its
                                                           g_u8_rx_stable_timer_count */
static unsigned int     xdata asp_fault_held = 0;       /* 0x22D7, record 24 */
static unsigned char    xdata md_recheck_cnt = 0;       /* 0x20AB, record 25 */
static struct frame_size xdata win_max = {1920, 1080};  /* 0x268B, record 26 */
unsigned char           xdata product_name_ss[64] = {0}; /* 0x240A, record 27, string 2 */
unsigned char           xdata product_name_usb2[64] = {0}; /* 0x264A, record 28, string 5 */
unsigned char           xdata str_audio_ss[64] = {0};   /* 0x2014, record 29, string 4 */
unsigned char           xdata str_audio_usb2[64] = {0}; /* 0x2054, record 30, string 6 */
static unsigned int     xdata pll_slot2_freq = 0x4650;  /* 0x20A9, record 31 */
static unsigned int     xdata pixel_clk_rate = 0x12C0;  /* 0x2407, record 32 */
static unsigned char   *xdata rx_ksv_ref = 0;           /* 0x20B0, record 33 */
static unsigned char   *xdata rx_key_ref = 0;           /* 0x20AC, record 34 */
static bit              hpd_level = 1;                  /* 0x21.6, record 35 */
static bit              untouched_flag_2 = 0;           /* 0x22.0, record 36 */
static bit              untouched_bit_1 = 0;            /* 0x21.3, record 37 */
static bit              untouched_bit_3 = 1;            /* 0x21.5, record 38 */
static struct edid_info xdata fallback_info = {        /* 0x22C8, record 39 */
    1, 0, 2, 0x3A02, 0xFFFFA400, 0x9A, 0xFFFFA400, 0};
static unsigned char    xdata edid_service_state = 0;   /* 0x268A, record 40 */
static struct { unsigned char ext, sum; } xdata edid_written = {0xFF, 0}; /* 0x2000, record 41 */
static unsigned char    xdata unplug_timeout = UNPLUG_POLLS;    /* 0x2002, record 42 */
static unsigned char    xdata hpd_hold_countdown = HPD_HOLD_POLLS; /* 0x2003, record 43 */
static unsigned char    xdata edid_stale = 1;           /* 0x2004, record 44 */
static unsigned char    xdata phy_unlock_polls = 0;     /* 0x2409, record 45 */
static unsigned char    xdata unmute_wait = 0;         /* 0x20AF, record 46 */
#ifdef MS2131_LIB2027
static unsigned char    xdata phy_steps = 0;        /* lib 0x264A, record after unmute_wait; sum 102 */
#endif

static struct edid_info xdata live_record;              /* 0x2005 */
static struct video_timing    xdata meas_timing_rec;    /* 0x2094, the SDK sample's
                                                           g_t_hdmirx_timing */
static unsigned char    xdata edid_src[512];            /* 0x20B3 */
static struct video_timing    xdata in_timing;          /* 0x22B3 */
static struct video_timing    xdata out_timing;         /* 0x22D9 */
unsigned int            xdata in_vfreq_x100;            /* 0x22EE */
unsigned char           xdata fallback_edid_img[256];   /* 0x22F0, edid_load_vc_info.c */
static struct hdmi_info  xdata prev_info;               /* 0x23F0 */
static unsigned char    xdata edid_ram_img[512];        /* 0x244A */

/* ------------------------------------------------------------------ other modules' xdata
 *
 * The picture controls are M_9F33's (video_out_timing.c) and iec958_fs_code M_DD4D's
 * (audio_clock.c). The device descriptors and the default and serial number strings are
 * usb_app.c's (M_app_desc). The configuration is the flash header mirror at 0x1FD0,
 * absolute in the image. The pu_* control values are X16 (0x1125..0x112D), a segment of
 * their own, not the USB globals'; the two bits, 0x22.5 and 0x22.6, are the USB globals'
 * (B03, usb_globals.c). X16 is uvc_controls.c's, work/analysis/91.
 */
extern signed   char xdata gain_brightness_yuv;   /* 0x10C2 */
extern signed   char xdata gain_tint_yuv;         /* 0x10C3 */
extern unsigned char xdata gain_saturation_yuv;   /* 0x10C5 */
extern signed   char xdata gain_brightness_mjpeg; /* 0x10C8 */
extern signed   char xdata gain_tint_mjpeg;       /* 0x10C9 */
extern unsigned char xdata gain_contrast_yuv;     /* 0x10CB */
extern unsigned char xdata gain_saturation_mjpeg; /* 0x10CC */
extern unsigned char xdata gain_contrast_mjpeg;   /* 0x10CF */
extern unsigned char xdata iec958_fs_code;      /* 0x1124 */
extern unsigned char xdata str_stock_serial_ss[];    /* 0x1BC3, string 3 */
extern unsigned char xdata str_stock_serial_usb2[];  /* 0x1BD5, string 7 */
extern unsigned char xdata stock_capture_ss[22];     /* 0x1C0B */
extern unsigned char xdata stock_capture_usb2[22];   /* 0x1C21 */
extern unsigned char xdata stock_audio_ss[38];       /* 0x1C37 */
extern unsigned char xdata stock_audio_usb2[38];     /* 0x1C77 */
extern unsigned char xdata fh_vend_h;          /* 0x1FD4 */
extern unsigned char xdata fh_vend_l;          /* 0x1FD5 */
extern unsigned char xdata fh_prod_h;          /* 0x1FD6 */
extern unsigned char xdata fh_prod_l;          /* 0x1FD7 */
extern unsigned char xdata fh_video[16];       /* 0x1FE0 */
extern unsigned char xdata fh_sound[16];       /* 0x1FF0 */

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
#define CTA_DTD_OFFSET      2           /* CTA block byte 2: where the DTDs start */
#define CTA_FLAGS           3           /* byte 3: underscan, basic audio, YCbCr, native DTDs */
#define CTA_BASIC_AUDIO     0x40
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
#define CTA_EXT_Y420_CMDB   0x0f        /* YCbCr 4:2:0 capability map data block */
#define SAD_FMT_MASK        0x78        /* SAD byte 0: [6:3] audio format code */
#define SAD_FMT_LPCM        0x08
#define DTD_HBLANK_MIN      110
#define SAD_MAX_CH_KEEP     0xf8        /* SAD byte 1: [2:0] max channels less one */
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

/* edid_patch_image's mode, which cta_block_filter takes as cta_caps; edid_task passes
 * EDID_FIX_DVI_AUDIO | EDID_FIX_AUDIO_2CH */
#define EDID_FIX_DVI_AUDIO  0x01        /* a DVI sink: one extension, basic audio claimed */
#define EDID_FIX_AUDIO_2CH  0x02        /* first SAD capped at 2 channels */
#define EDID_FIX_AUDIO_6CH  0x04
#define EDID_FIX_AUDIO_8CH  0x08
#define EDID_FIX_NO_DC      0x10        /* drop the VSDB deep colour flags */
#define EDID_FIX_ADD_Y420   0x20        /* append a YCbCr 4:2:0 VDB for the remapped VICs */
#define EDID_FIX_NO_EXT     0x40        /* drop every extension */
#define PCLK_REF            480000000L
#define PIXCLK_SRC          96000L      /* 10 kHz units: pixel_clk_rate = 960 MHz / div */
#define PIXCLK_MIN          4800
#define PIXCLK_MAX          34000L
#define PIXCLK_DIV_MAX      240
#define PIXCLK_DIV_MIN      3

/* frame_sizes rows (usb.h); UVC bFormatIndex 1 is MJPEG, 2 YUY2 (main.c) */
#define UVC_FMT_MJPEG       1
#define FRAMES_YUY2_SS      0
#define FRAMES_MJPEG_SS     1
#define FRAMES_YUY2_HS      2
#define FRAMES_MJPEG_HS     3

/* UNIT_OFF bits, set = off (ms213x_regs.h); what bits 1, 2 and 4 switch is unknown */
#define UNIT_OFF_0          0x01        /* set at stream stop, cleared at start */
#define UNIT_OFF_1          0x02
#define UNIT_OFF_2          0x04
#define UNIT_OFF_4          0x10
#define CAPTURE_RUN         0x03        /* CAPTURE_CTL[1:0], as housekeeping_and_timer0.c */

/* audio_route_set selectors, audio_route_t's mix3_mode and i2s1_mode */
#define MIX3_HDMI_RX        1           /* mix3_mode bits: HDMI RX 1, I2S1 IN 2, I2S2 IN 4 */
#define I2S1_HDMI_RX        9
#define I2S1_MIX3_USB_OUT   10
#define I2S1_MIX3           11
#define I2S1_USB_OUT        12

/* usb_desc_stage */
#define PU_DEFAULT          50          /* UVC processing unit controls, 16 bit LE */
#define PLL1_FREQ           0x61a8      /* 10 kHz units: 250 MHz */
#define FLASH_BLANK         0xff
#define DD_ID_VENDOR        8           /* device descriptor idVendor, LE */
#define DD_ID_PRODUCT       10
#define SERIAL_FLASH        0xfc40L     /* eight serial bytes, one digit each mod 10 */
#define SERIAL_LEN          8
#define SERIAL_SUM_WORDS    0x80        /* ram_block_digits: 256 bytes of config_desc */
#define TMDS_CLK_MIN        500         /* 10 kHz units, the SDK sample's no-signal floor */
#define AUD_RATE_REF        192000UL    /* audio_rate_publish's second rate, unknown */

#define EDID_ST_READ        0           /* edid_service_state */
#define EDID_ST_IDLE        1
#define EDID_ST_HPD_HOLD    2
#define PIXEL_BUDGET        248832000L  /* pixels per second: 1920 x 1080 x 120 */

/* ------------------------------------------------------------------ callees, by address */

extern void          hdmi_out_disable(unsigned char bank);                  /* 0xF04C */
extern void          pll_power_off(unsigned char slot);                     /* 0xC52B */
extern void          fracpll_disable(void);                                 /* 0x0016 */
extern void          mjpeg_encoder_setup(void);                             /* 0x7FA8 */
extern unsigned char video_status_get(void);                                /* 0xEDC1 */
extern void          video_status_set(unsigned char v);                     /* 0xF021 */
extern void          video_mute_set(unsigned char on);                      /* 0xF016 */
extern void          pixel_pll_program(unsigned int clk);                   /* 0x7626 */
extern unsigned char pixclk_wait_ready(void);                               /* 0xE012 */
extern void          in_format_enable(void);                                /* 0xEABF */
extern void          hdmirx_init(unsigned long clk);                        /* 0xE9C9 */
extern void          serial_master_timing_apply(unsigned long clk);         /* 0xB167 */
extern void          fd02_fields_apply(bit on);                             /* 0xDF5A */
extern void          hdmi_rx_front_init(void);                              /* 0xB0ED */
extern void          hdmi_rx_setup(unsigned char fmt, unsigned char mode);  /* 0xAF79 */
extern void          scaler_picture_defaults(void);                         /* 0xC4D3 */
extern void          output_recycle_twice(void);                            /* 0xC631 */
extern void          fd04_bit2_apply(bit on);                               /* 0xEEE5 */
extern unsigned char source_scan(void);                                     /* 0xCF8E */
extern void          lut128_load(unsigned char row);                        /* 0xE0C0 */
extern void          hdmirx_hdcp_init(unsigned char *ksv, unsigned char *key); /* 0xE5C1 */
extern void          hdmi_rx_edid_config(unsigned char *buf, unsigned char ext); /* 0xC8DC */
extern bit           edid_read(unsigned char *edid, struct edid_info *info); /* 0x5E14 */
extern bit           hd_tx_shell_hpd(void);                                 /* 0xEE9C */
extern bit           src_detected(void);                                    /* 0xF0BB */
extern void          hdmi_rx_controller_hpd_set(bit ready);                 /* 0xE6BE */
extern void          rx_interlace_set(volatile bit on);                     /* 0xED9C */
extern void          scaler_set_size(struct frame_size *in, struct frame_size *out);   /* 0xBEA4 */
extern void          scaler_ratio_set(struct frame_size *src, struct frame_size *dst); /* 0xC1A3 */
extern void          f600_bit0_set(void);                                   /* 0xF060 */
extern void          f620_bit0_set(void);                                   /* 0xF07B */
extern void          mode_lookup(struct video_timing *p);                   /* 0x9BEA */
extern void          out_timing_apply(struct video_timing *t);              /* 0x450F */
extern void          frame_rate_mode(unsigned int a, unsigned int b);             /* 0xE576 */
extern void          sharpness_set(unsigned char on);                       /* 0xF00B */
extern void          hd_tx_stop(void);                                      /* 0xEBB7 */
extern unsigned int  phy_mode_step(unsigned int rate);                      /* 0xBAA4 */
extern bit           hdmirx_input_timing_get(struct video_timing *p);       /* 0xF0F1 */
extern void          ceavid_bit1_apply(bit on);                             /* 0xEDF7 */
extern unsigned long hdmirx_interrupt_get_and_clear(unsigned char index, unsigned long flag,
                                                     bit clr);              /* 0xB58B */
extern void          hdmirx_video_config(struct hdmi_info *info);           /* 0xD7BF */
extern unsigned long hdmirx_audio_config(bit clk_change, unsigned int tmds_clk); /* 0x8737 */
extern void          input_colour_format_apply(struct in_mode *cur_mode,
                                               struct video_timing *timing); /* 0x4288 */
extern void          f065_bit3_apply(bit on);                               /* 0xEEF3 */
extern void          csc_config(unsigned char cs_in, unsigned char cs_out,
                                unsigned char clk_rpt);                     /* 0xCD82 */
extern void          hdmi_mode_apply(struct hdmi_info *m);                  /* 0x95A5 */
extern void          hd_tx_shell_video_mute_enable(bit enable);             /* 0xED12 */
extern void          hd_tx_shell_audio_mute_enable(bit enable);             /* 0xED26 */
extern void          fracpll_pulse_on(void);                                /* 0xD31A */
extern unsigned char hdmi_rx_controller_hdcp_get_status(void);              /* 0xEED7 */
extern unsigned int  pdec_asp_err_get(void);                                /* 0xF095 */
extern bit           hdmi_rx_controller_get_gcp_avmute(void);               /* 0xEE8D */
extern void          link_reapply(struct hdmi_info *m);                     /* 0xEB29 */
extern unsigned char hdmirx_audio_fifo_status_get(void);                    /* 0xF0F5 */
extern void          iec_fs_apply(unsigned char fs);                        /* 0xF111 */
extern void          hdmirx_input_infoframe_get(struct hdmi_info *info);    /* 0xF10E */
extern unsigned int  hdmirx_input_clk_get(void);                            /* 0xF0ED */
extern unsigned int  rx_bringup(unsigned int freq);                         /* 0x987B */
extern char          rx_phy_default(void);                                  /* 0xD20C */
extern void          pin_mux_select(unsigned char sel);                    /* 0xE630 */
extern void          spi_flash_master_init(void);                           /* 0xEEC9 */
extern bit           audio_serial_port_apply(unsigned char *fld);           /* 0x7863 */
extern void          mix3_mode_apply(unsigned char v);                      /* 0xB6DA */
#ifdef MS2131_LIB2027
extern void          i2c_half_select(unsigned char fast);   /* lib 0xF114: half period 15, 3 */
extern void          ddc_bb_bus_clear(void);                /* lib 0xC997: nine clocks, stop */
extern void          rx_phy_reinit(void);                   /* lib 0xCCDC */
unsigned char code hdcp_ksv[5] = HDCP_KSV;                  /* lib 0xF725, hdcp_keys.h */
unsigned char code hdcp_keys[280] = HDCP_KEYS;
#endif

/* ------------------------------------------------------------------ this module */

void sys_default_hdmi_vendor_specific_config(void);
void sys_default_hdmi_audio_config(void);
void sys_default_hdmi_video_config(void);
void hdmi_input_start(unsigned char *cfg);
void usb_desc_stage(void);
unsigned int bit4_clear_read0(void);
unsigned int bit4_clear_read1(void);
unsigned int bit4_clear_read2(void);
unsigned int bit4_clear_read3(void);
void frame_rate_apply(void);
void video_restart(void);
void video_path_stop(void);
unsigned int bit0_clear_read0(void);
unsigned int bit0_clear_read1(void);
unsigned int bit0_clear_read2(void);
unsigned int bit0_clear_read3(void);
unsigned int bit0_clear_read4(void);
void scaler_window_apply(void);
void ram_block_digits(unsigned char *out);
void cta_block_filter(u8 *e, struct edid_info cfg, u16 cta_base, u16 cta_caps);
void pad_nibble_set(unsigned char sel, unsigned char v);
bit  edid_patch_image(unsigned char *p, struct edid_info rec, unsigned int mode);
void edid_task(void);
void pixclk_monitor(void);
bit  input_state_task(void);
bit  timing_differs(struct video_timing *a, struct video_timing *b);
void pixclk_set_divider(unsigned char div);
void capture_restart(void);
void hdcp_keys_set(unsigned char *ksv, unsigned char *keys);
void edid_install(unsigned char *edid);
void d0_block_init(void);
void audio_route_set(unsigned char m);
void ddc_f065_bit4_set(unsigned char on);
void f005_f00d_bit3_set(void);
void ptr_cell_copy0(void);
void ptr_cell_copy1(void);
void ptr_cell_copy2(void);
void ptr_cell_copy3(void);
void select_a(unsigned char sel);
void select_b(unsigned char sel);

/* ------------------------------------------------------------------ 0xEFA0, 12 bytes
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

/* ------------------------------------------------------------------ 0xED89, 19 bytes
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

/* ------------------------------------------------------------------ 0xEC80, 21 bytes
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

/* ------------------------------------------------------------------ 0x7DA8, 256 bytes
 *
 * The whole HDMI input bring up, run once from 0x551B with a two byte record: video status
 * and the LUT selector. First of the functions with ties to decide: its store run is
 * 0x33FD, which saves 2 and goes ahead of usb_desc_stage's 0x3404.
 * Unproven 0xF003..0xF01D writes documented in work/analysis/96-the-registers-without-names.md
 * and work/analysis/11-register-map.md.
 */
void hdmi_input_start(unsigned char *cfg)
{
    link_state = 3;
    link_fault = 0;
    link_retry = 0;
    XBYTE[0xF008] &= 0xFB;                          /* clear bit 2 before PLL init; Note 96: unknown */
    pixel_pll_program(pixel_clk_rate);              /* slot 4 frac PLL: 48 MHz default (0x12C0) */
    pixclk_wait_ready();
    _pll_power_on(2);                               /* slot 2 int PLL: 180 MHz default (0x4650) */
    _pll_set_freq(2, pll_slot2_freq);
    pll_wait_lock(2);
    /* Pad config nibble run matching MS2130 (Note 96): 0xF017..0xF01A via pad_nibble_set,
     * 0xF01B..0xF01C init-only, 0xF01D overwrites pad_f01d_low_init's 6; meanings unknown. */
    XBYTE[0xF017] = 0x22;
    XBYTE[0xF018] = 0x22;
    XBYTE[0xF019] = 0x22;
    XBYTE[0xF01A] = 0x22;
    XBYTE[0xF01B] = 0x88;
    XBYTE[0xF01C] = 0x88;
    XBYTE[0xF01D] = 0x82;
    XBYTE[UNIT_OFF] |= UNIT_OFF_4 | UNIT_OFF_2 | UNIT_OFF_1;    /* 0xF015 |= 0x16 */
    prev_rate = 0;
    in_is_valid = 0;
    input_valid_cnt = 0;
    av_muted = 1;
    asp_fault_held = 0;
    md_recheck_cnt = 0;
    hdmirx_init((unsigned long)cpu_mhz * 1000000UL);
    in_format_enable();
    serial_master_timing_apply((unsigned long)cpu_mhz * 1000000UL);
    fd02_fields_apply(0);
    fd04_bit2_apply(1);
    /* Paired 0xF003/0xF00B bit 6 release framed by 0xF014 = 0x33 -> 0x23 (Note 96, unknown) */
    XBYTE[0xF014] = 0x33;
    XBYTE[0xF003] |= 0x40;
    XBYTE[0xF00B] |= 0x40;
    XBYTE[0xF014] = 0x23;
    hdmi_rx_setup(0, 2);
    f5ed_f5cf_enable(1);
    link_retry |= (source_scan() != 0);
    hdmi_rx_front_init();
    scaler_picture_defaults();
    video_status_set(cfg[0]);
    video_mute_set(1);
    lut128_load(cfg[1]);                            /* main.c passes 0 -> q75 DQT row */
    scaler_window_apply();
    output_recycle_twice();
    /* Park path (0xF014 = 0x32, UNIT_OFF bit 0) and write fixed 0xF010..0xF013 run (Note 96) */
    XBYTE[0xF014] = 0x32;
    XBYTE[UNIT_OFF] |= UNIT_OFF_0;
    XBYTE[0xF010] = 0x44;
    XBYTE[0xF011] = 0x44;
    XBYTE[0xF012] = 0x44;
    XBYTE[0xF013] = 0x04;
    f5ed_f5cf_enable(0);
    hdmi_out_disable(2);
    fracpll_disable();
    EX1 = 1;
}

/* ------------------------------------------------------------------ 0x3D4F, 689 bytes
 *
 * Stages the USB string and device descriptors (work/analysis/usbdesc.md,
 * work/analysis/91-the-ram-map.md ?XD?MAIN flash header mirror at 0x1FD0..0x1FFF): UVC
 * control defaults; the vendor and product ids of the flash header (0x1FD4) into both
 * device descriptors; the video and audio names (strings 2, 5 and 4, 6) from the header, or
 * their defaults when it holds none; and an eight digit serial number read from flash at
 * 0xFC40, derived by ram_block_digits and written back when that page is blank, into
 * strings 3 and 7.
 * str_stock_serial_ss and str_stock_serial_usb2 are extern without a size: with [18] C51
 * forms the offset in 8 bits (ADD A,ACC / CLR A), where the image multiplies (MUL AB at
 * 0x3FAE).
 */
void usb_desc_stage(void)
{
    unsigned char desc_idx;
    unsigned char mux_save;
    unsigned char serial[SERIAL_LEN];

    /* UVC Processing Unit default controls = 50 (16-bit LE) */
    pu_brightness[0] = PU_DEFAULT;
    pu_brightness[1] = 0;
    pu_contrast[0] = PU_DEFAULT;
    pu_contrast[1] = 0;
    pu_sat[0] = PU_DEFAULT;
    pu_sat[1] = 0;
    pu_hue[0] = PU_DEFAULT;
    pu_hue[1] = 0;

    _pll_power_on(1);                               /* slot 1 PLL: 250 MHz (PLL1_FREQ) */
    _pll_set_freq(1, PLL1_FREQ);
    pll_wait_lock(1);
    XBYTE[0xF005] |= 0x40;                          /* Note 96: bit 6 set after PLL1 lock; unknown */

    /* Override stock VID/PID in SS and HS device descriptors if flash header is programmed */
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
            product_name_ss[desc_idx] = stock_capture_ss[desc_idx];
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
            product_name_ss[2 * desc_idx] = fh_video[desc_idx];
            product_name_ss[2 * desc_idx + 1] = 0;
            product_name_usb2[2 * desc_idx] = fh_video[desc_idx];
            product_name_usb2[2 * desc_idx + 1] = 0;
            desc_idx++;
        }
        product_name_ss[0] = fh_video[0] * 2;
        product_name_ss[1] = USB_DT_STRING;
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

    /* Read 8-byte serial at flash 0xFC40; synthesize and persist if blank */
    mux_save = XBYTE[PIN_MUX];
    pin_mux_select(0);
    spi_flash_master_init();
    spi_read(SERIAL_FLASH, SERIAL_LEN, serial);
    if (serial[0] == FLASH_BLANK) {
        ram_block_digits(serial);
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
#ifdef MS2131_LIB2027
    /* lib: PIN_MUX bits 4 and 7 off, P3.2..P3.5 high, then the bit banged I2C bus cleared */
    XBYTE[PIN_MUX] &= 0xEF;
    XBYTE[PIN_MUX] &= 0x7F;
    P3 |= 0x3C;
    P3_CFG |= 0x3C;
    erase_pending = 0;
    hid_only = 0;
    XBYTE[0xF00B] |= 3;                             /* Note 96: [1:0] survive video_path_stop */
    usb_start();
    XBYTE[0xF016] &= 0xBF;                          /* Note 96: clear bit 6 (unproven DDC mux) */
    ddc_bb_bus_clear();
#else
    erase_pending = 0;
    hid_only = 0;
    XBYTE[0xF00B] |= 3;                             /* Note 96: [1:0] survive video_path_stop */
    usb_start();
#endif
    EX0 = 1;
}

/* The four readers below are the four sites of 0x3369, which has no caller in the image:
 * MOVX A,@DPTR / ANL A,#0EFH / MOV R7,A / MOV R6,#0 / RET, a byte with bit 4 cleared,
 * returned as an unsigned int. A 6 byte run saves 3n - 7 at n sites, so C51 cuts it only at
 * three or more; 0x3369 sits among the blocks that save 5, after 0x3362 (usb_desc_stage)
 * and before 0x3370, which is n = 4 with the first site after usb_desc_stage's.
 * CHOSEN, not evidenced, for all four: that each site is a function of its own, their
 * names, that each reads a frame local, and `x & 0xEF` rather than any other statement
 * ending in the same bytes. `x & ~0x10` builds E0 7E00 54EF FF, not the image's
 * E0 54EF FF 7E00.
 */
/* REMOVED BY THE LINKER: a site of 0x3369, the first of the three its price needs. */
unsigned int bit4_clear_read0(void) { unsigned char xdata src; return src & 0xEF; }

/* REMOVED BY THE LINKER: a site of 0x3369, the second of the three its price needs. */
unsigned int bit4_clear_read1(void) { unsigned char xdata src; return src & 0xEF; }

/* REMOVED BY THE LINKER: a site of 0x3369, the third of the three its price needs. */
unsigned int bit4_clear_read2(void) { unsigned char xdata src; return src & 0xEF; }

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: the fourth site of 0x3369.
 * MEASURED: with three sites the block is laid out among the 2s after 0x3404. */
unsigned int bit4_clear_read3(void) { unsigned char xdata src; return src & 0xEF; }

/* ------------------------------------------------------------------ 0x4989, 560 bytes
 *
 * Reprograms the output timing for the current frame rate (work/analysis/86-the-register-map-reread.md,
 * work/analysis/96-the-registers-without-names.md). It takes the active picture size from
 * the four by eleven table at 0x012C, selected by the capture mode and the source kind byte
 * of the device record, loads the matching picture controls, then walks the pixel clock
 * divider down from 240 until htotal clears hactive plus twice the blanking; at divider 3
 * it lowers the frame rate instead. It writes the rate, programs the divider and the timing,
 * and re-arms the capture path.
 *
 * The release of 0xF050/0xF00B/0xF00C is inside the 0xF004 test: the image has
 * JNB ACC.0 / LCALL 0x31AC at 0x4B6F, the whole block under the condition.
 */
void frame_rate_apply(void)
{
    unsigned char div;
    unsigned char ea_saved;

    /* 0xF004 bit 0: video path run flag (Note 86/96). If active, park in reverse order. */
    if (XBYTE[0xF004] & 0x01) {
        XBYTE[0xF04D] &= 0x9F;                      /* clear [6:5] first on park (Note 96) */
        XBYTE[CAPTURE_CTL] &= ~CAPTURE_RUN;         /* stop capture run bits [1:0] */
        XBYTE[0xF04C] &= 0xFE;                      /* clear path release bit 0 */
        XBYTE[0xF050] |= 0x01;                      /* assert capture hold/reset (unproven) */
        XBYTE[0xF00B] &= 0x7F;                      /* drop paired 0xF00B.7 / 0xF00C.0 */
        XBYTE[0xF00C] &= 0xFE;
    }

    if (cur_format == UVC_FMT_MJPEG) {
        if (dwc->speed == USB_SPEED_SUPER) {
            out_timing.hactive = frame_sizes[FRAMES_MJPEG_SS][cur_frame - 1].width;
            out_timing.vactive = frame_sizes[FRAMES_MJPEG_SS][cur_frame - 1].height;
        } else {
            out_timing.hactive = frame_sizes[FRAMES_MJPEG_HS][cur_frame - 1].width;
            out_timing.vactive = frame_sizes[FRAMES_MJPEG_HS][cur_frame - 1].height;
        }
        vo_brightness = gain_brightness_mjpeg;
        vo_contrast   = gain_contrast_mjpeg;
        vo_saturation = gain_saturation_mjpeg;
        vo_tint       = gain_tint_mjpeg;
    } else {
        if (dwc->speed == USB_SPEED_SUPER) {
            out_timing.hactive = frame_sizes[FRAMES_YUY2_SS][cur_frame - 1].width;
            out_timing.vactive = frame_sizes[FRAMES_YUY2_SS][cur_frame - 1].height;
        } else {
            out_timing.hactive = frame_sizes[FRAMES_YUY2_HS][cur_frame - 1].width;
            out_timing.vactive = frame_sizes[FRAMES_YUY2_HS][cur_frame - 1].height;
        }
        vo_brightness = gain_brightness_yuv;
        vo_contrast   = gain_contrast_yuv;
        vo_saturation = gain_saturation_yuv;
        vo_tint       = gain_tint_yuv;
    }

    uvc_set_brightness(pu_brightness[0]);
    uvc_set_contrast(pu_contrast[0]);
    set_saturation(pu_sat[0]);
    set_hue(pu_hue[0]);
    mode_lookup(&out_timing);

    /* Walk pixel-clock divider 240..3: htotal = 480 MHz / div / fps / vtotal (Note 96) */
    div = PIXCLK_DIV_MAX;
    while (div > PIXCLK_DIV_MIN - 1) {
        out_timing.htotal =
            (unsigned int)(PCLK_REF / div / stream_fps / out_timing.vtotal);
        if (out_timing.htotal > out_timing.hactive + out_timing.hoffset * 2)
            break;
        if (div == PIXCLK_DIV_MIN) {                /* floor hit: step fps down to fit htotal */
            while (stream_fps > 0) {
                out_timing.htotal =
                    (unsigned int)(PCLK_REF / div / stream_fps / out_timing.vtotal);
                if (out_timing.htotal > out_timing.hactive + out_timing.hoffset)
                    break;
                stream_fps--;
            }
            break;
        }
        div--;
    }

    out_timing.vfreq = stream_fps * 100;            /* hundredths of a Hz */
    pixclk_set_divider(div);
    out_timing_apply(&out_timing);
    scaler_window_apply();
    frame_rate_mode(in_vfreq_x100, out_timing.vfreq);

    /* Release stage 1: drop 0xF050.0 hold and restore 0xF00B.7 / 0xF00C.0 */
    if (XBYTE[0xF004] & 0x01) {
        XBYTE[0xF050] &= 0xFE;
        XBYTE[0xF00B] |= 0x80;
        XBYTE[0xF00C] |= 0x01;
    }

    /* 0xF04C bit 1: MJPEG path select (Note 96); sharpness off in MJPEG, on in YUY2 */
    if (cur_format == UVC_FMT_MJPEG) {
        XBYTE[0xF04C] |= 0x02;
        if (XBYTE[0xF004] & 0x01) {
            ea_saved = EA;
            EA = 0;
            mjpeg_encoder_setup();
            EA = ea_saved;
        }
        sharpness_set(0);
    } else {
        XBYTE[0xF04C] &= 0xFD;
        sharpness_set(1);
    }

    /* Release stage 2: 0xF04C.0 -> CAPTURE_CTL[1:0] -> 0xF04D[6:5] (Note 96) */
    if (XBYTE[0xF004] & 0x01) {
        XBYTE[0xF04C] |= 0x01;
        XBYTE[CAPTURE_CTL] |= CAPTURE_RUN;
        XBYTE[0xF04D] |= 0x60;
    }
}

/* ------------------------------------------------------------------ 0x9D44, 165 bytes
 *
 * Restart the input with the video status parked and put back (0xF003..0xF050 release order
 * in work/analysis/96-the-registers-without-names.md). Its one caller, 0xAA01, passes
 * nothing: the head LCALL 0xEDC1 / MOV DPTR,#1AA7 / MOV A,R7 / MOVX @DPTR,A keeps
 * video_status_get's return, the same shape as input_state_task's scaler_ctl at 0x1E33.
 */
void video_restart(void)
{
    unsigned char ea_saved;
    unsigned char st;

    st = video_status_get();                        /* bit 7 = VIDEO_MUTE.0, [4:0] = 0xF6EA */
    video_status_set(0);
    video_mute_set(1);
    pixel_pll_program(pixel_clk_rate);
    pixclk_wait_ready();
    _pll_power_on(2);
    _pll_set_freq(2, pll_slot2_freq);
    pll_wait_lock(2);
    /* Paired bring-up: 0xF003[7:2]/0xF004.0 before 0xF00B[7:2]/0xF00C.0 (Note 96) */
    XBYTE[0xF003] |= 0xFC;
    XBYTE[0xF004] |= 0x01;
    XBYTE[0xF00B] |= 0xFC;
    XBYTE[0xF00C] |= 0x01;
    f5ed_f5cf_enable(1);
    XBYTE[0xF014] = 0x23;                           /* active-path state before UNIT_OFF clear */
    XBYTE[UNIT_OFF] &= ~UNIT_OFF_0;
    rx_f500_bit0_set();
    XBYTE[0xF050] &= 0xFE;                          /* clear capture hold/reset (Note 96) */
    if (cur_format == UVC_FMT_MJPEG) {
        ea_saved = EA;
        EA = 0;
        mjpeg_encoder_setup();
        EA = ea_saved;
    }
    XBYTE[0xF04C] |= 0x01;                          /* release capture path (Note 96) */
    XBYTE[CAPTURE_CTL] |= CAPTURE_RUN;
    XBYTE[0xF04D] |= 0x60;
    spin2(1000 / (in_vfreq_x100 / 100));       /* an input frame, in ms */
    spin2(1000 / stream_fps);                   /* an output frame */
    video_mute_set(st & 0x80);
    video_status_set(st);
    frame_count = 0;
}

/* ------------------------------------------------------------------ 0xDB7F, 53 bytes
 *
 * Park the capture path: drop the 0xF04D window bits, stop the 0xF007 run bits, clear the
 * 0xF04C enable, assert the 0xF050 reset, gate the lanes; the inverse of the release at the
 * end of frame_rate_apply. After video_restart and before scaler_window_apply: its two
 * 0x3249 sites are the only full ones, and 0x3249 saves 11, between 0x3240 (first site in
 * video_restart) and 0x3253 (scaler_window_apply).
 */
void video_path_stop(void)
{
#ifdef MS2131_LIB2027
    video_mute_set(1);                  /* lib: the output is muted before the park */
#endif
    XBYTE[0xF04D] &= 0x9F;
    XBYTE[CAPTURE_CTL] &= ~CAPTURE_RUN;
    XBYTE[0xF04C] &= 0xFE;
    XBYTE[0xF050] |= 0x01;
    XBYTE[0xF00B] &= 0xDF;
    stream_kick();
    XBYTE[0xF014] = 0x32;
    XBYTE[UNIT_OFF] |= UNIT_OFF_0;
    delay_units(5);
    f5ed_f5cf_enable(0);
    hdmi_out_disable(2);
    pll_power_off(2);
    fracpll_disable();
    XBYTE[0xF00B] &= 0x03;
    XBYTE[0xF00C] &= 0xFE;
    XBYTE[0xF003] &= 0x03;
    XBYTE[0xF004] &= 0xFE;
}

/* The five readers below are the five sites of 0x32A2, which has no caller in the image:
 * MOVX A,@DPTR / ANL A,#0FEH / MOV R7,A / MOV R6,#0 / RET. It sits among the blocks that
 * save 8, ahead of 0x32A9 (scaler_window_apply): 3n - 7 = 8 is n = 5, and the first site
 * comes before scaler_window_apply's. CHOSEN, not evidenced: as at 0x3369 above.
 */

/* REMOVED BY THE LINKER: a site of 0x32A2, the first of the three its price needs. */
unsigned int bit0_clear_read0(void) { unsigned char xdata src; return src & 0xFE; }

/* REMOVED BY THE LINKER: a site of 0x32A2, the second of the three its price needs. */
unsigned int bit0_clear_read1(void) { unsigned char xdata src; return src & 0xFE; }

/* REMOVED BY THE LINKER: a site of 0x32A2, the third of the three its price needs. */
unsigned int bit0_clear_read2(void) { unsigned char xdata src; return src & 0xFE; }

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: the fourth site of 0x32A2.
 * MEASURED: with three sites the block is laid out among the 2s after 0x340E. */
unsigned int bit0_clear_read3(void) { unsigned char xdata src; return src & 0xFE; }

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: the fifth site of 0x32A2.
 * MEASURED: with four sites the block is laid out among the 5s after 0x3370. */
unsigned int bit0_clear_read4(void) { unsigned char xdata src; return src & 0xFE; }

/* ------------------------------------------------------------------ 0x5AC1, 431 bytes
 *
 * Picks the size the scaler runs at: the smaller of the received and driven timings in
 * each axis, clamped against win_max (1920x1080), the width halved when the window would
 * exceed PIXEL_BUDGET (1920*1080*120 px/s) across in_fps + stream_fps. Programs
 * rx_interlace_set (0xF582.6 + 0xF5A4.2, Note 96), scaler size (0xF601..0xF60F), Q12 ratios
 * (0xF65B..0xF663), and block strobes 0xF600.0 / 0xF620.0.
 */
void scaler_window_apply(void)
{
    struct frame_size src, dst, win;
    unsigned char flags;

    in_vfreq_x100 = in_timing.vfreq;
    flags = in_timing.polarity;
    if ((flags & 1) == 0)                       /* interlaced (SYNC_PROGRESSIVE clear): frame rate = field/2 */
        in_vfreq_x100 /= 2;

    src.width  = in_timing.hactive;
    src.height = in_timing.vactive;
    dst.width  = out_timing.hactive;
    dst.height = out_timing.vactive;

    if ((flags & 1) == 0) {                     /* interlaced: field height + 0xF582.6/0xF5A4.2 */
        src.height /= 2;
        rx_interlace_set(1);
    } else {
        rx_interlace_set(0);
    }

    /* Clamp intermediate scaler window to min(src, dst, win_max) per axis */
    win.width = src.width < dst.width ? src.width : dst.width;
    if (win.width > win_max.width)
        win.width = win_max.width;
    win.height = src.height < dst.height ? src.height : dst.height;
    if (win.height > win_max.height)
        win.height = win_max.height;

#ifdef MS2131_LIB2027
    /* lib: also halved above 170 MHz in; 1280 for any 2560 wide input of 1080 lines or more */
    if (PIXEL_BUDGET / win.height / (in_vfreq_x100 / 100 + stream_fps) < win.width ||
        in_timing.pixclk > 17000)
        win.width /= 2;

    if (in_timing.hactive == 2560 && in_timing.vactive >= 1080 &&
        out_timing.hactive == 1920 && out_timing.vactive == 1080 &&
        in_timing.vfreq >= 4900 && stream_fps > 50)
        win.width = 1280;
#else
    /* Bandwidth cap: halve win.width if win.width * win.height * (in_fps + out_fps) > budget */
    if (PIXEL_BUDGET / win.height / (in_vfreq_x100 / 100 + stream_fps) < win.width)
        win.width /= 2;

    /* 1440p at 49 Hz or more in, 1080p above 50 fps out: a window 1280 wide */
    if (in_timing.hactive == 2560 && in_timing.vactive == 1440 &&
        out_timing.hactive == 1920 && out_timing.vactive == 1080 &&
        in_timing.vfreq >= 4900 && stream_fps > 50)
        win.width = 1280;
#endif

    frame_rate_mode(3000, 6000);                /* 30 < 60: clears 0xF58E[5,1] + 0xF582[7] */
    scaler_set_size(&src, &win);                /* 0xF601..0xF60F size + decimation */
    scaler_ratio_set(&win, &dst);               /* 0xF65B..0xF663 Q12 upscale ratios */
    f600_bit0_set();                            /* 0xF600.0 scaler block strobe (Note 96) */
    f620_bit0_set();                            /* 0xF620.0 OTG block strobe (Note 96) */
}

/* ------------------------------------------------------------------ 0x8ED3, 201 bytes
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

/* The two switches below compile as jump tables, each a full site of 0x31ED (MOV B,#3 /
 * MUL AB / add to DPH, the table index). The image has two sites, audio_route_set and
 * pad_nibble_set, and 0x31ED is cut from them alone, saving 3; but it is laid out between
 * 0x31E6 and 0x31F8, which save 12 and 17. Each table adds 7: two make 17, the tie with
 * 0x31F8 that pad_nibble_set's place decides. A switch takes a table at seven dense cases;
 * six compile as a DEC/JZ chain. CHOSEN, not evidenced, for both: everything inside the
 * switches, and their names. Above cta_block_filter: in lib the block (0x252C) ties
 * cta_block_filter's dtd block (0x2537) and goes first only with a site above it; ours is
 * the same either way.
 */
/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: a third site of 0x31ED.
 * MEASURED: with neither switch 0x31ED is laid out among the 3s after 0x33DF. */
void select_a(unsigned char sel)
{
    unsigned char xdata state;

    switch (sel) {
    case 1: state = 1; break;
    case 2: state = 2; break;
    case 3: state = 3; break;
    case 4: state = 4; break;
    case 5: state = 5; break;
    case 6: state = 6; break;
    case 7: state = 7; break;
    }
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: a fourth site of 0x31ED.
 * MEASURED: with one switch 0x31ED is laid out among the 10s after 0x3286, with three
 * after 0x3175. */
void select_b(unsigned char sel)
{
    unsigned char xdata state;

    switch (sel) {
    case 1: state = 1; break;
    case 2: state = 2; break;
    case 3: state = 3; break;
    case 4: state = 4; break;
    case 5: state = 5; break;
    case 6: state = 6; break;
    case 7: state = 7; break;
    }
}

/* ------------------------------------------------------------------ 0x1528, 1499 bytes
 *
 * Rewrites one 128 byte CTA-861 extension block of the sink's EDID in place so that it only
 * advertises what this capture path can carry (CTA-861 Data Block Collection,
 * work/analysis/edid.md, work/analysis/90-the-colour-path-between-two-builds.md): repacks
 * the data blocks, substitutes 4K p50/p60 VICs with p25/p30 twins, caps the HDMI 1.4 VSDB,
 * optionally appends a YCbCr 4:2:0 VDB, halves DTD pixel clocks >= 340 MHz, compacts DTDs
 * over freed space, copies cfg.ycc into CTA byte 3 [5:4], and fixes the additive checksum.
 *
 * lib: SADs other than LPCM are zeroed; a 4:2:0 VDB is kept, a 4:2:0 capability map dropped
 * and, like EDID_FIX_ADD_Y420, answered with the appended 4:2:0 VDB; a DTD's horizontal
 * blanking is widened to 110; basic audio is claimed.
 */
void cta_block_filter(u8 *e, struct edid_info cfg, u16 cta_base, u16 cta_caps)
{
    u16 j;
    u16 k;
    u16 dtd;
    u8  nd;
    u16 clk;
    u16 i;
    u16 w;
    u8  tag;
    u8  len;
#ifdef MS2131_LIB2027
    u16 hblank;
    u8  y420_cmdb = 0;
#endif
    struct vic_sub map[6] = {           /* 4K p50 and p60 to their p25 and p30 twins */
        { 96, 94, 0 }, { 97, 95, 0 }, { 101, 99, 0 },
        { 102, 100, 0 }, { 106, 104, 0 }, { 107, 105, 0 }
    };
    u8  cnt;
    bit cta_drop;

    cnt = 0;
    dtd = cta_base + e[cta_base + CTA_DTD_OFFSET];  /* byte 2: start of DTDs in this block */
    w = i = cta_base + CTA_DATA;        /* i reads, w writes; repacks data blocks in place */

    /* Walk CTA-861 Data Block Collection: header byte = [7:5] tag | [4:0] payload length */
    while (i < dtd) {
        tag = (e[i] & CTA_TAG_MASK) >> CTA_TAG_SHIFT;
        len = e[i] & CTA_LEN_MASK;
        switch (tag) {
        case CTA_TAG_AUDIO:             /* 3-byte Short Audio Descriptors (SAD) */
#ifdef MS2131_LIB2027
            for (j = i + 1; j <= i + len; j += 3) {
                if ((e[j] & SAD_FMT_MASK) != SAD_FMT_LPCM) {    /* drop non-LPCM codecs */
                    e[j] = 0;
                    e[j + 1] = 0;
                    e[j + 2] = 0;
                }
            }
#endif
            cta_drop = 0;
            /* Cap first SAD max-channels field [2:0] = ch - 1 (1=2ch, 5=6ch, 7=8ch) */
            if (cta_caps & EDID_FIX_AUDIO_2CH) { e[i + 1] &= SAD_MAX_CH_KEEP; e[i + 1] |= 1; }
            if (cta_caps & EDID_FIX_AUDIO_6CH) { e[i + 1] &= SAD_MAX_CH_KEEP; e[i + 1] |= 5; }
            if (cta_caps & EDID_FIX_AUDIO_8CH) { e[i + 1] &= SAD_MAX_CH_KEEP; e[i + 1] |= 7; }
            break;
        case CTA_TAG_VIDEO:             /* Short Video Descriptors (SVD): remap 4K50/60 VICs */
            cta_drop = 0;
            if (cfg.unsupported == 0)
                break;
            for (j = i + 1; j <= i + len; j++) {
                if ((e[j] & VIC_NATIVE_MASK) > VIC_SVD_PLAIN && e[j] > VIC_LAST_KEPT) {
                    for (k = 0; k < 6; k++) {
                        if (e[j] == map[k].vic) {
                            e[j] = map[k].sub;
                            if (map[k].seen == 0)
                                cnt++;
                            map[k].seen = 1;
                            break;
                        }
                    }
                }
            }
            if (cta_drop) {                     /* squeeze the zeroed VICs out */
                k = w;
                for (j = i; j <= i + len; j++)
                    if (e[j])
                        e[w++] = e[j];
                e[k] = (e[k] & 0xe0) | (w - k - 1);
            }
            break;
        case CTA_TAG_SPEAKER:
        case CTA_TAG_VESA_DTC:
            cta_drop = 0;
            break;
        case CTA_TAG_VENDOR:            /* Keep HDMI 1.4 VSDB (OUI 00-0C-03); drop others */
            if (e[i + 1] == HDMI_OUI_0 && e[i + 2] == HDMI_OUI_1 && e[i + 3] == HDMI_OUI_2) {
                if ((cta_caps & EDID_FIX_NO_DC) && len >= VSDB_DC_FLAGS)
                    e[i + VSDB_DC_FLAGS] &= VSDB_DC_KEEP;       /* strip DC_48/36/30/Y444 */
                if (cfg.unsupported && len >= VSDB_MAX_TMDS &&
                    e[i + VSDB_MAX_TMDS] >= VSDB_TMDS_340)
                    e[i + VSDB_MAX_TMDS] = VSDB_TMDS_300;       /* clamp Max_TMDS 340->300 MHz */
                cta_drop = 0;
            } else {
                cta_drop = 1;                   /* not the HDMI 1.4 VSDB, drop it */
            }
            break;
        case CTA_TAG_EXTENDED:
            /* Kept: the ones listed. Dropped: HDR metadata, the sink's own 4:2:0 blocks (lib
             * keeps the VDB, drops the capability map) and the rest. */
            switch (e[i + 1]) {
            case CTA_EXT_VIDEO_CAP:
            case CTA_EXT_VSVDB:
            case CTA_EXT_COLORIMETRY:
#ifdef MS2131_LIB2027
            case CTA_EXT_Y420_VDB:
#endif
            case CTA_EXT_MISC_AUDIO:
            case CTA_EXT_VSADB:
                cta_drop = 0;
                break;
#ifdef MS2131_LIB2027
            case CTA_EXT_Y420_CMDB:
                y420_cmdb = 1;
                /* fall through */
#endif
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
            if (i != w)
                memcpy(e + w, e + i, len + 1);
            w += len + 1;
        }
        i += len + 1;
    }

#ifdef MS2131_LIB2027
    if (dtd != EDID_BLOCK) {            /* widen DTD hblank (byte 4[3:0]:byte 3) to >= 110 px */
        nd = CTA_DTD_MAX;
        len = DTD_LEN;
        for (j = 0; j < nd; j++) {
            if (e[dtd] == 0)
                break;
            if (dtd >= cta_base + EDID_CHECKSUM)
                break;
            hblank = ((e[dtd + 4] & 0x0f) << 8) + e[dtd + 3];
            if (hblank < DTD_HBLANK_MIN) {
                hblank = DTD_HBLANK_MIN;
                e[dtd + 3] = hblank;
                e[dtd + 4] &= 0xf0;
                e[dtd + 4] |= hblank >> 8;
            }
            dtd += len;
        }
        dtd = cta_base + e[cta_base + CTA_DTD_OFFSET];
    }
#endif

    if (cfg.unsupported) {
        /* Append YCbCr 4:2:0 VDB (ext tag 0x0E) listing substituted 4K50/60 VICs */
#ifdef MS2131_LIB2027
        if (((cta_caps & EDID_FIX_ADD_Y420) || y420_cmdb == 1) && cnt) {
#else
        if ((cta_caps & EDID_FIX_ADD_Y420) && cnt) {
#endif
            tag = CTA_TAG_EXTENDED;
            len = cnt + 1;
            e[w++] = (tag << CTA_TAG_SHIFT) | len;
            e[w++] = CTA_EXT_Y420_VDB;
            for (j = 0; j < 6; j++)
                if (map[j].seen)
                    e[w++] = map[j].vic;
        }
        /* dtd is 128 only for the block at EDID_EXT1 with DTD offset 0: no data blocks
           and no DTDs. */
        if (dtd != EDID_BLOCK) {
            nd = CTA_DTD_MAX;
            len = DTD_LEN;
            for (j = 0; j < nd; j++) {
                if (e[dtd] == 0)
                    break;
                if (dtd >= cta_base + EDID_CHECKSUM)
                    break;
                clk = e[dtd] + ((u16)e[dtd + 1] << 8);  /* DTD pixel clock, 10 kHz LE */
                if (clk >= DTD_PIXCLK_HALVE) {          /* >= 340 MHz -> halve */
                    clk >>= 1;
                    /* MEASURED: the mask is cta_base + 127, not 0xFF. It compiles to
                       ANL A,R7 with R7 = low(cta_base) + 0x7F. */
                    e[dtd] = clk & (cta_base + 127);
                    e[dtd + 1] = clk >> 8;
                }
                dtd += len;
            }
            dtd = cta_base + e[cta_base + CTA_DTD_OFFSET];
            if (w != dtd) {                     /* move the DTDs down over the hole */
                e[cta_base + CTA_DTD_OFFSET] = w - cta_base;
                memcpy(e + w, e + dtd, (int)j * (int)len);
            }
            w += j * len;
        }
        memset(e + w, 0, cta_base + EDID_BLOCK - w);
    }
    /* Copy sink YCbCr 4:4:4 / 4:2:2 capability bits into CTA byte 3 [5:4] (Note 90) */
    if ((e[cta_base + CTA_FLAGS] & CTA_YCC) != cfg.ycc) {
        e[cta_base + CTA_FLAGS] &= ~CTA_YCC;
        e[cta_base + CTA_FLAGS] |= cfg.ycc & CTA_YCC;
    }
#ifdef MS2131_LIB2027
    if ((e[cta_base + CTA_FLAGS] & CTA_BASIC_AUDIO) == 0)
        e[cta_base + CTA_FLAGS] |= CTA_BASIC_AUDIO;
#endif
    /* CTA-861 8-bit additive checksum: sum of all 128 bytes == 0 (mod 256) */
    e[cta_base + EDID_CHECKSUM] = 0;
    for (j = cta_base; j < cta_base + EDID_CHECKSUM; j++)
        e[cta_base + EDID_CHECKSUM] -= e[j];
}

/* ------------------------------------------------------------------ 0xB431, 116 bytes
 *
 * Config nibbles across 0xF017..0xF01A and 0xF01D (work/analysis/96-the-registers-without-names.md:
 * 'pad drive' is unproven and which pins each nibble controls is unknown; 0xF01B/0xF01C are
 * not reachable here). Before edid_patch_image: its jump table is a full site of 0x31ED,
 * which ties 0x31F8 (edid_patch_image) at 17 once the two removed switches above
 * cta_block_filter are counted.
 */
void pad_nibble_set(unsigned char sel, unsigned char v)
{
    switch (sel) {
    case 1: XBYTE[0xF01D] = (XBYTE[0xF01D] & 0xF0) | v; break;          /* 0xF01D[3:0] */
    case 2: XBYTE[0xF017] = (XBYTE[0xF017] & 0xF0) | v; break;          /* 0xF017[3:0] */
    case 3: XBYTE[0xF017] = (XBYTE[0xF017] & 0x0F) | (v << 4); break;   /* 0xF017[7:4] */
    case 4: XBYTE[0xF018] = (XBYTE[0xF018] & 0xF0) | v; break;          /* 0xF018[3:0] */
    case 5: XBYTE[0xF018] = (XBYTE[0xF018] & 0x0F) | (v << 4); break;   /* 0xF018[7:4] */
    case 6: XBYTE[0xF019] = (XBYTE[0xF019] & 0xF0) | v; break;          /* 0xF019[3:0] */
    case 7: XBYTE[0xF019] = (XBYTE[0xF019] & 0x0F) | (v << 4); break;   /* 0xF019[7:4] */
    case 8: XBYTE[0xF01A] = (XBYTE[0xF01A] & 0xF0) | v; break;          /* 0xF01A[3:0] */
    case 9: XBYTE[0xF01A] = (XBYTE[0xF01A] & 0x0F) | (v << 4); break;   /* 0xF01A[7:4] */
    }
}

/* ------------------------------------------------------------------ 0x344B, 853 bytes
 *
 * Rewrites the 512 byte VESA E-EDID 1.4 / CTA-861 image the chip presents on its own DDC
 * (work/analysis/edid.md): DVI-sink basic-audio synthesis, block 0 DTD / Display Range
 * Limits retiming, and each CTA extension through cta_block_filter (handling both direct
 * block 1 CTA and a VESA Extension Block Map 0xF0 pointing to blocks 2 and 3).
 * vic_half and nvic are dead here; C51 still emits the 18 byte copy from code, and so does
 * the image.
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
#ifdef MS2131_LIB2027
    unsigned char tag;
#endif

    /* DVI sink: synthesize 1 CTA extension claiming basic audio (+ minimal HDMI VSDB in lib) */
    if (rec.hdmi == 0) {
        if (mode & EDID_FIX_DVI_AUDIO) {
            p[EDID_EXT_COUNT] = 1;
            p[EDID_CHECKSUM] = 0;
            for (i = 0; i < EDID_CHECKSUM; i++)
                p[EDID_CHECKSUM] -= p[i];
#ifdef MS2131_LIB2027
            memset(p + EDID_EXT1, 0, EDID_BLOCK);
            p[EDID_EXT1] = EDID_TAG_CEA;
            p[EDID_EXT1 + 1] = 3;                           /* CTA-861 revision */
            p[EDID_EXT1 + CTA_DTD_OFFSET] = CTA_DATA;
#endif
            p[EDID_EXT1 + CTA_FLAGS] = CTA_BASIC_AUDIO;     /* and no native DTDs */
#ifdef MS2131_LIB2027
            tag = CTA_TAG_VENDOR;
            dtdlen = 5;
            p[EDID_EXT1 + CTA_DTD_OFFSET] += dtdlen + 1;
            p[EDID_EXT1 + CTA_DATA] = (tag << CTA_TAG_SHIFT) | dtdlen;
            p[EDID_EXT1 + CTA_DATA + 1] = HDMI_OUI_0;
            p[EDID_EXT1 + CTA_DATA + 2] = HDMI_OUI_1;
            p[EDID_EXT1 + CTA_DATA + 3] = HDMI_OUI_2;
            p[EDID_EXT1 + CTA_DATA + 4] = 0;                /* source physical address 0.0 */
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

    /* Block 0 18-byte descriptors (bytes 54..125): halve DTD pixclk >= 340 MHz, cap 0xFD */
    if (rec.unsupported) {
        off = EDID_DTD0;
        ndtd = EDID_DTD_COUNT;
        dtdlen = DTD_LEN;
        for (i = 0; i < ndtd; i++) {
            pixclk = (p[off + 1] << 8) + p[off];            /* 10 kHz LE; 0 = display desc */
            if (pixclk >= DTD_PIXCLK_HALVE) {
                pixclk >>= 1;
                p[off] = pixclk;
                p[off + 1] = pixclk >> 8;
            } else if (p[off] == 0 && p[off + 1] == 0 && p[off + 2] == 0 &&
                       p[off + 3] == DESC_RANGE_LIMITS &&
                       p[off + RANGE_MAX_PIXCLK] >= RANGE_PIXCLK_340) {
                p[off + RANGE_MAX_PIXCLK] = RANGE_PIXCLK_300;   /* 10 MHz units: 340 -> 300 */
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
    /* Block 1 is an extension block map (0xF0): bytes 1 and 2 hold tags of blocks 2 and 3. */
    } else if (p[EDID_EXT1 + 1] != EDID_TAG_CEA && p[EDID_EXT1 + 2] != EDID_TAG_CEA) {
        /* Neither block 2 nor 3 is CEA: drop all extensions */
        p[EDID_EXT_COUNT] = 0;
        p[EDID_CHECKSUM] = 0;
        for (i = 0; i < EDID_CHECKSUM; i++)
            p[EDID_CHECKSUM] -= p[i];
        memset(p + EDID_EXT1, 0, 3 * EDID_BLOCK);
    } else if (p[EDID_EXT1 + 1] == EDID_TAG_CEA && p[EDID_EXT1 + 2] != EDID_TAG_CEA) {
        /* Only block 2 is CEA: promote to block 1 and filter */
        p[EDID_EXT_COUNT] = 1;
        p[EDID_CHECKSUM] = 0;
        for (i = 0; i < EDID_CHECKSUM; i++)
            p[EDID_CHECKSUM] -= p[i];
        memcpy(p + EDID_EXT1, p + EDID_EXT2, EDID_BLOCK);
        memset(p + EDID_EXT2, 0, 2 * EDID_BLOCK);
        cta_block_filter(p, rec, EDID_EXT1, mode);
    } else if (p[EDID_EXT1 + 1] != EDID_TAG_CEA && p[EDID_EXT1 + 2] == EDID_TAG_CEA) {
        /* Only block 3 is CEA: promote to block 1 and filter */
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

/* ------------------------------------------------------------------ 0x6B5A, 328 bytes
 *
 * The E-DDC loop-out EDID service state machine, one pass per tick over edid_service_state
 * (work/analysis/edid.md, work/analysis/90-the-colour-path-between-two-builds.md):
 *   0 (EDID_ST_READ)     a sink is present (hd_tx_shell_hpd): read its EDID, or fall back
 *                        to the ROM image, patch it and push it to the slave RAM. A changed
 *                        extension count or checksum drops the receiver's hot plug
 *                        (hdmi_rx_controller_hpd_set) and goes to 2, unchanged -> 1.
 *   2 (EDID_ST_HPD_HOLD) hold the hot plug down for hpd_hold_countdown, then re-derive it
 *                        and go to 1.
 *   1 (EDID_ST_IDLE)     idle. unplug_timeout counts the sink's absence down to the ROM
 *                        image, then back to 0 with edid_stale set.
 * The tail re-derives the hot plug on any change in the source detect (src_detected,
 * SRC_DETECT bit 0), which src_det_last holds.
 *
 * edid_patch_image is called with its three arguments: 0x6BA4 copies live_record into its
 * parameter block through 0x303F, stores 3 at the mode slot and loads the pointer.
 *
 * lib: the sink EDID read is retried once after 100 ms; the transmitter is stopped and muted
 * when the sink goes, and re-sent the last mode (prev_info) when it is back (note 90).
 */
void edid_task(void)
{
    bit hpd      = hpd_level;
    bit sink_hpd = hd_tx_shell_hpd();               /* loop-out sink HPD (HD_TX_SHELL_STATUS.0) */
    bit src_det  = src_detected();                  /* HDMI RX 5V detect (SRC_DETECT.0) */

    switch (edid_service_state) {
    case EDID_ST_READ:
        if (sink_hpd) {
#ifdef MS2131_LIB2027
            i2c_half_select(0);                     /* slow bit-bang I2C timing for E-DDC */
#endif
            if (!edid_read(edid_src, &live_record)) {
#ifdef MS2131_LIB2027
                spin2(100);
                if (!edid_read(edid_src, &live_record)) {
                    memcpy(edid_ram_img, fallback_edid_img, 2 * EDID_BLOCK);
                    live_record = fallback_info;
                } else {
                    edid_patch_image(edid_src, live_record,
                                     EDID_FIX_DVI_AUDIO | EDID_FIX_AUDIO_2CH);
                    memcpy(edid_ram_img, edid_src, 4 * EDID_BLOCK);
                }
#else
                memcpy(edid_ram_img, fallback_edid_img, 2 * EDID_BLOCK);
                live_record = fallback_info;
#endif
            } else {
                edid_patch_image(edid_src, live_record,
                                 EDID_FIX_DVI_AUDIO | EDID_FIX_AUDIO_2CH);
                memcpy(edid_ram_img, edid_src, 4 * EDID_BLOCK);
            }
            hdmi_rx_edid_config(edid_ram_img, edid_ram_img[EDID_EXT_COUNT]);
            /* Pulse RX HPD low if EDID ext count/checksum changed or marked stale */
            if (edid_written.ext != edid_ram_img[EDID_EXT_COUNT]
                || edid_written.sum != edid_ram_img[EDID_CHECKSUM]
                || edid_stale != 0) {
                edid_written.ext = edid_ram_img[EDID_EXT_COUNT];
                edid_written.sum = edid_ram_img[EDID_CHECKSUM];
                hdmi_rx_controller_hpd_set(0);
                hpd_hold_countdown = HPD_HOLD_POLLS;
                edid_service_state = EDID_ST_HPD_HOLD;
            } else {
#ifdef MS2131_LIB2027
                hdmi_mode_apply(&prev_info);
                hd_tx_shell_video_mute_enable(0);
                hd_tx_shell_audio_mute_enable(0);
#endif
                edid_service_state = EDID_ST_IDLE;
                unplug_timeout = UNPLUG_POLLS;
            }
        }
        break;

    case EDID_ST_HPD_HOLD:
        hpd_hold_countdown--;
        if (hpd_hold_countdown == 0 || !sink_hpd) {
            hdmi_rx_controller_hpd_set((hpd || sink_hpd) && src_det);
#ifdef MS2131_LIB2027
            hdmi_mode_apply(&prev_info);            /* Note 90: re-send last TX mode on hotplug */
            hd_tx_shell_video_mute_enable(0);
            hd_tx_shell_audio_mute_enable(0);
#endif
            edid_service_state = EDID_ST_IDLE;
            unplug_timeout = UNPLUG_POLLS;
            edid_stale = 0;
        }
        break;

    case EDID_ST_IDLE:
        if (!sink_hpd) {
            if (unplug_timeout > 0) {               /* debounce sink unplug for UNPLUG_POLLS */
                unplug_timeout--;
                if (unplug_timeout == 0) {
#ifdef MS2131_LIB2027
                    hd_tx_stop();                   /* Note 90: stop/mute TX on sink unplug */
                    hd_tx_shell_video_mute_enable(1);
                    hd_tx_shell_audio_mute_enable(1);
#endif
                    memcpy(edid_ram_img, fallback_edid_img, 2 * EDID_BLOCK);
                    live_record = fallback_info;
                    hdmi_rx_edid_config(fallback_edid_img, fallback_edid_img[EDID_EXT_COUNT]);
                }
            } else {
                edid_service_state = EDID_ST_READ;
                edid_stale = 1;
            }
        } else if (unplug_timeout != UNPLUG_POLLS) {    /* sink returned mid-debounce: re-read */
            edid_service_state = EDID_ST_READ;
        }
        break;
    }

    /* Update RX HPD whenever upstream 5V source-detect changes */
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

/* ------------------------------------------------------------------ 0x6F23, 280 bytes
 *
 * The input clock monitor: two pixel clock samples a second apart; a jump of more than two
 * percent is a mode change, which restarts the receiver through rx_bringup.
 */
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
    input_valid_cnt = 0;

    md_recheck_cnt = 0;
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
        hdmi_rx_controller_hdcp_data_enable(0);
        ceavid_bit1_apply(0);
        if (prev_rate >= TMDS_CLK_MIN) {
            hdmi_rx_hdmi_interrupt_get_status(AKSV_RCV_ISTS);
            hdmi_rx_controller_reset(HDMI_RX_CTRL_HDMI);
            rx_phy_default();
        }
    }

    prev_rate = rate_now;
}

/* ------------------------------------------------------------------ 0x1B03, 1068 bytes
 *
 * One poll step of the HDMI input, the SDK sample's ms7200_media_service with this chip's
 * additions: EDID service, the no-signal floor, the restart on a mode detection event or
 * when the timing moves from meas_timing_rec, the configuration once the timing holds,
 * then the AV mute, InfoFrame, ACR and audio FIFO follow-up while the input is valid.
 * Last of the functions with ties to decide.
 *
 * The AVI_RCV_ISTS and AIF_RCV_ISTS tests read byte 1 of the long through 0x33F2, which
 * lacks the two dead INC DPTR of the long load: C51 drops them when it has register
 * information for the call that follows, both defaults being earlier in this file. The
 * VSI_RCV_ISTS test reads byte 2 and keeps its INC DPTR, as the image does at 0x1E90.
 *
 * hdmirx_interrupt_get_and_clear (0xB58B, audio_clock.c) takes (index, flag, clr): index in
 * R7, the long flag and the bit clr in its parameter blocks, flag at 0x1AE2 and clr at 0x20.3
 * in the image. (0, 0xFFFFFFFF, 1) reads and clears every PDEC interrupt. The image stores
 * flag (?C?LSTKXDATA, FF FF FF FF) and then sets 0x20.3, the order C51 stores the two.
 * MEASURED: with 0x20.3 a global set before a two argument call, 0x1B03 builds 1333 bytes
 * against 1068 and its nine tails miss.
 *
 * lib: the RX PHY is re-initialised after repeated PHY mode steps; the AIF default is the
 * audio one; prev_info records what the transmitter was given and no mute is released at lock;
 * an ACR change re-runs the audio setup only when the ACR rate moved by 2 % or N changed;
 * 0xFC16 is tested on bits 1:0.
 */
bit input_state_task(void)
{
    unsigned long   vid_status;
    struct hdmi_info cur_mode;
    unsigned long   fs_hz;
    unsigned char   scaler_ctl;
    struct in_mode  in_req;
    unsigned char   polled_byte;
    unsigned int    phy_mode;
    struct video_timing   rx_timing;
    unsigned char   hdmi_vic_raw;
#ifdef MS2131_LIB2027
    unsigned long   acr_n;
    unsigned long   acr_cts;
    unsigned long   fs_acr;
#endif
    bit             timing_ok;
    bit             mode_restart;

    vid_status = 0;
    polled_byte = 0;
    timing_ok = 0;
    mode_restart = 0;
    hdmi_vic_raw = 0;
    edid_task();

    /* Phase 1: no-signal floor (5 MHz) and PHY EQ step / clock-change guard */
    if (prev_rate < TMDS_CLK_MIN) {
        hd_tx_stop();
        md_recheck_cnt = 0;
        return 0;
    }
    if (hdmi_rx_hdmi_interrupt_get_status_ext(CLK_CHANGE_ISTS))
        return 0;

    phy_mode = phy_mode_step(prev_rate);
#ifdef MS2131_LIB2027
    if ((phy_mode & PHY_MODE_STEPPED) != 0) {
        phy_steps++;
        if (!in_is_valid && input_valid_cnt >= RX_RETRY_REINIT) {
            input_valid_cnt = 0;
            if (phy_steps >= 2) {                   /* Note 90: re-init RX PHY after 2 steps */
                rx_phy_reinit();
                spin2(5);
                phy_steps = 0;
                return 0;
            }
        }
    }
#else
    if ((phy_mode & PHY_MODE_STEPPED) != 0 && !in_is_valid) {
        if (input_valid_cnt >= RX_RETRY_RESET)
            input_valid_cnt = 0;
    }
#endif
    if ((phy_mode & SETTLE_CLK_CHANGE) != 0)
        return 0;
    if (!in_is_valid)
        md_recheck_cnt = 0;

    /* Phase 2: mode-detect interrupt check and MDT_RECHECK_POLLS debounce */
    vid_status = hdmi_rx_get_mdt_interrupt_status(MDT_USTB_ISTS | MDT_HACT_PIX_ISTS |
                                                  MDT_DE_ACTIVITY_ISTS | MDT_HS_ACT_ISTS);
    if (vid_status) {
        if (in_is_valid && !av_muted && (phy_mode & PHY_MODE_STEPPED) != 0 &&
            md_recheck_cnt == 0)
            md_recheck_cnt = 1;                     /* defer restart across PHY step glitch */
        if (md_recheck_cnt == 0)
            mode_restart = 1;
    }

    if (md_recheck_cnt >= 1) {
        md_recheck_cnt++;
        if (md_recheck_cnt >= MDT_RECHECK_POLLS) {
            md_recheck_cnt = 0;
            if (hdmirx_input_timing_get(&rx_timing)) {
                if (timing_differs(&meas_timing_rec, &rx_timing))
                    mode_restart = 1;
            } else {
                mode_restart = 1;
            }
        }
    }

    if (mode_restart) {
        hd_tx_stop();
        audio_mute_set();
        video_mute_set(1);
        ceavid_bit1_apply(0);
        hdmirx_interrupt_get_and_clear(RX_INT_INDEX_PDEC, PDEC_ALL_ISTS, 1);
        av_muted = 1;
        input_valid_cnt = 0;
        if (in_is_valid)
            in_is_valid = 0;
    }

    /* Phase 3: initial input lock after RX_STABLE_TIMEOUT (30) clean polls */
    if (!in_is_valid) {
        if (input_valid_cnt < RX_STABLE_TIMEOUT) {
            input_valid_cnt++;
            return 0;
        }
        timing_ok = hdmirx_input_timing_get(&meas_timing_rec);
        if (timing_ok) {
            in_is_valid = 1;
            av_muted = 1;
            asp_fault_held = 0;
            unmute_wait = 0;
            input_valid_cnt = 0;
            ceavid_bit1_apply(0);
            vid_status = hdmirx_interrupt_get_and_clear(RX_INT_INDEX_PDEC, PDEC_ALL_ISTS, 1);
            hdmirx_input_infoframe_get(&cur_mode);
            cur_mode.video_clk = prev_rate;
            prev_info = cur_mode;

            /* The SDK sample's three tests, its AIF arm calling the vendor specific default
             * as the sample does. */
            if (!(vid_status & AVI_RCV_ISTS))
                sys_default_hdmi_video_config();
            if (!(vid_status & AIF_RCV_ISTS))
#ifdef MS2131_LIB2027
                sys_default_hdmi_audio_config();
#else
                sys_default_hdmi_vendor_specific_config();
#endif
            if (!(vid_status & VSI_RCV_ISTS))
                sys_default_hdmi_vendor_specific_config();

            hdmirx_video_config(&cur_mode);
            fs_hz = hdmirx_audio_config(1, prev_rate);

            audio_rate_publish(fs_hz, AUD_RATE_REF);
            cur_mode.audio_rate = iec958_fs_code;
            in_req.colour = cur_mode.color_space;
            in_req.avi_pr = cur_mode.clk_rpt;
            in_req.timing = &meas_timing_rec;
            input_colour_format_apply(&in_req, &in_timing);

            scaler_window_apply();
            spin2(1000 / (in_vfreq_x100 / 100));       /* an input frame, in ms */
            spin2(1000 / (in_vfreq_x100 / 100));       /* an input frame, in ms */
            spin2(1000 / stream_fps);                   /* an output frame */
            /* 0x22E4 is out_timing.vfreq: the block 0x31DC is shared with 0x4B65 in
             * frame_rate_apply, and forms only when both name the same symbol. */
            frame_rate_mode(in_vfreq_x100, out_timing.vfreq);
            unmute_wait = 0;

            /* Loop-out TX sink fallback (Note 90): drop YCbCr 4:4:4/4:2:2 to RGB if sink
             * CEA byte 3 (live_record.ycc) lacks it; clear hdmi_flag for DVI sink. */
            f065_bit3_apply(1);                         /* Note 96: 0xF065.3 = 1 */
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
#ifdef MS2131_LIB2027
            prev_info = cur_mode;                       /* Note 90: save post-fallback TX mode */
#endif
            hdmi_mode_apply(&cur_mode);
#ifndef MS2131_LIB2027
            hd_tx_shell_video_mute_enable(0);
            hd_tx_shell_audio_mute_enable(0);
#endif
            fracpll_pulse_on();
        } else {
            input_valid_cnt = 0;
        }
    }

    /* Phase 4: HDCP/ASP error mute, GCP AV mute, and UNMUTE_POLLS (15) release delay */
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
                video_mute_set(0);
                audio_mute_clear();
            }
        }
    } else {
        unmute_wait = 0;
    }

    /* Phase 5: live InfoFrame checksum change, ACR clock change, and audio FIFO recovery */
    if (in_is_valid) {
        vid_status = hdmirx_interrupt_get_and_clear(RX_INT_INDEX_PDEC, PDEC_ALL_ISTS, 1);
        if (vid_status & (AVI_CKS_CHG_ISTS | AIF_CKS_CHG_ISTS | VSI_CKS_CHG_ISTS)) {
            hdmirx_input_infoframe_get(&cur_mode);
            cur_mode.video_clk = prev_rate;
            /* The dead CLR A at 0x1DED is what C51 leaves of a long mask: & 0xFFUL, not a
             * bare cast. */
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
                scaler_ctl = video_status_get();
                video_mute_set(1);
                link_reapply(&cur_mode);

                fs_hz = hdmirx_audio_config(1, prev_rate);

                audio_rate_publish(fs_hz, AUD_RATE_REF);
                cur_mode.audio_rate = iec958_fs_code;
                in_req.colour = cur_mode.color_space;
                in_req.avi_pr = cur_mode.clk_rpt;
                in_req.timing = &meas_timing_rec;
                input_colour_format_apply(&in_req, &in_timing);

                spin2(1000 / (in_vfreq_x100 / 100));       /* an input frame, in ms */
                spin2(1000 / (in_vfreq_x100 / 100));       /* an input frame, in ms */

                video_mute_set(scaler_ctl & 0x80);

                f065_bit3_apply(1);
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
#ifdef MS2131_LIB2027
                prev_info = cur_mode;
#endif
                hdmi_mode_apply(&cur_mode);
            }
        }
        if (vid_status & (ACR_CTS_CHG_ISTS | ACR_N_CHG_ISTS)) {
#ifdef MS2131_LIB2027
            /* the rate the ACR packet implies, fs = TMDS * N / (128 * CTS) */
            acr_cts = read32(ACR_CTS_REG) & ACR_FIELD_MASK;
            acr_n = read32(ACR_N_REG) & ACR_FIELD_MASK;
            fs_acr = (unsigned long)prev_rate * 100 / 128 * acr_n / acr_cts;
            if ((fs_acr > fs_hz ? fs_acr - fs_hz : fs_hz - fs_acr) > fs_hz / 50 ||
                (vid_status & ACR_N_CHG_ISTS)) {
                fs_hz = hdmirx_audio_config(1, prev_rate);
                audio_rate_publish(fs_hz, AUD_RATE_REF);
                cur_mode.audio_rate = iec958_fs_code;
                iec_fs_apply(iec958_fs_code);
            }
#else
            fs_hz = hdmirx_audio_config(1, prev_rate);
            audio_rate_publish(fs_hz, AUD_RATE_REF);
            cur_mode.audio_rate = iec958_fs_code;
            iec_fs_apply(iec958_fs_code);
#endif
        } else {
            vid_status = hdmirx_audio_fifo_status_get();
            if ((vid_status & AFIF_THS_PASS_STS) &&
                (vid_status & (AFIF_UNDERFL_STS | AFIF_OVERFL_STS))) {
                hdmirx_audio_config(0, prev_rate);
            }
        }
    }

    /* Phase 6: 0xFC16 status watchdog (work/analysis/96-the-registers-without-names.md):
     * reads 0x07 locked, 0x00 idle; after 0x32 bad polls pulses 0xF063 bit 4 (likely
     * 0xFC00..0xFC10 audio clock block restart, unproven; bit meanings unknown). */
    polled_byte = XBYTE[0xFC16];
#ifdef MS2131_LIB2027
    if ((polled_byte & 3) != 3) {
#else
    if (polled_byte != 7) {
#endif
        if (phy_unlock_polls < PHY_UNLOCK_POLLS) {
            phy_unlock_polls++;
            return 1;
        }
        regClearBits(0xF063, 0x10);
        regSetBits(0xF063, 0x10);
        phy_unlock_polls = 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ 0x797A, 274 bytes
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

/* ------------------------------------------------------------------ 0xC029, 95 bytes
 *
 * Sets the output pixel clock divider and the matching PLL target, 960 MHz / div clamped
 * to 48..340 MHz in 10 kHz units.
 */
void pixclk_set_divider(unsigned char div)
{
    unsigned int v;

    XBYTE[0xF006] = 0xF0;
    v = PIXCLK_SRC / div;
    pixel_clk_rate = v;
    if (v < PIXCLK_MIN)
        pixel_clk_rate = PIXCLK_MIN;
    if (pixel_clk_rate > PIXCLK_MAX)
        pixel_clk_rate = PIXCLK_MAX;
    pixel_pll_program(pixel_clk_rate);
    pixclk_wait_ready();
    XBYTE[0xF006] = div - 1;
}

/* ------------------------------------------------------------------ 0xE368, 41 bytes
 *
 * Park the capture path and bring it straight back, restarting the MJPEG encoder with
 * interrupts off when cur_format is 1. The three release statements are the 0x31AC block
 * shared with frame_rate_apply.
 */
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

/* ------------------------------------------------------------------ 0xE391, 41 bytes
 *
 * Hands the HDCP key pair to hdmirx_hdcp_init (0xE5C1, the SDK's ms7200_hdmirx_hdcp_init),
 * through rx_ksv_ref and rx_key_ref: the KSV in R3:R2:R1 and the keys in its parameter
 * block, 0x1AAF in the image. Its caller, hdcp_strap_load (0xEA05), passes the keys in this
 * function's parameter block (0x1AA9) and the KSV in R3:R2:R1.
 *
 * The image reads rx_key_ref back from xdata after storing it (0xE3A4). A plain read reuses
 * the registers (33 bytes) and a volatile one is never lifted into 0x320C/0x30A3 (49), so
 * the cell is read through a second lvalue.
 */
#ifdef MS2131_LIB2027
/* lib 0xBE06: a null KSV or key pointer selects the built in pair; the caller passes nulls. */
void hdcp_keys_set(unsigned char *ksv, unsigned char *keys)
{
    if (ksv == (void *)0 || keys == (void *)0) {
        rx_ksv_ref = hdcp_ksv;
        rx_key_ref = hdcp_keys;
    } else {
        rx_ksv_ref = ksv;
        rx_key_ref = keys;
    }
    hdmirx_hdcp_init(rx_ksv_ref, rx_key_ref);
}
#else
/* Non-lib build: stores caller KSV/key pointers directly and reloads rx_key_ref via alias. */
void hdcp_keys_set(unsigned char *ksv, unsigned char *keys)
{
    rx_ksv_ref = ksv;
    rx_key_ref = keys;
    hdmirx_hdcp_init(rx_ksv_ref, *(unsigned char * xdata *)&rx_key_ref);
}
#endif

/* ------------------------------------------------------------------ 0xE9E6, 28 bytes
 *
 * Pushes an EDID image to the slave RAM, block 0 and its extensions.
 */
void edid_install(unsigned char *edid)
{
    hdmi_rx_edid_config(edid, edid[EDID_EXT_COUNT]);
}

/* ------------------------------------------------------------------ 0xDD1C, 49 bytes
 *
 * Audio serial port defaults (work/analysis/28-audio-output.md 1.4-1.5, dead path in this
 * image): builds an 11-byte record (key 5 = 48 kHz / 12.288 MHz MCLK / 256 fs, format
 * args 1,1, channel map 0..7) for audio_serial_port_apply, raises 0xF00C.5, then sets
 * 0xD09C.3 (Note 96, meaning unknown). t[8] is n again, keeping C51's INC A run.
 */
void d0_block_init(void)
{
    unsigned char t[11];
    unsigned char n = 5;

    t[0] = n;
    t[1] = 1;
    t[2] = 1;
    t[3] = 0;
    t[4] = 1;
    t[5] = 2;
    t[6] = 3;
    t[7] = 4;
    t[8] = n;
    t[9] = 6;
    t[10] = 7;
    audio_serial_port_apply(t);
    f00c_bit5_update(1);
    regSetBits(0xD09C, 0x08);
}

/* ------------------------------------------------------------------ 0x7EA8, 217 bytes
 *
 * Applies one audio route selector, the AudioRoute fields of the flash header
 * (references/repos/ms213x_community/readme.md, audio_route_t; work/analysis/28-audio-output.md,
 * work/analysis/92-where-the-microphone-goes.md section 2,
 * work/analysis/96-the-registers-without-names.md):
 *   1..7   mix3_mode bitmask (HDMI RX 1, I2S1 2, I2S2 4) -> mix3_mode_apply (0xF0A0..0xF0A3)
 *   9..12  i2s1_mode (I2S1 out source) -> 0xF0A4..0xF0A6 and PIN_MUX[6:5]
 *   8, 15  reach d0_block_init (like 10 and 12); unreachable in this build (main passes 5, 9)
 *   13..16 set/clear 0xF065[3:2] and UNIT_OFF bits (Note 92/96)
 * Cases 10 and 12 share their head, which C51 parks after the function as 0x7F81. m is
 * spilled to its frame (0x7EA8) because case 2..7 reads it after the calls.
 */
void audio_route_set(unsigned char m)
{
    switch (m) {
    case MIX3_HDMI_RX:
        mix3_mode_apply(0x10);                      /* HDMI RX only -> AUD_MIX2 = 08 FF */
        break;
    case 2: case 3: case 4: case 5: case 6: case 7: /* mix3_mode bitmask (2=I2S1, 4=I2S2) */
        XBYTE[0xF005] |= 0x08;                      /* Note 96: paired with 0xF00D.3; unknown */
        XBYTE[0xF00D] |= 0x08;
        XBYTE[UNIT_OFF] &= ~UNIT_OFF_4;             /* clear 0xF015.4 */
        mix3_mode_apply(m << 4);
        break;
    case 8:                                         /* dead path: ASP bring-up + 0xF005.4 */
        d0_block_init();
        XBYTE[UNIT_OFF] &= ~UNIT_OFF_4;
        XBYTE[0xF005] |= 0x10;
        break;
    case I2S1_HDMI_RX:                              /* i2s1_mode 9: I2S1 out = HDMI RX */
        XBYTE[UNIT_OFF] &= ~UNIT_OFF_4;
        XBYTE[0xF005] |= 0x10;
        XBYTE[PIN_MUX] &= ~0x40;                    /* clear PIN_MUX[6:5] */
        XBYTE[PIN_MUX] &= ~0x20;
        XBYTE[0xF0A6] |= 0x01;                      /* Note 96: 1=HDMI RX (unproven MUX5 eq) */
        break;
    case I2S1_MIX3_USB_OUT:                         /* i2s1_mode 10 (dead): MIX3 sum both */
        d0_block_init();
        XBYTE[UNIT_OFF] &= ~UNIT_OFF_4;
        XBYTE[0xF005] |= 0x10;
        XBYTE[PIN_MUX] &= ~0x20;
        XBYTE[PIN_MUX] &= ~0x40;
        XBYTE[0xF0A6] &= ~0x01;                     /* select AUD_MIX3 */
        XBYTE[AUD_MIX3] = 0x09;                     /* 0x09 = sum both inputs (Note 92) */
        break;
    case I2S1_MIX3:                                 /* i2s1_mode 11: MIX3 input A */
        XBYTE[UNIT_OFF] &= ~UNIT_OFF_4;
        XBYTE[0xF005] |= 0x10;
        XBYTE[PIN_MUX] &= ~0x20;
        XBYTE[PIN_MUX] &= ~0x40;
        XBYTE[0xF0A6] &= ~0x01;
        XBYTE[AUD_MIX3] = 0x00;
        break;
    case I2S1_USB_OUT:                              /* i2s1_mode 12 (dead): MIX3 pass B (USB) */
        d0_block_init();
        XBYTE[UNIT_OFF] &= ~UNIT_OFF_4;
        XBYTE[0xF005] |= 0x10;
        XBYTE[PIN_MUX] &= ~0x20;
        XBYTE[PIN_MUX] &= ~0x40;
        XBYTE[0xF0A6] &= ~0x01;
        XBYTE[AUD_MIX3] = 0x08;                     /* 0x08 = pass one input (Note 92) */
        XBYTE[AUD_MIX3 + 1] = 0xFF;                 /* input B (Note 96) */
        break;
    case 13:
        XBYTE[0xF065] |= 0x08;                      /* Note 92/96: HD TX = HD RX on S; unproven */
        break;
    case 14:
        XBYTE[UNIT_OFF] &= ~UNIT_OFF_4;
        XBYTE[0xF065] &= ~0x08;
        XBYTE[0xF065] |= 0x04;                      /* Note 96: bit 2 meaning unknown */
        break;
    case 15:                                        /* dead path: ASP bring-up, clear F065[3:2] */
        d0_block_init();
        XBYTE[0xF065] &= ~0x08;
        XBYTE[0xF065] &= ~0x04;
        break;
    case 16:
        XBYTE[UNIT_OFF] &= ~UNIT_OFF_2;             /* clear 0xF015.2 */
        break;
    default:
        XBYTE[0xF065] |= 0x08;
        break;
    }
}

/* ------------------------------------------------------------------ 0xEDAF, 18 bytes
 *
 * Sets or clears bit 4 of 0xF065; the set arm also sets bit 4 of 0xF005. Despite the legacy
 * ddc_ prefix, 0xF065 is unrelated to DDC (work/analysis/96-the-registers-without-names.md,
 * work/analysis/92-where-the-microphone-goes.md: on S it is audio route record [3] != 0).
 * Its tail is the inner entry 0x3185 of audio_route_set's 0x317F.
 */
void ddc_f065_bit4_set(unsigned char on)
{
    if (on) {
        XBYTE[0xF065] |= 0x10;
        XBYTE[0xF005] |= 0x10;
    } else {
        XBYTE[0xF065] &= ~0x10;
    }
}

/* REMOVED BY THE LINKER: the second site of 0x32F3, whose one image site is audio_route_set
 * (0x7EF1). A 14 byte run at one site costs 4; at two it saves 7, and 0x32F3 sits among the
 * 7s, after 0x32E7.
 * MEASURED: without it 0x32F3 is not cut, and 0x7EA8 builds 267 bytes against 217 with its
 * tail 0x7F81 lost. The body is the block; CHOSEN, not evidenced: that it is the whole
 * function, and its name.
 */
void f005_f00d_bit3_set(void)
{
    XBYTE[0xF005] |= 0x08;
    XBYTE[0xF00D] |= 0x08;
}

/* The four copies below are generic pointers moved from one xdata cell to another, each a
 * full site of 0x320C (the three byte load, MOVX A,@DPTR / MOV R1,A / INC DPTR ...) and of
 * 0x30A3 (the store). The image has two of each, both in hdcp_keys_set. A 7 byte run saves
 * 4n - 8 at n sites, nothing at two, so 0x320C proves a third site. Its place says it saves
 * 16, six sites; 0x30A2's place (after 0x3093 at 51, ahead of 0x30AB at 44) says 34 + 4k
 * with the same k. CHOSEN, not evidenced, for all four: that each copy is a function of its
 * own, their names, and that the cells are frame locals.
 */
/* REMOVED BY THE LINKER: the third site of 0x320C, which its price needs.
 * MEASURED: with none of the four 0x320C is not cut and 0xE391 builds 49 bytes against 41. */
void ptr_cell_copy0(void)
{
    unsigned char * xdata dst, * xdata src;

    dst = src;
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: the fourth site of 0x320C and a site of
 * 0x30A3.
 * MEASURED: with one copy 0x30A2, 0x30A3 and 0x320C are MOVED. */
void ptr_cell_copy1(void)
{
    unsigned char * xdata dst, * xdata src;

    dst = src;
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: the fifth site of 0x320C and a site of
 * 0x30A3.
 * MEASURED: with two copies 0x30A2, 0x30A3 and 0x320C are MOVED. */
void ptr_cell_copy2(void)
{
    unsigned char * xdata dst, * xdata src;

    dst = src;
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: the sixth site of 0x320C and a site of
 * 0x30A3.
 * MEASURED: with three copies 0x320C is MOVED, after 0x3239; with five 0x30A2, 0x30A3 and
 * 0x320C are. */
void ptr_cell_copy3(void)
{
    unsigned char * xdata dst, * xdata src;

    dst = src;
}
