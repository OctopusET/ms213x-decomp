# OSD No-Signal Splash Renderer and SDRAM Solid-Fill DMA Engine

Hardware and firmware reference for the S-series 32-bit SDRAM solid-fill DMA engine
(`0xF120..0xF12A`), SDRAM framebuffer geometry for no-signal splash rendering, the V3b
SPI-NOR OSD logo asset format (`0x1A000..0x1C7FF`), and the `z6` (`MS2131S_ZNXC006`)
no-signal splash state machine.

Evidence tags: `MEASURED`, `PROVEN`, `INFERRED`, `UNVERIFIED`, `CONTRADICTED`.

---

## 1. Variant Matrix and Overview

| Target / Image | `0xF120..0xF12A` Fill DMA Driver | Flash OSD Logo Payload | `aud_mute_req` (`X:1ED0`) | `spi_flash_cfg_init` |
|---|---|---|---|---|
| `z6` (`MS2131S_ZNXC006`) | Yes (`src/ms2131s/osd_fill_b1.c`) | 10 KiB slot 0 at `0x1A000` (116,736 B V3b) | Yes (`src/ms2131s/new_b1ab12.c:L51`) | Yes (`src/ms2131s/lut_pad_spi_init_b1.c:L102-L111`) |
| `b31s` (`src/ms2131s/`) | Omitted | None (98,356 B V3a) | No (direct `AUD_CTRL[2]`) | Omitted |
| `b30s` (`src/ms2130s/`) | Omitted | None (98,356 B V3a) | No (direct `AUD_CTRL[2]`) | Omitted |
| `ms2131` / `lib2027` | Omitted (`0xF120..0xF12E` is UVC ISO) | None (V2 flat) | No (direct `AUD_CTRL[2]`) | Omitted |
| Vendor `ZNXC008` (MS2130S) | Yes (unmatched binary) | 10 KiB slot 0 at `0x1A000` (116,736 B V3b) | Binary only | Binary only |
| Vendor `ZNXC004`/`ZNXC005` | Yes (unmatched binary) | 2 OSD slots from `0x1A000` (137,216 B V3b) | Binary only | Binary only |

In `z6`, when HDMI input is invalid (`!in_is_valid`) while USB streaming is active
(`stream_live == 1`), `osd_logo_task()` freezes live SDRAM capture writes, blanks video
output (`VIDEO_MUTE = 1`), clears the SDRAM framebuffer with the `0xF120..0xF12A` DMA engine,
streams a raw 260x77 4bpp grayscale bitmap from SPI-NOR `0x1A000` one row per main-loop
iteration through the 4 KiB paged SDRAM word window (`0xF057`/`0xF058` -> XDATA `0x8000..0x8FFF`),
and unmutes video on completion (`PROVEN`, `src/ms2131s/osd_logo.c:L161-L349`,
`src/ms2131s/osd_fill_b1.c:L43-L78`).

`open-ms213x` optionally implements this S-series V3b OSD path under
`MS_ENABLE_OSD=1` (setting `MS_CAP_OSD = 0x40` in `"MSCF"` `cap_flags`), driving the
`0xF120..0xF12A` solid-fill DMA and `0xF057`/`0xF058` paged SDRAM window for YUY2 and NV12 from
a 10,010-byte 260x77 4bpp slot-0 asset packed at `0x1A000` in the 116,736 B V3b container.

---

## 2. SDRAM Solid-Fill DMA Engine (`0xF120..0xF12A`)

