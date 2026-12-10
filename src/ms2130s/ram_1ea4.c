/* GUESS: the MS2130S object ram_1ea4.c, bank 1 (work/link/b30s/groups.txt), data only.
 * ?C_INITSEG record 82 (0 based, X:1F7C..1F7D; work/analysis/91-the-ram-map.md,
 * work/analysis/97-the-s-parts-first-map.md s12), verbatim from src/ms2131s/ram_1ea4.c.
 *
 * DIRECTIVES: LARGE C51VER(952). */

unsigned int xdata pll_slot = 0;                /* X:0x1F7C, rec 82: active PLL offset (inst * 0x40 from 0xD100) */
