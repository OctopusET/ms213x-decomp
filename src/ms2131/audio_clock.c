/* MS2131 firmware, matching reconstruction: the MS7200 SDK's receiver interface functions.
 *
 * ONE VENDOR MODULE (round 108 partition M_DD4D, work/analysis/88). Its four functions are
 * the MS7200 SDK's ms7200.c (sdk_v1.1.2), each named for the SDK function without ms7200_:
 * the audio setup with the sample rate snapped to an IEC 60958 rate, the interrupt status
 * read of one of four groups, the receiver init, and the video setup from the input config
 * record. Four functions, a fifth the vendor's linker removed, and the common block segment
 * C51 lifts out of them:
 *
 *   0x8737  hdmirx_audio_config              230 bytes
 *   0xB58B  hdmirx_interrupt_get_and_clear   112 bytes
 *   0xE9C9  hdmirx_init                       29 bytes
 *   0xD7BF  hdmirx_video_config               60 bytes
 *   0xDD4D  Com0023, 49 bytes, eight labels on seven entries, each at its image offset:
 *
 *     +00 0xDD4D  L?0036  CLR A / MOV R6,#1: byte 1 of the thresholds 376 and 460, falls on
 *     +03 0xDD50  L?0037  R5 = R4 = A, the long fs at 0x1AE3 into R0-R3, CLR C,
 *                         LJMP ?C?ULCMP. The six ladder compares of hdmirx_audio_config.
 *     +17 0xDD64  L?0038  MOV DPTR,#0x1AE2, hdmirx_interrupt_get_and_clear's long argument,
 *                 L?0039  falls on (the same offset; C51 gives the run two labels)
 *     +1A 0xDD67  L?0040  load a long from DPTR into R4-R7 and RET. One site in each of
 *                         hdmirx_audio_config, hdmirx_interrupt_get_and_clear, hdmirx_init.
 *     +1F 0xDD6C  L?0041  the same load entered past the high half: R6:R7 only
 *     +26 0xDD73  L?0042  MOV DPTR,#0000, the head the removed function left, falls on
 *     +29 0xDD76  L?0043  load a generic pointer into R3, R2 and A. hdmirx_video_config's
 *                         two sites add the MOV R1,A themselves.
 *
 * Compiled together these produce the whole 49 byte segment at 0xDD4D, deficit 0, and every
 * row matches. The row at 0xDD4D is named Com0023 so that it compares the whole segment.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, for every row.
 * MEASURED:
 *
 *   LARGE        parameters and locals live in XDATA (0x1AE3, 0x1AE2, 0x1AE1, 0x1AA9), which
 *                is what every entry of the segment loads. SMALL and COMPACT miss all rows.
 *   OPTIMIZE(9)  the level that cuts the segment. At 8 nothing is lifted and
 *                hdmirx_audio_config is 348 bytes. 10 builds the same bytes.
 *   SPEED        under SIZE 0xDD50 calls ?C?LLDXDATA and is 12 bytes; the image has the
 *                inline 20 byte load.
 *   OMF2         without it the second and third ladder exits of hdmirx_audio_config come
 *                out LJMP where the image has SJMP, and the function is 232 bytes. This is
 *                the difference rounds 64 to 81 called a compiler pass order.
 *   C51VER(956)  not needed: V9.56 builds the same bytes at these directives.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY.
 *
 *   removed_by_linker is REMOVED BY THE LINKER, see its note. Without it
 *       hdmirx_video_config is 52 bytes, because C51 then lifts the eleven byte run
 *       MOV DPTR,#info / load / MOV R1,A.
 *   removed_by_linker comes BEFORE hdmirx_video_config. Only one of the two heads can take
 *       the fall through slot in front of the 0xDD76 load, and source order decides which
 *       (work/analysis/39). After hdmirx_video_config, hdmirx_video_config is 54 bytes.
 *   Bit 0x20.3 is hdmirx_interrupt_get_and_clear's third parameter, clr. C51 passes a bit
 *       parameter in a bit; the image's is 0x20.3, set just before each call (SETB 03 at
 *       0x1BFD and 0x2003, in hdmi_input.c's input_state_task). hdmirx_audio_config's first
 *       parameter is the same bit, and C51 passes the parameters after a bit parameter in
 *       memory, so its int, the TMDS clock, is 0x1AE1, which its callers store just before
 *       the call.
 */
