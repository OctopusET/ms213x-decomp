/* MS2131 firmware, matching reconstruction: the USB device layer, endpoint 0 control
 * transfers on the DesignWare USB3 device core.
 *
 * ONE VENDOR MODULE (round 108 partition, M_A255), built as one file in round 109. It takes
 * a control transfer through its three stages as the core reports them, answers the
 * standard requests GET_STATUS and SET/CLEAR_FEATURE, and programs the core for the data
 * and status stages. Most of it is Linux 5.10's drivers/usb/dwc3/ep0.c function for
 * function, and those take the Linux names (dwc3_gadget_set_test_mode is gadget.c's):
 *
 *   dwc3_ep0_interrupt             0xE03E   44  endpoint event dispatch on DATA 0x15
 *   dwc3_ep0_xfer_complete         0xE60B   37  XferComplete: dispatch on ep0state
 *   dwc3_ep0_xfernotready          0xEEBA   15  XferNotReady: the status stage
 *   dwc3_ep0_inspect_setup         0xBE41   99  SETUP stage done: fetch and run the request
 *   dwc3_ep0_complete_data         0xEB5A   24  data stage done
 *   dwc3_ep0_complete_status       0xE16C   43  status stage done: apply a test mode
 *   dwc3_ep0_stall_and_restart     0xE5E6   37  stall EP0 and rearm it
 *   dwc3_ep0_handle_feature        0xC0E7   94  SET/CLEAR_FEATURE, routed on the recipient
 *   dwc3_ep0_handle_device         0xAE7B  129  device recipient: U1, U2, TEST_MODE
 *   dwc3_ep0_handle_intf           0xED62   20  interface recipient
 *   dwc3_ep0_handle_endpoint       0xC6DD   86  endpoint recipient: ENDPOINT_HALT
 *   dwc3_ep0_handle_status         0x99DC  176  GET_STATUS
 *   dwc3_ep0_handle_u1             0xDE9E   47  U1_ENABLE
 *   dwc3_ep0_handle_u2             0xDECD   47  U2_ENABLE
 *   dwc3_ep0_handle_test           0xA842  138  TEST_MODE selector check
 *   dwc3_gadget_set_test_mode      0xACF6  130  DCTL test control field
 *   ep0_vendor_mode_request        0xA561  153  choose the data stage buffer
 *   ep0_data_stage_submit          0xDA70   55  data stage TRB
 *   dwc3_ep0_start_control_status  0xC888   84  status stage TRB
 *   dwc3_ep0_prepare_one_trb       0x9FD7  164  fill the EP0 TRB and hand it to the core
 *   dwc3_ep0_out_start             0xE45E   41  rearm EP0 for the next SETUP packet
 *   dwc3_ep0_start_trans           0xB4A5  116  start the transfer on an endpoint
 *   dwc3_wIndex_to_dep             0xE704   35  endpoint number to endpoint record
 *
 * and the common block segment C51 lifts out of them: 0xA255..0xA2F1, 157 bytes, 25 entries
 * at 0xA255 A257 A25C A25F A267 A26A A275 A277 A27D A27E A28D A2A2 A2A6 A2AF A2B2 A2B9 A2BD
 * A2C3 A2CC A2D2 A2DA A2DD A2E4 A2EB A2EC. tools/c51unitfit finds the whole 157 byte body at
 * 0xA255 with every entry at its own offset, deficit 0, and there is NO stand-in: every
 * function here is firmware at a real address.
 *
 * ep0_vendor_mode_request and ep0_data_stage_submit do the data stage Linux's
 * __dwc3_ep0_do_control_data does, in another shape; their names are the manifest's.
 * Callers outside the module resolve 0x99DC, 0x9FD7, 0xB4A5, 0xC0E7 and 0xE03E by these
 * names. dwc3_ep0_out_start is a member though the round 113 map had it alone: it matches
 * under this module's directive set with the module's return idiom, two of its three
 * callers are here, the parameter block it fills is dwc3_ep0_prepare_one_trb's, and
 * tools/c51partcheck admits it.
 *
 * THE HARDWARE:
 * INFERRED: from the constants the bytes carry, which agree with Linux's DCTL,
 * DEPEVT, DEPCMD, TRBCTL and ch9 values throughout (dwc3.h, usb.h). The state is struct dwc3
 * (dwc3.h) through the generic pointer dwc.
 *
 * DIRECTIVES. CODE LARGE OPTIMIZE(9,SPEED) C51VER(956) OMF2, REGFILE usb_device_ctrl.reg,
 * one set for every row.
 * MEASURED: each directive on this file:
 *   LARGE      CODE SMALL gives a 178 byte segment and 12 rows miss.
 *   9, SPEED   8 cuts no common block at all; SIZE gives 160 bytes and 16 rows miss. 11 is
 *              indistinguishable from 9.
 *   OMF2       without it 0xBE41 overruns to 101: the !! in dwc3_ep0_inspect_setup compiles
 *              as an if/else, not MOV R7,#0 / JNB / MOV R7,#1.
 *   C51VER     V9.61 misses 0xAE7B (123 of 129), 0xC888 and 0xDA70 (a byte short each);
 *              V9.59 and V9.60a give a 161 byte segment and seven rows miss.
 *   REGFILE    one line, LX51's $1E0008E0 _usb_ep_slot: 0xBB76 destroys R5..R7 only, so
 *              0x99DC and 0xC6DD keep the packet pointer in R1:R2:R3 across it as the
 *              image does. Without it the segment is 166 bytes in 30 entries and 0x99DC,
 *              0xC0E7 and 0xC6DD miss.
 * Under OMF2 an absolute address is a link fixup like any other symbol, so the module
 * declares the RAM it shares as extern and its own RAM as parameters and locals; nothing
 * here is pinned with _at_.
 *
 * WHERE THE C IS UNNATURAL, AND WHY:
 * MEASURED: every item below was tested on this file and is marked at its site.
 *   Definition order is bottom up, callees first, and one pair is load bearing:
 *       dwc3_ep0_inspect_setup must precede dwc3_ep0_complete_data, or the two trade the
 *       0xA2DA and 0xA2DD entries and 0xBE41 and 0xEB5A miss. Written top down, callers
 *       first, the segment is 163 bytes and five rows miss.
 *   dwc3_ep0_handle_endpoint tests wValue as two byte compares and widens the bit 2 test to
 *       long.
 *   dwc3_ep0_handle_intf is a for (;;) switch with gotos, for the SJMP to the next
 *       instruction at 0xED71.
 *   dwc3_ep0_xfernotready is a switch with one case: the image compares with ADD A,#0FEH /
 *       JNZ.
 *   dwc3_ep0_xfer_complete and dwc3_ep0_interrupt list their cases in the reverse of the
 *       image's compare chain, because C51 emits the chain in reverse.
 *   dwc3_ep0_start_control_status, ep0_data_stage_submit and dwc3_ep0_out_start end in an
 *       explicit return, for LCALL / RET instead of a tail LJMP; without it each is a byte
 *       short.
 *   dwc3_ep0_start_control_status selects its control word with ?: ; as an if/else it
 *       overruns.
 *   dwc3_ep0_handle_test takes two long parameters, which is the shape of 0xAE7B's call
 *       site.
 *   dwc3_ep0_start_trans stores blk.param0 after the memset that already cleared it, as the
 *       image does, and dwc3_ep0_handle_status stores the DCTL word it never reads.
 */

