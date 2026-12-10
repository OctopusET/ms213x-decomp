/* MS2131 firmware, matching reconstruction: the USB streaming endpoints.
 *
 * THE VENDOR MODULE M_6DE9 (round 108 partition, work/analysis/88), built as one file. It
 * stages the configuration descriptor, starts the video, audio and HID endpoints on the
 * DWC3, and takes their events: the streaming half of Linux's dwc3 gadget.c. Nine functions,
 * five tails C51 parks after their own function, and the 314 byte common block segment:
 *
 *     0x65D3 usb_config_desc_load  371       0xEA1D usb_f2_init           27
 *     0x4DD6 uvc_stream_start      510       0xAA61 usb_stream_arm       125, tail 0xAADE
 *            tails 0x4FD4 0x4FDF             0xE74A int_ep_arm            34
 *     0xE98D usb_ram_init           30       0xD7FB ep_xfer_not_ready     59
 *     0x68AC uvc_ep_program        329       0xA2F2 usb_ep_event         156
 *            tails 0x69F5 0x6A00
 *
 *     0x6DE9  Com, 314 bytes, 26 entries, the whole body at 0x6DE9..0x6F22, deficit 0:
 *             6DE9 6DFA 6E07 6E0E 6E11 6E19 6E1A 6E1E 6E27 6E2F 6E3D 6E40 6E48 6E5D 6E7F
 *             6E97 6EA3 6EAA 6EBD 6ECE 6EDF 6EE9 6EF0 6EFF 6F0E 6F1C
 *             and 0x6EEA, an entry of 0x6EE9 that only the removed cfg_link_speed calls.
 *
 * MS2131_LIB2027 (Com 0x7124): usb_f2_init (lib 0xE295, 44 bytes) also writes 0xF20E and
 * pulses 0xF00B bit 0; the rest is relocation.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2 with usb_uvc_stream.reg, for every row.
 * MEASURED on this file:
 *   LARGE    __dwc3_prepare_one_trb's XDATA parameter block (dma 0x1A7D, length 0x1A81,
 *            flags 0x1A85..0x1A89): 0x6DE9 and 0x6DFA are the stores into it. SMALL and
 *            COMPACT build other segments.
 *   9        the segment exists only from 9 up. 10 and 11 build the same bytes; SIZE builds
 *            a 312 byte segment and 6 of the 40 rows.
 *   OMF2     0x65D3 builds 372 bytes against 371 without it.
 *   REGFILE  one record, $0E0008C0 _streamer_sfr_mode (0xC25C), R7 and R6. LX51 writes
 *            $0E0008F0, R4 and R5 counted for halted_a and halted_b, and the image keeps i in
 *            R5 across it (work/analysis/22 section 8). Without it the segment is 319
 *            bytes and 0x6E97, 0x6EA3, 0x6EAA, 0x6EBD, 0x6F0E and 0xE98D miss.
 *   C51VER(956) builds the same; V9.59 and V9.60a a 341 byte segment and 20 of 40 rows.
 *
 * MEASURED: C51 segment ordering (against a ladder of reference blocks): blocks are
 * lifted and laid out in order of the bytes each saves: sum(m - 3) - (c + 1) over its sites,
 * c the block's bytes without RET, m how much of it a site holds. A block is lifted at 2 or
 * more, never under 6 bytes. Ties go to the block whose first site comes first in the file;
 * a block ending in a call stays in its function and loses a tie to a Com block, two sites
 * at a time, which is why 0x4FD4 and 0x4FDF are two copies of one run.
 *
 * REMOVED BY THE LINKER: usb_link_speed and cfg_link_speed at the foot of this file. 0x6EE9
 * (MOV R1,A / MOV DPTR,#00E4H / LJMP ?C?CLDOPTR, dwc->speed through a generic pointer) has
 * two image sites, 0x4E1B and 0x6622, saving 4 each against its cost of 8: 0, not lifted.
 * Its place, between 0x6EDF (8) and 0x6EF0 (7), says it saves exactly 7, which only one
 * more full site (4) and one site entering at 0x6EEA with the pointer already loaded (3)
 * give.
 * MEASURED: whole segment for each choice: none, either alone, or two of one kind
 * leave 0x6EF0, 0x6EFF and 0x6F0E early or out of order; one of each is deficit 0 wherever
 * in the file. The four other images in work/carve with this module have the same run with
 * two callers, so every build on hand dropped the two reads at link. Chosen, not evidenced:
 * the pointers, the names, what they return, one function or two, their place.
 *
 * Streamer register blocks 0xF100/0xF120/0xF140 are documented in
 * work/analysis/85-f120-is-the-streamer-not-the-pll.md; 0xF209/0xF20E/0xF221/0xF00B in
 * work/analysis/96-the-registers-without-names.md; descriptors in work/analysis/usbdesc.md.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY:
 *   The order of functions: usb_config_desc_load before uvc_stream_start and uvc_ep_program,
 *       or 0x6EAA is laid out ahead of 0x6EA3 (both save 11), and usb_ram_init before
 *       uvc_ep_program, or 0x6ECE goes ahead of 0x6EBD (both 9).
 *   uvc_stream_start's three reads of cur->maxpacket, usb_ram_init's pre-increment,
 *       usb_ep_event's switch and spelled out dwc->eps[], and ep_xfer_not_ready's one
 *       statement store are load bearing; each is noted at its function.
 */
