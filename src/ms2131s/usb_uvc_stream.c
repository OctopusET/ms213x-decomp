/* GUESS: the S object usb_uvc_stream.c, common (work/link/b31s/groups.txt). Members in
 * definition order (work/link/b31s/members.tsv), copied from src/ms2131 (usb_uvc_stream.c);
 * step 10 (M5) edits for S in origin.tsv and at the definitions.
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952), with usb_uvc_stream.reg. */
#include <absacc.h>
#include "ms213x_regs.h"
#include "dwc3.h"
#include "usb.h"

extern unsigned char code cfg_desc_hid[];
extern unsigned char code cfg_desc_hs[];
extern unsigned char code cfg_desc_ss[];

extern unsigned char __dwc3_gadget_kick_transfer(unsigned char epnum);
extern void streamer_sfr_mode(unsigned char ep_pair);

extern void dwc3_ep0_interrupt(void);

#define LE16(x) (unsigned char)(x), (unsigned char)((x) >> 8)
#define LE32(x) LE16(x), LE16((unsigned long)(x) >> 16)

/* MEASURED C:279B and C:27B5, 26 B each, superspeed first as in MS2131: dwMaxPayloadTransferSize
 * is 0x4000 in both (00 40 00 00 at C:27B1 and C:27CB), MS2131 0x3C00; the other 22 bytes are
 * MS2131's. */
/* The UVC 1.0 probe/commit defaults, one per speed, that usb_config_desc_load copies into
 * vs_probe; uvc_vs_get sends them as the GET_DEF reply. Format 1, frame 1 at 30 fps, a
 * 1920x1080 YUY2 frame. The speeds differ only in dwMaxPayloadTransferSize, which
 * usb_config_desc_load overwrites. The names sort superspeed first in ?CO?USB_UVC_STREAM. */
#define VS_PROBE_DEF { LE16(0), 1, 1, LE32(333333), LE16(0), LE16(0), LE16(0), LE16(0), \
                       LE16(0), LE32(1920UL * 1080 * 2), LE32(0x4000) }
unsigned char code vs_probe_superspeed[UVC_PROBE_LEN] = VS_PROBE_DEF;   /* C:279B */
unsigned char code vs_probe_highspeed[UVC_PROBE_LEN] = VS_PROBE_DEF;    /* C:27B5 */

/* Window B: the address and data ports into the controller's own memory */
sfr REGB_D0     = 0xD9;
sfr REGB_D1     = 0xDA;
sfr REGB_D2     = 0xDB;
sfr REGB_D3     = 0xDC;
sfr REGB_ADDR_L = 0xDD;
sfr REGB_ADDR_H = 0xDE;

/* USB descriptor offsets (USB 2.0 9.6) */
#define DESC_TYPE               1       /* bDescriptorType */
#define CFG_TOTAL_LENGTH        2       /* wTotalLength, little endian */
#define DD_CLASS                4       /* bDeviceClass, then SubClass and Protocol */
#define DD_ID_PRODUCT           10      /* idProduct, little endian */

/* MEASURED the streamer's per endpoint blocks moved with F100-F16F to F700 (note 97 s5):
 * uvc_ep_program writes 0xF70C (C:3791), 0xF700 (C:3695) and 0xF740 (C:36E6), MS2131 0xF10C,
 * 0xF100 and 0xF140. Fields are 16 bit little endian. */
#define SBLK_AUD_IN             0xF700
#define SBLK_AUD_OUT            0xF740
#define SBLK_CTL                0x0     /* run control, bits unknown */
#define SBLK_BUF                0x2     /* the buffer's DMA address, the first TRB's */
#define SBLK_BUF_LEN            0x4     /* the buffer's length, both TRB regions */
#define SBLK_XFER               0x6     /* the transfer size; EP5_XFER_SIZE for 0xF700 */
#define SBLK_TRB_POOL           0x8     /* the endpoint's trb_pool */
#define SBLK_UNKNOWN_C          0xC     /* written 0xFA00, DWC3_EVENT_BUF_DMA's value; unknown */
#define SBLK_REG(blk, f)        XBYTE[(blk) + (f)]

