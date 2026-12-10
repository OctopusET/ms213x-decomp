/* MS2131 firmware, matching reconstruction: endpoint 0 control requests.
 *
 * THE VENDOR'S MODULE M_A955 (round 108 partition, work/analysis/88): the USB chapter 9
 * standard requests, the two setup dispatchers and the UAC 1.0 feature unit requests, with
 * the common block segment C51 lifts out of them. Linux splits the same work between
 * dwc3/ep0.c (dwc3_ep0_std_request and its handlers) and the composite driver.
 *
 *   0xD8AC  class_get_cur           59   GET_CUR
 *   0xE2EA  audio_fu_get_min        42   GET_MIN
 *   0xDF2B  uac_get_max             47   GET_MAX
 *   0xE1ED  audio_fu_get_res        43   GET_RES
 *   0xE2C0  ep0_finish              42   SET_CUR data stage
 *   0xE7B0  audio_fu_request        34   class requests to dev_config.if_ac2's feature unit
 *   0xF0E3  usb_get_status           6   GET_STATUS
 *   0xA691  usb_clear_feature      149   CLEAR_FEATURE, stream IN endpoint halt
 *   0xEF1D  usb_set_feature         14   SET_FEATURE
 *   0xAD78  req_set_address        130   SET_ADDRESS
 *   0x4000  usb_get_descriptor     648   GET_DESCRIPTOR
 *   0x819F  usb_set_configuration  247   SET_CONFIGURATION
 *   0xA42A  usb_set_interface      156   SET_INTERFACE
 *   0x89DD  usb_setup              219   the EP0 setup dispatcher, standard and class tables
 *   0xB519  ep0_setup              114   an OUT data stage, from 0xEB5A
 *   0xA955  Com, 135 bytes, 17 entries, all at their image offsets:
 *           A955 A961 A962 A96C A977 A980 A98B A994 A995 A996 A99D A9A3 A9AA A9B8 A9C7
 *           A9CE A9D5
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, for every row.
 *   LARGE     the parameter blocks are in XDATA (0x104A, 0x1153, 0x1A7D), and the locals of
 *             0x819F and 0xAD78 share the overlay base 0x1A71 as two symbols: so 0xA977
 *             (store and reload) has only 0xAD78's sites, 0x819F reloads through 0xA980.
 *   9         block extraction turns on at 9 (work/analysis/57); 10, 11 and C51VER(956)
 *             build the same.
 *   OMF2      without it 0x4000 is 650 bytes: OMF51 reserves three bytes for two jumps the
 *             image has as SJMP.
 *
 * MEASURED: function order: 0xA9AA comes before 0xA9B8 because usb_clear_feature precedes
 * usb_set_configuration, and 0xA9C7 before 0xA9CE because a GET_ handler precedes
 * usb_get_descriptor; reversed, each pair swaps.
 *
 * THREE FUNCTIONS ARE REMOVED BY THE LINKER, class_reply_0, _1 and _2. Com block 0xA98B
 * (the argument run wLength, ep0_payload) has two sites in the image, but its place in the
 * segment, by C51's n*(c-3)-(c+1) saving order (round 109), needs five to seven.
 * MEASURED: with 0, 1 or 2 of the three the block is not cut and 0xD8AC, 0xDF2B, 0xE1ED and
 * 0xE2C0 miss; 3 or 4 give the image; 5 ties 0xA977. Each sends wLength bytes of ep0_payload
 * in one arm and one byte of another XDATA object in the other. Chosen: names, test, k = 3,
 * file position; the three one byte arms must name three different objects, and the test
 * must be on a byte. Those objects are the module's ?XD?, 0x1167..0x1169, kept by LX51 with
 * their readers gone and initialised by ?C_INITSEG records 106..108.
 *
 * Descriptor layout and string indices: work/analysis/usbdesc.md.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY.
 *   wValue and wIndex are unions of the int and its two bytes: the view decides each
 *       compare (int: XRL/JNZ, char: CJNE).
 *   usb_get_descriptor stores 0 to a local it never reads, as the image does at 0x4000.
 *   The langid arm tests the index as a char where the other seven test the int, and the
 *       clamped arms pass setup.wLength = s[0] as the argument (0x4082, 0xA961/0xA96C).
 *   usb_clear_feature tests the long DWC3_EP_TRANSFER_STARTED: the image widens to long
 *       and dwc3_stop_active_transfer reuses the zeros (INC R5).
 *   The descriptor strings are volatile, or C51 keeps bLength in R6:R7 across the compare.
 *   req_set_address tests wValue < 0x80; <= 127 builds another compare.
 *
 * String index 5 reports the length of string 5 but sends the bLength of string 2 when it
 * clamps. The other six arms agree: a vendor copy slip, kept.
 */

