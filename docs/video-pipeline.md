# Video Pipeline, Scaler, OTG, VEHC, and MJPEG Encoder

Hardware and register reference for the video capture pipeline from HDMI RX
input staging through scaling, SDRAM frame buffering, OTG raster timing, VEHC
color/picture processing, and MJPEG encoding. Related:
[hdmi-rx-tx.md](hdmi-rx-tx.md), [clocks-pll.md](clocks-pll.md),
[usb-dwc3.md](usb-dwc3.md), [uvc-uac.md](uvc-uac.md),
[s-series-diff.md](s-series-diff.md), [registers.md](registers.md).

## 1. Pipeline Overview (Non-S vs S-Series)

```text
Non-S (ms2131 / lib2027):
  HDMI RX -> Input Stage (F030..F03A) -> 1-Stage Scaler (F601..F663)
          -> SDRAM Window (F580..F5BF) -> OTG (F621..F651) + Timer1 FPS Servo
          -> VEHC CSC/BCSH (F6B0..F6EA) -> [YUY2] or [MJPEG (F800..F827)]
          -> USB Streamer (F100..F16F)

S-Series (b31s / b30s / z6):
  HDMI RX -> Input Stage (F130..F136) -> Stage-1 Decim (F604..F618)
          -> SDRAM Windows:
               F580 (+0x000): Scaler / NV12 Y-plane
               F860 (+0x2E0): Direct MJPEG (+ Frame Tick F141..F151)
               FE80 (+0x900): NV12 UV-plane
          -> Stage-2 Scaler (F622..F637) -> OTG (F638..F65D)
          -> VEHC CSC/BCSH (FC80..FCBA) -> [YUY2 / NV12 / RGB24]
                                        or [8-Slice MJPEG (FE00..FE67)]
          -> USB Streamer (F700..F76F)
```

## 2. Input Staging

### 2.1 Non-S Input Stage (`0xF030..0xF03A`, `0xF007`)

Configured by `input_colour_format_apply` and `in_format_enable` (`PROVEN`,
`src/ms2131/scaler_input_stage.c:L112-L188`):

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF007` | `0xF007` | `CAPTURE_CTL` | R/W | PROVEN | `[6:4]` pixel mux: `0x00` normal, `0x20` line x2, `0x70` UHD; `[1:0]` capture run/release |
| `0xF030` | - | `IN_FORMAT_A` | R/W | PROVEN | Bit 0: 2160-line or 4:2:0 path; bit 1: 4:2:2; bit 5: 4:2:0; bit 4 set by `in_format_enable` |
| `0xF031` | - | `IN_WIN_CTRL` | R/W | PROVEN | Bit 7 custom H-window enable; bit 0 set by `in_format_enable` |
| `0xF032` | - | `IN_HSYNC` | R/W | PROVEN | LE16 input `hsync` pixels (doubled on 4:2:0) |
| `0xF034` | - | `IN_HWIN_END` | R/W | PROVEN | LE16 `hstart + hactive` (exclusive) |
| `0xF036` | - | `IN_HWIN_START` | R/W | PROVEN | LE16 `hsync + hback` |
| `0xF038` | - | `IN_COLOUR_CTRL` | R/W | PROVEN | Bit 1 non-RGB input; bit 5 doubled 1920-pixel line (2160-line 4:2:0/UHD) |
| `0xF039` | - | `IN_FORMAT_B` | R/W | PROVEN | `0xA4 | code`: below 2160p `code = csc_code(Y)` (`0=RGB, 1=4:4:4, 2=4:2:2, 3=other`); on 2160p/4:2:0 `code = (Y != 0)` |
| `0xF03A` | - | `IN_PIXEL_REP` | R/W | PROVEN | `[7:4]` AVI pixel repetition `PR`; bits 3,1 set by `in_format_enable` |

On 2160-line or YCbCr 4:2:0 inputs, non-S enables a fixed 2:1 horizontal and
vertical pre-decimator: `pixclk >>= 2`, horizontal/vertical timing fields
`>>= 1`, and sync polarity forced to `+H/+V` (`src/ms2131/scaler_input_stage.c:L125-L165`).

### 2.2 S-Series Input Stage (`0xF130..0xF136`)

S replaces `0xF030..0xF03A` with a redesigned register layout at `0xF130..0xF136`
(NOT a straight address shift; `PROVEN`, `src/ms2131s/hdmi_input.c:L2565-L2587`,
`src/ms2131s/hdmi_input.c:L3792-L3797`, `src/ms2130s/hdmi_input.c:L2184-L2226`):

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| - | `0xF130` | - | R/W | MEASURED | `[1:0]` input color code: `0=RGB, 1=YCbCr 4:4:4, 2=YCbCr 4:2:2, 3=4:2:0 bypass` (`MEASURED` P2: `0x10` RGB, `0x11` idle, `0x13` 4K60 Y420); bit 4 set by `in_format_enable` |
| - | `0xF131` | - | R/W | MEASURED | Bit 5 YCbCr 4:2:0 input flag (doubles `hactive` only; no 2160p pre-decimator; `MEASURED` P2: `0x08 -> 0x28` on 4:2:0, never cleared back on RGB, `src/ms2131s/hdmi_input.c:L2583`); bit 3 set by `in_format_enable` |
| - | `0xF135` | - | R/W | MEASURED | Bit 3 set by `in_format_enable` (`MEASURED` P2: `0x08` across all idle/active modes) |
| - | `0xF136` | - | R/W | MEASURED | `[3:2]` output-path color flags: `0x00` on MJPEG/YUY2/NV12/stop, `0x08` on BGR3/RGB24 (`MEASURED` P2), `0x0C` on `b30s` RGB24+HDMI_RGB bypass |

Variant delta (`PROVEN`): `b30s` `frame_rate_apply` rewrites `0xF130[1:0]` after
`out_timing_apply`; when `cur_format == UVC_FMT_RGB24`, input is `HDMI_RGB`, and
`in_is_valid`, `b30s` enables a clean RGB bypass (`0xF136[3:2]=0x0C`,
`0xF130[1:0]=0x01`, disables all four VEHC luma/chroma stages in
`LUMA_PROC`/`CHROMA_PROC`, and clears `SHARPNESS[0]`/`0xFC85[1]`;
`src/ms2130s/hdmi_input.c:L2207-L2222`).

## 3. Scaler and SDRAM Window Blocks

### 3.1 Non-S 1-Stage Scaler and Single Window Block (`0xF600..0xF663`, `0xF580..0xF5AF`)

Programmed by `scaler_set_size`, `scaler_ratio_set`, `scaler_window_apply`, and
`hdmi_rx_front_init` (`PROVEN`, `src/ms2131/scaler_size.c:L1-L141`,
`src/ms2131/hdmi_rx_front.c:L68-L107`, `src/ms2131/hdmi_input.c:L968-L1025`):

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF600` | `0xF600` | - | R/W | MEASURED | Bit 0 scaler update strobe (reads 1 before first write, 0 after firmware sets it) |
| `0xF601` | - | - | R/W | PROVEN | `[5:2]` H decimation (`1/2/4/8/12 << 2`) |
| `0xF604` | `0xF610` | `SCALER_IN_W` | R/W | MEASURED | LE16 Stage-1 input width |
| `0xF606` | `0xF614` | `OUT_WIDTH` | R/W | MEASURED | LE16 Stage-1 output / window width |
| `0xF609` | - | - | R/W | PROVEN | V decimation (`0x03`, `0x00`, `0x24`, `0x44`) |
| `0xF60C` | `0xF612` | `SCALER_IN_H` | R/W | MEASURED | LE16 Stage-1 input height |
| `0xF60E` | `0xF616` | `OUT_HEIGHT` | R/W | MEASURED | LE16 Stage-1 output / window height |
| `0xF65B` | `0xF62E` | `HSCALE` | R/W | MEASURED | LE16 Q12 H scale ratio: `min(0x1000, 4096 * win_w / dst_w)` (`0x1000` = 1:1; dead on S) |
| `0xF65D` | `0xF630` | `VSCALE` | R/W | MEASURED | LE16 Q12 V scale ratio: `min(0x1000, 4096 * win_h / dst_h)` (dead on S) |
| `0xF660` | `0xF622` | `SCALE_WIN_W` | R/W | MEASURED | LE16 scaler window width (S: Stage-2 input width) |
| `0xF662` | `0xF626` | `SCALE_WIN_H` | R/W | MEASURED | LE16 scaler window height (S: Stage-2 input height) |

