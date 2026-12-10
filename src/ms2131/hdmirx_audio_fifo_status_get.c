/* MS2131 firmware, matching reconstruction: the audio FIFO status, the MS7200 SDK's
 * ms7200_hdmirx_audio_fifo_status_get.
 *
 * A MODULE OF ONE, split out of the round 108 partition's unsorted/4971.c module
 * (frame_rate_mode.c) in round 117:
 *
 *   0xF0F5  hdmirx_audio_fifo_status_get   4 bytes
 *
 * One call to hdmi_rx_get_audio_fifo_status (0xEFB8), AUD_FIFO_STS [4:0], whose value
 * input_state_task widens into vid_status (CLR A / MOV R4,A / MOV R5,A / MOV R6,A after the
 * LCALL at 0x1ED0) and tests for the SDK's AFIF_THS_PASS_STS (0x04) with AFIF_UNDERFL_STS or
 * AFIF_OVERFL_STS (0x18), as the SDK's sample ms7200_to_ms7210.c does.
 *
 * WHY SPLIT. The image is LCALL 0xEFB8 / RET.
 * MEASURED: C51 builds LCALL / RET only at OPTIMIZE(7) or below; at 8 the call becomes LJMP
 * under V9.56, V9.59, V9.60a and V9.60.7.0 alike, and no spelling tried gives LCALL / RET at
 * 8 (a discarded or cast result, a return of it, a bit or long callee, reentrant; a volatile
 * local keeps the call but adds a store). The rest of the map's module misses at 7. One file
 * cannot hold both at one directive set, so this is its own; c51partcheck gives the same lines
 * with it apart, and it cannot join the module of hdmi_rx_get_audio_fifo_status either
 * (usb_state_reload.c), which misses at 7. The same LCALL / RET shape at OPTIMIZE(7) is the
 * odd row out of rx_status_sample.c (0xF095, 0xF0ED), get_min_route.c (0xF0F1) and
 * rx_mode_search.c (0xEF6C) as well; why the vendor's build left these calls unfolded is not
 * established.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(7,SPEED), no REGFILE.
 * MEASURED: 7 is a ceiling; OPTIMIZE 0 to 7 all build the four bytes, and 7 is chosen as the
 * highest. The memory model, SPEED or SIZE and OMF2 are decoration.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY: nowhere.
 */

extern unsigned char hdmi_rx_get_audio_fifo_status(void); /* 0xEFB8 */

/* 0xF0F5. AUD_FIFO_STS [4:0], through the driver layer's getter. */
unsigned char hdmirx_audio_fifo_status_get(void)
{
    return hdmi_rx_get_audio_fifo_status();
}
