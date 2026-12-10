# MS2131S Matching Reconstruction

Keil C51 banked source for MS2131S firmware targets `b31s` (`roms/b31s.bin`,
V3a 98,356 B, build stamp `Jul 15 2025`) and `z6` (`MS2131S_ZNXC006`,
`roms/z6.bin`, V3b 116,736 B, build stamp `May 21 2026`, `Guermok` USB strings,
single 48 kHz UAC alt, built with `DEFINE(MS2131S_ZNXC006)`).

Requires a commercial Keil C51 license under Wine (`C51_952.exe` V9.52.0.0 via
`C51VER(952)` on 45 `.c` modules; `C51.exe` V9.60.7.0 on `hdmi_tx_ddc.c`;
`LX51_952.exe` V4.66.1.0 with `OBJECTADVANCED`, `BANKAREA(0x8000,0xFFFF)`, and
`REMOVEUNUSED`). The 2 KiB evaluation edition cannot build or link banked images.

## Status

### Target `b31s` (MS2131S V3a)

Verified at pre-LCP + fixed-region equivalence:

- Per-function oracle (`tools/progress --target b31s`): 530/530 live manifest
  rows match pre-LCP (`502 EXACT, 28 WEAK, 0 MISS, 0 diffs=`), 86.1% compared
  (59,177/68,693 B), `PROVEN 40,486/66,381 B` (60.99%; 61.22% ex-cs
  40,486/66,133 B). `nonmatching.tsv` holds 1 uncalled 1-byte `RET`
  (`main.c:usb_hook_nop` at `C:0009`).
- Zero placeholders and zero CODE/CONST/DATA pins (`targets/b31s/anchors.txt`
  holds 6 XDATA anchors and `L15KEEP` only).
- Fixed regions and runtime exact: `C:0343..2850` (9,486 B: Block A `?CO?MAIN`
  4,183 B, `?C?LIB_CODE` 2,250 B, `?C_INITSEG` 1,598 B, `_ABS` 12 B, CONST
  1,443 B) 0 diffs; `?C?SLDIV` (`C:00AD..00F0`, 68 B) 0 diffs; `C51L.LIB` 63/63
  (`0` `C51S.LIB`); `SP=0x4B`, `?B_CURRENTBANK=0x1F`.
- Data, init, and bank table exact: 168/168 `?C_INITSEG` records equal at exact
  image address; 194/194 RAM binds equal (482 binds, 0 contradictions); 102/102
  interbank slots exact (null slots 25, 34, 36 at `C:01C1`, `C:01EE`, `C:01F8`).
- Provenance (`origin.tsv`): 378 `same` / 91 `edited` / 132 `new` functions
  (601 total), 2 edited copied headers (`usb.h`, `video.h`), 3 unchanged copied
  headers (`ms213x.h`, `dwc3.h`, extracted `assets/<target>/hdcp_keys.h`), 70
  genuine vendor removed functions (0 synthetic stubs).

Whole-image byte diff stops at `differ = 58,432 B` (`C 22,003 B0 12,431 B1
23,388 window 610`) because `LX51_952` runs global linker code packing (LCP)
across all three banks before `REMOVEUNUSED` strips unreferenced vendor code.
More than 95% of removed vendor code leaves no binary trace (~203 B observable
vs ~10+ KiB removed), the MS7210 TX SDK is absent, and early-rank global LCP
coupling shifts hundreds of blocks across banks on 1-byte perturbations.

### Target `z6` (`MS2131S_ZNXC006`, V3b)

Built with `DEFINE(MS2131S_ZNXC006)` (`targets/z6/groups.txt`: 49 `.c` / 53
total objects, adding `osd_logo.c`, `osd_fill_b1.c`, and `i2c_dly.c`;
`manifest-z6.tsv`):

