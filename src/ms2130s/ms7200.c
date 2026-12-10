/* The MS7200 SDK file ms7200.c for MS2130S (b30s), bank 0 (work/link/b30s/groups.txt,
 * slots 16..27; ?C_INITSEG record 52 iec958_fs_code at X:0x1F86). High-level HDMI RX SDK
 * wrappers (references/vendor-src/macrosilicon-ms7200-sdk/); copied from src/ms2131s/ms7200.c
 * with b30s-live hdmirx_audio_fifo_status_get (new) and hdmirx_hpd_config (edited;
 * src/ms2130s/origin.tsv). */
#include <absacc.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"
#include "usb.h"

/* MEASURED ?C_INITSEG record 70 (0 based), 0x1EAE, the only bank 0 record before
 * hdmi_tx_ddc.c's; MS2131 iec958_fs_code.c's (0x1124), stored by hdmirx_audio_config
 * (B0:905C on). */
/* GUESS the owner: ms7200.c or ms7200_drv_hdmi_rx.c give an equal hex (step 5). */
unsigned char xdata iec958_fs_code = 0;

extern void hdmi_rx_controller_hdcp_init(unsigned char *ksv, unsigned char *keys);
void hdmi_rx_hdcp_encryption_enable(bit on);

/* The eight routines hdmirx_interrupt_get_and_clear picks from, two per group, the SDK's
 * ms7200_drv_hdmi_rx.c interrupt_get_status functions and their _ext forms. Each returns the
 * group's status register (PDEC_ISTS, MD_ISTS under MDT_VALID_ISTS, HDMI_ISTS, AFIFO_ISTS)
 * ANDed with the mask. The first of each pair, taken when clr is set, also writes a nonzero
 * result to the clear register 8 above. */
extern unsigned long hdmi_rx_pdec_interrupt_get_status(unsigned long mask);
extern unsigned long hdmi_rx_pdec_interrupt_get_status_ext(unsigned long mask);
extern unsigned int  hdmi_rx_get_mdt_interrupt_status_ext(unsigned int mask);
extern unsigned long audio_fifo_interrupt_get_status(unsigned long mask);
extern unsigned long audio_fifo_interrupt_get_status_ext(unsigned long mask);

extern void hdmi_rx_controller_pixel_clk_config(unsigned char color_depth);

#define AUD_FIFO_STS_MASK       0x1F    /* bits 4:0, as the SDK reads them */

unsigned char src_detect_bit(void);

extern void hdmi_rx_config(void);
extern void clock_rate_apply(unsigned long clk);

/* MEASURED S edit: the SDK's HDMI_RX_CTRL_AUD (see references/vendor-src/macrosilicon-ms7200-sdk/
 * ms7200_source_code/sdk_v1.1.2/inc/ms7200_typedef.h:425), a module video.h does not name. */
#define HDMI_RX_CTRL_AUD        0x00010UL

extern unsigned int hdmi_rx_get_tmds_clk(void);
extern bit hdmi_rx_get_input_timing(struct video_timing *p);
extern void hdmi_rx_controller_get_input_config(struct hdmi_info *info);

extern bit hdmi_rx_controller_hpd_get(void);
extern void hdmi_rx_controller_hpd_set(bit ready);
extern void hdmi_rx_edid_config(unsigned char *buf, unsigned char ext);

/* IEC 60958-3 channel status byte 3 sampling frequency codes (Linux sound/asoundef.h) */
#define IEC958_AES3_CON_FS_44100    0x00
#define IEC958_AES3_CON_FS_48000    0x02
#define IEC958_AES3_CON_FS_32000    0x03
#define IEC958_AES3_CON_FS_88200    0x08
#define IEC958_AES3_CON_FS_96000    0x0A
#define IEC958_AES3_CON_FS_176400   0x0C
#define IEC958_AES3_CON_FS_192000   0x0E

/* hdmirx_audio_config's bounds between neighbouring rates, in the measurement's 100 Hz units */
#define FS100_32K_44K1      376
#define FS100_44K1_48K      460
#define FS100_48K_88K2      622
#define FS100_88K2_96K      919
#define FS100_96K_176K4     1243
#define FS100_176K4_192K    1839

