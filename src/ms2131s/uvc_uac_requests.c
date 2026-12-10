/* GUESS: the S object uvc_uac_requests.c, common (work/link/b31s/groups.txt). Members in
 * definition order; of them only those b31s-cal places EXACT, WEAK or RELOC
 * (work/decomp/b31s/cal.tsv), copied from src/ms2131 (uvc_uac_requests.c, usb_ep0_control.c). */
#include <absacc.h>
#include "ms213x.h"
#include "ms213x_regs.h"
#include "video.h"
#include "dwc3.h"
#include "usb.h"

/* wIndex high byte: the entity IDs of the VideoControl descriptor (usbdesc.md 7.1) */
#define VC_ENTITY_INTERFACE     0       /* the interface itself */
#define VC_ENTITY_CAMERA        1       /* input terminal, ITT_CAMERA, no controls */
#define VC_ENTITY_PU            2       /* processing unit, bmControls 0x000F */

/* UVC 1.1 4.2.1.2 bRequestErrorCode values */
#define UVC_ERR_OUT_OF_RANGE    4
#define UVC_ERR_INVALID_UNIT    5
#define UVC_ERR_INVALID_CONTROL 6

/* The processing unit range the replies state. SET_CUR does not hold the host to it. */
#define PU_MIN                  0
#define PU_RES                  1
#define PU_DEF                  50      /* also the boot value, usb_desc_stage (0x3D4F) */
#define PU_LEN                  2       /* wBrightness and the others are two bytes */

/* pu_dirty bits; int1_isr re-applies all four when any is set */
#define PU_DIRTY_BRIGHTNESS     0x01
#define PU_DIRTY_CONTRAST       0x02
#define PU_DIRTY_HUE            0x04
#define PU_DIRTY_SATURATION     0x08

/* The last error, read back through VC_REQUEST_ERROR_CODE_CONTROL. The firmware swaps UVC's
 * 5 and 6: 5 for an unknown selector, 6 for an unknown entity. */
static unsigned char xdata pu_error = 0;        /* 0x1124, ?C_INITSEG record 22 (0 based) */
/* GUESS a byte of this segment at 0x1123 that nothing reads, as MS2131's hdmirx_reserved3 in
 * front of the byte at 0x1124 (src/ms2131/iec958_fs_code.c): with 0x1123 free the ten byte
 * ?XD?UVC_CONTROLS would go to 0x111A under first fit (work/analysis/91), and the image has
 * spi_flash_exchange's nine byte frame there and ?XD?UVC_CONTROLS at 0x1E59. The segment is
 * pinned in work/link/b31s/anchors.txt. Named to sort first (25, pu_error 116). */
unsigned char xdata gap_at_1123;
#ifdef MS2131S_ZNXC006
/* INFERRED z6 places _dwc3_gadget_set_xfer_resource at X:1126, leaving X:1125 occupied
 * inside ?XD?UVC_UAC_REQUESTS (X:1123..1125, 3 B); uac_pad_1125 sums to 124 (> pu_error 116). */
unsigned char xdata uac_pad_1125;
#endif
/* MEASURED the rows bind ?XD?UVC_UAC_REQUESTS 0x1123 (pu_error, record 22, at 0x1124): this
 * object comes after usb_app.c and before usb_globals.c in input order. */

sfr ACC = 0xE0;
void uac_get_max(void);

/* Forward prototypes for b31s address-order definitions */
void uvc_pu_set_cur(void);
void uvc_vc_get_cur(void);
void vc_get_min(void);
void uvc_pu_get_def(void);
void vc_get_res(void);
void vc_get_len(void);
void uvc_vc_get_info(void);
void uac_set_cur(void);
void uac_get_cur(void);
void ac_get_min(void);
void uac_get_res(void);

sfr P0 = 0x80;
sbit hdcp_strap = P0 ^ 5;
extern void hdcp_keys_set(unsigned char *ksv, unsigned char *keys);     /* slot 79 */

