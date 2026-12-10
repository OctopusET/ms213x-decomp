/* MS2131 firmware, matching reconstruction: the HDMI RX equaliser preset search, and the
 * received audio InfoFrame's speaker allocation.
 *
 * ONE VENDOR MODULE (round 108 partition, unsorted/9a8c.c, work/analysis/88), one module by
 * the map only:
 *
 *   0x9A8C  mode_search                        175 bytes
 *   0xEF6C  pdec_get_audio_speaker_locations    13 bytes
 *
 * RAM. mode_search's frame is in the XDATA overlay group (work/analysis/91, X34): start and
 * rate at 0x1AE4..0x1AE6, idx, mode, swap and retried at 0x1AE7..0x1AEA; swap_en is bit 0x03
 * (B00). Both callers write bit 0x03 and copy rate to 0x1AE5 before the call.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(7,SPEED), no REGFILE.
 *   LARGE  the parameters and locals are in XDATA, where the image keeps them; SMALL
 *          builds mode_search in 128 bytes.
 *   7      pdec_get_audio_speaker_locations at 8 or 9 is 12 bytes; mode_search is 175 at 7
 *          and 8, 178 at 6. SIZE builds the same.
 *
 * WRITTEN UNNATURALLY: the bit parameter comes between start and rate. A bit takes no
 * register, so rate goes to the parameter block at +1, where the callers write it; as
 * (start, rate, swap_en) rate arrives in R4:R5 and the function is 181 bytes.
 */
#include "ms213x_regs.h"
#include "ms213x.h"
#include "video.h"

extern void phy_eq_preset_apply(unsigned char sel, unsigned int val);     /* 0x965E */
extern unsigned char clock_settle_wait(unsigned char tries);             /* 0xD39C */

#define SETTLE_TRIES    6

/* ---- 0x9A8C. Tries the three equaliser presets in turn from start and returns the first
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

/* ---- 0xEF6C. The MS7200 SDK's _drv_pdec_get_audio_speaker_locations: the audio InfoFrame's
 * CA byte, PDEC_AIF_PB0[31:24]. Its caller, hdmi_rx_controller_get_input_config (0x62D2). */
unsigned char pdec_get_audio_speaker_locations(void)
{
    return read32(PDEC_AIF_PB0) >> 24;
}
