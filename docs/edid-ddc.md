# EDID RAM, Downstream DDC, and Bit-Banged I2C

Hardware and firmware reference for the upstream HDMI RX EDID RAM
(`0xF900..0xFAFF`), downstream HDMI TX sink DDC controllers (hardware `0xFD8x`
and `lib2027` bit-banged `P0.0/P0.1`), external codec I2C bus (`P2.3/P2.4`),
and the EDID parsing, CTA-861 filtering, and hotplug state machine. Related:
[hdmi-rx-tx.md](hdmi-rx-tx.md), [audio-asrc-mixer.md](audio-asrc-mixer.md),
[hid-vendor-protocol.md](hid-vendor-protocol.md), [registers.md](registers.md).

## 1. Upstream EDID RAM (`0xF900..0xFAFF`)

The HDMI RX EDID slave memory is 512 bytes (four 128-byte blocks) mapped at
XDATA `0xF900..0xFAFF`, gated by `EDID_GATE` (`0xF062` bit 7) (`PROVEN`,
`src/ms2131/hdmi_rx_phy.c:L928-L939`,
`src/ms2131s/ms7200_drv_hdmi_rx.c:L997-L1008`):

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF062` | `0xF062` | `EDID_GATE` | R/W | PROVEN | Bit 7 opens XDATA write window to `EDID_RAM`; cleared immediately after copy |
| `0xF900..0xFAFF` | `0xF900..0xFAFF` | `EDID_RAM` | W | MEASURED | 512-byte upstream EDID slave buffer (4 x 128 B); reads `0x00`/`0xFF` when gate closed |

Write sequence (`PROVEN`, `hdmi_rx_edid_config`):

1. Set `EDID_GATE` (`0xF062`) bit 7 (`|= 0x80`).
2. Copy `(ext_blocks + 1) * 128` bytes into `0xF900` via `win_write` (max 4
   blocks = 512 B).
3. Clear `EDID_GATE` (`0xF062`) bit 7 (`&= ~0x80`).
4. Caller (`edid_task` / `hdmirx_hpd_config`) toggles upstream HPD low then
   high (`HDMI_SETUP_CTRL[0]` and `0xF063[3]`) so the source re-reads EDID.

Boot fallback loading (`PROVEN`):

- Non-S (`ms2131`, `lib2027`): `edid_ram_load` copies 256 bytes (base + 1 CTA
  block) from ROM `fallback_edid_img` (`src/ms2131/edid_load_vc_info.c:L22-L39`).
- S (`b31s`, `b30s`, `z6`): `edid_install` calls `hdmi_rx_edid_config` using
  `edid[0x7E]` extension count (ROM fallback provides up to 512 bytes);
  `b31s`/`z6` also copy 512 B into `fallback_edid_img`
  (`src/ms2131s/hdmi_input.c:L3248-L3252`), whereas `b30s` omits that copy
  (`src/ms2130s/hdmi_input.c:L2299-L2302`).

**Readback hazard (`MEASURED`)**: Reading `0xF900..0xFAFF` over HID `0xB5` on
stock firmware (where `EDID_GATE[7] == 0`) returns `0x00` (all MS2130/S dumps
and unplugged MS2131) or `0xFF` (cabled MS2131), NEVER the served EDID bytes
(`docs/notes/register-naming.md`). Strictly read-only host tools must not
toggle `0xF062[7]`.

## 2. Downstream Sink DDC Paths

Three implementations exist across the five builds:

1. **Hardware DDC master (`0xFD80..0xFDA7`)**: `ms2131`, `b31s`, `z6`.
2. **Bit-banged DDC master (`P0.0/P0.1`)**: `lib2027` only (`0xFD8x` removed).
3. **Omitted**: `b30s` (no downstream HDMI TX; replaced by `hpd_poll`).

### 2.1 Hardware DDC Master (`ms2131`, `b31s`, `z6`)

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xFD17` | `0xFD17` | `DDC_STATUS` | R | PROVEN | `[1:0]` polled up to 5000 `delay_units(1)` until nonzero; 2 = `BUS_OK` |
| `0xFD20` | `0xFD20` | `SERIAL_STATUS_ACK` | W | PROVEN | Write `0x0C` to clear `DDC_STATUS` (`0x03` clears `SERM_STATUS`) |
| `0xFD80` | `0xFD80` | `DDC_SLAVE` | R/W | MEASURED | 7-bit I2C slave address (`0x50` from `0xA0 >> 1`) |
| `0xFD81` | `0xFD81` | `DDC_OFFSET` | W | PROVEN | Byte offset within 256-byte E-DDC segment |
| `0xFD83` | `0xFD83` | `DDC_DATA` | R | PROVEN | Single-byte read result for `DDC_CMD` 1 or 2 |
| `0xFD84` | `0xFD84` | `DDC_CMD` | W | PROVEN | Trigger command: `1=READ1`, `2=SEG_READ1`, `4=READ8`, `8=SEG_READ8` (`3=WRITE1` dead stand-in only) |
| `0xFD87` | `0xFD87` | `DDC_CTRL` | R/W | PROVEN | Bit 3 cleared by `serial_master_timing_apply` before writing timing registers |
| `0xFD88` | `0xFD88` | `DDC_SEG_POINTER` | W | PROVEN | 7-bit VESA E-DDC segment pointer address: `0x30` (`0x60 >> 1`) |
| `0xFD8A` | `0xFD8A` | `DDC_SEG_INDEX` | W | PROVEN | E-DDC segment number (1 for EDID blocks 2..3) |
| `0xFD8B` | `0xFD8B` | `DDC_TIMING_A` | W | PROVEN | 16-bit BE: 20.0 us (`5 * SERM_TIMING_A`) in CPU clocks |
| `0xFD8D` | `0xFD8D` | `DDC_TIMING_B` | W | PROVEN | 16-bit BE: 23.5 us (`5 * SERM_TIMING_B`) in CPU clocks (~23 kHz SCL) |
| `0xFDA0..0xFDA7` | `0xFDA0..0xFDA7` | `DDC_FIFO` | R | PROVEN | 8-byte burst read buffer for `DDC_CMD` 4 and 8 |