#include <string.h>
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

/* ep0.c tests the endpoint flags as a byte; dwc3_gadget.c widens them to long. */
#define EP_FLAG(f)  ((unsigned char)(f))

/* The HID feature reports' data stage buffers in window B; what else lives there is unknown */
#define HID_FEATURE_IN_BUF      0x4000UL
#define HID_FEATURE_OUT_BUF     0UL

struct usb_status { unsigned char b[4]; };

extern unsigned char usb_ep_slot(unsigned int ep);                      /* 0xBB76 */
extern unsigned char dwc3_send_gadget_ep_cmd(unsigned char epnum, unsigned long cmd,
                               struct dwc3_gadget_ep_cmd_params *params); /* 0x4BB9 */
extern void ep0_setup(void);                                            /* 0xB519 */
extern void usb_setup_fetch(void);                                      /* 0xCDCE */
extern void usb_setup(void);                                            /* 0x89DD */

/* ------------------------------------------------------------------ 0xE704, 35 bytes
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

/* ------------------------------------------------------------------ 0xB4A5, 116 bytes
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

/* ------------------------------------------------------------------ 0x9FD7, 164 bytes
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

/* ------------------------------------------------------------------ 0xC888, 84 bytes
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

/* ------------------------------------------------------------------ 0xDA70, 55 bytes
 * The data stage TRB, Control-Data, at buffer a for b bytes. The return is load
 * bearing as in dwc3_ep0_start_control_status.
 */