- OSD/Logo feature: `osd_logo.c` (`COMMON` + `D:` overflow) renders a 10 KiB
  4bpp 260x77 no-signal splash from flash `0x1A000..0x1C7FF` (V3b tail outside
  container checksums, packed by `tools/s8image --target z6`) via NV12/YUY2
  SDRAM blits; `osd_fill_b1.c` (BANK1, slot 85 `_osd_sdram_fill` at `B1:DD3B`)
  drives the `0xF120..0xF12A` 32-bit SDRAM solid-fill DMA engine;
  `lut_pad_spi_init_b1.c` adds slot 59 `_spi_flash_cfg_init` (`B1:DBBE`).
- Per-function oracle (`tools/c51rows --target z6 --jobs 1`, `tools/s8place z6
  --check`): 540/540 live rows matched (`511 EXACT, 28 WEAK, 1 STUB, 0 MISS, 0
  RELOC, 0 CONST, 0 diffs=`), 540 rows / 0 problems. The sole `STUB` row is
  `B1:97EC paged_word_window.c:_win_page_set` (`LJMP C:7F4C` into the
  LX51-deduplicated 11 B body shared with `osd_logo.c:_osd_win_page_set`,
  `evidence=11 span=14 masked=3`, 0 diffs). Because `tools/lib/target.py`
  `COUNTED` includes `EXACT` and `WEAK` only, `tools/progress --target z6`
  reports `539/540`.
- Zero placeholders, zero synthetic stubs, and zero CODE/CONST/BIT pins
  (`hdmi_input.c` defines `aksv_3c18_reg _at_ 0x3C18`).
- Fixed regions and runtime exact: `C:034D..2813` (9,415 B: Block A `?CO?MAIN`
  3,987 B, `?C?LIB_CODE` 2,301 B, `?C_INITSEG` 1,672 B, `_ABS` 12 B, CONST
  1,443 B) 0 diffs; `?C?SLDIV` (`C:00AD..00F0`, 68 B) 0 diffs; `C51L.LIB` 64/64
  (`0` `C51S.LIB`; 69 rows / 2,381 B in `targets/z6/meta/00-library.tsv`, adding
  `?C?CILDOPTR`); `SP=0x58` (`?STACK=0x59`), `?B_CURRENTBANK=0x1F`;
  `data=73.6 xdata=11266 const=1443 code=70450`.
- Data, init, bank table, and container: 104/104 interbank slots exact (null
  slots 25, 34, 36 at `C:01C1`, `C:01EE`, `C:01F8`; slot 59 `_spi_flash_cfg_init`,
  slot 85 `_osd_sdram_fill`); 178/178 `?C_INITSEG` records equal at exact image
  address; `s8datacheck --target z6` 499 binds (206 equal, 23 code, 270 absent,
  0 contradictions, 0 elsewhere); `s8modcheck --target z6` 53 objects, 792
  members, 0 violations, 0 warnings; `differ = 60,579 B` (`C 22,082 B0 12,081 B1
  24,036 window 2,380`, overflow `D:DFF3-E971`); `s8image --target z6` packs
  V3b 116,736 B (`0x18034..0x19FFF` `0xFF`, `0x1A000..0x1C7FF` 10 KiB tail
  `sha256 27563cab...`, `--roundtrip` equal).
- RAM anchors (`targets/z6/anchors.txt`): 6 XDATA anchors (`0x101D`, `0x1123`,
  `0x118D`, `0x1B50`, `0x1FC0`, `0x2000`) plus 4 DATA segment pins (`D:0x30`
  `?DT?UVC_CONTROLS`, `D:0x40` `?DT?RAM_118D`, `D:0x48` `?DT?HDMI_INPUT`,
  `D:0x4B` `?DT?MAIN`). The underlying variable addresses (`cur_format=0x30`,
  `link_retry=0x49`, `iso_mult=0x4B`) match across `ms2131`, `b30s`, `b31s`, and
  `z6`, while segment bases vary per image. In `z6`, these 4 islands split
  `0x24..0x4B` into holes of 12, 7, 7, and 1 B, so growing
  `?DT?HOUSEKEEPING_AND_TIMER0` from 11 to 13 B (`+2 B logo_tmr0`) forces it
  past `0x4B` to `0x4C..0x58` (`SP=0x58`) while LX51 first-fit places smaller
  segments in `0x24..0x2E`.

