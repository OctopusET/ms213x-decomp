/* MS2131 firmware, matching reconstruction: the UVC and UAC class control requests.
 *
 * ONE VENDOR MODULE (round 108 partition M_CEAF, work/analysis/88). The endpoint 0 handlers
 * for the class requests on the VideoControl interface (the processing unit's brightness,
 * contrast, hue and saturation) and the AudioControl interface (the feature unit's mute and
 * volume), and the common block segment C51 lifts out of them. Linux's gadget side of the
 * same, f_uvc.c and f_uac1.c, passes the requests to user space; here every reply is fixed.
 *
 *   interface 0x1193, VideoControl          interface 0x1195, AudioControl
 *   0x9129  uvc_pu_set_cur   SET_CUR 194    0xDDAF  uac_set_cur    SET_CUR  49
 *   0x91EB  uvc_vc_get_cur   GET_CUR 194    0xDCE9  uac_get_cur    GET_CUR  51
 *   0xCC4C  vc_get_min       GET_MIN  78    0xE33E  ac_get_min     GET_MIN  42
 *   0xCE64  vc_get_max       GET_MAX  75    0xE487  ac_get_max     GET_MAX  41
 *   0xD2D7  vc_get_res       GET_RES  67    0xE835  uac_get_res    GET_RES  33
 *   0xCD35  vc_get_len       GET_LEN  77
 *   0xC422  uvc_vc_get_info  GET_INFO 89
 *   0xCC9A  uvc_pu_get_def   GET_DEF  78
 *
 *   0xCEAF  Com, 75 bytes, entries 0xCEAF 0xCEB1 0xCEB4 0xCEB6 0xCEB7 0xCEB8 0xCEBF 0xCEE0
 *           0xCEED, compiled here as L?0173 L?0174 L?0175 L?0176 L?0177 L?0178 L?0179
 *           L?0180 L?0182 (L?0181 is a second label on 0xCEE0). The thirteen functions
 *           produce the whole segment, no stand-in.
 *
 * ROUTING (M_A955). usb_setup (0x89DD) indexes a seven entry LJMP table at 0x8A8B with
 * bRequest - 0x81, one router per GET_ request: GET_CUR 0xE912, GET_MIN 0xE931, GET_MAX
 * 0xE950, GET_RES 0xECD4, GET_LEN 0xF037, GET_INFO 0xF02C, GET_DEF 0xECE9. SET_CUR goes
 * from ep0_setup (0xB519) to 0xE8F3. Each router picks the handler by the interface in the
 * low byte of wIndex; the VideoStreaming handlers are uvc_vs_probe.c's.
 *
 * The VideoControl handlers switch on the entity in the high byte of wIndex, then on the
 * control selector in the high byte of wValue. The AudioControl handlers switch on the
 * selector alone. Mute is the only audio control the hardware implements; volume is
 * answered and dropped, and the feature unit descriptor lists mute only (usbdesc.md 7.2).
 *
 * DIRECTIVES: CODE LARGE OPTIMIZE(9,SPEED) OMF2, no REGFILE, for every row.
 *   9      the level at which C51 lifts common blocks, work/analysis/57.
 *   OMF2   load bearing for 0x91EB: under OMF51 the 120 byte jump at 0x922E comes out LJMP
 *          where the image has SJMP, 195 bytes against 194, under every C51 version tried.
 *   LARGE  load bearing for 0x9129: its local cur is in the xdata overlay, 0x1A71. SMALL
 *          puts it in DATA, 175 bytes, and 0xCEBF and 0xCEED change with it.
 *
 * RAM. pu_error is the module's own (work/analysis/91). The USB globals are usb_globals.c's,
 * the UVC state (DATA 0x30..0x37, X16) uvc_controls.c's.
 *
 * WHERE THE C IS WRITTEN UNNATURALLY, each marked at its site:
 *   uac_get_cur switches on an int local, then stores 0 to ACC: the image keeps the switch
 *       value in R6:R7 AND tests its high half with CLR A; this C51 does one or the other.
 * PROVEN: rounds 76 to 97: without the int, 49 bytes against 51; a char is 46.
 *   uvc_pu_set_cur's case 0 holds a null statement: a bare return is merged with the
 *       epilogue and tested first, where the image tests it last with its own RET.
 */
