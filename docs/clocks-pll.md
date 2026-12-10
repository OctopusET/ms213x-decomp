# Clock Tree, PLLs, Timers, and Delay Scaling

Clock generation, PLL programming formulas, CPU clock selection, hardware
timers, and busy-wait scaling across non-S (`ms2131`, `lib2027`) and S-series
(`b31s`, `b30s`, `z6`) chips.

## 1. Crystal Reference and Clock Tree Overview

Both chip generations use a 24 MHz reference crystal (`PROVEN`; `XTAL_MHZ = 24`,
`PLL_REF = 2400UL` in 10 kHz units; `src/ms2131/ms213x.h:L50`,
`src/ms2131/pixel_clock_pll.c:L124`, `src/ms2131s/pixel_clock_pll.c:L61`).

| Subsystem | Non-S (`ms2131`, `lib2027`) | S-Series (`b31s`, `b30s`, `z6`) |
|---|---|---|
| CPU clock | 24 MHz XTAL (`cpu_clock_set(24)`, `CPU_CLK_SEL 0xFF13[0] = 0`; `MEASURED`: `0xFF10..0xFF13 = 02 01 00 00`); optional integer PLL slot 0 (`0xD100`) | `b31s`/`z6`: 48 MHz via frac PLL `n=0` (`0xD100`) + `SFR 0xFC = 0x01`; `b30s`: 24 MHz XTAL (`n=0` unprogrammed, `SFR 0xFC = 0x00`; `MEASURED` P12) |
| USB / system clock | Integer PLL slot 1 (`0xD110`): 250 MHz (`0x61A8`) | Frac PLL `n=1` (`0xD140`): 150 MHz (`usb_desc_stage(150, 0)`) |
| Video / pipeline clock | Integer PLL slot 2 (`0xD120`): 180 MHz (`0x4650`) | Frac PLL `n=2` (`0xD180`): 200 MHz (`0x4E20`) |
| Pixel / output raster clock | Frac PLL slot 4 (`0xD140`, 4..340 MHz) + `0xF006` divider (960 MHz / div) | Frac PLL `n=3` (`0xD1C0`, 4..600 MHz): direct `htotal * vtotal * fps` (no `0xF006` divider) |
| Extra PLL instances | Integer slot 8 (`0xD180`, unused at runtime) | `n=4` (`0xD200`, unused/0); `n=5` (`0xD240`, 31-byte fixed block on 4:2:0 input) |
| Audio clock / AUPLL | `0xFC00..0xFC3B` (see [audio-asrc-mixer.md](audio-asrc-mixer.md)) | Same `0xFC00..0xFC3B` (clears `0xFC07` bit 5) |
| HDMI TX PHY PLL | Serial master `0xFDEx` (see [hdmi-rx-tx.md](hdmi-rx-tx.md)) | Same (`b31s`/`z6`; omitted on `b30s`) |

## 2. Non-S PLL Architecture (`ms2131`, `lib2027`)

### 2.1 Integer PLL Slots (`0xD100 + (slot << 4)`)

`PROVEN` (`src/ms2131/pixel_clock_pll.c:L92-L348`,
`src/ms2131/hdmi_input.c:L167-L168`, `L326`, `L523-L527`, `L606-L609`):

Non-S silicon exposes 16-byte register banks starting at `PLL_SLOTS` (`0xD100`)
for integer PLL slots 0 (`0xD100`, CPU), 1 (`0xD110`, 250 MHz USB/sys), 2
(`0xD120`, 180 MHz video), and 8 (`0xD180`, extra). `pll_slot_select(slot)`
caches `slot << 4` in `pll_slot` (`X:0x1174` on `ms2131`, `X:0x1C61` on `lib2027`).

Per-slot register offsets from `0xD100 + (slot << 4)` (`PROVEN`: layout;
`UNVERIFIED`: seed/profile meanings):

