/* MS2131 firmware, matching reconstruction: the DWC3 device controller gadget layer, vendor
 * module M_254B.
 *
 * THE MODULE is the vendor's port of Linux drivers/usb/dwc3/gadget.c (the members follow
 * Linux 5.x; dwc3_gadget_dctl_write_safe is not in 5.4 and is in 5.10), with the vendor's
 * endpoint table in place of the request lists. Each member keeps its Linux name:
 *
 *   0x4BB9 dwc3_send_gadget_ep_cmd            0x8B91 __dwc3_gadget_kick_transfer
 *   0x4FEA dwc3_gadget_set_ep_config          0x9E8E dwc3_gadget_reset_interrupt
 *   0x557B __dwc3_prepare_one_trb             0xADFA __dwc3_gadget_ep_set_halt
 *   0x5906 __dwc3_gadget_ep_enable            0xB071 __dwc3_gadget_start
 *   0x7501 dwc3_gadget_init_in_out_endpoint   0xB88F dwc3_gadget_init_endpoint
 *   0x8567 dwc3_gadget_run_stop               0xBB0D dwc3_gadget_set_speed
 *   0x881D dwc3_gadget_conndone_interrupt     0xC36D dwc3_send_clear_stall_ep_cmd
 *   0x8AB8 dwc3_stop_active_transfer          0xC687 dwc3_clear_stall_all_ep
 *   0xC9D5 dwc3_gadget_start_config           0xD871 dwc3_gadget_ep_set_desc (vendor)
 *   0xCAC5 dwc3_gadget_init_control_endpoint  0xDB13 dwc3_gadget_init_endpoints
 *   0xD13C __dwc3_gadget_ep_disable           0xDB49 dwc3_gadget_init (vendor subset)
 *   0xDCB6 dwc3_gadget_set_xfer_resource      0xDF88 dwc3_gadget_dctl_write_safe
 *   0xE654 dwc3_gadget_ep_get_transfer_index  0xEB0F dwc3_gadget_enable_irq
 *
 * ROWS: the 26 members, four in-function tails (0x4DC5, 0x8644, 0x9F1E, 0x9F2B: the two
 * identical reads of an extern register reader, kept after their function) and the 147 entries
 * of the common block segment 0x254B..0x2A58, 1294 bytes, which this file builds whole at the
 * image's offsets (tools/c51unitfit deficit 0).
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2 C51VER(956). Without OMF2 six members miss,
 * 0x8567 among them. Without C51VER(956), plain V9.60.7, 23 of 26 functions match: 0xC36D and
 * 0xDCB6 fold their final call into LJMP and 0x4FEA comes out 9 bytes short (1223 bytes of the
 * segment in place). That is a source form not yet found.
 *
 * THE MACROS are Linux's with the value widened before the mask: DWC3_DEPCFG_*(n) is
 * (((u32)(n) & mask) << shift). 0x4FEA builds only that way (the image widens first, then masks),
 * and only with param0 written EP_TYPE | MAX_PACKET_SIZE, Linux's operand order. BIT(n) is
 * 1UL << n, which is why every flag test in the image widens to a long first.
 *
 * THE SITE COUNTS THE ORDER IMPLIES. C51 lays the blocks out by falling saving, n*(c-3)-(c+1)
 * summed over sites, ties to the earliest first full site. The memset(params) copies are one
 * series of reordered pairs: every remaining memset site counts toward the pair being cut, so
 * with k sites the copy saves 8k-12 and the next one 16 less. The image has six copies, and
 * 0x28D8, cut after the last one, saves 10 from its surviving sites alone, so the last copy saves
 * at least 10: thirteen memset sites (copies at 92 76 60 44 28 12), seven of them in members.
 * Against that ladder, 0x26CD (the reg_write32 value store, 3 member sites) is cut before
 * 0x26D4 (the reg_write32_b store, 8 + 3 member sites) and after 0x26DB (40 from members): the
 * removed code writes through the plain register pair, not the _b pair. 0x2870 (--timeout on a
 * u16) holds four sites, not five. With the member's text in the older ep_enable, 0x2708 and
 * 0x272A save the same (with dwc3_stop_active_transfer moved to the end of the file 0x272A is
 * cut first), and 0x271A, which lies between them, moves only in steps of 3: one more 0x2723
 * tail puts it ahead of 0x2708 as well. So 0x272A holds one 0x272F tail fewer than that text
 * gives (see the older ep_enable).
 *
 * FILE ORDER, from the segment: the memset copies are pairs of consecutive sites in file order:
 * (0xADFA, 0xC36D), then 0xDCB6, 0xC9D5, 0x4FEA and 0x8AB8 each with its removed copy right
 * after it, then (the older __dwc3_gadget_ep_enable, 0x8B91); the older kick_transfer's memset
 * is the thirteenth and stays inline. 0x2643 needs 0xD13C's dep = &dwc->eps[epnum] as a full
 * site, which C51 pairs only when 0xD13C comes before 0x5906.
 * MEASURED: the rest of the file order is tie breaks.
 *
 * REMOVED BY THE LINKER. The image proves far more code than the members. What is written:
 *   - an older copy of fourteen members (suffix _old, the name chosen): each is a second full
 *     site of blocks whose only surviving site is the member (listed on each), and the #0000
 *     entries 0x25BA 0x25CC 0x2735 0x2761 0x27A7 0x27BA 0x2910 are their locals and parameter
 *     blocks, which LX51 did not allocate. Most are the member's text. The older ep command
 *     writes through the plain register pair (the pair main-context code uses, as run_stop,
 *     set_speed and enable_irq do); the copy of 0x557B has no type switch and no isochronous
 *     mult; the copy of 0x7501 gives endpoint 9 another bInterval; the copy of 0x5906 is the
 *     Linux form (for bulk and interrupt endpoints it issues StartTransfer itself); the copies
 *     write TRBs through a removed writer whose parameter block resolves to #0000 (0x25FC). Its
 *     fourth TRB write, which round 112 held in a stand-in, is an older dwc3_ep0_out_start's
 *     Control-Setup TRB, the template ?CO?DWC3_GADGET ends with.
 *   - two Linux functions the vendor ported and never called: dwc3_send_gadget_generic_command
 *     (the pre-4.14 text) and dwc3_gadget_set_link_state.
 *   - BY BLOCK ORDER ONLY, three functions no Linux text supplies, each one site of a known shape
 *     and nothing else: dwc3_gadget_keep_connect (0x26CE), dwc3_ep_xfer_isoc (0x2801) and
 *     dwc3_ep0_trb_params (0x2893 and 0x277B). Every block they are a site of pays without them;
 *     without each, one or two blocks are cut out of the image's order.
 * MEASURED: each removed function's note records what breaks without it on this file with the
 * real compiler (1294 bytes in place with it). No function here exists only to make the build
 * match.
 * NOT FIXED BY THE IMAGE, chosen: the names of the removed functions; trb_write_old's name; the
 * timeout of the generic command; endpoint 9's bInterval in the older init_in_out_endpoint; the
 * place of the older init_control_endpoint (a tie break, see its note).
 */

#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

typedef unsigned char  u8;
typedef unsigned int   u16;
typedef unsigned long  u32;

#define BIT(n)          (1UL << (n))

/* ch9 max packet sizes: EP0 at SuperSpeed and below, bulk at each speed, SuperSpeed burst */
#define EP0_MAXPACKET_SUPER             512
#define EP0_MAXPACKET                   64
#define BULK_MAXPACKET_SUPER            1024
#define BULK_MAXPACKET_HIGH             512
#define BULK_MAXPACKET_FULL             64
#define MAXBURST_SUPER                  16

/* The vendor's fixed endpoint plan (dwc3_gadget_init_in_out_endpoint) */
#define AUDIO_OUT_MAXPACKET             192     /* 48 kHz, 2 channels, 16 bit, a millisecond */
#define AUDIO_BINTERVAL                 4       /* 2^(4-1) microframes, 1 ms */
#define VIDEO_ISO_MAXPACKET             1024
#define HID_BINTERVAL                   10

/* Endpoints 3 and 9 have one TRB before the link TRB, the others two */
#define EP_SINGLE_TRB(n)                ((n) == EP1_IN || (n) == EP_HID_IN)

#define DEPCMD_TIMEOUT                  1000    /* polls; Linux 5.10 has 5000 */
#define DGCMD_TIMEOUT                   500     /* Linux's */
#define RUN_STOP_TIMEOUT                500     /* Linux's */
#define LINK_STATE_RETRIES              10000   /* Linux's */

#define DWC3_LINK_STATE_SS_DIS          4
#define DWC3_DALEPENA_ALL               0xffff  /* endpoints 0 to 15 */

#define DWC3_ENDPOINTS_NUM              10

#define DWC3_GUSB2PHYCFG(n)             (0xc200 + ((n) * 0x04))
#define DWC3_DEVTEN                     0xc708
#define DWC3_DSTS                       0xc70c
#define DWC3_DALEPENA                   0xc720
#define DWC3_DGCMDPAR                   0xc710
#define DWC3_DGCMD                      0xc714
#define DWC3_DGCMD_CMDACT               BIT(10)
#define DWC3_DGCMD_STATUS(n)            (((n) >> 12) & 0x0F)
#define DWC3_DEP_BASE(n)                (0xc800 + ((n) * 0x10))

#define DWC3_DEPCMDPAR2                 0x00
#define DWC3_DEPCMDPAR1                 0x04
#define DWC3_DEPCMDPAR0                 0x08
#define DWC3_DEPCMD                     0x0c

#define DWC3_GUSB2PHYCFG_SUSPHY         BIT(6)
#define DWC3_GUSB2PHYCFG_ENBLSLPM       BIT(8)

#define DWC3_DCFG_SPEED_MASK            (7 << 0)
#define DWC3_DCFG_SUPERSPEED            (4 << 0)
#define DWC3_DCFG_HIGHSPEED             (0 << 0)
#define DWC3_DCFG_FULLSPEED             (1 << 0)
#define DWC3_DCFG_LOWSPEED              (2 << 0)

#define DWC3_DCTL_RUN_STOP              BIT(31)
#define DWC3_DCTL_HIRD_THRES_MASK       (0x1fUL << 24)
#define DWC3_DCTL_KEEP_CONNECT          BIT(19)

#define DWC3_DEVTEN_EVNTOVERFLOWEN      BIT(11)
#define DWC3_DEVTEN_CMDCMPLTEN          BIT(10)
#define DWC3_DEVTEN_EOPFEN              BIT(6)
#define DWC3_DEVTEN_WKUPEVTEN           BIT(4)
#define DWC3_DEVTEN_CONNECTDONEEN       BIT(2)
#define DWC3_DEVTEN_USBRSTEN            BIT(1)

