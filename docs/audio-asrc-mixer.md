# Audio Pipeline, ASRC, Mixer Matrix, and External Codecs

Hardware and firmware reference for HDMI RX Audio Clock Recovery (ACR), the audio clock
divider and AUPLL (`0xFC00..0xFC3B`), the audio serial port (`0xD090..0xD0AC`), the non-S
mixer (`0xF0A0..0xF0A6`), the S-series ASRC and routing matrix (`0xD280..0xD2A7`), and
external I2C codecs (`0x20` on non-S `ms2131`, CJC8988 `0x34` on S `b31s`/`z6`).

Evidence tags: `MEASURED`, `PROVEN`, `INFERRED`, `UNVERIFIED`, `CONTRADICTED`.

---

## 1. Audio Architecture and Variant Matrix

| Feature | `ms2131` | `lib2027` | `b31s` | `b30s` | `z6` |
|---|---|---|---|---|---|
| HDMI RX ACR & FIFO (`0xE240..0xE3C8`) | Yes | Yes | Yes | Yes | Yes |
| `hdmirx_audio_config` return | Snapped Hz | Measured 100 Hz units | Measured 100 Hz units | Measured 100 Hz units | Measured 100 Hz units |
| Audio clock div & AUPLL (`0xFC00..0xFC3B`) | Yes | Yes | Yes (`+ 0xFC07[5]` clear) | Yes (`+ 0xFC07[5]` clear) | Yes (`+ 0xFC07[5]` clear) |
| Audio clock block (`0xF0B0..0xF0BB`) | `0xF0B0..0xF0B8` | `0xF0B0..0xF0B8` | `0xF0B0..0xF0BB`, `AUD_CTRL[4]=1` | `0xF0B0..0xF0BB`, `AUD_CTRL[4]=1` | `0xF0B0..0xF0BB`, `AUD_CTRL[5:4]=0` |
| Audio serial port (`0xD090..0xD0AC`) | Dead code (20-row table `0xF31E`) | Live at boot (`audio_route_8_set`, table `0xF5BD`) | Live boot init + `audio_out_apply` | Omitted (`UAC_MUTE` `0xD09D` only) | Live boot init + `audio_out_apply` |
| Routing / mixer block | `0xF0A0..0xF0A6` (`mix3=5`, `i2s1=9`) | `0xF0A0..0xF0A6` (`mix3=7`, `i2s1=11`) | `0xD280..0xD2A7` (`{6,0,0,0,0}`) | `0xD28E[1:0]=2`, `0xD2A2/A4/A6` | `0xD280..0xD2A7` (`{6,1,0,0,0}`) |
| Rate shadow (`0xF841..0xF847`) | Live (48000/`fs`, 192000) | Fixed 1500 / 192000 | Removed | Removed | Removed |
| S rate presets (`0xF025..27`, `0xF084..86`) | `0xF084..86` only (`audio_init(0)`) | Same as `ms2131` | `audio_in_rate_set` (48k/96k/192k) | `audio_in_rate_set` (48k/96k/192k) | `audio_in_rate_set` (48k/96k/192k) |
| UAC IN alts (EP `0x82`) | 1 alt (48k/16b/2ch, sync `0x0D`) | 1 alt (48k/16b/2ch, async `0x05`) | 3 alts (96k24b2c, 48k16b2c, 48k16b6c) | 3 alts (same as `b31s`) | 1 alt (48k/16b/2ch, async `0x05`) |
| UAC OUT (`audio_out_apply`, EP `0x02`) | None | None | Linked (`if_as_out=0xFF`; 48k2c/6c, 96k2c) | Omitted | Linked (`if_as_out=0xFF`; 48k2c/6c, 96k2c) |
| External codec I2C (`P2.3`/`P2.4`) | `0x20` (24 pairs; `UNVERIFIED`: part) | Omitted | CJC8988 `0x34` (29 pairs, ramp `0xE8`) | Omitted | CJC8988 `0x34` (29 pairs, ramp `0xE0`) |
| Mic jack detect | `P2.6` (`mix3_mode` 7 vs 5) | `P2.6` (`mix3_mode` 7 vs 5) | `P0.6` (route 11 vs 6) | None | `P0.6` (route 11 vs 6) |
| Mute control | Direct `AUD_CTRL[2]` | Direct `AUD_CTRL[2]` | Direct `AUD_CTRL[2]` | Direct `AUD_CTRL[2]` | Shadow `aud_mute_req` (`X:1ED0`) |

### 1.1 S-Series Internal Audio Routing Topology (`PROVEN`)

Traced from the MS2131S audio block diagram and corroborated by all four S route tables
(`docs/notes/audio-routing.md`):

```text
I2SIN1 (SD0, mic)  --+--> MUX1 (D28D[2:1]) -> ASRC1 -+-> Ch&Data Conv (in 1) --> MUX4 in 0
I2SIN2 (SD1, line) --+--> MUX2 (D28D[4:3]) -> ASRC2 -+-> MIX1 A (D284/D285)   \
I2SIN3 (SD2)       --+--> MUX3 (D28D[6:5]) -> ASRC3 -+-> MIX1 B                +-> HD TX sel
                                                                                   (D28E[5:4]:
HD RX (8ch) --+--> SPDIFOUT (2ch)                                                  0=ASRC1,
              +--> 8-to-2 mix (6ch) ---------------------------------------------> 1=ASRC2,
              +--> ASRC(HD) --+--> MIX2 B (D286/D287)                              2=HD RX)
                              +--> MUX4 in 2 (D28E[1:0] = 2, HD RX direct)
                              +--> MUX5 in 0 (D28E[3:2] = 0, HD RX to I2S OUT)

MIX1 ---> MIX2 A ---> MIX2 ---> MUX4 in 1 (D28E[1:0] = 1, mixed capture)
MUX4 ---> AUD_LIMIT -+-> USB Audio IN (EP 0x82)
                     +-> MIX3 A (D288/D289)
USB Audio OUT (EP 0x02) -> AUD_BUF -+-> MIX3 B
                                    +-> MUX5 in 2 (D28E[3:2] = 2)
MIX3 ---> MUX5 in 1 (D28E[3:2] = 1)
MUX5 ---> Channel Convert -> I2SOUT1/2/3 (headphone / speaker bus)
```

Key architectural consequences (`PROVEN`, `docs/notes/audio-routing.md`):
- `MIX1` accepts only `ASRC2` and `ASRC3` (`ASRC1` has no mixer path; it feeds `Ch&Data Conv`
  and `HD TX` input 0).
- `MIX2` feeds only `MUX4` (USB Audio IN and `MIX3`). Nothing mixes external I2S/mic into
  HDMI TX loop-out: `HD TX` is a pure 3-way selector (0=`ASRC1`, 1=`ASRC2`, 2=`HD RX`).

