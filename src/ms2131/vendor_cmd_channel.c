/* MS2131 firmware, matching reconstruction: the vendor command channel.
 *
 * THE VENDOR'S MODULE M_4754 (round 108 partition, work/analysis/88), nine functions and the
 * common block segment C51 lifts out of them:
 *
 *   0x9B3B  flash_read_stream    175 bytes
 *   0x2039  vendor_cmd_exec     1298
 *   0x80A4  hid_feature_out      251
 *   0x8296  host_sfr_write       241
 *   0x8387  host_sfr_read        241
 *   0x9063  hid_feature_in       182, and 0x9119, the 16 byte run lifted out of it
 *   0x92AD  flash_write_stream   193
 *   0xEF93  vendor_cmd_receive    13
 *   0xF056  ep0_send_status       10
 *   0x4754  Com, 565 bytes, 53 entries 0x4754..0x497F, every one at its own offset
 *
 * The 12 bytes of L?0179 (0x47DD, 5) and L?0180 (0x47E2, 7) are byte for byte the runtime
 * library's ?C?LLDXDATA at 0x145A (work/decomp/ms2131_v2/00-library.tsv), which has no
 * manifest row.
 *
 * WHAT IT DOES. A host writes an eight byte command block, cmd_buf[], and 0x2039 executes it:
 * opcode high nibble 1 writes N bytes to IDATA or XDATA, and the rest is a switch on the
 * whole opcode: memory peek and poke, 32 bit register read and write, serial master and PHY
 * 16 bit get and set, SFR read and write through 0x8387 and 0x8296, the paged word window,
 * SPI flash read, write, erase and size, the buffered read and write streams 0x9B3B and
 * 0x92AD, and a reset escape. The block arrives and leaves over HID class requests on
 * endpoint 0: 0x80A4 and 0x9063 are the feature report OUT and IN halves (wValue 0x0301 to
 * 0x0303), and 0xEF93 and 0xF056 are the SET_REPORT and GET_REPORT fallbacks, run the block
 * or hand it back. buf[0x4A..0x4C] is also read by 0xD617, pdec_get_4Kx2K_vic.c, which
 * names them as MS7200 registers 0x52..0x54.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, for every row.
 *   LARGE     under SMALL and COMPACT the unit does not fit and C51 emits no listing.
 *   9, SPEED  nine is where block extraction turns on (work/analysis/57); at 8 nothing is
 *             lifted, and OPTIMIZE(9,SIZE) makes 0x80A4 two bytes long. 10 and 11 are byte
 *             identical to 9.
 *   OMF2      under OMF51 C51 leaves an intra-segment jump width to the linker and reserves
 *             LJMP. The firmware takes SJMP at 0x240B, 0x24DF and 0x90AF, so without OMF2
 *             0x2039 builds 1300 bytes and 0x9063 199, each refused on the overrun.
 * 0x8296 and 0x8387 were recorded at CODE SMALL OPTIMIZE(8,SPEED) and match under every
 * setting tried: a switch over 23 SFRs has almost no register allocation to get wrong.
 *
 * SCAFFOLDING: NONE. Every function is firmware at its own address, and the segment comes
 * out whole with no stand-in.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, AND WHY.
 *
 *   flash_read_stream stands FIRST, out of image order. Source order decides which run C51
 *       extracts first and so where block boundaries fall.
 *       MEASURED: over all 120 orders of the earlier five function unit (0x2039 0x80A4
 *       0x9063 0x92AD 0x9B3B), only those with 0x9B3B ahead of 0x2039 split the pointer read
 *       blocks where the firmware does.
 *       MEASURED: in this file, with 0x2039 ahead of 0x9B3B the segment no longer occurs
 *       whole at 0x4754, and 0x490E and 0x491D come out in each other's slots.
 *       work/analysis/39 and 72.
 *   The 24 bit address decode is written out six times in vendor_cmd_exec as a multiply
 *       chain, not once as a helper and not as a shifted expression. The image holds six
 *       LCALL 0x4754 inside 0x2039 (0x23DD 0x240D 0x24B5 0x24D0 0x24E1 0x2505), and 0x4754
 *       is the 131 byte run, falling into 0x47C3, that C51 lifts out of six inline copies.
 *       MEASURED: a static helper re-extracts inside itself into five blocks, and the
 *       shifted form makes 0x4754 diverge at offset 9. So the vendor wrote it inline.
 *   The flash write stream's statics are initialised to 0 and named to sort into the
 *       image's layout. See the note at wfill.
 *   Case 0xB5 writes its closing read of *ptr in each arm, and case 0xFC assigns the flag
 *       in both arms. Both are noted at the site.
 *   The SFR switches keep their unsorted case order. C51 lays case bodies out in source
 *       order and sorts only the ?C?CCASE table, so the order is recoverable from the image
 *       and is evidence, not style.
 *
 * FIRMWARE, NOT TRANSCRIPTION SLIPS: case 0xB9 calls serm_read16 twice and keeps the second;
 * the 0xB5 register windows read the same byte twice around four _nop_(); hid_feature_in
 * advances hid_spi_adr by hid_spi_todo after clearing it, so the address never moves in
 * those arms.
 *
 * NAMES. Callee names are the manifest's, so the oracle can prove each call by where the
 * firmware aims it. Naming evidence for this file:
 *   setup        the endpoint 0 setup packet at DATA 0x08: wValue at 0x0A, wLength at
 *                0x0E. wValue 0x0301..0x0303 is HID type 3 (Feature), report id 1..3
 *   cmd_buf[]    XDATA 0x12B4, the generic pointer the 0x48EA block loads; the switch reads
 *                cmd_buf[0] and every case its arguments from cmd_buf[1] upwards
 *   REENUM_FLAG  0x7F02 is written 1 from the 0xDD 0xFF 0x5A escape and from case 0xFC
 *   hid_only     bit 0x15: while it is set usb_config_desc_load (usb_uvc_stream.c) loads
 *                the HID only configuration 0x025B, and the HID requests to that
 *                interface are served (usb_ep0_control.c, hid_class_request.c,
 *                hid_set_report.c). Case 0xFC sets it from cmd_buf[1]
 *   erase_pending  bit 0x16: case 0xFF raises it, housekeeping_pass erases the chip and
 *                clears it (housekeeping_and_timer0.c), case 0xFD reads it back
 */