#include "ms213x_regs.h"
#include <absacc.h>
#include "dwc3.h"
#include "usb.h"

extern unsigned char code cfg_desc_hid[];   /* 0x025B */
extern unsigned char code cfg_desc_hs[];    /* 0x0276 */
extern unsigned char code cfg_desc_ss[];    /* 0x0746 */

extern unsigned char __dwc3_gadget_kick_transfer(unsigned char epnum); /* 0x8B91 */
extern void streamer_sfr_mode(unsigned char ep_pair); /* 0xC25C */

extern void dwc3_ep0_interrupt(void);                /* 0xE03E */

#define LE16(x) (unsigned char)(x), (unsigned char)((x) >> 8)
#define LE32(x) LE16(x), LE16((unsigned long)(x) >> 16)

/* The UVC 1.0 probe/commit defaults, one per speed, that usb_config_desc_load copies into
 * vs_probe; uvc_vs_get sends them as the GET_DEF reply. Format 1, frame 1 at 30 fps, a
 * 1920x1080 YUY2 frame. The speeds differ only in dwMaxPayloadTransferSize, which
 * usb_config_desc_load overwrites. The names sort superspeed first in ?CO?USB_UVC_STREAM. */
#define VS_PROBE_DEF { LE16(0), 1, 1, LE32(333333), LE16(0), LE16(0), LE16(0), LE16(0), \
                       LE16(0), LE32(1920UL * 1080 * 2), LE32(0x3C00) }
unsigned char code vs_probe_superspeed[UVC_PROBE_LEN] = VS_PROBE_DEF;   /* 0xF696 */
unsigned char code vs_probe_highspeed[UVC_PROBE_LEN] = VS_PROBE_DEF;    /* 0xF6B0 */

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

/* The streamer's per-endpoint DMA blocks (work/analysis/85-f120-is-the-streamer-not-the-pll.md):
 * 0xF100 slot 5 (EP_AUDIO_IN, ring 0xF000), 0xF120 video streamer (ISO_* in ms213x_regs.h),
 * 0xF140 slot 4 (EP_AUDIO_OUT, ring 0xF400). Multi-byte fields are 16-bit little-endian. */
#define SBLK_AUD_IN             0xF100
#define SBLK_AUD_OUT            0xF140
#define SBLK_CTL                0x0     /* run control, bits unknown */
#define SBLK_BUF                0x2     /* the buffer's DMA address, the first TRB's */
#define SBLK_BUF_LEN            0x4     /* the buffer's length, both TRB regions */
#define SBLK_XFER               0x6     /* the transfer size; EP5_XFER_SIZE for 0xF100 */
#define SBLK_TRB_POOL           0x8     /* the endpoint's trb_pool */
#define SBLK_UNKNOWN_C          0xC     /* written 0xFA00, DWC3_EVENT_BUF_DMA's value; unknown */
#define SBLK_REG(blk, f)        XBYTE[(blk) + (f)]