#include "ms213x.h"
#include "video.h"

/* ?XD?AUDIO_CLOCK, 0x111D-0x1122. No code in the image names it; hdmirx_reserved0-2 only
 * hold those bytes, split where the ?C_INITSEG records fall. The records zero 0x1122 and
 * 0x1121 in that order, which is the definition order. C51 places a module's variables by
 * name sum mod 127 (work/analysis/91): 8 to 10. lib keeps the six bytes together at 0x1C3D
 * and 0x1123-0x1124 apart: iec958_fs_code.c holds those. */
unsigned char xdata hdmirx_reserved2 = 0;                       /* 0x1122 */
unsigned char xdata hdmirx_reserved1 = 0;                       /* 0x1121 */
unsigned char xdata hdmirx_reserved0[4];                        /* 0x111D */

/* IEC 60958 channel status, byte 3: the sampling frequency code in bits 24..27. M_2F65
 * (hdmi_input.c) reads it. */
extern unsigned char xdata iec958_fs_code;                      /* 0x1124 */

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

extern void hdmi_rx_audio_fifo_reset(bit hold);                 /* 0xE59C */
extern unsigned int hdmi_rx_audio_config(unsigned int tmds_clk); /* 0x7749 */

/* The eight routines hdmirx_interrupt_get_and_clear picks from, two per group, the SDK's
 * ms7200_drv_hdmi_rx.c interrupt_get_status functions and their _ext forms. Each returns the
 * group's status register (PDEC_ISTS, MD_ISTS under MDT_VALID_ISTS, HDMI_ISTS, AFIFO_ISTS)
 * ANDed with the mask. The first of each pair, taken when clr is set, also writes a nonzero
 * result to the clear register 8 above. */
extern unsigned long hdmi_rx_pdec_interrupt_get_status(unsigned long mask);     /* 0xDADD */
extern unsigned long hdmi_rx_pdec_interrupt_get_status_ext(unsigned long mask); /* 0xEA53 */
extern unsigned int  hdmi_rx_get_mdt_interrupt_status_ext(unsigned int mask);   /* 0xE876 */
extern unsigned long audio_fifo_interrupt_get_status(unsigned long mask);       /* 0xD783 */
extern unsigned long audio_fifo_interrupt_get_status_ext(unsigned long mask);   /* 0xEA89 */

extern void hdmi_rx_config(void);                               /* 0x7A8C */
extern void clock_rate_apply(unsigned long clk);                /* 0x942C */

extern void hdmi_rx_controller_pixel_clk_config(unsigned char color_depth); /* 0xBA3B */

/* 0x8737, 230 bytes. The SDK's ms7200_hdmirx_audio_config(b_clk_change, u16_tmds_clk): the
 * audio FIFO held in reset around the rate measurement, which runs only when clk_change is
 * set, then the rate snapped to a standard one. The SDK's VIN_FALSE build passes its rate to
 * _hdmi_rx_audio_fs_type_get, which no SDK copy on hand defines. It returns hertz where the
 * SDK returns the measured 100 Hz units.
 *
 * Each threshold falls between its two neighbouring rates divided by 100, so the compared
 * value reads as the rate in units of 100 Hz. 376, 460, 919 and 1839 sit just below the
 * midpoints (380.5, 460.5, 921, 1842); 622 and 1243, which separate rates an octave apart,
 * sit near 1.3 times the lower rate. Why they sit where they do is not established. */
