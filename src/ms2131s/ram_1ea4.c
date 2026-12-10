/* GUESS: the S object ram_1ea4.c, bank 1 (work/link/b31s/groups.txt), data only, named after
 * its XDATA address. ?C_INITSEG record 102 (0 based), 0x1EA4..0x1EA5: pll_slot, the instance
 * offset pixel_clock_pll.c's functions add to 0xD100 (block B1:A60F stores instance * 0x40).
 *
 * DIRECTIVES: LARGE (work/link/b31s/groups.txt, data only, eliminates L14 mismatch). */
/* INFERRED a module apart from pixel_clock_pll.c (work/analysis/91: ties of equal size in
 * input order): the segment lies ahead of spi_nor_flash.c's two byte frames, and
 * pixel_clock_pll.c's slot 68 follows spi_nor_flash.c's slots. */
/* GUESS which object it is and the name: the PLL functions without cpu_clock_set (slot 68)
 * would do as well. */

unsigned int xdata pll_slot = 0;
