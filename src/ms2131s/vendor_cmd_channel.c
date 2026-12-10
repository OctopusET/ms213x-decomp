/* GUESS: the S object vendor_cmd_channel.c, common (work/link/b31s/groups.txt). Members in
 * definition order; of them only those b31s-cal places EXACT, WEAK or RELOC
 * (work/decomp/b31s/cal.tsv), copied from src/ms2131 (sfr_reg_window.c, vendor_cmd_channel.c),
 * and those step 10 (M5) edited for S (origin.tsv).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */
/* MEASURED: hid_feature_out is EXACT under V9.52/V9.56 only (V9.60 misses at C:5590, MOV R6,A
 * against MOV A,R3), and the object's other rows build the same; MS2131's module is V9.60's. */
#include <intrins.h>
#include "ms213x.h"
#include "dwc3.h"
#include "usb.h"

/* GUESS the owner: ?C_INITSEG record 47 (0 based), DATA 0x3B, between usb_globals.c's run
 * and this module's XDATA records. */
/* MEASURED vendor_cmd_exec sets it (C:4D56); hid_feature_out (C:53F5, C:5448) and hid_feature_in
 * (C:52FC, C:5346) read it, both also through the block C:538E (MOV A,3BH). */
/* MEASURED this module's DATA is 0x39..0x3F: the case that arms a transfer stores a long built
 * from cmd_buf[1..4] to 0x3C..0x3F, cmd_buf[5..6] to 0x39..0x3A and cmd_buf[7] to 0x3B
 * (C:4D0D..C:4D56), and only vendor_cmd_exec, hid_feature_in and hid_feature_out name
 * 0x39..0x3F (work/scratch/s14/V3/dscan.py 37 3F). MS2131 keeps hid_spi_adr and hid_spi_todo
 * in usb_globals.c's DATA; S's 0x18..0x1F is _DATA_GROUP_'s (_i2c_send_byte's locals). */
/* INFERRED layout names: hid_spi_adr, hid_spi_todo and the flag all sum to 126, the later first
 * declaration first (work/analysis/91), so the address is declared first and the count last. */
/* GUESS the flag's name: 0 sends the data stage to flash, else to SDRAM (hid_feature_out). */
unsigned long data hid_spi_adr;             /* 0x3C */
unsigned char data hid_mem_sel = 0;         /* 0x3B */
unsigned int  data hid_spi_todo;            /* 0x39 */

sfr IE = 0xa8;
sbit EA = IE ^ 7;

sfr REGB_D0     = 0xd9;
sfr REGB_D1     = 0xda;
sfr REGB_D2     = 0xdb;
sfr REGB_D3     = 0xdc;
sfr REGB_ADDR_L = 0xdd;
sfr REGB_ADDR_H = 0xde;

#define WIN_WORD    4               /* bytes per window access, D0..D3 */

/* HID_OP_WRITE_FLASH_BURST carries this many payload bytes, cmd_buf[2..7]. */
#define BURST_CHUNK     6

/* The vendor command block the host writes and every case reads, XDATA 0x12C2 (MS2131
 * 0x12B4). */
extern unsigned char xdata cmd_buf[8];

/* The endpoint 0 burst loops, directions fixed by their window B addresses in
 * sfr_reg_window.c: 0xE54F writes (0xFD00, device to host), 0xDEFC and 0xDFB6 read (0xFB00
 * and 0x0000, host to device). */
extern void portb_read_block_0(unsigned int len_0, unsigned char *dst_0);

extern void hw_store_b(unsigned int addr, unsigned long wp);

/* SFR addresses whitelisted by HID_OP_READ_SFR_DATA / HID_OP_WRITE_SFR_DATA (0xC5/0xC6;
 * work/scripts/ms213xs-names.tsv, work/analysis/93-the-ms91xx-host-driver.md 2.1,
 * work/analysis/97-the-s-parts-first-map.md s6). */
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
#define SFR_ADDR_FA         0xFA
#define SFR_ADDR_FC         0xFC
#define SFR_ADDR_FD         0xFD
#define SFR_ADDR_FE         0xFE

/* The 26 write / 27 read SFRs the host may reach via 0xC5/0xC6 (work/scripts/ms213xs-names.tsv,
 * work/analysis/93-the-ms91xx-host-driver.md 2.1, work/analysis/97-the-s-parts-first-map.md s6).
 * 0xC7..0xCA are the SPI master (spi_master.c), 0xBC..0xBF timer 1's 32-bit reload. */
