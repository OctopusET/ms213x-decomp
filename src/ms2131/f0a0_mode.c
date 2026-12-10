/* MS2131 firmware, matching reconstruction: the audio mixer routes, MIX1 to MIX3 at 0xF0A0.
 *
 * ONE VENDOR MODULE (round 108 partition, M_EEAB, work/analysis/88). Two functions and the
 * common block segment C51 lifts out of them:
 *
 *   0xB6DA  mix3_mode_apply   111 bytes
 *   0xEBCE  audio_mix_preset   23 bytes
 *   0xEEAB  Com, 15 bytes, entries 0xEEAB (Com0010) and 0xEEB3 (L?0019)
 *
 * Compiled together the two functions produce the image's whole Com segment, both entries at
 * their offsets, deficit 0, no stand-in. The segment is why they are one module: 0xEEB3 is
 * called from 0xB735 and 0xB741 inside mix3_mode_apply and from 0xEBCE, and C51 never shares a
 * common block between modules. Every caller consumes what the block leaves behind, A at
 * 0xB735 and 0xB741, DPTR at 0xEBCE and after all four 0xEEAB calls, which no C function can
 * promise, so neither entry is a function of its own.
 *
 * WHAT THE HARDWARE IS. The audio mixers MIX1 and MIX2 (work/analysis/92 section 2): the S
 * parts carry the same seven cases byte for byte on D284-D287. Each mixer is a mode byte, pass
 * one input or sum both, and a select byte for the input passed. Read against the mix3_mode
 * table, MIX1 takes I2S1 in (A) and I2S2 in (B), MIX2 takes MIX1 (A) and HDMI RX (B).
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(9,SPEED), no REGFILE, the module calls nothing outside
 * itself. OPTIMIZE(9) is load bearing: it is the level at which C51 extracts common blocks,
 * and at 8 both functions overrun, 133 and 26 bytes. SPEED is load bearing: at SIZE
 * mix3_mode_apply is 97 bytes. The memory model is not: SMALL, COMPACT and LARGE give the same
 * bytes, and SMALL is kept from the rows' history.
 *
 * WRITTEN UNNATURALLY, AND WHY. Case 4 precedes case 3 in mix3_mode_apply. C51 emits case bodies
 * in source order, and the jump table entry for 4 points at the body laid out between case 2
 * and case 3, so the order is the row.
 */
#include <absacc.h>
#include "ms213x_regs.h"

#define MIX_PASS   8       /* mode byte: pass the selected input */
#define MIX_SUM    9       /* mode byte: sum both inputs */
#define MIX_IN_A   0x00    /* select byte */
#define MIX_IN_B   0xFF

#define MIX1_MODE  XBYTE[AUD_MIX1]
#define MIX1_SEL   XBYTE[AUD_MIX1 + 1]
#define MIX2_MODE  XBYTE[AUD_MIX2]
#define MIX2_SEL   XBYTE[AUD_MIX2 + 1]
#define MIX3_MODE  XBYTE[AUD_MIX3]
#define MIX3_SEL   XBYTE[AUD_MIX3 + 1]

/* 0xB6DA. Route the MIX3 sources: mix3_mode in bits 6:4 of v, a mask of HDMI RX 1, I2S1 in 2
 * and I2S2 in 4 (audio_route_set passes mode << 4). A mixer a case leaves alone keeps its
 * value; mode 0 writes nothing. */
void mix3_mode_apply(unsigned char v)
{
    unsigned char m = (v >> 4) & 7;

    switch (m) {
    case 1: MIX2_MODE = MIX_PASS; MIX2_SEL = MIX_IN_B; break;
    case 2: MIX1_MODE = MIX_PASS; MIX1_SEL = MIX_IN_A; MIX2_MODE = MIX_PASS; MIX2_SEL = MIX_IN_A; break;
    case 4: MIX1_MODE = MIX_PASS; MIX1_SEL = MIX_IN_B; MIX2_MODE = MIX_PASS; MIX2_SEL = MIX_IN_A; break;
    case 3: MIX1_MODE = MIX_PASS; MIX1_SEL = MIX_IN_A; MIX2_MODE = MIX_SUM; break;
    case 5: MIX1_MODE = MIX_PASS; MIX1_SEL = MIX_IN_B; MIX2_MODE = MIX_SUM; break;
    case 6: MIX1_MODE = MIX_SUM; MIX2_MODE = MIX_PASS; MIX2_SEL = MIX_IN_A; break;
    case 7: MIX1_MODE = MIX_SUM; MIX2_MODE = MIX_SUM; break;
    }
}

/* 0xEBCE. The mixers' state for audio_init: MIX2 passes HDMI RX, MIX3 passes its input A.
 * Opens with LCALL 0xEEB3, then reaches MIX1_SEL by incrementing the DPTR the block leaves. */
void audio_mix_preset(void)
{
    MIX1_MODE = MIX_SUM;
    MIX1_SEL = 0x80;        /* unknown: neither select value */
    MIX2_MODE = MIX_PASS;
    MIX2_SEL = MIX_IN_B;
    MIX3_MODE = MIX_PASS;
    MIX3_SEL = MIX_IN_A;
}
