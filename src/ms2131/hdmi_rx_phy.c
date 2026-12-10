/* MS2131 firmware, matching reconstruction: the HDMI receiver PHY module.
 *
 * THE VENDOR MODULE M_37A0 (round 108 partition, work/analysis/88), built as one file: the
 * DWC I2CM_PHYG3 port to the PHY (IREG_*, completion in HDMI_ISTS[30:28]), the equaliser
 * training over it, the input timing measurement, the audio clock regeneration and the audio
 * FIFO sizing, the HDCP 1.x key load, the status field readers that
 * hdmi_rx_controller_get_input_config gathers, the character error detection and the event
 * file reads. PHY register names are the Synopsys PHY Gen3 ones (video.h).
 *
 * NAMES. A function that is the MS7200 SDK's (sdk_v1.1.2 hdmi_rx/ms7200_drv_hdmi_rx.c) takes
 * the SDK's name without ms7200drv_ or _drv_. The listing's symbol field cuts at 38
 * characters, so past that controller_ goes, then hdmi_rx_ (audio_fifo_interrupt_get_status
 * and _ext); pdec_get_audio_sample_packet drops _infomation. The SDK's ms7200.c functions
 * drop ms7200_ (hdmirx_input_infoframe_get.c, audio_clock.c).
 *
 *   0x5C70 hdmi_rx_get_input_timing              411  tail 0x5E0B
 *   0x5FB4 phy_read                              415
 *   0x6153 hdmi_rx_controller_get_input_config   396
 *   0x6CA2 phy_eq_train                          305  tail 0x6DD3
 *   0x72B3 phy_reg_write                         296
 *   0x73DB audio_clk_div_config                  294
 *   0x7749 hdmi_rx_audio_config                  270  tail 0x7857
 *   0x8901 hdmi_rx_controller_hdcp_init          204  tail 0x89CD
 *   0x942C clock_rate_apply                      178  tail 0x94DE
 *   0x965E phy_eq_preset_apply                   168  tail 0x9706
 *   0x987B rx_bringup                            177
 *   0x9C97 errdet_counter                        173
 *   0xA11B measure_into                          157
 *   0xA726 hdmi_reg_read                         144
 *   0xAAE6 hdmi_reg_write                        133
 *   0xBA3B hdmi_rx_controller_pixel_clk_config   105
 *   0xBAA4 phy_mode_step                         105
 *   0xBF06 hdmi_rx_set_avmute_black_color         98
 *   0xC8DC hdmi_rx_edid_config                    83
 *   0xC92F pdec_get_3D_structure                  83
 *   0xCE19 hdmi_rx_get_tmds_clk                   75
 *   0xD39C clock_settle_wait                      65
 *   0xD45F pdec_get_colorimetry                   64
 *   0xD59C hdmi_reg_update                        62
 *   0xD747 hdmi_rx_hdmi_interrupt_get_status      60
 *   0xD783 audio_fifo_interrupt_get_status        60
 *   0xD9CA errdet_read_enable                     56
 *   0xDAA7 hdmi_rx_get_mdt_interrupt_status       54
 *   0xDADD hdmi_rx_pdec_interrupt_get_status      54
 *   0xDC50 ireg_write_triple                      51
 *   0xDE6F mdt_get_sync_polarity                  47
 *   0xE6E1 avi_it_content                         35
 *   0xE7F3 pdec_get_audio_bits                    33  with 0xE800
 *   0xE876 hdmi_rx_get_mdt_interrupt_status_ext   32
 *   0xE8D4 pdec_get_video_format                  31
 *   0xE9AB hdmi_rx_controller_mdt_syncvalid       30
 *   0xEA53 hdmi_rx_pdec_interrupt_get_status_ext  27
 *   0xEA6E hdmi_rx_hdmi_interrupt_get_status_ext  27
 *   0xEA89 audio_fifo_interrupt_get_status_ext    27
 *   0xEC3E hdmi_rx_controller_reset               22
 *   0xEDD3 errdet_clr_swsel                       18
 *   0xEDE5 hdmi_rx_video_fifo_reset               18
 *   0xEDF7 ceavid_bit1_apply                      18
 *   0xEE2C hdmi_rx_controller_dvidet              17
 *   0xEED7 hdmi_rx_controller_hdcp_get_status     14
 *   0xEF45 pdec_get_clk_rpt                       13
 *   0xEF52 pdec_get_aspect_ratio                  13
 *   0xEF5F pdec_get_color_space                   13
 *   0xEFDC phy_eq_default                         12
 *
 *   0x37A0  Com, 729 bytes, all 95 entries at their offsets, deficit 0 (tools/c51unitfit).
 *
 * MS2131_LIB2027 (Com 0x3A40): hdmi_rx_controller_get_input_config reads Y as 0 for a DVI
 * source (work/analysis/90 change 1), and rx_phy_reinit (lib 0xCCDC) is added; its shared
 * runs with clock_rate_apply move the latter's tail into Com.
 *
 * The tails are blocks C51 lifts from one function and parks after it: 0x94DE is
 * hdmi_reg_update(x, 7, 4), written three times and lifted from two of them; 0x7857 is
 * read32(0xE3xx) & 0xFFFFF, written twice. None is a function of its own.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2 C51VER(956), no REGFILE, for every row.
 * MEASURED on this file, rows matching of 150:
 *   without OMF2   141. 5FB4 6CA2 72B3 7749 8901 965E each keep an LJMP where the image has
 *                  an SJMP. 6153 7749 987B E9AB jump over a second arm where the image
 *                  stores one value and skips the other store (CLR C / JNZ / SETB C).
 *   V9.60.7.0      143. 5FB4 and 72B3 load MOV R0,A where the image has MOV R0,ARn; 73DB
 *                  drops one MOV R1,A; the switch arms of C92F D45F E7F3 E8D4 each end in
 *                  RET, where V9.56 jumps them to one shared RET. V9.59 and V9.60a 135.
 *   OPTIMIZE(8)    no Com segment. (9,SIZE) 77. 10 and 11 build the same bytes as 9.
 *   SMALL 32, COMPACT 49: the locals and parameters are XDATA, and the segment's blocks load
 *   them (0x1A83..0x1AFA are this module's overlaid frames; 0x1B12 is write32's parameter).
 *
 * REMOVED BY THE LINKER. Nothing in this image calls 0x37E7 0x382F 0x386D 0x3880 0x391D
 * 0x3984 0x3994 0x39D0 0x3A0E 0x3A15; 0x382F 0x391D 0x3984 0x3994 hold MOV DPTR,#0000, a
 * fixup to data the linker never placed. The MS2130 builds call five of them from
 * input_timing_program; no image in work/carve calls the other five. So eleven functions
 * below are not in this image. C51 cuts a block only where its sites save bytes, so the
 * price proves five of them; the other five only the block's place in the segment asks for
 * (BY BLOCK ORDER ONLY).
 * MEASURED: taking each out (rows matching of 150, image bytes in place of 729):
 *
 *   input_timing_program  127, 564. 37E7 3843 3848 386D 3871 387A 391D 39BA 39BD 39D0
 *                         39E9 39F0 3A0E 3A15 3A4D are not cut, 3802 3803 3850 38FD are
 *                         out of place, and 5C70 BF06 EDE5 EDF7 miss. The MS2130 builds of
 *                         this module link it, and this body MATCHes them byte for byte.
 *   pkt_regs_load         146, 662. 382F 3880 3984 39D0 are not cut, 388D out of place.
 *   evt_word_read         149, 721. 3994 is not cut.
 *   errdet_clr_bit        147, 722. 3A57 is not cut; 0xD9CA and 0xEDD3 are 3 bytes long.
 *   avi_pb_nonzero        147, 720. 39D9 is not cut; 0x7749 and its tail 0x7857 miss.
 *   md_sts_bit8           147, 719. 3954 is not cut, 3958 out of place, 0x6153 misses.
 *                         Without all three 0x3954 functions 146, 719: neither block is
 *                         cut and 0x6153 and 0xE9AB miss. With md_sts_bit8 alone both are
 *                         cut, out of place.
 *   BY BLOCK ORDER ONLY, one site each:
 *     md_sts_is_const       148, 719. 3954 3958 out of place.
 *     md_htiming1_is_const  148, 719. 3954 3958 out of place.
 *     ireg_port_status      148, 719. 38A9 38AB out of place.
 *     pdec_sts_bit5         149, 722. 397D out of place.
 *     clk_change_pending    148, 720. 396C 396E out of place.
 * Each says at its head which block it is a site of, what the block holds and what is
 * chosen. The ranks are C51's: blocks in order of the bytes each saves, ties to the block
 * whose earliest site comes first in the file.
 *
 * THE ORDER OF FUNCTIONS is load bearing and comes from the image, not from taste:
 *   - LX51 sorts code segments by size and keeps source order among equal sizes, so
 *     BA3B<BAA4, C8DC<C92F, D747<D783, DAA7<DADD, EA53<EA6E<EA89, EDD3<EDE5<EDF7 and
 *     EF45<EF52<EF5F.
 *   - Com ties: 0x37AD (the MOV DPTR,#mask prefix of 0x37B0) goes to the first clearing
 *     interrupt_get_status in the file, DADD; 0x390A goes to EFDC's site if EFDC precedes
 *     965E; 399C<39AB<39BA orders 5FB4 < 8901 < 5C70; 38B3<38C5 puts 5C70 before 965E;
 *     3A4D<3A57<3A5E<3A68 puts 942C/BF06 before the errdet functions before DAA7/E876 before
 *     6CA2/7749; 3975<397D<3984<3994 and 39C5<39D0<39D9 place the byte table functions after
 *     CE19 and before 7749 and evt_word_read; 3954 lands after 394C only with E9AB and 6153
 *     after 394C's users.
 *   - 3A01<3A15 puts input_timing_program after rx_bringup and phy_mode_step.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY: the load bearing spellings are noted at their
 * functions (the PHY byte lane macro, the named locals of the three _ext status reads,
 * hdmi_rx_controller_pixel_clk_config's `v = 0`, input_timing_program's register temp). Every
 * object is a parameter, a local or a module static: the addresses in the image are the
 * linker's overlay of this module's frames, and under OMF2 C51 relocates every one, so no
 * byte of evidence rests on an address copied from the image. 96 bytes that earlier per row
 * files proved through `_at_` and sbit literals (0x1A86..0x1AF8, 0x1B12, bits 0x03 0x05 0x07)
 * are masked here.
 */