sfr P0      = SFR_ADDR_P0;      /* MCS-51 port 0 pin data */
sfr TCON    = SFR_ADDR_TCON;    /* MCS-51 timer/external-int control */
sfr TMOD    = SFR_ADDR_TMOD;    /* MCS-51 timer mode */
sfr SFR_8E  = SFR_ADDR_8E;      /* paged word window bracket (bits 2:0 set, 2:1 cleared) */
sfr P1      = SFR_ADDR_P1;      /* MCS-51 port 1 direction (1 = input) */
sfr SCON    = SFR_ADDR_SCON;    /* MCS-51 UART serial control */
sfr SBUF    = SFR_ADDR_SBUF;    /* MCS-51 UART serial data buffer */
sfr P2      = SFR_ADDR_P2;      /* MCS-51 port 2 pin data (P2.2 SPI CS#, P2.3/2.4 I2C) */
sfr P1_CFG  = SFR_ADDR_P1_CFG;  /* P0/P1 per-pin config */
sfr SFR_A2  = SFR_ADDR_A2;      /* vendor SFR, meaning unknown */
sfr SFR_AA  = SFR_ADDR_AA;      /* vendor SFR, meaning unknown */
sfr P3      = SFR_ADDR_P3;      /* MCS-51 port 3 direction (1 = input; P3.2 SPI, P3.3/3.4 I2C) */
sfr P3_CFG  = SFR_ADDR_P3_CFG;  /* P2/P3 per-pin config */
sfr SFR_B2  = SFR_ADDR_B2;      /* vendor SFR, meaning unknown */
sfr SFR_BA  = SFR_ADDR_BA;      /* vendor SFR, meaning unknown */
sfr T1_BC   = SFR_ADDR_T1_BC;   /* Timer 1 32-bit reload byte 0 (LSB) */
sfr T1_BD   = SFR_ADDR_T1_BD;   /* Timer 1 32-bit reload byte 1 */
sfr T1_BE   = SFR_ADDR_T1_BE;   /* Timer 1 32-bit reload byte 2 */
sfr T1_BF   = SFR_ADDR_T1_BF;   /* Timer 1 32-bit reload byte 3 (MSB) */
sfr SPIM_CFG  = SFR_ADDR_SPIM_CFG;  /* SPI master config (host 0xD1, fw |= 0xD0; note 93 2.1) */
sfr SPIM_CMD  = SFR_ADDR_SPIM_CMD;  /* SPI master cmd/status (bit 7 done, 0xC0 ack/next) */
sfr SPIM_DATA = SFR_ADDR_SPIM_DATA; /* SPI master TX/RX data shift register */
sfr SPIM_CTRL = SFR_ADDR_SPIM_CTRL; /* SPI master burst mode bits 7:6 (0xC0 burst, 0x00 off) */
/* MEASURED S only (note 97 s6): the host reaches 0xFA, 0xFC and 0xFE both ways and 0xFD by
 * reading (host_sfr_write's and host_sfr_read's case tables, C:75C8 and C:76D7). */
sfr SFR_FA  = SFR_ADDR_FA;      /* S-only SFR, meaning unknown (note 97 s6/s15) */
sfr SFR_FC  = SFR_ADDR_FC;      /* S-only CPU clock select (1 = PLL inst 0; note 97 s6) */
sfr SFR_FD  = SFR_ADDR_FD;      /* S-only read-only SFR, meaning unknown (note 97 s6/s15) */
sfr SFR_FE  = SFR_ADDR_FE;      /* S-only SFR, meaning unknown (note 97 s6/s15) */

#define XB(a)   (*(unsigned char xdata *)(a))

/* MEASURED 0x3F02 on S (C:4E02 MOV DPTR,#3F02H), MS2131 0x7F02: written 1 to have
 * housekeeping_pass re-enumerate USB */
#define REENUM_FLAG 0x3f02

/* Opcodes, cmd_buf[0]. Names are the MS91xx host driver's (usb_device_hid.h,
 * work/analysis/93-the-ms91xx-host-driver.md s1; host tool usage in work/analysis/vendortool.md
 * s4; S deltas in work/analysis/97-the-s-parts-first-map.md s2). */