/* The video buffer is two halves at DMA 0 and 0x7800, a TRB each; the HID endpoint uses the
 * second. The audio endpoints have two regions of 0x200 each in the 0x400 at 0xF000 (IN) and
 * 0xF400 (OUT). */
#define VIDEO_DMA_A             0x0000UL
#define VIDEO_DMA_B             0x7800UL
#define VIDEO_HALF              0x7800
#define VIDEO_TRB_LEN           12      /* = the payload header streamer_sfr_mode writes */
#define VIDEO_TRB_LEN_PAIR      2       /* the same with dev_config.ep_pair set */
#define AUD_IN_DMA              0xF000
#define AUD_OUT_DMA             0xF400
#define AUD_REGION              0x200
#define AUD_BUF_LEN             0x400
#define AUD_PACKET              0xC0    /* 192 bytes, the audio endpoint's wMaxPacketSize */

/* Linux's DWC3_ISOC_MAX_RETRIES is 5; the vendor's bounds */
#define VIDEO_START_RETRIES     0xA0
#define AUDIO_START_RETRIES     0x14

#define REENUM_FLAG             0x7F02  /* 1: housekeeping_and_timer0.c re-enumerates */

/* The DEPEVT word's bytes as cur_event holds them, bits 31..24 first */
#define EVT_STATUS_BIT3         0x80    /* in cur_event[2]: event bit 15, DEPEVT status bit 3 */

/* ---- 0x65D3, 371 bytes. Stages the configuration descriptor the host will be given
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
 * KiB when iso_packets exceeds 1; otherwise the template's 0x3C00 stays. */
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
            vs_probe[PROBE_MAX_PAYLOAD_SIZE + 1] = 0x400 >> 8; /* SS isoc: 1024 B */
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
            vs_probe[PROBE_MAX_PAYLOAD_SIZE + 1] = 0xC00 >> 8; /* HS isoc: 3 * 1024 = 3072 B */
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
    stream_fps = 0;
}