#include <absacc.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"

/* hdmi_rx_controller_hdcp_data_enable and phy_eqctrl1_write take the bit at 0x01, mode_search
 * the bit at 0x03 and the int at 0x1AE5: parameters of their modules (hdcp_data_enable.c,
 * hdmi_lane_reg2.c, rx_mode_search.c). */
/* DATA 0x43-0x45, read by no code in any image; owner and size CHOSEN (work/analysis/91). */
unsigned char data phy_pad0, phy_pad1, phy_pad2;

extern void win_write(unsigned int dst, unsigned int n, unsigned char *src);   /* 0xCF44 */
extern void reg_clear_bits32(unsigned int addr, unsigned long mask);           /* 0xE7D2 */
extern unsigned long mdt_get_hfreq(void);                                     /* 0xE40C */
extern void hdmi_phy_preset_write(void);                                      /* 0xD0AF */
extern void phy_eqctrl1_write(bit high);                                      /* 0xDDE0 */
extern unsigned char mode_search(unsigned char start, bit swap_en, unsigned int rate); /* 0x9A8C */
extern bit errdet_wrong_status(unsigned int error_val);                       /* 0xB259 */
extern void pdec_get_audio_sample_packet(unsigned char *packet);              /* 0xD617 */
extern unsigned char pdec_get_vic(void);                                      /* 0xEE3D */
extern unsigned char pdec_get_scan_info(void);                                /* 0xEFC4 */
extern unsigned char hdmi_status_get_color_depth(void);                       /* 0xEA38 */
extern unsigned char pdec_get_4Kx2K_vic(void);                                /* 0xE500 */
extern unsigned char pdec_get_audio_channels(void);                           /* 0xEFD0 */
extern unsigned char pdec_get_audio_speaker_locations(void);                  /* 0xEF6C */

/* One byte lane of the indirect port window.
 * MEASURED: volatile is load bearing; without it 0x5FB4 and 0x3861 miss. */
#define PHY(a)    (*(unsigned char volatile xdata *)(a))
#define IREG_WORD_BYTES         4       /* 32-bit LE I2CM_PHYG3 register byte lanes */
#define IREG_CODE_MASK          7       /* HDMI_ISTS[30:28] 3-bit completion code */

/* Equaliser preset words written to PHY channel reg +0x01 (0x31, 0x51, 0x71). */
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

/* DWC HDMI RX controller status, PDEC InfoFrame, error-detect, and CEAVID bitfields
 * (references/vendor-src/dwc-hdmirx/khadas_hdmi_rx_reg.h, rk628_hdmirx.c, MS7200 SDK). */
