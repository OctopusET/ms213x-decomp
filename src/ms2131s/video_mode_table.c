/* GUESS: the S object video_mode_table.c, bank 1 (work/link/b31s/groups.txt).
 *
 * 15-entry CODE-space VESA/CEA reference video timing table (?CO?VIDEO_MODE_TABLE,
 * C:25EF..C:272A, 316 B) and its two lookup functions: mode_lookup (copied from
 * src/ms2131/video_mode_table.c) and S-only mode_not_in_table (called by
 * hdmi_input.c:bandwidth_high_check). S adds 4096x2160 and retimes 3840x2160 and
 * 2560x1440 (z6 sets 2560x1440 voffset to 20 vs 10 in b31s; src/ms2131s/README.md,
 * work/analysis/97-the-s-parts-first-map.md).
 */
#include "video.h"

/* MEASURED the table and mode_count are ?CO?VIDEO_MODE_TABLE at C:25EF-272A, 316 bytes equal to
 * this text (the values copied from the image, circular); MS2131 keeps the table in XDATA with
 * an ?C_INITSEG record. S adds 4096x2160 first and retimes 3840x2160 (htotal 4360, vtotal 2250,
 * voffset 82, MS2131 4000, 2200, 10) and 2560x1440 (htotal 3000, vtotal 1500, MS2131 2700,
 * 1480); the other twelve entries are MS2131's.
 * polarity, htotal, vtotal, hactive, vactive, pixclk (10 kHz), vfreq (0.01 Hz), hoffset,
 * voffset, hsyncwidth, vsyncwidth. Polarity 7 is the SDK's ProgrVPosHPos. */
static struct video_timing code mode_table[15] = {
    { 7, 4360, 2250, 4096, 2160, 29700, 3000, 100, 82,  10, 5 },
    { 7, 4360, 2250, 3840, 2160, 29700, 3000, 100, 82,  10, 5 },
#ifdef MS2131S_ZNXC006
    { 7, 3000, 1500, 2560, 1440, 11980, 3000, 100, 20,  10, 5 },
#else
    { 7, 3000, 1500, 2560, 1440, 11980, 3000, 100, 10,  10, 5 },
#endif
    { 7, 2200, 1125, 1920, 1080, 14850, 6000,  96, 20,  44, 5 },
    { 7, 2160, 1250, 1600, 1200, 16200, 6000, 248, 20, 192, 3 },
    { 7, 1792,  795, 1360,  768,  8550, 6002, 184, 13, 112, 6 },
    { 7, 1688, 1066, 1280, 1024, 10800, 6002, 180, 20, 112, 3 },
    { 7, 1712,  994, 1280,  960, 10200, 5994, 176, 16, 136, 3 },
    { 7, 1650,  750, 1280,  720,  7425, 6000, 130, 15,  40, 5 },
    { 7, 1344,  806, 1024,  768,  6500, 6000, 148, 18, 136, 6 },
    { 7, 1056,  628,  800,  600,  4000, 6032, 108, 14, 128, 4 },
    { 7,  864,  625,  720,  576,  2700, 5000,  64, 24,  64, 5 },
    { 7,  858,  525,  720,  480,  2700, 6000,  60, 20,  62, 6 },
    { 7,  800,  525,  640,  480,  2517, 5994,  64, 20,  96, 2 },
    { 7,  200,  140,  160,  120,  1680, 6000,  20, 10,  10, 2 },
};

/* Read on every pass of the loop: a code constant, not a literal. */
static unsigned char code mode_count = sizeof mode_table / sizeof mode_table[0];

/* MEASURED B1:D91B, 117 B. MS2131 video_mode_table.c:_mode_lookup, the text as is: the table is
 * code, so the entry pointer is a code pointer (MOV R3,#0FFH at B1:A194, MS2131 1). */
/* ---- MS2131 0x9BEA. Find the entry whose active size is the caller's and copy all 21 bytes of
 * it over the caller's record (?C?COPY). No match leaves the record as it was. The two 16 bit
 * fields of an entry are read into locals before either is compared, because the image loads
 * both first. */
void mode_lookup(struct video_timing *timing)
{
    unsigned char i;
    unsigned int h_active, v_active;
    unsigned int entry_h, entry_v;
    struct video_timing *entry;

    h_active = timing->hactive;
    v_active = timing->vactive;
    for (i = 0; i < mode_count; i++) {
        entry = &mode_table[i];
        entry_h = entry->hactive;
        entry_v = entry->vactive;
        if (h_active == entry_h && v_active == entry_v) {
            *timing = *entry;
            return;
        }
    }
}

/* MEASURED B1:D990, 81 B. S only: scans mode_table[0..mode_count - 1] (C:25EF, count at
 * C:272A) for an entry matching timing->hactive and timing->vactive; returns 0 when found and
 * 1 when absent. Shares the generic code pointer lookup block B1:A187 with mode_lookup. */
/* GUESS the function name; sole caller bandwidth_high_check (B1:D722) stores the result into
 * stream_bw_high. */
unsigned char mode_not_in_table(struct video_timing *timing)
{
    unsigned char i;
    unsigned int h_active, v_active;
    unsigned int entry_h, entry_v;
    struct video_timing *entry;

    h_active = timing->hactive;
    v_active = timing->vactive;
    for (i = 0; i < mode_count; i++) {
        entry = &mode_table[i];
        entry_h = entry->hactive;
        entry_v = entry->vactive;
        if (h_active == entry_h && v_active == entry_v)
            return 0;
    }
    return 1;
}