#define HID_OP_WRITE_N_BYTES            0x10    /* 0x1n: write n bytes to IDATA (aH=0) or XDATA */
#define HID_OP_READ_DATA                0xB5    /* aH aL -> 4B at [3..6] (IDATA if aH=0, else XDATA) */
#define HID_OP_WRITE_ONE_BYTE           0xB6    /* aH aL d (IDATA/XDATA; DD FF 5A sets REENUM_FLAG) */
#define HID_OP_READ_USB3_REG            0xB7    /* sel aH aL -> d32 LE [4..7] (sel 0: win A, !0: B) */
#define HID_OP_WRITE_USB3_REG           0xB8    /* sel aH aL d32 LE [4..7] (sel 0: win A, !0: B) */
#define HID_OP_READ_HDMI_PHY_REG        0xB9    /* sel reg -> d16 LE [3..4] (0: PHY E2C8, !0: serm) */
#define HID_OP_WRITE_HDMI_PHY_REG       0xBA    /* sel reg d16 LE [3..4] (0: PHY E2C8, !0: serm) */
#define HID_OP_READ_SFR_DATA            0xC5    /* sfr -> val at [2] (27-SFR S whitelist) */
#define HID_OP_WRITE_SFR_DATA           0xC6    /* sfr val (26-SFR S whitelist) */
#define HID_OP_READ_SDRAM_DATA          0xD5    /* idx24 BE -> 2 words at [0..7] (0xF057/58 window) */
#define HID_OP_WRITE_SDRAM_DATA         0xD6    /* idx24 BE, word at [4..7] (0xF057/58 window) */
#define HID_OP_BULK_ARM                 0xE7    /* a31..a0 BE, len16 BE, sel [7]: 0=flash, !0=SDRAM */
#define HID_OP_FLASH_SIZE               0xF4    /* S: [0]=0xF4, flash bytes BE32 at [1..4] */
#define HID_OP_READ_FLASH_EIGHT_BYTES   0xF5    /* a23..a0 BE -> 8 flash bytes over [0..7] */
#define HID_OP_WRITE_FLASH_ONE_BYTE     0xF6    /* a23..a0 BE, d at [4]: write 1 flash byte */
#define HID_OP_WRITE_FLASH_FOUR_BYTES   0x34    /* a23..a0 BE, d[4] at [4..7]: write 4 flash bytes */
#define HID_OP_READ_FLASH_BURST         0xF7    /* sub 1: flash->buf (4K), sub 0: buf[ofs..+7]->cmd */
#define HID_OP_WRITE_FLASH_BURST        0xF8    /* sub 1: open write win, sub 0: push 6B & flush */
#define HID_OP_ERASE_FLASH_ONE_SECTION  0xFB    /* a23..a0 BE: 4K sector erase, fallback 64K/32K */
#define HID_OP_HID_ONLY_SET             0xFC    /* S: PIN_MUX|=0x10 + SPI init + HID-only + reenum */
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
#define HID_OP_DISPLAY_NOP      0xA6    /* S-only bare return (MS91xx display opcode; note 97 s2) */

/* HID_OP_READ_DATA special XDATA address windows: 0xFE00..0xFE6F (MJPEG) and 0xF300..0xF4FF
 * are double-read; 0xExxx is 32-bit word-aligned register space. */
#define XDATA_DOUBLE_FE_HI      0xFE
#define XDATA_DOUBLE_FE_END     0x70
#define XDATA_DOUBLE_LO         0xF300
#define XDATA_DOUBLE_HI         0xF500
#define XDATA_32BIT_MASK        0xF0
#define XDATA_32BIT_PAGE        0xE0
#define XDATA_WORD_OFF_MASK     3
#define PORTB_SDRAM_ADDR        0x4000  /* window B DMA buffer for HID SDRAM bulk IN */

/* SFR 0x8E brackets the paged word cases: bits 0..2 set around the transfer, 1..2 cleared
 * after it. */
#define SFR_8E_WINDOW_SET   0x07
#define SFR_8E_WINDOW_CLR   0xF9

/* PIN_MUX (0xF01F) bit 4: HID_OP_HID_ONLY_SET sets it before re-initing the SPI master
 * (C:4DF0, block C:7FCF; note 93 s2.1). */
#define PIN_MUX_ADDR        0xF01F
#define PIN_MUX_SPI_EN      0x10

extern unsigned int  serm_read16(unsigned char cmd);
extern unsigned int  phy_read(unsigned char addr);
extern void serm_write16_muxed(unsigned char reg, unsigned int val);
extern void phy_reg_write(unsigned char addr, unsigned int val);
extern void winWordRead(unsigned long index, unsigned char *dst);
extern void winWordWrite(unsigned long index, unsigned char *src);
extern unsigned long spi_flash_size_bytes(void);
extern unsigned char flash_erase_sector_checked(unsigned long addr);
extern unsigned char flash_erase_block_checked(unsigned long addr);
extern void cmd_unknown(unsigned char volatile *buf);
extern void spi_flash_master_init(void);

/* GUESS the name: C:4E58, S only, takes flash_write's arguments and writes through the paged
 * word window (ORL 8EH,#07H at C:4E5C), as case HID_OP_WRITE_SDRAM_DATA does by winWordWrite */
extern void sdram_write(unsigned long addr, unsigned int len, unsigned char *src);

/* GUESS the names: C:4E9F, sdram_write's twin for the IN stage (winWordRead, slot C:0243), and
 * C:54B1, portb_write_block at window B address 0x4000. */
extern void sdram_read(unsigned long addr, unsigned int len, unsigned char *dst);
extern void portb_write_block_4000(unsigned int len_4k, unsigned char *src_4k);

extern void flash_read_if_any(unsigned long addr, unsigned int len);    /* MS2131 0xE727 */

