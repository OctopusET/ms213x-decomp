/* MS2131 firmware, matching reconstruction: the HDCP 1.x receiver keys, loaded when the
 * P2.1 strap reads low.
 *
 * ONE MODULE OF THE ROUND 108 PARTITION (work/analysis/88-the-partition-map.md,
 * work/plan/r113/partition.tsv, unsorted/4971.c#EA02). Const placement in
 * work/analysis/91-the-ram-map.md; HDCP load path follows MS7200 SDK ms7200_hdmirx_hdcp_init:
 *
 *   0xEA02  hdcp_strap_load   27 bytes
 *
 * A module of its own: in frame_rate_mode.c's module c51partcheck finds M_37A0 both before
 * it (31 byte run, 0xE8D4 < 0xE950) and after it (27, 0xEA02 < 0xEA53).
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(8,SPEED), no REGFILE.
 * MEASURED:
 *   LARGE   the call writes hdcp_keys_set's second parameter (XDATA 0x1AA9) with MOVX;
 *           SMALL builds 22 bytes, COMPACT 26.
 *   SPEED   SIZE builds 23 bytes. OPTIMIZE 7 to 10 and OMF2 build the same.
 *   OMF2    makes ?CO?HDCP_STRAP class CONST: the 285 byte segment at 0xF486, KSV then keys,
 *           equal to the image.
 *
 * MS2131_LIB2027 (lib 0xEFFD, 19 bytes): the strap passes null pointers, and hdcp_keys_set
 * (hdmi_input.c) falls back to these same tables.
 */

#include "hdcp_keys.h"

sfr  P2 = 0xA0;
sbit strap_p2_1 = P2 ^ 1;       /* low: load the HDCP keys */

#ifndef MS2131_LIB2027 /* lib: hdmi_input.c's */
unsigned char code hdcp_ksv[5] = HDCP_KSV;      /* CODE 0xF486 */
unsigned char code hdcp_keys[280] = HDCP_KEYS;  /* CODE 0xF48B, to 0xF5A3 */
#endif

extern void hdcp_keys_set(unsigned char *ksv, unsigned char *keys); /* 0xE391 */

/* 0xEA02. With the strap low, hands the KSV and keys to hdcp_keys_set (hdmi_input.c), and so
 * to the SDK's ms7200_hdmirx_hdcp_init; with it high the receiver gets no keys. The KSV has
 * twenty ones, as an HDCP 1.x KSV must. */
#ifdef MS2131_LIB2027
/* lib: null pointers, the callee picks the built in keys */
void hdcp_strap_load(void)
{
    if (!strap_p2_1)
        hdcp_keys_set(0, 0);
}
#else
/* Non-lib build: passes the ?CO?HDCP_STRAP KSV and key tables directly. */
void hdcp_strap_load(void)
{
    if (!strap_p2_1)
        hdcp_keys_set(hdcp_ksv, hdcp_keys);
}
#endif
