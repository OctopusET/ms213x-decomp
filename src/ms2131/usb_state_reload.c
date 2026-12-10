/* MS2131 firmware, matching reconstruction: the USB state teardown and reload on the usb_start
 * path, and the five bit read of 0xE27C.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv,
 * work/analysis/88-the-partition-map.md, named there for the file the two came from,
 * unsorted/2770.c). Two functions, no common block segment:
 *
 *   0xECFE  usb_state_reload                20 bytes  reset USB state and reload dev_config
 *   0xEFB8  hdmi_rx_get_audio_fifo_status   12        AUD_FIFO_STS[4:0] (work/analysis/11-register-map.md,
 *                                                     references/vendor-src/macrosilicon-ms7200-sdk)
 *
 * WHY THESE TWO. Nothing ties them but the file they were matched in; the grouping is the
 * map's placeholder, kept. The file is named for the larger. hdmirx_audio_fifo_status_get
 * (0xF0F5), the one caller of hdmi_rx_get_audio_fifo_status, cannot join it: it needs
 * OPTIMIZE(7) and both rows here miss at 7.
 * MEASURED: c51partcheck admits each alone.
 *
 * RAM. dev_config, XDATA 0x118F, is one 27 byte object, ?C_INITSEG record 55, main.c's struct
 * dev_config (work/analysis/91-the-ram-map.md): dev_cfg_defaults fills it, and the USB modules
 * read its fields, the interface numbers at 0x1193 to 0x1196 (+4 to +7, set to 0, 1, 2 and 3),
 * 0x119C (+13), ep_pair at 0x11A0 (+17) and the idle timeout at 0x11A2 (+19, set to 100). It
 * is a USB global, extern, usb_globals.c's.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: on this file, OPTIMIZE(8) is a floor (at 7 each row is a byte longer); 9 and 10,
 * both memory models, SPEED or SIZE, and OMF2 build both the same. SMALL is chosen.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY: nowhere.
 */
#include "ms213x_regs.h"
#include "ms213x.h"
#include "usb.h"

#define AUD_FIFO_STS_MASK       0x1F    /* bits 4:0, as the SDK reads them */

extern void usb_state_reset(void);                      /* 0xE96F */
extern void dev_cfg_defaults(struct dev_cfg *c);        /* 0x97C8 */
extern void usb_ram_init(unsigned char ep_pair);        /* 0xE98D */

/* ---- 0xECFE. Called only from usb_start: reset the USB state, reload the defaults into
 * dev_config, and rerun the RAM initialisation for the endpoint pair. */
void usb_state_reload(void)
{
    usb_state_reset();
    dev_cfg_defaults(&dev_config);
    usb_ram_init(dev_config.ep_pair);
}

/* ---- 0xEFB8. AUD_FIFO_STS[4:0], the MS7200 SDK's ms7200drv_hdmi_rx_get_audio_fifo_status.
 * Only R7 survives the mask, which is why the return is a char. */
unsigned char hdmi_rx_get_audio_fifo_status(void)
{
    return read32(AUD_FIFO_STS) & AUD_FIFO_STS_MASK;
}