/* MEASURED S halves the second video TRB's offset and doubles the audio regions: the HID
 * report and the second video half at DMA 0x7400 (C:6757, int_ep_arm's long 00007400H;
 * C:34A0, MOV A,#74H for VIDEO_HALF), MS2131 0x7800; audio IN regions at 0xE800 and 0xEC00
 * (C:7402 ADDC A,#0E8H, usb_ram_init), OUT at 0xF000 and 0xF400 (C:36C7 MOV A,#0F0H), each
 * buffer 0x800 long (C:7F3B MOV A,#08H), MS2131 0xF000, 0xF400, 0x200 and 0x400. */
#define VIDEO_DMA_A             0x0000UL
#define VIDEO_DMA_B             0x7400UL
#define VIDEO_HALF              0x7400
#define VIDEO_TRB_LEN           12      /* = the payload header streamer_sfr_mode writes */
#define VIDEO_TRB_LEN_PAIR      2       /* the same with dev_config.ep_pair set */
#define AUD_IN_DMA              0xE800
#define AUD_OUT_DMA             0xF000
#define AUD_REGION              0x400
#define AUD_BUF_LEN             0x800
#define AUD_PACKET              0xC0    /* 192 bytes, the audio endpoint's wMaxPacketSize */

/* Linux's DWC3_ISOC_MAX_RETRIES is 5; the vendor's bounds */
#define VIDEO_START_RETRIES     0xA0
#define AUDIO_START_RETRIES     0x14

/* MEASURED 0x3F02 on S (C:3775 MOV DPTR,#3F02H; note 97 s2), MS2131 0x7F02 */
#define REENUM_FLAG             0x3F02  /* 1: housekeeping_and_timer0.c re-enumerates */

/* The DEPEVT word's bytes as cur_event holds them, bits 31..24 first */
#define EVT_STATUS_BIT3         0x80    /* in cur_event[2]: event bit 15, DEPEVT status bit 3 */

void uvc_stream_start(unsigned char ep);
void uvc_ep_program(unsigned char ep);
void usb_stream_arm(void);
void int_ep_arm(void);

/* Forward prototypes for b31s address-order definitions */
void usb_config_desc_load(void);
void usb_ram_init(unsigned char ep_pair);
void usb_f2_init(void);
void ep_xfer_not_ready(void);
void usb_ep_event(void);

/* MEASURED C:3466, 467 B. MS2131 usb_uvc_stream.c:_uvc_stream_start; S's streamer block and
 * video half are the defines above */
/* ---- MS2131 0x4DD6, 510 bytes, and the two 11 byte tails C51 parks after it at 0x4FD4 and 0x4FDF.
 * Starts the video stream on EP_VIDEO_IN: programs the streamer's ISO_CTL block (0xF720 on S,
 * MS2131 0xF120), then queues the two halves of the video buffer. bytes, the transfer size, is
 * iso_mult KiB by default (16 KiB on S), VIDEO_HALF when stream_gate is set, and on a high
 * speed link one microframe's worth of the endpoint's wMaxPacketSize, size times (mult + 1).
 *
 * Ungated, one kick starts it. Gated is Linux's __dwc3_gadget_start_isoc: retry the kick at
 * successive frame numbers, aligned to the interval, while it answers -EAGAIN. */
