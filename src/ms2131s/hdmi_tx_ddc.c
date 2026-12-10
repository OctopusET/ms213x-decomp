/* GUESS: the S object hdmi_tx_ddc.c, bank 0 (work/link/b31s/groups.txt). Members in definition
 * order; of them only those b31s-cal places EXACT, WEAK or RELOC (work/decomp/b31s/cal.tsv),
 * copied from src/ms2131 (hdmi_tx_ddc.c, hdmi_rx_status_regs.c, hdmi_input_regs.c,
 * serial_master_fields.c, usb_event_ring.c, reg8_port.c, iec_fs_apply.c, video_mode_apply.c,
 * hdmi_tx_pll.c, serial_master_fd01.c, swap_mode.c),
 * and those step 10 (M5) edited for S (origin.tsv). */
#include <absacc.h>
#include <string.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"
#include "dwc3.h"
#include "usb.h"

/* MEASURED ?C_INITSEG records 71 and 72 (0 based), 0x1160 and 0x1181, as MS2131's 0x1027
 * and 0x1048: the module's XDATA is 0x1160..0x1181 in S, its names sort hdmi_bank 36,
 * infoframe 62, edid_blocks 123 (work/analysis/91). */
unsigned char xdata hdmi_bank = 0;
unsigned char xdata infoframe[32];         /* the SDK's arrInfoFrameBuffer */
unsigned char xdata edid_blocks = 0;       /* EDID blocks read, base block included */

/* r is a bank 0 address, 0xFB00 + the MS7210 SDK's shell offset (HD_TX_* in ms213x_regs.h) */
#define TXREG(r)   ((unsigned int)hdmi_bank * 0x100 + (r))
#define TXBYTE(r)  (*(unsigned char xdata *)TXREG(r))

#define SWAP16(x)      (((x) << 8) | ((x) >> 8))
#define PUT16LE(a, v)  do { XBYTE[a] = (v); XBYTE[(a) + 1] = (v) >> 8; } while (0)

/* Both I2C engines: a transfer is polled up to BUS_POLLS times, delay_units(1) apart, until
 * the status field is non zero; BUS_OK means it completed. */
#define BUS_STATUS_MASK  0x03
#define BUS_OK           2
#define BUS_POLLS        5000
#define SERM_ACK         0x03    /* SERIAL_STATUS_ACK value that clears SERM_STATUS */
#define DDC_ACK          0x0C    /* and DDC_STATUS */

#define SERM_GO_READ     0x01
#define SERM_GO_WRITE    0x10

/* SERM_MODE[1:0] around a block of PHY writes; what the values select is unknown */
#define SERM_MODE_FIELD  0x03
#define SERM_MODE_HOLD   1       /* before */
#define SERM_MODE_RUN0   0       /* after, then RUN */
#define SERM_MODE_RUN    2
#define SERM_RUN_DELAY   10      /* delay_units between RUN0 and RUN in hdmi_mode_apply */

/* The MS7210 SDK's HD_AUDIO_MODE_E, HD_AUDIO_RATE_E (the IEC 60958 byte 3 fs codes) and
 * HD_AUDIO_LENGTH_E (ms7210_typedef.h) */
#define HD_AUD_MODE_AUDIO_SAMPLE  0
#define HD_AUD_MODE_HBR           1
#define HD_AUD_MODE_DSD           2
#define HD_AUD_MODE_DST           3
#define HD_AUD_RATE_32K           0x03
#define HD_AUD_RATE_88K2          0x08
#define HD_AUD_RATE_96K           0x0A
#define HD_AUD_RATE_176K4         0x0C
#define HD_AUD_RATE_192K          0x0E
#define HD_AUD_LENGTH_24BITS      2

/* Transmitter register fields, as the SDK's shell functions use them */
#define MISC_ACLK_SEL        0x03    /* HD_TX_MISC_ACLK[1:0], the audio clock source */
#define MISC_ACLK_DSD        1
#define MISC_ACLK_SPDIF      3
#define MISC_RST_BIT2        0x04    /* HD_TX_MISC_RST, set for HBR audio; unknown */
#define MISC_CLK_VIDEO_AUDIO 0x05    /* HD_TX_MISC_CLK; which bit is which is unknown */
#define AUDIO_CFG_SPDIF      0x01    /* HD_TX_AUDIO_CFG: S/PDIF data, else I2S */
#define SHELL_DVI            0x01
#define AVMUTE_VIDEO         0x02
#define AVMUTE_AUDIO         0x04
#define MODE_COLOR_SPACE     0xC0
#define MODE_COLOR_SPACE_SHIFT 6
#define MODE_DEEP_COLOR      0x04
#define MODE_COLOR_DEPTH     0x03
#define AUDIO_CH_MASK        0x0F
#define AUDIO_CH_2_EN        0x01    /* 2ch: I2S pair 0 only */
#define AUDIO_CH_8_EN        0x0F    /* >2ch: all 4 I2S pairs */
#define CSC_CTRL_MASK        0x0F    /* CSC_CTRL[3:0]: input + output color space */
#define AUDIO_I2S_LENGTH     0x30
#define AUDIO_I2S_16BIT      0x10
#define AUDIO_RATE_FIELD     0x7F    /* one hot */
#define AUDIO_RATE_SEL_192K  0x01
#define AUDIO_RATE_SEL_96K   0x02
#define AUDIO_RATE_SEL_48K   0x04    /* 44.1 / 48 kHz default */
#define AUDIO_RATE_SEL_176K4 0x08
#define AUDIO_RATE_SEL_88K2  0x10
#define AUDIO_RATE_SEL_32K   0x40
#define AUDIO_RATE_ENABLE    0x80
#define SHELL_STATUS_HPD     0x01

extern bit  always_false(void);
void hd_tx_phy_init(unsigned int clk);
void hd_tx_shell_reset_enable(bit enable);
extern void regModifyDirect(unsigned int addr, unsigned char mask, unsigned char value);

bit  edid_header_check(unsigned char *p);
bit  edid_block_checksum_ok(unsigned char volatile *block);
void ddc_read(unsigned char slave, unsigned char off, unsigned char n, unsigned char *dst);
void ddc_read_seg(unsigned char slave, unsigned char off, unsigned char n, unsigned char *dst);
void edid_parse_descriptors(unsigned char *edid, struct edid_info *info);
unsigned char edid_parse_descriptor(unsigned char volatile *p, unsigned char n,
                                    unsigned char mode, struct edid_info *out);
bit  cea_ext_parse(unsigned char *ext, struct edid_info *caps);
bit  edid_read_extensions(unsigned char last, bit mapped, unsigned char *dst,
                          struct edid_info *info);
void edid_max_mode(unsigned char *vics, unsigned char n, struct edid_info *caps);
void hdmi_vsdb_parse(unsigned char *vsdb, unsigned char len, struct edid_info *caps);
unsigned char hdmi_vic_scan(unsigned char *p, unsigned char n);
void hdmi_send_avi_infoframe(struct hdmi_info *m);
void hdmi_send_audio_infoframe(struct hdmi_info *cfg);
void hdmi_send_vendor_infoframe(struct hdmi_info *m);
void hd_tx_shell_init(void);
void hd_tx_shell_set_audio_rate(unsigned char fs_code);
void hd_tx_shell_set_audio_mode(unsigned char mode);
void hd_tx_shell_set_hd_out(bit on);
void hd_tx_shell_set_audio_bits(unsigned char mode);
void hd_tx_shell_set_audio_channels(unsigned char level);
void hd_tx_shell_set_color_depth(unsigned char v);
void hd_tx_shell_set_color_space(unsigned char v);
void serial_master_mode_apply(bit on);
void serm_mode_select(bit on);
void serm_write16(unsigned char reg, unsigned int val);
void serm_pll_program(unsigned int clk);

#define PHY_BAND0_MAX  4625     /* 46.25 MHz */
#define PHY_BAND1_MAX  9250     /* 92.5 MHz */
#define PHY_BAND3_MIN  18500    /* 185 MHz */

/* InfoFrames (CTA-861; type codes as Linux include/linux/hdmi.h). The header goes to the
 * INFO_TYPE, INFO_VER and INFO_LEN registers, then the checksum and payload through
 * INFO_PACK; the checksum starts from the header's sum, so the frame sums to zero. */
#define INFOFRAME_BUF_SIZE     32
#define INFOFRAME_HDR_LEN      4       /* HB0..HB2 + PB0 checksum */
#define INFOFRAME_TYPE_VENDOR  0x81
#define INFOFRAME_TYPE_AVI     0x82
#define INFOFRAME_TYPE_AUDIO   0x84
#define VSIF_VERSION   1
#define VSIF_LENGTH    0x1B
#define VSIF_VFMT_SHIFT 5
#define AVI_VERSION    2
#define AVI_LENGTH     13
#define AIF_VERSION    1
#define AIF_LENGTH     10
#define AIF_IDX_PB0    3
#define AIF_IDX_PB1    4
#define AIF_IDX_PB2    5
#define AIF_IDX_PB4    7
#define AIF_FLAG_PRESENT 0x80
#define AIF_PB1_CC_MASK  0x07
#define AIF_PB1_CT_MASK  0x0F
#define AIF_PB1_CT_SHIFT 4
#define AIF_PB2_SS_MASK  0x30
#define AIF_PB2_SS_SHIFT 4
#define AIF_PB2_SF_MASK  0x70
#define AIF_PB2_SF_SHIFT 2
#define HDMI_OUI_0     0x03    /* IEEE OUI 00-0C-03, HDMI Licensing, least significant first */
#define HDMI_OUI_1     0x0C
#define HDMI_OUI_2     0x00
#define CTRL_AVI_EN    0x40    /* HD_TX_SHELL_CTRL */
#define CTRL_AUDIO_EN  0x20
#define CFG_VSIF_EN    0x01    /* HD_TX_SHELL_CFG */

