# Non-S vs S-Series Hardware and Firmware Differences

Architectural delta between the flat non-S generation (MS2130, MS2131) and the
banked S-series generation (MS2130S, MS2131S), plus build-level splits across
the five matched firmware targets (`ms2131`, `lib2027`, `b31s`, `b30s`, `z6`).

Evidence tags follow [README.md](README.md): `MEASURED`, `PROVEN`, `INFERRED`,
`UNVERIFIED`, `CONTRADICTED`.

Three axes must be kept separate (`PROVEN`):

- **Die**: which MMIO blocks decode on silicon and which package pins are bonded out.
- **Program**: which registers a given firmware build accesses and which USB descriptors
  it serves (`idProduct` lives only in compiled descriptor code, not in the container header).
- **Board**: external components (codec, ADC, RGB LEDs, buttons, straps) wired to GPIOs.

---

## 1. Five-Variant Architecture Matrix

All five canonical builds match byte-exact against their target flash images
(`PROVEN`, `tools/lib/target.py:L1-L120`).

| Property | `ms2131` | `lib2027` | `b31s` | `b30s` | `z6` |
|---|---|---|---|---|---|
| Source tree / define | `src/ms2131/` | `src/ms2131/` (`MS2131_LIB2027`) | `src/ms2131s/` | `src/ms2130s/` | `src/ms2131s/` (`MS2131S_ZNXC006`) |
| Reference build date | 2023-12-16 | 2025-12-05 | 2025-07-15 | 2025-08-26 | 2026-05-21 |
| USB VID:PID (default) | `345f:2131` | `345f:2131` | `345f:2133` | `345f:2132` | `345f:2133` |
| `CHIP_ID` (`0xFF00..0xFF02`) | `A7 13 0A` (`MEASURED`) | `A7`/`B7 13 0A` (`PROVEN`) | `C7 13 0A` (`MEASURED`) | `C7 13 0A` (`MEASURED`) | `C7 13 0A` (`PROVEN`) |
| 8051 CODE model | Flat V2 (63,287 B) | Flat V2 (63,958 B) | Banked V3a (98,356 B) | Banked V3a (98,356 B) | Banked V3b (116,736 B) |
| Linker / call encoding | LX51 OMF2, 0 ACALL | LX51 OMF2, 0 ACALL | LX51 OBJECTADVANCED, ~36% ACALL | LX51 OBJECTADVANCED, ~36% ACALL | LX51 OBJECTADVANCED, ~36% ACALL |
| `?B_CURRENTBANK` / `SP` | none / `0x4B` | none / `0x4B` | `0x1F` / `0x4B` | `0x1A` / `0x4B` | `0x1F` / `0x58` |
| CPU clock / `E2E0` | 24 MHz (`0xFF13=0`) / `0x0018001A` | 24 MHz (`0xFF13=0`) / `0x0018001A` | 48 MHz (`SFR 0xFC=1`) / `0x00300034` | 24 MHz (`SFR 0xFC=0`) / `0x0018001A` | 48 MHz (`SFR 0xFC=1`) / `0x00300034` |
| PLL architecture | Int slots 0,1,2,8 + frac slot 4 + `0xF006` div | Same as `ms2131` | 6 frac PLLs `0xD100 + 0x40*n` (`n=0..5`) | Same as `b31s` (`n=0` unused) | Same as `b31s` |
| HDMI TX loop-out (`0xFBxx`/`0xFDxx`) | Yes (HW DDC `0xFD8x`) | Yes (bit-bang DDC `P0.0/P0.1`) | Yes (HW DDC `0xFD8x`) | No (omitted) | Yes (HW DDC `0xFD8x`) |
| UVC formats | MJPEG, YUY2 | MJPEG, YUY2 | MJPEG, YUY2, NV12, RGB24 | MJPEG, YUY2, NV12, RGB24 | MJPEG, YUY2, NV12, RGB24 |
| `mode_table` entries | 14 (XDATA `0x194A`) | 14 (XDATA `0x1A76`) | 15 (CODE) | 16 (CODE, +2560x1080) | 15 (CODE) |
| MJPEG Q-table order | Zigzag `{64, 0x01, 63}` | Zigzag `{64, 0x01, 63}` | Zigzag `{64, 0x01, 63}` | Raster 64 + 64 (no `0x01`) | Zigzag `{64, 0x01, 63}` |
| UAC IN alts (EP `0x82`) | 1 alt (48k/16b/2ch, sync `0x0D`) | 1 alt (48k/16b/2ch, async `0x05`) | 3 alts (96k24b2c, 48k16b2c, 48k16b6c, async `0x05`) | 3 alts (same as `b31s`, async `0x05`) | 1 alt (48k/16b/2ch, async `0x05`) |
| UAC OUT (EP `0x02`) | None | None | Linked (`if_as_out=0xFF`; `audio_out_apply`) | Omitted | Linked (`if_as_out=0xFF`; `audio_out_apply`) |
| Audio mixer / ASRC | `0xF0A0..0xF0A6` | `0xF0A0..0xF0A6` | `0xD280..0xD2A7` | `0xD28E[1:0]=2`, `0xD2A2/A4/A6` | `0xD280..0xD2A7` |
| External codec I2C | `0x20` (24 pairs, `P2.3/P2.4`) | Omitted | CJC8988 `0x34` (29 pairs, ramp `0xE8`) | Omitted | CJC8988 `0x34` (29 pairs, ramp `0xE0`) |
| RGB LED + `0x19000` log | No | No | Yes (`P2.0`, 3 LEDs) | No (`P2.0` single stream LED) | Yes (`P2.0`, 3 LEDs) |
| OSD logo + `0xF120` DMA | No | No | No | No | Yes (`0x1A000` 10 KiB tail) |
| Flash serial (`0xFC40` V2 / `0x18040` S) | Yes | Yes | Never read (`with_serial=0`) | Never read (`with_serial=0`) | Never read (`with_serial=0`) |
| `REENUM_FLAG` XDATA | `0x7F02` | `0x7F02` | `0x3F02` | `0x3F02` | `0x3F02` |
| `cmd_buf[8]` XDATA | `0x12B4` | `0x12B5` | `0x12C2` | `0x12C2` | `0x12C2` |