void uvc_stream_start(unsigned char ep)
{
    unsigned char  i;
    unsigned int   bytes;
    struct dwc3_ep *cur;
    unsigned char  st;

    /* cur->maxpacket is read three times below, not kept in a local: C51 picks CJNE or
     * XRL for the speed compare from a per statement cost of the guarded body, and every
     * named local takes it to XRL at 538 bytes (round 94, work/analysis/72). */
    bytes = (unsigned int)(unsigned char)(iso_mult * 4) * 256; /* iso_mult KiB; 16 KiB on S */
    cur = &dwc->eps[ep];
    SBLK_REG(SBLK_AUD_IN, SBLK_UNKNOWN_C) = 0;          /* 0xF70C:F70D = 0xFA00; role unknown */
    SBLK_REG(SBLK_AUD_IN, SBLK_UNKNOWN_C + 1) = 0xFA;
    stream_live = 0;
    XBYTE[ISO_CTL] = 0x80;                              /* 0xF720 init before block writes */
    if (dev_config.stream_gate) {
        bytes = VIDEO_HALF;
        if (dwc->speed == USB_SPEED_HIGH) {
            /* HS high-bandwidth isoc: (bits[12:11] + 1) transactions/uframe * bits[10:0] */
            bytes = ((cur->maxpacket >> USB_EP_MAXP_MULT_SHIFT) + 1)
                  * (cur->maxpacket & USB_ENDPOINT_MAXP_MASK);
            XBYTE[ISO_PKT_SIZE16] = (cur->maxpacket & USB_ENDPOINT_MAXP_MASK) >> 4; /* 16 B units */
        }
    }
    XBYTE[ISO_CTL + SBLK_BUF] = 0;                      /* 0xF722:F723 = 0x0000 (VIDEO_DMA_A) */
    XBYTE[ISO_CTL + SBLK_BUF + 1] = 0;
    XBYTE[ISO_WINDOW] = bytes * 2;                      /* 0xF724:F725 = double-buffer ring size */
    XBYTE[ISO_WINDOW + 1] = (bytes * 2) >> 8;
    XBYTE[ISO_BYTES] = bytes;                           /* 0xF726:F727 = per-transfer byte count */
    XBYTE[ISO_BYTES + 1] = bytes >> 8;
    XBYTE[ISO_BUF_ADDR] = (unsigned int)cur->trb_pool;  /* 0xF728:F729 = endpoint TRB pool DMA */
    XBYTE[ISO_BUF_ADDR + 1] = (unsigned int)cur->trb_pool >> 8;
    if (dev_config.ep_pair)
        XBYTE[ISO_CTL + 0xC] = 2;                       /* meaning unknown */
    if (!dev_config.stream_gate) {
        if (dev_config.iso_packets > 1)
            XBYTE[ISO_PACKETS] = dev_config.iso_packets;
        streamer_sfr_mode(dev_config.ep_pair);          /* write UVC payload header templates */
        if (dev_config.ep_pair) {
            __dwc3_prepare_one_trb(ep, VIDEO_DMA_A, VIDEO_TRB_LEN_PAIR, 0, 0, 0, 0, 1);
            __dwc3_prepare_one_trb(ep, VIDEO_DMA_B, VIDEO_TRB_LEN_PAIR, 0, 0, 0, 0, 0);
        } else {
            __dwc3_prepare_one_trb(ep, VIDEO_DMA_A, VIDEO_TRB_LEN, 0, 0, 0, 0, 1);
            __dwc3_prepare_one_trb(ep, VIDEO_DMA_B, VIDEO_TRB_LEN, 0, 0, 0, 0, 0);
        }
        __dwc3_gadget_kick_transfer(ep);
    } else {
        XBYTE[ISO_CTL] = 5;                             /* isochronous streamer run control */
        XBYTE[ISO_CTL + 0xD] = 1;                       /* meaning unknown */
        __dwc3_prepare_one_trb(ep, VIDEO_DMA_A, VIDEO_TRB_LEN, 0, 0, 0, 0, 1);
        __dwc3_prepare_one_trb(ep, VIDEO_DMA_B, VIDEO_TRB_LEN, 0, 0, 0, 0, 1);
        stream_live = 1;
        for (i = 0; i < VIDEO_START_RETRIES; i++) {
            cur->frame_number = (cur->frame_number + (unsigned int)(i + 1) * cur->interval)
                                & ~((unsigned int)cur->interval - 1);
            st = __dwc3_gadget_kick_transfer(ep);
            if (st != DEPCMD_RET_EAGAIN)
                break;
        }
    }
}

/* MEASURED C:3639, 323 B. MS2131 usb_uvc_stream.c:_uvc_ep_program, edited: EP_AUDIO_OUT's
 * transfer size is dev_config.alt_bytes_out where MS2131 has AUD_PACKET (C:365C MOV
 * DPTR,#11A6H); S's streamer block, audio regions and REENUM_FLAG are the defines above */