/* The module's own xdata: the staging buffer, how far it is filled, where it goes in flash
 * and how long the transfer is.
 *
 * ?C_INITSEG records 109..111 zero 0x0000 (int), 0x0002 (long) and 0x0006 (int): three
 * initialised objects, as C51 emits one record per object. The names set the layout (note
 * 91, name sum mod 127): wfill 34, wdest 43, wlen 57, buf 63 put them at 0x0000, 0x0002,
 * 0x0006, 0x0008, and the records follow declaration order.
 * At 0x9355 the firmware walks from wfill into wdest with a bare INC DPTR. */
/* MEASURED: C51 walks across separate statics when they are adjacent in its own layout; with
 * wdest elsewhere it reloads MOV DPTR and 0x92AD comes out two bytes long. */
static unsigned int  wfill = 0;
static unsigned long wdest = 0;
static unsigned int  wlen = 0;
static unsigned char buf[4096];
void vendor_cmd_exec(void);
void host_sfr_write(void);
void host_sfr_read(void);
void flash_write_stream(void);

extern void portb_write_block(unsigned int len_wr, unsigned char *src_wr);

/* Forward prototypes for b31s address-order definitions */
void hw_store_b(unsigned int addr, unsigned long wp);
void flash_read_stream(void);
void portb_write_block_4000(unsigned int len_4k, unsigned char *src_4k);
void portb_read_block_0(unsigned int len_0, unsigned char *dst_0);
void hid_feature_out(void);
void hid_feature_in(void);
void ep0_send_status(void);
void sdram_write(unsigned long addr, unsigned int len, unsigned char *src);
void sdram_read(unsigned long addr, unsigned int len, unsigned char *dst);

/* MEASURED C:3B31, 167 B. MS2131 vendor_cmd_channel.c:flash_read_stream */
/* ------------------------------------------------------------------ MS2131 0x9B3B, 175 bytes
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

/* MEASURED C:47CF, 8 B. MS2131 vendor_cmd_channel.c:ep0_send_status */
/* ------------------------------------------------------------------ MS2131 0xF056, 10 bytes
 * The GET_REPORT fallback of 0xE314: hand the eight byte block back on endpoint 0. LCALL
 * 0x48EA then a tail jump. */
void ep0_send_status(void)
{
    portb_write_block(sizeof cmd_buf, cmd_buf);
}

/* MEASURED C:493F, 1260 B. MS2131 vendor_cmd_channel.c:vendor_cmd_exec, edited: ptr is
 * volatile (the unaligned 0xExxx reads re-read ptr[-1], C:4AD5 MOV A,R7 / ACALL C:4E49, where
 * MS2131 stores A again; and only with ptr volatile does C51 build the window test as the
 * image's XRL A,#0FEH / JNZ at C:4A40, CJNE A,#0FEH otherwise: work/scratch/s14/U3/t2), the
 * twice read window is 0xFE00..0xFE6F (C:4A40, C:4A46), MS2131 0xF800..0xF83F; case 0xA6 is
 * empty (the ?C?CCASE table at C:49C3); HID_OP_BULK_ARM also takes hid_mem_sel from cmd_buf[7]
 * (C:4D56); HID_OP_FLASH_SIZE answers the opcode in cmd_buf[0] and the size big endian in
 * cmd_buf[1..4] (C:4D61..C:4DA1), MS2131 one byte higher; HID_OP_HID_ONLY_SET first sets bit 4
 * of 0xF01F and re-inits the SPI master (C:4DF0). */