extern void hdmi_rx_audio_fifo_reset(bit hold);
extern unsigned int hdmi_rx_audio_config(unsigned int tmds_clk);

#define SRC_DETECT_5V       0x01    /* SRC_DETECT bit 0, 1 while a source is cabled */

/* Forward prototypes for address-order definitions */
void hdmirx_init(unsigned long clk);
void hdmirx_hdcp_init(unsigned char *ksv, unsigned char *key);
unsigned long hdmirx_interrupt_get_and_clear(unsigned char index, unsigned long flag, bit clr);
bit src_detected(void);
unsigned int hdmirx_input_clk_get(void);
bit hdmirx_input_timing_get(struct video_timing *p);
void hdmirx_input_infoframe_get(struct hdmi_info *info);
extern unsigned char hdmi_rx_get_audio_fifo_status(void);
unsigned char hdmirx_audio_fifo_status_get(void);
void hdmirx_hpd_config(bit b_config, unsigned char *edid);
void hdmirx_video_config(struct hdmi_info *info);
void link_reapply(struct hdmi_info *info);
unsigned long hdmirx_audio_config(bit clk_change, unsigned int tmds_clk);

/* MEASURED B0:8374, 36 B. MS2131 audio_clock.c:_hdmirx_init, edited: S then resets the audio
 * module, hdmi_rx_controller_reset(0x10) as a tail call (B0:838E); the copied text misses
 * there, item 20/21, its tail jump to clock_rate_apply. */
/* MS2131 0xE9C9, 29 bytes. The SDK's ms7200_hdmirx_init: hdmi_rx_controller_reset
 * (HDMI_RX_CTRL_MAIN), then the receiver init (hdmi_rx_config) and the PHY init
 * (clock_rate_apply), which here takes the reference clock. */
void hdmirx_init(unsigned long clk)
{
    hdmi_rx_controller_reset(1UL);
    hdmi_rx_config();
    clock_rate_apply(clk);
    hdmi_rx_controller_reset(HDMI_RX_CTRL_AUD);
}

/* MEASURED B0:AC94, 29 B. MS2131 rx_reg32_bits.c:_hdmirx_hdcp_init */
/* MS2131 0xE5C1. The SDK's ms7200_hdmirx_hdcp_init (ms7200.c): load the KSV and keys, then turn
 * encryption on. Reached from hdcp_keys_set (hdmi_input.c). */
void hdmirx_hdcp_init(unsigned char *ksv, unsigned char *key)
{
    hdmi_rx_controller_hdcp_init(ksv, key);
    hdmi_rx_hdcp_encryption_enable(1);
}

/* MEASURED B0:926F, 120 B. MS2131 audio_clock.c:_hdmirx_interrupt_get_and_clear */
/* MS2131 0xB58B, 112 bytes. The SDK's ms7200_hdmirx_interrupt_get_and_clear(e_int_index,
 * u32_int_flag, b_clr), less its 5 V case: index 0 PDEC, 1 MDT, 2 HDMI, 3 AUDFIFO. The long
 * argument does not fit beside the char one in registers, so C51 passes it in the parameter
 * block at 0x1AE2, which is what the 0xDD64 entry addresses. Case 1 takes only its low 16
 * bits, through the 0xDD6C entry. clr is a bit parameter, 0x20.3 in the image; see the
 * header. */
unsigned long hdmirx_interrupt_get_and_clear(unsigned char index, unsigned long flag, bit clr)
{
    unsigned long out;

    out = 0;
    switch (index) {
    case 0: out = clr ? hdmi_rx_pdec_interrupt_get_status(flag)
                      : hdmi_rx_pdec_interrupt_get_status_ext(flag);                break;
    case 1: out = clr ? hdmi_rx_get_mdt_interrupt_status((unsigned int)flag)
                      : hdmi_rx_get_mdt_interrupt_status_ext((unsigned int)flag);   break;
    case 2: out = clr ? hdmi_rx_hdmi_interrupt_get_status(flag)
                      : hdmi_rx_hdmi_interrupt_get_status_ext(flag);                break;
    case 3: out = clr ? audio_fifo_interrupt_get_status(flag)
                      : audio_fifo_interrupt_get_status_ext(flag);                  break;
    }
    return out;
}

