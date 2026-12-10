# MS2131S Audio Routing and Microphone Path

Static analysis of S-series and non-S firmware images combined with live register dumps and the OrCAD reference schematic.

Surveyed firmware targets (`b1:` denotes bank 1 code address, file offset `0x10030 + addr - 0x8000`):

- `z6`: `MS2131S_ZNXC006_CJC8988_0xE0_RGBLed_Audio48K_Logo_20260521_1410`
- `z4`: `Guermok_MS2131S_ZNXC004_CJC8988_0xE0_RGBLed_Audio48K_Logo_20251219_1028`
- `xs`: `MS2131S_XSKJ001_20260205_1019`
- `oem`: live bench MS2131S flash backup (CJC8988 codec)
- `30s`: live bench MS2130S flash backup
- `ours` / `lib`: non-S MS2131 2023-12-16 and `MS2131_LIB_V2_0_27`

## Summary

| Build | (a) USB Audio Capture | (b) HDMI TX Loop-Out | (c) I2S Out (Headphone) |
|---|---|---|---|
| `ZNXC006`, `ZNXC004` | Codec ADC summed with HDMI: always if codec is on `I2SIN_SD1`; only while `P0.6` is low if on `I2SIN_SD0` | No | No (HDMI only) |
| `XSKJ001` | `SD0` and `SD1` both summed with HDMI (silent if no ADC fitted) | No | Reset default: capture mix |
| `oem` (live MS2131S) | Same as ZNXC (same table entry and `P0.6` detect) | No | Capture mix, mic included (registers read back; audio not listened to) |

Confidence: (a) routing HIGH, board pin wiring MEDIUM outside the reference design; (b) HIGH that nothing mixes into HD TX, MEDIUM-HIGH that loop-out carries HD RX only; (c) HIGH for ZNXC, MEDIUM for XSKJ (relies on reset default measured on `oem`).

`MIX2` (which sums the microphone with HDMI audio) feeds only `MUX4` and therefore only USB Audio IN and `MIX3`. HDMI TX takes its audio from a separate 3-way selector (`ASRC1`, `ASRC2`, `HD RX`) with no mixer, and no surveyed build writes that selector.

## 1. Datasheet Audio Block Diagram

Traced from `MS2131S_datasheet_CN.pdf` p. 7 (600 dpi; dots = joins, crossings without dots = no join):

```text
I2SIN1/2/3   -> fans out to MUX1, MUX2, MUX3 (any input to any path)
MUX1 -> ASRC1 -> Channel&data convert in 1 ; -> HD TX (2ch)         (not to MIX1)
MUX2 -> ASRC2 -> Channel&data convert in 2 ; -> MIX1 A ; -> HD TX (2ch)
MUX3 -> ASRC3 -> Channel&data convert in 3 ; -> MIX1 B
Channel&data convert (2/4/6ch) -> MUX4 in 0
MIX1 -> MIX2 A
HD RX (8) -> SPDIFOUT (2) ; -> "8 to 2 mix" -> "6" -> HD TX (6ch) ; -> ASRC(HD) -> 2
ASRC(HD) -> MIX2 B ; -> MUX4 in 2 ; -> MUX5 in 0
MIX2 -> MUX4 in 1
MUX4 (6) -> AUD_LIMIT -> USB Audio IN ; -> MIX3 A
USB Audio OUT -> AUD_BUF -> MIX3 B ; -> MUX5 in 2
MIX3 -> MUX5 in 1
MUX5 -> Channel convert -> I2SOUT1, I2SOUT2, I2SOUT3 (one bus)
```