Other vendor S builds observed in static analysis (`PROVEN`,
`docs/notes/s-series-map.md`, `docs/notes/audio-routing.md`):

- `MS2131S_XSKJ001`: 24 MHz CPU, MJPEG-only UVC, 1 UAC IN alt (48 kHz/16-bit/2ch),
  no `P0.6` mic detect poll (drives `P0.6` as output, static route 11), 97 interbank thunks.
- `MS2130S_ZNXC008`: 48 MHz CPU, V3b with `0x1A000` OSD logo and `0xF120..0xF12A` fill DMA,
  79 interbank thunks, no HDMI TX loop-out.
- `Guermok_MS2131S_ZNXC004` (`== ZNXC005`): 48 MHz CPU, V3b with 2 OSD logo slots
  (137,216 B total), `idProduct = 0x2133` even where packaged as `ZNXC005`.

---

## 2. Master Block Relocation Table (Non-S to S-Series)

Derived by content/mask matching and operand-pair matching across matched
functions (`PROVEN`, `docs/notes/s-series-map.md`).

| Non-S Range | S Range | Offset | Block / Function | Status | Evidence |
|---|---|---|---|---|---|
| `0xD100..0xD156` | `0xD100..0xD25E` | redesigned | PLLs: non-S integer slots 0,1,2,8 + frac slot 4 (`0xD140`) replaced by 6 uniform frac PLLs at `0xD100 + 0x40*n` (`n=0..5`); `MEASURED` P10: `+0x16` bit 2 tracks high-VCO (2361.6/2400 MHz -> `0x07`, 1280..1612.8 MHz -> `0x03`, off `0x02`, absent `PLL4` `0x00`) | `MEASURED` | `src/ms2131s/pixel_clock_pll.c:L28-L45`, `docs/notes/s-series-map.md` |
| `0xF0A0..0xF0A5` | `0xD284..0xD289` | `-0x1E1C` | `AUD_MIX1..AUD_MIX3` 2-byte mode/select pairs; S adds `0xD280..0xD282`, `0xD28D..0xD2A7` ASRC/mux block (`0xF0A6` dropped) | `MEASURED` | `src/ms2131s/hdmi_input.c:L655-L665`, `docs/notes/audio-routing.md` |
| `0xF030..0xF03B` | `0xF130..0xF136` | redesigned | Input format staging: `0xF039[1:0] -> 0xF130[1:0]` colour code (`0x10` RGB, `0x11` idle, `0x13` YCbCr 4:2:0), `0xF030[5] -> 0xF131[5]` 4:2:0 flag, `0xF136[3:2]=0x08` on `BGR3`; `0xF03C..0xF03D` (`CSC_CTRL`, `PIXEL_REP_CTRL`) stay (`MEASURED` P2) | `MEASURED` | `src/ms2131s/hdmi_input.c:L2560-L2587`, `src/ms2131s/hdmi_input.c:L3785-L3797` |
| `0xF100..0xF16F` | `0xF700..0xF76F` | `+0x600` | USB endpoint and UVC ISO streamer (`EP5_XFER_SIZE`, `ISO_CTL..ISO_PACKETS`); S adds `0xF73C[1]`, `0xF73D`; `MEASURED` P11: verified on all 4 chips (`0xF720` = 800x600 on V2 vs `0x80` ISO on V3) | `MEASURED` | `docs/notes/s-series-map.md` |
| (none) | `0xF120..0xF12A` | collision | 32-bit SDRAM solid-fill DMA engine (`z6`, `ZNXC008`, `ZNXC004` only); `MEASURED` P11: all `0x00` on idle V3 while V2 `0xF120..0xF12F` holds live `ISO_*` streamer | `MEASURED` | `src/ms2131s/osd_fill_b1.c:L20-L78` |
| (none) | `0xF141..0xF151` | new | Direct-MJPEG frame tick timer block (150 MHz PLL1-referenced) | `PROVEN` | `src/ms2131s/hdmi_input.c:L2657-L2702`, `docs/notes/s-series-map.md` |
| `0xF601..0xF663` | `0xF604..0xF664` | redesigned | Scaler + OTG timing: S uses 2-stage scaler (`0xF604..0xF618`, `0xF622..0xF637`) and relocated OTG (`0xF638..0xF65D`); `0xF6A0..0xF6A6` mirror stays | `MEASURED` | `docs/notes/s-series-map.md` |
| `0xF6B0..0xF6EA` | `0xFC80..0xFCBA` | `+0x5D0` | VEHC picture controls (`SHARPNESS`, `LUMA_PROC`, `CHROMA_PROC`, `BRIGHTNESS..HUE`, `VIDEO_MUTE`, `0xFCBA` status); non-S reads `0xFF` at `0xFC80..0xFCBB` | `MEASURED` | `src/ms2131s/hdmi_input.c:L1914-L1974`, `src/ms2131s/hdmi_input.c:L3730-L3739` |
| `0xF800..0xF827` | `0xFE00..0xFE67` | `+0x600` | MJPEG encoder (`MJPEG_HEAD..MJPEG_QTAB_DATA`) plus 7 extra 8-byte slice descriptor banks `0xFE30..0xFE67` and `0xFE20[7:6]`; non-S reads `0xFF` at `0xFE00..0xFEFF` | `MEASURED` | `src/ms2131s/mjpeg_encoder.c:L84-L252` |
| `0xD040..0xD063` | `0xF860..0xF89F` | `+0x2820` | SDRAM window block instance 2 (`0xF580 + 0x2E0`, direct MJPEG ring); untouched by non-S firmware | `MEASURED` | `src/ms2131s/hdmi_input.c:L2677-L2723`, `docs/notes/s-series-map.md` |
| (none) | `0xFE80..0xFEBF` | new | SDRAM window block instance 3 (`0xF580 + 0x900`, NV12 UV plane at `0x0A0000`/`0x1A0000`) | `PROVEN` | `src/ms2131s/hdmi_input.c:L2603-L2605`, `docs/notes/s-series-map.md` |
| `0xFF13` bit 0 | `SFR 0xFC` bit 0 | space change | CPU clock source select (`MEASURED` P8/P12: V2 `0xFF10..0xFF13 = 02 01 00 00` vs V3 undecoded `FF FF FF FF`; V3 `SFR 0xFC = 0x00` 24 MHz on MS2130S vs `0x01` 48 MHz on MS2131S) | `MEASURED` | `src/ms2131s/pixel_clock_pll.c:L94-L98`, `docs/notes/s-series-map.md` |

