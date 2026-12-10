/* GUESS: the S object ram_1c82.c, common (work/link/b31s/groups.txt): the LED chain on P2.0,
 * named after the lowest XDATA address of its ?C_INITSEG records 60 to 67 (0 based; the
 * segment starts at 0x1C81). The initialisers are the image's bytes, copied (circular).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */
#include <intrins.h>

#define LED_COLOURS     7
#define LED_CHAIN       3       /* LEDs on the data line */
#define LED_GAP_NOPS    2       /* counted NOP loop for WS2812 1-bit high time */
#define LED_BIT_LOW_NOPS 40     /* recovery loop between bits */
#define LED_BITS_BYTE   8
#define LED_MSB_MASK    0x80
#define LED_DONE_BIT    0x08    /* v_1c8A bit 3: off-latched marker */
#define LED_MODE_CYCLE  0
#define LED_MODE_BLINK  1
#define LED_MODE_CYCLE2 2
#define LED_MODE_ROTATE 3
/* INFERRED a module of their own (work/analysis/91: one segment per space and module; a
 * module's records are one run). Record 60 (DATA 0x41) cannot be in housekeeping_and_timer0.c's
 * DATA segment 0x24..0x2E: records 47 (0x3B) and 108 (0x2F) and the bound 0x30..0x36 lie
 * between. 61 to 67 (0x1C82..0x1C9F) are apart from that module's record 59 (0x1126, bound
 * ?XD?HDMI_TX_DDC 0x1160 between) and from 68 and 69 (0x1E85, bound frames 0x1DA0..0x1E7B
 * between). One module for 60 to 67 is the fewest: C:7C42 reads both 0x41 and 0x1C89. */
/* GUESS which object it is. The readers (work/scratch/s4/modules/initmod_b31s.tsv) are the
 * LED functions here (C:7BCC, C:7BFF, C:7C42, C:7CF1), usb_app.c (C:3845, C:398B, C:39B2,
 * C:3ACA, stream_state_sync) and timer0_isr; main.c, first in COMMON, cannot hold a record
 * after usb_app.c's. The names are by address. */

/* MEASURED stream_state_sync binds v_1c89 and v_1c8A a byte apart (C:3965, C:397D); with the
 * names all lower case the link put v_1c8a first in the segment and v_1c89 26 bytes up
 * (s8datacheck on work/scratch/s15/P4/link1). */
/* INFERRED layout names: the sums rise with the address, v_1c81 85 to v_1c89 93, and the two
 * letter digits are upper case to follow, 101 and 102 (work/analysis/91). 0x1C81, 0x1C83,
 * 0x1C86 and 0x1C88 have no record and are loaded by MOV DPTR,# (2, 3, 3 and 2 sites,
 * work/scratch/s3/s-inventory/data_b31s_xdata.tsv): four bytes of the same segment, which
 * hdmi_tx_ddc.c's last frame bounds below (?XD?_HDMI_VIC_SCAN at 0x1C7E). */
/* GUESS one unused DATA byte at 0x40 so ?DT?RAM_1C82 is 3 B (0x40..0x42) and d_41 (record 60)
 * lands at 0x41 (work/analysis/91). */
/* INFERRED layout name: d_40 sums to 41 mod 127, before d_41 (42). */
#ifndef MS2131S_ZNXC006
unsigned char data d_40;
#endif
unsigned int data d_41 = 0;                     /* Timer0 tick counter; led_task & timer0_isr */
unsigned char xdata v_1c89 = 100;               /* animation step period in ticks (100 idle, 20 live) */
unsigned char xdata v_1c8A = 0;                 /* mode/flags: b0=in_valid b1=streaming b2=key b3=off */
/* 7 rainbow colours in WS2812 24-bit GRB wire order:
 * red, orange, yellow, green, cyan, blue, purple. */
unsigned char xdata v_1c8B[LED_COLOURS][3] = {
    {0x00, 0xFF, 0x00}, {0xA5, 0xFF, 0x00}, {0xFF, 0xFF, 0x00}, {0xFF, 0x00, 0x00},
    {0xFF, 0x00, 0xFF}, {0x00, 0x00, 0xFF}, {0x00, 0x80, 0xFF}};
unsigned char xdata v_1c82 = 0;
unsigned char xdata v_1c84 = 0;
unsigned char xdata v_1c85 = 0;
unsigned char xdata v_1c87 = 0;
unsigned char xdata v_1c81;
unsigned char xdata v_1c83;
unsigned char xdata v_1c86;
unsigned char xdata v_1c88;
/* MEASURED 0x1CA0, 256 B: usb_app.c's mode log functions read the flash sector into it
 * (pointer bytes 1CH, A0H at C:3A67, length 0100H at C:3A5B) and index it to 0x1D9F. */
/* GUESS this module for it: it follows 0x1C9F. Named by address; v_1ca0 sums to 125, last. */
unsigned char xdata v_1ca0[256];

/* ---- The LED chain: one wire, 24 bits an LED, the high time tells the bit. S only, written
 * from the image. */
/* GUESS the function names below (led_gap through led_rotate). */
/* INFERRED this object for the ten functions (C:7B7A..C:7D4B, one run): they alone read
 * 0x1C81..0x1C88 and the colour table, which lie in this module's segment; members.tsv had
 * them in main.c by a caller. */
sfr P2 = 0xA0;
sfr IE = 0xA8;
sbit led_data = P2 ^ 0;
sbit EA       = IE ^ 7;

void led_off(void);
void led_rotate_show(void);
void led_rotate(void);

