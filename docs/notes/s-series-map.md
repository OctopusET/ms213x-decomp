# MS2130S / MS2131S Architecture, Registers, and Toolchain Map

Consolidated static, emulated, and live-dump reference for the S-series parts (MS2130S and MS2131S). Statements below were reproduced independently; `GUESS` and `UNPROVEN` mark unconfirmed items, and emulator observations are distinguished from live silicon readings.

Target image abbreviations:

- `z6`: `MS2131S ZNXC006` (primary analysis target)
- `z8`: `MS2130S ZNXC008`
- `z4`: `Guermok MS2131S ZNXC004` (byte-identical to `ZNXC005`)
- `xs`: `MS2131S XSKJ001`
- `s0417` / `s1029`: `MS2130S` `2025-04-17` / `2025-10-29`
- `b31s` / `b30s`: bench MS2131S (`2025-07-15`) and MS2130S (`2025-08-26`) flash backups
- `m31` / `m30`: non-S MS2131 (`2023-12-16`) / MS2130 images

Code address prefixes: `C:` common (`0x0000..0x7FFF`), `B0:` / `B1:` bank 0 / bank 1 (`0x8000..0xFFFF`), `D:` duplicated window identical in both banks. Non-S MS2131 addresses are bare.

Live silicon dumps referenced: MS2131S `2026-09-06` (`0xD000..0xFFFF`, SuperSpeed, idle, never streamed), MS2130S `2026-09-30` (64 KiB, 480M high speed, RGB24 640x480@30 committed), MS2130S `2026-09-06` (register blocks, SuperSpeed, NV12 2560x1080@60).

## 1. Emulation

With SFR `0xFF` selecting a 32 KiB bank at `0x8000..0xFFFF` (shared by instruction fetch and `MOVC`), the MS2131 peripheral model boots six S images (`z6`, `z8`, `s1029`, `s0417`, `xs`, `z4`) to their main loop and through scripted enumeration. `z6` reaches `C:3296` after 43,205,503 instructions and enumerates as `345f:2133` (17/17 requests). Only banks 0 and 1 are selected.

- **Shared with MS2131**: IREG port (`0xE2C8`, `0xE2D0`, `0xE2D4`, done `0xEFE0`, ack `0xEFE8`), SFR windows A (`0xD1..0xD6`) and B (`0xD9..0xDE`), DWC3 register positions, `0x1FD0` header mirror, SPI NOR port (SFR `0xC7..0xCA`, CS `P2.2`). All 232 writes to `0xE2C0..0xE2DF` are identical in order and value across all six images; the first 99 window A writes differ in one (`GUSB3PIPECTL` `0xC2C0`: `0x01020000 -> 0x01000000`).
- **PLL lock wait**: `z6 B1:D981` polls `base + 0x16` bits `2:0 == 7` up to 100 times (`base = 0xD100 + 0x40 * n`). `z6`/`z8` wait on `D116`/`D156`/`D196`/`D1D6`; `s1029`/`s0417`/`xs` on the last three. `xs` differs: `B1:A131` retries up to 10 times (counter at XDATA `0x1D75`), toggling `0xF00E` bit `n` off/on when status bit 1 is clear (`B1:A187..A1AD`, `B1:A178 20 e1 35`; 1100 polls and 20 `0xF00E` writes at status 0 or 1), and its instance 5 routine falls through into this wait.
- **Flash reads at boot**: no S image reads `0xFC40` (non-S serial). `z6` and `z4` read `0x019000` (2 then 256 bytes, all `0xFF` in vendor files).
- **EP0 Control-Setup rearm**: S firmware does not arm a Control-Setup TRB after a transfer that had a data stage (`z6` flag XDATA `0x1ECE`: set `C:620E`, cleared `C:626E`, tested `C:6BB6`; same triple at `s0417 0x1F6D`, `s1029`/`z8 0x118C`, `xs 0x1D86`; MS2131/MS2130 always rearm). `inspect_setup` (`C:74AE`) reads literal `0xFB00` only from `XferComplete` with `ep0state == 1`. The bench MS2130S answered 32768 data-stage transfers in a row on `2026-09-30`, confirming silicon delivers a SETUP in that state; how the controller does so is unknown (the emulator rule "SETUP lands at `0xFB00` with no TRB armed" is a `GUESS`).
- **Descriptors (`z6`)**: SuperSpeed device 18 B at `0x1CE4` (`bcdUSB 3.20`), config 1680 B at `0x0C49`, BOS 22 B at `0x0643`, HID report descriptor 54 B at `0x0684` (report 1: 8 B, report 2: 63 B, report 3: 4095 B). High speed: `bcdUSB 2.00`, `bcdDevice 0x2100`, config 1362 B.
- **Build date**: XDATA `0x1FC1..0x1FC3` holds `(yy, mm, dd)` written as immediates by `main`.
- **Emulation limits**: 27.5% of `z6`'s non-`0xFF` bytes execute (95.2% of instructions in common); `INT1` and timer 1 never fire (only EP0 exercised). Two SPI done polls (`JNB C8.7,$` at `B1:A46C` and `B1:CFDF`) have no timeout. A 25.9M-instruction boot delay comes from `main` calling `C:32E9` with `R7 = 0xC8, 0x64, 0xFA, 0xFA`. Against the MS2131S dump (a different build), `z6` matches 345/573 written registers (269/317 excluding `0xF9xx`). Cross-check against `ucsim` covers the first 262,965 instructions (PC, IRAM `0x00..0x7F`, XRAM) before the first interrupt.

## 2. HID Protocol and Flash-Write Safety

