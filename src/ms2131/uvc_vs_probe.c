/* MS2131 firmware, matching reconstruction: the UVC VideoStreaming PROBE/COMMIT handlers.
 *
 * ONE VENDOR MODULE (round 108 partition M_D691, work/analysis/88). The endpoint 0 handlers
 * of VS_PROBE_CONTROL and VS_COMMIT_CONTROL, where the device tells the host which frame size
 * and payload size it will stream (Linux's gadget side: uvc_function_setup and the probe /
 * commit handling in uvc_v4l2.c), and the common block segment C51 lifts out of them:
 *
 *   0x7186  uvc_vs_probe_reply   301 bytes   GET_CUR, GET_MIN, GET_MAX
 *   0xABEF  uvc_vs_probe_set     132 bytes   SET_CUR
 *   0xE296  uvc_vs_get            42 bytes   GET_DEF, the static reply out of code space
 *   0xD691  Com, 61 bytes, every entry at its own offset, no stand-in:
 *     0xD691  17 B  L?0039  read dwc->speed through the generic pointer, LJMP ?C?CLDOPTR.
 *                           Four sites: 0x71A0, 0x71D9, 0xAC60, 0xE2A4.
 *     0xD6A2  16 B  L?0041  finish the code DPTR, load one table word into R6:R7, then
 *                           rebuild the 4 * bFrameIndex subscript. Four sites, all in 0x7186.
 *     0xD6B2  17 B  L?0043  load the four bytes at 0x1A71 as a long, LJMP ?C?ULSHR.
 *                           Two sites: 0x7238, 0x7242.
 *     0xD6C3  11 B  L?0044  the argument pair (26, ep0_payload) shared by the reply and the
 *                           receive. Two sites: 0x72AA, 0xAC04.
 *   The Com rows are addressed by label, and a code edit renumbers the labels.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(9,SPEED) OMF2, no REGFILE, for every row.
 * MEASURED: each directive is load bearing across all seven rows:
 *   OMF2        without it 0x7186 is 302 bytes against 301: OMF51 leaves the jump at offset
 *               0x39 to the linker and reserves three bytes; OMF2 takes the SJMP.
 *   OPTIMIZE(9) at 8 C51 cuts no Com segment (work/analysis/57); 10 and 11 build the same.
 *   SPEED       SIZE cuts a 49 byte segment and five rows miss.
 *   SMALL       LARGE puts the two loop counters in XDATA: 0x7186 308, 0xABEF 142.
 *
 * vs_probe (0x131A) is the probe/commit control the device holds, UVC 1.0's 26 bytes (the
 * VC headers give bcdUVC 0x0100); ep0_payload (0x12F4) is the endpoint 0 data stage. Which
 * frame table and which defaults the device uses is decided by the link speed, dwc->speed,
 * not by anything the host asked for.
 *
 * RAM. None of its own but locals: the USB globals are usb_globals.c's. 0x1A71 is one cell of
 * the XDATA overlay group, a local of the reply (the frame size) and of the set (the
 * requested format and frame).
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, both marked at their sites:
 *   frame_sizes is extern with no first bound, so that C51 scales the subscript in sixteen
 *       bits as the firmware does.
 *   The two loop counters take their own address, so that C51 keeps them in DATA where the
 *       firmware has them.
 */
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

extern void fps_apply(void);                                    /* 0xC982 */
extern void usb_stream_packet_size_update(void);                /* 0xD959 */

/* Frame sizes by bFrameIndex, from 1: four tables of the eleven {width, height} frames the
 * descriptors offer, by bFormatIndex == 1 and by link speed, at 0x0130, 0x015C, 0x0188 and
 * 0x01B4 in the image. hdmi_input.c and mjpeg_encoder.c read the same tables. */
#define FRAMES_FMTX_A 0         /* bFormatIndex != 1, SuperSpeed */
#define FRAMES_FMT1_A 1         /* bFormatIndex == 1, SuperSpeed */
#define FRAMES_FMTX_B 2         /* bFormatIndex != 1, high speed */
#define FRAMES_FMT1_B 3         /* bFormatIndex == 1, high speed */

/* dwMaxVideoFrameSize is width * height * 2 for every format: a 16 bit per pixel frame, the
 * uncompressed bound, also for MJPEG */
#define BYTES_PER_PIXEL 2

/* ------------------------------------------------------------------ 0x7186, 301 bytes
 * GET_CUR, GET_MIN and GET_MAX, reached by LJMP from the routers at 0xE923, 0xE942 and
 * 0xE961, which is why bRequest is re-read here to tell GET_MIN apart. Fills in the two
 * computed fields of the probe control, copies it to the data stage and sends it.
 *
 * The firmware's two loop counters, this one and 0xABEF's, are both at DATA 0x38, the
 * linker overlaying two ordinary locals. C51 gives such a local a register, and then 0x7186
 * builds to 281 bytes and 0xABEF to 112; (void)&i keeps it in memory, in the DATA overlay. */