/* MEASURED C:7B7A, 9 B. New: two NOPs in a counted loop, a one bit's extra high time. */
void led_gap(void)
{
    unsigned char i;

    for (i = 0; i < LED_GAP_NOPS; i++)
        _nop_();
}

/* MEASURED C:7B83, 25 B. New: WS2812 1-wire bit on P2.0; high pulse is led_gap (call + 2-loop)
 * for 1-bit or 5 inline NOPs for 0-bit, followed by a 40-pass low recovery period. */
void led_bit(bit one)
{
    unsigned char i;

    led_data = 1;
    if (one) {
        led_gap();                      /* long high pulse (1-bit) */
    } else {
        _nop_();                        /* short high pulse (0-bit) */
        _nop_();
        _nop_();
        _nop_();
        _nop_();
    }
    led_data = 0;
    for (i = 0; i < LED_BIT_LOW_NOPS; i++)  /* low period between bits */
        _nop_();
}

/* MEASURED C:7B9C, 20 B. New: shifts out 8 bits MSB first on P2.0. */
void led_byte(unsigned char byte)
{
    unsigned char i;

    for (i = 0; i < LED_BITS_BYTE; i++) {
        led_bit(byte & LED_MSB_MASK);
        byte <<= 1;
    }
}

/* MEASURED C:7BC0, 12 B. New: sends one 24-bit GRB pixel (G, R, B); red waits in R4 and blu in
 * R3 across led_byte, whose registers C51 knows from its definition above. LX51 block C:7BB0
 * runs into it. */
void led_pixel(unsigned char grn, unsigned char red, unsigned char blu)
{
    led_byte(grn);
    led_byte(red);
    led_byte(blu);
}

/* MEASURED C:7BCC, 40 B. New: every LED in colour v_1c82, the next colour on the next call. */
void led_cycle(void)
{
    if (v_1c82 == LED_COLOURS)
        v_1c82 = 0;
    for (v_1c81 = 0; v_1c81 < LED_CHAIN; v_1c81++)
        led_pixel(v_1c8B[v_1c82][0], v_1c8B[v_1c82][1], v_1c8B[v_1c82][2]);
    v_1c82++;
}

/* MEASURED C:7BFF, 67 B. New: the same with the chain dark on every other call. */
void led_blink(void)
{
    if (v_1c84 == LED_COLOURS)
        v_1c84 = 0;
    if (v_1c85 == 1) {
        for (v_1c83 = 0; v_1c83 < LED_CHAIN; v_1c83++)
            led_pixel(0, 0, 0);
        v_1c85 = 0;
    } else {
        for (v_1c83 = 0; v_1c83 < LED_CHAIN; v_1c83++)
            led_pixel(v_1c8B[v_1c84][0], v_1c8B[v_1c84][1], v_1c8B[v_1c84][2]);
        v_1c85 = 1;
        v_1c84++;
    }
}

/* MEASURED C:7C42, 71 B. New: main's last call of each pass. Once d_41, which timer0_isr
 * counts, passes v_1c89, one step of the pattern v_1c8A selects, with interrupts off: 0 and 2
 * led_cycle, 1 led_blink, 3 led_rotate_show, any other value the chain dark once (bit 3 marks
 * it). The first test compares the masked bit 3 with 1 (ANL A,#08H, XRL A,#01H at C:7C47) and
 * so always holds. */
void led_task(void)
{
    /* Vendor bug preserved for match: (v_1c8A & LED_DONE_BIT) yields 0 or 8, so != 1 always holds */
    if ((v_1c8A & LED_DONE_BIT) != 1 && d_41 > v_1c89) {
        EA = 0;                         /* mask interrupts to preserve WS2812 pulse widths */
        switch (v_1c8A) {
        case LED_MODE_CYCLE:
        case LED_MODE_CYCLE2:
            led_cycle();
            break;
        case LED_MODE_BLINK:
            led_blink();
            break;
        case LED_MODE_ROTATE:
            led_rotate_show();
            break;
        default:
            led_off();
            v_1c8A |= LED_DONE_BIT;
            break;
        }
        EA = 1;
        d_41 = 0;
    }
}

/* MEASURED C:7C89, 15 B. New: three dark LEDs. */
void led_off(void)
{
    for (v_1c88 = 0; v_1c88 < LED_CHAIN; v_1c88++)
        led_pixel(0, 0, 0);
}

/* MEASURED C:7C9E, 51 B. New: the colour table turned one place, then its first three
 * colours sent. The inventory's name for it, codec_load_init_table, was by shape. */
void led_rotate_show(void)
{
    led_rotate();
    for (v_1c86 = 0; v_1c86 < LED_CHAIN; v_1c86++) {
        v_1c87 = v_1c86 % LED_COLOURS;
        led_pixel(v_1c8B[v_1c87][0], v_1c8B[v_1c87][1], v_1c8B[v_1c87][2]);
    }
}

/* MEASURED C:7CF1, 91 B. New: the last colour to the front, the others up one. */
void led_rotate(void)
{
    unsigned char last_g, last_r, last_b;
    unsigned char i;

    last_g = v_1c8B[LED_COLOURS - 1][0];
    last_r = v_1c8B[LED_COLOURS - 1][1];
    last_b = v_1c8B[LED_COLOURS - 1][2];
    for (i = LED_COLOURS - 1; i > 0; i--) {
        v_1c8B[i][0] = v_1c8B[i - 1][0];
        v_1c8B[i][1] = v_1c8B[i - 1][1];
        v_1c8B[i][2] = v_1c8B[i - 1][2];
    }
    v_1c8B[0][0] = last_g;
    v_1c8B[0][1] = last_r;
    v_1c8B[0][2] = last_b;
}