#define DWC3_DSTS_DEVCTRLHLT            BIT(22)
#define DWC3_DSTS_CONNECTSPD            (7 << 0)
#define DWC3_DSTS_HIGHSPEED             (0 << 0)
#define DWC3_DSTS_USBLNKST_MASK         (0x0f << 18)
#define DWC3_DSTS_USBLNKST(n)           (((n) & DWC3_DSTS_USBLNKST_MASK) >> 18)
#define DWC3_DSTS_DCNRD                 BIT(29)
#define DWC3_DSTS_SOFFN(n)              (((n) >> 3) & 0x3fff)
#define DWC3_DCTL_ULSTCHNGREQ(n)        (((u32)(n) << 5) & DWC3_DCTL_ULSTCHNGREQ_MASK)
#define DWC3_DCTL_INITU2ENA             BIT(12)
#define DWC3_DCTL_INITU1ENA             BIT(10)

#define DWC3_DALEPENA_EP(n)             BIT(n)

#define DWC3_DEPCMD_PARAM(x)            ((u32)(x) << 16)
#define DWC3_DEPCMD_GET_RSC_IDX(x)      (((x) >> 16) & 0x7f)
#define DWC3_DEPCMD_STATUS(x)           (((x) >> 12) & 0x0F)
#define DWC3_DEPCMD_HIPRI_FORCERM       BIT(11)
#define DWC3_DEPCMD_CLEARPENDIN         BIT(11)
#define DWC3_DEPCMD_CMDACT              BIT(10)
#define DWC3_DEPCMD_CMDIOC              BIT(8)
#define DWC3_DEPCMD_CMD(x)              ((x) & 0xf)

#define DEPEVT_TRANSFER_NO_RESOURCE     1
#define DEPEVT_TRANSFER_BUS_EXPIRY      2

#define DWC3_DEPXFERCFG_NUM_XFER_RES(n) ((n) & 0xffff)

#define DWC3_DEPCFG_EP_TYPE(n)          (((u32)(n) & 0x3) << 1)
#define DWC3_DEPCFG_MAX_PACKET_SIZE(n)  (((u32)(n) & 0x7ff) << 3)
#define DWC3_DEPCFG_FIFO_NUMBER(n)      (((u32)(n) & 0x1f) << 17)
#define DWC3_DEPCFG_BURST_SIZE(n)       (((u32)(n) & 0xf) << 22)
#define DWC3_DEPCFG_XFER_COMPLETE_EN    BIT(8)
#define DWC3_DEPCFG_XFER_IN_PROGRESS_EN BIT(9)
#define DWC3_DEPCFG_XFER_NOT_READY_EN   BIT(10)
#define DWC3_DEPCFG_STREAM_EVENT_EN     BIT(13)
#define DWC3_DEPCFG_BINTERVAL_M1(n)     (((u32)(n) & 0xff) << 16)
#define DWC3_DEPCFG_STREAM_CAPABLE      BIT(24)
#define DWC3_DEPCFG_EP_NUMBER(n)        (((u32)(n) & 0x1f) << 25)


#define DWC3_TRB_SIZE_LENGTH(n)         ((n) & 0xffffff)
#define DWC3_TRB_SIZE_PCM1(n)           (((u32)(n) & 0x03) << 24)

/* Two register windows: the _b pair (0xD020, 0xE197) and the plain pair (0xC3C8, 0xE1C2),
 * sfr_reg_window.c. The members use both, as the image does. */
extern void *memset(void *s, char c, int n);
extern u16  trb_pool_base(u8 n);                    /* 0xCCE8 */
extern u8   ep_usb_number(u8 sel);                  /* 0xD294 */
extern void usb_config_desc_load(void);             /* 0x65D3 */
extern void dwc3_ep0_out_start(void);               /* 0xE45E */
/* The TRB writer the removed copies call. It is not in the image: the parameter block its
 * callers copy the TRB into resolves to 0x0000 (0x25FC), so its text is unknown. The name is
 * chosen. LX51 removes it with its callers. */
void trb_write_old(u16 p, struct dwc3_trb trb)
{
    p = p;
    trb = trb;
}

/* The module's XDATA: 0x116E dwc3_reserved, 0x116F vs_halted, ?C_INITSEG records 104 and
 * 105. The names sort so (note 91). No code names 0x116E. Only usb_ep0_control.c (0xA691)
 * and 0xC25C name vs_halted: set when EP0 stops the video streaming endpoint, cleared when
 * it restarts it. */
u8 xdata dwc3_reserved = 0;
u8 xdata vs_halted = 0;

void dwc3_gadget_ep_get_transfer_index(u8 epnum);
u8   dwc3_send_gadget_ep_cmd(u8 epnum, u32 cmd, struct dwc3_gadget_ep_cmd_params *params);
void dwc3_gadget_dctl_write_safe(u32 value);
u8   __dwc3_gadget_ep_set_halt(u8 epnum, u8 value);
u8   dwc3_send_clear_stall_ep_cmd(u8 epnum);
u8   dwc3_gadget_set_xfer_resource(u8 epnum);
u8   dwc3_gadget_start_config(u8 epnum);
u8   dwc3_gadget_set_ep_config(u8 epnum, u32 action);
void dwc3_stop_active_transfer(u8 epnum, u8 force, u8 intr);
u8   __dwc3_gadget_ep_enable(u8 epnum, u32 action);
u8   dwc3_gadget_ep_set_desc(u8 epnum, u16 maxpacket, u8 type, u8 maxburst, u8 bInterval,
                             u8 max_streams);
u8   dwc3_gadget_init_in_out_endpoint(u8 epnum, u8 speed);
u8   dwc3_gadget_init_endpoint(u8 epnum, u8 speed);
void __dwc3_prepare_one_trb(u8 epnum, u32 dma, u32 length, u8 chain, u8 node, u8 is_last,
                            u8 short_not_ok, u8 no_interrupt);
u8   __dwc3_gadget_kick_transfer(u8 epnum);
u8   dwc3_gadget_run_stop(u32 is_on);
void dwc3_gadget_conndone_interrupt(void);
void dwc3_gadget_reset_interrupt(void);
u8   __dwc3_gadget_start(void);
void dwc3_gadget_set_speed(void);
void dwc3_clear_stall_all_ep(void);
u8   dwc3_gadget_init_control_endpoint(u8 epnum, u8 speed);
u8   __dwc3_gadget_ep_disable(u8 epnum);
u8   dwc3_gadget_init_endpoints(u8 total, u8 speed);
u8   dwc3_gadget_init(void);
void dwc3_gadget_enable_irq(void);

void dwc3_gadget_ep_get_transfer_index_old(u8 epnum);
u8 dwc3_send_gadget_generic_command(u16 cmd, u32 param);
u8 dwc3_send_gadget_ep_cmd_old(u8 epnum, u32 cmd, struct dwc3_gadget_ep_cmd_params *params);
u8 dwc3_gadget_set_link_state(u8 state);
u8 dwc3_gadget_set_xfer_resource_old(u8 epnum);
u8 dwc3_gadget_start_config_old(u8 epnum);
u8 dwc3_gadget_set_ep_config_old(u8 epnum, u32 action);
void dwc3_stop_active_transfer_old(u8 epnum, u8 force, u8 intr);
u8 __dwc3_gadget_ep_enable_old(u8 epnum, u32 action);
u8 dwc3_gadget_ep_set_desc_old(u8 epnum, u16 maxpacket, u8 type, u8 maxburst, u8 bInterval,
                               u8 max_streams);
u8 dwc3_gadget_init_in_out_endpoint_old(u8 epnum, u8 speed);
u8 dwc3_gadget_init_endpoint_old(u8 epnum, u8 speed);
void __dwc3_prepare_one_trb_old(u8 epnum, u32 dma, u32 length, u8 chain, u8 node,
                            u8 is_last, u8 short_not_ok, u8 no_interrupt);
u8 __dwc3_gadget_kick_transfer_old(u8 epnum);
u8 dwc3_gadget_init_control_endpoint_old(u8 epnum, u8 speed);

/* ---- 0xE654  dwc3_gadget_ep_get_transfer_index, 36 bytes
 * Linux's: read back the transfer resource index StartTransfer assigned, which
 * EndTransfer and UpdateTransfer name.
 */
void dwc3_gadget_ep_get_transfer_index(u8 epnum)
{
    u32 res_id;

    res_id = reg_read32_b(dwc->eps[epnum].regs + DWC3_DEPCMD);
    dwc->eps[epnum].resource_index = DWC3_DEPCMD_GET_RSC_IDX(res_id);
}

/* REMOVED BY THE LINKER: an older copy of dwc3_gadget_ep_get_transfer_index (0xE654). Evidence:
 * the second full site of 0x2968 (res_id >> 16 & 0x7F); without it (the older ep command calling
 * the member) 0x2968 is not cut, 0x2635 is cut out of order and 0xE654 misses. Body: the
 * member's. */
void dwc3_gadget_ep_get_transfer_index_old(u8 epnum)
{
    u32 res_id;

    res_id = reg_read32_b(dwc->eps[epnum].regs + DWC3_DEPCMD);
    dwc->eps[epnum].resource_index = DWC3_DEPCMD_GET_RSC_IDX(res_id);
}

/* REMOVED BY THE LINKER: dwc3_gadget_set_link_state, the Linux gadget.c function (5.10 and later:
 * "no action" written before the requested state), ported like the members. Evidence: its
 * DWC3_DCTL_ULSTCHNGREQ(state) (<< 5) is the site that moved MOV R0,#10H above MOV R7,A in
 * 0x2681; its DCTL read-modify-write is a site of 0x2626 and 0x284C. Without it 0x4FEA misses
 * and nine blocks, 0x2625 0x2681 0x284C among them, are out of order (1193). Through the _b pair
 * 0x26CD and 0x26D4 swap (1280). Chosen: the DCNRD wait (revision >= 1.94a) and the return
 * codes. It stands before dwc3_gadget_dctl_write_safe: C51 cuts the 9 byte body at 0x2786
 * and 0x28ED twice from four sites (the ULSTCHNGREQ clear here and in dctl_write_safe, one
 * each in dwc3_send_gadget_ep_cmd and its older copy), and which copy the LCALL at 0xDF99
 * reaches follows the order.
 * MEASURED: over the 120 orders of these four and the generic command, 25 aim it at 0x28ED as
 * the image does with all 1294 bytes in place, each with this function ahead of
 * dctl_write_safe. */
u8 dwc3_gadget_set_link_state(u8 state)
{
    u16 retries;
    u32 reg;

    retries = LINK_STATE_RETRIES;
    while (--retries) {
        reg = reg_read32(dwc->regs + DWC3_DSTS);
        if (!(reg & DWC3_DSTS_DCNRD))
            break;
    }
    if (retries == 0)
        return 1;
    reg = reg_read32(dwc->regs + DWC3_DCTL);
    reg &= ~DWC3_DCTL_ULSTCHNGREQ_MASK;
    reg_write32(dwc->regs + DWC3_DCTL, reg);
    reg |= DWC3_DCTL_ULSTCHNGREQ(state);
    reg_write32(dwc->regs + DWC3_DCTL, reg);
    return 0;
}

