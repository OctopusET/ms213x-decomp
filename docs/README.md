# MacroSilicon MS21XX Hardware and Register Reference Manual

Hardware, memory, clock, peripheral, and USB protocol reference for the
MacroSilicon MS2130, MS2131, MS2130S, and MS2131S USB 3.0 HDMI video capture
chips. Every register address, bitfield, clock formula, and protocol detail is
derived from the matched firmware trees (`src/ms2131/`, `src/ms2131s/`,
`src/ms2130s/`), live silicon captures, and packaging/verification tooling
(`tools/`). Documentation and tracked text files are verified by
`tools/verify_docs.py --hygiene`.

## 1. Document Index

14 files total: this index (`docs/README.md`) plus 13 chapters.

| Chapter | Scope |
|---|---|
| [memory-map.md](memory-map.md) | 8051 address spaces (DATA/IDATA/SFR/CODE/XDATA), S-series `SFR 0xFF` code banking, startup/init layout, SFR Windows A/B, DMA RAM map, paged SDRAM window, 32-bit HDMI RX port |
| [clocks-pll.md](clocks-pll.md) | 24 MHz crystal reference, non-S integer PLL slots and slot-4 fractional-N PLL, S-series 6x fractional-N PLLs (`0xD100..0xD25E`), CPU clock switching, XDATA Timer 0, SFR Timer 1, delay scaling |
| [spi-flash.md](spi-flash.md) | SPI master (`SFR 0xC7..0xCA`), pin mux (`0xF01F`) and `P2.2` CS#, JEDEC SPI NOR protocol, V2/V3a/V3b flash container formats, checksums, raw flash regions (`0xFC40`, `0x19000`, `0x1A000`) |
| [hdmi-rx-tx.md](hdmi-rx-tx.md) | Synopsys DWC HDMI RX (`0xE000..0xEFFF`, MS7200 SDK), PHY Gen3 indirect `IREG` port, analog EQ (`0xF5C1`), HDCP 1.x keys, HDMI TX loop-out (`0xFB00..0xFB7F`, `0xFD00..0xFDEE`, MS7210 SDK) |
| [edid-ddc.md](edid-ddc.md) | Upstream EDID RAM (`0xF900..0xFAFF`, `0xF062`), downstream hardware DDC (`0xFD80..0xFDA7`) vs `lib2027` bit-bang DDC (`P0.0/P0.1`), codec I2C (`P2.3/P2.4`), CTA-861 filtering, fallback EDID |
| [video-pipeline.md](video-pipeline.md) | Input staging (`0xF030..0xF03D` / `0xF130..0xF136`), 1-stage vs 2-stage scaler, SDRAM window blocks (`0xF580`, `0xF860`, `0xFE80`), OTG timing, VEHC picture controls, MJPEG encoder and Q-tables |
| [usb-dwc3.md](usb-dwc3.md) | Synopsys DWC3 USB 3.0 gadget controller (`0xC110..0xC89F`), event ring (`DMA 0xFA00`), physical endpoints, hardware USB streamer (`0xF100` / `0xF700`), EP0 state machine and S-series no-rearm quirk |
| [uvc-uac.md](uvc-uac.md) | Runtime descriptor staging (`config_desc`), UVC 1.0/1.1 formats/frames/probe/commit, PU controls, UAC 1.0 IN/OUT alternate settings, Feature Unit controls |
| [hid-vendor-protocol.md](hid-vendor-protocol.md) | HID vendor transport (non-S Report ID 0 vs S-series HS/SS Report ID 1 hazard), complete opcode table (`0x1n`..`0xFF`), `0xB5`/`0xF4`/`0xE7` quirks, safe read-only host whitelist |
| [s-series-diff.md](s-series-diff.md) | Non-S to S-series block relocation map, MS2109 historical offsets, 839-address S XDATA census, `b31s` vs `b30s` vs `z6` split, board GPIOs/straps/LEDs |
| [audio-asrc-mixer.md](audio-asrc-mixer.md) | HDMI ACR sample-rate detection, AUPLL (`0xFC00..0xFC3B`), non-S mixer (`0xF0A0..0xF0A6`) + ASP (`0xD090..0xD0AC`), S-series ASRC/mixer (`0xD280..0xD2A7`), CJC8988 codec (`0x34`) |
| [osd-logo-dma.md](osd-logo-dma.md) | `0xF120..0xF12A` 32-bit SDRAM solid-fill DMA engine, NV12/YUY2 splash surfaces, V3b 4bpp 260x77 logo asset (`0x1A000..0x1C7FF`), splash lifecycle |
| [registers.md](registers.md) | Master 8051 SFR, unified XDATA MMIO, and DWC3 Window A register index merged from both name tables, plus settled 12/12 live silicon HID probes (`P1..P12`) |

