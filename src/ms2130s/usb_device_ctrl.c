/* GUESS: the MS2130S object usb_device_ctrl.c, common (work/link/b30s/groups.txt). Members in
 * definition order (work/link/b30s/members.tsv), carried from src/ms2131s/usb_device_ctrl.c
 * (all 25 functions same in src/ms2130s/origin.tsv): DWC3 EP0 state machine, standard
 * GET_STATUS / SET_FEATURE / CLEAR_FEATURE / TEST_MODE / LPM handlers, and SETUP fetch.
 * Owns ?C_INITSEG record 14 (ep0_had_data_stage at X:1F85).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */
#include <string.h>
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

/* MEASURED ?C_INITSEG record 14 (0 based), X:1F85 in b30s, a one-byte segment of its own.
 * Set when an EP0 data stage completes (dwc3_ep0_complete_data), cleared when a SETUP stage
 * completes (dwc3_ep0_xfer_complete); while set, dwc3_ep0_complete_status skips rearming EP0
 * with a Control-Setup TRB (work/analysis/97-the-s-parts-first-map.md s1). */
/* GUESS: the name. */
unsigned char xdata ep0_had_data_stage = 0;

/* ep0.c tests the endpoint flags as a byte; dwc3_gadget.c widens them to long. */
#define EP_FLAG(f)  ((unsigned char)(f))

/* The HID feature reports' data stage buffers in window B; what else lives there is unknown */
#define HID_FEATURE_IN_BUF      0x4000UL
#define HID_FEATURE_OUT_BUF     0UL

struct usb_status { unsigned char b[4]; };

extern unsigned char dwc3_send_gadget_ep_cmd(unsigned char epnum, unsigned long cmd,
                               struct dwc3_gadget_ep_cmd_params *params);
void usb_setup_fetch(void);
extern void usb_setup(void);

extern void ep0_setup(void);

void ep0_data_stage_submit(unsigned char n, unsigned long a, unsigned long b);
void dwc3_ep0_stall_and_restart(void);

#define USB_ENDPOINT_NUMBER_MASK        0x0f
#define USB_ENDPOINT_DIR_MASK           USB_DIR_IN

/* MEASURED C:6DF1, 101 B. MS2131 usb_ep_slot.c:_usb_ep_slot */
/* MS2131 0xBB76, 105 bytes. A bEndpointAddress to its physical endpoint, the index of Linux's
 * dwc3_wIndex_to_dep (ep0.c), which shifts the number where this looks it up: endpoint 0
 * by direction, the three configured numbers to DWC3_EP_IDX(1..3, dir), anything else to
 * the HID IN endpoint. */
unsigned char usb_ep_slot(unsigned int ep)
{
    unsigned int xdata ep_addr;
    unsigned char slot;
    unsigned int  n;

    ep_addr = ep;
    slot = 0;
    n = ep & USB_ENDPOINT_NUMBER_MASK;
    if (n == 0) {
        if (ep_addr & USB_ENDPOINT_DIR_MASK)
            slot = DWC3_EP_IDX(0, 1);
        else
            slot = DWC3_EP_IDX(0, 0);
    } else if (dev_config.ep_num[0] == n) {
        slot = ((unsigned char xdata *)&ep_addr)[1];
        slot = EP1_OUT;
        if (ep_addr & USB_ENDPOINT_DIR_MASK)
            goto hi1;
        goto done;
hi1:
        slot = EP1_IN;
    } else if (dev_config.ep_num[1] == n) {
        slot = ((unsigned char xdata *)&ep_addr)[1];
        slot = EP_AUDIO_OUT;
        if (ep_addr & USB_ENDPOINT_DIR_MASK)
            goto hi2;
        goto done;
hi2:
        slot = EP_AUDIO_IN;
    } else if (dev_config.ep_num[EP_NUM_VIDEO] == n) {
        slot = ((unsigned char xdata *)&ep_addr)[1];
        slot = EP3_OUT;
        if (ep_addr & USB_ENDPOINT_DIR_MASK)
            goto hi3;
        goto done;
hi3:
        slot = EP_VIDEO_IN;
    } else {
        slot = EP_HID_IN;
    }
done:
    return slot;
}

