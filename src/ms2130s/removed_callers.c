/* GUESS: the MS2130S D13 caller in COMMON (work/link/b30s/groups.txt, src/ms2130s/origin.tsv,
 * work/plan/s-stage1/plan.md; 0 null slots in b30s). Slot 4 (_errdet_wrong_status, B0:8C70)
 * has 0 live cross-bank callers in b30s; LX51 REMOVEUNUSED deletes this caller while keeping
 * slot 4 for the live BANK0 callee. Copied from src/ms2131s/removed_callers.c. */

extern bit errdet_wrong_status(unsigned int error_val);

/* REMOVED BY THE LINKER, BY TABLE SLOT ONLY: slot 4, errdet_wrong_status (ms7200_drv_hdmi_rx.c),
 * live through its callers in bank 0. */
/* GUESS a caller outside bank 0 of slot 4. */
void dead_errdet_wrong_status(void)
{
    errdet_wrong_status(1);
}