---

## 2. HDMI RX ACR and IEC 60958-3 Rate Snapping

HDMI RX audio recovery uses the Synopsys DWC / MS7200 register set at `0xE240..0xE3C8`
(`PROVEN`, `src/ms2131/audio_clock.c:L76-L188`, `src/ms2131s/ms7200.c:L53-L68`,
`src/ms2131s/ms7200.c:L243-L269`):

1. `hdmirx_audio_config(clk_change, tmds_clk)` holds the RX audio FIFO in reset via
   `hdmi_rx_audio_fifo_reset(1)` (`AUD_FIFO_CTRL` `0xE240[0] = 1` and `0xFC3B[0] = 0`).
2. When `clk_change` is set, `hdmi_rx_audio_config(tmds_clk)` reads 20-bit `PDEC_ACR_CTS`
   (`0xE390`) and `PDEC_ACR_N` (`0xE394`), computes sample rate in 100 Hz units, and programs
   `audio_clk_div_config(rate, wide)` (`0xFC00..0xFC10`). On invalid ACR it falls back to
   `audio_clk_div_config(4800, 1)` and clears `0xFC01[4]`.
3. After `spin2(1)`, the FIFO reset is released (`hdmi_rx_audio_fifo_reset(0)`).
4. The measured 100 Hz rate `fs` is classified into `iec958_fs_code` (IEC 60958-3 channel
   status byte 3 bits `[27:24]`). On `ms2131`, `fs` is also snapped to exact Hz; `lib2027`,
   `b31s`, `b30s`, and `z6` return the unsnapped 100 Hz value (`PROVEN`,
   `src/ms2131/audio_clock.c:L122-L188`, `src/ms2131s/ms7200.c:L236-L269`).

| Threshold (`fs` in 100 Hz units) | Snapped Rate (`ms2131`) | `iec958_fs_code` |
|---|---:|---:|
| `fs < 376` | 32,000 Hz | `0x03` |
| `376 <= fs < 460` | 44,100 Hz | `0x00` |
| `460 <= fs < 622` | 48,000 Hz | `0x02` |
| `622 <= fs < 919` | 88,200 Hz | `0x08` |
| `919 <= fs < 1243` | 96,000 Hz | `0x0A` |
| `1243 <= fs < 1839` | 176,400 Hz | `0x0C` |
| `fs >= 1839` | 192,000 Hz | `0x0E` |

On `b31s`/`b30s`/`z6`, `hdmirx_init` adds a trailing `hdmi_rx_controller_reset(0x10UL)`
(`HDMI_RX_CTRL_AUD`) after `clock_rate_apply` (`PROVEN`, `src/ms2131s/ms7200.c:L89-L101`).

`MEASURED` (P4 on live MS2131S 1080p60 + 48 kHz HDMI PCM): `PDEC_ACR_CTS` (`0xE390`) = 148500
(`0x24414`), `PDEC_ACR_N` (`0xE394`) = 6144 (`0x1800`), giving
`148,530,402 * 6144 / (128 * 148,500) = 48,009 Hz -> 48,000 Hz` (`iec958_fs_code = 0x02`), with
`PDEC_AUD_STS` (`0xE364`) = `0x00000081` (bits 7 and 0) and `AUD_FIFO_STS` (`0xE27C`) = `0x06`.
After HDMI audio stops, `PDEC_ACR_N` and `PDEC_ACR_CTS` remain latched across subsequent mode
changes while `0xE364` drops to `0x00000001` (bit 7 = 0) and `0xE27C` drops to `0x00`; host tools
must gate active audio rate decoding on `0xE364[7]` and `0xE27C[4:0]`.

---

## 3. Audio Clock Divider and AUPLL (`0xFC00..0xFC3B`)

Identical layout on non-S and S (`MEASURED` on live non-S and S dumps,
`docs/notes/register-naming.md`, `src/ms2131/hdmi_rx_phy.c:L958-L1010`,
`src/ms2131s/ms7200_drv_hdmi_rx.c:L1643-L1697`).

### 3.1 Audio Clock Generator (`0xFC00..0xFC16`)

`audio_clk_div_config(rate, x2)` receives `rate = acr_rate * 256 / 100` (256*fs in 10 kHz
units, e.g. 1228 for 48 kHz; fallback `AUDIO_RATE_FALLBACK = 4800` = 48.00 MHz,
`src/ms2131s/ms7200_drv_hdmi_rx.c:L944-L952`) and accepts `400 <= rate <= 34000`:

1. `n = (unsigned char)(200000 / rate)` (8-bit quotient wraps for `400 <= rate <= 781`, `PROVEN`).
2. Clamp `n` and select `0xFC05` (`fifo_sel`):
   - `n >= 0x80` -> `n = 0x80`, `fifo_sel = 6`
   - `n >= 0x40` -> `n = 0x40`, `fifo_sel = 5`
   - else -> `n = 0x20`, `fifo_sel = 4` (observed live with signal: `0x04`)
3. `pkt_size = n * 2 * (x2 ? 1 : 2)` selects `0xFC00[7:4]` (`burst_sel`):
   `0x100 -> 6`, `0x80 -> 3`, `0x40 -> 1` (observed live: `0x10`). Bug: `pkt_size == 0x200`
   (`n = 0x80`, `x2 = 0`) hits `default:` leaving `burst_sel` uninitialized (`PROVEN`,
   `docs/notes/register-naming.md`).
4. Programming sequence:
   - `0xFC01 &= ~0x40` (non-S and S C source; reset `0x44`)
   - `0xFC00 |= 0x07` (hold bits `[2:0] = 7`, reset `0x37`)
   - `0xF063 &= ~0x04`; `0xFC01 &= ~0x02`
   - `0xFC08 = (u8)pkt_size` (reset `0x27`, live `0x40`); `0xFC00[7:4] = burst_sel`
   - `0xFC03 = 0x20` (reset `0x24`); `0xFC05 = fifo_sel` (reset `0x02`)
   - **S-only**: `0xFC07 &= ~0x20` (`PROVEN`, `src/ms2131s/ms7200_drv_hdmi_rx.c:L1690`)
   - `0xFC0F = 0` (reset `0x03`); `0xFC00 &= ~0x07`; `delay_units(10)`
   - `0xF063 |= 0x14`; `0xFC01 |= 0x02` (live `0x06`); `0xFC10 = 1` (possible self-clearing strobe,
     `UNVERIFIED`: reads 0 in one 720p dump, 1 in six others)
5. Status register `0xFC16` (R/O, reset `0x00`, locked `0x07`): `input_state_task` polls `== 7`
   on `ms2131` and `(val & 0x03) == 3` on `lib2027` and S; after `0x32` (50) failed polls it
   pulses `0xF063[4]` low then high (`PROVEN`, `docs/notes/register-naming.md`).

