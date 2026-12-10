# Colour Path Diff: MS2131 (2023-12-16) vs MS2131 LIB V2.0.27 (2025-12-05)

Static disassembly comparison of two MS2131 firmware builds (no hardware execution):

- `ours`: MS2131 2023-12-16 build (matching decompilation target).
- `lib`: `MS2131_LIB_V2_0_27_Demo_GPIO0_PlugDetect_20251205_replaced_E158EDID.bin` (2025-12-05), distributed by the Sipeed NanoKVM-USB FAQ as a fix for "loop out reddish, capture greenish, on some BIOSes".

Instruction streams were aligned with call targets and XDATA RAM operands masked (1089 of 1385 functions are identical after relocation), paired with register constant reference counts and per-function disassembly diffs.

## Summary of Changes

Colour hardware programming is identical in both images: no colour register is added, removed, or written with a different constant. Four behavioural changes affect colour values, loop-out InfoFrames, and transmitter re-application:

1. **DVI input forces RGB**: `hdmi_info_fill` (`ours` `0x61A6`, `lib` `0x6601`).
2. **AVI PB4 (VIC) remap for VIC >= 64**: AVI InfoFrame sender (`ours` `0x67D7`, `lib` `0x67D8`).
3. **Transmitted mode saved after sink fallback**: `input_state_task` (`ours` `0x1CEB`, `0x1E8A`; `lib` `0x1E60`, `0x1FF8`).
4. **Transmitter re-applied on loop-out hotplug; `0xFB07` bits 1 and 2 moved**: `edid_task` (`ours` `0x6C02`, `0x6C25`, `0x6C41`, `0x1CF1` removed; `lib` `0x6164`, `0x6233`, `0x6187`, `0x61A3`).

Change 1 is the only modification that changes how the chip interprets input colour.

## Shared Colour Path

The HDMI receiver decodes the incoming AVI InfoFrame into two 32-bit registers matching CTA-861 field positions (confirmed by `0x6746`, which packs each field back into the same position for the loop-out AVI InfoFrame):

- `0xE3A4` (PB1..PB4): `[1:0]` S, `[6:5]` Y, `[13:12]` M, `[15:14]` C, `[19:18]` Q, `[22:20]` EC, `[30:24]` VIC.
- `0xE3A0` (`[31:24]` PB5): `[27:24]` PR, `[31:30]` YQ.
- `0xE360[28]`: set for a DVI source (INFERRED: its inverse is the HDMI flag, which the sink fallback clears for a DVI sink and `0xFB03` bit 0 carries).

Field readers are identical in both builds:

| Field | Expression | `ours` | `lib` |
|---|---|---|---|
| HDMI flag | `!(0xE360 >> 28 & 1)` | `0xEE2C` | `0xF0B3` |
| VIC | `(0xE3A4 >> 24) & 0x7F` | `0xEE3D` | `0xF0C4` |
| PR | `(0xE3A0 >> 24) & 0x0F` | `0xEF45` | `0xF1DB` |
| S | `0xE3A4 & 3` | `0xEFC4` | `0xF25A` |
| M | `(0xE3A4 >> 12) & 3` | `0xEF52` | `0xF1E8` |
| Y | `(0xE3A4 >> 5) & 3` | `0xEF5F` | `0xF1F5` |
| Colorimetry | `C`, or `EC + 3` when `C == 3` | `0xD45F` | `0xD6DD` |
| `Q \| (YQ << 4)` | inline in `hdmi_info_fill` | `0x61FE` | `0x6667` |

`hdmi_info_fill` (`ours` `0x6153`, `lib` `0x65AE`) writes these into the 20-byte `cur_mode` record (XDATA `0x1AAA` in `ours`, `0x1985` in `lib`): `+0` HDMI flag, `+1` VIC, `+2` pixel clock, `+4` PR, `+5` S, `+6` M, `+7` Y, `+8` deep colour, `+9` colorimetry code, `+0x0A` `Q | (YQ << 4)`.

Offset `+7` (`Y`) drives four identical consumers in both builds:

- `rx_color_mode_set(Y)` (`ours` `0xBF06`, `lib` `0xC0BE`): sets `0xE0B0` bit 15 for `Y` in `{2, 3}` and `0xE0B4` bit 15 for `Y` in `{1, 2}`. Called by `timing_apply` (`0xD7BF`/`0xDA3E`) on lock and `link_reapply` (`0xEB29`/`0xED9A`) on change.
- `input_colour_format_apply(Y, PR)` (`ours` `0x4288`, `lib` `0x42A4`, byte-identical after relocation): sets `0xF038` bit 1 = `(Y != 0)`. Below 2160 lines with `Y != 3`: `0xF039 = 0xA4, 0xA6, 0xA5` for `Y = 0, 1, 2` and `0xF030[5,1,0] = 0`. At 2160 lines or `Y == 3`: `0xF039 = 0xA4 | (Y != 0)`, `0xF030[5,1,0] = 1 | (Y == 1 ? 2 : 0) | (Y == 3 ? 0x20 : 0)`, and `0xF038` bit 5 set for the doubled line. Also sets `0xF03A[7:4] = PR` and pixel mux `0xF007[6:4]`.
- `csc_config(src_Y, tx_Y, PR)` (`ours` `0xCD82`, `lib` `0xD039`): sets `0xF03C[1:0] = swap(src_Y)` and `0xF03C[3:2] = swap(tx_Y)` via `csc_code` (`0xECBF`/`0xEF46`), which swaps 1 and 2 and maps 3 to 0; sets `0xF03D[7:3] = (PR << 4) | 8`, `0xF005` bit 5, and `0xF00D` bit 5. Configures loop-out colour format conversion codes only (no matrix coefficients).
- `hdmi_mode_apply(m)` (`ours` `0x95A5`, `lib` `0x95E9`): sets `0xFB03` bit 0 = DVI (`m[0] == 0`), `0xFB08[7:6] = Y` (or 0 when `Y == 1` with deep colour), `0xFB08[2:0]` = deep colour, then sends AVI, audio, and vendor InfoFrames.

