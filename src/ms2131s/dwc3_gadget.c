/* GUESS: the S object dwc3_gadget.c, common (work/link/b31s/groups.txt). Members in definition
 * order; of them only those b31s-cal places EXACT, WEAK or RELOC (work/decomp/b31s/cal.tsv),
 * copied from src/ms2131 (get_min_route.c, dwc3_gadget.c), and those step 10 (M5) edited for S
 * (origin.tsv). */
#include <absacc.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"
#include "dwc3.h"
#include "usb.h"

typedef unsigned char  u8;
typedef unsigned int   u16;
typedef unsigned long  u32;

/* MEASURED vs_alt and vs_halted, MS2131's two bytes of this module, are not this object's in
 * S: the image places this object's frames ahead of usb_device_ctrl.c's of the same size
 * (0x1DA0 before 0x1DC0, 0x1E25 before 0x1E32, 0x1EAC before 0x1EAD), LX51's tie order is the
 * input order (work/analysis/91), and usb_device_ctrl.c's record 23 comes before records 51
 * and 52. They are usb_ep0_control.c's (merged from ram_1ea2.c in M8-3). */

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
#define DGCMD_TIMEOUT                   500
#define LINK_STATE_RETRIES              10000
#define DWC3_DGCMDPAR                   0xc710
#define DWC3_DGCMD                      0xc714
#define DWC3_DGCMD_CMDACT               BIT(10)
#define DWC3_DGCMD_STATUS(n)            (((n) >> 12) & 0x0F)
#define DWC3_DSTS_DCNRD                 BIT(29)
#define DWC3_DCTL_ULSTCHNGREQ(n)        (((u32)(n) << 5) & DWC3_DCTL_ULSTCHNGREQ_MASK)
#define RUN_STOP_TIMEOUT                500     /* Linux's */

#define DWC3_LINK_STATE_SS_DIS          4
#define DWC3_DALEPENA_ALL               0xffff  /* endpoints 0 to 15 */

#define DWC3_ENDPOINTS_NUM              10

#define DWC3_GUSB2PHYCFG(n)             (0xc200 + ((n) * 0x04))
#define DWC3_DEVTEN                     0xc708
#define DWC3_DSTS                       0xc70c
#define DWC3_DALEPENA                   0xc720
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
u16  trb_pool_base(u8 n);
u8   ep_usb_number(u8 sel);
extern void usb_config_desc_load(void);
extern void dwc3_ep0_out_start(void);
/* MEASURED C:5EEF: set on a SuperSpeed connect, as in MS2131's lib2027 branch; usb.h declares
 * it for that branch only */
extern unsigned char xdata reenum_if_usb2;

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
u8 dwc3_send_gadget_generic_command(u16 cmd, u32 param);
u8 dwc3_gadget_set_link_state(u8 state);
void dwc3_stop_active_transfer_old(u8 epnum, u8 force, u8 intr);
u8 dwc3_gadget_ep_set_desc_old(u8 epnum, u16 maxpacket, u8 type, u8 maxburst, u8 bInterval, u8 max_streams);
u8 dwc3_gadget_init_in_out_endpoint_old(u8 epnum, u8 speed);
u8 dwc3_gadget_init_endpoint_old(u8 epnum, u8 speed);
u8 __dwc3_gadget_kick_transfer_old(u8 epnum);
u8 dwc3_gadget_init_control_endpoint_old(u8 epnum, u8 speed);
void dwc3_gadget_ep_get_transfer_index_old(u8 epnum);
u8 dwc3_send_gadget_ep_cmd_old(u8 epnum, u32 cmd, struct dwc3_gadget_ep_cmd_params *params);
u8 dwc3_gadget_set_xfer_resource_old(u8 epnum);
u8 dwc3_gadget_start_config_old(u8 epnum);
u8 dwc3_gadget_set_ep_config_old(u8 epnum, u32 action);
u8 __dwc3_gadget_ep_enable_old(u8 epnum, u32 action);

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:trb_write_old, called only by the removed _old
 * TRB builders kept for ?CO?DWC3_GADGET. */
