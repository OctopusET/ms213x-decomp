/* MS2131 firmware, matching reconstruction: the USB event ring drain, and two leaf functions
 * the partition puts with it.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv,
 * work/analysis/88-the-partition-map.md, named there for the file the three came from,
 * housekeeping_and_timer0.c). Three functions, no common block segment:
 *
 *   0xB1E0  spi_flash_size_bytes   121 bytes  JEDEC RDID capacity decode (work/analysis/93-the-ms91xx-host-driver.md)
 *   0xBD7B  usb_event               99        DWC3 event buffer 0 drain via window B (dwc3.h)
 *   0xF117  always_false             2        compiled-out feature stub
 *
 * WHY THESE THREE. Only the size sort speaks, and only against M_housekeeping: with the three
 * in that module c51partcheck finds M_3A79 both before it and after it (the 121 and 85 byte
 * runs). The grouping is the map's placeholder, kept. The file is named for usb_event, the
 * one member that keeps state.
 * MEASURED: c51partcheck admits each of the three alone, or all three apart.
 *
 * RAM. usb_event keeps its pending count at XDATA 0x1A70, the base of INT0's tree in the XDATA
 * overlay group (work/analysis/91-the-ram-map.md): its own local (it is reached from usb_isr,
 * 0xD836). The event word pointer and the ring offset are extern, usb_globals.c's. XDATA 0x1153
 * is reg_write32_b's second parameter: sfr_reg_window.c is LARGE, so the long goes in XDATA.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: on this file, SPEED is load bearing (spi_flash_size_bytes misses under SIZE). The
 * memory model, OPTIMIZE 7 to 10 and OMF2 build every row the same; SMALL and 8 are chosen
 * from the rows' history.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY: nowhere. always_false is a stub its caller branches on.
 */
#include "ms213x.h"
#include "usb.h"
#include "dwc3.h"

extern unsigned long spi_flash_read_id(void);           /* 0xC200 */
extern void usb_event_dispatch(void);                   /* 0xEFAC */

/* ---- 0xB1E0. The SPI NOR size in bytes from the JEDEC RDID capacity byte, log2 of the size:
 * 0x10 to 0x18 are 64 KiB to 16 MiB, anything else 0. Its caller at 0x2477 stores the long at
 * 0x1A7D and keeps (size >> 16) at 0x12B7, the count of 64 KiB erase blocks, which is why this
 * returns bytes. */
unsigned long spi_flash_size_bytes(void)
{
    switch ((unsigned char)spi_flash_read_id()) {
    case 0x10: return 0x00010000UL;   /* 64 KiB */
    case 0x11: return 0x00020000UL;   /* 128 KiB */
    case 0x12: return 0x00040000UL;   /* 256 KiB */
    case 0x13: return 0x00080000UL;   /* 512 KiB */
    case 0x14: return 0x00100000UL;   /* 1 MiB */
    case 0x15: return 0x00200000UL;   /* 2 MiB */
    case 0x16: return 0x00400000UL;   /* 4 MiB */
    case 0x17: return 0x00800000UL;   /* 8 MiB */
    case 0x18: return 0x01000000UL;   /* 16 MiB */
    default:   return 0;
    }
}

/* ---- 0xBD7B. Linux's dwc3_check_event_buf and dwc3_process_event_buf in one, reached from
 * usb_isr: read the pending byte count, acknowledge it all at once with EHB set, then drain the
 * ring an event at a time into the IDATA event word and dispatch each. A count that is not a
 * whole number of events is dropped. The EHB + count write is what C51 builds as ADD on the
 * low byte and CLR A / RLC A for the two above it. */
void usb_event(void)
{
    unsigned char xdata pending;
    unsigned char n;

    n = reg_read32_b(DWC3_GEVNTCOUNT0);
    pending = n;
    reg_write32_b(DWC3_GEVNTCOUNT0, DWC3_GEVNTCOUNT_EHB + n);
    if (pending & (DWC3_EVENT_SIZE - 1))
        return;
    while (pending > 0) {
        *evt_slot_ptr = portb_read32(DWC3_EVENT_BUF_DMA + evt_ofs);
        evt_ofs = (evt_ofs + DWC3_EVENT_SIZE) & (DWC3_EVENT_BUF_LEN - DWC3_EVENT_SIZE);
        pending -= DWC3_EVENT_SIZE;
        usb_event_dispatch();
    }
}

/* ---- 0xF117. CLR C / RET, and its one caller at 0x5E5C branches on the result with JNC: a
 * bit return that is always clear. The feature behind the branch is compiled out of this
 * build; the name says what the value is. */
bit always_false(void)
{
    return 0;
}
