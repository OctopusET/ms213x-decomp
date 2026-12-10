/* USB 2.0/3.x Chapter 9, HID 1.11, UAC 1.0, and UVC 1.1/1.5 protocol constants and shared state
 * for MS2131S (b31s and z6 MS2131S_ZNXC006; edited vs src/ms2131/usb.h in src/ms2131s/origin.tsv).
 *
 * Covers the SETUP packet (DATA 0x08), S-series 42-byte struct dev_cfg (XDATA 0x118F, extending
 * MS2131's 27 B with alt_bytes_out and IN/OUT audio format fields), 8 per-format/speed UVC frame
 * tables (MJPEG, YUY2, NV12, RGB24), and shared RAM declarations.
 *
 * RAM ownership across b31s/z6 translation units (work/analysis/91-the-ram-map.md,
 * src/ms2131s/README.md):
 *   usb_globals.c       DATA 0x08..0x19, BIT 0x23.1..0x23.3, XDATA 0x118E..0x1B4F (z6 0x118D..)
 *   uvc_controls.c      DATA 0x2F..0x38 (z6 0x30..0x38), XDATA 0x1E59..0x1E62 (UVC/alt/PU state)
 *   usb_app.c           XDATA 0x1026..0x1105 (b31s; PID 0x2133 descriptors, stock strings)
 *   usb_ep0_control.c   XDATA 0x1EA2..0x1EA3 (vs_alt, vs_halted)
 *   main.c              DATA 0x4B (iso_mult)
 *
 * Active descriptors and endpoints (work/analysis/usbdesc.md, work/analysis/97-the-s-parts-first-map.md):
 *   EP 0x83 UVC video IN (bulk default), EP 0x82 UAC audio IN (isoc; 3 alts in b31s, 1 48 kHz
 *   alt in z6), EP 0x02 UAC audio OUT (optional; if_as_out = 0xFF in b31s/z6 defaults),
 *   EP 0x84 HID interrupt IN.
 */
#ifndef USB_H
#define USB_H

/* The setup packet, left in DATA 0x08 by the endpoint 0 interrupt. C51 stores an int high
 * byte first, so wValue >> 8 is DATA 0x0A and wIndex >> 8 is DATA 0x0C. */
struct setup_packet {
    unsigned char bmRequestType;
    unsigned char bRequest;
    union { unsigned int w; struct { unsigned char hi, lo; } b; } wValue;
    union { unsigned int w; struct { unsigned char hi, lo; } b; } wIndex;
    unsigned int  wLength;
};

/* The USB device configuration, XDATA 0x118F: one 42 byte object, ?C_INITSEG record 25, that
 * dev_cfg_defaults (C:2851) fills and the USB modules read field by field. */
/* MEASURED S edit, 42 bytes where MS2131's are 27: offsets and widths from dev_cfg_defaults'
 * stores (C:2851, ?C?CSTOPTR, ?C?ISTOPTR, ?C?LSTKOPTR and ?C?PSTOPTR at offset n) and the
 * MOV DPTR,#118FH+n readers (work/scratch/s12/dwc3/devcfg_scan.txt). +0x00 to +0x16 are
 * MS2131's, eight fields follow alt_bytes, and high_speed, lib2027's extra byte and usb_hook
 * end it as in lib2027. usb_set_interface's if_as_in branch (C:6D1A) reads alt_bytes, +0x19,
 * +0x1D and +0x1E, its if_as_out branch (C:6D6D) +0x17; usb_ctx_init reads high_speed
 * (C:5981), usb_f2_init calls usb_hook (C:7015). */
/* INFERRED the eight are an IN and an OUT audio format: C:2FFD, which usb_set_interface calls
 * in both audio arms (C:6D32, C:6D83), stores rate, channels, bits and the packet size per
 * alternate setting, the IN alt in R5 and the OUT alt at X:1B55, and in all six cases the
 * packet size is rate x channels x bits / 8 / 1000: IN 96000 2 24 576, 48000 2 16 192,
 * 48000 6 16 576 (+0x19, +0x1D, +0x1E, +0x15); OUT 48000 2 16 192, 48000 6 16 576,
 * 96000 2 24 576 (+0x1F, +0x23, +0x24, +0x17). */
