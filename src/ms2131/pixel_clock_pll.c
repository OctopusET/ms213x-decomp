/* MS2131 firmware, matching reconstruction: the PLL register slots and the pixel clock.
 *
 * THE VENDOR'S MODULE M_A4C6 (round 108 partition, work/analysis/88). The clock generator is an
 * array of sixteen byte PLL register slots at PLL_SLOTS (0xD100). pll_slot_select stores
 * slot << 4 at 0x1174 and every later access adds that to PLL_SLOTS. Slot 4, 0xD140, is the
 * fractional N pixel PLL, which pixel_pll_program and fracpll_band_set program directly. The
 * MS7210 SDK has no counterpart; src/firmware/src/clocks.c is this project's clean rewrite.
 *
 *   0xF084  pll_slot_select       9 bytes
 *   0xC312  pll_gate             91 bytes  slot enable bit, then the slot's gate bit in 0xF00E
 *   0xA8CC  _pll_power_on       137 bytes  slot bit through SLOT_HOLD, SLOT_PWR1, SLOT_PWR2
 *   0xC52B  pll_power_off        88 bytes  the same slot bit taken back down
 *   0x574B  _pll_set_freq       443 bytes  integer PLL: post divider, pre-divider, multiplier
 *   0xA1B8  clk_profile_apply   157 bytes  the three profile fields for the VCO rate
 *   0x7626  pixel_pll_program   291 bytes  the fractional PLL, slot 4
 *   0xAB6B  fracpll_band_set    132 bytes  slot 4 VCO band
 *   0xDC83  pll_wait_lock        51 bytes  select a slot and poll its lock bit
 *
 * and the common block segment C51 lifts out of them, 155 bytes, the WHOLE body at 0xA4C6 and
 * every entry at its offset, deficit 0 (tools/c51unitfit):
 *
 *   0xA4C6 0xA4CD  PLL_REF into R0..R3, then vco into R4..R7
 *   0xA4D0 0xA4D5  a long at DPTR into R4..R7; entered one INC in, its low half into R6:R7
 *   0xA4DC 0xA4DF  a long at DPTR into R0..R3
 *   0xA4EB 0xA4EF  ref_table[i].ref, high byte in A and DPTR left on the entry
 *   0xA4FF 0xA504  pll_slot_select(slot) from XDATA, then PLL_SLOTS + pll_slot into R6:R7
 *   0xA510 0xA512  regSetBits/regClearBits arguments 0xF0xx and _pll_power_on's lanes
 *   0xA51A 0xA51D  the low half of a long at DPTR into R6 and A
 *   0xA524 0xA53F  store R7 at PLL_SLOTS + an int index, 0xA53F clearing its high byte R4 first
 *   0xA52F         a code table byte << 4
 *   0xA537         the same arguments with pll_power_off's lanes
 *   0xA54C         PLL_SLOTS + pll_slot + PLL_POSTDIV into R6:R7
 *   0xA558         ?C?LIMUL, then store the long
 *
 * The 12 bytes at 0xA4DF are byte for byte the runtime library's ?C?LLDXDATA0 at 0x147F
 * (work/decomp/ms2131_v2/00-library.tsv), which has no manifest row.
 *
 * Every entry is called in the image. There is no stand-in and no function removed by the
 * linker. The four code tables at 0xF5A3..0xF625 are this module's constant segment: they sit
 * back to back in definition order and hold the values written below.
 *
 * 0xDC83 is here by its data (work/analysis/91): it reads pll_slot, this module's one byte XDATA
 * segment, which no other module touches, and its first act is pll_slot_select.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2 C51VER(956), no REGFILE, for every row.
 * MEASURED:
 *   OMF2        load bearing for 0x7626 only. Without it `frac != 0` at 0x771B compiles to
 *               JZ / MOV R3,#1 / SJMP / MOV R3,#0 and the row is 293 bytes; with it C51 writes
 *               the image's MOV R3,#0 / JZ / MOV R3,#1 (work/analysis/65).
 *   no REGFILE  the masks of blocks/a4c6.reg (git history) let C51 keep the slot argument of
 *               0xA8CC and 0xC52B in a register across the helper calls. The image spills it
 *               to XDATA, and with the masks the segment is 145 bytes.
 *   9,SPEED     8 cuts no block at all, (9,SIZE) a 149 byte segment; 10 and 11 build the same
 *               bytes as 9.
 *   LARGE       locals and parameters live in XDATA, 0x1AA6..0x1AC7 in the image. SMALL cuts
 *               115 bytes, COMPACT 143.
 *   956         load bearing for 0xDC83 only: V9.60.7.0 folds its JNB / SJMP at 0xDC9D into one
 *               JB and builds 49 bytes. Every other row builds the same under both. V9.59 and
 *               V9.60a miss 0x574B, 0x7626, 0xA1B8, 0xAB6B.
 *
 * NOT OBJECTADVANCED. 0x7626 was recorded CODE LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED PACK(6).
 * Under OBJECTADVANCED C51 cuts no Com function, yet 0x7626 calls five entries of the segment
 * above, which is this file's plain Com function byte for byte. So 0x7626 was compiled in this
 * module's plain compile, which is also why it sits in its size sorted slot. The template
 * credited to OBJECTADVANCED comes from OMF2, which OBJECTADVANCED implies.
 * MEASURED: on this file under OBJECTADVANCED, no L? label appears in the listing and every
 * run stays inline for LX51 to pack.
 * work/analysis/88 has 0x7626 missing under OMF2.
 * MEASURED: OMF2 alone matches 0x7626; OMF2 with PACK(6) left on the line does not compile.
 *
 * ORDER. pll_slot_select is defined above its callers. C51 pulls the LCALL into the 0xA4FF
 * block only when it has compiled the callee; defined below _pll_power_on or pll_power_off,
 * both come out 5 bytes longer. The other seven build the same in any order (six random
 * orders), and 0xDC83 builds the same right after pll_slot_select or last.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY. Three places, marked at their sites:
 *   _pll_set_freq and clk_profile_apply store to the slot registers through an int index whose
 *       assignment is embedded in the first store. Either one written as pll_slot + n array
 *       stores changes both functions and the 0xA524/0xA53F blocks: 446 and 173 bytes for
 *       _pll_set_freq's, 456 and 172 for clk_profile_apply's, against 443 and 157.
 *   pixel_pll_program masks fraclo = frac & 0xffff. Without the mask the low half is not loaded
 *       through 0xA4D5, the row is 289 bytes and fourteen entries move.
 *
 * NAMES. _pll_set_freq and _pll_power_on keep their leading underscore, because those are the
 * names the callers outside this module declare and the oracle proves a call by its name.
 */