/* MEASURED C:3FF7, 19 B. New: while P0.5 reads low, hdcp_keys_set with both pointers null
 * (R3 R2 R1 and X:1B90..1B92 cleared, LCALL C:02CF). */
/* GUESS the name hdcp_default_keys and uvc_uac_requests.c def#0 placement (opens COMMON Page 3
 * at C:3FF7 ahead of uvc_pu_set_cur C:400A). */
void hdcp_default_keys(void)
{
    if (!hdcp_strap)
        hdcp_keys_set(0, 0);
}

/* MEASURED C:400A, 152 B. MS2131 uvc_uac_requests.c:uvc_pu_set_cur */
/* ---------------------------------------------------------------- MS2131 0x9129, 194 bytes
 * SET_CUR on the processing unit: store the control and flag it for int1_isr. Brightness
 * and hue are signed and must lie in -128..127; contrast and saturation only need a zero
 * high byte. The lifted runs 0xCEBF (assemble cur) and 0xCEED (the upper bound compare)
 * have both their sites here. */
void uvc_pu_set_cur(void)
{
    int cur;

    portb_read_block_fb(setup.wLength, ep0_payload);
    switch (setup.wIndex.w >> 8) {
    case VC_ENTITY_INTERFACE:
        (void)0;        /* keeps the case body, see the header */
        return;
    case VC_ENTITY_PU:
        pu_error = 0;
        switch (setup.wValue.w >> 8) {
        case UVC_PU_BRIGHTNESS_CONTROL:
            cur = ep0_payload[1];
            cur = (cur << 8) | ep0_payload[0];
            if (cur < -128 || cur > 127) { /* BRIGHTNESS (0xFC90) is signed 8-bit */
                pu_error = UVC_ERR_OUT_OF_RANGE; ep0_stall = 1; return;
            }
            pu_dirty |= PU_DIRTY_BRIGHTNESS;
            pu_brightness[0] = ep0_payload[0];
            pu_brightness[1] = ep0_payload[1];
            return;
        case UVC_PU_CONTRAST_CONTROL:
            if (ep0_payload[1] > 0) {      /* CONTRAST (0xFC91) is unsigned 8-bit (0..255) */
                pu_error = UVC_ERR_OUT_OF_RANGE; ep0_stall = 1; return;
            }
            pu_dirty |= PU_DIRTY_CONTRAST;
            pu_contrast[0] = ep0_payload[0];
            pu_contrast[1] = ep0_payload[1];
            return;
        case UVC_PU_HUE_CONTROL:
            cur = ep0_payload[1];
            cur = (cur << 8) | ep0_payload[0];
            if (cur < -128 || cur > 127) { /* HUE (0xFC93) is signed 8-bit */
                pu_error = UVC_ERR_OUT_OF_RANGE; ep0_stall = 1; return;
            }
            pu_dirty |= PU_DIRTY_HUE;
            pu_hue[0] = ep0_payload[0];
            pu_hue[1] = ep0_payload[1];
            return;
        case UVC_PU_SATURATION_CONTROL:
            if (ep0_payload[1] > 0) {      /* SATURATION (0xFC92) is unsigned 8-bit (0..255) */
                pu_error = UVC_ERR_OUT_OF_RANGE; ep0_stall = 1; return;
            }
            pu_dirty |= PU_DIRTY_SATURATION;
            pu_sat[0] = ep0_payload[0];
            pu_sat[1] = ep0_payload[1];
            return;
        }
        pu_error = UVC_ERR_INVALID_UNIT;
        ep0_stall = 1;
        return;
    }
    pu_error = UVC_ERR_INVALID_CONTROL;
    ep0_stall = 1;
}

/* MEASURED C:40B2, 183 B. MS2131 uvc_uac_requests.c:uvc_vc_get_cur */
/* ---------------------------------------------------------------- MS2131 0x91EB, 194 bytes
 * GET_CUR on VideoControl: the interface's power mode (0) and last error, the processing
 * unit's stored controls. The camera terminal answers nothing and does not stall. */
