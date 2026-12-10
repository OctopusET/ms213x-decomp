# MS2131 Matching Reconstruction

Keil C51 source reproducing the flat 64 KiB vendor MS2131 firmware images:

- `ms2131` (2023-12-16): 63,287 B code (`0xF737`), V2 flash 63,339 B,
  1,307/1,307 manifest rows matching, 0/65,536 diffs, exact flash SHA-256.
- `lib2027` (`MS2131 LIB V2.0.27`, 2025-12-05, `DEFINE(MS2131_LIB2027)`):
  63,958 B code (`0xF9D6`), V2 flash 64,010 B, 1,318/1,318 manifest rows
  matching, 0/65,536 diffs, exact flash SHA-256.

## Prerequisites

Two external inputs are required to build and verify (not redistributed here):

- **Commercial Keil C51 install** under Wine (`KEIL_ROOT`, `KEIL_BIN`),
  including `C51.exe`, `C51_956.exe` (10 modules), `A51.EXE`, `LX51.exe`, and
  `Ohx51.exe`. The 2 KiB evaluation edition cannot compile or link full images.
- **User-supplied SPI flash dumps** in `roms/ms2131.bin` and `roms/lib2027.bin`,
  processed with `make setup` (`tools/setup_roms.py`) into `build/roms/*.code`
  and `assets/<target>/hdcp_keys.h`.

## Build and Verify

```sh
./tools/s8link                       # build and diff MS2131 code image (0 diffs)
./tools/s8image                      # wrap V2 flash container and check SHA-256
./tools/s8link --target lib2027      # build and diff LIB V2.0.27 (0 diffs)
./tools/s8image --target lib2027     # wrap V2 flash container and check SHA-256
```

`s8link` compiles every module with its manifest directives and `.reg` file,
links with LX51 in `targets/ms2131/order.txt` order around the RAM pins in
`targets/ms2131/anchors.txt` (`targets/lib2027/` for `lib2027`), writes
`build/link/out/ms2131.bin` (`build/link-lib2027/` for `lib2027`), and exits
zero only on 0 diffs. `s8image` adds the `0x30`-byte header and checksum trailer
using `hdr` from `tools/lib/target.py` and compares against `roms/<target>.bin`.
Pass `--dir DIR` to build elsewhere.

Per-function and full-manifest verification:

```sh
./tools/c51match <addr> src/ms2131/<file.c> <function> <regfile|-> <directives>
./tools/progress
./tools/c51rows --target ms2131
./tools/c51rows --target lib2027
```

`tools/progress` runs every manifest row through `c51match` and reports three
byte counts: compared, distinct (deduped across rows), and `PROVEN` (distinct
unmasked bytes). For `ms2131`, 1,307/1,307 rows match with 85.86% of vendor code
proven at the per-function level (excluding 690 B of `_at_`-pinned RAM
addresses; hardware MMIO addresses are not excluded). The remaining masked
relocations are resolved and verified byte-for-byte by the whole-image link
(`tools/s8link`, 0/65,536 diffs).

## Layout

- `manifest.tsv` -- 1,307 matched MS2131 rows (`addr, size, srcfile, func, regfile, directives`)
- `manifest-lib2027.tsv` -- 1,318 matched LIB V2.0.27 rows (`-` where absent)
- `nonmatching.tsv` -- empty (0 unmatched rows)
- `unaddressable.tsv` -- rows the listing oracle cannot address directly
- `ms213x.h` -- SFRs and register-access helper declarations
- `ms213x_regs.h` -- named register constants generated from `data/regs/ms213x-names.tsv`
- `<module>.c` -- 123 vendor modules (`main.c`, `hdmi_input.c`, `hdmi_rx_phy.c`,
  `usb_ep0_control.c`, `dwc3_core.c`, `dwc3_gadget.c`, `hdmi_tx_ddc.c`, etc.);
  `usb_globals.c`, `uvc_controls.c`, `iec958_fs_code.c`, and `i2c_half.c`
  (`lib2027` only) are data-only; `c51lib_abs.c` is C51's `abs()`
- `<name>.reg` -- 7 Keil REGFILE inputs (`_streamer_sfr_mode` set manually;
  see [docs/notes/keil-regfile.md](../../docs/notes/keil-regfile.md))

## Notes on Codegen Sensitivity

Some casts, unused helpers, or near-duplicate branches exist solely because Keil
C51 emits different bytes without them (see
[docs/notes/keil-c51-codegen.md](../../docs/notes/keil-c51-codegen.md)). Always
re-run `tools/c51match` and `tools/s8link` after any edit.
