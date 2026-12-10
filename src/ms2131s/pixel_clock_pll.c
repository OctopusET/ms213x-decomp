/* GUESS: the S object pixel_clock_pll.c, bank 1 (work/link/b31s/groups.txt). Members in
 * definition order (work/link/b31s/members.tsv). S's PLL redesign (work/analysis/97 s5, s12):
 * six instances of MS2131's fractional PLL at 0xD100 + 0x40 n replace MS2131's integer slots,
 * so of src/ms2131/pixel_clock_pll.c only pixel_pll_program and fracpll_band_set are here,
 * with fracpll_enable.c's and link_status_wait.c's functions, each taking the instance:
 *   inst 0 (0xD100): CPU clock (48 MHz on b31s/z6, then SFR 0xFC = 1)
 *   inst 1 (0xD140): USB / direct-MJPEG frame tick reference (150 MHz, usb_desc_stage)
 *   inst 2 (0xD180): input bring-up / window rearm (200 MHz, 0x4E20)
 *   inst 3 (0xD1C0): output raster pixel clock (160 MHz initial; frame_rate_apply 1x clock)
 *   inst 4 (0xD200): unused (reads 0)
 *   inst 5 (0xD240): 4:2:0 input fixed 31-byte preset (pll_fixed_program)
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */
/* MEASURED fracpll_enable misses under V9.60.7.0 (item 22/51 at B1:ADD5). */
#include <intrins.h>
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#ifdef MS2131S_ZNXC006
/* MEASURED D:0x2E, 1 B ?DT?PIXEL_CLOCK_PLL (after i2c_dly.c in link order). */
unsigned char data cpu_mhz;
#endif

/* MEASURED S addresses a register as 0xD100 + pll_slot + n in one sum, the low byte first:
 * MOV DPTR,#0x1EA5 / MOVX / ADD A,#n / .. / MOV DPTR,#0x1EA4 / MOVX / ADDC A,#0xD1 (B1:CF50,
 * block B1:AD09; ADD A,#0 at B1:ADB7). C51 builds that for the pointer cast and for a plain
 * int argument; XBYTE[] loads the high byte first (work/scratch/s15/P4/p1.c). */
#define PLL_SLOTS       0xD100
#define PLL_SLOT_STRIDE 0x40
#define PLL_REG(n)      (*(unsigned char volatile xdata *)(PLL_SLOTS + pll_slot + (n)))
#define PLL5_BASE       (PLL_SLOTS + 5 * PLL_SLOT_STRIDE)       /* 0xD240, instance 5 */
#define PLL5_REG(off)   XBYTE[PLL5_BASE + (off)]
#define PLL_FIXED_GATE  0x04            /* 0xF006 bit 2 */

/* Registers of an instance: MS2131's FRACPLL_ names less 0xD140 (ms213x_regs.h). */
#define PLL_CTL         0x00    /* [2:0] all set = off, [7:4] VCO band */
#define PLL_CTL1        0x01    /* bit 1 follows the enable, bit 6 cleared before programming */
#define PLL_CTL3        0x03
#define PLL_POSTDIV_SEL 0x05
#define PLL_FRAC_EN     0x07    /* bit 0 a fraction is programmed; bit 5 cleared after it */
#define PLL_NINT        0x08
#define PLL_FRAC        0x09    /* 20 bit fraction, low byte first */
#define PLL_CTL15       0x0F
#define PLL_CTL16       0x10
#define PLL_STATUS      0x16    /* [2:0] all set = ready */

#define PLL_OFF         0x07
#define PLL_BAND        0xF0
#define PLL_CTL1_B1     0x02
#define PLL_CTL1_HOLD   0x40
#define PLL_FRAC_EN_B5  0x20
#define PLL_READY       0x07
#define PLL_SETTLE      10      /* delay_units */
#define READY_POLLS     100