/* ---- MS2131 0x2039, 1298 bytes.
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
 *   0xF4        report the flash size, big endian into cmd_buf[2..5] (S: [1..4])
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
    unsigned char volatile xdata *ptr;
    unsigned char idata *ip;
    unsigned long size;
    unsigned char cnt;

    i = 0;
    cnt = 0;
    size = 0;

    /* Opcodes 0x10..0x1F: write low-nibble count from cmd_buf[3..]. Only cnt=2..5 fit in the
     * 8-byte block (MS91xx WRITE_TWO..FIVE_BYTES); cnt>=6 reads past cmd_buf[7] (note 93). */
    if ((cmd_buf[0] & HID_OP_HI_NIBBLE) == HID_OP_WRITE_N_BYTES) {
        cnt = cmd_buf[0] & HID_OP_LO_NIBBLE;
        if (cmd_buf[1] == 0) {
            ip = (unsigned char idata *)cmd_buf[2];
            i = 0;
            while (i < cnt) {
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
        while (i < cnt) {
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
        /* S double-read windows (return 1 byte at [3]): 0xFE00..0xFE6F (MJPEG block, relocated
         * from MS2131 0xF800..0xF83F) and 0xF300..0xF4FF; why double-read is unknown. */
        if (cmd_buf[1] == XDATA_DOUBLE_FE_HI && cmd_buf[2] < XDATA_DOUBLE_FE_END) { /* 0xFE00..0xFE6F */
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
            XB(REENUM_FLAG) = 1;            /* 0xDD 0xFF 0x5A escape -> USB re-enumeration */
            return;
        }
        if (cmd_buf[1] == ALIAS_HI && cmd_buf[2] == ALIAS_LO)
            cmd_buf[1] = ALIAS_TO_HI;       /* 0xF202 -> 0xD002 alias */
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

    case HID_OP_BULK_ARM:                  /* a31..a0 BE, count c15..c0 BE, mem_sel at [7] */
        hid_spi_adr = ((unsigned long)cmd_buf[1] << 24) | ((unsigned long)cmd_buf[2] << 16) |
                 ((unsigned int)cmd_buf[3] << 8) | cmd_buf[4];
        hid_spi_todo = ((unsigned int)cmd_buf[5] << 8) | cmd_buf[6];
        hid_mem_sel = cmd_buf[7];          /* S delta: 0 = SPI flash, nonzero = SDRAM word idx */
        return;

    case HID_OP_FLASH_SIZE:                /* S delta: op at [0], size32 BE at [1..4] */
        hid_spi_todo = 0;
        cmd_buf[0] = HID_OP_FLASH_SIZE;
        size = spi_flash_size_bytes();
        cmd_buf[4] = size;
        cmd_buf[3] = size >> 8;
        cmd_buf[2] = size >> 16;
        cmd_buf[1] = size >> 24;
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
    case HID_OP_HID_ONLY_SET:              /* flag; S also muxes and re-inits SPI master */
        XB(PIN_MUX_ADDR) |= PIN_MUX_SPI_EN; /* PIN_MUX bit 4: enable SPI pads (note 93 s2.1) */
        spi_flash_master_init();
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

    case HID_OP_DISPLAY_NOP:               /* S-only bare return (MS91xx display opcode; note 97 s2) */
        return;

    default:
        cmd_unknown(cmd_buf);
        return;
    }
}

/* MEASURED C:4E58, 71 B. New: hid_feature_out's data stage while hid_mem_sel is set (C:53E3,
 * C:5426): inside the SFR 0x8E bracket of HID_OP_WRITE_SDRAM_DATA, writes len / 4 whole 32-bit
 * words starting at SDRAM word index addr via winWordWrite (slot C:0248); i is zeroed twice
 * (C:4E5A, C:4E5F) by its initialiser and loop header. */
void sdram_write(unsigned long addr, unsigned int len, unsigned char *src)
{
    unsigned int i = 0;

    SFR_8E |= SFR_8E_WINDOW_SET;
    for (i = 0; i < len / WIN_WORD; i++) {
        winWordWrite(addr, src + i * WIN_WORD);
        addr++;
    }
    SFR_8E &= SFR_8E_WINDOW_CLR;
}

/* MEASURED C:4E9F, 81 B. New: hid_feature_in's data while hid_mem_sel is set (C:52AB, and
 * the blocks C:5555, C:5560): sdram_write's twin, reads len / 4 whole 32-bit words starting at
 * SDRAM word index addr via winWordRead (slot C:0243) inside the SFR 0x8E bracket; len == 0
 * returns early before touching SFR 0x8E. */
void sdram_read(unsigned long addr, unsigned int len, unsigned char *dst)
{
    unsigned int i = 0;

    if (len == 0)
        return;
    SFR_8E |= SFR_8E_WINDOW_SET;
    for (i = 0; i < len / WIN_WORD; i++) {
        winWordRead(addr, dst + i * WIN_WORD);
        addr++;
    }
    SFR_8E &= SFR_8E_WINDOW_CLR;
}

/* MEASURED C:5286, 257 B. MS2131 vendor_cmd_channel.c:hid_feature_in, edited: report 1 first
 * moves cmd_buf up one byte (the loop C:5292..C:52A0, DJNZ R7 from 8); while hid_mem_sel is
 * set (MOV A,3BH at C:538E, C:52FC, C:5346) the data comes by sdram_read (LCALL C:4E9F) and
 * reports 2 and 3 answer themselves, the report ID in byte 0 and the block through
 * portb_write_block_4000 (C:54B1): count + 1 bytes for a last chunk, wLength for a full one,
 * after which hid_spi_todo drops by wLength - 4 and hid_spi_adr, a word index, rises by a
 * quarter of that (C:550C..C:5521, C:530B..C:5313). Report 2's full chunk from flash is
 * wLength - 1 bytes as report 3's (both arms jump to C:5363), MS2131 63. */
/* ------------------------------------------------------------------ MS2131 0x9063, 182 bytes
 * The IN half (GET_REPORT Feature): answer report 1 (8B command reply), report 2 (64B via
 * cmd_buf), or report 3 (4096B bulk via buf) from SPI flash (hid_mem_sel == 0) or SDRAM
 * (hid_mem_sel != 0, word-indexed). Flash reports 2/3 stream straight to USB DMA buffer 0x4000
 * via spi_flash_stream; SDRAM reports stage in RAM and copy via portb_write_block_4000. In the
 * last-chunk arms hid_spi_adr += hid_spi_todo runs after hid_spi_todo = 0 (original firmware). */
void hid_feature_in(void)
{
    unsigned char i;

    if (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_CMD)) {
        for (i = CMD_BUF_LEN; i != 0; i--) /* shift cmd_buf[0..7] -> [1..8] to prepend report ID */
            cmd_buf[i] = cmd_buf[i - 1];
        if (hid_mem_sel)
            sdram_read(hid_spi_adr, hid_spi_todo, &cmd_buf[1]);
        else
            spi_read(hid_spi_adr, hid_spi_todo, &cmd_buf[1]);
        cmd_buf[0] = HID_REPORT_ID_CMD;
        portb_write_block(setup.wLength, cmd_buf);
        hid_spi_todo = 0;
    } else if (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_LONG)) {
        if (hid_spi_todo < setup.wLength) {
            if (hid_mem_sel) {
                sdram_read(hid_spi_adr, hid_spi_todo, &cmd_buf[1]);
                cmd_buf[0] = HID_REPORT_ID_LONG;
                portb_write_block_4000(hid_spi_todo + 1, cmd_buf);
            } else {
                flash_read_if_any(hid_spi_adr, hid_spi_todo);
            }
            hid_spi_todo = 0;
            hid_spi_adr += hid_spi_todo;
        } else if (hid_mem_sel) {
            sdram_read(hid_spi_adr, setup.wLength - 1, &cmd_buf[1]);
            cmd_buf[0] = HID_REPORT_ID_LONG;
            portb_write_block_4000(setup.wLength, cmd_buf);
            hid_spi_todo -= setup.wLength - WIN_WORD;          /* 4B word-aligned SDRAM chunk stride */
            hid_spi_adr += (setup.wLength - WIN_WORD) / WIN_WORD; /* advance SDRAM word index */
        } else {
            flash_read_if_any(hid_spi_adr, setup.wLength - 1);
            hid_spi_todo -= setup.wLength - 1;
            hid_spi_adr += setup.wLength - 1;
        }
    } else if (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_BULK)) {
        if (hid_spi_todo < setup.wLength) {
            if (hid_mem_sel) {
                sdram_read(hid_spi_adr, hid_spi_todo, &buf[1]);
                buf[0] = HID_REPORT_ID_BULK;
                portb_write_block_4000(hid_spi_todo + 1, buf);
            } else {
                flash_read_if_any(hid_spi_adr, hid_spi_todo);
            }
            hid_spi_todo = 0;
            hid_spi_adr += hid_spi_todo;
        } else if (hid_mem_sel) {
            sdram_read(hid_spi_adr, setup.wLength - 1, &buf[1]);
            buf[0] = HID_REPORT_ID_BULK;
            portb_write_block_4000(setup.wLength, buf);
            hid_spi_todo -= setup.wLength - WIN_WORD;          /* 4B word-aligned SDRAM chunk stride */
            hid_spi_adr += (setup.wLength - WIN_WORD) / WIN_WORD; /* advance SDRAM word index */
        } else {
            flash_read_if_any(hid_spi_adr, setup.wLength - 1);
            hid_spi_todo -= setup.wLength - 1;
            hid_spi_adr += setup.wLength - 1;
        }
    }
}