#include <absacc.h>
#include "ms213x_regs.h"
#include "ms213x.h"
#include "video.h"

/* Registers of a slot, offsets from PLL_SLOTS + (slot << 4). */
#define PLL_CTL      0x00    /* bit 0 run (pll_gate), bit 4 power (_pll_power_on) */
#define PLL_PREDIV   0x01    /* reference pre-divider - 1 */
#define PLL_FB_LSB   0x02    /* bit 0 of multiplier - 1 */
#define PLL_FB_HI    0x03    /* (multiplier - 1) >> 1 */
#define PLL_POSTDIV  0x04    /* [2:0] post divider - 1, [7:4] profile band */
#define PLL_SEED7    0x07    /* written 0x2C at power on; meaning unknown */
#define PLL_SEED8    0x08    /* written 0x90 at power on; meaning unknown */
#define PLL_PROF9    0x09    /* profile .prof9; meaning unknown */
#define PLL_PROF10   0x0A    /* profile (hi << 4) | lo */
#define PLL_LOCK     0x0B    /* bit 0 locked */

#define PLL_RUN      0x01
#define PLL_POWER    0x10
#define PLL_DIV_N    0x07    /* PLL_POSTDIV[2:0] */
#define PLL_BAND     0xF0    /* PLL_POSTDIV[7:4] */
#define PLL_LOCKED   0x01
#define FRACPLL_BAND 0xF0    /* FRACPLL_CTL[7:4] */

