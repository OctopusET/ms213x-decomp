/* GUESS: the S object usb_ep0_control.c, common (work/link/b31s/groups.txt). Members in
 * definition order; of them only those b31s-cal places EXACT, WEAK or RELOC
 * (work/decomp/b31s/cal.tsv), copied from src/ms2131 (usb_ep0_control.c, uvc_uac_requests.c,
 * vendor_cmd_channel.c, edid_load_vc_info.c, pin_mux_select.c, uvc_interface_route.c,
 * frame_rate_mode.c). */
#include <absacc.h>
#include <intrins.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"
#include "dwc3.h"
#include "usb.h"

/* INFERRED a module of their own (work/analysis/91: a module's records one run, ties of equal
 * size in input order): the records lie after vendor_cmd_channel.c's 47 to 50 and before
 * housekeeping_and_timer0.c's 53, and dwc3_gadget.c's frames lie ahead of usb_device_ctrl.c's
 * (record 23) in every tie. */
/* GUESS which object it is: usb_set_interface, usb_clear_feature (usb_ep0_control.c),
 * usb_get_interface and streamer_sfr_mode read them, no dwc3_gadget.c function does. */
/* MEASURED S keeps the video streaming alternate setting in 0x1EA2: usb_set_interface stores
 * wValue there (C:6CA7) and usb_get_interface returns it (C:796D); MS2131's dwc3_reserved,
 * which no MS2131 code reads. */
/* INFERRED the name sorts first: vs_alt sums to 14, vs_halted to 65 (work/analysis/91). */

unsigned char xdata vs_alt = 0;
unsigned char xdata vs_halted = 0;

/* the video streaming IN endpoint's record */
#define VS_EP   (dwc->eps[EP_VIDEO_IN])

/* set when CLEAR_FEATURE(ENDPOINT_HALT) restarted the stream endpoint */
extern unsigned char xdata vs_halt_clear_again;

/* MEASURED 0x3F02 on S (C:48C1 MOV DPTR,#3F02H; note 97 s2), MS2131 0x7F02: 1 asks
 * housekeeping_and_timer0.c to re-enumerate */
#define REENUM_FLAG             0x3F02

/* MEASURED the HID IN endpoint's buffer in window B at 0x7400 on S (C:491C, the long
 * 00007400H), MS2131 0x7800; uvc_stream_start hands it to the video endpoint as well */
#define HID_IN_BUF              0x7400UL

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

/* The HID descriptor's distance from the end of the configuration: it is followed by the
 * HID endpoint's descriptor and, at SuperSpeed, that endpoint's companion. */
#define USB_DT_ENDPOINT_SIZE    7
#define USB_DT_SS_EP_COMP_SIZE  6
#define HID_DESC_TAIL_HS        (HID_DT_HID_SIZE + USB_DT_ENDPOINT_SIZE)
#define HID_DESC_TAIL_SS        (HID_DT_HID_SIZE + USB_DT_ENDPOINT_SIZE + USB_DT_SS_EP_COMP_SIZE)

/* descriptor images and strings, defined in usb_app.c and hdmi_input.c; volatile here only
 * (src/ms2131's header) */
extern volatile unsigned char xdata str_mfg[26];                /* string 1 */
extern volatile unsigned char xdata str_stock_serial_ss[18];    /* string 3 */
extern volatile unsigned char xdata str_stock_serial_usb2[18];  /* string 7 */
extern volatile unsigned char xdata product_name_usb3_str2[64]; /* string 2 */
extern volatile unsigned char xdata str_audio_ss[64];           /* string 4 */
extern volatile unsigned char xdata product_name_usb2[64];      /* string 5 */
extern volatile unsigned char xdata str_audio_usb2[64];         /* string 6 */

/* MEASURED in block A, C:0343-1399: usb_get_descriptor's EXACT row binds them there */
extern volatile unsigned char code str_langid[];
extern unsigned char code dev_qual_desc[10];
extern unsigned char code bos_desc[22];
extern unsigned char code hid_report_vs[54];
extern unsigned char code hid_report_alt[23];

/* ---- callees ---------------------------------------------------------------------- */

extern unsigned char dwc3_ep0_handle_status(struct setup_packet *pkt);
extern unsigned char dwc3_ep0_handle_feature(struct setup_packet *pkt, unsigned char set);

extern unsigned char __dwc3_gadget_ep_enable(unsigned char epnum, unsigned long action);
extern unsigned char __dwc3_gadget_ep_disable(unsigned char epnum);
extern unsigned char __dwc3_gadget_kick_transfer(unsigned char epnum);
extern void uvc_stream_start(unsigned char ep);
extern unsigned char xdata reenum_if_usb2;      /* usb_globals.c */