#include <intrins.h>
#include "ms213x.h"
#include "usb.h"

#define XB(a)   (*(unsigned char xdata *)(a))

/* 0x7F02, written 1 to have housekeeping_pass re-enumerate USB. */
#define REENUM_FLAG 0x7f02

/* Opcodes, cmd_buf[0]. The names are the MS91xx host driver's (usb_device_hid.h,
 * work/analysis/93-the-ms91xx-host-driver.md section 1; host tool usage in
 * work/analysis/vendortool.md section 4). The vendor header has no name for 0x1n, 0xE7,
 * 0xF4, 0xFC, 0xFD and 0xFF, only for 0x12..0x15 (WRITE_TWO_BYTES..WRITE_FIVE_BYTES). */
#define HID_OP_WRITE_N_BYTES            0x10    /* 0x1n: write n bytes to IDATA (aH=0) or XDATA */
#define HID_OP_READ_DATA                0xB5    /* aH aL -> 4B at [3..6] (IDATA if aH=0, else XDATA) */
#define HID_OP_WRITE_ONE_BYTE           0xB6    /* aH aL d (IDATA/XDATA; DD FF 5A sets REENUM_FLAG) */
#define HID_OP_READ_USB3_REG            0xB7    /* sel aH aL -> d32 LE [4..7] (sel 0: win A, !0: B) */
#define HID_OP_WRITE_USB3_REG           0xB8    /* sel aH aL d32 LE [4..7] (sel 0: win A, !0: B) */
#define HID_OP_READ_HDMI_PHY_REG        0xB9    /* sel reg -> d16 LE [3..4] (0: PHY E2C8, !0: serm) */
#define HID_OP_WRITE_HDMI_PHY_REG       0xBA    /* sel reg d16 LE [3..4] (0: PHY E2C8, !0: serm) */
#define HID_OP_READ_SFR_DATA            0xC5    /* sfr -> val at [2] (23-SFR whitelist) */
#define HID_OP_WRITE_SFR_DATA           0xC6    /* sfr val (23-SFR whitelist) */
#define HID_OP_READ_SDRAM_DATA          0xD5    /* idx24 BE -> 2 words at [0..7] (0xF057/58 window) */
#define HID_OP_WRITE_SDRAM_DATA         0xD6    /* idx24 BE, word at [4..7] (0xF057/58 window) */
#define HID_OP_BULK_ARM                 0xE7    /* a31..a0 BE, len16 BE: arm HID report 2/3 flash IO */
#define HID_OP_FLASH_SIZE               0xF4    /* -> [1]=0xF4, flash bytes BE32 at [2..5] */
#define HID_OP_READ_FLASH_EIGHT_BYTES   0xF5    /* a23..a0 BE -> 8 flash bytes over [0..7] */
#define HID_OP_WRITE_FLASH_ONE_BYTE     0xF6    /* a23..a0 BE, d at [4]: write 1 flash byte */
#define HID_OP_WRITE_FLASH_FOUR_BYTES   0x34    /* a23..a0 BE, d[4] at [4..7]: write 4 flash bytes */
#define HID_OP_READ_FLASH_BURST         0xF7    /* sub 1: flash->buf (4K), sub 0: buf[ofs..+7]->cmd */
#define HID_OP_WRITE_FLASH_BURST        0xF8    /* sub 1: open write win, sub 0: push 6B & flush */
#define HID_OP_ERASE_FLASH_ONE_SECTION  0xFB    /* a23..a0 BE: 4K sector erase, fallback 64K/32K */
#define HID_OP_HID_ONLY_SET             0xFC    /* flag: enter HID-only upgrade mode + re-enumerate */
#define HID_OP_ERASE_PENDING_GET        0xFD    /* -> [1]=0xFD, [2]=erase_pending (0 = idle/done) */
#define HID_OP_ERASE_FLASH_ALL          0xFE    /* immediate checked chip erase (0xC7 / 0x60) */
#define HID_OP_ERASE_PENDING_SET        0xFF    /* defer chip erase to housekeeping_pass */

/* HID_OP_WRITE_ONE_BYTE of 0x5A to XDATA 0xDDFF sets REENUM_FLAG instead. */
#define REENUM_KEY_HI    0xDD
#define REENUM_KEY_LO    0xFF
#define REENUM_KEY_VAL   0x5A

/* A byte write to XDATA 0xF202 lands on 0xD002 instead. Why is unknown: no other code names
 * either address. */
#define ALIAS_HI        0xF2
#define ALIAS_LO        0x02
#define ALIAS_TO_HI     0xD0

/* HID_OP_READ_DATA returns this many bytes, cmd_buf[3..6]; the driver's
 * MS9132_HID_OP_XDATA_READ_MAX_CNT. */
#define READ_DATA_LEN   4

/* HID_OP_WRITE_N_BYTES opcode nibble masks, cmd_buf size, and 4-byte flash write count. */
#define HID_OP_HI_NIBBLE        0xF0
#define HID_OP_LO_NIBBLE        0x0F
#define CMD_BUF_LEN             8
#define WRITE_FLASH_FOUR_LEN    4

/* HID_OP_READ_DATA special XDATA address windows: 0xF800..0xF83F and 0xF300..0xF4FF are
 * double-read; 0xExxx is 32-bit word-aligned register space. */
#define XDATA_DOUBLE_F8_HI      0xF8
#define XDATA_DOUBLE_F8_END     0x40
#define XDATA_DOUBLE_LO         0xF300
#define XDATA_DOUBLE_HI         0xF500
#define XDATA_32BIT_MASK        0xF0
#define XDATA_32BIT_PAGE        0xE0
#define XDATA_WORD_OFF_MASK     3