/* MEASURED C:4799, 26 B. MS2131 usb_device_ctrl.c:_dwc3_wIndex_to_dep */
/* ------------------------------------------------------------------ MS2131 0xE704, 35 bytes
 * Linux's dwc3_wIndex_to_dep: endpoint address to endpoint record. 0xBB76 turns the address
 * into a slot index; the record is returned only when enabled, and a null pointer is how
 * every caller learns the endpoint does not exist.
 */
struct dwc3_ep *dwc3_wIndex_to_dep(unsigned int windex)
{
    unsigned char i = usb_ep_slot(windex);
    struct dwc3_ep *dep = &dwc->eps[i];

    if (dep->flags & EP_FLAG(DWC3_EP_ENABLED))
        return dep;
    return 0;
}

/* MEASURED C:6476, 102 B. MS2131 usb_device_ctrl.c:_dwc3_ep0_start_trans */
/* ------------------------------------------------------------------ MS2131 0xB4A5, 116 bytes
 * Linux's dwc3_ep0_start_trans: StartTransfer on one endpoint slot unless already started,
 * with the TRB address from the device object.
 */
unsigned char dwc3_ep0_start_trans(unsigned char slot)
{
    struct dwc3_gadget_ep_cmd_params blk;
    unsigned char r;

    if (dwc->eps[slot].flags & EP_FLAG(DWC3_EP_TRANSFER_STARTED))
        return 0;
    memset(&blk, 0, sizeof(blk));
    blk.param0 = 0;                     /* redundant, and in the image */
    blk.param1 = (unsigned long)dwc->ep0_trb;
    r = dwc3_send_gadget_ep_cmd(slot, DWC3_DEPCMD_STARTTRANSFER, &blk);
    if (r)
        return r;
    dwc->ep0_next_event = DWC3_EP0_COMPLETE;
    return 0;
}

/* MEASURED C:64E9, 138 B. MS2131 usb_device_ctrl.c:_dwc3_ep0_prepare_one_trb */
/* ------------------------------------------------------------------ MS2131 0x9FD7, 164 bytes
 * Linux's dwc3_ep0_prepare_one_trb without chaining: fill the EP0 TRB from a Control-Setup
 * template and the caller's three words, set HWO | ISP_IMI and IOC | LST and hand the TRB BY
 * VALUE to 0xBC48; the R5 = 1 copy into the callee's parameter block at XDATA 0x10B0 is that
 * by value pass.
 */
void dwc3_ep0_prepare_one_trb(unsigned char dir, unsigned long bufptr,
                    unsigned long size, unsigned long ctrl)
{
    struct dwc3_trb *p;
    struct dwc3_trb t = {0, 0, sizeof(struct setup_packet), DWC3_TRB_CTRL_IOC |
                         DWC3_TRBCTL_CONTROL_SETUP | DWC3_TRB_CTRL_LST | DWC3_TRB_CTRL_HWO};

    p = &t;
    p->bpl = bufptr;
    p->bph = 0;
    p->size = size;
    p->ctrl = ctrl;
    p->ctrl |= DWC3_TRB_CTRL_ISP_IMI | DWC3_TRB_CTRL_HWO;
    p->ctrl |= DWC3_TRB_CTRL_IOC | DWC3_TRB_CTRL_LST;
    pb_write_desc((unsigned int)dwc->ep0_trb, t);
}

/* MEASURED C:6582, 70 B. MS2131 usb_device_ctrl.c:_dwc3_ep0_start_control_status. Its tail
 * is the one ep0_data_stage_submit ends in (C:646F, from AJMP at C:65C6), which runs into
 * dwc3_ep0_start_trans at C:6476. */
/* ------------------------------------------------------------------ MS2131 0xC888, 84 bytes
 * Linux's dwc3_ep0_start_control_status: the status stage TRB, Control-Status-3
 * after a data stage, Control-Status-2 without one, as three_stage_setup
 * says. The ?: is load bearing: as an if/else over a
 * long, C51 stores each arm with ?C?LSTKXDATA and the function overruns. So is the
 * return: without it the last call is a tail LJMP and the function is a byte short.
 */