/* ---- MS2131 0x68AC, 329 bytes, and the two 11 byte tails C51 parks after it at 0x69F5 and 0x6A00.
 * Starts an audio endpoint: programs its S streamer block (0xF700 IN / 0xF740 OUT), queues its
 * two DMA regions (0xE800/0xEC00 IN, 0xF000/0xF400 OUT, 0x800 B total each) and starts it as an
 * isochronous transfer (Linux's __dwc3_gadget_start_isoc). Transfer size comes from
 * dev_config.alt_bytes (IN) or dev_config.alt_bytes_out (OUT). If StartTransfer stays in
 * -EAGAIN past AUDIO_START_RETRIES, sets REENUM_FLAG (0x3F02) for a USB re-enumeration. */
void uvc_ep_program(unsigned char ep)
{
    unsigned char  i;
    struct dwc3_ep *cur;
    unsigned int   len;
    unsigned char  st;

    cur = &dwc->eps[ep];
    len = (ep == EP_AUDIO_IN) ? dev_config.alt_bytes : dev_config.alt_bytes_out;
    SBLK_REG(SBLK_AUD_IN, SBLK_UNKNOWN_C) = 0;          /* 0xF70C:F70D = 0xFA00; role unknown */
    SBLK_REG(SBLK_AUD_IN, SBLK_UNKNOWN_C + 1) = 0xFA;
    if (ep == EP_AUDIO_IN) {
        /* Program EP_AUDIO_IN streamer block (0xF700): double-buffered 0xE800 / 0xEC00 */
        SBLK_REG(SBLK_AUD_IN, SBLK_BUF) = (unsigned char)AUD_IN_DMA;
        SBLK_REG(SBLK_AUD_IN, SBLK_BUF + 1) = AUD_IN_DMA >> 8;
        SBLK_REG(SBLK_AUD_IN, SBLK_BUF_LEN) = (unsigned char)AUD_BUF_LEN;
        SBLK_REG(SBLK_AUD_IN, SBLK_BUF_LEN + 1) = AUD_BUF_LEN >> 8;
        SBLK_REG(SBLK_AUD_IN, SBLK_XFER) = len;
        SBLK_REG(SBLK_AUD_IN, SBLK_XFER + 1) = len >> 8;
        SBLK_REG(SBLK_AUD_IN, SBLK_TRB_POOL) = (unsigned int)cur->trb_pool;
        SBLK_REG(SBLK_AUD_IN, SBLK_TRB_POOL + 1) = (unsigned int)cur->trb_pool >> 8;
        SBLK_REG(SBLK_AUD_IN, SBLK_CTL) = 5;            /* IN streamer enable; bits unknown */
        __dwc3_prepare_one_trb(ep, AUD_IN_DMA, len, 0, 0, 0, 0, 1);
        __dwc3_prepare_one_trb(ep, AUD_IN_DMA + AUD_REGION, len, 0, 0, 0, 0, 1);
    }
    if (ep == EP_AUDIO_OUT) {
        /* Program EP_AUDIO_OUT streamer block (0xF740): double-buffered 0xF000 / 0xF400 */
        SBLK_REG(SBLK_AUD_OUT, SBLK_BUF) = (unsigned char)AUD_OUT_DMA;
        SBLK_REG(SBLK_AUD_OUT, SBLK_BUF + 1) = AUD_OUT_DMA >> 8;
        SBLK_REG(SBLK_AUD_OUT, SBLK_BUF_LEN) = (unsigned char)AUD_BUF_LEN;
        SBLK_REG(SBLK_AUD_OUT, SBLK_BUF_LEN + 1) = AUD_BUF_LEN >> 8;
        SBLK_REG(SBLK_AUD_OUT, SBLK_XFER) = len;
        SBLK_REG(SBLK_AUD_OUT, SBLK_XFER + 1) = len >> 8;
        SBLK_REG(SBLK_AUD_OUT, SBLK_TRB_POOL) = (unsigned int)cur->trb_pool;
        SBLK_REG(SBLK_AUD_OUT, SBLK_TRB_POOL + 1) = (unsigned int)cur->trb_pool >> 8;
        SBLK_REG(SBLK_AUD_IN, SBLK_UNKNOWN_C) = 0;
        SBLK_REG(SBLK_AUD_IN, SBLK_UNKNOWN_C + 1) = 0xFA;
        SBLK_REG(SBLK_AUD_OUT, SBLK_CTL) = 0x0D;        /* OUT streamer enable; bits unknown */
        SBLK_REG(SBLK_AUD_OUT, 0xB) = 0x8A;             /* meaning unknown */
        __dwc3_prepare_one_trb(ep, AUD_OUT_DMA, len, 0, 0, 0, 0, 1);
        __dwc3_prepare_one_trb(ep, AUD_OUT_DMA + AUD_REGION, len, 0, 0, 0, 0, 1);
    }
    /* Retry StartTransfer on successive interval-aligned microframes on bus expiry (-EAGAIN) */
    for (i = 0; i < AUDIO_START_RETRIES; i++) {
        cur->frame_number = (cur->frame_number + (unsigned int)(i + 1) * cur->interval)
                            & ~((unsigned int)cur->interval - 1);
        st = __dwc3_gadget_kick_transfer(ep);
        if (st != DEPCMD_RET_EAGAIN)
            break;
    }
    if (i >= AUDIO_START_RETRIES)
        XBYTE[REENUM_FLAG] = 1;                         /* 0x3F02: request USB re-enumeration */
}

