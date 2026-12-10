# UVC 1.0/1.1 Video and UAC 1.0 Audio Stack

USB descriptor staging, UVC VideoControl / VideoStreaming negotiation and
Processing Unit controls, and UAC 1.0 AudioControl / AudioStreaming behavior
across `ms2131`, `lib2027`, `b31s`, `b30s`, and `z6`.

Cross-references: [usb-dwc3.md](usb-dwc3.md),
[hid-vendor-protocol.md](hid-vendor-protocol.md),
[video-pipeline.md](video-pipeline.md),
[audio-asrc-mixer.md](audio-asrc-mixer.md), [spi-flash.md](spi-flash.md).

---

## 1. Runtime Descriptor Staging and `struct dev_cfg`

### 1.1 `struct dev_cfg` Layout (`XDATA 0x118F`)

`dev_cfg_defaults()` populates `dev_config` at `XDATA 0x118F` on every USB
start (`PROVEN`, `src/ms2131/usb.h:L31-L65`, `src/ms2131s/usb.h:L39-L86`,
`src/ms2130s/usb.h:L33-L79`, `src/ms2131/main.c:L554-L587`,
`src/ms2131s/main.c:L461-L498`, `src/ms2130s/main.c:L379-L403`):

| Offset | Field | `ms2131` (27 B) | `lib2027` (28 B) | `b31s` / `z6` (42 B) | `b30s` (42 B) | Status |
|---|---|---|---|---|---|---|
| `+0x00..0x03` | `ep_num[0..3]` | `{1, 2, 3, 4}` | `{1, 2, 3, 4}` | `{1, 2, 3, 4}` | `{1, 2, 3, 4}` | PROVEN |
| `+0x04..0x06` | `if_vc`, `if_vs`, `if_ac` | 0, 1, 2 | 0, 1, 2 | 0, 1, 2 | 0, 1, 2 | PROVEN |
| `+0x07..0x08` | `if_as_in`, `if_as_out` | 3, `0xFF` | 3, `0xFF` | 3, `0xFF` | 3, 0 (unwritten) | PROVEN |
| `+0x09` | `if_ac2` | `0xFF` | `0xFF` | **2 (collides with `if_ac`)** | `0xFF` | PROVEN |
| `+0x0A..0x0B` | `if_hid`, `if_hid_only` | 4, 0 | 4, 0 | 4, 0 | 4, 0 | PROVEN |
| `+0x0C..0x0F` | `stream_gate`, `ep_pair`, `iso_packets`, `iso_mult` | 0, 0, 1, 15 | 0, 0, 1, 15 | 0, 0, 1, 16 | 0, 0, 1, 16 | PROVEN |
| `+0x10..0x11` | `alt_bytes` (IN MPS) | 192 | 192 | 576 (`b31s`) / 192 (`z6`) | 576 | PROVEN |
| `+0x12..0x17` | `hook_a`, `hook_b` (3 B ptrs) | `usb_hook_nop` | `usb_hook_nop` | `usb_hook_nop` | `usb_hook_nop` | PROVEN |
| `+0x18` | `lib_18` | absent | 1 | 0 | 0 | PROVEN |
| `+0x19..0x1A` | `alt_bytes_out` (OUT MPS) | absent | absent | 192 | 0 (unwritten) | PROVEN |
| `+0x1B..0x29` | `in_rate/ch/bits`, `out_rate/ch/bits` | absent | absent | IN 96k/2ch/24b (`z6`: 48k/2ch/16b); OUT 48k/2ch/16b | IN 96k/2ch/24b; OUT 0 | PROVEN |

### 1.2 Configuration Descriptor Staging Buffer

`usb_config_desc_load()` copies the speed-appropriate configuration descriptor
from CODE into `config_desc[]` in XDATA on every `ConnectDone` (`PROVEN`,
`src/ms2131/usb_uvc_stream.c:L157-L231`, `src/ms2131s/usb_uvc_stream.c:L330-L397`):
- Buffer location and capacity: `XDATA 0x1341` (`ms2131`) / `XDATA 0x1342`
  (`lib2027`, both 1545 B) vs `XDATA 0x1350` (2048 B) on S
  (`src/ms2131/usb_globals.c:L82`, `src/ms2131s/usb_globals.c:L77`).
