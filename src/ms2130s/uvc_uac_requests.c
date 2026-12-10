/* GUESS: the MS2130S object uvc_uac_requests.c, common (work/link/b30s/groups.txt). Members in
 * definition order (work/link/b30s/members.tsv), carried from src/ms2131s/uvc_uac_requests.c
 * (all 13 functions same in src/ms2130s/origin.tsv; hdcp_default_keys checks P2.1 in b30s).
 * UVC VideoControl / processing unit and UAC AudioControl feature unit EP0 class handlers.
 * Owns ?C_INITSEG record 13 (?XD?UVC_UAC_REQUESTS at X:1123..1125, pu_error at X:1124).
 *
 * DIRECTIVES: CODE SYMBOLS LARGE OPTIMIZE(9,SPEED) OBJECTADVANCED C51VER(952). */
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
#define PU_DEF                  50      /* also the boot value, usb_desc_stage */
#define PU_LEN                  2       /* wBrightness and the others are two bytes */

/* pu_dirty bits; int1_isr re-applies all four when any is set */
#define PU_DIRTY_BRIGHTNESS     0x01
#define PU_DIRTY_CONTRAST       0x02
#define PU_DIRTY_HUE            0x04
#define PU_DIRTY_SATURATION     0x08

/* The last error, read back through VC_REQUEST_ERROR_CODE_CONTROL. The firmware swaps UVC's
 * 5 and 6: 5 for an unknown selector, 6 for an unknown entity. */
static unsigned char xdata pu_error = 0;        /* 0x1124, ?C_INITSEG record 13 (0 based) */
/* GUESS padding bytes at X:1123 and X:1125 flanking pu_error (X:1124) inside the 3 B
 * ?XD?UVC_UAC_REQUESTS segment pinned at 0x1123 in work/link/b30s/anchors.txt. Named for
 * Note 91 sum order: gap_at_1123 (25) < pu_error (116) < gap_at_1125_z (117). */
unsigned char xdata gap_at_1123;
unsigned char xdata gap_at_1125_z;
/* MEASURED b30s binds ?XD?UVC_UAC_REQUESTS at X:1123 (pu_error, record 13, at X:1124): this
 * object comes after usb_app.c and before usb_globals.c in input order. */

sfr ACC = 0xE0;
void uac_get_max(void);

/* Forward prototypes for b30s address-order definitions */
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

sfr P2 = 0xA0;
sbit hdcp_strap = P2 ^ 1;
extern void hdcp_keys_set(unsigned char *ksv, unsigned char *keys);     /* slot 53 */

/* MEASURED C:3005, 19 B. While P2.1 reads low (JB 0xA1 at C:3005), calls hdcp_keys_set(0, 0)
 * via slot 53 (B1:A999). */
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