/* ---- 0xDF88  dwc3_gadget_dctl_write_safe, 46 bytes
 * Linux's: write DCTL with ULSTCHNGREQ cleared, so the write never requests a link
 * state change.
 */
void dwc3_gadget_dctl_write_safe(u32 value)
{
    value &= ~DWC3_DCTL_ULSTCHNGREQ_MASK;
    reg_write32_b(dwc->regs + DWC3_DCTL, value);
}

/* REMOVED BY THE LINKER: dwc3_send_gadget_generic_command, the Linux gadget.c function in its
 * pre-4.14 text (v4.9 ends the loop `while (timeout--)`; 4.14 changed it to --timeout).
 * Evidence: the second sites of 0x28BF (DGCMD_STATUS), 0x2948 (the CMDACT test with no widening
 * after it) and 0x28E0 (timeout and status stored as two words); without it those three are
 * cut out of order and 0x4BB9 misses. It addresses its registers absolutely through the plain
 * pair, as run_stop, set_speed and enable_irq do.
 * MEASURED: with --timeout 0x2870 holds five sites and is cut early (1284 bytes in place);
 * with dwc->regs + DWC3_DGCMD 0x2625 and 0x27B3 are cut early (1271); through the _b pair
 * 0x26CD and 0x26D4 swap (1280). Chosen: the timeout 500 (Linux's), the return codes. */
u8 dwc3_send_gadget_generic_command(u16 cmd, u32 param)
{
    u16 timeout;
    int status;
    u8 ret;
    u32 reg;

    timeout = DGCMD_TIMEOUT;
    status = 0;
    ret = 0;
    reg_write32(DWC3_DGCMDPAR, param);
    reg_write32(DWC3_DGCMD, cmd | DWC3_DGCMD_CMDACT);
    do {
        reg = reg_read32(DWC3_DGCMD);
        if (!(reg & DWC3_DGCMD_CMDACT)) {
            status = DWC3_DGCMD_STATUS(reg);
            if (status)
                ret = 1;
            break;
        }
    } while (timeout--);
    if (!timeout) {
        ret = DEPCMD_RET_ETIMEDOUT;
        status = DEPCMD_RET_ETIMEDOUT;
    }
    return ret;
}

/* ---- 0x4BB9  dwc3_send_gadget_ep_cmd, 524 bytes
 * Linux's: issue an endpoint command and poll CMDACT, with USB2 PHY suspend and LPM
 * held off around it at high speed and below. Returns 0 or a DEPCMD_RET_ code.
 */
u8 dwc3_send_gadget_ep_cmd(u8 epnum, u32 cmd, struct dwc3_gadget_ep_cmd_params *params)
{
    u16 timeout;
    u16 saved_config;
    u32 reg;
    u8 cmd_status;
    u8 ret;

    timeout = DEPCMD_TIMEOUT;
    saved_config = 0;
    cmd_status = 0;
    ret = DEPCMD_RET_EINVAL;
    if (dwc->speed <= USB_SPEED_HIGH) {
        /* DWC3 requires USB2 PHY SUSPHY/ENBLSLPM cleared while issuing DEPCMD at HS/FS/LS */
        reg = reg_read32_b(DWC3_GUSB2PHYCFG(0));
        if (reg & DWC3_GUSB2PHYCFG_SUSPHY) {
            saved_config |= DWC3_GUSB2PHYCFG_SUSPHY;
            reg &= ~DWC3_GUSB2PHYCFG_SUSPHY;
        }
        if (reg & DWC3_GUSB2PHYCFG_ENBLSLPM) {
            saved_config |= DWC3_GUSB2PHYCFG_ENBLSLPM;
            reg &= ~DWC3_GUSB2PHYCFG_ENBLSLPM;
        }
        if (saved_config)
            reg_write32_b(DWC3_GUSB2PHYCFG(0), reg);
    }
    reg_write32_b(dwc->eps[epnum].regs + DWC3_DEPCMDPAR0, params->param0);
    reg_write32_b(dwc->eps[epnum].regs + DWC3_DEPCMDPAR1, params->param1);
    reg_write32_b(dwc->eps[epnum].regs + DWC3_DEPCMDPAR2, params->param2);
    if (DWC3_DEPCMD_CMD(cmd) == DWC3_DEPCMD_UPDATETRANSFER &&
            dwc->eps[epnum].type != USB_ENDPOINT_XFER_ISOC)
        cmd &= ~(DWC3_DEPCMD_CMDIOC | DWC3_DEPCMD_CMDACT);
    else
        cmd |= DWC3_DEPCMD_CMDACT;      /* trigger command execution */
    reg_write32_b(dwc->eps[epnum].regs + DWC3_DEPCMD, cmd);
    do {
        reg = reg_read32_b(dwc->eps[epnum].regs + DWC3_DEPCMD);
        if (!(reg & DWC3_DEPCMD_CMDACT)) { /* hardware clears CMDACT on completion */
            cmd_status = DWC3_DEPCMD_STATUS(reg);
            switch (cmd_status) {
            case 0:
                ret = 0;
                break;
            case DEPEVT_TRANSFER_NO_RESOURCE:
                ret = DEPCMD_RET_EINVAL;
                break;
            case DEPEVT_TRANSFER_BUS_EXPIRY:
                ret = DEPCMD_RET_EAGAIN;
                break;
            }
            break;
        }
    } while (--timeout);
    if (timeout == 0) {
        ret = DEPCMD_RET_ETIMEDOUT;
        cmd_status = DEPCMD_RET_ETIMEDOUT;
    }
    if (ret == 0 && DWC3_DEPCMD_CMD(cmd) == DWC3_DEPCMD_STARTTRANSFER) {
        dwc->eps[epnum].flags |= DWC3_EP_TRANSFER_STARTED;
        dwc3_gadget_ep_get_transfer_index(epnum);
    }
    if (saved_config) {
        reg = reg_read32_b(DWC3_GUSB2PHYCFG(0));
        reg |= saved_config;
        reg_write32_b(DWC3_GUSB2PHYCFG(0), reg);
    }
    return ret;
}

/* REMOVED BY THE LINKER: an older copy of dwc3_send_gadget_ep_cmd (0x4BB9). Evidence: 0x2910 is
 * (cmd & 0x0F) read from its cmd parameter at #0000, twice; 0x2786, 0x2975 and 0x29D8 are sites
 * of its SUSPHY/ENBLSLPM save; its callers' parameter stores are 0x2761 (#0000). Without it
 * (its callers calling the member) 0x4BB9, 0x8AB8, 0x8B91, 0xC36D and 0xC9D5 miss and 25 blocks,
 * 0x284C 0x28E0 0x2910 0x2948 0x2975 0x29D8 among them, are cut out of order. Body: the
 * member's text through the plain register pair, whose value stores are the removed sites of
 * 0x26CD; through the _b pair 0x4BB9, 0x5906, 0x881D, 0x8B91, 0x9E8E and 0xDF88 miss. The Linux
 * 5.0 ending (a switch on DWC3_DEPCMD_CMD(cmd)) puts 0x26A1 out of order (1273). */