| Offset | Field Macro | Access | Status | Description |
|---|---|---|---|---|
| `+0x00` | `PLL_CTL` | R/W | PROVEN | Bit 0: run (`pll_gate`); bit 4 (`0x10`): analog power (`_pll_power_on`/`pll_power_off`) (`src/ms2131/pixel_clock_pll.c:L93`, `L207`, `L239`, `L261`) |
| `+0x01` | `PLL_PREDIV` | W | PROVEN | `prediv - 1`, where `prediv` is 3 (8 MHz PFD) or 4 (6 MHz PFD) (`src/ms2131/pixel_clock_pll.c:L94`, `L162-L164`, `L312`) |
| `+0x02` | `PLL_FB_LSB` | W | PROVEN | Bit 0 of `(mult - 1)` where `mult` is an even feedback multiplier (`src/ms2131/pixel_clock_pll.c:L95`, `L313`, `L323`) |
| `+0x03` | `PLL_FB_HI` | W | PROVEN | `(mult - 1) >> 1` (`src/ms2131/pixel_clock_pll.c:L96`, `L324`) |
| `+0x04` | `PLL_POSTDIV` | R/W | PROVEN | `[2:0]`: `post_div - 1` (`post_div` in 1..8); `[7:4]`: VCO band from `profile_table` (`src/ms2131/pixel_clock_pll.c:L97`, `L326`, `L343`) |
| `+0x07` | `PLL_SEED7` | W | UNVERIFIED | Written `0x2C` at power-on (`src/ms2131/pixel_clock_pll.c:L98`, `L241`) |
| `+0x08` | `PLL_SEED8` | W | UNVERIFIED | Written `0x90` at power-on (`src/ms2131/pixel_clock_pll.c:L99`, `L242`) |
| `+0x09` | `PLL_PROF9` | W | UNVERIFIED | Profile byte `.prof9` (`0x04`, `0x08`, `0x10`, or `0x20`) (`src/ms2131/pixel_clock_pll.c:L100`, `L344-L345`) |
| `+0x0A` | `PLL_PROF10` | W | UNVERIFIED | Profile packed nibbles `(hi << 4) | lo` (`src/ms2131/pixel_clock_pll.c:L101`, `L346-L347`) |
| `+0x0B` | `PLL_LOCK` | R | PROVEN | Bit 0 (`0x01`): lock indicator polled up to 100 times (10 `delay_units` apart) by `pll_wait_lock` (`src/ms2131/pixel_clock_pll.c:L102`, `L428-L445`) |

Per-slot control masks across `CLK_GATE` (`0xF00E`) and
`SLOT_PWR1`/`SLOT_PWR2`/`SLOT_HOLD` (`0xF026..0xF028`) (`PROVEN`,
`src/ms2131/pixel_clock_pll.c:L210-L262`):

| Slot | Base Addr | `CLK_GATE` (`0xF00E`) Mask | `SLOT_HOLD`/`PWR1`/`PWR2` (`0xF028`/`F026`/`F027`) Mask | Programmed Rate (Non-S) |
|---|---|---|---|---|
| 0 | `0xD100` | `0x08` (bit 3) | `0x04` (bit 2) | CPU PLL (skipped when `cpu_mhz == 24`) |
| 1 | `0xD110` | `0x04` (bit 2) | `0x01` (bit 0) | 250 MHz (`0x61A8`, `usb_desc_stage`) |
| 2 | `0xD120` | `0x02` (bit 1) | `0x02` (bit 1) | 180 MHz (`0x4650`, `hdmi_input_start`) |
| 8 | `0xD180` | `0x01` (bit 0; shared with `fracpll_enable`) | `0x10` (bit 4) | Unused in stock firmware |

Power-up sequence (`_pll_power_on`): set `SLOT_HOLD`, wait 10 `delay_units`,
set `SLOT_PWR1`, wait 10 `delay_units`, set `SLOT_PWR2`, clear `SLOT_HOLD`,
set `PLL_CTL[4]`, write `PLL_SEED7 = 0x2C`, `PLL_SEED8 = 0x90`. Power-down
(`pll_power_off`) sets `SLOT_HOLD`, clears `SLOT_PWR1`, `SLOT_PWR2`, and
`PLL_CTL[4]`, leaving `SLOT_HOLD` asserted.

Frequency solver (`_pll_set_freq`, valid range 20..300 MHz = 2000..30000
in 10 kHz units; `src/ms2131/pixel_clock_pll.c:L274-L329`):
1. Select largest `n` in 8..1 keeping `target_vco = clk * n` below 300 MHz
   (`n in {7, 8}`) or 1000 MHz (`n in {1..6}`).
2. Test `ref_table` entries `{prediv=3, ref=8 MHz}` and `{prediv=4, ref=6 MHz}`;
   choose the closest even multiplier `mult` minimizing `|mult * ref - target_vco|`.
3. Gate off (`pll_gate(slot, 0)`), write `PLL_PREDIV`, `PLL_FB_LSB`, `PLL_FB_HI`,
   apply 11-entry VCO `profile_table` (bounds 110..1000 MHz), write `PLL_POSTDIV[2:0] = n - 1`,
   then gate on (`pll_gate(slot, 1)`).

### 2.2 Non-S Fractional-N Pixel PLL (Slot 4, `0xD140..0xD156`)

`MEASURED` and `PROVEN` (`src/ms2131/pixel_clock_pll.c:L350-L415`,
`src/ms2131/fracpll_enable.c:L48-L64`, `src/ms2131/link_status_wait.c:L35-L52`,
`docs/notes/s-series-map.md`):

- Valid programmed range: 4..340 MHz (400..34000 in 10 kHz units).
- Output frequency formula (`MEASURED` on 28/28 MS2131 and 5/5 MS2130 dumps):