void usb_get_configuration(void);
void usb_get_interface(void);
void cmd_ignore(void);
void class_get_cur_route(void);
void class_get_min_route(void);
void class_get_max_route(void);
void class_get_res_route(void);
void class_get_len_route(void);
void class_get_info_route(void);
void class_get_def_route(void);

extern void hid_feature_in(void);
extern void ep0_send_status(void);              /* sends the 8 byte command block */
extern void wvalue_high_store(void);            /* hid_idle_4ms = wValue >> 8 */
extern void hid_get_idle(void);
extern void set_sel_data_thunk(void);
void hid_class_req(void);
extern void class_set_cur_route(void);

extern void ep_stop_active_transfer(unsigned char epnum);
/* GUESS the names of the bank 1 audio routines usb_set_interface calls through slots 44, 48,
 * 49 and 50 (C:0220, C:0234, C:0239, C:023E), by what they write (work/scratch/s14/U3). */
extern void audio_in_rate_set(unsigned long rate);
extern void audio_in_enable(unsigned char on);
extern void audio_in_format_set(unsigned char channels, unsigned char bits);
extern void audio_out_apply(void);

void usb_get_descriptor(void);
void hid_class_request(void);
void usb_setup(void);
void usb_set_configuration(void);
void usb_set_interface(void);
extern void dev_cfg_alt_set(struct dev_cfg *cfg, unsigned char in_alt, unsigned char out_alt);
void usb_clear_feature(void);
void req_set_address(void);
void class_get_cur(void);
void uac_get_max(void);
void audio_fu_get_res(void);
void ep0_finish(void);
void audio_fu_get_min(void);
void audio_fu_request(void);
void usb_set_feature(void);
void usb_get_status(void);
void ep0_setup(void);
void video_path_stop(void);

/* wIndex high byte: the entity IDs of the VideoControl descriptor (usbdesc.md 7.1) */
#define VC_ENTITY_INTERFACE     0       /* the interface itself */
#define VC_ENTITY_PU            2       /* processing unit, bmControls 0x000F */
#define PU_MAX                  100
#define PU_LEN                  2       /* wBrightness and the others are two bytes */

/* The vendor command block the host writes and every case reads, XDATA 0x12C2 (MS2131
 * 0x12B4). */
extern unsigned char xdata cmd_buf[8];

void vendor_cmd_exec(void);
extern void uvc_vs_get(void);

void vc_get_max(void);
void ac_get_max(void);

extern void vc_get_res(void);
extern void uvc_vc_get_info(void);
extern void uvc_pu_get_def(void);
extern void uac_get_res(void);

extern void vc_get_min(void);
extern void ac_get_min(void);

extern void uvc_vc_get_cur(void);
extern void uac_get_cur(void);

#define USB_CFG_NUM_INTERFACES  4       /* bNumInterfaces' offset in the configuration */

/* MEASURED usb_ep0_control.c's CODE LARGE OPTIMIZE(9,SPEED) builds hid_class_req the same
 * (work/scratch/s14/U3): the bytes do not tell its object. */

extern void hid_feature_out(void);
extern void vendor_cmd_receive(void);           /* C:4FCF */

extern void vc_get_len(void);

/* Forward prototypes for b31s address-order definitions */
void vendor_cmd_receive(void);
void wvalue_high_store(void);

/* MEASURED C:000A, 1 B. MS2131 cmd_ignore.c:cmd_ignore */
/* USB 3.0 9.4.11 SET_ISOCH_DELAY (0x31) handler: acknowledged and ignored (no-op RET). */
void cmd_ignore(void)
{
}

/* MEASURED C:42E4, 613 B. MS2131 usb_ep0_control.c:usb_get_descriptor, edited: S picks the HID
 * report descriptor by link speed, the 54 byte one unless at full speed, and sets wLength to
 * the length it sent (C:4523: dwc->speed XRL 2, then MOV 0EH,#0 and MOV 0FH,#36H or #17H),
 * where MS2131 sends the 54 byte one on the HID only interface in HID only mode; the copied
 * text misses at C:4523, item 396/414. String 2 is product_name_usb3_str2, MS2131's
 * product_name_ss renamed so that hdmi_input.c's XDATA sorts as the image's (0x264D). */
/* ---- MS2131 0x4000, 648 bytes. USB 2.0/3.x 9.4.3 GET_DESCRIPTOR (work/analysis/usbdesc.md).
 * Device recipient: device, configuration, string, qualifier, other speed and BOS. Interface
 * recipient: the HID descriptor and one of two report descriptors. Every arm ends in the same
 * tail call, which C51 cross jumps into one LJMP. The source case order 1, 2, 3, 6, 7, 15 is
 * read off the test chain, which C51 emits with the first case last. The local sent is stored
 * and never read, as in MS2131. */
