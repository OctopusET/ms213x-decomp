/* GUESS: the MS2130S object uvc_vs_probe.c, common (work/link/b30s/groups.txt). Members in
 * definition order (work/link/b30s/members.tsv), carried from src/ms2131s/uvc_vs_probe.c
 * (all 9 functions same in src/ms2130s/origin.tsv): UVC VideoStreaming PROBE/COMMIT
 * GET/SET handlers, dwFrameInterval fps decoder, class SET_CUR router, and HID GET_IDLE.
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"
#include "ms213x_regs.h"

extern void uvc_pu_set_cur(void);
void uvc_vs_probe_set(void);
extern void uac_set_cur(void);

void usb_stream_packet_size_update(void);

/* Bits 23:16 and 15:8 of dwFrameInterval (100 ns units) for a rate: 166666 for 60 fps is
 * 0x02 in bits 23:16, 2000000 for 5 fps 0x1E; 120 and 144 fps are both 0x01 there, 83333 and
 * 69444, and differ in bits 15:8, 0x45 and 0x0F. */
#define INTERVAL_BITS_23_16(fps)        ((unsigned char)((10000000UL / (fps)) >> 16))
#define INTERVAL_BITS_15_8(fps)         ((unsigned char)((10000000UL / (fps)) >> 8))

/* cur_format, the UVC bFormatIndex: 1 MJPEG and 2 YUY2 as MS2131; S adds 3 and 4 (note 97) */
#define UVC_FMT_MJPEG   1
#define UVC_FMT_NV12    3
#define UVC_FMT_RGB24   4

/* dwMaxVideoFrameSize is width * height * 2 for MJPEG and YUY2: a 16 bit per pixel frame, the
 * uncompressed bound, also for MJPEG; NV12 is 12 bpp (3/2) and RGB24 is 24 bpp (3). */
#define BYTES_PER_PIXEL         2
#define NV12_BPP_NUM            3
#define NV12_BPP_DEN            2
#define RGB24_BYTES_PER_PIXEL   3
#define BULK_PAYLOAD_HI_SCALE   4       /* 1024 B / 256 B: LE16 high byte per 1 KiB burst */
#define FPS_DEFAULT             60      /* S fallback frame rate (MS2131: 30) */

/* vs_maxpacket index by VideoStreaming alternate setting */
#define VS_ALT_3        2

/* Forward prototypes for b30s address-order definitions */
void class_set_cur_route(void);
void uvc_vs_get(void);
void fps_apply(void);
void uvc_vs_probe_reply(void);
void hid_get_idle(void);
void set_sel_data_drop(void);
void set_sel_data_thunk(void);

/* MEASURED C:000F, 3 B (LX51's LJMP C:560A in the vector gap). MS2131
 * usb_get_interface.c:set_sel_data_thunk */
/* GUESS this object: members.tsv's, the jump target's; MS2131's is usb_get_interface.c */
/* SET_SEL's data stage (ep0_setup): set_sel_data_drop reads it and drops it, where Linux's
 * dwc3_ep0_set_sel_cmpl keeps the exit latencies */
void set_sel_data_thunk(void)
{
    set_sel_data_drop();
}

/* MEASURED C:4169, 355 B. MS2131 uvc_vs_probe.c:uvc_vs_probe_reply, edited: four format arms
 * where MS2131 has two, each on its own table (usb.h): NV12 (cur_format 3, C:41AB) takes
 * width * height * 3 / 2 (?C?LMUL by 3 in block C:45AA, ?C?ULDIV by 2 at C:41DF..C:41E5),
 * RGB24 (4, C:41EA) width * height * 3, MJPEG and the rest MS2131's times 2. */
/* ------------------------------------------------------------------ MS2131 0x7186, 301 bytes
 * GET_CUR, GET_MIN and GET_MAX, reached by LJMP from the routers, which is why bRequest is
 * re-read here to tell GET_MIN apart. Fills in the two computed fields of the probe control,
 * copies it to the data stage and sends it. (void)&i keeps the loop counter in memory, in
 * the DATA overlay, as the firmware has it (D:1A). */
