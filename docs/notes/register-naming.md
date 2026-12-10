# Register Naming Discipline, Corrections, and Unnamed Register Catalog

Technical reference for MS213x register naming rules, corrected subsystem attributions, cross-chip register block offsets, and the audited catalog of unnamed peripheral registers with live dump measurements.

## 1. Naming Discipline and Audit Rules

1. **A name is a factual claim.** Prefer a bare hex address over an unverified semantic name. Name the hardware mechanism rather than one consumer; if two readings of one address range both find support, check first whether it is actually two distinct hardware blocks (`0xFD80` vs `0xFDE0`), and if truly shared, name the bus or mechanism.
2. **Check rejections before naming.** Always consult [corrections.md](corrections.md) and `HYPO`/`REFUTED` markers before adopting a name.
3. **Multi-byte registers take one base name.** A 16-bit register gets a single name at its base address, not separate `_lo` and `_hi` names.
4. **Propagate renames with per-row evidence diffs.** Renaming a function definition without updating callers silently unresolves call operands (`tools/c51match`), which aggregate totals can hide if other rows gain simultaneously. Verify every rename with `tools/c51rows` and keep only changes where no row loses evidence.

### Source & Register Audit Outcomes

- **Named source audit (163 files):** 85 names flagged, 31 refuted, 54 contradicted/unsupported (46 contradicted, 8 unsupported: 41 functions, 13 files). Notable misattributions corrected:
  - `hdmi_rx_phy_timing.c` (`timing_lookup`/`rx_timing_apply`): actually audio. The 20-record, 18-byte table at code `0xF31E` holds the 9 IEC 60958 sample rates, `64 fs` per record, and 8 standard audio master clocks (`struct vtiming` fields `pre`, `sync`, `total` are an 8.192 MHz flag, `log2(MCLK ratio)`, and `MCLK/800`).
  - `hid_get_report.c`: UVC VC `GET_CUR`, not HID.
  - `link_regs_reload.c`: `dwc3_event_buffer_setup`.
  - `usb_device_ctrl.c` (`_hdmi_mode_apply`): `ep0_data_stage_submit`.
  - `sysinit.c`: four one-line bit-0 setters, not system initialization.
  - Five rename propagations dropped because per-row evidence fell (exposing duplicate public names across distinct routines): `hdmi_tx_mode_apply.c` `hdmi_mode_apply` (`0x95A5`), `hdmi_rx_config.c` `stream_start` (`0x7A8C`), `housekeeping_and_timer0.c` `usb_event_dispatch` (`0xBD7B`), `unsorted/2011.c` `stream_start` (`0xDA39`), `unsorted/cb14.c` `video_path_reset` (`0xCB14`).
- **Register-map re-read (414 unnamed touched peripheral addresses across 20 page bins):** 264 claims judged (plus 18 in `D0xx` pilot, all rejected), 120 rejected, 144 survived (90 byte-level names collapsed to 41 base register names in `src/ms2131/ms213x_regs.h`, plus 54 page corrections). Named touched addresses rose from 25 (5.4%) to 64 (13.7%) of 467.
  - `0xF696` (`vs_probe_ss`) is not an XDATA register: it is `CODE 0xF696`, the 26-byte UVC probe/commit template copied via `MOVC` in `usb_config_desc_load`.
  - Pairs whose base address was rejected while a companion byte survived remain unnamed pending review: `0xF052`/`0xF053` (timer 0 reload), `0xF660`/`0xF661`, `0xF845`..`0xF847`.
- **Unnamed register decode pass:** 4 registers gained verified names: `ASP_FORMAT` (`0xD096`), `AUPLL_CFG_COEF` (`0xFC21`), `AUPLL_UPD_TIMER_L`/`M` (`0xFC22`/`0xFC23`). Proposed and rejected: `CLK_EN0..2` (`0xF003`..`0xF005`), `RST_REL0..2` (`0xF00B`..`0xF00D`), `PIXCLK_DIV` (`0xF006`), `RX_RST_REL` (`0xF063`) -- write order resembles MS7200 `MISC CLK_CTRL`/`RST_CTRL`, but bit pairing breaks on `F004`/`F00C` and `F005`/`F00D`, no documentation names MS213x bits, and `F006`'s dump check is circular (`frame_rate_apply` derives `htotal` from the same divider).

## 2. Corrected Subsystem Attributions

### Two Distinct I2C Masters: `0xFD80` (DDC) vs `0xFDE0` (Serial Master)

An earlier hypothesis merged `0xFD80` and `0xFDE0` into one shared bus serving both DDC and an external codec. Checking the binary disproved this: they are **two separate engines**.

| Engine | Registers | Status | Ack to `0xFD20` | Firmware routines |
|---|---|---|---|---|
| DDC master | `0xFD80`..`0xFD8E` | `0xFD17` (`90 fd 17 e0 54 03` at `0x3BFA`) | `0x0C` (`90 fd 20 74 0c f0` at `0x3C01`) | `0x7055` (`ddc_read`) and one more |
| Serial master | `0xFDE0`..`0xFDEE` | `0xFD1C` (`90 fd 1c e0 54 03` at `0x3CF8`) | `0x03` (`90 fd 20 74 03 f0` at `0x3CFF`) | `0xB749`, `0xC2B7`, `0xD49F` |

- **DDC master (`0xFD80`):** Only accesses to `0xFD80` (`ddc_slave`, written from a variable, measured live as `0x50` with a sink on loop-out) are at `0x3C5D` and `0x7085`; `0xFD88 = 0x30` (`ddc_segment`, E-DDC segment pointer address) is at `0x7074`; `0xFD8A = 0x01`; performs 8-byte block reads. None of the `0xFDE0` routines touch `0xFD80` or `0xFD88`.
- **Serial master (`0xFDE0`, `serial_master_fde0.c`, `serm_*`):** Its two timing words hold cycle counts for 4.0 us and 4.7 us (I2C standard-mode `tHIGH` and `tLOW` minimums), confirming it is an I2C master. `0x8478` programs target registers `0x06`, `0x10`, and `0x15` on its slave; which device it addresses is not established (some boards carry an external `CJC8988` codec at `0xE0`).
- **Board option, not chip family:** Presence across 11 firmware images (static sweep noise floor is 8 scattered registers between the two MS2130S backups):

| Image | Serial/DDC registers touched |
|---|---|
| `MS2131S_ZNXC006` (`CJC8988 0xE0 RGBLed 48K`) | 9 of 9 |
| `Guermok_MS2131S_ZNXC004` (`CJC8988 0xE0 RGBLed 48K`) | 9 of 9 |
| `MS2131S_XSKJ001` | 9 of 9 |
| `MS2131_LIB_V2_0_27` (`GPIO0 PlugDetect`) | 7 of 9 (no `0xFD80`, no `0xFD88`) |
| `MS2130S_V1.2.4.1_ZNXC005` (`YUV4K30 NV12 MJPEG 48K`) | 9 of 9 |
| `MS2130S_V1.2.4.1_ZNXC008` (`YUV4K30 NV12 MJPEG 48K`) | 0 |
| `MS2130S` 2025-04-17 / 2025-10-29 backups, `MS2130-CLEAN-FIRMWARE`, `ms2130_sample_20230221`, `MS2109-CLEAN-FIRMWARE` | 0 |

`ZNXC005` and `ZNXC008` share the same MS2130S V1.2.4.1 feature set yet differ on whether the engine is driven, proving it is a board-level option. `MS2131_LIB_V2_0_27` drives `0xFDE0` without touching `0xFD80`/`0xFD88`, independently confirming two separate blocks.

### `0xF100`..`0xF14B` Is the USB DMA Streamer, Not the PLL

