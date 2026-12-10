/* GUESS: the S object reg_modify.c, bank 1 (work/link/b31s/groups.txt). Members in definition
 * order; of them only those b31s-cal places EXACT, WEAK or RELOC (work/decomp/b31s/cal.tsv),
 * copied from src/ms2131 (reg_modify.c, frame_rate_mode.c, vector_gap_routines.c,
 * reg_modify_bool.c, block_enable_bit0.c). */
#include <absacc.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"
#include "usb.h"

#define RX_BLOCK        0xF500  /* HDMI RX, 0xF500-0xF5FF */
#define RX_EQ_BLOCK     0xF5C0  /* RX_EQ_TAP is 0xF5C1 */

/* MEASURED B1:82C4, 16 B. MS2131 reg_modify.c:_regModify */
/* MS2131 0xE4B0. Read modify write of an XDATA register: clear mask, then or in value & mask. */
void regModify(unsigned int addr, unsigned char mask, unsigned char value)
{
    unsigned int xdata a;

    a = addr;
    XBYTE[a] = (XBYTE[addr] & ~mask) | (value & mask);
}

/* MEASURED B1:82E5, 6 B. MS2131 frame_rate_mode.c:_regSetBits */
/* ---- MS2131 0xF0B4. regSetBits, the helper ms213x.h declares, 51 call sites: value equals mask. */
void regSetBits(unsigned int addr, unsigned char mask)
{
    regModify(addr, mask, mask);
}

/* MEASURED B1:82D4, 4 B. MS2131 vector_gap_routines.c:_regClearBits */
/* MS2131 0x0006, 5 bytes. Clear the mask bits of an XDATA register: regModify with value 0. */
void regClearBits(unsigned int addr, unsigned char mask)
{
    regModify(addr, mask, 0);
}

/* MEASURED B1:8670, 28 B. MS2131 reg_modify_bool.c:_regModifyBool */
/* MS2131 0xE896. Set the mask bits when flag is nonzero, else clear them. */
void regModifyBool(unsigned int addr, unsigned char mask, unsigned char flag)
{
    if (flag)
        regSetBits(addr, mask);
    else
        regClearBits(addr, mask);
}

/* MEASURED B1:9ACB, 9 B. MS2131 block_enable_bit0.c:rx_f500_bit0_set */
/* MS2131 0xF069, video_restart (hdmi_input.c) and the cycle output_recycle_twice runs twice. */
void rx_f500_bit0_set(void) { regSetBits(RX_BLOCK, 0x01); }

/* MEASURED B1:C710, 9 B. MS2131 block_enable_bit0.c:rx_f5c0_bit0_set */
/* MS2131 0xF072, rx_eq_train and source_scan before they wait RX_READY_WAIT and read the bit
 * back (reg_f5c0_bit0) as the tap's verdict; the veneer stream_kick (0xF10B) jumps here. */
void rx_f5c0_bit0_set(void) { regSetBits(RX_EQ_BLOCK, 0x01); }