- `MIX1` accepts only `ASRC2` and `ASRC3`.
- I2S reaches USB IN either mixed (`MUX2`/`MUX3` -> `MIX1` -> `MIX2`) or raw (`Channel&data convert`).
- `HD TX` has three inputs and no mixer; I2S out is fed solely by `MUX5`.
- Diagram quirks: the `ASRC(HD) -> MUX4` arrow points down (drawing error); widths around `ASRC(HD)` read 6 in / 2 out / 6 into `MUX4` and `MUX5`; `HD TX` shows `2+2+6` in and `8` out, settled as a 3-way selector by the firmware (Section 3).
- On the non-S MS2131 (FOSDEM datasheet p. 6), `HD TX` is fed from `HDMI RX` only.

## 2. Routing Registers (`0xD284..0xD28E`)

| Register | Field | Encoding |
|---|---|---|
| `0xD284`/`0xD285` | `MIX1` | `[n] = 0x08` pass one input (`[n+1] = 0x00` input A, `0xFF` input B); `[n] = 0x09` sum both |
| `0xD286`/`0xD287` | `MIX2` | same |
| `0xD288`/`0xD289` | `MIX3` | same |
| `0xD28D[2:1]` | `MUX1` | `0 = I2SIN1`, `1 = I2SIN2`, `2 = I2SIN3` |
| `0xD28D[4:3]` | `MUX2` | same |
| `0xD28D[6:5]` | `MUX3` | same |
| `0xD28E[1:0]` | `MUX4` | `0 = Channel&data convert`, `1 = MIX2`, `2 = HD RX direct` |
| `0xD28E[3:2]` | `MUX5` | `0 = HD RX`, `1 = MIX3`, `2 = USB OUT` (value `2` also sets `0xF01F.6`, clears `0xF016.7`) |
| `0xD28E[5:4]` | `HD TX` | `0 = ASRC1`, `1 = ASRC2`, `2 = HD RX` (value `2` sets `0xF065.3`, others clear it) |

Verification of this map:

1. **Non-S twin**: `ours` `0x7EA8` applies the vendor `audio_route_t` config (`R7` `1..7` = `mix3_mode` bitmask `HDMI RX = 1`, `I2S1 = 2`, `I2S2 = 4`; `R7` `9..12` = `i2s1_mode`: `9` HDMI RX, `10` MIX3 & USB OUT, `11` MIX3, `12` USB OUT). Helper `0xB6DA` writes `0xF0A0..0xF0A3`:

   | `mix3_mode` | Writes (`0xF0A0..0xF0A3`) | Sources |
   |---|---|---|
   | 1 | `F0A2=8, F0A3=FF` | HDMI only |
   | 2 | `F0A0=8, F0A1=00, F0A2=8, F0A3=00` | I2S1 only |
   | 3 | `F0A0=8, F0A1=00, F0A2=9` | I2S1 + HDMI |
   | 4 | `F0A0=8, F0A1=FF, F0A2=8, F0A3=00` | I2S2 only |
   | 5 | `F0A0=8, F0A1=FF, F0A2=9` | I2S2 + HDMI |
   | 6 | `F0A0=9, F0A2=8, F0A3=00` | I2S1 + I2S2 |
   | 7 | `F0A0=9, F0A2=9` | I2S1 + I2S2 + HDMI |

   S images carry these exact seven cases with `0xF0A0..0xF0A3` replaced by `0xD284..0xD287` (`z6 b1:0xD3B3`, `z4 b1:0xBC0B`, `xs b1:0xD717`, `oem b1:0xB868`).
2. **12-bit mux writer**: one routine (`z6 b1:0xD47A`, `z4 b1:0xBA17`, `xs b1:0xD8AD`, `oem b1:0xB930`) writes all six 2-bit fields from a 12-bit word (`3` = leave unchanged). Every mixing entry sets `MUX4 = 1`; the two entries using `MUX1` set `MUX4 = 0` (`ASRC1` cannot reach `MIX1`); HDMI-only sets `MUX4 = 2` with no mixer writes; every `MIX3` write pairs with `MUX5 = 1`.
3. **MS2130S**: has no I2S pins and writes only `0xD28E[1:0] = 2` (`30s b1:0xBE88`, `z8 b1:0xB5A1`), routing HDMI directly to USB.
4. **Live silicon dumps**: match Section 5.