void uvc_vs_probe_reply(void)
{
    unsigned char data i;
    unsigned long xdata frame_size;

    switch (setup.wValue.w >> 8) {
    case UVC_VS_PROBE_CONTROL:
    case UVC_VS_COMMIT_CONTROL:
        if (cur_format == 1) {
            if (dwc->speed == USB_SPEED_SUPER)
                frame_size = (unsigned long)frame_sizes[FRAMES_FMT1_A][cur_frame - 1].height
                           * frame_sizes[FRAMES_FMT1_A][cur_frame - 1].width * BYTES_PER_PIXEL;
            else
                frame_size = (unsigned long)frame_sizes[FRAMES_FMT1_B][cur_frame - 1].height
                           * frame_sizes[FRAMES_FMT1_B][cur_frame - 1].width * BYTES_PER_PIXEL;
        } else {
            if (dwc->speed == USB_SPEED_SUPER)
                frame_size = (unsigned long)frame_sizes[FRAMES_FMTX_A][cur_frame - 1].height
                           * frame_sizes[FRAMES_FMTX_A][cur_frame - 1].width * BYTES_PER_PIXEL;
            else
                frame_size = (unsigned long)frame_sizes[FRAMES_FMTX_B][cur_frame - 1].height
                           * frame_sizes[FRAMES_FMTX_B][cur_frame - 1].width * BYTES_PER_PIXEL;
        }
        vs_probe[PROBE_MAX_VIDEO_FRAME_SIZE]     = frame_size;
        vs_probe[PROBE_MAX_VIDEO_FRAME_SIZE + 1] = frame_size >> 8;
        vs_probe[PROBE_MAX_VIDEO_FRAME_SIZE + 2] = frame_size >> 16;
        vs_probe[PROBE_MAX_VIDEO_FRAME_SIZE + 3] = frame_size >> 24;
        if (dev_config.stream_gate == 0) {
            /* bulk: iso_packets * iso_mult KiB, the low half of the field */
            vs_probe[PROBE_MAX_PAYLOAD_SIZE]     = 0;
            vs_probe[PROBE_MAX_PAYLOAD_SIZE + 1] = dev_config.iso_packets * iso_mult * 4;
        }
        (void)&i;
        for (i = 0; i < UVC_PROBE_LEN; i++)
            ep0_payload[i] = vs_probe[i];
        if (setup.bRequest == UAC_GET_MIN)
            ep0_payload[PROBE_COMP_QUALITY] = 0;    /* low byte only */
        portb_write_block(UVC_PROBE_LEN, ep0_payload);
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* ------------------------------------------------------------------ 0xABEF, 132 bytes
 * SET_CUR, from class_set_cur_route (0xE904). Takes the control off the data stage, keeps
 * its head (format, frame, interval), raises vs_dirty when the host moved the format or the
 * frame, and on a high speed isochronous link recomputes the payload size. The second dwc
 * read reuses the R1:R2:R3 the first left, so it is three bytes of MOV DPTR and a call:
 * the proof that 0xD691 is a lifted run and not a called helper, since no C51 analysis
 * knows what a callee leaves in registers. */
void uvc_vs_probe_set(void)
{
    unsigned char data i;
    unsigned char xdata format, frame;     /* what the host asks for */

    /* Two chars zeroed one by one: as a union with an int, or zeroed in one chained
     * store, 0xABEF misses. */
    format = 0;
    frame = 0;
    switch (setup.wValue.w >> 8) {
    case UVC_VS_PROBE_CONTROL:
    case UVC_VS_COMMIT_CONTROL:
        portb_read_block_fb(UVC_PROBE_LEN, ep0_payload);
        (void)&i;
        for (i = 0; i < PROBE_HEAD_LEN; i++)
            vs_probe[i] = ep0_payload[i];
        format = ep0_payload[PROBE_FORMAT_INDEX];
        frame = ep0_payload[PROBE_FRAME_INDEX];
        fps_apply();
        if (format != cur_format || frame != cur_frame)
            vs_dirty = 1;
        cur_format = format;
        cur_frame  = frame;
        if (dev_config.stream_gate && dwc->speed == USB_SPEED_HIGH
            && dwc->eps[EP_VIDEO_IN].type == USB_ENDPOINT_XFER_ISOC)
            usb_stream_packet_size_update();
    }
}

/* ------------------------------------------------------------------- 0xE296, 42 bytes
 * GET_DEF, from class_get_def_route: the SuperSpeed or the high speed defaults, probe and
 * commit alike, straight out of code space, by link speed.
 *
 * The switch selector is setup.wValue.w >> 8, not a char widened to int: the prologue
 * MOV A,dir / MOV R7,A / CLR A / JNZ is the low byte of the shift taken from the high byte
 * of the field, and the CLR A is the new high byte. */
void uvc_vs_get(void)
{
    switch (setup.wValue.w >> 8) {
    case UVC_VS_PROBE_CONTROL:
    case UVC_VS_COMMIT_CONTROL:
        if (dwc->speed == USB_SPEED_SUPER)
            portb_write_block(UVC_PROBE_LEN, vs_probe_superspeed);
        else
            portb_write_block(UVC_PROBE_LEN, vs_probe_highspeed);
        break;
    default:
        ep0_stall = 1;
        break;
    }
}