/* MEASURED C:5399, 256 B. MS2131 vendor_cmd_channel.c:hid_feature_out, edited: while
 * hid_mem_sel is set each flash_write is an sdram_write, after MOV A,3BH; JZ: LCALL C:4E58 at
 * C:53E3 and C:5426, and in the block C:5583 the two full chunk arms call (ACALL C:5583 at
 * C:53FE, C:5450). Report 2's full chunk is wLength - 1 bytes as report 3's, MS2131 63 (C:5596).
 * After a full chunk to SDRAM hid_spi_adr advances by (wLength - 4) / 4, a word index
 * (C:5586-5595, then C:5400-5405), hid_spi_todo by wLength - 4 */
/* ------------------------------------------------------------------ MS2131 0x80A4, 251 bytes
 * The OUT half (SET_REPORT Feature, SS/HS on S; note 97 s2): report 1 strips the leading
 * report ID byte and runs vendor_cmd_exec(); any other report ID writes bulk payload data to
 * SPI flash (hid_mem_sel == 0) or SDRAM (hid_mem_sel != 0) at hid_spi_adr with no arming guard. */
void hid_feature_out(void)
{
    unsigned char i;

    if (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_CMD)) {
        portb_read_block_fb(1 + sizeof cmd_buf, cmd_buf);
        for (i = 0; i < CMD_BUF_LEN; i++) /* strip leading report ID byte [0] -> cmd_buf[0..7] */
            cmd_buf[i] = cmd_buf[i + 1];
        vendor_cmd_exec();
    } else if (setup.wValue.w == HID_FEATURE_REPORT(HID_REPORT_ID_LONG)) {
        portb_read_block_0(setup.wLength, cmd_buf);
        if (hid_spi_todo < setup.wLength) {
            if (hid_mem_sel)
                sdram_write(hid_spi_adr, hid_spi_todo, &cmd_buf[1]);
            else
                flash_write(hid_spi_adr, hid_spi_todo, &cmd_buf[1]);
            hid_spi_adr += hid_spi_todo;
            hid_spi_todo = 0;
        } else if (hid_mem_sel) {
            sdram_write(hid_spi_adr, setup.wLength - 1, &cmd_buf[1]);
            hid_spi_adr += (setup.wLength - WIN_WORD) / WIN_WORD;
            hid_spi_todo -= setup.wLength - WIN_WORD;
        } else {
            flash_write(hid_spi_adr, setup.wLength - 1, &cmd_buf[1]);
            hid_spi_adr += setup.wLength - 1;
            hid_spi_todo -= setup.wLength - 1;
        }
    } else if (hid_spi_todo < setup.wLength) {
        portb_read_block_0(hid_spi_todo + 1, buf);
        if (hid_mem_sel)
            sdram_write(hid_spi_adr, hid_spi_todo, &buf[1]);
        else
            flash_write(hid_spi_adr, hid_spi_todo, &buf[1]);
        hid_spi_adr += hid_spi_todo;
        hid_spi_todo = 0;
    } else {
        portb_read_block_0(setup.wLength, buf);
        if (hid_mem_sel) {
            sdram_write(hid_spi_adr, setup.wLength - 1, &buf[1]);
            hid_spi_adr += (setup.wLength - WIN_WORD) / WIN_WORD;
            hid_spi_todo -= setup.wLength - WIN_WORD;
        } else {
            flash_write(hid_spi_adr, setup.wLength - 1, &buf[1]);
            hid_spi_adr += setup.wLength - 1;
            hid_spi_todo -= setup.wLength - 1;
        }
    }
}

