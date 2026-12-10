/* GUESS: the MS2130S object dwc3_core.c, common (work/link/b30s/groups.txt). Members in
 * definition order (work/link/b30s/members.tsv), carried from src/ms2131s/dwc3_core.c
 * (all 9 functions same in src/ms2130s/origin.tsv): DWC3 core reset, GHWPARAMS3 cache,
 * event buffer setup, device-mode GCTL/PHY init, and GUSB3PIPECTL P1/P2/P3 request.
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

extern unsigned char dwc3_gadget_init(void);
extern unsigned char __dwc3_gadget_start(void);

#define DWC3_GCTL               0xc110
#define DWC3_GUCTL1             0xc11c
#define DWC3_GHWPARAMS3         0xc14c
#define DWC3_GUCTL2             0xc19c
#define DWC3_GUSB2PHYCFG0       0xc200
#define DWC3_GUSB3PIPECTL0      0xc2c0

#define DWC3_GCTL_PRTCAPDIR(n)          ((unsigned long)(n) << 12)
#define DWC3_GCTL_PRTCAP_DEVICE         2
#define DWC3_GCTL_PRTCAP_OTG            3
#define DWC3_GUCTL2_RST_ACTBITLATER     0x00004000UL
#define DWC3_GUSB3PIPECTL_REQP1P2P3     0x01000000UL
#define DWC3_DCTL_CSFTRST               0x40000000UL

/* GUCTL1 bit 1, cleared once at the end of core init. No DWC3 header this project has
 * names it. */
#define DWC3_GUCTL1_BIT1                0x00000002UL

/* TOUTCAL 7, PHYIF 1, USBTRDTIM 5: a 16 bit UTMI+ PHY. Written whole, not read first. */
#define DWC3_GUSB2PHYCFG_16BIT          0x0000140fUL

#define DWC3_NUM_EPS(p)                 (((p)->hwparams3 & 0x0003f000UL) >> 12)

/* 0xEE09. Stores the event buffer's address and length. */
void init_pair(struct dwc3_event_buffer *evt);

unsigned char dwc3_core_soft_reset(void);
void dwc3_event_buffers_setup(void);
void dwc3_cache_hwparams(void);
unsigned char dwc3_core_init(void);
void dwc3_set_prtcap_device(void);
unsigned char dwc3_gusb3pipectl_suspend(void);

/* Forward prototypes for b30s address-order definitions */
unsigned char usb_ctx_init(void);
unsigned char usb_core_init(void);

/* MEASURED C:596A, 72 B. MS2131 dwc3_core.c:usb_ctx_init; S's struct dev_cfg moves high_speed
 * to +0x25 (C:5981) */
/* ---------------------------------------------------------------- MS2131 0xC5DA  87 bytes
 *
 * Point dwc at the state block and reset the fields the USB side reads. Returns 0; the
 * caller ignores it.
 */
unsigned char usb_ctx_init(void)
{
    unsigned char speed, hs;

    dwc = &dwc3_controller;
    dwc->dd = 0;
    dwc->ep0_expect_in = 1;
    hs = speed = dev_config.high_speed; /* R7 goes to the first local assigned */
    speed = USB_SPEED_SUPER;
    if (hs)
        speed = USB_SPEED_HIGH;
    dwc->maximum_speed = speed;
    dwc->three_stage_setup = 1;
    dwc->has_hibernation = 0;
    dwc->f5 = 0;
    dwc->test_mode_nr = 0;
    dwc->test_mode = 0;
    return 0;
}

/* MEASURED C:59B2, 49 B. MS2131 dwc3_core.c:usb_core_init */
/* ---------------------------------------------------------------- MS2131 0xD920  57 bytes
 *
 * The bring-up: reset the state block, clear the register offset, cache the hardware
 * parameters, allocate the event buffer, then core init, device mode, the start at 0xDB49
 * and the speed setup at 0xB071. Stops at the first stage that fails.
 */
unsigned char usb_core_init(void)
{
    unsigned char ret;

    usb_ctx_init();
    dwc->regs = 0;
    dwc3_cache_hwparams();
    init_pair(&dwc->ev_buf);
    ret = dwc3_core_init();
    if (ret)
        return ret;
    dwc3_set_prtcap_device();
    ret = dwc3_gadget_init();
    if (ret)
        return ret;
    __dwc3_gadget_start();
    dwc3_gusb3pipectl_suspend();
    return 0;
}

/* MEASURED C:59E3, 35 B. MS2131 dwc3_core.c:dwc3_set_prtcap_device */
/* ---------------------------------------------------------------- MS2131 0xE141  43 bytes
 *
 * Linux's dwc3_set_prtcap(dwc, DWC3_GCTL_PRTCAP_DEVICE): clear the direction, then set
 * device. The two statements are the two entries 0xBE2B and 0xBE2D.
 */
void dwc3_set_prtcap_device(void)
{
    unsigned long reg;

    reg = reg_read32(DWC3_GCTL);
    reg &= ~DWC3_GCTL_PRTCAPDIR(DWC3_GCTL_PRTCAP_OTG);
    reg |= DWC3_GCTL_PRTCAPDIR(DWC3_GCTL_PRTCAP_DEVICE);
    reg_write32(DWC3_GCTL, reg);
}