/* MEASURED 10 kHz units: 4 MHz (SUBB A,#90H / SUBB A,#01H at B1:AB82) to 600 MHz (R2:R3 =
 * 0xEA60 at B1:AB91, ?C?SLCMP), MS2131 340 MHz. */
#define PIXCLK_MIN      400
#define PIXCLK_MAX      60000L

#define PLL_REF         2400UL          /* 24 MHz, in units of 10 kHz */
#define PLL_VCO_MAX     250000UL        /* 2.5 GHz, same units */
#define FRAC_BITS       20
#define POST_DIVIDERS   8

/* MEASURED ?C_INITSEG record 102 (0 based), 0x1EA4..0x1EA5, a two byte segment of its own
 * (the image's records). MS2131's pll_slot is this module's one byte record; S stores
 * instance * 0x40 as a word (block B1:A60F: MUL AB, B to 0x1EA4, A to 0x1EA5). */
/* MEASURED not defined here: the image places this two byte segment, and mjpeg_encoder.c's
 * after it, ahead of spi_nor_flash.c's two byte frames (0x1EA4, 0x1EA6, then 0x1EA8 and
 * 0x1EAA), the tie order is the input order (work/analysis/91), and this object's slot 68
 * follows spi_nor_flash.c's 62 to 67. It is ram_1ea4.c's. */
extern unsigned int xdata pll_slot;

/* coarse goes to PLL_CTL[7:4], the VCO band; mid and fine to PLL_CTL3, unknown. */
struct pll_entry {
    unsigned long rate;
    unsigned char coarse;
    unsigned char mid;
    unsigned char fine;
};

/* MEASURED C:27FB, 21 B, MS2131's values. Only the first entry is reachable, see
 * fracpll_band_set. */
static struct pll_entry code pll_table[3] = {
    { 148000, 1, 0, 2 },
    { 222000, 2, 0, 2 },
    { 250000, 3, 0, 2 },
};

/* MEASURED C:2810, 16 B: the post divider ladder. */
static unsigned int code post_divider[POST_DIVIDERS] = { 2, 4, 8, 16, 32, 64, 128, 256 };

/* MEASURED S's CPU clock select is SFR 0xFC bit 0, MS2131's XDATA 0xFF13 bit 0
 * (work/analysis/97-the-s-parts-first-map.md:284, 342). */
sfr CPU_CLK_SFR = 0xFC;
#define CPU_CLK_FROM_PLL  0x01
#define PLL_INST_CPU      0         /* the PLL instance at D100 */

void pixel_pll_program(unsigned char inst, unsigned int clk);
void fracpll_band_set(unsigned long rate);
unsigned char pixclk_wait_ready(void);

/* Forward prototypes for b31s address-order definitions */
void cpu_clock_set(unsigned char mhz);
void fracpll_enable(unsigned char inst, bit on);
void pll_fixed_program(unsigned char inst);

/* MEASURED B1:AB7A, 399 B. MS2131 pixel_clock_pll.c:pixel_pll_program, edited: S takes the
 * instance (R7, X:1BDE) and selects it (B1:ABA2, block B1:A60F), the range ends at 600 MHz,
 * every register is the instance's, PLL_FRAC_EN bit 5 is cleared after the post divider
 * (regClearBits with R5 = 0x20 at B1:ACDA), and the wait for ready is the last call
 * (B1:AD05), which MS2131 leaves to the caller. */
/* ---- MS2131 0x7626. Program a fractional PLL for clk in 10 kHz units. Take the largest post
 * divider that keeps the VCO under PLL_VCO_MAX, then split the VCO over the 24 MHz reference:
 * the quotient to PLL_NINT, the remainder as a FRAC_BITS fraction low byte first. The PLL is
 * off while it is written.
 *
 * UNNATURAL: `& 0xffff` changes no value. It makes C51 load the low half through the two
 * INC DPTR path and keep MOV R7,A (S: the call of C:2F49 at B1:AC50; without the mask MISS
 * item 190/344).
 */