- Selection by `hid_only` and `dwc->speed`:
  - `hid_only != 0`: copies 27-byte `cfg_desc_hid` (1 HID interface, `if_hid_only=0`),
    rewrites both SS and HS device descriptors to `bDeviceClass/SubClass/Protocol = 0/0/0`
    and `idProduct = 0x0001`.
  - `USB_SPEED_SUPER` (5): copies `cfg_desc_ss`.
  - `USB_SPEED_HIGH` (3): copies `cfg_desc_hs`.
  - `USB_SPEED_FULL` (2) (or other): copies `other_speed_cfg` and rewrites
    `bDescriptorType` from `0x07` (`OTHER_SPEED_CONFIG`) to `0x02` (`CONFIG`).
- `open-ms213x` eliminates the XRAM `config_desc[]` copy by
  streaming `const __code` descriptors directly into Window B `DMA_EP0_IN_BUF`
  (768 B at `0xFD00` on V2, 2,048 B at `0xF000` on V3; zero wraparound).

### 1.3 `usb_desc_stage()` Flash Header Patching and Serials

At boot, the ROM mirrors the 48-byte flash header (`0x00..0x2F`) into XDATA
`0x1FD0..0x1FFF` (see [spi-flash.md](spi-flash.md)). `usb_desc_stage()` runs
once before `usb_start()` (`PROVEN`, `src/ms2131/hdmi_input.c:L590-L718`,
`src/ms2131s/hdmi_input.c:L1042-L1157`, `src/ms2130s/hdmi_input.c:L558-L675`):

1. Initializes UVC PU controls (`pu_brightness`, `pu_contrast`, `pu_hue`,
   `pu_sat`) to default 50.
2. Programs USB/system PLL (250 MHz integer slot 1 on non-S; 150 MHz fractional
   instance 1 on S).
3. **VID/PID override** (`XDATA 0x1FD4..0x1FD7`, BE16 in header -> LE16 in
   device descriptors): if `vid != 0xFFFF`, patches `idVendor` in both SS and
   HS device descriptors; if `pid != 0xFFFF`, patches `idProduct` in both.
4. **Product and audio strings** (`XDATA 0x1FE0..0x1FEF` video, `0x1FF0..0x1FFF`
   audio): if byte 0 (length) `!= 0xFF`, expands ASCII into UTF-16LE for String
   2/5 (`STR_PRODUCT_SS`/`STR_PRODUCT_USB2`) and String 4/6
   (`STR_AUDIO_SS`/`STR_AUDIO_USB2`).
5. **Serial number (`SERIAL_FLASH`: `0xFC40` non-S / `0x18040` S)**:
   - `ms2131` and `lib2027` (`with_serial = 1`): reads 8 bytes from SPI flash
     `0xFC40`; if blank (`0xFF`), synthesizes an 8-digit decimal serial via
     `ram_block_digits()` and writes it into String 3 (`STR_SERIAL_SS`, forward)
     and String 7 (`STR_SERIAL_USB2`, reversed digit order) (`PROVEN`,
     `src/ms2131/hdmi_input.c:L678-L715`).
   - `b31s`, `b30s`, `z6`: S-series moves `SERIAL_FLASH` to `0x18040`
     (`src/ms2131s/hdmi_input.c:L471`, `src/ms2130s/hdmi_input.c:L276`), but
     `main()` calls `usb_desc_stage(150, 0)` with `with_serial = 0`, so flash
     `0x18040` is never read and compile-time placeholder serials survive on USB
     (`PROVEN`, `src/ms2131s/main.c:L643`, `src/ms2130s/main.c:L489`):
     `20210623` (SS) / `20210621` (USB2) on `b31s` and `z6`; `20210629` on `b30s`.
   - `open-ms213x` applies `"MSCF"` `serial_override[8]` if
     valid, otherwise reads flash read-only on both V2 (`0xFC40`, 8 B) and V3
     (`0x18040`, 16 ASCII decimal digits) with a RAM-only fallback if blank.

### 1.4 Stock USB Descriptors and Quirks