#define AVI_PB1_Y_SHIFT       5       /* Y1:Y0 color space */
#define AVI_PB1_Y_MASK        0x60
#define AVI_PB1_AFI_PRESENT   0x10    /* A0: R3..R0 valid */
#define AVI_PB1_S_MASK        0x03    /* S1:S0 scan info */
#define AVI_C_601             1       /* colorimetry C codes */
#define AVI_C_709             2
#define AVI_C_EXTENDED        3
#define AVI_PB2_C_601         0x40    /* C1:C0 colorimetry */
#define AVI_PB2_C_709         0x80
#define AVI_PB2_C_EXTENDED    0xC0
#define HDMI_4X3              1       /* the SDK's HD_4X3 */
#define AVI_PB2_M_4X3         0x10    /* M1:M0 picture aspect */
#define AVI_PB2_M_16X9        0x20
#define AVI_PB2_R_AS_PICTURE  0x08    /* R3..R0: active format as the picture */
#define AVI_PB3_ITC           0x80
#define AVI_PB3_EC_SHIFT      4       /* EC2:EC0 extended colorimetry */
#define AVI_PB3_EC_MASK       0x70
#define AVI_PB3_Q_MASK        0x0C    /* Q1:Q0 RGB quantization range */
#define AVI_PB5_PR_MASK       0x0F    /* PR3:PR0 pixel repetition */
#define AVI_PB5_CN_SHIFT      4       /* CN1:CN0 IT content type */
#define AVI_PB5_CN_MASK       0x30
#define AVI_PB5_YQ_MASK       0xC0    /* YQ1:YQ0 YCC quantization range */
#define AVI_Q_SHIFT           2
#define AVI_VIC_VESA          0x40    /* the SDK takes VIC 64 and up as VESA, sent as 0 */

/* DDC master commands, written to DDC_CMD last. READ8 and SEG_READ8 fill DDC_FIFO, the
 * single byte reads DDC_DATA; the SEG_ forms go through the E-DDC segment pointer. WRITE1 is
 * only in a removed stand-in, its value chosen. */
#define DDC_CMD_READ1      1
#define DDC_CMD_SEG_READ1  2
#define DDC_CMD_WRITE1     3
#define DDC_CMD_READ8      4
#define DDC_CMD_SEG_READ8  8
#define DDC_BURST          8
#define EDDC_SEGPTR_SLAVE  0x60    /* VESA E-DDC segment pointer, 8 bit form */

/* EDID (VESA E-EDID 1.3) and its CTA-861 extension; names as Linux drm_edid where it has
 * them */
#define EDID_SLAVE         0xA0    /* DDC address, 8 bit form */
#define EDID_LENGTH        128
#define EDID_HEADER_LEN    8
#define EDID_HEADER_END    7       /* header bytes 0 and 7 are 0x00, bytes 1..6 are 0xFF */
#define EDID_HEADER_FILL   0xFF
#define EDID_EXT_COUNT     0x7E    /* base block byte: extension blocks that follow */
#define EDID_BUF_LEN       512     /* the base block and up to three extensions */
#define EDID_EXT_MASK      3       /* this firmware reads at most three */
#define EDID_DESC_LEN      18
#define EDID_DTD_COUNT     4       /* four 18-byte descriptors in base block */
#define EDID_DTD_FIRST     0x36    /* first descriptor, the preferred timing */
#define EDID_DESC_TAG_OFF  3       /* display descriptor tag byte offset */
#define EDID_DESC_NAME_LEN 13      /* product name ASCII field length */
/* VESA E-EDID 1.4 18-byte Detailed Timing Descriptor (DTD) byte offsets */
#define DTD_PIXCLK_HI        1
#define DTD_HACTIVE_LO       2
#define DTD_HBLANK_LO        3
#define DTD_HACTIVE_HI       4
#define DTD_VACTIVE_LO       5
#define DTD_VBLANK_LO        6
#define DTD_VACTIVE_HI       7
#define DTD_HSYNC_OFF_LO     8
#define DTD_HSYNC_PW_LO      9
#define DTD_VSYNC_LO         10
#define DTD_SYNC_HI          11
#define DTD_HSIZE_LO         12
#define DTD_VSIZE_LO         13
#define DTD_SIZE_HI          14
#define DTD_HBORDER          15
#define DTD_VBORDER          16
#define DTD_FLAGS            17
#define EDID_BLOCK_MAP     0xF0    /* extension tag: block map (E-EDID 1.3) */
#define CTA_EXT            0x02    /* extension tag */
#define CTA_EXT_REV3       3
#define CTA_YCC_MASK       0x30    /* byte 3: YCbCr 4:4:4 (bit 5) and 4:2:2 (bit 4) */
#define CTA_DB_OFFSET      4       /* first data block */
#define CTA_DB_LEN_MASK    0x1F
#define CTA_DB_AUDIO       1
#define CTA_DB_VIDEO       2
#define CTA_DB_VENDOR      3
#define CTA_DB_EXTENDED_TAG 7
#define CTA_SAD_LEN        3
#define CTA_SAD_FORMAT     0x78    /* audio format code, bits 6:3 */
#define CTA_SAD_LPCM       0x08    /* code 1 */
#define CTA_SVD_VIC        0x7F    /* bit 7 is the native flag */
/* extended tag codes (CTA-861) */
#define CTA_EXT_DB_VIDEO_CAP        0x00
#define CTA_EXT_DB_VENDOR_VIDEO     0x01
#define CTA_EXT_DB_COLORIMETRY      0x05
#define CTA_EXT_DB_MISC_AUDIO       0x10    /* reserved for CTA miscellaneous audio fields */
#define CTA_EXT_DB_VENDOR_AUDIO     0x11
/* the record's values for no timing seen */
#define EDID_NO_PIXCLK     0xFFFF
#define EDID_NO_RATE       0xFFFFFFFF

#define VSDB_MAX_TMDS      7
#define VSDB_FLAGS         8
#define VSDB_LATENCY       0xC0    /* Latency_Fields_Present, I_Latency_Fields_Present */
#define VSDB_VIC_LEN_AT    10      /* HDMI_VIC_LEN byte with no latency fields */
#define HDMI_VIC_UHD       0x01    /* hdmi_vic_scan: a 3840x2160 HDMI_VIC */
#define HDMI_VIC_DCI       0x10    /* a 4096x2160 one */
#define PIXELS_2560X1080   (2560UL * 1080)
#define PIXELS_3840X2160   (3840UL * 2160)
#define PIXELS_4096X2160   (4096UL * 2160)

#define VIC_2560X1080_FIRST   86    /* 86..92 2560x1080, 64:27 */
#define VIC_3840X2160_FIRST   93    /* 93..97 3840x2160 */
#define VIC_4096X2160_FIRST   98    /* 98..102 4096x2160 */
#define VIC_3840X2160W_FIRST  103   /* 103..107 3840x2160, 64:27 */
#define VIC_4K_END            108
#define HD_TX_RST_VIDEO_AUDIO  0x03    /* HD_TX_MISC_RST, set = released; bit order unknown */

extern unsigned char reg_read(unsigned int addr);

#define SERM_T_HIGH  40UL       /* 4.0 us, I2C standard mode tHIGH minimum */
#define SERM_T_LOW   47UL       /* 4.7 us, tLOW minimum */
#define DDC_T_HIGH   200UL
#define DDC_T_LOW    235UL

#define HD_AUD_2CH  1

#define CSC_OUT_SHIFT       2
#define PIXEL_REP_SHIFT     4
#define PIXEL_REP_MASK      0xF8    /* [7:4] and bit 3 */
#define PIXEL_REP_BIT3      0x08    /* always set; unknown */

#define EDID_DESC_TAG_NAME   0xFC  /* display descriptor: product name, 13 characters */
#define EDID_DESC_TAG_RANGE  0xFD  /* display range limits */

/* MEASURED: pblk is edid_parse_descriptor's own parameter block under a second name, as in
 * MS2131 (0x1AF1 there): p at 0x1BE3 and n at 0x1BE6 are ?_edid_parse_descriptor?BYTE, which
 * edid_parse_descriptors' EXACT row binds (work/link/b31s/00-place.tsv); with MS2131's address
 * the row is CONST, every difference this one. */
/* GUESS: the link agrees once its _XDATA_GROUP_ puts that block at 0x1BE3 (M3). An image
 * address in an _at_, as src/ms2131's 0x1AF1: not counted as layout proof. */
static struct {
    unsigned char volatile *ep;
    unsigned char volatile of;
} xdata pblk _at_ 0x1BE3;

/* 10 kHz units. 165 MHz is the DVI and HDMI 1.0-1.2 TMDS limit; why it is the cut here is
 * unknown (ms7210drv_hd_tx_phy_init splits at 20000). */
#define TMDS_165MHZ  16500

/* Forward prototypes for b31s address-order definitions */
void serial_master_timing_apply(unsigned long clk);
unsigned int serm_read16(unsigned char cmd);
void serm_write16_muxed(unsigned char reg, unsigned int val);
void fd04_bit2_apply(bit on);
void hd_tx_shell_video_mute_enable(bit enable);
void hd_tx_shell_null34(bit enable);
void hd_tx_shell_audio_mute_enable(bit enable);
void hd_tx_shell_null36(bit enable);
void hd_tx_stop(void);
void iec_fs_apply(unsigned char fs);
void hd_tx_shell_set_audio_mode(unsigned char audio_mode);
void hd_tx_shell_set_hd_out(bit hd_out);
void hd_tx_shell_set_color_space(unsigned char cs);
void hd_tx_shell_set_color_depth(unsigned char depth);
void hd_tx_shell_set_audio_channels(unsigned char channels);
void hd_tx_shell_set_audio_bits(unsigned char bits);
void hdmi_mode_apply(struct hdmi_info *m);
void fd02_fields_apply(bit on);
unsigned char csc_code(unsigned char cs);
void csc_config(unsigned char cs_in, unsigned char cs_out, unsigned char clk_rpt);
bit hd_tx_shell_hpd(void);
unsigned char edid_parse_descriptor(unsigned char volatile *p, unsigned char n, unsigned char mode, struct edid_info *out);
bit edid_read_extensions(unsigned char last, bit mapped, unsigned char *dst, struct edid_info *info);
bit always_false(void);
bit edid_read(unsigned char *edid, struct edid_info *info);
unsigned char reg_read(unsigned int addr);
void stream_start(void);