/* HID_OP_WRITE_FLASH_BURST carries this many payload bytes, cmd_buf[2..7]. */
#define BURST_CHUNK     6

/* Report 2's data stage: 63 payload bytes after the report ID. */
#define HID_LONG_LEN    63

/* The vendor command block the host writes and every case reads, XDATA 0x12B4. */
extern unsigned char xdata cmd_buf[8];

/* The endpoint 0 burst loops, directions fixed by their window B addresses in
 * sfr_reg_window.c: 0xE54F writes (0xFD00, device to host), 0xDEFC and 0xDFB6 read (0xFB00
 * and 0x0000, host to device). */
extern void portb_read_block_0(unsigned int len_0, unsigned char *dst_0); /* 0xDFB6 */
extern void flash_read_if_any(unsigned long addr, unsigned int len);    /* 0xE727 */

extern void hw_store_b(unsigned int addr, unsigned long wp);            /* 0xE814 */
extern unsigned int  serm_read16(unsigned char cmd);                    /* 0xB749 */
extern unsigned int  phy_read(unsigned char addr);                      /* 0x5FB4 */
extern void serm_write16_muxed(unsigned char reg, unsigned int val);    /* 0xC2B7 */
extern void phy_reg_write(unsigned char addr, unsigned int val);        /* 0x72B3 */
extern void winWordRead(unsigned long index, unsigned char *dst);       /* 0xB8FB */
extern void winWordWrite(unsigned long index, unsigned char *src);      /* 0xB966 */
extern unsigned long spi_flash_size_bytes(void);                        /* 0xB1E0 */
extern unsigned char flash_erase_sector_checked(unsigned long addr);    /* 0xB2D1 */
extern unsigned char flash_erase_block_checked(unsigned long addr);     /* 0x94EA */
extern void cmd_unknown(unsigned char volatile *buf);                   /* 0xF0E9 */

/* SFR addresses whitelisted by HID_OP_READ_SFR_DATA / HID_OP_WRITE_SFR_DATA (0xC5/0xC6;
 * work/scripts/ms213x-names.tsv, work/analysis/93-the-ms91xx-host-driver.md 2.1). */
#define SFR_ADDR_P0         0x80
#define SFR_ADDR_TCON       0x88
#define SFR_ADDR_TMOD       0x89
#define SFR_ADDR_8E         0x8E
#define SFR_ADDR_P1         0x90
#define SFR_ADDR_SCON       0x98
#define SFR_ADDR_SBUF       0x99
#define SFR_ADDR_P2         0xA0
#define SFR_ADDR_P1_CFG     0xA1
#define SFR_ADDR_A2         0xA2
#define SFR_ADDR_AA         0xAA
#define SFR_ADDR_P3         0xB0
#define SFR_ADDR_P3_CFG     0xB1
#define SFR_ADDR_B2         0xB2
#define SFR_ADDR_BA         0xBA
#define SFR_ADDR_T1_BC      0xBC
#define SFR_ADDR_T1_BD      0xBD
#define SFR_ADDR_T1_BE      0xBE
#define SFR_ADDR_T1_BF      0xBF
#define SFR_ADDR_SPIM_CFG   0xC7
#define SFR_ADDR_SPIM_CMD   0xC8
#define SFR_ADDR_SPIM_DATA  0xC9
#define SFR_ADDR_SPIM_CTRL  0xCA

/* SFR 0x8E brackets the paged word cases: bits 0..2 set around the transfer, 1..2 cleared
 * after it. Unproven reading: the DS80C320's CKCON sits at 0x8E with the MOVX stretch in
 * bits 2..0, and 0x01, its reset value, is what 0x8E reads live (work/hw/ms2131_*_SFR.bin),
 * so the window would be read at the longest stretch. */
sfr SFR_8E  = SFR_ADDR_8E;
#define SFR_8E_WINDOW_SET   0x07
#define SFR_8E_WINDOW_CLR   0xF9

/* The 23 SFRs the host may read and write via 0xC5/0xC6 (work/scripts/ms213x-names.tsv,
 * work/analysis/93-the-ms91xx-host-driver.md 2.1). 0xC7..0xCA are the SPI master
 * (spi_master.c), 0xBC..0xBF timer 1's 32-bit reload (cpu_clock.c). */
sfr P0      = SFR_ADDR_P0;      /* MCS-51 port 0 pin data (lib P0.0/0.1 sink DDC) */
sfr TCON    = SFR_ADDR_TCON;    /* MCS-51 timer/external-int control */
sfr TMOD    = SFR_ADDR_TMOD;    /* MCS-51 timer mode */
sfr P1      = SFR_ADDR_P1;      /* MCS-51 port 1 direction (1 = input; lib sink DDC) */
sfr SCON    = SFR_ADDR_SCON;    /* MCS-51 UART serial control */
sfr SBUF    = SFR_ADDR_SBUF;    /* MCS-51 UART serial data buffer */
sfr P2      = SFR_ADDR_P2;      /* MCS-51 port 2 pin data (P2.2 SPI CS#, P2.3/2.4 I2C) */
sfr P1_CFG  = SFR_ADDR_P1_CFG;  /* P0/P1 per-pin config (pull-up reading unproven) */
sfr SFR_A2  = SFR_ADDR_A2;      /* vendor SFR, meaning unknown */
sfr SFR_AA  = SFR_ADDR_AA;      /* vendor SFR, meaning unknown */
sfr P3      = SFR_ADDR_P3;      /* MCS-51 port 3 direction (1 = input; P3.2 SPI, P3.3/3.4 I2C) */
sfr P3_CFG  = SFR_ADDR_P3_CFG;  /* P2/P3 per-pin config (pull-up reading unproven) */
sfr SFR_B2  = SFR_ADDR_B2;      /* vendor SFR, meaning unknown */
sfr SFR_BA  = SFR_ADDR_BA;      /* vendor SFR, meaning unknown */
sfr T1_BC   = SFR_ADDR_T1_BC;   /* Timer 1 32-bit reload byte 0 (LSB) */
sfr T1_BD   = SFR_ADDR_T1_BD;   /* Timer 1 32-bit reload byte 1 */
sfr T1_BE   = SFR_ADDR_T1_BE;   /* Timer 1 32-bit reload byte 2 */
sfr T1_BF   = SFR_ADDR_T1_BF;   /* Timer 1 32-bit reload byte 3 (MSB) */
sfr SPIM_CFG  = SFR_ADDR_SPIM_CFG;  /* SPI master config (host 0xD1, fw |= 0xD0; bits unknown) */
sfr SPIM_CMD  = SFR_ADDR_SPIM_CMD;  /* SPI master cmd/status (bit 7 done, 0xC0 ack/next) */
sfr SPIM_DATA = SFR_ADDR_SPIM_DATA; /* SPI master TX/RX data shift register */
sfr SPIM_CTRL = SFR_ADDR_SPIM_CTRL; /* SPI master burst mode bits 7:6 (0xC0 burst, 0x00 off) */