void usb_get_descriptor(void)
{
    unsigned int sent;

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
                    if (setup.wLength <= product_name_usb3_str2[0]) {
                        portb_write_block(setup.wLength, product_name_usb3_str2);
                    } else {
                        portb_write_block(setup.wLength = product_name_usb3_str2[0],
                                          product_name_usb3_str2);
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
                        /* Vendor copy slip: sends product_name_usb3_str2[0] bytes instead of usb2[0] */
                        setup.wLength = product_name_usb2[0];
                        portb_write_block(product_name_usb3_str2[0], product_name_usb2);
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
                ep0_stall = 1;
            } else {
                ep0_stall = 1;
            }
            break;

        case USB_DT_DEVICE_QUALIFIER:   /* 10 B USB 2.0 device qualifier */
            portb_write_block(sizeof(dev_qual_desc), dev_qual_desc);
            break;

        case USB_DT_OTHER_SPEED_CONFIG: /* HID-only other-speed descriptor */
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

        case HID_DT_REPORT:             /* S: 54 B multi-ID (HS/SS) vs 23 B bare 8 B report (FS) */
            if (dwc->speed != USB_SPEED_FULL) {
                portb_write_block(sizeof(hid_report_vs), hid_report_vs);
                setup.wLength = sizeof(hid_report_vs);
            } else {
                portb_write_block(sizeof(hid_report_alt), hid_report_alt);
                setup.wLength = sizeof(hid_report_alt);
            }
            break;
        }
    } else {
        ep0_stall = 1;
    }
}

/* MEASURED C:47B3, 28 B. MS2131 hdmi_rx_status_regs.c:class_get_cur_route */
/* ---------------------------------------------------------------- MS2131 0xE912, 31 bytes
 * GET_CUR, slot 0 of usb_setup's class table (0x8AA0): VideoControl, VideoStreaming or
 * AudioControl by the interface in the low byte of wIndex. else-if, not three ifs: the
 * first two arms tail jump, which C51 does only when nothing follows them. */
void class_get_cur_route(void)
{
    if (dev_config.if_vc == (unsigned char)setup.wIndex.w)
        uvc_vc_get_cur();
    else if (dev_config.if_vs == (unsigned char)setup.wIndex.w)
        uvc_vs_probe_reply();
    else if (dev_config.if_ac == (unsigned char)setup.wIndex.w)
        uac_get_cur();
}

/* MEASURED C:47E4, 5 B. MS2131 usb_ep0_control.c:usb_get_status */
/* GET_STATUS, Linux's dwc3_ep0_handle_status. 0xA9D5 is the constant generic pointer to
 * setup, shared with the two feature requests. */
void usb_get_status(void)
{
    dwc3_ep0_handle_status(&setup);
}

/* MEASURED C:484D, 233 B. MS2131 usb_ep0_control.c:usb_set_configuration, its MS2131_LIB2027
 * side (the re-enumeration below SuperSpeed, C:48B5-48C6), edited: the video stream restarts
 * only with stream_gate clear (C:48F6 MOV DPTR,#119DH), and the HID IN TRB is kicked (C:4930
 * LJMP __dwc3_gadget_kick_transfer) */
/* ---- MS2131 0x819F, 247 bytes.
 * SET_CONFIGURATION, Linux's dwc3_ep0_set_config. Configuration 0 disables the four
 * endpoints. Configuration 1 clears DCTL's U1/U2 accept bits, which Linux sets here,
 * enables the video and audio endpoints, restarts the video stream when needed and arms the
 * HID IN endpoint with one HID_MAXPACKET TRB. The configuration number is tested through
 * the int cast first, so the usb_state test comes first and the byte stays in R7. */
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
        /* lib: configured below SuperSpeed while reenum_if_usb2 is set: re-enumerate */
        if (dwc->speed != USB_SPEED_SUPER && reenum_if_usb2) {
            reenum_if_usb2 = 0;
            XBYTE[REENUM_FLAG] = 1;
            return;
        }
        __dwc3_gadget_ep_enable(EP_VIDEO_IN, 0);
        __dwc3_gadget_ep_enable(EP_AUDIO_IN, 0);
        __dwc3_gadget_ep_enable(EP_AUDIO_OUT, 0);
        if ((alt_video == 0 || stream_live == 0) && dev_config.stream_gate == 0) {
            __dwc3_gadget_ep_set_halt(EP_VIDEO_IN, 0);
            uvc_stream_start(EP_VIDEO_IN);
            alt_video = 1;
            XBYTE[ISO_PKT_SIZE16] = 0;
        }
        __dwc3_gadget_ep_enable(EP_HID_IN, 0);
        __dwc3_prepare_one_trb(EP_HID_IN, HID_IN_BUF, HID_MAXPACKET, 0, 0, 0, 0, 0);
        __dwc3_gadget_kick_transfer(EP_HID_IN);
        return;
    }
    ep0_stall = 1;
}

