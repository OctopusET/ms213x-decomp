/* MS2131 firmware, matching reconstruction: the audio serial port at 0xD090-0xD0AC.
 *
 * THE VENDOR'S MODULE M_ED4E (round 108 partition, work/analysis/88). Two functions and the
 * common block segment C51 lifts out of them:
 *
 *   0xB9D1  audio_rate_lookup        106 bytes
 *   0x7863  audio_serial_port_apply  279 bytes, 0x7863 to 0x7979, with its lifted block
 *                                    0x7966 at the tail of its own segment
 *   0xED4E  Com, 20 bytes, entries 0xED4E 0xED51 0xED59 0xED5A
 *
 * Compiled together the two functions produce the image's whole 20 byte Com segment, every
 * entry at its own offset, with NO stand-in.
 *
 * WHAT THE HARDWARE IS. 0xD090-0xD0AC is an audio serial port, clocked from the 20 record
 * sample rate table at code 0xF31E: the nine IEC 60958 rates, 64 fs in every record, and the
 * eight standard master clocks (work/analysis/28-audio-output.md 1.3, 00-CORRECTIONS.md 13).
 * NOT established: whether the port is the I2S output, the I2S input or the S/PDIF output,
 * and what any single register of the block does. The one caller, d0_block_init 0xDD1C,
 * passes rate key 5, 48 kHz at 256 fs, and is itself reached only from pin function cases
 * that no call site selects (28-audio-output.md 1.5), so what this writes is the firmware's
 * intent, not something the silicon has been seen to do.
 *
 * THE COM SEGMENT. The pointer reload both functions need after a call is the two entry
 * block 0xED4E/0xED51: 0xED4E carries MOV DPTR,#rec for audio_rate_lookup, and 0xED51 is the
 * bare three byte load that audio_serial_port_apply prefixes with its own MOV DPTR,#fld. The
 * final MOV R1,A stays outside the block because the copy site at 0xBA1F wants the low byte
 * in R0. 0xED59/0xED5A is (fld[k] + fld[k+1]) << 4: 0xED59 enters with the first byte in A,
 * 0xED5A with it already in R7. ?C?CLDOPTR touches only A, DPTR and R0, so ADD A,R7 adds the
 * two record bytes; it is a sum, not a nibble pack. 0xED59 has no manifest row; its one byte
 * is inside the 0xED4E row, which is built as the whole Com function.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, for every row.
 * MEASURED: the first three are load bearing on 0x7863, 0xB9D1 and the Com row: CODE SMALL,
 * OPTIMIZE(8,SPEED) and OPTIMIZE(9,SIZE) each miss all three. LARGE puts the pointer parameters
 * in XDATA, 0x1AC7 and 0x1AB2, which is what the Com entries reload. OMF2 does not change the rows; it puts
 * ?CO?AUDIO_SERIAL_PORT in class CONST, the link's tail from 0xF11E, as the image has it.
 *
 * SCAFFOLDING: NONE.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY. Two places, both marked at their sites.
 *
 *   audio_rate_lookup comes FIRST in the file although the linker placed it higher. The
 *       Com block's MOV DPTR belongs to the function compiled first; swapped, both rows miss.
 *   audio_rate_lookup zeroes i twice. The image stores zero to i twice, and without the
 *       initialiser 0xB9D1 misses.
 *
 * ROUND 89 NOTE. Both functions once called their pointer parameter p, so tools/c51xdata read
 * one name at two addresses, 0x1AC7 and 0x1AB2. They are rec and fld.
 */
#include "ms213x_regs.h"
#include <absacc.h>
#include "ms213x.h"
#include "video.h"

/* The 18 byte rate record. The apply step's copy is its local cur, 0x1AB5 in its frame
 * after fld, and the fields it reads at 0x1AC3, 0x1AC4 and 0x1AC5 are offsets 14, 15 and
 * 16 of it. */
struct aud_rate {
    unsigned char id;           /* the rate key, the record's index */
    unsigned long fs;
    unsigned long bclk;         /* 64 fs */
    unsigned long mclk;
    unsigned char ratio;        /* mclk / 64 fs */
    unsigned char shift;        /* count_800hz * 800 == ratio * bclk << shift; 1 in 3 of 20 records */
    unsigned char ratio_log2;
    unsigned int  count_800hz;  /* big endian in the record, the pair D092:D091 in the port */
};

#define LOG2(r)  ((r) >= 16 ? 4 : (r) >= 8 ? 3 : (r) >= 4 ? 2 : (r) >= 2 ? 1 : 0)
#define AR3(i, fs, mul, mclk, sh) { i, fs, 64UL * (fs), mclk, (mul) / 64, sh, LOG2((mul) / 64), \
                                  ((mul) * (unsigned long)(fs) << (sh)) / 800 }
#define AR(i, fs, mul, sh) AR3(i, fs, mul, (mul) * (unsigned long)(fs), sh)

#define AUD_RATES  20