None of `0xF100`..`0xF14B` is a PLL. The earlier static-sweep attribution mistook `LCALL 0x1126` (`?C?LSTKXDATA`, C51's 4-byte constant `write32` helper) for Keil floating-point PLL helpers. The chip's real fractional-N PLL is at `0xD140`..`0xD150` (live-verified).

Verified layout from byte-matched `uvc_ep_program` (`0x68AC`) and `uvc_stream_start` (`0x4DD6`):

- `0xF100`..`0xF10D`: per-endpoint DMA streamer group, slot 5, ring base `0xF000`.
- `0xF120`..`0xF12E`: isochronous video streamer:
  - `0xF120` (`ISO_CTL`): written `0x80` first (also receives `0x05`, `0x89` at other sites)
  - `0xF121`..`0xF123`: `0xF122 = 0`, `0xF123 = 0` (unnamed)
  - `0xF124:0xF125` (`ISO_WINDOW`): `bytes * 2` (16-bit LE)
  - `0xF126:0xF127` (`ISO_BYTES`): `bytes` (16-bit LE transfer window, default `0x7800`)
  - `0xF128:0xF129` (`ISO_BUF_ADDR`): `cur->buf` (16-bit LE endpoint buffer address)
  - `0xF12A` (`ISO_PKT_SIZE16`): `(max_packet & 0x07FF) >> 4` (high speed, format 3; written `0x00`/`0x80` at 18 sites)
  - `0xF12C`: 2 when endpoint is paired (unnamed)
  - `0xF12E` (`ISO_PACKETS`): `iso_packets` when packets per interval exceed 1
- `0xF140`..`0xF14B`: per-endpoint DMA streamer group, slot 4, ring base `0xF400`: `F142:F143 = 0xF400`, `F144:F145 = 0x0400`, `F146:F147 = len`, `F148:F149 = cur->buf`. On S parts this group relocates `+0x600` (`0xF740 = 0x0D`, `0xF74B = 0x8A`).

Independent corpus corroboration: comparing `MS2130S_V1.2.4.1_ZNXC005`/`ZNXC008` (added video formats `YUV4K30`, `NV12 1080p120`, `MJPEG 4096x2160p60`) against the two plain MS2130S backups shows all 11 consecutive registers `0xF120`..`0xF12A` appear exclusively in the added-format builds (along with `0xF14F`, `0xF581`, `0xF582`, `0xF58B`, `0xF5A4`, `0xF5BF`, `0xFC16`, `0xFE4E`, `0xFE81`, `0xFE82`, `0xFE8B`).

### Other Header and Page Corrections

- **Scaler ratio bases:** `HSCALE` (`0xF65C`) and `VSCALE` (`0xF65E`) named the HIGH byte of 16-bit LE Q12 values based at `0xF65B` and `0xF65D` (`0x10` was the high byte of `0x1000` for 1:1; `scaler_ratio_set` writes both bytes).
- **Output timing mirrors:** `OUT_HTOTAL` (`0xF6A2`) and `OUT_VTOTAL` (`0xF6A4`) are read-only mirrors with no write site in non-S images. The programmed registers are `0xF622` (`otg_htotal`) and `0xF624` (`otg_vtotal`). `0xF62E`, `0xF630`, and `0xF63A` are three identical 12-byte window blocks (not 8-byte coefficient tables).
- **`0xD144`..`0xD145` is not a counter:** `0xD144` reads `0x10` across all 16 dumps and `0xD145` is `fracpll_postdiv_sel`. Reprogramming the output mode during scaler sweeps updated `0xD145`, making the LE16 pair jump by multiples of 256. Removed from the do-not-diff list.
- **54 page-level corrections grouped by subsystem:**
  - `0xE000`, `0xE084`, `0xE094`, `0xE098`, `0xE0B4`, `0xE0C0`, `0xE144`: firmware-written configuration (within `0xE080`..`0xE0FC` and `0xE140`..`0xE177`), not hardware measurement.
  - `0xE180`: at least a 16-bit status word; bits 8 and 12 in `0xE181` are half of the firmware's lock condition.
  - `0xE3A0` and `0xE3A4`: two 32-bit registers (not an 8-byte blob); precondition is signal lock, not streaming.
  - `0xEF80`/`0xEF88`, `0xEFC8`/`0xEFD0`, `0xEFF0`: write-1-to-clear event files (not free-running counters): `0xEF80` status / `0xEF88` ack (event word 0); `0xEFD0` ack of `0xEFC8`; `0xEFF0` firmware-written, single writer, one-hot state codes.
  - `0xF004`: bit 0 is the video path run flag (read back as path-up predicate).
  - `0xF00E`: per-slot clock output gate, one-hot (`0->0x08`, `1->0x04`, `2->0x02`, `8->0x01`), matching PLL slot page `0xD100 + (sel << 4)`.
  - `0xF027`: third phase of one `F028`/`F026`/`F027` per-slot sequence (not the set half of a pair).
  - `0xF082`: belongs to `usb_start`, not the `0xF084`..`0xF086` triple. `0xF0A1`, `0xF0B4`, `0xF0B5` are present and written.
  - `0xF100`, `0xF104`, `0xF105`, `0xF10C`, `0xF10D`, `0xF140`, `0xF144`, `0xF145`, `0xF14B`: USB DMA streamer, not PLL.
  - `0xF21B` written by two routines at two times; `0xF21E` written only on soft re-enumeration; `0xF221` constant 3.
  - `0xF5xx` (static sweep missed `INC DPTR` increments): `0xF584 = 0xFF` and `0xF587 = 0xFF`, while `0x0F` and `0x1F` belong to `0xF586` and `0xF589`. `0xF588`, `0xF5A8`, `0xF5AA` are written via a C51 common block. `0xF5C3` is not S-only. `0xF507` and `0xF513` have two sites each. `0xF592`, `0xF595`, `0xF5A6`, `0xF5EA` are constants. `0xF5D6` touches both nibbles.
  - `0xF841`: audio sample rate publish status, not MJPEG.
  - `0xFB07`: register `0x07` of HD transmitter page `0xFB00 + (page << 8)`.
  - `0xFC05` and `0xFC08`: HDMI audio clock generator (sole writer `0x73DB`), not USB.

### HDMI RX `0xE0xx` 32-Bit Configuration Constants

Measured across 11 flat (non-S) MS2130 and MS2131 images (2023--2026) via static `write32` scan:

| Address | Value | Scope across 11 images |
|---|---|---|
| `0xE094` | `0x0112FFF0` | all 11 images |
| `0xE098` | `0xFFFF0800` | all 11 images |
| `0xE144` | `0x0000223A` | all 11 images |
| `0xE16C` | `0x00000A92` | all 11 images |
| `0xE080` | `0x30150020` / `0x30110000` | `0x30150020` in 9 (2025+); `0x30110000` in 2023 `MS2130-CLEAN` and `ms2130_sample_20230221` (delta `0x00040020`, bits 18 and 5) |
| `0xE084` | `0x00003F18` | 9 images (2025+); not written in the two 2023 builds |
| `0xE2C0`, `0xE2D4`, `0xE2E4` | variable | PHY indirect port (index, command 1/2, mode 0), not fixed constants |

The two distinct `write32` sets split strictly by SDK date (2023 vs 2025+), not by chip. Because `0xE094`, `0xE098`, `0xE144`, and `0xE16C` never vary and are never read back, static firmware analysis cannot decode their bitfields; keep them as bare constants in source until a datasheet or controlled live readback experiments decode them.

## 3. Cross-Chip Register Block Maps

### MS2109 to MS2131

Derived from the MS2109 A7 mask ROM (`JZY-HDMI-V1.4-20200605` / `L-331`) and D7 ROM (`ms2109-d7-1024x600`):

| MS2109 | MS2131 | Offset | Verification |
|---|---|---|---|
| `F002`..`F006` | `F051`..`F055` | `+0x04F` | Timer: ROM `0x69E2` writes reload `0x01D6`, stop, clear, run (`cpu_clock.c:123-127`); T0 ISR clears `F005` (`0x526A`), INT1 ISR clears `F006` (`0x5618`) |
| `F500`..`F5FF` | `F800`..`F8FF` | `+0x300` | MJPEG encoder block |
| `FA00`..`FA1F` | `F500`..`F51F` | `-0x500` | `hdmi_rx_setup` sequence with identical constants (A7 `0x5CF6-0x5D2F`, D7 `0x7560-0x7586`); idle bytes equal except `F510`, `F513` |
| `F920`..`F94F` | `F580`..`F5AF` | `-0x3A0` | Same 21-bit LE window triples, 16-bit widths, flag masks (A7 `0x6692-0x6751`, D7 hook `0xCE02-0xCE41`); idle defaults equal (`F59B=C5`, `F5A0-F5A2=DF C1 F0`, `F58A=20`, `F58B=A0`) |
| `F9A0`..`F9DF` | `F5C0`..`F5FF` | `-0x3E0` | `f5e0_probe` byte-for-byte (D7 `0x7540`, A7 `0x6D56`), `F5C0` strobe/read, `rx_eq_set` on `F5C1`, `F5CF` bit 7 pulse; idle bytes equal except `F5C1`, `F5C2`, `F5ED` |
| `FD00`..`FD43` | `F620`..`F663` | `-0x6E0` | Output timing block (D7 `0x2298-0x2332` vs MS2131 `0x4634-0x46C0`), `f620_bit0_set`, `scaler_picture_defaults` pair; `FD90`..`FDC9` -> `F6B0`..`F6E9` by same offset (code shape only, no dump past `FD8F`) |

Consequently, MS2107/MS2109 meanings for `F003`..`F006` (timer/INT1 acknowledges) do NOT apply to MS2131. Unmapped: MS2109 `F960`..`F98F` (no MS2131 counterpart); `F9E0`..`F9FF` -> `F600`..`F61F` is plausible only. MS2109 has no `D0xx`, `F2xx`, or `FCxx` accesses.

### MS7200 SDK AUPLL to MS2131

`AUPLL_REGBASE 0x0400` maps to MS2131 `0xFC17` (`+0xF817`) for offsets `+0x0A`..`+0x23` (`0xFC21`..`0xFC3A`) only:
- `FC21` (`COEF = 0x0A`) and `FC22:FC23` (`UPD_TIMER = 0x0300`) are written in SDK order and match reset values.
- `FC25`..`FC32` read seven LE16 words `0x40`, `0x80`, `0xEA`, `0x100`, `0x116`, `0x180`, `0x1C0` at `TH1`..`TH7` (about 1/3 of SDK commented values; exact for `TH1, 2, 4, 6, 7`).
- `FC33`..`FC3A` read `0B 0A 09 05 05 09 0A 0B` (`STEP1..4 = 5, 9, 0x0A, 0x0B` for INC stored `4..1` and DEC stored `1..4`).
- Discrepancies: `FC3B` (SDK's `M_VAL` slot) is toggled by `hdmi_rx_audio_fifo_reset` like `CFG_CTRL` bit 0; `FC17` (`PWR`) and `FC18` (`M`) read `0` while running; nothing writes `FC17`..`FC20`; `FC00`..`FC16` lie outside the map.

### Other Page Boundaries

- `0xF200` page is `0x24` bytes wide (`F224`..`F2FF` read `FF` in all 12 dumps); its driver code is byte-identical across MS2130, MS2130S, MS2131, and MS2131S.
- `0xD090`..`0xD0AC` exists in MS2131 and every S image with identical constants, and in no MS2130 image.

## 4. Complete Unnamed Register Catalog and Live Dump Measurements

All entries below are verified read-only against firmware images, ROM dumps, and XDATA dumps. Notation: `ZNXC006 0x...` denotes `.code` file offsets; `b1:` denotes bank 1; `c00`..`c07` denote the live capture session XDATA dumps (`c00` idle before capture, `c01`..`c04` YUYV captures, `c05`..`c06` MJPEG captures, `c07` after capture closed).

### 0xF000 Page: System, Pads, and Audio Routing

- **`0xF003`:** Set before, and cleared after, the same bits of `F00B`. Bit 6: `hdmi_input_start` and `output_recycle_twice` set it just before `F00B` bit 6 (`hdmi_input.c:545-546`, `output_recycle.c:41-42`) and clear it just after `F00B` bit 6 (`output_recycle.c:53-54`, image `0xC678`). `[7:2]`: `video_restart` sets them after `pll_wait_lock(2)` and just before `F00B[7:2]` (`hdmi_input.c:860-862`); `video_path_stop` clears them after `F00B` (`hdmi_input.c:911-913`). `[1:0]` are never set here, while `F00B[1:0]` are (`hdmi_input.c:695,702`). Reads `00` idle (`c00`, `ms2131_nosig`) and `FC` once path is up (`c01`..`c07`, `cable_nosignal`). MS2130 has the same bit 6 sequence (`0x6E73`). S parts OR in `FC` and AND with `07` (`ZNXC006 0x116F2`, `0x75F0`). Whether it gates clocks, power, or something else is unknown (MS7200 `CLK_CTRL0` at `MISC 0x03` is only an analogy).
- **`0xF004`:** Bit 0: `video_restart` sets it right after `F003 |= FC` (`hdmi_input.c:861`); `video_path_stop` clears it after `F00C` bit 0 (`hdmi_input.c:912-914`); `frame_rate_apply` (sole reader) tests it to decide whether to park/release the path (`hdmi_input.c:748,814,822,834`). Bit 5: only `audio_serial_port_apply` sets it, after `f00c_bit5_update(0)` and before `D090`/`D096`..`D09A` writes (`audio_serial_port.c:126-127`); `d0_block_init` then sets `F00C` bit 5 (`hdmi_input.c:2607`); non-lib `main` never reaches this path (routes 5 and 9, `main.c:521-522`). Reads `00` idle and `01` capturing (`c00`, `c01`..`c06`). S parts: `ORL 6F` next to `F00C ORL 7B` (`ZNXC006 0x116F9-0x11707`), and `ORL 10` next to `F00C ORL 04` (`ZNXC008 0x1058D`, `0x10594`). Meaning unknown.
- **`0xF005`:** Unit bring-up bits. Bit 6: `usb_desc_stage` right after `pll_wait_lock(1)` (`hdmi_input.c:599`). Bit 2: `hdmi_mode_apply` before `hd_tx_phy_init` (`hdmi_tx_ddc.c:699`). Bit 3: with `F00D` bit 3 in `mix3_mode` cases of `audio_route_set` (`hdmi_input.c:2629-2630`). Bit 4: route cases 8..12 and `ddc_f065_bit4_set` (`hdmi_input.c:2636-2704`). Bit 5: with `F00D` bit 5 in `csc_config` before `CSC_CTRL` (`video_mode_apply.c:36-37`). `ZNXC006` S audio bring-up does `ORL 18` (`0x15CAF`). Not a counter: reads `40` in all MS2130 dumps, `58` in unlocked MS2131 dumps, `7C` in locked ones. (On MS2107/MS2109 `F005` is T0 pending clear; MS2131 uses `F051`..`F055`.) Meaning unknown.
- **`0xF006`:** Sole writer `pixclk_set_divider` (`0xC029`): writes `0xF0`, programs pixel PLL for `960 MHz / div` (clamped `48..340 MHz`), waits for ready, then writes `div - 1` (`hdmi_input.c:2496-2509`, image `0xC02E`). `frame_rate_apply` chooses `div` from 240 down to 3 with `htotal = 480 MHz / div / fps / vtotal` (`hdmi_input.c:789-809`). Dumps match (`c00` `0x12` at 802x525@60; `0x02`/`0x03`/`0x04` at 1920+/1280x1024/1360x768 output). S parts only do `ORL 04`. (On MS2107/MS2109 `F006` is INT1 ack; MS2131 uses `F055`.) Which clock it divides is unknown.
- **`0xF008`:** Bit 2: `hdmi_input_start` clears it first before `pixel_pll_program` (`hdmi_input.c:519`). S parts set it conditionally (`ZNXC006 0x12E19`) and clear it on another path (`0x12ECE`). Reads `0x30` in every MS2130 and MS2131 dump. Meaning of bit 2 and `[5:4]` unknown.
- **`0xF00B`:** Bits change after the matching `F003` bit is set and before it is cleared; only `F00B` is pulsed or dropped alone. `frame_rate_apply` and `capture_restart` drop bit 7 with `F00C` bit 0 and raise both again (`hdmi_input.c:753-754,816-817,2526-2530`). `video_path_stop` and `output_recycle_twice` clear bit 5 alone (`hdmi_input.c:902`, `output_recycle.c:47`). LIB `usb_f2_init` pulses bit 0 low then high (`usb_uvc_stream.c:393-394`). `[1:0]` are set before `usb_start` (`hdmi_input.c:695,702`) and survive `video_path_stop`'s `&= 03`. Reads `03` idle, `FF` capturing, `7F` on `cable_nosignal` (with `F00C=00`, `F050=01`, `F003=FC`). Polarity (`1 = released`) and function unproven. (Note: code address `0xF00B` is `sharpness_set`.)
- **`0xF00C`:** Bit 0: `video_restart` sets it after `F004` bit 0 (`hdmi_input.c:861-863`); `video_path_stop` clears it (`hdmi_input.c:912`); `frame_rate_apply` and `capture_restart` drop it with `F00B` bit 7 and set it again (`hdmi_input.c:754,817,2527,2530`). Bit 5: `audio_serial_port_apply` clears it (`f00c_bit5_update(0)`) after `D0A7`..`D0AC` and before `F004` bit 5 and `D090`/`D096`..`D09A` (`audio_serial_port.c:118-138`); `d0_block_init` then sets it (`hdmi_input.c:2607`). Reads `00` idle and `01` capturing. S parts: `ORL 7B` next to `F004 ORL 6F` (`ZNXC006 0x11706`) and `ORL 04` next to `F004 ORL 10` (`ZNXC008 0x10594`). Meaning and polarity unknown.
- **`0xF00D`:** Bit 3 set right after `F005` bit 3 (`audio_route_set` `mix3_mode` cases, `hdmi_input.c:2629-2630`; `ZNXC006` S audio bring-up `0x15CBD`). Bit 5 set right after `F005` bit 5 in `csc_config` (`video_mode_apply.c:36-37`). Bit 2 set by `audio_init` (`out_mode.c:40`; `ZNXC006 0x13F51`); `F005` bit 2 is enabled later by `hdmi_mode_apply`. MS2131 never sets bits 4 or 6 despite `F005` having them. Reads `04` on MS2130, and on MS2131 `0C` before input lock and `2C` after. Meaning unknown.
- **`0xF010`:** `hdmi_input_start` writes `0x44` once at its end after `UNIT_OFF` bit 0, alongside `F011=0x44`, `F012=0x44`, `F013=0x04` (`hdmi_input.c:557-563`; MS2130 `0x6ED6`, MS2131 `0x7E8D`). Reads `44` in every MS2130 and MS2131 dump. Meaning unknown.
- **`0xF011`:** `0x44`, second of the `F010`..`F013` run in `hdmi_input_start`, written via a store/`INC DPTR` common block in MS2130 and MS2131. Reads `44` in all dumps. Meaning unknown.
- **`0xF012`:** `0x44`, third of the `F010`..`F013` run in `hdmi_input_start`. Reads `44` in all dumps. Meaning unknown.
- **`0xF013`:** `0x04`, last of the `F010`..`F013` run (high nibble `0` vs `4` in `F010`..`F012`). Reads `04` in all dumps. Meaning unknown.
- **`0xF014`:** Write-only in code. `hdmi_input_start` writes `0x33` just before `F003`/`F00B` bit 6 set and `0x23` right after (`hdmi_input.c:544-547`). `video_restart` and `output_recycle_twice` write `0x23` just before `UNIT_OFF` bit 0 is cleared (`hdmi_input.c:865-866`, `output_recycle.c:44-45,60-61`). `video_path_stop`, `output_recycle_twice`, and end of `hdmi_input_start` write `0x32` just before `UNIT_OFF` bit 0 is set (`hdmi_input.c:558-559,904-905`, `output_recycle.c:49-50,65-66`). Reads `32` idle (`c00`, MS2130) and `23` with path up (`c01`..`c07`, `cable_nosignal`). Meaning unknown.
- **`0xF016`:** Bit 6: non-lib `serial_master_timing_apply` sets it last after `DDC_TIMING` writes (`hdmi_tx_ddc.c:391`). LIB, which bit-bangs sink DDC on `P0`/`P1` (`i2c_bitbang.c:510`), omits that write and clears bit 6 in `usb_desc_stage` just before `ddc_bb_bus_clear` (`hdmi_tx_ddc.c:208-209`, `hdmi_input.c:697-698`). Fits a hardware DDC master select, unproven. Reads `0x44` on MS2131 and `0x04` on MS2130 (bit 2 reads `1`, never written by MS2130/MS2131). S parts do `ORL 40` and `ANL 7F` (`MUX5=2` clears bit 7). (Note: code address `0xF016` is `video_mute_set`.)
- **`0xF017`:** Two nibbles: `pad_nibble_set` selectors 2 (low) and 3 (high) (`hdmi_input.c:1433-1434`). `hdmi_input_start` writes `0x22` (`hdmi_input.c:525`), first of the `22 22 22 22 88 88 82` run over `F017`..`F01D` (MS2130 `0x6E40`, MS2131 `0x7DD6`). Reads `22` in all dumps. "Drive" unproven. S parts clear `F018[7:4]` and `F01A[3:0]` in audio bring-up (`ZNXC006 0x15C9A`), and `ZNXC006` toggles `F01D` (`&= FC` / `|= 06` at `0x3973`, `0x3990`). Pin mapping unknown.
- **`0xF018`:** `pad_nibble_set` selectors 4 and 5 (`hdmi_input.c:1435-1436`). `hdmi_input_start` writes `0x22` (MS2130 `0x6E40`). Reads `22`. MS2131S audio bring-up (`ZNXC006 0x15C9A`) clears `[7:4]` along with `F01A[3:0]`, `UNIT_OFF` bit 4, `F005 |= 18`, `F00A |= 08`, `F00D |= 08`. Meaning unknown.
- **`0xF019`:** `pad_nibble_set` selectors 6 and 7. Written `0x22` by `hdmi_input_start`; reads `22` in all dumps; no other writer in any image. Meaning unknown.
- **`0xF01A`:** `pad_nibble_set` selectors 8 and 9 (`hdmi_input.c:1439-1440`). `hdmi_input_start` writes `0x22` (same on MS2130). Reads `22`. MS2131S audio bring-up clears `[3:0]` with `F018[7:4]` (`ZNXC006 0x15CA1`). Meaning unknown.
- **`0xF01B`:** Written `0x88` once by `hdmi_input_start` (same on MS2130). Reads `88` in all dumps. Not reachable via `pad_nibble_set`. Meaning unknown.
- **`0xF01C`:** Written `0x88` once by `hdmi_input_start` (same on MS2130). Reads `88` in all dumps. Meaning unknown.
- **`0xF01D`:** Low nibble is `pad_nibble_set` selector 1. `main`'s `pad_f01d_low_init` writes `6` (`lut_pad_spi_init.c:71-76`), then `hdmi_input_start` immediately overwrites the byte to `0x82` (`main.c:515-518`, `hdmi_input.c:531`), so every MS2131 dump reads `82`. `ZNXC006` updates it when XDATA `0x12B2` changes: nonzero sets `0x1C8A` bit 1 and `F01D &= FC`; zero clears `0x1C8A` bit 1, writes `0x1C89 = 100`, and `F01D |= 06` (`0x3930-0x3997`; `0x1C89`/`0x1C8A` are LED period/state). Meaning unknown; "drive" unproven.
- **`0xF041`:** Read-only, read solely by `housekeeping_pass`. When capturing, frame watchdog fires, and `F620` bit 0 is set, polls `F041` up to 1428 times for nonzero, else runs `capture_restart` (`housekeeping_and_timer0.c:76,117-124`, image `0xA0D9`; MS2130 `0x6847`). Reads `00` idle, `00`/`01` capturing (`c01`..`c06`), `F0` after capture closed (`c07`), `F2` in both 720p dumps. Live input-activity status; bit layout unknown.
- **`0xF04C`:** Bit 0 set on every path release (after `F050` and `F00B`/`F00C`, before `CAPTURE_CTL` and `F04D[6:5]`) and cleared on every park (after `F04D` and `CAPTURE_CTL`, before `F050`; `hdmi_input.c:749-754,834-837,875-877,898-901,2522-2539`). Bit 1: `frame_rate_apply` sets it when `cur_format` is MJPEG and clears otherwise (`hdmi_input.c:820-830`). Measured: `01` in YUYV captures (`c01`..`c04`), `03` in MJPEG (`c05`, `c06`) and after close (`c07`), `02` in `c00`/`ms2131_nosig`, `00` on `cable_nosignal`. S parts perform the same `cur_format == 1` test (`ZNXC008 0x10D3A`) and also use bit 2 (`ANL F8` at `0x133D5`, `ORL 04` at `0x10578`). (Note: code address `0xF04C` is `hdmi_out_disable`.)
- **`0xF04D`:** `[6:5]` set last on capture path release (`frame_rate_apply`, `video_restart`, `capture_restart`) and cleared first on park (`video_path_stop`, `frame_rate_apply` park). No other bits written. Reads `60` capturing, `00` idle. MS2130 identical; S parts never write it.
- **`0xF050`:** Bit 0 set on every park (`video_path_stop`, `frame_rate_apply`, `capture_restart`) and cleared on every release (`hdmi_input.c:752,815,868,901,2525,2528`). In `capture_restart`: `F050` set -> `F00B.7` & `F00C.0` cleared -> `F050` cleared -> `F00B.7` & `F00C.0` set. Reads `00` with path up and in `c00`/`ms2131_nosig`; reads `01` on MS2130 and `cable_nosignal` (where `F04C`, `F04D`, `F00C` are `00`). Likely capture path hold/reset; unproven.
- **`0xF056`:** Bit 0 set once by `hdmi_rx_front_init` between `F583`/`F58C` and `F597..` ranges (same on MS2130). Reads `01` in all dumps. Meaning unknown. (Note: code address `0xF056` is `ep0_send_status`.)
- **`0xF060`:** `hdmi_rx_config` sets `[1:0]` together once as its second-to-last write, followed by `F065` bit 3 (`hdmi_rx_config.c:108-109`). Every MS2130, MS2131, and S image has a set-`03` site. Reads `03` everywhere. Meaning unknown. (Note: code address `0xF060` is `f600_bit0_set`.)
- **`0xF061`:** Bit 2 written where MS7200 SDK `_drv_hdmi_rx_audio_init` calls `ms7200drv_hdmi_audio_clk_enable(TRUE)` (`MISC_CLK_CTRL1` bit 0): `stream_start` executes `FC22:FC23 = 0x0300`, `FC21 = 0x0A`, `regModifyBool(F061, 04, 1)`, `regModifyBool(F063, 02, 1)` (`hdmi_input_regs.c:50-56`), then sets bit 3. `hdmi_rx_config` after `stream_start` sets `[1:0] = 01` (`hdmi_rx_config.c:84-85`). `audio_init` sets bit 6 (`out_mode.c:41`). S parts also write `[5:4]` (`ORL 50`, `ANL CF`, `ORL 20`). Reads `4D`. The old "DDC/EDID slave" label for `F060`..`F065` has no support for this bit.
- **`0xF063`:** Bit 3: `hdmi_rx_controller_hpd_set` writes it where MS7200 SDK `hpd_set` releases EDID reset (`MISC_RST_CTRL1` bit 2) via `regModifyBool` (`hdmi_rx_hpd.c:35,42`); `hsdaoh` writes `F063=0x00` before EDID RAM writes and `0x08` after. Bit 1: `stream_start` sets it where SDK calls `audio_dll_clk_reset_release(TRUE)` (`RST_CTRL0` bit 7; `hdmi_input_regs.c:54`). Bit 2: cleared while `audio_clk_div_config` programs `FC00`..`FC10`, then set with bit 4 (`0x14`, `hdmi_rx_phy.c:897,906`). Bit 4: pulsed clear then set when `FC16` stays bad past poll limit (`hdmi_input.c:2196-2203,2455-2463`). Reads `1E` locked, `0A` on `cable_nosignal`, `02` in `ms2131_nosig`. Combines bits from two MS7200 registers, so no SDK name applies.
- **`0xF065`:** Bit 3: set last by `hdmi_rx_config` (`hdmi_rx_config.c:109`), by `f065_bit3_apply(1)` from `input_state_task` (`get_min_route.c:53`, `hdmi_input.c:2062,2154,2329,2422`), and by `audio_route_set` case 13 and default; routes 14 and 15 clear it (`hdmi_input.c:2683-2696`). On S parts `F065.3 = 1` corresponds to HD TX audio source = HD RX, though MS2130 sets it too. Bit 4: `ddc_f065_bit4_set` sets it with `F005` bit 4 (`hdmi_input.c:2700-2706`, `main.c:485,520`); on S it tracks route record `[3] != 0`. Bit 2: set by route 14. Reads `18` on MS2131 and `08` on MS2130. Unrelated to DDC (`ddc_f065_bit4_set` is a misleading name).
- **`0xF082`:** Written `0` once per `usb_start` after `usb_core_init` (and via `usb_reenumerate`) in every image. Reads `00`. Part of USB bring-up, not the `F084` triple. Meaning unknown.
- **`0xF084`:** First of a per-mode triple written solely by `audio_init`: mode 0 writes `40 71 02`, mode 1 writes `80 71 02`, `main` passes 0 (`out_mode.c:32-54`; MS2131 `0xC5C2`, MS2130 `0xA8C1`). Reads `40 71 02`. `ZNXC006` writes the same triple to `F025`..`F027` then `F084`..`F086` across three switch cases: `80 71 02`, `FF 6F 02` (also sets `F00A` bit 1), and `40 71 02` (`.code 0x13F89, 0x13F97, 0x13FB7`). Meaning unknown. (Note: code address `0xF084` is `pll_slot_select`.)
- **`0xF085`:** `0x71` in both `audio_init` modes (`INC DPTR` from `F084`). `ZNXC006` writes `0x71` or `0x6F` here and at `F026`. Reads `71`. Meaning unknown.
- **`0xF086`:** `audio_init` writes `0x02` in both modes (`out_mode.c:48,53`). `ZNXC006` writes `02` here and at `F027`; `XSKJ001` also has a path writing `00` to `F027` and `F086` (`.code 0x15576`); MS2130S does `ANL FD` once. Reads `02`. Meaning unknown.
- **`0xF098`:** `audio_init` sets bits 4 and 0 once between `F061 |= 40` and `audio_rate_publish` (`out_mode.c:42`, MS2130 `0xA89B`). No `MOV DPTR,#F098` site in S images. Reads `11` everywhere. Meaning unknown.
- **`0xF0A5`:** Byte `[1]` of `AUD_MIX3` (`F0A4`), input select matching `AUD_MIX1` layout (`00` input A, `FF` input B). `audio_route_set` writes `FF` only for `i2s1_mode 12` (USB OUT) with `AUD_MIX3 = 08`. Better spelled `XBYTE[AUD_MIX3 + 1]`. Reads `00`. (Note: code address `0xF0A5` is `audio_mute_clear`.)
- **`0xF0A6`:** Bit 0 set only for `i2s1_mode 9` (I2S1 out = HDMI RX) and cleared for 10, 11, 12 (the modes programming `AUD_MIX3`; `hdmi_input.c:2636-2672`). Fits an I2S1 out source select (HDMI RX vs MIX3, analogous to S `MUX5`); unproven. Reads `01` on MS2131 (`main` applies 9) and `00` on MS2130 (reset value). Other bits unknown.
- **`0xF0B1`:** `audio_clk_block_init` ORs `F3` then clears bit 1 (net `F1`; `streamer_window.c:111,117`, image `0xCBB4`, `0xCBE6`). S counterpart identical (`ZNXC006 .code 0x140B9`, `0x140E1`..`0x14106`); a separate S routine sets bit 1 when argument is nonzero (`0x14119-0x14122`). Reads `F1`. Meaning unknown.
- **`0xF0B2`:** Written `0x0F` once by `audio_clk_block_init` (MS2130, MS2131, S). Reads `0F`. Meaning unknown.
- **`0xF0B3`:** Written `0x00` once by `audio_clk_block_init` (`streamer_window.c:113`; MS2130 and S `ZNXC006 .code 0x1409B`). Reads `00`. Meaning unknown.
- **`0xF0B4`:** `audio_clk_block_init` writes `FF`, reads it back to compute `F0B5 = F0B4 >> 3`, `F0B6 = F0B4 * 7 / 8`, `F0B8 = F0B4 >> 3` (`streamer_window.c:114-119`, image `0xCBBE-0xCBFC`; S `ZNXC006 .code 0x1409B, 0x140CA, 0x140F8`). Reads `FF` on both chips. The 1/8 and 7/8 values resemble low/high watermarks; unproven. (Note: code address `0xF0B4` is `regSetBits`.)
- **`0xF0B5`:** `F0B4 >> 3`, written once by `audio_clk_block_init`. Reads `1F`. Meaning unknown.
- **`0xF0B6`:** `F0B4 * 7 / 8`, written once by `audio_clk_block_init` and S counterpart. Reads `DF`. Meaning unknown.
- **`0xF0B8`:** `F0B4 >> 3` (same as `F0B5`), written last by `audio_clk_block_init` and S. Reads `1F`. Meaning unknown.

### 0xF500 and 0xF600 Pages: RX Front End and Scaler

- **`0xF507`:** Bit 2 set by `hdmi_rx_setup` when `mode != 0` (`hdmi_input_start` passes 2), cleared when 0. MS2109 ROMs write whole byte `0x04` to `FA07` (D7 `0x7560`, A7 `0x5CF6`). Reads `0x04` idle on MS2109, MS2130, MS2131, and both S parts (MS91xx driver's bit 1 mute reading is rejected). Meaning of bit 2 unknown.
- **`0xF508`:** Bits `6:4 = 1` when `mode == 3`, else `0` (`hdmi_rx_setup`; no caller passes 3 in this build). MS2109 ROMs write `FA08 = 0` at the same point (A7 `0x5D01`). Reads `0` on every part.
- **`0xF510`:** Bits `2:0 = 1` then bit 3 set (`hdmi_rx_setup`). MS2109 A7 does `regModify(FA10, 0x07, 0x01)` (`0x5D1A`); D7 sets `FA10` bit 3 (`0x7571`). Reads `0x19` on MS2130/MS2131/S, `0x11` on A7 MS2109 (bit 4 always reads 1 and is never written; bit 3 differs because A7 never sets it).
- **`0xF513`:** `regModify(0x3F, 0x32)` then `regModify(0x0F, 0)`, net `[5:4] = 3`, `[3:0] = 0`. MS2109 ROMs do only `regModify(FA13, 0x3F, 0x32)` (A7 `0x5D25`, D7 `0x757C`) and read `0x32` vs MS213x `0x30`. (`FA00`..`FA1F` and `F500`..`F51F` are idle byte-identical except `F510` and `F513`.)
- **`0xF514`:** Bit 1 cleared by `hdmi_rx_setup`, never set. MS2109 D7 also clears `FA14` bit 1 (`0x5817` via `0x7D5E`) before setting `F9CD` bit 0 and clearing bit 1 (`0x582B` via `0x7A23`); A7 has the same `FA14` thunk (`0x6CAD`). Meaning unknown.
- **`0xF581`:** Bits 5 and 0 set in `hdmi_rx_front_init`, never cleared. MS2109 A7 drives `F921` bit 5 and bit 0 via separate bool thunks (`0x6E01`, `0x6E0E`), setting bit 5 after window writes (`0x3611`). Reads `0x2B` on MS2130/MS2131/S, `0x0B` on MS2109 (bit 5 clear). Meaning unknown.
- **`0xF582`:** Bit 7 set with `F58E` bits 5, 1 when input rate > output rate (`frame_rate_mode`) or capture lags (`fps_lock_irq`). Bit 6 set with `F5A4` bit 2 for interlaced input (`rx_interlace_set`). MS2109 A7 has the identical `a > b` routine on `F92E`/`F922` bit 7 (`0x6410`) and sets `F922` bit 3 when a computed sum exceeds `0x200000` (`0x1730`, `0x17B5`); other MS213x images do `ANL #0xF7` / `ORL #0x08` on `F582`. Measured bit 7: clear idle before capture, in YUYV 800x600 and MJPG 1080p60; set in YUYV 1080p60/720p60/1080p30, MJPG 720p30, and idle after. Meaning unknown.
- **`0xF583`:** Written `0x10` once in `hdmi_rx_front_init`. MS2109 D7 writes `0x10` to `F923` (`0xCD98`); A7 writes a parameter (`0x6F52`). Reads `0x10` on MS2130/MS2131, `0x0D` on MS2131S, `0x0A`/`0x0D` on MS2130S, `0x36` on MS2109. Meaning unknown.
- **`0xF584`:** `F584`..`F586` is a 21-bit LE value `0x0FFFFF`. MS2109 A7 writes `F924`..`F926` as low 16 bits then `(v >> 16) & 0x1F` (`0x66FE`, `0x6276`, `0x4A94`); D7 writes `960*540 - 1 = 0x07E8FF` for 1920x1080 input (`0xCDDC-0xCE0F`); A7 reads `F924`..`F926` back if a computed sum exceeds `0x200000` (`0x1730-0x1776`). With `F591` (`0`), forms end of a range; address space unknown.
- **`0xF587`:** `F587`..`F589` is a 21-bit LE value `0x1FFFFF`. MS2109 A7 writes `F927`..`F929` identically (`0x671E`), D7 writes `1920*540 - 1 = 0x0FD1FF` (`0xCE22`); A7 reads `F927`..`F929` when `F944` bit 2 is clear and `F948`..`F94A` when set (`0x16CA-0x1718`). Paired start is `F594` (`0x100000` here; `960*540` in D7).
- **`0xF58A`:** No direct access in any MS213x or MS2109 image. Measured `0x20`, `0x24`, or `0x25` (bit 5 fixed, bits 2 and 0 vary): `0x20` no input and before first 1080p60 capture; `0x24` during/after captures and `cable_nosignal`; `0x25` in 720p dumps, `out_2560x1440`, and `d000` sessions. MS2109 `F92A` reads `0x20`. Meaning unknown.
- **`0xF58B`:** Bit 7 set in `hdmi_rx_front_init`. MS2109 A7 sets/clears `F92B` bit 7 by flag (`0x6E1B`). Reads `0xA0` on every part including MS2109 (bit 5 is power-on default).
- **`0xF58C`:** Written `0x25` once in `hdmi_rx_front_init`. MS2109 D7 writes `0x16` to `F92C` (`0xCD9E`), A7 writes a parameter (`0x6F5B`). MS2109 units read `0x30` and `0x20`; MS2130S reads `0x2A` or `0x25`. Meaning unknown.
- **`0xF58E`:** Bits 5 and 1 move together with `F582` bit 7 (`frame_rate_mode`, `fps_lock_irq`). MS2109 A7 has the same `regModify(F92E, 0x22, a > b ? 0x22 : 0)` (`0x6410-0x6437`). Measured `0x22` whenever `F582` bit 7 is set; MS2109 units read `0`. Meaning unknown.
- **`0xF591`:** `F591`..`F593` is 21-bit LE `0`, start paired with `F584` end. MS2109 A7 writes `F931`..`F933` from a 32-bit temp (`0x669E`, low 16 then bits 20:16); MS2109 units read `0`.
- **`0xF594`:** `F594`..`F596` is 21-bit LE `0x100000`, start paired with `F587` end. MS2109 A7 writes `F934`..`F936` identically (`0x66BE`); D7 hook writes `960*540 = 0x07E900` (`0xCE16`), contiguous with `F924` end (`0x0FFFFF` -> `0x100000` here).
- **`0xF597`:** 16-bit LE 960 (paired with `F599`). MS2109 A7 writes `F937` and `F939` as `(x + 1) / 2` (`0x6F21`, `0x6F2B` via `0x4AD8`); D7 writes 960 to both for 1920x1080 input (`0xCE30`). MS2109 units read 184 and 180. Meaning unknown.
- **`0xF599`:** 16-bit LE 960, second width (MS2109 `F939`, written by `0x6F2B` from `(x + 1) / 2`).
- **`0xF5A4`:** Bit 2 set with `F582` bit 6 for interlaced input (`rx_interlace_set`, `hdmi_input.c:960-965`). MS2109 A7 sets `F944` bit 2 when writing `F945`/`F948` under a `param == 1` test and clears otherwise (`0x35E3-0x360E`), then reads `F948` instead of `F927` when set (`0x16CA`). Bit 3 has a thunk in A7 (`0x6E4F`), never written by MS213x, reads `1` on MS2130/MS2131. MS2130 reads `0x0C` (bit 2 set) even with no input or at 720p60; MS2131S `0x18`; MS2130S `0`. Bit 4 unknown.
- **`0xF5A5`:** `F5A5`..`F5A7` is 21-bit LE `0x180000`, third window start (MS2109 A7 `F945`..`F947`, `0x66DE`). Overlaps window 2 (`0x100000`..`0x1FFFFF`), so the windows are alternatives rather than a partition.
- **`0xF5A8`:** `F5A8`..`F5AA` is 21-bit LE `0x1FFFFF`, end paired with `F5A5` (MS2109 A7 `F948`..`F94A`, `0x673E`, read instead of `F927` when `F944` bit 2 is set). On MS2131 `F5A4` bit 2 is set for interlaced input, so this pair serves that mode.
- **`0xF5C0`:** Bit 0 set by `rx_f5c0_bit0_set` and read back 60 units later as per-tap verdict (`rx_eq_train`, `source_scan`). MS2109 ROMs have the same pair on `F9A0`: `regSetBits 0x01` (A7 `0x6F6D`, D7 `0x7FD4`) and bit 0 read into carry (A7 `0x6F35`, D7 `0x8094`). Never cleared by firmware, yet reads `0` in every MS2130/MS2131 dump (including locked/streaming) and `1` on both S parts at idle. Meaning unknown.
- **`0xF5C2`:** Written `rx_phy_c2` (`0x20`) by `rx_eq_defaults` (sole writer). MS2109 ROMs write only `F9A2[3:0]`, clamped to 6 (A7 `0x6B91`, D7 `0x7C19`). Reads `0x30` on MS2130, MS2131, and both S parts, `0x20` on MS2109. (`F5C0`..`F5FF` equals MS2109 `F9A0`..`F9DF` at idle except `F5C1`, `F5C2`, `F5ED`.) Meaning unknown.
- **`0xF5C3`:** Bits `[3:0]` written `0` by `rx_eq_defaults`, matching power-on value (reads `0` on every part; MS2109 `F9A3` untouched reads `0`).
- **`0xF5CF`:** Bit 7 pulsed high for 1 unit after every tap change and at defaults (`rx_reset_pulse`). MS2109 ROMs pulse `F9AF` bit 7 with delay 10 (D7 `0x7B48`, A7 `0x6AA3`), D7 right after clearing bit 5 + wait 200 and before `F9C0` probe (`0x7539-0x7543`, matching `f5ed_f5cf_enable`). Bit 5 is cleared after `F5ED` bit 0 is set and set before `F5ED` bit 0 clears; `[3:0] = 2` at defaults (A7 writes `0x22` then `0x02` at `0xD0D6`). Reads `0x02` while `F5ED` bit 0 is set, `0x22` otherwise; MS2130 always `0x22`.
- **`0xF5D6`:** `rx_eq_defaults` writes `[3:0] = 3`, `[7:4] = 0`, restoring power-on value (reads `0x03` on every part and on untouched MS2109 `F9B6`).
- **`0xF5E0`:** `f5e0_probe` writes `0x80`, `0x81`, waits 10, writes `0`, succeeds when `[1:0] == 11` (disabled in `src_mask` in favor of tap sweep; `[6:4]` also cleared by `rx_eq_defaults`). MS2109 ROMs run the same sequence on `F9C0` (D7 `0x7540-0x755F`, A7 `0x6D56`, `0x6F64`, `0x6C29`). Reads `0` everywhere. Meaning unknown.
- **`0xF5E5`:** Written `0x51` by `hdmi_rx_setup`. MS2109 ROMs build `F9C5` as `(min(hi, 15) << 4) | min(lo, 15)` (A7 `0x6564`, D7 `0x783F-0x7853`); A7's sole caller passes 5 and 1 (`0x51`, `0x36D5-0x36D9`). Reads `0x51` on every part. Meaning unknown.
- **`0xF5EA`:** Bits `[2:1] = fmt` from `hdmi_rx_setup` (always `0` in this build). Reads `0xA0` on every part and on untouched MS2109 `F9CA` (bits 7 and 5 are power-on defaults).
- **`0xF5ED`:** Bit 0 set, then 200 units later `F5CF` bit 5 cleared (`f5ed_f5cf_enable`). MS2109 ROMs write `F9CD` bits 0 and 1 by bool (D7 `0x7A23`, A7 `0x6996`; D7 sets bit 0 and clears bit 1 at `0x582B`). Measured `0` with no input and before first 1080p60 capture (`c00`), `1` on `cable_nosignal`, during/after captures, and in every streaming dump; MS2130 reads `0` in its 3 dumps; MS2130S reads `1` with no input. Meaning unknown.
- **`0xF620`:** Bit 0 set by `f620_bit0_set` after scaler geometry, and written `1` by `housekeeping_pass` on frame watchdog (after reading it). MS2109 ROMs set `FD00` bit 0 identically (D7 `0x7E36`, A7 `0x6D64`, `0xCF59`) at base of `FD00` block (`-0x6E0` offset). Measured `1` idle and `0` while a stream is open (`F6A0` mirrors it), `0` on `cable_nosignal`. Meaning unknown.
- **`0xF65A`:** Bits `[6:1]` cleared by `scaler_picture_defaults`. MS2109 ROMs run the same pair `regModify(FD3F, 0x3F, 6)` + `regModify(FD3A, 0x7E, 0)` (D7 `0x7B8B`, A7 `0x6B12`). Reads `0` on MS2130/MS2131. On S parts `F65A`/`F65B` are an LE16 geometry pair written with `F65C`/`F65D`. Meaning unknown.
- **`0xF65F`:** Bits `[5:0] = 6` in `scaler_picture_defaults`. MS2109 `FD3F` gets the same `regModify(0x3F, 6)` and reads `6` on both chips. Meaning unknown.
- **`0xF6B4`:** Written `0x7A` whole by `scaler_picture_defaults`. At `-0x6E0` (not dump-confirmed past `FD8F`), MS2109 D7 writes only `FD94[1:0]` from `FDAD[2:1]` (`0x475D-0x4769`), so `[1:0]` is a field (value 2 here). Relocates to `FC84` on S parts. Reads `0x7A` on MS2130/MS2131.
- **`0xF6B5`:** Bit 1 cleared by `scaler_picture_defaults`, never set. MS2109 D7 drives `FD95` bit 2 from a flag (`0x472E`, mask `0x04`) and ignores bit 1. Reads `0` on MS2130/MS2131; relocates to `FC85` on S parts.
- **`0xF6EA`:** Bits `[4:0]` written by `video_status_set` with `hdmi_cfg[0]` (`0`, never changed after `main.c`), saved/restored across `video_restart`, read by `video_status_get` under `VIDEO_MUTE` bit 7. Reads `0` in every dump. MS2109 ROMs never access `FDCA`. Relocates to `FCBA` on S parts.

### 0xD090 Audio Serial Port, 0xE500, and 0xF200 Page

- **`0xD090`:** Audio serial port control. Both MS2131S (`b1:0xD6F0`/`0xD6F9`) and dead non-S code (`0x7863`) set bit 1 then clear bit 0 before writing rate/format. Reads `0x01` where never written; live MS2131S reads `0x02`. Bit meanings unknown.
- **`0xD097`:** First of `D097`..`D09A`, reset `10 32 54 76` in every dump of every part (including live MS2131S). Only dead non-S `0x7863` writes them as `(a + b) << 4` (here `0x10`). No MS2131S or MS2130(S) image writes them. Meaning unknown.
- **`0xD098`:** Same as `D097`. Reads `0x32` everywhere; dead `0x7863` would write `0x50`. No S build writes it.
- **`0xD099`:** Same as `D097`. Reads `0x54` everywhere; dead `0x7863` would write `0x90`. No S build writes it.
- **`0xD09A`:** Same as `D097`. Reads `0x76` everywhere; dead `0x7863` would write `0xD0`. No S build writes it.
- **`0xD09B`:** Written `0xFF` by MS2131S bring-up (`b1:0xD6C8`) and dead non-S `0x7863`. Reads `0x40` where never written, `0xFF` on live MS2131S (write holds). Meaning unknown.
- **`0xD09C`:** Only dead non-S `d0_block_init` (`0xDD1C`, site `0xDD44`) sets bit 3. No MS2131S or MS2130(S) image touches it. Reads `0x00` everywhere. Meaning unknown.
- **`0xD0A7`:** MS2131S bring-up (`b1:0xD6D8`) and dead non-S `0x7863` write `0xB` into `[7:4]`, preserving `[3:0]`. Reads `0x22` where never written, `0xB2` on live MS2131S. Meaning unknown.
- **`0xD0A8`:** Written `0x30` by MS2131S bring-up (`b1:0xD6CE`) and dead non-S `0x7863`. Reads `0x30` in every dump (no observable delta). Meaning unknown.
- **`0xD0A9`:** Written `0x20` by MS2131S bring-up (`b1:0xD6D4`) and dead non-S `0x7863`. Reads `0x10` where never written, `0x20` on live MS2131S. Meaning unknown.
- **`0xD0AA`:** Written `0x01` by MS2131S bring-up (`b1:0xD6C3`) and dead non-S `0x7863`. Reads `0x05` where never written, `0x01` on live MS2131S. Meaning unknown.
- **`0xD0AB`:** Written `0x03` by MS2131S bring-up (`b1:0xD6BA`) and dead non-S `0x7863`. Reads `0x80` where never written, `0x03` on live MS2131S. Meaning unknown.
- **`0xD0AC`:** Written `0x00` by MS2131S bring-up (`b1:0xD6C0`) and dead non-S `0x7863`. Reads `0x00` in every dump (no observable delta). Meaning unknown.
- **`0xE500`:** Addressed by no firmware image. Appears only in linker-removed `pkt_regs_load` with chosen addresses (`hdmi_rx_phy.c:689-699`); undefined in MS7200 SDK (`+0x500`, between `CEAVID` ending `+0x418` and `HDMI20` starting `+0x800`). Reads `0` everywhere. (Note: code address `0xE500` is `pdec_get_4Kx2K_vic`.)
- **`0xE504`:** Same as `E500`: chosen address in linker-removed `pkt_regs_load`, absent from all images, undefined in SDK (`+0x504`), reads `0` everywhere.
- **`0xF209`:** Written `0x02` by `usb_f2_init` before `usb_core_init` (identical across MS2130/MS2130S/MS2131/MS2131S). Reads `0x02` in every dump. Meaning unknown.
- **`0xF20E`:** Written `0x08` only by newer LIB builds (`MS2131 LIB 2.0.27`, `MS2130 LIB 2.0.26`, `OCap`, `ezcap267P`) after USB hook and before pulsing `F00B` bit 0. Builds without the write (including both live parts) read `0x18`, so writing `0x08` clears bit 4. Meaning unknown.
- **`0xF215`:** Written `0x01` by `usb_start` after `usb_core_init` (sole site in every image). Reads `0x01` in every dump. Meaning unknown.
- **`0xF21B`:** `usb_start` (`hw2131 0xE230`) writes `0x3F` while `dev_config.usb_idle_timeout` is nonzero (100); `housekeeping_pass` (`hw2131 0xA099`) writes `0x3C` once that many timer 0 ticks elapse. Counter resets only in `usb_state_reset` on USB (re)start, never on bus traffic, so `[1:0]` are set for the first 100 ticks after USB start (start-up window, not idle timeout). Reads `0x3C` in every dump; identical code in all MS2130/MS2131(S) images. Meaning unknown.
- **`0xF21E`:** Written `0x58` solely by `usb_reenumerate` (`hw2131 0xE688`) in every image; no init path writes it. Reads `0x58` in every dump (whether `0x58` is also reset value is unknown). Meaning unknown.
- **`0xF221`:** Written `0x03` (`INC A` from 2) right after `F209` in `usb_f2_init` in every image. Reads `0x03` in every dump. Meaning unknown.

### 0xFC00 Audio Clock Divider / AUPLL and 0xFD00 Serial Master

- **`0xFC00`:** In MS2131, LIB, and S images written solely by `audio_clk_div_config` (`0x73DB`): `[2:0]` set to 7 before programming and cleared after; `[7:4]` = `6`, `3`, `1` for packet sizes `0x100`, `0x80`, `0x40`. Packet size `0x200` (`n = 0x80`, `x2 = 0`) hits switch default (`0x748A`), leaving `[7:4]` with stale XDATA `0x1AF8` (shared overlay). `n = (200000 / rate) & 0xFF` (wraps for rates 400..781). Reads `0x37` idle on all four families (`[2:0] = 7` is reset state); reads `0x10` with signal (`x2 = 1`, `n < 0x40`, i.e., `rate > 3125` or `4800,1` fallback). MS2130 only: `0xCDEA` sets `[2:0] = 7` again (`0xCE4D`) after its `hpd_set(0)` analogue; MS2130 720p60b reads `0x17` with `FC16 = 7`. Field meanings unknown. (Note: `PB_PAGE(0xFC00)` in `sfr_reg_window.c` is window B space, not this register.)
- **`0xFC01`:** Reset `0x44`, `0x06` once programmed. Bit 6 is `1` at reset (`0x73DB` clears it; S copy does not; nothing sets it). Bit 1 is `0` at reset (`0x73DB` clears it, programs `FC08`..`FC0F`, then sets it; reads `1` in all configured dumps). Bit 4 is only cleared (by `hdmi_rx_audio_config` no-ACR fallback `0x77C8` and twins; never set, always reads `0`, so the "tracks ACR validity" claim is unsupported). Bit 2 is `1` and untouched. Meanings unknown.
- **`0xFC03`:** Written `0x20` by `0x73DB` (sole writer in all images). Reset `0x24` on all four families (clears bit 2, keeps bit 5). Meaning unknown.
- **`0xFC05`:** `0x73DB` writes `6`, `5`, or `4` as `n = (200000 / rate) & 0xFF` is `>= 0x80`, `>= 0x40`, or `< 0x40` (`n` then clamped to `0x80`, `0x40`, `0x20`; rates 400..781 wrap in 8-bit quotient). Reset `0x02` idle across all four families; reads `4` in every signal dump (`4800,1` fallback or `n < 0x40`). Meaning unknown.
- **`0xFC08`:** `0x73DB` writes low byte of `pkt_size = n * 2 * (x2 ? 1 : 2)`: `0x40`, `0x80`, `0x00` (`0x100`), or `0x00` (`0x200`). Reset `0x27`; reads `0x40` with signal. Meaning unknown.
- **`0xFC0F`:** `0x73DB` writes `0` (sole writer in all images). Reset `0x03` idle across all four families, `0x00` once programmed. Meaning unknown.
- **`0xFC10`:** `0x73DB` writes `1` last (after `FC01` bit 1 is set); no site writes `0`. Reset `0`. Reads `1` in six configured MS2131 dumps, live dump, and MS2130 720p60b, but reads `0` in `ms2131_720p_RAM.bin` where `FC00 = 0x10` and `FC01 = 0x06` show programming completed (possible self-clearing strobe, unproven).
- **`0xFC16`:** Read-only. `input_state_task` tests `== 7` in non-S images (MS2131 `0x1EFC`, MS2130 `0x2E7A`); LIB (`0x2118`) and S images (e.g. `MS2131S_XSKJ001` file `0x135AA`) test `[1:0] == 3`. After `0x32` failing polls (counter reset only by pulse), firmware pulses `F063` bit 4 (clear then set). Reads `0x00` idle across all four families and `0x07` with signal. `0x73DB` also sets `F063` bit 4 (with bit 2) after clearing `FC00[2:0]`, suggesting `FC16` is `FC00`..`FC10` status and `F063` bit 4 its restart; unproven. Bit meanings unknown.
- **`0xFC3B`:** Bit 0 cleared by `stream_start`, written `!hold` by `hdmi_rx_audio_fifo_reset` (same two sites in every image), matching where MS7200 SDK toggles `REG_AUPLL_CFG_CTRL` bit 0 (`aupll_ato_cfg_en`). However, the `0xFC17` base puts `CFG_CTRL` at `FC20` and `M_VAL` at `FC3B`, so no SDK name applies. Reads `0x02` idle on all four families, `0x03` with signal on MS2131, `0x02` in MS2130 720p60b (bit 1 is `1` and untouched).
- **`0xFD05`:** Sole writer `fd02_fields_apply` (`0xDF5A`): `[3:0] = 0xF` at boot (also LIB `0xE204` and MS2131S). No MS2130 or MS2130S image touches it, yet MS2130 idle dump reads `0x4F` (reset value); MS2131 reads `0x4F` in every state. Meaning unknown.
- **`0xFD06`:** Written `0x55` once near end of `serial_master_timing_apply` beside `FDE0 = 0x55` and `FD1F = 0x0F`. Present in all MS2131-family images, absent from all MS2130 and MS2130S images. No read found. Reads `0x55` on MS2131, `0x00` on MS2130. Meaning unknown ("unlock" unproven).
- **`0xFD1F`:** Written `0x0F` once at boot by `serial_master_timing_apply`; no read found. `0x0F` equals the union of the two `FD20` ack masks (`0x03` for `SERM_STATUS FD1C`, `0x0C` for `DDC_STATUS FD17`), consistent with a status enable mask (unproven). Reads `0x0F` on MS2131, `0x00` on MS2130 (unwritten).
- **`0xFDE0`:** Written `0x55` once at boot between `FD06` and `FD1F`; no read found. Reads `0x55` on MS2131, `0x00` on MS2130. Because DDC (`FD80`..) and serial master (`FDE0`..) do not share a uniform offset (`TIMING_A`/`B` are `+0x60` apart at `FD8B`/`FDEB` and `FD8D`/`FDED`, while `CTRL` is `+0x62` at `FD87`/`FDE9`), no offset argument makes `FDE0` the twin of `DDC_SLAVE` (`FD80`). Meaning unknown.