/* MEASURED B0:8BBC, 24 B. MS2131 hdmi_tx_ddc.c:serial_master_mode_apply */
/* MS2131 0xEAA4 serial_master_mode_apply: the same through regModify, with a settle between RUN0 and
 * RUN. It brackets the PHY writes of hdmi_mode_apply where the SDK's phy_config powers the
 * PHY and waits 10 ms before it sets the clock. The shared argument setup of the two calls is
 * what 0x3C3D and 0x3C3F lift. */
void serial_master_mode_apply(bit on)
{
    if (on) {
        regModify(SERM_MODE, SERM_MODE_FIELD, SERM_MODE_RUN0);
        delay_units(SERM_RUN_DELAY);
        regModify(SERM_MODE, SERM_MODE_FIELD, SERM_MODE_RUN);
    } else {
        regModify(SERM_MODE, SERM_MODE_FIELD, SERM_MODE_HOLD);
    }
}

/* MEASURED B0:8BD4, 102 B. MS2131 hdmi_tx_ddc.c:_hd_tx_shell_set_audio_rate */
/* MS2131 0xC833 hd_tx_shell_set_audio_rate: the SDK's ms7210drv_hd_tx_shell_set_audio_rate, in its
 * case order; 44.1 and 48 kHz share the default, the SDK's fix for an unusable 44.1 kHz N. */
void hd_tx_shell_set_audio_rate(unsigned char fs_code)
{
    switch (fs_code) {
    case HD_AUD_RATE_96K:   regModify(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_FIELD, AUDIO_RATE_SEL_96K); break;
    case HD_AUD_RATE_32K:   regModify(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_FIELD, AUDIO_RATE_SEL_32K); break;
    case HD_AUD_RATE_88K2:  regModify(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_FIELD, AUDIO_RATE_SEL_88K2); break;
    case HD_AUD_RATE_176K4: regModify(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_FIELD, AUDIO_RATE_SEL_176K4); break;
    case HD_AUD_RATE_192K:  regModify(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_FIELD, AUDIO_RATE_SEL_192K); break;
    default:                regModify(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_FIELD, AUDIO_RATE_SEL_48K); break;
    }
}

/* MEASURED B0:8C4D, 143 B. MS2131 hdmi_tx_ddc.c:_hdmi_send_audio_infoframe, edited: S fills
 * PB1 and PB2 (CTA-861: PB1 CT[7:4] CC[2:0], PB2 SF[4:2] SS[1:0]), where MS2131 sends the
 * channel code as PB1 and PB2 0. The copied text misses at item 39/158 (B0:8C6A): the image
 * clears R7 for PB1 where the copy reloads m. Bit 7 of each field decides: set in
 * audio_channels, CC is 0 (refer to the stream header); set in audio_bits and audio_rate, SS
 * and SF are sent, else 0. */
/* GUESS: bit 7 marks a value taken from the received audio InfoFrame. */
/* MS2131 0xBD17 hdmi_send_audio_infoframe: CTA-861 Audio InfoFrame (type 0x84, ver 1, len 10):
 * HB0..HB2 in infoframe[0..2], PB0 checksum in [3], PB1..PB10 in [4..13]. */
void hdmi_send_audio_infoframe(struct hdmi_info *cfg)
{
    unsigned char i;
    unsigned char pb;

    regClearBits(TXREG(HD_TX_SHELL_CTRL), CTRL_AUDIO_EN);
    memset(infoframe, 0, INFOFRAME_HDR_LEN + AIF_LENGTH);
    infoframe[0] = INFOFRAME_TYPE_AUDIO;                /* HB0: type 0x84 */
    infoframe[1] = AIF_VERSION;                         /* HB1: version 1 */
    infoframe[2] = AIF_LENGTH;                          /* HB2: 10 payload bytes */
    infoframe[AIF_IDX_PB0] = INFOFRAME_TYPE_AUDIO + AIF_VERSION + AIF_LENGTH;
    pb = 0;
    if (!(cfg->audio_channels & AIF_FLAG_PRESENT))      /* bit 7 set -> CC=0 (stream header) */
        pb = cfg->audio_channels & AIF_PB1_CC_MASK;     /* PB1[2:0]: CC (channel count - 1) */
    infoframe[AIF_IDX_PB1] = ((cfg->audio_mode & AIF_PB1_CT_MASK) << AIF_PB1_CT_SHIFT) | pb;
    pb = 0;
    if (cfg->audio_bits & AIF_FLAG_PRESENT)
        pb = (cfg->audio_bits & AIF_PB2_SS_MASK) >> AIF_PB2_SS_SHIFT; /* PB2[1:0]: SS (sample size) */
    if (cfg->audio_rate & AIF_FLAG_PRESENT)
        pb |= (cfg->audio_rate & AIF_PB2_SF_MASK) >> AIF_PB2_SF_SHIFT; /* PB2[4:2]: SF (sample freq) */
    infoframe[AIF_IDX_PB2] = pb;                        /* PB2 */
    infoframe[AIF_IDX_PB4] = cfg->audio_speaker_locations; /* PB4: CA (channel/speaker alloc) */
    for (i = INFOFRAME_HDR_LEN; i < INFOFRAME_HDR_LEN + AIF_LENGTH; i++)
        infoframe[AIF_IDX_PB0] += infoframe[i];
    infoframe[AIF_IDX_PB0] = -infoframe[AIF_IDX_PB0];   /* PB0: 2's-complement checksum */
    TXBYTE(HD_TX_SHELL_INFO_TYPE) = infoframe[0];
    TXBYTE(HD_TX_SHELL_INFO_VER)  = infoframe[1];
    TXBYTE(HD_TX_SHELL_INFO_LEN)  = infoframe[2];
    for (i = AIF_IDX_PB0; i < INFOFRAME_HDR_LEN + AIF_LENGTH; i++)
        TXBYTE(HD_TX_SHELL_INFO_PACK) = infoframe[i];
    regSetBits(TXREG(HD_TX_SHELL_CTRL), CTRL_AUDIO_EN);
}

/* MEASURED B0:8CDC, 339 B. MS2131 hdmi_tx_ddc.c:_hdmi_send_avi_infoframe */
/* MS2131 0x6746 hdmi_send_avi_infoframe: the SDK's ms7210drv_hd_tx_shell_set_video_infoframe, with
 * colorimetry taken as CTA-861's C code (3 and up: extended, EC = code - 3) and the
 * quantisation range and IT content fields, which the SDK on hand lacks. infoframe[0] is the
 * checksum, [1..13] PB1..PB13. */
void hdmi_send_avi_infoframe(struct hdmi_info *m)
{
    unsigned char i;

    regClearBits(TXREG(HD_TX_SHELL_CTRL), CTRL_AVI_EN);
    memset(infoframe, 0, 1 + AVI_LENGTH);

    infoframe[1] = (m->color_space << AVI_PB1_Y_SHIFT) & AVI_PB1_Y_MASK;
    infoframe[1] |= AVI_PB1_AFI_PRESENT;
    infoframe[1] |= m->scan_info & AVI_PB1_S_MASK;

    if (m->colorimetry == AVI_C_601)
        infoframe[2] = AVI_PB2_C_601;
    else if (m->colorimetry == AVI_C_709)
        infoframe[2] = AVI_PB2_C_709;
    else if (m->colorimetry != 0) {
        infoframe[2] = AVI_PB2_C_EXTENDED;
        infoframe[3] = ((m->colorimetry - AVI_C_EXTENDED) << AVI_PB3_EC_SHIFT) & AVI_PB3_EC_MASK;
    }

    if (m->aspect_ratio == HDMI_4X3)
        infoframe[2] |= AVI_PB2_M_4X3;
    else if (m->aspect_ratio == HDMI_16X9)
        infoframe[2] |= AVI_PB2_M_16X9;
    infoframe[2] |= AVI_PB2_R_AS_PICTURE;

    if (m->vic >= AVI_VIC_VESA)
        infoframe[4] = 0;
    else
        infoframe[4] = m->vic;

    infoframe[5] = m->clk_rpt & AVI_PB5_PR_MASK;

    if (m->avi_it_content != 0) {
        infoframe[3] |= AVI_PB3_ITC;
        infoframe[5] |= ((m->avi_it_content - 1) << AVI_PB5_CN_SHIFT) & AVI_PB5_CN_MASK;
    }

    infoframe[3] |= (m->avi_q_yq << AVI_Q_SHIFT) & AVI_PB3_Q_MASK;
    infoframe[5] |= (m->avi_q_yq << AVI_Q_SHIFT) & AVI_PB5_YQ_MASK;

    infoframe[0] = INFOFRAME_TYPE_AVI + AVI_VERSION + AVI_LENGTH;
    for (i = 1; i < 1 + AVI_LENGTH; i++)
        infoframe[0] += infoframe[i];
    infoframe[0] = -infoframe[0];

    TXBYTE(HD_TX_SHELL_INFO_TYPE) = INFOFRAME_TYPE_AVI;
    TXBYTE(HD_TX_SHELL_INFO_VER) = AVI_VERSION;
    TXBYTE(HD_TX_SHELL_INFO_LEN) = AVI_LENGTH;
    for (i = 0; i < 1 + AVI_LENGTH; i++)
        TXBYTE(HD_TX_SHELL_INFO_PACK) = infoframe[i];

    regSetBits(TXREG(HD_TX_SHELL_CTRL), CTRL_AVI_EN);
}

/* MEASURED B0:8E73, 108 B. MS2131 hdmi_tx_ddc.c:_hdmi_send_vendor_infoframe */
/* MS2131 0xB3BC hdmi_send_vendor_infoframe: the SDK's
 * ms7210drv_hd_tx_shell_set_vendor_specific_infoframe: the HDMI VSIF with HDMI_Video_Format
 * and HDMI_VIC; infoframe is the SDK's arrInfoFrameBuffer, header at [0..2]. */
