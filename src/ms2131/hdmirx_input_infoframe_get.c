/* MS2131 firmware, matching reconstruction: a thunk to hdmi_rx_controller_get_input_config.
 *
 * ONE VENDOR MODULE (round 113 partition, work/analysis/88-the-partition-map.md,
 * "audio_info_fill_thunk.c"). Com-less, one row. Hardware/SDK refs: MS7200 SDK
 * ms7200_hdmirx_input_infoframe_get and work/analysis/90-the-colour-path-between-two-builds.md:
 *
 *   0xF10E  hdmirx_input_infoframe_get   3  LJMP 0x6153
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, chosen, the set of the built
 * modules. SMALL and LARGE, level 8 and 9, V9.56 and V9.60.7.0 give these bytes.
 */

struct hdmi_info;
extern void hdmi_rx_controller_get_input_config(struct hdmi_info *info);     /* 0x6153 */

/* 0xF10E. The SDK's ms7200_hdmirx_input_infoframe_get (ms7200.c), one call: fills the
 * HDMI_CONFIG_T record from the received InfoFrames, for input_state_task. */
void hdmirx_input_infoframe_get(struct hdmi_info *info)
{
    hdmi_rx_controller_get_input_config(info);
}
