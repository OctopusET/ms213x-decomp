/* MS2131 firmware, matching reconstruction: the frame rate servo, timer 1 interrupt.
 *
 * THE VENDOR'S MODULE M_E528 (round 108 partition, work/analysis/88): one interrupt service
 * routine and the 39 byte common block segment C51 lifts out of it.
 *
 *   0x62DF  fps_lock_irq  378 bytes  timer 1 interrupt, vector 0x001B (02 62 DF)
 *   0xE528  Com, 39 bytes, entries at their offsets, deficit 0:
 *           +00 0xE528  17  htotal into R4:R5, then the low byte of vo_htotal
 *                           (sites 0x6336, 0x6378)
 *           +11 0xE539  15  in_vfreq_x100 / 100, tail jump to ?C?UIDIV (sites 0x63D7, 0x6410)
 *           +20 0xE548   7  vote counter post increment, old value in A (sites 0x632F,
 *                           0x63ED, 0x641F)
 * Every entry has two or more sites in fps_lock_irq, so no removed function is implied.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED), no REGFILE, for every row. COMPACT, (9,SIZE),
 * 10, 11, C51VER(956) and OMF2 build the same. CODE SMALL stores the high byte of both
 * htotal arms alike and C51 lifts them as a fourth block (52 byte segment, 0x62DF 362
 * bytes); LARGE stores them as the image does (0x6357, 0x6398). OPTIMIZE(8) cuts no block
 * (443 bytes). V9.59 and V9.60a cut 45 bytes and 0x62DF comes out 386.
 *
 * WHERE THE C IS LOAD BEARING.
 * MEASURED: each idiom below was tested by cutting it out again:
 *   `unsigned int cur = 0` emits nothing but places cur. Without it cur is first assigned
 *       in each arm, and C51 gives such a local one pair for the whole function clear of
 *       every register a call in it uses: ?C?UIDIV works in R4..R7, so cur goes to R2/R3,
 *       PUSH AR2 / AR3 appear and 0x62DF is 370 bytes. Assigned ahead of both arms it takes
 *       R4:R5, the image's pair. Rounds 68 to 109 took this for an allocator wall and made
 *       the divide a call with a register file; it is neither.
 *   The two vote counters are cleared at different depths: the down arm's failing test
 *       (0x6334) jumps past its clear (0x635A), the up arm's (0x6376) jumps to its clear
 *       (0x639D). Both inside: first difference at 0x6377.
 * The `data` on the three DATA globals is where they live (DATA 0x28, 0x30, 0x32); under
 * LARGE an unqualified global is XDATA.
 *
 * THE UP STEP NEVER FIRES. htotal_up_votes = 0 is outside its `if`, so every pass through
 * the up arm clears it (0x639D, which the step path falls into too) and `++ >= 5` only ever
 * sees 0. INIT.A51 zeroes 0x115F at reset (record at 0x2ECD) and nothing else names it. The
 * image has this bug; the build keeps it.
 */

#include "ms213x_regs.h"
#include "ms213x.h"
#include "usb.h"

#define REG(a) (*(unsigned char volatile xdata *)(a))

#define UVC_FMT_YUY2    2       /* bFormatIndex 2, main.c's descriptors */

sbit TF1 = 0x8F;

/* The output mode's hactive and htotal, which out_timing_apply (video_out_timing.c) keeps
 * for this servo alone: nothing else reads them (work/analysis/91). */
extern unsigned int  xdata vo_hactive;         /* 0x10C6, timing record field 5 */
extern unsigned int  xdata vo_htotal;          /* 0x10CD, timing record field 1 */

/* this module's own XDATA segment, 0x115C..0x115F. ?C_INITSEG records 76..79 give the
 * declaration order; C51 places by (sum of name chars) mod 127, 65 70 75 108 here. */
static unsigned char xdata htotal_down_votes = 0;  /* 0x115C */
static unsigned char xdata htotal_up_votes = 0;    /* 0x115F */
static unsigned char xdata lag_votes = 0;          /* 0x115E */
static unsigned char xdata even_votes = 0;         /* 0x115D */

/* 0xE576 (frame_rate_mode) sets these three bits together and clears them together, so they
 * are one feature: 0xF58E[5,1] and 0xF582[7] (MS2109 F92E/F922 at -0x3A0,
 * work/analysis/96-the-registers-without-names.md). This interrupt asserts them when capture
 * keeps falling short of the source rate and clears them when it catches up; meaning unknown. */
#define LAG_CTRL   0xF58E
#define LAG_BITS   0x22
#define LAG_CTRL2  0xF582
#define LAG_BIT2   0x80

/* The htotal servo: 60 fps YUY2 at 1600 active pixels or more. A period's INT1 count is
 * read as captured frames (what raises INT1 is not established, int1_picture_ctrl.c); a
 * count in 1..SERVO_FPS-1 votes to shorten the line by HTOTAL_STEP, above SERVO_FPS+1 to
 * lengthen it, within HTOTAL_FLOOR and HTOTAL_CEIL below the mode table's htotal. A shorter
 * line is a higher frame rate. OTG_HTOTAL (0xF622 LE16) is the programmed register; 0xF6A2
 * is its read-only mirror (work/analysis/86-the-register-map-reread.md). */