void pixel_pll_program(unsigned char inst, unsigned int clk)
{
    unsigned char i;
    unsigned char sel;
    unsigned long vco;
    unsigned char nint;
    unsigned long frac;
    unsigned int fraclo;

    if (clk < PIXCLK_MIN || clk > PIXCLK_MAX)
        return;
    pll_slot = inst * 0x40;

    for (i = 1; i <= POST_DIVIDERS; i++) {
        sel = POST_DIVIDERS - i;
        vco = (unsigned long)clk * post_divider[sel];
        if (vco < PLL_VCO_MAX)
            break;
    }

    nint = vco / PLL_REF;
    frac = ((vco % PLL_REF) << FRAC_BITS) / PLL_REF;

    regClearBits(PLL_SLOTS + pll_slot + PLL_CTL1, PLL_CTL1_HOLD);
    fracpll_enable(inst, 0);

    PLL_REG(PLL_NINT) = nint;
    fraclo = frac & 0xffff;
    PLL_REG(PLL_FRAC) = fraclo;
    PLL_REG(PLL_FRAC + 1) = fraclo >> 8;
    PLL_REG(PLL_FRAC + 2) = frac >> 16;
    regModifyBool(PLL_SLOTS + pll_slot + PLL_FRAC_EN, 0x01, frac != 0);

    fracpll_band_set(vco);

    PLL_REG(PLL_POSTDIV_SEL) = sel;
    regClearBits(PLL_SLOTS + pll_slot + PLL_FRAC_EN, PLL_FRAC_EN_B5);
    PLL_REG(PLL_CTL15) = 0;
    fracpll_enable(inst, 1);
    PLL_REG(PLL_CTL16) = 1;
    pixclk_wait_ready();
}

/* MEASURED B1:ADAE, 79 B. MS2131 fracpll_enable.c:fracpll_enable, edited: S takes the
 * instance (R7, kept at X:1BEC), addresses its registers through pll_slot and gates the
 * instance's own bit of 0xF00E, 1 << inst (the shift loop at B1:ADD5..ADDE; MS2131 bit 0). */
/* ---- MS2131 0xDBE8. Power the fractional PLL on or off, its CLK_GATE bit and PLL_CTL1 bit 1
 * with it; what those two bits do is unknown. */
void fracpll_enable(unsigned char inst, bit on)
{
    regModifyBool(PLL_SLOTS + pll_slot + PLL_CTL, PLL_OFF, !on);
    if (on)
        delay_units(PLL_SETTLE);
    regModifyBool(CLK_GATE, 1 << inst, on);
    regModifyBool(PLL_SLOTS + pll_slot + PLL_CTL1, PLL_CTL1_B1, on);
}

/* MEASURED B1:CDEF, 139 B. MS2131 pixel_clock_pll.c:fracpll_band_set, edited: the selected
 * instance's PLL_CTL and PLL_CTL3 (B1:CE39, B1:CE71). */
/* ---- MS2131 0xAB6B. The fractional PLL's VCO band for rate. The search bound is 1, not 3:
 * SUBB A,#01H (S: B1:CDFD) is a plain immediate, so only entry 0 is tested and any rate above
 * 148000 takes entry 1. The OR is written << 4 first because C51 evaluates the right operand
 * of | first and the image does the << 2 first. */
void fracpll_band_set(unsigned long rate)
{
    unsigned char i;

    for (i = 0; i < 1; i++) {
        if (rate <= pll_table[i].rate)
            break;
    }
    regModify(PLL_SLOTS + pll_slot + PLL_CTL, PLL_BAND, pll_table[i].coarse << 4);
    PLL_REG(PLL_CTL3) = (pll_table[i].fine << 4) | (pll_table[i].mid << 2);
}