#include "ms213x_regs.h"
#include <absacc.h>
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

/* ---- RAM ----------------------------------------------------------------------------
 * Its own is ctl_value0..2 at 0x1167..0x1169 (work/analysis/91). The USB globals, DATA 0x08..0x19,
 * bits 0x14..0x16 and XDATA 0x118E..0x1949, are usb_globals.c's; DATA 0x30..0x37 is
 * uvc_controls.c's; DATA 0x38..0x4B is the DATA overlay group and other modules' segments.
 * The rest lies in other modules' segments, named at each group. */

/* the video streaming IN endpoint's record */
#define VS_EP   (dwc->eps[EP_VIDEO_IN])

/* set when CLEAR_FEATURE(ENDPOINT_HALT) restarted the stream endpoint; the next SET_CUR to
 * the VS interface with alt_video set clears endpoint 7's halt again and drops it */
extern unsigned char xdata vs_halt_clear_again; /* 0x12AE */

#ifdef MS2131_LIB2027
/* 1: housekeeping_and_timer0.c re-enumerates */
#define REENUM_FLAG             0x7F02
#endif

/* UAC 1.0 feature unit: entity 2 is the descriptors' feature unit; 9 and 10 are entity IDs
 * this image's descriptors do not declare. */
#define FU_ENTITY               2
#define FU_ENTITY_9             9
#define FU_ENTITY_10            10

/* String descriptor indexes: iManufacturer, and per speed iProduct, iSerialNumber and the
 * audio IAD's iFunction */
#define USB_DESC_INDEX(w)       ((w) & 0xff)
#define STR_MFG                 1
#define STR_PRODUCT_SS          2
#define STR_SERIAL_SS           3
#define STR_AUDIO_SS            4
#define STR_PRODUCT_USB2        5
#define STR_AUDIO_USB2          6
#define STR_SERIAL_USB2         7
#ifdef MS2131_LIB2027
#define STR_SERIAL_STEP         8
#endif

/* The HID descriptor's distance from the end of the configuration: it is followed by the
 * HID endpoint's descriptor and, at SuperSpeed, that endpoint's companion. */
#define USB_DT_ENDPOINT_SIZE    7
#define USB_DT_SS_EP_COMP_SIZE  6
#define HID_DESC_TAIL_HS        (HID_DT_HID_SIZE + USB_DT_ENDPOINT_SIZE)
#define HID_DESC_TAIL_SS        (HID_DT_HID_SIZE + USB_DT_ENDPOINT_SIZE + USB_DT_SS_EP_COMP_SIZE)

/* The HID IN endpoint's buffer in window B; uvc_stream_start hands 0x7800 to the video
 * endpoint as well. */
#define HID_IN_BUF              0x7800UL

/* descriptor images in M_app_desc's XDATA segment 0x1B8F..0x1C9C, defined in usb_app.c;
 * the strings volatile here only (header) */
extern volatile unsigned char xdata str_mfg[26];                /* 0x1C5D, string 1 */
extern volatile unsigned char xdata str_stock_serial_ss[18];    /* 0x1BC3, string 3 */
extern volatile unsigned char xdata str_stock_serial_usb2[18];  /* 0x1BD5, string 7 */

/* strings in M_2F65's XDATA segment 0x2000..0x268E, defined in hdmi_input.c, which fills
 * them; volatile here only (header) */
extern volatile unsigned char xdata product_name_ss[64];   /* 0x240A, string 2 */
extern volatile unsigned char xdata str_audio_ss[64];      /* 0x2014, string 4 */
extern volatile unsigned char xdata product_name_usb2[64]; /* 0x264A, string 5 */
extern volatile unsigned char xdata str_audio_usb2[64];    /* 0x2054, string 6 */

extern volatile unsigned char code str_langid[];   /* 0x01E0 */
extern unsigned char code dev_qual_desc[10];       /* 0x01FA */
extern unsigned char code bos_desc[22];            /* 0x01E4 */
extern unsigned char code hid_report_vs[54];       /* 0x0225 */
extern unsigned char code hid_report_alt[23];      /* 0x020E */

/* ---- callees ---------------------------------------------------------------------- */

extern unsigned char dwc3_ep0_handle_status(struct setup_packet *pkt);   /* 0x99DC */
extern unsigned char dwc3_ep0_handle_feature(struct setup_packet *pkt, unsigned char set); /* 0xC0E7 */
extern unsigned char __dwc3_gadget_ep_enable(unsigned char epnum, unsigned long action); /* 0x5906 */
extern void ep_stop_active_transfer(unsigned char epnum);                /* 0xF0AD */
extern void uvc_stream_start(unsigned char ep);                          /* 0x4DD6 */
extern unsigned char __dwc3_gadget_ep_disable(unsigned char epnum);      /* 0xD13C */