void hdmi_send_vendor_infoframe(struct hdmi_info *m)
{
    unsigned char i;

    regClearBits(TXREG(HD_TX_SHELL_CFG), CFG_VSIF_EN);
    memset(infoframe, 0, INFOFRAME_BUF_SIZE);
    infoframe[0] = INFOFRAME_TYPE_VENDOR;
    infoframe[1] = VSIF_VERSION;
    infoframe[2] = VSIF_LENGTH;
    infoframe[3] = INFOFRAME_TYPE_VENDOR + VSIF_VERSION + VSIF_LENGTH;
    infoframe[4] = HDMI_OUI_0;
    infoframe[5] = HDMI_OUI_1;
    infoframe[6] = HDMI_OUI_2;
    infoframe[7] = m->video_format << VSIF_VFMT_SHIFT;
    infoframe[8] = m->hdmi_vic;
    for (i = INFOFRAME_HDR_LEN; i < INFOFRAME_HDR_LEN + VSIF_LENGTH; i++)
        infoframe[3] += infoframe[i];
    infoframe[3] = -infoframe[3];
    TXBYTE(HD_TX_SHELL_INFO_TYPE) = infoframe[0];
    TXBYTE(HD_TX_SHELL_INFO_VER) = infoframe[1];
    TXBYTE(HD_TX_SHELL_INFO_LEN) = infoframe[2];
    for (i = 3; i < INFOFRAME_HDR_LEN + VSIF_LENGTH; i++)
        TXBYTE(HD_TX_SHELL_INFO_PACK) = infoframe[i];
    regSetBits(TXREG(HD_TX_SHELL_CFG), CFG_VSIF_EN);
}

/* MEASURED B0:8EEF, 35 B. MS2131 hdmi_tx_ddc.c:hd_tx_shell_init */
/* MS2131 0xE26C hd_tx_shell_init: the SDK's ms7210drv_hd_tx_shell_init in its order: the S/PDIF
 * format fix in VOLUME_CFG0, the shell's new design in DC_DBG, the video and audio clocks,
 * then the audio enable. */
void hd_tx_shell_init(void)
{
    regSetBits(TXREG(HD_TX_SHELL_VOLUME_CFG0), 0x01);
    regSetBits(TXREG(HD_TX_SHELL_DC_DBG), 0x01);
    regSetBits(HD_TX_MISC_CLK, MISC_CLK_VIDEO_AUDIO);
    regSetBits(TXREG(HD_TX_AUDIO_RATE), AUDIO_RATE_ENABLE);
}

/* MEASURED B0:8F12, 68 B. MS2131 hdmi_tx_ddc.c:_hd_tx_shell_set_audio_mode */
/* MS2131 0xD0F6 hd_tx_shell_set_audio_mode: the SDK's ms7210drv_hd_tx_shell_set_audio_mode, with
 * the audio clock select the SDK has commented out made, and without its DSD reset. Its two
 * ADD A,#30H sites and hdmi_send_vendor_infoframe's two ADD A,#0FH sites tie for the prefix
 * of 0x3BAB; the image gives it to this function, so it is defined above that one and above
 * the AVI sender (the 0x3BA9 block against 0x3BB3). */
void hd_tx_shell_set_audio_mode(unsigned char audio_mode)
{
    switch (audio_mode) {
    case HD_AUD_MODE_AUDIO_SAMPLE:
        regClearBits(HD_TX_MISC_ACLK, MISC_ACLK_SEL);
        regClearBits(TXREG(HD_TX_AUDIO_CFG), AUDIO_CFG_SPDIF);
        break;
    case HD_AUD_MODE_HBR:
        regSetBits(HD_TX_MISC_RST, MISC_RST_BIT2);
        regSetBits(HD_TX_MISC_ACLK, MISC_ACLK_SPDIF);
        regSetBits(TXREG(HD_TX_AUDIO_CFG), AUDIO_CFG_SPDIF);
        break;
    case HD_AUD_MODE_DSD:
        regModify(HD_TX_MISC_ACLK, MISC_ACLK_SEL, MISC_ACLK_DSD);
        regClearBits(TXREG(HD_TX_AUDIO_CFG), AUDIO_CFG_SPDIF);
        break;
    case HD_AUD_MODE_DST:
        regModify(HD_TX_MISC_ACLK, MISC_ACLK_SEL, MISC_ACLK_DSD);
        regSetBits(TXREG(HD_TX_AUDIO_CFG), AUDIO_CFG_SPDIF);
        break;
    }
}

/* MEASURED B0:8F88, 15 B. MS2131 hdmi_tx_ddc.c:serm_mode_select */
/* MS2131 0xEC54 serm_mode_select: SERM_MODE[1:0] to HOLD, or to RUN0 then RUN, through
 * regModifyDirect. Defined before serm_write16_muxed, which needs its register usage (see
 * DIRECTIVES). */
void serm_mode_select(bit on)
{
    if (on) {
        regModifyDirect(SERM_MODE, SERM_MODE_FIELD, SERM_MODE_RUN0);
        regModifyDirect(SERM_MODE, SERM_MODE_FIELD, SERM_MODE_RUN);
    } else {
        regModifyDirect(SERM_MODE, SERM_MODE_FIELD, SERM_MODE_HOLD);
    }
}

/* MEASURED B0:8FDE, 16 B. MS2131 serial_master_fd01.c:hd_tx_shell_reset_enable */
/* MS2131 0xEE5F. Assert (enable = 1) or release the transmitter's video and audio reset. */
void hd_tx_shell_reset_enable(bit enable)
{
    regModifyBool(HD_TX_MISC_RST, HD_TX_RST_VIDEO_AUDIO, !enable);
}

/* MEASURED B0:92E7, 253 B. MS2131 hdmi_tx_ddc.c:_hdmi_vsdb_parse */
/* MS2131 0x7CA5 hdmi_vsdb_parse: the HDMI 1.4 vendor specific data block: Max_TMDS_Clock (byte 7,
 * 5 MHz units) and, past the latency fields byte 8 says are present, the HDMI_VICs, as the
 * pixel count of the largest 4K mode listed. */
void hdmi_vsdb_parse(unsigned char *vsdb, unsigned char len, struct edid_info *caps)
{
    unsigned char vlen;
    unsigned char nvic;
    unsigned long pixels;
    unsigned char vics;

    if (len >= VSDB_MAX_TMDS)
        caps->max_tmds = vsdb[VSDB_MAX_TMDS];
    if (len < VSDB_FLAGS)
        return;
    if ((vsdb[VSDB_FLAGS] & VSDB_LATENCY) == 0)
        vlen = VSDB_VIC_LEN_AT;
    else if ((vsdb[VSDB_FLAGS] & VSDB_LATENCY) == VSDB_LATENCY)
        vlen = VSDB_VIC_LEN_AT + 4;     /* both latency pairs */
    else
        vlen = VSDB_VIC_LEN_AT + 2;     /* one */
    if (len < vlen)
        return;
    nvic = vsdb[vlen] >> 5;             /* HDMI_VIC_LEN */
    if (len < vlen + nvic)
        return;
    vics = hdmi_vic_scan(vsdb + (vlen + 1), nvic);
    pixels = 0;
    if (vics & HDMI_VIC_DCI)
        pixels = PIXELS_4096X2160;
    else if (vics & HDMI_VIC_UHD)
        pixels = PIXELS_3840X2160;
    caps->max_pixels = caps->max_pixels < pixels ? pixels : caps->max_pixels;
}

/* MEASURED B0:93E4, 362 B. MS2131 hdmi_tx_ddc.c:_cea_ext_parse */
/* MS2131 0x6459 cea_ext_parse: one CEA-861 extension block: video, audio, vendor and extended tag
 * data blocks. */
bit cea_ext_parse(unsigned char *ext, struct edid_info *caps)
{
    unsigned char type;
    unsigned char len;
    unsigned char i;
    unsigned char end;
    unsigned char *blk;
    unsigned char j;
    int pos;
    int off;
    bit hdmi;

    hdmi = 0;
    end = 0;
    blk = ext;
    if (*blk != CTA_EXT)
        return 1;
    if (blk[1] != CTA_EXT_REV3)
        return 1;
    caps->ycc = blk[3] & CTA_YCC_MASK;
    i = 0;
    end = blk[2];                       /* d: where the detailed timings start */
    while (i < end) {
        pos = i;
        off = i + CTA_DB_OFFSET;
        off &= EDID_LENGTH - 1;
        blk = ext + off;
        type = *blk >> 5;               /* tag code, bits 7:5 */
        if ((len = *blk & CTA_DB_LEN_MASK, pos) + len > end)
            return 1;
        switch (type) {
        case CTA_DB_VIDEO:
            edid_max_mode(blk, len, caps);
            break;
        case CTA_DB_AUDIO:
            for (j = 1; j <= len; j += CTA_SAD_LEN)
                if ((blk[j] & CTA_SAD_FORMAT) != CTA_SAD_LPCM)
                    caps->unsupported = 1;
            break;
        case CTA_DB_EXTENDED_TAG:
            switch (blk[1]) {
            case CTA_EXT_DB_VIDEO_CAP:
            case CTA_EXT_DB_VENDOR_VIDEO:
            case CTA_EXT_DB_COLORIMETRY:
            case CTA_EXT_DB_MISC_AUDIO:
            case CTA_EXT_DB_VENDOR_AUDIO:
                break;
            default:
                caps->unsupported = 1;
                break;
            }
            break;
        case CTA_DB_VENDOR:
            if (blk[1] == HDMI_OUI_0 && blk[2] == HDMI_OUI_1 && blk[3] == HDMI_OUI_2) {
                caps->hdmi = 1;
                hdmi = 1;
                hdmi_vsdb_parse(blk, len, caps);
            } else {
                caps->unsupported = 1;
            }
            break;
        }
        i += len;
        i++;
    }
    return hdmi;
}

/* MEASURED B0:963F, 298 B. MS2131 hdmi_tx_ddc.c:_edid_parse_descriptor */
/* MS2131 0x6A0B edid_parse_descriptor: one 18 byte descriptor of the base block at offset n. In mode
 * 0 the first detailed timing (at EDID_DTD_FIRST) is kept as its pixel clock and h_active *
 * v_active; display descriptors are looked at and nothing is kept. The clock, h_active and
 * v_active pass through the one temporary clk: then the pixel_clock store enters the shared
 * store 0x3C1B at 0x3C20, its MOVX. With a separate temporary for h_active and v_active,
 * V9.60.7 moves MOV A,R7 above INC DPTR in 0x3C1B and enters the pixel_clock store below it. */