/* MEASURED B1:CE82, 170 B, S only; one caller, capture_release (B1:C1DF) with instance 5
 * when prev_info.color_space == HDMI_YUV420. Sets 0xF006 bit 2, selects the instance and
 * writes a fixed 31-byte preset: offsets +0x00..+0x09 through pll_slot, then +0x0A..+0x1E
 * directly to instance 5's own 0xD24A..0xD25E (work/analysis/97-the-s-parts-first-map.md
 * lines 363 and 593-598; frequency/band formula not established). */
/* GUESS the name; what the 31-byte preset configures in silicon is unknown. */
void pll_fixed_program(unsigned char inst)
{
    XBYTE[0xF006] |= PLL_FIXED_GATE;
    pll_slot = inst * PLL_SLOT_STRIDE;
    /* Instance +0x00..+0x09 via pll_slot (band=1, ctl1=0x56, postdiv=1, frac_en=0, nint=0x40) */
    PLL_REG(0x00) = 0x10;
    PLL_REG(0x01) = 0x56;
    PLL_REG(0x02) = 0xD0;
    PLL_REG(0x03) = 0x20;
    PLL_REG(0x04) = 0x10;
    PLL_REG(0x05) = 0x01;
    PLL_REG(0x06) = 0x31;
    PLL_REG(0x07) = 0x00;
    PLL_REG(0x08) = 0x40;
    PLL_REG(0x09) = 0x00;
    /* Instance 5 (0xD240) +0x0A..+0x1E fixed literal tail */
    PLL5_REG(0x0A) = 0x00;
    PLL5_REG(0x0B) = 0x0E;
    PLL5_REG(0x0C) = 0x00;
    PLL5_REG(0x0D) = 0xFF;
    PLL5_REG(0x0E) = 0x03;
    PLL5_REG(0x0F) = 0x00;
    PLL5_REG(0x10) = 0x00;
    PLL5_REG(0x11) = 0x21;
    PLL5_REG(0x12) = 0x00;
    PLL5_REG(0x13) = 0x02;
    PLL5_REG(0x14) = 0x00;
    PLL5_REG(0x15) = 0x04;
    PLL5_REG(0x16) = 0x07;
    PLL5_REG(0x17) = 0x00;
    PLL5_REG(0x18) = 0x00;
    PLL5_REG(0x19) = 0x00;
    PLL5_REG(0x1A) = 0x00;
    PLL5_REG(0x1B) = 0x08;
    PLL5_REG(0x1C) = 0x01;
    PLL5_REG(0x1D) = 0x11;
    PLL5_REG(0x1E) = 0x00;
}

/* MEASURED B1:CF4B, 54 B. MS2131 link_status_wait.c:pixclk_wait_ready, edited: the selected
 * instance's PLL_STATUS (ADD A,#16H at B1:CF54); retries X:1BEC, the sample X:1BED, read
 * back from there for the one return (B1:CF7B). MS2131's second object at the sample's frame
 * address is not needed: this object is LARGE and V9.52, and the break in an if with the
 * delay in the else arm builds the image's CJNE A,#07H / SJMP (B1:CF65; `if (..) break;`
 * with the delay falling through builds XRL A,#07H, MISS item 17/33), as MS2131's
 * pll_wait_lock. */
/* ---- MS2131 0xE012. After pixel_pll_program, polls PLL_STATUS[2:0] until all three bits are
 * set, at most READY_POLLS times ten delay units apart, and returns the last sample. Callers
 * ignore the result. */
unsigned char pixclk_wait_ready(void)
{
    unsigned char retries;
    unsigned char poll_val;

    retries = 0;
    do {
        poll_val = PLL_REG(PLL_STATUS) & PLL_READY;
        if (poll_val == PLL_READY) {
            break;
        } else {
            delay_units(PLL_SETTLE);
        }
        retries++;
    } while (retries < READY_POLLS);
    return poll_val;
}