**Sink fallback**: Identical in `input_state_task` (`ours` `0x1CC1` and `0x1E60`, `lib` `0x1E36` and `0x1FCE`). Clears `tx_Y`, colorimetry, and `Q` when the loop-out sink's CEA byte 3 (`active_rec.ycc`, XDATA `0x2006`) lacks YCbCr 4:4:4 (bit 5) for `Y == 2` or 4:2:2 (bit 4) for `Y == 1`, and clears the HDMI flag for a DVI sink.

**Quantisation range**: `Q` and `YQ` feed only the loop-out AVI InfoFrame (`PB3[3:2]`, `PB5[7:6]`) and the fallback zeroing. Neither build uses `Q` or `YQ` in the capture path or writes any capture register from them.

**Upstream EDID**: Both built-in EDIDs advertise YCbCr 4:4:4 and 4:2:2 (CEA byte 3 is `0x72` in `ours`, `0x70` in `lib`; bits 5:4 match, only native DTD count differs). Both default sink records (XDATA `0x22C8`) set `ycc = 0`, and `cta_block_filter` (`ours` `0x1A64`, `lib` `0x1BA0`) copies the sink's YCbCr bits into the patched EDID identically.

## Detailed Diffs

### Change 1: DVI Source Forces RGB

```text
ours 0x61A6                             lib 0x6601
LCALL 0xEF5F    ; (E3A4 >> 5) & 3       LCALL ?C?CLDPTR ; A = info[0] (HDMI flag)
LCALL 0x37A1                            JZ    0x6612
MOV   DPTR,#7                           LCALL 0xF1F5    ; (E3A4 >> 5) & 3
MOV   A,R7                              LCALL 0x3A41
LCALL ?C?CSTOPTR                        MOV   DPTR,#7
                                        MOV   A,R7
                                        SJMP  0x6619
                                 6612:  LCALL 0x3A41
                                        MOV   DPTR,#7
                                        CLR   A
                                 6619:  LCALL ?C?CSTOPTR
```

```c
/* ours */  info->y = rx_field_e3a4_5();
/* lib  */  info->y = info->hdmi ? rx_field_e3a4_5() : 0;
```

Only `Y` is gated; PR, colorimetry, and `Q` are still read from `0xE3A0` and `0xE3A4` for a DVI source. In `ours`, a DVI source passes whatever `Y` remains in `0xE3A4` to all four consumers (`0xE0B0`/`0xE0B4`, `0xF038`/`0xF039`, `0xF03C[1:0]`, `0xFB08[7:6]`).

### Change 2: Loop-Out AVI InfoFrame VIC Byte

```c
/* ours 0x67D7 */  PB4 = (VIC < 64) ? VIC : 0;
/* lib  0x67D8 */  PB4 = (VIC < 64) ? VIC : (VIC == 64) ? 1 : (VIC == 79) ? 4 : (VIC == 129) ? 16 : 0;
```

`VIC == 129` is unreachable because the reader masks VIC to 7 bits (`& 0x7F`) in both images. Everything else in the sender (`ours` `0x6746`, `lib` `0x6748`) is identical. These constants (`64`, `79`, `129`) are MacroSilicon's internal VESA mode IDs (see [host-driver.md](host-driver.md)). For colour, PB4 affects only the sink's default colorimetry when `C == 0`.

### Change 3: Transmitted Mode Saved After Sink Fallback

Both builds copy `cur_mode` to `last_mode_r` (XDATA `0x23F0`, 20 bytes; `?C?COPY` block `ours` `0x3123`, `lib` `0x2354`) immediately after `hdmi_info_fill`, passing the source `Y` as `csc_config`'s first argument (`ours` `0x1C61`, `0x1E30`; `lib` `0x1DCE`, `0x1F9E`). `lib` copies `cur_mode` to `last_mode_r` a second time after the sink fallback and DVI sink clear, right before `hdmi_mode_apply`, on both apply paths (`lib` `0x1E60`, `0x1FF8`), so `last_mode_r` stores the actual transmitted mode.