/* MEASURED C:54B1, 36 B. New: burst-writes 4-byte words to window B DMA address 0x4000
 * (HID_FEATURE_IN_BUF / spi_master.c STREAM_BUF_PAGE; C:54B6 MOV 0DEH,#40H), mirroring
 * sfr_reg_window.c:portb_write_block (0xFD00). Used by hid_feature_in for SDRAM reports 2/3. */
/* GUESS this object: its caller's (hid_feature_in), and its parameters share
 * portb_read_block_0's block at X:1B51. */
void portb_write_block_4000(unsigned int len_4k, unsigned char *src_4k)
{
    unsigned int i = 0;
    unsigned char saved_4k;

    saved_4k = EA;
    EA = 0;
    REGB_ADDR_L = 0;
    REGB_ADDR_H = PORTB_SDRAM_ADDR >> 8; /* window B 0x4000: HID bulk IN DMA buffer */
    while (i < len_4k) {
        REGB_D0 = *(src_4k + i);
        REGB_D1 = *(src_4k + i + 1);
        REGB_D2 = *(src_4k + i + 2);
        REGB_D3 = *(src_4k + i + 3);
        i += WIN_WORD;
    }
    EA = saved_4k;
}

/* MEASURED C:54D9, 30 B. MS2131 sfr_reg_window.c:_portb_read_block_0 */
/* MS2131 0xDFB6. The same burst read from window B address 0x0000. HID feature reports 2 and 3
 * (flash data, up to 4095 bytes) arrive through it; report 1 and the UVC requests through
 * 0xFB00. Why two receive buffers is unknown. */
void portb_read_block_0(unsigned int len_0, unsigned char *dst_0)
{
    unsigned int i;
    unsigned char saved_0;

    saved_0 = EA;
    EA = 0;
    REGB_ADDR_L = 0;
    REGB_ADDR_H = 0;
    for (i = 0; i < len_0; i += WIN_WORD) {
        *(dst_0 + i)     = REGB_D0;
        *(dst_0 + i + 1) = REGB_D1;
        *(dst_0 + i + 2) = REGB_D2;
        *(dst_0 + i + 3) = REGB_D3;
    }
    EA = saved_0;
}

/* MEASURED C:6FD1, 41 B. MS2131 sfr_reg_window.c:_hw_store_b */
/* MS2131 0xE814. Write 32 bits through window B; the vendor channel's 0xB8 command uses it. */
void hw_store_b(unsigned int addr, unsigned long wp)
{
    unsigned char saved;

    saved = EA;
    EA = 0;
    REGB_ADDR_L = addr;
    REGB_ADDR_H = addr >> 8;
    REGB_D0 = wp;
    REGB_D1 = wp >> 8;
    REGB_D2 = wp >> 16;
    REGB_D3 = wp >> 24;
    EA = saved;
}