On non-S silicon, `0xF120..0xF12E` is the UVC isochronous streamer (`ISO_CTL..ISO_PACKETS`).
On S-series silicon, that streamer relocated `+0x600` to `0xF720..0xF72E`, freeing `0xF120..0xF12A`
for the 32-bit SDRAM solid-fill DMA engine (`PROVEN`, `src/ms2131s/osd_fill_b1.c:L20-L78`).

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `-` | `0xF120` | `-` | R/W | PROVEN | `SDRAM_FILL_CTRL` (`src/ms2131s/osd_fill_b1.c:L20`): write `0x03` (bit 0 enable, bit 1 start/busy) to launch; poll bit 1 (`0x02`) until 0; write `0x00` on done (collides with non-S `ISO_CTL`) |
| `-` | `0xF121` | `-` | W | PROVEN | `SDRAM_FILL_CNT_0`: 24-bit LE fill length `[7:0]` in 32-bit SDRAM words (`src/ms2131s/osd_fill_b1.c:L59`) |
| `-` | `0xF122` | `-` | W | PROVEN | `SDRAM_FILL_CNT_1`: 24-bit LE fill length `[15:8]` (`src/ms2131s/osd_fill_b1.c:L60`) |
| `-` | `0xF123` | `-` | W | PROVEN | `SDRAM_FILL_CNT_2`: 24-bit LE fill length `[23:16]` (`src/ms2131s/osd_fill_b1.c:L61`) |
| `-` | `0xF124` | `-` | W | PROVEN | `SDRAM_FILL_ADDR_0`: 24-bit LE base address `[7:0]` in 32-bit SDRAM words (`src/ms2131s/osd_fill_b1.c:L64`) |
| `-` | `0xF125` | `-` | W | PROVEN | `SDRAM_FILL_ADDR_1`: 24-bit LE base address `[15:8]` (`src/ms2131s/osd_fill_b1.c:L65`) |
| `-` | `0xF126` | `-` | W | PROVEN | `SDRAM_FILL_ADDR_2`: 24-bit LE base address `[23:16]` (`src/ms2131s/osd_fill_b1.c:L66`) |
| `-` | `0xF127` | `-` | W | PROVEN | `SDRAM_FILL_DATA_0`: 32-bit fill pattern byte 0 (`fill_word[7:0]`, `src/ms2131s/osd_fill_b1.c:L53`) |
| `-` | `0xF128` | `-` | W | PROVEN | `SDRAM_FILL_DATA_1`: 32-bit fill pattern byte 1 (`fill_word[15:8]`, `src/ms2131s/osd_fill_b1.c:L54`) |
| `-` | `0xF129` | `-` | W | PROVEN | `SDRAM_FILL_DATA_2`: 32-bit fill pattern byte 2 (`fill_word[23:16]`, `src/ms2131s/osd_fill_b1.c:L55`) |
| `-` | `0xF12A` | `-` | W | PROVEN | `SDRAM_FILL_DATA_3`: 32-bit fill pattern byte 3 (`fill_word[31:24]`, `src/ms2131s/osd_fill_b1.c:L56`) |

### 2.1 Programming Sequence (`osd_sdram_fill`)

Exact driver sequence in `src/ms2131s/osd_fill_b1.c:L43-L78` (`PROVEN`):

1. Reject zero 24-bit word count: `if ((count & 0x00FFFFFFUL) == 0) return 1;`
2. Write `fill_word` little-endian into `0xF127..0xF12A`.
3. Write 24-bit `count` (in 32-bit words) little-endian into `0xF121..0xF123`.
4. Write 24-bit `base_addr` (in 32-bit words) little-endian into `0xF124..0xF126`.
5. Launch: `XBYTE[0xF120] = 0x03`.
6. Poll `XBYTE[0xF120] & 0x02` every `spin2(1)` up to 250 iterations (`timeout > 250` returns 2).
7. Disable: `XBYTE[0xF120] = 0x00`, return 0.

**Byte-order proof (`PROVEN`)**: `osd_logo_draw_step()` clears YUY2 with `fill_word = 0x80008000UL`,
which `osd_sdram_fill()` writes to `[0xF127..0xF12A]` as `[0x00, 0x80, 0x00, 0x80]` =
`[Y0=0, U=128, Y1=0, V=128]`. Conversely, C51 stores 32-bit `unsigned long` big-endian to XDATA,
so `osd_draw_yuy2()` packs `(y0 << 24) | 0x00800080UL | (y1 << 8)` into `osd_win_write32()` to
produce the same SDRAM byte order `[Y0, 0x80, Y1, 0x80]` (`src/ms2131s/osd_logo.c:L240`,
`src/ms2131s/osd_logo.c:L334-L343`).

---

## 3. SDRAM Framebuffer Geometry and Paged Window Blitting

All SDRAM word addresses are in units of 32-bit words (4 bytes/word; `PROVEN`,
`src/ms2131s/osd_logo.c:L36-L39`, `src/ms2131s/osd_logo.c:L232-L241`,
`src/ms2131s/osd_logo.c:L287-L348`).

### 3.1 No-Signal Framebuffer Surfaces

| Output Format (`cur_format`) | Plane | SDRAM Word Base | Fill Word Count | Byte Span | Fill Word (`osd_sdram_fill`) | SDRAM Bytes |
|---|---|---:|---:|---:|---:|---|
| NV12 (`cur_format == 3`) | Y plane | `0x000000` | `0x0A0000` | 2.5 MiB (`>= 1920*1080`) | `0x00000000` | `00 00 00 00` |
| NV12 (`cur_format == 3`) | UV plane | `0x0A0000` | `0x040000` | 1.0 MiB (`>= 1920*540`) | `0x80808080` | `80 80 80 80` |
| Non-NV12 (YUY2 / MJPEG / RGB24) | Packed YUY2 | `0x000000` | `0x100000` | 4.0 MiB (`>= 1920*1080*2`) | `0x80008000` | `00 80 00 80` |