unsigned char edid_parse_descriptor(unsigned char volatile *p, unsigned char n,
                                    unsigned char mode, struct edid_info *out)
{
    unsigned char i, tag, b, o2;
    unsigned int o;
    unsigned int h_active, v_active;
    unsigned int pixel_clock;
    unsigned int clk;

    pblk.of = n;
    pblk.ep = p;
    b = pblk.of;
    clk = (pblk.ep[b + DTD_PIXCLK_HI] << 8) + pblk.ep[b];
    if (clk == 0) {
        if (mode == 0) {
            tag = pblk.ep[pblk.of + EDID_DESC_TAG_OFF];
            if (tag == EDID_DESC_TAG_NAME) {
                i = 0;
                do {
                    i++;
                } while (i != EDID_DESC_NAME_LEN); /* the name's 13 characters, read nowhere */
            } else if (tag == EDID_DESC_TAG_RANGE) {
                i = 0;
            }
        } else if (mode == 1) {
            return 0;
        }
    } else {
        pixel_clock = clk;
        clk = ((unsigned int)(pblk.ep[pblk.of + DTD_HACTIVE_HI] >> 4) << 8) + pblk.ep[pblk.of + DTD_HACTIVE_LO];
        h_active = clk;
        (void)pblk.ep[(clk = pblk.of) + DTD_HACTIVE_HI];  (void)pblk.ep[(clk = pblk.of) + DTD_HBLANK_LO];
        clk = ((unsigned int)(pblk.ep[pblk.of + DTD_VACTIVE_HI] >> 4) << 8) + pblk.ep[pblk.of + DTD_VACTIVE_LO];
        v_active = clk;
        /* the remaining timing fields, loaded and discarded as the image does */
        (void)pblk.ep[pblk.of + DTD_VACTIVE_HI]; (void)pblk.ep[pblk.of + DTD_VBLANK_LO];
        (void)pblk.ep[pblk.of + DTD_SYNC_HI];    (void)pblk.ep[pblk.of + DTD_HSYNC_OFF_LO];
        (void)pblk.ep[pblk.of + DTD_SYNC_HI];    (void)pblk.ep[pblk.of + DTD_HSYNC_PW_LO];
        (void)pblk.ep[pblk.of + DTD_SYNC_HI];    (void)pblk.ep[pblk.of + DTD_VSYNC_LO];
        (void)pblk.ep[pblk.of + DTD_SYNC_HI];    (void)pblk.ep[pblk.of + DTD_VSYNC_LO];
        (void)pblk.ep[pblk.of + DTD_SIZE_HI];    (void)pblk.ep[pblk.of + DTD_HSIZE_LO];
        (void)pblk.ep[pblk.of + DTD_SIZE_HI];    (void)pblk.ep[pblk.of + DTD_VSIZE_LO];
        o = pblk.of;
        (void)pblk.ep[o + DTD_HBORDER];
        (void)pblk.ep[o + DTD_VBORDER];
        o2 = o;
        (void)pblk.ep[pblk.of + DTD_FLAGS];

        if (mode == 0 && o2 == EDID_DTD_FIRST) {
            out->pixclk = pixel_clock;
            out->rate = (unsigned long)h_active * v_active;
        }
    }
    return 1;
}

/* MEASURED B0:9796, 58 B. MS2131 hdmi_tx_ddc.c:_hdmi_vic_scan */
/* MS2131 0xD3DD hdmi_vic_scan: which HDMI_VICs (HDMI 1.4) a VSDB lists: 1 to 3 are
 * 3840x2160 at 30, 25 and 24 Hz, 4 is 4096x2160 at 24 Hz. */
unsigned char hdmi_vic_scan(unsigned char *p, unsigned char n)
{
    unsigned char i;
    unsigned char tags;

    tags = 0;
    for (i = 0; i < n; i++) {
        if (p[i] > 0 && p[i] < HDMI_4Kx2K_24HZ_SMPTE)
            tags |= HDMI_VIC_UHD;
        else if (p[i] == HDMI_4Kx2K_24HZ_SMPTE)
            tags |= HDMI_VIC_DCI;
    }
    return tags;
}

/* MEASURED B0:99E6, 235 B. MS2131 hdmi_tx_ddc.c:_ddc_read */
/* MS2131 0x7B9D ddc_read: read n bytes from offset off of an I2C slave (8 bit address) on the loop
 * out's DDC: 8 byte bursts while 8 remain, then single bytes; stops at the first failure.
 * status is volatile: the image rereads it after every acknowledge. */
void ddc_read(unsigned char slave, unsigned char off, unsigned char n,
              unsigned char *dst)
{
    volatile unsigned char status;
    unsigned int  timeout;
    unsigned char i;

    status = 0;
    timeout = 0;
    XBYTE[DDC_SLAVE] = slave >> 1;

    while (n >= DDC_BURST) {
        XBYTE[DDC_OFFSET] = off;
        XBYTE[DDC_CMD] = DDC_CMD_READ8;
        status = 0;
        timeout = 0;
        while (status == 0 && timeout < BUS_POLLS) {
            delay_units(1);
            timeout++;
            status = XBYTE[DDC_STATUS] & BUS_STATUS_MASK;
        }
        XBYTE[SERIAL_STATUS_ACK] = DDC_ACK;
        if (status == BUS_OK) {
            i = 0;
            do {
                dst[i] = *(unsigned char volatile xdata *)(DDC_FIFO + i);
                i++;
            } while (i != DDC_BURST);
            n -= DDC_BURST;
            off += DDC_BURST;
            if (n > 0)
                dst += DDC_BURST;
        } else {
            n = 0;
            break;
        }
    }

    i = 0;
    while (i < n) {
        XBYTE[DDC_OFFSET] = off++;
        XBYTE[DDC_CMD] = DDC_CMD_READ1;
        status = 0;
        timeout = 0;
        while (status == 0 && timeout < BUS_POLLS) {
            delay_units(1);
            timeout++;
            status = XBYTE[DDC_STATUS] & BUS_STATUS_MASK;
        }
        XBYTE[SERIAL_STATUS_ACK] = DDC_ACK;
        if (status != BUS_OK)
            break;
        *dst = XBYTE[DDC_DATA];
        if (i + 1 != n)
            dst++;
        i++;
    }
}

/* MEASURED B0:9AEC, 261 B. MS2131 hdmi_tx_ddc.c:_ddc_read_seg */
/* MS2131 0x7055 ddc_read_seg: the same read in E-DDC segment 1, set before every burst; the single
 * byte tail does not set it again. st is volatile, as ddc_read's status: the image rereads it
 * after the acknowledge, and only then does C51 give 0x3B93 its moved MOV DPTR,#status
 * (0x3B97) with this function's first zeroing entering at 0x3B9A and its loop zeroings left
 * for 0x3C8D. */
void ddc_read_seg(unsigned char slave, unsigned char off, unsigned char n, unsigned char *dst)
{
    volatile unsigned char st;
    unsigned int t;
    unsigned char i;

    st = 0;
    t = 0;
    i = 0;

    while (n >= DDC_BURST) {
        XBYTE[DDC_SEG_POINTER] = EDDC_SEGPTR_SLAVE >> 1;
        XBYTE[DDC_SEG_INDEX] = 1;
        XBYTE[DDC_SLAVE] = slave >> 1;
        XBYTE[DDC_OFFSET] = off;
        XBYTE[DDC_CMD] = DDC_CMD_SEG_READ8;
        st = 0;
        t = 0;
        while (st == 0 && t < BUS_POLLS) {
            delay_units(1);
            t++;
            st = XBYTE[DDC_STATUS] & BUS_STATUS_MASK;
        }
        XBYTE[SERIAL_STATUS_ACK] = DDC_ACK;
        if (st == BUS_OK) {
            i = 0;
            do {
                dst[i] = *(unsigned char volatile xdata *)(DDC_FIFO + i);
                i++;
            } while (i != DDC_BURST);
            n -= DDC_BURST;
            off += DDC_BURST;
            if (n > 0)
                dst += DDC_BURST;
        } else {
            n = 0;
            break;
        }
    }

    i = 0;
    while (i < n) {
        XBYTE[DDC_OFFSET] = off++;
        XBYTE[DDC_CMD] = DDC_CMD_SEG_READ1;
        st = 0;
        t = 0;
        while (st == 0 && t < BUS_POLLS) {
            delay_units(1);
            t++;
            st = XBYTE[DDC_STATUS] & BUS_STATUS_MASK;
        }
        XBYTE[SERIAL_STATUS_ACK] = DDC_ACK;
        if (st != BUS_OK)
            return;
        *dst = XBYTE[DDC_DATA];
        if (i + 1 != n)
            dst++;
        i++;
    }
}

/* MEASURED B0:9BFC, 155 B. MS2131 hdmi_tx_ddc.c:_edid_read_extensions */
/* MS2131 0x9714 edid_read_extensions: extension blocks 2..last over E-DDC, each checksummed and, when
 * mapped, parsed. The null test compares with (unsigned char *)0: the image tests all three
 * pointer bytes (0x3B73 / ORL A,R2 / ORL A,R3). The switch is the join 0x976F needs (see the
 * header). */
bit edid_read_extensions(unsigned char last, bit mapped, unsigned char *dst,
                         struct edid_info *info)
{
    unsigned char blk;
    unsigned char off;
    unsigned char scratch[EDID_LENGTH];
    unsigned char i;

    off = 0;
    for (blk = 2; blk <= last; blk++) {     /* blocks 2 and 3, segment 1 */
        if (dst != (unsigned char *)0) {
            ddc_read_seg(EDID_SLAVE, off, EDID_LENGTH, dst + off);
            for (i = 0; i < EDID_LENGTH; i++)
                ;
            if (!edid_block_checksum_ok(dst + off)) {
                switch (last) {
                default:
                    return 0;
                }
            }
            if (mapped) {
                if (!cea_ext_parse(dst + off, info))
                    return 0;
            }
        } else {
            ddc_read_seg(EDID_SLAVE, off, EDID_LENGTH, scratch);
        }
        off += EDID_LENGTH;
    }
    return 1;
}