void trb_write_old(u16 p, struct dwc3_trb trb)
{
    p = p;
    trb = trb;
}

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:dwc3_gadget_set_link_state. */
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

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:dwc3_send_gadget_generic_command. */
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

/* MEASURED C:2CDB, 483 B. MS2131 dwc3_gadget.c:_dwc3_send_gadget_ep_cmd */
/* ---- MS2131 0x4BB9  dwc3_send_gadget_ep_cmd, 524 bytes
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
        cmd |= DWC3_DEPCMD_CMDACT;
    reg_write32_b(dwc->eps[epnum].regs + DWC3_DEPCMD, cmd);
    do {
        reg = reg_read32_b(dwc->eps[epnum].regs + DWC3_DEPCMD);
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
        dwc3_gadget_ep_get_transfer_index(epnum);
    }
    if (saved_config) {
        reg = reg_read32_b(DWC3_GUSB2PHYCFG(0));
        reg |= saved_config;
        reg_write32_b(DWC3_GUSB2PHYCFG(0), reg);
    }
    return ret;
}

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:dwc3_send_gadget_ep_cmd_old. */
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

/* MEASURED C:2B03, 452 B. MS2131 dwc3_gadget.c:_dwc3_gadget_set_ep_config */
/* ---- MS2131 0x4FEA  dwc3_gadget_set_ep_config, 479 bytes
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
        params.param0 |= DWC3_DEPCFG_FIFO_NUMBER(epnum >> 1);
    if (dwc->eps[epnum].bInterval) {
        params.param1 |= DWC3_DEPCFG_BINTERVAL_M1(dwc->eps[epnum].bInterval - 1);
        dwc->eps[epnum].interval = 1 << (dwc->eps[epnum].bInterval - 1);
    }
    return dwc3_send_gadget_ep_cmd(epnum, DWC3_DEPCMD_SETEPCONFIG, &params);
}

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:dwc3_gadget_set_ep_config_old. */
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
        params.param0 |= DWC3_DEPCFG_FIFO_NUMBER(epnum >> 1);
    if (dwc->eps[epnum].bInterval) {
        params.param1 |= DWC3_DEPCFG_BINTERVAL_M1(dwc->eps[epnum].bInterval - 1);
        dwc->eps[epnum].interval = 1 << (dwc->eps[epnum].bInterval - 1);
    }
    return dwc3_send_gadget_ep_cmd_old(epnum, DWC3_DEPCMD_SETEPCONFIG, &params);
}

/* MEASURED C:2958, 427 B. MS2131 dwc3_gadget.c:___dwc3_gadget_ep_enable */
/* ---- MS2131 0x5906  __dwc3_gadget_ep_enable, 443 bytes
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

/* REMOVED BY THE LINKER, KEPT BY ?CO? SEGMENT: MS2131 dwc3_gadget.c:__dwc3_gadget_ep_enable_old. */
/* MEASURED its constants lie in ?CO?DWC3_GADGET between those of its neighbours in b31s:
 * b31s-cal, with it in the file, binds ?CO?DWC3_GADGET at 272B for both readers. */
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
 * MEASURED: on this file, each change back:
 * without the no-op TRB write 0x557B and 0x5906 miss; kicking instead of StartTransfer leaves
 * twelve memset sites and cuts 0x260B 0x2655 0x26B6 0x2761 0x2770 0x289C out of order (1224
 * bytes in place); a cmd local for the command cuts 0x2761 early (1279); without
 * the second enqueue reset 0x285F is cut late (1286).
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

/* MEASURED C:469B, 209 B. MS2131 dwc3_gadget.c:_dwc3_stop_active_transfer */
/* ---- MS2131 0x8AB8  dwc3_stop_active_transfer, 217 bytes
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

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:dwc3_stop_active_transfer_old. */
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