#define HDMI_CKM_VALID_SHIFT    17      /* HDMI_CKM_RESULT CLOCK_IN_RANGE bit */
#define HDMI_CKM_RATE_MASK      0xFFFF  /* HDMI_CKM_RESULT[15:0] CLKRATE */
#define HDMI_CKM_REF_10KHZ      2400UL  /* 24 MHz reference in 10 kHz units */
#define HDMI_CKM_DIV            4095UL  /* CKM evaluation counter max */
#define HDMI_STS_POL_SHIFT      7       /* HDMI_STS[9:8] -> polarity bits [2:1] */
#define HDMI_STS_POL_MASK       6
#define MD_STS_ILACE_SHIFT      3       /* MD_STS bit 3: ILACE */
#define MD_STS_SYNC_VALID       0x1107UL
#define PDEC_STS_DVIDET_SHIFT   28      /* PDEC_STS bit 28: DVI_DET */
#define HDCP_STS_ENC_SHIFT      9       /* HDCP_STS bit 9: HDCP_ENC_STATE */
#define PDEC_AVI_PR_MASK        0x0F    /* AVI PB5 PR3:PR0 */
#define PDEC_AVI_M_SHIFT        12      /* AVI PB2 M1:M0 */
#define PDEC_AVI_M_MASK         3
#define PDEC_AVI_Y_SHIFT        5       /* AVI PB1 Y1:Y0 */
#define PDEC_AVI_Y_MASK         3
#define PDEC_AVI_C_SHIFT        14      /* AVI PB2 C1:C0 */
#define PDEC_AVI_C_MASK         3
#define PDEC_AVI_C_EXT          3
#define PDEC_AVI_EC_SHIFT       20      /* AVI PB3 EC2:EC0 */
#define PDEC_AVI_EC_MASK        7
#define PDEC_AVI_Q_SHIFT        18      /* AVI PB3 Q1:Q0 -> avi_q_yq[1:0] */
#define PDEC_AVI_Q_MASK         0x03
#define PDEC_AVI_YQ_SHIFT       26      /* AVI PB5 YQ1:YQ0 -> avi_q_yq[5:4] */
#define PDEC_AVI_YQ_MASK        0x30
#define PDEC_AVI_ITC_BIT        0x800000 /* AVI PB3 ITC (PDEC_AVI_PB bit 23) */
#define PDEC_AVI_CN_SHIFT       28      /* AVI PB5 CN1:CN0 */
#define PDEC_AVI_CN_MASK        3
#define PDEC_GCP_CD_SHIFT       4       /* PDEC_GCP_AVMUTE[7:4] CD3:CD0 */
#define PDEC_GCP_CD_MASK        0x0F
#define PDEC_AIF_SS_MASK        3       /* AIF PB2 SS1:SS0 */
#define PDEC_VSI_VFMT_SHIFT     5       /* VSI PB4 HDMI_Video_Format[2:0] */
#define PDEC_VSI_VFMT_MASK      7
#define PDEC_VSI_3D_SHIFT       20      /* VSI PB5 3D_Structure[3:0] */
#define PDEC_VSI_3D_MASK        0x0F
#define SCDC_ERRDET_EN          1UL     /* SCDC_CONFIG bit 0 */
#define HDMI20_ERRDET_EN_MASK   0x0F00UL /* HDMI20_CONTROL[11:8] */
#define HDMI20_ERRDET_CLR_MASK  0x1000UL /* HDMI20_CONTROL bit 12 */
#define HDMI20_ERRDET_SWSEL     0x4000UL /* HDMI20_CONTROL bit 14 */
#define HDMI20_ERRDET_CLR       0x8000UL /* HDMI20_CONTROL bit 15 */
#define CEAVID_SWRESET          0x80000000UL /* CEAVID_CONFIG bit 31 */
#define CEAVID_HSYNC_POL        0x04    /* CEAVID_CONFIG bit 2 */
#define CEAVID_VSYNC_POL        0x08    /* CEAVID_CONFIG bit 3 */
#define CEAVID_INTERLACE        0x10    /* CEAVID_CONFIG bit 4 */
#define CEAVID_ODD_FIELD        0x20    /* CEAVID_CONFIG bit 5 */
#define AVMUTE_CHROMA_MID       0x8000  /* YCbCr midpoint zero-chroma fill */
#define PHY_MODE_MASK           0x0F    /* PHY_MODE[3:0] active preset */
#define PHY_MODE_HI_MASK        0xF0
#define PHY_MODE_STEP_RET       0x0300  /* phy_mode_step return flag when stepped */
#define EQ_ERR_HI_MASK          0xFF00
#define RX_BRINGUP_HI_MHZ       200
#define RX_BRINGUP_AKSV_POLLS   10
#define AUDIO_RATE_MIN          400     /* audio_clk_div_config rate bounds */
#define AUDIO_RATE_MAX          34000
#define AUDIO_DIV_NUMER         200000
#define AUDIO_N_HI              0x80
#define AUDIO_N_MID             0x40
#define AUDIO_N_LO              0x20
#define AUDIO_PKT_256           0x100
#define AUDIO_PKT_128           0x80
#define AUDIO_PKT_64            0x40
#define AUDIO_FIFO_SETTLE       10
#define AUDIO_RATE_FALLBACK     4800    /* 48 kHz fallback rate passed to audio_clk_div_config */

/* The HDCP key window: a 24 bit half and a 32 bit half, each big endian; byte 3 is never
 * written after the clear. */
#define HDCP_KSV_BYTES  5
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
void audio_clk_div_config(unsigned int rate, bit x2);
unsigned int hdmi_rx_audio_config(unsigned int tmds_clk);
void hdmi_rx_controller_hdcp_init(unsigned char *ksv, unsigned char *keys);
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

/* 0xEFDC. Equaliser preset 0, the default: 0x111F to register 0x31 of every channel. */
void phy_eq_default(void)
{
    ireg_write_triple(PHY_EQ_WORD_DEFAULT, PHY_EQ_WORD_DEFAULT, PHY_EQ_WORD_DEFAULT);
}

/* 0x5FB4. A PHY register read through the I2CM_PHYG3 port, as hdmi_reg_read, but one byte
 * lane at a time; 0x72B3 is the write half spelled the same way, which is what lets the two
 * share 0x3859, 0x38F3, 0x38A9 and 0x38E1. 0 when the port does not complete. */
