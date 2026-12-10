# Keil C51 / LX51 Codegen, Optimization, Linking, and Matching Reference

Verified engineering reference for Keil `C51` and `LX51` behavior measured against the MS2131 (and sibling MS213x) 8051 firmware images.

## 1. Compiler and Linker Versions

### Two-Compiler Split in MS2131

The MS2131 firmware was built from objects produced by two `C51` compiler releases; no single compiler reproduces the whole image, and no source file mixes the two:

- **`C51 V9.56.0.0`** (`C51VER(956)`): 10 whole modules, 621 rows, 26068 bytes. Building them under `V9.60.7.0` breaks 77 rows (20 functions and 57 `L?` common blocks, 4417 bytes):

| File | Rows | Miss under V9.60.7.0 | Miss bytes | Code size (9.56 -> 9.60.7.0) | Notes |
|---|---:|---:|---:|---:|---|
| `dwc3_core.c` | 24 | 1 | 125 | 844 -> 843 | |
| `dwc3_gadget.c` | 177 | 59 | 1170 | 9230 -> 9225 | 56 of 59 are `L?` blocks (cut shifts at `set_ep_config`) |
| `get_min_route.c` | 5 | 1 | 4 | 64 -> 63 | |
| `hdmi_input.c` | 169 | 1 | 1499 | 9190 -> 9181 | |
| `hdmi_rx_phy.c` | 150 | 7 | 1196 | 7073 -> 7054 | |
| `pdec_get_4Kx2K_vic.c` | 1 | 1 | 40 | 40 -> 37 | |
| `pixel_clock_pll.c` | 29 | 1 | 51 | 1554 -> 1552 | |
| `spi_master.c` | 17 | 1 | 19 | 1010 -> 1010 | |
| `usb_device_ctrl.c` | 48 | 4 | 309 | 1971 -> 1962 | |
| `vendor_cmd_unknown.c` | 1 | 1 | 4 | 4 -> 3 | |
| **Total** | **621** | **77** | **4417** | | |

- **`C51 V9.60.7.0`** (Keil C51 v9.61 release, Dec 2022): remaining 685 rows. Under `V9.56.0.0`, 16 rows (794 bytes) fail across two files:
  - `hdmi_tx_ddc.c`: 15 of 118 miss (13 `L?`; `0x6A0B` 335 -> 332, `0x7CA5` 259 -> 262; `mode_area` emits `LJMP ?C?LIMUL`, `hdmi_vsdb_parse` reloads `MOV DPTR,#vlen`).
  - `ep_num_fracpll.c`: 1 of 2 misses (`0xD31A` 65 -> 67; firmware uses `INC DPTR` where `V9.56` reloads `MOV DPTR,#b`).

Six measured codegen differences between `V9.56.0.0` and `V9.60.7.0` (none documented in Keil release notes or `c51tools.chm`):

| ID | Behavior | Affected functions |
|---|---|---|
| A | **Tail fold:** `V9.60.7.0` at `OPTIMIZE >= 8` folds `LCALL x; RET` (and `LCALL x; SJMP ret`) on value-returning and `?C?` calls into `LJMP x`. `V9.56` folds only void calls with no return label. | `cmd_unknown` (`0xF0E9`), `hdmirx_input_timing_get` (`0xF0F1`), `dwc3_event_buffers_setup` (`0xAEFC`), `dwc3_send_clear_stall_ep_cmd` (`0xC36D`), `set_xfer_resource` (`0xDCB6`), `set_ep_config` (`0x4FEA`), `ep0_out_start` (`0xE45E`), `start_control_status` (`0xC888`), `data_stage_submit` (`0xDA70`), `handle_device` (`0xAE7B`, 3 sites), `evt_word_read`, `clk_change_pending` |
| B | **`RET` threading:** `V9.60.7.0` converts `SJMP ret` to `RET` at level 8. | `pdec_get_4Kx2K_vic` (`0xE500`, 3 sites), `pdec_get_audio_bits` (`0xE7F3`), `pdec_get_video_format` (`0xE8D4`), `pdec_get_colorimetry` (`0xD45F`), `pdec_get_3D_structure` (`0xC92F`) |
| C | **Jump negation:** `V9.60.7.0` turns `JNB b,L; SJMP M; L:` into `JB b,M`. | `pll_wait_lock` (`0xDC83`) |
| D | **Shift load order:** `V9.56` emits `MOV A,v; MOV R0,ARn`; `V9.60.7.0` loads `R0` (or `MOV R6,AR4`) first. | `phy_read` (`0x5FB4`), `phy_reg_write` (`0x72B3`, `2 >> (i*8)`), `spi_master` `L?0077` (`len >> 2`) |
| E | **Redundant `DPTR` reload:** `V9.60.7.0` drops repeated `MOV DPTR,#e; LCALL L?0411`, shortening code so `JC $+5; LJMP` becomes `JNC`. | `cta_block_filter` (`0x1528`, 9 bytes) |
| F | **Redundant `MOV R1,A`:** `V9.60.7.0` tracks zeroed `R1` across `?C?SLCMP` and drops the second `MOV R1,A`. | `audio_clk_div_config` (`0x73DB`, offset `0x740D`) |

`V9.56` retains more unreferenced `?C` labels (`hdmi_rx_phy` 63 vs 32, `pixel_clock_pll` 15 vs 4), which often act as barriers to A and E. Sweeping all 20 failing functions across 144 directive cells under `V9.60.7.0` closes only `0xF0F1` (`OPTIMIZE 4..7`) and `0xE45E` (`LARGE`, `OPTIMIZE 3..7`), and lowering the whole file breaks the rest of each module.