#include "ms213x.h"
#include "video.h"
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
#define PU_MAX                  100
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
static unsigned char xdata pu_error = 0;        /* 0x1178, ?C_INITSEG record 112 */

sfr ACC = 0xE0;

/* ---------------------------------------------------------------- 0x9129, 194 bytes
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
            if (cur < -128 || cur > 127) { /* BRIGHTNESS (0xF6C0) is signed 8-bit */
                pu_error = UVC_ERR_OUT_OF_RANGE; ep0_stall = 1; return;
            }
            pu_dirty |= PU_DIRTY_BRIGHTNESS;
            pu_brightness[0] = ep0_payload[0];
            pu_brightness[1] = ep0_payload[1];
            return;
        case UVC_PU_CONTRAST_CONTROL:
            if (ep0_payload[1] > 0) {      /* CONTRAST (0xF6C1) is unsigned 8-bit (0..255) */
                pu_error = UVC_ERR_OUT_OF_RANGE; ep0_stall = 1; return;
            }
            pu_dirty |= PU_DIRTY_CONTRAST;
            pu_contrast[0] = ep0_payload[0];
            pu_contrast[1] = ep0_payload[1];
            return;
        case UVC_PU_HUE_CONTROL:
            cur = ep0_payload[1];
            cur = (cur << 8) | ep0_payload[0];
            if (cur < -128 || cur > 127) { /* HUE (0xF6C3) is signed 8-bit */
                pu_error = UVC_ERR_OUT_OF_RANGE; ep0_stall = 1; return;
            }
            pu_dirty |= PU_DIRTY_HUE;
            pu_hue[0] = ep0_payload[0];
            pu_hue[1] = ep0_payload[1];
            return;
        case UVC_PU_SATURATION_CONTROL:
            if (ep0_payload[1] > 0) {      /* SATURATION (0xF6C2) is unsigned 8-bit (0..255) */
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

/* ---------------------------------------------------------------- 0x91EB, 194 bytes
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

/* ---------------------------------------------------------------- 0xCC4C, 78 bytes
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

/* ---------------------------------------------------------------- 0xCE64, 75 bytes
 * GET_MAX on VideoControl (UVC 1.1 4.2.2.3): replies 100 (PU_MAX, 2 bytes LE) for all four
 * processing unit controls (brightness, contrast, hue, saturation); accepts power mode
 * silently with no data stage, and stalls unknown entities or selectors. Four identical PU
 * bodies are kept separate so C51 emits the image's cross-jump SJMP chain (as vc_get_min). */
void vc_get_max(void)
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
            ep0_payload[0] = PU_MAX; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_CONTRAST_CONTROL:
            ep0_payload[0] = PU_MAX; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_HUE_CONTROL:
            ep0_payload[0] = PU_MAX; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        case UVC_PU_SATURATION_CONTROL:
            ep0_payload[0] = PU_MAX; ep0_payload[1] = 0; portb_write_block(PU_LEN, ep0_payload);
            break;
        default: ep0_stall = 1; break;
        }
        break;
    default:
        ep0_stall = 1;
        break;
    }
}

/* ---------------------------------------------------------------- 0xD2D7, 67 bytes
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

/* ---------------------------------------------------------------- 0xCD35, 77 bytes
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

/* ---------------------------------------------------------------- 0xC422, 89 bytes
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

/* ---------------------------------------------------------------- 0xCC9A, 78 bytes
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

/* ---------------------------------------------------------------- 0xDDAF, 49 bytes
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

/* ---------------------------------------------------------------- 0xDCE9, 51 bytes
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

/* ---------------------------------------------------------------- 0xE33E, 42 bytes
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

/* ---------------------------------------------------------------- 0xE487, 41 bytes
 * GET_MAX on the audio feature unit: muted, FU_VOLUME_MAX. */
void ac_get_max(void)
{
    switch (setup.wValue.w >> 8) {
    case UAC_FU_MUTE:   ep0_payload[0] = 1; portb_write_block(FU_MUTE_LEN, ep0_payload); break;
    case UAC_FU_VOLUME:
        ep0_payload[0] = (unsigned char)FU_VOLUME_MAX; ep0_payload[1] = FU_VOLUME_MAX >> 8;
        portb_write_block(FU_VOLUME_LEN, ep0_payload);
        break;
    default: ep0_stall = 1; break;
    }
}

/* ---------------------------------------------------------------- 0xE835, 33 bytes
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