## Layout

- `<object>.c` -- 46 `b31s` objects (`targets/b31s/groups.txt`, 50 total with
  `STARTUP.obj`, `L51_BANK.obj`, `INIT.obj`, `C51L.LIB`); `z6` adds `osd_logo.c`,
  `osd_fill_b1.c`, and `i2c_dly.c` (49 `.c` / 53 total, `targets/z6/groups.txt`).
  Functions follow `members.tsv` order, initialized data follows `?C_INITSEG`
  order. `removed_callers.c` holds removed callers; `usb_globals.c`,
  `uvc_controls.c`, `i2c_dly.c`, and `ram_{118d,1e85,1e90,1e9b,1ea4}.c` are
  data-only; `ram_1c82.c` (LED chain) and `ram_1e8c.c` (`out_timing_apply`) hold
  code.
- `<object>.reg` -- 4 REGFILE inputs (`hdmi_input_regs.reg`, `hdmi_tx_ddc.reg`,
  `reg_modify.reg`, `usb_uvc_stream.reg`)
- `ms213x.h`, `video.h`, `dwc3.h`, `usb.h` -- copies from `src/ms2131/` (`usb.h`
  and `video.h` marked `edited` in `origin.tsv`)
- `ms213x_regs.h` -- generated via `tools/regheader --target b31s` from
  `data/regs/ms213xs-names.tsv`
- `manifest.tsv` -- 530 `b31s` live rows (`C:`, `B0:`, `B1:`)
- `manifest-z6.tsv` -- 540 `z6` live rows (`DEFINE(MS2131S_ZNXC006)`)
- `nonmatching.tsv` -- 1 row (`main.c:usb_hook_nop`, `C:0009`, 1 B uncalled `RET`)
- `origin.tsv` -- S function/header provenance relative to `src/ms2131/` (`same`,
  `edited`, or `new`)

## Build and Verify

Run Keil serially (`--jobs 1`, `C51JOBS=1`):

```sh
# Target b31s
tools/s8link --target b31s --jobs 1
tools/s8place b31s                      # rebuild targets/b31s/00-place.tsv after edits
tools/s8place b31s --check
tools/s8initcmp --target b31s
tools/s8datacheck --target b31s
tools/s8cmp --target b31s --slots
tools/s8modcheck --target b31s
tools/s8twin
tools/c51regaudit --target b31s
C51JOBS=1 tools/progress --target b31s
tools/c51rows --target b31s --jobs 1

# Target z6 (MS2131S_ZNXC006)
tools/s8link --target z6 --jobs 1
tools/s8image --target z6
tools/s8image --roundtrip roms/z6.bin
tools/s8place z6
tools/s8place z6 --check
tools/s8initcmp --target z6
tools/s8datacheck --target z6
tools/s8cmp --target z6 --slots
tools/s8modcheck --target z6
tools/c51regaudit --target z6
tools/c51rows --target z6 --jobs 1
```

Single function check:

```sh
tools/s8match --target b31s <addr> <file.c> <func> <regfile|-> <directives...>
```

A manifest row requires `EXACT`, `WEAK` without `diffs=`, or `STUB` (`z6`
deduplicated jump stub). `s8match` refuses a stale place table: run
`tools/s8place <target>` after any edit to a source, header, `.reg`, or manifest.

## Rules

All rules from [src/README.md](../README.md) apply, plus:

- `src/ms2131/` leads: copied functions and headers remain token-equal to their
  `src/ms2131/` origin until marked `edited` in `origin.tsv` (`tools/s8twin`
  enforces this and fails an `edited` row that is still token-equal).
- Include the `b31s` address, length, and `src/ms2131/` origin above each
  function.
- Keep removed functions only when the image retains a trace (interbank slot,
  `?CO?` constant segment, or authentic vendor/SDK body).
- No `#ifdef` for another chip (`MS2130S` lives in `src/ms2130s/`).
  `MS2131S_ZNXC006` guards the `z6` MS2131S variant; `usb.h` keeps
  `MS2131_LIB2027` on `reenum_if_usb2`'s declaration.