```text
f_out = 24 MHz * (NINT + FRAC_EN * FRAC / 2^20) / 2^(SEL + 1)
```

where:
- `SEL` (0..7) is the largest index in `post_divider[8] = {2, 4, 8, 16, 32, 64, 128, 256}`
  keeping `VCO = clk * 2^(SEL + 1) < 2.5 GHz` (250000 in 10 kHz units).
- `NINT = floor(VCO / 2400)` (`FRACPLL_NINT 0xD148`).
- `FRAC = floor(((VCO % 2400) << 20) / 2400)` (20-bit LE at `FRACPLL_FRAC 0xD149..0xD14B`).
- `FRAC_EN = (FRAC != 0) ? 1 : 0` (`FRACPLL_FRAC_EN 0xD147` bit 0).
- VCO band selection (`fracpll_band_set`): loop bound is hardcoded `i < 1`
  (not `< 3`), so only `pll_table[0]` (`VCO <= 1.48 GHz` -> `coarse = 1`) and
  `pll_table[1]` (`VCO > 1.48 GHz` -> `coarse = 2`) are reachable;
  `FRACPLL_CTL[7:4] = coarse` and `FRACPLL_CTL3 = 0x20` for every reachable
  entry (`src/ms2131/pixel_clock_pll.c:L182-L186`, `L405-L415`).
- `fracpll_enable(on)` drives three fields: `FRACPLL_CTL[2:0] = !on ? 7 : 0`
  (0 = on), 10 `delay_units` settle when enabling, `CLK_GATE[0] = on`, and
  `FRACPLL_CTL1[1] = on` (`src/ms2131/fracpll_enable.c:L50-L57`).

### 2.3 Non-S Pixel Clock Divider (`0xF006`) and CPU Clock Select (`0xFF13`)

- **`0xF006` (`pixclk_set_divider`; `PROVEN` code; `UNVERIFIED`: downstream clock)**:
  `frame_rate_apply` walks `div` from 240 down to 3 until
  `htotal = 480 MHz / div / stream_fps / vtotal` exceeds
  `hactive + 2 * hoffset` (`src/ms2131/hdmi_input.c:L803-L824`).
  `pixclk_set_divider(div)` writes `0xF006 = 0xF0`, programs slot 4 to
  960 MHz / `div` clamped to 48..340 MHz, calls `pixclk_wait_ready()`, and
  writes `0xF006 = div - 1` (`src/ms2131/hdmi_input.c:L2037-L2051`).
  `UNVERIFIED`: exact downstream clock divided by `0xF006`
  (`docs/notes/register-naming.md`).
- **`CPU_CLK_SEL` (`0xFF13`) (`PROVEN`)**: When `cpu_clock_set(mhz)` is called
  with `mhz != 24`, it powers on slot 0, programs `mhz * 100`, waits for lock,
  sets `XBYTE[0xFF13] |= 0x01`, executes 4 NOPs, and restarts both timers
  (`src/ms2131/cpu_clock.c:L103-L118`). Stock `ms2131` and `lib2027` call
  `cpu_clock_set(24)` from `gpio_init` (`src/ms2131/gpio_init.c:L44`, `L57`),
  so the CPU runs directly off the 24 MHz crystal and `0xFF13` reads `0x00`
  (`MEASURED`).

## 3. S-Series PLL Architecture (`b31s`, `b30s`, `z6`)

S-series silicon removes the non-S integer PLL slots (`0xD100..0xD13F`, `0xD180`),
`SLOT_PWR1`/`SLOT_PWR2`/`SLOT_HOLD` (`0xF026..0xF028`), `CPU_CLK_SEL` (`0xFF13`),
and the `0xF006` pixel divider loop (`PROVEN`; `docs/notes/s-series-map.md`).

### 3.1 Six Uniform Fractional-N Instances (`0xD100 + 0x40 * n`)

`PROVEN` (`src/ms2131s/pixel_clock_pll.c:L24-L196`, `L253-L269`,
`src/ms2130s/pixel_clock_pll.c:L14-L189`):

- Six register blocks spaced `0x40` bytes apart at `base = 0xD100 + 0x40 * n`
  (`n = 0..5`), using the same internal register offsets as non-S slot 4
  (`0xD140` is now instance `n = 1`).
- Frequency formula matches non-S slot 4:
  `f_out = 24 MHz * (NINT + FRAC_EN * FRAC / 2^20) / 2^(SEL + 1)`, with an
  expanded range of 4..600 MHz (400..60000 in 10 kHz units).