Open-source SDCC firmware and host tooling live separately in
`open-ms213x`.

### Analysis Notes (`docs/notes/`)

11 supporting reference notes under `docs/notes/`:

| Note | Scope |
|---|---|
| [notes/audio-routing.md](notes/audio-routing.md) | S-series and non-S audio routing, ASRC/mixer, and CJC8988 microphone path |
| [notes/colour-path-diff.md](notes/colour-path-diff.md) | Static diff of colour, AVI/TX, and EDID paths between `ms2131` and `lib2027` |
| [notes/container-spec.md](notes/container-spec.md) | Byte-level V1/V2/V3a/V3b on-flash container, checksum, and raw flash specification |
| [notes/corrections.md](notes/corrections.md) | Ledger of disproved analysis claims and the evidence that replaced them |
| [notes/host-driver.md](notes/host-driver.md) | Cross-check of MacroSilicon GPL-2.0 Linux MS91xx host driver vs MS2131 firmware |
| [notes/keil-c51-codegen.md](notes/keil-c51-codegen.md) | Keil C51/LX51 codegen, optimization, linking, and matching reference |
| [notes/keil-regfile.md](notes/keil-regfile.md) | Keil two-pass global register optimization (`REGFILE`) reference |
| [notes/ms2131s-pcb-layout.md](notes/ms2131s-pcb-layout.md) | MS2131S USB-A reference board PCB layout, pinout, and straps |
| [notes/ram-map.md](notes/ram-map.md) | MS2131 RAM map and LX51 segment allocation rules |
| [notes/register-naming.md](notes/register-naming.md) | Register naming discipline, corrected attributions, and unnamed register catalog |
| [notes/s-series-map.md](notes/s-series-map.md) | MS2130S/MS2131S architecture, registers, banking, and live-dump map |

## 2. Canonical Firmware Targets and Chip Matrix

All chapters use five canonical build labels (`tools/lib/target.py:L1-L137`,
`README.md`, `src/ms2131/README.md`, `src/ms2131s/README.md`,
`src/ms2130s/README.md`):

| Label | Source Tree & Build | Chip / USB ID | CODE Model & Size | Flash Container | CPU Clock | HDMI TX Loop-out | UVC Formats | UAC IN Alts | External Codec | LEDs / Mode Key | OSD Logo |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `ms2131` | `src/ms2131/` (default) | MS2131 (`345f:2131`) | Flat 64 KiB, 63,287 B (`0xF737`) | V2 (`3C C3`), serial at `0xFC40` | 24 MHz (XTAL) | Yes (HW DDC `0xFD8x`) | MJPEG, YUY2 | 1 alt (48k/16b/2ch, sync `0x0D`) | Unknown I2C `0x20` (24 pairs) | `P2.0` active-low stream LED, `P2.6` plug detect | No |
| `lib2027` | `src/ms2131/` (`-DMS2131_LIB2027`) | MS2131 (`345f:2131`) | Flat 64 KiB, 63,958 B (`0xF9D6`) | V2 (`3C C3`), serial at `0xFC40` | 24 MHz (XTAL) | Yes (bit-bang DDC `P0.0/P0.1`) | MJPEG, YUY2 | 1 alt (48k/16b/2ch, async `0x05`) | None (`MIX3` route) | `P2.0` plug input, `P2.6` plug detect, `P2.7` active-low stream LED | No |
| `b31s` | `src/ms2131s/` (default, bench Jul 15 2025) | MS2131S (`345f:2133`) | 3x32 KiB banked (102 slots, 3 nulls) | V3a (`3C C3`, 98,356 B) | 48 MHz (PLL 0 + `SFR 0xFC=1`) | Yes (HW DDC `0xFD8x`) | MJPEG, YUY2, NV12, RGB24 | 3 alts (96k/24b/2ch, 48k/16b/2ch, 48k/16b/6ch, async `0x05`) | CJC8988 I2C `0x34` (29 pairs) + OUT | `P2.0` WS2812 RGB, `P2.6/P2.7` status, `P2.1` key + `0x19000` log | No |
| `b30s` | `src/ms2130s/` (default, bench Aug 26 2025) | MS2130S (`345f:2132`) | 3x32 KiB banked (75 slots, 0 nulls) | V3a (`3C C3`, 98,356 B) | 24 MHz (XTAL) | No (omitted) | MJPEG, YUY2, NV12, RGB24 (+2560x1080, raster Q-tables) | 3 alts (96k/24b/2ch, 48k/16b/2ch, 48k/16b/6ch, async `0x05`) | None (omitted) | `P2.0` active-low stream LED (`P3.0` dir) | No |
| `z6` | `src/ms2131s/` (`-DMS2131S_ZNXC006`, May 21 2026) | MS2131S (`345f:2133`, Guermok) | 3x32 KiB banked (104 slots, 3 nulls, `SP=0x58`) | V3b (`3C C3`, 116,736 B = V3a + 10 KiB tail) | 48 MHz (PLL 0 + `SFR 0xFC=1`) | Yes (HW DDC `0xFD8x`) | MJPEG, YUY2, NV12, RGB24 | 1 alt (48k/16b/2ch, async `0x05`) | CJC8988 I2C `0x34` (29 pairs) + OUT | `P2.0` WS2812 RGB, `P2.6/P2.7` status, `P2.1` key + `0x19000` log | Yes (`0x1A000`, `0xF120..0xF12A` fill DMA) |

