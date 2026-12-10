/* MS2131 firmware, matching reconstruction: a veneer in front of the IEC sample rate selector.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/plan/r113/partition.tsv, named there for the
 * file it came from, unsorted/aa61.c): one function, no common block segment.
 *
 *   0xF111  iec_fs_apply   3 bytes
 *
 * A tail jump into hd_tx_shell_set_audio_rate (0xC833, hdmi_tx_ddc.c), FB31[6:0] one hot from
 * the IEC fs code. The one caller, at 0x1ECB, loads R7 from XDATA 0x1124 and stores it to
 * 0x1ABA first, so the veneer takes the code as its one char argument and passes it down. A
 * body of one forwarded call is the only C that compiles to a bare LJMP; the row proves the
 * shape and the callee.
 *
 * RAM: none.
 *
 * DIRECTIVES: CODE SMALL OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED: on this file, OPTIMIZE(8) is a floor; at 7 the call is LCALL / RET; 9 and 10,
 * both memory models, SPEED or SIZE and OMF2 build it the same. SMALL is chosen.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY: nowhere.
 */

extern void hd_tx_shell_set_audio_rate(unsigned char fs_code); /* 0xC833 */

/* 0xF111. Set the loop out transmitter's audio rate from an IEC 60958 fs code. */
void iec_fs_apply(unsigned char fs)
{
    hd_tx_shell_set_audio_rate(fs);
}