/* MEASURED B0:9CAD, 31 B. MS2131 hdmi_tx_ddc.c:_edid_block_checksum_ok */
/* MS2131 0xE78E edid_block_checksum_ok: one 128 byte EDID block sums to zero. */
bit edid_block_checksum_ok(unsigned char volatile *block)
{
    unsigned char i, sum;

    sum = 0;
    i = 0;
    do {
        sum += block[i];
    } while (++i != EDID_LENGTH);
    return sum == 0;
}

/* MEASURED B0:9E83, 50 B. MS2131 hdmi_tx_ddc.c:_edid_header_check */
/* MS2131 0xDE10 edid_header_check: the EDID header, 00 FF FF FF FF FF FF 00. */
bit edid_header_check(unsigned char *p)
{
    unsigned char i;

    if (p[0] || p[EDID_HEADER_END])
        return 0;
    for (i = 1; i < EDID_HEADER_END; i++)
        if (p[i] != EDID_HEADER_FILL)   /* bytes 1..6 */
            return 0;
    return 1;
}

/* MEASURED B0:9EB5, 66 B. MS2131 hdmi_tx_ddc.c:_edid_parse_descriptors */
/* MS2131 0xD1C7 edid_parse_descriptors: the base block's four 18 byte descriptors, from 0x36. */
void edid_parse_descriptors(unsigned char *edid, struct edid_info *info)
{
    unsigned char row;
    unsigned char y;

    for (row = 0; row < EDID_DTD_COUNT; row++) {
        y = row * EDID_DESC_LEN + EDID_DTD_FIRST;
        edid_parse_descriptor(edid, y, 0, info);
    }
}

/* MEASURED B0:9F5D, 2 B. MS2131 usb_event_ring.c:always_false */
/* ---- MS2131 0xF117. CLR C / RET, and its one caller at 0x5E5C branches on the result with JNC: a
 * bit return that is always clear. The feature behind the branch is compiled out of this
 * build; the name says what the value is. */
bit always_false(void)
{
    return 0;
}

/* MEASURED B0:A328, 58 B. MS2131 hdmi_tx_ddc.c:_serm_write16 */
/* MS2131 0xD49F serm_write16: write a 16 bit PHY register, big endian; a timeout is not reported. */
void serm_write16(unsigned char reg, unsigned int val)
{
    unsigned char st = 0;
    unsigned int i = 0;

    XBYTE[SERM_REG] = reg;
    XBYTE[SERM_ARG] = val >> 8;
    XBYTE[SERM_ARG + 1] = val;
    XBYTE[SERM_GO] = SERM_GO_WRITE;
    while (st == 0 && i < BUS_POLLS) {
        delay_units(1);
        i++;
        st = XBYTE[SERM_STATUS] & BUS_STATUS_MASK;
    }
    XBYTE[SERIAL_STATUS_ACK] = SERM_ACK;
}

/* MEASURED B0:A362, 70 B. MS2131 hdmi_tx_pll.c:_hd_tx_phy_init */
/* MS2131 0xCA76. Fixed PHY setup ahead of serm_pll_program; clk only feeds the dead band. */
void hd_tx_phy_init(unsigned int clk)
{
    unsigned char band;

    regClearBits(SERM_MODE, 0x08);
    if (clk <= TMDS_165MHZ)
        band = 1;
    else
        band = 2;
    serm_write16(0x17, 0x0006);         /* PHY register and value unknown, as below */
    serm_write16(0x0e, 0x018c);
    serm_write16(0x09, 0x8039);
    serm_write16(0x19, 0x0003);
}

/* MEASURED B0:A3A8, 220 B. MS2131 hdmi_tx_ddc.c:_serm_pll_program */
/* MS2131 0x8478 serm_pll_program: three PHY registers keyed on the TMDS clock (10 kHz), in four
 * octave bands with divider fields that halve per octave; the MS7210 SDK has no counterpart
 * (its PLL runs in hardware auto mode). Field meanings are unknown; the names say where each
 * lands. The dead zero initialisers are what make div_a, div_b and w register candidates. */
void serm_pll_program(unsigned int clk)
{
    unsigned char sel;
    unsigned char div_a;
    unsigned char div_b;
    unsigned int w;
    unsigned char r06_top;
    unsigned char r06_mid;
    unsigned char r10_mid;
    unsigned char r10_low;
    unsigned char band;
    unsigned char range;
    unsigned char r10_gain;
    unsigned char band_lo;

    r06_top = 0;
    r06_mid = 0;
    sel = 0;
    div_a = 0;
    div_b = 0;
    w = 0;
    r10_mid = 2;
    r10_low = 0;
    band = 0;
    range = 0;
    r10_gain = 0;
    band_lo = 0;

    if (clk <= PHY_BAND0_MAX) {
        div_a = 3;
        div_b = 3;
        band = 0;
        range = 1;
        band_lo = 0;
    } else if (clk <= PHY_BAND1_MAX) {
        div_a = 2;
        div_b = 2;
        band = 1;
        range = 2;
        band_lo = 1;
    } else if (clk < PHY_BAND3_MIN) {
        div_a = 1;
        div_b = 1;
        band = 2;
        range = 2;
        band_lo = 2;
    } else {
        div_a = 0;
        div_b = 0;
        band = 3;
        range = 1;
        band_lo = 3;
    }

    w = ((unsigned int)r06_top << 13) | ((unsigned int)div_a << 7)
      | (div_b << 5) | (r06_mid << 2) | sel;
    serm_write16(0x06, w);              /* PHY register 0x06 */

    w = ((unsigned int)range << 9) | ((unsigned int)r10_gain << 6)
      | (r10_mid << 3) | r10_low;
    serm_write16(0x10, w);              /* PHY register 0x10 */

    w = ((unsigned int)band << 2) | band_lo;
    serm_write16(0x15, w);              /* PHY register 0x15 */
}

/* MEASURED B0:ACCA, 129 B. MS2131 hdmi_tx_ddc.c:_serial_master_timing_apply, edited: S ends at
 * the 0xFD1F store (RET at B0:AD4A). The copied text misses on its last statement,
 * regSetBits(0xF016, 0x40): item 186/190, MOV R5,#040H against the RET. Note 97 s7: S
 * sets that bit at the end of usb_desc_stage instead. */
/* MS2131 0xB167 serial_master_timing_apply: both I2C engines' SCL high and low times in CPU clocks,
 * from the CPU clock in Hz (hdmi_input_start passes cpu_mhz * 1000000): clk / 1000 * t /
 * 10000 is t tenths of a microsecond. The serial master gets the I2C standard mode minimums,
 * the DDC master five times them, about 23 kHz; the MS7210 SDK's DDC default is 20 kbit/s.
 * Each big endian pair is written as the byte swapped word stored low byte first. The swap
 * is a macro argument, evaluated once per byte: its high byte is the R5 -> R2 -> R6 chain of
 * 0x3B14 and 0x3C71 (serm_read16's return swap compiles the same way); a swapped temporary,
 * and about 600 plain big endian spellings, give MOV R6,AR5. */
void serial_master_timing_apply(unsigned long clk)
{
    unsigned int div_val;

    /* Serial master engine (0xFDE0..0xFDEE, note 84): I2C standard-mode tHIGH/tLOW (4.0/4.7 us). */
    regClearBits(SERM_CTRL, 0x08);
    div_val = (unsigned int)(clk / 1000UL * SERM_T_HIGH / 10000UL);
    PUT16LE(SERM_TIMING_A, SWAP16(div_val));
    div_val = (unsigned int)(clk / 1000UL * SERM_T_LOW / 10000UL);
    PUT16LE(SERM_TIMING_B, SWAP16(div_val));

    /* Independent DDC master engine (0xFD80..0xFD8E, note 84): 5x slower (~23 kHz SCL). */
    regClearBits(DDC_CTRL, 0x08);
    div_val = (unsigned int)(clk / 1000UL * DDC_T_HIGH / 10000UL);
    PUT16LE(DDC_TIMING_A, SWAP16(div_val));
    div_val = (unsigned int)(clk / 1000UL * DDC_T_LOW / 10000UL);
    PUT16LE(DDC_TIMING_B, SWAP16(div_val));

    /* One-shot boot writes (note 96); 0x0F matches SERM_ACK (0x03) | DDC_ACK (0x0C).
     * S omits MS2131's trailing regSetBits(0xF016, 0x40), moved to usb_desc_stage (note 97 s7). */
    XBYTE[0xfd06] = 0x55;               /* meaning unknown (note 96) */
    XBYTE[0xfde0] = 0x55;               /* serial master block base, meaning unknown */
    XBYTE[0xfd1f] = 0x0f;               /* matches SERM_ACK | DDC_ACK; role unproven */
}

/* MEASURED B0:A49D, 105 B. MS2131 hdmi_tx_ddc.c:_serm_read16 */
/* MS2131 0xB749 serm_read16: read a 16 bit PHY register; 0 on a timeout or failure. SERM_RESULT
 * is big endian, read low address first and swapped. */
unsigned int serm_read16(unsigned char cmd)
{
    unsigned char st = 0;
    unsigned int i = 0;
    unsigned int v = 0;

    XBYTE[SERM_REG] = cmd;
    XBYTE[SERM_GO] = SERM_GO_READ;
    while (st == 0 && i < BUS_POLLS) {
        delay_units(1);
        i++;
        st = XBYTE[SERM_STATUS] & BUS_STATUS_MASK;
    }
    XBYTE[SERIAL_STATUS_ACK] = SERM_ACK;
    if (st == BUS_OK) {
        v = XBYTE[SERM_RESULT];
        v |= (unsigned int)XBYTE[SERM_RESULT + 1] << 8;
    }
    return (v << 8) | (v >> 8);
}

/* MEASURED B0:A2CA, 56 B. MS2131 hdmi_tx_ddc.c:_serm_write16_muxed */
/* MS2131 0xC2B7 serm_write16_muxed: the same write with SERM_MODE held across it, as hdmi_mode_apply
 * holds it across hd_tx_phy_init and serm_pll_program. */
