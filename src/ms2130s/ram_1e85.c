/* GUESS: the MS2130S object ram_1e85.c, common (work/link/b30s/groups.txt), data only.
 * ?C_INITSEG records 50..51 (0 based, X:1F60, X:1F5F; 6 B segment X:1F5B..1F60, 0 readers
 * in b30s; work/analysis/91-the-ram-map.md), verbatim from src/ms2131s/ram_1e85.c.
 *
 * DIRECTIVES: LARGE C51VER(952). */

unsigned char xdata v_1e86 = 0;                 /* X:0x1F60, rec 50 */
unsigned char xdata v_1e85 = 0;                 /* X:0x1F5F, rec 51 */
unsigned char xdata gap_1e81[4];                /* X:0x1F5B..1F5E */