/* ---- 0x4DD6, 510 bytes, and the two 11 byte tails C51 parks after it at 0x4FD4 and 0x4FDF.
 * Starts the video stream on EP_VIDEO_IN: programs the streamer's 0xF120 block, then queues
 * the two halves of the video buffer. bytes, the transfer size, is iso_mult KiB by default,
 * VIDEO_HALF when stream_gate is set, and on a high speed link one microframe's worth of
 * the endpoint's wMaxPacketSize, size times (mult + 1).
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
    bytes = (unsigned int)(unsigned char)(iso_mult * 4) * 256; /* iso_mult KiB; 15 KiB default */
    cur = &dwc->eps[ep];
    SBLK_REG(SBLK_AUD_IN, SBLK_UNKNOWN_C) = 0;          /* 0xF10C:F10D = 0xFA00; role unknown */
    SBLK_REG(SBLK_AUD_IN, SBLK_UNKNOWN_C + 1) = 0xFA;
    stream_live = 0;
    XBYTE[ISO_CTL] = 0x80;                              /* 0xF120 init before block writes (note 85) */
    if (dev_config.stream_gate) {
        bytes = VIDEO_HALF;
        if (dwc->speed == USB_SPEED_HIGH) {
            /* HS high-bandwidth isoc: (bits[12:11] + 1) transactions/uframe * bits[10:0] */
            bytes = ((cur->maxpacket >> USB_EP_MAXP_MULT_SHIFT) + 1)
                  * (cur->maxpacket & USB_ENDPOINT_MAXP_MASK);
            XBYTE[ISO_PKT_SIZE16] = (cur->maxpacket & USB_ENDPOINT_MAXP_MASK) >> 4; /* 16 B units */
        }
    }
    XBYTE[ISO_CTL + SBLK_BUF] = 0;                      /* 0xF122:F123 = 0x0000 (VIDEO_DMA_A) */
    XBYTE[ISO_CTL + SBLK_BUF + 1] = 0;
    XBYTE[ISO_WINDOW] = bytes * 2;                      /* 0xF124:F125 = double-buffer ring size */
    XBYTE[ISO_WINDOW + 1] = (bytes * 2) >> 8;
    XBYTE[ISO_BYTES] = bytes;                           /* 0xF126:F127 = single-half transfer size */
    XBYTE[ISO_BYTES + 1] = bytes >> 8;
    XBYTE[ISO_BUF_ADDR] = (unsigned int)cur->trb_pool;  /* 0xF128:F129 = EP TRB pool address */
    XBYTE[ISO_BUF_ADDR + 1] = (unsigned int)cur->trb_pool >> 8;
    if (dev_config.ep_pair)
        XBYTE[ISO_CTL + 0xC] = 2;                       /* 0xF12C; meaning unknown (note 85) */
    if (!dev_config.stream_gate) {
        if (dev_config.iso_packets > 1)
            XBYTE[ISO_PACKETS] = dev_config.iso_packets;
        streamer_sfr_mode(dev_config.ep_pair);
        /* Bulk mode: queue both halves; IOC on second TRB only triggers usb_stream_arm */
        if (dev_config.ep_pair) {
            __dwc3_prepare_one_trb(ep, VIDEO_DMA_A, VIDEO_TRB_LEN_PAIR, 0, 0, 0, 0, 1);
            __dwc3_prepare_one_trb(ep, VIDEO_DMA_B, VIDEO_TRB_LEN_PAIR, 0, 0, 0, 0, 0);
        } else {
            __dwc3_prepare_one_trb(ep, VIDEO_DMA_A, VIDEO_TRB_LEN, 0, 0, 0, 0, 1);
            __dwc3_prepare_one_trb(ep, VIDEO_DMA_B, VIDEO_TRB_LEN, 0, 0, 0, 0, 0);
        }
        __dwc3_gadget_kick_transfer(ep);
    } else {
        XBYTE[ISO_CTL] = 5;                             /* 0xF120 isoc start value (note 85) */
        XBYTE[ISO_CTL + 0xD] = 1;                       /* 0xF12D; meaning unknown */
        __dwc3_prepare_one_trb(ep, VIDEO_DMA_A, VIDEO_TRB_LEN, 0, 0, 0, 0, 1);
        __dwc3_prepare_one_trb(ep, VIDEO_DMA_B, VIDEO_TRB_LEN, 0, 0, 0, 0, 1);
        stream_live = 1;
        /* Advance target microframe by interval multiples on BusExpiry (-EAGAIN) */
        for (i = 0; i < VIDEO_START_RETRIES; i++) {
            cur->frame_number = (cur->frame_number + (unsigned int)(i + 1) * cur->interval)
                                & ~((unsigned int)cur->interval - 1);
            st = __dwc3_gadget_kick_transfer(ep);
            if (st != DEPCMD_RET_EAGAIN)
                break;
        }
    }
}

/* ---- 0xE98D, 30 bytes. Zeroes the first AUD_PACKET bytes of both EP_AUDIO_IN regions,
 * 0xF000 and 0xF200, as 0x30 words through window B; streamer_sfr_mode selects which bank
 * the window reaches, so it comes first.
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

/* ---- 0x68AC, 329 bytes, and the two 11 byte tails C51 parks after it at 0x69F5 and 0x6A00.
 * Starts an audio endpoint: programs its streamer block, queues its two regions and starts
 * it as an isochronous transfer, Linux's __dwc3_gadget_start_isoc. The IN transfer size is
 * the alt setting's packet (dev_config.alt_bytes), the OUT one AUD_PACKET. If the endpoint
 * never leaves -EAGAIN, REENUM_FLAG asks for a USB re-enumeration. */