## 3. S Route Applier

`MAIN` populates a 5-byte record at XDATA `0x1B88` and invokes the route applier (`z6 b1:0xBED7` via thunk `0x02AC`). The applier first runs S audio bring-up (`0xDC9A`: `0xD280.0`, `0xD281.0`, `0xD292 = 0xFF`; `0xD6A8`: `0xD090..0xD0AC` audio serial port at 48 kHz / 12.288 MHz, `0xD096 = 0x21`), then dispatches each byte:

| Byte | Purpose | `z6` | `z4` | `xs` | `oem` |
|---|---|---|---|---|---|
| `[0]` | Capture source | `b1:0xD5F5` | `b1:0xBB4C` | `b1:0xD664` | `b1:0xBAAB` |
| `[1]` | I2S out source | `b1:0xD5AF` | `b1:0xB9DD` | `b1:0xD601` | `b1:0xBA65` |
| `[2]` | HD TX source | `b1:0xD45A` | `b1:0xB988` | `b1:0xD5AA` | `b1:0xB90F` |
| `[3]` | `0xF065.4 = ([3] != 0)` | -- | -- | -- | -- |
| `[4]` | `0xF015.2 = ([4] == 0)` | -- | -- | -- | -- |

Capture source table `[0]` (13 entries; 12-bit mux word plus `MIX1`/`MIX2` mode from XDATA `0x1B90[2:0]`; entries `8..12` also set `MUX4 = 1`):

| Entry | Mux and Mixer Programming | Sources |
|---|---|---|
| 0 | `MUX4=2` | HDMI only |
| 1 | `MUX1=I2SIN1, MUX4=0` | I2SIN1 raw |
| 2 | `MUX2=I2SIN2, MUX4=1, mix 2` | I2SIN2 |
| 3 | `MUX3=I2SIN3, MUX4=1, mix 4` | I2SIN3 |
| 4 | `MUX2=I2SIN2, MUX3=I2SIN3, MUX4=1, mix 6` | I2SIN2 + I2SIN3 |
| 5 | `MUX1..3=I2SIN1..3, MUX4=0` | Three inputs as 6ch |
| 6 | `MUX2=I2SIN2, MUX4=1, mix 3` | I2SIN2 + HDMI |
| 7 | `MUX3=I2SIN3, MUX4=1, mix 5` | I2SIN3 + HDMI |
| 8 | `MUX2=I2SIN2, MUX3=I2SIN3, mix 7` | I2SIN2 + I2SIN3 + HDMI |
| 9 | `MUX2=I2SIN2, MUX3=I2SIN1, mix 6` | I2SIN2 + I2SIN1 |
| 10 | `MUX2=I2SIN1, MUX3=I2SIN3, mix 6` | I2SIN1 + I2SIN3 |
| 11 | `MUX2=I2SIN2, MUX3=I2SIN1, mix 7` | I2SIN2 + I2SIN1 + HDMI |
| 12 | `MUX2=I2SIN1, MUX3=I2SIN3, mix 7` | I2SIN1 + I2SIN3 + HDMI |

- **`[1]` (I2S out)**: `1, 2 -> MUX5 = 0` (HDMI); `3, 4 -> MUX5 = 2` (USB OUT); `5 -> MUX5 = 1, MIX3 = sum`; `6 -> MUX5 = 1, MIX3 = A only`; other values do nothing.
- **`[2]` (HD TX)**: `1 -> TX = 0, 0xF065.3 = 0`; `2 -> TX = 1, MUX2 = I2SIN2, 0xF065.3 = 0`; `3 -> TX = 2, 0xF065.3 = 1`; other values do nothing. Case 2 forcing `MUX2 = I2SIN2` confirms TX value 1 is `ASRC2`.

No other code writes `0xD284..0xD28E` in any of the four MS2131S images.

## 4. Per-Build Configuration