void uvc_vs_probe_reply(void)
{
    unsigned char data i;
    unsigned long xdata frame_size;

    switch (setup.wValue.w >> 8) {
    case UVC_VS_PROBE_CONTROL:
    case UVC_VS_COMMIT_CONTROL:
        /* Compute dwMaxVideoFrameSize from per-format, per-speed frame tables (usb.h) */
        if (cur_format == UVC_FMT_MJPEG) {              /* bFormatIndex 1: MJPEG (2 B/px bound) */
            if (dwc->speed == USB_SPEED_SUPER)
                frame_size = (unsigned long)frames_mjpeg_ss[cur_frame - 1].height
                           * frames_mjpeg_ss[cur_frame - 1].width * BYTES_PER_PIXEL;
            else
                frame_size = (unsigned long)frames_mjpeg_hs[cur_frame - 1].height
                           * frames_mjpeg_hs[cur_frame - 1].width * BYTES_PER_PIXEL;
        } else if (cur_format == UVC_FMT_NV12) {        /* bFormatIndex 3: NV12 (12 bpp = 3/2 B/px) */
            if (dwc->speed == USB_SPEED_SUPER)
                frame_size = (unsigned long)frames_nv12_ss[cur_frame - 1].height
                           * frames_nv12_ss[cur_frame - 1].width * NV12_BPP_NUM / NV12_BPP_DEN;
            else
                frame_size = (unsigned long)frames_nv12_hs[cur_frame - 1].height
                           * frames_nv12_hs[cur_frame - 1].width * NV12_BPP_NUM / NV12_BPP_DEN;
        } else if (cur_format == UVC_FMT_RGB24) {       /* bFormatIndex 4: RGB24 (24 bpp = 3 B/px) */
            if (dwc->speed == USB_SPEED_SUPER)
                frame_size = (unsigned long)frames_rgb24_ss[cur_frame - 1].height
                           * frames_rgb24_ss[cur_frame - 1].width * RGB24_BYTES_PER_PIXEL;
            else
                frame_size = (unsigned long)frames_rgb24_hs[cur_frame - 1].height
                           * frames_rgb24_hs[cur_frame - 1].width * RGB24_BYTES_PER_PIXEL;
        } else {                                        /* bFormatIndex 2: YUY2 (16 bpp = 2 B/px) */
            if (dwc->speed == USB_SPEED_SUPER)
                frame_size = (unsigned long)frames_yuy2_ss[cur_frame - 1].height
                           * frames_yuy2_ss[cur_frame - 1].width * BYTES_PER_PIXEL;
            else
                frame_size = (unsigned long)frames_yuy2_hs[cur_frame - 1].height
                           * frames_yuy2_hs[cur_frame - 1].width * BYTES_PER_PIXEL;
        }
        /* Pack dwMaxVideoFrameSize (offset 18, LE32) into the probe/commit control block */
        vs_probe[PROBE_MAX_VIDEO_FRAME_SIZE]     = frame_size;
        vs_probe[PROBE_MAX_VIDEO_FRAME_SIZE + 1] = frame_size >> 8;
        vs_probe[PROBE_MAX_VIDEO_FRAME_SIZE + 2] = frame_size >> 16;
        vs_probe[PROBE_MAX_VIDEO_FRAME_SIZE + 3] = frame_size >> 24;
        if (dev_config.stream_gate == 0) {
            /* Bulk video: dwMaxPayloadTransferSize = iso_packets * iso_mult * 1024 B (LE16 low half) */
            vs_probe[PROBE_MAX_PAYLOAD_SIZE]     = 0;
            vs_probe[PROBE_MAX_PAYLOAD_SIZE + 1] = dev_config.iso_packets * iso_mult * BULK_PAYLOAD_HI_SCALE;
        }
        (void)&i;
        for (i = 0; i < UVC_PROBE_LEN; i++)
            ep0_payload[i] = vs_probe[i];
        if (setup.bRequest == UAC_GET_MIN)
            ep0_payload[PROBE_COMP_QUALITY] = 0;        /* GET_MIN: zero wCompQuality low byte */
        portb_write_block(UVC_PROBE_LEN, ep0_payload);
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* MEASURED C:560A, 8 B. MS2131 payload_size_rx_eq.c:set_sel_data_drop */
/* MS2131 0xEF79. SET_SEL's data stage, from ep0_setup (0xB519) through 0xF114: the six bytes
 * arrive in the EP0 OUT buffer at 0xFB00, are read in four byte bursts, and dropped. Linux's
 * dwc3_ep0_set_sel_cmpl keeps them for the U1/U2 exit latencies; this firmware never uses
 * them. */
void set_sel_data_drop(void)
{
    unsigned char buf[8];

    portb_read_block_fb(8, buf);
}

/* MEASURED C:56D5, 29 B. MS2131 set_cur_route.c:class_set_cur_route */
/* ---- MS2131 0xE8F3. Called by ep0_setup (0xB57B) for a class SET_CUR, which usb_setup's GET_
 * table does not route (uvc_uac_requests.c): the interface in the low byte of wIndex picks
 * the handler, and any other interface is left for the caller. The first two arms tail jump,
 * the last is LCALL then RET, as in the image. */
void class_set_cur_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)
        uvc_pu_set_cur();
    else if (dev_config.if_vs == setup.wIndex.b.lo)
        uvc_vs_probe_set();
    else if (dev_config.if_ac == setup.wIndex.b.lo)
        uac_set_cur();
}

/* MEASURED C:56F2, 121 B. MS2131 uvc_vs_probe.c:uvc_vs_probe_set */
/* ------------------------------------------------------------------ MS2131 0xABEF, 132 bytes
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

/* MEASURED C:576B, 25 B. MS2131 payload_size_rx_eq.c:usb_stream_packet_size_update, edited:
 * S has no format 1 arm, every format takes alt 3's size (the function opens with MOV
 * DPTR,#0553H, vs_maxpacket[2]). */