struct dev_cfg {
    unsigned char ep_num[4];        /* +0x00, DWC3_EP_IDX(k + 1, *)'s number; ep_num[3] IN only */
    unsigned char if_vc;            /* +0x04, VideoControl */
    unsigned char if_vs;            /* +0x05, VideoStreaming */
    unsigned char if_ac;            /* +0x06, AudioControl */
    unsigned char if_as_in;         /* +0x07, AudioStreaming, EP 0x82 IN (index 5) */
    unsigned char untouched_08;     /* +0x08, nothing in the image reads or writes it */
    unsigned char if_ac2;           /* +0x09, UAC feature unit requests (0xE7B0); 0xFF none */
    unsigned char if_as_out;        /* +0x0A, AudioStreaming, EP 0x02 OUT (index 4); 0xFF none */
    unsigned char if_hid;           /* +0x0B, HID, interface 4; 0xFF under the HID only descriptor */
    unsigned char untouched_0c;     /* +0x0C, likewise */
    unsigned char if_hid_only;      /* +0x0D, the HID only descriptor's (0x025B) interface 0 */
    unsigned char stream_gate;      /* +0x0E, nonzero: the video endpoint is isochronous */
    unsigned char iso_interval;     /* +0x0F, its bInterval then */
    unsigned char iso_maxburst;     /* +0x10, its burst then */
    unsigned char ep_pair;          /* +0x11 */
    unsigned char iso_packets;      /* +0x12 */
    unsigned int  usb_idle_timeout; /* +0x13, timer 0 ticks, 0 disables */
    unsigned int  alt_bytes;        /* +0x15, the audio endpoint's packet size */
    unsigned int  alt_bytes_out;    /* +0x17, EP_AUDIO_OUT's packet size (C:610B) */
    unsigned long in_rate;          /* +0x19, Hz; default 96000 */
    unsigned char in_channels;      /* +0x1D, default 2 */
    unsigned char in_bits;          /* +0x1E, default 24 */
    unsigned long out_rate;         /* +0x1F, Hz; default 48000, B1:BBF5 switches on it */
    unsigned char out_channels;     /* +0x23, default 2 */
    unsigned char out_bits;         /* +0x24, default 16 */
    unsigned char high_speed;       /* +0x25, nonzero caps the link at high speed */
    unsigned char lib_18;           /* +0x26, lib2027's +0x18, stored last; reader unknown */
    void (*usb_hook)(void);         /* +0x27; usb_f2_init calls it */
};

/* an interface number field that names no interface */
#define USB_IF_NONE     0xFF

/* ep_num[] index of the video streaming endpoint, DWC3_EP_IDX(3, *) (usb_ep_slot.c) */
#define EP_NUM_VIDEO    2

struct frame_size {
    unsigned int width;
    unsigned int height;
};

/* The USB globals, defined in usb_globals.c; link_fault in hdmi_input.c, iso_mult in main.c,
 * link_state in hdmi_input_regs.c (owner CHOSEN, work/analysis/91). */
/* ch9.h: request type, recipients, feature selectors, test selectors, status bits */
#define USB_DIR_IN                      0x80
#define USB_TYPE_MASK                   0x60
#define USB_TYPE_STANDARD               0x00
#define USB_TYPE_CLASS                  0x20
#define USB_RECIP_MASK                  0x1f
#define USB_RECIP_DEVICE                0x00
#define USB_RECIP_INTERFACE             0x01
#define USB_RECIP_ENDPOINT              0x02
#define USB_ENDPOINT_HALT               0
#define USB_DEVICE_REMOTE_WAKEUP        1
#define USB_DEVICE_TEST_MODE            2
#define USB_DEVICE_U1_ENABLE            48
#define USB_DEVICE_U2_ENABLE            49
#define USB_DEVICE_LTM_ENABLE           50
#define USB_INTRF_FUNC_SUSPEND          0
#define USB_TEST_J                      1
#define USB_TEST_K                      2
#define USB_TEST_SE0_NAK                3
#define USB_TEST_PACKET                 4
#define USB_TEST_FORCE_ENABLE           5
#define USB_DEV_STAT_U1_ENABLED         2
#define USB_DEV_STAT_U2_ENABLED         3