void dwc3_ep0_start_control_status(unsigned char n)
{
    unsigned long t;

    t = dwc->three_stage_setup ? DWC3_TRBCTL_CONTROL_STATUS3 : DWC3_TRBCTL_CONTROL_STATUS2;
    dwc3_ep0_prepare_one_trb(n, DWC3_EP0_OUT_BUF, 0, t);
    dwc3_ep0_start_trans(n);
    return;
}

/* MEASURED C:5DAB, 40 B. MS2131 usb_device_ctrl.c:dwc3_ep0_out_start */
/* ------------------------------------------------------------------ MS2131 0xE45E, 41 bytes
 * Linux's dwc3_ep0_out_start: a Control-Setup TRB into the EP0 OUT buffer, the one that
 * receives the next SETUP packet. The return is load bearing as in
 * dwc3_ep0_start_control_status.
 */
void dwc3_ep0_out_start(void)
{
    dwc3_ep0_prepare_one_trb(0, DWC3_EP0_OUT_BUF, sizeof(struct setup_packet),
                             DWC3_TRBCTL_CONTROL_SETUP);
    dwc3_ep0_start_trans(0);
    return;
}

/* MEASURED C:639D, 169 B. MS2131 usb_device_ctrl.c:ep0_vendor_mode_request, edited: S also
 * moves a feature report request to dev_config.if_hid, the HID interface of the full
 * configuration, through the HID feature buffers (MOV DPTR,#119AH at C:63B5 and C:63FE); the
 * copied text misses at C:63AD, item 14/108. */
/* ------------------------------------------------------------------ MS2131 0xA561, 153 bytes
 * Start the data stage of the request just decoded; ep0_expect_in is its direction. On S,
 * long/bulk HID Feature reports (ID 2 or 3) on either if_hid_only or if_hid move through the
 * dedicated HID feature buffers (0x4000 IN / 0x0000 OUT, Note 97 s2); all other requests use
 * the standard EP0 buffers (OUT takes eps[0].maxpacket rather than wLength).
 */
void ep0_vendor_mode_request(void)
{
    if (dwc->ep0_expect_in) {
        if ((setup.wIndex.w == dev_config.if_hid_only || setup.wIndex.w == dev_config.if_hid)
            && (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_LONG)
                || setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_BULK)))
            ep0_data_stage_submit(1, HID_FEATURE_IN_BUF, setup.wLength);
        else
            ep0_data_stage_submit(1, DWC3_EP0_IN_BUF, setup.wLength);
    } else {
        if ((setup.wIndex.w == dev_config.if_hid_only || setup.wIndex.w == dev_config.if_hid)
            && (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_LONG)
                || setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_BULK)))
            ep0_data_stage_submit(0, HID_FEATURE_OUT_BUF, setup.wLength);
        else
            ep0_data_stage_submit(0, DWC3_EP0_OUT_BUF, dwc->eps[0].maxpacket);
    }
}

/* MEASURED C:3EE9, 120 B. MS2131 usb_device_ctrl.c:_dwc3_gadget_set_test_mode */
/* ------------------------------------------------------------------ MS2131 0xACF6, 130 bytes
 * Linux's dwc3_gadget_set_test_mode (gadget.c): the test selector into DCTL TSTCTRL, bits
 * 4..1, and bits 8..5 (ULSTCHNGREQ) cleared as dwc3_gadget_dctl_write_safe does; only
 * selectors 1..5 are accepted. */
/* PROVEN: DEC A / ADD A,#0FBH is a switch over cases 1..5 sharing one body, not a range test. */
unsigned char dwc3_gadget_set_test_mode(unsigned char mode)
{
    unsigned long v;

    v = reg_read32_b(dwc->regs + DWC3_DCTL);
    v &= ~DWC3_DCTL_TSTCTRL_MASK;
    switch (mode) {
    case USB_TEST_J:
    case USB_TEST_K:
    case USB_TEST_SE0_NAK:
    case USB_TEST_PACKET:
    case USB_TEST_FORCE_ENABLE:
        v |= mode << 1;
        break;
    default:
        return EINVAL;
    }
    v &= ~DWC3_DCTL_ULSTCHNGREQ_MASK;
    reg_write32_b(dwc->regs + DWC3_DCTL, v);
    return 0;
}