/* MEASURED this object: EXACT under its LARGE, MISS item 24/29 under uvc_vs_probe.c's SMALL,
 * the object of its one caller (step 10 round 3 part U3). */
/* MS2131 0xD959. On a high speed isochronous link, the probe's dwMaxPayloadTransferSize (low
 * half, little endian, hence two byte stores) from alt 3's wMaxPacketSize: bytes per
 * microframe, size times transactions, 3 * 1024. */
void usb_stream_packet_size_update(void)
{
    unsigned int max_payload;

    max_payload = ((vs_maxpacket[VS_ALT_3] >> USB_EP_MAXP_MULT_SHIFT) + 1)
                * (vs_maxpacket[VS_ALT_3] & USB_ENDPOINT_MAXP_MASK);
    vs_probe[PROBE_MAX_PAYLOAD_SIZE]     = max_payload;
    vs_probe[PROBE_MAX_PAYLOAD_SIZE + 1] = max_payload >> 8;
}

/* MEASURED C:77E9, 122 B. MS2131 fps_select.c:fps_apply, edited: S's ?C?CCASE table (C:77F0)
 * adds 240 fps (0x00), 120 and 144 (0x01, told apart by bits 15:8, CJNE A,#0FH at C:7825), 6
 * (0x19, taken as 5) and 3 (0x32); the default is 60 (the table's last word is C:782C, case
 * 60's body), MS2131 30. The rate goes to stream_fps through a second local (C:785E MOV
 * R7,AR1 / MOV 32H,R7; stored straight from rate MISS item 64/66). */
/* GUESS this object: members.tsv's, its one caller's; the bytes are the same under SMALL
 * OPTIMIZE(8) and (9). MS2131's is fps_select.c. */
/* ---- MS2131 0xC982. Called by uvc_vs_probe_set with the probe in ep0_payload: sets
 * stream_fps from the interval, 60 for any interval it does not know, and raises vs_dirty
 * when the rate moves. Case 60 fps and the default are two statements: merged, C51 drops the
 * case from the ?C?CCASE table, and the image has it, pointing at the default's body. */
void fps_apply(void)
{
    unsigned char rate;
    unsigned char fps;

    /* Dispatch on byte 2 (bits 23:16) of LE32 dwFrameInterval (100 ns units) */
    switch (ep0_payload[PROBE_FRAME_INTERVAL + 2]) {
    case INTERVAL_BITS_23_16(240): rate = 240; break;   /* 0x00A2C2 = 41666 (S extension) */
    case INTERVAL_BITS_23_16(120):                      /* 0x01xxxx: split 144 vs 120 on byte 1 */
        if (ep0_payload[PROBE_FRAME_INTERVAL + 1] == INTERVAL_BITS_15_8(144))
            rate = 144;                                 /* 0x010F44 = 69444 (byte 1 = 0x0F) */
        else
            rate = 120;                                 /* 0x014585 = 83333 (byte 1 = 0x45) */
        break;
    case INTERVAL_BITS_23_16(60): rate = 60; break;     /* 0x028B0A = 166666 */
    case INTERVAL_BITS_23_16(50): rate = 50; break;     /* 0x030D40 = 200000 */
    case INTERVAL_BITS_23_16(30): rate = 30; break;     /* 0x051615 = 333333 */
    case INTERVAL_BITS_23_16(25): rate = 25; break;     /* 0x061A80 = 400000 */
    case INTERVAL_BITS_23_16(20): rate = 20; break;     /* 0x07A120 = 500000 */
    case INTERVAL_BITS_23_16(15): rate = 15; break;     /* 0x0A2C2A = 666666 */
    case INTERVAL_BITS_23_16(10): rate = 10; break;     /* 0x0F4240 = 1000000 */
    case INTERVAL_BITS_23_16(8):  rate = 8;  break;     /* 0x1312D0 = 1250000 */
    case INTERVAL_BITS_23_16(6):  rate = 5;  break;     /* 0x19xxxx -> clamped to 5 fps */
    case INTERVAL_BITS_23_16(5):  rate = 5;  break;     /* 0x1E8480 = 2000000 */
    case INTERVAL_BITS_23_16(3):  rate = 3;  break;     /* 0x32DCD5 = 3333333 */
    default:                      rate = FPS_DEFAULT; break; /* S fallback 60 fps (MS2131: 30) */
    }
    if (stream_fps != rate)
        vs_dirty = 1;
    fps = rate;                                         /* load-bearing copy via R7 (header) */
    stream_fps = fps;
}

/* MEASURED C:7863, 45 B. MS2131 uvc_vs_probe.c:uvc_vs_get */
/* ------------------------------------------------------------------- MS2131 0xE296, 42 bytes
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

/* MEASURED C:7897, 13 B. MS2131 spi_xfer_hid_idle.c:hid_get_idle */
/* MS2131 0xEF86. HID GET_IDLE: the one byte duration SET_IDLE stored. */
void hid_get_idle(void)
{
    portb_write_block(1, &hid_idle_4ms);
}
