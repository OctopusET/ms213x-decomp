# MS2130S Matching Reconstruction

Keil C51 banked source for MS2130S firmware target `b30s` (`roms/b30s.bin`, V3a
98,356 B, build stamp `Aug 26 2025`, USB PID `0x2132`, no HDMI TX loop-out, 75
interbank slots / 0 nulls).

Requires a commercial Keil C51 license under Wine (`C51_952.exe` V9.52.0.0 via
`C51VER(952)` on all 43 `.c` modules; `LX51_952.exe` V4.66.1.0 with
`OBJECTADVANCED`, `BANKAREA(0x8000,0xFFFF)`, and `REMOVEUNUSED`). The 2 KiB
evaluation edition cannot build or link banked images.

## Status

Verified at pre-LCP + fixed-region equivalence:

- Per-function oracle (`tools/c51rows --target b30s --jobs 1`, `tools/s8place
  b30s --check`): 440/440 live manifest rows match pre-LCP (`413 EXACT, 27 WEAK,
  0 MISS, 0 RELOC, 0 CONST, 0 diffs=`); `nonmatching.tsv` is empty.
- Zero placeholders, zero synthetic stubs, and zero CODE/CONST/DATA/BIT pins:
  `targets/b30s/anchors.txt` holds 4 XDATA anchors (`0x101D`, `0x1123`,
  `0x118E`, `0x1FC0`) and `L15KEEP` only, plus `path_mode_reg _at_ 0x1F00` in
  `hdmi_input.c` (`?XD?HDMI_INPUT` 717 B at `0x1B50..0x1E1C` and `_XDATA_GROUP_`
  187 B at `0x1E1D..0x1ED7` land by LX51 first-fit without pins).
- Fixed regions and runtime exact: `C:02BC..2394` (8,409 B: Block A `?CO?MAIN`
  3,610 B, `?C?LIB_CODE` 2,238 B, `?C_INITSEG` 1,406 B, `_ABS` 12 B, CONST
  1,143 B) 0 diffs; `?C?SLDIV` (`C:00AD..00F0`, 68 B) 0 diffs; `C51L.LIB` 62/62
  (`0` `C51S.LIB`; 67 rows / 2,318 B in `targets/b30s/meta/00-library.tsv`);
  `SP=0x4B` (`?STACK=0x4C`), `?B_CURRENTBANK=0x1A`; `data=74.4 xdata=8137
  const=1143 code=54808`.
- Data, init, and bank table exact: 138/138 `?C_INITSEG` records equal at exact
  image address; `s8datacheck` 402 binds (172 equal, 23 code, 207 absent, 0
  contradictions); 75/75 interbank slots exact (0 nulls); `s8modcheck` 47
  objects, 643 members, 0 violations, 0 warnings.
- Provenance (`origin.tsv` vs `src/ms2131s/`): `s8twin src/ms2130s src/ms2131s`
  0 drift (429 `same`, 23 `edited`, 6 `new` functions, 458 total: 440 live + 17
  verbatim `REMOVED BY THE LINKER` + uncalled `usb_hook_nop`; 1 edited copied
  header `usb.h`, 4 unchanged copied headers `dwc3.h`, `ms213x.h`, `video.h`,
  plus extracted `assets/<target>/hdcp_keys.h`).

Whole-image byte diff hits the same global pre-`REMOVEUNUSED` `LX51_952` code
packing wall as `b31s` (`differ = 45,842 B`: `C 20,821 B0 6,709 B1 18,312
window 0`; see [src/ms2131s/README.md](../ms2131s/README.md)).

## Layout

- `<object>.c` -- 43 MS2130S objects (`targets/b30s/groups.txt`, 47 total with
  `STARTUP.obj`, `L51_BANK.obj`, `INIT.obj`, `C51L.LIB`; COMMON 20, BANK0 2,
  BANK1 21). Functions follow `targets/b30s/members.tsv` order, initialized data
  follows `?C_INITSEG` order. `removed_callers.c` holds the outside caller for
  slot 4 (`dead_errdet_wrong_status`); `ram_118d.c`, `usb_globals.c`,
  `ram_1e85.c`, `ram_1e90.c`, `ram_1ea4.c`, `i2c_dly.c`, `uvc_controls.c`, and
  `ram_1e9b.c` are data-only; `ram_1e8c.c` (`out_timing_apply`) holds code.
- `<object>.reg` -- 2 REGFILE inputs (`reg_modify.reg`, `usb_uvc_stream.reg`)
- `ms213x.h`, `video.h`, `dwc3.h`, `usb.h` -- copies from `src/ms2131s/`
  (`usb.h` marked `edited` in `origin.tsv`)
- `ms213x_regs.h` -- generated via `tools/regheader --target b30s` from
  `data/regs/ms213xs-names.tsv`
- `manifest.tsv` -- 440 live rows (`C:`, `B0:`, `B1:`)
- `nonmatching.tsv` -- empty (header only)
- `origin.tsv` -- `b30s` function/header provenance relative to `src/ms2131s/`

## Build and Verify

Run Keil serially (`--jobs 1`, `C51JOBS=1`):

```sh
tools/s8link --target b30s --jobs 1
tools/s8place b30s                      # rebuild targets/b30s/00-place.tsv after edits
tools/s8place b30s --check
tools/s8cmp --target b30s --slots
tools/s8initcmp --target b30s
tools/s8datacheck --target b30s
tools/s8modcheck --target b30s
tools/c51rows --target b30s --jobs 1
tools/s8twin src/ms2130s src/ms2131s
tools/c51regaudit --target b30s
tools/s8image --roundtrip roms/b30s.bin
```

Single function check:

```sh
tools/s8match --target b30s <addr> <file.c> <func> <regfile|-> <directives...>
```

A manifest row requires `EXACT`, or `WEAK` without `diffs=`. `s8match` refuses a
stale place table: run `tools/s8place b30s` after any edit to a source, header,
`.reg`, or manifest.

## Rules

All rules from [src/README.md](../README.md) and
[src/ms2131s/README.md](../ms2131s/README.md) apply, plus:

- `src/ms2131s/` leads `src/ms2130s/`: copied functions remain token-equal to
  `src/ms2131s/` until marked `edited` in `origin.tsv` (`tools/s8twin
  src/ms2130s src/ms2131s`).
- No `#ifdef` for another chip.