/* The endpoint 0 setup packet, and the transfer state case 0xE7 arms and the HID halves
 * walk: hid_spi_todo bytes left at hid_spi_adr. */
extern unsigned int  data hid_spi_todo;     /* 0x1A, usb_globals.c */
extern unsigned long data hid_spi_adr;      /* 0x1C */

/* The module's own xdata: the staging buffer, how far it is filled, where it goes in flash
 * and how long the transfer is.
 *
 * ?C_INITSEG records 109..111 zero 0x0000 (int), 0x0002 (long) and 0x0006 (int): three
 * initialised objects, as C51 emits one record per object. The names set the layout (note
 * 91, name sum mod 127): wfill 34, wdest 43, wlen 57, buf 63 put them at 0x0000, 0x0002,
 * 0x0006, 0x0008, and the records follow declaration order.
 * At 0x9355 the firmware walks from wfill into wdest with a bare INC DPTR.
 * MEASURED: C51 walks across separate statics when they are adjacent in its own layout; with
 * wdest elsewhere it reloads MOV DPTR and 0x92AD comes out two bytes long. */
static unsigned int  wfill = 0;
static unsigned long wdest = 0;
static unsigned int  wlen = 0;
static unsigned char buf[4096];

void vendor_cmd_exec(void);
void host_sfr_write(void);
void host_sfr_read(void);
void flash_write_stream(void);

/* ------------------------------------------------------------------ 0x9B3B, 175 bytes
 * Buffered flash read, the mirror of 0x92AD: cmd_buf[1] non zero fills the buffer from flash,
 * cmd_buf[1] zero hands back eight bytes of it at the offset the same field carries. */
void flash_read_stream(void)
{
    unsigned char i;
    unsigned long addr;
    unsigned int  n;

    i = 0;
    addr = 0;
    n = 0;
    n = cmd_buf[5];
    n = n * 256 + cmd_buf[6];
    if (cmd_buf[1] != 0) {
        n = n > sizeof buf ? sizeof buf : n;
        addr = cmd_buf[2];
        addr = addr * 256 + cmd_buf[3];
        addr = addr * 256 + cmd_buf[4];
        spi_read(addr, n, buf);
    } else {
        for (i = 0; i != 8; i++)        /* the whole of cmd_buf */
            cmd_buf[i] = buf[n + i];
    }
}

/* ------------------------------------------------------------------ 0x2039, 1298 bytes
 * The command executor. cmd_buf[0] is the opcode, cmd_buf[1..7] its arguments, and the reply is
 * written back over the same eight bytes.
 *
 *   0x1n        write n bytes. cmd_buf[1] zero means IDATA at cmd_buf[2], otherwise XDATA at
 *               cmd_buf[1]:cmd_buf[2]. Not a switch case: the high nibble is tested first.
 *   0xB5 0xB6   read four / write one, same IDATA-or-XDATA split
 *   0xB7 0xB8   32 bit register read / write, cmd_buf[1] picks which of the two spaces
 *   0xB9 0xBA   serial master or PHY 16 bit get / set, cmd_buf[1] picks the serial master
 *   0xC5 0xC6   SFR read / write, SFR number in cmd_buf[1], value in cmd_buf[2]
 *   0xD5 0xD6   paged word window read two words / write one, bracketed by SFR 0x8E
 *   0xE7        arm a bulk transfer: 32 bit flash address and 16 bit count for the HID
 *               feature report halves
 *   0xF4        report the flash size, big endian into cmd_buf[2..5]
 *   0xF5        flash read 8 bytes at the 24 bit address in cmd_buf[1..3]
 *   0xF6 0x34   flash write 1 / 4 bytes at the same address
 *   0xF7 0xF8   the buffered read and write streams
 *   0xFB        sector erase at the address, then a block erase when that returns non zero
 *   0xFC        set hid_only from cmd_buf[1]; set from clear, also set REENUM_FLAG
 *   0xFD        report erase_pending in cmd_buf[2]
 *   0xFE        chip erase now
 *   0xFF        raise erase_pending: housekeeping_pass erases the chip later
 *
 * Each case notes its arguments from cmd_buf[1] on and, after ->, where its reply goes. sel
 * is the cmd_buf[1] that picks one of two spaces.
 */