### 3.2 AUPLL (`0xFC17..0xFC3B`)

Maps to MS7200 SDK `AUPLL_REGBASE 0x0400 -> 0xFC17` (`+0xF817`) for offsets `+0x0A..+0x23`
(`MEASURED`, `docs/notes/register-naming.md`, `src/ms2131/hdmi_input_regs.c:L40-L53`,
`src/ms2131s/hdmi_tx_ddc.c:L1152-L1166`):

- `stream_start()` writes `AUPLL_UPD_TIMER_L` (`0xFC22 = 0x00`), `AUPLL_UPD_TIMER_M`
  (`0xFC23 = 0x03`, matching SDK `0x0300`), `AUPLL_CFG_COEF` (`0xFC21 = 0x0A`), clears
  `0xFC3B[0]`, sets `0xF061[2]`, `0xF063[1]`, and `0xF061[3]`.
- `0xFC25..0xFC32` read seven LE16 threshold words `TH1..TH7 = 0x0040, 0x0080, 0x00EA, 0x0100,
  0x0116, 0x0180, 0x01C0` at reset; `0xFC33..0xFC3A` read `0B 0A 09 05 05 09 0A 0B`
  (`STEP4..1` INC and `STEP1..4` DEC, `MEASURED`).
- `0xFC3B` bit 0 is toggled as `!hold` by `hdmi_rx_audio_fifo_reset` (reset `0x02`, live `0x03`;
  offset `+0x24` is SDK `M_VAL`, not `CFG_CTRL`, so it carries no SDK macro name).

---

## 4. Audio Serial Port (`0xD090..0xD0AC`) and Non-S Audio Path

### 4.1 Audio Serial Port (`0xD090..0xD0AC`)

Present on silicon in both MS2131 and MS2131S (`MEASURED` on live MS2131S idle dump; absent from
MS2130 and MS2130S firmware, `docs/notes/register-naming.md`):

- **On non-S `ms2131`**: `audio_serial_port_apply` (`src/ms2131/audio_serial_port.c:L113-L150`)
  and its 20-record rate table `aud_rate_table` (`CODE 0xF31E`,
  `src/ms2131/audio_serial_port.c:L76-L87`, covering 32..192 kHz at 64*fs BCLK and 8 standard
  MCLKs 8.192..49.152 MHz, with a 400 Hz vendor typo `45158000` in record 4) are unreachable dead
  code (`d0_block_init` is only reached from `audio_route_set` cases 8, 10, 12, 15; `ms2131` only
  calls 5, 7, 9, leaving `0xD090..0xD0AC` at silicon reset, `src/ms2131/main.c:L521-L522`).
- **On non-S `lib2027`**: Live at boot -- `main()` calls `audio_route_8_set()` -> `d0_block_init()`
  -> `audio_serial_port_apply()` with `aud_rate_table` at `CODE 0xF5BD` (`PROVEN`,
  `src/ms2131/main.c:L486-L488`).
- **On S `b31s`/`z6`**: `audio_serial_port_init()` runs unconditionally inside `audio_path_apply()`
  with fixed 96 kHz (128 fs) / 12.288 MHz / 24-bit / 2-ch constants (`PROVEN`,
  `src/ms2131s/hdmi_input.c:L895-L919`):
  - Clears `PIN_MUX[6:5]` (`0xF01F &= 0x9F`) and `0xD095[5]`.
  - Writes fixed setup: `0xD0AB = 0x03`, `0xD0AC = 0x00`, `0xD0AA = 0x01`, `0xD09B = 0xFF`,
    `0xD0A8 = 0x30`, `0xD0A9 = 0x20`, `0xD0A7[7:4] = 0xB` (live readback `0xB2`).
  - Clears `0xF00C[5]`, sets `0xF004[5]`, sets `0xD090[1]`, clears `0xD090[0]` (reset `0x01` -> live `0x02`).
  - Sets `ASP_MCLK_RATIO` (`0xD093[1:0] = 0`, `[6:4] = 1`), `ASP_MCLK_BY_800` (`0xD091..0xD092 = 0x3C00`
    LE16 = 12.288 MHz / 800), `ASP_FORMAT` (`0xD096 = 0x21`: 24-bit, 2-ch).
  - Never writes `0xD097..0xD09A` (silicon reset `0x10 0x32 0x54 0x76` preserved) or `0xD09C`.
- **UAC playback reconfiguration on `b31s`/`z6`**: `audio_out_apply()` (`PROVEN`,
  `src/ms2131s/new_b1ab12.c:L184-L231`, linked but inactive in stock descriptors because
  `dev_config.if_as_out = 0xFF`, `src/ms2131s/main.c:L473`; omitted in `b30s`) updates
  `0xD091..0xD093` and `0xD096` on USB Audio OUT `SET_INTERFACE`:
  - `ASP_MCLK_BY_800` (`0xD091..0xD092`): always `0x3C00` (12.288 MHz).
  - `ASP_MCLK_RATIO` (`0xD093`): `[1:0] = 0`; `[6:4] = 2` (48 kHz -> `log2(256/64)`), 0 (192 kHz),
    1 (default / 96 kHz).
  - `ASP_FORMAT` (`0xD096`): `[2:0]` channels (1ch->0, 2ch->1, 6ch->2, 8ch->3),
    `[6:4]` bits (8b->0, 16b->1, 24b->2, 32b->3).
- `UAC_MUTE` (`0xD09D`): written by `ep0_finish` with UAC Feature Unit `SET_CUR` mute byte on both
  non-S and S (`PROVEN`, `data/regs/ms213x-names.tsv:L257`; `UNVERIFIED`: silicon effect).

### 4.2 Non-S Audio Mixers, Clock Block, and Rate Shadow (`ms2131`, `lib2027`)

- **`audio_init(0)`** (`PROVEN`, `src/ms2131/out_mode.c:L38-L59`):
  - Calls `audio_clk_block_init()` (`src/ms2131/streamer_window.c:L112-L123`): writes
    `0xF0B1 |= 0xF3`, `0xF0B2 = 0x0F`, `0xF0B3 = 0x00`, `0xF0B4 = 0xFF`, `0xF0B5 = 0xF0B4 >> 3`
    (`0x1F`), `0xF0B6 = 0xF0B4 * 7 / 8` (`0xDF`), `0xF0B1 &= ~0x02` (net `0xF1`),
    `AUD_CTRL |= 0x01`, `0xF0B8 = 0xF0B4 >> 3` (`0x1F`). (`INFERRED`: 1/8 and 7/8 watermarks).
  - Sets `0xF00D |= 0x04`, `0xF061 |= 0x40`, `0xF098 |= 0x11` (absent on S).
  - Writes `0xF084..0xF086 = 40 71 02` (mode 0; mode 1 unused `80 71 02`).
  - Publishes rate to `AUD_RATE_HZ` (`0xF842..0xF844` LE24, 48000 -> measured `fs`),
    `AUD_RATE2_HZ` (`0xF845..0xF847` LE24, always 192000), and `AUD_RATE_STS` (`0xF841`:
    bit 3 when equal, bit 0 sticky when unequal; `lib2027` hardcodes 1500 and 192000,
    `src/ms2131/audio_rate_shadow.c:L52-L70`).
