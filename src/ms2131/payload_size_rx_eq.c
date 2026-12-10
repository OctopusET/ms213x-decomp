/* MS2131 firmware, matching reconstruction: the UVC payload size, the HDMI RX equaliser tap,
 * and the SET_SEL data stage.
 *
 * ONE VENDOR MODULE (round 113 partition, the placeholder "unsorted/a2ec.c"). Com-less. The
 * three share no hardware; the map groups them and no measurement splits them.
 *
 *   0xD959  usb_stream_packet_size_update   57  called by uvc_vs_probe_set (0xAC6F)
 *   0xEC95  rx_eq_set                       21  called by rx_eq_train and rx_eq_defaults
 *   0xEF79  set_sel_data_drop               13  reached through the thunk at 0xF114
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE.
 *   LARGE      load bearing for 0xD959 (SMALL folds the two code int loads differently, 62
 *              bytes) and 0xEF79 (its buffer is an XDATA local, R3 = 1).
 *   9, OMF2    chosen, the set of the built modules. 8 and V9.56 give the same bytes.
 *
 * RAM. 0xEF79's buffer is its own local, 0x1A71 in INT0's tree of the XDATA overlay group
 * (work/analysis/91), not a global. vs_probe is usb_globals.c's, cur_format uvc_controls.c's.
 */
#include "ms213x.h"
#include "ms213x_regs.h"
#include "usb.h"

#define RX_EQ_TAP_MAX   0x1F    /* RX_EQ_TAP[4:0] */

/* vs_maxpacket index by VideoStreaming alternate setting */
#define VS_ALT_1        0
#define VS_ALT_3        2

/* 0xEF79. SET_SEL's data stage, from ep0_setup (0xB519) through 0xF114: the six bytes
 * arrive in the EP0 OUT buffer at 0xFB00, are read in four byte bursts, and dropped. Linux's
 * dwc3_ep0_set_sel_cmpl keeps them for the U1/U2 exit latencies; this firmware never uses
 * them. */
void set_sel_data_drop(void)
{
    unsigned char buf[8];

    portb_read_block_fb(8, buf);
}

/* 0xEC95. Set RX_EQ_TAP[4:0], clamped to the top tap. The clamp is dead for two of the
 * three callers, which mask to 0x1F themselves. */
void rx_eq_set(unsigned char tap)
{
    unsigned char t;

    t = (tap > RX_EQ_TAP_MAX) ? RX_EQ_TAP_MAX : tap;
    regModify(RX_EQ_TAP, RX_EQ_TAP_MAX, t);
}

/* 0xD959. On a high speed isochronous link, the probe's dwMaxPayloadTransferSize (low half,
 * little endian, hence two byte stores) from the alternate setting's wMaxPacketSize:
 * format 1, MJPEG at high speed (usbdesc.md 7.1), takes alt 1's plain 800; the other takes
 * alt 3's bytes per microframe, size times transactions, 3 * 1024. */
void usb_stream_packet_size_update(void)
{
    unsigned int v;

    if (cur_format == 1) {
        vs_probe[PROBE_MAX_PAYLOAD_SIZE]     = vs_maxpacket[VS_ALT_1];
        vs_probe[PROBE_MAX_PAYLOAD_SIZE + 1] = vs_maxpacket[VS_ALT_1] >> 8;
    } else {
        v = ((vs_maxpacket[VS_ALT_3] >> USB_EP_MAXP_MULT_SHIFT) + 1)
          * (vs_maxpacket[VS_ALT_3] & USB_ENDPOINT_MAXP_MASK);
        vs_probe[PROBE_MAX_PAYLOAD_SIZE]     = v;
        vs_probe[PROBE_MAX_PAYLOAD_SIZE + 1] = v >> 8;
    }
}