Pin-mux / enable bit `0xF016[6]` (`INFERRED`, `docs/notes/register-naming.md`):

- `ms2131`: set at the end of `serial_master_timing_apply`
  (`src/ms2131/hdmi_tx_ddc.c:L405`).
- `b31s`, `z6`: moved to the end of `usb_desc_stage` after `usb_start`
  (`src/ms2131s/hdmi_input.c:L1155`, `src/ms2131s/hdmi_tx_ddc.c:L1071`).
- `lib2027`: cleared (`0xF016 &= ~0x40`) in `usb_desc_stage` to release pins
  for bit-banged DDC (`src/ms2131/hdmi_input.c:L709`).

Transaction sequence (`PROVEN`, `ddc_read` / `ddc_read_seg`,
`src/ms2131/hdmi_tx_ddc.c:L839-L968`, `src/ms2131s/hdmi_tx_ddc.c:L749-L895`):

1. Write `DDC_SLAVE = slave >> 1` (`0x50`). For blocks 2..3 (`ddc_read_seg`),
   also write `DDC_SEG_POINTER = 0x30` and `DDC_SEG_INDEX = 1`.
2. For each 8-byte burst (or trailing single bytes): write `DDC_OFFSET = off`,
   write `DDC_CMD = 4`/`8` (burst) or `1`/`2` (single).
3. Poll `DDC_STATUS[1:0]` up to 5000 `delay_units(1)` until nonzero; write
   `SERIAL_STATUS_ACK = 0x0C`.
4. If status was 2 (`BUS_OK`), copy 8 bytes from `DDC_FIFO` (or 1 byte from
   `DDC_DATA`).

### 2.2 Bit-Banged DDC Master (`lib2027` Only)

In `lib2027`, the `0xFD8x` DDC functions are replaced by open-drain GPIO
bit-banging (`PROVEN`, `src/ms2131/i2c_bitbang.c:L450-L752`):

| SFR / Pin | Role | Direction SFR | Convention | Status |
|---|---|---|---|---|
| `P0.0` (`0x80.0`) | DDC SDA | `P1.0` (`0x90.0`) | `dir=1` input/release (high), `data=0; dir=0` drive low | PROVEN |
| `P0.1` (`0x80.1`) | DDC SCL | `P1.1` (`0x90.1`) | `dir=1` input/release (high), `data=0; dir=0` drive low | PROVEN |

- `ddc_bb_bus_clear` issues 9 SCL clock pulses at boot to free a stuck sink.
- Before calling `edid_read`, `i2c_half_select(0)` sets `DATA 0x2F`
  (`i2c_half`) to 15 (slower half-period than the codec bus).
- `edid_task` retries a failed read once after `spin2(100)`.

### 2.3 `b30s` Upstream-Only HPD Polling