void vendor_cmd_exec(void)
{
    unsigned long addr;
    unsigned long value;
    unsigned char i;
    unsigned char xdata *ptr;
    unsigned char idata *ip;
    unsigned long size;
    unsigned char n;

    i = 0;
    n = 0;
    size = 0;

    /* Opcodes 0x10..0x1F: write low-nibble count from cmd_buf[3..]. Only n=2..5 fit in the
     * 8-byte block (MS91xx WRITE_TWO..FIVE_BYTES); n>=6 reads past cmd_buf[7] (note 93). */
    if ((cmd_buf[0] & HID_OP_HI_NIBBLE) == HID_OP_WRITE_N_BYTES) {
        n = cmd_buf[0] & HID_OP_LO_NIBBLE;
        if (cmd_buf[1] == 0) {
            ip = (unsigned char idata *)cmd_buf[2];
            i = 0;
            while (i < n) {
                *ip = cmd_buf[3 + i];
                ip++;
                i++;
            }
            return;
        }
        if (cmd_buf[1] == ALIAS_HI && cmd_buf[2] == ALIAS_LO)
            cmd_buf[1] = ALIAS_TO_HI;
        ptr = (unsigned char xdata *)(((unsigned int)cmd_buf[1] << 8) | cmd_buf[2]);
        i = 0;
        while (i < n) {
            *ptr = cmd_buf[3 + i];
            ptr++;
            i++;
        }
        return;
    }

    switch (cmd_buf[0]) {
    case HID_OP_READ_DATA:                 /* aH aL -> d[4] at [3..6] */
        if (cmd_buf[1] == 0) {
            ip = (unsigned char idata *)cmd_buf[2];
            i = 0;
            while (i < READ_DATA_LEN) {
                cmd_buf[3 + i] = *ip;
                ip++;
                i++;
            }
            return;
        }
        ptr = (unsigned char xdata *)(((unsigned int)cmd_buf[1] << 8) | cmd_buf[2]);
        /* Two ranges are read twice and return one byte; why is unknown. */
        if (cmd_buf[1] == XDATA_DOUBLE_F8_HI && cmd_buf[2] < XDATA_DOUBLE_F8_END) { /* 0xF800..0xF83F */
            cmd_buf[3] = *ptr;
            _nop_();
            _nop_();
            _nop_();
            _nop_();
            cmd_buf[3] = *ptr;
            return;
        }
        if ((unsigned int)ptr >= XDATA_DOUBLE_LO && (unsigned int)ptr < XDATA_DOUBLE_HI) { /* 0xF300..0xF4FF */
            cmd_buf[3] = *ptr;
            spin2(1);
            cmd_buf[3] = *ptr;
            return;
        }
        /* A 0xExxx register is 32 bits wide and only readable from its word base, so an
         * unaligned request reads the base first and then the byte asked for. The closing
         * read of *ptr is written out in each arm rather than once after the chain: with
         * it inside, the arm holds ptr in R6:R7 across the aligned read and C51 merges the
         * three tails onto 0x4906. Hoisted out, the merge point has ptr in no register and
         * the block starts five bytes earlier, at 0x48FD. */
        if ((cmd_buf[1] & XDATA_32BIT_MASK) == XDATA_32BIT_PAGE) {
            if ((cmd_buf[2] & XDATA_WORD_OFF_MASK) == 0) {    /* byte offset within the word */
                cmd_buf[3] = *ptr;
                _nop_();
                _nop_();
                _nop_();
                _nop_();
                i = 0;
                while (i < READ_DATA_LEN) {
                    cmd_buf[3 + i] = *ptr;
                    ptr++;
                    i++;
                }
                return;
            }
            if ((cmd_buf[2] & XDATA_WORD_OFF_MASK) == 1) {
                cmd_buf[3] = ptr[-1];
                _nop_();
                _nop_();
                _nop_();
                _nop_();
                cmd_buf[3] = ptr[-1];
                cmd_buf[3] = *ptr;
            } else if ((cmd_buf[2] & XDATA_WORD_OFF_MASK) == 2) {
                cmd_buf[3] = ptr[-2];
                _nop_();
                _nop_();
                _nop_();
                _nop_();
                cmd_buf[3] = ptr[-2];
                cmd_buf[3] = *ptr;
            } else {
                cmd_buf[3] = ptr[-3];
                _nop_();
                _nop_();
                _nop_();
                _nop_();
                cmd_buf[3] = ptr[-3];
                cmd_buf[3] = *ptr;
            }
            return;
        }
        i = 0;
        while (i < READ_DATA_LEN) {
            cmd_buf[3 + i] = *ptr;
            ptr++;
            i++;
        }
        return;

    case HID_OP_WRITE_ONE_BYTE:            /* aH aL d */
        if (cmd_buf[1] == 0) {
            ip = (unsigned char idata *)cmd_buf[2];
            *ip = cmd_buf[3];
            return;
        }
        if (cmd_buf[1] == REENUM_KEY_HI && cmd_buf[2] == REENUM_KEY_LO
            && cmd_buf[3] == REENUM_KEY_VAL) {
            XB(REENUM_FLAG) = 1;
            return;
        }
        if (cmd_buf[1] == ALIAS_HI && cmd_buf[2] == ALIAS_LO)
            cmd_buf[1] = ALIAS_TO_HI;
        ptr = (unsigned char xdata *)(((unsigned int)cmd_buf[1] << 8) | cmd_buf[2]);
        *ptr = cmd_buf[3];
        return;

    case HID_OP_READ_USB3_REG:             /* sel aH aL -> d32 LE at [4..7] */
        addr = ((unsigned int)cmd_buf[2] << 8) | cmd_buf[3];
        if (cmd_buf[1] != 0)
            value = portb_read32((unsigned int)addr);   /* window B (0xD9..0xDE) */
        else
            value = reg_read32_b((unsigned int)addr);   /* window A (0xD1..0xD6) */
        cmd_buf[4] = value;
        cmd_buf[5] = value >> 8;
        cmd_buf[6] = value >> 16;
        cmd_buf[7] = value >> 24;
        return;

    case HID_OP_WRITE_USB3_REG:            /* sel aH aL d32 LE */
        addr = ((unsigned int)cmd_buf[2] << 8) | cmd_buf[3];
        value = cmd_buf[4] | ((unsigned long)cmd_buf[5] << 8) |
                ((unsigned long)cmd_buf[6] << 16) | ((unsigned long)cmd_buf[7] << 24);
        if (cmd_buf[1] != 0)
            hw_store_b((unsigned int)addr, value);      /* window B (0xD9..0xDE) */
        else
            reg_write32_b((unsigned int)addr, value);   /* window A (0xD1..0xD6) */
        return;

    case HID_OP_READ_HDMI_PHY_REG:         /* sel reg -> d16 LE at [3..4] */
        if (cmd_buf[1] != 0) {
            value = serm_read16(cmd_buf[2]);            /* serial master 0xFDE0 (read twice) */
            value = serm_read16(cmd_buf[2]);
        } else {
            value = phy_read(cmd_buf[2]);               /* HDMI RX PHY I2CM 0xE2C8 */
        }
        cmd_buf[3] = value;
        cmd_buf[4] = value >> 8;
        return;

    case HID_OP_WRITE_HDMI_PHY_REG:        /* sel reg d16 LE */
        value = ((unsigned int)cmd_buf[4] << 8) | cmd_buf[3];
        if (cmd_buf[1] != 0)
            serm_write16_muxed(cmd_buf[2], (unsigned int)value); /* serial master 0xFDE0 */
        else
            phy_reg_write(cmd_buf[2], (unsigned int)value);      /* HDMI RX PHY I2CM 0xE2C8 */
        return;

    case HID_OP_READ_SFR_DATA:             /* sfr -> d at [2] */
        host_sfr_read();
        return;

    case HID_OP_WRITE_SFR_DATA:            /* sfr d */
        host_sfr_write();
        return;

    case HID_OP_READ_SDRAM_DATA:           /* word index a23..a0 -> two words at [0..7] */
        addr = cmd_buf[1];
        addr = addr * 256 + cmd_buf[2];
        addr = addr * 256 + cmd_buf[3];
        SFR_8E |= SFR_8E_WINDOW_SET;
        winWordRead(addr, cmd_buf);
        winWordRead(addr + 1, &cmd_buf[4]);
        SFR_8E &= SFR_8E_WINDOW_CLR;
        return;

    case HID_OP_WRITE_SDRAM_DATA:          /* word index a23..a0, word at [4..7] */
        addr = cmd_buf[1];
        addr = addr * 256 + cmd_buf[2];
        addr = addr * 256 + cmd_buf[3];
        SFR_8E |= SFR_8E_WINDOW_SET;
        winWordWrite(addr, &cmd_buf[4]);
        SFR_8E &= SFR_8E_WINDOW_CLR;
        return;

    case HID_OP_BULK_ARM:                  /* flash a31..a0, count c15..c0, all BE */
        hid_spi_adr = ((unsigned long)cmd_buf[1] << 24) | ((unsigned long)cmd_buf[2] << 16) |
                 ((unsigned int)cmd_buf[3] << 8) | cmd_buf[4];
        hid_spi_todo = ((unsigned int)cmd_buf[5] << 8) | cmd_buf[6];
        return;

    case HID_OP_FLASH_SIZE:                /* -> op, size32 BE at [2..5] */
        hid_spi_todo = 0;
        cmd_buf[1] = HID_OP_FLASH_SIZE;
        size = spi_flash_size_bytes();
        cmd_buf[5] = size;
        cmd_buf[4] = size >> 8;
        cmd_buf[3] = size >> 16;
        cmd_buf[2] = size >> 24;
        return;

    case HID_OP_READ_FLASH_EIGHT_BYTES:    /* a23..a0 BE -> d[8] over the block */
        addr = cmd_buf[1];
        addr = addr * 256 + cmd_buf[2];
        addr = addr * 256 + cmd_buf[3];
        spi_read(addr, sizeof cmd_buf, cmd_buf);
        return;

    case HID_OP_WRITE_FLASH_ONE_BYTE:      /* a23..a0 BE, d at [4] */
        addr = cmd_buf[1];
        addr = addr * 256 + cmd_buf[2];
        addr = addr * 256 + cmd_buf[3];
        flash_write(addr, 1, &cmd_buf[4]);
        return;

    case HID_OP_WRITE_FLASH_FOUR_BYTES:    /* a23..a0 BE, d[4] at [4..7] */
        addr = cmd_buf[1];
        addr = addr * 256 + cmd_buf[2];
        addr = addr * 256 + cmd_buf[3];
        flash_write(addr, WRITE_FLASH_FOUR_LEN, &cmd_buf[4]);
        return;

    case HID_OP_READ_FLASH_BURST:
        flash_read_stream();
        return;

    case HID_OP_WRITE_FLASH_BURST:
        flash_write_stream();
        return;

    case HID_OP_ERASE_FLASH_ONE_SECTION:   /* a23..a0 BE */
        addr = cmd_buf[1];
        addr = addr * 256 + cmd_buf[2];
        addr = addr * 256 + cmd_buf[3];
        if (flash_erase_sector_checked(addr) != 0)
            flash_erase_block_checked(addr);
        return;

    /* Set from clear, the mode also takes a re-enumeration: housekeeping_pass calls
     * usb_reenumerate on REENUM_FLAG. The flag is assigned in both arms from the same value,
     * which is why C51 computes it before the branch: bit = char is ADD A,#0FFH and MOV
     * bit,C, while bit = (char != 0) is a compare and two jumps and does not hoist. */
    case HID_OP_HID_ONLY_SET:              /* flag */
        if (!hid_only) {
            hid_only = cmd_buf[1];
            XB(REENUM_FLAG) = 1;
        } else {
            hid_only = cmd_buf[1];
        }
        return;

    case HID_OP_ERASE_PENDING_GET:         /* -> op, flag at [2] */
        cmd_buf[1] = HID_OP_ERASE_PENDING_GET;
        cmd_buf[2] = erase_pending;
        hid_spi_todo = 0;
        return;

    case HID_OP_ERASE_FLASH_ALL:
        flash_erase_chip_checked();
        return;

    case HID_OP_ERASE_PENDING_SET:
        erase_pending = 1;
        return;

    default:
        cmd_unknown(cmd_buf);
        return;
    }
}