All five variants advertise composite IAD device class `0xEF / 0x02 / 0x01`,
`bcdUSB = 0x0320` (SS) / `0x0200` (HS), `bcdDevice = 0x3100` (SS) / `0x2100`
(HS), default `idVendor = 0x345F`:
- `ms2131` / `lib2027`: `idProduct = 0x2131`; strings `USB3 Video`,
  `USB2 Video`, `USB3 Digital Audio`, `USB2 Digital Audio`.
- `b31s`: `idProduct = 0x2133`; same stock strings as `ms2131`.
- `z6`: `idProduct = 0x2133`; strings `Guermok USB3 Video`,
  `Guermok USB2 Video`, `Guermok USB3 Audio`, `Guermok USB2 Audio`.
- `b30s`: `idProduct = 0x2132`; strings `USB3 PLUS Video`, `USB3 PLUS Audio`,
  `USB Audio`.

Descriptor handler quirks (`PROVEN`):
- **String 5 length-clamp slip**: In `usb_get_descriptor()` for
  `STR_PRODUCT_USB2` (index 5), both non-S and S clamp `setup.wLength` to
  `product_name_usb2[0]` when `wLength > product_name_usb2[0]`, but pass
  `product_name_ss[0]` (`product_name_usb3_str2[0]`) as the length argument to
  `portb_write_block()` (`src/ms2131/usb_ep0_control.c:L495-L497`,
  `src/ms2131s/usb_ep0_control.c:L273-L274`).
- **`lib2027` String 8 (`STR_SERIAL_STEP`)**: Reading string descriptor index 8
  increments the first ASCII digit of String 3 (`str_stock_serial_ss[2]`)
  modulo 10 and returns String 3 (`src/ms2131/usb_ep0_control.c:L522-L532`).

---

## 2. UVC 1.0/1.1 VideoControl and VideoStreaming

### 2.1 Topology and Format / Frame Tables

Video uses `bcdUVC = 0x0100` (UVC 1.0, 26-byte probe/commit struct), interfaces
`if_vc = 0` (VideoControl) and `if_vs = 1` (VideoStreaming), and bulk endpoint
`0x83` (`EP_VIDEO_IN`, 1024 B x 16 burst at SS, 512 B at HS). Color matching
descriptor matrix coefficients: SMPTE 170M (4) on `ms2131`; BT.709 (1) on
`lib2027`, `b31s`, `b30s`, and `z6` (`PROVEN`, `src/ms2131/main.c:L303-L420`,
`src/ms2131s/main.c:L270-L410`, `src/ms2130s/main.c:L234-L360`).

| Variant | Config Desc Size (SS / HS) | UVC Formats (`bFormatIndex`) | SS Frame Counts and Peak Modes | HS Frame Counts and Notes | Status |
|---|---|---|---|---|---|
| `ms2131` | 1304 B / 1198 B | 1=MJPEG, 2=YUY2 | 11 MJPEG, 11 YUY2; frame 2 is 2560x1440 (30/20/10), 1080p60 | 11 MJPEG, 11 YUY2; frame 2 is 1600x1200 | PROVEN |
| `lib2027` | 1320 B / 1198 B | 1=MJPEG, 2=YUY2 | 11 MJPEG, 11 YUY2; SS frame 2 changed to 1600x1200 (60/50/30/20/10) | Same as `ms2131` | PROVEN |
| `b31s` | 1784 B / 1454 B | 1=MJPEG, 2=YUY2, 3=NV12, 4=RGB24 | MJPEG 11 (1080p240/144/120, 1440p144, 4K60, 4096x2160@60), YUY2 10 (4K30, 1440p50), NV12 4 (1080p120, 1440p60, 4K30), RGB24 3 (1080p60, 720p60, 800x600@60) | MJPEG 11, YUY2 11, NV12 3; no RGB24 in HS desc (`frames_rgb24_hs[3]` exists in CODE but unlinked in HS cfg) | PROVEN |
| `z6` | 1680 B / 1362 B | 1=MJPEG, 2=YUY2, 3=NV12, 4=RGB24 | Same 4 formats and video frame tables as `b31s` (smaller cfg due to 1 UAC alt) | Same as `b31s` | PROVEN |
| `b30s` | 1650 B / 1074 B | 1=MJPEG, 2=YUY2, 3=NV12, 4=RGB24 | MJPEG 9 (adds 2560x1080@60, 1080p240, 720p240, 1440p144), YUY2 7 (adds 2560x1080@60, 720p120), NV12 6 (adds 2560x1080@60, 720p120), RGB24 5 (adds 720p120, 720x576, 720x480, 640x480) | MJPEG 5, YUY2 4, NV12 4, RGB24 3 (720x576, 720x480, 640x480 @30/25) | PROVEN |