Live video capture uses ping-pong surfaces at word bases `0x000000`/`0x100000` (Y or YUY2) and
`0x0A0000`/`0x1A0000` (NV12 UV; see [video-pipeline.md](video-pipeline.md)). During no-signal
logo display, `scaler_window_apply()` clamps `osd_area` to `<= 1920 x 1080`, disables live capture
writes (`0xF582[3] = 1`, `0xFE82[3] = 1`), and points readout at surface 0 (`src/ms2131s/osd_logo.c:L135-L136`).

### 3.2 Paged SDRAM Word Window (`0xF057`/`0xF058`)

CPU writes to SDRAM map a 4 KiB page (1,024 x 32-bit words) into XDATA `0x8000..0x8FFF`
(`PROVEN`, `src/ms2131s/osd_logo.c:L59-L64`, `src/ms2131s/osd_logo.c:L107-L124`,
`src/ms2131s/paged_word_window.c:L6-L57`):

- `0xF057` (`WIN_PAGE_LO`): `page[7:0] = (word_index / 1024) & 0xFF`.
- `0xF058` (`WIN_PAGE_HI`): bit 7 (`0x80`) enables the window; bits `[6:0]` carry `page[14:8]`.
  Writing `0x00` closes the window.
- XDATA offset inside window: `0x8000 + ((word_index & 0x3FF) * 4)`.
- **Access quirk**: `osd_win_write32()` (`src/ms2131s/osd_logo.c:L116-L124`) performs a single 32-bit
  XDATA store without touching `SFR 0x8E`. By contrast, HID `0xD5`/`0xD6` (`paged_word_window.c`
  via `vendor_cmd_channel.c`) brackets accesses with `SFR 0x8E |= 0x07` / `&= 0xF9`, and
  `winWordRead()` reads byte 0 twice (discarding the first read after opening a page,
  `src/ms2131s/paged_word_window.c:L27-L28`).

### 3.3 Pixel-to-SDRAM Addressing Formulas

With canvas width `W = osd_area.width` (`X:28E4..28E5`, default 1920, `src/ms2131s/osd_logo.c:L90`):

- **NV12 (`osd_draw_nv12`, 4 pixels per 32-bit Y word)** (`src/ms2131s/osd_logo.c:L287-L314`):
  - `y_addr = ((u32)W * y + x) / 4`
  - `uv_addr = (((u32)W * y) / 2 + x) / 4 + 0x0A0000UL`
  - Four 4bpp pixels pack big-endian `[Y0, Y1, Y2, Y3]` into `y_word`. If `y_word == 0`, the write
    is skipped (transparent background); otherwise writes `y_word` to `y_addr`, and when `(y & 1) == 0`
    writes `0x80808080UL` (neutral chroma) to `uv_addr`.
- **YUY2 (`osd_draw_yuy2`, 2 pixels per 32-bit word)** (`src/ms2131s/osd_logo.c:L330-L348`):
  - `word_addr = ((u32)W * y + x) / 2`
  - Each input byte `px_pair` holds 2 pixels. If `px_pair == 0`, the write is skipped; otherwise
    writes `(y0 << 24) | (0x80 << 16) | (y1 << 8) | 0x80` to `word_addr`.

---

## 4. V3b Flash OSD Logo Asset Format (`0x1A000..0x1C7FF`)

`tools/s8image` builds and roundtrips the V3b container byte-exact (`PROVEN`,
`tools/s8image:L6-L9`, `tools/s8image:L28`, `tools/s8image:L55-L80`,
`docs/notes/container-spec.md`):

| Flash Offset | Length | Content | Checksummed |
|---|---:|---|---|
| `0x00000..0x0002F` | 48 B | V3 header (`3C C3 80 00 ...`; `0x0C..0x0F` stamp excluded from `hsum`) | `hsum16` BE at `0x18030` |
| `0x00030..0x1802F` | 98,304 B | 3 x 32 KiB banked code (`C`, `B0` w/ `FFD0..FFFF` mirror, `B1`) | `csum16` BE at `0x18032` |
| `0x18030..0x18033` | 4 B | V3a trailer (`hsum16` BE, `csum16` BE) | Trailer |
| `0x18034..0x19FFF` | 8,140 B | Inter-section `0xFF` pad (`0x19000` is the runtime RGB mode log sector) | Unchecksummed |
| `0x1A000..0x1C719` | 10,010 B | **OSD slot 0 bitmap**: raw 260x77 4bpp (130 B/row x 77 rows) | Unchecksummed |
| `0x1C71A..0x1C7FF` | 230 B | Trailing 256-byte SPI-NOR page `0xFF` pad | Unchecksummed |