/* MEASURED C:5A14, 125 B. MS2131 dwc3_core.c:dwc3_core_init */
/* ---------------------------------------------------------------- MS2131 0xAC73  131 bytes
 *
 * Soft reset the core, publish the endpoint count the hardware reports, set up the event
 * buffer and the PHYs, then the fixups applied on every boot. Returns the soft reset's
 * timeout flag, 0 when the core came up.
 */
unsigned char dwc3_core_init(void)
{
    unsigned long reg;
    struct dwc3_hwparams *parms;
    unsigned char ret;

    parms = &dwc->hwparams;

    ret = dwc3_core_soft_reset();
    if (ret)
        return ret;

    dwc->num_eps = (unsigned char)DWC3_NUM_EPS(parms);
    dwc3_event_buffers_setup();

    reg = reg_read32(DWC3_GUCTL2);
    reg |= DWC3_GUCTL2_RST_ACTBITLATER;
    reg_write32(DWC3_GUCTL2, reg);

    reg_write32(DWC3_GUSB2PHYCFG0, DWC3_GUSB2PHYCFG_16BIT);

    reg = reg_read32(DWC3_GUCTL1);
    reg &= ~DWC3_GUCTL1_BIT1;
    reg_write32(DWC3_GUCTL1, reg);
    return 0;
}

/* MEASURED C:5B25, 117 B. MS2131 dwc3_core.c:dwc3_event_buffers_setup */
/* ---------------------------------------------------------------- MS2131 0xAEFC  125 bytes
 *
 * Linux's dwc3_event_buffers_setup: point event buffer 0 at dwc->ev_buf, set its size with
 * interrupts unmasked and zero its count.
 */
void dwc3_event_buffers_setup(void)
{
    reg_write32(DWC3_GEVNTADRLO0 + dwc->regs, dwc->ev_buf.dma);
    reg_write32(DWC3_GEVNTADRHI0 + dwc->regs, 0);
    reg_write32(DWC3_GEVNTSIZ0 + dwc->regs, DWC3_GEVNTSIZ_SIZE(dwc->ev_buf.length));
    reg_write32(DWC3_GEVNTCOUNT0 + dwc->regs, 0);
    return;                     /* keeps LCALL / RET under V9.56; see the header */
}

/* MEASURED C:5C6F, 29 B. MS2131 dwc3_core.c:dwc3_gusb3pipectl_suspend, edited: S sets
 * REQP1P2P3 alone, not SUSPHY (C:5C79 ORL A,#01H on bits 31:24 only; note 97 s1, GUSB3PIPECTL
 * 01020000 -> 01000000) */
/* ---------------------------------------------------------------- MS2131 0xE435  41 bytes
 *
 * Request P1/P2/P3 entry. Returns 0, which the caller ignores.
 */
unsigned char dwc3_gusb3pipectl_suspend(void)
{
    unsigned long reg;

    reg = reg_read32(DWC3_GUSB3PIPECTL0);
    reg |= DWC3_GUSB3PIPECTL_REQP1P2P3;
    reg_write32(DWC3_GUSB3PIPECTL0, reg);
    return 0;
}

/* MEASURED C:5C8C, 66 B. MS2131 dwc3_core.c:dwc3_core_soft_reset */
/* ---------------------------------------------------------------- MS2131 0xB5FB  112 bytes
 *
 * Set DCTL.CSFTRST and poll it for 1000 delay units. Returns 1 if the bit never cleared.
 * The 17 byte run the two reads share is the L? tail at 0xB65A.
 */
unsigned char dwc3_core_soft_reset(void)
{
    unsigned long reg;
    unsigned int retries;
    unsigned char ret;

    retries = 1000;             /* Linux's count */
    ret = 1;

    reg = reg_read32(DWC3_DCTL);
    reg |= DWC3_DCTL_CSFTRST;
    reg_write32(DWC3_DCTL, reg);

    do {
        reg = reg_read32(DWC3_DCTL);
        if (!(reg & DWC3_DCTL_CSFTRST)) {
            ret = 0;
            break;
        }
        delay_units(1);
    } while (--retries);

    return ret;
}

/* MEASURED C:5D8C, 31 B. MS2131 dwc3_core.c:dwc3_cache_hwparams */
/* ---------------------------------------------------------------- MS2131 0xEAF5  26 bytes
 *
 * Linux's dwc3_cache_hwparams, GHWPARAMS3 only: the one the endpoint count comes from.
 */
void dwc3_cache_hwparams(void)
{
    struct dwc3_hwparams *parms;

    parms = &dwc->hwparams;
    parms->hwparams3 = reg_read32(DWC3_GHWPARAMS3);
}

/* MEASURED C:5FF4, 18 B. MS2131 dwc3_event_buffer.c:_init_pair */
/* MS2131 0xEE09. Linux's dwc3_alloc_one_event_buffer, with nothing to allocate. */
void init_pair(struct dwc3_event_buffer *evt)
{
    evt->length = DWC3_EVENT_BUF_LEN;
    evt->dma = DWC3_EVENT_BUF_DMA;
}