`b30s` omits `hdmi_tx_ddc.c`, `i2c_bitbang.c`, and `edid_task`. It serves only
the ROM fallback EDID via `EDID_RAM`, and replaces `edid_task` with `hpd_poll`
(`src/ms2130s/hdmi_input.c:L833-L843`), which tracks `src_det_last` from
`SRC_DETECT[0]` (`0xF024`) and calls `hdmirx_hpd_config(src_det_last, 0)`.

## 3. External / Codec Bit-Banged I2C Master (`P2.3/P2.4`)

Used to configure an external audio codec on `ms2131`, `b31s`, and `z6`
(`PROVEN`, `src/ms2131/i2c_bitbang.c:L123-L445`,
`src/ms2131s/i2c_bitbang.c:L1-L283`, `src/ms2131s/cpu_clock.c:L50-L96`,
`src/ms2131s/main.c:L693-L706`):

| SFR / Pin | Role | Direction SFR | Convention | Status |
|---|---|---|---|---|
| `P2.3` (`0xA0.3`) | I2C SDA | `P3.3` (`0xB0.3`) | `dir=1` input/release (high), `data=0; dir=0` drive low | PROVEN |
| `P2.4` (`0xA0.4`) | I2C SCL | `P3.4` (`0xB0.4`) | `dir=1` input/release (high), `data=0; dir=0` drive low | PROVEN |
| `DATA 0x2F` | `i2c_half` / `i2c_dly` | - | Half-period spin count; default 5 | PROVEN |

Variant behavior:

- `ms2131`: `codec_load_init_table` clears `PIN_MUX[7]` (`0xF01F`) and writes
  24 `(reg, val)` pairs to 8-bit I2C write address `0x20` (`UNVERIFIED`: codec
  identity; `src/ms2131/i2c_bitbang.c:L140`, `L429-L445`). No `i2c_bus_clear`.
- `lib2027`: codec init table removed; `i2c_bus_clear` added on `P2.3/P2.4`
  (linked out) while `ddc_bb_bus_clear` is live on `P0.0/P0.1`.
- `b31s`, `z6`: `codec_init` (`src/ms2131s/main.c:L693-L706`) saves `PIN_MUX`,
  runs `i2c_bus_clear_api` (9 clocks), calls `pin_mux_select(2)`, loads 29
  `(reg, val)` pairs to the CJC8988 codec at 8-bit address `0x34`
  (`src/ms2131s/usb_uvc_stream.c:L402-L428`), ramps codec registers `0x15`
  and `0x17` from `codec_read(0x14)` to `0xE8` (`b31s`) or `0xE0` (`z6`)
  (`src/ms2131s/cpu_clock.c:L77-L96`), and restores `PIN_MUX`.
- `b30s`: `i2c_bitbang.c` and `codec_init` completely omitted.

## 4. EDID Parsing, CTA-861 Filtering, and Hotplug FSM

### 4.1 `struct edid_info` and Parsing (`edid_read`)

`struct edid_info` (15 bytes, `src/ms2131/video.h:L100-L110`):

| Field | Type | Meaning |
|---|---|---|
| `hdmi` | `u8` | 1 if HDMI 1.4 VSDB OUI `03 0C 00` found |
| `ycc` | `u8` | CTA byte 3 `[5:4]` (`0x20` YCbCr 4:4:4, `0x10` YCbCr 4:2:2) |
| `blocks` | `u8` | Total 128-byte blocks read (1..4) |
| `pixclk` | `u16` | DTD 0 pixel clock in 10 kHz (`0xFFFF` if none) |
| `rate` | `u32` | DTD 0 pixel rate (`0xFFFFFFFF` if none) |
| `max_tmds` | `u16` | VSDB `Max_TMDS_Clock * 5 MHz` (in 10 kHz) |
| `max_pixels` | `u32` | Largest supported `hactive * vactive` across DTDs, SVDs, HDMI VICs |
| `unsupported` | `u8` | Bitflag set on non-LPCM SADs, `>= 340 MHz` timing, or filtered CTA blocks |

`edid_read` flow (`PROVEN`, `src/ms2131/hdmi_tx_ddc.c:L1065-L1570`,
`src/ms2131s/hdmi_tx_ddc.c:L562-L745`, `src/ms2131s/hdmi_tx_ddc.c:L1375-L1477`):

1. Read 128-byte base block from slave `0xA0` offset `0x00`; verify 8-byte
   header `00 FF FF FF FF FF FF 00` and modulo-256 sum `== 0`.
2. `edid_parse_descriptors` scans the four 18-byte descriptors at `0x36..0x7D`,
   extracting DTD 0 `pixclk` / `h * v` and range limits (`0xFD`).