/* MEASURED C:4FCF, 8 B. MS2131 vendor_cmd_channel.c:vendor_cmd_receive */
/* ------------------------------------------------------------------ MS2131 0xEF93, 13 bytes
 * The SET_REPORT fallback of 0xEBE5: read wLength bytes from endpoint 0 into cmd_buf and run
 * them. A member by its own bytes: LCALL 0x48EA, the generic pointer to cmd_buf this segment
 * lifts, then LJMP 0x2039. */
void vendor_cmd_receive(void)
{
    portb_read_block_fb(setup.wLength, cmd_buf);
    vendor_cmd_exec();
}

/* MEASURED C:504F, 30 B. MS2131 get_min_route.c:class_get_min_route */
/* MS2131 0xE931. usb_setup indexes a seven entry LJMP table at 0x8A8B with bRequest - 0x81; slot 1
 * is GET_MIN. The request goes to the handler of the interface wIndex names. An if / else
 * if chain: only the last arm is a call, the first two are tail calls (work/analysis/41). */
void class_get_min_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)      vc_get_min();
    else if (dev_config.if_vs == setup.wIndex.b.lo) uvc_vs_probe_reply();
    else if (dev_config.if_ac == setup.wIndex.b.lo) ac_get_min();
}

/* MEASURED C:506D, 203 B. MS2131 usb_ep0_control.c:usb_setup */
/* The SETUP dispatcher, Linux's dwc3_ep0_std_request for standard requests, then the class
 * requests by interface: HID, the audio feature unit, else UVC/UAC by bRequest. Both
 * switches are dense jump tables; SET_SEL and SET_ISOCH_DELAY are peeled off ahead of the
 * standard one. Every arm is a tail call. */
void usb_setup(void)
{
    if ((setup.bmRequestType & USB_TYPE_MASK) == USB_TYPE_STANDARD) {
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
        case USB_REQ_SET_SEL:           break;  /* data stage in ep0_setup */
        case USB_REQ_SET_ISOCH_DELAY:   cmd_ignore();            break;
        default:                        ep0_stall = 1;           break;
        }
    } else if (setup.bmRequestType & USB_TYPE_CLASS) {
        if (dev_config.if_hid == setup.wIndex.b.lo || dwc->speed == USB_SPEED_FULL) {
            hid_class_request();
        } else if (dev_config.if_hid_only == setup.wIndex.b.lo && hid_only) {
            hid_class_request();
        } else if (dev_config.if_ac2 == setup.wIndex.b.lo) {
            audio_fu_request();
        } else {
            switch (setup.bRequest) {
            case UAC_SET_CUR:  break;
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

/* MEASURED C:5138, 11 B. MS2131 edid_load_vc_info.c:class_get_info_route */
/* MS2131 0xF02C. usb_setup's class request table, GET_INFO: only VideoControl answers it. */
void class_get_info_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)
        uvc_vc_get_info();
}

/* MEASURED C:5143, 11 B. MS2131 regbank_base.c:class_get_len_route */
/* ---- MS2131 0xF037. GET_LEN, slot 4 of usb_setup's class table (0x89DD): answered only for the
 * VideoControl interface. */
void class_get_len_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)
        vc_get_len();
}

/* MEASURED C:514E, 14 B. MS2131 usb_ep0_control.c:usb_set_feature */
/* SET_FEATURE, Linux's dwc3_ep0_handle_feature with set = 1 */
void usb_set_feature(void)
{
    if (dwc3_ep0_handle_feature(&setup, 1))
        ep0_stall = 1;
}

/* MEASURED C:515C, 20 B. MS2131 pin_mux_select.c:class_get_res_route */
/* ---- MS2131 0xECD4. GET_RES, reached by the LJMP at 0x8AA9 in usb_setup's class table
 * (uvc_uac_requests.c): VideoControl to vc_get_res, AudioControl to uac_get_res, any other
 * interface left for the caller. */
void class_get_res_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)
        vc_get_res();
    else if (dev_config.if_ac == setup.wIndex.b.lo)
        uac_get_res();
}

/* MEASURED C:5170, 21 B. MS2131 uvc_interface_route.c:class_get_def_route */
/* MS2131 0xECE9. An if / else if chain: the first arm is a tail call, the last a call. */
void class_get_def_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)
        uvc_pu_get_def();
    else if (dev_config.if_vs == setup.wIndex.b.lo)
        uvc_vs_get();
}

