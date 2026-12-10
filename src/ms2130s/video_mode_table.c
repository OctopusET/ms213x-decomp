/* GUESS: the MS2130S object video_mode_table.c, bank 1 (work/link/b30s/groups.txt). Members
 * in definition order, copied from src/ms2131s/video_mode_table.c with the 16-entry b30s
 * mode_table (C:211E..226E). */
#include "video.h"

/* MEASURED ?CO?VIDEO_MODE_TABLE at C:211E..226E, 337 B (16 x 21 B + 1 B mode_count). Diff
 * vs b31s: entry 2 (2560x1440) voffset 10 -> 20; entry 15 (2560x1080) appended.
 * polarity, htotal, vtotal, hactive, vactive, pixclk (10 kHz), vfreq (0.01 Hz), hoffset,
 * voffset, hsyncwidth, vsyncwidth. Polarity 7 is ProgrVPosHPos. */
static struct video_timing code mode_table[16] = {
    { 7, 4360, 2250, 4096, 2160, 29700, 3000, 100, 82,  10, 5 },
    { 7, 4360, 2250, 3840, 2160, 29700, 3000, 100, 82,  10, 5 },
    { 7, 3000, 1500, 2560, 1440, 11980, 3000, 100, 20,  10, 5 },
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
    { 7, 3000, 1100, 2560, 1080, 19800, 3000, 100, 10,  10, 5 },
};

/* Read on every pass of the loop: a code constant, not a literal. */
static unsigned char code mode_count = sizeof mode_table / sizeof mode_table[0];

/* MEASURED B1:9F5B, 119 B. Verbatim from src/ms2131s/video_mode_table.c:_mode_lookup.
 * Linear search of the 16-entry mode_table by active dimensions (hactive, vactive); on hit,
 * copies the full 21-byte struct video_timing over *timing (?C?COPY), leaving *timing
 * unchanged on miss. entry_h/entry_v preload both words before comparing to match C51 codegen. */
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

/* MEASURED B1:A87D, 86 B. Verbatim from src/ms2131s/video_mode_table.c:_mode_not_in_table.
 * Returns 0 if timing->hactive/vactive matches any entry in mode_table, 1 otherwise; used by
 * bandwidth_high_check to flag non-standard input modes. */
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