/* MEASURED C:6EFE, 131 B. MS2131 usb_device_ctrl.c:_dwc3_ep0_handle_test */
/* ------------------------------------------------------------------ MS2131 0xA842, 138 bytes
 * Linux's dwc3_ep0_handle_test, SET_FEATURE(TEST_MODE): the low byte of wIndex must be 0
 * and its high byte a test selector 1..5, and set is nonzero only for SET.
 * The selector is left pending in test_mode_nr with test_mode set;
 * dwc3_ep0_complete_status applies it after the status stage, as USB requires. */
/* PROVEN: the switch is on a long, hence ?C?LCASE and six byte entries. Two long parameters
 * because 0xAE7B's call site evaluates wIndex, pushes it, builds the second long and pops;
 * seen from inside, one parameter and a global build the same. */
unsigned long dwc3_ep0_handle_test(unsigned long windex, unsigned long set)
{
    if ((windex & 0xff) != 0) return EINVAL;
    if (!set) return EINVAL;
    switch (windex >> 8) {
    case USB_TEST_J:
    case USB_TEST_K:
    case USB_TEST_SE0_NAK:
    case USB_TEST_PACKET:
    case USB_TEST_FORCE_ENABLE:
        dwc->test_mode_nr = (unsigned char)(windex >> 8);
        dwc->test_mode = 1;
        break;
    default:
        return EINVAL;
    }
    return 0;
}

/* MEASURED C:6E5D, 47 B. MS2131 usb_device_ctrl.c:_dwc3_ep0_handle_u1 */
/* ------------------------------------------------------------------ MS2131 0xDE9E, 0xDECD
 * Linux's dwc3_ep0_handle_u1 and _u2, SET/CLEAR_FEATURE(U1_ENABLE) and (U2_ENABLE).
 * Accepted only while configured at a DSTS SuperSpeed value, 4 or 5. But dwc->speed holds
 * enum usb_device_speed (0x881D stores 2, 3 or 5), so only 5, USB_SPEED_SUPER, passes.
 * Where Linux sets DCTL INITU1ENA and INITU2ENA these set lpm_u1 and lpm_u2, which
 * dwc3_ep0_handle_status reports back.
 */
unsigned char dwc3_ep0_handle_u1(unsigned char set)
{
    unsigned char m;

    if (usb_state != USB_STATE_CONFIGURED) return EINVAL;
    m = dwc->speed;
    if (m != DWC3_DSTS_SUPERSPEED && m != DWC3_DSTS_SUPERSPEED_PLUS) return EINVAL;
    if (set) lpm_u1 = 1; else lpm_u1 = 0;
    return 0;
}

/* MEASURED C:6FA2, 47 B. MS2131 usb_device_ctrl.c:_dwc3_ep0_handle_u2 */
/* Linux's dwc3_ep0_handle_u2: dwc3_ep0_handle_u1 for U2 */
unsigned char dwc3_ep0_handle_u2(unsigned char set)
{
    unsigned char m;

    if (usb_state != USB_STATE_CONFIGURED) return EINVAL;
    m = dwc->speed;
    if (m != DWC3_DSTS_SUPERSPEED && m != DWC3_DSTS_SUPERSPEED_PLUS) return EINVAL;
    if (set) lpm_u2 = 1; else lpm_u2 = 0;
    return 0;
}

/* MEASURED C:45EF, 166 B. MS2131 usb_device_ctrl.c:_dwc3_ep0_handle_status */
/* ------------------------------------------------------------------ MS2131 0x99DC, 176 bytes
 * GET_STATUS on the recipient in bmRequestType bits 4..0: device, interface, endpoint.
 * wValue must be 0. At SuperSpeed the device status carries U1 and U2 enable in bits 2 and
 * 3; the endpoint status carries the halt bit. The reply is two bytes on EP0. The DCTL read
 * is stored and never used, as in the image.
 * Linux 5.10's dwc3_ep0_handle_status case for case. dwc->speed only ever holds 5 of the two
 * DSTS speeds, USB_SPEED_SUPER, as above; where Linux tests DCTL INITU1ENA and INITU2ENA this
 * tests lpm_u1 and lpm_u2.
 */