- Key S-series programming changes in `pixel_pll_program(inst, clk)`:
  1. Caches `pll_slot = inst * 0x40` in a 16-bit XDATA word (`X:0x1EA4..0x1EA5`
     on `b31s`, `X:0x1F7C..0x1F7D` on `b30s`, `X:0x1EC5..0x1EC6` on `z6`;
     `src/ms2131s/pixel_clock_pll.c:L66-L73`,
     `targets/b30s/00-place.tsv:L298`, `targets/z6/00-place.tsv:L450`).
  2. `fracpll_enable(inst, on)` gates `CLK_GATE` (`0xF00E`) bit `inst`
     (`1 << inst`) instead of fixed bit 0. `hdmi_input_start` also sets
     `CLK_GATE |= 0x3F` once at bring-up (`src/ms2131s/hdmi_input.c:L742`).
  3. Clears `+0x07` bit 5 (`PLL_FRAC_EN_B5 = 0x20`) immediately after writing
     `PLL_POSTDIV_SEL` (`+0x05`) (`src/ms2131s/pixel_clock_pll.c:L159`).
  4. Calls `pixclk_wait_ready()` automatically at the end (polls `+0x16[2:0] == 7`
     up to 100 times, 10 `delay_units` apart; `MS2131S_XSKJ001` wraps this in a
     10x retry loop pulsing `CLK_GATE` bit `n` if bit 1 is clear;
     `docs/notes/s-series-map.md`).
- Unprogrammed instance readback (`MEASURED` on live `b30s` `0xD100` and `0xD240`,
  and `b31s` `0xD240`): `+0x00 = 0x37`, `+0x01 = 0x44`, `+0x0F = 0x03`,
  `+0x16 = 0x02` (`docs/notes/s-series-map.md`).

### 3.2 S-Series PLL Instance Assignment

| Inst `n` | Base Addr | `CLK_GATE` Bit | Programmed Frequency | Consumer / Notes |
|---|---|---|---|---|
| 0 | `0xD100` | Bit 0 (`0x01`) | 48 MHz (`b31s`, `z6`); unprogrammed (`b30s`) | CPU clock (`cpu_clock_set(48)` then `SFR 0xFC = 1`, 4 NOPs; `src/ms2131s/pixel_clock_pll.c:L279-L290`, `src/ms2131s/main.c:L574`). `MEASURED`: `b31s` 1536 MHz VCO reads `0xD116 = 0x03`, `SFR 0xFC = 0x01`; `b30s` unprogrammed reads `0xD116 = 0x02`, `SFR 0xFC = 0x00`. Unlike non-S, `cpu_clock_set` does NOT restart timers; `board_init` calls `timers_start()` explicitly on all S builds (`src/ms2131s/main.c:L575`, `src/ms2130s/main.c:L440`, `src/ms2131s/lut_pad_spi_init_b1.c:L130-L134`). |
| 1 | `0xD140` | Bit 1 (`0x02`) | 150 MHz (`usb_desc_stage(150, 0)`) | Frame-tick arithmetic references 150; `MEASURED`: 2400 MHz VCO reads `0xD156 = 0x07` on both `b30s` and `b31s`; `UNVERIFIED`: other consumers (`src/ms2131s/hdmi_input.c:L1058`, `docs/notes/s-series-map.md`). |
| 2 | `0xD180` | Bit 2 (`0x04`) | 200 MHz (`0x4E20`, `slot2_start_rate` / `alt_pll_f`) | Programmed in `hdmi_input_start` and `win_pll2_rearm`; `MEASURED`: frac 1600 MHz VCO reads `0xD196 = 0x03` on both `b30s` and `b31s`; `UNVERIFIED`: downstream consumer (`src/ms2131s/hdmi_input.c:L744`, `L2268-L2270`). |
| 3 | `0xD1C0` | Bit 3 (`0x08`) | 160 MHz at boot, then `htotal * vtotal * fps / 10000` (`MEASURED`) | Output raster pixel clock at 1x (`src/ms2131s/hdmi_input.c:L743`, `L3100-L3132`). NV12 replaces `vtotal` with `vtotal + vactive / 2`. `MEASURED`: `b31s` 1280 MHz VCO (160 MHz) and `b30s` HS 1612.8 MHz VCO read `0xD1D6 = 0x03`, whereas `b30s` SS NV12 2560x1080@60 fractional 2361.6 MHz VCO (295.2 MHz, `NINT=98`, `FRAC=0x066666`) reads `0xD1D6 = 0x07` (`docs/notes/s-series-map.md`). Clamped: 200 MHz ceiling when high-bw or MJPEG without progressive input; 40 MHz floor on MJPEG scaler/direct paths; 600 MHz hard cap. |
| 4 | `0xD200` | Bit 4 (`0x10`) | Never programmed (`MEASURED`: reads `0x00`) | `MEASURED`: reads all `0x00` including `0xD216 = 0x00` on both `b30s` and `b31s` (absent/unimplemented; `docs/notes/s-series-map.md`). |
| 5 | `0xD240` | Bit 5 (`0x20`) | 31-byte fixed constant block (`pll_fixed_program(5)`) | Run on `HDMI_YUV420` input in `capture_release` alongside `CAPTURE_CTL |= 0x10` (`0xF007`) and `0xF006 |= 0x04` (`src/ms2131s/hdmi_input.c:L3198-L3201`, `src/ms2131s/pixel_clock_pll.c:L204-L241`). `MEASURED`: idle off reads `+0x00 = 0x37`, `0xD256 = 0x02` on both `b30s` and `b31s`. `UNVERIFIED`: exact frequency and register formula (writes `+0x00..+0x1E = 10 56 D0 20 10 01 31 00 40 00 00 0E 00 FF 03 00 00 21 00 02 00 04 07 00 00 00 00 08 01 11 00`). |