/* ------------------------------------------------------------------ 0x80A4, 251 bytes
 * The OUT half: the host has written a feature report, so take its payload. Report 1 is a
 * command, run at once; any other report is flash write data for hid_spi_adr, hid_spi_todo
 * bytes left. Byte 0 of every data stage is the report ID, hence the + 1 and [1]. */
void hid_feature_out(void)
{
    unsigned char i;

    if (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_CMD)) {
        portb_read_block_fb(1 + sizeof cmd_buf, cmd_buf);
        for (i = 0; i < CMD_BUF_LEN; i++)
            cmd_buf[i] = cmd_buf[i + 1];
        vendor_cmd_exec();
    } else if (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_LONG)) {
        portb_read_block_0(setup.wLength, cmd_buf);
        if (hid_spi_todo < setup.wLength) {
            flash_write(hid_spi_adr, hid_spi_todo, &cmd_buf[1]);
            hid_spi_adr += hid_spi_todo;
            hid_spi_todo = 0;
        } else {
            flash_write(hid_spi_adr, HID_LONG_LEN, &cmd_buf[1]);
            hid_spi_todo -= HID_LONG_LEN;
            hid_spi_adr += HID_LONG_LEN;
        }
    } else if (hid_spi_todo < setup.wLength) {
        portb_read_block_0(hid_spi_todo + 1, buf);
        flash_write(hid_spi_adr, hid_spi_todo, &buf[1]);
        hid_spi_adr += hid_spi_todo;
        hid_spi_todo = 0;
    } else {
        portb_read_block_0(setup.wLength, buf);
        flash_write(hid_spi_adr, setup.wLength - 1, &buf[1]);
        hid_spi_adr += setup.wLength - 1;
        hid_spi_todo -= setup.wLength - 1;
    }
}