/* MEASURED C:47E9, 6 B. MS2131 get_min_route.c:_ep_stop_active_transfer */
/* MS2131 0xF0AD. Linux's dwc3_stop_active_transfer(dep, true, true) on one endpoint: SET_INTERFACE
 * alt 0 on an audio streaming interface ends its transfer. */
void ep_stop_active_transfer(unsigned char epnum)
{
    dwc3_stop_active_transfer(epnum, 1, 1);
}

/* MEASURED C:480B, 66 B. MS2131 dwc3_gadget.c:___dwc3_gadget_ep_disable */
/* ---- MS2131 0xD13C  __dwc3_gadget_ep_disable, 70 bytes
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

/* MEASURED C:4F49, 126 B. MS2131 dwc3_gadget.c:___dwc3_gadget_ep_set_halt */
/* ---- MS2131 0xADFA  __dwc3_gadget_ep_set_halt, 129 bytes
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

/* Three 16 byte TRBs per endpoint, from 0xF800. */
#define TRB_POOL_BASE   0xF800
#define TRB_POOL_SIZE   0x30
#define TRB_POOL(k)     (TRB_POOL_BASE + (k) * TRB_POOL_SIZE)

/* MEASURED C:6006, 77 B. MS2131 regbank_base.c:_trb_pool_base */
/* ---- MS2131 0xCCE8. Linux's dwc3_alloc_trb_pool, as fixed addresses: dwc3_gadget.c stores the
 * result in dep->trb_pool (0x750B) and dwc->ep0_trb (0xDB4B). Physical endpoints 0 and 1,
 * ep0 OUT and IN, share one pool; 8 or more get the pool past the last. The case arms 0xCD0D
 * to 0xCD2B are reached only through its own jump table. */
unsigned int trb_pool_base(unsigned char n)
{
    switch (n) {
    case 0:
    case 1: return TRB_POOL(0);
    case 2: return TRB_POOL(1);
    case 3: return TRB_POOL(2);
    case 4: return TRB_POOL(3);
    case 5: return TRB_POOL(4);
    case 6: return TRB_POOL(5);
    case 7: return TRB_POOL(6);
    }
    return TRB_POOL(7);
}

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:dwc3_gadget_init_control_endpoint_old. */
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
/* MEASURED C:62B0, 52 B. MS2131 dwc3_gadget.c:_dwc3_gadget_ep_set_desc */
/* ---- MS2131 0xD871  dwc3_gadget_ep_set_desc, 59 bytes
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

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:dwc3_gadget_ep_set_desc_old. */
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

/* MEASURED C:621D, 81 B. MS2131 dwc3_gadget.c:_dwc3_gadget_init_control_endpoint */
/* ---- MS2131 0xCAC5  dwc3_gadget_init_control_endpoint, 79 bytes. Defined before 0x7501: their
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

/* MEASURED C:6053, 285 B. MS2131 dwc3_gadget.c:_dwc3_gadget_init_in_out_endpoint, edited:
 * S sizes the audio OUT endpoint from dev_config.alt_bytes_out where MS2131 passes 192
 * (C:610B MOV DPTR,#11A6H; the copied text misses there, item 192/326, on its constant).
 * usb_set_interface (C:6D86) and _uvc_ep_program (C:365C) read the same word for
 * endpoint 4. */
/* ---- MS2131 0x7501  dwc3_gadget_init_in_out_endpoint, 293 bytes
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
        dwc3_gadget_ep_set_desc(EP_AUDIO_OUT, dev_config.alt_bytes_out, USB_ENDPOINT_XFER_ISOC,
                                1, AUDIO_BINTERVAL, 0);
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

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:dwc3_gadget_init_in_out_endpoint_old. */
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

/* MEASURED C:619F, 117 B. MS2131 dwc3_gadget.c:_dwc3_gadget_init_endpoint */
/* ---- MS2131 0xB88F  dwc3_gadget_init_endpoint, 108 bytes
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

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:dwc3_gadget_init_endpoint_old. */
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