| Build | `MAIN` Site | Record `[0..4]` | `[0]` Capture | `[1]` I2S Out | `[2]` HD TX |
|---|---|---|---|---|---|
| `z6` | `0x325C` | `6 1 0 0 0` | `I2SIN2 + HDMI` | HDMI | none |
| `z4` | `0x39BA` | `6 1 0 0 0` | `I2SIN2 + HDMI` | HDMI | none |
| `xs` | `0x2A0B` | `0B 0 0 1 0` | `I2SIN2 + I2SIN1 + HDMI` | none | none |
| `oem` | `0x328E` | `6 0 0 0 0` | `I2SIN2 + HDMI` | none | none |

- **Mic-jack plug detect (`P0.6`)**: `z6` (`0x37FB`), `z4` (`0x47FE`), and `oem` (`0x3806`) poll `P0.6` in the main loop. High selects entry `6`; low for 20 consecutive polls selects entry `11` (adding `I2SIN1`). Previous-state bit `0x0A` (`21.2`) initialises to `1`, matching `MAIN`'s entry `6`. This mirrors the non-S plug detect (`ours` `0xD4DF` on `P2.6`, switching `mix3_mode` 5 vs 7). `xs` has no poll and drives `P0.6` as an output.
- **Codec clock enable**: codec builds clear `0xD2A1` bit 2 (`&= ~0x04`) right before codec init (`z6` `0x3270`, `z4` `0x39CE`, `oem` `0x32A1`); `xs` leaves it set. HYPOTHESIS: MCLK or I2S clock output enable for the external codec.
- **XSKJ click-free switch**: `xs` `b1:0xD4B3` and `b1:0xD4FF` zero `0xD294`/`0xD296`, toggle `0xD28F.4` and `0xF00A.2` based on USB audio format state, then restore `0xD294`/`0xD296 = 0x80`.

## 5. Live Register Readings

Live bench MS2131S (`oem` build, idle, `P0.6` high):

```text
0xD284..0xD289: 08 00 09 00 08 00    MIX1 = ASRC2, MIX2 = sum, MIX3 = A (capture)
0xD28D:         08                   MUX1=I2SIN1, MUX2=I2SIN2, MUX3=I2SIN1
0xD28E:         25                   MUX4=MIX2, MUX5=MIX3, TX=2 (HD RX)
0xD2A1:         20                   bit 2 cleared
0xF065:         08                   F065.3 set, F065.4 clear
```

This matches entry `6` exactly. Because `oem` leaves `[1]` and `[2]` unwritten, `MUX5 = 1`, `MIX3 = 08/00`, `TX = 2`, and `0xF065.3 = 1` are MS2131S reset defaults, so `oem` routes the capture mix (including mic) to headphone out.

Live MS2130S: `0xD284..0xD28D = 00`, `0xD28E = 02`, `0xD2A1 = 24`. Reset defaults differ from MS2131S in `0xD288` and `0xD28E[5:2]`.

Live non-S parts:

- MS2131 (`ours`): `0xF0A0..0xF0A6 = 08 FF 09 FF 08 00 01` (`mix3_mode = 5`, `i2s1_mode = 9`), matching `MAIN` (`0x5528` `R7=5`, `0x552D` `R7=9`).
- MS2130: `0xF0A0..0xF0A6 = 09 80 08 FF 08 00 00` (reset defaults: HDMI only to USB).

## 6. External Codec and Reference Board Wiring

The 29-entry CJC8988 init table decoded against the CJC8988 register map:

- `R0`/`R1 = 0x123`: PGA unmuted, `+9 dB`.
- `R32`/`R33 = 0x050`: `LINPUT2`/`RINPUT2`, mic boost `+13 dB`.
- `R21`/`R22 = 0x1C3`: ADC `0 dB`.
- `R24 = 0x000`: `ADCDAT` driven.
- `R25 = 0x17C`: VREF, `AINL`/`R`, `ADCL`/`R` enabled.
- `R7 = 0x00A`: I2S, 24-bit, slave.
- `R34..R37`: `LD2LO=1`, `RD2RO=1`, `LI2LO=RI2LO=LI2RO=RI2RO=0` (DAC only to outputs, no analog bypass).
- `R26 = 0x1F8`: DACs, `OUT1`, `OUT2` enabled.