unsigned char dwc3_ep0_handle_status(struct setup_packet *pkt)
{
    unsigned long link_state;
    struct usb_status reply = {{0, 0, 0, 0}};
    struct dwc3_ep *ep;
    unsigned char mode;
    unsigned int w;

    w = pkt->wValue.w;
    if (w != 0)
        return EINVAL;
    switch (pkt->bmRequestType & USB_RECIP_MASK) {
    case USB_RECIP_DEVICE:
        mode = dwc->speed;
        if (mode == DWC3_DSTS_SUPERSPEED || mode == DWC3_DSTS_SUPERSPEED_PLUS) {
            link_state = reg_read32_b(dwc->regs + DWC3_DCTL);
            if (lpm_u1)
                reply.b[0] |= 1 << USB_DEV_STAT_U1_ENABLED;
            if (lpm_u2)
                reply.b[0] |= 1 << USB_DEV_STAT_U2_ENABLED;
        }
        break;
    case USB_RECIP_INTERFACE:
        break;
    case USB_RECIP_ENDPOINT:
        ep = dwc3_wIndex_to_dep(pkt->wIndex.w);
        if (!ep)
            return EINVAL;
        if (ep->flags & EP_FLAG(DWC3_EP_STALL))
            reply.b[0] = 1 << USB_ENDPOINT_HALT;
        break;
    default:
        return EINVAL;
    }
    portb_write_block(2, reply.b);      /* the two byte status word */
    return 0;
}

/* MEASURED C:6344, 79 B. MS2131 usb_device_ctrl.c:_dwc3_ep0_handle_endpoint */
/* ------------------------------------------------------------------ MS2131 0xC6DD, 86 bytes
 * Linux's dwc3_ep0_handle_endpoint, SET/CLEAR_FEATURE(ENDPOINT_HALT): wValue must be 0,
 * wIndex names the endpoint and 0xADFA sets or clears the halt. CLEAR leaves an endpoint
 * alone while its bit 2 (DWC3_EP_WEDGE) is set. */
/* PROVEN by the bytes: wValue is tested as two byte compares that both leave to the one
 * EINVAL return at 0xC72D, and the bit 2 test is widened to long with R5 skipped because
 * C51 knows it is zero. The early return form of the same tests is 13 bytes short. */
unsigned char dwc3_ep0_handle_endpoint(struct setup_packet *pkt, unsigned char set)
{
    struct dwc3_ep *ep;
    unsigned char slot;
    unsigned int w;

    slot = usb_ep_slot(pkt->wIndex.w);
    w = pkt->wValue.w;
    if ((unsigned char)w == 0 && (unsigned char)(w >> 8) == 0) {
        ep = dwc3_wIndex_to_dep(pkt->wIndex.w);
        if (!ep)
            return EINVAL;
        if (set != 0 || !(unsigned long)(ep->flags & EP_FLAG(DWC3_EP_WEDGE))) {
            if (__dwc3_gadget_ep_set_halt(slot, set) != 0)
                return EINVAL;
        }
    } else {
        return EINVAL;
    }
    return 0;
}

/* MEASURED C:6E8C, 107 B. MS2131 usb_device_ctrl.c:_dwc3_ep0_handle_device */
/* ------------------------------------------------------------------ MS2131 0xAE7B, 129 bytes
 * Linux's dwc3_ep0_handle_device, SET/CLEAR_FEATURE to the device, on the feature selector in
 * wValue. REMOTE_WAKEUP is accepted and ignored, LTM_ENABLE refused. 0xAE7B and 0xED62 share
 * their prologue, the block at 0xA2B9.
 */