u8 dwc3_send_gadget_ep_cmd_old(u8 epnum, u32 cmd, struct dwc3_gadget_ep_cmd_params *params)
{
    u16 timeout;
    u16 saved_config;
    u32 reg;
    u8 cmd_status;
    u8 ret;

    timeout = DEPCMD_TIMEOUT;
    saved_config = 0;
    cmd_status = 0;
    ret = DEPCMD_RET_EINVAL;
    if (dwc->speed <= USB_SPEED_HIGH) {
        reg = reg_read32(DWC3_GUSB2PHYCFG(0));
        if (reg & DWC3_GUSB2PHYCFG_SUSPHY) {
            saved_config |= DWC3_GUSB2PHYCFG_SUSPHY;
            reg &= ~DWC3_GUSB2PHYCFG_SUSPHY;
        }
        if (reg & DWC3_GUSB2PHYCFG_ENBLSLPM) {
            saved_config |= DWC3_GUSB2PHYCFG_ENBLSLPM;
            reg &= ~DWC3_GUSB2PHYCFG_ENBLSLPM;
        }
        if (saved_config)
            reg_write32(DWC3_GUSB2PHYCFG(0), reg);
    }
    reg_write32(dwc->eps[epnum].regs + DWC3_DEPCMDPAR0, params->param0);
    reg_write32(dwc->eps[epnum].regs + DWC3_DEPCMDPAR1, params->param1);
    reg_write32(dwc->eps[epnum].regs + DWC3_DEPCMDPAR2, params->param2);
    if (DWC3_DEPCMD_CMD(cmd) == DWC3_DEPCMD_UPDATETRANSFER &&
            dwc->eps[epnum].type != USB_ENDPOINT_XFER_ISOC)
        cmd &= ~(DWC3_DEPCMD_CMDIOC | DWC3_DEPCMD_CMDACT);
    else
        cmd |= DWC3_DEPCMD_CMDACT;
    reg_write32(dwc->eps[epnum].regs + DWC3_DEPCMD, cmd);
    do {
        reg = reg_read32(dwc->eps[epnum].regs + DWC3_DEPCMD);
        if (!(reg & DWC3_DEPCMD_CMDACT)) {
            cmd_status = DWC3_DEPCMD_STATUS(reg);
            switch (cmd_status) {
            case 0:
                ret = 0;
                break;
            case DEPEVT_TRANSFER_NO_RESOURCE:
                ret = DEPCMD_RET_EINVAL;
                break;
            case DEPEVT_TRANSFER_BUS_EXPIRY:
                ret = DEPCMD_RET_EAGAIN;
                break;
            }
            break;
        }
    } while (--timeout);
    if (timeout == 0) {
        ret = DEPCMD_RET_ETIMEDOUT;
        cmd_status = DEPCMD_RET_ETIMEDOUT;
    }
    if (ret == 0 && DWC3_DEPCMD_CMD(cmd) == DWC3_DEPCMD_STARTTRANSFER) {
        dwc->eps[epnum].flags |= DWC3_EP_TRANSFER_STARTED;
        dwc3_gadget_ep_get_transfer_index_old(epnum);
    }
    if (saved_config) {
        reg = reg_read32(DWC3_GUSB2PHYCFG(0));
        reg |= saved_config;
        reg_write32(DWC3_GUSB2PHYCFG(0), reg);
    }
    return ret;
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: a site entering 0x26CE, a reg_write32 value store
 * whose low byte is not moved through MOV R7,A (the value reloaded, a bit above bit 7 ORed in).
 * MEASURED: without it 0x26CD saves 40 against 0x26D4's 41 and the two are cut swapped; their
 * bytes compare equal once the fixups are masked, but the DPTR targets 0x1AC0 and 0x1153 trade
 * places. Its place in the file does not matter. Chosen: the name, DCTL, KEEP_CONNECT (BIT(23)
 * measures the same) and the value as a parameter (reading it from DCTL measures the same).
 * MEASURED: against alternatives: bit 10 is 0x26C1's ORL A,#04H and 0x4FEA misses;
 * dwc->regs + DWC3_DCTL is a site of 0x2625, cut early (1278 bytes in place); the OR as its
 * own statement, as Linux writes it, pairs with other updates into a block the image does
 * not hold and 0x26CD stays swapped. */
void dwc3_gadget_keep_connect(u32 reg)
{
    reg_write32(DWC3_DCTL, reg | DWC3_DCTL_KEEP_CONNECT);
}

/* ---- 0xADFA  __dwc3_gadget_ep_set_halt, 129 bytes
 * Linux's: SetStall or ClearStall and the matching flags; an isochronous endpoint
 * cannot halt.
 */
u8 __dwc3_gadget_ep_set_halt(u8 epnum, u8 value)
{
    struct dwc3_gadget_ep_cmd_params params;
    struct dwc3_ep *dep;
    u8 ret;

    dep = &dwc->eps[epnum];
    if (dep->type == USB_ENDPOINT_XFER_ISOC)
        return -EINVAL;
    memset(&params, 0, sizeof(params));
    if (value) {
        ret = dwc3_send_gadget_ep_cmd(epnum, DWC3_DEPCMD_SETSTALL, &params);
        if (ret == 0)
            dep->flags |= DWC3_EP_STALL;
    } else {
        ret = dwc3_send_clear_stall_ep_cmd(epnum);
        if (ret == 0)
            dep->flags &= ~(DWC3_EP_STALL | DWC3_EP_WEDGE);
    }
    return ret;
}

/* ---- 0xC36D  dwc3_send_clear_stall_ep_cmd, 91 bytes
 * Linux's: ClearStall, with ClearPendIN on an IN endpoint at SuperSpeed.
 */
u8 dwc3_send_clear_stall_ep_cmd(u8 epnum)
{
    struct dwc3_gadget_ep_cmd_params params;
    u32 cmd;

    cmd = DWC3_DEPCMD_CLEARSTALL;
    if (dwc->eps[epnum].direction) {
        if (dwc->speed >= USB_SPEED_SUPER)
            cmd |= DWC3_DEPCMD_CLEARPENDIN;
    }
    memset(&params, 0, sizeof(params));
    return dwc3_send_gadget_ep_cmd(epnum, cmd, &params);
}

/* ---- 0xDCB6  dwc3_gadget_set_xfer_resource, 51 bytes
 * Linux's: one transfer resource for the endpoint.
 */
u8 dwc3_gadget_set_xfer_resource(u8 epnum)
{
    struct dwc3_gadget_ep_cmd_params params;

    memset(&params, 0, sizeof(params));
    params.param0 = DWC3_DEPXFERCFG_NUM_XFER_RES(1);
    return dwc3_send_gadget_ep_cmd(epnum, DWC3_DEPCMD_SETTRANSFRESOURCE, &params);
}

/* REMOVED BY THE LINKER: an older copy of dwc3_gadget_set_xfer_resource (0xDCB6). Evidence: the
 * memset(params) partner of 0x260B. The segment holds six memset copies, each C51's pair of two
 * consecutive sites in file order, thirteen sites in all (see the header). Without it (its
 * caller calling the member) 0x260B 0x2655 0x26B6 0x2761 0x2770 0x289C are cut out of order
 * (1224 bytes in place). Body: the member's. */
u8 dwc3_gadget_set_xfer_resource_old(u8 epnum)
{
    struct dwc3_gadget_ep_cmd_params params;

    memset(&params, 0, sizeof(params));
    params.param0 = DWC3_DEPXFERCFG_NUM_XFER_RES(1);
    return dwc3_send_gadget_ep_cmd_old(epnum, DWC3_DEPCMD_SETTRANSFRESOURCE, &params);
}

/* ---- 0xC9D5  dwc3_gadget_start_config, 82 bytes
 * Linux 5.10's: DepStartCfg, issued from endpoint 0 only, then a transfer resource for
 * every endpoint.
 */
u8 dwc3_gadget_start_config(u8 epnum)
{
    struct dwc3_gadget_ep_cmd_params params;
    u8 i;
    u8 ret;
    u8 cmd;

    if (epnum != 0)
        return 0;
    memset(&params, 0, sizeof(params));
    cmd = DWC3_DEPCMD_DEPSTARTCFG;
    ret = dwc3_send_gadget_ep_cmd(epnum, cmd, &params);
    if (ret != 0)
        return ret;
    for (i = 0; i < DWC3_ENDPOINTS_NUM; i++) {
        ret = dwc3_gadget_set_xfer_resource(i);
        if (ret != 0)
            return ret;
    }
    return 0;
}

/* REMOVED BY THE LINKER: an older copy of dwc3_gadget_start_config (0xC9D5). Evidence: the
 * memset(params) partner of 0x2655 (see set_xfer_resource_old). Without it the same six
 * blocks are cut out of order (1224). Body: the member's. */
u8 dwc3_gadget_start_config_old(u8 epnum)
{
    struct dwc3_gadget_ep_cmd_params params;
    u8 i;
    u8 ret;
    u8 cmd;

    if (epnum != 0)
        return 0;
    memset(&params, 0, sizeof(params));
    cmd = DWC3_DEPCMD_DEPSTARTCFG;
    ret = dwc3_send_gadget_ep_cmd_old(epnum, cmd, &params);
    if (ret != 0)
        return ret;
    for (i = 0; i < DWC3_ENDPOINTS_NUM; i++) {
        ret = dwc3_gadget_set_xfer_resource_old(i);
        if (ret != 0)
            return ret;
    }
    return 0;
}

/* ---- 0x4FEA  dwc3_gadget_set_ep_config, 479 bytes
 * Linux's: SetEpConfig from the endpoint record. Unlike Linux, XferInProgress only for
 * the listed endpoints: not the audio IN, and the video endpoint only while it is bulk.
 */
u8 dwc3_gadget_set_ep_config(u8 epnum, u32 action)
{
    struct dwc3_gadget_ep_cmd_params params;
    u8 usb_num;
    u8 burst;

    usb_num = ep_usb_number(epnum);
    memset(&params, 0, sizeof(params));
    params.param0 = DWC3_DEPCFG_EP_TYPE(dwc->eps[epnum].type & USB_ENDPOINT_XFERTYPE_MASK)
        | DWC3_DEPCFG_MAX_PACKET_SIZE(dwc->eps[epnum].maxpacket & USB_ENDPOINT_MAXP_MASK);
    if (dwc->speed >= USB_SPEED_SUPER) {
        burst = dwc->eps[epnum].maxburst;
        params.param0 |= DWC3_DEPCFG_BURST_SIZE(burst - 1);
    }
    params.param0 |= action;
    if (dwc->eps[epnum].type == USB_ENDPOINT_XFER_CONTROL)
        params.param1 = DWC3_DEPCFG_XFER_COMPLETE_EN;
    if (epnum == EP1_IN || epnum == EP1_OUT || epnum == EP_AUDIO_OUT
            || epnum == EP3_OUT || epnum == EP_HID_IN)
        params.param1 |= DWC3_DEPCFG_XFER_IN_PROGRESS_EN;
    if (dev_config.stream_gate == 0 && epnum == EP_VIDEO_IN)
        params.param1 |= DWC3_DEPCFG_XFER_IN_PROGRESS_EN;
    if (epnum <= 1 || dwc->eps[epnum].type == USB_ENDPOINT_XFER_ISOC)
        params.param1 |= DWC3_DEPCFG_XFER_NOT_READY_EN;
    if (dwc->eps[epnum].max_streams > 0 && dwc->eps[epnum].type == USB_ENDPOINT_XFER_BULK)
        params.param1 |= DWC3_DEPCFG_STREAM_CAPABLE | DWC3_DEPCFG_STREAM_EVENT_EN;
    params.param1 |= DWC3_DEPCFG_EP_NUMBER((usb_num << 1) | dwc->eps[epnum].direction);
    if (dwc->eps[epnum].direction)
        params.param0 |= DWC3_DEPCFG_FIFO_NUMBER(epnum >> 1); /* TX FIFO index = USB EP num */
    if (dwc->eps[epnum].bInterval) {
        params.param1 |= DWC3_DEPCFG_BINTERVAL_M1(dwc->eps[epnum].bInterval - 1);
        dwc->eps[epnum].interval = 1 << (dwc->eps[epnum].bInterval - 1); /* 2^(bInterval-1) uframes */
    }
    return dwc3_send_gadget_ep_cmd(epnum, DWC3_DEPCMD_SETEPCONFIG, &params);
}

/* REMOVED BY THE LINKER: an older copy of dwc3_gadget_set_ep_config (0x4FEA). Evidence: 0x25BA,
 * 0x25CC, 0x27A7 and 0x27BA are its OR stores into params at #0000 with a member site entering
 * below the moved DPTR; the second full sites of 0x278F, 0x27AA, 0x27E3, 0x2833, 0x28FC,
 * 0x2951, 0x29F4, 0x29FD, 0x2A07; its memset is the partner of 0x26B6. Without it (the
 * older ep_enable calling the member) 0x4BB9, 0x4FEA, 0x8B91, 0xB88F and 0xC36D miss and 33
 * blocks are out of order. Body: the member's. */
u8 dwc3_gadget_set_ep_config_old(u8 epnum, u32 action)
{
    struct dwc3_gadget_ep_cmd_params params;
    u8 usb_num;
    u8 burst;

    usb_num = ep_usb_number(epnum);
    memset(&params, 0, sizeof(params));
    params.param0 = DWC3_DEPCFG_EP_TYPE(dwc->eps[epnum].type & USB_ENDPOINT_XFERTYPE_MASK)
        | DWC3_DEPCFG_MAX_PACKET_SIZE(dwc->eps[epnum].maxpacket & USB_ENDPOINT_MAXP_MASK);
    if (dwc->speed >= USB_SPEED_SUPER) {
        burst = dwc->eps[epnum].maxburst;
        params.param0 |= DWC3_DEPCFG_BURST_SIZE(burst - 1);
    }
    params.param0 |= action;
    if (dwc->eps[epnum].type == USB_ENDPOINT_XFER_CONTROL)
        params.param1 = DWC3_DEPCFG_XFER_COMPLETE_EN;
    if (epnum == EP1_IN || epnum == EP1_OUT || epnum == EP_AUDIO_OUT
            || epnum == EP3_OUT || epnum == EP_HID_IN)
        params.param1 |= DWC3_DEPCFG_XFER_IN_PROGRESS_EN;
    if (dev_config.stream_gate == 0 && epnum == EP_VIDEO_IN)
        params.param1 |= DWC3_DEPCFG_XFER_IN_PROGRESS_EN;
    if (epnum <= 1 || dwc->eps[epnum].type == USB_ENDPOINT_XFER_ISOC)
        params.param1 |= DWC3_DEPCFG_XFER_NOT_READY_EN;
    if (dwc->eps[epnum].max_streams > 0 && dwc->eps[epnum].type == USB_ENDPOINT_XFER_BULK)
        params.param1 |= DWC3_DEPCFG_STREAM_CAPABLE | DWC3_DEPCFG_STREAM_EVENT_EN;
    params.param1 |= DWC3_DEPCFG_EP_NUMBER((usb_num << 1) | dwc->eps[epnum].direction);
    if (dwc->eps[epnum].direction)
        params.param0 |= DWC3_DEPCFG_FIFO_NUMBER(epnum >> 1); /* TX FIFO index = USB EP num */
    if (dwc->eps[epnum].bInterval) {
        params.param1 |= DWC3_DEPCFG_BINTERVAL_M1(dwc->eps[epnum].bInterval - 1);
        dwc->eps[epnum].interval = 1 << (dwc->eps[epnum].bInterval - 1); /* 2^(bInterval-1) uframes */
    }
    return dwc3_send_gadget_ep_cmd_old(epnum, DWC3_DEPCMD_SETEPCONFIG, &params);
}

/* ---- 0x8AB8  dwc3_stop_active_transfer, 217 bytes
 * Linux 5.7's: EndTransfer on a started endpoint; with intr the end stays pending
 * until its command complete event.
 */
void dwc3_stop_active_transfer(u8 epnum, u8 force, u8 intr)
{
    struct dwc3_gadget_ep_cmd_params params;
    struct dwc3_ep *dep;
    u32 cmd;

    dep = &dwc->eps[epnum];
    if (!(dep->flags & DWC3_EP_TRANSFER_STARTED) ||
            (dep->flags & DWC3_EP_END_TRANSFER_PENDING))
        return;
    cmd = DWC3_DEPCMD_ENDTRANSFER;
    cmd |= force ? DWC3_DEPCMD_HIPRI_FORCERM : 0;
    cmd |= intr ? DWC3_DEPCMD_CMDIOC : 0;
    cmd |= DWC3_DEPCMD_PARAM(dep->resource_index);
    memset(&params, 0, sizeof(params));
    dwc3_send_gadget_ep_cmd(epnum, cmd, &params);
    dep->resource_index = 0;
    if (!intr)
        dep->flags &= ~DWC3_EP_TRANSFER_STARTED;
    else
        dep->flags |= DWC3_EP_END_TRANSFER_PENDING;
}

/* REMOVED BY THE LINKER: an older copy of dwc3_stop_active_transfer (0x8AB8). Evidence: the
 * second full sites of 0x2678, 0x2751 (the two-flag test with MOV R3,A), 0x2939, 0x29C8; the
 * site that enters 0x2708 below its moved DPTR; its memset is the partner of 0x2770. Without it
 * eight members miss and 22 blocks are out of order. Body: the member's (Linux 5.7). */
void dwc3_stop_active_transfer_old(u8 epnum, u8 force, u8 intr)
{
    struct dwc3_gadget_ep_cmd_params params;
    struct dwc3_ep *dep;
    u32 cmd;

    dep = &dwc->eps[epnum];
    if (!(dep->flags & DWC3_EP_TRANSFER_STARTED) ||
            (dep->flags & DWC3_EP_END_TRANSFER_PENDING))
        return;
    cmd = DWC3_DEPCMD_ENDTRANSFER;
    cmd |= force ? DWC3_DEPCMD_HIPRI_FORCERM : 0;
    cmd |= intr ? DWC3_DEPCMD_CMDIOC : 0;
    cmd |= DWC3_DEPCMD_PARAM(dep->resource_index);
    memset(&params, 0, sizeof(params));
    dwc3_send_gadget_ep_cmd_old(epnum, cmd, &params);
    dep->resource_index = 0;
    if (!intr)
        dep->flags &= ~DWC3_EP_TRANSFER_STARTED;
    else
        dep->flags |= DWC3_EP_END_TRANSFER_PENDING;
}

/* ---- 0xD13C  __dwc3_gadget_ep_disable, 70 bytes
 * Linux's without the request lists: end the transfer, clear a halt, drop the flags.
 * Unlike Linux it leaves the endpoint's DALEPENA bit set.
 */
u8 __dwc3_gadget_ep_disable(u8 epnum)
{
    struct dwc3_ep *dep = &dwc->eps[epnum];

    dwc3_stop_active_transfer(epnum, 1, 1);
    if (dep->flags & DWC3_EP_STALL)
        __dwc3_gadget_ep_set_halt(epnum, 0);
    dep->flags = 0;
    return 0;
}

/* ---- 0x5906  __dwc3_gadget_ep_enable, 443 bytes
 * Linux's on the vendor's fixed TRB rings: configure; on first enable set DALEPENA and
 * close the ring with a link TRB; bulk and interrupt endpoints then get a zeroed first TRB
 * and a kick, where Linux issues StartTransfer itself.
 */
u8 __dwc3_gadget_ep_enable(u8 epnum, u32 action)
{
    u8 ret;
    u32 reg;

    ret = 0;
    if (!(dwc->eps[epnum].flags & DWC3_EP_ENABLED)) {
        ret = dwc3_gadget_start_config(epnum);
        if (ret)
            return ret;
    }
    ret = dwc3_gadget_set_ep_config(epnum, action);
    if (ret)
        return ret;
    if (!(dwc->eps[epnum].flags & DWC3_EP_ENABLED)) {
        u32 trb_st_hw;
        struct dwc3_trb trb_link = { 0 };
        u16 link;

        dwc->eps[epnum].flags |= DWC3_EP_ENABLED;
        reg = reg_read32_b(DWC3_DALEPENA);
        reg |= DWC3_DALEPENA_EP(epnum);
        reg_write32_b(DWC3_DALEPENA, reg);
        if (dwc->eps[epnum].type == USB_ENDPOINT_XFER_CONTROL)
            return ret;
        dwc->eps[epnum].trb_enqueue = 0;
        trb_st_hw = (u32) &dwc->eps[epnum].trb_pool[0];
        link = (u16) &dwc->eps[epnum].trb_pool[2];     /* after the ring's two TRBs */
        if (EP_SINGLE_TRB(epnum))
            link = (u16) &dwc->eps[epnum].trb_pool[1];
        trb_link.bpl = trb_st_hw;
        trb_link.bph = 0;
        trb_link.ctrl |= DWC3_TRBCTL_LINK_TRB;
        trb_link.ctrl |= DWC3_TRB_CTRL_HWO;
        pb_write_desc(link, trb_link);
    }
    if (dwc->eps[epnum].type == USB_ENDPOINT_XFER_BULK ||
            dwc->eps[epnum].type == USB_ENDPOINT_XFER_INT) {
        struct dwc3_trb trb = { 0 };
        u16 addr = 0;

        addr = (u16) dwc->eps[epnum].trb_pool;
        pb_write_desc(addr, trb);
        dwc->eps[epnum].trb_enqueue = 0;
        __dwc3_gadget_kick_transfer(epnum);
    }
    return ret;
}

/* REMOVED BY THE LINKER: an older copy of __dwc3_gadget_ep_enable (0x5906), in Linux's form.
 * Evidence: the second full sites of 0x277B, 0x2817, 0x291F, 0x2982, 0x298E, 0x2A10, 0x2A1A;
 * its two TRB writes are sites of 0x25FC (the TRB copied into the removed writer's parameter
 * block, #0000), which 0x25FC's place between the first two memset copies needs, with the
 * older __dwc3_prepare_one_trb's and dwc3_ep0_out_start_old's the others; its two TRB
 * templates are ?CO?DWC3_GADGET's third and fourth; its memset(params) is the thirteenth
 * memset site, paired with 0x8B91's in 0x289C. Without it 0x4BB9, 0x557B, 0x5906, 0x8B91 and
 * 0xC36D miss.
 * Linux clears the ring (memset(dep->trb_pool, 0, ...)) before writing the link TRB, and for
 * bulk and interrupt endpoints issues StartTransfer itself (params.param1 = the ring); the member
 * kicks the transfer instead. The image has no ring clear: a third zero template would put
 * __dwc3_prepare_one_trb's at 0xF676, not 0xF666.
 * MEASURED: on this file, each change back: without the no-op TRB write 0x557B and 0x5906
 * miss; kicking instead of StartTransfer leaves twelve memset sites and cuts 0x260B 0x2655
 * 0x26B6 0x2761 0x2770 0x289C out of order (1224 bytes in place); a cmd local for the
 * command cuts 0x2761 early (1279); without the second enqueue reset 0x285F is cut late
 * (1286).
 * BY BLOCK ORDER: param1 is trb_st_hw, Linux's trb = &dep->trb_pool[0], not a third read of
 * dwc->eps[epnum].trb_pool. With the read (and without dwc3_ep0_trb_params, which holds the
 * other two sites that read had) 0x272A holds five 0x272F tails, saves as much as 0x2708 and is
 * cut before 0x271A (1283). Chosen: the TRB writer;
 * trb_st_hw at function scope, unset when the endpoint was already enabled. */
u8 __dwc3_gadget_ep_enable_old(u8 epnum, u32 action)
{
    u8 ret;
    u32 reg;
    u32 trb_st_hw;

    ret = 0;
    if (!(dwc->eps[epnum].flags & DWC3_EP_ENABLED)) {
        ret = dwc3_gadget_start_config_old(epnum);
        if (ret)
            return ret;
    }
    ret = dwc3_gadget_set_ep_config_old(epnum, action);
    if (ret)
        return ret;
    if (!(dwc->eps[epnum].flags & DWC3_EP_ENABLED)) {
        struct dwc3_trb trb_link = { 0 };
        u16 link;

        dwc->eps[epnum].flags |= DWC3_EP_ENABLED;
        reg = reg_read32_b(DWC3_DALEPENA);
        reg |= DWC3_DALEPENA_EP(epnum);
        reg_write32_b(DWC3_DALEPENA, reg);
        if (dwc->eps[epnum].type == USB_ENDPOINT_XFER_CONTROL)
            return ret;
        dwc->eps[epnum].trb_enqueue = 0;
        trb_st_hw = (u32) &dwc->eps[epnum].trb_pool[0];
        link = (u16) &dwc->eps[epnum].trb_pool[2];     /* after the ring's two TRBs */
        if (EP_SINGLE_TRB(epnum))
            link = (u16) &dwc->eps[epnum].trb_pool[1];
        trb_link.bpl = trb_st_hw;
        trb_link.bph = 0;
        trb_link.ctrl |= DWC3_TRBCTL_LINK_TRB;
        trb_link.ctrl |= DWC3_TRB_CTRL_HWO;
        trb_write_old(link, trb_link);
    }
    if (dwc->eps[epnum].type == USB_ENDPOINT_XFER_BULK ||
            dwc->eps[epnum].type == USB_ENDPOINT_XFER_INT) {
        struct dwc3_gadget_ep_cmd_params params;
        struct dwc3_trb trb = { 0 };
        u16 addr = 0;

        addr = (u16) dwc->eps[epnum].trb_pool;
        trb_write_old(addr, trb);
        dwc->eps[epnum].trb_enqueue = 0;
        memset(&params, 0, sizeof(params));
        params.param0 = 0;
        params.param1 = trb_st_hw;
        ret = dwc3_send_gadget_ep_cmd_old(epnum, DWC3_DEPCMD_STARTTRANSFER, &params);
    }
    return ret;
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: a generic pointer loaded other than through
 * 0x272F, widened to a u32 and stored: a site entering 0x2893 and a moved-load site of 0x277B.
 * The older ep_enable's param1 was that until it took the ring from trb_st_hw (see there).
 * MEASURED: without it 0x277B and 0x288C are cut late (1267 bytes in place); placed before
 * dwc3_stop_active_transfer, 0x2770 is cut out of order (1283). Chosen: the name, the pointer
 * (the control ring), param0 and param2.
 * MEASURED: against alternatives: sending the parameters with either ep command adds a
 * parameter store to 0x26DB or 0x2761, which is then cut early; storing param1 last
 * (LJMP ?C?LSTXDATA) or returning the value makes 0x5906 miss; dwc->eps[1].trb_pool is
 * a 0x272F tail again and 0x5906 misses. */
void dwc3_ep0_trb_params(void)
{
    struct dwc3_gadget_ep_cmd_params params;

    params.param0 = 0;
    params.param1 = (u32) dwc->ep0_trb;
    params.param2 = 0;
}

/* REMOVED BY THE LINKER: an older copy of dwc3_gadget_init_control_endpoint (0xCAC5). Evidence:
 * the second full sites of 0x27F2, 0x287A (0x2885 is its tail), 0x2A46. Body: the member's.
 * Chosen, a tie break: its place, after the older ep_enable. 0x287A and 0x288C both save 13 and
 * 0x28AD and 0x28B6 both 11, so its sites must come before 0x8B91's and 0xD871's: at the end of
 * the file 0x27F2, 0x287A and 0x28AD are cut out of order (1262), after 0x557B's copy 0x27F2
 * and 0x28AD (1278). Without it 0x7501, 0xB88F, 0xCAC5 and 0xD13C miss. */
u8 dwc3_gadget_init_control_endpoint_old(u8 epnum, u8 speed)
{
    dwc->eps[epnum].trb_pool = dwc->ep0_trb;
    if (speed == USB_SPEED_SUPER)
        dwc->eps[epnum].maxpacket = EP0_MAXPACKET_SUPER;
    else
        dwc->eps[epnum].maxpacket = EP0_MAXPACKET;
    dwc->eps[epnum].maxburst = 1;
    dwc->eps[epnum].type = USB_ENDPOINT_XFER_CONTROL;
    return 0;
}

/* ---- 0xD871  dwc3_gadget_ep_set_desc, 59 bytes
 * Vendor: what Linux reads from the endpoint descriptor, kept in the record.
 */
u8 dwc3_gadget_ep_set_desc(u8 epnum, u16 maxpacket, u8 type, u8 maxburst, u8 bInterval,
                           u8 max_streams)
{
    dwc->eps[epnum].maxpacket = maxpacket;
    dwc->eps[epnum].maxburst = maxburst;
    dwc->eps[epnum].max_streams = max_streams;
    dwc->eps[epnum].type = type;
    dwc->eps[epnum].bInterval = bInterval;
    return 0;
}

/* REMOVED BY THE LINKER: an older copy of dwc3_gadget_ep_set_desc (0xD871). Evidence: the
 * second full sites of 0x28B6 and 0x2A24. Without it (its caller calling the member) 0x4FEA,
 * 0x7501 and 0xD871 miss. Body: the member's. */
u8 dwc3_gadget_ep_set_desc_old(u8 epnum, u16 maxpacket, u8 type, u8 maxburst, u8 bInterval,
                               u8 max_streams)
{
    dwc->eps[epnum].maxpacket = maxpacket;
    dwc->eps[epnum].maxburst = maxburst;
    dwc->eps[epnum].max_streams = max_streams;
    dwc->eps[epnum].type = type;
    dwc->eps[epnum].bInterval = bInterval;
    return 0;
}

/* ---- 0xCAC5  dwc3_gadget_init_control_endpoint, 79 bytes. Defined before 0x7501: their
 * 2 byte frames tie and the image has this one first (0x116A).
 * Linux's: EP0 uses the control TRB, maxpacket by speed. */
u8 dwc3_gadget_init_control_endpoint(u8 epnum, u8 speed)
{
    dwc->eps[epnum].trb_pool = dwc->ep0_trb;
    if (speed == USB_SPEED_SUPER)
        dwc->eps[epnum].maxpacket = EP0_MAXPACKET_SUPER;
    else
        dwc->eps[epnum].maxpacket = EP0_MAXPACKET;
    dwc->eps[epnum].maxburst = 1;
    dwc->eps[epnum].type = USB_ENDPOINT_XFER_CONTROL;
    return 0;
}

/* ---- 0x7501  dwc3_gadget_init_in_out_endpoint, 293 bytes
 * Linux's dwc3_gadget_init_in_endpoint and _out_endpoint in one: the ring and bulk
 * packet size for the speed, then the vendor's fixed plan for each endpoint in place of
 * the descriptors.
 */
u8 dwc3_gadget_init_in_out_endpoint(u8 epnum, u8 speed)
{
    dwc->eps[epnum].trb_pool = (struct dwc3_trb *) trb_pool_base(epnum);
    if (speed == USB_SPEED_SUPER) {
        dwc->eps[epnum].maxpacket = BULK_MAXPACKET_SUPER;
        dwc->eps[epnum].maxburst = MAXBURST_SUPER;
    } else if (speed == USB_SPEED_HIGH) {
        dwc->eps[epnum].maxpacket = BULK_MAXPACKET_HIGH;
        dwc->eps[epnum].maxburst = 1;
    } else {
        dwc->eps[epnum].maxpacket = BULK_MAXPACKET_FULL;
        dwc->eps[epnum].maxburst = 1;
    }
    switch (epnum) {
    case EP1_OUT:
        dwc3_gadget_ep_set_desc(EP1_OUT, dwc->eps[epnum].maxpacket, USB_ENDPOINT_XFER_BULK,
                                1, 0, 0);
        break;
    case EP1_IN:
        dwc3_gadget_ep_set_desc(EP1_IN, dwc->eps[epnum].maxpacket, USB_ENDPOINT_XFER_BULK,
                                1, 0, 0);
        break;
    case EP_AUDIO_OUT:
        dwc3_gadget_ep_set_desc(EP_AUDIO_OUT, AUDIO_OUT_MAXPACKET, USB_ENDPOINT_XFER_ISOC, 1,
                                AUDIO_BINTERVAL, 0);
        break;
    case EP_AUDIO_IN:
        dwc3_gadget_ep_set_desc(EP_AUDIO_IN, dev_config.alt_bytes, USB_ENDPOINT_XFER_ISOC, 1,
                                AUDIO_BINTERVAL, 0);
        break;
    case EP3_OUT:
        dwc3_gadget_ep_set_desc(EP3_OUT, dwc->eps[epnum].maxpacket, USB_ENDPOINT_XFER_BULK,
                                dwc->eps[epnum].maxburst, 0, 0);
        break;
    case EP_VIDEO_IN:
        if (dev_config.stream_gate == 0)
            dwc3_gadget_ep_set_desc(EP_VIDEO_IN, dwc->eps[epnum].maxpacket,
                                    USB_ENDPOINT_XFER_BULK, dwc->eps[epnum].maxburst, 0, 0);
        else
            dwc3_gadget_ep_set_desc(EP_VIDEO_IN, VIDEO_ISO_MAXPACKET, USB_ENDPOINT_XFER_ISOC,
                                    dev_config.iso_maxburst, dev_config.iso_interval, 0);
        break;
    case EP_HID_IN:
        dwc3_gadget_ep_set_desc(EP_HID_IN, HID_MAXPACKET, USB_ENDPOINT_XFER_INT, 1,
                                HID_BINTERVAL, 0);
        break;
    default:
        break;
    }
    return 0;
}

/* REMOVED BY THE LINKER: an older copy of dwc3_gadget_init_in_out_endpoint (0x7501). Evidence:
 * the second full sites of 0x2660, 0x266E, 0x29A3, 0x29DF, 0x2A2E, 0x2A35, 0x2A46; 0x29A3 is a
 * pair whose sites differ only in MOV A,#bInterval, so endpoint 9 has a bInterval other than 10
 * here (with 10, 0x29A3 is not cut and 0x7501 misses). Without it five members miss. Chosen: 4.
 */
u8 dwc3_gadget_init_in_out_endpoint_old(u8 epnum, u8 speed)
{
    dwc->eps[epnum].trb_pool = (struct dwc3_trb *) trb_pool_base(epnum);
    if (speed == USB_SPEED_SUPER) {
        dwc->eps[epnum].maxpacket = BULK_MAXPACKET_SUPER;
        dwc->eps[epnum].maxburst = MAXBURST_SUPER;
    } else if (speed == USB_SPEED_HIGH) {
        dwc->eps[epnum].maxpacket = BULK_MAXPACKET_HIGH;
        dwc->eps[epnum].maxburst = 1;
    } else {
        dwc->eps[epnum].maxpacket = BULK_MAXPACKET_FULL;
        dwc->eps[epnum].maxburst = 1;
    }
    switch (epnum) {
    case EP1_OUT:
        dwc3_gadget_ep_set_desc_old(EP1_OUT, dwc->eps[epnum].maxpacket, USB_ENDPOINT_XFER_BULK,
                                1, 0, 0);
        break;
    case EP1_IN:
        dwc3_gadget_ep_set_desc_old(EP1_IN, dwc->eps[epnum].maxpacket, USB_ENDPOINT_XFER_BULK,
                                1, 0, 0);
        break;
    case EP_AUDIO_OUT:
        dwc3_gadget_ep_set_desc_old(EP_AUDIO_OUT, AUDIO_OUT_MAXPACKET, USB_ENDPOINT_XFER_ISOC, 1,
                                AUDIO_BINTERVAL, 0);
        break;
    case EP_AUDIO_IN:
        dwc3_gadget_ep_set_desc_old(EP_AUDIO_IN, dev_config.alt_bytes, USB_ENDPOINT_XFER_ISOC, 1,
                                AUDIO_BINTERVAL, 0);
        break;
    case EP3_OUT:
        dwc3_gadget_ep_set_desc_old(EP3_OUT, dwc->eps[epnum].maxpacket, USB_ENDPOINT_XFER_BULK,
                                    dwc->eps[epnum].maxburst, 0, 0);
        break;
    case EP_VIDEO_IN:
        if (dev_config.stream_gate == 0)
            dwc3_gadget_ep_set_desc_old(EP_VIDEO_IN, dwc->eps[epnum].maxpacket,
                                        USB_ENDPOINT_XFER_BULK, dwc->eps[epnum].maxburst, 0, 0);
        else
            dwc3_gadget_ep_set_desc_old(EP_VIDEO_IN, VIDEO_ISO_MAXPACKET, USB_ENDPOINT_XFER_ISOC,
                                        dev_config.iso_maxburst, dev_config.iso_interval, 0);
        break;
    case EP_HID_IN:
        dwc3_gadget_ep_set_desc_old(EP_HID_IN, HID_MAXPACKET, USB_ENDPOINT_XFER_INT, 1,
                                    4, 0);      /* the chosen bInterval, see above */
        break;
    default:
        break;
    }
    return 0;
}

/* ---- 0xB88F  dwc3_gadget_init_endpoint, 108 bytes
 * Linux's: number, direction and registers, then the control or data endpoint setup.
 */
u8 dwc3_gadget_init_endpoint(u8 epnum, u8 speed)
{
    u8 ret;
    u8 direction;
    u8 num;
    struct dwc3_ep *dep;

    direction = epnum & 1;
    num = epnum >> 1;
    dep = &dwc->eps[epnum];
    dwc->eps[epnum].number = epnum;
    dwc->eps[epnum].direction = direction;
    dwc->eps[epnum].flags = 0;
    dwc->eps[epnum].regs = DWC3_DEP_BASE(epnum) + dwc->regs;
    if (num == 0)
        ret = dwc3_gadget_init_control_endpoint(epnum, speed);
    else
        ret = dwc3_gadget_init_in_out_endpoint(epnum, speed);
    return ret;
}

/* REMOVED BY THE LINKER: an older copy of dwc3_gadget_init_endpoint (0xB88F). Evidence: the
 * second full sites of 0x2585, 0x26F9, 0x28CA, 0x29B0, 0x2A3C, 0x2A46 and more; without it
 * 0x4FEA, 0x881D, 0xB88F and 0xC36D miss and ten blocks are out of order. Body: the member's. */
u8 dwc3_gadget_init_endpoint_old(u8 epnum, u8 speed)
{
    u8 ret;
    u8 direction;
    u8 num;
    struct dwc3_ep *dep;

    direction = epnum & 1;
    num = epnum >> 1;
    dep = &dwc->eps[epnum];
    dwc->eps[epnum].number = epnum;
    dwc->eps[epnum].direction = direction;
    dwc->eps[epnum].flags = 0;
    dwc->eps[epnum].regs = DWC3_DEP_BASE(epnum) + dwc->regs;
    if (num == 0)
        ret = dwc3_gadget_init_control_endpoint_old(epnum, speed);
    else
        ret = dwc3_gadget_init_in_out_endpoint_old(epnum, speed);
    return ret;
}

/* ---- 0x557B  __dwc3_prepare_one_trb, 464 bytes
 * Linux's: build one TRB on the endpoint's ring and write it to the controller; a
 * first high speed isochronous TRB carries the packets per microframe (PCM1). The ring
 * alternates between its two TRBs, except on the single TRB endpoints.
 */
void __dwc3_prepare_one_trb(u8 epnum, u32 dma, u32 length, u8 chain, u8 node,
                            u8 is_last, u8 short_not_ok, u8 no_interrupt)
{
    u8 speed = dwc->speed;
    struct dwc3_ep *dep = &dwc->eps[epnum];
    u16 addr = 0;
    struct dwc3_trb trb = { 0 };
    u16 mult;
    u16 maxp;

    trb.size = DWC3_TRB_SIZE_LENGTH(length);
    trb.bpl = dma;
    trb.bph = 0;
    switch (dep->type) {
    case USB_ENDPOINT_XFER_CONTROL:
        trb.ctrl = DWC3_TRBCTL_CONTROL_SETUP;
        break;
    case USB_ENDPOINT_XFER_ISOC:
        if (!node) {
            trb.ctrl = DWC3_TRBCTL_ISOCHRONOUS_FIRST;
            if (speed == USB_SPEED_HIGH) {
                mult = 2;                       /* Linux's, up to three packets */
                maxp = dep->maxpacket & USB_ENDPOINT_MAXP_MASK;
                if (length <= (u32) (2 * maxp))  /* Linux's */
                    mult--;
                if (length <= (u32) maxp)
                    mult--;
                trb.size |= DWC3_TRB_SIZE_PCM1(mult);
            }
        } else {
            trb.ctrl = DWC3_TRBCTL_ISOCHRONOUS;
        }
        trb.ctrl |= DWC3_TRB_CTRL_ISP_IMI;
        break;
    case USB_ENDPOINT_XFER_BULK:
    case USB_ENDPOINT_XFER_INT:
        trb.ctrl = DWC3_TRBCTL_NORMAL;
        break;
    default:
        break;
    }
    if (!dep->direction) {              /* OUT endpoints: continue on short packet */
        trb.ctrl |= DWC3_TRB_CTRL_CSP;
        if (short_not_ok)
            trb.ctrl |= DWC3_TRB_CTRL_ISP_IMI;
    }
    if (!no_interrupt && !chain)
        trb.ctrl |= DWC3_TRB_CTRL_IOC;
    if (chain)
        trb.ctrl |= DWC3_TRB_CTRL_CHN;
    if (is_last)
        trb.ctrl |= DWC3_TRB_CTRL_LST;
    trb.ctrl |= DWC3_TRB_CTRL_HWO;      /* hand TRB ownership to DWC3 hardware */
    addr = (u16) &dep->trb_pool[dep->trb_enqueue];
    pb_write_desc(addr, trb);
    if (epnum != EP1_IN && epnum != EP_HID_IN)
        dep->trb_enqueue = !dep->trb_enqueue; /* ping-pong 2-slot TRB ring */
}

/* REMOVED BY THE LINKER: an older copy of __dwc3_prepare_one_trb (0x557B). Evidence: the second
 * full sites of 0x2817, 0x2867, 0x29EA (its 16 byte template copy, the unreferenced pool
 * constant 0xF676), 0x2A4F; its TRB write is a site of 0x25FC. It has no type switch (with the
 * member's switch, isochronous mult included, 0x557B, 0x4BB9 and 0x8B91 miss; without the mult
 * 0x26C1, 0x2735 and 0x2800 are cut out of order) and toggles the enqueue index for every
 * endpoint, so epnum stays in R7. Without it 0x557B and 0x5906 miss. Chosen: the parameter
 * list. */
void __dwc3_prepare_one_trb_old(u8 epnum, u32 dma, u32 length, u8 chain, u8 node,
                            u8 is_last, u8 short_not_ok, u8 no_interrupt)
{
    u8 speed = dwc->speed;
    struct dwc3_ep *dep = &dwc->eps[epnum];
    u16 addr = 0;
    struct dwc3_trb trb = { 0 };
    u16 mult;
    u16 maxp;

    trb.size = DWC3_TRB_SIZE_LENGTH(length);
    trb.bpl = dma;
    trb.bph = 0;
    if (!dep->direction) {
        trb.ctrl |= DWC3_TRB_CTRL_CSP;
        if (short_not_ok)
            trb.ctrl |= DWC3_TRB_CTRL_ISP_IMI;
    }
    if (!no_interrupt && !chain)
        trb.ctrl |= DWC3_TRB_CTRL_IOC;
    if (chain)
        trb.ctrl |= DWC3_TRB_CTRL_CHN;
    if (is_last)
        trb.ctrl |= DWC3_TRB_CTRL_LST;
    trb.ctrl |= DWC3_TRB_CTRL_HWO;
    addr = (u16) &dep->trb_pool[dep->trb_enqueue];
    trb_write_old(addr, trb);
    dep->trb_enqueue = !dep->trb_enqueue;
}

/* REMOVED BY THE LINKER: an older dwc3_ep0_out_start (0xE45E, usb_device_ctrl.c) in Linux's
 * form, the Control-Setup TRB (8 bytes, IOC, LST, HWO) built here. Evidence: ?CO?DWC3_GADGET's
 * last template, 0xF686, is {0, 0, 8, 0x823}, after the older __dwc3_prepare_one_trb's; its TRB
 * write is a site of 0x25FC. Chosen: the name, the ring address. */
void dwc3_ep0_out_start_old(void)
{
    struct dwc3_trb trb = { 0, 0, sizeof(struct setup_packet), DWC3_TRBCTL_CONTROL_SETUP |
                            DWC3_TRB_CTRL_IOC | DWC3_TRB_CTRL_LST | DWC3_TRB_CTRL_HWO };

    trb_write_old((u16) dwc->ep0_trb, trb);
}

/* ---- 0x8B91  __dwc3_gadget_kick_transfer, 214 bytes
 * Linux's: StartTransfer on the ring when idle, otherwise UpdateTransfer written
 * straight to DEPCMD without waiting for it.
 */
u8 __dwc3_gadget_kick_transfer(u8 epnum)
{
    struct dwc3_gadget_ep_cmd_params params;
    u8 starting;
    u32 cmd;
    struct dwc3_ep *dep;
    u8 ret;

    dep = &dwc->eps[epnum];
    starting = !(dep->flags & DWC3_EP_TRANSFER_STARTED);
    memset(&params, 0, sizeof(params));
    if (starting) {                     /* idle EP: StartTransfer on TRB pool base */
        params.param0 = 0;
        params.param1 = (u32) dep->trb_pool;
        cmd = DWC3_DEPCMD_STARTTRANSFER;
        if (dep->type == USB_ENDPOINT_XFER_ISOC)
            cmd |= DWC3_DEPCMD_PARAM(dep->frame_number); /* target microframe in bits[31:16] */
    } else {                            /* active EP: UpdateTransfer directly, no CMDACT wait */
        cmd = DWC3_DEPCMD_UPDATETRANSFER | DWC3_DEPCMD_PARAM(dep->resource_index);
        reg_write32_b(dwc->eps[epnum].regs + DWC3_DEPCMD, cmd);
        return 0;
    }
    ret = dwc3_send_gadget_ep_cmd(epnum, cmd, &params);
    if (ret)
        return ret;
    return 0;
}

/* REMOVED BY THE LINKER: an older copy of __dwc3_gadget_kick_transfer (0x8B91). Evidence: the
 * second full sites of 0x288C, 0x2939, 0x29BC, 0x29C8; its memset is the thirteenth memset site
 * and stays inline (the pairs end at 0x289C). Without it 0x4BB9, 0x8B91, 0xC687 and 0xD13C miss
 * and 20 blocks are out of order. Body: the member's; nothing in this file calls it
 * (its callers, the older queue path, are not written). Taking dep as a parameter as well, as
 * round 112 had it, cuts 0x2643 and 0x2867 late (1267). */
u8 __dwc3_gadget_kick_transfer_old(u8 epnum)
{
    struct dwc3_gadget_ep_cmd_params params;
    u8 starting;
    u32 cmd;
    struct dwc3_ep *dep;
    u8 ret;

    dep = &dwc->eps[epnum];
    starting = !(dep->flags & DWC3_EP_TRANSFER_STARTED);
    memset(&params, 0, sizeof(params));
    if (starting) {                     /* idle EP: StartTransfer on TRB pool base */
        params.param0 = 0;
        params.param1 = (u32) dep->trb_pool;
        cmd = DWC3_DEPCMD_STARTTRANSFER;
        if (dep->type == USB_ENDPOINT_XFER_ISOC)
            cmd |= DWC3_DEPCMD_PARAM(dep->frame_number); /* target microframe in bits[31:16] */
    } else {                            /* active EP: UpdateTransfer directly, no CMDACT wait */
        cmd = DWC3_DEPCMD_UPDATETRANSFER | DWC3_DEPCMD_PARAM(dep->resource_index);
        reg_write32_b(dwc->eps[epnum].regs + DWC3_DEPCMD, cmd);
        return 0;
    }
    ret = dwc3_send_gadget_ep_cmd_old(epnum, cmd, &params);
    if (ret)
        return ret;
    return 0;
}

/* REMOVED BY THE LINKER, BY BLOCK ORDER ONLY: a site entering 0x2801, dep->type read with dep
 * already in R1-R3.
 * MEASURED: without it 0x2800 saves 19 against 0x2807's 20 and is cut after 0x2807 and
 * 0x2817 (1287 bytes in place). Its place in the file does not matter. Chosen: the name and
 * the comparison, the vendor's usb_endpoint_xfer_isoc() on its own copy of the type.
 * MEASURED: against alternatives: dep computed here from an epnum makes the read a full site,
 * and 0x2800 and 0x274B are cut out of order (1281). */
u8 dwc3_ep_xfer_isoc(struct dwc3_ep *dep)
{
    return dep->type == USB_ENDPOINT_XFER_ISOC;
}

/* ---- 0x8567  dwc3_gadget_run_stop, 221 bytes
 * Linux's: set or clear DCTL.RUN_STOP and wait for DSTS.DEVCTRLHLT to follow. Returns
 * 1 on timeout.
 */
u8 dwc3_gadget_run_stop(u32 is_on)
{
    u32 reg;
    u16 timeout;

    timeout = RUN_STOP_TIMEOUT;
    reg = reg_read32(DWC3_DCTL);
    if (is_on) {
        reg &= ~DWC3_DCTL_KEEP_CONNECT;
        reg |= DWC3_DCTL_RUN_STOP;
        if (dwc->has_hibernation)
            reg |= DWC3_DCTL_KEEP_CONNECT;
    } else {
        reg &= ~DWC3_DCTL_RUN_STOP;
        if (dwc->has_hibernation)
            reg &= ~DWC3_DCTL_KEEP_CONNECT;
    }
    reg_write32(DWC3_DCTL, reg);
    do {
        reg = reg_read32(DWC3_DSTS);
        reg &= DWC3_DSTS_DEVCTRLHLT;
    } while (--timeout && !(!is_on ^ !reg)); /* wait until DEVCTRLHLT matches !is_on */
    return timeout == 0;
}

/* ---- 0x881D  dwc3_gadget_conndone_interrupt, 228 bytes
 * Linux's: the speed from DSTS, every endpoint enabled, the configuration descriptor
 * for that speed loaded, the endpoints rebuilt and EP0 reconfigured.
 */
void dwc3_gadget_conndone_interrupt(void)
{
    u32 reg;
    u8 speed;

    reg = reg_read32_b(dwc->regs + DWC3_DSTS);
    speed = reg & DWC3_DSTS_CONNECTSPD; /* negotiated link speed from DSTS[2:0] */
    if (speed == DWC3_DSTS_HIGHSPEED)
        dwc->speed = USB_SPEED_HIGH;
    else if (speed == DWC3_DSTS_SUPERSPEED)
        dwc->speed = USB_SPEED_SUPER;
    else
        dwc->speed = USB_SPEED_FULL;
    if (dwc->speed == USB_SPEED_SUPER) {
        /* USB 3.0 link: clear USB 2.0 HIRD threshold field in DCTL */
        reg = reg_read32_b(dwc->regs + DWC3_DCTL);
        reg &= ~DWC3_DCTL_HIRD_THRES_MASK;
        dwc3_gadget_dctl_write_safe(reg);
#ifdef MS2131_LIB2027
        reenum_if_usb2 = 1;   /* lib: a later configuration below SuperSpeed re-enumerates */
#endif
    }
    reg_write32_b(dwc->regs + DWC3_DALEPENA, DWC3_DALEPENA_ALL);
    usb_config_desc_load();
    dwc3_gadget_init_endpoints(dwc->num_eps, dwc->speed);
    dwc->eps[0].flags = DWC3_EP_ENABLED;
    dwc->eps[1].flags = DWC3_EP_ENABLED;
    __dwc3_gadget_ep_enable(0, DWC3_DEPCFG_ACTION_MODIFY); /* update EP0 maxpacket for speed */
    __dwc3_gadget_ep_enable(1, DWC3_DEPCFG_ACTION_MODIFY);
    reg = reg_read32_b(DWC3_GUSB2PHYCFG(0));
    reg |= DWC3_GUSB2PHYCFG_SUSPHY;     /* allow USB 2.0 PHY suspend after connect */
    reg_write32_b(DWC3_GUSB2PHYCFG(0), reg);
}

/* ---- 0x9E8E  dwc3_gadget_reset_interrupt, 144 bytes
 * Linux's: leave test mode, clear stalls, reset the firmware's USB state, end the
 * audio and video transfers and clear the device address.
 */
void dwc3_gadget_reset_interrupt(void)
{
    u32 reg;

    reg = reg_read32_b(dwc->regs + DWC3_DCTL);
    reg &= ~DWC3_DCTL_TSTCTRL_MASK;
    dwc3_gadget_dctl_write_safe(reg);
    dwc3_clear_stall_all_ep();
    alt_aud = 0;
    dev_asleep = 0;
    last_bus_evt = 2;                   /* written, never read */
    lpm_u1 = 0;
    lpm_u2 = 0;
    dwc3_stop_active_transfer(EP_VIDEO_IN, 1, 1);
    dwc3_stop_active_transfer(EP_AUDIO_IN, 1, 1);
    dwc3_stop_active_transfer(EP_AUDIO_OUT, 1, 1);
    XBYTE[ISO_PKT_SIZE16] = 0x80;       /* as on every video stop; bit 7 unknown */
    reg = reg_read32_b(dwc->regs + DWC3_DCFG);
    reg &= ~DWC3_DCFG_DEVADDR_MASK;
    reg_write32_b(dwc->regs + DWC3_DCFG, reg);
}

/* ---- 0xB071  __dwc3_gadget_start, 124 bytes
 * Linux's __dwc3_gadget_start and pullup in one: run, set up and enable EP0, enable
 * every endpoint, arm EP0 for SETUP and enable the device events.
 */
u8 __dwc3_gadget_start(void)
{
    u8 ret = 0;

    dwc->speed = USB_SPEED_HIGH;
    dwc->ep0state = EP0_SETUP_PHASE;
    dwc->link_state = DWC3_LINK_STATE_SS_DIS;
    ret = dwc3_gadget_run_stop(1);
    if (ret)
        return ret;
    dwc3_gadget_init_endpoints(dwc->num_eps, dwc->speed);
    __dwc3_gadget_ep_enable(0, 0);
    __dwc3_gadget_ep_enable(1, 0);
    reg_write32(dwc->regs + DWC3_DALEPENA, DWC3_DALEPENA_ALL);
    dwc3_ep0_out_start();
    dwc3_gadget_enable_irq();
    return 0;
}

/* ---- 0xBB0D  dwc3_gadget_set_speed, 105 bytes
 * Linux's: the DCFG speed field from maximum_speed.
 */
void dwc3_gadget_set_speed(void)
{
    u32 reg;

    reg = reg_read32(DWC3_DCFG);
    reg &= ~DWC3_DCFG_SPEED_MASK;
    switch (dwc->maximum_speed) {
    case USB_SPEED_LOW:
        reg |= DWC3_DCFG_LOWSPEED;
        reg_write32(DWC3_DCFG, reg);
        break;
    case USB_SPEED_FULL:
        reg |= DWC3_DCFG_FULLSPEED;
        reg_write32(DWC3_DCFG, reg);
        break;
    case USB_SPEED_HIGH:
        reg |= DWC3_DCFG_HIGHSPEED;
        reg_write32(DWC3_DCFG, reg);
        break;
    case USB_SPEED_SUPER:
    case USB_SPEED_SUPER_PLUS:
        reg |= DWC3_DCFG_SUPERSPEED;
        reg_write32(DWC3_DCFG, reg);
        break;
    default:
        reg |= DWC3_DCFG_SUPERSPEED;
        reg_write32(DWC3_DCFG, reg);
        break;
    }
}

/* ---- 0xC687  dwc3_clear_stall_all_ep, 86 bytes
 * Linux's: ClearStall on every halted endpoint but EP0. The null test is Linux's and
 * never true here.
 */
void dwc3_clear_stall_all_ep(void)
{
    u8 epnum;

    for (epnum = 1; epnum < DWC3_ENDPOINTS_NUM; epnum++) {
        struct dwc3_ep *dep;
        u8 ret;

        dep = &dwc->eps[epnum];
        if (!dep)
            continue;
        if (!(dep->flags & DWC3_EP_STALL))
            continue;
        dep->flags &= ~DWC3_EP_STALL;
        ret = dwc3_send_clear_stall_ep_cmd(epnum);
    }
}

/* ---- 0xDB13  dwc3_gadget_init_endpoints, 54 bytes
 * Linux's: set up endpoints 0 to total - 1, at most ten.
 */
u8 dwc3_gadget_init_endpoints(u8 total, u8 speed)
{
    u8 epnum;
    u8 ret;

    for (epnum = 0; epnum < total && epnum < DWC3_ENDPOINTS_NUM; epnum++) {
        ret = dwc3_gadget_init_endpoint(epnum, speed);
        if (ret)
            return ret;
    }
    return 0;
}

/* ---- 0xDB49  dwc3_gadget_init, 54 bytes
 * Vendor subset of Linux's: EP0's TRB in ring 0, the endpoints at SuperSpeed sizes,
 * then the DCFG speed.
 */
u8 dwc3_gadget_init(void)
{
    u8 ret;

    dwc->ep0_trb = (struct dwc3_trb *) trb_pool_base(0);
    dwc->speed = USB_SPEED_UNKNOWN;
    ret = dwc3_gadget_init_endpoints(dwc->num_eps, USB_SPEED_SUPER);
    if (ret != 0)
        return ret;
    dwc3_gadget_set_speed();
    return 0;
}

/* ---- 0xEB0F  dwc3_gadget_enable_irq, 26 bytes
 * Linux's: the device events this driver handles.
 */
void dwc3_gadget_enable_irq(void)
{
    u32 reg;

    reg = DWC3_DEVTEN_EVNTOVERFLOWEN | DWC3_DEVTEN_CMDCMPLTEN | DWC3_DEVTEN_EOPFEN |
          DWC3_DEVTEN_WKUPEVTEN | DWC3_DEVTEN_CONNECTDONEEN | DWC3_DEVTEN_USBRSTEN;
    reg_write32(DWC3_DEVTEN, reg);
}