- **Non-S mixers (`0xF0A0..0xF0A6`)** (`PROVEN`, `src/ms2131/hdmi_input.c:L2167-L2238`,
  `docs/notes/audio-routing.md`):
  - Three 2-byte mixers: `AUD_MIX1` (`0xF0A0:0xF0A1`), `AUD_MIX2` (`0xF0A2:0xF0A3`),
    `AUD_MIX3` (`0xF0A4:0xF0A5`). Mode byte `0x08` passes one input (`0x00` = A, `0xFF` = B);
    mode byte `0x09` sums both.
  - `mix3_mode` (1..7, bitmask `HDMI=1, I2S1=2, I2S2=4`): `ms2131` sets 5 (`I2S2 + HDMI`) at
    boot and `P2.6` toggles 5 / 7; `lib2027` sets 7 (all three).
  - `i2s1_mode` (9..12): controls `0xF0A6[0]` (1 = HDMI RX direct in mode 9; 0 = `AUD_MIX3`
    in modes 10/11/12) and `AUD_MIX3` (9=sum in 10, 0 in 11, `8/FF` in 12).
  - Live idle dumps (`MEASURED`, `docs/notes/audio-routing.md`): `ms2131` reads
    `08 FF 09 FF 08 00 01` (`mix3=5, i2s1=9`); MS2130 reads reset `09 80 08 FF 08 00 00`
    (HDMI only to USB).

---

## 5. S-Series ASRC, Mixer Matrix, and UAC Capture Path

### 5.1 Bring-Up (`audio_path_apply` and `audio_pads_init`)

On `b31s`/`z6`, `audio_path_apply(path)` (`PROVEN`, `src/ms2131s/hdmi_input.c:L868-L888`):
1. Configures `0xF061 |= 0x50`, writes `0xF084..0xF086 = 40 71 02`, then `0xF061 = (val & 0xCF) | 0x20`.
2. Calls `audio_pads_init()` (`src/ms2131s/hdmi_input.c:L936-L948`): clears `0xF018[7:4]`,
   `0xF01A[3:0]`, `UNIT_OFF[4]` (`0xF015`), sets `0xF005 |= 0x18`, `0xF00A |= 0x08`,
   `0xF00D |= 0x08`, enables bit 0 of `0xD280`, `0xD281`, `0xD282`, and writes `0xD292 = 0xFF`.
3. Calls `audio_clk_block_init()` (`src/ms2131s/hdmi_input.c:L775-L798`): ORs `0xF0B9..0xF0BB`
   with `0x10`, `0x32`, `0x54`, programs `0xF0B1..0xF0B8`, sets `AUD_CTRL |= 0x01`, clears
   `AUD_CTRL[7:6]`, sets `AUD_CTRL |= 0x10` (`b31s`/`b30s`) or `&= 0xCF` (`z6`), and writes 9
   to `0xD2A2`, `0xD2A4`, `0xD2A6`.
4. Calls `audio_serial_port_init()` and `audio_f025_init()` (`0xF025..0xF027 = 40 71 02`,
   `0xF00D |= 0x04`).
5. Applies the 5-byte route record `p[0..4]`:
   - `p[0]` -> `audio_in_route(p[0])` (capture source)
   - `p[1]` -> `audio_i2s_route(p[1])` (I2S out / headphone source)
   - `p[2]` -> `audio_out_route(p[2])` (HDMI TX audio source)
   - `p[3]` -> `0xF065[4]` (`ddc_f065_bit4_set`)
   - `p[4]` -> `UNIT_OFF[2]` (`0xF015[2] = !p[4]`)

On `b30s`, `audio_path_apply(NULL)` omits `audio_pads_init`, `audio_serial_port_init`, and all
route tables, writing only `0xF061`, `0xF084..0xF086`, `audio_clk_block_init()`,
`audio_f025_init()`, and `0xD28E[1:0] = 2` (HDMI RX direct to USB IN; `PROVEN`,
`src/ms2130s/hdmi_input.c:L538-L551`).

### 5.2 S-Series Mux and Mixer Encoding (`0xD284..0xD28E`)

`audio_pad_route(unsigned int m)` decodes six 2-bit fields (field value 3 = leave unchanged;
`PROVEN`, `src/ms2131s/hdmi_input.c:L950-L1025`, `docs/notes/audio-routing.md`):

| `m` Bits | Target Register | Field | Value 0 | Value 1 | Value 2 | Side Effects |
|---|---|---|---|---|---|---|
| `[1:0]` | `0xD28D[2:1]` | `MUX1` | `I2SIN1` (`SD0`) | `I2SIN2` (`SD1`) | `I2SIN3` (`SD2`) | None |
| `[3:2]` | `0xD28D[4:3]` | `MUX2` | `I2SIN1` (`SD0`) | `I2SIN2` (`SD1`) | `I2SIN3` (`SD2`) | None |
| `[5:4]` | `0xD28D[6:5]` | `MUX3` | `I2SIN1` (`SD0`) | `I2SIN2` (`SD1`) | `I2SIN3` (`SD2`) | None |
| `[7:6]` | `0xD28E[1:0]` | `MUX4` | Ch&Data Conv | `MIX2` | `HD RX` direct | None |
| `[9:8]` | `0xD28E[3:2]` | `MUX5` | `HD RX` | `MIX3` | `USB OUT` | 0/1: `0xF01F[6]=0`; 2: `0xF01F[6]=1`, `0xF016[7]=0` |
| `[11:10]` | `0xD28E[5:4]` | `HD TX` | `ASRC1` | `ASRC2` | `HD RX` | 0/1: `0xF065[3]=0`; 2: `0xF065[3]=1` |

`audio_mix_apply(unsigned char v)` (`PROVEN`, `src/ms2131s/hdmi_input.c:L3747-L3783`):
- `v[2:0]` (`mix3_mode` 1..7) programs `AUD_MIX1` (`0xD284:0xD285`) and `AUD_MIX2` (`0xD286:0xD287`)
  with the exact same 7 cases as non-S `0xF0A0..0xF0A3` (0 = no change).
- `v[4:3]` programs `AUD_MIX3` (`0xD288:0xD289`): 0 = pass A (`08 00`), 1 = pass B (`08 FF`),
  2 = sum (`09`), 3 = no change; then sets `0xF00D |= 0x20`.