#define PLL_SETTLE      10      /* delay_units */
#define PLL_LOCK_POLLS  100

/* _pll_set_freq's range, 10 kHz units: 20 to 300 MHz. */
#define PLL_RATE_MIN    2000
#define PLL_RATE_MAX    30000
#define PLL_DIV_MAX     8

/* pixel_pll_program's range, 10 kHz units: 4 to 340 MHz. 34000L makes the upper guard the
 * signed long compare the image makes (?C?SLCMP at 0x1087). */
#define PIXCLK_MIN      400
#define PIXCLK_MAX      34000L

#define PLL_REF         2400UL          /* 24 MHz, in units of 10 kHz */
#define PLL_VCO_MAX     250000UL        /* 2.5 GHz, same units */
#define FRAC_BITS       20
#define POST_DIVIDERS   8
#define REFS            2
#define PROFILES        11

#define FRACPLL_CTL1_HOLD  0x40         /* FRACPLL_CTL1 bit 6, cleared before reprogramming */

/* slot << 4, the offset of the selected slot's registers from PLL_SLOTS. 0xDC83 reads it too.
 * ?C_INITSEG holds its own record for it, one byte, 0: this module's XDATA segment, 0x1174,
 * which no other module names (work/analysis/91). */
static unsigned char xdata pll_slot = 0;

/* prediv divides the 24 MHz reference down to ref, 10 kHz units. */
struct ref_entry {
    unsigned char prediv;
    unsigned int ref;
};

/* What lo, band, prof9 and hi set in the slot is unknown. */
struct profile_entry {
    unsigned long rate;
    unsigned char lo;
    unsigned char band;
    unsigned char prof9;
    unsigned char hi;
};

/* coarse goes to FRACPLL_CTL[7:4], the VCO band; mid and fine to FRACPLL_CTL3, unknown. */
struct pll_entry {
    unsigned long rate;
    unsigned char coarse;
    unsigned char mid;
    unsigned char fine;
};

/* 0xF5A3, the two references: 24 MHz / 3 and / 4. */
static struct ref_entry code ref_table[REFS] = {
    { 3, 800 }, { 4, 600 },
};

/* 0xF5A9, searched by upper bound on the VCO rate. */
static struct profile_entry code profile_table[PROFILES] = {
    {  11000, 0, 0x0B, 0x20, 2 },
    {  15000, 0, 0x0D, 0x10, 0 },
    {  20000, 0, 0x0D, 0x04, 0 },
    {  25000, 1, 0x0D, 0x10, 0 },
    {  30000, 1, 0x0D, 0x08, 0 },
    {  40000, 2, 0x0C, 0x10, 0 },
    {  50000, 2, 0x0E, 0x08, 0 },
    {  60000, 3, 0x0F, 0x10, 0 },
    {  70000, 3, 0x0F, 0x08, 0 },
    {  90000, 4, 0x0F, 0x10, 0 },
    { 100000, 5, 0x0F, 0x10, 0 },
};

/* 0xF601. Only the first entry is reachable, see fracpll_band_set. */
static struct pll_entry code pll_table[3] = {
    { 148000, 1, 0, 2 },
    { 222000, 2, 0, 2 },
    { 250000, 3, 0, 2 },
};

/* 0xF616, the post divider ladder. */
static unsigned int code post_divider[POST_DIVIDERS] = { 2, 4, 8, 16, 32, 64, 128, 256 };

void clk_profile_apply(unsigned long rate);
void fracpll_band_set(unsigned long rate);

/* 0xF084. Address slot's registers from here on. */
void pll_slot_select(unsigned char slot)
{
    pll_slot = slot << 4;
}

