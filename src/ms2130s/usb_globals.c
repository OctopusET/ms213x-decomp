/* GUESS: the MS2130S object usb_globals.c, common (work/link/b30s/groups.txt), data only.
 * ?C_INITSEG records 15..37 (0 based), verbatim from src/ms2131s/usb_globals.c.
 *
 * DIRECTIVES: LARGE C51VER(952). */
/* MEASURED ?XD?USB_GLOBALS is 0x118E..0x1B4F (2498 B, pinned at X:0x118E), ?DT?USB_GLOBALS is
 * 0x08..0x19 (18 B), and ?BI?USB_GLOBALS is 20.6..21.0 (3 bits: ep0_stall, hid_only,
 * erase_pending). */
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

/* ?C_INITSEG records 15 to 37 */
struct dwc3 * xdata dwc = 0;                    /* 0x12B7, rec 15 */
struct dev_cfg xdata dev_config = { 0 };        /* 0x118F, 42 B, rec 16 */
unsigned char data usb_state = 0;               /* D:0x10, rec 17 */
unsigned char xdata lpm_u1 = 0;                 /* 0x12C0, rec 18 */
unsigned char xdata lpm_u2 = 0;                 /* 0x12C1, rec 19 */
unsigned char xdata evt_ofs = 0;                /* 0x134F, rec 20 */
unsigned char xdata stream_live = 0;            /* 0x12B2, rec 21 */
unsigned char xdata reenum_if_usb2 = 1;         /* 0x11BA, rec 22 */
unsigned char xdata b_12a5 = 0;                 /* 0x12B5, rec 23 */
unsigned char xdata vs_halt_clear_again = 0;    /* 0x12BC, rec 24 */
unsigned char xdata b_12a6 = 0;                 /* 0x12B6, rec 25 */
unsigned char xdata unread_131f = 0;            /* 0x131F, rec 26 */
unsigned char xdata init_1310 = 0;              /* 0x131E, rec 27 */
bit erase_pending = 0;                          /* 21.0 (0x08), rec 28 */
bit hid_only = 0;                               /* 20.7 (0x07), rec 29 */
unsigned char xdata hid_idle_4ms = 0;           /* 0x12B3, rec 30 */
unsigned char xdata unused_11aa = 0;            /* 0x11B9, rec 31 */
unsigned char xdata dat_12af = 0;               /* 0x12BD, rec 32 */
unsigned char xdata last_bus_evt = 0;           /* 0x118E, rec 33 */
unsigned char xdata dat_12ab = 0;               /* 0x12BA, rec 34 */
unsigned char xdata u_12b1 = 0;                 /* 0x12BF, rec 35 */
unsigned char xdata dat_12ad = 0;               /* 0x12BB, rec 36 */
unsigned char xdata u_12b0 = 0;                 /* 0x12BE, rec 37 */

struct setup_packet data setup;                 /* D:0x08..0x0F */
unsigned char data cur_event[4];                /* D:0x11..0x14 */
unsigned char data evt_kind;                    /* D:0x15 */
unsigned char data evt_ep_number;               /* D:0x16 */
unsigned char data evt_sub;                     /* D:0x17 */
/* INFERRED layout name: unk_d18 sums to 126 mod 127, after evt_sub (125). */
unsigned char data unk_d18[2];                  /* D:0x18..0x19 */
bit ep0_stall;                                  /* 20.6 (0x06) */

unsigned char xdata dev_asleep;                 /* 0x11BB */
struct dwc3 xdata dwc3_controller;              /* 0x11BC */
unsigned long idata * xdata evt_slot_ptr;       /* 0x12B4 */
/* The rest of a 64 byte feature report after cmd_buf. Declared before cmd_buf: both sum to 85. */
unsigned char xdata hid_data_rest[56];          /* 0x12CA */
unsigned char xdata cmd_buf[8];                 /* 0x12C2 */
unsigned char xdata ep0_payload[28];            /* 0x1302 */
unsigned int xdata config_length;               /* 0x1320 */
unsigned char xdata gap_1313[7];                /* 0x1322 */
unsigned char xdata vs_probe[26];               /* 0x1329 */
unsigned char xdata var_1334[12];               /* 0x1343 */
unsigned char xdata config_desc[2048];          /* 0x1350 */