### 2.2 `VS_PROBE_CONTROL` and `VS_COMMIT_CONTROL` (`uvc_vs_probe.c`)

VideoStreaming requests on `if_vs` (1) handle `VS_PROBE_CONTROL` (1) and
`VS_COMMIT_CONTROL` (2) (`GET_CUR`, `GET_MIN`, `GET_MAX`, `GET_DEF`, `SET_CUR`),
plus `GET_INFO` returning `0x03` (`GET | SET`) and `GET_LEN` returning 26
(`PROVEN`, `src/ms2131/uvc_vs_probe.c:L1-L174`,
`src/ms2131s/uvc_vs_probe.c:L1-L282`, `src/ms2130s/uvc_vs_probe.c:L1-L285`):

- **26-byte payload** (`UVC_PROBE_LEN = 26`):
  - `bFormatIndex` (`[2]`) and `bFrameIndex` (`[3]`): indexed into speed-specific
    frame tables (`frames_mjpeg/yuy2/nv12/rgb24_ss/hs`).
  - `dwFrameInterval` (`[4..7]`, LE32 in 100 ns units = `10,000,000 / fps`):
    `fps_apply()` switches on byte 2 (`bits[23:16]`) (`PROVEN`,
    `src/ms2131/fps_select.c:L1-L47`, `src/ms2131s/uvc_vs_probe.c:L220-L259`):
    - Non-S: `0x02->60`, `0x03->50`, `0x05->30`, `0x06->25`, `0x07->20`,
      `0x0A->15`, `0x0F->10`, `0x13->8`, `0x1E->5`, default 30.
    - S-series: adds `0x00->240`, `0x01->144` (if byte 1 `== 0x0F`, i.e.
      `69444 = 0x010F44`) else 120, `0x19->5` (6 fps bucket), `0x32->3`,
      default 60.
  - `dwMaxVideoFrameSize` (`[18..21]`, LE32):
    - Non-S: `width * height * 2` (both MJPEG and YUY2).
    - S-series: `width * height * 2` (MJPEG, YUY2), `width * height * 3 / 2`
      (NV12), `width * height * 3` (RGB24) (`src/ms2131s/uvc_vs_probe.c:L106-L122`).
  - `dwMaxPayloadTransferSize` (`[22..25]`, LE32):
    - Default template `0x00003C00` (15 KiB, `iso_mult = 15`) on non-S vs
      `0x00004000` (16 KiB, `iso_mult = 16`) on S.
    - For bulk (`stream_gate == 0`), low 16 bits are updated to
      `(iso_packets * iso_mult * 4) << 8` (`= iso_packets * iso_mult` KiB).
- **Commit handoff (`DATA 0x30..0x38`)**:
  `uvc_vs_probe_set()` compares incoming `format`, `frame`, and `stream_fps`
  against `cur_format` (`DATA 0x30`), `cur_frame` (`DATA 0x31`), and
  `stream_fps` (`DATA 0x32`). On any change during `VS_COMMIT_CONTROL`, it
  updates them and sets `vs_dirty = 1` (`DATA 0x36`).
- **`stream_state_sync()` (`usb_app.c`)**:
  Main loop consumes `vs_dirty` and reconfigures the scaler/OTG/MJPEG pipeline
  (`src/ms2131/usb_app.c:L132-L214`, `src/ms2131s/usb_app.c:L268-L343`,
  `src/ms2130s/usb_app.c:L69-L128`):
  - **Busy-wait timeout difference** (`PROVEN`, `MEASURED`): When switching modes
    on bulk EP `0x83`, `b31s` spins on `while (stream_live == 0)` with no
    timeout (`src/ms2131s/usb_app.c:L304-L306`), whereas `z6` and `b30s` bound
    the wait to 20 iterations of `spin2(100)` (`src/ms2131s/usb_app.c:L297-L302`,
    `src/ms2130s/usb_app.c:L93-L97`). `MEASURED` on live MS2131S (`b31s`): an
    earlier `VS_COMMIT` without bulk URB consumption pinned `main()` at `PC=C:390E`
    (`alt_video = 1`, `vs_dirty = 1`, `stream_live = 0`), starving `edid_task()`
    and holding RX HPD low (`0xE000 = 0x00`) until V4L2 frames raised
    `stream_live = 1`.