`ours` clears `0xFB07` bits 1 and 2 after `hdmi_mode_apply` on the lock path (`0x1CF1..0x1CFA` via `page_reg07_bit1_set` `0xED12` and `page_reg07_bit2_set` `0xED26`, their only call sites in `ours`). `lib` removes these calls from `input_state_task` and moves them to `edid_task` (Change 4); see [host-driver.md](host-driver.md) for `0xFB07` bit 1 as the HDMI TX video mute.

**Inferred side effect**: the change check compares the fresh record against `last_mode_r` (`Y` at `0x23F7`, colorimetry at `0x23F9`, `Q` at `0x23FA`). Whenever the sink fallback modified those fields in `lib`, every subsequent InfoFrame event (`vid_status & 0x0B000000`) sees a mismatch and re-runs the full re-apply including `link_reapply`'s receiver pulse.

### Change 4: Loop-Out Hotplug Re-Applies Transmitter

In `edid_task` (`ours` `0x6B5A`, `lib` `0x60C1`):

- **Sink absent for `0x46` ticks**:
  - `ours` (`0x6C41`): restores ROM EDID.
  - `lib` (`0x61A3`): calls `hd_tx_stop()` (`0xFD00` bits 0,2 off; `0xFD01` bits 0,1 off; `0xFD04` off), sets `0xFB07` bits 1 and 2 to 1, then restores ROM EDID.
- **Sink EDID settled (state -> 1)**:
  - `ours` (`0x6C02`, `0x6C25`): sets `edid_state = 1`, `unplug_ticks = 0x46`.
  - `lib` (`0x6164`, `0x6187` -> `0x6233`): calls `hdmi_mode_apply(&last_mode_r)`, clears `0xFB07` bits 1 and 2, then writes `edid_state = 1`, `unplug_ticks = 0x46`.

`lib` thus blanks the TX on unplug and replays the last transmitted mode (`0xFB03`, `0xFB08`, InfoFrames) on replug without waiting for source re-lock. `csc_config` (`0xF03C`) is not re-run there, so the converter retains the previous sink's setting.

## Non-Colour Changes in the Same Functions

- `input_state_task` (`lib` `0x1C9D`): adds a counter at XDATA `0x264A`; after repeated `rx_caps` bit 8 with `retry_count >= 5` (`ours` compares `0x19`), `0xCCDC` re-initialises the RX PHY (`0xE2C0 = 0x52` then `0x50`, preset write, PHY registers `0x32`, `0x52`, `0x72`).
- `input_state_task` (`lib` `0x2010..0x20C2`): updated audio clock arithmetic on `0xE390` and `0xE394`.
- `edid_task`: sink EDID read moved from the `0xFD8x` DDC master (`ours` `_ddc_read` `0x7B9D`) to bit-banged I2C (`lib` `0xB1DB`: start `0xEDE3` on `P0.0`/`P0.1` and `P1.0`/`P1.1`, half-period IDATA `0x3D` set to `15` by `0xF114`), retried once after `spin2(100)`. No `0xFD80..0xFD8D` constant remains in `lib`.
- `cta_block_filter` (`ours` `0x1528`, `lib` `0x156B`): adds short audio descriptor filtering and forces CEA byte 3 bit 6 (basic audio) on (`lib` `0x1BD1`).
- `out_enable_apply` (`ours` `0xE6BE`, `lib` `0xCC38`): pulses `0xE808` when output is disabled.

## Assessment of Change 1 Against the FAQ Symptom

- **For (HYPOTHESIS)**: RGB decoded as YCbCr turns dark areas green and light areas magenta (typical of dark BIOS screens), and the loop-out exhibits the inverse error via `0xF03C` (YCbCr in, RGB out) when the sink lacks YCbCr. A host sending YCbCr under an OS (invited by the EDID) and switching to plain DVI during BIOS reboot leaves `ours` reading a stale `Y` if `0xE3A4` retains its last AVI payload when InfoFrames stop. Read-only test: feed a YCbCr source then a DVI source and read `0xE360`, `0xE3A4`, `0xF038`, `0xF039`, `0xF03C`.
- **Against**: the 4K image linked by the same FAQ (`MS2131S_XSKJ001_20260205_1019`) stores `Y` unconditionally (`hdmi_info_fill` `0x835D`, Y reader `0x9CA6`), and neither the DVI gate nor the VIC remap appears in any other surveyed image.

## Implied Register and Struct Corrections

- `0xE3A0` and `0xE3A4` are the received AVI InfoFrame registers, not audio channel status: `0xEE3D` (`audio_cs_byte3`) is VIC; in `struct hdmi_info`, `ch_count` is PR, `e3a4_1_0` is S, `e3a4_13_12` is M, `e3a4_6_5` is Y, `e3a4_19_18` is `Q | (YQ << 4)`, `no_signal` is the HDMI flag; in `struct vid_mode`, `geom` is the HDMI flag, `fmt` is PR, `link` is Y, `attr09` is colorimetry, `attr0a` is `Q`; in `scaler_input_stage.c`, `in_mode.depth` is PR.
- `COLOR_FMT` (`0xE0B1` bit 7, i.e. `0xE0B0` bit 15) is set by `rx_color_mode_set` for `Y == 2` (4:4:4) as well as `Y == 3` (4:2:0).