#ifdef MS2131_LIB2027
/* lib: returns the measured rate in 100 Hz units, not the snapped rate in hertz */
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
#else
/* Non-lib build: snaps the rate to the standard Hz value before returning it. */
unsigned long hdmirx_audio_config(bit clk_change, unsigned int tmds_clk)
{
    unsigned long fs;

    fs = 0;
    hdmi_rx_audio_fifo_reset(1);
    if (clk_change)
        fs = hdmi_rx_audio_config(tmds_clk);
    spin2(1);                       /* the SDK's Delay_ms(1) */
    hdmi_rx_audio_fifo_reset(0);

    if (fs < FS100_32K_44K1) {
        fs = 32000;
        iec958_fs_code = IEC958_AES3_CON_FS_32000;
    } else if (fs < FS100_44K1_48K) {
        fs = 44100;
        iec958_fs_code = IEC958_AES3_CON_FS_44100;
    } else if (fs < FS100_48K_88K2) {
        fs = 48000;
        iec958_fs_code = IEC958_AES3_CON_FS_48000;
    } else if (fs < FS100_88K2_96K) {
        fs = 88200;
        iec958_fs_code = IEC958_AES3_CON_FS_88200;
    } else if (fs < FS100_96K_176K4) {
        fs = 96000;
        iec958_fs_code = IEC958_AES3_CON_FS_96000;
    } else if (fs < FS100_176K4_192K) {
        fs = 176400;
        iec958_fs_code = IEC958_AES3_CON_FS_176400;
    } else {
        fs = 192000;
        iec958_fs_code = IEC958_AES3_CON_FS_192000;
    }
    return fs;
}
#endif

/* 0xB58B, 112 bytes. The SDK's ms7200_hdmirx_interrupt_get_and_clear(e_int_index,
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

/* 0xE9C9, 29 bytes. The SDK's ms7200_hdmirx_init: hdmi_rx_controller_reset
 * (HDMI_RX_CTRL_MAIN), then the receiver init (hdmi_rx_config) and the PHY init
 * (clock_rate_apply), which here takes the reference clock. The argument is spilled on entry
 * and reloaded through the 0xDD67 entry for the tail call, which is what C51 does with a
 * long that has to survive a call in the LARGE model. 0x942C writes (clk / 10000 * 100 /
 * 10000) << 16 | (clk / 10000 * 110 / 10000) to 0xE2E0. */
void hdmirx_init(unsigned long clk)
{
    hdmi_rx_controller_reset(1UL);
    hdmi_rx_config();
    clock_rate_apply(clk);
}

/* REMOVED BY THE LINKER: it left the head 0xDD73, MOV DPTR,#0000 falling into the 0xDD76
 * load, in this module's segment with no caller anywhere in the image. LX51 REMOVEUNUSED
 * deleted the unreferenced function and its XDATA parameter but kept the segment, so the
 * operand that named the parameter resolved to 0.
 * MEASURED: this file linked with stubs and a main that calls only the four rows, through
 * work/plan/r107/toys/build.sh (LX51 NOAJMP REMOVEUNUSED), marks the function's ?PR? and ?XD?
 * segments *DEL*, keeps the 49 byte ?PR?AUDIO_CLOCK, and L?0042 comes out 90 00 00.
 *
 * INFERRED: from that head, and nothing more, the function took a generic pointer, homed it
 * in XDATA and reloaded it at two or more sites, and at least one site used it as a value
 * (p + n, which puts ADD A,#n after the load) rather than through it (MOV R1,A). What it did
 * with the pointer, its name and its callee are not known. The callee here is a kept function
 * of the same signature, chosen only so nothing outside the image is needed; the segment it
 * would change is deleted. */
extern void pdec_get_audio_sample_packet(unsigned char *packet);    /* 0xD617 */

/* The removed function: only its 0xDD73 head is evidence, the body is a stand-in. */
void removed_by_linker(unsigned char *p)
{
    pdec_get_audio_sample_packet(p + 1);
    pdec_get_audio_sample_packet(p + 2);
}

/* 0xD7BF, 60 bytes. The SDK's ms7200_hdmirx_video_config up to its video FIFO reset: the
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
