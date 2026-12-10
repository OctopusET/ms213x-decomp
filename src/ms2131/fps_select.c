/* MS2131 firmware, matching reconstruction: the frame rate the host asked for, from the frame
 * interval of the UVC probe or commit it just sent.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv, named there for the
 * file it came from, input_pads_frame_rate.c): one function, no common block segment.
 *
 *   0xC982  fps_apply   83 bytes
 *
 * RAM. The endpoint 0 buffer (usb_globals.c), stream_fps and vs_dirty (uvc_controls.c) are
 * extern (work/analysis/91).
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: on this file, OPTIMIZE(8) is a floor (at 7 the row overruns by four bytes).
 * SPEED and SIZE build the same ?C?CCASE table, as do both memory models and OMF2; SPEED is
 * chosen.
 */
#include "usb.h"

/* UVC 1.1 4.3.1.1 dwFrameInterval (little-endian 32-bit, 100 ns units) byte 2 (bits 23:16):
 * each offered frame rate maps to a distinct byte 2 value (0x02 at 60 fps .. 0x1E at 5 fps). */
#define INTERVAL_BITS_23_16(fps)        ((unsigned char)((10000000UL / (fps)) >> 16))

/* ---- 0xC982. Called by uvc_vs_probe_set with the probe in ep0_payload: sets stream_fps
 * from the interval, 30 for any interval it does not know, and raises vs_dirty when the
 * rate moves. Case 30 fps and the default are two statements: merged, C51 drops 5 from the
 * ?C?CCASE table, and the image has it, pointing at the default's body. */
void fps_apply(void)
{
    unsigned char n;

    /* Byte 2 of little-endian dwFrameInterval at ep0_payload[4..7] */
    switch (ep0_payload[PROBE_FRAME_INTERVAL + 2]) {
    case INTERVAL_BITS_23_16(60): n = 60; break; /* 166666 (0x028B0A) -> 0x02 */
    case INTERVAL_BITS_23_16(50): n = 50; break; /* 200000 (0x030D40) -> 0x03 */
    case INTERVAL_BITS_23_16(30): n = 30; break; /* 333333 (0x051615) -> 0x05 */
    case INTERVAL_BITS_23_16(25): n = 25; break; /* 400000 (0x061A80) -> 0x06 */
    case INTERVAL_BITS_23_16(20): n = 20; break; /* 500000 (0x07A120) -> 0x07 */
    case INTERVAL_BITS_23_16(15): n = 15; break; /* 666666 (0x0A2C2A) -> 0x0A */
    case INTERVAL_BITS_23_16(10): n = 10; break; /* 1000000 (0x0F4240) -> 0x0F */
    case INTERVAL_BITS_23_16(8):  n = 8;  break; /* 1250000 (0x1312D0) -> 0x13 */
    case INTERVAL_BITS_23_16(5):  n = 5;  break; /* 2000000 (0x1E8480) -> 0x1E */
    default:                      n = 30; break; /* fallback 30 fps */
    }
    if (stream_fps != n)
        vs_dirty = 1;
    stream_fps = n;
}
