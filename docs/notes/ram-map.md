# MS2131 RAM Map and LX51 Allocation Rules

Static RAM reference and linker allocation analysis of the MS2131 2023-12-16 image, cross-checked against `MS2131 LIB V2.0.27`, three MS2130 images, and synthetic Keil C51 V9.60.7.0 / LX51 V4.66 links.

## Coverage and Reference Extraction

Total mapped RAM: **2961 bytes** across **47 segments**, referenced by **622 functions**:

- **XDATA**: 2885 bytes (2084 named by code, 954 initialised); 17 module segments, 21 frame segments, 1 overlay group, 1 absolute segment.
- **DATA**: 50 bytes; 3 segments.
- **BIT**: 23 bits (`0x00..0x16`); 3 module segments, 1 overlay group.
- **IDATA**: 3 bytes.

Tracked reference forms: direct addresses `0x08..0x7F`, bit addresses `< 0x80`, `MOV R0/R1,#n` feeding `@Ri`, straight-line `MOV DPTR,#n` chains (`INC DPTR`, `MOVX`, `?C?` XDATA helpers, one level into called blocks), `R3:R2:R1` generic pointers, `ADD`/`ADDC` array bases, `?C?COPY` (source `R3:R2:R1`, destination `R5:R4:R0`, length `R6:R7`), and `?C?MEMSET` destination (`R3:R2:R1`). Register values for `?C?COPY` and `?C?MEMSET` are tracked across `PUSH`/`POP` and setup blocks (`0x295F` sets `R0`/`R4`/`R5`/`R3` and returns; `0x2604` and `0xA2C3` set length and jump to `?C?COPY`). A `DPTR` loaded before a `?C?xxOPTR` call is an offset, not an address.

Segment boundaries come from three independent sources: `?C_INITSEG` record runs (14 module runs in link order), private-use analysis, and instruction-stream alignment against `MS2131 LIB V2.0.27` and three MS2130 builds (method of [colour-path-diff.md](colour-path-diff.md)): any neighbouring bytes that shift by different deltas in another build define a segment boundary.

## Keil C51 and LX51 Allocation Rules

Measured on synthetic links under C51 V9.60.7.0 and LX51 V4.66:

1. **One-pass first-fit placement**: LX51 places each RAM class in a single pass, largest segment first, breaking ties by link order, at the lowest free address that fits (first fit, not best or next fit). There is no second pass for small, overlay, initialised, or library segments. `CLASSES` ranges are consumed in ascending address order regardless of listing order.
2. **Overlay groups as single segments**: `_XDATA_GROUP_`, `_DATA_GROUP_`, and `_BIT_GROUP_` each participate as one segment in the size sort. A DATA segment that does not fit below `0x20` is placed after the bit-addressable area (`0x20..0x2F`).
3. **`REMOVEUNUSED` behaviour**: deleting all code of a module still retains its data segments. References to deleted segments are redirected to `0x0000`.
4. **Overlay call trees and `OVERLAY(f ! *)`**: LX51 lays out an overlay group's roots in link order. Within a call chain, callee bits sit above caller bits. A function reached from both `main` and an interrupt stays in the overlay group with warning L15 unless excluded by `OVERLAY(f ! *)`, which turns its frame into an ordinary non-overlaid segment.
5. **Variable order within a module (C51 hash rule)**: C51 orders file-scope and function-`static` variables in each memory space (XDATA, DATA, IDATA, BIT) by `sum(byte values of name) mod 127` ascending; ties are placed **later declaration first**.
   - Exact case counts (`'Q' = 81`, `'q' = 113`). Size, type, `static` vs `extern`, and function-local `static` do not alter the key.
   - The first declaration (including a preceding `extern`) sets tie order, while `?C_INITSEG` records follow definition order.
   - Function parameters and non-`static` locals keep declaration order.
   - Verified on 89 objects across 11 sequences (`hdmi_input.c` 37 XDATA + 2 BIT, `usb_app.c` 14 XDATA + 3 BIT, plus synthetic tests up to sum 2975 -> `2975 mod 127 = 54`, 17 ties all later-first). `127` is the only modulus in `2..1023` that orders all 89 objects.

## Overlay Groups and Dual-Root Frames