Non-S bandwidth throttle (`src/ms2131/hdmi_input.c:L970-L1010`): if
`win.width * win.height * fps > 1920 * 1080 * 120`, `win.width` is halved.
`lib2027` additionally halves `win.width` when `pixclk > 170 MHz` and caps
`2560 x >=1080` to 1280 (where `ms2131` only caps 2560x1440).

Non-S SDRAM window block `0xF580..0xF5AF` (`hdmi_rx_front_init`,
`src/ms2131/hdmi_rx_front.c:L68-L107`, `L213-L217`):

- Two LE16 line strides: `0xF597..F598` and `0xF599..F59A` (default 960 = 1920 / 2).
- Three 21-bit LE SDRAM buffer ranges:
  - Window 1: start `0xF591..F593 = 0x000000`, end `0xF584..F586 = 0x0FFFFF`.
  - Window 2: start `0xF594..F596 = 0x100000`, end `0xF587..F589 = 0x1FFFFF`.
  - Window 3 (interlaced): start `0xF5A5..F5A7 = 0x180000`, end `0xF5A8..F5AA = 0x1FFFFF`.
- Interlace bits: `rx_interlace_set(on)` drives `0xF582[6]` and `0xF5A4[2]`.
- Enables: `0xF581[5,0] = 1`, `0xF58B[7] = 1`, `0xF583 = 0x10`, `0xF58C = 0x25`.

### 3.2 S-Series 2-Stage Scaler (`0xF604..0xF637`, `0xF660..0xF665`)

Programmed in `src/ms2131s/hdmi_input.c:L1165-L1238`, `L1857-L2025`,
`L3621-L3728` (`PROVEN`, silicon checks in `docs/notes/s-series-map.md`):