/* ------------------------------------------------------------------ 0x8296, 241 bytes
 * HID_OP_WRITE_SFR_DATA: write cmd_buf[2] into the SFR numbered cmd_buf[1]. An SFR has no
 * indirect access, so each one the host may reach is a case; the labels are SFR numbers
 * (work/scripts/ms213x-names.tsv, work/analysis/vendortool.md 4.2, note 93 2.1). Any other
 * number is ignored. */
void host_sfr_write(void)
{
    switch (cmd_buf[1]) {
    case SFR_ADDR_SPIM_CFG:  SPIM_CFG = cmd_buf[2]; break;  /* SPI master config (host writes 0xD1) */
    case SFR_ADDR_SPIM_CMD:  SPIM_CMD = cmd_buf[2]; break;  /* SPI master cmd/status (host writes 0xC0) */
    case SFR_ADDR_SPIM_DATA: SPIM_DATA = cmd_buf[2]; break; /* SPI master TX/RX data shift register */
    case SFR_ADDR_SPIM_CTRL: SPIM_CTRL = cmd_buf[2]; break; /* SPI master burst mode (host writes 0x00) */
    case SFR_ADDR_T1_BC:     T1_BC = cmd_buf[2]; break;     /* Timer 1 32-bit reload byte 0 (LSB) */
    case SFR_ADDR_T1_BD:     T1_BD = cmd_buf[2]; break;     /* Timer 1 32-bit reload byte 1 */
    case SFR_ADDR_T1_BE:     T1_BE = cmd_buf[2]; break;     /* Timer 1 32-bit reload byte 2 */
    case SFR_ADDR_T1_BF:     T1_BF = cmd_buf[2]; break;     /* Timer 1 32-bit reload byte 3 (MSB) */
    case SFR_ADDR_TCON:      TCON = cmd_buf[2]; break;      /* MCS-51 timer/external-int control */
    case SFR_ADDR_TMOD:      TMOD = cmd_buf[2]; break;      /* MCS-51 timer mode */
    case SFR_ADDR_SCON:      SCON = cmd_buf[2]; break;      /* MCS-51 UART control */
    case SFR_ADDR_SBUF:      SBUF = cmd_buf[2]; break;      /* MCS-51 UART data buffer */
    case SFR_ADDR_AA:        SFR_AA = cmd_buf[2]; break;    /* vendor SFR (unknown) */
    case SFR_ADDR_BA:        SFR_BA = cmd_buf[2]; break;    /* vendor SFR (unknown) */
    case SFR_ADDR_8E:        SFR_8E = cmd_buf[2]; break;    /* paged word window bracket (CKCON?) */
    case SFR_ADDR_P2:        P2 = cmd_buf[2]; break;        /* port 2 pin data (P2.2 SPI CS#) */
    case SFR_ADDR_P3:        P3 = cmd_buf[2]; break;        /* port 3 direction (1=in; P3.2 SPI CS# dir) */
    case SFR_ADDR_P3_CFG:    P3_CFG = cmd_buf[2]; break;    /* P2/P3 per-pin config (pull-up?) */
    case SFR_ADDR_B2:        SFR_B2 = cmd_buf[2]; break;    /* vendor SFR (unknown) */
    case SFR_ADDR_P0:        P0 = cmd_buf[2]; break;        /* port 0 pin data */
    case SFR_ADDR_P1:        P1 = cmd_buf[2]; break;        /* port 1 direction (1=in) */
    case SFR_ADDR_P1_CFG:    P1_CFG = cmd_buf[2]; break;    /* P0/P1 per-pin config (pull-up?) */
    case SFR_ADDR_A2:        SFR_A2 = cmd_buf[2]; break;    /* vendor SFR (unknown) */
    }
}

/* ------------------------------------------------------------------ 0x8387, 241 bytes
 * HID_OP_READ_SFR_DATA: the read back into cmd_buf[2], the same 23 SFRs in the same order. */