Additional vendor S builds referenced in analysis notes (`docs/notes/s-series-map.md`):
- `MS2131S_XSKJ001` (Feb 06 2026, V3a 98,356 B, 97 thunk slots / 3 nulls, 24 MHz CPU, 1 UAC alt) is distinct from the matched bench `b31s` backup (Jul 15 2025, 102 thunk slots, 48 MHz CPU, 3 UAC alts).
- `MS2130S_2025-10-29` (Oct 29 2025, V3a 98,356 B, 75 thunk slots, 24 MHz CPU) is a close sibling of the matched bench `b30s` backup (Aug 26 2025).
- `ZNXC008` (MS2130S, 116,736 B, 1 OSD slot) and `ZNXC004`/`ZNXC005` (MS2131S, 137,216 B, 2 OSD slots at `0x1A000` and `0x1F000`) share the V3b layout (`docs/notes/container-spec.md`).

## 3. Evidence Taxonomy and Conventions

Every hardware claim, register row, bitfield, and clock formula carries one of
five evidence tags:

| Tag | Meaning |
|---|---|
| `MEASURED` | Observed directly on live silicon via HID/USB/flash capture or host-visible behaviour verified on hardware. |
| `PROVEN` | Derived unambiguously from byte-exact matched firmware (`src/ms2131/`, `src/ms2131s/`, `src/ms2130s/`) or corroborated by two independent sources (e.g. vendor SDK plus matched firmware). |
| `INFERRED` | Deduced from a single firmware code path or naming context without direct silicon readback confirmation. |
| `UNVERIFIED` | Accessed by firmware or suspected from context, but hardware semantics are not yet confirmed on silicon. Settled live probes and remaining open semantics are tracked in [registers.md](registers.md). |
| `CONTRADICTED` | Prior-art or early-note claim explicitly refuted by matched firmware or live measurement; recorded only in Known Errata callouts. |

### Register Table and Address-Space Notation

- **Register tables** use canonical columns (`Non-S Addr | S Addr | Name | Access | Status | Description` for dual-family blocks, or `Addr` / `SFR` for single-space blocks). `Name` is the exact macro from `src/ms2131/ms213x_regs.h` / `src/ms2131s/ms213x_regs.h` (generated from `data/regs/ms213x-names.tsv` and `data/regs/ms213xs-names.tsv`), or `-` when unnamed.
- **Address prefixes**:
  - `C:XXXX` -- 8051 CODE common area (`0x0000..0x7FFF`, file `0x0030..0x802F`).
  - `B0:XXXX` / `B1:XXXX` -- S-series banked CODE window (`0x8000..0xFFFF` with `SFR 0xFF = 0` or `1`).
  - `D:XXXX` -- Common overflow duplicated identically in both `B0:` and `B1:` (`tools/lib/target.py:L31-L34`); not to be confused with 8051 DATA (`0x00..0x7F`).
  - `X:XXXX` -- 8051 XDATA (on-chip SRAM `0x0000..0x7FFF` and MMIO `0xD000..0xFFFF`).
  - `SFR 0xXX` -- 8051 direct-addressed Special Function Register (`0x80..0xFF`).
  - `WinA 0xCXXX` -- DWC3 32-bit register accessed through SFR Window A (`0xD1..0xD6`).
  - `DMA 0xXXXX` -- USB controller-internal DMA RAM accessed through SFR Window B (`0xD9..0xDE`), a separate 16-bit space from 8051 XDATA.
- **Source citations** use repo-relative paths with verified line ranges, e.g. `src/ms2131/cpu_clock.c:L103-L118`.