**Bitmap encoding (`PROVEN`, `src/ms2131s/osd_logo.c:L28-L30`, `src/ms2131s/osd_logo.c:L40`,
`src/ms2131s/osd_logo.c:L249-L259`, `src/ms2131s/osd_logo.c:L294-L303`,
`src/ms2131s/osd_logo.c:L335-L342`)**:
- Dimensions are hardcoded in firmware, not stored in flash: `OSD_LOGO_W = 260`, `OSD_LOGO_H = 77`,
  `OSD_FLASH_ADDR = 0x0001A000UL`, row stride `w >> 1 = 130` bytes.
- Raw uncompressed 4bpp grayscale: high nibble `[7:4]` = left (even) pixel, low nibble `[3:0]` =
  right (odd) pixel, top-to-bottom row-major.
- **No palette table**: Each 4-bit nibble `n` (0..15) is replicated to 8 bits and scaled to
  video-range luma (0..243):
  - `u8 = (n << 4) | n` (`0x00, 0x11, ..., 0xFF`)
  - `luma = (unsigned char)((unsigned int)u8 * 0xF3 / 0xFF)`
- **2x horizontal decimation** (`src/ms2131s/osd_logo.c:L252-L259`): When
  `bandwidth_high == 1 && scaler_differ == 0 && out_timing.vactive < 2160`, the firmware centers
  and halves the row in-place inside `osd_line_buf[1024]`:
  `x += w >> 2; w >>= 1;` and keeps every even pixel (`osd_line_buf[j] = (buf[2*j] & 0xF0) |
  ((buf[2*j + 1] >> 4) & 0x0F)`).

---

## 5. Splash Lifecycle, `aud_mute_req`, and SPI Clock Boost

### 5.1 State Machine (`osd_logo_task`)

`main()` calls `osd_logo_task()` each loop iteration whenever `XBYTE[TIMER0_EN] != 0`
(`PROVEN`, `src/ms2131s/main.c:L684-L685`, `src/ms2131s/osd_logo.c:L161-L269`):

1. **Debounce timer**: `timer0_isr` increments `DATA 0x51..0x52` (`logo_tmr0`). Every
   `OSD_TICK_LIMIT = 200` ticks (~1 s), if `osd_delay > 0 && stream_live == 1`, `osd_delay`
   decrements; reaching 0 in `OSD_STATE_NOSIG` (3) invokes `osd_logo_enter()`.
2. **State transitions** (skipped when `osd_state == OSD_STATE_SUPPRESS` (1), which also suppresses
   `pixclk_monitor()` in `main()`):
   - `!in_is_valid` and `osd_state != 3`: arms `osd_delay = 1`, `osd_state = 3`, `osd_logo_active = 0`.
   - `in_is_valid` and `osd_state != 0`: sets `osd_state = 0` (`OSD_STATE_LIVE`) and calls `osd_logo_exit()`.
3. **`osd_logo_enter()`** (`src/ms2131s/osd_logo.c:L130-L140`):
   - Sets `osd_logo_active = 1`, `osd_row_idx = 0`.
   - Forces hardware audio mute (`AUD_CTRL |= 0x04`).
   - Freezes live SDRAM capture writes on both window blocks (`0xF582 |= 0x08`, `0xFE82 |= 0x08`).
   - Reconfigures output raster: `video_output_halt(); frame_rate_apply(); video_output_resume();`.
     Inside `scaler_window_apply()` (`src/ms2131s/hdmi_input.c:L2900-L2911`), `osd_logo_active`
     forces `PATH_MODE` (`X:1F00`) to `0x10` (NV12) or `0x01` (non-NV12), resets `osd_row_idx = 0`,
     sets `VIDEO_MUTE = 1`, and clamps `osd_area` to `<= 1920 x 1080`.