**XDATA overlay group (`0x1A70..0x1B8E`, 287 bytes)**: `INT0`'s call tree occupies `0x1A70..0x1AA3`; `main`'s tree occupies `0x1AA4..0x1B8E` with `main`'s own frame at `0x1AA4`. Zero bytes are shared between the two trees; all 189 functions with frames here are single-root.

**Root order**: the vendor link pulled `STARTUP` (`main`'s root) from the library after all user objects, placing `INT0` first. Linking `STARTUP` just before `INIT` reproduces this: `0x0017` (`CLR 01`) matches, bit operand diffs drop from 202 to 25 (all in `?BI?HDMI_INPUT`), and `_XDATA_GROUP_`'s 1810 `MOV DPTR,#` sites collapse from two deltas (`+1085` x1311, `+798` x495) to one (`+1033` x1806, `+1037` x3, `+1029` x1).

**Dual-root functions (264 reached from both `main` and `INT0`)**: none sits in `_XDATA_GROUP_`. The 26 that keep XDATA live in `0x1008..0x1177` -- matching `OVERLAY(f ! *)`:

- 22 functions in 21 frame segments, including:
  - `0x8C67` frame at `0x1112` (parameter block `0x1116..0x111A` written by 4 callers).
  - `X08` (`0x10B0..0x10BF`, 16 bytes): `pb_write_desc` (`0xBC48`) by-value TRB parameter block. Callers `0x557B` (via `0x295F` and `0x2604`), `0x5906` (twice), and `0x9FD7` (via `0xA2C3`) `?C?COPY` 16 bytes here before calling `0xBC48` with the ring in `R6:R7`; `0xBC48` reads it via blocks `0x51FC`, `0x520D`, `0x521E`, `0x522F`. (See [corrections.md](corrections.md).)
  - `0x1176` (1 byte): `flash_write_enable` (`0xEADA`) command byte, copied from code `0xF6CE` (`0x06`).
  - `0x1177` (1 byte): `flash_erase_chip_checked` (`0xBBDF`) status byte, passed by pointer to `0xBF68` via `0xBC31`.
- 4 functions keep private statics in their module segments (`0x7501` and `0xCAC5` in `M_254B`; `0xBCB0` and `0xBF68` in `M_8E08`).

**BIT overlay group (`B00`, bits `0x00..0x09`, 10 bits)**: `INT0` uses bit `0x00` (`serm_mode_select` parameter, written by `0xC2B7`); `main` uses `0x01..0x09`. Among 72 functions touching these bits (43 holding parameters/locals, 35 passing arguments):

- Owners of the same bit never reach one another.
- Across all 48 caller-callee owner pairs, callee bits lie strictly above caller bits (e.g., `edid_task` `0x03..0x05`, `edid_read` `0x06..0x07`, `edid_read_ext_blocks` `0x08`, `cea_ext_parse` `0x09`).
- Every reader-before-write has a writing caller, and no bit in `0x00..0x09` has a `?C_INITSEG` record.
- By contrast, global bit `0x15` (in `U`) is initialised, read by mutually reachable functions, and 6 of its 7 readers have no writing caller.

No bit in `0x00..0x09` is a global variable; each is a parameter or local of its reader:

- `hdmi_input.c`: `alt_mode` (`0x01`), `mode_restart` / `rx_pll_locked` (`0x02`), `aud_reconfig` / `interlaced` (`0x03`), `out_enable` (`0x06`).
- `audio_clock.c`: `use_alt` (`0x03`, `rate_convert` and `audio_fs_detect`), `meas_hold` (`0x04`, passed from `audio_fs_detect` to `audio_meas_gate`).
- `audio_serial_port.c`: `aud_rate_valid` (`0x01`, local of `audio_serial_port_apply`), `rx_pll_locked` (`0x02`, passed to `0xEF01`).
- `hdmi_rx_front.c`: `flag_03` (`0x03`, `rx_interlace_set` parameter in byte `0x20`).
- `pll_wait_lock`: `bit ok` (local).

Remaining BIT segments are placed largest first after `_BIT_GROUP_` (10 bits): 7 bits, 3 bits, and 3 bits (the two 3-bit segments in `?C_INITSEG` order).

## XDATA Layout and Fixed Anchors

The MS2131 XDATA layout (41 of 41 segment bases) follows directly from LX51's one-pass first-fit rule plus five fixed/anchored objects:

1. **`U` (`usb_globals.c`, `0x118E..0x1949`)**: shared USB globals; delta `+0` in `lib` as well.
2. **Header mirror / `?XD?MAIN` (`0x1FC0..0x1FFF`, 64 bytes)**: single block holding the 4-byte build stamp written by `main` (`0x1FC0..0x1FC3`), unreferenced `0x1FC4..0x1FD3` and `0x1FD8..0x1FDF`, and the loader-filled header mirror (`0x1FD0..0x1FFF`, read by `usb_desc_stage` at `0x1FD4..0x1FD7`, `0x1FE0`, `0x1FF0`). Kept as one pinned segment at `0x1FC0` because a separate 4-byte stamp would first-fit into the 21-byte hole at `0x1179`.
3. **`spi_flash_read` frame (`0x101D`)**: delta `+0` in `lib`.
4. **`iec958_fs_code.c` (`0x1123..0x1124`, 2 bytes)**: pinned in both builds (`lib` keeps `0x1123..0x1124` at `0x1123` while moving `?XD?AUDIO_CLOCK`'s `0x111D..0x1122` to `0x1C3D`, superseding an earlier 8-byte `0x111D..0x1124` grouping; `?C_INITSEG` records 98..100 cover `0x1122`, `0x1121`, `0x1124`, while `0x111D..0x1120` and `0x1123` are unreferenced).

Given those anchors and exact image sizes:

- `M_4754` (largest segment) lands at `0x0000` (`wr`/`wlen`/`buf`; `0x80A4` passes `0x0008` as a generic pointer). All 23 entries outside `M_4754` addressing `0x0000..0x0007` (including `0x25FC`, a 16-byte `?C?COPY` to `0x0000`) have no callers and are `REMOVEUNUSED`-orphaned blocks.
- 21-byte `X01` fills the hole below `0x101D`; `0x1026..0x1123` packs exact; 11-byte `X16` (`uvc_controls.c`) linked after `SPI_NOR_FLASH` lands at `0x1125`.
- Mode table (294 B at `0x194A`), `_XDATA_GROUP_` (287 B), and `USB_APP` (270 B) go above `U` because no lower hole fits them. Descriptors sit at `0x1B8F..0x1C9C`.
- `HDMI_INPUT` (1679 B) lands at `0x2000` because only 1654 bytes remain in `0x194A..0x1FBF`.

Measured link convergence with these anchors (same object set):

- No RAM controls: 5428 differing bytes, 1 of 42 bases.
- Minimal anchors + `RESERVE`: 1131 differing bytes, 10 of 42 bases.
- All 41 XDATA + DATA pins (diagnostic): 570 differing bytes, 42 of 42 bases (remaining 561 bytes in `0x1008..0x1178` traced to `HDMI_TX_DDC` 38 vs 35 B, `HDMI_RX_FRONT` 46 B and `HDMI_RX_PHY` 6 B removed-only bytes, `X16` relocatable fix dropping 502 -> 368, and `dwc3_gadget.c` function order / 1 vs 2 B `?XD?DWC3_GADGET`).

## DATA Layout (`0x08..0x4B`)

| Range | Segment | Size | Contents and Evidence |
|---|---|---|---|
| `0x08..0x1F` | `?DT?USB_GLOBALS` (`U`) | 24 | USB globals including setup packet (`0x1A..0x1F`) |
| `0x20..0x22` | BIT area | 3 | Bit segments (`_BIT_GROUP_` + 7 + 3 + 3 bits) |
| `0x23..0x2F` | `?DT?HOUSEKEEPING` | 13 | T0 housekeeping module (placed after bits by first-fit) |
| `0x30..0x37` | `?DT?UVC_CONTROLS` | 8 | UVC control state (`0x37` unreferenced; puts `_DATA_GROUP_` at `0x38`) |
| `0x38..0x3C` | `_DATA_GROUP_` | 5 | DATA overlay group (`i2c_send_byte` locals at `0x39..0x3C`) |
| `0x3D..0x3F` | `?DT?I2C_HALF` | 3 | `lib`: `i2c_half` (hash 125 mod 127) + 2 pads; `ours`: 3 pads |
| `0x40..0x42` | `?DT?HDMI_INPUT_REGS` | 3 | `link_state` (hash 54 mod 127, set to 3 by `hdmi_input_start`, R/W by `housekeeping_pass`) + 2 pads |
| `0x43..0x45` | `?DT?HDMI_RX_PHY` | 3 | 3 unreferenced pads |
| `0x46..0x47` | `?DT?HDMI_RX_SETUP` | 2 | 2 unreferenced pads |
| `0x48..0x49` | `?DT?HDMI_INPUT` | 2 | `link_fault`, `link_retry` (zeroed by `hdmi_input_start`; `link_retry` has no other user) |
| `0x4A` | `?DT?OUTPUT_RECYCLE` | 1 | 1 unreferenced pad |
| `0x4B` | `?DT?MAIN` | 1 | `iso_mult` (`main` sets `15`; `usb_uvc_stream` and `uvc_vs_probe` read it) |

**Evidence for `0x3D..0x4B`**:

- Exhaustive direct-operand and `MOV R0/R1,#` sweep across `ours` and `lib` confirms `0x3E..0x3F`, `0x41..0x47`, and `0x4A` are never accessed by code in either image (other byte matches are switch tables, inline data, or low bytes of generic `R3=0x01/0xFF` pointers).
- Every surveyed non-S MS2131 image (EEVblog, ezcap 267P/371/371L/377, 2023-12-16, `lib`) and `MS2130-CLEAN` place `link_state` at `0x40` and zero `0x48..0x49`, with `SP = 0x4B` (MS2131S is a separate codebase with `SP = 0x58`).
- In EEVblog and ezcap builds, `_DATA_GROUP_` grows to `0x3F` (`i2c_send_byte` locals at `0x3C..0x3F`) while `link_state` stays at `0x40`, showing `0x40` starts a new segment and `0x3D..0x3F` is a separate preceding segment.
- By LX51's size-sort rule, a 1-byte `i2c_half` in `lib` would land after all larger segments; sitting at `0x3D` below free bytes proves its segment is at least 2 bytes wide. Sizes `3+3+3+2+1` match link order and link both images byte-identically without a `D:0x3D` pin.

## Module-Boundary Evidence

- `?C_INITSEG` contains 14 module runs; equal-size code segment runs order 53 owner pairs (19 among fixed owners), with 53/53 agreeing and 0 contradicting.
- Across fixed module segments (`M_4754`, `M_8E08`, `M_E528`, `M_A4C6`, `M_CEAF`, `M_2F65`), no foreign module owns a byte inside another's private segment. Shared globals (`U`, descriptors `0x1B8F..0x1C9C`) are the exception: e.g., `0x12AE` in `U` is touched only by `M_A955`, but link order rules out `M_A955` owning `U`.
- Verified module assignments from RAM ownership (each built into its target module with `Com` segments aligned and every member matching):
  - `0xEFA0`, `0xED89` -> `M_2F65` (`hdmi_input.c`; must precede `sys_default_hdmi_video_config` or `0x33F2` diverges).
  - `0x9BEA` -> `M_mode_table` (sole user of 294-byte table at `0x194A`, second module in link order).
  - `0xDC83` -> `M_A4C6` (reads 1-byte `pll_slot`; requires C51 V9.56, under which all 28 `M_A4C6` rows match).
  - `0xA9DC`, `0xD4DF` -> `M_app_desc` (state initialised in first module's run beside USB descriptors; `M_D182` and `M_6DE9` both admitted).
  - `0xD617` -> `M_4754` (reads `0x0052..0x0054` inside `M_4754`'s `buf`).
  - `0xE96F` -> `M_housekeeping` (writes DATA `0x24..0x25`).
  - `0xED76` split out cleanly (`0xED89` in `M_2F65` orders the size-19 run).
- Cross-module globals (must be `extern`, not module-private): `0xC4D3` reads `M_9F33` gains (`0x10C0..0x10CF`) written by `M_2F65`; `0xEF2B` (`_edid_ram_load`) copies ROM EDID at code `0x002A` to `0x22F0..0x23EF` (otherwise used by `edid_task` in `M_2F65`); `usb_ep0_control.c` accesses `M_2F65` USB strings (`0x2014`, `0x2054`, `0x240A`, `0x264A`) and `M_254B`'s `0x116F`.

## Open Items

- Module owner of the USB descriptors (`0x1B8F..0x1C9C`: `M_D182`, `M_6DE9`, or a separate module).
- Owner of XDATA `0x1151..0x1156`.
