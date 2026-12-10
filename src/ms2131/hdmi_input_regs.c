/* MS2131 firmware, matching reconstruction: four register writers of the HDMI input path.
 *
 * ONE VENDOR MODULE (round 113 partition, the placeholder "unsorted/2011.c"). Com-less.
 *
 *   0xDA39  stream_start        55  called by hdmi_rx_config (0x7A8C)
 *   0xEBB7  hd_tx_stop          23  called by input_state_task (0x1B22, 0x1BE3)
 *   0xF021  video_status_set    11  called by hdmi_input_start and video_restart
 *   0xE76C  regModifyDirect     34  called by serm_mode_select (0xEC5A, 0xEC66)
 *
 * The four share no hardware; the map groups them. stream_start's registers are unknown
 * beyond the 11-register-map.md rows its comment cites; stream_start is a chosen name.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, REGFILE hdmi_input_regs.reg.
 *   LARGE      0xE76C keeps addr in its XDATA parameter block across reg_read, which
 *              destroys DPTR. SMALL builds 26 bytes.
 *   REGFILE    one record, LX51's own $0E000880 _reg_read (R7, ACC, DPTR).
 *              Without it 0xE76C spills mask too and overruns to 45.
 *   9, OMF2    chosen; 8 gives the same bytes.
 *
 * RAM: DATA 0x40-0x42 (work/analysis/91). link_state is written by hdmi_input_start and
 * housekeeping_pass, which own other segments; this owner is CHOSEN. The pads are read by no
 * code in any image and sort after link_state. 0xEBB7's CLR 03H is serial_master_mode_apply's bit parameter (bit 0x03, the
 * bit overlay group, work/analysis/91).
 */
#include "ms213x.h"
#include "ms213x_regs.h"
#include <absacc.h>

#define MISC_CLK_VIDEO_AUDIO   0x05    /* HD_TX_MISC_CLK; bit order unknown */
#define HD_TX_RST_VIDEO_AUDIO  0x03    /* HD_TX_MISC_RST, set = released; bit order unknown */

unsigned char data link_state;     /* 0x40, LINK_WATCH and LINK_STALLED */
unsigned char data link_pad0;      /* 0x41 */
unsigned char data link_pad1;      /* 0x42 */

extern unsigned char reg_read(unsigned int addr);                   /* 0xF0C2 */
extern void xwrite(unsigned int addr, unsigned char value);         /* 0xF0C9 */
extern void serial_master_mode_apply(bit on);                       /* 0xEAA4 */

/* 0xDA39. The tail of the MS7200 SDK's _drv_hdmi_rx_audio_init, same values and order:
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

/* 0xEBB7. Undo the start of hdmi_mode_apply: drop the video and audio clocks
 * hd_tx_shell_init enables, hold the shell reset as hd_tx_shell_reset_enable(1) does, and
 * hold the serial master. input_state_task calls it when the TMDS clock is under
 * TMDS_CLK_MIN and on a mode restart. No SDK function does the three together. */
void hd_tx_stop(void)
{
    regClearBits(HD_TX_MISC_CLK, MISC_CLK_VIDEO_AUDIO);
    regClearBits(HD_TX_MISC_RST, HD_TX_RST_VIDEO_AUDIO);
    serial_master_mode_apply(0);
}

/* 0xF021. The 5 bit field of 0xF6EA, the video status register (access mask 0x1F). */
void video_status_set(unsigned char v)
{
    regModify(0xF6EA, 0x1F, v);
}

/* 0xE76C. The read modify write through the plain XDATA accessors, the counterpart of
 * regModify (0xE4B0). */
void regModifyDirect(unsigned int addr, unsigned char mask, unsigned char value)
{
    unsigned char v;

    v = reg_read(addr);
    v &= ~mask;
    v |= value & mask;
    xwrite(addr, v);
}
