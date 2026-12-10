/* Synopsys DesignWare USB 3.0 (DWC3) core/gadget definitions and controller state (MS2130S).
 *
 * Register space: global/device/endpoint 32-bit registers accessed via SFR window A
 * (0xD1..0xD6, sfr_reg_window.c: reg_read32/reg_write32 and _b variants) at 0xC110..0xC89F,
 * including GEVNT0 (0xC400..0xC40C), DCFG/DCTL (0xC700..0xC704), and per-endpoint DEPCMD
 * blocks (0xC800 + ep*0x10). Controller-internal DMA RAM behind SFR window B (0xD9..0xDE,
 * distinct from XDATA per work/analysis/97-the-s-parts-first-map.md s5) holds the TRB pools
 * (from 0xF800, dwc3_gadget.c:trb_pool_base), the 256-byte event buffer (0xFA00), and the
 * EP0 OUT/IN transfer buffers (0xFB00 / 0xFD00).
 *
 * State block: struct dwc3 lives at XDATA 0x11BC (usb_globals.c, work/analysis/91-the-ram-map.md),
 * reached through the generic pointer dwc (0x12B7). Copied from src/ms2131s/dwc3.h (same in
 * src/ms2130s/origin.tsv); EP_AUDIO_OUT stays in the 10-endpoint DWC3 table though MS2130S
 * exposes no UAC audio OUT streaming interface (src/ms2130s/README.md). Register offsets,
 * bitmasks, and struct field names follow Linux drivers/usb/dwc3/.
 */
#ifndef DWC3_H
#define DWC3_H

/* Linux's enum usb_device_speed, the values dwc->speed and dwc->maximum_speed hold */
#define USB_SPEED_UNKNOWN               0
#define USB_SPEED_LOW                   1
#define USB_SPEED_FULL                  2
#define USB_SPEED_HIGH                  3
#define USB_SPEED_SUPER                 5
#define USB_SPEED_SUPER_PLUS            6

/* Event buffer 0 registers (Linux drivers/usb/dwc3/core.h) */
#define DWC3_GEVNTADRLO0        0xc400
#define DWC3_GEVNTADRHI0        0xc404
#define DWC3_GEVNTSIZ0          0xc408
#define DWC3_GEVNTCOUNT0        0xc40c

#define DWC3_GEVNTSIZ_INTMASK           0x80000000UL    /* bit 31: mask event interrupt */
#define DWC3_GEVNTSIZ_SIZE(n)           ((n) & 0xffff)
#define DWC3_GEVNTCOUNT_EHB             0x80000000UL    /* bit 31: event handler busy */

/* The one event buffer, in the controller's memory behind window B. Linux allocates 4096
 * bytes; the vendor 256. Events are 4 bytes. */
#define DWC3_EVENT_BUF_DMA      0xFA00
#define DWC3_EVENT_BUF_LEN      256
#define DWC3_EVENT_SIZE         4

/* Device configuration and control registers */
#define DWC3_DCFG               0xc700
#define DWC3_DCFG_DEVADDR_MASK          (0x7f << 3)     /* bits 9:3: 7-bit USB address */
#define DWC3_DCFG_DEVADDR(addr)         ((addr) << 3)

#define DWC3_DCTL               0xc704
#define DWC3_DCTL_ACCEPTU1ENA           (1UL << 9)      /* bit 9: accept U1 LPM entry */
#define DWC3_DCTL_ACCEPTU2ENA           (1UL << 11)     /* bit 11: accept U2 LPM entry */
#define DWC3_DCTL_ULSTCHNGREQ_MASK      (0x0f << 5)     /* bits 8:5: link state request */
#define DWC3_DCTL_TSTCTRL_MASK          (0xf << 1)      /* bits 4:1: USB 2.0 test mode */

/* DSTS.CONNECTSPD values */
#define DWC3_DSTS_SUPERSPEED            (4 << 0)
#define DWC3_DSTS_SUPERSPEED_PLUS       (5 << 0)

/* Linux returns -EINVAL; the vendor's ep0 handlers return it positive. */
#define EINVAL                          22

/* DEPEVT event types */
#define DWC3_DEPEVT_XFERCOMPLETE        0x01
#define DWC3_DEPEVT_XFERINPROGRESS      0x02
#define DWC3_DEPEVT_XFERNOTREADY        0x03
#define DWC3_DEPEVT_EPCMDCMPLT          0x07

/* DEPEVT XferNotReady status: the control stage the core waits for */
#define DEPEVT_STATUS_CONTROL_DATA      1
#define DEPEVT_STATUS_CONTROL_STATUS    2

#define DWC3_DEPCFG_ACTION_MODIFY       (2UL << 30)