/* 0xC312. Run or stop the selected slot: PLL_CTL run bit, a settle when starting, then the
 * slot's CLK_GATE bit. The switch has no default: any other slot uses whatever its XDATA byte
 * held, as the image does. */
void pll_gate(unsigned char slot, bit on)
{
    unsigned char mask;

    regModifyBool(PLL_SLOTS + pll_slot, PLL_RUN, on);   /* PLL_CTL[0]: slot run */
    if (on)
        delay_units(PLL_SETTLE);
    switch (slot) {             /* CLK_GATE (0xF00E) one-hot slot bit, work/analysis/86 */
    case 0: mask = 8; break;    /* slot 0: CPU PLL */
    case 1: mask = 4; break;    /* slot 1: 250 MHz USB/sys PLL */
    case 2: mask = 2; break;    /* slot 2: 180 MHz video PLL */
    case 8: mask = 1; break;    /* slot 8 (also toggled by fracpll_enable) */
    }
    regModifyBool(CLK_GATE, mask, on);
}

/* 0xA8CC. Power a slot up: its bit set in SLOT_HOLD, SLOT_PWR1 and SLOT_PWR2 with a settle
 * after the first two, the hold released, then PLL_CTL's power bit and the two seeds. */
void _pll_power_on(unsigned char slot)
{
    unsigned char lanes;
    unsigned int base;

    switch (slot) {             /* one-hot bit in SLOT_HOLD/PWR1/PWR2 (0xF028/F026/F027) */
    case 0: lanes = 4; break;
    case 1: lanes = 1; break;
    case 2: lanes = 2; break;
    case 8: lanes = 0x10; break;
    }
    regSetBits(SLOT_HOLD, lanes);
    delay_units(PLL_SETTLE);
    regSetBits(SLOT_PWR1, lanes);
    delay_units(PLL_SETTLE);
    regSetBits(SLOT_PWR2, lanes);
    regClearBits(SLOT_HOLD, lanes);
    pll_slot_select(slot);
    regSetBits(PLL_SLOTS + pll_slot, PLL_POWER);        /* PLL_CTL[4]: analog power */
    base = pll_slot;
    *(unsigned char xdata *)(PLL_SLOTS + PLL_SEED7 + base) = 0x2C;  /* fixed init seed */
    *(unsigned char xdata *)(PLL_SLOTS + PLL_SEED8 + base) = 0x90;  /* fixed init seed */
}

/* 0xC52B. Power a slot down, _pll_power_on taken back: hold set, SLOT_PWR1 and SLOT_PWR2
 * cleared, PLL_CTL's power bit cleared. The hold stays set. */
