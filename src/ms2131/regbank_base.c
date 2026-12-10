/* MS2131 firmware, matching reconstruction: the TRB pool of an endpoint, the one byte SPI
 * read, and the VideoControl GET_LEN router.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv,
 * work/analysis/88-the-partition-map.md, named there for the file the three came from,
 * unsorted/397d.c). Three functions, no common block segment:
 *
 *   0xCCE8  trb_pool_base          77 bytes  DWC3 TRB ring bases from 0xF800 (dwc3.h)
 *   0xEF38  spi_read_byte          13        SPI master SFR 0xC8/0xC9 (work/analysis/93-the-ms91xx-host-driver.md 2.1)
 *   0xF037  class_get_len_route    11        UVC VC GET_LEN router (work/analysis/usbdesc.md)
 *
 * Nothing ties them but the file they were matched in; the grouping is the map's placeholder,
 * kept.
 * MEASURED: c51partcheck admits each function alone.
 *
 * RAM. The setup packet (DATA 0x08) and the VideoControl interface number (0x1193) are the
 * USB globals, extern, usb_globals.c's (work/analysis/91-the-ram-map.md).
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: on this file, SPEED is load bearing (trb_pool_base misses under SIZE). The memory
 * model, OPTIMIZE 7 to 10 and OMF2 build every row the same; SMALL and 8 are chosen from the
 * rows' history.
 */
#include "usb.h"

sfr  SPIM_CMD  = 0xC8;          /* command and status (work/analysis/93 2.1) */
sfr  SPIM_DATA = 0xC9;
sbit SPIM_DONE = SPIM_CMD ^ 7;

/* Three 16 byte TRBs per endpoint, from 0xF800. ms213x_regs.h also names MJPEG registers at
 * 0xF804..0xF842 (round 105); how the two share the range is not established. */
#define TRB_POOL_BASE   0xF800
#define TRB_POOL_SIZE   0x30
#define TRB_POOL(k)     (TRB_POOL_BASE + (k) * TRB_POOL_SIZE)

extern void vc_get_len(void);                   /* 0xCD35 */

/* ---- 0xCCE8. Linux's dwc3_alloc_trb_pool, as fixed addresses: dwc3_gadget.c stores the
 * result in dep->trb_pool (0x750B) and dwc->ep0_trb (0xDB4B). Physical endpoints 0 and 1,
 * ep0 OUT and IN, share one pool; 8 or more get the pool past the last. The case arms 0xCD0D
 * to 0xCD2B are reached only through its own jump table. */
unsigned int trb_pool_base(unsigned char n)
{
    switch (n) {
    case 0:
    case 1: return TRB_POOL(0);         /* 0xF800: EP0 OUT & IN shared control pool */
    case 2: return TRB_POOL(1);         /* 0xF830: EP1_OUT */
    case 3: return TRB_POOL(2);         /* 0xF860: EP1_IN */
    case 4: return TRB_POOL(3);         /* 0xF890: EP_AUDIO_OUT (0x02) */
    case 5: return TRB_POOL(4);         /* 0xF8C0: EP_AUDIO_IN (0x82) */
    case 6: return TRB_POOL(5);         /* 0xF8F0: EP3_OUT */
    case 7: return TRB_POOL(6);         /* 0xF920: EP_VIDEO_IN (0x83) */
    }
    return TRB_POOL(7);                 /* 0xF950: EP4 OUT / EP_HID_IN (0x84, n >= 8) */
}

/* ---- 0xEF38. The single byte leg of spi_flash_read (0x9DE9): clock out a dummy 0xFF, wait
 * for the done flag, acknowledge it, take the byte. v is set to 0 and then overwritten: the
 * image has the dead CLR A / MOV R7,A. */
unsigned char spi_read_byte(void)
{
    unsigned char v = 0;

    SPIM_DATA = 0xFF;                   /* dummy TX byte clocks 8 RX bits in */
    while (!SPIM_DONE)
        ;
    SPIM_DONE = 1;                      /* write-1-to-clear done flag (SPIM_CMD bit 7) */
    v = SPIM_DATA;
    return v;
}

/* ---- 0xF037. GET_LEN, slot 4 of usb_setup's class table (0x89DD): answered only for the
 * VideoControl interface. */
void class_get_len_route(void)
{
    if (dev_config.if_vc == setup.wIndex.b.lo)
        vc_get_len();
}
