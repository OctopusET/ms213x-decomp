/* MS2131 firmware, matching reconstruction: the HID class SET_REPORT handler.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv, unsorted/397d.c#EBE5):
 * one function, no common block segment.
 *
 *   0xEBE5  hid_class_req   23 bytes
 *
 * A module of its own because the size sort puts it apart from the file it was matched in:
 * with it in unsorted/397d.c's module (regbank_base.c), c51partcheck finds a cycle, M_37A0
 * before M_3A79 (65 byte run) before M_EEAB (15) before that module (23, 0xEBCE < 0xEBE5)
 * before M_37A0 (13, 0xEF38 < 0xEF45).
 *
 * RAM. The setup packet (DATA 0x08), the HID only interface number (0x119C) and the HID only
 * mode bit (0x22.5) are the USB globals, extern, usb_globals.c's.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: OPTIMIZE(8) is a floor, at 7 the row misses; the memory model, SPEED or SIZE
 * and OMF2 build it the same. SMALL is chosen.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY. A switch of one case, not an if: that is what produces
 * ADD A,#0F7H / JNZ. An if emits CJNE A,#9 and is a byte shorter.
 */
#include "usb.h"

extern void hid_feature_out(void);
extern void vendor_cmd_receive(void);           /* 0xEF93 */

/* 0xEBE5. Tail jumped from 0xB54A. SET_REPORT in HID only mode on the HID only interface
 * is the vendor channel's OUT half; anything else is a bare command block, run at once.
 * The inner test repeats the caller's own guard. */
void hid_class_req(void)
{
    switch (setup.bRequest) {
    case HID_REQ_SET_REPORT:
        if (dev_config.if_hid_only == setup.wIndex.b.lo && hid_only)
            hid_feature_out();
        else
            vendor_cmd_receive();
        break;
    }
}
