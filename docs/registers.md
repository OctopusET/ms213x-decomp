# Master Register Reference and Live Silicon HID Probes

Complete register index for the MacroSilicon MS213x (MS2130, MS2131) and
MS213xS (MS2130S, MS2131S) families, merging both ground-truth name tables
(`data/regs/ms213x-names.tsv`, `data/regs/ms213xs-names.tsv`), generated headers
(`src/ms2131/ms213x_regs.h:L1-L270`, `src/ms2131s/ms213x_regs.h:L1-L247`,
`src/ms2130s/ms213x_regs.h:L1-L247`), Synopsys DWC3 definitions
(`src/ms2131/dwc3.h:L1-L217`, `src/ms2131s/dwc3.h:L1-L218`), and verified
unnamed/S-only register blocks.

**Conventions**:
- Only exact macro names present in `ms213x_regs.h`, `dwc3.h`, or the TSVs appear in the
  `Name` column; unnamed registers use `-`.
- Evidence tags:
  - `MEASURED`: Confirmed directly on live silicon via read-only HID captures or live USB/HDMI sweeps.
  - `PROVEN`: Derived unambiguously from byte-exact matched firmware under `src/ms2131/`,
    `src/ms2131s/`, `src/ms2130s/`, or corroborated by vendor SDK + matched firmware.
    Static TSV entries without direct live silicon confirmation stay `PROVEN` or `INFERRED`.
  - `INFERRED`: Deduced from code context or naming without direct silicon confirmation.
  - `UNVERIFIED`: Accessed by firmware (or candidate ID) whose hardware semantics are not yet
    confirmed on silicon.
  - `CONTRADICTED`: Prior-art claim refuted by firmware or silicon (Section 5 only).
- Non-S and S XDATA register blocks are cross-referenced to their chapter docs:
  [memory-map.md](memory-map.md), [clocks-pll.md](clocks-pll.md), [spi-flash.md](spi-flash.md),
  [hdmi-rx-tx.md](hdmi-rx-tx.md), [edid-ddc.md](edid-ddc.md), [video-pipeline.md](video-pipeline.md),
  [usb-dwc3.md](usb-dwc3.md), [uvc-uac.md](uvc-uac.md), [hid-vendor-protocol.md](hid-vendor-protocol.md),
  [s-series-diff.md](s-series-diff.md), [audio-asrc-mixer.md](audio-asrc-mixer.md),
  [osd-logo-dma.md](osd-logo-dma.md).

---

## 1. Table A: 8051 Special Function Registers (`0x80..0xFF`)

Includes all 44 named SFRs from `data/regs/ms213x-names.tsv:L5-L48` plus the 9 unnamed
vendor SFRs exposed in the HID `0xC5`/`0xC6` whitelist (`src/ms2131/vendor_cmd_channel.c:L660-L718`,
`src/ms2131s/vendor_cmd_channel.c:L889-L957`, `src/ms2130s/vendor_cmd_channel.c:L830-L896`).
Non-S whitelists 23 SFRs (R/W); S whitelists 26 writable / 27 readable (adds `0xFA`, `0xFC`,
`0xFE` R/W and `0xFD` R/O). `SFR 0xFF` (`BANK`) is S-only and is NOT in the HID whitelist.