/* MEASURED C:66B2, 135 B. MS2131 usb_uvc_stream.c:usb_ep_event */
/* ---- MS2131 0xA2F2, 156 bytes. The endpoint event handler, Linux's dwc3_endpoint_interrupt.
 * The first three lines take the DEPEVT word apart: bits 5:1 the physical endpoint, 9:6
 * the type, 15:12 the status. Endpoint 0 (physical 0 and 1) goes to dwc3_ep0_interrupt.
 *
 *   XferInProgress  returns on status bit 3 (Linux's DEPEVT_STATUS_LST, MISSED_ISOC for an
 *                   isochronous endpoint; which the vendor means is not established) or
 *                   while END_TRANSFER_PENDING is the only flag; else re-queues the video
 *                   or HID endpoint.
 *   XferNotReady    ep_xfer_not_ready.
 *   EPCmdComplete   only for EndTransfer, as Linux's dwc3_gadget_endpoint_command_complete:
 *                   resource_index and trb_enqueue 0, END_TRANSFER_PENDING and
 *                   TRANSFER_STARTED cleared. */
/* MEASURED round 100, load bearing: a switch written 2, 3, 7, not an if chain;
 * `evt_ep_number <= 1`, not `< 2` (SETB C / SUBB #1); `(cur_event[2] & 3) << 2`, not `* 4`;
 * and dwc->eps[evt_ep_number] spelled out each time, since a local pointer adds a second
 * entry into the lifted run at 0x6EAA. */
void usb_ep_event(void)
{
    evt_ep_number = (cur_event[3] >> 1) & 0x1F;
    evt_kind = ((cur_event[2] & 3) << 2) + ((cur_event[3] >> 6) & 3);
    evt_sub  = cur_event[2] >> 4;
    if (evt_ep_number <= 1) {
        dwc3_ep0_interrupt();
        return;
    }
    switch (evt_kind) {
    case DWC3_DEPEVT_XFERINPROGRESS:
        if (cur_event[2] & EVT_STATUS_BIT3)
            return;
        if (dwc->eps[evt_ep_number].flags == (unsigned char)DWC3_EP_END_TRANSFER_PENDING)
            return;
        switch (evt_ep_number) {
        case EP_VIDEO_IN:
            usb_stream_arm();
            break;
        case EP_HID_IN:
            int_ep_arm();
            break;
        }
        break;
    case DWC3_DEPEVT_XFERNOTREADY:
        ep_xfer_not_ready();
        break;
    case DWC3_DEPEVT_EPCMDCMPLT:
        if (cur_event[0] != DWC3_DEPCMD_ENDTRANSFER)
            return;
        if (evt_ep_number == EP_VIDEO_IN)
            stream_live = 0;
        dwc->eps[evt_ep_number].resource_index = 0;
        dwc->eps[evt_ep_number].trb_enqueue = 0;
        dwc->eps[evt_ep_number].flags &= (unsigned char)~DWC3_EP_END_TRANSFER_PENDING;
        dwc->eps[evt_ep_number].flags &= (unsigned char)~DWC3_EP_TRANSFER_STARTED;
        break;
    }
}