/* MEASURED C:7258, 197 B. MS2131 vendor_cmd_channel.c:flash_write_stream */
/* ------------------------------------------------------------------ MS2131 0x92AD, 193 bytes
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

/* MEASURED C:75C1, 271 B. MS2131 vendor_cmd_channel.c:host_sfr_write, edited: S appends
 * 0xFA, 0xFC, 0xFE after 0xA2 (bodies C:76BB, C:76C2, C:76C9; note 97 s6). */
/* ------------------------------------------------------------------ MS2131 0x8296, 241 bytes
 * HID_OP_WRITE_SFR_DATA (0xC6): write cmd_buf[2] into the SFR numbered cmd_buf[1] (26-SFR S
 * whitelist: 23 MS2131 SFRs + S-only 0xFA/0xFC/0xFE; note 93 s2.1, note 97 s6). Any other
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
    case SFR_ADDR_8E:        SFR_8E = cmd_buf[2]; break;    /* paged word window bracket */
    case SFR_ADDR_P2:        P2 = cmd_buf[2]; break;        /* port 2 pin data (P2.2 SPI CS#) */
    case SFR_ADDR_P3:        P3 = cmd_buf[2]; break;        /* port 3 direction (1=in; P3.2 SPI CS# dir) */
    case SFR_ADDR_P3_CFG:    P3_CFG = cmd_buf[2]; break;    /* P2/P3 per-pin config */
    case SFR_ADDR_B2:        SFR_B2 = cmd_buf[2]; break;    /* vendor SFR (unknown) */
    case SFR_ADDR_P0:        P0 = cmd_buf[2]; break;        /* port 0 pin data */
    case SFR_ADDR_P1:        P1 = cmd_buf[2]; break;        /* port 1 direction (1=in) */
    case SFR_ADDR_P1_CFG:    P1_CFG = cmd_buf[2]; break;    /* P0/P1 per-pin config */
    case SFR_ADDR_A2:        SFR_A2 = cmd_buf[2]; break;    /* vendor SFR (unknown) */
    case SFR_ADDR_FA:        SFR_FA = cmd_buf[2]; break;    /* S-only SFR (unknown; note 97 s6) */
    case SFR_ADDR_FC:        SFR_FC = cmd_buf[2]; break;    /* S-only CPU clock select (1 = PLL inst 0) */
    case SFR_ADDR_FE:        SFR_FE = cmd_buf[2]; break;    /* S-only SFR (unknown; note 97 s6) */
    }
}

/* MEASURED C:76D0, 281 B. MS2131 vendor_cmd_channel.c:host_sfr_read, edited: S appends
 * 0xFA, 0xFC, 0xFD, 0xFE after 0xA2 (bodies C:77CD-77E2; note 97 s6). */
/* ------------------------------------------------------------------ MS2131 0x8387, 241 bytes
 * HID_OP_READ_SFR_DATA (0xC5): read SFR cmd_buf[1] into cmd_buf[2] (27-SFR S whitelist:
 * 23 MS2131 SFRs + S-only 0xFA/0xFC/0xFD/0xFE; 0xFD is read-only; note 97 s6). */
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
    case SFR_ADDR_8E:        cmd_buf[2] = SFR_8E; break;    /* paged word window bracket */
    case SFR_ADDR_P2:        cmd_buf[2] = P2; break;        /* port 2 pin data */
    case SFR_ADDR_P3:        cmd_buf[2] = P3; break;        /* port 3 direction (1=in) */
    case SFR_ADDR_P3_CFG:    cmd_buf[2] = P3_CFG; break;    /* P2/P3 per-pin config */
    case SFR_ADDR_B2:        cmd_buf[2] = SFR_B2; break;    /* vendor SFR (unknown) */
    case SFR_ADDR_P0:        cmd_buf[2] = P0; break;        /* port 0 pin data */
    case SFR_ADDR_P1:        cmd_buf[2] = P1; break;        /* port 1 direction (1=in) */
    case SFR_ADDR_P1_CFG:    cmd_buf[2] = P1_CFG; break;    /* P0/P1 per-pin config */
    case SFR_ADDR_A2:        cmd_buf[2] = SFR_A2; break;    /* vendor SFR (unknown) */
    case SFR_ADDR_FA:        cmd_buf[2] = SFR_FA; break;    /* S-only SFR (unknown; note 97 s6) */
    case SFR_ADDR_FC:        cmd_buf[2] = SFR_FC; break;    /* S-only CPU clock select (1 = PLL inst 0) */
    case SFR_ADDR_FD:        cmd_buf[2] = SFR_FD; break;    /* S-only read-only SFR (unknown; note 97 s6) */
    case SFR_ADDR_FE:        cmd_buf[2] = SFR_FE; break;    /* S-only SFR (unknown; note 97 s6) */
    }
}
