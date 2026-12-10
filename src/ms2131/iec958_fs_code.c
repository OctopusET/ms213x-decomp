/* MS2131 firmware, matching reconstruction: the IEC 60958 sampling frequency code, a data
 * module of its own.
 *
 * 0x1123-0x1124, one XDATA segment apart from audio_clock.c's: LIB V2.0.27 moves
 * audio_clock.c's six bytes to 0x1C3D and keeps these two at 0x1123, and its ?C_INITSEG
 * record for 0x1124 follows audio_clock.c's run. The owner is not identified; anchors.txt
 * pins the segment in both builds.
 *
 * C51 places a module's variables by name sum mod 127 (work/analysis/91): 11, then 19.
 *
 * DIRECTIVES: none, there is no code.
 */

/* IEC 60958 channel status, byte 3: the sampling frequency code in bits 24..27, written by
 * audio_clock.c's hdmirx_audio_config, read by hdmi_input.c. */
unsigned char xdata iec958_fs_code = 0;                         /* 0x1124 */
unsigned char xdata hdmirx_reserved3;                           /* 0x1123, nothing names it */