/* The vendor's DEPCMD results, where Linux returns -EINVAL, -EAGAIN and -ETIMEDOUT */
#define DEPCMD_RET_EINVAL               1
#define DEPCMD_RET_EAGAIN               3
#define DEPCMD_RET_ETIMEDOUT            4

/* DEPCMD commands */
#define DWC3_DEPCMD_DEPSTARTCFG         0x09
#define DWC3_DEPCMD_ENDTRANSFER         0x08
#define DWC3_DEPCMD_UPDATETRANSFER      0x07
#define DWC3_DEPCMD_STARTTRANSFER       0x06
#define DWC3_DEPCMD_CLEARSTALL          0x05
#define DWC3_DEPCMD_SETSTALL            0x04
#define DWC3_DEPCMD_SETTRANSFRESOURCE   0x02
#define DWC3_DEPCMD_SETEPCONFIG         0x01

/* dwc3_ep.flags */
#define DWC3_EP_ENABLED                 (1UL << 0)
#define DWC3_EP_STALL                   (1UL << 1)
#define DWC3_EP_WEDGE                   (1UL << 2)
#define DWC3_EP_TRANSFER_STARTED        (1UL << 3)
#define DWC3_EP_END_TRANSFER_PENDING    (1UL << 4)

/* TRB control word (DWC3 databook Table 8-1 / Linux core.h) */
#define DWC3_TRB_CTRL_HWO               (1UL << 0)      /* bit 0: hardware owns TRB */
#define DWC3_TRB_CTRL_LST               (1UL << 1)      /* bit 1: last TRB in transfer */
#define DWC3_TRB_CTRL_CHN               (1UL << 2)      /* bit 2: chain to next TRB */
#define DWC3_TRB_CTRL_CSP               (1UL << 3)      /* bit 3: continue on short packet */
#define DWC3_TRB_CTRL_TRBCTL(n)         (((unsigned long)(n) & 0x3f) << 4)
#define DWC3_TRB_CTRL_ISP_IMI           (1UL << 10)     /* bit 10: irq on short / missed isoc */
#define DWC3_TRB_CTRL_IOC               (1UL << 11)     /* bit 11: interrupt on complete */
#define DWC3_TRBCTL_NORMAL              DWC3_TRB_CTRL_TRBCTL(1)
#define DWC3_TRBCTL_CONTROL_SETUP       DWC3_TRB_CTRL_TRBCTL(2)
#define DWC3_TRBCTL_CONTROL_STATUS2     DWC3_TRB_CTRL_TRBCTL(3)
#define DWC3_TRBCTL_CONTROL_STATUS3     DWC3_TRB_CTRL_TRBCTL(4)
#define DWC3_TRBCTL_CONTROL_DATA        DWC3_TRB_CTRL_TRBCTL(5)
#define DWC3_TRBCTL_ISOCHRONOUS_FIRST   DWC3_TRB_CTRL_TRBCTL(6)
#define DWC3_TRBCTL_ISOCHRONOUS         DWC3_TRB_CTRL_TRBCTL(7)
#define DWC3_TRBCTL_LINK_TRB            DWC3_TRB_CTRL_TRBCTL(8)

/* The vendor's endpoint records by physical endpoint, Linux's dep->number. The four with a
 * role are the descriptors' (work/analysis/usbdesc.md); no descriptor has endpoints 1 OUT,
 * 1 IN or 3 OUT, records 2, 3 and 6. */
#define DWC3_EP_IDX(num, in)            (((num) << 1) | (in))
#define EP_AUDIO_OUT                    DWC3_EP_IDX(2, 0)   /* 0x02, UAC streaming OUT */
#define EP_AUDIO_IN                     DWC3_EP_IDX(2, 1)   /* 0x82, UAC streaming IN */
#define EP_VIDEO_IN                     DWC3_EP_IDX(3, 1)   /* 0x83, UVC streaming */
#define EP_HID_IN                       DWC3_EP_IDX(4, 1)   /* 0x84, HID interrupt */
#define EP1_OUT                         DWC3_EP_IDX(1, 0)   /* role unknown */
#define EP1_IN                          DWC3_EP_IDX(1, 1)   /* role unknown */
#define EP3_OUT                         DWC3_EP_IDX(3, 0)   /* role unknown */
#define HID_MAXPACKET                   64

/* The endpoint 0 buffers in the controller's memory behind window B */
#define DWC3_EP0_OUT_BUF                0xFB00
#define DWC3_EP0_IN_BUF                 0xFD00

/* Linux's enum dwc3_ep0_state (ep0state) and enum dwc3_ep0_next (ep0_next_event) */
#define EP0_SETUP_PHASE                 1
#define EP0_DATA_PHASE                  2
#define EP0_STATUS_PHASE                3
#define DWC3_EP0_COMPLETE               1
#define DWC3_EP0_NRDY_DATA              2
#define DWC3_EP0_NRDY_STATUS            3

