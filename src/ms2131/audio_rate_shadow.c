/* MS2131 firmware, matching reconstruction: the audio sample rate shadow at 0xF841.
 *
 * ONE VENDOR MODULE (round 108 partition M_EE4E, work/analysis/88). One function and the
 * common block segment C51 lifts out of it:
 *
 *   0xAFF5  audio_rate_publish  124 bytes
 *   0xEE4E  Com, 17 bytes, entries 0xEE4E (L?0005) and 0xEE53 (L?0007)
 *
 * Compiled alone, the function produces the image's whole Com segment, both entries at their
 * offsets, deficit 0, head and tail included (0xEE3D ends on the RET at 0xEE4D, 0xEE5F starts
 * after the RET at 0xEE5E). 0xEE53 is the load of a long from DPTR into R4..R7; 0xEE4E is the
 * byte store that falls into it with DPTR set to the second parameter. Every call to either is
 * in audio_rate_publish, so nothing here is removed by the linker and nothing is a stand-in.
 *
 * WHAT THE HARDWARE IS. 0xF842..0xF844 is the current audio sample rate in Hz, 24 bit little
 * endian, the UAC tSamFreq encoding (AUD_RATE_HZ), and 0xF845..0xF847 (AUD_RATE2_HZ) a second
 * rate in the same encoding. 0xF841 (AUD_RATE_STS) is their status: bit 3 when the two are
 * equal, bit 0 set and bit 3 clear when they are not (work/analysis/00-CORRECTIONS A2, 86). It
 * is a UAC rate shadow, written whatever the video format. All three callers pass 192000 as
 * the second rate: 0xC5B5 with 48000 at audio bring-up, 0x1EBF and 0x1F7C with the rate the
 * input state machine computed (M_2F65). What either status bit selects, and so what the
 * second rate means, is not established; `ref` is a chosen name, AUD_RATE_REF in hdmi_input.c.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED), no REGFILE; the module calls only the library.
 *   LARGE  the parameter block is in XDATA at 0x1AE1: rate is stored there on entry with
 *          ?C?LSTXDATA, and ref, which no register slot is left for, is written there by the
 *          caller (MOV DPTR,#1AE5H at 0x1EAF, 0x1FD7 and 0xC5A3). The Com blocks are the
 *          reloads from that block. SMALL builds 88 bytes, COMPACT 100.
 *   9      the level at which C51 lifts common blocks (work/analysis/57). At 8 the function
 *          is 179 bytes and there is no block.
 *   SPEED  at SIZE every long load becomes a call to ?C?LLDXDATA, which the image has
 *          inline, and the function is 94 bytes.
 * OPTIMIZE 10 and 11, C51VER(956) and OMF2 give the same bytes.
 *
 * WRITTEN UNNATURALLY, AND WHY. The two low byte stores are written `& 0xff`, and the other
 * four copy it for symmetry. Without the mask C51 stores the loaded byte straight from A;
 * with it the byte passes through R7 first, the MOV R7,A the image has at 0xB002 and 0xB02F.
 * Unmasked, the function is 122 bytes (rate) or 123 (ref). The masks on the shifted bytes are
 * decoration. The operand order of `rate == ref` is load bearing too: `ref == rate` swaps
 * which long goes to R0..R3 for ?C?ULCMP and builds 122 bytes.
 *
 * MS2131_LIB2027 (lib 0xA91B, 144 bytes): both parameters are overwritten on entry, so the
 * shadow always reads 1500 and 192000, whatever the callers pass.
 */
#include "ms213x_regs.h"
#include <absacc.h>

#define AUD_RATE_STS_MATCH  0x08    /* rate == ref */
#define AUD_RATE_STS_DIFF   0x01    /* rate != ref, sticky */

/* 0xAFF5. Publish the audio sample rate and the second rate, and whether they agree. */
void audio_rate_publish(unsigned long rate, unsigned long ref)
{
#ifdef MS2131_LIB2027
    rate = 1500;    /* lib: fixed values, the callers' are ignored */
    ref = 192000;
#endif
    XBYTE[AUD_RATE_HZ] = rate & 0xff;
    XBYTE[AUD_RATE_HZ + 1] = (rate >> 8) & 0xff;
    XBYTE[AUD_RATE_HZ + 2] = (rate >> 16) & 0xff;
    XBYTE[AUD_RATE2_HZ] = ref & 0xff;
    XBYTE[AUD_RATE2_HZ + 1] = (ref >> 8) & 0xff;
    XBYTE[AUD_RATE2_HZ + 2] = (ref >> 16) & 0xff;
    if (rate == ref) {
        XBYTE[AUD_RATE_STS] |= AUD_RATE_STS_MATCH;
    } else {
        XBYTE[AUD_RATE_STS] |= AUD_RATE_STS_DIFF;
        XBYTE[AUD_RATE_STS] &= ~AUD_RATE_STS_MATCH;
    }
}
