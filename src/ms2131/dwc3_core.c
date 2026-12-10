/* MS2131 firmware, matching reconstruction: the DWC3 USB controller core.
 *
 * ONE VENDOR MODULE (round 108 partition M_BDDE, work/analysis/88). The part carries a
 * Synopsys DesignWare USB3 device controller, and this module is the vendor's port of the
 * Linux driver's drivers/usb/dwc3/core.c: the same functions, the same register offsets, the
 * same order of operations. It brings the controller up once at boot:
 *
 *   0xD920  usb_core_init              57 bytes   the bring-up, called from 0xE21E
 *   0xC5DA  usb_ctx_init               87 bytes   point dwc at its state block, reset it
 *   0xEAF5  dwc3_cache_hwparams        26 bytes   GHWPARAMS3 into dwc->hwparams
 *   0xAC73  dwc3_core_init            131 bytes
 *   0xB5FB  dwc3_core_soft_reset      112 bytes   95 + the 17 byte L? tail at 0xB65A
 *   0xAEFC  dwc3_event_buffers_setup  125 bytes
 *   0xE141  dwc3_set_prtcap_device     43 bytes
 *   0xE435  dwc3_gusb3pipectl_suspend  41 bytes
 *
 * and the common block segment C51 lifts out of them, 99 bytes at 0xBDDE, every entry at its
 * own offset, deficit 0:
 *
 *   0xBDDE 0xBDE1  load the generic pointer dwc (0x12A8)
 *   0xBDE9 0xBDEA 0xBDF3  store the long local, reload it into R4..R7
 *   0xBDFE 0xBE07  dwc->regs + 0xC400 into R6:R7
 *   0xBE0E 0xBE0F  store R4..R7 to reg_write32's value parameter
 *   0xBE15         MOV R1,A, then the tail call that loads dwc->regs
 *   0xBE1C 0xBE22  &dwc->hwparams, then store a generic pointer
 *   0xBE2B 0xBE2D 0xBE37  store the long local, leave DPTR on it
 *
 * The register window: 0xC3C8 and 0xE1C2 are dwc3_readl and dwc3_writel, register number in
 * R6:R7, the written value in reg_write32's XDATA parameter block. The offsets are the DWC3
 * global map, GCTL 0xC110, GUCTL1 0xC11C, GHWPARAMS3 0xC14C, GUCTL2 0xC19C, GUSB2PHYCFG(0)
 * 0xC200, GUSB3PIPECTL(0) 0xC2C0, GEVNTADRLO(0) 0xC400, DCTL 0xC704. The four event buffer
 * writes are Linux's dwc3_event_buffers_setup down to the 0xFFFF size mask, which is what
 * names the fields at +0xD5, +0xD9 and +0xDE of the state block.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) C51VER(956), no REGFILE, for every row.
 *   LARGE  the long locals live in XDATA (0x1AB0 in the image) and reg_write32 takes its
 *          value in an XDATA parameter block (0x1AC0); the Com blocks are exactly those
 *          stores and reloads.
 *   9      the level at which C51 lifts common blocks (work/analysis/57).
 *   956    for 0xAEFC only, and one build per module. V9.60.7.0, V9.59 and V9.60a build every
 *          other row of this module identically and 0xAEFC one byte short; see the return
 *          in dwc3_event_buffers_setup.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY. Two places, both marked at their sites.
 *
 *   dwc3_event_buffers_setup ends on a redundant `return;`. It puts the epilogue label on the
 *       RET, and V9.56 then keeps LCALL 0xE1C2 / RET where every build folds the call into
 *       LJMP without it (work/analysis/35, 47). 124 bytes without it, 125 with.
 *   usb_ctx_init writes `hs = speed = dev_config.high_speed;` and then overwrites speed. C51
 *       gives R7 to the first local assigned, and the image keeps the speed in R7; the plain
 *       `speed = 5; if (dev_config.high_speed) speed = 3;` and the conditional expression both
 *       miss.
 *
 * Everything else reads as the Linux source reads, including the parms pointer local in
 * dwc3_core_init and dwc3_cache_hwparams, which is load bearing: written as a direct member
 * access, both functions and the whole Com segment change.
 *
 * ONE FUNCTION IS REMOVED BY THE LINKER, dwc3_event_buffers_cleanup, the teardown half of
 * the event buffer pair. Nothing calls it, so LX51 REMOVEUNUSED dropped its code and kept
 * the Com segment its sites had shaped. See the note on it.
 */
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

extern unsigned char dwc3_gadget_init(void);                        /* 0xDB49 */
extern unsigned char __dwc3_gadget_start(void);                     /* 0xB071 */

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
#define DWC3_GUSB3PIPECTL_SUSPHY        0x00020000UL
#define DWC3_DCTL_CSFTRST               0x40000000UL