void serm_write16_muxed(unsigned char reg, unsigned int val)
{
    unsigned char st = 0;
    unsigned int ms = 0;

    serm_mode_select(0);
    XBYTE[SERM_REG] = reg;
    XBYTE[SERM_ARG] = val >> 8;
    XBYTE[SERM_ARG + 1] = val;
    XBYTE[SERM_GO] = SERM_GO_WRITE;
    while (st == 0 && ms < BUS_POLLS) {
        delay_units(1);
        ms++;
        st = XBYTE[SERM_STATUS] & BUS_STATUS_MASK;
    }
    XBYTE[SERIAL_STATUS_ACK] = SERM_ACK;
    serm_mode_select(1);
}

/* MEASURED B0:AB23, 51 B. MS2131 hdmi_input_regs.c:stream_start */
/* MS2131 0xDA39. The tail of the MS7200 SDK's _drv_hdmi_rx_audio_init, same values and order:
 * REG_AUPLL_UPD_TIMER 0x0300, REG_AUPLL_CFG_COEF 0x0A, then the audio clock enable and the
 * DLL reset release. The AUPLL base is 0xFC17 (note 96); 0xFC3B bit 0 is not its CFG_CTRL
 * slot but behaves like it (hdmi_rx_audio_fifo_reset). */
void stream_start(void)
{
    XBYTE[AUPLL_UPD_TIMER_L] = 0;
    XBYTE[AUPLL_UPD_TIMER_M] = 3;
    XBYTE[AUPLL_CFG_COEF] = 0x0A;
    regClearBits(0xFC3B, 0x01);
    regModifyBool(0xF061, 0x04, 1);
    regModifyBool(0xF063, 0x02, 1);
    regSetBits(0xF061, 0x08);
}

/* MEASURED B0:ACC3, 7 B. MS2131 reg8_port.c:_reg_read */
/* MS2131 0xF0C2. Read one XDATA byte; regModifyDirect's read half. */
unsigned char reg_read(unsigned int addr)
{
    return XBYTE[addr];
}

/* MEASURED B0:AD77, 9 B. MS2131 hdmi_rx_status_regs.c:fd04_bit2_apply */
/* ---------------------------------------------------------------- MS2131 0xEEE5, 14 bytes
 * 0xFD04 bit 2 = on. The one caller, hdmi_input_start (0x7E21), sets it once at bring-up,
 * after the serial master timing; 0xFD04 is in the serial master block (11-register-map.md),
 * and what bit 2 does is unknown. on is a bit parameter in the bit overlay group
 * (work/analysis/91). */
void fd04_bit2_apply(bit on)
{
    regModifyBool(SERM_MODE, 0x04, on);
}

/* MEASURED B0:ADAE, 10 B. MS2131 hdmi_tx_ddc.c:hd_tx_shell_video_mute_enable */
/* MS2131 0xED12 hd_tx_shell_video_mute_enable: the SDK's ms7210drv_hd_tx_shell_video_mute_enable,
 * HD_TX_SHELL_AVMUTE bit 1, set = muted; the MS91xx driver's HDMITX_MUTE (note 93 2.3). */
void hd_tx_shell_video_mute_enable(bit enable)
{
    regModifyBool(TXREG(HD_TX_SHELL_AVMUTE), AVMUTE_VIDEO, enable);
}

/* REMOVED BY THE LINKER, BY TABLE SLOT ONLY: null slot 34, between the video and audio mute
 * enables on HD_TX_SHELL_SWRST (active-low !enable). */
/* GUESS hd_tx_shell_null34 body preserves b31s B0:ADC2 for video/audio mute enable and
 * B0:ADE0 for hd_tx_shell_set_hd_out. */
void hd_tx_shell_null34(bit enable)
{
    regModifyBool(TXREG(HD_TX_SHELL_SWRST), 0x08, !enable);
}

/* MEASURED B0:ADB8, 10 B. MS2131 hdmi_tx_ddc.c:hd_tx_shell_audio_mute_enable */
/* MS2131 0xED26 hd_tx_shell_audio_mute_enable: the SDK's ms7210drv_hd_tx_shell_audio_mute_enable,
 * HD_TX_SHELL_AVMUTE bit 2. */
void hd_tx_shell_audio_mute_enable(bit enable)
{
    regModifyBool(TXREG(HD_TX_SHELL_AVMUTE), AVMUTE_AUDIO, enable);
}

/* REMOVED BY THE LINKER, BY TABLE SLOT ONLY: null slot 36, between the audio mute enable
 * and hd_tx_stop on HD_TX_SHELL_CTRL (active-low !enable). */
/* GUESS distinct TXREG offset from null34 (HD_TX_SHELL_SWRST) avoids emitting the 2 B dead
 * prefix B0:AEA1 (ADD A,#6) ahead of B0:ADE0. */
void hd_tx_shell_null36(bit enable)
{
    regModifyBool(TXREG(HD_TX_SHELL_CTRL), 0x10, !enable);
}

/* MEASURED B0:AE63, 23 B. MS2131 hdmi_input_regs.c:hd_tx_stop */
/* MS2131 0xEBB7. Undo the start of hdmi_mode_apply: drop the video and audio clocks
 * hd_tx_shell_init enables, hold the shell reset as hd_tx_shell_reset_enable(1) does, and
 * hold the serial master. input_state_task calls it when the TMDS clock is under
 * TMDS_CLK_MIN and on a mode restart. No SDK function does the three together. */
void hd_tx_stop(void)
{
    regClearBits(HD_TX_MISC_CLK, MISC_CLK_VIDEO_AUDIO);
    regClearBits(HD_TX_MISC_RST, HD_TX_RST_VIDEO_AUDIO);
    serial_master_mode_apply(0);
}

/* MEASURED B0:8FF0, 2 B, slot 38. MS2131 iec_fs_apply.c:_iec_fs_apply. WEAK: its 2 bytes are the
 * tail jump, which LX51 writes as AJMP B0:8BD4 */
/* MS2131 0xF111. Set the loop out transmitter's audio rate from an IEC 60958 fs code. */
void iec_fs_apply(unsigned char fs)
{
    hd_tx_shell_set_audio_rate(fs);
}

/* MEASURED B0:893F, 203 B. MS2131 hdmi_tx_ddc.c:_hdmi_mode_apply */
/* MS2131 0x95A5 hdmi_mode_apply: bring the transmitter up on one input config record. The first
 * five calls stand where the SDK's ms7210drv_hd_tx_phy_config powers and clocks the PHY,
 * with the PHY behind the serial master. From the reset on it is the SDK's
 * ms7210drv_hd_tx_shell_config call for call, except that the audio mode call, which the
 * SDK has commented out, is made. */
void hdmi_mode_apply(struct hdmi_info *m)
{
    serial_master_mode_apply(0);
    regModify(0xf005, 0x04, 0x04);      /* system control, unknown */
    hd_tx_phy_init(m->video_clk);
    serm_pll_program(m->video_clk);
    serial_master_mode_apply(1);
    hd_tx_shell_reset_enable(1);
    hd_tx_shell_init();
    hd_tx_shell_set_hd_out(m->hdmi_flag);
    if (m->color_space == HDMI_YCBCR422 && m->color_depth != 0)
        hd_tx_shell_set_color_space(HDMI_RGB);
    else
        hd_tx_shell_set_color_space(m->color_space);
    hd_tx_shell_set_color_depth(m->color_depth);
    hd_tx_shell_set_audio_mode(m->audio_mode);
    hd_tx_shell_set_audio_rate(m->audio_rate);
    hd_tx_shell_set_audio_bits(m->audio_bits);
    hd_tx_shell_set_audio_channels(m->audio_channels);
    hd_tx_shell_reset_enable(0);
    hdmi_send_avi_infoframe(m);
    hdmi_send_audio_infoframe(m);
    if (m->video_format != 0)
        hdmi_send_vendor_infoframe(m);
}

/* MEASURED B0:AD88, 31 B. MS2131 serial_master_fields.c:fd02_fields_apply */
/* MS2131 0xDF5A. on = 0, the only value passed: ACLK bit 4 and 0xFD05[3:0] set, ACLK bit 2 clear. */
void fd02_fields_apply(bit on)
{
    regModifyBool(HD_TX_MISC_ACLK, 0x10, !on);
    regModifyBool(HD_TX_MISC_ACLK, 0x04, on);
    regModifyBool(0xFD05, 0x0F, !on);       /* unknown, set only here */
}

/* MEASURED B0:ADCF, 17 B. MS2131 hdmi_tx_ddc.c:hd_tx_shell_set_hd_out */
/* MS2131 0xEC6A hd_tx_shell_set_hd_out: the SDK's ms7210drv_hd_tx_shell_set_hd_out: HDMI, or DVI
 * when hd_out is clear. */
void hd_tx_shell_set_hd_out(bit hd_out)
{
    regModifyBool(TXREG(HD_TX_SHELL_DVI), SHELL_DVI, !hd_out);
}

/* MEASURED B0:ADE8, 20 B. MS2131 hdmi_tx_ddc.c:_hd_tx_shell_set_color_space */
/* MS2131 0xED3A hd_tx_shell_set_color_space: the SDK's ms7210drv_hd_tx_shell_set_color_space, an
 * HDMI_RGB .. HDMI_YUV420 code (video.h). */
void hd_tx_shell_set_color_space(unsigned char cs)
{
    regModify(TXREG(HD_TX_SHELL_MODE), MODE_COLOR_SPACE, cs << MODE_COLOR_SPACE_SHIFT);
}

/* MEASURED B0:AE03, 20 B. MS2131 hdmi_tx_ddc.c:_hd_tx_shell_set_audio_bits */
/* MS2131 0xEB42 hd_tx_shell_set_audio_bits: the SDK's ms7210drv_hd_tx_shell_set_audio_bits in its
 * MS7210_AUDIO_SAMPLE_PACKET_192BIT_BYPASS_ENABLE build, which tests the constant
 * HD_AUD_LENGTH_24BITS instead of the argument, so the length field is always cleared. */
void hd_tx_shell_set_audio_bits(unsigned char bits)
{
    bits = HD_AUD_LENGTH_24BITS;
    regModify(TXREG(HD_TX_AUDIO_CFG_I2S), AUDIO_I2S_LENGTH, bits ? 0x00 : AUDIO_I2S_16BIT);
}