### 5.3 S-Series Route Tables (`audio_in_route`, `audio_i2s_route`, `audio_out_route`)

`audio_in_route(sel)` (`PROVEN`, `src/ms2131s/hdmi_input.c:L841-L863`):

| `sel` | `m` | `mix` | Mux & Mixer Setting | Effective Capture Source |
|---:|---:|---:|---|---|
| 0 | `0x0FBF` | `0x18` | `MUX4=2` | HDMI RX only |
| 1 | `0x0F3C` | `0x18` | `MUX1=SD0`, `MUX4=0` | `I2SIN1` raw |
| 2 | `0x0F77` | `0x1A` | `MUX2=SD1`, `MUX4=1`, `mix=2` | `I2SIN2` |
| 3 | `0x0F6F` | `0x1C` | `MUX3=SD2`, `MUX4=1`, `mix=4` | `I2SIN3` |
| 4 | `0x0F67` | `0x1E` | `MUX2=SD1`, `MUX3=SD2`, `MUX4=1`, `mix=6` | `I2SIN2 + I2SIN3` |
| 5 | `0x0F24` | `0x18` | `MUX1=SD0, MUX2=SD1, MUX3=SD2`, `MUX4=0` | 3 I2S inputs as 6-ch raw |
| 6 | `0x0F77` | `0x1B` | `MUX2=SD1`, `MUX4=1`, `mix=3` | `I2SIN2 + HDMI` (boot default `b31s`/`z6`, `P0.6=1`) |
| 7 | `0x0F6F` | `0x1D` | `MUX3=SD2`, `MUX4=1`, `mix=5` | `I2SIN3 + HDMI` |
| 8 | `0x0F67` | `0x1F` | `MUX2=SD1`, `MUX3=SD2`, `MUX4=1`, `mix=7` | `I2SIN2 + I2SIN3 + HDMI` |
| 9 | `0x0F47` | `0x1E` | `MUX2=SD1`, `MUX3=SD0`, `MUX4=1`, `mix=6` | `I2SIN2 + I2SIN1` |
| 10 | `0x0F63` | `0x1E` | `MUX2=SD0`, `MUX3=SD2`, `MUX4=1`, `mix=6` | `I2SIN1 + I2SIN3` |
| 11 | `0x0F47` | `0x1F` | `MUX2=SD1`, `MUX3=SD0`, `MUX4=1`, `mix=7` | `I2SIN2 + I2SIN1 + HDMI` (`P0.6=0` mic plugged) |
| 12 | `0x0F63` | `0x1F` | `MUX2=SD0`, `MUX3=SD2`, `MUX4=1`, `mix=7` | `I2SIN1 + I2SIN3 + HDMI` |

- `audio_i2s_route(sel)` (`src/ms2131s/hdmi_input.c:L818-L833`): 0 -> `MUX5=1, MIX3=A (08 00)`;
  1,2 -> `MUX5=0 (HD RX)`; 3,4 -> `MUX5=2 (USB OUT)`; 5 -> `MUX5=1, MIX3=sum (09)`. `b31s`
  passes `path[1]=0` (`MUX5=1` capture mix -> headphone hears mic), whereas `z6` passes
  `path[1]=1` (`MUX5=0` HDMI only -> headphone hears HDMI only, `src/ms2131s/main.c:L644-L649`).
- `audio_out_route(sel)` (`src/ms2131s/hdmi_input.c:L802-L814`): 0 -> `HD TX=2` (HD RX, `F065[3]=1`);
  1 -> `HD TX=0` (`ASRC1`, `F065[3]=0`); 2 -> `HD TX=1, MUX2=SD1` (`ASRC2`, `F065[3]=0`). Both `b31s`
  and `z6` pass `path[2]=0` (`HD TX = HD RX`).

### 5.4 Dynamic UAC Capture Controls (`new_b1ab12.c`)

Called on USB Audio IN `SET_INTERFACE` (`PROVEN`, `src/ms2131s/new_b1ab12.c:L60-L165`,
`src/ms2130s/new_b1ab12.c:L38-L130`):

- **`audio_in_rate_set(rate)`**: Clears `0xF00D[2]`, writes identical 3-byte presets to both
  `0xF025..0xF027` and `0xF084..0xF086`, then sets `0xF00D[2]`:
  - 96000 Hz: `80 71 02`
  - 192000 Hz: `FF 6F 02` and `0xF00A |= 0x02`
  - default (48000 Hz): `40 71 02`
- **`audio_in_format_set(channels, bits)`**:
  - `channels == 6`: `AUD_CTRL |= 0x40`; `0xD2A2 = 0`, `0xD2A4 = 0`, `0xD2A6 = 0`
  - else (2 ch): `AUD_CTRL &= 0x3F`; `0xD2A2 = 9`, `0xD2A4 = 9`, `0xD2A6 = 9`
  - `bits == 16`: `AUD_CTRL &= 0xCF`; else (24-bit): `AUD_CTRL |= 0x10`
- **`audio_in_enable(on)`**:
  - `on != 0`: pulses `0xF0B1[1]` (`|= 0x02` then `&= ~0x02`), sets `AUD_CTRL |= 0x09`
  - `on == 0`: clears `AUD_CTRL &= ~0x01`
- **`audio_mute_set` / `clear` / `get`**: Direct `AUD_CTRL[2]` (`0x04`) on `b31s` and `b30s`;
  on `z6`, routed through XDATA shadow `aud_mute_req` (`X:1ED0`) so `osd_logo_task` can force
  hardware mute during no-signal logo display without losing host mute state
  (`src/ms2131s/new_b1ab12.c:L96-L125`, `src/ms2131s/osd_logo.c:L190-L197`).

**Live idle and active UAC capture confirmation** (`MEASURED` P7 on live MS2131S with 1000.0 Hz
stereo 48 kHz HDMI PCM input, plus idle dumps in `docs/notes/audio-routing.md`):
- MS2131S (`b31s`, idle, `P0.6` high): `0xD284..0xD289 = 08 00 09 00 08 00`, `0xD28D = 0x08`,
  `0xD28E = 0x25` (`MUX4=1`, `MUX5=1`, `TX=2`), `0xD2A1 = 0x20` (bit 2 cleared), `0xF065 = 0x08`.
- MS2130S (`b30s`, idle): `0xD284..0xD28D = 00..00`, `0xD28E = 0x02` (`MUX4=2`), `0xD2A1 = 0x24`.
- Active MS2131S UAC capture across all 3 alt settings (1000.0 Hz sine verified in captured WAV
  frames on ch0-1; ch2-5 zero in Alt 3):