- **`CLEAR_FEATURE(ENDPOINT_HALT)` video restart**:
  On bulk `EP_VIDEO_IN` while `stream_live == 1`, `usb_clear_feature()` stops
  the active transfer, writes `ISO_PKT_SIZE16 = 0x80` (S also calls
  `video_path_stop()`), issues `CLEARSTALL`, restarts `uvc_stream_start()`, and
  sets `vs_halt_clear_again = 1` (`PROVEN`,
  `src/ms2131/usb_ep0_control.c:L360-L385`,
  `src/ms2131s/usb_ep0_control.c:L723-L799`).

### 2.3 VideoControl Processing Unit (`VC_ENTITY_PU = 2`)

Descriptor advertises `bmControls = 0x000F` (`PROVEN`,
`src/ms2131/uvc_uac_requests.c:L90-L401`,
`src/ms2131s/uvc_uac_requests.c:L86-L441`,
`src/ms2131s/uvc_controls.c:L1-L45`):

| Control | Selector | `GET_MIN` / `MAX` / `RES` / `DEF` | `SET_CUR` Accepted Range | `pu_dirty` Bit (`DATA 0x35`) | Status |
|---|---|---|---|---|---|
| Brightness | `0x02` | 0 / 100 / 1 / 50 | Signed 16-bit -128..127 | `0x01` | PROVEN |
| Contrast | `0x03` | 0 / 100 / 1 / 50 | Unsigned 0..255 (`hi == 0`) | `0x02` | PROVEN |
| Hue | `0x06` | 0 / 100 / 1 / 50 | Signed 16-bit -128..127 | `0x04` | PROVEN |
| Saturation | `0x07` | 0 / 100 / 1 / 50 | Unsigned 0..255 (`hi == 0`) | `0x08` | PROVEN |

Additional VC behaviors (`PROVEN`):
- `GET_INFO` returns `0x07` (`GET | SET | DISABLED_AUTO`) for all 4 PU controls
  and `0x00` for `VC_VIDEO_POWER_MODE` / `VC_REQUEST_ERROR_CODE`.
- `GET_LEN` sends `setup.wLength` zero bytes (`ep0_payload[0..3] = 0`).
- `pu_dirty` bits are applied inside `int1_isr` to VEHC BCSH registers
  (`0xF6C0..0xF6C3` non-S / `0xFC90..0xFC93` S; see [video-pipeline.md](video-pipeline.md)).
- **Swapped UVC error codes (`PROVEN` firmware bug)**: `uvc_pu_set_cur()` stores
  `pu_error = 5` (`UVC_ERR_INVALID_UNIT`) for an unknown control selector and
  `pu_error = 6` (`UVC_ERR_INVALID_CONTROL`) for an unknown entity ID
  (`src/ms2131/uvc_uac_requests.c:L139-L144`,
  `src/ms2131s/uvc_uac_requests.c:L135-L140`). `GET_CUR` on
  `VC_REQUEST_ERROR_CODE_CONTROL` (`0x02`) returns `pu_error`. `open-ms213x`
  restores spec numbering (5 = invalid unit, 6 = invalid
  control).

### 2.4 Optional Open-Firmware UVC Extension Unit (`MS_ENABLE_UVC_XU`)

Stock vendor firmware (`src/`) exposes only IT (1) -> PU (2) -> OT (3) with no
Extension Unit. `open-ms213x` optionally inserts a 26-byte
UVC 1.0 `VC_EXTENSION_UNIT` (`#if MS_ENABLE_UVC_XU`, setting
`MS_CAP_UVC_XU = 0x08` in `"MSCF"` `cap_flags`):

