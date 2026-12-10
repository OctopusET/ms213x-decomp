/* GUESS: the D13 callers (plan 4.3): a table slot exists only when a caller outside the
 * callee's bank did. LX51 REMOVEUNUSED deleted these and their callees; which objects held
 * them is not in the bytes (work/link/b31s/groups.txt). */

extern void hdmirx_hpd_config(bit b_config, unsigned char *edid);

/* REMOVED BY THE LINKER, BY TABLE SLOT ONLY: slot 25, hdmirx_hpd_config (ms7200.c). */
/* GUESS a caller outside bank 0 of slot 25. */
void dead_hpd_config(void)
{
    hdmirx_hpd_config(1, 0);
}

extern void hd_tx_shell_null34(bit enable);

/* REMOVED BY THE LINKER, BY TABLE SLOT ONLY: slot 34, hd_tx_shell_null34 (hdmi_tx_ddc.c). */
/* GUESS a caller outside bank 0 of slot 34. */
void dead_null34(void)
{
    hd_tx_shell_null34(1);
}

extern void hd_tx_shell_null36(bit enable);

/* REMOVED BY THE LINKER, BY TABLE SLOT ONLY: slot 36, hd_tx_shell_null36 (hdmi_tx_ddc.c). */
/* GUESS a caller outside bank 0 of slot 36. */
void dead_null36(void)
{
    hd_tx_shell_null36(1);
}

extern bit errdet_wrong_status(unsigned int error_val);

/* REMOVED BY THE LINKER, BY TABLE SLOT ONLY: slot 4, errdet_wrong_status (ms7200_drv_hdmi_rx.c),
 * live through its callers in bank 0. */
/* GUESS a caller outside bank 0 of slot 4. */
void dead_errdet_wrong_status(void)
{
    errdet_wrong_status(1);
}