/* MEASURED C:5185, 29 B. MS2131 frame_rate_mode.c:class_get_max_route */
/* ---- MS2131 0xE950. GET_MAX, reached from the 0x89DD class request table: the low half of wIndex
 * picks the interface. The first two arms tail call, the last does not, which is C51's last
 * arm of an if / else if chain at OPTIMIZE(8). */
void class_get_max_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)
        vc_get_max();
    else if (dev_config.if_vs == setup.wIndex.b.lo)
        uvc_vs_probe_reply();
    else if (dev_config.if_ac == setup.wIndex.b.lo)
        ac_get_max();
}

/* MEASURED C:51C3, 31 B. MS2131 usb_ep0_control.c:audio_fu_request */
/* The UAC 1.0 class requests to a feature unit with mute and volume. SET_CUR is accepted
 * here and completed in ep0_finish. dev_cfg_defaults sets if_ac2 to IF_NONE, so in this
 * build only a request to interface 0xFF comes here. */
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

/* MEASURED C:51E2, 33 B. MS2131 usb_ep0_control.c:audio_fu_get_res */
/* UAC 1.0 GET_RES on the if_ac2 feature unit (5.2.2.4.3): replies 1 (1 byte) for UAC_FU_MUTE,
 * 0x0001 (1/256 dB step, 2 bytes LE) for UAC_FU_VOLUME, and stalls any other control selector. */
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

/* MEASURED C:520F, 34 B. MS2131 uvc_uac_requests.c:ac_get_max */
/* ---------------------------------------------------------------- MS2131 0xE487, 41 bytes
 * GET_MAX on the audio feature unit: muted, FU_VOLUME_MAX. */
void ac_get_max(void)
{
    switch (setup.wValue.w >> 8) {
    case UAC_FU_MUTE:   ep0_payload[0] = 1; portb_write_block(FU_MUTE_LEN, ep0_payload); break;
    case UAC_FU_VOLUME:
        ep0_payload[0] = (unsigned char)FU_VOLUME_MAX; ep0_payload[1] = FU_VOLUME_MAX >> 8;
        portb_write_block(FU_VOLUME_LEN, ep0_payload);
        break;
    default: ep0_stall = 1; break;
    }
}

/* MEASURED C:525D, 41 B. MS2131 hid_class_request.c:hid_class_request, edited: S answers
 * GET_REPORT through hid_feature_in unless at full speed, where it sends the command block
 * (C:526E: dwc->speed XRL 2), and MS2131 through hid_feature_in on the HID only interface in
 * HID only mode; the copied text misses at C:526E, item 9/19. hid_feature_in is the
 * function at C:5286 its tail jump reaches. */
/* ---- MS2131 0xE314, 42 bytes. HID 1.11 7.2 class requests to the HID interface. On S,
 * GET_REPORT routes through hid_feature_in at HS/SS (Report ID 1 command reply or long/bulk
 * feature buffer) and ep0_send_status at Full Speed (MS2131 gated on if_hid_only && hid_only).
 * SET_REPORT is completed by hid_class_req after the OUT data stage. Any other request stalls. */