extern void usb_get_configuration(void);        /* 0xDFE4 */
extern void usb_get_interface(void);            /* 0xCBFE */
extern void cmd_ignore(void);                   /* 0xF11D */
extern void hid_class_request(void);            /* 0xE314 */
extern void class_get_cur_route(void);          /* 0xE912 */
extern void class_get_min_route(void);          /* 0xE931 */
extern void class_get_max_route(void);          /* 0xE950 */
extern void class_get_res_route(void);          /* 0xECD4 */
extern void class_get_len_route(void);          /* 0xF037 */
extern void class_get_info_route(void);         /* 0xF02C */
extern void class_get_def_route(void);          /* 0xECE9 */
extern void set_sel_data_thunk(void);           /* 0xF114 */
extern void hid_class_req(void);                /* 0xEBE5 */
extern void class_set_cur_route(void);          /* 0xE8F3 */

void usb_get_descriptor(void);
void usb_setup(void);
void usb_set_configuration(void);
void usb_set_interface(void);
void usb_clear_feature(void);
void req_set_address(void);
void ep0_setup(void);
void class_get_cur(void);
void uac_get_max(void);
void audio_fu_get_res(void);
void ep0_finish(void);
void audio_fu_get_min(void);
void audio_fu_request(void);
void usb_set_feature(void);
void usb_get_status(void);
void class_reply_0(void);
void class_reply_1(void);
void class_reply_2(void);
#ifdef MS2131_LIB2027
void class_reply_3(void);
#endif

/* 0xD8AC, 59 bytes. UAC 1.0 GET_CUR on the if_ac2 feature unit: mute always reads 0, not
 * muted, whatever SET_CUR stored; any other control replies 1 padded to wLength. */
void class_get_cur(void)
{
    switch (setup.wValue.w >> 8) {
    case UAC_FU_MUTE:
        if (setup.wIndex.w >> 8 == FU_ENTITY_9 || setup.wIndex.w >> 8 == FU_ENTITY)
            ep0_payload[0] = 0;
        if (setup.wIndex.w >> 8 == FU_ENTITY_10)
            ep0_payload[0] = 0;
        portb_write_block(FU_MUTE_LEN, ep0_payload);
        break;
    default:
        ep0_payload[0] = 1;
        portb_write_block(setup.wLength, ep0_payload);
        break;
    }
}

/* 0xE2C0, 42 bytes. UAC 1.0 SET_CUR OUT data stage on if_ac2: read the host's bytes into
 * ep0_payload and store a mute of entity 9 or 2 in UAC_MUTE (0xD09D). Any other control
 * stalls. */