**Blocks kept at identical XDATA addresses across both families** (`MEASURED`/`PROVEN`,
`docs/notes/s-series-map.md`):
- DWC3 Window A `0xC100..0xC8FF` (indirect via `SFR 0xD1..0xD6`)
- Audio serial port `0xD090..0xD0AC` (dead code in `ms2131`, live in `b31s`/`z6`, absent in `b30s`)
- HDMI RX `0xE000..0xE4FF`, `0xE800..0xE828`, `0xEF80..0xEFF0`
- System/timers/window `0xF000..0xF00F`, `0xF015..0xF024`, `0xF03C..0xF03E`, `0xF04C`,
  `0xF050..0xF058`, `0xF060..0xF065`, `0xF082..0xF086`, `0xF0B0..0xF0B8`
- USB misc `0xF200..0xF223`
- HDMI RX front end & EQ `0xF500..0xF51F`, `0xF580..0xF5BF`, `0xF5C0..0xF5FF`
- Upstream EDID RAM `0xF900..0xFAFF`
- HDMI TX shell `0xFB00..0xFB7F` (`ms2131`/`lib2027`/`b31s`/`z6`)
- Audio clock divider & AUPLL `0xFC00..0xFC3B`
- HDMI TX misc, HW DDC master, TX serial master `0xFD00..0xFDEE`
- Chip identity `0xFF00..0xFF02` (`A7`/`B7 13 0A` non-S vs `C7 13 0A` S)

**Removed / unused on S** (`PROVEN`, `docs/notes/s-series-map.md`):
- `0xF026..0xF028` (`SLOT_PWR1`/`PWR2`/`HOLD`: on S, `0xF025..0xF027` are written
  with the audio rate triplet mirroring `0xF084..0xF086`, see [audio-asrc-mixer.md](audio-asrc-mixer.md))
- `0xF010..0xF013`, `0xF04D`, `0xF098`, `0xF0A6`, `0xF841..0xF847` (`AUD_RATE*`), `0xFF13`

**DWC3 Window B DMA RAM relocations** (separate 16-bit DMA space, not 8051 XDATA; `PROVEN`,
`docs/notes/s-series-map.md`):
- Video ping-pong second half: `0x7800` (non-S) -> `0x7400` (S).
- Audio IN ping-pong: `0xF000`/`0xF200` (512 B stride, non-S) -> `0xE800`/`0xEC00` (1024 B stride, S).
- Audio OUT ping-pong: `0xF400`/`0xF600` (512 B stride, non-S) -> `0xF000`/`0xF400` (1024 B stride, S).
- Unchanged: TRB pools `0xF800 + 0x30*k`, event ring `0xFA00` (256 B), EP0 OUT/IN `0xFB00`/`0xFD00`,
  HID OUT/IN `0x0000`/`0x4000`.

---

## 3. Historical MS2109 to MS2131 Offsets

Reference for comparing against MS2107/MS2109 prior art (`MEASURED` from A7/D7
mask ROMs and idle dumps, `docs/notes/register-naming.md`):