3. Read `ext = base[0x7E] & 3` extension blocks (max 3; blocks 2..3 via
   `ddc_read_seg` E-DDC segment 1). If block 1 tag is `0xF0` (Block Map),
   handle blocks 2..3 accordingly.
4. `cea_ext_parse` checks CTA tag `0x02`, extracts `ycc = blk[3] & 0x30`, and
   walks data blocks from offset 4 to `dtd_offset`:
   - Tag 1 (Audio): 3-byte SADs; format code `(b0 & 0x78) != 0x08` (non-LPCM)
     sets `unsupported`.
   - Tag 2 (Video): SVDs (`b & 0x7F`); `edid_max_mode` updates `max_pixels`
     for VIC 86..92 (2560x1080), 93..97 / 103..107 (3840x2160), and
     98..102 (4096x2160).
   - Tag 3 (Vendor): OUI `03 0C 00` -> `hdmi_vsdb_parse` sets `hdmi = 1`,
     parses `Max_TMDS` (byte 7), latency skip (`byte 8 [7:6]`), and
     `hdmi_vic_scan` (4Kx2K HDMI VICs 1..4).
   - Tag 7 (Extended): allowlist `{0x00, 0x01, 0x05, 0x10, 0x11}` (other
     extended blocks set `unsupported`).

### 4.2 Patching and CTA-861 Filtering (`edid_patch_image`, `cta_block_filter`)

Implemented in `src/ms2131/hdmi_input.c:L1115-L1492` and
`src/ms2131s/hdmi_input.c:L1352-L1670` (`PROVEN`):

- **Fix flags**: Non-S `edid_task` passes `EDID_FIX_DVI_AUDIO | EDID_FIX_AUDIO_2CH`
  (`0x03`); S `edid_task` passes `EDID_FIX_DVI_AUDIO | EDID_FIX_ADD_Y420` (`0x21`).
- **DVI sink (`hdmi == 0`)**: Sets `base[0x7E] = 1` and basic audio (`0x40`).
  `lib2027` and `z6` synthesize a full CTA-861 rev 3 extension block with a
  5-byte HDMI VSDB (`03 0C 00`, physical address 0.0).
- **Base block (`unsupported != 0`)**: Halves any DTD `pixclk >= 340 MHz`
  (`>= 34000`) and caps Range Limits (`0xFD`) byte 9 (`>= 0x22`, 340 MHz) to
  `0x1E` (300 MHz).
- **Block Map (`0xF0` at block 1)**: Drops both extensions if neither block 2
  nor 3 is CTA, promotes a single CTA block to block 1, or filters both in place.
- **`cta_block_filter` transformations**:
  - Maps 4K50/60 SVDs to 4K25/30: `96->94, 97->95, 101->99, 102->100, 106->104, 107->105`.
  - Strips VSDB deep-color flags (`&= 0x87`) if `EDID_FIX_NO_DC`; clamps
    `Max_TMDS >= 0x44` (340 MHz) to `0x3C` (300 MHz).
  - Appends YCbCr 4:2:0 VDB (`ext tag 0x0E`) for substituted VICs when
    `EDID_FIX_ADD_Y420` is set.
  - Halves CTA DTD `pixclk >= 340 MHz` and copies `cfg.ycc` into CTA byte 3 `[5:4]`.
  - Recalculates modulo-256 checksums for every surviving 128-byte block.

Variant deltas inside `cta_block_filter` (`PROVEN`,
`docs/notes/colour-path-diff.md`, `src/ms2131s/hdmi_input.c:L1352-L1552`):

| Transformation | `ms2131` | `lib2027` | `b31s` | `z6` |
|---|---|---|---|---|
| Non-LPCM SADs | Kept | Zeroed | Zeroed | Zeroed |
| Ext tag `0x0E` (Y420 VDB) | Dropped | Kept | Kept | Kept |
| Ext tag `0x0F` (Y420 CMDB) | Dropped | Dropped -> forces `0x0E` append | Dropped | Dropped |
| DTD `hblank < 110` widened to 110 | No | Yes | No | Yes |
| Force `CTA_BASIC_AUDIO` (`0x40`) | No | Yes | No | Yes |

Note: `lib2027` AVI VIC remapping (`64->1, 79->4, 129->16`) and DVI-forces-RGB
live in the HDMI RX/TX path rather than `cta_block_filter`
([hdmi-rx-tx.md](hdmi-rx-tx.md)).

### 4.3 `edid_task` Hotplug State Machine