| UAC Mode | Captured 1 kHz Sine | `0xF025..0xF027` | `0xF0B0` (`AUD_CTRL`) | `0xD096` (`ASP_FORMAT`) | `0xD2A2/A4/A6` |
|---|---|---|---|---|---|
| Active HDMI, idle UAC | (not capturing) | `80 71 02` | `0x18` | `0x21` | `09 / 09 / 09` |
| Alt 1 (96k / 24b / 2ch) | ch0-1 1000.0 Hz (288000 fr) | `80 71 02` | `0x19` (`EN\|RUN\|24B`) | `0x21` | `09 / 09 / 09` |
| Alt 2 (48k / 16b / 2ch) | ch0-1 1000.0 Hz (144000 fr) | `40 71 02` | `0x09` (`EN\|RUN\|16B`) | `0x21` | `09 / 09 / 09` |
| Alt 3 (48k / 16b / 6ch) | ch0-1 1000.0 Hz, ch2-5 = 0 (144000 fr) | `40 71 02` | `0x49` (`EN\|RUN\|16B\|6CH`) | `0x21` | `00 / 00 / 00` |

`MEASURED` (P7): live silicon matches `src/ms2131s/new_b1ab12.c:L60-L165` bit-for-bit --
`0xF025` switches `0x80` (96 kHz) vs `0x40` (48 kHz), `0xF0B0` bit 2 (`0x04`, UAC mute) asserts
on capture close (`hook_state_off`), `0xD2A2/A4/A6` flips `09/09/09` (2-ch) to `00/00/00` (6-ch)
in Alt 3, `0xD090..0xD097` (`02 00 3C 10 00 D2 21 10`, `0xD096 = 0x21`) stays invariant (tracks
HDMI RX ASP 24-bit/2-ch format, not UAC format), and `0xD280..0xD29F` stayed constant without
3.5 mm mic plug-in (`P0.6` untouched).

---

## 6. External Codecs and Microphone Jack Routing

### 6.1 Non-S `ms2131` Codec at I2C `0x20`

`ms2131` clears `PIN_MUX[7]` (`0xF01F`) and writes 24 register/value pairs to 8-bit I2C write
address `0x20` over bit-banged `P2.3` (SDA) / `P2.4` (SCL) (`PROVEN`,
`src/ms2131/usb_app.c:L96-L100`, `src/ms2131/i2c_bitbang.c:L431-L441`). Vendor notes identify
`0x20` as an LK621 ADC (`audio_route_t.lk621_en`, `docs/notes/audio-routing.md`); `UNVERIFIED`:
exact populated IC on the Hagibis `ms2131` PCB (omitted in `lib2027`).

### 6.2 S-Series CJC8988 Codec at I2C `0x34` (`b31s`, `z6`)

On `b31s` and `z6`, `main()` clears `0xD2A1[2]` (`INFERRED` MCLK/I2S output enable) before
calling `codec_init()` (`PROVEN`, `src/ms2131s/main.c:L654-L658`, `src/ms2131s/main.c:L693-L706`):

1. Saves `PIN_MUX` (`0xF01F`), runs 9-clock `i2c_bus_clear_api()`, calls `pin_mux_select(2)`
   (releases SPI flash from shared `P2.3`/`P2.4` bus).
2. Calls `codec_load_init_table()` (`src/ms2131s/usb_uvc_stream.c:L398-L414`): writes 29
   `(reg, val)` pairs from `codec_reg_table[29][2]` (`src/ms2131s/housekeeping_and_timer0.c:L39-L44`)
   to 8-bit I2C address `0x34` (`CSB` strapped low, `src/ms2131s/cpu_clock.c:L55-L65`). CJC8988
   uses 7-bit register address in `[7:1]` plus bit 8 of the 9-bit data word in byte 0 bit 0:
   - `R0/R1 = 0x123` (`{0x01, 0x23}`, `{0x03, 0x23}`): L/R input PGA unmuted, +9 dB.
   - `R7 = 0x00A` (`{0x0E, 0x0A}`): I2S, 24-bit, slave mode.
   - `R21/R22 = 0x1C3` (`{0x2B, 0xC3}`, `{0x2D, 0xC3}`): L/R ADC 0 dB.
   - `R24 = 0x000` (`{0x30, 0x00}`): `ADCDAT` driven.
   - `R25 = 0x17C` (`{0x33, 0x7C}`): VREF, AINL/R, ADCL/R powered on.
   - `R26 = 0x1F8` (`{0x35, 0xF8}`): DACs, LOUT1/ROUT1, LOUT2/ROUT2 powered on.
   - `R32/R33 = 0x050` (`{0x40, 0x50}`, `{0x42, 0x50}`): LINPUT2/RINPUT2 selected, mic boost +13 dB.
   - `R34..R37` (`{0x45, 0x52}`, `{0x46, 0x50}`, `{0x48, 0x52}`, `{0x4B, 0x50}`): DAC-only to
     outputs (`LD2LO=1`, `RD2RO=1`, analog bypass disabled).
3. Calls `codec_volume_ramp(target)` (`src/ms2131s/cpu_clock.c:L77-L96`): reads CJC8988 `0x14`
   (`R10` LDAC volume), then steps `0x15` (`R10` with update bit) and `0x17` (`R11` RDAC volume
   with update bit) by 1 per `spin2(1)` to `target = 0xE8` (`b31s`) or `0xE0` (`z6`).
4. Restores `PIN_MUX`.

**Reference board I2S/jack wiring** (`PROVEN` on reference OrCAD schematic,
`docs/notes/audio-routing.md`):
- `I2SIN_SD0` (`I2SIN1`): CJC8988 `ADCDAT` (3.5 mm mic input).
- `I2SIN_SD1` (`I2SIN2`): ES7240 / CJC5340 line-in ADC (always mixed into capture).
- `I2SOUT_SD0`: CJC8988 `DACDAT` (3.5 mm headphone / line out).
- `P0.6` (`GPIO14`): mic jack detect switch, pulled high; plug pulls `P0.6` low.
  `plug_detect_poll()` (`src/ms2131s/usb_app.c:L190-L209`) requires 20 consecutive low polls
  before switching `audio_in_route(6)` (line + HDMI) to `audio_in_route(11)` (line + mic + HDMI);
  high switches back to 6 immediately.

---