void uvc_ep_program(unsigned char ep)
{
    unsigned char  i;
    struct dwc3_ep *cur;
    unsigned int   len;
    unsigned char  st;

    cur = &dwc->eps[ep];
    len = (ep == EP_AUDIO_IN) ? dev_config.alt_bytes : AUD_PACKET;
    SBLK_REG(SBLK_AUD_IN, SBLK_UNKNOWN_C) = 0;          /* 0xF10C:F10D = 0xFA00; role unknown */
    SBLK_REG(SBLK_AUD_IN, SBLK_UNKNOWN_C + 1) = 0xFA;
    if (ep == EP_AUDIO_IN) {
        SBLK_REG(SBLK_AUD_IN, SBLK_BUF) = (unsigned char)AUD_IN_DMA;
        SBLK_REG(SBLK_AUD_IN, SBLK_BUF + 1) = AUD_IN_DMA >> 8;
        SBLK_REG(SBLK_AUD_IN, SBLK_BUF_LEN) = (unsigned char)AUD_BUF_LEN;
        SBLK_REG(SBLK_AUD_IN, SBLK_BUF_LEN + 1) = AUD_BUF_LEN >> 8;
        SBLK_REG(SBLK_AUD_IN, SBLK_XFER) = len;
        SBLK_REG(SBLK_AUD_IN, SBLK_XFER + 1) = len >> 8;
        SBLK_REG(SBLK_AUD_IN, SBLK_TRB_POOL) = (unsigned int)cur->trb_pool;
        SBLK_REG(SBLK_AUD_IN, SBLK_TRB_POOL + 1) = (unsigned int)cur->trb_pool >> 8;
        SBLK_REG(SBLK_AUD_IN, SBLK_CTL) = 5;            /* 0xF100 = 0x05 isoc IN start (note 85) */
        __dwc3_prepare_one_trb(ep, AUD_IN_DMA, len, 0, 0, 0, 0, 1);
        __dwc3_prepare_one_trb(ep, AUD_IN_DMA + AUD_REGION, len, 0, 0, 0, 0, 1);
    }
    if (ep == EP_AUDIO_OUT) {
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
        SBLK_REG(SBLK_AUD_OUT, SBLK_CTL) = 0x0D;        /* 0xF140 = 0x0D (S parts: 0xF740, note 85) */
        SBLK_REG(SBLK_AUD_OUT, 0xB) = 0x8A;             /* 0xF14B = 0x8A (S: 0xF74B); meaning unknown */
        __dwc3_prepare_one_trb(ep, AUD_OUT_DMA, len, 0, 0, 0, 0, 1);
        __dwc3_prepare_one_trb(ep, AUD_OUT_DMA + AUD_REGION, len, 0, 0, 0, 0, 1);
    }
    for (i = 0; i < AUDIO_START_RETRIES; i++) {
        cur->frame_number = (cur->frame_number + (unsigned int)(i + 1) * cur->interval)
                            & ~((unsigned int)cur->interval - 1);
        st = __dwc3_gadget_kick_transfer(ep);
        if (st != DEPCMD_RET_EAGAIN)
            break;
    }
    if (i >= AUDIO_START_RETRIES)
        XBYTE[REENUM_FLAG] = 1;
}

/* ---- 0xEA1D, 27 bytes. Writes 0xF209 = 2 and 0xF221 = 3, what they are is unknown, then
 * runs dev_config's hook if one is set. dev_cfg_defaults (main.c) sets it to 0xF119, a bare
 * RET; the null test is in the image.
 *
 * The generic pointer load of the hook is the lifted run at 0x6E11, one instruction
 * shorter than ?C?PLDXDATA because it stops before MOV R1,A. C51 only builds a block of
 * that shape when the module gives it two uses that diverge at the same instruction, so
 * this row cannot be reached from a file that does not also hold one of those uses. */
#ifdef MS2131_LIB2027
/* lib: then 0xF20E = 8 (clears bit 4 from reset 0x18) and a 0xF00B bit 0 low-high pulse;
 * meanings unknown (work/analysis/96-the-registers-without-names.md). */
void usb_f2_init(void)
{
    XBYTE[0xF209] = 2;                  /* all MS213x images before usb_core_init; unknown */
    XBYTE[0xF221] = 3;                  /* written immediately after 0xF209; unknown */
    if (dev_config.usb_hook)
        dev_config.usb_hook();
    XBYTE[0xF20E] = 8;                  /* lib-only: 0x18 -> 0x08 (clears bit 4); unknown */
    XBYTE[0xF00B] &= ~0x01;             /* lib-only: 0xF00B bit 0 pulse; polarity unknown */
    XBYTE[0xF00B] |= 0x01;
}
#else
/* Non-lib build: omits the lib-only 0xF20E write and 0xF00B bit 0 pulse (work/analysis/96). */
void usb_f2_init(void)
{
    XBYTE[0xF209] = 2;                  /* all MS213x images before usb_core_init; unknown */
    XBYTE[0xF221] = 3;                  /* written immediately after 0xF209; unknown */
    if (dev_config.usb_hook)
        dev_config.usb_hook();
}
#endif