## 4. Quick-Start Pointers

- **Host-tool authors (read-only inspection, diagnostics, offline patching)**:
  1. Read [hid-vendor-protocol.md](hid-vendor-protocol.md) first -- especially the S-series HS/SS Report ID 1 framing rule and the Report ID 0 (`wValue=0x0300`) flash-write hazard (`docs/notes/s-series-map.md`).
  2. Read [spi-flash.md](spi-flash.md) for container detection, checksum ranges (including `0x0C..0x0F` exclusion on `3C C3`), `B0:FFD0..FFFF` mirroring, and raw flash regions (`0xFC40`, `0x19000`, `0x1A000`) that naive backup/restore tools destroy.
  3. Use [registers.md](registers.md) for non-S vs S register addresses and settled `P1..P12` live silicon measurements.
- **Open firmware developers (`open-ms213x` SDCC firmware)**:
  1. Start with [memory-map.md](memory-map.md) for reset/boot layout, `SFR 0xFF` banking constraints, Window A/B locking (`EA = 0`), and the DMA RAM map.
  2. Follow [clocks-pll.md](clocks-pll.md) for crystal bring-up, PLL programming, and XDATA Timer 0 / SFR Timer 1 initialization.
  3. Consult [usb-dwc3.md](usb-dwc3.md), [uvc-uac.md](uvc-uac.md), [hdmi-rx-tx.md](hdmi-rx-tx.md), [edid-ddc.md](edid-ddc.md), [video-pipeline.md](video-pipeline.md), and [audio-asrc-mixer.md](audio-asrc-mixer.md) for per-subsystem bring-up sequences.
  4. Run `python3 tools/verify_docs.py --hygiene` after documentation edits.

## 5. Live Silicon Verification Status

Live silicon evidence (`docs/notes/s-series-map.md`):

- **Non-S (MS2130, MS2131)**: Full 64 KiB XDATA/IRAM/SFR dumps and live HDMI-active capture sweeps across both chips.
- **S-series (MS2130S, MS2131S)**:
  - Idle-input dumps cover bench MS2130S (`b30s`) at USB 2.0 High-Speed (64 KiB XDATA, RGB24 640x480@30 committed, no HDMI source), MS2130S at SuperSpeed (NV12 2560x1080@60 committed, no HDMI source), and idle MS2131S (`0xD000..0xFFFF`, SuperSpeed, never streamed).
  - **All 12/12 live silicon probes (`P1..P12`) settled** (`MEASURED`): `P8`, `P10`, `P11`, `P12` across all 4 chips at idle; `P1..P7`, `P9` on active-HDMI MS2131S (`345f:2133`, `b31s`) across 6 HDMI modes (4K60 Y420 through 640x480p60), 4 UVC formats (YUYV/NV12/BGR3/MJPG), Stage-1 downscale and Stage-2 upscale, PU sweeps, live 48 kHz HDMI PCM, and UAC Alt 1/2/3 capture (see [registers.md](registers.md)).
  - **Live `b31s` boot-wedge observed** (`MEASURED`): An earlier UVC `VS_COMMIT` without bulk URB consumption pinned stock `b31s` in its unbounded `while (stream_live == 0);` loop (`PC=C:390E`, `src/ms2131s/usb_app.c:L304-L305`), starving `edid_task()` and holding RX HPD low (`0xE000=0x00`) despite 5 V source presence (`0xF024=0x01`) until initial V4L2 frames raised `stream_live = 1` ([s-series-diff.md](s-series-diff.md)).

## 6. Known Errata / Do Not Hallucinate

- **Shared silicon register maps within each generation** (`PROVEN`): MS2130 and MS2131 share the non-S silicon register map; MS2130S and MS2131S share the S-series register map. Within each generation, the x0 vs x1 variants differ primarily by whether the board/firmware includes HDMI TX loop-out (`0xFBxx`/`0xFDxx`), downstream DDC, external audio codec I2C, and RGB LED control (`docs/notes/s-series-map.md`).
- **Idle-only legacy S dumps** (`MEASURED`): Never cite idle-input MS2130S captures as active HDMI captures. Active-HDMI S-series register values come from the live MS2131S probe sweep documented in [registers.md](registers.md).
- **No guessing beyond evidence**: Early community notes and vendor-tool disassemblies contain refuted register labels (such as `0xE15C` at 120 MHz, `0xE3A0/E3A4` as audio status, `SFR 0xC8/0xCA` swapped, `0xF120..0xF12A` as RGB LED, or `0xF800` as chip ID). Each chapter documents its relevant `CONTRADICTED` errata explicitly.