/* MEASURED B0:9752, 6 B, slot 19. MS2131 gadget_stop_src_detect.c:src_detected */
/* MS2131 0xF0BB. 1 while an HDMI source is cabled to the RX port. */
bit src_detected(void)
{
    return src_detect_bit();
}

/* MEASURED B0:8C5A, 2 B, slot 20. MS2131 rx_status_sample.c:hdmirx_input_clk_get */
/* MS2131 0xF0ED. The MS7200 SDK's ms7200_hdmirx_input_clk_get (ms7200.c): the TMDS clock in 10 kHz
 * units, from hdmi_rx_get_tmds_clk. LX51 leaves its tail jump, SJMP B0:8C19. */
unsigned int hdmirx_input_clk_get(void)
{
    return hdmi_rx_get_tmds_clk();
}

/* MEASURED B0:8B00, 2 B, slot 21. MS2131 get_min_route.c:_hdmirx_input_timing_get */
/* MS2131 0xF0F1. The MS7200 SDK's ms7200_hdmirx_input_timing_get, one call to
 * hdmi_rx_get_input_timing; LX51 leaves its tail jump, AJMP B0:88C7. */
bit hdmirx_input_timing_get(struct video_timing *p)
{
    return hdmi_rx_get_input_timing(p);
}

/* MEASURED B0:9BAB, 3 B, slot 22. MS2131 hdmirx_input_infoframe_get.c:_hdmirx_input_infoframe_get */
/* MS2131 0xF10E. The SDK's ms7200_hdmirx_input_infoframe_get (ms7200.c), one call: fills the
 * HDMI_CONFIG_T record from the received InfoFrames; LJMP B0:86A8. */
void hdmirx_input_infoframe_get(struct hdmi_info *info)
{
    hdmi_rx_controller_get_input_config(info);
}

/* MEASURED B0:99FB, 2 B, slot 23. New wrapper in b30s: MS7200 SDK
 * ms7200_hdmirx_audio_fifo_status_get returning AUD_FIFO_STS[4:0] (polled by
 * input_state_task for AFIF_THS_PASS_STS plus underflow/overflow). LX51 shortens the tail
 * jump to AJMP B0:9957 (hdmi_rx_get_audio_fifo_status). */
unsigned char hdmirx_audio_fifo_status_get(void)
{
    return hdmi_rx_get_audio_fifo_status();
}

/* MEASURED B0:971B, 55 B, slot 24. Edited for b30s: MS7200 SDK ms7200_hdmirx_hpd_config.
 * When edid is non-NULL, drops HPD and writes block 0 plus edid[0x7E] extension blocks into
 * EDID_RAM; when b_config differs from the current HPD state (hdmi_rx_controller_hpd_get),
 * delays ~200 ms before asserting HPD so the source observes a clean hotplug pulse. Called
 * by hpd_poll (B1:A799) with edid == NULL on 5V presence changes. */
void hdmirx_hpd_config(bit b_config, unsigned char *edid)
{
    if (edid != (void *)0) {
        hdmi_rx_controller_hpd_set(0);
        hdmi_rx_edid_config(edid, edid[0x7E]);  /* byte 0x7E: EDID extension block count */
    }
    if (b_config != hdmi_rx_controller_hpd_get()) {
        if (b_config)
            spin2(200);                         /* HPD low pulse hold before re-assertion */
        hdmi_rx_controller_hpd_set(b_config);
    }
}

/* MEASURED B0:97EE, 8 B. MS2131 rx_reg32_bits.c:src_detect_bit */
/* MS2131 0xF08D. The source detect bit, for src_detected (0xF0BB). The MS7200 SDK's
 * ms7200drv_hdmi_rx_5v_det reads its own REG_MISC_5V_DET the same way. */
unsigned char src_detect_bit(void)
{
    return XBYTE[SRC_DETECT] & SRC_DETECT_5V;
}