- **`V9.59` and `V9.60a`:** Already match `V9.60.7.0` on A, B, and D (transition falls after `V9.56` and by `V9.59`; `V9.57` untested). On the 77 `V9.56`-only rows they miss 73/77 (matching only `dwc3_gadget` `L?0402`, `L?0404`, `L?0406`, `L?0422`), and on `hdmi_tx_ddc.c` + `ep_num_fracpll.c` they miss 66/120 (46 `L?`, 20 functions, overrunning 1--28 bytes). Only `V9.60.7.0` builds those two files.
- **`CX51` excluded:** `CX51` targets the extended `80C51MX` architecture. It emits `A5 48` (`EMOV A,@PR0`) and `A5 49` (`EMOV A,@PR0+01H`) which the MS2131 core cannot execute, never emits `?C?LSTKXDATA` or the classic generic-pointer helpers (`0x0D54`/`0x0D6D`), and ignores `_at_` on `data` variables. Never use `CX51`.
- **Libraries and startup are version-neutral:** `STARTUP.A51`, `INIT.A51`, `L51_BANK.A51`, and `C51L/S/C/BL.LIB` are SHA-256 byte-identical across packages 9.56, 9.59, 9.60a, and 9.61.

### Linker Versions (`LX51` vs `BL51`)

| Package | `LX51` version | Build date | Behavior on banked `OBJECTADVANCED` links (S-part images) |
|---|---|---|---|
| C51 9.56 | `V4.66.66.0` | 2016-07-06 | Links cleanly; places common-code overflow as one contiguous run after the longer bank (matches S images `z6`, `z4`, `b31s`). |
| C51 9.59 | `V4.66.93.0` | 2018-05-04 | Links 2 KiB eval toys cleanly (0 overlaps, 0 far islands), but on full licensed banked links places common overflow at bank start (16/16 links) and fails (`L138`, `L137`, or silent overlap). |
| C51 9.60a | `V4.66.97.0` | 2019-04-29 | Emits unneeded `Jcc $+4; AJMP` islands booked at short size (2 B each), causing `WARNING L30` and overlapping segments (3x `L30` on 2046-byte toy). |
| C51 9.61 | `V4.66.100.0` | 2021-11-29 | Same `L30`/overlap defect (36/36 MS2131-tree links, 13/16 random small programs) and `ERROR L138` on common overflow. S images (`z6`, `b31s`, `z8`) have 0 unneeded far islands (`0/120`, `0/109`, `0/82`). |

Unbanked/plain behavior:
- Without `OBJECTADVANCED`, `LX51` produces byte-identical output to `BL51` (segments sorted by descending size, Spearman `+1.000`, vs `+0.066` under `OBJECTADVANCED`). Without `OBJECTADVANCED`, `LX51` duplicates overflowing common code into both banks automatically.
- `BL51` does not support linker code packing or `OMF2`/`OBJECTADVANCED` (`FATAL ERROR L218: NOT AN OBJECT FILE`).

## 2. `OMF2` vs `OMF51` vs `OBJECTADVANCED`

| Feature | `OMF51` (C51 default) | `OMF2` (`C51 ... OMF2`) | `OBJECTADVANCED` (`OA`) |
|---|---|---|---|
| Required linker | `BL51` or `LX51` | `LX51` (uVision "Use LX51 instead of BL51") | `LX51` (uVision "Linker Code Packing") |
| Common-block extractor | `C51` (`?PR?MODULE` / `ComNNNN`) | `C51` (`?PR?MODULE` / `ComNNNN`) | `LX51` (`?L?COMxxxx`); `C51` extractor disabled |
| Jump sizing | `C51` pre-extraction (127 B limit) | `C51` (`SJMP` matching firmware) | Deferred to `LX51` (no listing byte column) |
| 0/1 materialization | Jump-around (`Jcc +4 / MOV #1 / SJMP +2 / MOV #0`) | Preset-skip (`MOV Rn,#0 / Jcc +2 / MOV Rn,#1`) | Preset-skip (emitted by `C51`, survives `MINOPTLENGTH(255)`) |
| `CJNE` vs `XRL+JNZ` threshold | Flips between 12 and 14 statements | Unchanged (flips between 12 and 14 statements) | Same |
| Listing relocation flag | Prints `R`/`E` on all fixups | Omits `R`/`E` on relocatable bit/direct operands (still emits `0x00`) | No byte column printed |

### Evidence in the Firmware Corpus

- **Non-S MS2131 image is NOT globally `OBJECTADVANCED`-packed:**
  - Recursive descent over all 1385 inventory entries (skipping inline constant bytes of `?C?LSTKXDATA` `0x11FB`, `?C?LSTKOPTR` `0x1246`, `?C?CCASE` `0x136E`): 29156 instructions, **0 `ACALL`**, **0 `AJMP`**, 4011 `LCALL`, 517 `LJMP`, 399 `SJMP`. 224 `LCALL` sites target the same 2 KiB page and would have been converted to `ACALL` by `OBJECTADVANCED` (a 52-module counterfactual produced 19.3% `ACALL` under `OBJECTADVANCED` vs 0.0% plain). In contrast, banked V3 S images (`MS2130S`/`MS2131S`) use 34.5--39.4% short calls.
  - Although `NOAJMP` suppresses `ACALL`/`AJMP` while keeping `?L?COMxxxx` packing, it does NOT suppress `LX51`'s `LJMP` -> `SJMP` conversion. The MS2131 image contains 11 compiled vendor `LJMP`s whose targets are already inside `SJMP` range (`0xF066` `+75`, `0xF06F` `+66`, `0xF078` `+57`, `0xF081` `+48`, `0xF0F9` `+12`, `0xE169` `+86`, `0xEB9D` `+121`, `0x1652` `+127`, `0x3479` `+126`, `0x63BD` `+126`, `0x662A` `+125`; plus `0xA7BF` `+59` in `STARTUP.A51`).
  - Under `OBJECTADVANCED`, 13 of 22 high-evidence matched rows break (3886 bytes) because `C51`'s `?PR?MODULE` extractor turns off.