| MS2109 Addr | MS2131 (Non-S) Addr | Offset | Block / Notes | Status |
|---|---|---|---|---|
| `0xF002..0xF006` | `0xF051..0xF055` | `+0x04F` | Timer 0 (`EN`, `RELOAD`, `PEND_CLR`) and `INT1_PEND_CLR`; MS2109 readings of `0xF003..0xF006` do not apply to MS213x | `PROVEN` |
| `0xF500..0xF527` | `0xF800..0xF827` | `+0x300` | MJPEG encoder (moves another `+0x600` to `0xFE00..0xFE27` on S) | `PROVEN` |
| `0xF920..0xF94F` | `0xF580..0xF5AF` | `-0x3A0` | SDRAM window block 0 (21-bit LE bounds, 16-bit widths, control masks) | `MEASURED` |
| `0xF9A0..0xF9DF` | `0xF5C0..0xF5FF` | `-0x3E0` | HDMI RX EQ / probe (`0xF5C0`, `0xF5C1`, `0xF5CF`, `0xF5E0`, `0xF5ED`) | `MEASURED` |
| `0xFA00..0xFA1F` | `0xF500..0xF51F` | `-0x500` | HDMI RX front-end setup (`0xF507..0xF514`) | `MEASURED` |
| `0xFD00..0xFD43` | `0xF620..0xF663` | `-0x6E0` | Output timing generator and scaler ratios | `PROVEN` |
| `0xFD90..0xFDC9` | `0xF6B0..0xF6E9` | `-0x6E0` | VEHC picture controls (code shape only; moves `+0x5D0` to `0xFC80..0xFCB9` on S) | `INFERRED` |

---

## 4. S-Series XDATA Census and MS2131S vs MS2130S Split

A full instruction-following register census across five S images (`z6`, `XSKJ001`, `b31s`,
`ZNXC008`, `b30s`) with LX51 outlined common blocks resolved explains 7,197 of 7,205 emulated
accesses (`PROVEN`, `docs/notes/s-series-map.md`):

- **Total concrete XDATA MMIO addresses touched**: 839
- **Shared by MS2131S and MS2130S**: 763
- **MS2131S-only**: 76 -- HDMI TX shell (`0xFB02..0xFB70` + bank offset), TX misc / DDC /
  serial master (`0xFD00..0xFDEE`), audio serial port (`0xD090..0xD0AC`), audio mixers/pads
  (`0xD280..0xD28D`, `0xD292`, `0xD2A1`), `0xF018`, `0xF01A`, `0xF03C`, `0xF03D` (plus `0xF635`
  and `0xF0A0` in `XSKJ001` only).
- **MS2130S-only**: 0 (every register touched by `b30s`/`ZNXC008` is a subset of MS2131S).

### 4.1 Die vs Program Distinction (MS2130/MS2131 and MS2130S/MS2131S)

- **Non-S dies (MS2130 vs MS2131)**: 12,227 of 12,288 bytes (99.504%) of idle XDATA
  `0xD000..0xFFFF` are byte-identical across live `345f:2130` and `345f:2131` units running
  different firmware builds (`MEASURED`). `0xFD00..0xFDFF` decodes on the MS2130 die
  (22 non-trivial bytes), but MS2130 firmware never writes `0xFD06=0x55`, `0xFD1F=0x0F`,
  `0xFDE0=0x55` (`MEASURED`). Live V2 idle `0xF0xx` diffs (`MEASURED`):
  `0xF005` (`0x40` MS2130 vs `0x58` MS2131), `0xF00D` (`0x04` vs `0x0C`), `0xF015` `UNIT_OFF`
  (`0x17` bit 4 TX off vs `0x07` TX on; compare S `0x14` MS2130S vs `0x04` MS2131S), `0xF016`
  (`0x04` vs `0x44`), and `0xF065` (`0x08` vs `0x18`).
- **Package & pinout delta (MS2131 -> MS2131S, LQFP-100)**: Four pins change function (`PROVEN`):
  - Pin 56: `DVSS_6` -> `GPIO14/PWM2` (mic jack detect `P0.6` on reference board; drop-in ground hazard)
  - Pin 76: `GPIO0` -> `GPIO0/I2SIN_SD2/PWM0`
  - Pin 77: `GPIO1` -> `GPIO1/I2SOUT_SD2/PWM1`
  - Pin 99: `DVSS_9` -> `GPIO13` (HDCP strap `P0.5`; drop-in ground hazard)
- **MS2130S package**: QFN-64 (9x9 mm, no HDMI TX, no I2S, no S/PDIF, no audio mixer;
  distributor specs only; `UNVERIFIED`: pinout compatibility with MS2130 QFN-64).