/* Transfer request block (16 bytes, four 32-bit words). TRBs live in controller memory
 * behind window B; pb_write_desc takes one by value and writes it there. */
struct dwc3_trb {
    unsigned long bpl;                  /* buffer pointer low (window B address) */
    unsigned long bph;                  /* buffer pointer high (always 0) */
    unsigned long size;                 /* [23:0] byte length, [25:24] HS isoc PCM1 */
    unsigned long ctrl;                 /* DWC3_TRB_CTRL_* flags and TRBCTL type */
};

/* The vendor's dwc3_ep, 21 bytes, dwc->eps[0..9] from +3 of struct dwc3. Linux keeps the
 * descriptor fields in dep->endpoint.desc; the vendor keeps copies here (type, bInterval,
 * max_streams), which dwc3_gadget_ep_set_desc fills in. */
struct dwc3_ep {
    unsigned int     maxpacket;         /* +0 */
    unsigned char    maxburst;          /* +2 */
    unsigned int     regs;              /* +3 */
    struct dwc3_trb *trb_pool;          /* +5 */
    unsigned char    flags;             /* +8 */
    unsigned char    trb_enqueue;       /* +9 */
    unsigned char    number;            /* +10 */
    unsigned char    type;              /* +11 */
    unsigned char    resource_index;    /* +12 */
    unsigned long    frame_number;      /* +13 */
    unsigned char    interval;          /* +17 */
    unsigned char    bInterval;         /* +18 */
    unsigned char    direction;         /* +19 */
    unsigned char    max_streams;       /* +20 */
};

struct dwc3_hwparams {
    unsigned long hwparams3;
};

struct dwc3_event_buffer {
    unsigned long dma;                  /* DWC3_EVENT_BUF_DMA, set by 0xEE09 */
    unsigned long length;               /* DWC3_EVENT_BUF_LEN, set by 0xEE09 */
};

/* The controller state block at XDATA 0x11BC (MS2131 0x11AC), reached through the generic
 * pointer dwc, with Linux's struct dwc3 field names. usb_ctx_init resets dd, ep0_expect_in,
 * three_stage_setup, maximum_speed (3 or 5, USB_SPEED_HIGH or _SUPER, from dev_config.high_speed
 * at 0x11B4, MS2131 0x11A6), has_hibernation, f5, test_mode and test_mode_nr. ep0_next_event,
 * test_mode, test_mode_nr, ep0_expect_in and three_stage_setup are what usb_device_ctrl.c's ep0
 * functions (Linux's ep0.c) keep there. What dd and f5 are is not established. */
struct dwc3 {
    struct dwc3_trb          *ep0_trb;          /* +0 */
    struct dwc3_ep           eps[10];           /* +3 */
    struct dwc3_event_buffer ev_buf;            /* +0xD5 */
    unsigned char            dd;                /* +0xDD */
    unsigned int             regs;              /* +0xDE, added to the event buffer registers */
    struct dwc3_hwparams     hwparams;          /* +0xE0 */
    unsigned char            speed;             /* +0xE4 */
    unsigned char            ep0_next_event;    /* +0xE5 */
    unsigned char            ep0state;          /* +0xE6 */
    unsigned char            link_state;        /* +0xE7 */
    unsigned char            e8[6];
    unsigned char            test_mode;         /* +0xEE */
    unsigned char            test_mode_nr;      /* +0xEF */
    unsigned char            num_eps;           /* +0xF0 */
    unsigned char            ep0_expect_in;     /* +0xF1 */
    unsigned char            three_stage_setup; /* +0xF2 */
    unsigned char            maximum_speed;     /* +0xF3 */
    unsigned char            has_hibernation;   /* +0xF4 */
    unsigned char            f5;                /* +0xF5 */
};

/* The endpoint command parameters, in dwc3_gadget.c's order */
struct dwc3_gadget_ep_cmd_params {
    unsigned long param2;
    unsigned long param1;
    unsigned long param0;
};

extern struct dwc3 xdata dwc3_controller;      /* 0x11BC, MS2131 0x11AC */
extern struct dwc3 * xdata dwc;                  /* 0x12B7, MS2131 0x12A8 */
extern void __dwc3_prepare_one_trb(unsigned char epnum, unsigned long dma, unsigned long length,
                                   unsigned char chain, unsigned char node, unsigned char is_last,
                                   unsigned char short_not_ok, unsigned char no_interrupt); /* 0x557B */
extern void dwc3_stop_active_transfer(unsigned char epnum, unsigned char force, unsigned char intr); /* 0x8AB8 */
extern unsigned char __dwc3_gadget_ep_set_halt(unsigned char epnum, unsigned char value); /* 0xADFA */
extern void pb_write_desc(unsigned int addr, struct dwc3_trb blk) large; /* 0xBC48 */
#endif