unsigned char dwc3_ep0_handle_device(struct setup_packet *pkt, unsigned char set)
{
    unsigned char status = 0;
    unsigned int  sel = pkt->wValue.w;
    unsigned int  arg = pkt->wIndex.w;

    switch (sel) {
    case USB_DEVICE_REMOTE_WAKEUP:
        break;
    case USB_DEVICE_U1_ENABLE:
        status = dwc3_ep0_handle_u1(set);
        break;
    case USB_DEVICE_U2_ENABLE:
        status = dwc3_ep0_handle_u2(set);
        break;
    case USB_DEVICE_LTM_ENABLE:
        status = EINVAL;
        break;
    case USB_DEVICE_TEST_MODE:
        status = (unsigned char)dwc3_ep0_handle_test(arg, set);
        break;
    default:
        status = EINVAL;
        break;
    }
    return status;
}

/* MEASURED C:62A0, 16 B. MS2131 usb_device_ctrl.c:_dwc3_ep0_handle_intf */
/* ------------------------------------------------------------------ MS2131 0xED62, 20 bytes
 * Linux's dwc3_ep0_handle_intf, SET/CLEAR_FEATURE to an interface: only FUNCTION_SUSPEND
 * is accepted. The for (;;) with gotos
 * is the image's SJMP to the next instruction at 0xED71; a plain switch is two bytes short.
 */
unsigned char dwc3_ep0_handle_intf(struct setup_packet *pkt, unsigned char set)
{
    unsigned char status = 0;
    unsigned int  sel = pkt->wValue.w;

    for (;;) {
        switch (sel) {
        case USB_INTRF_FUNC_SUSPEND:
            goto done;
        default:
            status = EINVAL;
            goto done;
        }
    }
done:
    return status;
}

/* MEASURED C:62ED, 87 B. MS2131 usb_device_ctrl.c:_dwc3_ep0_handle_feature */
/* ------------------------------------------------------------------ MS2131 0xC0E7, 94 bytes
 * Linux's dwc3_ep0_handle_feature, SET_FEATURE and CLEAR_FEATURE, routed on the recipient in
 * bmRequestType bits 4..0; set is nonzero for SET. Each arm reloads pkt and set from this
 * function's parameter block, as the image does.
 */
unsigned char dwc3_ep0_handle_feature(struct setup_packet *pkt, unsigned char set)
{
    unsigned char recipient;
    unsigned char status;

    recipient = pkt->bmRequestType & USB_RECIP_MASK;
    switch (recipient) {
    case USB_RECIP_DEVICE:
        status = dwc3_ep0_handle_device(pkt, set);
        break;
    case USB_RECIP_INTERFACE:
        status = dwc3_ep0_handle_intf(pkt, set);
        break;
    case USB_RECIP_ENDPOINT:
        status = dwc3_ep0_handle_endpoint(pkt, set);
        break;
    default:
        status = EINVAL;
        break;
    }
    return status;
}

/* MEASURED C:6743, 14 B. MS2131 usb_device_ctrl.c:dwc3_ep0_xfernotready */
/* ------------------------------------------------------------------ MS2131 0xEEBA, 15 bytes
 * Linux's dwc3_ep0_xfernotready, its status case only: XferNotReady on EP0 asking for the
 * status stage: unless a request stalled, submit it.
 * A switch with one case, because the image compares with ADD A,#0FEH / JNZ, which C51
 * emits for a switch and not for an if.
 */
void dwc3_ep0_xfernotready(void)
{
    if (ep0_stall) return;
    switch (evt_sub) {
    case DEPEVT_STATUS_CONTROL_STATUS:
        dwc3_ep0_start_control_status(evt_ep_number);
        break;
    }
}

/* MEASURED C:65C8, 106 B. MS2131 usb_device_ctrl.c:dwc3_ep0_inspect_setup */
/* ------------------------------------------------------------------ MS2131 0xBE41, 99 bytes
 * Linux's dwc3_ep0_inspect_setup: the SETUP stage is done; fetch the packet, record
 * whether a data stage follows (three_stage_setup), its direction (ep0_expect_in) and
 * ep0_next_event, run the request, then stall, start the
 * data stage, or go straight to the status stage. The !! is load bearing under OMF2 only: it
 * is the image's MOV R7,#0 / JNB ACC.7 / MOV R7,#1, and a local assigned 0 then 1 comes
 * out as CLR A / MOV R7,A / INC R7, a byte short.
 */