## 4. Clock and PLL Register Reference

### 4.1 Fractional-N PLL Block Registers (`0xD140..0xD156` Non-S Slot 4 / S Instance 1)

On S-series, offsets `+0x00..+0x16` repeat at `0xD100 + 0x40 * n` for `n = 0..5`
(`0xD140..0xD156` corresponds to instance `n = 1`).

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xD100` | - | `PLL_SLOTS` | R/W | PROVEN | Non-S integer PLL base (`0xD100 + (slot << 4)`, slots 0/1/2/8); on S, `0xD100` is frac PLL instance 0 (`src/ms2131/pixel_clock_pll.c:L92-L103`) |
| `0xD140` | `0xD140` | `FRACPLL_CTL` | R/W | MEASURED | `[7:4]` VCO band (1 for VCO `<= 1.48 GHz`, 2 above); `[2:0]` power-down (`0x07` = off, `0x00` = on) (`src/ms2131/pixel_clock_pll.c:L413`, `src/ms2131/fracpll_enable.c:L52`) |
| `0xD141` | `0xD141` | `FRACPLL_CTL1` | R/W | PROVEN | Bit 1 tracks enable (`fracpll_enable`); bit 6 cleared before reprogramming (`src/ms2131/pixel_clock_pll.c:L383`, `src/ms2131/fracpll_enable.c:L56`); `UNVERIFIED`: bit functions |
| `0xD143` | `0xD143` | `FRACPLL_CTL3` | W | PROVEN | Written `(fine << 4) | (mid << 2)` = `0x20` for every reachable `pll_table` entry (`src/ms2131/pixel_clock_pll.c:L414`); `UNVERIFIED`: bit functions |
| `0xD145` | `0xD145` | `FRACPLL_POSTDIV_SEL` | R/W | MEASURED | Post-divider index 0..7: `f_out = VCO / 2^(val + 1)` (`src/ms2131/pixel_clock_pll.c:L395`) |
| `0xD147` | `0xD147` | `FRACPLL_FRAC_EN` | R/W | MEASURED | Bit 0 enables 20-bit fractional divider (`frac != 0`); S also clears bit 5 (`0x20`) after writing `POSTDIV_SEL` (`src/ms2131s/pixel_clock_pll.c:L154`, `L159`) |
| `0xD148` | `0xD148` | `FRACPLL_NINT` | R/W | MEASURED | Integer multiplier `floor(VCO / 24 MHz)` (`src/ms2131/pixel_clock_pll.c:L386`) |
| `0xD149` | `0xD149` | `FRACPLL_FRAC` | R/W | MEASURED | 20-bit LE fractional numerator at `+0x09..+0x0B`: `((VCO % 2400) << 20) / 2400` (`src/ms2131/pixel_clock_pll.c:L388-L390`) |
| `0xD14F` | `0xD14F` | `FRACPLL_CTL15` | W | PROVEN | Written `0x00` before re-enabling PLL (`src/ms2131/pixel_clock_pll.c:L396`); `UNVERIFIED`: bit functions |
| `0xD150` | `0xD150` | `FRACPLL_CTL16` | W | PROVEN | Written `0x01` last after enable (`src/ms2131/pixel_clock_pll.c:L398`); readback does not reliably latch 1 (`UNVERIFIED`: load strobe; `docs/notes/s-series-map.md`) |
| `0xD156` | `0xD156` | `FRACPLL_STATUS` | R | MEASURED | `[2:0]` polled for `0x07` by `pixclk_wait_ready` (`src/ms2131/link_status_wait.c:L45-L47`); `MEASURED` (P10): bit 2 tracks high-VCO range (~2.0-2.4 GHz), ruling out int-vs-frac (2361.6 MHz frac PLL3 and 2400 MHz int PLL1 -> `0x07`; 1280..1612.8 MHz PLL0/2/3 -> `0x03`; off PLL0/5 -> `0x02`; absent PLL4 -> `0x00`) |

### 4.2 Clock Gate, Divider, CPU Select, and Timer Registers

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF006` | `0xF006` | - | R/W | PROVEN | Non-S: pixel divider (`0xF0` during update, then `div - 1`, `src/ms2131/hdmi_input.c:L2041-L2050`); S: only `|= 0x04` inside `pll_fixed_program(5)` (`src/ms2131s/pixel_clock_pll.c:L206`). `UNVERIFIED`: downstream hardware clock |
| `0xF007` | `0xF007` | `CAPTURE_CTL` | R/W | PROVEN | `[1:0]` capture run; S sets bit 4 (`0x10`) alongside `pll_fixed_program(5)` on 4:2:0 input (`src/ms2131s/hdmi_input.c:L3199`) |
| `0xF00E` | `0xF00E` | `CLK_GATE` | R/W | MEASURED | Non-S: one-hot slot gate (`0->0x08, 1->0x04, 2->0x02, 8/frac->0x01`; idle `0x04` MS2130, `0x05` MS2131); S: bit `n` (`1 << n`) gates frac PLL `n=0..5`, boot sets `|= 0x3F` (`src/ms2131s/pixel_clock_pll.c:L176`, `src/ms2131s/hdmi_input.c:L742`) |
| `0xF026` | - | `SLOT_PWR1` | R/W | PROVEN | Non-S integer PLL power-up step 2 (`0->0x04, 1->0x01, 2->0x02, 8->0x10`); absent on S (repurposed in `0xF025..0xF027` audio rate triplet) (`src/ms2131/pixel_clock_pll.c:L234`) |
| `0xF027` | - | `SLOT_PWR2` | R/W | PROVEN | Non-S integer PLL power-up step 3; absent on S (`src/ms2131/pixel_clock_pll.c:L236`) |
| `0xF028` | - | `SLOT_HOLD` | R/W | PROVEN | Non-S integer PLL reset/hold mask (held set while slot is down); absent on S (`src/ms2131/pixel_clock_pll.c:L232`, `L237`, `L257`) |
| `0xF051` | `0xF051` | `TIMER0_EN` | R/W | PROVEN | XDATA Timer 0 run enable (`0` stop, `1` run) (`src/ms2131/cpu_clock.c:L130-L132`) |
| `0xF052` | `0xF052` | `TIMER0_RELOAD` | R/W | MEASURED | XDATA Timer 0 16-bit LE reload at `0xF052..0xF053` (`0x0075` at 24 MHz, `0x00EA` at 48 MHz) (`src/ms2131/cpu_clock.c:L126-L129`) |
| `0xF054` | `0xF054` | `TIMER0_PEND_CLR` | W/R | MEASURED | Write `0x00` to clear Timer 0 pending interrupt; reads back `0x01` in dumps (`src/ms2131/housekeeping_and_timer0.c:L94`, `docs/notes/s-series-map.md`) |
| `0xF055` | `0xF055` | `INT1_PEND_CLR` | W | PROVEN | Write `0x00` first in `int1_isr` to acknowledge `INT1` (`src/ms2131s/housekeeping_and_timer0.c:L240`) |
| `0xFF13` | - | `CPU_CLK_SEL` | R/W | MEASURED | Non-S bit 0 switches CPU clock from 24 MHz XTAL to integer PLL slot 0 (`MEASURED` P8: `0xFF10..0xFF13 = 02 01 00 00` on V2 MS2130/MS2131 vs undecoded `FF FF FF FF` on V3 MS2130S/MS2131S; replaced by `SFR 0xFC` on S; `src/ms2131/cpu_clock.c:L110`) |