void pll_power_off(unsigned char slot)
{
    unsigned char lanes;

    switch (slot) {             /* one-hot bit in SLOT_HOLD/PWR1/PWR2 (0xF028/F026/F027) */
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

/* 0x574B. Program a slot for clk, 10 kHz units, with its gate off. The first search takes the
 * largest post divider n from 8 down whose VCO clk * n stays under 300 MHz for n 7 and 8,
 * under 1 GHz below that. The second tries both references and keeps the one with the smaller
 * rounding error; the multiplier is forced even, which is what the / 2 then * 2 says.
 *
 * UNNATURAL: the three stores. bkc is a second copy of the slot offset and bk an int index
 * assigned inside the first store. It is what the image computes: the offset parked in R6 and
 * R5 at 0x58C6, the high byte in R4, cleared once by 0xA53F and inherited by both 0xA524
 * calls, and the stored value in R7 at every site, so both blocks end with the store.
 */
void _pll_set_freq(unsigned char slot, unsigned int clk)
{
    unsigned char i, n, sel, mul, mult;
    unsigned long best_vco, target_vco, vco;
    unsigned int err, best, bk;
    unsigned char bkc;

    best = 0xFFFF;              /* no candidate yet */
    if (clk < PLL_RATE_MIN || clk > PLL_RATE_MAX)
        return;

    /* Pick largest post-divider n in 8..1 keeping VCO = clk * n within band ceiling */
    for (i = 0; i < PLL_DIV_MAX; i++) {
        n = PLL_DIV_MAX - i;
        target_vco = (unsigned long)clk * n;
        if (n > 6) {            /* n = 7, 8: ceiling 300 MHz */
            if (target_vco < 30000UL)   /* 300 MHz (10 kHz units) */
                break;
        } else {                /* n = 1..6: ceiling 1 GHz */
            if (target_vco < 100000UL)  /* 1 GHz (10 kHz units) */
                break;
        }
    }
    n--;                        /* register stores post_div - 1 in PLL_POSTDIV[2:0] */

    /* Try 24 MHz / 3 (8 MHz) and 24 MHz / 4 (6 MHz); pick closest even feedback multiplier */
    for (i = 0; i < REFS; i++) {
        mult = target_vco / ref_table[i].ref / 2;
        mult *= 2;              /* even feedback multiplier */
        vco = (unsigned long)mult * ref_table[i].ref;
        err = (unsigned int)target_vco - (unsigned int)vco;
        if (ref_table[i].ref < err) {
            mult += 2;          /* round up to next even multiplier */
            vco = (unsigned long)mult * ref_table[i].ref;
            err = (unsigned int)vco - (unsigned int)target_vco;
        }
        if (err < best) {
            best = err;
            sel = ref_table[i].prediv - 1;      /* PLL_PREDIV = prediv - 1 */
            mul = mult - 1;                     /* feedback field = mult - 1 */
            best_vco = vco;
        }
    }

    pll_slot_select(slot);
    pll_gate(slot, 0);

    /* Split feedback multiplier (mult - 1) across PLL_FB_LSB[0] and PLL_FB_HI[7:0] */
    *(unsigned char volatile xdata *)(PLL_SLOTS + PLL_PREDIV + (bk = (bkc = pll_slot))) = sel;
    *(unsigned char volatile xdata *)(PLL_SLOTS + PLL_FB_LSB + bk) = mul & 1;
    *(unsigned char volatile xdata *)(PLL_SLOTS + PLL_FB_HI + bkc) = mul >> 1;
    clk_profile_apply(best_vco);
    regModify(PLL_SLOTS + pll_slot + PLL_POSTDIV, PLL_DIV_N, n);

    pll_gate(slot, 1);
}

/* 0xA1B8. The three profile fields for the VCO rate, from the first profile whose bound it
 * does not exceed (110 MHz..1 GHz in 10 kHz units). UNNATURAL: the slot stores, for the
 * reason given at _pll_set_freq; this is the second caller of 0xA53F and 0xA524. */
void clk_profile_apply(unsigned long rate)
{
    unsigned char i;
    unsigned int bk;

    for (i = 0; i < PROFILES; i++) {
        if (rate <= profile_table[i].rate)
            break;
    }
    regModify(PLL_SLOTS + pll_slot + PLL_POSTDIV, PLL_BAND, profile_table[i].band << 4);
    *(unsigned char volatile xdata *)(PLL_SLOTS + PLL_PROF9 + (bk = pll_slot)) =
        profile_table[i].prof9;
    *(unsigned char volatile xdata *)(PLL_SLOTS + PLL_PROF10 + bk) =
        (profile_table[i].hi << 4) | profile_table[i].lo;
}

/* 0x7626. Program the fractional PLL, slot 4 (0xD140..0xD150), for the pixel clock clk in
 * 10 kHz units (4..340 MHz). Take the largest power-of-two post divider 2^(sel+1) keeping
 * VCO < 2.5 GHz, then split VCO / 24 MHz into integer FRACPLL_NINT (0xD148) and 20-bit LE
 * fraction FRACPLL_FRAC (0xD149..0xD14B). The PLL is powered down while programmed
 * (work/analysis/86-the-register-map-reread.md).
 *
 * UNNATURAL: `& 0xffff` changes no value. It makes C51 load the low half through the two
 * INC DPTR path and keep MOV R7,A, the body of 0xA4D5, which the image calls here.
 */
void pixel_pll_program(unsigned int clk)
{
    unsigned char i;
    unsigned char sel;
    unsigned long vco;
    unsigned char nint;
    unsigned long frac;
    unsigned int fraclo;

    if (clk < PIXCLK_MIN || clk > PIXCLK_MAX)
        return;

    /* Pick largest post_divider[sel] = 2^(sel+1) in 256..2 keeping VCO < 2.5 GHz */
    for (i = 1; i <= POST_DIVIDERS; i++) {
        sel = POST_DIVIDERS - i;
        vco = (unsigned long)clk * post_divider[sel];
        if (vco < PLL_VCO_MAX)
            break;
    }

    /* Integer + 20-bit fractional multiplier against 24 MHz reference (2400 * 10 kHz) */
    nint = vco / PLL_REF;
    frac = ((vco % PLL_REF) << FRAC_BITS) / PLL_REF;

    regClearBits(FRACPLL_CTL1, FRACPLL_CTL1_HOLD);      /* 0xD141[6] = 0 before update */
    fracpll_enable(0);

    XBYTE[FRACPLL_NINT] = nint;                         /* 0xD148: floor(VCO / 24 MHz) */
    fraclo = frac & 0xffff;
    XBYTE[FRACPLL_FRAC] = fraclo;                       /* 0xD149..0xD14B: 20-bit LE frac */
    XBYTE[FRACPLL_FRAC + 1] = fraclo >> 8;
    XBYTE[FRACPLL_FRAC + 2] = frac >> 16;
    regModifyBool(FRACPLL_FRAC_EN, 0x01, frac != 0);    /* 0xD147[0]: fractional mode on */

    fracpll_band_set(vco);

    XBYTE[FRACPLL_POSTDIV_SEL] = sel;                   /* 0xD145: fout = VCO / 2^(sel+1) */
    XBYTE[FRACPLL_CTL15] = 0;                           /* 0xD14F: meaning unknown */
    fracpll_enable(1);
    XBYTE[FRACPLL_CTL16] = 1;                           /* 0xD150: unproven load strobe */
}

/* 0xAB6B. The fractional PLL's VCO band for rate. The search bound is 1, not 3: SUBB A,#01H
 * at 0xAB7C is a plain immediate, so only entry 0 (1.48 GHz) is tested and any rate above
 * 148000 takes entry 1 (coarse=2, CTL3=0x20). The OR is written << 4 first because C51
 * evaluates the right operand of | first and the image does the << 2 first. */
void fracpll_band_set(unsigned long rate)
{
    unsigned char i;

    for (i = 0; i < 1; i++) {
        if (rate <= pll_table[i].rate)
            break;
    }
    regModify(FRACPLL_CTL, FRACPLL_BAND, pll_table[i].coarse << 4);  /* 0xD140[7:4]: 1 or 2 */
    XBYTE[FRACPLL_CTL3] = (pll_table[i].fine << 4) | (pll_table[i].mid << 2);  /* 0x20 */
}

/* 0xDC83. Select the slot and poll its PLL_LOCK bit up to PLL_LOCK_POLLS times, a settle
 * apart; the last read is the result. The retry count is a local, in XDATA at 0x1AB0 under
 * LARGE.
 *
 * WRITTEN UNNATURALLY: the break sits in an if with an else arm holding the delay. The image
 * has JNB ok,$+5 / SJMP out at 0xDC9D, which V9.56 emits for this shape only; `if (ok)
 * break;` with the delay falling through gives JB ok,out under every build.
 *
 * ok is a bit local: 0x20.1 lies in the bit overlay group (work/analysis/91). An extern bit
 * builds the same 51 bytes with the same mask (work/scratch/r114/GROW/review/w/ma4c6bit).
 */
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