Because analog bypass is off, the microphone reaches headphone out only through `MUX5`. Retail boards also fit a CJC5340 line ADC (no control bus).

Netlist extracted from the vendor OrCAD DSN reference design (MS2131S USB-A CJC8988 audio board):

- `I2SIN_SD0` -> `U8.6` (`ADCDAT`): CJC8988, `LINPUT2`/`RINPUT2` from mic jack.
- `I2SIN_SD1` -> `U11.4` (`SDOUT`): ES7240 line ADC (retail CJC5340 slot), `AINL`/`AINR`.
- `I2SOUT_SD0` -> `U8.4` (`DACDAT`): CJC8988 `LOUT1`/`ROUT1` to line-out jack.
- `I2SOUT_SD1` -> `U14.2` (`SD`): MS7124 speaker output.
- `SCLK`, `WS`: ADC and DAC clocks joined by `R147`/`R148`; `MCLK` routed to all three parts.
- CJC8988 `SDIN`/`SCLK`: routed through `R144`/`R145` to `GPIO3`/`GPIO4` (SPI flash `SCLK`/`MOSI`).
- `GPIO14`: routed through `R20` to mic jack detect contact (`Audio_DET`), pulled up to `ADC_3V3D_1` by `R21` (plug pulls low).

Datasheet pins are 0-based (`I2SIN_SD0`), while route tables are 1-based (`I2SIN1`), so on the reference design `I2SIN1` is the microphone and `I2SIN2` is line-in: codec builds capture line-in + HDMI always (entry `6`) and add the microphone (entry `11`) when the mic jack pulls `GPIO14`/`P0.6` low.

## 7. HDMI TX Audio Path

`z6` bank 0 `0x836C` is the S counterpart of `ours` `0x95A5`: it configures the TX PHY via the `0xFDE0` serial master (`0xA6E5` fixed words, `0xA73B` TMDS-clock-keyed words), sets `0xFD01`/`0xFD02`/`0xFB30` format (`0x8218`) and `0xFB31` sample-rate code (`0x82C0`), and sends InfoFrames using TX page base XDATA `0x1061` and the received mode/audio record at `0x1BD3`. It never writes any `0xD28x` register.

## 8. Open Items and Hardware Checks

- Whether retail ZNXC and `oem` boards match the OrCAD reference wiring for `I2SIN_SD0`/`SD1` and `GPIO14` (`P0.6`).
- Whether `XSKJ001` boards fit any I2S ADC and whether unused `SD` pins are pulled or floating.
- Undecoded registers: `0xD2A1.2`, `0xD280..0xD282`, `0xD290..0xD29A` (`0x80` at reset; `0xD292 = 0xFF` after bring-up).

Read-only HID verification (report ID 1 at SS/HS):

- Read `0xD284..0xD289`, `0xD28D`, `0xD28E`, `0xD2A1` on a ZNXC unit (expected `08 00 09 00 xx xx`, `08`, `x1` with `0xD28E[3:2] = 00`). Insert/remove each jack and re-read `0xD284`: `08` = entry 6, `09` = entry 11. Repeat on `345f:2133`.
- Functional check with silent HDMI input and live mic: expect mic on USB capture, silent on loop-out TV, silent on ZNXC headphone, present on `oem` headphone.

## 9. Related Corrections

See [corrections.md](corrections.md) for the superseded non-S audio claims (`0x7EA8` / `0xF0A0..0xF0A6` mixer vs pads; `0x7863` reached only by unused `i2s1_mode` 10/12 and selector 8/15; bit-banged I2C `0x20` = LK621 ADC; S I2S bring-up at `z6 b1:0xD6A8`).