Clock/timer SFRs:

| SFR | Name | Access | Status | Description |
|---|---|---|---|---|
| `0xBC` | `T1_BC` | R/W | MEASURED | Timer 1 32-bit LE byte 0 (LSB; `MEASURED`: reads back live running ~24/~48 MHz up-counter; `src/ms2131/cpu_clock.c:L144-L148`) |
| `0xBD` | `T1_BD` | R/W | MEASURED | Timer 1 32-bit LE byte 1 (`MEASURED`: live running up-counter; `src/ms2131/cpu_clock.c:L146`) |
| `0xBE` | `T1_BE` | R/W | MEASURED | Timer 1 32-bit LE byte 2 (`MEASURED`: live running up-counter; `src/ms2131/cpu_clock.c:L147`) |
| `0xBF` | `T1_BF` | R/W | MEASURED | Timer 1 32-bit LE byte 3 (MSB; `MEASURED`: live running up-counter; `src/ms2131/cpu_clock.c:L148`) |
| `0xFC` | - | R/W | MEASURED | S-only `CPU_CLK_SFR`: written `0x01` after PLL `n=0` lock to switch CPU from 24 MHz XTAL to 48 MHz PLL (`MEASURED` P12: reads `0x00` on 24 MHz MS2130S vs `0x01` on 48 MHz MS2131S; `src/ms2131s/pixel_clock_pll.c:L96`, `L284`) |