struct aud_rate code aud_rate_table[AUD_RATES] = {  /* 0xF31E */
    AR( 0,  32000,  256, 1), AR( 1,  32000, 1024, 0),
    AR( 2,  44100,  256, 0), AR( 3,  44100,  512, 0),
    AR3(4,  44100, 1024, 45158000UL, 0),   /* the vendor's MCLK, 400 Hz short */
    AR( 5,  48000,  256, 0), AR( 6,  48000,  512, 0), AR( 7,  48000, 1024, 0),
    AR( 8,  64000,  128, 1), AR( 9,  64000,  512, 0),
    AR(10,  88200,  128, 0), AR(11,  88200,  256, 0),
    AR(12,  96000,  128, 0), AR(13,  96000,  256, 0),
    AR(14, 128000,   64, 1), AR(15, 128000,  256, 0),
    AR(16, 176400,   64, 0), AR(17, 176400,  128, 0),
    AR(18, 192000,   64, 0), AR(19, 192000,  128, 0),
};

/* 0xB9D1. Fill *rec from the table record whose id is rec->id; 0 when there is none.
 * Must precede audio_serial_port_apply, see the header. */
bit audio_rate_lookup(struct aud_rate *rec)
{
    unsigned char i = 0;    /* the image's first of two zero stores */

    for (i = 0; i < AUD_RATES; i++) {
        if (aud_rate_table[i].id == rec->id) {
            *rec = aud_rate_table[i];
            return 1;
        }
    }
    return 0;
}

#define ASP_RATIO_SHIFT     0x03    /* ASP_MCLK_RATIO [1:0], the record's shift */
#define ASP_RATIO_LOG2      0x70    /* ASP_MCLK_RATIO [6:4], log2(MCLK / 64 fs) */

/* 0x7863. Program the audio serial port for the rate fld[0] keys; 1 when the key is in the
 * table. fld is the caller's eleven byte record (d0_block_init, hdmi_input.c): [0] the rate
 * key, [1] and [2] into ASP_FORMAT's width and channel codes, [3..10] eight bytes summed in pairs into the
 * high nibbles of 0xD097..0xD09A. The caller passes 5, 1, 1, 0..7. Every other value here,
 * and what 0xD090, 0xD097..0xD09B and 0xD0A7..0xD0AC control, is unknown; the live part
 * holds other values in seven of them because this never runs (note 28 1.5, 1.6). */
bit audio_serial_port_apply(unsigned char *fld)
{
    struct aud_rate cur;
    bit found;

    found = 0;
    /* Fixed port setup (work/analysis/96): same constants as live MS2131S bring-up; fields unknown */
    XBYTE[0xD0AB] = 0x03;           /* idle reset 0x80; live MS2131S 0x03 */
    XBYTE[0xD0AC] = 0x00;           /* idle reset 0x00 */
    XBYTE[0xD0AA] = 0x01;           /* idle reset 0x05; live MS2131S 0x01 */
    XBYTE[0xD09B] = 0xFF;           /* idle reset 0x40; live MS2131S 0xFF */
    XBYTE[0xD0A8] = 0x30;           /* idle reset 0x30 */
    XBYTE[0xD0A9] = 0x20;           /* idle reset 0x10; live MS2131S 0x20 */
    regModify(0xD0A7, 0xF0, 0xB0);  /* [7:4] = 0xB, keeps [3:0] (reset 0x22 -> 0xB2 on S) */
    f00c_bit5_update(0);            /* 0xF00C bit 5 clear; d0_block_init sets it after (note 96) */
    regSetBits(0xF004, 0x20);       /* 0xF004 bit 5, only writer in non-S; unknown (note 96) */
    regSetBits(0xD090, 0x02);       /* 0xD090: bit 1 set then bit 0 clear (reset 0x01 -> 0x02 on S) */
    regClearBits(0xD090, 0x01);
    cur.id = *fld;
    if (audio_rate_lookup(&cur)) {
        found = 1;
        regModify(ASP_MCLK_RATIO, ASP_RATIO_SHIFT, cur.shift);
        regModify(ASP_MCLK_RATIO, ASP_RATIO_LOG2, cur.ratio_log2 << 4);
        XBYTE[ASP_MCLK_BY_800] = (unsigned char)cur.count_800hz;        /* 0xD091 low byte */
        XBYTE[ASP_MCLK_BY_800 + 1] = (unsigned char)(cur.count_800hz >> 8); /* 0xD092 high byte */
    }
    /* 0x7966 is the regModify(ASP_FORMAT, ...) call and the fld reload after it.
     * ASP_FORMAT (0xD096): [2:0] channel code (0..3 -> 1/2/6/8 ch), [6:4] width (0..3 -> 8/16/24/32 b). */
    regModify(ASP_FORMAT, 0x07, fld[2]);
    regModify(ASP_FORMAT, 0x70, fld[1] << 4);
    /* 0xD097..0xD09A: sum of each fld pair in [7:4], low nibble 0 (note 28 1.4, note 96;
     * silicon reset is 0x10 0x32 0x54 0x76, dead path here would write 0x10 0x50 0x90 0xD0). */
    XBYTE[0xD097] = (fld[3] + fld[4]) << 4;
    XBYTE[0xD098] = (fld[5] + fld[6]) << 4;
    XBYTE[0xD099] = (fld[7] + fld[8]) << 4;
    XBYTE[0xD09A] = (fld[9] + fld[10]) << 4;
    return found;
}
