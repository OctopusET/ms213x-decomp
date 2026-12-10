/* GUESS: the S object housekeeping_and_timer0_b1.c, bank 1 (work/link/b31s/groups.txt). Members
 * in definition order, copied from src/ms2131 (housekeeping_and_timer0.c): its bank 1 member,
 * beside the common object housekeeping_and_timer0.c, whose DATA it reads.
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952), no REGFILE (upgraded from SMALL O8 in M8-1, V9.52 in M8-4). */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "usb.h"

extern unsigned char data hk_run;               /* housekeeping_and_timer0.c */
extern unsigned int data usb_idle_elapsed;      /* housekeeping_and_timer0.c */
extern unsigned char xdata reenum_if_usb2;      /* usb_globals.c */

#define REENUM_FLAG         0x3F02              /* housekeeping_and_timer0.c */

extern void usb_reenumerate(void);

/* MEASURED B1:D8D4, 68 B. MS2131 housekeeping_and_timer0.c:housekeeping_pass, edited: S has no
 * frame watchdog (the copied text misses at its CAPTURE_CTL test, item 25/87 at B1:D8F5), keeps
 * the lib2027 branch's spin2(200) unless reenum_if_usb2 (B1:D8F7, see
 * src/ms2131/housekeeping_and_timer0.c:134-138), and clears hk_run from 100 up, not 1 (B1:D910). */
/* MS2131 0xA07B. Background pass called from the main poll loop:
 *   - USB start-up window expired (note 96): clear 0xF21B bits 1:0 (0x3F -> 0x3C).
 *   - Pending re-enumeration (0x3F02 set by 0xFC or 0xB6 DD FF 5A): wait 200 units unless
 *     reenum_if_usb2 is set, then drop off and re-attach USB.
 *   - Deferred whole-chip flash erase (vendor command 0xFF, note 97 s2). */
void housekeeping_pass(void)
{
    unsigned long xdata never_read;

    never_read = 0;
    if (dev_config.usb_idle_timeout != 0 && dev_config.usb_idle_timeout <= usb_idle_elapsed)
        XBYTE[0xF21B] = 0x3C;           /* end start-up window (bits 1:0 cleared; note 96) */
    if (XBYTE[REENUM_FLAG]) {
        if (!reenum_if_usb2)
            spin2(200);                 /* let host complete EP0 status before disconnect */
        usb_reenumerate();
    }
    if (erase_pending) {                /* armed by vendor opcode 0xFF (note 97 s2) */
        flash_erase_chip_checked();
        erase_pending = 0;
    }
    if (hk_run >= 100)                  /* S clears at 100 vs MS2131 >= 1 */
        hk_run = 0;
}