## 5. Timers and Delay Scaling

### 5.1 XDATA Timer 0 (`0xF051..0xF054`)

`PROVEN` (`src/ms2131/cpu_clock.c:L124-L135`,
`src/ms2131/housekeeping_and_timer0.c:L87-L95`,
`src/ms2131s/housekeeping_and_timer0.c:L219-L231`, `L269-L280`):

- Timer 0 is a vendor XDATA block at `0xF051..0xF054` (moved `+0x4F` from
  MS2109 `0xF002..0xF006`; `docs/notes/register-naming.md`), routed to standard
  8051 vector `0x000B` (`TR0 = 1`, `ET0 = 1`). Standard 8051 `TH0`/`TL0` are
  never written.
- Reload formula: `reload = (cpu_mhz * 5000) / 1024`:
  - At 24 MHz: 117 (`0x0075`) (`MEASURED` on `ms2131` and `b30s`).
  - At 48 MHz: 234 (`0x00EA`) (`MEASURED` on `b31s`).
  - Yields a 5 ms tick period if the hardware prescaler divides `cpu_mhz` by
    1024 (`INFERRED`).
- `timer0_isr` increments `tick_count`, `uptime`, `frame_count` (plus `d_41` on
  `b31s`/`z6` and `logo_tmr0` on `z6`), advances `usb_idle_elapsed` up to
  `dev_config.usb_idle_timeout`, and writes `TIMER0_PEND_CLR = 0`.

### 5.2 32-Bit SFR Timer 1 (`SFR 0xBC..0xBF`)

`MEASURED` and `PROVEN` (`src/ms2131/cpu_clock.c:L140-L151`,
`src/ms2131/fps_servo_timer1.c:L102-L168`,
`src/ms2131s/housekeeping_and_timer0.c:L251-L262`, `L286-L297`):

- Timer 1 is a 32-bit up-counter programmed via `SFR 0xBC..0xBF` (LE32) with
  `reload = 0xFFFFFFFF - cpu_mhz * 1000000UL`, enabled via `TR1 = 1`, `ET1 = 1`
  (vector `0x001B`). Standard `TH1`/`TL1` are never written.
  - At 24 MHz: `0xFE91C9FF` (`MEASURED`: live `0xC5` reads across MS2130,
    MS2131, and MS2130S advance at ~24 MHz toward `0xFFFFFFFF`, proving
    `SFR 0xBC..0xBF` reads back the live running counter, not a static reload
    latch).
  - At 48 MHz: `0xFD2393FF` (`MEASURED`: live `0xC5` reads on MS2131S advance
    at ~48 MHz toward `0xFFFFFFFF`).
- **Non-S handler (`fps_lock_irq`, 378 B)**: Clears `TF1`, uses `int1_tick_count`
  as a 1-second frame count to adjust `OTG_HTOTAL` (`0xF622`) in 50 px steps
  for 60 fps YUY2 (`>= 1600` px wide; note the up-step arm is dead due to a
  vendor bug clearing `htotal_up_votes` unconditionally on line 132), runs the
  lag detector on `0xF58E[5,1]` + `0xF582[7]` for `>= 30` fps YUY2, then resets
  `int1_tick_count = 0`.
- **S-series handler (`fps_lock_irq`, 26 B stub)**: Clears `TF1` and resets
  `int1_tick_count = 0` only; both the htotal servo and lag detector are
  removed.

### 5.3 Busy-Wait Loops and HDMI RX I2CM Scaling

`PROVEN` / `MEASURED`:

- `delay_units(n)` (`src/ms2131/cpu_clock.c:L155-L164`,
  `src/ms2131s/cpu_clock.c:L26-L35`) and its twin `delay_units_copy(n)` (for
  bit-banged I2C) loop `t = ((cpu_mhz + 6) / 12) * n` times around two
  `_nop_()` instructions (`2 * n` turns at 24 MHz, `4 * n` turns at 48 MHz).
- `spin2(n)` calls `delay_units(250)` four times per `n` (1000 units per `n`,
  treated as ~1 ms by callers; `src/ms2131/cpu_clock.c:L180-L188`).
- **HDMI RX PHY I2C timing (`I2CM_PHYG3_SS_CNTS 0xE2E0`)**: `clock_rate_apply`
  computes `((cpu_mhz) << 16) | (cpu_mhz * 11 / 10)` (`src/ms2131/hdmi_rx_phy.c:L1014-L1026`,
  `src/ms2131s/ms7200_drv_hdmi_rx.c:L490-L501`):
  - 24 MHz (`ms2131`, `lib2027`, `b30s`): `0x0018001A` (`MEASURED`).
  - 48 MHz (`b31s`, `z6`): `0x00300034` (`MEASURED`).