| S Addr | Name | Access | Status | Description |
|---|---|---|---|---|
| `0xF604` | - | R/W | MEASURED | `[5:2]` Stage-1 H decimation (`0x04, 0x08, 0x10, 0x20, 0x30`; reset `0x43`; `MEASURED` P2: `0x47` H-bypass vs `0x4B` H-downscale) |
| `0xF605` | - | R/W | MEASURED | `[7:4]` Stage-1 V decimation low nibble (`MEASURED` P2: `0x33` V-bypass vs `0x03` V-downscale) |
| `0xF606` | - | R/W | PROVEN | `[7:2]` Stage-1 V decimation high nibble `<< 2` |
| `0xF610` | `SCALER_IN_W` | R/W | MEASURED | LE16 Stage-1 input width |
| `0xF612` | `SCALER_IN_H` | R/W | MEASURED | LE16 Stage-1 input height |
| `0xF614` | `OUT_WIDTH` | R/W | MEASURED | LE16 Stage-1 window width (mirrored to `0xF11C..F11D`) |
| `0xF616` | `OUT_HEIGHT` | R/W | MEASURED | LE16 Stage-1 window height |
| `0xF618` | - | R/W | MEASURED | `[2:0]` capture mode: 3 NV12 (+ `0xF06F[0]=1`), 1 YUY2/MJPEG scaler (+ `0xF11B[0]=1`), 0 RGB24/direct MJPEG (+ `0xF11B[0]=0`) |
| `0xF620` | - | R/W | PROVEN | Bit 0 self-clearing Stage-2/OTG commit strobe (polled up to 50 iterations) |
| `0xF622` | `SCALE_WIN_W` | R/W | MEASURED | LE16 Stage-2 input width |
| `0xF624` | - | R/W | MEASURED | LE16 Stage-2 output width (`0x0280` 640p, `0x0A00` 2560p on live MS2130S; 1280 in dual-pixel 1440p NV12 on MS2131S) |
| `0xF626` | `SCALE_WIN_H` | R/W | MEASURED | LE16 Stage-2 input height |
| `0xF628` | - | R/W | MEASURED | LE16 Stage-2 output height (`0x01E0` 480p, `0x0438` 1080p, `0x05A0` 1440p) |
| `0xF62E` | `HSCALE` | R/W | MEASURED | LE16 Q12 ratio `4096000 / r1000`; dead when `0xF632[7]=1` (`MEASURED` P2: stays `0x1000` in all direct-size runs) |
| `0xF630` | `VSCALE` | R/W | MEASURED | LE16 Q12 ratio; dead when `0xF633[7]=1` (`MEASURED` P2: stays `0x1000` in all direct-size runs) |
| `0xF632` | - | R/W | MEASURED | Bit 7 = 1 direct-size mode (`s2_defaults`); bit 1 = 1 H scale bypass (`MEASURED` P2: `0x82` 1:1 vs `0x80` upscale) |
| `0xF633` | - | R/W | MEASURED | Bit 7 = 1 direct-size mode (`s2_defaults`); bit 1 = 1 V scale bypass (`MEASURED` P2: `0x82` 1:1 vs `0x80` upscale) |
| `0xF636` | - | R/W | MEASURED | Output format: `0x12` YUY2/MJPEG, `0x42` NV12 (bit 6), `0x0A` RGB24 |
| `0xF637` | - | R/W | MEASURED | Output format aux: `0x01` YUY2/MJPEG, `0x00` NV12, `0x04` RGB24 |
| `0xF660` | - | R/W | UNVERIFIED | Bit 0 set on direct-MJPEG `PATH_MODE & 0x40` path (`f660_bit0_apply`) |
| `0xF664` | - | R/W | UNVERIFIED | LE16 delay/line count (16, 8, 7, 34, 39, 43, 50 by vertical size) |

`MEASURED` (P2 live MS2131S Stage-1 downscale vs Stage-2 upscale and format routing):

| Scenario (HDMI In -> UVC Out) | `F130..F136` | `F06C..F06F` | `F604/05` | Stage-1 (`F610..16`) | `F618` | Stage-2 (`F622..28`) | `F632/33` | `F636/37` | OTG (`F638..3F`) |
|---|---|---|---|---|---|---|---|---|---|
| 4K60 Y420 -> YUYV 1080p60 (idle) | `13 28 00 00 00 08 00` | `04 20 00 00` | `47/03` | 1920x2160->1920x1080 | `0x01` | 1920x1080->1920x1080 | `82/82` | `12/01` | 2200x1125 (44,5) |
| 1080p60 RGB -> YUYV/MJPG 1080p60 | `10 28 00 00 00 08 00` | `06 20 00 00` | `47/33` | 1920x1080->1920x1080 | `0x01` | 1920x1080->1920x1080 | `82/82` | `12/01` | 2200x1125 (44,5) |
| 1080p60 RGB -> NV12 1080p60 | `10 28 00 00 00 08 00` | `06 20 00 01` | `47/33` | 1920x1080->1920x1080 | `0x03` | 1920x1080->1920x1080 | `82/82` | `42/00` | 2200x1665 (44,5) |
| 1080p60 RGB -> BGR3 1080p60 | `10 28 00 00 00 08 08` | `07 00 02 00` | `47/33` | 1920x1080->1920x1080 | `0x00` | 1920x1080->1920x1080 | `82/82` | `0A/04` | 2200x1125 (44,5) |
| 1080p60 RGB -> YUYV/MJPG 720p60 | `10 28 00 00 00 08 00` | `06 20 00 00` | `4B/03` | 1920x1080->1280x720 | `0x01` | 1280x720->1280x720 | `82/82` | `12/01` | 1650x750 (40,5) |
| 1080p60 RGB -> NV12 720p60 | `10 28 00 00 00 08 00` | `06 20 00 01` | `4B/03` | 1920x1080->1280x720 | `0x03` | 1280x720->1280x720 | `82/82` | `42/00` | 1650x1110 (40,5) |
| 1080p60 RGB -> BGR3 720p60 | `10 28 00 00 00 08 08` | `06 00 02 00` | `4B/03` | 1920x1080->1280x720 | `0x00` | 1280x720->1280x720 | `82/82` | `0A/04` | 1650x750 (40,5) |
| 1080p60 RGB -> YUYV 1440p50 / MJPG 1440p60 | `10 28 00 00 00 08 00` | `06 20 00 00` | `47/33` | 1920x1080->1920x1080 | `0x01` | 1920x1080->2560x1440 | `80/80` | `12/01` | 3000x1500 (10,5) |
| 1080p60 RGB -> NV12 1440p60 (2 px/clk) | `10 28 00 00 00 08 00` | `02 20 00 01` | `4B/33` | 1920x1080->1280x1080 | `0x03` | 1280x1080->1280x1440 | `82/80` | `42/00` | 1500x2220 (10,5) |

- `MEASURED` (P2 split): Stage-1 (`0xF604/0xF605`, `0xF610..0xF616`) performs all
  pre-SDRAM downscaling (1920x2160 -> 1920x1080, 1920x1080 -> 1280x720, and
  1920x1080 -> 1280x1080 for dual-pixel 1440p NV12); Stage-2 (`0xF622..0xF633`)
  performs post-SDRAM upscaling (1920x1080 -> 2560x1440, 1280x1080 ->
  1280x1440), clearing `0xF632`/`0xF633` bypass bit 1 (`0x82 -> 0x80`).