/* MEASURED B0:AE17, 47 B. MS2131 hdmi_tx_ddc.c:_hd_tx_shell_set_color_depth */
/* MS2131 0xE116 hd_tx_shell_set_color_depth: the SDK's ms7210drv_hd_tx_shell_set_color_depth: deep
 * colour on for any depth above 8 bits, and the depth code. */
void hd_tx_shell_set_color_depth(unsigned char depth)
{
    regModifyBool(TXREG(HD_TX_SHELL_MODE), MODE_DEEP_COLOR, depth > 0);
    regModify(TXREG(HD_TX_SHELL_MODE), MODE_COLOR_DEPTH, depth);
}

/* MEASURED B0:AE46, 29 B. MS2131 hdmi_tx_ddc.c:_hd_tx_shell_set_audio_channels, edited: S keeps
 * the two channel mask and enables all four slots for any larger count; MS2131's 4 and 6
 * channel masks (3 and 7) are gone. The copied text misses at its second compare: item 4/31,
 * XJGE against the image's MOV R5,#0FH (B0:AE4C). */
/* MS2131 0xDD7E hd_tx_shell_set_audio_channels: the SDK's ms7210drv_hd_tx_shell_set_audio_channels:
 * the channel count code (count - 1, as the audio InfoFrame has it) to a mask of two channel
 * slots. */
void hd_tx_shell_set_audio_channels(unsigned char channels)
{
    if (channels <= HD_AUD_2CH) channels = AUDIO_CH_2_EN; /* 2ch: I2S pair 0 only */
    else channels = AUDIO_CH_8_EN;                      /* S delta: >2ch enables all 4 I2S pairs */
    regModify(TXREG(HD_TX_AUDIO_CH_EN), AUDIO_CH_MASK, channels);
}

/* MEASURED B0:AE7A, 21 B. MS2131 swap_mode.c:_csc_code */
/* The MS7210 SDK's ms7210drv_csc_config_output map, HD_CS_E (HDMI_CONFIG_T's codes) to the
 * register code, except that the SDK maps anything else to CSC_BYPASS and this to CSC_RGB. */
unsigned char csc_code(unsigned char cs)
{
    unsigned char r;

    if (cs == HDMI_YCBCR444)
        r = CSC_YCBCR444;
    else if (cs == HDMI_YCBCR422)
        r = CSC_YCBCR422;
    else
        r = CSC_RGB;
    return r;
}

/* MEASURED B0:AE8F, 68 B. MS2131 video_mode_apply.c:_csc_config, edited: S sets bit 5 of 0xF00B
 * where MS2131 sets it in 0xF00D. The copied text is CONST, diffs=B0:AEB2:const8:d>b. Note
 * 97 s7: S sets 0xF00D bit 5 at the end of the mixer routine instead. csc_code is defined directly above in this unit so C51 tracks its registers intra-TU without a
 * _csc_code entry in hdmi_tx_ddc.reg. */
/* MS2131 0xCD82. The MS7210 SDK's ms7210drv_csc_config_input and _output in one: two HDMI_CONFIG_T
 * colour spaces into CSC_CTRL [1:0] and [3:2], the caller's second one already cut back to
 * what the sink takes, then the pixel repetition. */
void csc_config(unsigned char cs_in, unsigned char cs_out, unsigned char clk_rpt)
{
    unsigned char mode;

    cs_in = csc_code(cs_in);
    mode = cs_in | (csc_code(cs_out) << CSC_OUT_SHIFT); /* [1:0] input CS, [3:2] output CS */
    /* Bit 5 of two system control registers; S uses 0xF00B instead of MS2131's 0xF00D (note 97 s7). */
    regSetBits(0xF005, 0x20);
    regSetBits(0xF00B, 0x20);
    regModify(CSC_CTRL, CSC_CTRL_MASK, mode);           /* both CSC colour-space fields */
    regModify(PIXEL_REP_CTRL, PIXEL_REP_MASK, (clk_rpt << PIXEL_REP_SHIFT) | PIXEL_REP_BIT3);
}

/* MEASURED B0:AEDC, 17 B. MS2131 hdmi_tx_ddc.c:hd_tx_shell_hpd */
/* MS2131 0xEE9C: HD_TX_SHELL_STATUS bit 0, the sink's hot plug: the SDK's ms7210drv_hd_tx_shell_hpd. */
bit hd_tx_shell_hpd(void)
{
    return (TXBYTE(HD_TX_SHELL_STATUS) & SHELL_STATUS_HPD) != 0;
}

/* MEASURED B0:9841, 421 B. MS2131 hdmi_tx_ddc.c:_edid_read */
/* MS2131 0x5E14 edid_read: read and parse the sink EDID into the record; any failure resets it. */
bit edid_read(unsigned char *edid, struct edid_info *info)
{
    unsigned char blk_no;
    unsigned char ext;
    bit ok;
    bit mapped;

    blk_no = 0;
    ext = 0;
    ok = 1;
    mapped = 0;

    info->hdmi = 0;
    info->ycc = 0;
    info->blocks = 0;
    info->pixclk = EDID_NO_PIXCLK;
    info->rate = EDID_NO_RATE;
    info->max_tmds = 0;
    info->max_pixels = 0;
    info->unsupported = 0;

    memset(edid, 0, EDID_BUF_LEN);

    if (always_false()) {
        ok = 0;
        goto done;
    }
    ddc_read(EDID_SLAVE, 0, EDID_HEADER_LEN, edid);
    if (!edid_header_check(edid)) {
        ok = 0;
        goto done;
    }
    ddc_read(EDID_SLAVE, 0, EDID_LENGTH, edid);
    if (!edid_block_checksum_ok(edid)) {
        ok = 0;
        goto done;
    }
    info->blocks = 1;
    ext = edid[EDID_EXT_COUNT] & EDID_EXT_MASK;
    edid_blocks = ext + 1;
    edid_parse_descriptors(edid, info);

    if (ext) {
        info->blocks = 2;
        ddc_read(EDID_SLAVE, EDID_LENGTH, EDID_LENGTH, edid + EDID_LENGTH);
        if (!edid_block_checksum_ok(edid + EDID_LENGTH)) {
            ok = 0;
            goto done;
        }
        if (ext >= 2 && edid[EDID_LENGTH] == EDID_BLOCK_MAP)
            mapped = 1;
        else if (!cea_ext_parse(edid + EDID_LENGTH, info))
            goto done;
    }
    if (ext >= 2 && !edid_read_extensions(ext, mapped, edid + 2 * EDID_LENGTH, info))
        ok = 0;

done:
    if (!ok) {
        info->hdmi = 1;
        info->ycc = 0;
        info->blocks = 0;
        info->pixclk = EDID_NO_PIXCLK;
        info->rate = EDID_NO_RATE;
        info->max_tmds = 0;
        info->max_pixels = 0;
        info->unsupported = 0;
    }
    return ok;
}

/* MEASURED B0:AEED, 203 B. MS2131 hdmi_tx_ddc.c:_edid_max_mode */
/* MS2131 0x8F9C edid_max_mode: the largest frame among the short video descriptors of a CTA video
 * data block (vics[0] is its header), as a pixel count; only the 4K and 2560x1080 VICs of
 * CTA-861-F count. The i += 0 is load bearing: without it 0x8F9C misses. */
void edid_max_mode(unsigned char *vics, unsigned char n, struct edid_info *caps)
{
    unsigned char i;
    unsigned long pixels;
    unsigned char vic;

    i = 0;
    while (i < n) {
        pixels = 0;
        i++;
        vic = vics[i] & CTA_SVD_VIC;
        if (vic < VIC_2560X1080_FIRST) {
            i += 0;
            continue;
        }
        if (vic < VIC_3840X2160_FIRST)
            pixels = PIXELS_2560X1080;
        else if (vic < VIC_4096X2160_FIRST)
            pixels = PIXELS_3840X2160;
        else if (vic < VIC_3840X2160W_FIRST)
            pixels = PIXELS_4096X2160;
        else if (vic < VIC_4K_END)
            pixels = PIXELS_3840X2160;
        caps->max_pixels = (pixels > caps->max_pixels) ? pixels : caps->max_pixels;
    }
}

/* REMOVED BY THE LINKER: copied from src/ms2131/hdmi_tx_ddc.c:hdmi_send_packet40. */
void hdmi_send_packet40(void)
{
    unsigned char i;

    for (i = 0; i < 0x1C; i++)
        *(unsigned char xdata *)(TXREG(0xFB40) + i) = infoframe[i];
    regSetBits(TXREG(HD_TX_SHELL_CTRL), 0x10);
}

/* REMOVED BY THE LINKER: copied from src/ms2131/hdmi_tx_ddc.c:ddc_read_byte. */
unsigned char ddc_read_byte(unsigned char slave, unsigned char off)
{
    unsigned int timeout;
    volatile unsigned char status;

    status = 0;
    timeout = 0;
    XBYTE[DDC_SLAVE] = slave >> 1;
    XBYTE[DDC_OFFSET] = off;
    XBYTE[DDC_CMD] = DDC_CMD_READ1;
    while (status == 0 && timeout < BUS_POLLS) {
        delay_units(1);
        timeout++;
        status = XBYTE[DDC_STATUS] & BUS_STATUS_MASK;
    }
    XBYTE[SERIAL_STATUS_ACK] = DDC_ACK;
    return XBYTE[DDC_DATA];
}

/* REMOVED BY THE LINKER: copied from src/ms2131/hdmi_tx_ddc.c:ddc_write_byte. */
void ddc_write_byte(unsigned char slave, unsigned char off, unsigned char v)
{
    unsigned int timeout;
    volatile unsigned char status;

    status = 0;
    timeout = 0;
    XBYTE[DDC_SLAVE] = slave >> 1;
    XBYTE[DDC_OFFSET] = off;
    XBYTE[DDC_DATA] = v;
    XBYTE[DDC_CMD] = DDC_CMD_WRITE1;
    while (status == 0 && timeout < BUS_POLLS) {
        delay_units(1);
        timeout++;
        status = XBYTE[DDC_STATUS] & BUS_STATUS_MASK;
    }
    XBYTE[SERIAL_STATUS_ACK] = DDC_ACK;
}