Note for `open-ms213x`: PLL lock polls must be bounded
because Probe P10 shows `+0x16` bit 2 does not set on lower-VCO PLLs (~1.3-1.6 GHz).

## 6. Cross-Variant Comparison Matrix

| Property | `ms2131` / `lib2027` | `b31s` / `z6` | `b30s` |
|---|---|---|---|
| CPU clock | 24 MHz (XTAL, `0xFF13 = 0x00`) | 48 MHz (PLL `n=0` + `SFR 0xFC = 0x01`) | 24 MHz (XTAL, `SFR 0xFC = 0x00`) |
| `0xFF10..0xFF13` readback | `02 01 00 00` (`MEASURED`) | `FF FF FF FF` (`MEASURED`) | `FF FF FF FF` (`MEASURED`) |
| PLL blocks | Integer slots 0/1/2/8 + frac slot 4 (4..340 MHz) | 6x frac PLLs `0xD100 + 0x40*n` (4..600 MHz) | 6x frac PLLs `0xD100 + 0x40*n` (4..600 MHz) |
| Programmed PLLs | Slot 1 250 MHz, Slot 2 180 MHz, Slot 4 `960/div` + `0xF006` | `n=0` 48, `n=1` 150, `n=2` 200, `n=3` pixclk, `n=5` fixed (4:2:0) | `n=1` 150, `n=2` 200, `n=3` pixclk, `n=5` fixed (4:2:0) |
| `TIMER0_RELOAD` (`0xF052`) | `0x0075` | `0x00EA` | `0x0075` |
| Timer 1 reload (`SFR 0xBC..0xBF`) | `0xFE91C9FF` (378 B servo ISR) | `0xFD2393FF` (26 B stub ISR) | `0xFE91C9FF` (26 B stub ISR) |
| `I2CM_PHYG3_SS_CNTS` (`0xE2E0`) | `0x0018001A` | `0x00300034` | `0x0018001A` |

## 7. Known Errata / Do Not Hallucinate

- `UNVERIFIED` (`0xF003..0xF00D` bit labels): Early notes proposed
  `CLK_EN0..2` / `RST_REL0..2` for `0xF003..0xF005` / `0xF00B..0xF00D` by
  MS7200 analogy, but the bit pairing breaks on `0xF004`/`0xF00C` and
  `0xF005`/`0xF00D` (`docs/notes/register-naming.md`). Do not assign fabricated
  clock-enable or reset-release names to those bits.
- `MEASURED` (HDMI RX counter clock base on 48 MHz S builds, Probe P1): 48 MHz
  MS2131S (`SFR 0xFC = 0x01`, `0xE2E0 = 0x00300034`, `0xF052 = 0x00EA`) keeps
  ALL DWC HDMI RX measurement counters (`0xE09C`, `0xE148`, `0xE15C`, `0xE160`)
  strictly on the **24 MHz XTAL / 384 MHz** base across 6 live modes
  (3840x2160p60 Y420 297.07 MHz through 640x480p60 25.21 MHz; 1080p60:
  `0xE09C = 0x000362FF`, `MD_HT0>>16 = 5689`, `MD_VSC = 1777`, `MD_VTC = 400009`),
  confirming why 48 MHz S firmware retains the 24 MHz timing constants
  ([hdmi-rx-tx.md](hdmi-rx-tx.md), [registers.md](registers.md)).
- `MEASURED` (PLL status `+0x16` bit 2 high-VCO range, Probe P10): Live
  MS2130S + MS2131S probing rules out the earlier integer-vs-fractional
  hypothesis. Fractional PLL3 on MS2130S (2361.6 MHz VCO) and integer PLL1
  (2400 MHz VCO) both read `0x07`, whereas integer PLL0 (1536 MHz VCO on
  MS2131S) and fractional PLL2/PLL3 (1280..1612.8 MHz VCO) all read `0x03`;
  disabled PLL0/PLL5 read `0x02`, and absent PLL4 reads `0x00`. Bit 2 tracks
  high-VCO range (~2.0-2.4 GHz), explaining why `pixclk_wait_ready` times out
  harmlessly on lower-VCO PLLs. `UNVERIFIED`: `+0x10` bit 0 latch semantics
  (`docs/notes/s-series-map.md`).
- `PROVEN` (XDATA Timer 0 vs MCS-51 `TH0`/`TL0`): Timer 0 reload and enable
  live in XDATA `0xF051..0xF054`, NOT in 8051 core `SFR 0x8A/0x8C`
  (`TL0`/`TH0`). Likewise, MS2109 `0xF002..0xF006` timer offsets do not apply
  to MS213x (`docs/notes/register-naming.md`).