/* MEASURED C:3C3C, 456 B. MS2131 dwc3_gadget.c:___dwc3_prepare_one_trb */
/* ---- MS2131 0x557B  __dwc3_prepare_one_trb, 464 bytes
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
    pb_write_desc(addr, trb);
    if (epnum != EP1_IN && epnum != EP_HID_IN)
        dep->trb_enqueue = !dep->trb_enqueue;
}

/* REMOVED BY THE LINKER, KEPT BY ?CO? SEGMENT: older __dwc3_prepare_one_trb from MS2131
 * dwc3_gadget.c, kept for its 16-byte zero TRB template (6th of 7 in ?CO?DWC3_GADGET). */
/* MEASURED C:277B..278A (16 B): zero struct dwc3_trb template kept by LX51 REMOVEUNUSED. */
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

/* REMOVED BY THE LINKER, KEPT BY ?CO? SEGMENT: older dwc3_ep0_out_start from MS2131
 * dwc3_gadget.c, kept for its 16-byte Control-Setup TRB template (7th of 7 in ?CO?DWC3_GADGET). */
/* MEASURED C:278B..279A (16 B): { 0, 0, 8, 0x00000823 } template kept by LX51 REMOVEUNUSED. */
void dwc3_ep0_out_start_old(void)
{
    struct dwc3_trb trb = { 0, 0, sizeof(struct setup_packet), DWC3_TRBCTL_CONTROL_SETUP |
                            DWC3_TRB_CTRL_IOC | DWC3_TRB_CTRL_LST | DWC3_TRB_CTRL_HWO };

    trb_write_old((u16) dwc->ep0_trb, trb);
}

/* MEASURED C:676B, 224 B. MS2131 dwc3_gadget.c:___dwc3_gadget_kick_transfer */
/* ---- MS2131 0x8B91  __dwc3_gadget_kick_transfer, 214 bytes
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
    if (starting) {
        params.param0 = 0;
        params.param1 = (u32) dep->trb_pool;
        cmd = DWC3_DEPCMD_STARTTRANSFER;
        if (dep->type == USB_ENDPOINT_XFER_ISOC)
            cmd |= DWC3_DEPCMD_PARAM(dep->frame_number);
    } else {
        cmd = DWC3_DEPCMD_UPDATETRANSFER | DWC3_DEPCMD_PARAM(dep->resource_index);
        reg_write32_b(dwc->eps[epnum].regs + DWC3_DEPCMD, cmd);
        return 0;
    }
    ret = dwc3_send_gadget_ep_cmd(epnum, cmd, &params);
    if (ret)
        return ret;
    return 0;
}

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:__dwc3_gadget_kick_transfer_old. */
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
    if (starting) {
        params.param0 = 0;
        params.param1 = (u32) dep->trb_pool;
        cmd = DWC3_DEPCMD_STARTTRANSFER;
        if (dep->type == USB_ENDPOINT_XFER_ISOC)
            cmd |= DWC3_DEPCMD_PARAM(dep->frame_number);
    } else {
        cmd = DWC3_DEPCMD_UPDATETRANSFER | DWC3_DEPCMD_PARAM(dep->resource_index);
        reg_write32_b(dwc->eps[epnum].regs + DWC3_DEPCMD, cmd);
        return 0;
    }
    ret = dwc3_send_gadget_ep_cmd_old(epnum, cmd, &params);
    if (ret)
        return ret;
    return 0;
}

/* MEASURED C:5B9A, 201 B. MS2131 dwc3_gadget.c:_dwc3_gadget_run_stop */
/* ---- MS2131 0x8567  dwc3_gadget_run_stop, 221 bytes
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
    } while (--timeout && !(!is_on ^ !reg));
    return timeout == 0;
}

/* MEASURED C:6A9C, 127 B. MS2131 dwc3_gadget.c:dwc3_gadget_reset_interrupt, edited: S also
 * clears alt_video when the video endpoint is isochronous (C:6AB6, dev_config.stream_gate); the
 * copied text misses there, item 49/149. */