/* ch9.h: standard requests and descriptor types */
#define USB_REQ_GET_STATUS              0x00
#define USB_REQ_CLEAR_FEATURE           0x01
#define USB_REQ_SET_FEATURE             0x03
#define USB_REQ_SET_ADDRESS             0x05
#define USB_REQ_GET_DESCRIPTOR          0x06
#define USB_REQ_GET_CONFIGURATION       0x08
#define USB_REQ_SET_CONFIGURATION       0x09
#define USB_REQ_GET_INTERFACE           0x0a
#define USB_REQ_SET_INTERFACE           0x0b
#define USB_REQ_SET_SEL                 0x30
#define USB_REQ_SET_ISOCH_DELAY         0x31
#define USB_DT_DEVICE                   0x01
#define USB_DT_CONFIG                   0x02
#define USB_DT_STRING                   0x03
#define USB_DT_DEVICE_QUALIFIER         0x06
#define USB_DT_OTHER_SPEED_CONFIG       0x07
#define USB_DT_BOS                      0x0f
#define USB_DT_DEVICE_SIZE              18
#define USB_ENDPOINT_XFER_CONTROL       0
#define USB_ENDPOINT_XFER_ISOC          1
#define USB_ENDPOINT_XFER_BULK          2
#define USB_ENDPOINT_XFER_INT           3
#define USB_ENDPOINT_XFERTYPE_MASK      0x03
#define USB_ENDPOINT_MAXP_MASK          0x07ff
#define USB_EP_MAXP_MULT_SHIFT          11

/* HID 1.11 7.1: class descriptor types; the HID descriptor with one report is 9 bytes */
#define HID_DT_HID                      0x21
#define HID_DT_REPORT                   0x22
#define HID_DT_HID_SIZE                 9

/* HID 1.11 7.2: class requests */
#define HID_REQ_GET_REPORT              0x01
#define HID_REQ_GET_IDLE                0x02
#define HID_REQ_SET_REPORT              0x09
#define HID_REQ_SET_IDLE                0x0a

/* HID SET/GET_REPORT wValue: report type 3, Feature, over the report ID */
#define HID_FEATURE_REPORT(id)          (0x0300 | (id))

/* The HID only descriptor's feature reports (hid_report_vs, main.c) */
#define HID_REPORT_ID_CMD               1       /* 8 bytes, the vendor command block */
#define HID_REPORT_ID_LONG              2       /* 63 bytes */
#define HID_REPORT_ID_BULK              3       /* 4095 bytes, the vendor tool's 0xE7 bulk */

/* Class request codes, UAC 1.0 A.9 and UVC 1.1 A.8 share them */
#define UAC_SET_CUR                     0x01
#define UAC_GET_CUR                     0x81
#define UAC_GET_MIN                     0x82
#define UAC_GET_MAX                     0x83
#define UAC_GET_RES                     0x84
#define UVC_GET_LEN                     0x85
#define UVC_GET_INFO                    0x86
#define UVC_GET_DEF                     0x87

/* UAC 1.0 A.10.2 feature unit control selectors */
#define UAC_FU_MUTE                     0x01
#define UAC_FU_VOLUME                   0x02

/* UAC 1.0 5.2.2.4.3: bMute is one byte, wVolume two in 1/256 dB. GET_MAX of the volume
 * answers +31.996 dB in both feature unit handlers, MIN 0 dB and RES 1/256 dB. */
#define FU_MUTE_LEN                     1
#define FU_VOLUME_LEN                   2
#define FU_VOLUME_MAX                   0x1fff

/* UVC 1.1 A.9.1 VideoControl interface and A.9.5 processing unit control selectors */
#define UVC_VC_VIDEO_POWER_MODE_CONTROL     0x01
#define UVC_VC_REQUEST_ERROR_CODE_CONTROL   0x02
#define UVC_PU_BRIGHTNESS_CONTROL           0x02
#define UVC_PU_CONTRAST_CONTROL             0x03
#define UVC_PU_HUE_CONTROL                  0x06
#define UVC_PU_SATURATION_CONTROL           0x07