void dwc3_ep0_inspect_setup(void)
{
    ep0_stall = 0;
    usb_setup_fetch();
    if (setup.wLength == 0) {
        dwc->three_stage_setup = 0;
        dwc->ep0_expect_in = 0;
        dwc->ep0_next_event = DWC3_EP0_NRDY_STATUS;
    } else {
        dwc->three_stage_setup = 1;
        dwc->ep0_expect_in = !!(setup.bmRequestType & USB_DIR_IN);
        dwc->ep0_next_event = DWC3_EP0_NRDY_DATA;
    }

    usb_setup();
    if (ep0_stall) {
        dwc3_ep0_stall_and_restart();
        return;
    }
    if (dwc->three_stage_setup != 0) {
        dwc->ep0state = EP0_DATA_PHASE;
        ep0_vendor_mode_request();
        return;
    }
    dwc->ep0state = EP0_STATUS_PHASE;
}

/* MEASURED C:6632, 26 B. MS2131 usb_device_ctrl.c:dwc3_ep0_complete_data, edited: S sets
 * ep0_had_data_stage (C:6639); the copied text misses there, item 3/18. */
/* ------------------------------------------------------------------ MS2131 0xEB5A, 24 bytes
 * Linux's dwc3_ep0_complete_data: the data stage is done; an OUT stage's data goes to
 * ep0_setup, and ep0state and ep0_next_event move on to the status stage. Must follow
 * dwc3_ep0_inspect_setup in the file, see the header.
 */
void dwc3_ep0_complete_data(void)
{
    if (evt_ep_number == 0)
        ep0_setup();
    ep0_had_data_stage = 1;                     /* S: suppress Control-Setup rearm after status */
    dwc->ep0state = EP0_STATUS_PHASE;
    dwc->ep0_next_event = DWC3_EP0_NRDY_STATUS;
}

/* MEASURED C:5DF1, 43 B. MS2131 usb_device_ctrl.c:dwc3_ep0_complete_status, edited: S rearms
 * EP0 for the next SETUP packet only after a transfer without a data stage (C:5E13); the copied
 * text misses there, item 40/41. */
/* ------------------------------------------------------------------ MS2131 0xE16C, 43 bytes
 * Linux's dwc3_ep0_complete_status: the status stage is done; apply a test mode
 * SET_FEATURE left pending, then wait for the next SETUP packet.
 */
void dwc3_ep0_complete_status(void)
{
    if (dwc->test_mode) {
        dwc3_gadget_set_test_mode(dwc->test_mode_nr);
        dwc->test_mode = 0;
    }
    dwc->ep0state = EP0_SETUP_PHASE;
    if (!ep0_had_data_stage)                    /* S: 2-stage only; 3-stage leaves EP0 unarmed */
        dwc3_ep0_out_start();
}

/* MEASURED C:664C, 50 B. MS2131 usb_device_ctrl.c:dwc3_ep0_xfer_complete, edited: S clears
 * ep0_had_data_stage when a SETUP stage completes (C:6671); the copied text misses there, item
 * 43/47. */
/* ------------------------------------------------------------------ MS2131 0xE60B, 37 bytes
 * Linux's dwc3_ep0_xfer_complete: XferComplete on EP0; the transfer is no longer started, and
 * the stage that completed decides what runs next. Cases in source order setup, data,
 * status give the image's data, status, setup chain.
 */
void dwc3_ep0_xfer_complete(void)
{
    dwc->eps[evt_ep_number].flags &= ~EP_FLAG(DWC3_EP_TRANSFER_STARTED);
    switch (dwc->ep0state) {
    case EP0_SETUP_PHASE:
        ep0_had_data_stage = 0;                 /* S: reset 3-stage flag before decoding SETUP */
        dwc3_ep0_inspect_setup();
        break;
    case EP0_DATA_PHASE:
        dwc3_ep0_complete_data();
        break;
    case EP0_STATUS_PHASE:
        dwc3_ep0_complete_status();
        break;
    }
}