/* MEASURED C:6751, 26 B. MS2131 usb_uvc_stream.c:int_ep_arm; VIDEO_DMA_B is S's (above) */
/* ---- MS2131 0xE74A, 34 bytes. Queues one HID report, HID_MAXPACKET bytes at VIDEO_DMA_B, with
 * an interrupt on completion, and kicks the transfer. */
void int_ep_arm(void)
{
    __dwc3_prepare_one_trb(EP_HID_IN, VIDEO_DMA_B, HID_MAXPACKET, 0, 0, 0, 0, 0);
    __dwc3_gadget_kick_transfer(EP_HID_IN);
}

/* MEASURED C:700A, 27 B. MS2131 usb_uvc_stream.c:usb_f2_init (its ms2131 branch); S's struct
 * dev_cfg moves usb_hook to +0x27 (C:7015) */
/* ---- MS2131 0xEA1D, 27 bytes. Writes 0xF209 = 2 and 0xF221 = 3, what they are is unknown,
 * then runs dev_config's hook if one is set. dev_cfg_defaults sets it to a bare RET, C:0009
 * in b31s (C:290D), 0xF119 in MS2131; the null test is in the image. */
void usb_f2_init(void)
{
    XBYTE[0xF209] = 2;
    XBYTE[0xF221] = 3;
    if (dev_config.usb_hook)
        dev_config.usb_hook();
}

/* MEASURED C:7045, 365 B. MS2131 usb_uvc_stream.c:usb_config_desc_load, edited: S leaves
 * stream_fps 1 where MS2131 clears it (C:71AE MOV 32H,#01H, after cur_frame and cur_format) */
/* ---- MS2131 0x65D3, 371 bytes. Stages the configuration descriptor the host will be given
 * for GET_DESCRIPTOR, copied out of CODE into config_desc because two of its fields and
 * the probe defaults are patched per speed. Each descriptor's own wTotalLength bounds the
 * copy. SuperSpeed and high speed get their own; anything else gets the other speed
 * configuration retyped as a configuration.
 *
 * hid_only swaps in the HID-only descriptor (0x025B) and rewrites both device descriptors:
 * class, subclass and protocol 0, idProduct 0x0001; dev_config.if_hid = 0xFF, none, since
 * that descriptor has no interface 4.
 *
 * dwMaxPayloadTransferSize (low half) is then set by what the pipe carries: 0x400 at
 * SuperSpeed and 0xC00 at high speed when stream_gate is set, else iso_packets * iso_mult
 * KiB when iso_packets exceeds 1; otherwise the S template's 0x4000 stays. */