/* ---- 0xAA61, 125 bytes, and the 8 byte tail C51 parks after it at 0xAADE. Three of the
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
    XBYTE[ISO_CTL] = 0x89;              /* 0xF120 bulk stream run/arm control (note 85) */
}

/* ---- 0xE74A, 34 bytes. Queues one HID report, HID_MAXPACKET bytes at VIDEO_DMA_B, with
 * an interrupt on completion, and kicks the transfer. */
void int_ep_arm(void)
{
    __dwc3_prepare_one_trb(EP_HID_IN, VIDEO_DMA_B, HID_MAXPACKET, 0, 0, 0, 0, 0);
    __dwc3_gadget_kick_transfer(EP_HID_IN);
}

/* ---- 0xD7FB, 59 bytes. XferNotReady on a streaming endpoint, Linux's
 * dwc3_gadget_endpoint_transfer_not_ready: keep the event's parameter, the microframe
 * number, as the endpoint's frame_number, then start the endpoint.
 *
 * MEASURED: load bearing: C51 evaluates the right hand side first, so the event word is
 * loaded and shifted before the record address is computed. Writing the address into a
 * local first reverses the order and does not match. */
void ep_xfer_not_ready(void)
{
    dwc->eps[evt_ep_number].frame_number =
        *evt_slot_ptr >> 16;            /* DEPEVT bits[31:16]: current microframe number */
    if (evt_ep_number == EP_VIDEO_IN)
        uvc_stream_start(evt_ep_number);
    if (evt_ep_number == EP_AUDIO_IN || evt_ep_number == EP_AUDIO_OUT)
        uvc_ep_program(evt_ep_number);
}

/* ---- 0xA2F2, 156 bytes. The endpoint event handler, Linux's dwc3_endpoint_interrupt.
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
 *                   TRANSFER_STARTED cleared.
 *
 * MEASURED: load bearing (round 100): a switch written 2, 3, 7, not an if chain;
 * `evt_ep_number <= 1`, not `< 2` (SETB C / SUBB #1); `(cur_event[2] & 3) << 2`, not `* 4`;
 * and dwc->eps[evt_ep_number] spelled out each time, since a local pointer adds a second
 * entry into the lifted run at 0x6EAA. */
void usb_ep_event(void)
{
    /* Unpack big-endian cur_event[0..3] (event bits 31..0): EP[5:1], type[9:6], status[15:12] */
    evt_ep_number = (cur_event[3] >> 1) & 0x1F;
    evt_kind = ((cur_event[2] & 3) << 2) + ((cur_event[3] >> 6) & 3);
    evt_sub  = cur_event[2] >> 4;
    if (evt_ep_number <= 1) {           /* physical EP0 OUT (0) and EP0 IN (1) */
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
        if (cur_event[0] != DWC3_DEPCMD_ENDTRANSFER) /* DEPEVT bits[31:24]: command opcode */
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

/* REMOVED BY THE LINKER: a full site of 0x6EE9, offset 0xE4 read from MOV R1,A on through a
 * generic pointer loaded from XDATA. Evidence and measurement are in the module header.
 * Chosen, not evidenced: which pointer (dwc, its load entered at 0x6E0E), the name,
 * returning the byte, a function of its own, and the place in this file. */
unsigned char usb_link_speed(void)
{
    return dwc->speed;
}

/* REMOVED BY THE LINKER: the site of 0x6EE9 that enters at 0x6EEA, MOV DPTR,#00E4H, with
 * a generic pointer already in R3:R2:R1. Evidence and measurement are in the module header.
 * Chosen, not evidenced: the name, the pointer arriving as the argument, returning the byte,
 * a function of its own, and the place in this file. */
unsigned char cfg_link_speed(unsigned char *cfg)
{
    return cfg[0xE4];
}