All eight S images (`b31s`, `b30s`, `z6`, `z8`, `xs`, `z4`, `s0417`, `s1029`) share a 23-entry command dispatcher (one more than MS2131's 22: extra case `0xA6` is a bare `RET`), with `cmd_buf` at XDATA `0x12C2` (MS2131 `0x12B4`).

`SET_REPORT` first checks link speed at `gadget[0xE4]` = XDATA `0x12A0` (`DSTS` map `b31s C:5E9F`: `2` = full, `3` = high, `5` = super; test at `b31s C:78A4`, `b30s C:4FBC`, `z6 C:7B95`, `z8 C:7323`, `xs C:6AA2`, `z4 C:3FB9`, `s0417 C:55E9`, `s1029 C:6633`):

| Speed | `SET_REPORT` Target | Report ID 1 | Report IDs 0, 2, 3, 4 (or In/Out) |
|---|---|---|---|
| `5` (Super) | `hid_feature_out` (`b31s C:5399`, `z6 C:4431`) | Command channel (`01 <op> ...`) | Flash page program (`0x0301`/`0x0302` handled; all other `wValue` -> `C:44A5`, thunk `0x0293`, `B1:B685`) |
| `3` (High) | `hid_feature_out` | Command channel | Flash page program |
| `2` (Full) | `vendor_cmd_receive`, raw (`b31s C:4FCF`) | Opcode `0x01`: no case (buffer unchanged) | Report 0: first data byte is raw opcode (full command set, incl. `F6`/`FE`); Report 2/3/4: hidraw sends ID byte as opcode `02`/`03`/`04` (no case) |

In normal mode the non-S MS2131 uses the raw path at every speed (only HID-only mode routes to `hid_feature_out` with report ID 1). The S HID report descriptor declares usage page `0xFF00`, Feature reports 1/2/3 only (no report ID 0), on HID interface 4.

**Command classification at SuperSpeed / High Speed (emulated)**:

- **Read-only (no register/SFR/SPI write)**: `0xB5` (4-byte XDATA peek, or IDATA when `addr_hi == 0`; reply bytes at offset 4), `0xC5` (27 SFRs), `0xF4` and `0xF5` (SPI read opcodes `0x9F` and `0x03` only), `0xF7` with arg `0` (buffer copy), `0xFD` (reads `erase_pending`, clears `hid_spi_todo`). Note: `0xB5` can still trigger silicon read-side-effects (`0xE18x`, `0xF6xx` during capture, `0xF5C0`/`0xF5E0`; polling during capture caused blips/black frames/hangs on MS2131, untested on S). `0xB7` (DWC3 32-bit read via window A/B) writes the SFR window address latch; safety against concurrent main-loop use is unproven.
- **Not pure reads**: `0xD5` writes and closes the `0xF057`/`0xF058` word window from ISR context (`b31s B1:BF18`, `B1:BF1D`, `B1:BF92`; file `0x13F18`, `0x13F1D`, `0x13F92`; Logo builds `z4`/`z6`/`z8` use the same window from `main`). `0xB9` sel 0 runs an IREG command (`0xE2C8..0xE2D7`) and W1C-clears `0xEFE8 = 0x70`; sel 1 drives the `0xFDE0` serial master (`0xFDE1`, `0xFDE6`, `0xFD20`, polls `0xFD1C` 10000 times).
- **Writes**: `0xB6` (1-byte IDATA/XDATA), `0x1n` (write N bytes, with `0xF202 -> 0xD002` alias), `0xB8` (32-bit USB3 reg), `0xBA` (PHY / serial master), `0xC6` (26 SFRs, incl. `0xC7..0xCA` SPI master), `0xD6` (word window), `0xE7` (arm data transfer), `0xF6`/`0x34` (page program 1/4 bytes), `0xF8` (buffered program stream), `0xFB` (marker program + SE `0x20` + BE `0xD8`/`0x52`), `0xFE` (chip erase `0xC7`), `0xFF` (sets `erase_pending`), `0xFC` (sets HID-only bit IDATA `0x23.2` and re-enumerate flag XDATA `0x3F02 = 0x01`).

**All seven flash-write paths and guards**:

1. `SET_REPORT` with report ID != 1 at SS/HS -> `flash_write`: emits `WREN 0x06`, `PP 0x02` at address in IRAM `0x27..0x2A` (`0` after reset) with zero data bytes, `RDSR 0x05`, leaving WEL set (no guard; NOR behaviour on 0-byte PP is datasheet-NOP, unmeasured on silicon).
2. Any `SET_REPORT` at FS -> raw opcodes (report 0 `0xF6` programs, `0xFE` erases; no guard).
3. Report 1 `0xF6`/`0x34`/`0xF8`/`0xFB`/`0xFE`, or `0xE7` + data reports (no guard).
4. Report 1 `0xFF` sets `erase_pending` (bit `0x1B`); housekeeping (`b31s B1:D905`: `30 1b 05 12 82 2b`, `JNB 0x1B; LCALL 0x822B`) erases the chip.
5. Report 1 `0xC6` to SFR `0xC7..0xCA` drives SPI master directly (no guard).
6. Report 1 `0xB6`/`0x1n` to IDATA can modify `0x23` (`erase_pending`) or `0x27..0x2A` (flash address) (`GUESS`).
7. Firmware internal writes: deferred erase (path 4), blank-checked provisioning (`CJNE A,#0xFF`), config save (`C:39B2`). That none fires during capture is `UNPROVEN`.

No traced instruction in `b31s`, `b30s`, `z6`, `z8`, `xs`, `m31`, or `m30` sends `WRSR` (`0x01`).

**Host safety rule (`345f:2132` / `345f:2133`)**: send **only** report ID 1, whitelist `{B5, C5, F4, F5, F7(0), FD}`, and **only** at SuperSpeed or High Speed. At Full Speed send nothing. Never point report-0 tools (`mscli`) at S PIDs.

## 3. Banking and Link Structure

- **`0x0100..0x0143`**: stock `C51/LIB/L51_BANK.A51` V2.22 (`?B_MODE 4`, `?B_NBANKS 4`, `SWITCHn = MOV 0FFH,#n`), byte-identical across all eight S images once `?B_CURRENTBANK` (`0x1A`, `0x1C`, or `0x1F`) is substituted.
- **`0x00F1`**: `_SWITCHBANK` and `switch_tab` from `L51_BANK.A51` (uncalled).
- **`LCALL 0x010A`**: `STARTUP.A51` mode-4 bank-0 select.
- **`0x0144`**: LX51 interbank thunk table, 5-byte entries (75..104 entries per image).
- **`MOVC` follows the active bank**: inline constant loader `z6 C:18B0` (pops `DPTR`, executes 4 `MOVC`, jumps past) has 58 call sites in bank 0 and 14 in bank 1; emulated `z6` performs 264 bank-0 and 12660 bank-1 `MOVC` reads from common.
- **Duplicated common overflow**: `z6` places 2431 identical bytes at `0xDFF3..0xE971` in both banks (`z4`: `0xE00D..0xEA19`), called directly from common (166 sites). Bank 0's own code ends at `0xB082` (14565 non-`0xFF` bytes in `z6`). In every S image, `file[0x10000:0x10030]` (`B0:FFD0..FFE7`) duplicates `file[0x8000:0x8030]` (`C:7FD0..7FE7`); cause `UNPROVEN`.
- **Non-bank-neutral common entry reuse**: MS2131S images (none of MS2130S) contain common blocks that `LCALL` bank 0 directly without a thunk (`z6 C:32F2 -> 0x91C6`, `z4 C:3A51`, `xs C:2B7C`, `b31s C:3346`, `C:334B`), called exclusively from bank 0. This is LX51 common-entry reuse (`z6 C:32F2 12 91 c6 7f fa 51 fb 7f fa` hoisted from `_delay_units` `C:32FB` at the two `_ireg_write_triple + delay(250)` sites in `hdmi_rx_phy.c`, matching MS2131 `C:2467`).
- **Null interbank slots**: MS2131S images keep three uncalled zero-target slots (`0x01C1`, `0x01EE`, `0x01F8`, `90 00 00 21 00`), reproduced by LX51 `REMOVEUNUSED` deleting a bank-0 function.
- **Interrupt bank preservation**: all vectors and ISRs reside in common. In `z6`, 1923 of 5802 interrupts fire with bank 1 active and every `RETI` restores both SFR `0xFF` and `?B_CURRENTBANK`. In `z8` and `s0417`, an interrupt landing between writing the shadow and `MOV 0xFF` returns to a stub that rewrites SFR `0xFF` cleanly.
- **`OBJECTADVANCED` + LX51 code packing**: `ACALL` accounts for 34.0..39.0% of calls across all eight S images vs 0% in traced MS2131/lib2027/MS2130 (`z6`: 3471 `LCALL`, 2222 `ACALL`, 509 `LJMP`, 213 `AJMP`; MS2131: 4134 `LCALL`, 0 `ACALL`; MS2130: 3364 `LCALL`, 0 `ACALL`). A flat `OBJECTADVANCED` link of the MS2131 tree gives 39.0% `ACALL`. Linker code packing extracts program-wide blocks (23 blocks in `z6`'s duplicated window have callers in both banks), which can split a register access across caller and block (e.g., `z6 C:5F82` loads `DPTR = 0xF70C`/`0xF70D` while `C:59CE` stores; 67 of 203 apparent "S-only" registers in an un-inlined scan were relocated twins or moved blocks). Listing-only `tools/c51match` cannot judge S code.
- **C51 runtime library**: stock non-banked `C51L.LIB`, 65 of 65 modules matched in `z6` (62 modules at `0x12E0..0x1BDC` including `?C?LMUL` at `0x1612` [79 B, `C51L.LIB` offset 5766], plus `?C_INIT` `0x002D`, `?C?SLDIV` `C:00AD` [offset 6327], and `abs` `0x2265`). `.LIB` files are SHA-256 identical across Keil 9.56, 9.59, 9.60a, and 9.61.
- **Recompiled with mixed C51 versions**: `pdec_get_4Kx2K_vic` appears in V9.56 form (`z6 B0:A260`, `b31s B0:88BE` with linker block `ACALL 0x88DD`), and `z6` preserves all 21 `SJMP`-to-`RET` sites in the same seven functions as MS2131.

## 4. Source Overlap with MS2131

With linker blocks inlined and call/jump/RAM operands masked, named MS2131 functions match (strong or better, instruction bytes):

| Image | Common | Bank 0 | Dup | Bank 1 | Total | Matched Functions |
|---|---|---|---|---|---|---|
| `z6` | 80.9% | 96.2% | 49.8% | 44.4% | 68.7% (43925 / 63894; capped <= 68.1%) | 320 / 453 |
| `z8` | 82.0% | 96.6% | -- | 36.9% | 67.5% (34858 / 51644; capped <= 66.9%) | 268 / 453 |

`z8` is 93.8% a subset of `z6`; `z6` adds 12596 bytes (primarily HDMI TX loop-out and sink EDID stack).

Match reliability: `exact` 103/103 and 87/87 byte-equal; `structural-strong` 10/10 verified; `promoted` 1/10 wrong (`B1:C171`); `masked-exact` unreliable for fragments <= 13 B (64/330 `z6` rows diverge in callee/global; 15 3-byte `LJMP`s mislabeled `_mix3_route_set`). Hand corrections: `usb_reenumerate` = `C:3548` (not `B1:C15E`), `_hdmi_rx_pdec_interrupt_get_status` = `B0:9D32` (reads `0xEF80`, writes `0xEF88`), `_video_mute_set` = `B1:9997` (`0xFCB9` mask `0x01`), `z6 C:32F2..32FA` = `_delay_units` hoisted entry.

Key S register helpers (`z6`): `B1:80F4` `_regSetBits`, `B1:86A4` `_regClearBits`, `B1:87A9` `_regModify`, `B1:8781` `_regModifyBool`, `B1:8000` `_write32`, `B1:8092` `_reg_modify32`, `B1:DE67` `_reg_set_bits32`, `B1:87FF` `_reg_modify_bool32`, `B1:9EBA` `_read32`, `B1:8816` `_reg_clear_bits32`.

Code with no MS2131 counterpart sits in bank 1 (93 pieces >= 16 B, 10981 B): scaler/output timing, MJPEG block, `0xF14x`, audio mux, logo loader. Timer 1 ISR is a 26-byte stub (`C:7ECA`) vs MS2131's 378-byte `fps_lock_irq`.

## 5. Register Relocations and Redesigned Blocks

Derived independently by content/dump shift scans and matched-function operand pairs (`z6`: 400 sites, 198 unique 1-to-1 pairs; 137 independently reproduced; 46 of 61 block rows confirmed, 14 unproven, 1 refuted):

| MS2131 | S-Series | Delta | Block | Evidence |
|---|---|---|---|---|
| `F100..F16F` | `F700..F76F` | `+0x600` | USB endpoints, ISO streamer | 6 functions, 21 sites, dump 26/32 |
| `F6B0..F6EA` | `FC80..FCBA` | `+0x5D0` | Picture controls (BCSH/sharpness) | 5 functions, bidirectional decode |
| `F800..F827` | `FE00..FE27` | `+0x600` | MJPEG encoder | `_lut128_load` line for line |
| `F0A0..F0A5` | `D284..D289` | `-0x1E1C` | Audio mixers | Same routine family, MS2131S only |
| `D040..D063` | `F860..F883` | `+0x2820` | Window block instance 2 | Live dumps 14/14 |
| none | `FE80..FEBF` | -- | Window block instance 3 | `F580 + 0x900`, all 5 censused images |
| `FF13` bit 0 | `SFR 0xFC` | -- | CPU clock select | Section 6 |

**USB DMA space vs XDATA**: in the DWC3 DMA space (separate from XDATA), audio IN buffers move `0xF000`/`0xF200 -> 0xE800`/`0xEC00` and OUT `0xF400`/`0xF600 -> 0xF000`/`0xF400`; TRB pools (`0xF800 + 0x30 * k`) and event buffer (`0xFA00`) stay unchanged. Thus `0xE800` is both SCDC XDATA and a DMA address, and `0xF860` is both XDATA window block 2 and EP3's DMA TRB pool. Silicon confirms two separate spaces: the enumerated 480M MS2130S reads `00` at XDATA `0xF800..0xF80F` and `0xFA00..0xFA3F`, and `trb_pool_base` values go only to `DEPCMDPAR1` and window B. On MS2130S, `num_eps` (`0x12AC`) = `0x0A` (`min(count, 10)`), so all arms execute.

**Unchanged addresses**: `C100..C8FF` (window A), `D080..D0AF`, `E000..E4FF`, `E800`, `EF00`, `F000..F00F`, `F01F..F024`, `F03C..F03E`, `F04C`, `F050..F058`, `F060..F065`, `F082..F086`, `F0B0..F0B8`, `F200`, `F500..F51F`, `F580..F5AF`, `F5C0..F5FF`, `F6A0..F6A6` (mirrors `F620..F626` on all four parts), `FB00..FB7F`, `FC00..FC3F`, `FD00..FDFF`, `FF00..FF02` (`C7 13 0A` on S vs `A7 13 0A` on non-S). `0xF04D` has no S literal.

**Redesigned blocks**:

- **Clock generator**: integer PLLs (`D100..D13F`, `D180`, `F026..F028`) are replaced by fractional PLL instances at `0xD100 + 0x40 * n` (`B1:C092`), using MS2131's `D140` layout (`+00` mask `0x07`, `+01` mask `0x02`, `+16` status `[2:0]` polled for `7`), gated by `0xF00E` bit `n` (`B1:9692`; startup sets `0xF00E |= 0x3F`). Observed in dumps for `n = 0, 1, 2, 3, 5` (`0xD200` reads `0`); both S parts run instance 1 at 150 MHz. Audio clock generator `0xFC00..0xFC1F` keeps the same layout.
- **Window blocks (`0xF580` layout)**: three instances (`0xF580`, `0xF860`, `0xFE80`), addressed as `0xF580 + {0, 0x2E0, 0x900}` (`B1:80EB`). All five censused images (`z6`, `xs`, `b31s`, `z8`, `b30s`) store offset `0x0900`; under the function harness the NV12 path writes 24 `0xFE8x` registers in `b31s`, `b30s`, `z6`, and `z8`. `z8`, `b30s`, and `xs` also address `0xFE99`/`0xFE9A + offset` from literal `0xFE` when `[0x1F00]` bit 4 is set; `z6`/`z4`/`z8` also write `0xFE81`/`0xFE8B` with the `0xF581`/`0xF58B` masks literally (`B1:8A17..8A4D`).
- **Input format**: `0xF130[1:0]` = input colour code (`0` RGB, `1` 4:4:4, `2` 4:2:2, `3` 4:2:0; MS2131 `0xF039[1:0]` below 2160 lines); `0xF131` bit 5 = 4:2:0 flag (MS2131 `0xF030` bit 5). Pairings `F030.4 -> F130.4`, `F031 -> F131`, `F03A -> F135` remain `UNPROVEN` (single call pair `0xEABF` vs `B1:D211`, different masks).
- **Scaler and timing (`0xF600..0xF60F`, `0xF620..0xF663`)**: same address range, new layout (40 S literals in `0xF620..0xF663`; stage-1 `_scaler_set_size` `0xBEA4` vs `B1:BA53`; Section 13). Only the unstreamed MS2131S dump holds reset defaults at `0xF620..0xF64F` matching unused non-S `0xF720..0xF74F` (28/31 bytes); both live MS2130S dumps hold programmed output timings.

Absent / not found on S: `D000..D03F`, `F010..F013`, `F098`, `F0A6`, `F841..F847`. Undecided: `F041`, `F070..F072`, pad nibbles `F017..F01D`. 186 of 214 `ms213x_regs.h` names map to an S address (30-item sample: 0 contradictions, 21 confirmed by helper + mask).

## 6. New and Changed Features

- **SFRs**: HID whitelist expands from 23 to 26 write / 27 read (`0xFA`, `0xFC`, `0xFE` R/W; `0xFD` RO). S images use 41 SFRs outside standard core regs (`SP`, `DPL`, `DPH`, `PSW`, `ACC`, `B`) vs 36 on MS2131; `0xFA`, `0xFC`, `0xFD`, `0xFE`, `0xFF` are S-only (`FA`/`FD`/`FE` used only by HID SFR cases). SFR `0x8E` has 9 sites in S (4 `ORL #07`, 3 `ANL #F9` bracketing `0xF057`/`0xF058` loops, 2 HID cases) -- not a clock divider.
- **CPU clock**: writes `SFR 0xFC = 1` after `pll_set(0)` (`z6 B1:DC92`, ignoring its 100-poll lock result), replacing `0xFF13` bit 0; timer reload is moved to a separate thunk (`z6 0x0275 -> B1:DBE4`). `z4`, `z6`, `z8`, `b31s` run at 48 MHz; `xs`, `s0417`, `s1029`, `b30s` run at 24 MHz. `0xE2E0 = (clk_MHz << 16) | (clk_MHz * 11 / 10)`, so `0x00300034` on MS2131S reflects 48 MHz CPU clock, not a 48 MHz crystal.
- **MJPEG**: `0xFE00..0xFE27` plus eight 8-byte records at `0xFE04` and `0xFE30 + 8 * n`, plus 2-bit code in `0xFE20[7:6]` (`z6 B1:D9EB`, from `R7 = 8, 4, 2`). Firmware writes one identical record to all eight (`GUESS`: parallel slice encoders).
- **Memory fill engine (`0xF120..0xF12A`, Logo builds `z4`/`z6`/`z8` only)**: `z6 B1:DD3B..DE0C` takes 32-bit fill word, 24-bit length, 24-bit start, go (`0x03`), busy (poll bit 1). NV12: `0x0A0000` words at 0, then `0x040000` words at `0x0A0000` with `0x80808080`. Otherwise `0x100000` words at 0 with `0x80008000`.
- **Logo OSD**: 260 x 77 4 bpp (130 bytes/row) bitmap at flash `0x1A000` (see [container-spec.md](container-spec.md)), drawn via `0xF057`/`0xF058` with `0xFCB9` set around it.
- **Audio mux and `0xF0B9..0xF0BB`**: `0xD280..0xD2A7` is S-only (11..13 regs on MS2131S, 4 on MS2130S: `D28E`, `D2A2`, `D2A4`, `D2A6`; see [audio-routing.md](audio-routing.md)). Every S image ORs `10 32 54` into `0xF0B9..0xF0BB` (`z6 B1:C0A4`).
- **Bit-banged peripherals**: codec I2C (`P2.3`/`P2.4`), RGB LED, and mic detect are bit-banged (`z6`, `z4`, `xs`, `b31s`). No image of either family reads `0xFF00..0xFF02`.
- **PLL instance 5 (`0xD240`)**: written with fixed constants when `xdata[0x262F] == 3` (`prev_info.color_space == HDMI_YUV420`, `z6 B1:973F`) along with `0xF007 |= 0x10`, `0xF006 |= 0x04` (uninitialised read when no input has ever locked).
- **USB formats and endpoints**: `z6` SuperSpeed advertises YUY2 3840x2160@30, MJPG 4096x2160@60, NV12 3840x2160@30 and 1920x1080@120. `0xF007` bit 5 + clear `0xF06C` bit 1 accompanies halved stage-1 input width; `0xF007` bit 6 + clear `0xF06C` bit 2 accompanies halved output record (`z6 B1:AC6F..AC83`: NV12 4K@30/20/10, 1440p@60/50/30/20/10, 1080p@120; MJPEG 4096 wide; unused in `b30s`). Endpoints are `0x83` bulk, `0x82` iso, `0x84` int across 11 surveyed images. Stock builds (`s0417`, `b31s`, `b30s`) expose 3 UAC alt settings (2ch/16b/48k, 2ch/24b/96k, 6ch/16b/48k); ZNXC and XSKJ expose only the first.
- **Audio sample-rate switch (`b30s B1:BE0D`, from `usb_set_interface` in ISR)**: 96000 Hz writes `80 71 02` to `0xF025..0xF027` and `0xF084..0xF086`; 192000 Hz writes `FF 6F 02` and sets `0xF00A` bit 1 (`B1:BE49`); default writes `40 71 02` (explains the unknown rate cases in [register-naming.md](register-naming.md)).

## 7. Same Address, Different Firmware Treatment

| Register | Difference (MS2131 vs S) |
|---|---|
| `F003:F004`, `F00B:F00C` | Stop: MS2131 `&= 0x03`, `&= 0xFE`; S `&= 0x07`, `&= 0x80`. Restart: MS2131 `\|= 0x01` on `F004`/`F00C`; S `F004 \|= 0x6F`, `F00C \|= 0x7B` |
| `F00D` bit 5 | `_csc_config` sets `F00B` bit 5 on S (`B0:9ED2`); S sets `F00D` bit 5 at end of mixer routine (`B1:D452`) |
| `F005` bit 6 | Set in MS2131 `usb_desc_stage` (`0x3D7A`), cleared at same site on S (`B1:B299`) |
| `F007` | Capture release: MS2131 `F04C \|= 0x01`, `F007 \|= 0x03`, `F04D \|= 0x60`; S `F007 \|= 0x83` or `0x03` per `[0x1F00]`, plus `\|= 0x10` on 4:2:0 (`[0x262F] == 3`) |
| `F008` bit 2 | S `frame_rate_apply` MJPEG only (`IRAM 0x30 == 1`, `z6 B1:ADE7`): set if `[0x1F00].5` + 4:2:0 + input clk `[0x23F0:23F1] >= 20000` (`B1:ADED..AE08`) or inst 3 `[0x1BD8:1BD9] >= 30000` (`B1:AE0A..AE17`); cleared at stop (`B1:AECE`). MS2131 only clears it |
| `F016` bit 6 | Moved from `_serial_master_timing_apply` to end of `usb_desc_stage` |
| `FC07` bit 5 | Cleared in `_audio_clk_div_config` on S (`B0:86B6`) |
| `F0B0`, `D2A2`/`D2A4`/`D2A6` | `audio_clk_block_init` sets `F0B0[7:6,5:4,3]` and writes `0x09` or `0x00` to `D2A2`/`D2A4`/`D2A6` |
| `F73C` bit 1, `F73D` | New in `usb_start` (`C:73D5`, `C:73F4`) |
| `E240` bit 17 | New in `hdmi_rx_config` (`B0:807F`) |
| `FE07` | Written `0xE6` (MS2131 writes `0xE2` to `F807`) |

(Note: `FC85`/`FC80` matches MS2131 `_sharpness_set`; UAC mute only writes `[0x1ED0]` on S with `C:399E` state machine `UNPROVEN`.)

## 8. Surveyed Builds

16 S images surveyed (15 distinct):

- Bench `b30s` (`2025-08-26`): confirmed running on bench MS2130S (`XDATA 0x1FD0..0x1FFF` matches backup header).
- Bench `b31s` (`2025-07-15`): no RAM dump below `0xD000`, but emulated `b31s` matches 310/311 registers of the MS2131S dump (276/311 without preloads; 311/312 at high speed, as registers do not distinguish speed; SuperSpeed confirmed by serial `20210623` returned at SS only).
- Neither bench build has the fill engine or Logo OSD; both write `0xFE80` on the NV12 path and expose all 3 UAC alt settings.
- `stream_live` wait after probe: `b31s`, `s0417`, `ZNXC004`/`005` spin with no timeout (`b31s C:390B: 90 12 b2 e0 60 fa`); `b30s`, `s1029`, `xs`, `z6`, `z8` time out after 20 x 100 ms.
- `z6` vs `z4`: 0.98 similarity over 16-instruction windows, yet only 18.6% of `z6` function bytes match `z4` byte-for-byte due to linker code packing.

## 9. Matching Cost and LX51 Version Identification

- Direct binary carry-over from MS2131 is 6.6..12% of traced `z6` bytes (vs 38.9..60.8% for `lib2027`). With linker blocks inlined across 425 functions >= 24 B: 14.8% same, 35.8% modified, 19.3% related, 30.2% new (`lib2027` control: 73.7% same).
- **LX51 version separation**:
  - Without `OBJECTADVANCED`, LX51 duplicates overflowing common code into both banks automatically.
  - With `OBJECTADVANCED`, LX51 V4.66.100.0 (Keil 9.61) fails with `ERROR L138` on common overflow and creates overlapping banked segments (`WARNING L30`, 36/36 MS2131-tree links, 13/16 random small programs) via unneeded `Jcc $+4; AJMP` islands booked at short size. `z6`, `b31s`, and `z8` contain zero such islands (0/120, 0/109, 0/82).
  - On a 2046-byte banked `OBJECTADVANCED` test, LX51 of Keil 9.56 (`V4.66.66.0`) and 9.59 (`V4.66.93.0`) link cleanly (0 overlaps, 0 unneeded islands), while 9.60a (`V4.66.97.0`) and 9.61 (`V4.66.100.0`) fail with 3 x `L30` and 3 overlaps.
  - Licensed full-tree banked `OBJECTADVANCED` links separate the remaining two: `V4.66.93.0` places common overflow at the bank start (16/16 links, failing with `L138`/`L137`/silent overlap); only **`V4.66.66.0` (`LX51_956.exe`)** places it as a single contiguous run after the longer bank, matching `z6`, `z4`, and `b31s` (its 30..37-byte `0xFF` gap before that run is not yet reproduced; 9.57 and pre-9.56 LX51 were not tested).

## 10. Bench Emulation Anchor and Silicon Measurements

Replaying the `report 1 B5` dump traffic against emulated `b30s` and `b31s` (excluding `0xF900..0xF9FF` and `0xE0D8..0xE0DF`):

| Build | Silicon Dump | Base Model | Final Model | Final Without Preloads |
|---|---|---|---|---|
| `b30s` (`2025-08-26`) | `2026-09-30` (64 KiB, 480M) | 271 / 414 | 329 / 331 | 299 / 331 |
| `b31s` (`2025-07-15`) | `2026-09-06` (`D000..FFFF`, SS) | 272 / 311 | 310 / 311 | 276 / 311 |
| `b30s` (out-of-sample) | `2026-09-06` (SS, NV12 frame 6) | -- | 286 / 302 (300 / 302 with `[0x1F00]=0x10`) | -- |

`b30s` RAM match: 2669/2684 written bytes, init table 981/982 (in the 300/302 NV12 run, `0xD190` and `0xD1D0` match only under the `+10` toggle). (Baseline 8051 emulator without preloads scores 185/230 and 271/311.)

**Silicon behaviour confirmed from live dumps**:

- **USB controller**: `GHWPARAMS3 = 0x0514A085` (`NUM_EPS = 10`, `NUM_IN_EPS = 5`, 10 transfer resources) in RAM on MS2130S (`0x129C`), MS2131 (`0x128C`), and MS2130 (`0x128C`). `Start Transfer` returns resource index = physical EP number (`0, 1, 7, 9`). `DCTL.CSFTRST` still reads set on the first read after write (timeout count `0x03E7`).
- **Self-clearing and read-back behaviour**: `0xF620` bit 0 self-clears (firmware polls 50 x `delay(1)`). `0xF600` bit 0 (reads `1` before write, `0` after), `0xF500` bit 0, and `0xEFF0` read `0` after write. HDCP key port `0xE0D8..0xE0DF` reads `00` after write on all four parts. EDID RAM `0xF900..0xF9FF` never reads back written bytes unless gated (`00` on MS2130/S and cableless MS2131, `FF` on cabled MS2131; 26/28 dumps). `0xF054` reads `01` even though firmware writes only `00`.
- **IREG**: `0xE2D0` retains `0x4440` (read value of PHY index `0x72`, last IREG read of boot) on all four parts.
- **Uninitialised XDATA**: reset clears IDATA only (`C:001E`). `b30s` reads 7 unwritten bytes (`11D1`, `11D3`, `11E6`, `11E8`, `1782`, `1783`, `1D5A` = `4D 5B 36 0C 6D 4E 4E` on silicon; `[0x1D5A] = 0x4E` hits no case of the `0xF130` switch) and reads `0x1F00` before first write (presetting `[0x1F00] = 0x10` reproduces the `2026-09-06` NV12 raster).
- **Boot strap**: `P2.1` low at boot on bench MS2130S (loads built-in HDCP keys); `b31s` tests `P0.5` (bit `0x85`, `C:3FF7: 20 85 0f`).
- **Unprogrammed fractional PLL**: reads `+00=37`, `+01=44`, `+0F=03`, `+16=02` (`D100` on 24 MHz build); `FC00` reads identical 22 bytes except `+16=00`.
- **RX equaliser**: `0xF5C1` reads tap `3` (`2026-09-30`) and `1` (`2026-09-06`) with no input; locals `0x1E9C..0x1E9E = 03 17 10` decode to ready taps `23..31` and `0..15`.
- **PLL `+10` bit 0**: does not latch (`0` where reprogrammed during mode apply, `1` where programmed once; scatters on MS2131 too; toggle hypothesis `UNPROVEN`).
- **Dump vs reset values**: of 133 `b30s` register entries, 18 are whole-written, 83 are RMW mixed, and 32 are never written. The 9 entries differing between `2026-09-30` and `2026-09-06` (`D1D6`, `F06D`, `F06E`, `F06F`, `F136`, `F5C1`, `F618`, `F636`, `F637`) are 8 firmware-written fields and 1 status byte.

**Host history reconstructed from live MS2130S dumps**:

- `2026-09-30` (480M, `[0x12A0]=03`): last probe/commit was `bmHint=1`, format 4 (RGB24), frame 3 (640x480), `333333` (`0x1302`/`0x1329`), timing record `0x1D39` (`800x525`, `640x480`); MJPEG never applied (`0x1F7F=00`, `FE00..FE7F=00`); UAC alt 1 (2ch/24b/96k) selected but never streamed (`F025`/`F084=0x80`, last `DEPCFG` EP5, res index `0x3F`); self-disconnected once after `SET_CONFIGURATION` below SS (`[0x11BA]` `01 -> 00`).
- `2026-09-06` (SS): NV12 2560x1080@60 (format 3, frame 6).

Unverified emulator assumptions (`GUESS`): event ring resets on `GEVNTADRLO` write; PLL `+10` toggle (do not rely on); SETUP without armed TRB.

## 11. Toolchain Identification

| Tool | Verdict | Basis |
|---|---|---|
| C51 compiler | Same two versions as MS2131 (likely) | V9.56 forms at 37 sites in 12 functions of 5 V9.56 files across all 8 S images (except `_spi_flash_read` cut by linker blocks in `z8`/`b30s`/`s1029`); V9.60.7.0 form in `hdmi_tx_ddc.c` (`_hdmi_vsdb_parse`, `z6 B0:9BFE`) across all 4 MS2131S images. No setting of V9.59/9.60a/9.60.7.0 reproduces V9.56 forms (V9.57 untested). `OBJECTADVANCED`, `SPEED`, `LARGE` where MS2131 is `LARGE`; `OPTIMIZE(8..11)` identical at compiler. Note: `mdt_get_hfreq` excluded (matches V9.60.7.0 at `OPTIMIZE(3..7)`); kind A/B alone also appears at `OPTIMIZE(4..7)`, so version requires a second site. `CALL x; SJMP ret` survives LX51 folding (`usb_device_ctrl.c` stays decidable). |
| LX51 linker | `V4.66.66.0` (Keil 9.56), among builds tested | Only tested build giving S common-overflow layout with packed banks (Section 9). Tested builds: `4.66.66.0` (`2016-07-06`), `4.66.93.0` (`2018-05-04`), `4.66.97.0` (`2019-04-29`), `4.66.100.0` (`2021-11-29`). Keil 9.57 notes mention a mode-8 L30 fix and a banked CONST/CODE regression from 9.56 (untested). |
| LX51 controls | Settings recovered | `REMOVEUNUSED`, not `NOAJMP`, `OBJECTADVANCED`, common-entry code reuse. |
| C51 `.LIB` | Not decidable | 65/65 modules match in `z6`; byte-equal in 9.56, 9.59, 9.60a, 9.61. |
| `STARTUP`/`INIT`/`L51_BANK.A51` | Not decidable | Byte-equal across 9.56..9.61; only config options show (`?B_MODE 4`, `?B_NBANKS 4`, bank-0 select). |
| A51 | Not decidable | Output bytes are version-independent. |

Objects from at least two C51 versions (including 9.61's `V9.60.7.0`) were linked by an older LX51 (`V4.66.66.0`, or an untested build). No public Keil C51 release is newer than 9.61 (`2022-12-19`). Why mixed objects entered one link is unknown (`GUESS`: precompiled library linked by another install).

## 12. Clock Tree

Fractional PLL formula (shared with MS2131 `0xD140`, 28/28 MS2131 and 5/5 MS2130 dumps, 24 MHz crystal constant):

```text
f = 24 MHz * (NINT + FRAC_EN * FRAC / 2^20) / 2^(SEL + 1)
```

S `pll_set(inst=R7, freq_10kHz)` targets `0xD100 + 0x40 * n` (gate `0xF00E` bit `n`), accepts `400..60000` (MS2131 `400..34000`), clears `+07` bit 5, and writes `+10 = 0x01` last.

| Inst | Base | Programmed By (`z6`) | Value | Consumer |
|---|---|---|---|---|
| 0 | `0xD100` | `cpu_clock_set` (48 MHz builds only) | 48 MHz, then `SFR 0xFC = 1` | CPU (by code order) |
| 1 | `0xD140` | `usb_desc_stage` twin, once | 150 MHz | Frame-tick arithmetic uses 150; else unknown |
| 2 | `0xD180` | Input bring-up, video restart | 200 MHz (`0x4E20`) | Unknown |
| 3 | `0xD1C0` | Bring-up 160 MHz; `frame_rate_apply` | `htotal * vtotal * fps` (10 kHz, truncated) | Output raster pixel clock (1x) |
| 4 | `0xD200` | Nothing | Reads `00` | Unconfirmed |
| 5 | `0xD240` | Video restart on 4:2:0 (`F006\|=04`, `F007\|=10`) | Constant 31-byte block (`10 56 d0 20 10 01 31 00 40 ...`; band 1, `+01=56`, `+06=31`, `+07=00`) | Unknown (formula unverified) |

- **Instance 3 silicon check**: `F638 * F63A * fps / 10^4 == D1C0` on both live MS2130S dumps (`3000 * 1640 * 60 = 29520` on `2026-09-06` [NV12 `vtotal + vactive/2`]; `800 * 525 * 30 = 1260` on `2026-09-30`). MS2131 instead ran `960 MHz / div` with `0xF006 = div - 1`. The MJPEG 200 MHz ceiling applies only with no input (`[0x2627] == 1` or `[0x23E7]` bit 0 clear).
- **24 vs 48 MHz scaling**: scales with `cpu_mhz`: timer 0 reload `0xF052 = 0x75` / `0xEA`, timer 1 reload `SFR BF:BC = 0xFE91C9FF` / `0xFD2393FF`, delay unit, `0xE2E0 = 0x0018001A` / `0x00300034` (silicon agrees). Does **not** scale: `384000000 / MD_HT0`, `count * 2400 / 4095`, `0xE094 = 0x0112FFF0`. Which clock the measurement counters run from on 48 MHz builds is `UNPROVEN` (needs an S dump with live HDMI input).
- **Status `+16[2:0]`**: across 42 programmed instances on four parts, integer mode (`+07.0 == 0`) reads `07` in 5/6; fractional mode reads `03` in 30/36, `00` in 3 (MS2130 with `F00E=04`), `07` in 3 (bit 2 clear in 33/36). Whether the 100-poll wait times out on fractional instances is `UNPROVEN`.
- **Audio clock (`0xFC00`)**: `FC08 = n * 2` or `n * 4`, `FC05` from `n` so `FC08 / 2^(FC05+1)` is 2 or 4; argument is `acr_rate * 256 / 100` or `4800` free-running; S clears `FC07.5`. Reference unknown; all idle S dumps read unprogrammed values (`48.656 MHz` decode ignores `FRAC_EN = 0`).
- **HDMI TX PHY PLL**: `serm_pll_program` / `hd_tx_phy_init` (MS2131S only, `0xFDxx`). `0xF9A3` is a byte-scan false hit (`z6 B0:A73B`: `12 8d 90 f9 a3` = `LCALL 0x8D90; MOV R1,A; INC DPTR`).

## 13. Video Pipeline Fields

Firmware-verified under function harness (`z6`, `z8`, `b31s`, `b30s`) against MS2131, plus live silicon where noted:

| S Register | Field | MS2131 Counterpart | Silicon Readings |
|---|---|---|---|
| `F604[5:2]` | Stage 1 H decimation (`04, 08, 10, 20, 30`) | `F601[5:2]` | reset `0x43` |
| `F605[7:4]` | Stage 1 V decimation, low nibble | `F609[3:0]` | -- |
| `F606[7:2]` | Stage 1 V decimation, high nibble `<< 2` | `F609[7:4]` | -- |
| `F610`, `F612` | Stage 1 input W, H (LE16) | `F604`, `F60C` | MS2131S `02D0`, `01E0` (reset? `GUESS`) |
| `F614`, `F616` | Stage 1 window W, H | `F606`, `F60E` | -- |
| `F618[2:0]` | Capture mode: `3` NV12, `1` YUY2/scaler MJPEG, `0` RGB24/direct MJPEG | none | MS2130S `03`, `00` |
| `F622`, `F626` | Stage 2 input W, H | `F660`, `F662` | -- |
| `F624`, `F628` | Stage 2 output W, H | none (ratios) | MS2130S `0280`/`01E0`, `0A00`/`0438` |
| `F62E`, `F630` | Q12 ratios (unused; `F632`/`F633` bit 7 set) | `F65B`, `F65D` (3 LSB) | -- |
| `F632`, `F633` | Bit 7 = sizes mode, bit 1 = `in == out` | none | -- |
| `F636`, `F637` | Output format: `12`/`01` YUY2/MJPEG, `42`/`00` NV12, `0A`/`04` RGB24 | none | MS2130S `0A`/`04`, `42`/`00` |
| `F638..F63E` | `htotal`, `vtotal`, `hsync`, `vsync` | `F622..F628` | MS2130S `800, 525, 96, 2` |
| `F640`, `F648` | Active window, 2 copies (`hstart, hend, vstart, vend`) | `F63A`, `F646` | MS2130S `64, 704, 20, 500` |
| `F65A`, `F65C` | `vend` copy; `vtotal - vend` | none | roles open |
| `F130[1:0]` | Input colour code | `F039[1:0]` | -- |
| `F131` bit 5 | Input 4:2:0 flag | `F030` bit 5 | -- |
| `F141..F151` | Frame tick block (direct MJPEG paths) | none | `F141..F14C = 0`, `F14D..F151 = 80 04 00 40 FF` in all S dumps |
| `F580`/`F860`/`FE80` | Window blocks (`F580 + {0, 0x2E0, 0x900}`): scaler / direct MJPEG / NV12 | `F580`, `D040` | -- |

- Every path writes `+01` and `+0B` of the two idle window instances; the remaining 19 `0xF860` registers are written only on direct MJPEG paths.
- **NV12 extra-lines encoding**: `vtotal_nv12 = vtotal + vactive / 2`, `vend = vstart + 1.5 * vactive + 7`, `F618 = 3`, `F636` bit 6, `F06F` bit 0 (live MS2130S `2026-09-06`: `F63A = 1640 = 1100 + 540`, `F646 = 1637 = 10 + 1620 + 7`).
- **Path selector RAM `0x1F00`**: `01` slow/no input, `02` scaler, `10` NV12, `20` RGB24 1:1, `{24, 28, 44, 48}` direct MJPEG (`frame_rate_apply` reads bit 4 before recomputing). `b30s` routes MJPEG 1080p60/720p60 via direct path where `z6`/`z8`/`b31s` use the scaler. `z8` and `b30s` write `F130` and `F136` a second time in `frame_rate_apply`. Live MS2130S dumps match `b30s` runs (59/63 and 76/82; ordering stop -> `frame_rate_apply` -> start closes `F007`).

## 14. Register Census and Family Split

Census of `z6`, `xs`, `b31s` (MS2131S) and `z8`, `b30s` (MS2130S) with linker blocks and computed addresses resolved accounts for 7197/7205 (`z6`) and 8600/8620 (82-request sweep) emulated accesses (remainder are host-addressed HID peeks). **839 concrete XDATA addresses**:

- **Shared by both families**: 763.
- **MS2131S only**: 76 -- HDMI TX (`FDxx`, `FB02.. + 0x100 * page`), I2S port (`D09x`), audio mixer (`D28x`, `D280`, `D282`), `F018`, `F01A`, `F03C`, `F03D`; plus `F635` and `F0A0` in `xs` only.
- **MS2130S only**: 0.

False hits cleared:

- `D090` in `z8`/`b30s`: `B1:AA04`/`B1:9C74` load 32-bit immediate `0x0003D090` (250000), not a register.
- `F07F`, `F080`, `F152`, `F9A3`, `FDFC`, `FEE4`, `FE90`: all 7 are raw byte-scan false hits inside multi-byte instructions across all six S images (see [corrections.md](corrections.md)).

123 S addresses have no MS2131 layout twin (72 unaccessed by MS2131, 51 redesigned; 35 mapped in Section 13). `F70D` is written `0xFA` in all five images (split across linker block and caller). `FE12 = 0x11` and `FE13 = 0x00` sit on a dead arm. The `D0` page write in HID `0x1n` is MS2131's `F202 -> D002` alias.

## 15. Open Questions

- How DWC3 hands over a SETUP packet with no Control-Setup TRB armed.
- Functions of SFR `0xFA`, `0xFD`, `0xFE`; reset value of SFR `0xFF` and whether banks 2 and 3 decode.
- Consumers of PLL instances 1 (150 MHz), 2 (200 MHz), and 5 (`0xD240`); whether instance 4 (`0xD200`) exists.
- Unresolved video/audio fields: `F110` bit 4, `F112`, `F119`, `F11B` bit 0, `F11C` (window width copy), `F145`, `F150`, `F65A`, `F65C`, `F660` bit 0, `F664` (`16, 8, 7, 34, 39, 43, 50` by vertical size), window block offsets `+17..+1A`, `+24`, `+35/+36`, `+3F`, and `D290..D2A6`.
- `F00B` bit 5 vs `F00D` bit 5.
- Exact LX51 build (`V4.66.66.0` vs untested 9.57 / pre-9.56), cause of the 30..37-byte `0xFF` gap before duplicated common code, why mixed C51 objects entered one link, module-to-bank assignment, and the `0xFFD0` copy.
- No S dump exists with a live HDMI input (`F130`, `F610`, and `E09C`/`E148`/`E160` clock base on a 48 MHz build still need one read).
- Semantics of PLL `+10` bit 0 and `+16` status bits; why `F600` bit 0 reads `1` before write and `0` after.
- `EFE0 = 10 00 04 00` (`EFE0.4`, `EFE2.2`) on every idle part (`GUESS`: pending RX interrupt status).
- Whether ISR-context HID `0xD5` (`F057`/`F058`) or `0xB7` (window A/B address latch) can corrupt a main-loop access in flight.