void host_sfr_read(void)
{
    switch (cmd_buf[1]) {
    case SFR_ADDR_SPIM_CFG:  cmd_buf[2] = SPIM_CFG; break;  /* SPI master config */
    case SFR_ADDR_SPIM_CMD:  cmd_buf[2] = SPIM_CMD; break;  /* SPI master cmd/status */
    case SFR_ADDR_SPIM_DATA: cmd_buf[2] = SPIM_DATA; break; /* SPI master TX/RX data shift register */
    case SFR_ADDR_SPIM_CTRL: cmd_buf[2] = SPIM_CTRL; break; /* SPI master burst mode */
    case SFR_ADDR_T1_BC:     cmd_buf[2] = T1_BC; break;     /* Timer 1 reload byte 0 (LSB) */
    case SFR_ADDR_T1_BD:     cmd_buf[2] = T1_BD; break;     /* Timer 1 reload byte 1 */
    case SFR_ADDR_T1_BE:     cmd_buf[2] = T1_BE; break;     /* Timer 1 reload byte 2 */
    case SFR_ADDR_T1_BF:     cmd_buf[2] = T1_BF; break;     /* Timer 1 reload byte 3 (MSB) */
    case SFR_ADDR_TCON:      cmd_buf[2] = TCON; break;      /* MCS-51 timer/external-int control */
    case SFR_ADDR_TMOD:      cmd_buf[2] = TMOD; break;      /* MCS-51 timer mode */
    case SFR_ADDR_SCON:      cmd_buf[2] = SCON; break;      /* MCS-51 UART control */
    case SFR_ADDR_SBUF:      cmd_buf[2] = SBUF; break;      /* MCS-51 UART data buffer */
    case SFR_ADDR_AA:        cmd_buf[2] = SFR_AA; break;    /* vendor SFR (unknown) */
    case SFR_ADDR_BA:        cmd_buf[2] = SFR_BA; break;    /* vendor SFR (unknown) */
    case SFR_ADDR_8E:        cmd_buf[2] = SFR_8E; break;    /* paged word window bracket (CKCON?) */
    case SFR_ADDR_P2:        cmd_buf[2] = P2; break;        /* port 2 pin data */
    case SFR_ADDR_P3:        cmd_buf[2] = P3; break;        /* port 3 direction (1=in) */
    case SFR_ADDR_P3_CFG:    cmd_buf[2] = P3_CFG; break;    /* P2/P3 per-pin config */
    case SFR_ADDR_B2:        cmd_buf[2] = SFR_B2; break;    /* vendor SFR (unknown) */
    case SFR_ADDR_P0:        cmd_buf[2] = P0; break;        /* port 0 pin data */
    case SFR_ADDR_P1:        cmd_buf[2] = P1; break;        /* port 1 direction (1=in) */
    case SFR_ADDR_P1_CFG:    cmd_buf[2] = P1_CFG; break;    /* P0/P1 per-pin config */
    case SFR_ADDR_A2:        cmd_buf[2] = SFR_A2; break;    /* vendor SFR (unknown) */
    }
}

/* ------------------------------------------------------------------ 0x9063, 182 bytes
 * The IN half: answer a feature report read from flash at hid_spi_adr. Report 1 reads
 * hid_spi_todo bytes after the report ID byte of cmd_buf, unbounded, and sends wLength;
 * reports 2 and 3 stream into the data stage buffer (spi_flash_stream). In the 0x0302 and
 * 0x0303 arms hid_spi_adr is advanced by hid_spi_todo after hid_spi_todo has already been
 * cleared, so it never moves; that is the firmware, and it is what makes 0x9119 a lifted run
 * of the two arms. */
void hid_feature_in(void)
{
    if (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_CMD)) {
        spi_read(hid_spi_adr, hid_spi_todo, &cmd_buf[1]);
        cmd_buf[0] = HID_REPORT_ID_CMD;
        portb_write_block(setup.wLength, cmd_buf);
        hid_spi_todo = 0;
    } else if (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_LONG)) {
        if (hid_spi_todo < setup.wLength) {
            flash_read_if_any(hid_spi_adr, hid_spi_todo);
            hid_spi_todo = 0;
            hid_spi_adr += hid_spi_todo;
        } else {
            flash_read_if_any(hid_spi_adr, HID_LONG_LEN);
            hid_spi_todo -= HID_LONG_LEN;
            hid_spi_adr += HID_LONG_LEN;
        }
    } else if (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_BULK)) {
        if (hid_spi_todo < setup.wLength) {
            flash_read_if_any(hid_spi_adr, hid_spi_todo);
            hid_spi_todo = 0;
            hid_spi_adr += hid_spi_todo;
        } else {
            flash_read_if_any(hid_spi_adr, setup.wLength - 1);
            hid_spi_todo -= setup.wLength - 1;
            hid_spi_adr += setup.wLength - 1;
        }
    }
}

/* ------------------------------------------------------------------ 0x92AD, 193 bytes
 * Buffered flash write. cmd_buf[1] non zero opens a transfer and states its address and
 * length, cmd_buf[1] zero appends six payload bytes and flushes when the buffer is full. */
void flash_write_stream(void)
{
    unsigned char i;

    i = 0;
    if (cmd_buf[1] != 0) {
        wdest = cmd_buf[2];
        wdest = wdest * 256 + cmd_buf[3];
        wdest = wdest * 256 + cmd_buf[4];
        wlen = cmd_buf[5];
        wlen = wlen * 256 + cmd_buf[6];
        wlen = wlen > sizeof buf ? sizeof buf : wlen;
    } else {
        for (i = 0; i != BURST_CHUNK; i++)
            buf[wfill + i] = cmd_buf[2 + i];
        wfill += BURST_CHUNK;
        if (wfill >= wlen) {
            wfill = 0;
            flash_write(wdest, wlen, buf);
        }
    }
}

/* ------------------------------------------------------------------ 0xEF93, 13 bytes
 * The SET_REPORT fallback of 0xEBE5: read wLength bytes from endpoint 0 into cmd_buf and run
 * them. A member by its own bytes: LCALL 0x48EA, the generic pointer to cmd_buf this segment
 * lifts, then LJMP 0x2039. */
void vendor_cmd_receive(void)
{
    portb_read_block_fb(setup.wLength, cmd_buf);
    vendor_cmd_exec();
}

/* ------------------------------------------------------------------ 0xF056, 10 bytes
 * The GET_REPORT fallback of 0xE314: hand the eight byte block back on endpoint 0. LCALL
 * 0x48EA then a tail jump. */
void ep0_send_status(void)
{
    portb_write_block(sizeof cmd_buf, cmd_buf);
}