- `MEASURED` (P2 routing): BGR3 sets `0xF136[3:2] = 0x08`, `0xF06D = 0x00`,
  `0xF06E = 0x02`, `0xF618 = 0x00`, `0xF636/0xF637 = 0x0A/0x04`. NV12 sets
  `0xF06F = 0x01`, `0xF618 = 0x03`, `0xF636/0xF637 = 0x42/0x00`, scaling
  `OTG_VTOTAL` by ~1.5x (1125 -> 1665, 750 -> 1110, 1500 -> 2220); high-BW
  2560x1440 NV12 drops `0xF06C` from `0x06` to `0x02` for 2-pixel/clock halved
  horizontal raster (1280x1440, OTG 1500x2220). Relocated V3 `ISO_CTL`
  (`0xF720`) reads `0x80` idle vs `0x89` while streaming.

### 3.3 S-Series 3-Block SDRAM Window DMA and `PATH_MODE` (`X:0x1F00`)

S instantiates three identical SDRAM window blocks at `0xF580 + v_1e90`, where
`v_1e90` selects `0x0000` (`0xF580`), `0x02E0` (`0xF860`), or `0x0900`
(`0xFE80`) (`PROVEN`, `src/ms2131s/hdmi_input.c:L2598-L2775`,
`src/ms2131s/hdmi_input.c:L3625-L3734`, `docs/notes/s-series-map.md`). On every
path, firmware clears `+0x01` and `+0x0B` on the two idle instances.

`video_path_select` writes `PATH_MODE` (`XBYTE[0x1F00]`):

| `PATH_MODE` (`X:1F00`) | Active Window Block(s) | SDRAM Buffer Layout & Behavior |
|---|---|---|
| `0x01` | `0xF580` | Slow / no-input double buffer: `0x000000..0x0FFFFF`, `0x100000..0x1FFFFF` (2 x 1M-word, `0x100000` spans) |
| `0x02` | `0xF580` | Scaler single buffer: dynamic end via `win_buf_end_set(w, h*2)` or `(w, h*3)` for RGB24 |
| `0x10` | `0xF580` + `0xFE80` | NV12 dual-plane: Y on `0xF580` (`0x000000..0x09FFFF`, `0x100000..0x19FFFF`); UV on `0xFE80` (`0x0A0000..0x0FFFFF`, `0x1A0000..0x1FFFFF`) |
| `0x04` (`+0x20`/`0x40`) | `0xF860` | Direct MJPEG 2 x 1M-word (`0x100000` spans) + `0xF14F = 0x00` + frame tick block `0xF141..0xF151` |
| `0x08` (`+0x20`/`0x40`) | `0xF860` | Direct MJPEG 1 x 2M-word ring (`0x000000..0x1FFFFF`, `0x200000` span) + `0xF14F = 0x03` + frame tick block |
| `0x20` (alone) | None (all 3 disabled) | 1:1 bypass (e.g. equal size/rate RGB24); sets `0xF06C[0] = 1` |

Direct-MJPEG frame tick block (`0xF141..0xF151`, `PROVEN`,
`src/ms2131s/hdmi_input.c:L2662-L2753`):

- `frame_ticks = (1000000 / fps) * v_1e93`
- `margin = (v_1e93 > 80) ? 62500 : 31250`
- `active_ticks = frame_ticks - margin`
- Programs `0xF141..0xF14C` (tick limits; idle S dumps read 0) and
  `0xF151 = 0x10` (idle S dumps read `0xF14D..F151 = 80 04 00 40 FF`; `UNVERIFIED`:
  exact roles of `0xF145` and `0xF150`).

Variant delta: `b30s` routes MJPEG 1080p60 and 720p60 down direct paths
(`0xF860`), whereas `b31s` and `z6` route them through the scaler (`0xF580`)
(`docs/notes/s-series-map.md`).

## 4. OTG Timing Generator, Mode Tables, and Timer 1 FPS Servo

