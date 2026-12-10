/* GUESS: the S object usb_globals.c, common (work/link/b31s/groups.txt), data only as
 * src/ms2131/usb_globals.c. ?C_INITSEG records 24 to 46 (0 based) are its run: MS2131's
 * dwc to u_12b0 in their order, with the lib2027 branch's reenum_if_usb2 after stream_live
 * (record 31, the one 1) and the ms2131 branch's b_12a7, here unread_131f.
 *
 * DIRECTIVES: LARGE (work/link/b31s/groups.txt, data only, eliminates L14 mismatch). */
/* MEASURED ?XD?USB_GLOBALS is 0x118E..0x1B4F: records 42 and 25 at 0x118E and 0x118F, every
 * MOV DPTR,# and generic pointer into it (work/scratch/s14/V3/ug_xref.tsv; dwc = 01 11BC at
 * C:596A), and nothing addresses 0x1A48..0x1B4F directly; the next referenced byte, 0x1B50, is
 * _XDATA_GROUP_'s. S's addresses are MS2131's +0x0E to +0x10: dev_config is 42 bytes (MS2131
 * 27), reenum_if_usb2 is new before dev_asleep, MS2131's gap_12ac is gone, and record 35 lies
 * at 0x131F after init_1310 (MS2131's b_12a7 at 0x12A7). */
/* INFERRED layout names. C51 orders a module's variables by the sum of the name's characters
 * mod 127, on a tie the later first declaration first (work/analysis/91); dwc3.h and usb.h
 * declare their objects first. MS2131's names (src/ms2131/usb_globals.c) sort as the S image
 * but for record 35: named by its S address, the word in front only sets its order (96).
 * Objects no instruction reads keep MS2131's names by MS2131 address. */
/* INFERRED config_desc is the rest of the segment, 2048 bytes: usb_config_desc_load copies the
 * 1784 byte SuperSpeed configuration (cfg_desc_ss's wTotalLength, C:0C9D) into it. */
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

/* ?C_INITSEG records 24 to 46 */
struct dwc3 * xdata dwc = 0;                    /* 0x12B7 */
struct dev_cfg xdata dev_config = { 0 };        /* MEASURED 0x118F, 42 bytes */
unsigned char data usb_state = 0;
unsigned char xdata lpm_u1 = 0;                 /* 0x12C0 */
unsigned char xdata lpm_u2 = 0;                 /* 0x12C1 */
unsigned char xdata evt_ofs = 0;                /* 0x134F */
unsigned char xdata stream_live = 0;            /* 0x12B2 */
unsigned char xdata reenum_if_usb2 = 1;         /* 0x11BA */
unsigned char xdata b_12a5 = 0;                 /* 0x12B5 */
unsigned char xdata vs_halt_clear_again = 0;    /* 0x12BC */
unsigned char xdata b_12a6 = 0;                 /* 0x12B6 */
unsigned char xdata unread_131f = 0;            /* 0x131F, 96 */
unsigned char xdata init_1310 = 0;              /* 0x131E, 93 */
bit erase_pending = 0;
bit hid_only = 0;
unsigned char xdata hid_idle_4ms = 0;           /* 0x12B3 */
unsigned char xdata unused_11aa = 0;            /* 0x11B9 */
unsigned char xdata dat_12af = 0;               /* 0x12BD */
unsigned char xdata last_bus_evt = 0;           /* 0x118E */
#ifdef MS2131S_ZNXC006
/* INFERRED z6 places ?XD?RAM_1E8C at X:1189..118C (4 B), proving X:118D belongs to
 * ?XD?USB_GLOBALS (X:118D..1B4F) ahead of last_bus_evt (sum 21); pad_x118d sums to 16. */
unsigned char xdata pad_x118d;
#endif
unsigned char xdata dat_12ab = 0;               /* 0x12BA */
unsigned char xdata u_12b1 = 0;                 /* 0x12BF */
unsigned char xdata dat_12ad = 0;               /* 0x12BB */
unsigned char xdata u_12b0 = 0;                 /* 0x12BE */

struct setup_packet data setup;
unsigned char data cur_event[4];
unsigned char data evt_kind;
unsigned char data evt_ep_number;
unsigned char data evt_sub;
/* GUESS two unused DATA bytes at 0x18..0x19 so ?DT?USB_GLOBALS is 18 B and _DATA_GROUP_ fits
 * at 0x1A..0x1E (work/analysis/91). */
/* INFERRED layout name: unk_d18 sums to 126 mod 127, after evt_sub (125). */
unsigned char data unk_d18[2];
bit ep0_stall;

unsigned char xdata dev_asleep;                 /* 0x11BB */
struct dwc3 xdata dwc3_controller;              /* 0x11BC */
unsigned long idata * xdata evt_slot_ptr;       /* 0x12B4 */
/* The rest of a 64 byte feature report after cmd_buf. Declared before cmd_buf: both sum to
 * 85. */
unsigned char xdata hid_data_rest[56];          /* 0x12CA */
unsigned char xdata cmd_buf[8];                 /* 0x12C2 */
unsigned char xdata ep0_payload[28];            /* 0x1302 */
unsigned int xdata config_length;               /* 0x1320 */
unsigned char xdata gap_1313[7];                /* 0x1322 */
unsigned char xdata vs_probe[26];               /* 0x1329 */
unsigned char xdata var_1334[12];               /* 0x1343 */
unsigned char xdata config_desc[2048];          /* 0x1350 */