## 7. Audio Register Reference

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xD090` | `0xD090` | `-` | R/W | MEASURED | Audio serial port ctrl: set bit 1, clear bit 0 (reset `0x01`, live S `0x02`, `src/ms2131s/hdmi_input.c:L910-L911`) |
| `0xD091` | `0xD091` | `ASP_MCLK_BY_800` | R/W | MEASURED | 16-bit LE (`D091:D092`) `MCLK / 800` (`0x3C00` = 12.288 MHz, `src/ms2131s/new_b1ab12.c:L213-L214`) |
| `0xD093` | `0xD093` | `ASP_MCLK_RATIO` | R/W | MEASURED | `[1:0]` 8.192 MHz shift, `[6:4]` `log2(MCLK / 64*fs)` (`MEASURED` P7: `0x10` invariant across UAC Alt 1/2/3 on MS2131S; `src/ms2131/audio_serial_port.c:L134-L135`, `src/ms2131s/new_b1ab12.c:L211-L212`) |
| `-` | `0xD095` | `-` | R/W | MEASURED | Bit 5 cleared by S `audio_serial_port_init` (`MEASURED` P7: `0xD2` invariant across UAC Alt 1/2/3; `UNVERIFIED`: bit semantics; `src/ms2131s/hdmi_input.c:L900`) |
| `0xD096` | `0xD096` | `ASP_FORMAT` | R/W | MEASURED | `[2:0]` channels (0..3 = 1/2/6/8 ch), `[6:4]` width (0..3 = 8/16/24/32 b); reset `0x11`, live S `0x21` (`MEASURED` P7: invariant `0x21` across UAC Alt 1/2/3, reflects HDMI RX ASP not UAC; `src/ms2131s/new_b1ab12.c:L216-L230`) |
| `0xD097..0xD09A` | `0xD097..0xD09A` | `-` | R/W | UNVERIFIED | Reset `10 32 54 76`; non-S `audio_serial_port_apply` (dead in `ms2131`, live in `lib2027`) writes pair sums `((a+b)<<4)`; untouched on S (`src/ms2131/audio_serial_port.c:L145-L148`) |
| `0xD09B` | `0xD09B` | `-` | R/W | MEASURED | Written `0xFF` (reset `0x40`, live S `0xFF`, `src/ms2131s/hdmi_input.c:L904`) |
| `0xD09C` | `-` | `-` | R/W | UNVERIFIED | Bit 3 set by non-S `d0_block_init` (dead in `ms2131`, live in `lib2027`, `src/ms2131/hdmi_input.c:L2151`); untouched on S |
| `0xD09D` | `0xD09D` | `UAC_MUTE` | R/W | PROVEN | UAC Feature Unit `SET_CUR` mute byte (`data/regs/ms213x-names.tsv:L257`) |
| `0xD0A7..0xD0AC` | `0xD0A7..0xD0AC` | `-` | R/W | MEASURED | Fixed ASP bring-up: `A7[7:4]=0xB` (live `0xB2`), `A8=0x30`, `A9=0x20`, `AA=0x01`, `AB=0x03`, `AC=0x00` (`src/ms2131s/hdmi_input.c:L901-L907`) |
| `-` | `0xD280..0xD282` | `-` | R/W | MEASURED | Bit 0 set on each in `audio_pads_init` (`MEASURED` P7: `01 01 01` on MS2131S vs `00 00 00` on MS2130S; `UNVERIFIED`: bit semantics; `src/ms2131s/hdmi_input.c:L944-L946`) |
| `0xF0A0` | `0xD284` | `AUD_MIX1` | R/W | MEASURED | 2-byte MIX1 (`+0` mode: 8 pass, 9 sum; `+1` sel: `0x00` A, `0xFF` B; `src/ms2131s/hdmi_input.c:L655-L665`) |
| `0xF0A2` | `0xD286` | `AUD_MIX2` | R/W | MEASURED | 2-byte MIX2 (`+0` mode, `+1` sel; sums MIX1 + ASRC(HD), `src/ms2131s/hdmi_input.c:L3747-L3760`) |
| `0xF0A4` | `0xD288` | `AUD_MIX3` | R/W | MEASURED | 2-byte MIX3 (`+0` mode, `+1` sel; sums capture MUX4 + USB OUT, `src/ms2131s/hdmi_input.c:L3765-L3773`) |
| `-` | `0xD28D` | `-` | R/W | MEASURED | S I2S input muxes: `[2:1]` MUX1, `[4:3]` MUX2, `[6:5]` MUX3 (0/1/2 = SD0/SD1/SD2, `src/ms2131s/hdmi_input.c:L961-L980`) |
| `-` | `0xD28E` | `-` | R/W | MEASURED | S output muxes: `[1:0]` MUX4, `[3:2]` MUX5, `[5:4]` HD TX (`src/ms2131s/hdmi_input.c:L982-L1024`) |
| `-` | `0xD292` | `-` | R/W | UNVERIFIED | Written `0xFF` in `audio_pads_init` (`src/ms2131s/hdmi_input.c:L947`) |
| `-` | `0xD2A1` | `-` | R/W | MEASURED | Bit 2 cleared before `codec_init` on `b31s`/`z6` (live `0x20` vs `b30s` `0x24`, `src/ms2131s/main.c:L654`) |
| `-` | `0xD2A2..0xD2A6` | `-` | R/W | MEASURED | `D2A2`, `D2A4`, `D2A6`: `MEASURED` (P7) `0x09/0x09/0x09` in 2-ch (Alt 1/2 and idle) vs `0x00/0x00/0x00` in 6-ch (Alt 3) (`src/ms2131s/new_b1ab12.c:L150-L160`) |
| `0xE240` | `0xE240` | `AUD_FIFO_CTRL` | R/W | PROVEN | Bit 0 HDMI RX audio FIFO reset; S also sets bit 17 in `hdmi_rx_config` (`data/regs/ms213x-names.tsv:L231`) |
| `0xE258` | `0xE258` | `AUD_MUTE_CTRL` | R/W | PROVEN | Bits `[6:5]` auto-mute select, cleared by `hdmi_rx_config` (`data/regs/ms213x-names.tsv:L232`) |
| `0xE260` | `0xE260` | `AUD_SAO_CTRL` | R/W | PROVEN | Bits `[10:1]` I2S and S/PDIF output disables (`data/regs/ms213x-names.tsv:L233`) |
| `0xE27C` | `0xE27C` | `AUD_FIFO_STS` | R | MEASURED | Bits `[4:0]` HDMI RX audio FIFO status (`MEASURED` P4: `0x06` live 48 kHz PCM vs `0x00` silent/idle; `src/ms2131s/ms7200.c:L171-L174`) |
| `0xE330` | `0xE330` | `PDEC_ACRM_CTRL` | R/W | PROVEN | Bits `[4:2] = 5` CTS change interrupt threshold (`data/regs/ms213x-names.tsv:L235`) |
| `0xE390` | `0xE390` | `PDEC_ACR_CTS` | R | MEASURED | 20-bit HDMI ACR CTS (`MEASURED` P4: 148500 on 1080p60 48 kHz PCM; stays stale after audio stops; `data/regs/ms213x-names.tsv:L112`) |
| `0xE394` | `0xE394` | `PDEC_ACR_N` | R | MEASURED | 20-bit HDMI ACR N (`MEASURED` P4: 6144 on 48 kHz PCM; stays stale after audio stops; `data/regs/ms213x-names.tsv:L192`) |
| `0xE3C8` | `0xE3C8` | `PDEC_AIF_PB0` | R | MEASURED | Audio InfoFrame: `[2:0]` CC, `[9:8]` SS, `[12:10]` SF, `[31:24]` CA (`MEASURED` P4: `0x00` on PB1=0 source while `PDEC_AIF_HB 0xE3C4` flips `0x00710A01 -> 0x01710A01`; `data/regs/ms213x-names.tsv:L240`) |
| `-` | `0xF025..0xF027` | `-` | R/W | MEASURED | S audio rate triplet (`MEASURED` P6/P7: `80 71 02` 96 kHz Alt 1/boot vs `40 71 02` 48 kHz Alt 2/3; `PROVEN`: `FF 6F 02` 192 kHz; `src/ms2131s/new_b1ab12.c:L60-L91`) |
| `0xF084..0xF086` | `0xF084..0xF086` | `-` | R/W | MEASURED | Audio rate triplet (`40 71 02` / `80 71 02` / `FF 6F 02`, `src/ms2131/out_mode.c:L46-L57`, `src/ms2131s/new_b1ab12.c:L68-L87`) |
| `0xF098` | `-` | `-` | R/W | MEASURED | Bits 4 and 0 set once in non-S `audio_init` (live `0x11`; absent on S, `src/ms2131/out_mode.c:L44`) |
| `0xF0A6` | `-` | `-` | R/W | MEASURED | Bit 0: 1 = I2S1 out from HDMI RX, 0 = `AUD_MIX3` (`INFERRED`, `src/ms2131/hdmi_input.c:L2189-L2214`; absent on S) |
| `0xF0B0` | `0xF0B0` | `AUD_CTRL` | R/W | MEASURED | Bit 0 enable, bit 2 UAC mute, bit 3 run (S), bits `[5:4]` sample width (S), bit 6 6-ch (S) (`MEASURED` P7: `0x18` idle -> `0x19` Alt 1 / `0x09` Alt 2 / `0x49` Alt 3; `src/ms2131s/new_b1ab12.c:L96-L165`) |
| `0xF0B1..0xF0B8` | `0xF0B1..0xF0B8` | `-` | R/W | MEASURED | Audio clock/FIFO block (`F0B1=0xF1` bit 1 pulsed on S enable; `F0B4=0xFF`, `F0B5/B8=0x1F`, `F0B6=0xDF`, `src/ms2131s/hdmi_input.c:L780-L797`) |
| `-` | `0xF0B9..0xF0BB` | `-` | R/W | PROVEN | S-only: ORed with `0x10`, `0x32`, `0x54` in `audio_clk_block_init` (`src/ms2131s/hdmi_input.c:L777-L779`; `UNVERIFIED`: role) |
| `0xF841` | `-` | `AUD_RATE_STS` | R/W | PROVEN | Non-S rate shadow status: bit 3 match, bit 0 diff sticky (`src/ms2131/audio_rate_shadow.c:L64-L69`) |
| `0xF842` | `-` | `AUD_RATE_HZ` | R/W | PROVEN | Non-S 24-bit LE (`F842:F844`) current sample rate in Hz (`src/ms2131/audio_rate_shadow.c:L58-L60`) |
| `0xF845` | `-` | `AUD_RATE2_HZ` | R/W | PROVEN | Non-S 24-bit LE (`F845:F847`) reference rate (always 192000, `src/ms2131/audio_rate_shadow.c:L61-L63`) |
| `0xFC00..0xFC10` | `0xFC00..0xFC10` | `-` | R/W | MEASURED | Audio clock divider (`FC00/01/03/05/07/08/0F/10`; S clears `FC07[5]`, `src/ms2131s/ms7200_drv_hdmi_rx.c:L1682-L1696`) |
| `0xFC16` | `0xFC16` | `-` | R | MEASURED | Audio clock divider status (idle `0x00`, locked `0x07`; `docs/notes/register-naming.md`) |
| `0xFC21` | `0xFC21` | `AUPLL_CFG_COEF` | R/W | MEASURED | AUPLL config coef (`0x0A`, `src/ms2131/hdmi_input_regs.c:L48`) |
| `0xFC22` | `0xFC22` | `AUPLL_UPD_TIMER_L` | R/W | MEASURED | AUPLL update timer low (`0x00`, `src/ms2131/hdmi_input_regs.c:L46`) |
| `0xFC23` | `0xFC23` | `AUPLL_UPD_TIMER_M` | R/W | MEASURED | AUPLL update timer mid (`0x03`, `src/ms2131/hdmi_input_regs.c:L47`) |
| `0xFC3B` | `0xFC3B` | `-` | R/W | MEASURED | Bit 0 cleared in `stream_start` and toggled `!hold` by `hdmi_rx_audio_fifo_reset` (idle `0x02`, active `0x03`) |

---

## 8. Known Errata

- `CONTRADICTED` (`0xD090` in `b30s`): `0xD090` in `b30s`/`ZNXC008` disassembly is the 32-bit
  constant 250000 (`0x0003D090`), not an access to the `0xD090..0xD0AC` audio serial port
  (`docs/notes/s-series-map.md`).
- `CONTRADICTED` (`0xD097..0xD09A` nibble pack trap): Non-S `audio_serial_port_apply` adds pairs
  `(fld[k] + fld[k+1]) << 4` (producing `0x10 0x50 0x90 0xD0`); it does not nibble-pack them into
  the silicon reset ramp `0x10 0x32 0x54 0x76` (`src/ms2131/audio_serial_port.c:L145-L148`).
- `CONTRADICTED` (`0xF0A0..0xF0A6` pad guess): `0xF0A0..0xF0A6` are the non-S audio mixers
  (`AUD_MIX1..3`) and I2S1 out select, not pin-mux pads (`docs/notes/audio-routing.md`).
- `UNVERIFIED` (`ms2131` codec `0x20`): Non-S `0x20` I2C device is not a CJC8988; CJC8988 sits at
  `0x34` on S-series `b31s`/`z6` (`src/ms2131s/cpu_clock.c:L55`).
- `MEASURED` (P7 UAC Alt 1/2/3 live MS2131S capture): `0xF0B0` (`0x18 -> 0x19/0x09/0x49`),
  `0xF025..0xF027` (`80 71 02` 96 kHz vs `40 71 02` 48 kHz), `0xD2A2/A4/A6` (`09 -> 00` for 6-ch),
  and invariant `0xD096 = 0x21` (HDMI RX ASP format, not UAC) are confirmed on live silicon
  ([registers.md](registers.md#4-safe-read-only-hid-probe-results)). `UNVERIFIED`: internal
  hardware bit roles of `0xF0B1..0xF0BB`, `0xD280..0xD282`, `0xD292`, `0xD2A1[2]`, and physical
  3.5 mm `P0.6` mic jack plug-in transitions.