- **VC topology and descriptor sizing**: `bUnitID = 4`, `guidExtensionCode` =
  `"MS213XCFGXU00001"` (ASCII), `bNumControls = 6`, `baSourceID(1) = 2` (PU),
  `bControlSize = 1`, `bmControls = 0x3F`, and OT (`bUnitID = 3`) switches
  `bSourceID` from 2 to 4 (`VC_HEADER` `wTotalLength` grows 51 -> 77 B).
  Config descriptor sizes stay inside `DMA_EP0_IN_BUF`:
  - **V2 (`0xFD00`, 768 B)**: SS 690 -> 716 B, HS 652 -> 678 B (zero wraparound).
  - **V3 (`0xF000`, 2,048 B)**: SS 1,240 -> 1,266 B, HS 1,150 -> 1,176 B (zero wraparound).
- **Controls (`CS 1..6`, 1-byte unsigned volatile RAM knobs)**: Map 1:1 to
  `"MSCF"` / HID `0xA0` policy keys: `CS 1` `nosig_mode` (0..1), `CS 2`
  `raw_bypass_mode` (0..3), `CS 3` `sharpness` (0..1), `CS 4` `mjpeg_q_default`
  (0..4), `CS 5` `spdif_out_mode` (0..1 when `MS_SPDIF_CAPABLE`, else max 0),
  `CS 6` `edid_mode` (0..1). Supports `GET_CUR/MIN/MAX/RES/DEF/LEN/INFO`
  (`GET_LEN = 1`, `GET_INFO = 0x03`) and `SET_CUR` (`wLength == 1`; stalls with
  `UVC_ERR_INVALID_REQUEST` in `P2.1 == 0` recovery mode,
  `UVC_ERR_OUT_OF_RANGE` on bad length/value, and `UVC_ERR_INVALID_CONTROL` on
  `CS 0` / `>= 7`).

---

## 3. UAC 1.0 AudioControl and AudioStreaming

### 3.1 Capture IN (`if_as_in = 3`, EP `0x82`)

`EP_AUDIO_IN` (`0x82`) is isochronous with `bInterval = 4` (1 ms at HS/SS).
Alternate settings and synchronization mode vary by variant (`PROVEN`,
`src/ms2131/main.c:L260-L410`, `src/ms2131s/main.c:L220-L320`,
`src/ms2131s/main.c:L511-L566`, `src/ms2130s/main.c:L410-L433`):

| Variant | EP `0x82` `bmAttributes` | Alt 1 | Alt 2 | Alt 3 | AC IT / FU / OT | Status |
|---|---|---|---|---|---|---|
| `ms2131` | `0x0D` (**synchronous**) | 48 kHz / 16-bit / 2ch (192 B) | - | - | 2-ch IT / FU / OT | PROVEN |
| `lib2027` | `0x05` (**asynchronous**) | 48 kHz / 16-bit / 2ch (192 B) | - | - | 2-ch IT / FU / OT | PROVEN |
| `b31s` | `0x05` (**asynchronous**) | 96 kHz / 24-bit / 2ch (576 B) | 48 kHz / 16-bit / 2ch (192 B) | 48 kHz / 16-bit / 6ch (576 B) | IT 3 (6-ch), FU 11, OT 7 | PROVEN |
| `b30s` | `0x05` (**asynchronous**) | 96 kHz / 24-bit / 2ch (576 B) | 48 kHz / 16-bit / 2ch (192 B) | 48 kHz / 16-bit / 6ch (576 B) | IT 3 (6-ch), FU 11, OT 7 | PROVEN |
| `z6` | `0x05` (**asynchronous**) | 48 kHz / 16-bit / 2ch (192 B) | - | - | IT 3 (2-ch), FU 11, OT 7 | PROVEN |

On `b31s` and `b30s`, `usb_set_interface()` calls `dev_cfg_alt_set(&dev_config, alt, alt_out)`
to update `alt_bytes`, `in_rate`, `in_channels`, and `in_bits`, then configures
ASRC/audio formatting via `audio_in_rate_set()` and `audio_in_format_set()`
(`src/ms2131s/usb_ep0_control.c:L818-L869`). On `z6`, `dev_cfg_alt_set()` maps
alt 1, 2, and 3 identically to 48 kHz / 16-bit / 2ch / 192 B.