Polled from the main loop (`PROVEN`, `src/ms2131/hdmi_input.c:L1494-L1620`,
`src/ms2131s/hdmi_input.c:L1672-L1767`):

```text
  [State 0: READ]
     |  sink HPD == 1 (HD_TX_SHELL_STATUS[0]):
     |    read sink EDID -> filter/patch -> write EDID_RAM (fallback on fail)
     |    pull upstream HPD low -> enter State 2 (HPD_HOLD)
     v
  [State 2: HPD_HOLD]
     |  wait 40 polls (0x28, non-S) or 10 polls (0x0A, S)
     |  raise upstream HPD high
     |  (lib2027/b31s/z6: re-apply TX mode + unmute HD_TX_SHELL_AVMUTE[2:1])
     v
  [State 1: IDLE]
     |  if sink HPD == 0 for 70 consecutive polls (0x46):
     |    (lib2027/b31s/z6: hd_tx_stop + mute TX video/audio)
     |    load fallback EDID -> return to State 0
```

Note for `open-ms213x`: pulse `SCDC_CONFIG` (`0xE808`)
bit 1 when dropping upstream HPD (matching `lib2027`), clamp filtered DTD/range
and HDMI 1.4 VSDB `Max_TMDS` to 300 MHz, drop HF-VSDB and Y420 CMDB (`0x0F`),
and use `clk & 0xFF` rather than the stock `clk & (cta_base + 127)` expression.

## 5. Variant Matrix

| Feature | `ms2131` | `lib2027` | `b31s` | `b30s` | `z6` |
|---|---|---|---|---|---|
| Upstream `EDID_RAM` (`0xF900`) | 256 B fallback / up to 512 B sink | 256 B fallback / up to 512 B sink | Up to 512 B | ROM fallback only | Up to 512 B |
| Downstream DDC interface | HW `0xFD80..0xFDA7` | Bit-bang `P0.0/P0.1` | HW `0xFD80..0xFDA7` | Omitted (`hpd_poll`) | HW `0xFD80..0xFDA7` |
| `0xF016[6]` state | Set (`serial_master_timing_apply`) | Cleared (`usb_desc_stage`) | Set (`usb_desc_stage`) | Set (`usb_desc_stage`) | Set (`usb_desc_stage`) |
| `edid_task` fix flags | `0x03` (`DVI_AUDIO\|AUDIO_2CH`) | `0x03` | `0x21` (`DVI_AUDIO\|ADD_Y420`) | Omitted | `0x21` (`DVI_AUDIO\|ADD_Y420`) |
| `edid_task` HPD hold polls | 40 (`0x28`) | 40 (`0x28`) | 10 (`0x0A`) | Omitted | 10 (`0x0A`) |
| External I2C (`P2.3/P2.4`) | Codec `0x20` (24 writes, no bus clear) | Codec dropped; bus clear dead | CJC8988 `0x34` (29 writes, ramp `0xE8`, bus clear) | Omitted | CJC8988 `0x34` (29 writes, ramp `0xE0`, bus clear) |

## 6. Do Not Hallucinate / Known Errata

- `MEASURED`: Reading `EDID_RAM` (`0xF900..0xFAFF`) via HID `0xB5` returns
  `0x00` or `0xFF`, NOT the active EDID image; the XDATA window is write-only
  while `EDID_GATE` (`0xF062` bit 7) is closed (`docs/notes/register-naming.md`).
- `CONTRADICTED`: `0xF061` and `0xF065` are NOT a DDC slave controller. Earlier
  source labels (`ddc_f065_bit4_set`) were misnomers; `0xF065` bits participate
  in audio routing and RX bring-up (`docs/notes/register-naming.md`,
  `src/ms2131/hdmi_input.c:L2240-L2255`).
- `CONTRADICTED`: Earlier notes (`docs/notes/host-driver.md`) inverted the
  `P2.3`/`P2.4` SDA/SCL labels. Proven pin assignment is `P2.3 = SDA`,
  `P2.4 = SCL`, `P3.3 = SDA_DIR`, `P3.4 = SCL_DIR` with 1 = input/release
  (`docs/notes/corrections.md`, `src/ms2131/i2c_bitbang.c:L123-L128`).
- `PROVEN`: `cta_block_filter` computes low byte of a halved CTA DTD pixel
  clock as `clk & (cta_base + 127)` rather than `clk & 0xFF` (`cta_base` is
  128 for block 1 -> `& 0xFF`, harmless on block 1, wrong on block 2/3;
  `src/ms2131/hdmi_input.c:L1289-L1292`,
  `src/ms2131s/hdmi_input.c:L1513-L1516`).