/* UVC 1.1 4.1.2 GET_INFO bits, Linux uvcvideo.h UVC_CONTROL_CAP_* */
#define UVC_CONTROL_CAP_GET             0x01
#define UVC_CONTROL_CAP_SET             0x02
#define UVC_CONTROL_CAP_DISABLED        0x04

/* UVC 1.1 A.9.7 VideoStreaming interface control selectors */
#define UVC_VS_PROBE_CONTROL            0x01
#define UVC_VS_COMMIT_CONTROL           0x02

/* The UVC 1.0 probe/commit control (UVC 1.1 4.3.1.1, Linux struct uvc_streaming_control),
 * byte offsets of the fields the firmware touches */
#define UVC_PROBE_LEN                   26      /* the UVC 1.0 size; 1.1 adds 8 bytes */
#define PROBE_FORMAT_INDEX              2       /* bFormatIndex */
#define PROBE_FRAME_INDEX               3       /* bFrameIndex */
#define PROBE_FRAME_INTERVAL            4       /* dwFrameInterval, 100 ns units */
#define PROBE_HEAD_LEN                  8       /* bmHint up to dwFrameInterval */
#define PROBE_COMP_QUALITY              12      /* wCompQuality */
#define PROBE_MAX_VIDEO_FRAME_SIZE      18      /* dwMaxVideoFrameSize */
#define PROBE_MAX_PAYLOAD_SIZE          22      /* dwMaxPayloadTransferSize */

/* usb_state values; the vendor's numbering, not Linux's enum usb_device_state */
#define USB_STATE_DEFAULT       0
#define USB_STATE_ADDRESS       1
#define USB_STATE_CONFIGURED    2

/* MEASURED the addresses below are S's, as work/link/b31s/00-place.tsv binds them; one no S
 * row binds is marked MS2131, the MS2131 image's. */
extern struct setup_packet data setup;           /* 0x08 */
extern unsigned char data usb_state;             /* 0x10, 0 default, 1 addressed, 2 configured */
extern unsigned char data cur_event[4];          /* 0x11, the event word, bits 31..24 first */
extern unsigned char data evt_kind;              /* 0x15, the DEPEVT type */
extern unsigned char data evt_ep_number;         /* 0x16, the endpoint of the event */
extern unsigned char data evt_sub;               /* 0x17, XferNotReady: the stage */
extern unsigned char data link_state;            /* MS2131 0x40 */
extern unsigned char data link_fault;            /* MS2131 0x48 */
extern unsigned char data iso_mult;              /* 0x4B, the UVC probe reply's payload factor */
extern bit ep0_stall;                            /* 0x23.1, MS2131 0x22.4 */
extern bit hid_only;                             /* 0x23.2, MS2131 0x22.5 */
extern unsigned char xdata last_bus_evt;         /* 0x118E, written only */
extern struct dev_cfg xdata dev_config;          /* 0x118F */
extern unsigned char xdata dev_asleep;           /* 0x11BB, MS2131 0x11AB */
#ifdef MS2131_LIB2027
/* lib 0x11AC: set on a SuperSpeed connect and a GPIO0 change; a configuration below
 * SuperSpeed then clears it and re-enumerates, and housekeeping's re-enumeration skips
 * its spin2(200) while it is set. Sums to 32 and declared after dev_asleep: first of the
 * three (usb_globals.c) */
extern unsigned char xdata reenum_if_usb2;
#endif
extern unsigned char xdata stream_live;          /* 0x12B2, set while the video stream runs */
extern unsigned char xdata hid_idle_4ms;         /* 0x12B3 */
extern unsigned long idata * xdata evt_slot_ptr; /* 0x12B4, a one byte IDATA pointer */
extern unsigned char xdata lpm_u1;               /* 0x12C0, U1 enabled by the host */
extern unsigned char xdata lpm_u2;               /* 0x12C1, U2 enabled by the host */
extern unsigned char xdata ep0_payload[];        /* 0x1302, the endpoint 0 data stage */
extern unsigned int xdata config_length;         /* 0x1320 */
extern unsigned char xdata vs_probe[26];         /* 0x1329, the probe/commit control */
extern unsigned char xdata evt_ofs;              /* 0x134F */
extern unsigned char xdata config_desc[2048];    /* 0x1350, the active configuration */