/* ---- MS2131 0x9E8E  dwc3_gadget_reset_interrupt, 144 bytes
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
    if (dev_config.stream_gate)
        alt_video = 0;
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

/* MEASURED C:5CE8, 99 B. MS2131 dwc3_gadget.c:__dwc3_gadget_start */
/* ---- MS2131 0xB071  __dwc3_gadget_start, 124 bytes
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

/* MEASURED C:3F61, 93 B. MS2131 dwc3_gadget.c:dwc3_gadget_set_speed */
/* ---- MS2131 0xBB0D  dwc3_gadget_set_speed, 105 bytes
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

/* MEASURED C:686A, 37 B. MS2131 dwc3_gadget.c:_dwc3_gadget_ep_get_transfer_index */
/* ---- MS2131 0xE654  dwc3_gadget_ep_get_transfer_index, 36 bytes
 * Linux's: read back the transfer resource index StartTransfer assigned, which
 * EndTransfer and UpdateTransfer name.
 */
void dwc3_gadget_ep_get_transfer_index(u8 epnum)
{
    u32 res_id;

    res_id = reg_read32_b(dwc->eps[epnum].regs + DWC3_DEPCMD);
    dwc->eps[epnum].resource_index = DWC3_DEPCMD_GET_RSC_IDX(res_id);
}

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:dwc3_gadget_ep_get_transfer_index_old. */
void dwc3_gadget_ep_get_transfer_index_old(u8 epnum)
{
    u32 res_id;

    res_id = reg_read32_b(dwc->eps[epnum].regs + DWC3_DEPCMD);
    dwc->eps[epnum].resource_index = DWC3_DEPCMD_GET_RSC_IDX(res_id);
}

/* MEASURED C:68A7, 49 B. MS2131 dwc3_gadget.c:_dwc3_gadget_set_xfer_resource */
/* ---- MS2131 0xDCB6  dwc3_gadget_set_xfer_resource, 51 bytes
 * Linux's: one transfer resource for the endpoint.
 */
u8 dwc3_gadget_set_xfer_resource(u8 epnum)
{
    struct dwc3_gadget_ep_cmd_params params;

    memset(&params, 0, sizeof(params));
    params.param0 = DWC3_DEPXFERCFG_NUM_XFER_RES(1);
    return dwc3_send_gadget_ep_cmd(epnum, DWC3_DEPCMD_SETTRANSFRESOURCE, &params);
}

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:dwc3_gadget_set_xfer_resource_old. */
u8 dwc3_gadget_set_xfer_resource_old(u8 epnum)
{
    struct dwc3_gadget_ep_cmd_params params;

    memset(&params, 0, sizeof(params));
    params.param0 = DWC3_DEPXFERCFG_NUM_XFER_RES(1);
    return dwc3_send_gadget_ep_cmd_old(epnum, DWC3_DEPCMD_SETTRANSFRESOURCE, &params);
}

/* MEASURED C:68D8, 75 B. MS2131 dwc3_gadget.c:_dwc3_gadget_start_config */
/* ---- MS2131 0xC9D5  dwc3_gadget_start_config, 82 bytes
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

/* REMOVED BY THE LINKER: MS2131 dwc3_gadget.c:dwc3_gadget_start_config_old. */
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