void hid_class_request(void)
{
    switch (setup.bRequest) {
    case HID_REQ_GET_REPORT:
        if (dwc->speed != USB_SPEED_FULL)
            hid_feature_in();           /* S HS/SS: Report ID 1 cmd reply or feature buffer */
        else
            ep0_send_status();          /* FS fallback: raw 8 B command reply */
        break;
    case HID_REQ_GET_IDLE:
        hid_get_idle();
        break;
    case HID_REQ_SET_REPORT:
        break;
    case HID_REQ_SET_IDLE:
        wvalue_high_store();
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* MEASURED C:5647, 42 B. MS2131 usb_get_configuration.c:usb_get_configuration */
/* GET_CONFIGURATION, Linux's composite_setup case USB_REQ_GET_CONFIGURATION: 0 when
 * addressed, 1, the one bConfigurationValue, when configured. */
void usb_get_configuration(void)
{
    unsigned char xdata cfg;

    if (usb_state == USB_STATE_ADDRESS) {
        cfg = 0;
        portb_write_block(sizeof(cfg), &cfg);
    } else if (usb_state == USB_STATE_CONFIGURED) {
        cfg = 1;
        portb_write_block(sizeof(cfg), &cfg);
    } else {
        ep0_stall = 1;
    }
}

/* MEASURED C:5784, 57 B. MS2131 usb_ep0_control.c:class_get_cur */
/* GET_CUR: mute always reads 0, not muted, whatever SET_CUR stored; any other control
 * replies 1 padded to wLength. */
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

/* MEASURED C:57BD, 78 B. MS2131 uvc_uac_requests.c:vc_get_max */
/* ---------------------------------------------------------------- MS2131 0xCE64, 75 bytes
 * GET_MAX on VideoControl (UVC 1.1 4.2.2.3): replies 100 (PU_MAX, 2 bytes LE) for all four
 * processing unit controls (brightness, contrast, hue, saturation); accepts power mode
 * silently with no data stage, and stalls unknown entities or selectors. Four identical PU
 * bodies are kept separate so C51 emits the image's cross-jump SJMP chain (as vc_get_min). */
void vc_get_max(void)
{
    switch (setup.wIndex.w >> 8) {
    case VC_ENTITY_INTERFACE:
        switch (setup.wValue.w >> 8) {
        case UVC_VC_VIDEO_POWER_MODE_CONTROL: break;
        default: ep0_stall = 1; break;
        }
        break;
    case VC_ENTITY_PU:
        switch (setup.wValue.w >> 8) {
        case UVC_PU_BRIGHTNESS_CONTROL:
            ep0_payload[0] = PU_MAX; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_CONTRAST_CONTROL:
            ep0_payload[0] = PU_MAX; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_HUE_CONTROL:
            ep0_payload[0] = PU_MAX; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_SATURATION_CONTROL:
            ep0_payload[0] = PU_MAX; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        default: ep0_stall = 1; break;
        }
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* MEASURED C:69EA, 122 B. MS2131 usb_ep0_control.c:usb_clear_feature, edited: S parks the
 * capture path after stopping the video endpoint (C:6A36 ACALL video_path_stop) */
/* ---- MS2131 0xA691, 149 bytes.
 * CLEAR_FEATURE. ENDPOINT_HALT on the video IN endpoint while the stream runs stops the
 * transfer and restarts the stream; anything else goes to dwc3_ep0_handle_feature with
 * set = 0, as in Linux. */
void usb_clear_feature(void)
{
    if ((dev_config.ep_num[EP_NUM_VIDEO] | USB_DIR_IN) == setup.wIndex.b.lo
        && (setup.bmRequestType & USB_RECIP_MASK) == USB_RECIP_ENDPOINT
        && (VS_EP.flags & DWC3_EP_TRANSFER_STARTED) && stream_live == 1
        && dev_config.stream_gate == 0) {
        vs_halted = 1;
        dwc3_stop_active_transfer(EP_VIDEO_IN, 1, 0);
        XBYTE[ISO_PKT_SIZE16] = 0x80;       /* as on every video stop; bit 7 unknown */
        VS_EP.resource_index = 0;
        VS_EP.trb_enqueue = 0;
        VS_EP.flags &= ~DWC3_EP_END_TRANSFER_PENDING;
        VS_EP.flags &= ~DWC3_EP_TRANSFER_STARTED;
        video_path_stop();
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

/* video_path_stop stop masks (note 96, note 97 s7) */
#define CAPTURE_CTL_STOP_MASK   0x0C
#define CAP_MODE_STOP_MASK      0xF8
#define CAP_HOLD_BIT            0x01
#define VID_PATH_RST_MASK_LO    0x07
#define VID_PATH_RST_MASK_HI    0x80

/* MEASURED C:6A64, 48 B. S's capture park, its one caller usb_clear_feature. */
/* GUESS the name, members.tsv's, the inventory's: MS2131 hdmi_input.c:video_path_stop is the
 * counterpart, the same F007, F04C, F050 and F00B/F00C, F003/F004 stops (note 97 s7: S &= 07,
 * &= 80), without MS2131's stream_kick, unit gating and PLL power off, with F065, F06C-F06F,
 * F136 and F660 */
void video_path_stop(void)
{
    XBYTE[CAPTURE_CTL] &= CAPTURE_CTL_STOP_MASK;        /* clear capture enables, keep bits 3:2 */
    XBYTE[0xF04C] &= CAP_MODE_STOP_MASK;                /* clear capture/MJPEG mode bits 2:0 */
    XBYTE[0xF050] |= CAP_HOLD_BIT;                      /* assert capture-path hold/reset bit 0 */
    XBYTE[0xF065] &= 0xFE;              /* clear S video-path bit 0 (repeated after 0xF06F) */
    XBYTE[0xF06C] &= 0xFE;              /* reset S video-path control regs 0xF06C..0xF06F */
    XBYTE[0xF06C] |= 0x06;
    XBYTE[0xF06D] |= 0x20;
    XBYTE[0xF06E] &= 0xF8;
    XBYTE[0xF06F] &= 0xF0;
    XBYTE[0xF065] &= 0xFE;
    XBYTE[0xF136] &= 0xF3;              /* clear bits 3:2 (set for RGB24 in frame_rate_apply) */
    XBYTE[0xF660] &= 0xFE;              /* clear S path enable bit 0 (f660_bit0_apply) */
    XBYTE[0xF00B] &= VID_PATH_RST_MASK_LO;              /* S paired stop masks (Note 97 s7) */
    XBYTE[0xF00C] &= VID_PATH_RST_MASK_HI;
    XBYTE[0xF003] &= VID_PATH_RST_MASK_LO;
    XBYTE[0xF004] &= VID_PATH_RST_MASK_HI;
}

/* MEASURED C:6C02, 90 B. MS2131 usb_ep0_control.c:req_set_address */
/* SET_ADDRESS, Linux's dwc3_ep0_set_address: the address into DCFG.DevAddr. The shift is
 * on the masked int (a char widened to int folds into MUL AB), and the compound or makes
 * C51 save the long across it with PUSH R0..R3. */
void req_set_address(void)
{
    unsigned long v;

    if (setup.bmRequestType == 0 && setup.wValue.w < 0x80) {   /* seven bit address */
        v = reg_read32_b(DWC3_DCFG);
        v = v & ~DWC3_DCFG_DEVADDR_MASK;
        v |= DWC3_DCFG_DEVADDR(setup.wValue.w & 0x00ff);
        reg_write32_b(DWC3_DCFG, v);
        v = reg_read32_b(DWC3_DCFG);
        usb_state = USB_STATE_ADDRESS;
    } else {
        ep0_stall = 1;
    }
}

/* MEASURED C:6C99, 272 B. MS2131 usb_ep0_control.c:usb_set_interface, edited: on the video
 * streaming interface S stores the alt in vs_alt for GET_INTERFACE (C:6CA7) and latches
 * alt_video under stream_gate before MS2131's test (C:6CAF); a nonzero audio alt sets
 * dev_config's format for it (C:2FFD, both arms), programs that endpoint's maxpacket and
 * enables it (C:6D3F..C:6D51, C:6D90..C:6DA2); the IN arm hands channels and bits, then the
 * rate, to bank 1 (slots C:0239 and C:0220) and the alt to B1:B810 either way (C:6D6A); OUT has
 * an alt of its own, alt_out (DATA 0x38, MS2131 alt_aud for both), and calls B1:BBF5
 * (C:6DA5). wValue's low byte goes through a local (C:6CA1 MOV R7,0BH, then MOV 33H,R7): with
 * setup.wValue.b.lo written at both stores C51 loads A from DATA (MISS at item 4). */
/* MS2131 0xA42A. SET_INTERFACE, which Linux hands to the function driver. On S:
 * - if_vs: always latches vs_alt for GET_INTERFACE; under stream_gate, alt 0 stops EP3 IN
 *   (stream_state_sync restarts it) and non-zero HS isoc alts modify EP3 maxpacket via DEPCFG.
 * - if_as_in: alt 0 stops EP_AUDIO_IN; non-zero selects format/rate via dev_cfg_alt_set,
 *   re-enables EP_AUDIO_IN, updates bank-1 format/rate, and notifies audio_in_enable.
 * - if_as_out: latches S-only alt_out (DATA 0x38); alt 0 stops EP_AUDIO_OUT; non-zero
 *   updates dev_cfg_alt_set, re-enables EP_AUDIO_OUT, and calls audio_out_apply. */
void usb_set_interface(void)
{
    unsigned char alt;

    if (dev_config.if_vs == setup.wIndex.b.lo) {
        /* Video streaming interface: latch vs_alt, stop or resize HS isoc EP under stream_gate */
        alt = setup.wValue.b.lo;
        vs_alt = alt;
        if (dev_config.stream_gate != 0)
            alt_video = alt;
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
        /* UAC Audio IN: stop on alt 0, else update maxpacket and bank-1 audio format/rate */
        alt_aud = setup.wValue.b.lo;
        if (alt_aud == 0) {
            ep_stop_active_transfer(EP_AUDIO_IN);
        } else {
            dev_cfg_alt_set(&dev_config, alt_aud, alt_out);
            dwc->eps[EP_AUDIO_IN].maxpacket = dev_config.alt_bytes;
            __dwc3_gadget_ep_enable(EP_AUDIO_IN, 0);
            audio_in_format_set(dev_config.in_channels, dev_config.in_bits);
            audio_in_rate_set(dev_config.in_rate);
        }
        audio_in_enable(alt_aud);
    } else if (dev_config.if_as_out == setup.wIndex.b.lo) {
        /* UAC Audio OUT (MS2131S): stop on alt 0, else resize EP_AUDIO_OUT and apply bank-1 cfg */
        alt_out = setup.wValue.b.lo;
        if (alt_out == 0) {
            ep_stop_active_transfer(EP_AUDIO_OUT);
        } else {
            dev_cfg_alt_set(&dev_config, alt_aud, alt_out);
            dwc->eps[EP_AUDIO_OUT].maxpacket = dev_config.alt_bytes_out;
            __dwc3_gadget_ep_enable(EP_AUDIO_OUT, 0);
            audio_out_apply();
        }
    }
}

/* MEASURED C:7890, 7 B. MS2131 hid_set_idle.c:wvalue_high_store */
/* MS2131 0xF0D0. HID 1.11 7.2.4 SET_IDLE: keep the duration, 4 ms units, for GET_IDLE. */
void wvalue_high_store(void)
{
    hid_idle_4ms = setup.wValue.w >> 8;
}

/* MEASURED C:78A4, 23 B. MS2131 hid_set_report.c:hid_class_req, edited: SET_REPORT goes to
 * hid_feature_out unless at full speed (C:78B0: dwc->speed XRL 2), as hid_class_request's
 * GET_REPORT does; MS2131 tests the HID only interface in HID only mode. */
/* MS2131 0xEBE5. Tail jumped from 0xB54A. A switch of one case, not an if: that is what
 * produces ADD A,#0F7H / JNZ. */
void hid_class_req(void)
{
    switch (setup.bRequest) {
    case HID_REQ_SET_REPORT:
        if (dwc->speed != USB_SPEED_FULL)
            hid_feature_out();          /* S HS/SS: Report ID 1 cmd or flash write (Note 97 s2) */
        else
            vendor_cmd_receive();       /* FS fallback: raw 8 B command block */
        break;
    }
}

/* MEASURED C:78BB, 71 B. MS2131 usb_ep0_control.c:ep0_setup, edited: SET_CUR goes straight to
 * class_set_cur_route (C:78F3), without MS2131's alt_video latch and second halt clear for the
 * video streaming interface */
/* ---- MS2131 0xB519, 114 bytes.
 * An OUT data stage is done (dwc3_ep0_complete_data, 0xEB5A): take SET_SEL's payload, a
 * HID class request's, or a SET_CUR's. A one case switch on SET_SEL is what gives
 * ADD A,#0D0H; the two routing tests with the same body are separate ifs, which gives
 * CJNE A,#02H / SJMP rather than XRL / JZ. */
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
        class_set_cur_route();
        if (dev_config.if_ac2 == setup.wIndex.b.lo)
            ep0_finish();
        ep0_stall = 0;
        break;
    }
}

/* MEASURED C:7902, 40 B. MS2131 usb_ep0_control.c:ep0_finish */
/* SET_CUR data stage: read the host's bytes into the reply buffer and store a mute of
 * entity 9 or 2 in UAC_MUTE. Any other control stalls. */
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

/* MEASURED C:792A, 42 B. MS2131 usb_ep0_control.c:audio_fu_get_min */
/* UAC 1.0 GET_MIN on the if_ac2 feature unit (5.2.2.4.3): replies 0 (unmuted, 1 byte) for
 * UAC_FU_MUTE, 0x0000 (0 dB, 2 bytes LE) for UAC_FU_VOLUME, and stalls any other control selector. */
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

/* MEASURED C:7954, 75 B. MS2131 usb_get_interface.c:usb_get_interface, edited: the video
 * streaming interface answers vs_alt, what SET_INTERFACE stored (C:796D MOV DPTR,#1EA2H),
 * MS2131 alt_video; the audio arms take the interface number from the packet again (C:7973
 * MOV R7,0DH) and both compare against it (CJNE A,AR7 at C:7979 and C:7982), where MS2131
 * reads the field for the third compare only. */
/* MEASURED the second assignment of iface is what builds the reload; the two arms joined
 * with || build XRL A,R7 / JZ (MISS item 20/40 at C:7979), a second local an XDATA byte. */
/* MS2131 0xCBFE. GET_INTERFACE, Linux's composite_setup case USB_REQ_GET_INTERFACE: the
 * alternate setting SET_INTERFACE latched for a streaming interface, 0 for the others. */
void usb_get_interface(void)
{
    unsigned char alt;
    unsigned char iface;

    if (usb_state == USB_STATE_CONFIGURED) {
        iface = setup.wIndex.b.lo;
        if (iface < config_desc[USB_CFG_NUM_INTERFACES]) {
            if (dev_config.if_vs == iface)
                alt = vs_alt;
            else {
                iface = setup.wIndex.b.lo;
                if (dev_config.if_as_in == iface)
                    alt = alt_aud;
                else if (dev_config.if_as_out == iface)
                    alt = alt_aud;
                else
                    alt = 0;
            }
            portb_write_block(sizeof(alt), &alt);
            return;
        }
    }
    ep0_stall = 1;
}