/* MEASURED B0:9FC6, 32 B. MS2131 audio_clock.c:_hdmirx_video_config */
/* MS2131 0xD7BF, 60 bytes. The SDK's ms7200_hdmirx_video_config up to its video FIFO reset: the
 * pixel clock for the colour depth, the mute colour for the colour space, then CEAVID_CONFIG
 * bit 31 held set for 100 delay units, the SDK's Delay_us(100). The record is a GENERIC
 * pointer, not an XDATA one: the two fields are read through ?C?CLDOPTR and the pointer is
 * reloaded from its home at 0x1AE1 each time. */
void hdmirx_video_config(struct hdmi_info *info)
{
    hdmi_rx_controller_pixel_clk_config(info->color_depth);
    hdmi_rx_set_avmute_black_color(info->color_space);
    hdmi_rx_video_fifo_reset(1);
    delay_units(100);               /* the SDK's Delay_us(100) */
    hdmi_rx_video_fifo_reset(0);
}

/* MEASURED B0:A7E1, 21 B. MS2131 spi_xfer_hid_idle.c:hdmi_rx_hdcp_encryption_enable */
/* MS2131 0xECAA. HDCP_CTRL bit 0, HDCP_ENC_EN (rk628; aml ENCRIPTION_ENABLE), follows the flag
 * (ann_boot.md 6.9, dump E0C0 = 01): the MS7200 SDK's
 * ms7200drv_hdmi_rx_controller_hdcp_encryption_enable. */
void hdmi_rx_hdcp_encryption_enable(bit on)
{
    reg_modify_bool32(HDCP_CTRL, 1, on);
}

/* MEASURED B0:ACB1, 11 B. MS2131 usb_isr.c:_link_reapply */
/* MS2131 0xEB29. The MS7200 SDK's ms7200_hdmirx_video_config from the AVMUTE colour to the FIFO
 * reset. */
void link_reapply(struct hdmi_info *info)
{
    hdmi_rx_set_avmute_black_color(info->color_space);
    hdmi_rx_video_fifo_reset(1);
    delay_units(100);                   /* the SDK's Delay_us(100) */
    hdmi_rx_video_fifo_reset(0);
}

/* MEASURED B0:9020, 211 B. MS2131 audio_clock.c:hdmirx_audio_config, edited: S's is the
 * MS2131_LIB2027 side (see src/ms2131/audio_clock.c:121-149), the measured rate returned in
 * 100 Hz units, not snapped; the ms2131 side misses at its first snap, item 45/226 at B0:905C. */
/* MS2131 0x8737, 230 bytes. The SDK's ms7200_hdmirx_audio_config(b_clk_change, u16_tmds_clk):
 * the audio FIFO held in reset around the rate measurement, which runs only when clk_change is
 * set, then the IEC 60958 rate code for the measured rate. Each threshold falls between two
 * neighbouring rates divided by 100. */
unsigned long hdmirx_audio_config(bit clk_change, unsigned int tmds_clk)
{
    unsigned long fs;

    fs = 0;
    hdmi_rx_audio_fifo_reset(1);
    if (clk_change)
        fs = hdmi_rx_audio_config(tmds_clk);
    spin2(1);                       /* the SDK's Delay_ms(1) */
    hdmi_rx_audio_fifo_reset(0);

    if (fs < FS100_32K_44K1)
        iec958_fs_code = IEC958_AES3_CON_FS_32000;
    else if (fs < FS100_44K1_48K)
        iec958_fs_code = IEC958_AES3_CON_FS_44100;
    else if (fs < FS100_48K_88K2)
        iec958_fs_code = IEC958_AES3_CON_FS_48000;
    else if (fs < FS100_88K2_96K)
        iec958_fs_code = IEC958_AES3_CON_FS_88200;
    else if (fs < FS100_96K_176K4)
        iec958_fs_code = IEC958_AES3_CON_FS_96000;
    else if (fs < FS100_176K4_192K)
        iec958_fs_code = IEC958_AES3_CON_FS_176400;
    else
        iec958_fs_code = IEC958_AES3_CON_FS_192000;
    return fs;
}