| SFR | Name | Access | HID `0xC5`/`0xC6` | Status | Description |
|---|---|---|---|---|---|
| `0x80` | `P0` | R/W | Both R/W | MEASURED | Port 0 data (`lib2027` DDC `P0.0/P0.1`; S `P0.5` HDCP strap, `P0.6` mic detect) |
| `0x81` | `SP` | R/W | None | PROVEN | MCS-51 stack pointer (`0x4B` on `ms2131`/`b31s`/`b30s`, `0x58` on `z6`) |
| `0x82` | `DPL` | R/W | None | PROVEN | MCS-51 data pointer low byte |
| `0x83` | `DPH` | R/W | None | PROVEN | MCS-51 data pointer high byte |
| `0x87` | `PCON` | R/W | None | PROVEN | MCS-51 power control |
| `0x88` | `TCON` | R/W | Both R/W | MEASURED | MCS-51 timer/external-int control (`TR0`, `TR1`, `TF1`) |
| `0x89` | `TMOD` | R/W | Both R/W | MEASURED | MCS-51 timer mode |
| `0x8A` | `TL0` | R/W | None | PROVEN | MCS-51 Timer 0 low (MS213x Timer 0 uses XDATA `0xF051..0xF054`, not `TL0/TH0`) |
| `0x8B` | `TL1` | R/W | None | PROVEN | MCS-51 Timer 1 low (MS213x Timer 1 reload uses `SFR 0xBC..0xBF`) |
| `0x8C` | `TH0` | R/W | None | PROVEN | MCS-51 Timer 0 high |
| `0x8D` | `TH1` | R/W | None | PROVEN | MCS-51 Timer 1 high |
| `0x8E` | `-` | R/W | Both R/W | INFERRED | Bracketed `|= 0x07` / `&= 0xF9` around paged SDRAM word window `0xF057`/`0xF058` (`INFERRED`: `CKCON` MOVX stretch by analogy; `UNVERIFIED`: cycle count) |
| `0x90` | `P1` | R/W | Both R/W | MEASURED | Port 0 direction (1 = input/release, 0 = output) |
| `0x98` | `SCON` | R/W | Both R/W | PROVEN | MCS-51 UART control |
| `0x99` | `SBUF` | R/W | Both R/W | PROVEN | MCS-51 UART data buffer |
| `0xA0` | `P2` | R/W | Both R/W | MEASURED | Port 2 data (`P2.0` LED/GPIO0, `P2.1` HDCP strap or S `mode_key`, `P2.2` SPI CS#, `P2.3/P2.4` I2C, `P2.6/P2.7` LED/detect) |
| `0xA1` | `P1_CFG` | R/W | Both R/W | INFERRED | Per-pin config for `P0`/`P1` pair (`UNVERIFIED`: pull-up enable likely; `data/regs/ms213x-names.tsv:L26`) |
| `0xA2` | `-` | R/W | Both R/W | MEASURED | Vendor SFR (`SFR_A2` in `vendor_cmd_channel.c`); `MEASURED`: idle `0x00` on V2 vs `0x64` on V3; `UNVERIFIED`: bit semantics |
| `0xA8` | `IE` | R/W | None | PROVEN | MCS-51 interrupt enable (`EA`, `ET0`, `ET1`, `EX1`) |
| `0xAA` | `-` | R/W | Both R/W | MEASURED | Vendor SFR (`SFR_AA` in `vendor_cmd_channel.c`); `MEASURED`: idle `0xD9` across all 4 chips; `UNVERIFIED`: bit semantics |
| `0xB0` | `P3` | R/W | Both R/W | MEASURED | Port 2 direction (1 = input/release, 0 = output; `MEASURED`: idle `0xFA` on MS2130/MS2131/MS2131S vs `0xFF` on MS2130S where `P3.2` CS# stays input) |
| `0xB1` | `P3_CFG` | R/W | Both R/W | INFERRED | Per-pin config for `P2`/`P3` pair (`INFERRED`: pull-up enable; `MEASURED`: idle `0xFF` on all 4 chips; `data/regs/ms213x-names.tsv:L27`) |
| `0xB2` | `-` | R/W | Both R/W | MEASURED | Vendor SFR (`SFR_B2` in `vendor_cmd_channel.c`); `MEASURED`: idle `0x00` across all 4 chips; `UNVERIFIED`: bit semantics |
| `0xB8` | `IP` | R/W | None | PROVEN | MCS-51 interrupt priority |
| `0xBA` | `-` | R/W | Both R/W | MEASURED | Vendor SFR (`SFR_BA` in `vendor_cmd_channel.c`); `MEASURED`: idle `0x03` across all 4 chips; `UNVERIFIED`: bit semantics |
| `0xBC` | `T1_BC` | R/W | Both R/W | MEASURED | 32-bit Timer 1 byte 0 (LSB); `PROVEN`: 1 s reload `0xFFFFFFFF - cpu_mhz*1e6`; `MEASURED`: reads back live running ~24/~48 MHz up-counter (not static reload latch) |
| `0xBD` | `T1_BD` | R/W | Both R/W | MEASURED | 32-bit Timer 1 byte 1 (`MEASURED`: live running up-counter on read) |
| `0xBE` | `T1_BE` | R/W | Both R/W | MEASURED | 32-bit Timer 1 byte 2 (`MEASURED`: live running up-counter on read) |
| `0xBF` | `T1_BF` | R/W | Both R/W | MEASURED | 32-bit Timer 1 byte 3 (MSB; `MEASURED`: live running up-counter on read) |
| `0xC7` | `SPIM_CFG` | R/W | Both R/W | MEASURED | SPI master config (`|= 0xD0` init; `z6` `[1:0]=div[1:0]`, `[3:2]=mode[1:0]`; `MEASURED`: boots `0x10` uninitialized on MS2130S where SPI opcodes wedge MCU vs `0xD0` on MS2130/MS2131/MS2131S; `src/ms2131s/lut_pad_spi_init_b1.c:L106-L109`) |
| `0xC8` | `SPIM_CMD` | R/W | Both R/W | MEASURED | SPI master command/status: bit 7 `SPIM_DONE` polled/acked, write `0xC0` after word (`data/regs/ms213x-names.tsv:L33`) |
| `0xC9` | `SPIM_DATA` | R/W | Both R/W | MEASURED | SPI master TX/RX data shift register (1 B single or 4 B burst FIFO) |
| `0xCA` | `SPIM_CTRL` | R/W | Both R/W | MEASURED | SPI master control: `[7:6]` burst mode; `z6` `[1:0]=div[3:2]` (`src/ms2131s/lut_pad_spi_init_b1.c:L105-L107`) |
| `0xD0` | `PSW` | R/W | None | PROVEN | MCS-51 program status word |
| `0xD1` | `REGA_D0` | R/W | None | PROVEN | SFR Window A data byte 0 (LE32 access to DWC3 `0xC110..0xC89F`, non-incrementing) |
| `0xD2` | `REGA_D1` | R/W | None | PROVEN | SFR Window A data byte 1 |
| `0xD3` | `REGA_D2` | R/W | None | PROVEN | SFR Window A data byte 2 |
| `0xD4` | `REGA_D3` | R/W | None | PROVEN | SFR Window A data byte 3 |
| `0xD5` | `REGA_ADDR_L` | R/W | None | PROVEN | SFR Window A 16-bit target address low byte |
| `0xD6` | `REGA_ADDR_H` | R/W | None | PROVEN | SFR Window A 16-bit target address high byte |
| `0xD9` | `REGB_D0` | R/W | None | PROVEN | SFR Window B data byte 0 (LE32 access to DWC3 DMA RAM `0x0000..0xFFFF`) |
| `0xDA` | `REGB_D1` | R/W | None | PROVEN | SFR Window B data byte 1 |
| `0xDB` | `REGB_D2` | R/W | None | PROVEN | SFR Window B data byte 2 |
| `0xDC` | `REGB_D3` | R/W | None | PROVEN | SFR Window B data byte 3 (auto-increments address on access) |
| `0xDD` | `REGB_ADDR_L` | R/W | None | PROVEN | SFR Window B 16-bit DMA RAM address low byte |
| `0xDE` | `REGB_ADDR_H` | R/W | None | PROVEN | SFR Window B 16-bit DMA RAM address high byte |
| `0xE0` | `ACC` | R/W | None | PROVEN | MCS-51 accumulator |
| `0xF0` | `B` | R/W | None | PROVEN | MCS-51 B register |
| `0xFA` | `-` | R/W | S-only R/W | MEASURED | S-only vendor SFR (`MEASURED` P12: idle `0x01` on MS2130S/MS2131S; `UNVERIFIED`: bit semantics; `src/ms2131s/vendor_cmd_channel.c:L915`, `L952`) |
| `0xFC` | `-` | R/W | S-only R/W | MEASURED | S-only CPU clock select (`MEASURED` P12: `0x00` = 24 MHz XTAL on MS2130S, `0x01` = 48 MHz PLL0 on MS2131S; replaces non-S `CPU_CLK_SEL 0xFF13`; `src/ms2131s/pixel_clock_pll.c:L96`) |
| `0xFD` | `-` | R | S-only R/O | MEASURED | S-only read-only vendor SFR (`MEASURED` P12: idle `0x02` on MS2130S/MS2131S; `UNVERIFIED`: bit semantics; `src/ms2131s/vendor_cmd_channel.c:L954`) |
| `0xFE` | `-` | R/W | S-only R/W | MEASURED | S-only vendor SFR (`MEASURED` P12: idle `0x00` on MS2130S/MS2131S; `UNVERIFIED`: bit semantics; `src/ms2131s/vendor_cmd_channel.c:L917`, `L955`) |
| `0xFF` | `BANK` | W | None | PROVEN | S-only 8051 code bank select (`L51_BANK.A51` `?B_MODE 4` stubs at `0x0100..0x0143`; `UNVERIFIED`: readability) |

---

## 2. Table B: Unified XDATA MMIO Register Index (`0xD090..0xFFFF`)

Covers all 214 non-S entries (`data/regs/ms213x-names.tsv`), all 191 S entries
(`data/regs/ms213xs-names.tsv`), and verified unnamed/S-only register blocks.

### 2.1 `0xD090..0xD2FF`: Audio Serial Port, PLLs, and S-Series ASRC/Mixer

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xD090` | `0xD090` | `-` | R/W | MEASURED | Audio serial port ctrl: set bit 1, clear bit 0 (reset `0x01`, live S `0x02`; `b30s` literal `0x0003D090` is 250000, not this reg) |
| `0xD091` | `0xD091` | `ASP_MCLK_BY_800` | R/W | MEASURED | 16-bit LE (`D091:D092`) `MCLK / 800` (`0x3C00` = 12.288 MHz; `data/regs/ms213x-names.tsv:L251`) |
| `0xD093` | `0xD093` | `ASP_MCLK_RATIO` | R/W | MEASURED | `[1:0]` 8.192 MHz shift, `[6:4]` `log2(MCLK / 64*fs)` (`MEASURED` P7: `0x10` invariant across UAC Alt 1/2/3 on MS2131S; `data/regs/ms213x-names.tsv:L252`) |
| `-` | `0xD095` | `-` | R/W | MEASURED | Bit 5 cleared in S `audio_serial_port_init` (`MEASURED` P7: `0xD2` invariant across UAC Alt 1/2/3; `UNVERIFIED`: bit semantics; `src/ms2131s/hdmi_input.c:L900`) |
| `0xD096` | `0xD096` | `ASP_FORMAT` | R/W | MEASURED | `[2:0]` channels (`0..3` = 1/2/6/8 ch), `[6:4]` bits (`0..3` = 8/16/24/32 b); reset `0x11`, live S `0x21` (`MEASURED` P7: invariant `0x21` across UAC Alt 1/2/3, tracks HDMI RX ASP not UAC; `data/regs/ms213x-names.tsv:L253`) |
| `0xD097..0xD09A` | `0xD097..0xD09A` | `-` | R/W | UNVERIFIED | Reset `10 32 54 76`; non-S writes pair sums `((a+b)<<4)` (dead in `ms2131`, live in `lib2027`); untouched on S (`src/ms2131/audio_serial_port.c:L145-L148`) |
| `0xD09B` | `0xD09B` | `-` | R/W | MEASURED | Written `0xFF` (reset `0x40`, live S `0xFF`, `docs/notes/register-naming.md`) |
| `0xD09C` | `-` | `-` | R/W | UNVERIFIED | Bit 3 set by non-S `d0_block_init` (dead in `ms2131`, live in `lib2027`, `src/ms2131/hdmi_input.c:L2151`) |
| `0xD09D` | `0xD09D` | `UAC_MUTE` | R/W | PROVEN | UAC Feature Unit `SET_CUR` mute byte (`data/regs/ms213x-names.tsv:L257`) |
| `0xD0A7..0xD0AC` | `0xD0A7..0xD0AC` | `-` | R/W | MEASURED | ASP init constants (`A7[7:4]=0xB`, `A8=0x30`, `A9=0x20`, `AA=0x01`, `AB=0x03`, `AC=0x00`; `docs/notes/register-naming.md`) |
| `0xD100` | `-` | `PLL_SLOTS` | R/W | PROVEN | Non-S 16-byte PLL slots `0xD100 + (slot << 4)` (slots `0,1,2,8` int; slot 4 frac); on S replaced by 6 frac PLLs `0xD100 + 0x40*n` (`n=0..5`) |
| `-` | `0xD100..0xD116` | `-` | R/W | MEASURED | S fractional PLL instance 0 (CPU 48 MHz on `b31s`/`z6`; unprogrammed on 24 MHz `b30s`; `src/ms2131s/pixel_clock_pll.c:L28-L45`) |
| `0xD140` | `0xD140` | `FRACPLL_CTL` | R/W | MEASURED | `[7:4]` VCO band (1 <= 1.48 GHz, 2 above), `[2:0]` enable (0=on); S inst 1 (150 MHz) (`data/regs/ms213x-names.tsv:L100`) |
| `0xD141` | `0xD141` | `FRACPLL_CTL1` | R/W | MEASURED | Bit 1 tracks enable, bit 6 cleared before programming (`data/regs/ms213x-names.tsv:L263`) |
| `0xD143` | `0xD143` | `FRACPLL_CTL3` | R/W | PROVEN | `(fine << 4) | (mid << 2)` from `pll_table` (`0x20` for reachable entry; `data/regs/ms213x-names.tsv:L264`) |
| `0xD145` | `0xD145` | `FRACPLL_POSTDIV_SEL` | R/W | MEASURED | Post-divider index `0..7`: `fout = VCO / 2^(sel + 1)` (`data/regs/ms213x-names.tsv:L101`) |
| `0xD147` | `0xD147` | `FRACPLL_FRAC_EN` | R/W | MEASURED | Bit 0 enables 20-bit fraction; S clears bit 5 after post-div (`data/regs/ms213x-names.tsv:L168`) |
| `0xD148` | `0xD148` | `FRACPLL_NINT` | R/W | MEASURED | Integer multiplier `VCO / 24 MHz` (`data/regs/ms213x-names.tsv:L102`) |
| `0xD149` | `0xD149` | `FRACPLL_FRAC` | R/W | MEASURED | 20-bit LE (`D149:D14B`) fractional part `((VCO % 2400) << 20) / 2400` (`data/regs/ms213x-names.tsv:L103`) |
| `0xD14F` | `0xD14F` | `FRACPLL_CTL15` | R/W | PROVEN | Written 0 after post-divider, before enable (`data/regs/ms213x-names.tsv:L265`) |
| `0xD150` | `0xD150` | `FRACPLL_CTL16` | R/W | PROVEN | Written 1 last after enable (`INFERRED`: load strobe; does not latch cleanly, `docs/notes/s-series-map.md`) |
| `0xD156` | `0xD156` | `FRACPLL_STATUS` | R | MEASURED | `[2:0]` ready/lock bits polled for 7; `MEASURED` (P10): bit 2 tracks high-VCO range (~2.0-2.4 GHz: `2361.6`/`2400 MHz -> 0x07`, `1280..1612.8 MHz -> 0x03`, off `PLL0/5 -> 0x02`, absent `PLL4 -> 0x00`; `data/regs/ms213x-names.tsv:L104`) |
| `-` | `0xD180..0xD196` | `-` | R/W | MEASURED | S fractional PLL instance 2 (200 MHz, 1600 MHz VCO -> `0xD196 = 0x03`; `FRACPLL_*` layout at `+0x00..+0x16`, `docs/notes/s-series-map.md`) |
| `-` | `0xD1C0..0xD1D6` | `-` | R/W | MEASURED | S fractional PLL instance 3 (output pixel clock `htotal*vtotal*fps`; `MEASURED` P10: fractional 2361.6 MHz VCO reads `0xD1D6 = 0x07` on MS2130S vs `1280 MHz -> 0x03` on MS2131S; `docs/notes/s-series-map.md`) |
| `-` | `0xD200..0xD216` | `-` | R/W | MEASURED | S PLL slot 4 (`MEASURED` P10: unused, reads all `0x00` including `0xD216 = 0x00` on both MS2130S and MS2131S) |
| `-` | `0xD240..0xD25E` | `-` | R/W | MEASURED | S PLL instance 5 (31-byte fixed constant block on 4:2:0 input; `MEASURED` P10: idle off `0xD240 = 0x37`, `0xD256 = 0x02` on MS2130S/MS2131S; `docs/notes/s-series-map.md`) |
| `-` | `0xD280..0xD282` | `-` | R/W | MEASURED | Bit 0 enabled on each in S `audio_pads_init` (`MEASURED`: idle `01 01 01` on MS2131S vs `00 00 00` on MS2130S; `src/ms2131s/hdmi_input.c:L944-L946`) |
| `0xF0A0` | `0xD284` | `AUD_MIX1` | R/W | MEASURED | 2-byte MIX1 (`+0` mode 8=pass/9=sum, `+1` sel `0x00`=A/`0xFF`=B; `data/regs/ms213x-names.tsv:L258`) |
| `0xF0A2` | `0xD286` | `AUD_MIX2` | R/W | MEASURED | 2-byte MIX2 (`+0` mode, `+1` sel; `data/regs/ms213x-names.tsv:L259`) |
| `0xF0A4` | `0xD288` | `AUD_MIX3` | R/W | MEASURED | 2-byte MIX3 (`+0` mode, `+1` sel; `data/regs/ms213x-names.tsv:L260`) |
| `-` | `0xD28D` | `-` | R/W | MEASURED | S I2S input muxes: `[2:1]` MUX1, `[4:3]` MUX2, `[6:5]` MUX3 (`src/ms2131s/hdmi_input.c:L961-L980`) |
| `-` | `0xD28E` | `-` | R/W | MEASURED | S output muxes: `[1:0]` MUX4, `[3:2]` MUX5, `[5:4]` HD TX (`src/ms2131s/hdmi_input.c:L982-L1024`) |
| `-` | `0xD28F` | `-` | R/W | UNVERIFIED | Bit 4 toggled in `XSKJ001` click-free switch (`docs/notes/audio-routing.md`) |
| `-` | `0xD292` | `-` | R/W | UNVERIFIED | Written `0xFF` in S `audio_pads_init` (`src/ms2131s/hdmi_input.c:L947`) |
| `-` | `0xD294..0xD296` | `-` | R/W | UNVERIFIED | `D294`/`D296`: reset `0x80`, zeroed/restored around `XSKJ001` audio switch (`docs/notes/audio-routing.md`) |
| `-` | `0xD2A1` | `-` | R/W | MEASURED | Bit 2 cleared before `codec_init` on `b31s`/`z6` (`INFERRED`: MCLK/I2S enable; `MEASURED`: idle `0x20` on MS2131S vs `0x24` on MS2130S; `src/ms2131s/main.c:L654`) |
| `-` | `0xD2A2..0xD2A6` | `-` | R/W | MEASURED | `D2A2`, `D2A4`, `D2A6`: `0x09/0x09/0x09` for 2-ch (idle and UAC Alt 1/2) vs `0x00/0x00/0x00` for 6-ch (UAC Alt 3) (`MEASURED` P7 on live MS2131S; `src/ms2131s/new_b1ab12.c:L150-L160`) |

### 2.2 `0xDF00..0xDFFF`: Candidate Revision / Identity Range

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xDF00..0xDF0F` | `0xDF00..0xDF0F` | `-` | R | MEASURED | `MEASURED` (P8): `0xDF00..0xDF0F` reads bus-float `0xFF` across all 4 chips (MS2130, MS2131, MS2130S, MS2131S); no silicon revision or part ID |

### 2.3 `0xE000..0xEFFF`: Synopsys DWC HDMI RX (32-bit LE Port)

All registers in `0xE000..0xEFFF` are 32-bit little-endian words accessed via `reg32_port.c`
at identical addresses on non-S and S (`data/regs/ms213x-names.tsv`,
`data/regs/ms213xs-names.tsv`, `docs/notes/s-series-map.md`).

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xE000` | `0xE000` | `HDMI_SETUP_CTRL` | R/W | MEASURED | Bit 0 HDMI RX hot-plug assert (`MEASURED`: `0x00` low while wedged -> `0x01` active lock on MS2131S; `hdmi_rx_controller_hpd_set`, `data/regs/ms213x-names.tsv:L223`) |
| `0xE080` | `0xE080` | `HDMI_MODE_RECOVER` | R/W | PROVEN | Written `0x30150020` in `hdmi_rx_config` (`data/regs/ms213x-names.tsv:L182`) |
| `0xE084` | `0xE084` | `HDMI_ERROR_PROTECT` | R/W | PROVEN | Written `0x3F18` in `hdmi_rx_config` (`data/regs/ms213x-names.tsv:L183`) |
| `0xE090` | `0xE090` | `HDMI_SYNC_CTRL` | R/W | MEASURED | `[29:28]` = 1 or 2 HDCP data enable (`MEASURED`: `0x10000014` locked on MS2131S; `data/regs/ms213x-names.tsv:L224`) |
| `0xE094` | `0xE094` | `HDMI_CKM_EVLTM` | R/W | MEASURED | Clock measure evaluation time (`MEASURED`: `0x0112FFF0` on MS2131S; `data/regs/ms213x-names.tsv:L184`) |
| `0xE098` | `0xE098` | `HDMI_CKM_F` | R/W | MEASURED | Clock measure range (`MEASURED`: `0xFFFF0800` on MS2131S; `data/regs/ms213x-names.tsv:L185`) |
| `0xE09C` | `0xE09C` | `HDMI_CKM_RESULT` | R | MEASURED | Bit 17 stable, `[15:0]` count: `f_TMDS = count * 24 MHz / 4095` (`MEASURED` P1: strictly 24 MHz base on 48 MHz MS2131S across 6 modes, 1080p60 `0x000362FF`, 4K60 Y420 `0x0003C5FF`; `data/regs/ms213x-names.tsv:L49`) |
| `0xE0A8` | `0xE0A8` | `HDMI_DCM_CTRL` | R/W | PROVEN | `[5:2] = 2` deep colour status clear after 2 frames (`data/regs/ms213x-names.tsv:L225`) |
| `0xE0B0` | `0xE0B0` | `HDMI_VM_CFG_CH_0_1` | R/W | MEASURED | Video mute fill colour ch 0/1; bit 15 (`0xE0B1[7]`) set for YCbCr 4:4:4/4:2:0 (`MEASURED` P1: `0x00008000` on 4K60 Y420 vs `0x00000000` RGB; `data/regs/ms213x-names.tsv:L186`) |
| `0xE0B4` | `0xE0B4` | `HDMI_VM_CFG_CH_2` | R/W | PROVEN | `[15:0]` video mute fill colour ch 2; bit 15 set for YCbCr 4:4:4/4:2:2 (`data/regs/ms213x-names.tsv:L187`) |
| `0xE0BC` | `0xE0BC` | `HDMI_STS` | R | MEASURED | `[31:28]` colour depth, `[9:8]` sync polarity (`MEASURED` P9: `[9:8]=11` `0x0F004740` on `+H+V` 4K60/1080p60 vs 00 `0x0F004440`/`0x0F004040` on `-H-V` 2560x1440/1024x768/640x480/720x480; `data/regs/ms213x-names.tsv:L226`) |
| `0xE0C0` | `0xE0C0` | `HDCP_CTRL` | R/W | MEASURED | Bit 0 HDCP 1.x encryption enable (`data/regs/ms213x-names.tsv:L227`) |
| `0xE0CC` | `0xE0CC` | `HDCP_BKSV1` | R/W | PROVEN | HDCP 1.x KSV window (`E0CC` + `E0D0` BKSV0, 5 KSV bytes; `data/regs/ms213x-names.tsv:L105`) |
| `0xE0D8` | `0xE0D8` | `HDCP_KEY1` | W | MEASURED | HDCP 1.x private key write port (`E0D8` + `E0DC` KEY0, 40 x 56-bit; reads 00 back; `data/regs/ms213x-names.tsv:L106`) |
| `0xE0FC` | `0xE0FC` | `HDCP_STS` | R | PROVEN | Bit 9 HDCP status (`data/regs/ms213x-names.tsv:L228`) |
| `0xE144` | `0xE144` | `MD_HCTRL2` | R/W | MEASURED | Written `0x223A` in `hdmi_rx_config` (`MEASURED`: `0x0000223A` on MS2131S; `data/regs/ms213x-names.tsv:L188`) |
| `0xE148` | `0xE148` | `MD_HT0` | R | MEASURED | `[31:16]` (`0xE14A`) line period in 384 MHz ticks (`hfreq = 384e6 / val`; `MEASURED` P1: strictly 384 MHz on 48 MHz MS2131S, 5689 at 1080p60; `data/regs/ms213x-names.tsv:L189`) |
| `0xE14C` | `0xE14C` | `MD_HT1` | R | MEASURED | `[31:16]` (`0xE14E`) input `htotal` (2200 at 1080p; `data/regs/ms213x-names.tsv:L50`) |
| `0xE15C` | `0xE15C` | `MD_VSC` | R | MEASURED | Vertical sync width in **24 MHz** clocks (not 120 MHz; `MEASURED` P1 on 48 MHz MS2131S: 1777 = 5.00 lines at 1080p60; `data/regs/ms213x-names.tsv:L51`) |
| `0xE160` | `0xE160` | `MD_VTC` | R | MEASURED | 24-bit LE frame duration in 24 MHz clocks (`fps = 24e6 / val`; `MEASURED` P1 on 48 MHz MS2131S: 400009 = 59.999 Hz at 1080p60/4K60; `data/regs/ms213x-names.tsv:L52`) |
| `0xE168` | `0xE168` | `MD_VAL` | R | MEASURED | `[15:0]` vertical active lines (matches `0xE18C`; `data/regs/ms213x-names.tsv:L107`) |
| `0xE16C` | `0xE16C` | `MD_VTH` | R/W | MEASURED | Written `0x0A92` in `hdmi_rx_config` (`MEASURED`: `0x00000A92` on MS2131S; `data/regs/ms213x-names.tsv:L190`) |
| `0xE170` | `0xE170` | `MD_VTL` | R | MEASURED | Vertical total lines (`data/regs/ms213x-names.tsv:L53`) |
| `0xE174` | `0xE174` | `MD_IL_CTRL` | R/W | MEASURED | `[31:24] = 0x11` in `hdmi_rx_config` (`MEASURED`: `0x112342FC` on MS2131S; `data/regs/ms213x-names.tsv:L229`) |
| `0xE180` | `0xE180` | `MD_STS` | R | MEASURED | `(& 0x1107) == 0x1107` sync valid; bit 3 `ILACE` (`MEASURED`: `0x00007F07` locked 1080p60 on MS2131S; `data/regs/ms213x-names.tsv:L230`) |
| `0xE184` | `0xE184` | `MD_HTIMING1` | R | MEASURED | `[15:0]` h active, `[31:16]` (`0xE186`) h blank (`data/regs/ms213x-names.tsv:L54`) |
| `0xE188` | `0xE188` | `MD_HTIMING2` | R | MEASURED | `[15:0]` h front porch, `[31:16]` (`0xE18A`) h sync (`data/regs/ms213x-names.tsv:L55`) |
| `0xE18C` | `0xE18C` | `MD_VTIMING1` | R | MEASURED | `[15:0]` v active, `[31:16]` (`0xE18E`) v blank (`data/regs/ms213x-names.tsv:L56`) |
| `0xE190` | `0xE190` | `MD_VTIMING2` | R | MEASURED | `[15:0]` v front porch, `[31:16]` (`0xE192`) v sync (`data/regs/ms213x-names.tsv:L57`) |
| `0xE194` | `0xE194` | `MD_VTIMING3` | R | MEASURED | `[15:0]` v back porch (`data/regs/ms213x-names.tsv:L58`) |
| `0xE198` | `0xE198` | `MD_HTIMING1_LL` | R | MEASURED | `[15:0]` h active, `[31:16]` (`0xE19A`) h blank (`data/regs/ms213x-names.tsv:L169`) |
| `0xE19C` | `0xE19C` | `MD_HTIMING2_LL` | R | MEASURED | `[15:0]` h front porch, `[31:16]` (`0xE19E`) h sync (`data/regs/ms213x-names.tsv:L108`) |
| `0xE240` | `0xE240` | `AUD_FIFO_CTRL` | R/W | PROVEN | Bit 0 audio FIFO reset; S also sets bit 17 in `hdmi_rx_config` (`data/regs/ms213x-names.tsv:L231`) |
| `0xE258` | `0xE258` | `AUD_MUTE_CTRL` | R/W | PROVEN | `[6:5]` auto-mute select, cleared in `hdmi_rx_config` (`data/regs/ms213x-names.tsv:L232`) |
| `0xE260` | `0xE260` | `AUD_SAO_CTRL` | R/W | PROVEN | `[10:1]` I2S and S/PDIF output disables (`data/regs/ms213x-names.tsv:L233`) |
| `0xE27C` | `0xE27C` | `AUD_FIFO_STS` | R | MEASURED | `[4:0]` audio FIFO status (`MEASURED` P4: `0x06` during active 48 kHz HDMI PCM vs `0x00` silent/idle; `data/regs/ms213x-names.tsv:L234`) |
| `0xE2C0` | `0xE2C0` | `SNPS_PHYG3_CTRL` | R/W | PROVEN | Written `0x52` before / `0x50` after PHY programming (`data/regs/ms213x-names.tsv:L59`) |
| `0xE2C8` | `0xE2C8` | `IREG_INDEX` | R/W | PROVEN | Indirect PHY register index (`0x03, 0x08, 0x0D, 0x31, 0x51, 0x71, 0x72`; `data/regs/ms213x-names.tsv:L109`) |
| `0xE2CC` | `0xE2CC` | `IREG_WDATA` | W | PROVEN | Indirect PHY 16-bit write data (zero-extended to 32 b; `data/regs/ms213x-names.tsv:L170`) |
| `0xE2D0` | `0xE2D0` | `IREG_RDATA` | R | MEASURED | Indirect PHY read data (valid when `0xEFE0[30:28] == 1`; reads `0x4440` after boot; `data/regs/ms213x-names.tsv:L110`) |
| `0xE2D4` | `0xE2D4` | `IREG_CMD` | W | PROVEN | Indirect PHY op: 1 = write, 2 = read (reads back 0; `data/regs/ms213x-names.tsv:L171`) |
| `0xE2E0` | `0xE2E0` | `I2CM_PHYG3_SS_CNTS` | R/W | MEASURED | I2CM PHY SCL counts `(clk_MHz << 16) | (1.1 * clk_MHz)`: `0x0018001A` at 24 MHz, `0x00300034` at 48 MHz (`data/regs/ms213x-names.tsv:L60`) |
| `0xE2E4` | `0xE2E4` | `PHY_MODE` | R/W | PROVEN | Low nibble running PHY mode index (`data/regs/ms213x-names.tsv:L111`) |
| `0xE330` | `0xE330` | `PDEC_ACRM_CTRL` | R/W | PROVEN | `[4:2] = 5` CTS change interrupt threshold (`data/regs/ms213x-names.tsv:L235`) |
| `0xE33C` | `0xE33C` | `PDEC_ERR_FILTER` | R/W | PROVEN | `[11:0]` set in `hdmi_rx_config` (`data/regs/ms213x-names.tsv:L236`) |
| `0xE344` | `0xE344` | `PDEC_ASP_ERR` | R | PROVEN | Audio sub-packet error counter (compared against `0x80`; `data/regs/ms213x-names.tsv:L237`) |
| `0xE360` | `0xE360` | `PDEC_STS` | R | MEASURED | Bit 28 `DVIDET` (`MEASURED` P4: `0x10000001` idle -> `0x00010001` silent -> `0x00000001` active PCM -> `0x00210001` post-audio; companion `PDEC_AUD_STS 0xE364` reads `0x00` / `0x81` / `0x01`; `data/regs/ms213x-names.tsv:L191`) |
| `0xE368` | `0xE368` | `PDEC_VSI_PAYLOAD0` | R | PROVEN | HDMI VSI InfoFrame: `[7:5]` video format, `[15:8]` HDMI_VIC, `[23:20]` 3D (`data/regs/ms213x-names.tsv:L238`) |
| `0xE380` | `0xE380` | `PDEC_GCP_AVMUTE` | R | MEASURED | GCP: bit 1 AVMUTE, `[7:4]` colour depth (`MEASURED` P4: `0x00` idle, `0x01` active HDMI; `data/regs/ms213x-names.tsv:L239`) |
| `0xE390` | `0xE390` | `PDEC_ACR_CTS` | R | MEASURED | 20-bit HDMI ACR CTS (`MEASURED` P4: 148500 on 1080p60 48 kHz PCM; stays latched/stale after audio stops; `data/regs/ms213x-names.tsv:L112`) |
| `0xE394` | `0xE394` | `PDEC_ACR_N` | R | MEASURED | 20-bit HDMI ACR N (`MEASURED` P4: 6144 on 48 kHz PCM; stays latched/stale after audio stops; `data/regs/ms213x-names.tsv:L192`) |
| `0xE3A0` | `0xE3A0` | `PDEC_AVI_HB` | R | MEASURED | AVI InfoFrame header word (`[27:24]` pixel repetition PR, `[31:30]` YQ; `MEASURED` P4: `0x00D70D02` 1080p60; `data/regs/ms213x-names.tsv:L193`) |
| `0xE3A4` | `0xE3A4` | `PDEC_AVI_PB` | R | MEASURED | AVI InfoFrame PB1..PB4 (`[30:24]` VIC, `[19:18]` Q; `MEASURED` P4: `0x10800800` 1080p60 RGB, `0x61808860` 4K60 Y420; `data/regs/ms213x-names.tsv:L194`) |
| `0xE3C8` | `0xE3C8` | `PDEC_AIF_PB0` | R | MEASURED | Audio InfoFrame PB0: `[2:0]` CC, `[9:8]` SS, `[12:10]` SF, `[31:24]` CA (`MEASURED` P4: `0x00000000` on CTA-861 PB1=0 source while `PDEC_AIF_HB 0xE3C4` flips `0x00710A01 -> 0x01710A01`; `data/regs/ms213x-names.tsv:L240`) |
| `0xE400` | `0xE400` | `CEAVID_CONFIG` | R/W | PROVEN | Bit 31 video FIFO reset; bit 1 driven by `ceavid_bit1_apply` (`data/regs/ms213x-names.tsv:L241`) |
| `0xE408` | `0xE408` | `CEAVID_HCONFIG_LO` | R/W | PROVEN | `h_blank << 16 | h_active` (`data/regs/ms213x-names.tsv:L242`) |
| `0xE40C` | `0xE40C` | `CEAVID_HCONFIG_HI` | R/W | PROVEN | `h_front << 16 | h_sync` (`data/regs/ms213x-names.tsv:L243`) |
| `0xE410` | `0xE410` | `CEAVID_VCONFIG_LO` | R/W | PROVEN | `v_blank << 16 | v_active` (`data/regs/ms213x-names.tsv:L244`) |
| `0xE414` | `0xE414` | `CEAVID_VCONFIG_HI` | R/W | PROVEN | `v_front << 16 | v_sync` (`data/regs/ms213x-names.tsv:L245`) |
| `0xE800` | `0xE800` | `HDMI20_CONTROL` | R/W | PROVEN | Character error detector: `[12:8]` read en, bit 14 clear sel, bit 15 clear (`data/regs/ms213x-names.tsv:L246`) |
| `0xE808` | `0xE808` | `SCDC_CONFIG` | R/W | PROVEN | Bit 0 set with errdet read enable (`data/regs/ms213x-names.tsv:L247`) |
| `0xE824` | `0xE824` | `SCDC_REGS1` | R | PROVEN | `[31:16]` ch 0 character error count (bit 31 valid; `data/regs/ms213x-names.tsv:L248`) |
| `0xE828` | `0xE828` | `SCDC_REGS2` | R | PROVEN | `[15:0]` ch 1, `[31:16]` ch 2 character error counts (`data/regs/ms213x-names.tsv:L249`) |
| `0xEF80` | `0xEF80` | `PDEC_ISTS` | R | PROVEN | PDEC interrupt status (`data/regs/ms213x-names.tsv:L195`) |
| `0xEF88` | `0xEF88` | `PDEC_ICLR` | W1C | PROVEN | Write 1 to clear `PDEC_ISTS` (`data/regs/ms213x-names.tsv:L196`) |
| `0xEFB0` | `0xEFB0` | `AFIFO_ISTS` | R | PROVEN | Audio FIFO interrupt status (`data/regs/ms213x-names.tsv:L197`) |
| `0xEFB8` | `0xEFB8` | `AFIFO_ICLR` | W1C | PROVEN | Write 1 to clear `AFIFO_ISTS` (`data/regs/ms213x-names.tsv:L198`) |
| `0xEFC8` | `0xEFC8` | `MD_ISTS` | R | PROVEN | Mode detection interrupt status (`data/regs/ms213x-names.tsv:L199`) |
| `0xEFD0` | `0xEFD0` | `MD_ICLR` | W1C | PROVEN | Write 1 to clear `MD_ISTS` (`data/regs/ms213x-names.tsv:L200`) |
| `0xEFE0` | `0xEFE0` | `HDMI_ISTS` | R | MEASURED | HDMI interrupt status; `[30:28]` IREG port completion code (`data/regs/ms213x-names.tsv:L172`) |
| `0xEFE8` | `0xEFE8` | `HDMI_ICLR` | W1C | PROVEN | Write 1 to clear `HDMI_ISTS` (`0x70` acks IREG; `data/regs/ms213x-names.tsv:L201`) |
| `0xEFF0` | `0xEFF0` | `SW_RST` | W | MEASURED | Controller soft reset (1 = main, `0x10` = audio on S; reads 0; `data/regs/ms213x-names.tsv:L202`) |

### 2.4 `0xF000..0xF1FF`: System Control, Timers, Paged Window, Audio Clock, Input Staging, Fill DMA

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF003..0xF005` | `0xF003..0xF005` | `-` | R/W | MEASURED | Unit bring-up enables paired with `0xF00B..0xF00D` (`UNVERIFIED`: exact bit meanings; `docs/notes/register-naming.md`; `0xF003[6]` polled by `z6` OSD) |
| `0xF006` | `0xF006` | `-` | R/W | MEASURED | Non-S pixel divider `div - 1` (`960 MHz / div`); S only ORs `0x04` on 4:2:0 input (`docs/notes/register-naming.md`) |
| `0xF007` | `0xF007` | `CAPTURE_CTL` | R/W | MEASURED | Non-S `[1:0]` path release, `[6:4]` pixel mux; S `[7,1:0]` path release, bit 4 4:2:0, `[6:5]` half-width (`data/regs/ms213x-names.tsv:L62`, `docs/notes/s-series-map.md`) |
| `0xF008` | `0xF008` | `-` | R/W | MEASURED | Bit 2 cleared on non-S; conditionally set for high-rate MJPEG on S (reads `0x30` idle; `docs/notes/register-naming.md`) |
| `-` | `0xF00A` | `-` | R/W | PROVEN | S audio bring-up sets bit 3 (`audio_pads_init`), bit 1 on 192 kHz (`audio_in_rate_set`), bit 2 in `XSKJ001` (`src/ms2131s/new_b1ab12.c:L76`) |
| `0xF00B..0xF00D` | `0xF00B..0xF00D` | `-` | R/W | MEASURED | Paired with `0xF003..0xF005` (`INFERRED`: reset-release order, bit pairing breaks on `F004/F00C`; `docs/notes/register-naming.md`) |
| `0xF00E` | `0xF00E` | `CLK_GATE` | R/W | MEASURED | Non-S PLL slot gate (`0->0x08, 1->0x04, 2->0x02, 8->0x01`); S frac PLL `n` gate = bit `n` (`0..5`, `0x3F`; `data/regs/ms213x-names.tsv:L267`) |
| `0xF010..0xF013` | `-` | `-` | R/W | MEASURED | Non-S written `44 44 44 04` once in `hdmi_input_start`; absent on S (`docs/notes/register-naming.md`) |
| `0xF014` | `0xF014` | `-` | R/W | MEASURED | Written `0x33`/`0x23` on path up and `0x32` on stop (`docs/notes/register-naming.md`) |
| `0xF015` | `0xF015` | `UNIT_OFF` | R/W | MEASURED | Bit 0 stream stop, bit 3 drops RX HPD, bits 2 and 4 audio route off (`data/regs/ms213x-names.tsv:L268`) |
| `0xF016` | `0xF016` | `-` | R/W | MEASURED | Bit 6 HW DDC select (`INFERRED`); S clears bit 7 when `MUX5=2` (`docs/notes/register-naming.md`) |
| `0xF017..0xF01D` | `0xF017..0xF01D` | `-` | R/W | MEASURED | Pad config nibbles (`F018[7:4]`, `F01A[3:0]` cleared in S audio init; `F01D` touched by S `stream_state_sync`; `docs/notes/register-naming.md`) |
| `0xF01F` | `0xF01F` | `PIN_MUX` | R/W | MEASURED | Bit 4 SPI master enable, bit 6 S `MUX5=2` (USB OUT), `[6:5]` cleared on ASP init, bit 7 cleared for codec I2C (`data/regs/ms213x-names.tsv:L61`) |
| `0xF024` | `0xF024` | `SRC_DETECT` | R | MEASURED | `MEASURED` (P6): `0x00` unplugged idle across all 4 chips vs `0x01` whenever HDMI 5 V source is cabled (including prior to RX HPD assertion; `data/regs/ms213x-names.tsv:L113`) |
| `-` | `0xF025` | `-` | R/W | MEASURED | S audio rate triplet byte 0 (mirrors `0xF084`: `0x40`/`0x80`/`0xFF`; `MEASURED` P6/P7: `0x80` 96 kHz Alt 1/boot vs `0x40` 48 kHz Alt 2/3 on MS2131S; `src/ms2131s/new_b1ab12.c:L65-L82`) |
| `0xF026` | `-` | `SLOT_PWR1` | R/W | MEASURED | Non-S integer PLL slot power step 1 (`data/regs/ms213x-names.tsv:L269`; on S, `0xF026` is audio rate triplet byte 1 = `0x71`/`0x6F`) |
| `0xF027` | `-` | `SLOT_PWR2` | R/W | MEASURED | Non-S integer PLL slot power step 2 (`data/regs/ms213x-names.tsv:L270`; on S, `0xF027` is audio rate triplet byte 2 = `0x02`) |
| `0xF028` | `-` | `SLOT_HOLD` | R/W | MEASURED | Non-S integer PLL slot hold (`0->0x04, 1->0x01, 2->0x02, 8->0x10`; `data/regs/ms213x-names.tsv:L114`) |
| `0xF030` | `-` | `IN_FORMAT_A` | R/W | PROVEN | Non-S input format: bit 0 2160p/4:2:0, bit 1 4:2:2, bit 4 enable, bit 5 4:2:0 (`data/regs/ms213x-names.tsv:L122`) |
| `0xF031` | `-` | `IN_WIN_CTRL` | R/W | PROVEN | Non-S input window ctrl: bit 7 active window valid, bit 0 enable (`data/regs/ms213x-names.tsv:L123`) |
| `0xF032` | `-` | `IN_HSYNC` | R/W | PROVEN | Non-S 16-bit LE (`F032:F033`) input h sync width (`data/regs/ms213x-names.tsv:L119`) |
| `0xF034` | `-` | `IN_HWIN_END` | R/W | PROVEN | Non-S 16-bit LE (`F034:F035`) input h active end exclusive (`data/regs/ms213x-names.tsv:L120`) |
| `0xF036` | `-` | `IN_HWIN_START` | R/W | PROVEN | Non-S 16-bit LE (`F036:F037`) input h active start (`data/regs/ms213x-names.tsv:L121`) |
| `0xF038` | `-` | `IN_COLOUR_CTRL` | R/W | PROVEN | Non-S capture input colour: bit 1 non-RGB, bit 5 1920x2160 double (`data/regs/ms213x-names.tsv:L124`) |
| `0xF039` | `-` | `IN_FORMAT_B` | R/W | PROVEN | Non-S `0xA4 | code` (`[1:0]`: 0=RGB, 1=4:4:4, 2=4:2:2, 3=other; `data/regs/ms213x-names.tsv:L125`) |
| `0xF03A` | `-` | `IN_PIXEL_REP` | R/W | PROVEN | Non-S `[7:4]` AVI pixel repetition PR (`data/regs/ms213x-names.tsv:L126`) |
| `0xF03C` | `0xF03C` | `CSC_CTRL` | R/W | PROVEN | `[1:0]` input / `[3:2]` output CSC (0=RGB, 1=4:4:4, 2=4:2:2; `data/regs/ms213x-names.tsv:L127`) |
| `0xF03D` | `0xF03D` | `PIXEL_REP_CTRL` | R/W | PROVEN | `[7:4]` pixel repetition, bit 3 set (`data/regs/ms213x-names.tsv:L128`) |
| `0xF041` | `0xF041` | `-` | R | MEASURED | Input activity watchdog polled by `housekeeping_pass` (00 idle, 01/`F0`/`F2` live; `docs/notes/register-naming.md`) |
| `0xF04C` | `0xF04C` | `-` | R/W | MEASURED | Bit 0 capture path release, bit 1 MJPEG format, bit 2 S direct MJPEG (`docs/notes/register-naming.md`) |
| `0xF04D` | `-` | `-` | R/W | MEASURED | Non-S `[6:5]` set on capture release, cleared on park (`0x60` active; absent on S; `docs/notes/register-naming.md`) |
| `0xF050` | `0xF050` | `-` | R/W | MEASURED | Bit 0 set on capture park, cleared on release (`docs/notes/register-naming.md`) |
| `0xF051` | `0xF051` | `TIMER0_EN` | R/W | PROVEN | Hardware Timer 0 enable (0=stop, 1=run; `data/regs/ms213x-names.tsv:L115`) |
| `0xF052` | `0xF052` | `TIMER0_RELOAD` | R/W | MEASURED | 16-bit LE (`F052:F053`) Timer 0 reload (`0x75` low at 24 MHz, `0xEA` at 48 MHz; `data/regs/ms213x-names.tsv:L116`) |
| `0xF054` | `0xF054` | `TIMER0_PEND_CLR` | W | MEASURED | Written 0 at end of `timer0_isr` (reads `0x01` on silicon; `data/regs/ms213x-names.tsv:L117`) |
| `0xF055` | `0xF055` | `INT1_PEND_CLR` | W | PROVEN | Written 0 at start of `int1_isr` (`data/regs/ms213x-names.tsv:L118`) |
| `0xF056` | `0xF056` | `-` | R/W | MEASURED | Bit 0 set once in `hdmi_rx_front_init` (`0x01` in all dumps; `docs/notes/register-naming.md`) |
| `0xF057` | `0xF057` | `-` | R/W | PROVEN | Paged SDRAM word window page low `WIN_PAGE_LO` (`page[7:0]`, maps XDATA `0x8000..0x8FFF`; `src/ms2131s/paged_word_window.c:L9`) |
| `0xF058` | `0xF058` | `-` | R/W | PROVEN | Paged SDRAM word window `WIN_PAGE_HI`: bit 7 enable, `[6:0]` `page[14:8]`; `0x00` closes window (`src/ms2131s/paged_word_window.c:L10-L11`) |
| `0xF060..0xF061` | `0xF060..0xF061` | `-` | R/W | MEASURED | `F060[1:0]=3` in `hdmi_rx_config`; `F061[2]` RX audio clk en, `[3]` stream_start, `[6]` audio_init, S `[5:4]` (`docs/notes/register-naming.md`) |
| `0xF062` | `0xF062` | `EDID_GATE` | R/W | MEASURED | Bit 7 opens write access to upstream `EDID_RAM` `0xF900..0xFAFF` (`MEASURED`: boots `0x00` on all 4 chips; `data/regs/ms213x-names.tsv:L63`) |
| `0xF063` | `0xF063` | `-` | R/W | MEASURED | Bit 3 EDID reset release, bit 1 audio DLL reset release, bits 2/4 `FC00` audio divider reset (`docs/notes/register-naming.md`) |
| `0xF065` | `0xF065` | `-` | R/W | MEASURED | Bit 3 HD TX audio = HD RX (S), bit 4 audio route `[3]` (`MEASURED`: V2 idle `0x08` MS2130 vs `0x18` MS2131), bit 2 route 14, S bit 0 direct high-res (`docs/notes/register-naming.md`) |
| `-` | `0xF06C` | `-` | R/W | MEASURED | S path flags: bit 0 bypass (`PATH_MODE & 0x20`), `[2:1]` halved stage-1/output width (`MEASURED` P2: `0x06` normal, `0x07` BGR3 1080p, `0x04` 4K60 Y420 idle, `0x02` dual-pixel 1440p NV12 1280x1440; `0xF06D/0xF06E = 00/02` for BGR3; `src/ms2131s/hdmi_input.c:L2919`) |
| `-` | `0xF06F` | `-` | R/W | MEASURED | S NV12 mode flag: bit 0 set for NV12 (`fmt == 3`; `MEASURED` P2: `0x01` NV12 vs `0x00` YUYV/MJPG/BGR3), `[2:0]` cleared otherwise (`src/ms2131s/hdmi_input.c:L1225-L1232`) |
| `0xF070` | `-` | `FRAME_BYTES` | R | MEASURED | Non-S 24-bit LE (`F070:F072`) live frame byte size (JPEG length in MJPEG; `data/regs/ms213x-names.tsv:L64`) |
| `0xF082` | `0xF082` | `-` | W | MEASURED | Written `0x00` once per `usb_start` (`docs/notes/register-naming.md`) |
| `0xF084..0xF086` | `0xF084..0xF086` | `-` | R/W | MEASURED | Audio rate preset triplet (`40 71 02` 48k, `80 71 02` 96k, `FF 6F 02` 192k S; `docs/notes/register-naming.md`) |
| `0xF098` | `-` | `-` | R/W | MEASURED | Non-S bits 4 and 0 set in `audio_init` (`0x11`; absent on S; `docs/notes/register-naming.md`) |
| `0xF0A6` | `-` | `-` | R/W | MEASURED | Non-S bit 0: 1 = I2S1 out from HDMI RX, 0 = `AUD_MIX3` (`INFERRED`; `AUD_MIX1..3` `0xF0A0..0xF0A5` listed in Table 2.1) |
| `0xF0B0` | `0xF0B0` | `AUD_CTRL` | R/W | MEASURED | Bit 0 enable, bit 2 UAC mute, S bit 3 run, S `[5:4]` width, S bit 6 6-ch (`MEASURED` P7: `0x18` idle -> `0x19` Alt 1 / `0x09` Alt 2 / `0x49` Alt 3 on MS2131S; `data/regs/ms213x-names.tsv:L250`) |
| `0xF0B1..0xF0B8` | `0xF0B1..0xF0B8` | `-` | R/W | MEASURED | Audio clock/FIFO block (`F0B1=0xF1`, `F0B2=0x0F`, `F0B3=0`, `F0B4=0xFF`, `F0B5/B8=0x1F`, `F0B6=0xDF`; `docs/notes/register-naming.md`) |
| `-` | `0xF0B9..0xF0BB` | `-` | R/W | MEASURED | S-only: ORed with `0x10`, `0x32`, `0x54` in `audio_clk_block_init` (`MEASURED`: reads `10 32 54` on MS2130S; `src/ms2131s/hdmi_input.c:L777-L779`) |
| `0xF106` | `0xF706` | `EP5_XFER_SIZE` | R/W | PROVEN | 16-bit LE (`+0:+1`) USB endpoint slot 5 transfer size (relocated `+0x600` on S; `data/regs/ms213x-names.tsv:L129`) |
| `-` | `0xF110..0xF11D` | `-` | R/W | PROVEN | S scaler/path aux regs (`F110[4]`, `F112=0x27`, `F119`, `F11B[0]`, `F11C:F11D` output width copy; `src/ms2131s/hdmi_input.c:L1229-L1236`, `L2638-L2644`) |
| `0xF120` | `0xF720` | `ISO_CTL` | R/W | MEASURED | UVC ISO streamer control (`0x80` idle / `0x05` / `0x89` live streaming; `MEASURED` P2/P11: verified on all 4 chips at `0xF120` V2 vs `0xF720` V3; `data/regs/ms213x-names.tsv:L65`) |
| `-` | `0xF120` | `-` | R/W | MEASURED | S SDRAM fill DMA `SDRAM_FILL_CTRL`: `0x03` start, bit 1 busy, `0x00` stop (`MEASURED` P11: all `0x00` across `0xF120..0xF12A` on idle MS2130S/MS2131S; `src/ms2131s/osd_fill_b1.c:L20`, `L69-L76`) |
| `-` | `0xF121..0xF123` | `-` | W | MEASURED | S SDRAM fill DMA 24-bit LE word count (`MEASURED` P11: idle `0x00` on V3; `src/ms2131s/osd_fill_b1.c:L59-L61`) |
| `0xF124` | `0xF724` | `ISO_WINDOW` | R/W | MEASURED | 16-bit LE (`+0:+1`) 2x transfer window bytes (`MEASURED` P11: `0x7800` at `0xF124` V2 vs `0x8000` at `0xF724` V3; `data/regs/ms213x-names.tsv:L66`) |
| `-` | `0xF124..0xF126` | `-` | W | MEASURED | S SDRAM fill DMA 24-bit LE base word address (`MEASURED` P11: idle `0x00` on V3; `src/ms2131s/osd_fill_b1.c:L64-L66`) |
| `0xF126` | `0xF726` | `ISO_BYTES` | R/W | MEASURED | 16-bit LE (`+0:+1`) transfer window bytes (`MEASURED` P11: `0x3C00` at `0xF126` V2 vs `0x4000` at `0xF726` V3; `data/regs/ms213x-names.tsv:L67`) |
| `-` | `0xF127..0xF12A` | `-` | W | MEASURED | S SDRAM fill DMA 32-bit LE fill pattern word (`MEASURED` P11: idle `0x00` on V3; `src/ms2131s/osd_fill_b1.c:L53-L56`) |
| `0xF128` | `0xF728` | `ISO_BUF_ADDR` | R/W | MEASURED | 16-bit LE (`+0:+1`) endpoint buffer address (`MEASURED` P11: `0xF920` on V2 `0xF128` and V3 `0xF728`; `data/regs/ms213x-names.tsv:L68`) |
| `0xF12A` | `0xF72A` | `ISO_PKT_SIZE16` | R/W | PROVEN | `(max_packet & 0x7FF) >> 4` on HS format 3 path (relocated `+0x600` on S; `data/regs/ms213x-names.tsv:L69`) |
| `0xF12E` | `0xF72E` | `ISO_PACKETS` | R/W | PROVEN | Packets per interval when `> 1` (relocated `+0x600` on S; `data/regs/ms213x-names.tsv:L70`) |
| `-` | `0xF130..0xF136` | `-` | R/W | MEASURED | S input format staging: `F130[1:0]` colour code (`MEASURED` P2: `0x10` RGB, `0x11` idle, `0x13` 4K60 Y420), `F131[5]` latches `0x20` on 4:2:0 (`0x08 -> 0x28`), `F136[3:2]=0x08` on BGR3 (`src/ms2131s/hdmi_input.c:L2565-L2587`, `L3792-L3797`) |
| `-` | `0xF141..0xF151` | `-` | R/W | PROVEN | S direct-MJPEG frame tick block (`F141..F144` frame ticks, `F145..F148` margin, `F149..F14C` active, `F150=0x40`, `F151=0xFF/0x10`; `src/ms2131s/hdmi_input.c:L2686-L2701`) |

### 2.5 `0xF200..0xF4FF`: USB Bring-Up and Double-Read Range

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF209` | `0xF209` | `-` | R/W | MEASURED | Written `0x02` in `usb_f2_init` (`docs/notes/register-naming.md`) |
| `0xF20E` | `0xF20E` | `-` | R/W | MEASURED | Written `0x08` in `lib2027` (clears bit 4 from reset `0x18`; `docs/notes/register-naming.md`) |
| `0xF215` | `0xF215` | `-` | R/W | MEASURED | Written `0x01` once per `usb_start` (`docs/notes/register-naming.md`) |
| `0xF21B` | `0xF21B` | `-` | R/W | MEASURED | Written `0x3F` during USB start-up window, `0x3C` after `usb_idle_timeout` (`docs/notes/register-naming.md`) |
| `0xF21E` | `0xF21E` | `-` | R/W | MEASURED | Written `0x58` in `usb_reenumerate` (`docs/notes/register-naming.md`) |
| `0xF221` | `0xF221` | `-` | R/W | MEASURED | Written `0x03` in `usb_f2_init` (`docs/notes/register-naming.md`) |
| `0xF300..0xF4FF` | `0xF300..0xF4FF` | `-` | R/W | PROVEN | Hardware double-read window in HID `0xB5` (`vendor_cmd_channel.c` performs two sequential reads per byte) |

### 2.6 `0xF500..0xF9FF`: RX Front End, Window Blocks, Scaler, OTG, S Streamer, Non-S MJPEG, EDID

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF507..0xF514` | `0xF507..0xF514` | `-` | R/W | MEASURED | HDMI RX front-end setup (`F507[2]`, `F508[6:4]`, `F510=0x19` bit 3 cleared during `z6` OSD, `F513=0x30`, `F514[1]=0`; `docs/notes/register-naming.md`) |
| `0xF580..0xF5BF` | `0xF580..0xF5BF` | `-` | R/W | MEASURED | SDRAM Window Block 0 (`F581[5,0]`, `F582[7,6,3]` freeze, `F583=0x10`/`0x0D`, `F584..F5AA` 21-bit LE bounds + 16-bit widths, `F58B[7]`, `F58C=0x25`, `F58E[5,1]`, `F5A4[2]`; `docs/notes/register-naming.md`) |
| `0xF5C0` | `0xF5C0` | `-` | R/W | MEASURED | RX EQ probe strobe/status bit 0 (`docs/notes/register-naming.md`) |
| `0xF5C1` | `0xF5C1` | `RX_EQ_TAP` | R/W | MEASURED | `[4:0]` analog HDMI RX equalizer tap (`0..31`; `data/regs/ms213x-names.tsv:L261`) |
| `0xF5C2..0xF5ED` | `0xF5C2..0xF5ED` | `-` | R/W | MEASURED | RX EQ defaults & probe (`F5C2=0x20`, `F5C3[3:0]=0`, `F5CF[7]` reset pulse / `[5]`, `F5D6=0x03`, `F5E0` probe, `F5E5=0x51`, `F5EA[2:1]`, `F5ED[0]`; `docs/notes/register-naming.md`) |
| `0xF600` | `0xF600` | `-` | R/W | MEASURED | Bit 0 set by `f600_bit0_set` (reads 0 after write; `docs/notes/s-series-map.md`) |
| `0xF601` | `0xF604` | `-` | R/W | MEASURED | Stage-1 horizontal decimation `[5:2]` (`04/08/10/20/30`; `MEASURED` P2: S `0xF604 = 0x47` H-bypass vs `0x4B` H-downscale; `docs/notes/s-series-map.md`) |
| `0xF604` | `0xF610` | `SCALER_IN_W` | R/W | MEASURED | 16-bit LE stage-1 scaler input width (`data/regs/ms213x-names.tsv:L71`, `data/regs/ms213xs-names.tsv:L118`) |
| `0xF606` | `0xF614` | `OUT_WIDTH` | R/W | MEASURED | 16-bit LE stage-1 scaler output/window width (`data/regs/ms213x-names.tsv:L72`, `data/regs/ms213xs-names.tsv:L120`) |
| `0xF609` | `0xF605..0xF606` | `-` | R/W | MEASURED | Stage-1 vertical decimation (non-S `F609[7:0]`; S `F605[7:4]` low nibble, `F606[7:2]` high nibble `<< 2`; `MEASURED` P2: S `0xF605 = 0x33` V-bypass vs `0x03` V-downscale; `docs/notes/s-series-map.md`) |
| `0xF60C` | `0xF612` | `SCALER_IN_H` | R/W | MEASURED | 16-bit LE stage-1 scaler input height (`data/regs/ms213x-names.tsv:L73`, `data/regs/ms213xs-names.tsv:L119`) |
| `0xF60E` | `0xF616` | `OUT_HEIGHT` | R/W | MEASURED | 16-bit LE stage-1 scaler output/window height (`data/regs/ms213x-names.tsv:L74`, `data/regs/ms213xs-names.tsv:L121`) |
| `-` | `0xF618` | `-` | R/W | MEASURED | S `[2:0]` capture mode: 3 = NV12, 1 = scaler YUY2/MJPEG, 0 = RGB24/direct MJPEG (`MEASURED` P2 across all 4 UVC formats; `src/ms2131s/hdmi_input.c:L1224-L1231`) |
| `0xF620` | `0xF620` | `-` | R/W | MEASURED | Bit 0 OTG update strobe (self-clearing on silicon, polled `50 x spin2(1)` on S; `src/ms2131s/hdmi_input.c:L2008-L2025`) |
| `0xF621` | `-` | `OTG_CTRL` | R/W | PROVEN | Non-S OTG control byte (`data/regs/ms213x-names.tsv:L130`) |
| `0xF622` | `0xF638` | `OTG_HTOTAL` | R/W | MEASURED | 16-bit LE programmed output `htotal` (`data/regs/ms213x-names.tsv:L131`, `data/regs/ms213xs-names.tsv:L79`) |
| `0xF624` | `0xF63A` | `OTG_VTOTAL` | R/W | MEASURED | 16-bit LE programmed output `vtotal` (NV12 on S uses `vtotal + vactive/2`; `data/regs/ms213x-names.tsv:L132`, `data/regs/ms213xs-names.tsv:L80`) |
| `-` | `0xF624` | `-` | R/W | MEASURED | S stage-2 scaler output width LE16 (`F624:F625`, collides with non-S `OTG_VTOTAL`; `docs/notes/s-series-map.md`) |
| `0xF626` | `0xF63C` | `OTG_HSYNC` | R/W | MEASURED | 16-bit LE output `hsync` width (`data/regs/ms213x-names.tsv:L133`, `data/regs/ms213xs-names.tsv:L81`) |
| `0xF628` | `0xF63E` | `OTG_VSYNC` | R/W | MEASURED | 16-bit LE output `vsync` width (`data/regs/ms213x-names.tsv:L134`, `data/regs/ms213xs-names.tsv:L82`) |
| `-` | `0xF628` | `-` | R/W | MEASURED | S stage-2 scaler output height LE16 (`F628:F629`, collides with non-S `OTG_VSYNC`; `docs/notes/s-series-map.md`) |
| `0xF62E` | `-` | `OTG_WIN1` | R/W | PROVEN | Non-S OTG active window copy 1 (12 B: 6x LE16 edges; `data/regs/ms213x-names.tsv:L135`) |
| `-` | `0xF632..0xF633` | `-` | R/W | MEASURED | S stage-2 H/V scaler mode: bit 7 = direct sizes mode, bit 1 = bypass (`MEASURED` P2: `82/82` 1:1, `80/80` 1080p->1440p upscale, `82/80` dual-pixel 1440p NV12; `src/ms2131s/hdmi_input.c:L1864-L1902`) |
| `-` | `0xF636..0xF637` | `-` | R/W | MEASURED | S output format: `12/01` YUY2/MJPEG, `42/00` NV12, `0A/04` RGB24 (`src/ms2131s/hdmi_input.c:L1976-L2006`) |
| `0xF63A` | `-` | `OTG_WIN2` | R/W | PROVEN | Non-S OTG active window copy 2 (12 B; `data/regs/ms213x-names.tsv:L136`) |
| `-` | `0xF640..0xF64F` | `-` | R/W | MEASURED | S OTG active windows (2 copies x 8 B: `hstart`, `hend`, `vstart`, `vend`; `docs/notes/s-series-map.md`) |
| `0xF646` | `-` | `OTG_WIN3` | R/W | PROVEN | Non-S OTG active window copy 3 (12 B; `data/regs/ms213x-names.tsv:L137`) |
| `0xF65A` | `0xF65A..0xF65D` | `-` | R/W | PROVEN | Non-S `F65A[6:1]=0` (`scaler_picture_defaults`); S `F65A:F65B = vend`, `F65C:F65D = vtotal - vend` (`docs/notes/register-naming.md`) |
| `0xF65B` | `0xF62E` | `HSCALE` | R/W | MEASURED | 16-bit LE Q12 horizontal scale ratio (dead on S when `0xF632[7]=1`; `data/regs/ms213x-names.tsv:L138`, `data/regs/ms213xs-names.tsv:L124`) |
| `0xF65D` | `0xF630` | `VSCALE` | R/W | MEASURED | 16-bit LE Q12 vertical scale ratio (dead on S when `0xF633[7]=1`; `data/regs/ms213x-names.tsv:L139`, `data/regs/ms213xs-names.tsv:L125`) |
| `0xF65F` | `-` | `-` | R/W | MEASURED | Non-S `[5:0] = 6` in `scaler_picture_defaults` (`docs/notes/register-naming.md`) |
| `0xF660` | `0xF622` | `SCALE_WIN_W` | R/W | MEASURED | 16-bit LE scaler window / S stage-2 input width (`data/regs/ms213x-names.tsv:L75`, `data/regs/ms213xs-names.tsv:L122`) |
| `-` | `0xF660` | `-` | R/W | PROVEN | S bit 0 set on direct high-res path (`PATH_MODE & 0x40`; `src/ms2131s/hdmi_input.c:L2922`) |
| `0xF662` | `0xF626` | `SCALE_WIN_H` | R/W | MEASURED | 16-bit LE scaler window / S stage-2 input height (`data/regs/ms213x-names.tsv:L76`, `data/regs/ms213xs-names.tsv:L123`) |
| `-` | `0xF664` | `-` | R/W | UNVERIFIED | S written `16, 8, 7, 34, 39, 43, 50` by vertical size (`docs/notes/s-series-map.md`) |
| `0xF6A2` | `-` | `OUT_HTOTAL` | R | MEASURED | Non-S read-only mirror of `OTG_HTOTAL` (`0xF622`; `F6A0..F6A6` mirrors `F620..F626` on both; `data/regs/ms213x-names.tsv:L77`) |
| `0xF6A4` | `-` | `OUT_VTOTAL` | R | MEASURED | Non-S read-only mirror of `OTG_VTOTAL` (`0xF624`; `data/regs/ms213x-names.tsv:L78`) |
| `0xF6B0` | `0xFC80` | `SHARPNESS` | R/W | MEASURED | Bit 0 sharpness enable (relocated `+0x5D0` on S; `MEASURED` P3: `0x01` YUYV/NV12/BGR3 vs `0x00` MJPG; `data/regs/ms213x-names.tsv:L80`) |
| `0xF6B4..0xF6B5` | `0xFC84..0xFC85` | `-` | R/W | MEASURED | Picture defaults (`MEASURED` P5: `FC84/86/88=7A/01/11` and `FCC3..C7=01 10 80 80 02` invariant; `FCBF..FCC2` tracks output active WxH, NV12 `(1.5*H+7)&0x7FF`; `docs/notes/register-naming.md`) |
| `0xF6BE` | `0xFC8E` | `LUMA_PROC` | R/W | MEASURED | Bits 0 and 4 clear enables luma processing (S writes `0xFC8E` every stream start; `data/regs/ms213x-names.tsv:L81`) |
| `0xF6BF` | `0xFC8F` | `CHROMA_PROC` | R/W | MEASURED | Bits 0 and 4 clear enables chroma processing (`data/regs/ms213x-names.tsv:L82`) |
| `0xF6C0` | `0xFC90` | `BRIGHTNESS` | R/W | MEASURED | Signed brightness `i8` (`MEASURED` P3: UVC 50 -> `0x00` YUYV/NV12/BGR3 vs `0xF5 (-11)` MJPG; `data/regs/ms213x-names.tsv:L83`) |
| `0xF6C1` | `0xFC91` | `CONTRAST` | R/W | MEASURED | Unsigned contrast `u8` (`MEASURED` P3: UVC 50 -> `0x80 (128)` YUYV/NV12/BGR3 vs `0x94 (148)` MJPG; `data/regs/ms213x-names.tsv:L84`) |
| `0xF6C2` | `0xFC92` | `SATURATION` | R/W | MEASURED | Unsigned saturation `u8` (`MEASURED` P3: UVC 50 -> `0x80 (128)` YUYV/NV12/BGR3 vs `0xB4 (180)` MJPG; `data/regs/ms213x-names.tsv:L85`) |
| `0xF6C3` | `0xFC93` | `HUE` | R/W | MEASURED | Signed hue `i8` (`MEASURED` P3: UVC 50 -> `0x00 (0)` across all 4 formats; `data/regs/ms213x-names.tsv:L86`) |
| `0xF6E9` | `0xFCB9` | `VIDEO_MUTE` | R/W | MEASURED | Bit 0 mutes video output (1 = muted, 0 = locked; `data/regs/ms213x-names.tsv:L79`, `src/ms2131s/hdmi_input.c:L3803-L3806`) |
| `0xF6EA` | `0xFCBA` | `-` | R/W | MEASURED | `[4:0]` video status field saved/restored across restart (`docs/notes/register-naming.md`, `src/ms2131s/hdmi_input.c:L3736-L3739`) |
| `-` | `0xF73C..0xF73D` | `-` | R/W | PROVEN | S-only USB streamer additions in `usb_start` (`F73C[1]`, `F73D`; `docs/notes/s-series-map.md`) |
| `0xF800` | `0xFE00` | `MJPEG_HEAD` | R/W | MEASURED | 4-byte MJPEG header (`MEASURED` P5: `00 00 00 01` live `MJPG 1080p60`; clock-gated stuck-latch when stopped; NOT chip ID; `data/regs/ms213x-names.tsv:L140`) |
| `0xF804` | `0xFE04` | `MJPEG_FRAME_HEIGHT` | R/W | MEASURED | 16-bit BE (`+0:+1`) MJPEG frame height (`MEASURED` P5: `04 38` = 1080; `data/regs/ms213x-names.tsv:L142`) |
| `0xF806` | `0xFE06` | `MJPEG_CFG_A` | R/W | MEASURED | 4-byte config (`01 E2 00 00` non-S, `01 E6 00 00` S; `MEASURED` P5; `data/regs/ms213x-names.tsv:L141`) |
| `0xF80A` | `0xFE0A` | `MJPEG_FRAME_128PX_LAST` | R/W | MEASURED | 16-bit BE (`+0:+1`) `W*H/128 - 1` (`MEASURED` P5: `07 E8` at 1080p60; `data/regs/ms213x-names.tsv:L143`) |
| `0xF80C` | `0xFE0C` | `MJPEG_FRAME_WIDTH` | R/W | MEASURED | 16-bit BE (`+0:+1`) MJPEG frame width (`MEASURED` P5: `07 80` = 1920; `data/regs/ms213x-names.tsv:L144`) |
| `0xF80E` | `0xFE0E` | `MJPEG_CFG_B` | R/W | MEASURED | 4-byte config (`00 01 00 00` non-S, `00 00 00 00` S; `MEASURED` P5; `data/regs/ms213x-names.tsv:L145`) |
| `0xF812` | `0xFE12` | `MJPEG_BLK0` | R/W | MEASURED | 4-byte luma sampling block (`MEASURED` P5: `21 10 00 00`; `data/regs/ms213x-names.tsv:L146`) |
| `0xF816` | `0xFE16` | `MJPEG_BLK1` | R/W | MEASURED | 4-byte Cb sampling block (`MEASURED` P5: `11 07 00 00`; `data/regs/ms213x-names.tsv:L147`) |
| `0xF81A` | `0xFE1A` | `MJPEG_BLK2` | R/W | MEASURED | 4-byte Cr sampling block (`MEASURED` P5: `11 07 00 00`; `data/regs/ms213x-names.tsv:L148`) |
| `0xF81E` | `0xFE1E` | `MJPEG_CFG_C` | R/W | MEASURED | 2-byte config (`MEASURED` P5: `00 01`; `data/regs/ms213x-names.tsv:L149`) |
| `0xF820` | `0xFE20` | `MJPEG_CTRL` | R/W | MEASURED | Reset/enable (02, 8 NOPs, 00, 01); S `[7:6]` slice count (`MEASURED` P5: `0x01` live 8-slice vs `0x00` uncompressed; echoes stuck latch when clock-gated; `data/regs/ms213x-names.tsv:L150`) |
| `0xF821` | `0xFE21` | `ENC_WIDTH` | R/W | MEASURED | 16-bit LE (`+0:+1`) encoder width mirror (`MEASURED` P5: 1920 active, 720 reset; `data/regs/ms213x-names.tsv:L151`) |
| `0xF823` | `0xFE23` | `ENC_HEIGHT` | R/W | MEASURED | 16-bit LE (`+0:+1`) encoder height mirror (`MEASURED` P5: 1080 active, 240 reset; live S compressed byte count at `0xFE28..0xFE2A` LE24 = `0x008D31` / 36,145 B; `data/regs/ms213x-names.tsv:L152`) |
| `0xF826` | `0xFE26` | `MJPEG_QTAB_INDEX` | W | PROVEN | Quantization table index (written 0 before 128-byte load; `data/regs/ms213x-names.tsv:L153`) |
| `0xF827` | `0xFE27` | `MJPEG_QTAB_DATA` | W | PROVEN | Auto-incrementing 128-byte quantization table data port (`data/regs/ms213x-names.tsv:L154`) |
| `0xF841` | `-` | `AUD_RATE_STS` | R/W | PROVEN | Non-S audio rate shadow status (bit 3 match, bit 0 diff sticky; `data/regs/ms213x-names.tsv:L155`) |
| `0xF842` | `-` | `AUD_RATE_HZ` | R/W | PROVEN | Non-S 24-bit LE (`F842:F844`) current UAC audio sample rate in Hz (`data/regs/ms213x-names.tsv:L156`) |
| `0xF845` | `-` | `AUD_RATE2_HZ` | R/W | PROVEN | Non-S 24-bit LE (`F845:F847`) reference audio rate (192000; `data/regs/ms213x-names.tsv:L157`) |
| `0xD040..0xD063` | `0xF860..0xF89F` | `-` | R/W | MEASURED | SDRAM Window Block 2 (`0xF580 + 0x2E0` on S, direct MJPEG ring; untouched by non-S firmware; `src/ms2131s/hdmi_input.c:L2683-L2723`) |
| `0xF900` | `0xF900` | `EDID_RAM` | W | MEASURED | 512-byte upstream EDID RAM (`0xF900..0xFAFF`), gated by `EDID_GATE` (`0xF062[7]`); reads 00/`FF` via HID `0xB5` (`data/regs/ms213x-names.tsv:L87`) |

### 2.7 `0xFB00..0xFFFF`: HDMI TX Shell, AUPLL, DDC/Serial Master, S MJPEG Slices, Window 3, Chip ID

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xFB02` | `0xFB02` | `HD_TX_SHELL_STATUS` | R | MEASURED | Bit 0 downstream sink HPD (MS2131/MS2131S only; `data/regs/ms213x-names.tsv:L203`) |
| `0xFB03` | `0xFB03` | `HD_TX_SHELL_DVI` | R/W | PROVEN | Bit 0 = 1 DVI output, 0 HDMI (`data/regs/ms213x-names.tsv:L204`) |
| `0xFB05` | `0xFB05` | `HD_TX_SHELL_DC_DBG` | R/W | MEASURED | Bit 0 set by `hd_tx_shell_init` (`data/regs/ms213x-names.tsv:L205`) |
| `0xFB06` | `0xFB06` | `HD_TX_SHELL_SWRST` | R/W | PROVEN | `[2:1]` TX audio software reset (`data/regs/ms213x-names.tsv:L206`) |
| `0xFB07` | `0xFB07` | `HD_TX_SHELL_AVMUTE` | R/W | MEASURED | Bit 1 video mute (`0x06` idle, `0x00` locked); bit 2 audio mute (`UNVERIFIED`; `data/regs/ms213x-names.tsv:L207`) |
| `0xFB08` | `0xFB08` | `HD_TX_SHELL_MODE` | R/W | PROVEN | `[7:6]` colour space, `[2]` and `[1:0]` colour depth (`data/regs/ms213x-names.tsv:L208`) |
| `0xFB09` | `0xFB09` | `HD_TX_SHELL_INFO_VER` | R/W | MEASURED | TX InfoFrame version (`data/regs/ms213x-names.tsv:L209`) |
| `0xFB0A` | `0xFB0A` | `HD_TX_SHELL_INFO_TYPE` | R/W | MEASURED | TX InfoFrame type (`0x82` AVI, `0x84` Audio; `data/regs/ms213x-names.tsv:L210`) |
| `0xFB0B` | `0xFB0B` | `HD_TX_SHELL_INFO_LEN` | R/W | MEASURED | TX InfoFrame payload length (`data/regs/ms213x-names.tsv:L211`) |
| `0xFB0D` | `0xFB0D` | `HD_TX_SHELL_INFO_PACK` | W | PROVEN | TX InfoFrame byte FIFO port (checksum + payload; `data/regs/ms213x-names.tsv:L212`) |
| `0xFB0E` | `0xFB0E` | `HD_TX_SHELL_CTRL` | R/W | MEASURED | Bit 6 AVI InfoFrame send enable, bit 5 Audio InfoFrame send enable (`0x60` active; `data/regs/ms213x-names.tsv:L213`) |
| `0xFB0F` | `0xFB0F` | `HD_TX_SHELL_CFG` | R/W | PROVEN | Bit 0 vendor-specific InfoFrame enable (`data/regs/ms213x-names.tsv:L214`) |
| `0xFB30` | `0xFB30` | `HD_TX_AUDIO_CFG` | R/W | PROVEN | Bit 0: 1 = S/PDIF, 0 = I2S (`data/regs/ms213x-names.tsv:L215`) |
| `0xFB31` | `0xFB31` | `HD_TX_AUDIO_RATE` | R/W | PROVEN | `[6:0]` one-hot sample rate, bit 7 enable (`data/regs/ms213x-names.tsv:L216`) |
| `0xFB32` | `0xFB32` | `HD_TX_AUDIO_CH_EN` | R/W | PROVEN | `[3:0]` channel enable mask (`1, 3, 7, 15`; `data/regs/ms213x-names.tsv:L217`) |
| `0xFB35` | `0xFB35` | `HD_TX_AUDIO_CFG_I2S` | R/W | PROVEN | `[5:4]` I2S sample length (`data/regs/ms213x-names.tsv:L218`) |
| `0xFB70` | `0xFB70` | `HD_TX_SHELL_VOLUME_CFG0` | R/W | PROVEN | Bit 0 set by `hd_tx_shell_init` (`data/regs/ms213x-names.tsv:L219`) |
| `0xFC00..0xFC10` | `0xFC00..0xFC10` | `-` | R/W | MEASURED | Audio clock divider (`FC00/01/03/05/07/08/0F/10`; S clears `FC07[5]`; `docs/notes/register-naming.md`) |
| `0xFC16` | `0xFC16` | `-` | R | MEASURED | Audio clock divider status (`0x00` idle, `0x07` locked; `docs/notes/register-naming.md`) |
| `0xFC21` | `0xFC21` | `AUPLL_CFG_COEF` | R/W | MEASURED | AUPLL config coef (`0x0A`, base `0xFC17`; `data/regs/ms213x-names.tsv:L254`) |
| `0xFC22` | `0xFC22` | `AUPLL_UPD_TIMER_L` | R/W | MEASURED | AUPLL update timer low (`0x00`; `data/regs/ms213x-names.tsv:L255`) |
| `0xFC23` | `0xFC23` | `AUPLL_UPD_TIMER_M` | R/W | MEASURED | AUPLL update timer mid (`0x03`; `data/regs/ms213x-names.tsv:L256`) |
| `0xFC25..0xFC3A` | `0xFC25..0xFC3A` | `-` | R/W | MEASURED | AUPLL `TH1..TH7` (`FC25..FC32`) and INC/DEC step reset defaults (`FC33..FC3A`; `docs/notes/register-naming.md`) |
| `0xFC3B` | `0xFC3B` | `-` | R/W | MEASURED | Bit 0 toggled `!hold` by `hdmi_rx_audio_fifo_reset` (`0x02` idle, `0x03` active; `docs/notes/register-naming.md`) |
| `0xFD00` | `0xFD00` | `HD_TX_MISC_CLK` | R/W | MEASURED | Bits 0 and 2 TX video/audio clock enables (`0x05` active; `data/regs/ms213x-names.tsv:L220`) |
| `0xFD01` | `0xFD01` | `HD_TX_MISC_RST` | R/W | MEASURED | `[1:0]` TX video/audio reset (1=released); bit 2 audio mode 1 (`data/regs/ms213x-names.tsv:L221`) |
| `0xFD02` | `0xFD02` | `HD_TX_MISC_ACLK` | R/W | MEASURED | `[1:0]` TX audio clock sel (`0,3,1,1`), bits 4/2 boot init (`data/regs/ms213x-names.tsv:L222`) |
| `0xFD04` | `0xFD04` | `SERM_MODE` | R/W | MEASURED | `[1:0]` serial master mode (1 hold, 0/2 run), bit 3 cleared in `hd_tx_phy_init`, bit 2 boot init (`data/regs/ms213x-names.tsv:L165`) |
| `0xFD05` | `0xFD05` | `-` | R/W | MEASURED | `[3:0] = 0xF` at boot (reads `0x4F` on all parts; `docs/notes/register-naming.md`) |
| `0xFD06` | `0xFD06` | `-` | W | MEASURED | Written `0x55` once on MS2131/MS2131S (`0x00` on MS2130; `docs/notes/register-naming.md`) |
| `0xFD17` | `0xFD17` | `DDC_STATUS` | R | PROVEN | `[1:0]` HW DDC status (2 = valid; ack via `0xFD20 = 0x0C`; `data/regs/ms213x-names.tsv:L173`) |
| `0xFD1C` | `0xFD1C` | `SERM_STATUS` | R | PROVEN | `[1:0]` TX serial master status (2 = valid; ack via `0xFD20 = 0x03`; `data/regs/ms213x-names.tsv:L158`) |
| `0xFD1F` | `0xFD1F` | `-` | W | MEASURED | Written `0x0F` once on MS2131/MS2131S (`0x00` on MS2130; `docs/notes/register-naming.md`) |
| `0xFD20` | `0xFD20` | `SERIAL_STATUS_ACK` | W | PROVEN | Status ack: `0x03` clears `SERM_STATUS`, `0x0C` clears `DDC_STATUS` (`data/regs/ms213x-names.tsv:L159`) |
| `0xFD80` | `0xFD80` | `DDC_SLAVE` | R/W | MEASURED | 7-bit downstream DDC slave address (`0x50` for EDID; `data/regs/ms213x-names.tsv:L88`) |
| `0xFD81` | `0xFD81` | `DDC_OFFSET` | R/W | PROVEN | DDC transfer byte offset inside slave (`data/regs/ms213x-names.tsv:L174`) |
| `0xFD83` | `0xFD83` | `DDC_DATA` | R | PROVEN | Single-byte DDC read result (`data/regs/ms213x-names.tsv:L175`) |
| `0xFD84` | `0xFD84` | `DDC_CMD` | W | PROVEN | DDC command: 1 = 1 B, 4 = 8 B FIFO, 2/8 = E-DDC segmented (`data/regs/ms213x-names.tsv:L176`) |
| `0xFD87` | `0xFD87` | `DDC_CTRL` | R/W | MEASURED | Bit 3 cleared before DDC timing write (`data/regs/ms213x-names.tsv:L177`) |
| `0xFD88` | `0xFD88` | `DDC_SEG_POINTER` | R/W | PROVEN | E-DDC 7-bit segment pointer address (`0x30`; `data/regs/ms213x-names.tsv:L89`) |
| `0xFD8A` | `0xFD8A` | `DDC_SEG_INDEX` | R/W | PROVEN | E-DDC segment index (1 for EDID blocks 2..3; `data/regs/ms213x-names.tsv:L178`) |
| `0xFD8B` | `0xFD8B` | `DDC_TIMING_A` | R/W | MEASURED | 16-bit BE (`FD8B:FD8C`) cycles in 20.0 us (`5x SERM_TIMING_A`; `data/regs/ms213x-names.tsv:L179`) |
| `0xFD8D` | `0xFD8D` | `DDC_TIMING_B` | R/W | MEASURED | 16-bit BE (`FD8D:FD8E`) cycles in 23.5 us (`5x SERM_TIMING_B`; `data/regs/ms213x-names.tsv:L180`) |
| `0xFDA0` | `0xFDA0` | `DDC_FIFO` | R | PROVEN | 8-byte DDC burst read buffer (`0xFDA0..0xFDA7`; `data/regs/ms213x-names.tsv:L181`) |
| `0xFDE0` | `0xFDE0` | `-` | W | MEASURED | Written `0x55` once on MS2131/MS2131S (`0x00` on MS2130; `docs/notes/register-naming.md`) |
| `0xFDE1` | `0xFDE1` | `SERM_REG` | R/W | PROVEN | TX PHY serial master register index (`data/regs/ms213x-names.tsv:L160`) |
| `0xFDE2` | `0xFDE2` | `SERM_ARG` | R/W | PROVEN | 16-bit BE (`FDE2:FDE3`) serial master write data (`data/regs/ms213x-names.tsv:L161`) |
| `0xFDE4` | `0xFDE4` | `SERM_RESULT` | R | MEASURED | 16-bit BE (`FDE4:FDE5`) serial master read data (`data/regs/ms213x-names.tsv:L166`) |
| `0xFDE6` | `0xFDE6` | `SERM_GO` | W | PROVEN | Serial master trigger: `0x01` read, `0x10` write (`data/regs/ms213x-names.tsv:L162`) |
| `0xFDE9` | `0xFDE9` | `SERM_CTRL` | R/W | MEASURED | Bit 3 cleared before timing write (`data/regs/ms213x-names.tsv:L167`) |
| `0xFDEB` | `0xFDEB` | `SERM_TIMING_A` | R/W | MEASURED | 16-bit BE (`FDEB:FDEC`) clock cycles in 4.0 us (`tHIGH`; `data/regs/ms213x-names.tsv:L163`) |
| `0xFDED` | `0xFDED` | `SERM_TIMING_B` | R/W | MEASURED | 16-bit BE (`FDED:FDEE`) clock cycles in 4.7 us (`tLOW`; `data/regs/ms213x-names.tsv:L164`) |
| `-` | `0xFE30..0xFE67` | `-` | R/W | MEASURED | S MJPEG 7 extra 8-byte slice descriptor banks (`MEASURED` P5: banks `1..7` populated `04 38 01 E6 00 00 07 E8` at `MJPG 1080p60`; echoes stuck latch byte when clock-gated; `src/ms2131s/mjpeg_encoder.c:L84-L252`) |
| `-` | `0xFE80..0xFEBF` | `-` | R/W | PROVEN | S SDRAM Window Block 3 (`0xF580 + 0x900`, NV12 UV plane; `0xFE82[3]` freeze in `z6` OSD; `docs/notes/s-series-map.md`) |
| `0xFF00` | `0xFF00` | `CHIP_ID` | R | MEASURED | 3-byte ID (`FF00..FF02`): `A7`/`B7 13 0A` non-S, `C7 13 0A` S (`data/regs/ms213x-names.tsv:L90`) |
| `0xFF10..0xFF12` | `0xFF10..0xFF12` | `-` | R | MEASURED | `MEASURED` (P8): reads `02 01 00` on V2 (MS2130/MS2131, `0xFF13 = 0x00`) vs undecoded `FF FF FF` (`0xFF13 = 0xFF`) on V3 (MS2130S/MS2131S) |
| `0xFF13` | `-` | `CPU_CLK_SEL` | R/W | MEASURED | Non-S bit 0 = 1 selects PLL slot 0 for CPU (`MEASURED` P8: `0x00` on V2 vs undecoded `0xFF` on V3; replaced by `SFR 0xFC` on S; `data/regs/ms213x-names.tsv:L271`) |

---

## 3. Table C: Synopsys DWC3 Controller Registers via SFR Window A (`0xC110..0xC89F`)

32-bit little-endian registers inside the Synopsys DWC3 USB 3.0 core, accessed indirectly via
SFR Window A (`REGA_ADDR_L/H 0xD5/0xD6`, `REGA_D0..D3 0xD1..0xD4`) at identical offsets on
non-S and S (`PROVEN`, `src/ms2131/dwc3.h:L26-L56`, `src/ms2131/dwc3_core.c:L69-L90`,
`src/ms2131/dwc3_gadget.c:L124-L179`, `src/ms2131s/dwc3_gadget.c:L44-L72`).

| Addr | Name | Access | Status | Description |
|---|---|---|---|---|
| `0xC110` | `DWC3_GCTL` | R/W | PROVEN | Global core control (`[13:12]` `PRTCAPDIR`: 2 = device, 3 = OTG) |
| `0xC11C` | `DWC3_GUCTL1` | R/W | PROVEN | Global user control 1 (bit 1 cleared at end of core init) |
| `0xC14C` | `DWC3_GHWPARAMS3` | R | MEASURED | Global HW params 3: reads `0x0514A085` (10 physical EPs, 5 IN EPs, 10 xfer resources) |
| `0xC19C` | `DWC3_GUCTL2` | R/W | PROVEN | Global user control 2 (bit 14 `RST_ACTBITLATER`) |
| `0xC200` | `DWC3_GUSB2PHYCFG0` | R/W | PROVEN | USB 2.0 PHY config 0 (`0x0000140F` 16-bit UTMI+; bit 6 `SUSPHY`, bit 8 `ENBLSLPM`) |
| `0xC2C0` | `DWC3_GUSB3PIPECTL0` | R/W | PROVEN | USB 3.0 PIPE control 0 (bit 24 `REQP1P2P3`, bit 17 `SUSPHY`) |
| `0xC400` | `DWC3_GEVNTADRLO0` | R/W | PROVEN | Event buffer 0 DMA address low (`0xFA00` in Window B DMA space) |
| `0xC404` | `DWC3_GEVNTADRHI0` | R/W | PROVEN | Event buffer 0 DMA address high (0) |
| `0xC408` | `DWC3_GEVNTSIZ0` | R/W | PROVEN | Event buffer 0 size (256 B = 64 x 4 B events) and bit 31 `INTMASK` |
| `0xC40C` | `DWC3_GEVNTCOUNT0` | R/W | PROVEN | Event buffer 0 byte count (W to ack) and bit 31 `EHB` |
| `0xC700` | `DWC3_DCFG` | R/W | PROVEN | Device config: `[2:0]` max speed (4=SS, 0=HS, 1=FS), `[9:3]` 7-bit USB address |
| `0xC704` | `DWC3_DCTL` | R/W | MEASURED | Device control: bit 31 `RUN_STOP`, bit 30 `CSFTRST`, `[12:9]` U1/U2, `[8:5]` link state, `[4:1]` test mode |
| `0xC708` | `DWC3_DEVTEN` | R/W | PROVEN | Device event enable (`USBRST`, `CONNECTDONE`, `WKUPEVT`, `EOPF`, `CMDCMPLT`, `EVNTOVERFLOW`) |
| `0xC70C` | `DWC3_DSTS` | R | PROVEN | Device status: `[2:0]` `CONNECTSPD`, `[16:3]` `SOFFN`, `[21:18]` `USBLNKST`, bit 22 `DEVCTRLHLT`, bit 29 `DCNRD` |
| `0xC710` | `DWC3_DGCMDPAR` | R/W | PROVEN | Device generic command parameter (unused / linker-removed helper) |
| `0xC714` | `DWC3_DGCMD` | R/W | PROVEN | Device generic command (bit 10 `CMDACT`, `[15:12]` status; unused / linker-removed) |
| `0xC720` | `DWC3_DALEPENA` | R/W | PROVEN | Device active logical endpoint enable bitmask (`BIT(ep)`) |
| `0xC800..0xC89F` | `-` | R/W | PROVEN | Per-endpoint command blocks `0xC800 + n*0x10` (`n = 0..9`): `+0x00` `DEPCMDPAR2`, `+0x04` `DEPCMDPAR1`, `+0x08` `DEPCMDPAR0`, `+0x0C` `DEPCMD` (bit 10 `CMDACT`, `[3:0]` cmd `0x01..0x09`) |

---

## 4. Safe Read-Only HID Probe Results

All 12 read-only silicon probes (`P1..P12`) are settled on live hardware using strictly read-only
HID commands (`0xB5` XDATA read or `0xC5` whitelisted SFR read; see
[hid-vendor-protocol.md](hid-vendor-protocol.md)): **12/12 `MEASURED`** (`P8`, `P10`, `P11`, `P12`
across MS2130, MS2131, MS2130S, and MS2131S at idle; `P1..P7`, `P9` on live active-HDMI MS2131S
`345f:2133` `b31s` across 6 HDMI modes 4K60 Y420..640x480p60, 4 UVC formats YUYV/NV12/BGR3/MJPG,
Stage-1 downscale and Stage-2 upscale, full PU sweeps, live 48 kHz HDMI PCM, and UAC Alt 1/2/3 capture).

**Mandatory host-tool safety rules (`MEASURED`, `PROVEN`)**:
- On any S-series device (`345f:2132`, `345f:2133`) at HS or SS, send **Report ID 1**
  (9-byte feature report `[0x01, cmd0..cmd7]`) and never Report ID 0 (`wValue=0x0300` enters
  `flash_write` with uninitialized `hid_spi_adr`).
- Before sending `0xF4` or any SPI opcode, verify both `(SFR 0xC7 & 0xD0) == 0xD0` and
  `(PIN_MUX 0xF01F & 0x10) != 0`; stock MS2130S boots `SPIM_CFG = 0x10` and wedges in
  `while (!SPIM_DONE);` until USB replug ([hid-vendor-protocol.md](hid-vendor-protocol.md)).
- On V2 (MS2130/MS2131) reads inside `0xF800..0xF83F`, issue two consecutive `0xB5`
  reads per address and take byte 0 of the 2nd reply (Keil-CSE 1-transfer pipeline lag;
  [hid-vendor-protocol.md](hid-vendor-protocol.md)).
- On V3 (MS2130S/MS2131S) reads inside `0xFE00..0xFE6F`, check video/MJPEG clock enables
  (`0xF004`, `0xF00B`, `0xF00C`) or reject uniform non-zero fill across `0xFE00..0xFE24`: when
  UVC streaming is stopped (`0xF004=0x00`, `0xF00B=0x07`, `0xF00C=0x00`, `0xF01D=0xB6`), the
  block is clock-gated and repeats the single last latched byte (`0x00`, `0x01`, or `0xFF`)
  across the entire window (`MEASURED` P5).
- For HDMI audio rate decoding, gate `PDEC_ACR_N` (`0xE394`) and `PDEC_ACR_CTS` (`0xE390`) on
  live audio presence (`PDEC_AUD_STS` `0xE364` bit 7 or `AUD_FIFO_STS` `0xE27C` bits `[4:0]`):
  after HDMI audio stops, `ACR_N`/`ACR_CTS` stay latched across subsequent video mode
  changes while `0xE364` clears bit 7 (`0x81 -> 0x01`) and `0xE27C` clears (`0x06 -> 0x00`)
  (`MEASURED` P4).

| # | Status | Target | Non-S Addr | S Addr | HID Op | Stimulus / Live Measurement Result |
|---|---|---|---|---|---|---|
| P1 | `MEASURED` (active HDMI) | `b31s`/`z6` | `0xE09C`, `0xE148`, `0xE15C`, `0xE160` | `0xE09C`, `0xE148`, `0xE15C`, `0xE160` | `0xB5` | `MEASURED` (48 MHz MS2131S: `SFR 0xFC=0x01`, `0xE2E0=0x00300034`, `0xF052=0x00EA`): HDMI RX counters stay strictly **24 MHz / 384 MHz** across 6 modes (4K60 Y420: `0xE09C=0x0003C5FF` 297.07 MHz, `MD_HT0>>16=2844`, `MD_VSC=1778`, `MD_VTC=400009`; 1080p60: `0xE09C=0x000362FF` 148.53 MHz, `MD_HT0>>16=5689` 67.50 kHz, `MD_VSC=1777` 5.00 ln, `MD_VTC=400009` 59.999 Hz; 2560x1440p60, 1024x768p60, 720x480p60, 640x480p60 25.21 MHz all coherent). Idle (4 chips): `0xE09C=0x00010000`, `0xE148..70=0`, `0xE194=0xFFFF`. |
| P2 | `MEASURED` (active HDMI) | `b31s`/`b30s` | `-` | `0xF130..0xF136`, `0xF604..0xF63F`, `0xF06C..0xF06F` | `0xB5` | `MEASURED` (live MS2131S across 4K60 Y420/`1080p60 RGB` x 4 UVC formats x 720p/1080p/1440p): Stage-1 (`0xF604/05`, `0xF610..16`) downscales (`4K->1080p`, `1080p->720p`; `F604`: 47 H-bypass vs `4B` H-scale, `F605`: 33 V-bypass vs 03 V-scale); Stage-2 (`0xF622..33`) upscales (`1080p->1440p`; `F632/33`: 82 bypass -> 80 active). `F130[1:0]`: 10 RGB, 11 idle, 13 YCbCr420 (`F131[5]=0x20` latched on 4:2:0); BGR3: `F136=0x08`, `F06D/E=00/02`, `F618=0x00`, `F636/37=0A/04`; NV12: `F06F=0x01`, `F618=0x03`, `F636/37=42/00`, `OTG_VTOTAL` ~1.5x (1665/1110/2220), dual-pixel 1440p NV12 halves H raster (1280x1440, `F06C=0x02`, `OTG 1500x2220`). `F720`: `0x80` idle -> `0x89` streaming. |
| P3 | `MEASURED` (active HDMI) | `b31s`/`b30s` | `0xF6C0..0xF6C3` | `0xFC80`, `0xFC90..0xFC93` | `0xB5` | `MEASURED` (live MS2131S 1080p60 UVC `0..50..100` sweep): YUYV, NV12, BGR3 set `0xFC80=0x01` (sharpness ON) and map `0/25/49/50/51/75/100` to `0xFC90` (`i8`: `-128/-64/-3/0/+3/+64/+127`), `0xFC91/92` (`u8`: `0/64/125/128/131/192/255`), `0xFC93` (`i8`: `-128..+127`). Live MJPG sets `0xFC80=0x00` (sharpness OFF) and shifts UVC=50 midpoints to `0xFC90=0xF5 (-11)`, `0xFC91=0x94 (148)`, `0xFC92=0xB4 (180)`, `0xFC93=0x00 (0)` (endpoints unchanged: `0->80/00/00/80`, `100->7F/FF/FF/7F`). PU writes flush on next `int1_isr` frame. |
| P4 | `MEASURED` (active HDMI) | `ms2131`/`b31s` | `0xE360..0xE3CF`, `0xE27C` | `0xE360..0xE3CF`, `0xE27C` | `0xB5` | `MEASURED` (live MS2131S): Idle unplugged `PDEC_STS=0x10000001` (`DVIDET=1`), `PDEC_AUD_STS (0xE364)=0x00`, `AUD_FIFO_STS (0xE27C)=0x00`. Active HDMI silent: `PDEC_STS=0x00010001` (`DVIDET=0`), `0xE364=0x00`, `GCP=0x01`, `AVI` populated, `AIF_HB (0xE3C4)=0x00710A01`, `AIF_PB0 (0xE3C8)=0x00`. Active 48 kHz PCM: `PDEC_STS=0x00000001`, `0xE364=0x00000081` (bit 7+0), `0xE27C=0x06`, `ACR_CTS=148500`, `ACR_N=6144` (`48,009->48,000 Hz`), `AIF_HB=0x01710A01`. Post-audio silent: `PDEC_STS=0x00210001`, `0xE364=0x01` (bit 7=0), `0xE27C=0x00`, while `ACR_N/CTS` stay latched/stale. |
| P5 | `MEASURED` (active HDMI) | `ms2131`/`b31s` | `0xF6B4..0xF6FF` | `0xFC80..0xFCCF`, `0xFE00..0xFE6F` | `0xB5` | `MEASURED` (live MS2131S): VEHC `0xFC84/86/88=7A/01/11` and `0xFCC3..C7=01 10 80 80 02` invariant across formats; `0xFCB9=0x01` unlocked / `0x00` locked; `0xFCBF..FCC2` tracks output active WxH (1920x1080, 1280x720, 2560x1440, NV12 `(1.5*H+7)&0x7FF`). Live `MJPG 1080p60` populates all 8 slice banks `0xFE04..0B` + `0xFE30..67` (`04 38 01 E6 00 00 07 E8`), `0xFE20=0x01`, `0xFE21..24=1920x1080`, compressed size `0xFE28..2A=0x008D31` (36,145 B). Stopped (`0xF004=0x00`, `0xF00B=0x07`, `0xF00C=0x00`): `0xFE00..0xFE6F` is clock-gated and repeats last latched byte (`0x00`/`0x01`/`0xFF`). |
| P6 | `MEASURED` (active HDMI) | `ms2131`/`b31s` | `0xF024` | `0xF024..0xF027` | `0xB5` | `MEASURED` (4 chips idle + live MS2131S): `SRC_DETECT (0xF024)=0x01` whenever 5 V HDMI source is plugged (including prior to RX HPD assertion) vs `0x00` unplugged on all 4 chips. S `0xF025..0xF027` is the UAC rate triplet: `80 71 02` at 96 kHz (Alt 1 / boot) vs `40 71 02` at 48 kHz (Alt 2/3). |
| P7 | `MEASURED` (active HDMI) | `b31s` | `-` | `0xD090..0xD097`, `0xD280..0xD2AF`, `0xF0B0` | `0xB5` | `MEASURED` (live MS2131S 1 kHz HDMI PCM across all 3 UAC altsets): Alt 1 (`96k/24b/2ch`), Alt 2 (`48k/16b/2ch`), Alt 3 (`48k/16b/6ch`, ch0-1 1000.0 Hz, ch2-5 zero). `AUD_CTRL (0xF0B0)`: `0x18` idle -> `0x19` Alt 1 -> `0x09` Alt 2 -> `0x49` Alt 3 (bit 6 = 6ch; bit 2 mute on close). `0xD2A2/A4/A6` flips `09/09/09` (2ch) -> `00/00/00` (6ch) in Alt 3. `0xD096=0x21` invariant (HDMI RX ASP format, not UAC); `0xD280..D29F` constant without 3.5 mm mic plug-in. |
| P8 | `MEASURED` (idle) | All 4 chips | `0xDF00..0xDF0F`, `0xFF10..0xFF13` | `0xDF00..0xDF0F`, `0xFF10..0xFF13` | `0xB5` | `MEASURED`: `0xDF00..0xDF0F` reads bus-float `0xFF` across all 4 chips (MS2130, MS2131, MS2130S, MS2131S; no silicon rev or part ID). `0xFF10..0xFF13` reads `02 01 00 00` on V2 (MS2130/MS2131) vs undecoded `FF FF FF FF` on V3 (MS2130S/MS2131S). |
| P9 | `MEASURED` (active HDMI) | `ms2131`/`b31s` | `0xE0BC` | `0xE0BC` | `0xB5` | `MEASURED` (live MS2131S across 6 modes): `+H+V` (3840x2160p60, 1920x1080p60) reads `0x0F004740` (`[9:8]=0b11`); `-H-V` (2560x1440p60, 1024x768p60, 640x480p60) reads `0x0F004440` (`[9:8]=0b00`), 720x480p60 (`-H-V`) reads `0x0F004040` (`[9:8]=0b00`, bit 10=0); idle reads `0x00000040`. Matches `src/ms2131s/ms7200_drv_hdmi_rx.c:L1432` (`(HDMI_STS >> 7) & 6`). |
| P10 | `MEASURED` (idle) | `b30s`/`b31s` | `0xD156` | `0xD116..0xD256` (+0x40) | `0xB5` | `MEASURED`: `+0x16` bit 2 tracks high-VCO range (~2.0-2.4 GHz), ruling out integer-vs-fractional lock. On MS2130S, fractional `PLL3` (2361.6 MHz VCO) reads `0xD1D6 = 0x07` and integer `PLL1` (2400 MHz VCO) reads `0xD156 = 0x07`; lower-VCO PLLs (1280..1612.8 MHz: `PLL0` int 1536 MHz, `PLL2` frac 1600 MHz, `PLL3` frac 1280/1612.8 MHz) read `0x03`; off `PLL0`/`PLL5` read `0x02`; absent `PLL4` reads `0x00`. |
| P11 | `MEASURED` (idle) | All 4 chips | `0xF120..0xF12F`, `0xF720..0xF72F` | `0xF120..0xF12A`, `0xF720..0xF72F` | `0xB5` | `MEASURED`: Exact V2/V3 swap verified on all 4 chips. V2 (MS2130/MS2131): `0xF120..0xF12F` = ISO streamer (`80 07 00 00 00 78 00 3C 20 F9 00 0A 0C 00 00 00`), `0xF720..0xF72F` = 800x600 (`00 00 20 03 20 03 58 02 58 02 00 00 00 00 00 10`). V3 (MS2130S/MS2131S): `0xF120..0xF12A` = all `0x00` SDRAM fill DMA, `0xF720..0xF72F` = relocated ISO streamer (`80 07 00 00 00 80 00 40 20 F9 00 0A 0C 00 00 00`). |
| P12 | `MEASURED` (idle) | `b30s`/`b31s` | `-` | `SFR 0xFA`, `0xFC`, `0xFD`, `0xFE` | `0xC5` | `MEASURED`: `SFR 0xFA = 0x01`, `SFR 0xFD = 0x02`, `SFR 0xFE = 0x00` on both MS2130S and MS2131S; `SFR 0xFC = 0x00` (24 MHz XTAL) on MS2130S vs `0x01` (48 MHz PLL0) on MS2131S. |

### 4.1 Bonus Live Silicon Findings

- `MEASURED` (stock `b31s` `while (stream_live == 0);` boot-wedge): Caught on live MS2131S
  with HDMI 5 V plugged (`0xF024 = 0x01`) yet RX HPD low (`0xE000 = 0x00`, `0xF063 = 0x02`).
  Read-only IDATA inspection showed `tick_count` (`0x2D..0x2E`) advancing freely without
  `main()` reset, `alt_video = 1` (`0x33`), `vs_dirty = 1` (`0x36`), `stream_live = 0`
  (`X:12B2`), and call stack `0x4C..0x4F` pinned at `C:32F9` (`main`) -> `C:390E`
  (`stream_state_sync`, `src/ms2131s/usb_app.c:L304-L305`), starving `edid_task()` until
  30 V4L2 frames raised `stream_live = 1` (`0xE000 -> 0x01`, `0xF063 -> 0x0A`).
- `MEASURED` (`SFR 0xBC..0xBF` `T1_BC..T1_BF`): Reading via `0xC5` returns the live running
  32-bit Timer 1 up-counter (~24 MHz on MS2130/MS2131/MS2130S, ~48 MHz on MS2131S,
  wrapping at `0xFFFFFFFF`), NOT a static reload latch.
- `MEASURED` (MS2130S `X:0x1F00` `path_mode_reg`): Reads `0x10` at USB 3.0 SuperSpeed 5 Gbps
  NV12 2560x1080 (vs `0x01` in an idle USB 2.0 High-Speed RGB24 capture).
- `MEASURED` (MS2130 vs MS2131 idle diffs): `0xF005` (`0x40` vs `0x58`, +bits 4, 3 TX/loop-out),
  `0xF00D` (`0x04` vs `0x0C`, +bit 3), `0xF015` `UNIT_OFF` (`0x17` bit 4 TX off vs `0x07` TX on;
  compare S `0x14` MS2130S vs `0x04` MS2131S), `0xF016` (`0x04` vs `0x44`, +bit 6), and
  `0xF065` (`0x08` vs `0x18`, +bit 4).
- `MEASURED` (`SFR 0xA2` and `0xFFFE..0xFFFF`): `SFR 0xA2` reads `0x00` on V2 vs `0x64` on V3;
  `0xFFFE..0xFFFF` decodes (`00 00`, `0xFFFE` state-dependent) on V2 vs undecoded `FF FF` on V3.
- `MEASURED` (V2 `0xF800..0xF83F` true idle reset): After double-`0xB5` readout to clear the
  Keil-CSE 1-transfer lag, V2 `0xF800..0xF820 = 0x00`, `0xF821..0xF824 = D0 02 F0 00`
  (`ENC_WIDTH = 720`, `ENC_HEIGHT = 240`), and `0xF825..0xF83F = 0x00` on both MS2130 and MS2131.

---

## 5. Known Errata

- `CONTRADICTED` (`0xE15C` `MD_VSC` clock): Counts **24 MHz** clocks, not 120 MHz
  (`data/regs/ms213x-names.tsv:L51`).
- `CONTRADICTED` (`0xE3A0` / `0xE3A4`): `PDEC_AVI_HB` / `PDEC_AVI_PB` (AVI InfoFrame), NOT audio
  channel status (`data/regs/ms213x-names.tsv:L193-L194`).
- `CONTRADICTED` (`SFR 0xC8` / `0xCA`): `0xC7=SPIM_CFG`, `0xC8=SPIM_CMD`, `0xC9=SPIM_DATA`,
  `0xCA=SPIM_CTRL` (`data/regs/ms213x-names.tsv:L32-L35`).
- `CONTRADICTED` (`0xF800` chip ID): `0xF800` is `MJPEG_HEAD` on non-S (relocated to `0xFE00` on
  S); chip ID is `0xFF00..0xFF02` (`CHIP_ID`).
- `CONTRADICTED` (`0xF120..0xF12A`): S-series 32-bit SDRAM solid-fill DMA engine (colliding with
  non-S `ISO_CTL..ISO_PKT_SIZE16`), NOT an RGB LED controller (`src/ms2131s/osd_fill_b1.c:L20-L78`).
- `CONTRADICTED` (`0xD090` in `b30s`): Literal 250000 (`0x0003D090`), NOT an audio serial port
  access (`docs/notes/s-series-map.md`).
- `CONTRADICTED` (`0xE500` / `0xE504`): Chosen placeholder addresses in linker-removed
  `pkt_regs_load`; absent from every firmware image and undefined in the MS7200 SDK
  (`docs/notes/register-naming.md`).
- `MEASURED` (`0xF900..0xFAFF` `EDID_RAM`): Reading over HID `0xB5` returns `0x00` or `0xFF`,
  NOT the served EDID bytes (`docs/notes/s-series-map.md`).
- `MEASURED` (stock MS2130S `0xF4` SPI wedge): `b30s` boots `SFR 0xC7 = 0x10` and `PIN_MUX = 0x00`;
  sending `0xF4` or any SPI opcode hangs forever in `while (!SPIM_DONE);` until USB replug
  (`src/ms2130s/main.c:L489`, `src/ms2130s/spi_master.c:L166-L173`).
- `MEASURED` (stock V2 `0xF800..0xF83F` 1-transfer CSE lag): Non-`volatile` `ptr` in
  `src/ms2131/vendor_cmd_channel.c:L327`, `L376-L384` drops the second `MOVX A, @DPTR` read; every
  single V2 `0xB5` read to `0xF800..0xF83F` returns the previous `0xF8xx` byte (issue two reads
  per address and keep the 2nd reply).
- `MEASURED` (V3 clock-gated `0xFE00..0xFE6F` stuck-latch): When UVC streaming stops
  (`0xF004=0x00`, `0xF00B=0x07`, `0xF00C=0x00`), every address in `0xFE00..0xFE6F` echoes the
  single last latched byte (`0x00`, `0x01`, or `0xFF`); gate MJPEG decoding on clock enable or
  reject uniform non-zero fill across `0xFE00..0xFE24`.
- `MEASURED` (stale `PDEC_ACR_N`/`PDEC_ACR_CTS` on silent links): After HDMI audio stops,
  `0xE394`/`0xE390` remain latched across resolution switches; gate active audio rate decoding
  on `PDEC_AUD_STS` (`0xE364`) bit 7 (`0x81` active vs `0x01`/`0x00` silent) and `AUD_FIFO_STS`
  (`0xE27C`, `0x06` active vs `0x00` silent).
- `UNVERIFIED` (`0xF003..0xF00D`): Do not assign MS7200 `CLK_EN`/`RST_REL` names to these
  registers (`docs/notes/register-naming.md`).