void usb_config_desc_load(void)
{
    unsigned int  i;
    unsigned char speed;

    if (hid_only) {
        config_length = ((unsigned int)cfg_desc_hid[CFG_TOTAL_LENGTH + 1] << 8)
                      | cfg_desc_hid[CFG_TOTAL_LENGTH];
        for (i = 0; i < config_length; i++)
            config_desc[i] = cfg_desc_hid[i];
        /* Switch both device descriptors to ISP/HID-only identity: class 0/0/0, PID 0x0001
         * (work/analysis/usbdesc.md sec 7 & 10). */
        device_desc_ss[DD_CLASS] = 0;
        device_desc_ss[DD_CLASS + 1] = 0;
        device_desc_ss[DD_CLASS + 2] = 0;
        device_desc_ss[DD_ID_PRODUCT] = 1;
        device_desc_ss[DD_ID_PRODUCT + 1] = 0;
        device_desc_hs[DD_CLASS] = 0;
        device_desc_hs[DD_CLASS + 1] = 0;
        device_desc_hs[DD_CLASS + 2] = 0;
        device_desc_hs[DD_ID_PRODUCT] = 1;
        device_desc_hs[DD_ID_PRODUCT + 1] = 0;
        dev_config.if_hid = USB_IF_NONE;
        return;
    }

    speed = dwc->speed;
    if (speed == USB_SPEED_SUPER) {
        config_length = ((unsigned int)cfg_desc_ss[CFG_TOTAL_LENGTH + 1] << 8)
                      | cfg_desc_ss[CFG_TOTAL_LENGTH];
        for (i = 0; i < config_length; i++)
            config_desc[i] = cfg_desc_ss[i];
        for (i = 0; i < sizeof vs_probe; i++)
            vs_probe[(unsigned char)i] = vs_probe_superspeed[(unsigned char)i];
        if (dev_config.stream_gate) {
            vs_probe[PROBE_MAX_PAYLOAD_SIZE] = 0;
            vs_probe[PROBE_MAX_PAYLOAD_SIZE + 1] = 0x400 >> 8;  /* SS isoc: 1024 B */
        } else if (dev_config.iso_packets > 1) {
            vs_probe[PROBE_MAX_PAYLOAD_SIZE] = 0;
            vs_probe[PROBE_MAX_PAYLOAD_SIZE + 1] = dev_config.iso_packets * iso_mult * 4; /* * 1024 B */
        }
    } else if (speed == USB_SPEED_HIGH) {
        config_length = ((unsigned int)cfg_desc_hs[CFG_TOTAL_LENGTH + 1] << 8)
                      | cfg_desc_hs[CFG_TOTAL_LENGTH];
        for (i = 0; i < config_length; i++)
            config_desc[i] = cfg_desc_hs[i];
        for (i = 0; i < sizeof vs_probe; i++)
            vs_probe[(unsigned char)i] = vs_probe_highspeed[(unsigned char)i];
        if (dev_config.stream_gate) {
            vs_probe[PROBE_MAX_PAYLOAD_SIZE] = 0;
            vs_probe[PROBE_MAX_PAYLOAD_SIZE + 1] = 0xC00 >> 8;  /* HS isoc: 3 * 1024 = 3072 B */
        } else if (dev_config.iso_packets > 1) {
            vs_probe[PROBE_MAX_PAYLOAD_SIZE] = 0;
            vs_probe[PROBE_MAX_PAYLOAD_SIZE + 1] = dev_config.iso_packets * iso_mult * 4; /* * 1024 B */
        }
    } else {
        /* Full-speed fallback: serve other_speed_cfg retyped from 0x07 to 0x02 */
        config_length = ((unsigned int)other_speed_cfg[CFG_TOTAL_LENGTH + 1] << 8)
                      | other_speed_cfg[CFG_TOTAL_LENGTH];
        for (i = 0; i < config_length; i++)
            config_desc[i] = other_speed_cfg[i];
        config_desc[DESC_TYPE] = USB_DT_CONFIG;
    }
    cur_frame = 1;
    cur_format = 1;
    stream_fps = 1;                                             /* S seeds 1 (MS2131: 0) */
}

#define CODEC_PAIRS 29
extern unsigned char xdata codec_reg_table[CODEC_PAIRS][2];
extern unsigned char codec_write(unsigned char reg, unsigned char val);

/* MEASURED C:7219, 63 B. MS2131 i2c_bitbang.c:codec_load_init_table, edited: S has 29 pairs
 * in XDATA (0x1126, record 59), a signed int index (XRL A,#80H at C:7228), no PIN_MUX clear
 * and no wait, and writes through codec_write (LCALL C:33D2). */
/* GUESS the usb_uvc_stream.c placement after usb_config_desc_load (removes main.c trailing
 * seed so COMMON Pages 2-3 open with usb_app.c and uvc_uac_requests.c). */
/* Every register, value pair goes to the codec. */
void codec_load_init_table(void)
{
    int i;

    for (i = 0; i < CODEC_PAIRS; i++)
        codec_write(codec_reg_table[i][0], codec_reg_table[i][1]);
}

/* MEASURED C:73FA, 29 B. MS2131 usb_uvc_stream.c:_usb_ram_init; S's audio regions are the
 * defines above */
