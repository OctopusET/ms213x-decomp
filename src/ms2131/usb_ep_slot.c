/* MS2131 firmware, matching reconstruction: USB endpoint address to stream slot.
 *
 * THE MODULE usb_ep_slot.c of the round 113 partition (work/plan/r113/partition.tsv), one
 * function:
 *
 *     0xBB76  usb_ep_slot   105   bEndpointAddress to the slot of the stream record array
 *
 * The argument is a USB bEndpointAddress: bits 3:0 the endpoint number, bit 7 the
 * direction. That reading comes from the two callers: 0xE704 multiplies the result by
 * 0x15, the stride of the stream record array the USB unit indexes (dwc3_gadget.c), and
 * 0xC6E5 stores it at 0x1A77 beside the endpoint it has just latched. So the three bytes at
 * 0x118F..0x1191 are the endpoint numbers the configuration bound, and the slot is
 * 2 * k + direction: 0 and 1 the control endpoint, 2..7 the three configured pairs, and 9,
 * EP_HID_IN (0x84), for any other address.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE. OPTIMIZE(8) is load bearing
 * downward: the INC fold arm 0 depends on is an OPTIMIZE(4) and above feature, and the arm
 * shape settles at 8 (rounds 64 to 72).
 *
 * DATA: ep_addr is a local in XDATA, the function's frame in INT0's overlay tree at
 * 0x1A7C (work/analysis/91). ep_num[] heads dev_config in the USB globals,
 * usb_globals.c.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, and it is the whole of why the row closes:
 *   the address is stored whole into ep_addr and its low byte read back as
 *     ep_addr & 0x80 for the tests and ((unsigned char xdata *)&ep_addr)[1] for the dead
 *     stores.
 * MEASURED: round 117: the int test lets C51 reuse DPTR from the store for the
 *     first read, as the image does (MOVX A,@DPTR at 0xBB87); the byte view is the one form
 *     that gives the later loads their own MOV DPTR,#ep_addr+1. A union, a byte array, a
 *     large parameter and (unsigned char)ep_addr each reload DPTR where the image does not,
 *     reach the byte with MOV DPTR / INC DPTR, or move ep to other registers: 102 to 112.
 *   the DEAD STORE slot = <low byte> in front of every slot = <const>. It emits the load
 *     and C51 drops the store, because R5 is overwritten by the next instruction; that puts
 *     the load BEFORE the constant, as the image has it. A dir local reaches the same order
 *     and cannot be used: it takes R5 and pushes slot to R4 (round 71).
 *   the GOTOs and labels. Each high store is a jump target, so C51 stops tracking R5 and
 *     writes MOV R5,#hi instead of INC R5; it folds JB/SJMP back into the image's single
 *     JNB (round 72, the rule work/analysis/41 describes).
 * None of it is a claim about the vendor source; work/analysis/16 section 20 is why this
 * paragraph travels with the file.
 */
#include "dwc3.h"
#include "usb.h"

#define USB_ENDPOINT_NUMBER_MASK        0x0f
#define USB_ENDPOINT_DIR_MASK           USB_DIR_IN

/* 0xBB76, 105 bytes. A bEndpointAddress to its physical endpoint, the index of Linux's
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