/* MEASURED C:667E, 52 B. MS2131 usb_device_ctrl.c:dwc3_ep0_interrupt */
/* ------------------------------------------------------------------ MS2131 0xE03E, 44 bytes
 * Linux's dwc3_ep0_interrupt: one endpoint event, XferComplete, XferNotReady, or EPCmdCmplt
 * of EndTransfer, which clears the started bit. Cases in source order XferComplete,
 * XferNotReady, EPCmdCmplt give the image's XferNotReady, EPCmdCmplt, XferComplete chain.
 */
void dwc3_ep0_interrupt(void)
{
    switch (evt_kind) {
    case DWC3_DEPEVT_XFERCOMPLETE:
        dwc3_ep0_xfer_complete();
        break;
    case DWC3_DEPEVT_XFERNOTREADY:
        dwc3_ep0_xfernotready();
        dwc->ep0_next_event = DWC3_EP0_COMPLETE;
        break;
    case DWC3_DEPEVT_EPCMDCMPLT:
        if (cur_event[0] == DWC3_DEPCMD_ENDTRANSFER)   /* DEPEVT_PARAMETER_CMD */
            dwc->eps[evt_ep_number].flags &= ~EP_FLAG(DWC3_EP_TRANSFER_STARTED);
        break;
    }
}

/* MEASURED C:5DD3, 22 B. MS2131 usb_device_ctrl.c:dwc3_ep0_stall_and_restart */
/* ------------------------------------------------------------------ MS2131 0xE5E6, 37 bytes
 * Linux's dwc3_ep0_stall_and_restart: endpoint 1's and endpoint 0's flags back to
 * DWC3_EP_ENABLED around the EP0 stall, ep0state to setup, and wait for
 * the next SETUP packet.
 */
void dwc3_ep0_stall_and_restart(void)
{
    dwc->eps[1].flags = DWC3_EP_ENABLED;
    __dwc3_gadget_ep_set_halt(0, 1);
    dwc->eps[0].flags = DWC3_EP_ENABLED;
    dwc->ep0state = EP0_SETUP_PHASE;
    dwc3_ep0_out_start();
}

/* MEASURED C:6446, 48 B. MS2131 usb_device_ctrl.c:_ep0_data_stage_submit */
/* ------------------------------------------------------------------ MS2131 0xDA70, 55 bytes
 * The data stage TRB, Control-Data, at buffer a for b bytes. The return is load
 * bearing as in dwc3_ep0_start_control_status.
 */
void ep0_data_stage_submit(unsigned char n, unsigned long a, unsigned long b)
{
    dwc3_ep0_prepare_one_trb(n, a, b, DWC3_TRBCTL_CONTROL_DATA);
    dwc3_ep0_start_trans(n);
    return;
}

sfr REGB_D0     = 0xD9;
sfr REGB_D1     = 0xDA;
sfr REGB_D2     = 0xDB;
sfr REGB_D3     = 0xDC;
sfr REGB_ADDR_L = 0xDD;
sfr REGB_ADDR_H = 0xDE;

/* MEASURED C:7434, 75 B. MS2131 usb_setup_fetch.c:usb_setup_fetch */
/* MS2131 0xCDCE. Copy the SETUP packet out of the controller's memory into DATA for
 * dwc3_ep0_inspect_setup; Linux reads it in place from DMA memory. */
void usb_setup_fetch(void)
{
    unsigned int t;

    REGB_ADDR_L = (unsigned char)DWC3_EP0_OUT_BUF;
    REGB_ADDR_H = DWC3_EP0_OUT_BUF >> 8;

    setup.bmRequestType = REGB_D0;
    setup.bRequest      = REGB_D1;
    setup.wValue.w      = ((unsigned int)REGB_D3 << 8) + REGB_D2;

    setup.wIndex.w = REGB_D0;
    t = REGB_D1 << 8;
    setup.wIndex.w += t;

    setup.wLength = REGB_D2;
    t = REGB_D3 << 8;
    setup.wLength += t;
}