### 3.2 Playback OUT (`if_as_out`, EP `0x02`)

S-series adds `alt_out` (`DATA 0x38`) and OUT audio parameters in `dev_config`:
- In all shipped S descriptors (`b31s`, `b30s`, `z6`), `dev_config.if_as_out`
  is `0xFF` (`b31s`/`z6`) or 0 (`b30s`, unwritten), so no AudioStreaming OUT
  interface is exposed in stock configuration descriptors (`PROVEN`).
- `b31s`/`z6` still link the `if_as_out` branch in `usb_set_interface()` calling
  `audio_out_apply()` (`src/ms2131s/usb_ep0_control.c:L853-L869`), whereas
  `b30s` omits `audio_out_apply()` (`src/ms2130s/usb_ep0_control.c:L805-L848`).
- **Quirk (`PROVEN`)**: `usb_get_interface()` on S returns `alt_aud` (not
  `alt_out`) even when queried for `dev_config.if_as_out`
  (`src/ms2131s/usb_ep0_control.c:L991-L995`).

### 3.3 AudioControl Feature Unit and `if_ac2` Collision

Two Feature Unit request paths exist in firmware (`PROVEN`):

1. **Primary `if_ac` (2)** (`src/ms2131/uvc_uac_requests.c:L403-L478`,
   `src/ms2131s/uvc_uac_requests.c:L195-L307`, `L446-L455`):
   - `FU_MUTE` (1): `SET_CUR` calls `audio_mute_set()` / `audio_mute_clear()`
     (`AUD_CTRL` `0xF0B0` bit 2; on `z6`, writes `aud_mute_req` at `XDATA 0x1ED0`,
     reconciled against `AUD_CTRL` by `src/ms2131s/osd_logo.c:L190-L197`). `GET_CUR` returns
     `audio_mute_get()`.
   - `FU_VOLUME` (2): `GET_MIN = 0x0000`, `GET_MAX = 0x1FFF` (+31.996 dB),
     `GET_RES = 0x0001`, `GET_CUR = 0x0000` (fixed), `SET_CUR` drops payload.
   - **Quirk**: `uac_get_cur()` returns byte 1 for any unknown control selector
     instead of stalling (`src/ms2131s/uvc_uac_requests.c:L207-L209`).