/* MEASURED C:692E, 84 B. MS2131 dwc3_gadget.c:_dwc3_send_clear_stall_ep_cmd */
/* ---- MS2131 0xC36D  dwc3_send_clear_stall_ep_cmd, 91 bytes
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

/* MEASURED C:6988, 83 B. MS2131 dwc3_gadget.c:dwc3_clear_stall_all_ep */
/* ---- MS2131 0xC687  dwc3_clear_stall_all_ep, 86 bytes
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

/* MEASURED C:5E50, 49 B. MS2131 dwc3_gadget.c:_dwc3_gadget_init_endpoints */
/* ---- MS2131 0xDB13  dwc3_gadget_init_endpoints, 54 bytes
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

/* MEASURED C:5E23, 45 B. MS2131 dwc3_gadget.c:dwc3_gadget_init */
/* ---- MS2131 0xDB49  dwc3_gadget_init, 54 bytes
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

/* MEASURED C:5D58, 24 B. MS2131 dwc3_gadget.c:dwc3_gadget_enable_irq */
/* ---- MS2131 0xEB0F  dwc3_gadget_enable_irq, 26 bytes
 * Linux's: the device events this driver handles.
 */
void dwc3_gadget_enable_irq(void)
{
    u32 reg;

    reg = DWC3_DEVTEN_EVNTOVERFLOWEN | DWC3_DEVTEN_CMDCMPLTEN | DWC3_DEVTEN_EOPFEN |
          DWC3_DEVTEN_WKUPEVTEN | DWC3_DEVTEN_CONNECTDONEEN | DWC3_DEVTEN_USBRSTEN;
    reg_write32(DWC3_DEVTEN, reg);
}

/* MEASURED C:6B25, 50 B. MS2131 dwc3_gadget.c:_dwc3_gadget_dctl_write_safe */
/* ---- MS2131 0xDF88  dwc3_gadget_dctl_write_safe, 46 bytes
 * Linux's: write DCTL with ULSTCHNGREQ cleared, so the write never requests a link
 * state change.
 */
void dwc3_gadget_dctl_write_safe(u32 value)
{
    value &= ~DWC3_DCTL_ULSTCHNGREQ_MASK;
    reg_write32_b(dwc->regs + DWC3_DCTL, value);
}

/* DEVT event types as Linux 5.10 names them; its gadget.c handles EOPF as the suspend
 * event on cores 2.30a and above. */
#define DWC3_DEVICE_EVENT_DISCONNECT            0
#define DWC3_DEVICE_EVENT_RESET                 1
#define DWC3_DEVICE_EVENT_CONNECT_DONE          2
#define DWC3_DEVICE_EVENT_LINK_STATUS_CHANGE    3
#define DWC3_DEVICE_EVENT_WAKEUP                4
#define DWC3_DEVICE_EVENT_EOPF                  6
#define DWC3_DEVICE_EVENT_OVERFLOW              11
/* Types Linux 5.10 gadget.c has no case for; the vendor gives 8 the no-op handler and
 * ignores 0x0E. */
#define DWC3_DEVICE_EVENT_8                     8
#define DWC3_DEVICE_EVENT_0E                    0x0e

/* The type field, event bits 12..8; Linux's struct dwc3_event_devt has it 4 bits wide. */
#define DWC3_DEVT_TYPE_MASK                     0x1f

void dwc3_gadget_reset_interrupt(void);
void dwc3_gadget_conndone_interrupt(void);
void nop_handler(void);

/* MEASURED C:5E8A, 204 B. MS2131 dwc3_gadget.c:dwc3_gadget_conndone_interrupt, edited: on a
 * SuperSpeed connect S sets reenum_if_usb2 (C:5EEF), the store MS2131 has only in its lib2027
 * branch; the copied text misses there, item 121/235. */
/* ---- MS2131 0x881D  dwc3_gadget_conndone_interrupt, 228 bytes
 * Linux's: the speed from DSTS, every endpoint enabled, the configuration descriptor
 * for that speed loaded, the endpoints rebuilt and EP0 reconfigured.
 */