/* ---- MS2131 0xE98D, 30 bytes. Zeroes the first AUD_PACKET bytes of both EP_AUDIO_IN regions,
 * 0xE800 and 0xEC00 (MS2131 0xF000/0xF200), as 0x30 words through window B; streamer_sfr_mode
 * selects which bank the window reaches, so it comes first.
 *
 * LOAD BEARING. The two loops cut as the image's 0x6EBD and 0x6F0E only with the register
 * file's record for _STREAMER_SFR_MODE: without it C51 spills the loop counter and cuts 21
 * and 15 bytes instead of 17 and 14. The pre-increment in the loop condition likewise; a
 * separate i++ compares the counter in R5 where the image compares it in A. */
void usb_ram_init(unsigned char ep_pair)
{
    unsigned char i;

    i = 0;
    streamer_sfr_mode(ep_pair);
    do {
        REGB_ADDR_L = AUD_IN_DMA + 4 * i;
        REGB_ADDR_H = (AUD_IN_DMA + 4 * i) >> 8;
        REGB_D0 = 0;
        REGB_D1 = 0;
        REGB_D2 = 0;
        REGB_D3 = 0;
    } while (++i != AUD_PACKET / 4);
    i = 0;
    do {
        REGB_ADDR_L = AUD_IN_DMA + AUD_REGION + 4 * i;
        REGB_ADDR_H = (AUD_IN_DMA + AUD_REGION + 4 * i) >> 8;
        REGB_D0 = 0;
        REGB_D1 = 0;
        REGB_D2 = 0;
        REGB_D3 = 0;
    } while (++i != AUD_PACKET / 4);
}

/* MEASURED C:747F, 61 B. MS2131 usb_uvc_stream.c:ep_xfer_not_ready */
/* ---- MS2131 0xD7FB, 59 bytes. XferNotReady on a streaming endpoint, Linux's
 * dwc3_gadget_endpoint_transfer_not_ready: keep the event's parameter, the microframe
 * number, as the endpoint's frame_number, then start the endpoint. */
/* MEASURED load bearing: C51 evaluates the right hand side first, so the event word is
 * loaded and shifted before the record address is computed. Writing the address into a
 * local first reverses the order and does not match. */
void ep_xfer_not_ready(void)
{
    dwc->eps[evt_ep_number].frame_number =
        *evt_slot_ptr >> 16;
    if (evt_ep_number == EP_VIDEO_IN)
        uvc_stream_start(evt_ep_number);
    if (evt_ep_number == EP_AUDIO_IN || evt_ep_number == EP_AUDIO_OUT)
        uvc_ep_program(evt_ep_number);
}

/* MEASURED C:74BC, 122 B. MS2131 usb_uvc_stream.c:usb_stream_arm; VIDEO_DMA_B is S's (above) */
/* ---- MS2131 0xAA61, 125 bytes, and the 8 byte tail C51 parks after it at 0xAADE. Three of the
 * nine call sites of 0x6DFA are here.
 *
 * Re-queues both video halves after XferInProgress and kicks the transfer, then writes the
 * run control, 0x89, last. */
void usb_stream_arm(void)
{
    stream_live = 1;
    if (dev_config.ep_pair) {
        __dwc3_prepare_one_trb(EP_VIDEO_IN, VIDEO_DMA_A, VIDEO_TRB_LEN_PAIR, 0, 0, 0, 0, 1);
        __dwc3_prepare_one_trb(EP_VIDEO_IN, VIDEO_DMA_B, VIDEO_TRB_LEN_PAIR, 0, 0, 0, 0, 1);
    } else {
        __dwc3_prepare_one_trb(EP_VIDEO_IN, VIDEO_DMA_A, VIDEO_TRB_LEN, 0, 0, 0, 0, 1);
        __dwc3_prepare_one_trb(EP_VIDEO_IN, VIDEO_DMA_B, VIDEO_TRB_LEN, 0, 0, 0, 0, 1);
    }
    __dwc3_gadget_kick_transfer(EP_VIDEO_IN);
    XBYTE[ISO_CTL] = 0x89;
}

/* REMOVED BY THE LINKER: MS2131 usb_uvc_stream.c:usb_link_speed (F14). */
unsigned char usb_link_speed(void)
{
    return dwc->speed;
}

/* REMOVED BY THE LINKER: MS2131 usb_uvc_stream.c:cfg_link_speed (F14). */
unsigned char cfg_link_speed(unsigned char *cfg)
{
    return cfg[0xE4];
}