- **Chip ID triple (`0xFF00..0xFF02`) and identity ranges (`MEASURED`)**:
  - `0xFF00..0xFF02` reads `A7 13 0A` (or `B7 13 0A`) on non-S vs `C7 13 0A` on S
    (`docs/notes/s-series-map.md`). Identifies generation only, not 30 vs 31.
  - `MEASURED` (P8): `0xDF00..0xDF0F` reads bus-float `0xFF` across all 4 chips (MS2130, MS2131,
    MS2130S, MS2131S), carrying no silicon revision or part ID.
  - `MEASURED` (P8): `0xFF10..0xFF13` reads `02 01 00 00` on V2 (MS2130/MS2131) vs undecoded
    `FF FF FF FF` on V3 (MS2130S/MS2131S); `0xFFFE..0xFFFF` likewise decodes on V2 (`00 00`,
    `0xFFFE` state-dependent) vs undecoded `FF FF` on V3 (see
    [registers.md](registers.md#4-safe-read-only-hid-probe-results)).

### 4.2 Matched S-Series Sub-Matrix (`b31s` vs `b30s` vs `z6`)

| Feature | `b31s` (`src/ms2131s/`) | `b30s` (`src/ms2130s/`) | `z6` (`-DMS2131S_ZNXC006`) |
|---|---|---|---|
| `fwdate_mark` (`X:1FC0`) | 1 (`src/ms2131s/main.c:L605`) | 1 (`src/ms2130s/main.c:L454`) | 11 (`src/ms2131s/main.c:L603`) |
| CPU clock (`board_init`) | 48 MHz (`SFR 0xFC = 0x01`, `src/ms2131s/main.c:L574`) | 24 MHz (`SFR 0xFC = 0x00`, `src/ms2130s/main.c:L439`) | 48 MHz (`SFR 0xFC = 0x01`, `src/ms2131s/main.c:L574`) |
| Boot `SPIM_CFG` (`SFR 0xC7`) | `0xD0` (`mode_log_valid` runs `spi_flash_master_init`) | **`0x10` (uninitialized; `0xF4` wedges MCU)** | `0xD0` (`mode_log_valid` / `spi_flash_cfg_init`) |
| Common overflow `D:` | Yes (`b31s` duplicated window) | None (fits below `0x8000`) | Yes (`D:DFF3..E971`, 2,431 B) |
| Interbank thunk slots | 102 (3 null slots) | 75 (0 null slots) | 104 (3 null slots) |
| `vs_dirty` wait in `stream_state_sync` | Unbounded `while (stream_live == 0);` (`MEASURED` live boot-wedge at `PC=C:390E`, `src/ms2131s/usb_app.c:L304-L305`) | Bounded 20 x `spin2(100)` (`src/ms2130s/usb_app.c:L94-L96`) | Bounded 20 x `spin2(100)` (`src/ms2131s/usb_app.c:L299-L301`) |
| MJPEG Q-tables (`lut128`) | Zigzag `{64, 0x01, 63}`, Q75/55/35/25 (`src/ms2131s/lut_pad_spi_init_b1.c:L10-L27`) | Raster 64 + 64 (no `0x01`), row 0 custom+Q80, Q80/65/50 (`src/ms2130s/lut_pad_spi_init_b1.c:L11-L55`) | Same as `b31s` |
| `audio_path_apply` route | `{6, 0, 0, 0, 0}` (I2SIN2+HDMI, MUX5 reset=MIX3) | `NULL` -> `0xD28E[1:0] = 2` (HDMI direct) | `{6, 1, 0, 0, 0}` (I2SIN2+HDMI, MUX5=0 HDMI) |
| `codec_volume_ramp` target | `0xE8` (`src/ms2131s/main.c:L703`) | Omitted | `0xE0` (`src/ms2131s/main.c:L701`) |
| `AUD_CTRL[5:4]` boot init | `|= 0x10` (24-bit, `src/ms2131s/hdmi_input.c:L792`) | `|= 0x10` (`src/ms2130s/hdmi_input.c:L527`) | `&= 0xCF` (16-bit, `src/ms2131s/hdmi_input.c:L790`) |
| Audio mute state | Direct `AUD_CTRL[2]` (`src/ms2131s/new_b1ab12.c:L101`) | Direct `AUD_CTRL[2]` (`src/ms2130s/new_b1ab12.c:L76`) | Shadow `aud_mute_req` `X:1ED0` (`src/ms2131s/new_b1ab12.c:L51, L99-L122`) |
| `0xB9`/`0xBA` HID `sel != 0` | TX serial master supported | Omitted (no TX serial master) | TX serial master supported |
| Direct MJPEG 1080p60/720p60 | Uses scaler path | Uses direct `0xF860` path | Uses scaler path |

---

## 5. Same-Address Behavioral and Protocol Deltas

Registers that keep their address on S but change programming semantics (`PROVEN`,
`docs/notes/s-series-map.md`):

- `0xF003`/`0xF004` & `0xF00B`/`0xF00C`: stop masks change from `&= 0x03`, `&= 0xFE` (non-S)
  to `&= 0x07`, `&= 0x80` (S); restart ORs change from `|= 0x01` to `0xF004 |= 0x6F`, `0xF00C |= 0x7B`.
- `0xF005[6]`: set in `usb_desc_stage` on non-S, cleared in `usb_desc_stage` on S
  (`src/ms2131s/hdmi_input.c:L1030`).
- `0xF007` (`CAPTURE_CTL`): S sets `|= 0x83` or `|= 0x03` by `PATH_MODE` (`X:1F00`), sets `|= 0x10`
  on 4:2:0 input, and uses bits 6:5 with `0xF06C[2:1]` for halved stage-1/output widths.
- `0xF008[2]`: only cleared on non-S; conditionally set in `frame_rate_apply` for high-rate MJPEG
  on S and cleared at stop.
- `0xF00D[5]`: `_csc_config` sets `0xF00B[5]` on S; `mix3_route_apply` sets `0xF00D[5]` on S
  (`src/ms2131s/hdmi_input.c:L3772`).
- `0xF016[6]`: moved from end of `serial_master_timing_apply` (non-S) to end of `usb_desc_stage` (S).
- `0xF0B9..0xF0BB`: S ORs in `0x10`, `0x32`, `0x54` at start of `audio_clk_block_init`
  (`src/ms2131s/hdmi_input.c:L777-L779`); untouched on non-S.
- `0xE240[17]`: newly set in S `hdmi_rx_config`.
- `0xFC07[5]`: newly cleared in S `audio_clk_div_config` (`src/ms2131s/ms7200_drv_hdmi_rx.c:L1690`).
- `0xFE07`: written `0xE6` on S (`0xF807 = 0xE2` on non-S).
- SFR whitelist (`0xC5`/`0xC6`): expands from 23 R/W SFRs (non-S) to 26 R/W + `0xFD` R/O
  (27 readable on S, adding `0xFA`, `0xFC`, `0xFD`, `0xFE`; `MEASURED` P12: `0xFA=0x01`,
  `0xFC=0x00` on 24 MHz MS2130S vs `0x01` on 48 MHz MS2131S, `0xFD=0x02`, `0xFE=0x00`;
  also `SFR 0xA2` reads `0x00` on V2 vs `0x64` on V3; see
  [registers.md](registers.md#1-table-a-8051-special-function-registers-0x800xff)).
- **USB / HID deltas** (full details in [usb-dwc3.md](usb-dwc3.md) and
  [hid-vendor-protocol.md](hid-vendor-protocol.md)):
  - S-series skips `dwc3_ep0_out_start()` after any EP0 transfer with a data stage
    (`ep0_had_data_stage` at `X:1EAD` `b31s` / `X:1F85` `b30s` / `X:1ECE` `z6`;
    `PROVEN`: firmware, `targets/b31s/00-place.tsv:L107`, `targets/b30s/00-place.tsv:L116`,
    `targets/z6/00-place.tsv:L101`; `UNVERIFIED`: silicon mechanism).
  - S-series at HS (`dwc->speed == 3`) or SS (5) serves a 54-byte HID descriptor and routes
    `SET_REPORT` through `hid_feature_out`: Report ID 1 is the 8-byte command channel (9 B wire
    frame, reply shifted +1 B); any other Report ID, including `wValue=0x0300` (Report ID 0),
    falls through to `flash_write` with uninitialized `hid_spi_adr` and no guard
    (`PROVEN`, `src/ms2131s/vendor_cmd_channel.c:L771-L790`).
  - `MEASURED` (stock MS2130S `0xF4` SPI wedge): `b30s` never runs `spi_flash_master_init()`
    at boot (`SFR 0xC7 = 0x10`, `P3 = 0xFF`, `PIN_MUX = 0x00`), so any SPI opcode (`0xF4`, etc.)
    spins forever in `while (!SPIM_DONE);` until USB replug.
  - `MEASURED` (V2 `0xF800..0xF83F` Keil-CSE lag vs V3 `0xFE00..0xFE6F`): stock V2 `0xB5` drops
    the second `*ptr` read in `0xF800..0xF83F` (1-transfer lag; hosts must read twice per address),
    whereas V3 `0xFE00..0xFE6F` executes both reads with 0 lag. `MEASURED` (P5): when UVC streaming
    stops on V3 (`0xF004=0x00`, `0xF00B=0x07`, `0xF00C=0x00`, `0xF01D=0xB6`), `0xFE00..0xFE6F` is
    clock-gated and echoes the single last latched byte (`0x00`/`0x01`/`0xFF`) across the entire window.
  - `MEASURED` (stock `b31s` `while (stream_live == 0);` boot-wedge): observed on live MS2131S with
    HDMI 5 V cabled (`0xF024=0x01`) yet RX HPD low (`0xE000=0x00`, `0xF063=0x02`). Read-only IDATA
    inspection showed `tick_count` (`0x2D..0x2E`) advancing without `main()` reset, `alt_video=1`
    (`0x33`), `vs_dirty=1` (`0x36`), `stream_live=0` (`X:12B2`), and 8051 stack `0x4C..0x4F` pinned
    at `C:32F9` (`main`) -> `C:390E` (`stream_state_sync`, `src/ms2131s/usb_app.c:L304-L305`),
    starving `edid_task()` until initial V4L2 frames raised `stream_live=1` (`0xE000 -> 0x01`,
    `0xF063 -> 0x0A`). Both `z6` and `b30s` bound this wait to 20 x `spin2(100)`.
  - HID `0xF4` (`FLASH_SIZE`) writes `cmd_buf[0]=0xF4, [1..4]=size32 BE` on S vs
    `cmd_buf[1]=0xF4, [2..5]=size32 BE` on non-S (1-byte shift inside `cmd_buf`).
  - HID `0xA6` added as a bare `RET` (23-entry jump table vs 22 on non-S); `0xE7` adds `cmd_buf[7]`
    `hid_mem_sel` (0 = flash, nonzero = SDRAM).
  - Timer 1 `fps_lock_irq` (378 B htotal servo on non-S) is reduced to a 26 B stub on S.

---

## 6. Board-Level GPIOs, Straps, Keys, and LEDs

On all MS213x parts, `P0` (`SFR 0x80`) / `P1` (`SFR 0x90`, direction 1=in) / `P1_CFG` (`SFR 0xA1`;
`INFERRED`: pull-up) form port pair A, and `P2` (`SFR 0xA0`) / `P3` (`SFR 0xB0`, direction 1=in) /
`P3_CFG` (`SFR 0xB1`; `INFERRED`: pull-up) form port pair B (`PROVEN`,
`src/ms2131/gpio_init.c:L10-L12`, `src/ms2131s/main.c:L33-L42`, `src/ms2131s/main.c:L572-L584`).

| Pin | Dir SFR | `ms2131` | `lib2027` | `b31s` / `z6` | `b30s` | Status & Citation |
|---|---|---|---|---|---|---|
| `P0.0` | `P1.0` | Unused | Bit-bang DDC SDA | Unused | Unused | `PROVEN` `src/ms2131/i2c_bitbang.c:L510-L530` |
| `P0.1` | `P1.1` | Unused | Bit-bang DDC SCL | Unused | Unused | `PROVEN` `src/ms2131/i2c_bitbang.c:L510-L530` |
| `P0.5` | `P1.5` | Unused | Unused | `hdcp_strap` (active-low loads built-in HDCP keys; `P1.5=1`, `P1_CFG[5]=1`) | Unused | `PROVEN` `src/ms2131s/uvc_uac_requests.c:L66-L78`, `src/ms2131s/main.c:L576-L577` |
| `P0.6` | `P1.6` | Unused | Unused | `plug_det` mic jack detect (low x20 -> route 11; high -> route 6; `P1.6=1`, `P1_CFG[6]=1`) | Unused | `PROVEN` `src/ms2131s/usb_app.c:L34`, `src/ms2131s/usb_app.c:L190-L209`, `src/ms2131s/main.c:L578-L579` |
| `P2.0` | `P3.0` | `gpio0_out` (active-low while streaming) | `gpio0_plug` input (edge triggers USB re-enum) | `led_data` WS2812-style 3-LED chain (`ram_1c82.c`, `EA=0` bit-bang) | `strm_led` (active-low while streaming) | `PROVEN` `src/ms2131/usb_app.c:L39`, `src/ms2131/usb_app.c:L45`, `src/ms2131/usb_app.c:L264-L273`, `src/ms2131s/ram_1c82.c:L71-L187`, `src/ms2130s/usb_app.c:L12-L13`, `src/ms2130s/usb_app.c:L82-L113` |
| `P2.1` | `P3.1` | `strap_p2_1` (active-low HDCP keys; `P3_CFG[1]=1`) | `strap_p2_1` (active-low HDCP keys) | `mode_key` pushbutton (rising edge toggles `v_1c8A[2]` + flash log `0x19000`; `P3.1=1`, `P3_CFG[1]=1`) | `hdcp_strap` (active-low HDCP keys; `P3.1=1`, `P3_CFG[1]=1`) | `PROVEN` `src/ms2131/hdcp_strap.c:L27-L53`, `src/ms2131s/usb_app.c:L29`, `src/ms2131s/usb_app.c:L346-L358`, `src/ms2130s/uvc_uac_requests.c:L64-L74`, `src/ms2130s/main.c:L441-L442` |
| `P2.2` | `P3.2` | SPI NOR CS# (active-low) | SPI NOR CS# | SPI NOR CS# | SPI NOR CS# | `PROVEN` `src/ms2131/spi_master.c` |
| `P2.3` | `P3.3` | Codec I2C SDA (`0x20`, 1=release) | Codec I2C SDA (`i2c_bus_clear`) | CJC8988 I2C SDA (`0x34`, shared w/ SPI bus) | Omitted | `PROVEN` `src/ms2131/i2c_bitbang.c:L123-L128`, `docs/notes/audio-routing.md` |
| `P2.4` | `P3.4` | Codec I2C SCL (`0x20`, 1=release) | Codec I2C SCL (`i2c_bus_clear`) | CJC8988 I2C SCL (`0x34`, shared w/ SPI bus) | Omitted | `PROVEN` `src/ms2131/i2c_bitbang.c:L123-L128`, `docs/notes/audio-routing.md` |
| `P2.6` | `P3.6` | `plug_det` (high x100 -> `mix3_mode` 7, low -> 5) | `plug_det` (same as `ms2131`) | `out_led` (driven low after 30 polls with TX HPD high; released on HPD drop) | Unused | `PROVEN` `src/ms2131/usb_app.c:L40`, `src/ms2131/usb_app.c:L240-L259`, `src/ms2131s/usb_app.c:L30-L31`, `src/ms2131s/usb_app.c:L233-L248` |
| `P2.7` | `P3.7` | Input (`gpio_init`) | `p27_out` (active-low while `stream_live`) | `in_led` (driven low while `in_is_valid`; released otherwise) | Unused | `PROVEN` `src/ms2131/gpio_init.c:L47-L48`, `src/ms2131/gpio_init.c:L63`, `src/ms2131/usb_app.c:L44`, `src/ms2131/usb_app.c:L160-L166`, `src/ms2131s/usb_app.c:L32-L33`, `src/ms2131s/usb_app.c:L218-L231` |

### 6.1 RGB LED Chain and `0x19000` Flash Mode Log (`b31s`, `z6`)

- **Bit-banged 1-wire protocol on `P2.0`** (`PROVEN`, `src/ms2131s/ram_1c82.c:L45-L224`):
  - Drives a 3-LED chain (`LED_CHAIN = 3`), 24 bits/LED MSB-first from a 7-colour table `v_1c8B[7][3]`.
  - `led_bit(1)` holds `P2.0 = 1` for a 2-pass NOP loop (`led_gap`), `led_bit(0)` holds `P2.0 = 1`
    for 5 inline `_nop_()`, then `P2.0 = 0` for a 40-pass NOP loop. Runs with `EA = 0`.
  - Pattern state `v_1c8A`: bit 0 follows `in_is_valid` (`status_led_poll`), bit 1 follows
    streaming (`stream_state_sync`, also setting `v_1c89 = 20` fast vs 100 slow and modifying
    `0xF01D &= 0xFC` / `|= 0x06`), bit 2 is toggled by `mode_key` (`P2.1`) to disable/enable
    RGB output (`v_1c8A == 0/2` cycle, 1 blink, 3 rotate, `>= 4` dark + sets bit 3; note
    bug `(v_1c8A & 0x08) != 1` at `src/ms2131s/ram_1c82.c:L166` is always true).
- **Flash persistence at `0x19000`** (`PROVEN`, `src/ms2131s/usb_app.c:L154-L160`, `src/ms2131s/usb_app.c:L366-L432`):
  - Append-only 256-byte log in SPI NOR sector `0x19000..0x190FF`, buffered in `v_1ca0[256]`.
  - Byte values: `0xFF` (`MODE_BLANK`), `0xFD` (`MODE_SET`, `v_1c8A[2] = 1`), `0xFE` (`MODE_CLEAR`,
    `v_1c8A[2] = 0`).
  - At boot, `mode_log_valid()` checks bytes `[0..1]`; invalid values erase sector `0x19000`,
    otherwise `mode_load()` scans downward from index 255 for the latest `0xFD`/`0xFE`.
  - On `mode_key` press, `mode_save()` writes the new mark to the first `0xFF` slot, saving and
    restoring `PIN_MUX` (`0xF01F`). C51 bug at `src/ms2131s/usb_app.c:L378-L385`: `unsigned char i`
    cannot exceed `0xFF`, so the sector-full erase arm is unreachable.

---

## 7. Known Errata

- `CONTRADICTED` (`0xF120..0xF12A` RGB LED guess): Earlier static notes guessed
  `0xF120..0xF12A` was an RGB LED controller. `src/ms2131s/osd_fill_b1.c:L1-L79` proves
  `0xF120..0xF12A` is the 32-bit SDRAM solid-fill DMA engine; RGB LEDs are bit-banged on `P2.0`
  in `src/ms2131s/ram_1c82.c:L71-L224`. See [osd-logo-dma.md](osd-logo-dma.md).
- `CONTRADICTED` (`0xD090` in `b30s`): `0xD090` appearing in `b30s` / `ZNXC008` disassembly is
  the 32-bit integer literal 250000 (`0x0003D090`), not an access to the audio serial port
  (`docs/notes/s-series-map.md`).
- `CONTRADICTED` (`0xF01F` as MS2130 vs MS2131 discriminator): Reading `0xF01F = 0x10` on live
  MS2131 vs `0x00` on MS2130 was an artifact of an earlier flash utility leaving SPI muxed
  without teardown.
- `CONTRADICTED` (byte-scan false hits): `0xF07F`, `0xF080`, `0xF152`, `0xF9A3`, `0xFDFC`,
  `0xFEE4`, `0xFE90` are code/instruction-stream false hits in S images, not MMIO registers
  (`docs/notes/s-series-map.md`).
- `PROVEN` (non-fixed RAM addresses): XDATA `0x1C3A` and `0x1C41` are not fixed across builds;
  LX51 places module XDATA segments by size and name-sum.
- `MEASURED` (live silicon probes, 12/12 closed): All 12 read-only HID probes (`P1..P12`)
  are settled on live silicon -- `P8`, `P10`, `P11`, `P12` across all 4 chips at idle, and
  `P1..P7`, `P9` on active-HDMI MS2131S (`345f:2133`, `b31s`), confirming 24/384 MHz HDMI RX
  counters on 48 MHz MS2131S, 2-stage scaler + dual-pixel 1440p NV12 (`0xF06C=0x02`), MJPG PU
  midpoint shift (`0xFC80=0x00`, `0xFC90..0xFC93 = F5 94 B4 00`), live 8-slice MJPEG + clock-gated
  stuck-latch (`0xFE00..0xFE6F`), stale ACR vs `0xE364[7]`/`0xE27C`, `0xF024=0x01` 5 V detect, UAC
  Alt 1/2/3 (`0xF0B0`, `0xD2A2/A4/A6` `09 -> 00`), and `0xE0BC[9:8]` sync polarity
  ([registers.md](registers.md#4-safe-read-only-hid-probe-results)).