void dwc3_gadget_conndone_interrupt(void)
{
    u32 reg;
    u8 speed;

    reg = reg_read32_b(dwc->regs + DWC3_DSTS);
    speed = reg & DWC3_DSTS_CONNECTSPD;
    if (speed == DWC3_DSTS_HIGHSPEED)
        dwc->speed = USB_SPEED_HIGH;
    else if (speed == DWC3_DSTS_SUPERSPEED)
        dwc->speed = USB_SPEED_SUPER;
    else
        dwc->speed = USB_SPEED_FULL;
    if (dwc->speed == USB_SPEED_SUPER) {
        reg = reg_read32_b(dwc->regs + DWC3_DCTL);
        reg &= ~DWC3_DCTL_HIRD_THRES_MASK;
        dwc3_gadget_dctl_write_safe(reg);
        reenum_if_usb2 = 1;   /* a later configuration below SuperSpeed re-enumerates */
    }
    reg_write32_b(dwc->regs + DWC3_DALEPENA, DWC3_DALEPENA_ALL);
    usb_config_desc_load();
    dwc3_gadget_init_endpoints(dwc->num_eps, dwc->speed);
    dwc->eps[0].flags = DWC3_EP_ENABLED;
    dwc->eps[1].flags = DWC3_EP_ENABLED;
    __dwc3_gadget_ep_enable(0, DWC3_DEPCFG_ACTION_MODIFY);
    __dwc3_gadget_ep_enable(1, DWC3_DEPCFG_ACTION_MODIFY);
    reg = reg_read32_b(DWC3_GUSB2PHYCFG(0));
    reg |= DWC3_GUSB2PHYCFG_SUSPHY;
    reg_write32_b(DWC3_GUSB2PHYCFG(0), reg);
}

/* MEASURED C:6B57, 72 B. MS2131 dwc3_devt_dispatch.c:dwc3_gadget_interrupt */
/* ---- MS2131 0xCB14
 *
 * Reset and connection done go to dwc3_gadget.c; wakeup and suspend track dev_asleep, the
 * suspend only once configured, as Linux 5.10 gadget.c does; last_bus_evt is written and
 * never read. Any type not handled stalls endpoint 0.
 */
