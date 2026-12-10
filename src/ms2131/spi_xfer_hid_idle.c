/* MS2131 firmware, matching reconstruction: the SPI master byte transfer, the HID idle
 * reply, and one HDMI RX 32 bit register bit.
 *
 * ONE VENDOR MODULE (round 113 partition, the placeholder "unsorted/a54c.c"). Com-less.
 *
 *   0xF042  spi_xfer_byte                   10  called by spi_flash_exchange (0x99C8)
 *   0xEF86  hid_get_idle                    13  reached by LJMP from hid_class_request (0xE335)
 *   0xECAA  hdmi_rx_hdcp_encryption_enable  21  reached by LJMP from hdmirx_hdcp_init (0xE5E3)
 *
 * The three share no hardware; the map groups them and no measurement splits them.
 * hid_class_request is not here: with it the map's tie runs form a cycle (tools/c51partcheck,
 * 10 modules through M_A955 and M_254B), so it is a module of its own.
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE.
 *   LARGE      load bearing for 0xECAA: reg_modify_bool32 takes its mask in its XDATA
 *              parameter block. SMALL stores it to DATA.
 *   9, OMF2    chosen, the set of the built modules. OPTIMIZE(8,SIZE) and V9.56 give the
 *              same bytes.
 *
 * RAM. The bit 0xECAA passes on is its own bit parameter: hdmirx_hdcp_init does SETB 01H and
 * jumps in, and bit 0x01 is in the bit overlay group (work/analysis/91). hid_idle_4ms, XDATA
 * 0x12A3, is in the USB globals (usb_globals.c); wvalue_high_store (0xF0D0) writes
 * it on SET_IDLE.
 */
#include "ms213x_regs.h"
#include "ms213x.h"
#include "usb.h"

sfr SPIM_CMD  = 0xC8;
sfr SPIM_DATA = 0xC9;
sbit SPIM_DONE = SPIM_CMD ^ 7;

/* 0xF042. SFRs C8 and C9 with chip select on P2.2 (ann_logic.md 4.4). spi_flash_exchange's
 * tail loop writes C9, waits for C8.7 and sets it again; the read back of C9 is the return
 * value, which that caller ignores. */
unsigned char spi_xfer_byte(unsigned char b)
{
    SPIM_DATA = b;
    while (!SPIM_DONE)
        ;
    SPIM_DONE = 1;
    return SPIM_DATA;
}

/* 0xEF86. HID GET_IDLE: the one byte duration SET_IDLE stored. */
void hid_get_idle(void)
{
    portb_write_block(1, &hid_idle_4ms);
}

/* 0xECAA. HDCP_CTRL bit 0, HDCP_ENC_EN (rk628; aml ENCRIPTION_ENABLE), follows the flag
 * (ann_boot.md 6.9, dump E0C0 = 01): the MS7200 SDK's
 * ms7200drv_hdmi_rx_controller_hdcp_encryption_enable. */
void hdmi_rx_hdcp_encryption_enable(bit on)
{
    reg_modify_bool32(HDCP_CTRL, 1, on);
}