unsigned int phy_read(unsigned char addr)
{
    unsigned char status = 0;
    unsigned int timeout = 0;
    unsigned int i = 0;
    unsigned long ev = 0;

    /* Write 32 bit LE I2CM_PHYG3_ADDRESS (0xE2C8), then trigger read (IREG_CMD_READ = 2) */
    for (i = 0; i < IREG_WORD_BYTES; i++)
        PHY(IREG_INDEX + i) = (unsigned char)((unsigned long)addr >> (i * 8));

    i = 0;
    do {
        PHY(IREG_CMD + i) = (unsigned char)(IREG_CMD_READ >> (i * 8));
        i++;
    } while (i != IREG_WORD_BYTES);

    /* Poll HDMI_ISTS[30:28] (0xEFE0) until nonzero completion code or IREG_TIMEOUT */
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

    /* Write-1-to-clear HDMI_ISTS[30:28] via HDMI_ICLR (0xEFE8) */
    for (i = 0; i < IREG_WORD_BYTES; i++)
        PHY(HDMI_ICLR + i) = (unsigned char)(IREG_ISTS_MASK >> (i * 8));

    /* Take 16 bit PHY data from I2CM_PHYG3_DATAI (0xE2D0) only when status == IREG_DONE (1) */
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

/* 0x72B3. A PHY register write, as hdmi_reg_write, one byte lane at a time. */
void phy_reg_write(unsigned char addr, unsigned int val)
{
    unsigned char i = 0;
    unsigned char status = 0;
    unsigned int timeout = 0;
    unsigned long ev = 0;

    /* Address (0xE2C8), 16 bit write data zero-extended to 32 (0xE2CC), write op (0xE2D4 = 1) */
    for (i = 0; i < IREG_WORD_BYTES; i++)
        PHY(IREG_INDEX + i) = (unsigned char)((unsigned long)addr >> (i * 8));

    for (i = 0; i < IREG_WORD_BYTES; i++)
        PHY(IREG_WDATA + i) = (unsigned char)((unsigned long)val >> (i * 8));

    i = 0;
    do {
        PHY(IREG_CMD + i) = (unsigned char)(IREG_CMD_WRITE >> (i * 8));
        i++;
    } while (i != IREG_WORD_BYTES);

    /* Poll HDMI_ISTS[30:28] for completion and acknowledge via HDMI_ICLR */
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

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: a fifth site of 0x38A9, which holds only the
 * >> 28 & 7 of a long, returned in R7. Chosen, not evidenced: the register (0xEFE0, whose
 * bits 30:28 the four image sites poll), that it is a function of its own, its name and
 * return type. */
unsigned char ireg_port_status(void)
{
    return (read32(HDMI_ISTS) >> IREG_ISTS_SHIFT) & IREG_CODE_MASK;
}

/* 0xA726. Reads PHY register reg: index, read command, poll HDMI_ISTS for the completion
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

/* 0xAAE6. Writes PHY register reg: rk628_hdmirx.c's hdmirxphy_write with a completion poll.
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

/* 0xD59C. Read-modify-write of PHY register reg: the bits of mask from value. */
void hdmi_reg_update(unsigned char reg, unsigned int mask, unsigned int value)
{
    unsigned int cur;

    cur = hdmi_reg_read(reg);
    cur &= ~mask;
    cur |= value & mask;
    hdmi_reg_write(reg, cur);
}

#ifdef MS2131_LIB2027
/* lib 0xCCDC: clock_rate_apply's PHY reprogram without the clock, from input_state_task
 * after repeated PHY mode steps; SNPS_PHYG3_CTRL back to normal before the registers.
 * Anywhere from phy_reg_write to hdmi_rx_get_input_timing gives the image's Com order. */
void rx_phy_reinit(void)
{
    write32(SNPS_PHYG3_CTRL, PHYG3_CTRL_REPROGRAM);
    spin2(1);
    write32(SNPS_PHYG3_CTRL, PHYG3_CTRL_NORMAL);
    hdmi_reg_update(PHY_OVL_PROT_CTRL, 2, 2);
    hdmi_phy_preset_write();
    hdmi_reg_write(PHY_MAIN_FSM_OVERRIDE2, 0x20);
    hdmi_reg_update(PHY_EQCTRL1_CH0, 7, 4);
    hdmi_reg_update(PHY_EQCTRL1_CH1, 7, 4);
    hdmi_reg_update(PHY_EQCTRL1_CH2, 7, 4);
}
#endif

/* 0xDC50. Register 0x31 of channels 0, 1 and 2 (channel block + 1), the word the
 * equaliser presets change. No reference names it: the Amlogic header names 0x30 and 0x32
 * to 0x34 of the block, not 0x31. */
void ireg_write_triple(unsigned int a, unsigned int b, unsigned int c)
{
    hdmi_reg_write(0x31, a);
    hdmi_reg_write(0x51, b);
    hdmi_reg_write(0x71, c);
}

/* 0x8901. The SDK's ms7200drv_hdmi_rx_controller_hdcp_init, its bksv_set and key_set in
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

#define MDT_MIN         50      /* the SDK's "domain judge": smaller is a bad measurement */
#define VFREQ_MIN       500     /* 5 Hz, in hundredths */
#define VTOTAL_1080I50  625     /* a field of CTA-861 format 39, 1250 lines a frame */

/* 0x5C70, tail 0x5E0B. The SDK's ms7200drv_hdmi_rx_get_input_timing, with the horizontal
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

#define PRESET_SETTLE   250     /* delay units, always spent twice */

/* 0x965E, tail 0x9706. Writes equaliser preset sel to register 0x31 of every channel, lets
 * it settle and clears the character error counters. The presets differ in bits 14:12 and 8
 * of the word; what those select is unknown. 0 and any unlisted sel are the default, 3
 * writes nothing; 13, 14 and 15 are phy_eq_train's checks, 15 by the TMDS clock val. C51
 * lifts the triple write and the two delays shared by presets 1, 13 and 15 into the tail. */
void phy_eq_preset_apply(unsigned char sel, unsigned int val)
{
    /* All writes target PHY channel reg +0x01 (0x31, 0x51, 0x71); low byte is 0x1F across presets */
    if (sel == EQ_PRESET_1) {
        /* Preset 1: step 0x011F -> 0x111F, settle 500 units, then back to 0x011F */
        ireg_write_triple(PHY_EQ_WORD_P1, PHY_EQ_WORD_P1, PHY_EQ_WORD_P1);
        ireg_write_triple(PHY_EQ_WORD_DEFAULT, PHY_EQ_WORD_DEFAULT, PHY_EQ_WORD_DEFAULT);
        delay_units(PRESET_SETTLE);
        delay_units(PRESET_SETTLE);
        ireg_write_triple(PHY_EQ_WORD_P1, PHY_EQ_WORD_P1, PHY_EQ_WORD_P1);
    } else if (sel == EQ_PRESET_2) {
        ireg_write_triple(PHY_EQ_WORD_P2, PHY_EQ_WORD_P2, PHY_EQ_WORD_P2);
    } else if (sel == EQ_PRESET_HOLD) {
        ;                                       /* no-op: keep active PHY EQ register */
    } else if (sel == EQ_PROBE_13) {
        /* Training probe 13: bit 8 cleared (0x001F), extra 500-unit settle */
        ireg_write_triple(PHY_EQ_WORD_P13, PHY_EQ_WORD_P13, PHY_EQ_WORD_P13);
        delay_units(PRESET_SETTLE);
        delay_units(PRESET_SETTLE);
    } else if (sel == EQ_PROBE_14) {
        ireg_write_triple(PHY_EQ_WORD_P2, PHY_EQ_WORD_P2, PHY_EQ_WORD_P2); /* training probe 14 */
    } else if (sel == EQ_PROBE_15) {
        /* Training probe 15: 0x411F + extra settle below 170 MHz TMDS, else 0x211F */
        if (val < TMDS_CLK_10KHZ(EQ_PROBE15_TMDS_MHZ)) {
            ireg_write_triple(PHY_EQ_WORD_P15_LO, PHY_EQ_WORD_P15_LO, PHY_EQ_WORD_P15_LO);
            delay_units(PRESET_SETTLE);
            delay_units(PRESET_SETTLE);
        } else {
            ireg_write_triple(PHY_EQ_WORD_P2, PHY_EQ_WORD_P2, PHY_EQ_WORD_P2);
        }
    } else {
        phy_eq_default();                       /* preset 0 / default: 0x111F */
    }
    delay_units(PRESET_SETTLE);
    delay_units(PRESET_SETTLE);
    errdet_clr();                               /* clear SCDC character error counters after settle */
}

/* 0xA11B. 0xE198 holds h_active and h_blank, 0xE19C h_front and h_sync. */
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

#define ERRCNT_VALID_SHIFT  15
#define ERRCNT_COUNT        0x7FFF
#define ERRCNT_INVALID      0xFFFF

/* 0x9C97. The SDK's _drv_errdet_counter: the three channels' character error counts from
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

/* 0xCE19. The SDK's ms7200drv_hdmi_rx_get_tmds_clk: bit 17 of HDMI_CKM_RESULT is the stable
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

/* 0xDE6F. The SDK's _drv_mdt_get_sync_polarity: HDMI_STS bits 9:8 into bits 2:1, MD_STS bit
 * 3, ILACE, inverted into bit 0, e_RxMdtPol's progressive bit. */
unsigned char mdt_get_sync_polarity(void)
{
    unsigned char temp;

    temp = (unsigned char)((read32(HDMI_STS) >> HDMI_STS_POL_SHIFT) & HDMI_STS_POL_MASK);
    return (unsigned char)(((~read32(MD_STS) >> MD_STS_ILACE_SHIFT) & 1) | temp);
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: a fifth site of 0x397D, which holds only the
 * shift of a long by a count the caller loads and the & 1. Chosen, not evidenced: the
 * register, the bit, the return type and the name. */
bit pdec_sts_bit5(void)
{
    return (read32(PDEC_STS) >> 5) & 1;
}

/* 0xEE2C. The SDK's ms7200drv_hdmi_rx_controller_dvidet: PDEC_STS bit 28, DVI_DET (rk628;
 * aml DVIDET). */
bit hdmi_rx_controller_dvidet(void)
{
    return (read32(PDEC_STS) >> PDEC_STS_DVIDET_SHIFT) & 1;
}

/* 0xEED7. The SDK's ms7200drv_hdmi_rx_controller_hdcp_get_status: HDCP_STS bit 9,
 * HDCP_ENC_STATE (rk628; aml ENCRYPTED_STATUS). */
unsigned char hdmi_rx_controller_hdcp_get_status(void)
{
    return (unsigned char)((read32(HDCP_STS) >> HDCP_STS_ENC_SHIFT) & 1);
}

/* 0xEF45. The SDK's _drv_pdec_get_clk_rpt: the AVI InfoFrame's PR, pixel repetition. */
unsigned char pdec_get_clk_rpt(void)
{
    return (read32(PDEC_AVI_HB) >> 24) & PDEC_AVI_PR_MASK;
}

/* 0xEF52. The SDK's _drv_pdec_get_aspect_ratio: the AVI InfoFrame's M, picture aspect. */
unsigned char pdec_get_aspect_ratio(void)
{
    return (read32(PDEC_AVI_PB) >> PDEC_AVI_M_SHIFT) & PDEC_AVI_M_MASK;
}

/* 0xEF5F. The SDK's _drv_pdec_get_color_space: the AVI InfoFrame's Y, RGB or YCbCr. */
unsigned char pdec_get_color_space(void)
{
    return (read32(PDEC_AVI_PB) >> PDEC_AVI_Y_SHIFT) & PDEC_AVI_Y_MASK;
}

/* 0xE6E1. The AVI InfoFrame's IT content: 0 unless ITC (PB3 bit 7, PDEC_AVI_PB bit 23) is
 * set, else CN1:CN0 (PB5 bits 5:4, PDEC_AVI_HB[29:28]) plus one. Not in the MS7200 SDK. */
unsigned char avi_it_content(void)
{
    if (read32(PDEC_AVI_PB) & PDEC_AVI_ITC_BIT)
        return (unsigned char)(((read32(PDEC_AVI_HB) >> PDEC_AVI_CN_SHIFT) & PDEC_AVI_CN_MASK) + 1);
    return 0;
}

/* 0xE7F3, 33 bytes with 0xE800. The SDK's _drv_pdec_get_audio_bits: the audio InfoFrame's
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

/* 0xE8D4. The SDK's _drv_pdec_get_video_format: 1 4Kx2K, 2 3D, else 0. */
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

/* REMOVED BY THE LINKER: the sites of five blocks nothing in any image calls. 0x382F reads
 * the byte at pos + k of a table and widens it to a long, 0x3984 reads it as a char, 0x3880
 * ORs two longs, 0x39D0 ORs a byte into a long and 0x388D spills a pointer. Evidenced: those
 * shapes and, from where the blocks rank, their site counts: eight widened reads, two char
 * reads, five long ORs, three byte ORs and two pointer spills. 0x382F and 0x3984 hold
 * MOV DPTR,#0000: pos is this function's frame, which LX51 deletes with the function.
 * MEASURED: as a module static pos stays allocated, and split across two functions' frames
 * the two blocks are not shared (693 of 729 bytes).
 * MEASURED: word stays in the frame; a third write32 puts 0x37D1, 0x37D9, 0x37DB and 0x37E0
 * out of place (146 rows, 707 bytes).
 * The copy q is the second spill. Chosen: little endian words, the registers (0xE500/0xE504
 * are absent from every image and undefined in SDK, work/analysis/96), the offsets, q and
 * the names. */
void pkt_regs_load(unsigned char *p)
{
    unsigned int xdata pos;
    unsigned long xdata word;
    unsigned char *xdata q;

    q = p;
    write32(0xE500, ((unsigned long)p[pos + 3] << 24) | ((unsigned long)p[pos + 2] << 16)
                  | ((unsigned long)p[pos + 1] << 8) | p[pos]);
    write32(0xE504, ((unsigned long)p[pos + 7] << 24) | ((unsigned long)p[pos + 6] << 16)
                  | ((unsigned long)p[pos + 5] << 8) | p[pos + 4]);
    word = ((unsigned long)q[pos + 10] << 16) | ((unsigned long)q[pos + 9] << 8) | q[pos + 8];
}

/* 0xD45F. The AVI InfoFrame's C, or EC + 3 when C is 3: the SDK's _drv_pdec_get_colorimetry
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

/* 0xE9AB. The SDK's ms7200drv_hdmi_rx_controller_mdt_syncvalid: all five MD_STS bits of
 * 0x1107, not any. */
bit hdmi_rx_controller_mdt_syncvalid(void)
{
    return (read32(MD_STS) & MD_STS_SYNC_VALID) == MD_STS_SYNC_VALID;
}

/* REMOVED BY THE LINKER: a full site of 0x3954, which clears R5..R2 from A and falls into
 * 0x3958, R1 and R0 and the ?C?ULCMP of a long against R0..R3. The two sites the image
 * keeps, 0x6153 at 0x3954 and 0xE9AB at 0x3958, do not pay for the block; this third one
 * does. Evidenced: a long compared against zero. Chosen: the register, the return type and
 * the name.
 * MEASURED: the mask is not free; with & 0x0001 144 rows match, with none 147. */
bit md_sts_bit8(void)
{
    return (read32(MD_STS) & 0x0100UL) != 0;
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: a site that enters 0x3958 with R3 and R2
 * loaded, a long compared against a constant below 0x10000. With md_sts_bit8 alone both
 * blocks are cut but rank late. Chosen: the register, the constant and the name.
 * MEASURED: the constants are not free; with 0x1103 here and 0x1155 in md_htiming1_is_const,
 * MOV R2,#11H joins 0xE9AB's in a block and 0xE9AB builds 28 bytes against 30. */
bit md_sts_is_const(void)
{
    return read32(MD_STS) == 0x0203UL;
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: the second site that enters 0x3958, as
 * md_sts_is_const. */
bit md_htiming1_is_const(void)
{
    return read32(MD_HTIMING1) == 0x4455UL;
}

/* 0x6153. The SDK's ms7200drv_hdmi_rx_controller_get_input_config, field for field, with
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
#ifdef MS2131_LIB2027
    /* lib: Y forced to 0, RGB, for a DVI source (work/analysis/90 change 1) */
    if (info->hdmi_flag)
        info->color_space = pdec_get_color_space();
    else
        info->color_space = 0;
#else
    info->color_space  = pdec_get_color_space();
#endif

    /* PDEC_GCP_AVMUTE[7:4] = CD3..CD0; 0 means color depth not indicated -> fall back to 8 bit */
    gcp = read32(PDEC_GCP_AVMUTE);
    info->color_depth = hdmi_status_get_color_depth();
    if (((gcp >> PDEC_GCP_CD_SHIFT) & PDEC_GCP_CD_MASK) == 0 && info->color_depth)
        info->color_depth = 0;

    info->colorimetry = pdec_get_colorimetry();
    /* Pack AVI PB3 Q1:Q0 (bits 19:18) into [1:0] and PB5 YQ1:YQ0 (HB bits 31:30) into [5:4] */
    info->avi_q_yq  = (read32(PDEC_AVI_PB) >> PDEC_AVI_Q_SHIFT) & PDEC_AVI_Q_MASK;
    info->avi_q_yq |= (read32(PDEC_AVI_HB) >> PDEC_AVI_YQ_SHIFT) & PDEC_AVI_YQ_MASK;
    info->avi_it_content = avi_it_content();
    info->video_format   = pdec_get_video_format();
    info->hdmi_vic       = pdec_get_4Kx2K_vic();
    info->structure_3d   = pdec_get_3D_structure();

    /* Fall back to Audio Sample Packet fields when Audio InfoFrame says "refer to stream header" */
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

#define EDID_RAM_SIZE    512    /* four 128 byte blocks */
#define EDID_MAX_EXT     3      /* at most three extension blocks beyond base block */
#define EDID_BLOCK_SHIFT 7      /* 128 bytes per EDID block */
#define EDID_GATE_OPEN   0x80

/* 0xC8DC. The SDK's ms7200drv_hdmi_rx_edid_config: the EDID the receiver serves on DDC into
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

/* 0xC92F. The SDK's _drv_pdec_get_3D_structure, case for case. The selector assigned first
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

/* 0x73DB. Sizes the audio FIFO packet from the rate; x2 is the caller's bit (0x7749 passes
 * its wide flag or 1). A rate outside 400..34000 changes nothing. n is (200000 / rate) & 0xFF
 * (rates 400..781 wrap in 8 bits) clamped to 128, 64 or 32, each with its own 0xFC05 value
 * (6, 5, 4), and pkt_size = 2 * n (doubled without x2) picks 0xFC00[7:4] (6, 3, 1; pkt_size
 * 0x200 hits default and leaves the shared overlay byte in burst_sel). The 0xFC00..0xFC10
 * block and 0xF063 bits 4 and 2 are documented in work/analysis/96-the-registers-without-names.md;
 * field meanings are unknown. Not in the MS7200 SDK. */
void audio_clk_div_config(unsigned int rate, bit x2)
{
    unsigned char n;
    unsigned char fifo_sel;
    unsigned int  pkt_size;
    unsigned char burst_sel;

    if (rate < AUDIO_RATE_MIN || rate > AUDIO_RATE_MAX)
        return;

    n = AUDIO_DIV_NUMER / rate;         /* low byte of quotient; wraps for 400 <= rate <= 781 */
    if (n >= AUDIO_N_HI) {
        n = AUDIO_N_HI;
        fifo_sel = 6;
    } else if (n >= AUDIO_N_MID) {
        n = AUDIO_N_MID;
        fifo_sel = 5;
    } else {
        n = AUDIO_N_LO;
        fifo_sel = 4;                   /* reads 4 in signal dumps (4800, 1 fallback or n < 0x40) */
    }

    pkt_size = n * 2 * (x2 ? 1 : 2);
    switch (pkt_size) {
    case AUDIO_PKT_256: burst_sel = 6; break;
    case AUDIO_PKT_128: burst_sel = 3; break;
    case AUDIO_PKT_64:  burst_sel = 1; break;
    default: break;                     /* pkt_size == 0x200 leaves burst_sel uninitialised (note 96) */
    }

    /* Hold block while programming 0xFC00..0xFC10 (note 96; idle reset: FC00=0x37, FC01=0x44) */
    regClearBits(0xfc01, 0x40);         /* bit 6 reset=1, cleared here (S skips this) */
    regSetBits(0xfc00, 0x07);           /* [2:0] = 7 (reset state) during update */
    regClearBits(0xf063, 0x04);         /* hold bit 2 low across FC00..FC10 writes */
    regClearBits(0xfc01, 0x02);         /* bit 1 clear during update, set at end */
    XBYTE[0xfc08] = (unsigned char)pkt_size;     /* low byte: 0x40, 0x80 or 0x00; reset 0x27 */
    regModify(0xfc00, 0xf0, burst_sel << 4);     /* [7:4]: 6, 3 or 1 (0x10 live with signal) */
    XBYTE[0xfc03] = 0x20;               /* reset 0x24 -> clears bit 2, keeps bit 5 */
    XBYTE[0xfc05] = fifo_sel;           /* reset 0x02 -> 6, 5 or 4 */
    XBYTE[0xfc0f] = 0;                  /* reset 0x03 -> 0 */
    regClearBits(0xfc00, 0x07);         /* release [2:0] -> 0 */
    delay_units(AUDIO_FIFO_SETTLE);
    regSetBits(0xf063, 0x14);           /* bits 4 and 2 set; bit 4 also pulsed on 0xFC16 timeout */
    regSetBits(0xfc01, 0x02);           /* bit 1 set (0x06 live with signal) */
    XBYTE[0xfc10] = 1;                  /* final write (reset 0; reads 0 in one 720p dump: possible strobe) */
}

/* 0x942C, tail 0x94DE: C51 lifts two of the three (x, 7, 4) updates and pulls MOV R7 out.
 * The PHY init of hdmirx_init (audio_clock.c) from the reference clock clk in Hz: clk in
 * MHz and 1.1 times it to the port's SCL counts, I2CM_PHYG3_SS_CNTS, as rk628_hdmirx.c
 * writes 0x018C01D2, then, with SNPS_PHYG3_CTRL raised, the PHY
 * registers, and the default preset with HDCP data off. What the PHY_OVL_PROT_CTRL bit,
 * the override 0x20 and EQCTRL1[2:0] = 4 select is unknown. */
void clock_rate_apply(unsigned long clk)
{
    unsigned int rate_a;
    unsigned int rate_b;

    /* Standard-mode I2CM_PHYG3 SCL counts: [31:16] = clk_MHz (high), [15:0] = 1.1 * clk_MHz (low) */
    rate_a = (unsigned int)(clk / 10000UL * 100UL / 10000UL);
    rate_b = (unsigned int)(clk / 10000UL * 110UL / 10000UL);
    write32(I2CM_PHYG3_SS_CNTS, ((unsigned long)rate_a << 16) | rate_b);
    write32(SNPS_PHYG3_CTRL, PHYG3_CTRL_REPROGRAM);     /* 0x52: raise bit 1 while updating PHY */
    spin2(1);
    hdmi_reg_update(PHY_OVL_PROT_CTRL, 2, 2);           /* reg 0x0D bit 1 */
    hdmi_phy_preset_write();                            /* CMU_CONFIG + MPLL_PARAMETERS2..8 */
    hdmi_reg_write(PHY_MAIN_FSM_OVERRIDE2, 0x20);       /* reg 0x08 */
    hdmi_reg_update(PHY_EQCTRL1_CH0, 7, 4);             /* regs 0x32/0x52/0x72 [2:0] = 4 */
    hdmi_reg_update(PHY_EQCTRL1_CH1, 7, 4);
    hdmi_reg_update(PHY_EQCTRL1_CH2, 7, 4);
    write32(SNPS_PHYG3_CTRL, PHYG3_CTRL_NORMAL);        /* 0x50: release reprogram bit */
    phy_eq_default();
    write32(PHY_MODE, 0);
    hdmi_rx_controller_hdcp_data_enable(0);
}

/* REMOVED BY THE LINKER: the third site of 0x3A57, which holds the bit argument of
 * reg_modify_bool32 and the address 0xE800. C51 lifts this six byte run from three sites,
 * not two (a two site probe keeps it inline), and the image keeps two, 0xD9EB and 0xEDDF.
 * Chosen, not evidenced: the mask and the name. */
void errdet_clr_bit(bit f)
{
    reg_modify_bool32(HDMI20_CONTROL, HDMI20_ERRDET_CLR, f);
}

/* 0xD9CA. The SDK's _drv_errdet_read_enable, with HDMI20_CONTROL bit 12 always cleared where
 * the SDK sets bits 12:8 with the flag. */
void errdet_read_enable(bit f)
{
    reg_modify_bool32(SCDC_CONFIG, SCDC_ERRDET_EN, f);
    reg_modify_bool32(HDMI20_CONTROL, HDMI20_ERRDET_EN_MASK, f);
    reg_clear_bits32(HDMI20_CONTROL, HDMI20_ERRDET_CLR_MASK);
}

/* 0xEDD3. The SDK's _drv_errdet_clr_swsel. */
void errdet_clr_swsel(bit f)
{
    reg_modify_bool32(HDMI20_CONTROL, HDMI20_ERRDET_SWSEL, f);
}

/* 0xEDE5. The SDK's ms7200drv_hdmi_rx_video_fifo_reset: CEAVID_CONFIG bit 31. */
void hdmi_rx_video_fifo_reset(bit on)
{
    reg_modify_bool32(CEAVID_CONFIG, CEAVID_SWRESET, on);
}

/* 0xEDF7. CEAVID_CONFIG bit 1, which no MS7200 SDK function writes; what it does is not
 * established. */
void ceavid_bit1_apply(bit on)
{
    reg_modify_bool32(CEAVID_CONFIG, 2UL, on);
}

/* 0xBF06. The SDK's ms7200drv_hdmi_rx_controller_set_avmute_black_color: the video mute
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
    /* 0x8000 = midpoint zero-chroma for YCbCr channels; Y/G stays 0 */
    if (cs == HDMI_YCBCR422) {                  /* YCbCr 4:2:2: V/R midpoint */
        ub = 0;
        vr = AVMUTE_CHROMA_MID;
    } else if (cs == HDMI_YCBCR444) {           /* YCbCr 4:4:4: U/B and V/R midpoints */
        ub = AVMUTE_CHROMA_MID;
        yg = 0;
        vr = AVMUTE_CHROMA_MID;
    } else if (cs == HDMI_YUV420) {             /* YCbCr 4:2:0: U/B midpoint */
        ub = AVMUTE_CHROMA_MID;
        yg = 0;
        vr = 0;
    }
    write32(HDMI_VM_CFG_CH_0_1, ((unsigned long)yg << 16) | ub);
    write32(HDMI_VM_CFG_CH_2, vr);
}

/* REMOVED BY THE LINKER: the four sites of 0x3994, which holds only MOV DPTR,#0000 /
 * MOV A,#0EFH / MOVX @DPTR,A / INC DPTR: 0xEF stored to the high byte of an int the linker
 * never placed, the caller storing the low byte. Evidenced: that store and, from where the
 * block ranks, four sites.
 * MEASURED: with three sites 0x3994 is out of place.
 * Chosen, not evidenced: that the int is a local naming a register, the switch on `which`,
 * the low bytes (the event file's words 0xEF80 0xEFC8 0xEFE0 0xEFB0), `return read32(reg)`
 * and the name. */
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

/* 0xDAA7. The SDK's ms7200drv_hdmi_rx_get_mdt_interrupt_status. */
unsigned int hdmi_rx_get_mdt_interrupt_status(unsigned int mask)
{
    unsigned int st;

    st = (unsigned int)(read32(MD_ISTS) & MDT_VALID_ISTS);
    if (st & mask)
        write32(MD_ICLR, st & mask);
    return st & mask;
}

/* 0xE876. The SDK's ms7200drv_hdmi_rx_get_mdt_interrupt_status_ext. */
unsigned int hdmi_rx_get_mdt_interrupt_status_ext(unsigned int mask)
{
    return (unsigned int)(read32(MD_ISTS) & MDT_VALID_ISTS & mask);
}

/* 0xDADD. The SDK's ms7200drv_hdmi_rx_controller_pdec_interrupt_get_status: read, clear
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

/* 0xD747. The SDK's ms7200drv_hdmi_rx_controller_hdmi_interrupt_get_status. */
unsigned long hdmi_rx_hdmi_interrupt_get_status(unsigned long mask)
{
    unsigned long status = read32(HDMI_ISTS);

    if (status & mask)
        write32(HDMI_ICLR, status & mask);
    return status & mask;
}

/* 0xD783. The SDK's ms7200drv_hdmi_rx_controller_audio_fifo_interrupt_get_status. */
unsigned long audio_fifo_interrupt_get_status(unsigned long mask)
{
    unsigned long pending;

    pending = read32(AFIFO_ISTS);
    if (pending & mask)
        write32(AFIFO_ICLR, pending & mask);
    return pending & mask;
}

/* 0xEA53. The SDK's ms7200drv_hdmi_rx_controller_pdec_interrupt_get_status_ext.
 * MEASURED: the named local is load bearing here and in the HDMI and AFIFO _ext forms;
 * `return read32(0xEF80) & mask;` builds 21 bytes against 27. It is what makes 0x37B0 stream
 * the parameter and the local through one DPTR. */
unsigned long hdmi_rx_pdec_interrupt_get_status_ext(unsigned long mask)
{
    unsigned long cur = read32(PDEC_ISTS);

    return cur & mask;
}

/* 0xEA6E, as hdmi_rx_pdec_interrupt_get_status_ext. */
unsigned long hdmi_rx_hdmi_interrupt_get_status_ext(unsigned long mask)
{
    unsigned long status = read32(HDMI_ISTS);

    return status & mask;
}

/* 0xEA89, as hdmi_rx_pdec_interrupt_get_status_ext. */
unsigned long audio_fifo_interrupt_get_status_ext(unsigned long mask)
{
    unsigned long status = read32(AFIFO_ISTS);

    return status & mask;
}

/* 0xEC3E. The SDK's ms7200drv_hdmi_rx_controller_reset: the module mask to SW_RST. */
void hdmi_rx_controller_reset(unsigned long module)
{
    write32(SW_RST, module);
}

/* phy_eq_train's result: the low byte for mode_search, the high byte which check failed */
#define EQ_TRAIN_ERRORS     0x0001  /* start mode_search at preset 1 */
#define EQ_TRAIN_ERR_P13    0x0100
#define EQ_TRAIN_ERR_P15    0x0200
#define EQ_TRAIN_ERR_P14    0x0400
#define EQ_TRAIN_MID_RATE   0x1001  /* clean, 33 to 125 MHz; the callers' use unknown */
#define EQ_TRAIN_NO_LOCK    0x2001  /* no preset of 0..2 ran clean */
#define EQ_TRIES            7
#define EQ_AKSV_TRY_BIAS    2       /* trim lock tries to 5 once HDCP Aksv arrives */
#define EQ_LOCK_SETTLE      2
#define EQ_PROBE13_SETTLE   6
#define EQ_PROBE15_SETTLE   6
#define EQ_PROBE14_SETTLE   4
#define EQ_MID_RATE_LO_MHZ  33
#define EQ_MID_RATE_HI_MHZ  125

/* 0x6CA2, tail 0x6DD3 (preset then settle, from the preset 13 and 15 sites). Finds a preset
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

    /* Phase 1: sweep presets 0..2 for a clean lock (7 rounds max, trimmed to 5 once HDCP Aksv arrives) */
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

    /* Phase 2: margin checks across probe presets 13, 15, 14; error bits pack into high byte */
    phy_eq_preset_apply(EQ_PROBE_13, field);
    status = clock_settle_wait(EQ_PROBE13_SETTLE);
    ireg_write_triple(PHY_EQ_WORD_P1, PHY_EQ_WORD_P1, PHY_EQ_WORD_P1); /* restore bit 8 after probe 13 */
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
        return err | EQ_TRAIN_ERRORS;           /* probe 13 failed, 15 clean: stop early */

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

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: a third full site of 0x396C, which holds
 * only the long 0x40 loaded into R4..R7. Chosen, not evidenced: the callee, the return type
 * and the name. */
unsigned long clk_change_pending(void)
{
    return hdmi_rx_hdmi_interrupt_get_status_ext(CLK_CHANGE_ISTS);
}

/* 0xD39C. Watches the link for tries polls: SETTLE_CLK_CHANGE (back to the default preset)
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

#define ACR_FIELD           0x000FFFFFUL    /* N and CTS are 20 bits */
#define ACR_N_96K           6144            /* the SDK's free run: "fixed to 96KHz" */
#define FS_96K              960             /* 100 Hz units */
#define ACR_CTS_FALLBACK    74250           /* SDK 0x1220A; 48 kHz at 74.25 MHz with ACR_N_96K */

/* 0x7749, tail 0x7857. The SDK's ms7200drv_hdmi_rx_audio_config without its clock mode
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
        /* No valid ACR packet: compute 96 kHz free-run CTS (dead result) and apply 48 kHz fallback */
        acr_n = ACR_N_96K;
        acr_cts = (unsigned long)tmds_clk * 100 / 128 * acr_n / FS_96K;
        if (acr_cts == 0)
            acr_cts = ACR_CTS_FALLBACK;
        regClearBits(0xFC01, 0x10);             /* bit 4 only cleared here, never set (note 96) */
        audio_clk_div_config(AUDIO_RATE_FALLBACK, 1);
    } else {
        /* fs (100 Hz) = (tmds_clk * 10 kHz) * N / (128 * CTS) / 100 */
        acr_rate = (unsigned int)((unsigned long)tmds_clk * 100 / 128 * acr_n / acr_cts);
        if ((acr_n / 100 + acr_n) * 2 < acr_cts)
            wide = 1;                           /* SDK b_dll_128fs: CTS > 2.02 * N */
        regModifyBool(EDID_GATE, 0x10, !wide);  /* 0xF062 bit 4 follows !wide */
        rate = (unsigned int)((unsigned long)acr_rate * 256 / 100);
        audio_clk_div_config(rate, wide);
    }
    return acr_rate;
}

/* 0x987B. Brings the PHY up for a TMDS clock of freq: PHY_EQCTRL1 by rate, the default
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

/* 0xBA3B. The step of ms7200_hdmirx_video_config (hdmirx_video_config, 0xD7BF) that is the
 * SDK's ms7200drv_hdmi_rx_controller_pixel_clk_config(u8_color_depth, ...): the colour depth
 * goes to PHY_SYSTEM_CONFIG[6:5], as rk628_hdmirxphy_set_clrdpt, not to the SDK's PI_RX_CTRL0
 * and MISC_CLK_CTRL0; rx_phy_default clears it back to 8 bit. SNPS_PHYG3_CTRL is raised
 * while it changes.
 * MEASURED: `v = 0` is the image's LCALL 0x396E at 0xBA40 (R6..R4 cleared before R7 is
 * loaded); without it 0xBA3B, 0x396C and 0x396E miss. */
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

/* 0xBAA4. While the link shows character errors, steps to the next preset and searches from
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

/* REMOVED BY THE LINKER: programs the input timing registers 0xE400..0xE414 from a measured
 * record, with 1080p defaults. Not in this image; the MS2130 builds of this module link it:
 * work/carve/MS2130-CLEAN-FIRMWARE 0x4BE1 and ms2130_sample_20230221 0x4B4A, and this body
 * MATCHes both (c51match with C51MATCH_IMG). Its calls there are the entries nothing here
 * calls: 0x37E7 0x386D 0x391D 0x3A0E 0x3A15, and 0x3924, whose MOV DPTR,#0000 is its `shift`
 * (0x262E there). Chosen: the names. Needed as written: the register temp word, and
 * `(x) ? 1 : 0`, which under OMF2 is the store-then-skip the MS2130 code has. */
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
    /* CEAVID_CONFIG: bit 4 interlace, bit 3 VSYNC polarity, bit 2 HSYNC polarity, bit 5 odd field */
    reg_modify_bool32(CEAVID_CONFIG, CEAVID_INTERLACE, (mode & SYNC_PROGRESSIVE) ? 0 : 1);
    reg_modify_bool32(CEAVID_CONFIG, CEAVID_VSYNC_POL, (mode & SYNC_VPOS) ? 1 : 0);
    reg_modify_bool32(CEAVID_CONFIG, CEAVID_HSYNC_POL, (mode & SYNC_HPOS) ? 1 : 0);
    reg_modify_bool32(CEAVID_CONFIG, CEAVID_ODD_FIELD, field);
    write32(CEAVID_HCONFIG_LO, ((unsigned long)h_blank << 16) + h_active);
    write32(CEAVID_HCONFIG_HI, ((unsigned long)h_front << 16) + h_sync);
    write32(CEAVID_VCONFIG_LO, ((unsigned long)v_blank << 16) + v_active);
    write32(CEAVID_VCONFIG_HI, ((unsigned long)v_front << 16) + v_sync);
}

/* REMOVED BY THE LINKER: the second function with sites of 0x39D9, which holds a long
 * stored to XDATA and then R4..R7 cleared for a compare. Every image site is in 0x7749, and
 * C51 parks a block whose sites are all in one function after that function, as it does
 * 0x7857, not in this segment. Chosen: the register, the test and the name. */
bit avi_pb_nonzero(void)
{
    unsigned long v;

    v = read32(PDEC_AVI_PB);
    if (v == 0)
        return 0;
    return 1;
}