#define SERVO_FPS       60
#define SERVO_MIN_HACT  1600
#define HTOTAL_STEP     50
#define HTOTAL_FLOOR    100
#define HTOTAL_CEIL     50
#define DOWN_VOTES      2       /* steps on the third vote */
#define UP_VOTES        5

/* The lag test: YUY2 at 30 fps or more. */
#define LAG_MIN_FPS     30
#define LAG_FPS_SLACK   5       /* frames short of stream_fps */
#define LAG_SRC_SLACK   3       /* frames short of the source rate */
#define LAG_VOTES       3       /* acts on the fourth vote */

/* 0x22EE, the input timing's rate in hundredths of a hertz (hdmi_input.c sets it from
 * in_timing.rate), so in_vfreq_x100 / 100 is the source's frame rate. */
extern unsigned int xdata in_vfreq_x100;

/* 0x62DF, timer 1 (1 s period from timer1_start). Each period compares the INT1 count, read
 * as frames (int1_tick_count, cleared on exit), against the stream rate:
 *   1. 60 fps YUY2 >= 1600 px: walks live OTG_HTOTAL (0xF622) in 50 px steps inside
 *      [vo_htotal - 100, vo_htotal - 50] to pull capture rate onto 60 fps (up arm is dead).
 *   2. >= 30 fps YUY2: raises 0xF58E[5,1] + 0xF582[7] after 4 polls lagging both stream_fps
 *      (by >5) and source fps (by >3), and clears them after 4 polls at or above source fps. */
void fps_lock_irq(void) interrupt 3
{
    unsigned int cur = 0;

    TF1 = 0;                                    /* ack Timer 1 overflow */

    /* OTG_HTOTAL servo: 60 fps YUY2 >= 1600 px active width */
    if (cur_format == UVC_FMT_YUY2 && stream_fps == SERVO_FPS
        && vo_hactive >= SERVO_MIN_HACT) {
        if (int1_tick_count < SERVO_FPS && int1_tick_count != 0) {
            if (htotal_down_votes++ >= DOWN_VOTES) {    /* 3rd consecutive slow second */
                /* OTG_HTOTAL (0xF622:0xF623) is LE16, so read high byte then low byte;
                 * out_timing_apply (0x450F) loads it the same way with 0xF624 and 0xF626. */
                cur = ((unsigned int)REG(OTG_HTOTAL + 1) << 8) | REG(OTG_HTOTAL);
                if (cur >= vo_htotal - HTOTAL_FLOOR) {
                    cur -= HTOTAL_STEP;         /* shorter line raises frame rate */
                    REG(OTG_HTOTAL) = cur;
                    REG(OTG_HTOTAL + 1) = cur >> 8;
                }
                htotal_down_votes = 0;
            }
        } else if (int1_tick_count > SERVO_FPS + 1) {
            if (htotal_up_votes++ >= UP_VOTES) {        /* dead: cleared unconditionally below */
                cur = ((unsigned int)REG(OTG_HTOTAL + 1) << 8) | REG(OTG_HTOTAL);
                if (cur <= vo_htotal - HTOTAL_CEIL) {
                    cur += HTOTAL_STEP;         /* longer line lowers frame rate */
                    REG(OTG_HTOTAL) = cur;
                    REG(OTG_HTOTAL + 1) = cur >> 8;
                }
            }
            htotal_up_votes = 0;                /* vendor bug: outside `if`, prevents up step */
        } else {
            htotal_down_votes = 0;
            htotal_up_votes = 0;
        }
    }

    /* Lag detector on 0xF58E[5,1] + 0xF582[7] (Note 96): YUY2 >= 30 fps */
    if (cur_format == UVC_FMT_YUY2 && stream_fps >= LAG_MIN_FPS) {
        if (stream_fps > int1_tick_count + LAG_FPS_SLACK) {
            if (int1_tick_count == 0)           /* no frames this second: keep count 0, bail */
                return;
            if (int1_tick_count + LAG_SRC_SLACK < in_vfreq_x100 / 100) {
                if (lag_votes++ >= LAG_VOTES) {         /* 4th lagging second -> assert */
                    if ((REG(LAG_CTRL) & LAG_BITS) != LAG_BITS) {
                        REG(LAG_CTRL) |= LAG_BITS;
                        REG(LAG_CTRL2) |= LAG_BIT2;
                    }
                }
                even_votes = 0;
            } else {
                lag_votes = 0;
            }
        } else {
            if (in_vfreq_x100 / 100 <= int1_tick_count) {
                if (even_votes++ >= LAG_VOTES) {        /* 4th caught-up second -> release */
                    if (REG(LAG_CTRL) & LAG_BITS) {
                        REG(LAG_CTRL) &= ~LAG_BITS;
                        REG(LAG_CTRL2) &= ~LAG_BIT2;
                    }
                }
                lag_votes = 0;
            }
        }
    }
    int1_tick_count = 0;                        /* reset frame counter for next 1 s window */
}
