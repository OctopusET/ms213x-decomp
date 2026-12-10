/* GUESS: the MS2130S object ram_1e90.c, bank 1 (work/link/b30s/groups.txt), data only.
 * ?C_INITSEG records 75..77 (0 based, X:1F6A..1F6D; work/analysis/91-the-ram-map.md,
 * work/analysis/97-the-s-parts-first-map.md s5, s13), verbatim from src/ms2131s/ram_1e90.c.
 *
 * DIRECTIVES: LARGE C51VER(952). */

unsigned char xdata v_1e92 = 0;                 /* X:0x1F6C, rec 75: scaler path sub-mode flag */
unsigned int  xdata v_1e90 = 0;                 /* X:0x1F6A, rec 76: window block offset (0/0x2E0/0x900) */
unsigned char xdata v_1e93 = 0x18;              /* X:0x1F6D, rec 77: PLL1 MHz (24 init, 150 after usb_desc_stage) */
