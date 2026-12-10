/* MS2131 firmware, matching reconstruction: the vendor command channel's unknown opcode.
 *
 * ONE VENDOR MODULE (round 113 partition, work/analysis/88-the-partition-map.md,
 * "vendor_cmd_unknown.c"). Handles opcodes absent from MS2131 (such as 0xE5, 0xE6 and 0xA6;
 * work/analysis/93-the-ms91xx-host-driver.md section 1); compiler build split in
 * work/analysis/94-two-compilers.md. Com-less, one row:
 *
 *   0xF0E9  cmd_unknown   4  LCALL ?C?CLDPTR / RET, called once, from the default arm of
 *                            the opcode switch in vendor_cmd_exec (0x2547)
 *
 * The caller discards the value, so nothing reads A and the row is a read whose value is
 * dead (vendor_cmd_channel.c declares void cmd_unknown(unsigned char *buf)).
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2 C51VER(956), no REGFILE.
 *   C51VER     load bearing: the MOV R7,A is a redundant store every build drops from
 *              OPTIMIZE(8) up, and V9.60.7.0 also folds the LCALL / RET into LJMP there;
 *              V9.56 does not. At 7 and below every build keeps the MOV R7,A. 288 cells:
 *              four builds, three models, OPTIMIZE 0..11, SPEED and SIZE, twelve spellings.
 *   9, OMF2    chosen, the set of the built modules; the model is free.
 *
 * WRITTEN UNNATURALLY: `*buf;` is a read whose value is discarded. The pointer has to be
 * volatile or C51 deletes the read and the function is a bare RET.
 */

/* 0xF0E9. An opcode with no case: the block goes back unchanged. */
void cmd_unknown(unsigned char volatile *buf)
{
    *buf;
    return;
}