### 4.1 OTG Registers (Non-S `0xF621..0xF651` vs S `0xF638..0xF65D`)

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF621` | - | `OTG_CTRL` | R/W | PROVEN | Bit 0 interlace; `[6:5]` inverted sync polarity (dropped on S) |
| `0xF622` | `0xF638` | `OTG_HTOTAL` | R/W | MEASURED | LE16 output `htotal` |
| `0xF624` | `0xF63A` | `OTG_VTOTAL` | R/W | MEASURED | LE16 output `vtotal` (S NV12: `vtotal + vactive / 2`) |
| `0xF626` | `0xF63C` | `OTG_HSYNC` | R/W | MEASURED | LE16 output `hsyncwidth` |
| `0xF628` | `0xF63E` | `OTG_VSYNC` | R/W | MEASURED | LE16 output `vsyncwidth` |
| `0xF62E..0xF639` | - | `OTG_WIN1` | R/W | MEASURED | 6 x LE16 edges (`hstart, hend, vstart, vend, v2start, v2end`) |
| `0xF63A..0xF645` | - | `OTG_WIN2` | R/W | MEASURED | Second identical copy of `OTG_WIN1` |
| `0xF646..0xF651` | - | `OTG_WIN3` | R/W | MEASURED | Third identical copy of `OTG_WIN1` |
| - | `0xF640..0xF647` | - | R/W | MEASURED | S OTG window 2: 4 x LE16 (`hstart, hend, vstart, vend`) |
| - | `0xF648..0xF64F` | - | R/W | MEASURED | S OTG window 1: 4 x LE16 (`hstart, hend, vstart, vend`) |
| - | `0xF65A..0xF65B` | - | W | INFERRED | S LE16 repeat of `otg.vend` (`src/ms2131s/ram_1e8c.c:L115-L116`) |
| - | `0xF65C..0xF65D` | - | W | INFERRED | S LE16 `otg.vtotal - otg.vend` vertical blank tail (`src/ms2131s/ram_1e8c.c:L117-L118`) |
| `0xF6A2` | - | `OUT_HTOTAL` | R | MEASURED | Read-only mirror of `OTG_HTOTAL` (non-S only) |
| `0xF6A4` | - | `OUT_VTOTAL` | R | MEASURED | Read-only mirror of `OTG_VTOTAL` (non-S only) |

S-series NV12 raster geometry (`MEASURED` on live MS2130S 2560x1080@60,
`src/ms2131s/ram_1e8c.c:L75-L95`, `docs/notes/s-series-map.md`): when
`PATH_MODE` (`XBYTE[0x1F00]`) bit 4 (`0x10`) is set, NV12 chroma is carried as
extra lines appended to the raster:

```text
otg.vtotal = t->vtotal + (t->vactive >> 1)        (e.g. 1100 + 540 = 1640)
otg.vend   = otg.vstart + ((t->vactive * 3) >> 1) + 7  (e.g. 10 + 1620 + 7 = 1637)
```

S `out_timing_apply` drops `OTG_CTRL` and the interlaced field-2 `else` arm.

### 4.2 Mode Tables (`struct video_mode`)

- **Non-S (`ms2131`, `lib2027`)**: 14-entry XDATA `mode_table` at `X:0x194A`
  (`ms2131`) or `X:0x1A76` (`lib2027`) (`src/ms2131/video_mode_table.c:L1-L72`).
- **`b31s`, `z6`**: 15-entry CODE `mode_table` (`src/ms2131s/video_mode_table.c:L1-L92`),
  adding 4096x2160 and retiming 4K/1440p; `z6` raises 1440p `voffset` from 10
  to 20.
- **`b30s`**: 16-entry CODE `mode_table` (`src/ms2130s/video_mode_table.c:L1-L76`),
  adding 2560x1080 (`htotal=3000, vtotal=1100`) and keeping 1440p `voffset=20`.

### 4.3 Timer 1 `fps_lock_irq` Servo

- **Non-S (`src/ms2131/fps_servo_timer1.c:L1-L168`)**: 378-byte ISR on Timer 1
  (1-second period). Active only on 60 fps YUY2 modes with `vo_hactive >= 1600`:
  counts `INT1` frame ticks per second and steps `OTG_HTOTAL` (`0xF622`) down
  by 50 within `[vo_htotal - 100, vo_htotal - 50]` to trim frame rate.
  **Bug (`PROVEN`)**: `htotal_up_votes = 0` executes unconditionally outside
  its `if` block, making the upward `htotal` step dead code. A lag detector
  sets `0xF58E[5,1]` and `0xF582[7]`.
- **S (`src/ms2131s/housekeeping_and_timer0.c:L256-L262`)**: 26-byte stub; only
  clears `TF1` and resets `int1_tick_count = 0`.

## 5. VEHC CSC and UVC Picture Controls

Relocated by `+0x5D0` on S (`0xF6B0..0xF6EA -> 0xFC80..0xFCBA`) (`PROVEN`,
`src/ms2131/video_out_timing.c:L1-L280`, `src/ms2131/picture_defaults.c:L45-L57`,
`src/ms2131/gcp_avmute_sharpness.c:L25-L28`,
`src/ms2131s/video_out_timing.c:L1-L134`,
`src/ms2131s/video_out_timing_api.c:L1-L86`,
`src/ms2131s/new_b1ab12.c:L246-L257`):

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF6B0` | `0xFC80` | `SHARPNESS` | R/W | MEASURED | Bit 0 sharpness enable (`sharpness_set`; `MEASURED` P3: `0x01` on YUYV/NV12/BGR3, `0x00` on MJPG) |
| `0xF6B4` | `0xFC84` | - | R/W | MEASURED | Written `0x7A` by `scaler_picture_defaults` / `picture_proc_defaults` (`MEASURED` P5: invariant across formats; `UNVERIFIED`: bit role) |
| `0xF6B5` | `0xFC85` | - | R/W | UNVERIFIED | Bit 1 cleared by `scaler_picture_defaults` (non-S) and `fc85_bit1_apply(0)` (S) |
| `0xF6BE` | `0xFC8E` | `LUMA_PROC` | R/W | MEASURED | Bits 0 and 4: 0 = enabled, 1 = bypassed (`0x11` disables both stages); S writes at every stream start |
| `0xF6BF` | `0xFC8F` | `CHROMA_PROC` | R/W | MEASURED | Bits 0 and 4: 0 = enabled, 1 = bypassed |
| `0xF6C0` | `0xFC90` | `BRIGHTNESS` | R/W | MEASURED | Signed 8-bit luma offset (`MEASURED` P3: 0 at UVC 50 on YUYV/NV12/BGR3, -11 `0xF5` on MJPG) |
| `0xF6C1` | `0xFC91` | `CONTRAST` | R/W | MEASURED | Unsigned 8-bit contrast gain (`MEASURED` P3: 128 `0x80` at UVC 50 on YUYV/NV12/BGR3, 148 `0x94` on MJPG) |
| `0xF6C2` | `0xFC92` | `SATURATION` | R/W | MEASURED | Unsigned 8-bit chroma saturation gain (`MEASURED` P3: 128 `0x80` at UVC 50 on YUYV/NV12/BGR3, 180 `0xB4` on MJPG) |
| `0xF6C3` | `0xFC93` | `HUE` | R/W | MEASURED | Signed 8-bit hue phase (`MEASURED` P3: 0 at UVC 50 on all 4 formats) |
| `0xF6E9` | `0xFCB9` | `VIDEO_MUTE` | R/W | MEASURED | Bit 0 video mute (1 = muted, 0 = unmuted; paired with audio mute) |
| `0xF6EA` | `0xFCBA` | - | R/W | UNVERIFIED | `[4:0]` video status field (`video_status_set`) |

`MEASURED` (P5 VEHC block on live MS2131S):
- `0xFC84/0xFC86/0xFC88 = 7A / 01 / 11` and `0xFCC3..0xFCC7 = 01 10 80 80 02`
  stay invariant across YUYV, NV12, BGR3, MJPG and all resolutions.
- `0xFCB9` (`VIDEO_MUTE`) reads `0x01` when unlocked/no-signal and `0x00` when locked.
- `0xFCBF..0xFCC2` tracks the active output raster (`LE16` width at
  `0xFCBF..0xFCC0`, `LE16` height at `0xFCC1..0xFCC2`): 1920x1080
  (`80 07 38 04`), 1280x720 (`00 05 D0 02`), 2560x1440 (`00 0A A0 05`), and
  on NV12 height wraps `(H * 3 / 2 + 7) & 0x7FF` (1920x1627 at 1080p,
  1280x1087 at 720p, and 1280x119 = `00 05 77 00` on dual-pixel 1440p).