/* MEASURED B1:D68A, 30 B. MS2131 cpu_clock.c:_cpu_clock_set, edited: one call programs the
 * CPU PLL (MS2131: power on, set, wait for lock), the clock select is SFR 0xFC (MOV 0FCH,#01H
 * at B1:D6A0), and S does not restart the timers here (RET at B1:D6A7). */
/* MEASURED cpu_mhz is DATA 0x43 in S (MOV 43H,R7 at B1:D68A; work/link/b31s/00-place.tsv binds
 * d:cpu_mhz=0043 in five rows); ms213x.h is MS2131's copy and its address comments MS2131's. */
/* ---- MS2131 0xDA02. The CPU clock is the crystal unless asked otherwise: then the PLL is
 * programmed in 10 kHz units and the CPU switched over to it; four NOPs let the switch
 * settle. */
void cpu_clock_set(unsigned char mhz)
{
    cpu_mhz = mhz;
    if (cpu_mhz != XTAL_MHZ) {
        pixel_pll_program(PLL_INST_CPU, (unsigned int)cpu_mhz * 100u);   /* 10 kHz units */
        CPU_CLK_SFR = CPU_CLK_FROM_PLL;
        _nop_();
        _nop_();
        _nop_();
        _nop_();
    }
}

/* REMOVED BY THE LINKER: MS2131 pixel_clock_pll.c routines (pll_slot_select adapted for S,
 * pll_gate / pll_power_off / pll_wait_lock verbatim; 0 bytes added to ?CO?PIXEL_CLOCK_PLL,
 * 0 new XDATA/DATA globals; uses ram_1ea4.c pll_slot). */
#define SLOT_PWR1       0xF026
#define SLOT_PWR2       0xF027
#define SLOT_HOLD       0xF028
#define PLL_LOCK        0x0B
#define PLL_RUN         0x01
#define PLL_POWER       0x10
#define PLL_LOCKED      0x01
#define PLL_LOCK_POLLS  100

/* GUESS adapted for S: pll_slot stores slot * 0x40 in ram_1ea4.c (MS2131 uses slot << 4). */
void pll_slot_select(unsigned char slot)
{
    pll_slot = slot * 0x40;
}

/* REMOVED BY THE LINKER: copied from src/ms2131/pixel_clock_pll.c:pll_gate. */
void pll_gate(unsigned char slot, bit on)
{
    unsigned char mask;

    regModifyBool(PLL_SLOTS + pll_slot, PLL_RUN, on);
    if (on)
        delay_units(PLL_SETTLE);
    switch (slot) {
    case 0: mask = 8; break;
    case 1: mask = 4; break;
    case 2: mask = 2; break;
    case 8: mask = 1; break;
    }
    regModifyBool(CLK_GATE, mask, on);
}

/* REMOVED BY THE LINKER: copied from src/ms2131/pixel_clock_pll.c:pll_power_off. */
void pll_power_off(unsigned char slot)
{
    unsigned char lanes;

    switch (slot) {
    case 0: lanes = 4; break;
    case 1: lanes = 1; break;
    case 2: lanes = 2; break;
    case 8: lanes = 0x10; break;
    }
    regSetBits(SLOT_HOLD, lanes);
    regClearBits(SLOT_PWR1, lanes);
    regClearBits(SLOT_PWR2, lanes);
    pll_slot_select(slot);
    regClearBits(PLL_SLOTS + pll_slot, PLL_POWER);
}

/* REMOVED BY THE LINKER: copied from src/ms2131/pixel_clock_pll.c:pll_wait_lock. */
bit pll_wait_lock(unsigned char slot)
{
    bit ok;
    unsigned char retries;

    pll_slot_select(slot);
    retries = 0;
    do {
        ok = *(unsigned char xdata *)(PLL_SLOTS + PLL_LOCK + pll_slot) & PLL_LOCKED;
        if (ok) {
            break;
        } else {
            delay_units(PLL_SETTLE);
        }
        retries++;
    } while (retries < PLL_LOCK_POLLS);
    return ok;
}