void ep0_data_stage_submit(unsigned char n, unsigned long a, unsigned long b)
{
    dwc3_ep0_prepare_one_trb(n, a, b, DWC3_TRBCTL_CONTROL_DATA);
    dwc3_ep0_start_trans(n);
    return;
}

/* ------------------------------------------------------------------ 0xE45E, 41 bytes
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

/* ------------------------------------------------------------------ 0xA561, 153 bytes
 * Start the data stage of the request just decoded; ep0_expect_in is its direction. A
 * request to the HID only configuration's interface for one of its long feature reports
 * moves through the HID feature buffers, any other through the EP0 buffers. The OUT case of
 * the second kind takes its length from eps[0].maxpacket, not from wLength.
 */
void ep0_vendor_mode_request(void)
{
    if (dwc->ep0_expect_in) {
        if (setup.wIndex.w == dev_config.if_hid_only
            && (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_LONG)
                || setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_BULK)))
            ep0_data_stage_submit(1, HID_FEATURE_IN_BUF, setup.wLength);
        else
            ep0_data_stage_submit(1, DWC3_EP0_IN_BUF, setup.wLength);
    } else {
        if (setup.wIndex.w == dev_config.if_hid_only
            && (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_LONG)
                || setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_BULK)))
            ep0_data_stage_submit(0, HID_FEATURE_OUT_BUF, setup.wLength);
        else
            ep0_data_stage_submit(0, DWC3_EP0_OUT_BUF, dwc->eps[0].maxpacket);
    }
}

/* ------------------------------------------------------------------ 0xACF6, 130 bytes
 * Linux's dwc3_gadget_set_test_mode (gadget.c): the test selector into DCTL TSTCTRL, bits
 * 4..1, and bits 8..5 (ULSTCHNGREQ) cleared as dwc3_gadget_dctl_write_safe does; only
 * selectors 1..5 are accepted.
 * PROVEN: DEC A / ADD A,#0FBH is a switch over cases 1..5 sharing one body, not a range
 * test.
 */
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
        v |= mode << 1;                 /* DCTL.TSTCTRL bits[4:1] */
        break;
    default:
        return EINVAL;
    }
    v &= ~DWC3_DCTL_ULSTCHNGREQ_MASK;   /* clear ULSTCHNGREQ before writing DCTL */
    reg_write32_b(dwc->regs + DWC3_DCTL, v);
    return 0;
}

/* ------------------------------------------------------------------ 0xA842, 138 bytes
 * Linux's dwc3_ep0_handle_test, SET_FEATURE(TEST_MODE): the low byte of wIndex must be 0
 * and its high byte a test selector 1..5, and set is nonzero only for SET.
 * The selector is left pending in test_mode_nr with test_mode set;
 * dwc3_ep0_complete_status applies it after the status stage, as USB requires.
 * PROVEN: the switch is on a long, hence ?C?LCASE and six byte entries. Two long parameters
 * because 0xAE7B's call site evaluates wIndex, pushes it, builds the second long and pops;
 * seen from inside, one parameter and a global build the same.
 */