void dwc3_gadget_interrupt(void)
{
    unsigned char req;

    req = cur_event[2] & DWC3_DEVT_TYPE_MASK;    /* event bits 15..8 */
    switch (req) {
    case DWC3_DEVICE_EVENT_DISCONNECT:
    case DWC3_DEVICE_EVENT_LINK_STATUS_CHANGE:
    case DWC3_DEVICE_EVENT_0E:
        break;
    case DWC3_DEVICE_EVENT_RESET:
        dwc3_gadget_reset_interrupt();
        break;
    case DWC3_DEVICE_EVENT_CONNECT_DONE:
        dwc3_gadget_conndone_interrupt();
        break;
    case DWC3_DEVICE_EVENT_WAKEUP:
        dev_asleep = 0;
        last_bus_evt = 1;
        break;
    case DWC3_DEVICE_EVENT_EOPF:
        if (usb_state == USB_STATE_CONFIGURED) {
            dev_asleep = 1;
            last_bus_evt = 1;
        }
        break;
    case DWC3_DEVICE_EVENT_8:
    case DWC3_DEVICE_EVENT_OVERFLOW:
        nop_handler();
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* MEASURED C:6BA7, 67 B. MS2131 ep_num_fracpll.c:_ep_usb_number */
/* MS2131 0xD294. The USB endpoint number bound to DWC3 endpoint sel. dwc3_gadget_set_ep_config puts
 * it, shifted and ORed with the direction, in DEPCFG's EP_NUMBER, so it stands where Linux's
 * dep->number >> 1 does. Physical endpoints 2..7 pair up onto the three bound numbers in
 * dev_config.ep_num, 9 takes the fourth, the rest 0. The inverse of usb_ep_slot (0xBB76). The
 * leading test is "sel <= 1", SETB CY / SUBB A,#1; "sel < 2" compiles to CLR CY / SUBB A,#2.
 */
unsigned char ep_usb_number(unsigned char sel)
{
    if (sel <= 1)
        return 0;
    if (sel == 2 || sel == 3) return dev_config.ep_num[0];
    if (sel == 4 || sel == 5) return dev_config.ep_num[1];
    if (sel == 6 || sel == 7) return dev_config.ep_num[2];
    if (sel == 9)             return dev_config.ep_num[3];
    return 0;
}

/* MEASURED C:000E, 1 B. MS2131 nop_handler.c:nop_handler */
/* MS2131 0xF11C. The dwc3_gadget_interrupt dispatch entry for events that need no work. */
void nop_handler(void)
{
}

sfr REGB_D0     = 0xD9;
sfr REGB_D1     = 0xDA;
sfr REGB_D2     = 0xDB;
sfr REGB_D3     = 0xDC;
sfr REGB_ADDR_L = 0xDD;
sfr REGB_ADDR_H = 0xDE;

/* UVC payload header, bmHeaderInfo bits (UVC 1.5 2.4.3.3, Linux UVC_STREAM_*) */
#define UVC_STREAM_EOH      0x80
#define UVC_HDR_BIT6        0x40    /* the spec's ERR (src/ms2131/streamer_window.c) */
#define UVC_STREAM_SCR      0x08
#define UVC_STREAM_PTS      0x04
#define UVC_HDR_LEN_PTS_SCR 12      /* 2 + 4 byte PTS + 6 byte SCR */
#define UVC_HDR_LEN_BARE    2

/* MEASURED the second video buffer at 0x7400 on S (C:73CA MOV REGB_ADDR_H,#74H), MS2131 0x7800 */
#define VIDEO_BUF1_PAGE     0x74

/* MEASURED C:73A3, 71 B. MS2131 streamer_window.c:_streamer_sfr_mode; VIDEO_BUF1_PAGE is S's
 * (above) */
/* MS2131 0xC25C. The payload header template at the head of both video buffers: with PTS and SCR
 * for ep_pair 0, bare otherwise. Both callers pass dev_config.ep_pair, whose meaning is
 * unknown. */
void streamer_sfr_mode(unsigned char ep_pair)
{
    unsigned char attr, halted_a, halted_b;

    REGB_ADDR_L = 0x00;
    REGB_ADDR_H = 0x00;
    if (ep_pair == 0) {
        REGB_D0 = UVC_HDR_LEN_PTS_SCR;
        halted_a = vs_halted;
        attr = UVC_STREAM_EOH | UVC_HDR_BIT6 | UVC_STREAM_SCR | UVC_STREAM_PTS;
        if (halted_a)
            attr = UVC_STREAM_EOH | UVC_STREAM_SCR | UVC_STREAM_PTS;
        REGB_D1 = attr;
    } else {
        REGB_D0 = UVC_HDR_LEN_BARE;
        halted_a = vs_halted;
        attr = UVC_STREAM_EOH | UVC_HDR_BIT6;
        if (halted_a)
            attr = UVC_STREAM_EOH;
        REGB_D1 = attr;
    }
    REGB_D2 = 0x00;
    REGB_D3 = 0x00;

    REGB_ADDR_L = 0x00;
    REGB_ADDR_H = VIDEO_BUF1_PAGE;
    if (ep_pair == 0) {
        REGB_D0 = UVC_HDR_LEN_PTS_SCR;
        halted_b = vs_halted;
        ep_pair = UVC_STREAM_EOH | UVC_HDR_BIT6 | UVC_STREAM_SCR | UVC_STREAM_PTS;
        if (halted_b)
            ep_pair = UVC_STREAM_EOH | UVC_STREAM_SCR | UVC_STREAM_PTS;
        REGB_D1 = ep_pair;
    } else {
        REGB_D0 = UVC_HDR_LEN_BARE;
        halted_b = vs_halted;
        ep_pair = UVC_STREAM_EOH | UVC_HDR_BIT6;
        if (halted_b)
            ep_pair = UVC_STREAM_EOH;
        REGB_D1 = ep_pair;
    }
    REGB_D2 = 0x00;
    REGB_D3 = 0x00;
}