/* GUCTL1 bit 1, cleared once at the end of core init. No DWC3 header this project has
 * names it. */
#define DWC3_GUCTL1_BIT1                0x00000002UL

/* TOUTCAL 7, PHYIF 1, USBTRDTIM 5: a 16 bit UTMI+ PHY. Written whole, not read first. */
#define DWC3_GUSB2PHYCFG_16BIT          0x0000140fUL

#define DWC3_NUM_EPS(p)                 (((p)->hwparams3 & 0x0003f000UL) >> 12)

/* 0xEE09. Stores the event buffer's address and length. */
extern void init_pair(struct dwc3_event_buffer *evt);

unsigned char dwc3_core_soft_reset(void);
void dwc3_event_buffers_setup(void);
void dwc3_cache_hwparams(void);
unsigned char dwc3_core_init(void);
void dwc3_set_prtcap_device(void);
unsigned char dwc3_gusb3pipectl_suspend(void);

/* ---------------------------------------------------------------- 0xC5DA  87 bytes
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
    hs = speed = dev_config.high_speed; /* R7 goes to the first local assigned; see the header */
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

/* ---------------------------------------------------------------- 0xEAF5  26 bytes
 *
 * Linux's dwc3_cache_hwparams, GHWPARAMS3 only: the one the endpoint count comes from.
 */
void dwc3_cache_hwparams(void)
{
    struct dwc3_hwparams *parms;

    parms = &dwc->hwparams;
    parms->hwparams3 = reg_read32(DWC3_GHWPARAMS3);
}

/* ---------------------------------------------------------------- 0xB5FB  112 bytes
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

/* ---------------------------------------------------------------- 0xAEFC  125 bytes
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

/* REMOVED BY THE LINKER: no code of its own in the image; it left the Com segment at 0xBDDE
 * as it is, 0xBDFE above all.
 * INFERRED: Linux's dwc3_event_buffers_cleanup, derived from dwc3_event_buffers_setup above,
 * whose four registers it clears, and written without Linux's lpos reset because the vendor's
 * setup has none either; with it the segment misses.
 *
 * MEASURED: this module without it: 0xAEFC is 130 bytes against 125, and the Com segment is
 * 90 bytes against 99 with its blocks in another order (pointer load second, 0xBE07 after
 * 0xBE15). The one site at 0xAEFF cannot make C51 lift the zero offset run with its
 * ADD A,#00H into the fused block at 0xBDFE; a second function doing the same writes can,
 * and its extra sites are also what order the blocks as the image has them. With it, all
 * eight functions and all 99 bytes match. One, two or three of its writes are not enough:
 * the Com segment keeps the wrong order. The SIZ value is not pinned: INTMASK, as Linux
 * writes it, and 0 build the same segment. */
void dwc3_event_buffers_cleanup(void)
{
    reg_write32(DWC3_GEVNTADRLO0 + dwc->regs, 0);
    reg_write32(DWC3_GEVNTADRHI0 + dwc->regs, 0);
    reg_write32(DWC3_GEVNTSIZ0 + dwc->regs, DWC3_GEVNTSIZ_INTMASK | DWC3_GEVNTSIZ_SIZE(0));
    reg_write32(DWC3_GEVNTCOUNT0 + dwc->regs, 0);
}

/* ---------------------------------------------------------------- 0xAC73  131 bytes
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
    reg |= DWC3_GUCTL2_RST_ACTBITLATER; /* Linux DWC3 >=2.50a: clear CMDACT after reset */
    reg_write32(DWC3_GUCTL2, reg);

    reg_write32(DWC3_GUSB2PHYCFG0, DWC3_GUSB2PHYCFG_16BIT); /* 16-bit UTMI+, USBTRDTIM=5 */

    reg = reg_read32(DWC3_GUCTL1);
    reg &= ~DWC3_GUCTL1_BIT1;           /* undocumented bit 1 cleared once at init */
    reg_write32(DWC3_GUCTL1, reg);
    return 0;
}

/* ---------------------------------------------------------------- 0xE141  43 bytes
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

/* ---------------------------------------------------------------- 0xE435  41 bytes
 *
 * Let the USB3 PHY suspend and request P1/P2/P3 entry. Returns 0, which the caller ignores.
 */
unsigned char dwc3_gusb3pipectl_suspend(void)
{
    unsigned long reg;

    reg = reg_read32(DWC3_GUSB3PIPECTL0);
    reg |= DWC3_GUSB3PIPECTL_REQP1P2P3 | DWC3_GUSB3PIPECTL_SUSPHY;
    reg_write32(DWC3_GUSB3PIPECTL0, reg);
    return 0;
}

/* ---------------------------------------------------------------- 0xD920  57 bytes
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
