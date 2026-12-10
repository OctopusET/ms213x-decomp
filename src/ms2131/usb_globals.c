/* MS2131 firmware, matching reconstruction: the USB globals.
 *
 * THE VENDOR'S MODULE. Data only: XDATA 0x118E..0x1949, DATA 0x08..0x1F and bits
 * 0x14..0x16, the state every USB module shares. ?C_INITSEG records 54 to 75 are one
 * module's run and cover all three spaces, so one module holds them. The run lies between
 * the T0 module's and fps_servo_timer1.c's, and the 3 bit BIT segment ties after
 * usb_app.c's (work/analysis/91). Several objects are named by one unrelated module only
 * (cmd_buf, hid_spi_adr, dwc3_controller, hid_idle_4ms, b_12a6, vs_halt_clear_again): a
 * globals file.
 *
 * LAYOUT. C51 orders a module's variables in each space by the sum of the name's
 * characters mod 127, ascending, on a tie the later declaration first (note 91). The first
 * declaration counts, so an extern in a header comes before any definition here. The names
 * are chosen to sort as the image's offsets do. Objects no instruction in the image reads
 * or writes (work/analysis/tables/rammap) are called by address, and what they are is
 * unknown; the word in front of the address only sets their order. b_12a6 is cleared by
 * the T0 module and never read. dwc3.h comes before usb.h: dwc3_controller and dev_asleep
 * both sum to 32. The definitions follow ?C_INITSEG's record order.
 *
 * config_desc is 1545 bytes, the rest of the segment: usb_config_desc_load copies the
 * 1304 byte SuperSpeed configuration into it, and nothing addresses 0x1541..0x1949 directly.
 *
 * DIRECTIVES: none, there is no code.
 */
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

/* ?C_INITSEG records 54 to 75 */
struct dwc3 * xdata dwc = 0;
struct dev_cfg xdata dev_config = { 0 };        /* dev_cfg_defaults fills it at boot */
unsigned char data usb_state = 0;
unsigned char xdata lpm_u1 = 0;
unsigned char xdata lpm_u2 = 0;
unsigned char xdata evt_ofs = 0;
unsigned char xdata stream_live = 0;
#ifdef MS2131_LIB2027
unsigned char xdata reenum_if_usb2 = 1;        /* lib: new, record after stream_live's */
#endif
unsigned char xdata b_12a5 = 0;
unsigned char xdata vs_halt_clear_again = 0;
unsigned char xdata b_12a6 = 0;
#ifndef MS2131_LIB2027
unsigned char xdata b_12a7 = 0;                 /* lib: gone, b_12a6 is at 0x12A8 */
#endif
unsigned char xdata init_1310 = 0;
bit erase_pending = 0;
bit hid_only = 0;
unsigned char xdata hid_idle_4ms = 0;
unsigned char xdata unused_11aa = 0;
unsigned char xdata dat_12af = 0;
unsigned char xdata last_bus_evt = 0;
unsigned char xdata gap_12ac;                   /* declared before dat_12ab: both sum to 67 */
unsigned char xdata dat_12ab = 0;
unsigned char xdata u_12b1 = 0;
unsigned char xdata dat_12ad = 0;
unsigned char xdata u_12b0 = 0;

struct setup_packet data setup;
unsigned char data cur_event[4];
unsigned char data evt_kind;
unsigned char data evt_ep_number;
unsigned char data evt_sub;
unsigned long data hid_spi_adr;                 /* hid_spi_adr, hid_spi_todo and unk_d18 sum */
unsigned int data hid_spi_todo;                 /* to 126: declared in reverse image order */
unsigned char data unk_d18[2];
bit ep0_stall;

unsigned char xdata dev_asleep;
struct dwc3 xdata dwc3_controller;
unsigned long idata * xdata evt_slot_ptr;
/* The rest of a 64 byte feature report after cmd_buf: hid_feature_out reads report 2's
 * wLength bytes into cmd_buf and flash_write takes 63 of them from cmd_buf + 1. Declared
 * before cmd_buf: both sum to 85. */
unsigned char xdata hid_data_rest[56];
unsigned char xdata cmd_buf[8];
unsigned char xdata ep0_payload[28];
unsigned int xdata config_length;
unsigned char xdata gap_1313[7];
unsigned char xdata vs_probe[26];
unsigned char xdata var_1334[12];
unsigned char xdata config_desc[1545];
