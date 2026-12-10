/* GUESS: the S object lut_pad_spi_init.c, common (work/link/b31s/groups.txt). Members in
 * definition order; of them only those b31s-cal places EXACT, WEAK or RELOC
 * (work/decomp/b31s/cal.tsv), copied from src/ms2131 (lut_pad_spi_init.c). */
#include <absacc.h>
#include "ms213x_regs.h"

sfr P2 = 0xA0;
sfr P3 = 0xB0;
sbit spi_cs     = P2 ^ 2;       /* GPIO2; P2 is pin data (regmap.md 9, note 93 2.1) */
sbit spi_cs_dir = P3 ^ 2;       /* P3 its direction, 1 = input */

sfr SPIM_CFG  = 0xC7;
sfr SPIM_CMD  = 0xC8;           /* C8.7 is the done flag spi_flash_exchange polls */
sfr SPIM_CTRL = 0xCA;

#define SPIM_CFG_ON     0xD0    /* bits 7, 6, 4, as spi_master.c sets them; meaning unknown */
#define SPIM_CTRL_BURST 0xC0    /* mode bits 7:6, burst off at rest */
#define SPIM_CMD_NEXT   0xC0    /* the value spi_master.c writes after every word */

/* MEASURED C:7F95, 14 B. MS2131 lut_pad_spi_init.c:spi_flash_master_init */
/* MS2131 0xEEC9. GPIO2 high first, then the master's mode bits and command (ann_boot.md). */
void spi_flash_master_init(void)
{
    spi_cs_dir = 0;
    spi_cs = 1;
    SPIM_CFG |= SPIM_CFG_ON;
    SPIM_CTRL &= ~SPIM_CTRL_BURST;
    SPIM_CMD = SPIM_CMD_NEXT;
}