extern unsigned char xdata vs_alt;               /* 0x1EA2, ram_1ea2.c */
extern unsigned char xdata vs_halted;            /* 0x1EA3, likewise */

/* The UVC class state, defined in uvc_controls.c. The processing unit controls are two
 * bytes each, low byte first; MS2131 0x3D4F writes the defaults at boot. */
extern unsigned char data cur_format;            /* 0x30, the UVC bFormatIndex */
extern unsigned char data cur_frame;             /* 0x31, the UVC bFrameIndex */
extern unsigned char data stream_fps;            /* 0x32 */
extern unsigned char data alt_video;             /* 0x33 */
extern unsigned char data alt_aud;               /* 0x34, the audio streaming IN alt in S */
extern unsigned char data alt_out;               /* 0x38, S only: the audio streaming OUT alt */
extern unsigned char data pu_dirty;              /* 0x35, one bit per processing unit control */
extern unsigned char data vs_dirty;              /* 0x36, raised by MS2131 0xABEF and 0xC982 */
extern unsigned char xdata pu_brightness[2];     /* 0x1E59 */
extern unsigned char xdata pu_hue[2];            /* 0x1E5B */
extern unsigned char xdata pu_sat[2];            /* 0x1E5D */
extern unsigned char xdata pu_contrast[2];       /* 0x1E5F */

/* The device descriptors, ?C_INITSEG records 7 and 8 (0 based) in usb_app.c's XDATA,
 * 0x1027..0x1105 (MS2131 records 8 and 9, 0x1B8F..0x1C9C). */
extern unsigned char xdata device_desc_hs[18];  /* 0x1050 */
extern unsigned char xdata device_desc_ss[18];  /* 0x1062 */

extern unsigned int code vs_maxpacket[];         /* 0x054F, wMaxPacketSize by VS alt - 1 */
/* MEASURED S has a frame table per format and link speed, of unequal lengths (10, 4, 3, 11
 * and 11, 3, 3, 11 frames, the image's bytes 0x0555..0x0634), where MS2131 has four rows of
 * eleven: uvc_vs_probe_reply indexes each from its own address (C:4181..C:4247). By
 * bFrameIndex from 1. No bound, and that is load bearing: C51 only keeps the index times
 * four in sixteen bits, the MUL AB the firmware emits, when the array size is unknown. */
/* GUESS the names: bFormatIndex 1 MJPEG, 2 YUY2 as MS2131, 3 NV12 and 4 RGB24 (note 97). */
extern struct frame_size code frames_yuy2_ss[];  /* 0x0555 */
extern struct frame_size code frames_nv12_ss[];  /* 0x057D */
extern struct frame_size code frames_rgb24_ss[]; /* 0x058D */
extern struct frame_size code frames_mjpeg_ss[]; /* 0x0599 */
extern struct frame_size code frames_yuy2_hs[];  /* 0x05C5 */
extern struct frame_size code frames_nv12_hs[];  /* 0x05F1 */
extern struct frame_size code frames_rgb24_hs[]; /* 0x05FD */
extern struct frame_size code frames_mjpeg_hs[]; /* 0x0609 */
extern unsigned char code other_speed_cfg[];     /* 0x0C79 */
extern unsigned char code vs_probe_superspeed[26]; /* 0x279B */
extern unsigned char code vs_probe_highspeed[26];  /* 0x27B5 */

extern void uvc_vs_probe_reply(void);            /* C:4169 */
extern void uvc_set_brightness(unsigned char n); /* B1:C9A8, a slot wrapper */
extern void uvc_set_contrast(unsigned char n);   /* B1:C9AA, a slot wrapper */
extern void set_saturation(unsigned char n);     /* B1:C9AC, a slot wrapper */
extern void set_hue(unsigned char n);            /* B1:C9AE, a slot wrapper */
extern void stream_kick(void);                   /* MS2131 0xF10B */
extern void usb_start(void);                     /* C:5F83 */
#endif