- `UNVERIFIED`: remaining unmapped VEHC colour-matrix bytes inside
  `0xF6B4..0xF6FF` (non-S) / `0xFC84..0xFCCF` (S).

### 5.1 Piecewise-Linear UVC Processing Unit Transfer Curves

UVC PU controls (`n` in 0..100, default `PU_MID = 50`; `int1_isr` applies all
four whenever `pu_dirty != 0`) map through two linear segments meeting at
`n = 50` anchored on active working gains `(vo_brightness, vo_contrast, vo_saturation, vo_tint)` (`PROVEN`, `src/ms2131/video_out_timing.c:L236-L280`,
`src/ms2131s/video_out_timing.c:L59-L134`):

- **Brightness** (note S takes `signed char n`; non-S `unsigned char n`):
  - `n < 50`: `reg = vo_brightness - ((50 - n) * (128 + vo_brightness) + 25) / 50`
  - `n >= 50`: `reg = vo_brightness + ((n - 50) * (127 - vo_brightness) + 25) / 50`
- **Contrast**:
  - `n < 50`: `reg = (n * vo_contrast * 2 + 50) / 100`
  - `n >= 50`: `reg = vo_contrast + ((n - 50) * (255 - vo_contrast) + 25) / 50`
- **Saturation**: same two-segment form as Contrast anchored on `vo_saturation`.
- **Hue**: symmetric signed curve anchored on `vo_tint` across `[-128, +127]`.

Calibration gain tables (`PROVEN`, `MEASURED` P3 on live MS2131S):

| Format Set | Brightness | Contrast | Saturation | Hue | Present In |
|---|---|---|---|---|---|
| Working `vo_*` | active | active | active | active | All 5 builds |
| YUV (YUY2) | 0 (`0x00`) | 128 (`0x80`) | 128 (`0x80`) | 0 (`0x00`) | All 5 builds |
| MJPEG | -11 (`0xF5`) | 148 (`0x94`) | 180 (`0xB4`) | 0 (`0x00`) | All 5 builds |
| NV12 | 0 (`0x00`) | 128 (`0x80`) | 128 (`0x80`) | 0 (`0x00`) | `b31s`, `b30s`, `z6` |
| RGB24 | 0 (`0x00`) | 128 (`0x80`) | 128 (`0x80`) | 0 (`0x00`) | `b31s`, `b30s`, `z6` |

Non-S has 2 format gain sets + working `vo_*`; S has 4 format gain sets +
working `vo_*` (5 sets total, `src/ms2131s/video_out_timing.c:L38-L57`).

`MEASURED` (P3 live MS2131S PU sweep at 1920x1080@60):
- YUYV, NV12, and BGR3 produce identical VEHC readbacks (`0xFC80 = 0x01`
  sharpness ON, `0xFC8E = 0x00`, `0xFC8F = 0x00`): UVC 0 / 25 / 49 / 50 / 51 /
  75 / 100 maps to `0xFC90` (`i8`: -128 / -64 / -3 / 0 / +3 / +64 / +127),
  `0xFC91` and `0xFC92` (`u8`: 0 / 64 / 125 / 128 / 131 / 192 / 255), and
  `0xFC93` (`i8`: -128..+127).
- Live MJPG sets `0xFC80 = 0x00` (sharpness OFF) and shifts the UVC 50
  midpoints to `0xFC90 = 0xF5` (-11), `0xFC91 = 0x94` (148),
  `0xFC92 = 0xB4` (180), `0xFC93 = 0x00` (0) while preserving endpoints
  `0 -> (0x80, 0x00, 0x00, 0x80)` and `100 -> (0x7F, 0xFF, 0xFF, 0x7F)`.
- PU writes made while no video stream is active stay queued in XDATA and flush
  to `0xFC90..0xFC93` inside `int1_isr` on the next active streaming frame
  (`src/ms2131s/housekeeping_and_timer0.c:L242-L248`).

## 6. MJPEG Encoder and Quantization Tables

