/* GUESS: the S object ram_1e85.c, common (work/link/b31s/groups.txt), data only, named after
 * the lowest address of its ?C_INITSEG records 68 and 69 (0 based; segment starts at 0x1E81).
 * The initialisers are the image's bytes, copied (circular).
 *
 * DIRECTIVES: LARGE (work/link/b31s/groups.txt, data only, eliminates L14 mismatch). */
/* INFERRED a module of their own (work/analysis/91): 0x1E85..0x1E86 is apart from records 61
 * to 67 (0x1C82..0x1C9F; the bound frames 0x1DA0..0x1E7B and pu_brightness 0x1E59 lie between,
 * work/link/b31s/00-place.tsv), and the run puts them after those and before ms7200.c's 70. */
/* GUESS which object it is, common or bank 0 before ms7200.c: nothing in the image reads
 * them (work/scratch/s4/modules/initmod_b31s.tsv). The names are by address. */

unsigned char xdata v_1e86 = 0;
unsigned char xdata v_1e85 = 0;
/* INFERRED the segment is six bytes, 0x1E81..0x1E86: reg_write32_b's six byte frame ends at
 * 0x1E80 and reg_read32_b's five byte frame starts at 0x1E87 (work/link/b31s/00-place.tsv),
 * LX51 places largest first (work/analysis/91), and a two byte segment would lie with the
 * others at 0x1E9E..0x1EAB. Nothing reads 0x1E81..0x1E84. Named to sort first (27, v_1e85
 * 91). */
/* GUESS the split of gap_1e81[4] into objects. */
unsigned char xdata gap_1e81[4];