void uvc_vc_get_cur(void)
{
    switch (setup.wIndex.w >> 8) {
    case VC_ENTITY_INTERFACE:
        switch (setup.wValue.w >> 8) {
        case UVC_VC_VIDEO_POWER_MODE_CONTROL:
            ep0_payload[0] = 0;        portb_write_block(1, ep0_payload); break;
        case UVC_VC_REQUEST_ERROR_CODE_CONTROL:
            ep0_payload[0] = pu_error; portb_write_block(1, ep0_payload); break;
        default: ep0_stall = 1; break;
        }
        break;
    case VC_ENTITY_CAMERA:
        break;
    case VC_ENTITY_PU:
        switch (setup.wValue.w >> 8) {
        case UVC_PU_BRIGHTNESS_CONTROL:
            ep0_payload[0] = pu_brightness[0];
            ep0_payload[1] = pu_brightness[1];
            portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_CONTRAST_CONTROL:
            ep0_payload[0] = pu_contrast[0];
            ep0_payload[1] = pu_contrast[1];
            portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_HUE_CONTROL:
            ep0_payload[0] = pu_hue[0];
            ep0_payload[1] = pu_hue[1];
            portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_SATURATION_CONTROL:
            ep0_payload[0] = pu_sat[0];
            ep0_payload[1] = pu_sat[1];
            portb_write_block(PU_LEN, ep0_payload);
            break;
        }
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* MEASURED C:45BF, 48 B. MS2131 uvc_uac_requests.c:uac_get_cur */
/* ---------------------------------------------------------------- MS2131 0xDCE9, 51 bytes
 * GET_CUR on the audio feature unit: the mute bit, volume 0 dB. Any other selector answers
 * 1 where the other audio handlers stall. */
void uac_get_cur(void)
{
    unsigned int sel = setup.wValue.w >> 8;   /* puts the selector in R6:R7, see the header */

    ACC = 0;            /* the CLR A the switch guard reads, see the header */
    switch (sel) {
    case UAC_FU_MUTE:
        ep0_payload[0] = audio_mute_get(); portb_write_block(FU_MUTE_LEN, ep0_payload);
        break;
    case UAC_FU_VOLUME:
        ep0_payload[0] = 0; portb_write_block(FU_VOLUME_LEN, ep0_payload);
        break;
    default:
        ep0_payload[0] = 1; portb_write_block(1, ep0_payload);
        break;
    }
}

/* MEASURED C:5001, 78 B. MS2131 uvc_uac_requests.c:vc_get_min */
/* ---------------------------------------------------------------- MS2131 0xCC4C, 78 bytes
 * GET_MIN on VideoControl. Four bodies, not four stacked labels: the image reaches the one
 * surviving copy through a chain of SJMPs, which is C51 cross jumping identical bodies.
 * The power mode control answers nothing, as in GET_MAX, GET_RES and GET_DEF. */
void vc_get_min(void)
{
    switch (setup.wIndex.w >> 8) {
    case VC_ENTITY_INTERFACE:
        switch (setup.wValue.w >> 8) {
        case UVC_VC_VIDEO_POWER_MODE_CONTROL: break;
        default: ep0_stall = 1; break;
        }
        break;
    case VC_ENTITY_PU:
        switch (setup.wValue.w >> 8) {
        case UVC_PU_BRIGHTNESS_CONTROL:
            ep0_payload[0] = PU_MIN; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_CONTRAST_CONTROL:
            ep0_payload[0] = PU_MIN; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_HUE_CONTROL:
            ep0_payload[0] = PU_MIN; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_SATURATION_CONTROL:
            ep0_payload[0] = PU_MIN; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        default: ep0_stall = 1; break;
        }
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* MEASURED C:51A2, 33 B. MS2131 uvc_uac_requests.c:uac_get_res */
/* ---------------------------------------------------------------- MS2131 0xE835, 33 bytes
 * GET_RES on the audio feature unit: 1 for mute, 1/256 dB for volume. */
void uac_get_res(void)
{
    switch (setup.wValue.w >> 8) {
    case UAC_FU_MUTE:   ep0_payload[0] = 1; portb_write_block(FU_MUTE_LEN, ep0_payload); break;
    case UAC_FU_VOLUME:
        ep0_payload[0] = 1; ep0_payload[1] = 0; portb_write_block(FU_VOLUME_LEN, ep0_payload);
        break;
    default: ep0_stall = 1; break;
    }
}

/* MEASURED C:5231, 34 B. MS2131 usb_ep0_control.c:uac_get_max */
/* UAC 1.0 GET_MAX on the if_ac2 feature unit (5.2.2.4.3): replies 1 (muted, 1 byte) for
 * UAC_FU_MUTE, 0x1FFF (+31.996 dB in 1/256 dB units, 2 bytes LE) for UAC_FU_VOLUME, and
 * stalls any other control selector. */
void uac_get_max(void)
{
    switch (setup.wValue.w >> 8) {
    case UAC_FU_MUTE:
        ep0_payload[0] = 1;
        portb_write_block(FU_MUTE_LEN, ep0_payload);
        break;
    case UAC_FU_VOLUME:
        ep0_payload[0] = (unsigned char)FU_VOLUME_MAX;
        ep0_payload[1] = FU_VOLUME_MAX >> 8;
        portb_write_block(FU_VOLUME_LEN, ep0_payload);
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* MEASURED C:56A6, 47 B. MS2131 uvc_uac_requests.c:uac_set_cur */
/* ---------------------------------------------------------------- MS2131 0xDDAF, 49 bytes
 * SET_CUR on the audio feature unit: mute drives AUD_CTRL_MUTE, the volume is received and
 * dropped. */
void uac_set_cur(void)
{
    switch (setup.wValue.w >> 8) {
    case UAC_FU_MUTE:
        portb_read_block_fb(FU_MUTE_LEN, ep0_payload);
        if (ep0_payload[0]) audio_mute_set(); else audio_mute_clear();
        break;
    case UAC_FU_VOLUME:
        portb_read_block_fb(FU_VOLUME_LEN, ep0_payload);
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* MEASURED C:580B, 67 B. MS2131 uvc_uac_requests.c:vc_get_res */
/* ---------------------------------------------------------------- MS2131 0xD2D7, 67 bytes
 * GET_RES on VideoControl, one body for the four controls. */
void vc_get_res(void)
{
    switch (setup.wIndex.w >> 8) {
    case VC_ENTITY_INTERFACE:
        switch (setup.wValue.w >> 8) {
        case UVC_VC_VIDEO_POWER_MODE_CONTROL: break;
        default: ep0_stall = 1; break;
        }
        break;
    case VC_ENTITY_PU:
        switch (setup.wValue.w >> 8) {
        case UVC_PU_BRIGHTNESS_CONTROL:
        case UVC_PU_CONTRAST_CONTROL:
        case UVC_PU_HUE_CONTROL:
        case UVC_PU_SATURATION_CONTROL:
            ep0_payload[0] = PU_RES; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        default: ep0_stall = 1; break;
        }
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* MEASURED C:584E, 89 B. MS2131 uvc_uac_requests.c:uvc_vc_get_info */
/* ---------------------------------------------------------------- MS2131 0xC422, 89 bytes
 * GET_INFO on VideoControl: 0 for the two interface controls; GET, SET and the "disabled
 * by automatic mode" bit for every processing unit control, though nothing here is ever
 * automatic. */
void uvc_vc_get_info(void)
{
    switch (setup.wIndex.w >> 8) {
    case VC_ENTITY_INTERFACE:
        switch (setup.wValue.w >> 8) {
        case UVC_VC_VIDEO_POWER_MODE_CONTROL:
            ep0_payload[0] = 0; portb_write_block(1, ep0_payload);
            break;
        case UVC_VC_REQUEST_ERROR_CODE_CONTROL:
            ep0_payload[0] = 0; portb_write_block(1, ep0_payload);
            break;
        default: ep0_stall = 1; break;
        }
        break;
    case VC_ENTITY_PU:
        switch (setup.wValue.w >> 8) {
        case UVC_PU_BRIGHTNESS_CONTROL:
        case UVC_PU_CONTRAST_CONTROL:
        case UVC_PU_HUE_CONTROL:
        case UVC_PU_SATURATION_CONTROL:
            ep0_payload[0] = UVC_CONTROL_CAP_GET | UVC_CONTROL_CAP_SET | UVC_CONTROL_CAP_DISABLED;
            portb_write_block(1, ep0_payload);
            break;
        default: ep0_stall = 1; break;
        }
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* MEASURED C:58A7, 75 B. MS2131 uvc_uac_requests.c:vc_get_len */
/* ---------------------------------------------------------------- MS2131 0xCD35, 77 bytes
 * GET_LEN on VideoControl: four zero bytes, and wLength of them rather than a fixed count. */
void vc_get_len(void)
{
    switch (setup.wIndex.w >> 8) {
    case VC_ENTITY_INTERFACE:
        switch (setup.wValue.w >> 8) {
        case UVC_VC_VIDEO_POWER_MODE_CONTROL:
            ep0_payload[0] = 0; ep0_payload[1] = 0; ep0_payload[2] = 0; ep0_payload[3] = 0;
            portb_write_block(setup.wLength, ep0_payload);
            break;
        default: ep0_stall = 1; break;
        }
        break;
    case VC_ENTITY_PU:
        switch (setup.wValue.w >> 8) {
        case UVC_PU_BRIGHTNESS_CONTROL:
        case UVC_PU_CONTRAST_CONTROL:
        case UVC_PU_HUE_CONTROL:
        case UVC_PU_SATURATION_CONTROL:
            ep0_payload[0] = 0; ep0_payload[1] = 0; ep0_payload[2] = 0; ep0_payload[3] = 0;
            portb_write_block(setup.wLength, ep0_payload);
            break;
        default: ep0_stall = 1; break;
        }
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* MEASURED C:58F2, 78 B. MS2131 uvc_uac_requests.c:uvc_pu_get_def */
/* ---------------------------------------------------------------- MS2131 0xCC9A, 78 bytes
 * GET_DEF on VideoControl (UVC 1.1 4.2.2.3): replies 50 (PU_DEF, 2 bytes LE, matching the
 * boot defaults written by usb_desc_stage) for all four processing unit controls; accepts
 * power mode silently, and stalls unknown entities or selectors. Four identical PU bodies
 * are kept separate for C51's cross-jump SJMP chain (as vc_get_min). */
void uvc_pu_get_def(void)
{
    switch (setup.wIndex.w >> 8) {
    case VC_ENTITY_INTERFACE:
        switch (setup.wValue.w >> 8) {
        case UVC_VC_VIDEO_POWER_MODE_CONTROL: break;
        default: ep0_stall = 1; break;
        }
        break;
    case VC_ENTITY_PU:
        switch (setup.wValue.w >> 8) {
        case UVC_PU_BRIGHTNESS_CONTROL:
            ep0_payload[0] = PU_DEF; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_CONTRAST_CONTROL:
            ep0_payload[0] = PU_DEF; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_HUE_CONTROL:
            ep0_payload[0] = PU_DEF; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_SATURATION_CONTROL:
            ep0_payload[0] = PU_DEF; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        default: ep0_stall = 1; break;
        }
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* MEASURED C:5940, 42 B. MS2131 uvc_uac_requests.c:ac_get_min */
/* ---------------------------------------------------------------- MS2131 0xE33E, 42 bytes
 * GET_MIN on the audio feature unit: unmuted, 0 dB. */
void ac_get_min(void)
{
    switch (setup.wValue.w >> 8) {
    case UAC_FU_MUTE:   ep0_payload[0] = 0; portb_write_block(FU_MUTE_LEN, ep0_payload); break;
    case UAC_FU_VOLUME:
        ep0_payload[0] = 0; ep0_payload[1] = 0; portb_write_block(FU_VOLUME_LEN, ep0_payload);
        break;
    default: ep0_stall = 1; break;
    }
}