Relocated by `+0x600` on S (`0xF800..0xF827 -> 0xFE00..0xFE27`) with seven
additional 8-byte slice descriptor banks at `0xFE30..0xFE67` (`PROVEN`,
`src/ms2131/mjpeg_encoder.c:L1-L148`, `src/ms2131s/mjpeg_encoder.c:L1-L366`,
`src/ms2130s/mjpeg_encoder.c:L1-L350`).

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF800..0xF803` | `0xFE00..0xFE03` | `MJPEG_HEAD` | R/W | MEASURED | 4 B: written `00 00 00 00` before geometry, `00 00 00 01` after (`MEASURED` P5: `00 00 00 01` live MJPG 1080p60; `UNVERIFIED`: bit roles) |
| `0xF804..0xF805` | `0xFE04..0xFE05` | `MJPEG_FRAME_HEIGHT` | R/W | MEASURED | **BE16** frame height in pixels (`MEASURED` P5: `04 38` = 1080) |
| `0xF806..0xF809` | `0xFE06..0xFE09` | `MJPEG_CFG_A` | R/W | MEASURED | 4 B: non-S `01 E2 00 00`; S `01 E6 00 00` across all 8 slice banks (`MEASURED` P5) |
| `0xF80A..0xF80B` | `0xFE0A..0xFE0B` | `MJPEG_FRAME_128PX_LAST` | R/W | MEASURED | **BE16**: non-S `W * H / 128 - 1`; S bank 0 slice MCU count `blk - 1` (`MEASURED` P5: `07 E8` at 1080p60) |
| `0xF80C..0xF80D` | `0xFE0C..0xFE0D` | `MJPEG_FRAME_WIDTH` | R/W | MEASURED | **BE16** frame width in pixels (`MEASURED` P5: `07 80` = 1920) |
| `0xF80E..0xF811` | `0xFE0E..0xFE11` | `MJPEG_CFG_B` | R/W | MEASURED | 4 B: non-S `00 01 00 00`; S `00 00 00 00` (`MEASURED` P5) |
| `0xF812..0xF815` | `0xFE12..0xFE15` | `MJPEG_BLK0` | R/W | MEASURED | 4 B: `21 10 00 00` (4:2:2 luma H=2, V=1; `MEASURED` P5); S dead arm `11 00 00 00` (4:4:4) |
| `0xF816..0xF819` | `0xFE16..0xFE19` | `MJPEG_BLK1` | R/W | MEASURED | 4 B: `11 07 00 00` (chroma Cb H=1, V=1; `MEASURED` P5) |
| `0xF81A..0xF81D` | `0xFE1A..0xFE1D` | `MJPEG_BLK2` | R/W | MEASURED | 4 B: `11 07 00 00` (chroma Cr H=1, V=1; `MEASURED` P5) |
| `0xF81E..0xF81F` | `0xFE1E..0xFE1F` | `MJPEG_CFG_C` | R/W | MEASURED | 2 B: `00 01` (`MEASURED` P5) |
| `0xF820` | `0xFE20` | `MJPEG_CTRL` | R/W | MEASURED | Sequence `0x02`, 8 NOPs, `0x00`, `0x01`; S `[7:6]` slice count (`00=8, 01=4, 10=2, 11=1`; `MEASURED` P5: `0x01` active vs `0x00` uncompressed) |
| `0xF821..0xF822` | `0xFE21..0xFE22` | `ENC_WIDTH` | R/W | MEASURED | **LE16** mirror of frame width (`MEASURED` P5: `80 07` = 1920 active vs `D0 02` = 720 reset) |
| `0xF823..0xF824` | `0xFE23..0xFE24` | `ENC_HEIGHT` | R/W | MEASURED | **LE16** mirror of frame height (`MEASURED` P5: `38 04` = 1080 active vs `F0 00` = 240 reset; live compressed byte count at `0xFE28..0xFE2A` LE24) |
| `0xF826` | `0xFE26` | `MJPEG_QTAB_INDEX` | W | PROVEN | Written 0 before streaming 128-byte quantization table row |
| `0xF827` | `0xFE27` | `MJPEG_QTAB_DATA` | W | PROVEN | Auto-incrementing 128-byte Q-table data port |
| - | `0xFE30..0xFE67` | - | R/W | MEASURED | S slice descriptor banks 1..7 (`MEASURED` P5: 7 x 8 B `04 38 01 E6 00 00 07 E8` at 1080p60) |

### 6.1 S-Series 8-Slice Partitioning, Live Compressed Size, and Clock-Gated Latch

S calls `mjpeg_slice_config(8, 0)` (8 vertical slices, `v_1ea6 = 0` = 4:2:2,
`mcu_w = 16`). It divides `W / mcu_w` across the 8 slices into `blk_base` and
`blk_plus1` using `rem = (W / mcu_w) % slices`, populates bank 0 (`0xFE04..0xFE0B`)
and banks 1..7 (`0xFE30..0xFE67`), and calls `lut128_load(cfg_lut_no)` inline
(`PROVEN`, `src/ms2131s/mjpeg_encoder.c:L75-L366`).

- `MEASURED` (P5 live MS2131S MJPG 1920x1080@60):
  - Active uncompressed streams (YUYV/NV12/BGR3, clocks ungated
    `0xF004=0x6F`, `0xF00B=0xFF`, `0xF00C=0x7B`) read `0xFE00..0xFE20 = 0x00`,
    reset `0xFE21..0xFE24 = D0 02 F0 00` (720x240), `0xFE28..0xFE2A = 00 00 00`,
    and `0xFE30..0xFE67 = 0x00`.
  - Live MJPG 1080p60 populates slice 0 (`0xFE04..0xFE0B`) and all 7 extra
    banks (`0xFE30..0xFE67`) identically with `04 38 01 E6 00 00 07 E8`,
    `0xFE00..0xFE03 = 00 00 00 01`, `0xFE0C..0xFE0D = 07 80` (1920),
    `0xFE12..0xFE13 = 21 10`, `0xFE20 = 0x01`, `0xFE21..0xFE24 = 80 07 38 04`
    (1920x1080), and live compressed JPEG frame byte count at **`0xFE28..0xFE2A`
    (LE24)** = `31 8D 00` (`0x008D31` = 36,145 B).
- `MEASURED` (P5 clock-gated stuck-latch hazard): When UVC streaming stops
  (`video_output_halt`: `0xF004=0x00`, `0xF00B=0x07`, `0xF00C=0x00`,
  `0xF01D=0xB6`), the V3 `0xFE00..0xFE6F` block is clock-gated and **every
  address in `0xFE00..0xFE6F` repeats the single last latched byte** (`0x00`
  after cold boot, `0x01` after stopping MJPG, `0xFF` after peeking `0xFE2F`
  during YUYV). Host readers must check video clock enables (`0xF004`/`0xF00B`/
  `0xF00C`) or reject uniform non-zero fill across `0xFE00..0xFE24` instead of
  decoding bogus 257x257 or 65535x65535 MJPEG frames.
- **Dead code** (`PROVEN`): Because every caller passes `mode = 0` (`v_1ea6 = 0`),
  the `v_1ea6 != 0` branch writing `MJPEG_BLK0 = 11 00 00 00` (4:4:4) is
  unreachable in `b31s`, `b30s`, and `z6` (`docs/notes/s-series-map.md`).

### 6.2 Quantization Table Format (`b30s` Raster vs `ms2131`/`b31s`/`z6` Zigzag)

`lut128_load` streams 128 bytes to `MJPEG_QTAB_DATA` after writing 0 to
`MJPEG_QTAB_INDEX`. The 128-byte payload format differs fundamentally on `b30s`
(`PROVEN`):

- **`ms2131`, `lib2027`, `b31s`, `z6`** (`src/ms2131/lut_pad_spi_init.c:L1-L89`,
  `src/ms2131s/lut_pad_spi_init_b1.c:L10-L27`):
  - Layout: **zigzag order**, `{ 64 B ITU-T T.81 K.1 luma, 0x01 table-ID separator, 63 B K.2 chroma }` (128 B total; final chroma entry omitted).
  - 4 rows at IJG quality factors **Q = 75, 55, 35, 25**.
- **`b30s`** (`src/ms2130s/lut_pad_spi_init_b1.c:L11-L55`):
  - Layout: **raster (row-major) order**, `{ 64 B luma, 64 B chroma }` with **NO `0x01` separator byte** (128 B total).
  - Row 0: custom luma + standard K.2 chroma at **Q = 80**.
  - Rows 1..3: standard K.1 luma + K.2 chroma at **Q = 80, 65, 50**.

## 7. Variant Matrix

| Feature | `ms2131` | `lib2027` | `b31s` | `b30s` | `z6` |
|---|---|---|---|---|---|
| Input staging block | `0xF030..0xF03A` (2160p pre-decim) | `0xF030..0xF03A` (2160p pre-decim) | `0xF130..0xF136` | `0xF130..0xF136` (+ RGB24 bypass) | `0xF130..0xF136` |
| Scaler stages & mode | 1-stage Q12 (`0xF601..F663`) | 1-stage Q12 (+170 MHz / 2560 cap) | 2-stage direct-size (`0xF604..F637`) | 2-stage direct-size | 2-stage direct-size |
| SDRAM window blocks | 1 (`0xF580`) | 1 (`0xF580`) | 3 (`0xF580`, `0xF860`, `0xFE80`) | 3 (1080p60/720p60 MJPEG direct) | 3 (`0xF580`, `0xF860`, `0xFE80`) |
| OTG registers | `0xF621..0xF651`, mirrors `F6A2/F6A4` | `0xF621..0xF651`, mirrors `F6A2/F6A4` | `0xF638..0xF65D` (+ NV12 lines) | `0xF638..0xF65D` (+ NV12 lines) | `0xF638..0xF65D` (+ NV12 lines) |
| `mode_table` location & entries | XDATA `0x194A`, 14 | XDATA `0x1A76`, 14 | CODE, 15 (+4096x2160) | CODE, 16 (+2560x1080, 1440p voff=20) | CODE, 15 (1440p voff=20) |
| Timer 1 `fps_lock_irq` | 378 B servo (dead up-arm) | 378 B servo (dead up-arm) | 26 B stub | 26 B stub | 26 B stub |
| VEHC / BCSH block | `0xF6B0..0xF6EA` (2 fmt gain sets) | `0xF6B0..0xF6EA` (2 fmt gain sets) | `0xFC80..0xFCBA` (4 fmt + working) | `0xFC80..0xFCBA` (4 fmt + working) | `0xFC80..0xFCBA` (4 fmt + working) |
| MJPEG encoder base | `0xF800..0xF827` (1 bank) | `0xF800..0xF827` (1 bank) | `0xFE00..0xFE67` (8 slice banks) | `0xFE00..0xFE67` (8 slice banks) | `0xFE00..0xFE67` (8 slice banks) |
| MJPEG Q-table format | Zigzag `{64, 0x01, 63}`, Q 75/55/35/25 | Zigzag `{64, 0x01, 63}`, Q 75/55/35/25 | Zigzag `{64, 0x01, 63}`, Q 75/55/35/25 | **Raster 64+64 B** (no `0x01`), Q custom/80/65/50 | Zigzag `{64, 0x01, 63}`, Q 75/55/35/25 |

## 8. Do Not Hallucinate / Known Errata

- `CONTRADICTED`: `MJPEG_HEAD` (`0xF800` non-S / `0xFE00` S) is NOT a chip ID
  register; `CHIP_ID` is at `0xFF00..0xFF02`.
- `CONTRADICTED`: Prior notes claimed `LUMA_PROC` (`0xFC8E` on S) is written
  only once at boot. S writes `0xFC8E` at every stream start via
  `scaler_picture_defaults` (`src/ms2130s/hdmi_input.c:L1986`).
- `CONTRADICTED`: Do NOT assume `b30s` uses zigzag `{64, 0x01, 63}` Q-tables
  like `ms2131`, `b31s`, and `z6`. `b30s` uses row-major raster 64+64 B tables
  with no separator byte (`src/ms2130s/lut_pad_spi_init_b1.c:L11-L55`).
- `MEASURED` (P5 V3 clock-gated `0xFE00..0xFE6F` stuck-latch): When UVC
  streaming is stopped (`0xF004=0x00`, `0xF00B=0x07`, `0xF00C=0x00`), every
  address in `0xFE00..0xFE6F` echoes the single last latched byte (`0x00`,
  `0x01`, or `0xFF`); do not parse it as active MJPEG geometry.
- `PROVEN`: `MJPEG_BLK0 = 11 00 00 00` (4:4:4) at `0xFE12` in
  `src/ms2131s/mjpeg_encoder.c` is unreachable dead code in all S builds.
- `PROVEN`: Non-S `fps_lock_irq` (`src/ms2131/fps_servo_timer1.c:L1-L168`) can
  only step `OTG_HTOTAL` downward because `htotal_up_votes = 0` executes
  unconditionally outside its `if` branch.
- `UNVERIFIED`: Remaining unmapped VEHC colour-matrix bytes inside
  `0xF6B4..0xF6FF` (non-S) / `0xFC84..0xFCCF` (S) outside `0xFC84/86/88`,
  `0xFCBF..FCC2`, and `0xFCC3..C7`, plus S fields `0xF110[4]`, `0xF112`,
  `0xF119`, `0xF11B[0]`, `0xF145`, `0xF150`, `0xF65A`, `0xF65C`, `0xF660[0]`,
  `0xF664`, and window-block offsets `+17..+1A`, `+24`, `+35/+36`, `+3F`
  (`docs/notes/s-series-map.md`).