4. **Incremental row pump** (`src/ms2131s/osd_logo.c:L201-L269`):
   - Gated on `(XBYTE[0xF003] & 0x40) && osd_logo_active && osd_state == 3 && osd_area.width > 260`.
   - Centers logo at `x = (osd_area.width - 260) >> 1`, `y = (osd_area.height - 77) >> 1`.
   - `osd_row_idx == 0`: sets `VIDEO_MUTE = 1`, clears SDRAM via `osd_sdram_fill()`, calls
     `pin_mux_select(0)` and `spi_flash_cfg_init(2, 0)`, increments `osd_row_idx` to 1.
   - `1 <= osd_row_idx <= 77`: reads 130 bytes for row `osd_row_idx - 1` via `flash_read_api()`,
     applies optional 2x horizontal decimation, blits via `osd_draw_nv12()` or `osd_draw_yuy2()`,
     increments `osd_row_idx`.
   - `osd_row_idx > 77`: clears `VIDEO_MUTE = 0` to reveal the completed splash and latches
     `osd_row_idx = 0xFFFF`.
5. **`osd_logo_exit()`** (`src/ms2131s/osd_logo.c:L145-L152`):
   - Clears `osd_logo_active = 0`, `0xF582 &= ~0x08`, `0xFE82 &= ~0x08`, sets `0xF510 |= 0x08`,
     and clears `AUD_CTRL &= ~0x04`.

### 5.2 `aud_mute_req` Shadow (`X:1ED0`)

On `z6`, `audio_mute_set()`, `audio_mute_clear()`, and `audio_mute_get()` operate on
`aud_mute_req` (`X:1ED0`, `src/ms2131s/new_b1ab12.c:L51`, `src/ms2131s/new_b1ab12.c:L96-L125`)
rather than `AUD_CTRL[2]` directly. Whenever `!osd_logo_active` and `osd_state != 1`,
`osd_logo_task()` reconciles `AUD_CTRL[2]` with `aud_mute_req` (`src/ms2131s/osd_logo.c:L190-L197`).

### 5.3 `z6` SPI Master Clock and Mode Configuration (`spi_flash_cfg_init`)

Before reading flash rows at `osd_row_idx == 0`, `z6` calls `spi_flash_cfg_init(2, 0)`
(`PROVEN`, `src/ms2131s/lut_pad_spi_init_b1.c:L102-L111`):

```c
XBYTE[PIN_MUX] |= 0x10;
SPIM_CTRL &= 0xFC;
SPIM_CFG  &= 0xF0;
SPIM_CTRL |= (div & 0x0C) >> 2;  /* SFR 0xCA[1:0] = div[3:2] */
SPIM_CFG  |= (div & 0x03);       /* SFR 0xC7[1:0] = div[1:0] */
SPIM_CFG  |= (mode & 0x03) << 2; /* SFR 0xC7[3:2] = mode[1:0] (INFERRED: CPOL/CPHA) */
spi_flash_init_api();
```

With `(div=2, mode=0)`, this sets `SPIM_CTRL[1:0] = 0` and `SPIM_CFG[3:0] = 2`. See
[spi-flash.md](spi-flash.md) for the full SPI master register specification.

---

## 6. Known Errata

- `CONTRADICTED` (`0xF120..0xF12A` RGB LED claim): Earlier analysis guessed `0xF120..0xF12A` was
  an RGB LED controller. `src/ms2131s/osd_fill_b1.c:L1-L79` proves it is the 32-bit SDRAM
  solid-fill DMA engine.
- `CONTRADICTED` (register order and fill constants): `0xF120` is CTRL (not base address),
  `0xF121..0xF123` is 24-bit word count, `0xF124..0xF126` is 24-bit base word address, and
  `0xF127..0xF12A` is 32-bit LE fill data. Fill words are `0x00000000` (NV12 Y), `0x80808080`
  (NV12 UV), and `0x80008000` (YUY2 black) -- not `0x10101010` or `0x80108010`.
- `CONTRADICTED` (16-entry YUV palette): `z6` has no YUV palette lookup table; it converts 4-bit
  grayscale nibbles arithmetically (`luma = ((n << 4) | n) * 0xF3 / 0xFF`, neutral chroma `0x80`).
- `MEASURED` (non-S vs S silicon P11): Live 4-chip idle readback confirms `0xF120..0xF12F` on V2
  (MS2130/MS2131) decodes exclusively as the active USB ISO streamer
  (`80 07 00 00 00 78 00 3C 20 F9 00 0A 0C 00 00 00`) while `0xF720..0xF72F` holds 800x600
  geometry; on V3 (MS2130S/MS2131S), `0xF120..0xF12A` reads all `0x00` (SDRAM fill DMA) and the
  USB ISO streamer lives at `0xF720..0xF72F` (`0x80` at `0xF720`; see Probe P11 in
  [registers.md](registers.md#4-safe-read-only-hid-probe-results)).