unsigned long dwc3_ep0_handle_test(unsigned long windex, unsigned long set)
{
    if ((windex & 0xff) != 0) return EINVAL; /* USB 2.0 9.4.9: wIndex low byte must be 0 */
    if (!set) return EINVAL;                 /* TEST_MODE cannot be cleared */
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

/* ------------------------------------------------------------------ 0xDE9E, 0xDECD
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

/* ------------------------------------------------------------------ 0x99DC, 176 bytes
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
        /* Vendor bug/quirk: compares enum usb_device_speed (5 = SS) against DSTS values (4/5) */
        if (mode == DWC3_DSTS_SUPERSPEED || mode == DWC3_DSTS_SUPERSPEED_PLUS) {
            link_state = reg_read32_b(dwc->regs + DWC3_DCTL); /* read and discarded (in image) */
            if (lpm_u1)
                reply.b[0] |= 1 << USB_DEV_STAT_U1_ENABLED;
            if (lpm_u2)
                reply.b[0] |= 1 << USB_DEV_STAT_U2_ENABLED;
        }
        break;
    case USB_RECIP_INTERFACE:
        break;                          /* USB 2.0 9.4.5: interface status reserved (0x0000) */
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

/* ------------------------------------------------------------------ 0xC6DD, 86 bytes
 * Linux's dwc3_ep0_handle_endpoint, SET/CLEAR_FEATURE(ENDPOINT_HALT): wValue must be 0,
 * wIndex names the endpoint and 0xADFA sets or clears the halt. CLEAR leaves an endpoint
 * alone while its bit 2 (DWC3_EP_WEDGE) is set.
 * PROVEN by the bytes: wValue is tested as two byte compares that both leave to the one
 * EINVAL return at 0xC72D, and the bit 2 test is widened to long with R5 skipped because
 * C51 knows it is zero. The early return form of the same tests is 13 bytes short.
 */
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

/* ------------------------------------------------------------------ 0xAE7B, 129 bytes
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

/* ------------------------------------------------------------------ 0xED62, 20 bytes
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

/* ------------------------------------------------------------------ 0xC0E7, 94 bytes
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

/* ------------------------------------------------------------------ 0xE5E6, 37 bytes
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

/* ------------------------------------------------------------------ 0xEEBA, 15 bytes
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

/* ------------------------------------------------------------------ 0xBE41, 99 bytes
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
    if (setup.wLength == 0) {           /* 2-stage control transfer: SETUP -> STATUS */
        dwc->three_stage_setup = 0;
        dwc->ep0_expect_in = 0;
        dwc->ep0_next_event = DWC3_EP0_NRDY_STATUS;
    } else {                            /* 3-stage control transfer: SETUP -> DATA -> STATUS */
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

/* ------------------------------------------------------------------ 0xEB5A, 24 bytes
 * Linux's dwc3_ep0_complete_data: the data stage is done; an OUT stage's data goes to
 * ep0_setup, and ep0state and ep0_next_event move on to the status stage. Must follow
 * dwc3_ep0_inspect_setup in the file, see the header.
 */
void dwc3_ep0_complete_data(void)
{
    if (evt_ep_number == 0)
        ep0_setup();
    dwc->ep0state = EP0_STATUS_PHASE;
    dwc->ep0_next_event = DWC3_EP0_NRDY_STATUS;
}

/* ------------------------------------------------------------------ 0xE16C, 43 bytes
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
    dwc3_ep0_out_start();
}

/* ------------------------------------------------------------------ 0xE60B, 37 bytes
 * Linux's dwc3_ep0_xfer_complete: XferComplete on EP0; the transfer is no longer started, and
 * the stage that completed decides what runs next. Cases in source order setup, data,
 * status give the image's data, status, setup chain.
 */
void dwc3_ep0_xfer_complete(void)
{
    dwc->eps[evt_ep_number].flags &= ~EP_FLAG(DWC3_EP_TRANSFER_STARTED);
    switch (dwc->ep0state) {
    case EP0_SETUP_PHASE:  dwc3_ep0_inspect_setup(); break;
    case EP0_DATA_PHASE:   dwc3_ep0_complete_data(); break;
    case EP0_STATUS_PHASE: dwc3_ep0_complete_status(); break;
    }
}

/* ------------------------------------------------------------------ 0xE03E, 44 bytes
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