2. **Secondary `if_ac2`** (`audio_fu_request()` / `ep0_finish()`,
   `src/ms2131/usb_ep0_control.c:L189-L349`,
   `src/ms2131s/usb_ep0_control.c:L561-L680`, `L935-L968`):
   - `class_get_cur()` returns hardcoded 0 for `FU_MUTE` on entity 2, 9, or 10
     (stalls other entities).
   - `ep0_finish()` (`SET_CUR`) writes `XBYTE[UAC_MUTE]` (`0xD09D`) only if
     entity ID `(wIndex >> 8)` is 2 or 9.
   - **Collision on `b31s` and `z6` (`PROVEN`)**: `dev_cfg_defaults()` sets
     `if_ac2 = 2` (`== if_ac`) on `b31s`/`z6` (`src/ms2131s/main.c:L472`),
     whereas `ms2131`, `lib2027`, and `b30s` set `if_ac2 = 0xFF`. Because
     `usb_setup()` tests `dev_config.if_ac2 == setup.wIndex.b.lo` before the
     UVC/UAC switch (`src/ms2131s/usb_ep0_control.c:L478-L479`), `GET_*`
     requests on interface 2 on `b31s`/`z6` are intercepted by
     `audio_fu_request()` (which rejects FU entity 11 from the S AC descriptor).
     On `SET_CUR`, `ep0_setup()` runs both `class_set_cur_route()` (mutating
     `AUD_CTRL` / `aud_mute_req`) and `ep0_finish()` (which ignores entity 11,
     leaving `UAC_MUTE 0xD09D` untouched) (`src/ms2131s/usb_ep0_control.c:L923-L928`).

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF0B0` | `0xF0B0` | `AUD_CTRL` | R/W | PROVEN | Bit 2 mutes capture audio (`audio_mute_set`/`clear`); on `z6` driven via `aud_mute_req` (`src/ms2131s/osd_logo.c:L191-L192`) |
| `0xD09D` | `0xD09D` | `UAC_MUTE` | W | INFERRED | Written only by `ep0_finish()` for `if_ac2` FU entity 2 or 9 (`UNVERIFIED`: silicon effect; `src/ms2131s/usb_ep0_control.c:L935-L947`) |

---

## 4. Five-Variant Matrix

| Feature | `ms2131` | `lib2027` | `b31s` | `b30s` | `z6` |
|---|---|---|---|---|---|
| Default PID (`345F`) | `0x2131` | `0x2131` | `0x2133` | `0x2132` | `0x2133` |
| `struct dev_cfg` size | 27 B | 28 B (`lib_18=1`) | 42 B | 42 B | 42 B |
| `config_desc` XDATA | `0x1341` (1545 B) | `0x1342` (1545 B) | `0x1350` (2048 B) | `0x1350` (2048 B) | `0x1350` (2048 B) |
| Flash serial (`0xFC40` non-S / `0x18040` S) | Yes (`0xFC40`, USB2 rev) | Yes (`0xFC40` + Str 8 step) | Never read (`0x18040`, `with_serial=0`; `20210623`/`20210621`) | Never read (`0x18040`, `with_serial=0`; `20210629`) | Never read (`0x18040`, `with_serial=0`; `20210623`/`20210621`) |
| UVC color matrix | SMPTE 170M (4) | BT.709 (1) | BT.709 (1) | BT.709 (1) | BT.709 (1) |
| UVC formats | MJPEG, YUY2 | MJPEG, YUY2 | MJPEG, YUY2, NV12, RGB24 | MJPEG, YUY2, NV12, RGB24 | MJPEG, YUY2, NV12, RGB24 |
| VS `iso_mult` | 15 (15 KiB) | 15 (15 KiB) | 16 (16 KiB) | 16 (16 KiB) | 16 (16 KiB) |
| `stream_state_sync` wait | Immediate | Immediate | Unbounded `while (!stream_live)` | Bounded 20 x `spin2(100)` | Bounded 20 x `spin2(100)` |
| EP `0x82` `bmAttributes` | `0x0D` (sync) | `0x05` (async) | `0x05` (async) | `0x05` (async) | `0x05` (async) |
| UAC IN alts | 1 (48k/16b/2ch) | 1 (48k/16b/2ch) | 3 (96k24, 48k16, 48k16 6ch) | 3 (96k24, 48k16, 48k16 6ch) | 1 (48k/16b/2ch) |
| `if_ac2` value | `0xFF` | `0xFF` | 2 (collides with `if_ac`) | `0xFF` | 2 (collides with `if_ac`) |
| `audio_out_apply` | Absent | Absent | Linked (`if_as_out=0xFF`) | Omitted | Linked (`if_as_out=0xFF`) |

---

## 5. Known Errata

- **Swapped UVC PU error codes (`PROVEN`)**: `uvc_pu_set_cur()` sets
  `pu_error = 5` (`INVALID_UNIT`) for invalid control and `6`
  (`INVALID_CONTROL`) for invalid entity (`src/ms2131s/uvc_uac_requests.c:L135-L140`).
- **Placeholder serials on S-series (`PROVEN`)**: S-series relocates
  `SERIAL_FLASH` from `0xFC40` to `0x18040` (`src/ms2131s/hdmi_input.c:L471`,
  `src/ms2130s/hdmi_input.c:L276`), but all S-series builds invoke
  `usb_desc_stage(150, 0)` (`with_serial = 0`) and never read flash `0x18040`;
  identical devices share compile-time date strings (`20210623`/`20210621`/`20210629`).
- **`b31s`/`z6` `if_ac2 == if_ac == 2` collision (`PROVEN`)**: Setting
  `if_ac2 = 2` causes `GET_CUR/MIN/MAX/RES` on AudioControl interface 2 to hit
  `audio_fu_request()` (which only recognizes entities 2/9/10, not the S AC
  descriptor's FU entity 11).
- **`b31s`/`z6` HS RGB24 omission (`PROVEN`)**: `frames_rgb24_hs[3]` is present
  in firmware CODE, but `cfg_desc_hs` omits Format 4 (RGB24); only `b30s`
  exposes RGB24 at High-Speed.
