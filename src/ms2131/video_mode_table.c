/* MS2131 firmware, matching reconstruction: the video mode timing table.
 *
 * THE VENDOR'S MODULE M_mode_table (round 113 partition, work/analysis/91). One function and
 * the data it alone names:
 *
 *   0x9BEA  mode_lookup   173 bytes
 *   XDATA 0x194A, 294 bytes, mode_table: ?C_INITSEG record 18, a segment of its own
 *   CODE 0xF736, 1 byte, mode_count
 *
 * WHY THIS IS A MODULE. mode_lookup is the only code that names the table (ADD A,#4AH /
 * MOV R1,A / MOV A,#19H / ADDC A,B at 0x9C2D) or the count (MOV DPTR,#0F736H at 0x9C1A).
 * The table's initialiser is record 18, between the first module's run (records 1 to 17)
 * and hdmi_input.c's (19 to 46), and the code rules admit 0x9BEA in M_2F65 as well
 * (c51partcheck). What separates the two is the XDATA: the table is a segment of its own
 * at 0x194A (X33, work/analysis/tables/rammap), M_2F65's is at 0x2000, and a module has one
 * XDATA segment. The count is at 0xF736, the last byte of the image.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE. LARGE is load bearing: the parameter
 * and the locals live in XDATA, 0x1AA8..0x1AB1 in the image. SPEED is load bearing, (9,SIZE)
 * builds 169 bytes. Nothing is lifted, so OPTIMIZE(8,SPEED) builds the same bytes; 9 is the
 * level the other built modules share. C51VER(956) changes nothing. OMF2 does not change the
 * row; it puts ?CO?VIDEO_MODE_TABLE in class CONST, the link's tail from 0xF11E, as the image
 * has it.
 *
 * SCAFFOLDING: NONE. WHERE THE C IS UNNATURAL: the two 16 bit fields of an entry are read
 * into locals before either is compared, because the image loads both first.
 */
#include "video.h"

/* polarity, htotal, vtotal, hactive, vactive, pixclk (10 kHz), vfreq (0.01 Hz), hoffset,
 * voffset, hsyncwidth, vsyncwidth. Polarity 7 is the SDK's ProgrVPosHPos. */
static struct video_timing xdata mode_table[14] = {
    { 7, 4000, 2200, 3840, 2160, 29700, 3000, 100, 10,  10, 5 },
    { 7, 2700, 1480, 2560, 1440, 11980, 3000, 100, 10,  10, 5 },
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

/* 0x9BEA. Find the entry whose active size is the caller's and copy all 21 bytes of it over
 * the caller's record (?C?COPY). No match leaves the record as it was. */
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