void ep0_finish(void)
{
    portb_read_block_fb(setup.wLength, ep0_payload);
    switch (setup.wValue.w >> 8) {
    case UAC_FU_MUTE:
        if ((setup.wIndex.w >> 8) == FU_ENTITY_9 || (setup.wIndex.w >> 8) == FU_ENTITY)
            XBYTE[UAC_MUTE] = ep0_payload[0];
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* 0xE2EA, 42 bytes. UAC 1.0 GET_MIN on the if_ac2 feature unit (5.2.2.4.3): replies 0
 * (unmuted, 1 byte) for UAC_FU_MUTE, 0x0000 (0 dB, 2 bytes LE) for UAC_FU_VOLUME, and
 * stalls any other control selector. */
void audio_fu_get_min(void)
{
    switch (setup.wValue.w >> 8) {
    case UAC_FU_MUTE:
        ep0_payload[0] = 0;
        portb_write_block(FU_MUTE_LEN, ep0_payload);
        break;
    case UAC_FU_VOLUME:
        ep0_payload[0] = 0;
        ep0_payload[1] = 0;
        portb_write_block(FU_VOLUME_LEN, ep0_payload);
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* 0xDF2B, 47 bytes. UAC 1.0 GET_MAX on the if_ac2 feature unit (5.2.2.4.3): replies 1
 * (muted, 1 byte) for UAC_FU_MUTE, 0x1FFF (+31.996 dB in 1/256 dB units, 2 bytes LE) for
 * UAC_FU_VOLUME, and stalls any other control selector. */
void uac_get_max(void)
{
    switch (setup.wValue.w >> 8) {
    case UAC_FU_MUTE:
        ep0_payload[0] = 1;
        portb_write_block(FU_MUTE_LEN, ep0_payload);
        break;
    case UAC_FU_VOLUME:
        ep0_payload[0] = (unsigned char)FU_VOLUME_MAX;
        ep0_payload[1] = FU_VOLUME_MAX >> 8;
        portb_write_block(FU_VOLUME_LEN, ep0_payload);
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* 0xE1ED, 43 bytes. UAC 1.0 GET_RES on the if_ac2 feature unit (5.2.2.4.3): replies 1
 * (1 byte) for UAC_FU_MUTE, 0x0001 (1/256 dB step, 2 bytes LE) for UAC_FU_VOLUME, and
 * stalls any other control selector. */
void audio_fu_get_res(void)
{
    switch (setup.wValue.w >> 8) {
    case UAC_FU_MUTE:
        ep0_payload[0] = 1;
        portb_write_block(FU_MUTE_LEN, ep0_payload);
        break;
    case UAC_FU_VOLUME:
        ep0_payload[0] = 1;
        ep0_payload[1] = 0;
        portb_write_block(FU_VOLUME_LEN, ep0_payload);
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* One byte per removed control (header). Declared out of name order: ?C_INITSEG order. */
static unsigned char xdata ctl_value0 = 0x00;
static unsigned char xdata ctl_value2 = 0xA0;
static unsigned char xdata ctl_value1 = 0x06;

/* REMOVED BY THE LINKER: a site of 0xA98B, the (wLength, ep0_payload) arm. Evidence: where
 * 0xA98B sits in the segment needs five to seven sites and the image holds two; without
 * this one the block is not cut (header). Only that arm's four argument loads are in the
 * image; the test, the other arm and the R3 load above the test are chosen. */
void class_reply_0(void)
{
    if (setup.wValue.b.hi == 1)
        portb_write_block(1, &ctl_value0);
    else
        portb_write_block(setup.wLength, ep0_payload);
}

/* REMOVED BY THE LINKER: a site of 0xA98B, as class_reply_0. */
void class_reply_1(void)
{
    if (setup.wValue.b.hi == 1)
        portb_write_block(1, &ctl_value1);
    else
        portb_write_block(setup.wLength, ep0_payload);
}

/* REMOVED BY THE LINKER: a site of 0xA98B, as class_reply_0. */
void class_reply_2(void)
{
    if (setup.wValue.b.hi == 1)
        portb_write_block(1, &ctl_value2);
    else
        portb_write_block(setup.wLength, ep0_payload);
}

#ifdef MS2131_LIB2027
/* REMOVED BY THE LINKER, lib only: a fourth site of the (wLength, ep0_payload) block. With
 * three, lib's string 3 block outsaves it and the two swap. Its byte is not determined: any
 * XDATA byte builds the same. */
void class_reply_3(void)
{
    if (setup.wValue.b.hi == 1)
        portb_write_block(1, &ctl_value0);
    else
        portb_write_block(setup.wLength, ep0_payload);
}
#endif

/* 0xE7B0, 34 bytes. UAC 1.0 class requests to a feature unit with mute and volume.
 * SET_CUR is accepted here and completed in ep0_finish. dev_cfg_defaults sets if_ac2 to
 * USB_IF_NONE, so in this build only a request to interface 0xFF comes here. */
void audio_fu_request(void)
{
    switch (setup.bRequest) {
    case UAC_SET_CUR: break;
    case UAC_GET_CUR: class_get_cur();    break;
    case UAC_GET_MIN: audio_fu_get_min(); break;
    case UAC_GET_MAX: uac_get_max();      break;
    case UAC_GET_RES: audio_fu_get_res(); break;
    default:          ep0_stall = 1;      break;
    }
}

/* 0xF0E3, 6 bytes. USB 2.0 9.4.5 GET_STATUS, Linux's dwc3_ep0_handle_status. 0xA9D5 is
 * the constant generic pointer to setup, shared with the two feature requests. */
void usb_get_status(void)
{
    dwc3_ep0_handle_status(&setup);
}

/* 0xA691, 149 bytes. USB 2.0 9.4.1 CLEAR_FEATURE. ENDPOINT_HALT on the bulk video IN
 * endpoint while the stream runs stops the transfer and restarts the stream (setting
 * vs_halt_clear_again so the next VS SET_CUR clears halt once more); anything else goes
 * to dwc3_ep0_handle_feature with set = 0, as in Linux. */
void usb_clear_feature(void)
{
    if ((dev_config.ep_num[EP_NUM_VIDEO] | USB_DIR_IN) == setup.wIndex.b.lo
        && (setup.bmRequestType & USB_RECIP_MASK) == USB_RECIP_ENDPOINT
        && (VS_EP.flags & DWC3_EP_TRANSFER_STARTED) && stream_live == 1
        && dev_config.stream_gate == 0) {
        vs_halted = 1;
        dwc3_stop_active_transfer(EP_VIDEO_IN, 1, 0);
        XBYTE[ISO_PKT_SIZE16] = 0x80;       /* 0xF12A: set on every video stop; bit 7 unknown */
        VS_EP.resource_index = 0;
        VS_EP.trb_enqueue = 0;
        VS_EP.flags &= ~DWC3_EP_END_TRANSFER_PENDING;
        VS_EP.flags &= ~DWC3_EP_TRANSFER_STARTED;
    } else if (dwc3_ep0_handle_feature(&setup, 0)) {
        ep0_stall = 1;
    }
    if (vs_halted) {
        __dwc3_gadget_ep_set_halt(EP_VIDEO_IN, 0);
        uvc_stream_start(EP_VIDEO_IN);
        vs_halt_clear_again = 1;
        int1_tick_count = 0;
        XBYTE[ISO_PKT_SIZE16] = 0;
        vs_halted = 0;
    }
}

/* 0xEF1D, 14 bytes. USB 2.0 9.4.9 SET_FEATURE, Linux's dwc3_ep0_handle_feature(set=1). */
void usb_set_feature(void)
{
    if (dwc3_ep0_handle_feature(&setup, 1))
        ep0_stall = 1;
}

/* 0xAD78, 130 bytes. USB 2.0 9.4.6 SET_ADDRESS, Linux's dwc3_ep0_set_address: writes the
 * 7-bit device address into DCFG.DevAddr[9:3]. The shift is on the masked int (a char
 * widened to int folds into MUL AB), and the compound or makes C51 save the long across
 * it with PUSH R0..R3. */
void req_set_address(void)
{
    unsigned long v;

    if (setup.bmRequestType == 0 && setup.wValue.w < 0x80) {   /* 7-bit address 0..127 */
        v = reg_read32_b(DWC3_DCFG);
        v = v & ~DWC3_DCFG_DEVADDR_MASK;
        v |= DWC3_DCFG_DEVADDR(setup.wValue.w & 0x00ff);
        reg_write32_b(DWC3_DCFG, v);
        v = reg_read32_b(DWC3_DCFG);        /* readback barrier after DCFG write */
        usb_state = USB_STATE_ADDRESS;
    } else {
        ep0_stall = 1;
    }
}

/* 0x4000, 648 bytes. USB 2.0/3.x 9.4.3 GET_DESCRIPTOR (work/analysis/usbdesc.md).
 * Device recipient: device, configuration, string, qualifier, other speed, and BOS.
 * Interface recipient: the HID class descriptor and one of two HID report descriptors.
 * Every arm ends in the same tail call, which C51 cross jumps into one LJMP.
 * The source case order 1, 2, 3, 6, 7, 15 is read off the test chain, which C51 emits
 * with the first case last. */
void usb_get_descriptor(void)
{
    unsigned int sent;
#ifdef MS2131_LIB2027
    unsigned int digit;     /* a function scope int lands in R6:R7; a char keeps a copy in R7 */
#endif

    sent = 0;

    if (setup.bmRequestType == (USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE)) {
        switch (setup.wValue.b.hi) {
        case USB_DT_DEVICE:             /* 18 B device descriptor (SS bcdUSB 3.20 / HS 2.00) */
            if (setup.wLength > USB_DT_DEVICE_SIZE)
                setup.wLength = USB_DT_DEVICE_SIZE;
            if (dwc->speed == USB_SPEED_SUPER)
                portb_write_block(setup.wLength, device_desc_ss);
            else
                portb_write_block(setup.wLength, device_desc_hs);
            break;

        case USB_DT_CONFIG:             /* active staged config_desc (usb_config_desc_load) */
            if (setup.wValue.b.lo > 1) {
                ep0_stall = 1;
                return;
            }
            if (config_length < setup.wLength)
                setup.wLength = config_length;
            portb_write_block(setup.wLength, config_desc);
            break;

        case USB_DT_STRING:             /* index 0: LANGID 0x0409; 1..7: UTF-16LE strings */
            if (setup.wValue.b.lo == 0) {
                if (setup.wLength <= str_langid[0]) {
                    portb_write_block(setup.wLength, str_langid);
                } else {
                    portb_write_block(setup.wLength = str_langid[0], str_langid);
                }
            } else if (setup.wIndex.w > 0) { /* USB 2.0 9.4.3: non-zero wIndex (LANGID) required */
                if (USB_DESC_INDEX(setup.wValue.w) == STR_MFG) {
                    if (setup.wLength <= str_mfg[0]) {
                        portb_write_block(setup.wLength, str_mfg);
                    } else {
                        portb_write_block(setup.wLength = str_mfg[0], str_mfg);
                    }
                    return;
                }
                if (USB_DESC_INDEX(setup.wValue.w) == STR_PRODUCT_SS) {
                    if (setup.wLength <= product_name_ss[0]) {
                        portb_write_block(setup.wLength, product_name_ss);
                    } else {
                        portb_write_block(setup.wLength = product_name_ss[0],
                                          product_name_ss);
                    }
                    return;
                }
                if (USB_DESC_INDEX(setup.wValue.w) == STR_SERIAL_SS) {
                    if (setup.wLength <= str_stock_serial_ss[0]) {
                        portb_write_block(setup.wLength, str_stock_serial_ss);
                    } else {
                        portb_write_block(setup.wLength = str_stock_serial_ss[0],
                                          str_stock_serial_ss);
                    }
                    return;
                }
                if (USB_DESC_INDEX(setup.wValue.w) == STR_AUDIO_SS) {
                    if (setup.wLength <= str_audio_ss[0]) {
                        portb_write_block(setup.wLength, str_audio_ss);
                    } else {
                        portb_write_block(setup.wLength = str_audio_ss[0], str_audio_ss);
                    }
                    return;
                }
                if (USB_DESC_INDEX(setup.wValue.w) == STR_PRODUCT_USB2) {
                    if (setup.wLength <= product_name_usb2[0]) {
                        portb_write_block(setup.wLength, product_name_usb2);
                    } else {
                        /* Vendor copy slip: clamps length to product_name_ss[0] instead of usb2 */
                        setup.wLength = product_name_usb2[0];
                        portb_write_block(product_name_ss[0], product_name_usb2);
                    }
                    return;
                }
                if (USB_DESC_INDEX(setup.wValue.w) == STR_AUDIO_USB2) {
                    if (setup.wLength <= str_audio_usb2[0]) {
                        portb_write_block(setup.wLength, str_audio_usb2);
                    } else {
                        portb_write_block(setup.wLength = str_audio_usb2[0],
                                          str_audio_usb2);
                    }
                    return;
                }
                if (USB_DESC_INDEX(setup.wValue.w) == STR_SERIAL_USB2) {
                    if (setup.wLength <= str_stock_serial_usb2[0]) {
                        portb_write_block(setup.wLength, str_stock_serial_usb2);
                    } else {
                        portb_write_block(setup.wLength = str_stock_serial_usb2[0],
                                          str_stock_serial_usb2);
                    }
                    return;
                }
#ifdef MS2131_LIB2027
                /* lib: index 8 steps string 3's third character, a decimal digit, and
                 * returns string 3 (work/analysis/usbdesc.md sec 4.3) */
                if (USB_DESC_INDEX(setup.wValue.w) == STR_SERIAL_STEP) {
                    digit = str_stock_serial_ss[2] + 1;
                    str_stock_serial_ss[2] = digit % 10 + '0';
                    if (setup.wLength <= str_stock_serial_ss[0]) {
                        portb_write_block(setup.wLength, str_stock_serial_ss);
                    } else {
                        portb_write_block(setup.wLength = str_stock_serial_ss[0],
                                          str_stock_serial_ss);
                    }
                    return;
                }
#endif
                ep0_stall = 1;
            } else {
                ep0_stall = 1;
            }
            break;

        case USB_DT_DEVICE_QUALIFIER:   /* 10 B USB 2.0 device qualifier */
            portb_write_block(sizeof(dev_qual_desc), dev_qual_desc);
            break;

        case USB_DT_OTHER_SPEED_CONFIG: /* 34 B HID-only other-speed descriptor */
            if (setup.wValue.b.lo > 1) {
                ep0_stall = 1;
                return;
            }
            portb_write_block(setup.wLength, other_speed_cfg);
            break;

        case USB_DT_BOS:                /* 22 B Binary Object Store (SS only, usbdesc.md 6) */
            if (dwc->speed != USB_SPEED_SUPER) {
                ep0_stall = 1;
                return;
            }
            if (setup.wLength > sizeof(bos_desc))
                setup.wLength = sizeof(bos_desc);
            portb_write_block(setup.wLength, bos_desc);
            break;

        default:
            ep0_stall = 1;
            break;
        }
    } else if (setup.bmRequestType == (USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE)) {
        switch (setup.wValue.b.hi) {
        case HID_DT_HID:                /* 9 B HID descriptor sliced from tail of config_desc */
            if (dwc->speed == USB_SPEED_SUPER)
                portb_write_block(HID_DT_HID_SIZE, &config_desc[config_length - HID_DESC_TAIL_SS]);
            else
                portb_write_block(HID_DT_HID_SIZE, &config_desc[config_length - HID_DESC_TAIL_HS]);
            break;

        case HID_DT_REPORT:             /* 54 B multi-ID (hid_only) vs 23 B bare 8 B report */
            if (dev_config.if_hid_only == setup.wIndex.b.lo && hid_only)
                portb_write_block(sizeof(hid_report_vs), hid_report_vs);
            else
                portb_write_block(sizeof(hid_report_alt), hid_report_alt);
            break;
        }
    } else {
        ep0_stall = 1;
    }
}

/* 0x819F, 247 bytes. USB 2.0 9.4.7 SET_CONFIGURATION, Linux's dwc3_ep0_set_config.
 * Configuration 0 disables the four endpoints. Configuration 1 clears DCTL's U1/U2 accept
 * bits, which Linux sets here, enables the video and audio endpoints, restarts the video
 * stream when needed and arms the HID IN endpoint with one HID_MAXPACKET TRB. The
 * configuration number is tested through the int cast first, so the usb_state test comes
 * first and the byte stays in R7. */
void usb_set_configuration(void)
{
    unsigned long st;

    if (usb_state == USB_STATE_DEFAULT || (unsigned char)setup.wValue.w > 1) {
        ep0_stall = 1;
        return;
    }
    if ((unsigned char)setup.wValue.w == 0) {
        usb_state = USB_STATE_ADDRESS;
        __dwc3_gadget_ep_disable(EP_VIDEO_IN);
        __dwc3_gadget_ep_disable(EP_AUDIO_IN);
        __dwc3_gadget_ep_disable(EP_AUDIO_OUT);
        __dwc3_gadget_ep_disable(EP_HID_IN);
        return;
    }
    if (setup.wValue.b.lo == 1) {
        st = reg_read32_b(dwc->regs + DWC3_DCTL);
        st &= ~(DWC3_DCTL_ACCEPTU1ENA | DWC3_DCTL_ACCEPTU2ENA);
        reg_write32_b(dwc->regs + DWC3_DCTL, st);
        usb_state = USB_STATE_CONFIGURED;
#ifdef MS2131_LIB2027
        /* lib: configured below SuperSpeed while reenum_if_usb2 is set: re-enumerate */
        if (dwc->speed != USB_SPEED_SUPER && reenum_if_usb2) {
            reenum_if_usb2 = 0;
            XBYTE[REENUM_FLAG] = 1;
            return;
        }
#endif
        __dwc3_gadget_ep_enable(EP_VIDEO_IN, 0);
        __dwc3_gadget_ep_enable(EP_AUDIO_IN, 0);
        __dwc3_gadget_ep_enable(EP_AUDIO_OUT, 0);
        if (alt_video == 0 || stream_live == 0) {
            __dwc3_gadget_ep_set_halt(EP_VIDEO_IN, 0);
            uvc_stream_start(EP_VIDEO_IN);
            alt_video = 1;
            XBYTE[ISO_PKT_SIZE16] = 0;
        }
        __dwc3_gadget_ep_enable(EP_HID_IN, 0);
        __dwc3_prepare_one_trb(EP_HID_IN, HID_IN_BUF, HID_MAXPACKET, 0, 0, 0, 0, 0);
        return;
    }
    ep0_stall = 1;
}

/* 0xA42A, 156 bytes. USB 2.0 9.4.10 SET_INTERFACE, which Linux hands to the function driver.
 * On the video streaming interface with the isochronous gate set: from alt 0, latch the alt
 * and stop the video transfer (stream_state_sync restarts it); between non zero alts at high
 * speed, write that alt's wMaxPacketSize from vs_maxpacket into the endpoint and reconfigure
 * it. The two audio streaming interfaces latch the alt and stop their endpoint when it drops
 * to 0. */
void usb_set_interface(void)
{
    if (dev_config.if_vs == setup.wIndex.b.lo) {
        if (alt_video == 0) {
            if (dev_config.stream_gate != 0) {
                alt_video = setup.wValue.b.lo;
                dwc3_stop_active_transfer(EP_VIDEO_IN, 1, 1);
                VS_EP.resource_index = 0;
                VS_EP.trb_enqueue = 0;
                VS_EP.flags = 0;
            }
        } else {
            if (dev_config.stream_gate != 0 && dwc->speed == USB_SPEED_HIGH
                && VS_EP.type == USB_ENDPOINT_XFER_ISOC) {
                VS_EP.maxpacket = vs_maxpacket[alt_video - 1];
                __dwc3_gadget_ep_enable(EP_VIDEO_IN, DWC3_DEPCFG_ACTION_MODIFY);
            }
        }
    } else if (dev_config.if_as_in == setup.wIndex.b.lo) {
        alt_aud = setup.wValue.b.lo;
        if (alt_aud == 0)
            ep_stop_active_transfer(EP_AUDIO_IN);
    } else if (dev_config.if_as_out == setup.wIndex.b.lo) {
        alt_aud = setup.wValue.b.lo;
        if (alt_aud == 0)
            ep_stop_active_transfer(EP_AUDIO_OUT);
    }
}

/* 0x89DD, 219 bytes. EP0 SETUP dispatcher: USB 2.0/3.x ch9 standard requests (Linux's
 * dwc3_ep0_std_request) and class requests routed by interface (HID / FS fallback, if_ac2
 * feature unit, or UVC/UAC class GET/SET table). Both switches are dense jump tables;
 * SET_SEL and SET_ISOCH_DELAY are peeled off ahead of the standard one. Every arm is a
 * tail call. */
void usb_setup(void)
{
    if ((setup.bmRequestType & USB_TYPE_MASK) == USB_TYPE_STANDARD) {
        /* USB 2.0/3.x ch9 standard device/interface/endpoint requests */
        switch (setup.bRequest) {
        case USB_REQ_GET_STATUS:        usb_get_status();        break;
        case USB_REQ_SET_FEATURE:       usb_set_feature();       break;
        case USB_REQ_CLEAR_FEATURE:     usb_clear_feature();     break;
        case USB_REQ_SET_ADDRESS:       req_set_address();       break;
        case USB_REQ_GET_DESCRIPTOR:    usb_get_descriptor();    break;
        case USB_REQ_GET_CONFIGURATION: usb_get_configuration(); break;
        case USB_REQ_SET_CONFIGURATION: usb_set_configuration(); break;
        case USB_REQ_GET_INTERFACE:     usb_get_interface();     break;
        case USB_REQ_SET_INTERFACE:     usb_set_interface();     break;
        case USB_REQ_SET_SEL:           break;  /* USB 3.0 9.4.12: 6 B data stage in ep0_setup */
        case USB_REQ_SET_ISOCH_DELAY:   cmd_ignore();            break; /* USB 3.0 9.4.11: ignored */
        default:                        ep0_stall = 1;           break;
        }
    } else if (setup.bmRequestType & USB_TYPE_CLASS) {
        /* Class requests: HID (or FS fallback, where only HID-only config exists),
         * secondary AC feature unit (if_ac2), or UVC/UAC interface routers (0x81..0x87). */
        if (dev_config.if_hid == setup.wIndex.b.lo || dwc->speed == USB_SPEED_FULL) {
            hid_class_request();
        } else if (dev_config.if_hid_only == setup.wIndex.b.lo && hid_only) {
            hid_class_request();
        } else if (dev_config.if_ac2 == setup.wIndex.b.lo) {
            audio_fu_request();
        } else {
            switch (setup.bRequest) {
            case UAC_SET_CUR:  break;                  /* OUT data stage handled in ep0_setup */
            case UAC_GET_CUR:  class_get_cur_route();  break;
            case UAC_GET_MIN:  class_get_min_route();  break;
            case UAC_GET_MAX:  class_get_max_route();  break;
            case UAC_GET_RES:  class_get_res_route();  break;
            case UVC_GET_INFO: class_get_info_route(); break;
            case UVC_GET_LEN:  class_get_len_route();  break;
            case UVC_GET_DEF:  class_get_def_route();  break;
            default:           ep0_stall = 1;          break;
            }
        }
    }
}

/* 0xB519, 114 bytes. An OUT data stage is done (dwc3_ep0_complete_data, 0xEB5A): take
 * SET_SEL's payload, a HID class request's, or a SET_CUR's. A one case switch on SET_SEL
 * is what gives ADD A,#0D0H; the two routing tests with the same body are separate ifs,
 * which gives CJNE A,#02H / SJMP rather than XRL / JZ. */
void ep0_setup(void)
{
    if ((setup.bmRequestType & USB_TYPE_MASK) == USB_TYPE_STANDARD) {
        switch (setup.bRequest) {
        case USB_REQ_SET_SEL:
            set_sel_data_thunk();
            break;
        }
        return;
    }
    if ((setup.bmRequestType & USB_TYPE_CLASS) == 0)
        return;
    if (dev_config.if_hid == setup.wIndex.b.lo || dwc->speed == USB_SPEED_FULL) {
        hid_class_req();
        return;
    }
    if (dev_config.if_hid_only == setup.wIndex.b.lo && hid_only) {
        hid_class_req();
        return;
    }
    switch (setup.bRequest) {
    case UAC_SET_CUR:
        if (dev_config.stream_gate == 0 && dev_config.if_vs == setup.wIndex.b.lo) {
            if (alt_video == 0)
                alt_video = 1;
            else if (vs_halt_clear_again == 1) {
                __dwc3_gadget_ep_set_halt(EP_VIDEO_IN, 0);
                vs_halt_clear_again = 0;
            }
        }
        class_set_cur_route();
        if (dev_config.if_ac2 == setup.wIndex.b.lo)
            ep0_finish();
        ep0_stall = 0;
        break;
    }
}