- **MS213x family uses `OMF2`:** Every MS213x image carries 15--23 register-matched instances of the 0/1 template (`ms2131_code.bin` 20, `MS2131S_XSKJ001` 23, `Guermok`/`ZNXC006`/`ZNXC005` 22, `MS2131_LIB_V2_0_27` 20, `MS2130S` backups 17, `ZNXC008` 16, `MS2130-CLEAN`/`sample` 15, `MS2109-CLEAN` 0). Adding `OMF2` keeps `C51`'s `ComNNNN` extraction and simultaneously produces firmware jump widths and the 0/1 template.
- **Five `OBJECTADVANCED` exception rows:** `0x7626` (291 B), `0xE9AB` (30 B), `0xEB42` (24 B), `0xEE9C` (15 B), and `0xEFE8` (12 B) match under `OBJECTADVANCED` + `LX51 NOAJMP MINOPTLENGTH(6)` and miss under plain `OMF2`, remaining open mixed-build exceptions (`LX51` does not size-sort `OBJECTADVANCED` modules).

### Additional and Undocumented `C51` Directives

Swept on `0x7186` (all `c51_cm_dirlist.html` controls plus undocumented table tokens in `C51.exe`):
- `CODEPACK(n)` (undocumented, range 3..254, 0 rejected): compile-side minimum extracted run length (twin of `LX51`'s `MINOPTLENGTH`). One-way lever: raising it suppresses extraction (a 26-byte 3-site run lifts at 3..24, not at 48/128), lowering it below default changes nothing and never enables 1-site extraction.
- `OPTLIMIT(n)` (undocumented, 1..255, 0 rejected): `OPTLIMIT(1)` degrades optimization (+84 B); 32 and 255 have no effect.
- `ACALLOPT` (undocumented; no `NOACALLOPT`): -8 B. `NOREGPARMS`: +10 B. `ROM(COMPACT)`: -2 B. `STUBS`: +8 B (emits `LCALL ?C?FENTRY` / `LJMP ?C?FEXIT`, absent from firmware).
- No byte effect: `NOAREGS`, `ONEREGBANK`, `DEBUG`, `OBJECTEXTEND`, `NOAMAKE`, `ORDER`, `INTPROMOTE`, `NOINTPROMOTE`, `FIXXC800`, `XCROM`, `ROM(LARGE)`, `VARBANKING`, `NOINTVECTOR`, `FARWARNING`, `NOFIXPOP`, `ECO51`, `CHKXCH`, `PTREE`, `TRIPLES`.

### `LX51` Linker Code Packing Levels (`OBJECTADVANCED`)

| `OPTIMIZE` level | `LX51` action |
|---|---|
| 0..7 | `AJMP`/`ACALL` maximizing (rearranges code segments for short calls/jumps) |
| 8 | Reuse of common entry code across calls to one function |
| 9 | Program-wide common block subroutines (`?L?COMxxxx`) |
| 10 | Code rearrangement to expose longer recurring sequences |
| 11 | Reuse of common exit code |

`MINOPTLENGTH(n)` rejects `n <= 5`; 6 is the smallest accepted value.

## 3. Optimization and Codegen Rules

### Block Extraction Threshold (`OPTIMIZE(8)` vs `OPTIMIZE(9)`)

- Common-block extraction (`ComNNNN` / `L?nnnn`) is strictly off at `OPTIMIZE(0..8)` and on at `OPTIMIZE(9..11)` (identical across 9, 10, 11 and across `SPEED`/`SIZE`).
- Hard minimum extracted entry size: **6 bytes** (4--5 byte tails never qualify).
- Break-even formula: for a run of `L` bytes (excluding `RET`) at `n` sites, inline costs `L * n` and lifted costs `(L + 1) + 3 * n`, saving `(L - 3) * n - L - 1`. Extraction triggers at **saving >= 2** (not at 1 or 0):
  - `body + RET` = 7 or 9 bytes: lifts at 3 sites.
  - `body + RET` = 11 or 13 bytes: lifts at 2 sites.
  - Exception: 7-byte `0x320C` (`e0 f9 a3 e0 fa a3 e0 22`, ending with live `A`) stays inline at 3 sites and lifts at 5 sites in standalone probes (specific cause unisolated).
- **Expression-keyed, not byte-keyed:** Identical instruction bytes from a `volatile xdata` pointer vs a plain `xdata` pointer are cut as two separate blocks. Partner/prop code must match volatility.

### Jump-Width and `CJNE` vs `XRL+JNZ` Thresholds

- **Jump width (`OMF51`):** `C51` selects `SJMP` vs `LJMP` against the crossed region's **pre-extraction** byte size and never revisits after lifting. Measured over 3503 corpus jumps: 2221 `SJMP`s (max pre-extraction window 128 B, with 4 at 128) and 811 non-table `LJMP`s (all > 127 B; 464 switch-table `LJMP`s are structural). `OMF2` resolves this to match the firmware.
- **`CJNE A,#imm,rel` (3 B, 2 cycles) vs `XRL A,#imm; JNZ rel` (4 B, 3 cycles):** Independent of `OMF2` and not purely byte-budget driven. In a growing `if` probe it flips between 13 and 14 statements (pre-extraction 71 vs 76 B, final size ~29 B on both sides). In `0x4DD6` it also depends on body content: ending with `XBYTE[0xF12A] = 7` emits `CJNE` (523 B), whereas storing an `int` variable (`XBYTE[0xF12A] = burst` 518 B or `= pkt` 513 B) emits `XRL` despite being shorter, at both `OPTIMIZE(8)` and `OPTIMIZE(9)`. Condition spellings (`== 3`, `3 ==`, `switch`, `!= 3`) normalize identically.

### Tail-Call Folds, `else if`, and `switch` Idioms

- **Tail-call fold:** `LCALL x; RET` folds to `LJMP x` at `OPTIMIZE >= 8`, blocked when `RET` is a branch target (e.g., call inside final `if`/`else` arm). Under `V9.56`, an explicit trailing `return;` puts a label on `RET` that prevents folding (`0xC888`), whereas `V9.59+` drop the label.
- **Lone `LJMP` to a 2-byte epilogue:** An arm ending in `LJMP` to a 2-byte epilogue (e.g. `SETB C; RET` at `0x379E` in `0x344B`) indicates an `else if` chain over a single trailing return, not independent early returns (which emit the 2 bytes inline).
- **Small `switch` case order:** Compiles to a `DEC A; JZ` chain where the **first case written in source** falls through (emitted first), and remaining cases are tested in ascending value order. Writing `default:` first makes `default` the fall-through arm (`0xE500`, `0xE7F3`); `case 1:` first makes `case 1` fall through (`0xE8D4`, `0xD45F`).
- **Switch dispatch table vs `?C?CCASE`:** `OPTIMIZE(9,SPEED)` emits dense jump tables; `OPTIMIZE(9,SIZE)` dispatches through `?C?CCASE` (`0x7501`).
- **Shared switch `RET` epilogue:** Under `V9.56` at `OPTIMIZE(9)` (or 8 without jump table), assigning each arm to a named local in `R7` produces `MOV R7,#k; SJMP ret` (`0xC92F`, `0xE500`); `V9.59+` thread `RET` into every arm at `OPTIMIZE >= 8`.
- **Unsigned `> 0` vs `!= 0`:** `> 0` on `unsigned char` emits `SETB CY; SUBB A,#0; JC`; `!= 0` emits `JZ`.
- **Left-to-right operand order:** Controls `MUL` operand feeding (`slot * 0x10 + 0xC800 + REGBASE` vs `0xC800 + REGBASE + slot * 0x10`).

### 0/1 Materialization and Preset Scheduling

- Under `OMF51`, `C51` emits `CLR A; MOV Rn,A` whenever `A` is free and `MOV Rn,#00H` only when `A` holds a live value; once `Rn` is known zero, it emits `INC Rn` instead of `MOV Rn,#01H`.
- Statement order `t = 0; if (v) t = 1;` puts preset before load (`CLR A / MOV Rn,A / ... / INC Rn`), while ternary `v ? 1 : 0` puts load before preset but lowers as jump-around (`Jcc +4 / MOV Rn,#1 / SJMP +2 / MOV Rn,#0`). Under `OMF2` (and `OBJECTADVANCED`), `C51` emits the firmware's `MOV Rn,#0 / Jcc +2 / MOV Rn,#1`.
- **Argument register steering:** A boolean argument lands in `R3` vs `R7` depending on whether a sibling argument needs `A` (`f3(0xF038, w, v != 0)` with `w` in `xdata` uses `R3`; constant mask 2 uses `R7`).
- **Wide-temporary round trip (`MOV R4,A; MOV A,R4`):** Only a `long` temporary puts its MSB in `R4` with no copy (`char` forwards `A`; `int` lands in `R6`/`R7` and costs a 2-byte copy to `R4`/`R5`).

### `NULL` Pointer Cast and `long` Comparisons

- **Generic pointer null test (3 bytes: memory type + 2-byte offset):**
  - `if (p != 0)` tests only the 2-byte offset (`INC DPTR / MOVX / MOV R2,A / INC DPTR / MOVX / ORL A,R2`).
  - `if (p != (unsigned char *)0)` (also `(void *)0`, `(unsigned char *)0L`) tests all 3 bytes including type byte (`MOVX / MOV R3,A / INC DPTR / MOVX / MOV R2,A / INC DPTR / MOVX / ORL A,R2 / ORL A,R3`). A null in a variable uses 3-way `XRL`.
  - Side effect on block cuts: the 3-byte cast leaves the loaded byte in `A` instead of `R1`, ending a generic pointer load run 1 instruction earlier (`0x3B73` 8 B ending `MOVX A,@DPTR / RET` vs 9 B ending `MOV R1,A / RET`).
- **`long` truth test:** `if (neg != 0)` is NOT equivalent to `if (neg)` -- explicit `!= 0` forces a full 4-byte compare (`0xB7B6`: 109 -> 146 B).

### Register Allocation, Reservation, Dead Locals, and ABI

- **Calling convention:** Parameters pass in `R1`..`R7`, never in `A`, `B`, or `DPTR`. Any entry consuming `A`, `B`, or `DPTR` live-in cannot be a C function.
- **Named `char` locals:** Allocated strictly descending from `R7` (`R7`, `R6`, `R5`, ...) in order of first assignment. Reaching `R1`/`R2` requires 5+ live register locals. Extra `char` locals spill to `DATA` rather than taking `R4`/`R5` to push an `int` pair up.
- **`long` reservation:** Any `long` in scope reserves `R4..R7` while live (`R4` MSB .. `R7` LSB).
- **`R3` reservation:** `C51` never allocates a local to `R3` in a function that calls a 3-argument routine; only an expression evaluated directly as the 3rd argument lands in `R3`.
- **`int` register pairs:** Full-int pairs allocate in order `R4/R5`, then `R6/R7`, then `R2/R3` by first assignment. Exception: a named `int` local whose only reader is a narrowing cast feeding a `switch` (`switch ((unsigned int)(unsigned char)(len >> 8))`) coalesces with the switch materialization into `R6/R7`.
- **Dead `int` locals:** `C51` does NOT eliminate a dead `int` local -- it spills to `DATA` and never receives a register pair. A register pair is materialized only for a reader (which also converts constant-folded `CLR A` high-byte switch tests into `MOV A,R6`).
- **Struct copy (`?C?COPY`) load order:** `R0`, `R4`, `R5`, `R3`, `R2`, `R1`, `R6`, `R7`.

### Mask Placement, Named Arrays vs String Literals, Source Order, and Redundant Stores

- **Cast vs mask boundary:** `v = (unsigned char)(s >> 14) & 3` leaves the masked byte live in `A` (omitting `MOV R7,A`), whereas `v = (unsigned char)((s >> 14) & 3)` emits `MOV R7,A`, allowing shift-and-mask blocks (`0x394C`, `0x38AB`) to absorb `MOV R7,A` (or shift tie-breaks between adjacent blocks like `0x6153`/`0x37A0`).
- **Named `code` array vs string literal:** `code char s[] = __DATE__; s[1]` folds the constant index (`MOV DPTR,#s+01H`, 5 B -- below the 6-byte extraction minimum). Indexing the literal directly (`__DATE__[1]`) does not fold (`MOV DPTR,#?SC_0 / INC DPTR`, 6 B), crossing the 6-byte extraction threshold (reproducing `main` `0x53A3` and its 5 `Com` blocks `0xD182`, `0xD1A5`, `0xD1AF`, `0xD1B6`, `0xD1BD`).
- **Source order and competing folds:** Equal-saving block ties break by function order in the file (`0x6F23` vs `0x1B03` selecting `0x32DE` vs `0x3061`; `0xDADD`/`0xD747`/`0xD783` assigning `MOV DPTR,#mask` to the first-written). In `0xD020`/`0xC088`, two folds compete for opposite positions (the D2 widen tail goes to the first two readers; the v-store `DPTR` fold goes to the last). Moving any function renumbers all subsequent `L?` labels.
- **Redundant store elision:** `V9.60.7.0` drops repeated register stores when it tracks a constant across `?C?` library calls (`0x73DB` `MOV R1,A`, kept by `V9.56`) or when a low byte arrives in `A` from a helper (`0xED62` drops `MOV R5,A`; contrast `while (search.idx < search.start + 3)`, where widening an `xdata` byte preserves `MOV R5,A`).
- **Sweep methodology:** Axes exhausted independently (`C51VER` alone, source forms alone) must still be tested as a product (`C51VER(956)` x source form closed `0xC888` and `0xC92F`). Directive sweeps (240 cells = 3 models x 10 `OPTIMIZE` x `OMF2` x 4 builds) must explicitly verify and report that all cells produced a build.

## 4. Partner Rules, Single-Site Outlining, and `Com` Segment Simulation

### Partner and Site-Count Rules

- **Distinct-offset partners:** A shared prefix splits only when a partner diverges at the target cut point (e.g., `ctx[0x9E]`/`ctx[0xA1]` splitting `ctx[0xE4]` into 2 blocks; offsets `0x70`/`0x05`/`0x31` splitting `0x3BAB` and `0x3BCD`).
- **Third-site rule:** `C51` gives the **first two** sites of a run a wide `Com` entry absorbing preceding site-specific `MOV DPTR,#imm` / `MOV Rn,#imm`. From the **third site** onward, `C51` emits that immediate inline at the call site and splits the run into two entries separated by `RET` (`0x557B`, `0x570E`, `0x5717`, `0x558A`).
- **Removing a site is symmetric to adding one:** Removing a competing `?C?COPY` site in `cta_block_filter` closed `0x344B`; removing `edid_patch_image`'s moved `0x1528`. Filling a module with real members is non-monotonic because each new site shifts extraction ties.
- **Stand-in construction rules:**
  1. Use constants different from the target row so `C51` does not widen the block.
  2. Do not make a trailing store the stand-in's last statement (otherwise it emits `LJMP ?C?xSTOPTR` inline instead of `LCALL`, which inside a block folds `LCALL; RET` into `LJMP`).
  3. Make locals cross a call so they spill to `MOVX` rather than staying in registers.
  4. Site-specific `MOV DPTR,#imm` remains at the call site, outside the lifted body.
  5. `LCALL` vs `LJMP` inside a block depends on whether the block continues into another entry (`0x2807` -> `0x280D`, `0x3848` -> `0x3850`).
  6. Passing a generic pointer as a parameter suppresses the 3-byte pointer load so the cut lands at the offset load; testing two offsets on the same pointers causes `C51` to lift the pointer load instead.

### Single-Site Outlining Explained

A census of sole-reference `RET`-ending runs in the image found 157 runs (3989 B):
- 127 runs (3609 B, median 19 B) have ABI-clean entry state and are ordinary once-called `static` functions (`C51` never inlines).
- 28 runs (348 B, size 7--49 B, median 11 B) enter with `A`, `B`, or `DPTR` live-in. They sit interleaved inside shared `Com` pools (median 29 B from the nearest shared block, 27 of 28 within 128 B, vs median 11052 B from their sole caller; `0x2000`..`0x3FFF` holds 463 entries in 6897 B, mean 14.9 B vs 55 B outside).

**Mechanism:** `C51` counts sites at compile time, and `LX51` (`REMOVEUNUSED`) later strips unreferenced module functions while keeping the `Com` segment called by surviving functions. A single-caller non-ABI run in the linked image is a normal 2+-site `Com` block whose partner function was dead-stripped at link time (verified by closing `0xB88F` and `0x7501` with partner functions).

### Exact `Com` Segment Algorithm

Replaying `C51 V9.56`/`V9.60.7.0`'s `OPTIMIZE(9)` block pass from an `OPTIMIZE(8)` base reproduces 20 of 29 modules line-for-line including label numbers (90.4%, 3906/4320 lines), 479 of 487 test toys, and 23 of 68 holdout files (88.4%).

- **Base input:** `OPTIMIZE(8)` listing (which already has tail merging and tail calls) with `O8`'s entry-code `L?` pseudo-functions expanded back inline using `O7`'s argument load order.
- **Atomic units and symbol identity:**
  - `SYMBOLS` distinguishes same-named locals in different functions (`MOV DPTR,#num` in two functions are distinct operands).
  - `MOV Rx,#HIGH s / MOV Ry,#LOW s` is atomic (hoisted together, never split).
  - `sbit` (`ABSBIT`) read `MOV C,sbit / CLR A / RLC A / MOV Rn,A` fuses `RLC A` + `MOV Rn,A` (no entry at `MOV Rn,A`; `bit` variables allow the entry; entry at `RLC A` exists when no register load follows).
  - A callee has known register usage if it has a `REGFILE` entry or is defined earlier in the same file with all callees known.
- **Run boundaries:** Matched backward from the end, maximal. Forbidden inside a run: branches, labels (may start at a label), `PUSH`/`POP`/`RETI`, `SP` writes, calls with inline data (`?C?LSTKXDATA`+`DB`, `?C?CCASE`), and calls to `L?` blocks. `RET`/`LJMP` allowed only as the final unit. In-function blocks may start with a call to an unknown function (`hdmi_input L?0424`).
- **Periodic runs:** When two occurrences overlap, `C51` also tests trimming the run to the inter-occurrence distance (keeping the end) so consecutive copies become two full sites (`mjpeg L?0020`).
- **Saving and occurrence rules:**
  - Saving = `sum(m - 3) - cost`, where `m` is site bytes excluding `RET`; `cost = c` if run ends in `RET`/`LJMP`, `c + 1` otherwise (including when a final `LCALL` folds to `LJMP`), and `c - 3` for entry code. Every entry must be `>= 6` bytes; block created at saving `>= 2` (4--5 byte tails do not count).
  - Tails inside a full occurrence count (including at its head); mutually overlapping tails count once (longest first); a full occurrence starting `< 6` bytes after an overlapping one does not count as an extra site (`>= 6` bytes does).
  - **Tail extension law:** A longer candidate extending a shorter block by `x` bytes across `n` sites beats the shorter block (whose inner tail/moved-load size is `k`) iff `(n - 1) * x > n * (k - 3)`; ties go to the shorter block.
- **Creation order and labels:** Greatest saving first; ties break `Com` block > in-function block / entry code > earliest first full site. Emitted in creation order. The first two non-overlapping full sites take the first label, remaining full sites share the next, and each tail offset gets one label in offset order. `Com` takes its label number from the shared counter when its first block is created.
- **In-function blocks:** Runs containing a call to an unknown function count sites only in that function, replace only the first two non-overlapping sites, park after that function, and end `LCALL + RET`.
- **Entry code:** A run ending in a call to a same-file function can become one `L?` pseudo-function immediately before it, scored `(n - 1)(c - 3)` + tails.
- **Reordered pairs:** Two consecutive sites in file order whose backward match stops at different-constant loads of the same register hoist both loads (one hoist/site); only that pair is rewritten while other sites take plain tails. If the pair overlaps, the second site moves to the next non-overlapping full site.
- **Moved loads:** When sites differ from an exact block in one load (`MOV X,#imm`, `CLR A`, or `MOV` into `A`/`Rn` from a register or direct byte), the block's load moves up for the first such site in file order (which enters below it). All such sites count (valued at bytes below their load); only the first gets the entry; sites inside a full occurrence count without moving anything. Skipped if cutting off tails loses more than gained. (Open simulator nuance: `C51` can move a load 7--12 units past up to 4 `MOVX` reads and move 2 loads for one site; a few exact-saving ties on hoisted/reordered loads still diverge in 8 of 29 modules.)
- **Parameter spill:** Tail entries never reach back into function-header parameter-spill code; full sites may span it.

## 5. Whole-Image Structure, Non-C Regions, RAM Layout, and Module Partition

### Image Byte Breakdown (`ms2131_code.bin`, 63287 Bytes)

`at51 base` confirms base `0x00` (806 post-`RET` target hits vs 123 at `-0x07` and 85 at `+0x07`).

| Region | Address / span | Bytes | Contents |
|---|---|---:|---|
| Vendor code | 1385 inventory entries minus library | 54970 | Target C + startup/init code (denominator for `PROVEN`) |
| Keil runtime library | `0x0C5E..0x1527` (excl. `0x0C5E..0x0D2D` 208 B vendor code) + `0xD250` (`?C?SLDIV`) + `0xEFF4` (`_ABS`) | 2319 | 64 `?C*` routines (`at51 libfind` against `C51L.LIB`, 62 unique + 4 short ambiguous load helpers); **zero `?C?F*` float routines** |
| USB descriptors & strings | `0x001E..0x0C5D` | 3136 | `"Dec 16 2023"` (`__DATE__`), `"HDMI TO USB"`, HS config (`0x0276`, 1198 B, 5 IFs, 500 mA, MJPEG before YUY2), SS config (`0x0746`, 1304 B, 5 IFs, 128 mA, EP companions, YUY2 before MJPEG); IAD 0,2 Video (11 MJPEG + 11 YUY2 frames `59555932...`, 1920x1080@50..640x480@60, EP 83 bulk 512 B HS / 1024 B burst 16 SS), IAD 2,2 Audio (IF3 alt 1, EP 82 iso 192 B int 4), HID (IF4, EP 84 int 64 B int 16) |
| `?C_INITSEG` | `0x2A59..0x2F64` | 1292 | 112 records, 979 initialized bytes (USB 2.0 `0x1BE7` `bcdDevice 0x2100` ep0 64 & USB 3.2 `0x1BF9` `bcdUSB 0x0320` `bcdDevice 0x3100` ep0 512, VID `0x345F` PID `0x2131`, `"MACROSILICON"` `0x1C5D`, `"USB3 Video"` `0x1C0B`, `"USB2 Video"` `0x1C21`, `"USB3 Digital..."` `0x1C37`, `"USB2 Digital..."` `0x1C77`, serials `"20210623"` `0x1BC3` and `"20210621"` `0x1BD5`) |
| `INIT.A51` bit table | `0xA7F5..0xA7FC` | 8 | `01 02 04 08 10 20 40 80` |
| Tail padding | `0xF119` | 1 | Lone `RET` / pad |
| Tail lookup tables | `0xF11E..0xF73A` | 1561 | `0xF11E..0xF31D` (512 B): 4 Annex K JPEG luma+chroma tables (`0xF11E` q=75, `0xF19E` q=55, `0xF21E` q=35, `0xF29E` q=25, 64+64 B each); `0xF31E..0xF49D` (384 B): audio rates (48/32/12/8 kHz) & dividers; `0xF49E..0xF5DD` (320 B): high-entropy block (7.13 bits/B, size of 40x56-bit HDCP 1.x keys + KSV, never extracted or published); `0xF5DE..0xF73A` (349 B): mostly zero (2.57 bits/B) |

### Unmodified Keil Startup and Init Assembly (`A51.EXE`)

Assembled unmodified from Keil `C51/LIB/STARTUP.A51` and `INIT.A51` (requires `GEN` control so macro-expanded loop bytes appear in the listing; `A51` marks fixups with `F` and resets offsets to `0000` per segment):
- `0x0000` (3 B): `STARTUP.A51` `?C_STARTUP` (`LJMP STARTUP1`).
- `0xA7B6` (12 B): `STARTUP.A51` `STARTUP1` (`MOV R0,#7FH / CLR A / MOV @R0,A / DJNZ R0 / MOV SP,#4BH / LJMP 0xA7FD` -> `IDATALEN = 0x80`, `XDATALEN = 0`, `PDATALEN = 0`, `?STACK = 0x4C`).
- `0xA7C2` (128 B): `INIT.A51` `INITEND` (`LJMP main`) and `?C_START` table walker at `0xA7FD` (`MOV DPTR,#0x2A59`).

`?C_INITSEG` record encoding (verified against `INIT.A51` and `at51 kinit -o 0x2a59`):
- Header byte `T` (0 terminates): `T & 0xC0` selects space (`0x00` `idata`, `0x40` `xdata`, `0x80` `pdata`, `0xC0` `bit`); `T & 0x20` selects 16-bit count `((T & 0x1F) << 8) + next_byte`.
- `idata`/`pdata`: 1-byte address + `count` bytes; `xdata`: 2-byte big-endian address + `count` bytes.
- `bit`: 1 descriptor byte per bit: bit 7 = value, bits `2:0` = bit index, byte address = `0x20 + ((d >> 3) & 0x0F)`.

### RAM Layout, Overlay Constraints, and Per-Module Segment Placement

- **XDATA address space:** Cleanly split between variables (`0x0000`..`0x26FF`, 518 distinct variables reached via direct `MOV DPTR,#imm` by 626/1385 functions) and MMIO registers (`0xD000`+ and `0xF000`+), with nothing between.
- **`?C_INITSEG` link-order runs** (each run is one module's contiguous XDATA block in link order): `0x194A`..`0x1C9D`, `0x2000`..`0x268F`, `idata 0x23`..`0x2F`, `0x118F`..`0x1340`, `0x10C0`..`0x1178`, `0x0000`..`0x0008`.
- **XDATA gap clustering (`--gap 32`):** 25 regions; cohesive examples include `0000-0020` (27 vars, 97 funcs, 98% conf), `00D5-00FF` (90%), `1008-11AB` (92%), `12A2-12BB` (92%), `12F4-1345` (97%), `1B72-1B92` (98%), `22B3-22EE` (91%), `23F1-240A` (80%). Independently rediscovered the `0x3AC7` HD TX module (`0x1027`..`0x1030`, 90% filled).
- **Per-function code segments:** `C51` emits one segment per function (`?PR?FUNC?MOD`, each starting at listing offset `0000`). The linker places function segments independently, so functions of one module need not be contiguous in ROM.
- **Whole-program overlay dependency:** `C51` marks function-local `?XD?FUNC?MOD` segments overlayable; `LX51` allocates their addresses from the whole-program call graph. Linking a single module (`r100_g2.c`, 6 pinned functions, 871 B) matches `52/52` unmasked bytes for `_read32` (`0xDBB4`, no overlaid locals) but only `445/871` (51.1%) overall even with `CLASSES(XDATA(1AF6-))`.
- **Public symbol collisions:** Marking private file-scope variables `static` changes only PUBLIC records with zero codegen change (`68/68` rows byte-identical in `unit_g00.c`) and eliminates `ERROR L104: MULTIPLE PUBLIC DEFINITIONS` (originally 1005 colliding generic names like `i`, `v`, `flags` across 295 of 364 files).

### Module Partition Constraints and Map

Four independent constraint systems govern the translation-unit partition:

1. **Duplicated common blocks:** Because `C51` extracts once per module, callers of the same copy share a module (positive) and callers of two copies of the same body belong to different modules (negative). Example: the 12-byte `?C?LLDXDATA` body (`E0 FC A3 E0 FD A3 E0 FE A3 E0 FF 22`) appears 11 times (`0x145A`, `0x32E7`, `0x37DB`, `0x3B27`, `0x47DD`, `0x5268`, `0x8E0B`, `0xA4D0`, `0xA606`, `0xDD67`, `0xEE53`, with 0--17 callers each). Across 1099 4--40 B `RET`-ending targets (1025 distinct bodies), 41 bodies have 2+ copies (115 copies, 785 call sites). Checking positive-merged groups against 172 negative constraints passes 165/172; the 7 exceptions are duplicated source modules (`_delay_units` `0xEC03`/`0xEC19`, `0xA9A3`/`0xA9CE`, `0xDE9E`/`0xDECD`, `0x4FD4`/`0x4FDF`). Corroborated against XDATA clusters: 42% of copies have all callers in one XDATA region (4.7x the 9% random baseline; mean 76% vs 59%).
2. **Contiguous per-module XDATA blocks** (`?C_INITSEG` and XDATA gap clustering).
3. **Overrun claims:** 56 contiguous runs (1083 B) where a compiled `ComNNNN` segment spans adjacent inventory entries.
4. **Load-bearing stand-in constraints:** Each required stand-in asserts that another function in that module contains the same expression.

**Partition validation:** Compiling a candidate module and verifying every `ComNNNN` entry against its firmware offset checks the partition. Zero offset deficit reproduces an entire vendor `Com` segment (`Com0018`: 144 B, 14 entries `0xA601..0xA686`; `Com001F`: 14 B, 4 entries `0xD38E`); nonzero deficit measures missing block bytes exactly (e.g., `-0x15` = 21 B for `0xA659` + `0xA662`). Note: consolidating functions into a unit can reduce per-row *literal* proven bytes (12 of 52 rows lost 1--20 literal bytes) when absolute XDATA addresses become relocatable file-scope symbols.

**Full partition map (validated on 22 toy links):** 1311 functions assigned to 120 modules (29 `Com`-owning modules + 91 `Com`-less modules), reducing partition rule violations from 1048 (across 365 ad-hoc files) to 7. Largest `Com` module: `0x254B` (1294 B, 147 entries, USB stream/endpoint functions, `LARGE OPTIMIZE(9,SPEED)`). Remaining partition anomalies: `0xE3BA` (41 B lifted runs), `M_D70B` (two pool segments `0xD70B` and `0xE8B5`), and the 5 `OBJECTADVANCED` rows (`0x7626`, `0xE9AB`, `0xEB42`, `0xEE9C`, `0xEFE8`).

## 6. Oracle Mechanics, Evidence Accounting, and Naming as Proof

### Strict Per-Operand Masking and Blind Spots

- **Per-operand masking (`tools/c51match`, `c51mask.py`):** Masking is decided per operand rather than per listing line, preventing `#00H` literal forgery (`MOV direct,#0` matching `0xFF` SFR writes). Function body extraction is anchored strictly inside generated code (never matching comments).
- **Overrun rule:** `addr + built_length` must land on an inventory entry start, or the row is refused before byte comparison.
- **`#HIGH`/`#LOW` fixups:** Both present as 1-byte zero fixups in listings; image builders must inspect the operand prefix rather than writing the low byte for both.
- **Pinned-stub link oracle (`tools/c51pack` for `OBJECTADVANCED`):** Pins known manifest callees via `SEGMENTS(?PR?_NAME?STUBS(C:0XADDR))` (reading exact mangled segment names from listings rather than guessing `_` prefixes), compares operands aimed at pinned segments, handles `ADD A,#LOW`/`ADDC A,#HIGH` pairs, and distinguishes `MOV DPTR,#imm16` CODE vs XDATA space by following consumer (`MOVC` vs `MOVX`).
- **Call resolution (`tools/c51match`):** Recovers masked `0x02`/`0x12` (`LJMP`/`LCALL`) operands in three ways without failing unresolved rows:
  1. Unique manifest symbol lookup (preserving C51's leading `_` distinction).
  2. Intra-function `?Cnnnn`/`L?nnnn` offset calculation.
  3. Target-body content check against firmware bytes at the call target (handles multi-copy `?C?` helpers and `L?nnnn` blocks, covering 78% of call sites; must still run when name lookup mismatches).
- **Masked-operand blind spots caught by independent cross-checks:**
  - *Wrong runtime calls:* Masking call targets allowed 5 runtime mismatches to pass byte matching (`0x4989` `?C?ULDIV` vs `?C?SLDIV`, fixed by `480000000UL` -> `480000000L`; `0x2745` `?C?LSTXDATA` vs `?C?CLDOPTR`; `0x28D2` `?C?CLDOPTR` vs `?C?CSTOPTR`; `0x3D43` `?C?ILDOPTR` vs `?C?CLDOPTR`; `0x3848` `?C?LLDPDATA0` vs `?C?LSHL` -- a 5/8-byte masked-immediate + masked-call coincidence). All 5 were fixed to `masked=none`.
  - *Duplicate claims:* Catches one compiled body claiming multiple firmware addresses that differ in call target or XDATA object.
  - *XDATA address consistency:* Grouping masked `MOV DPTR,#sym` sites by `(file, function, name)` confirms 414 multi-site variable names across 1715 sites (3430 masked bytes, only 1 duplicated-module disagreement). Reported separately; never added to `PROVEN`.
  - *Per-module directive contradictions:* Compiling multi-directive ad-hoc files once per file showed 33 `LARGE`/`SMALL` conflicts and 37 `OPTIMIZE(9)` straddles (289/414 rows surviving single-compile; mostly batch containers, only 6 module files / 993 B).

### Evidence Ceiling and Masked-Byte Breakdown

At 1261/1261 matched rows (`nonmatching.tsv` empty), `PROVEN` reached `47686 / 54970` (86.75%), and call-target naming raised it to `48034 / 54970` (87.38%; 87.40% after propagation) without changing a single emitted byte.

Breakdown of the 6826 masked bytes remaining after call resolution (pre-resolution total 14423, with 7597 call-address bytes already proven):

| Masked operand class | Bytes | Share | How to resolve |
|---|---:|---:|---|
| `MOV DPTR,#imm16` (object address) | 4544 | 66.6% | Whole-program link |
| Code address (`LCALL`/`LJMP`) | 1109 | 16.2% | Call-target naming (raises per-function ceiling to ~89.4%) |
| Direct or bit address | 548 | 8.0% | Whole-program link |
| Plain immediate | 436 | 6.4% | Link / `#HIGH`/`#LOW` resolution |
| Desynchronized walk (opcode/data) | 145 | 2.1% | Data/table boundary tracking |
| Relative branch offset | 44 | 0.6% | Mask refinement / data boundary |

Three proof tiers:
1. **Per-function matching + naming:** ~87.4% achieved, ~89.4% ceiling.
2. **Per-module link:** 100% unmasked only for functions with no overlaid locals (`_read32` `0xDBB4`).
3. **Whole-program link:** Required for the final ~10--13% (overlay slot assignment of `?XD?FUNC?MOD`).

### Build Performance Note

Keeping `wineserver` resident reduces `C51` compile latency 23x (`4.6 s` -> `0.20 s` per compile). When invoking `tools/c51` from Python, redirect `stdout`/`stderr` to `subprocess.DEVNULL` instead of `capture_output=True`, or the resident `wineserver` inherits the pipes and stalls each call until idle timeout.
