# ms213x-decomp

Matching Keil C51 decompilation and hardware documentation for MacroSilicon
MS2131, MS2131S, and MS2130S USB 3.0 HDMI capture bridges.

This repository holds the matching C51 reconstructions, link and placement
metadata, register databases, and hardware reference manual used to document
the chips and support the open-source SDCC firmware in
[open-ms213x](https://github.com/OctopusET/open-ms213x).

## Targets

| Target | Chip / Variant | Format | Match Status | Reference Flash SHA-256 (prefix) |
|---|---|---|---|---|
| `ms2131` | MS2131 (2023-12-16) | V2 flat (63,339 B) | 1,307/1,307 rows, 0/65,536 diffs, exact flash | `609f8394bfa6b7e2` |
| `lib2027` | MS2131 LIB V2.0.27 (2025-12-05) | V2 flat (64,010 B) | 1,318/1,318 rows, 0/65,536 diffs, exact flash | `30cef6c74b5f922b` |
| `b31s` | MS2131S banked (Jul 15 2025) | V3a banked (98,356 B) | 530/530 live rows pre-LCP (502 EXACT, 28 WEAK) | `e253802c6b22e775` |
| `z6` | MS2131S ZNXC006 (Audio48K + OSD) | V3b banked (116,736 B) | 540/540 live rows pre-LCP (511 EXACT, 28 WEAK, 1 STUB) | `3ce4b42689979d86` |
| `b30s` | MS2130S banked (no HDMI TX) | V3a banked (98,356 B) | 440/440 live rows pre-LCP (413 EXACT, 27 WEAK) | `69dd471f9d7e283e` |

Full expected SHA-256 digests are listed in [roms.sha256](roms.sha256).

## Prerequisites

No vendor ROMs, binaries, HDCP keys, OSD bitmaps, or Keil toolchain files are
redistributed in this repository.

1. **Commercial Keil C51 license (required to build/verify)**: Rebuilding or
   linking full MS213x images requires a licensed Keil C51 toolchain (the free
   Keil C51 evaluation edition is capped at 2 KiB of code and cannot compile or
   link 64 KiB to 116 KiB firmware images). Install Keil C51 under Wine and
   configure these environment variables (defaults shown):
   - `WINEPREFIX` (default `$HOME/.wine`)
   - `KEIL_ROOT` (default `$WINEPREFIX/drive_c/Keil_v5/C51`)
   - `KEIL_BIN` (default `$KEIL_ROOT/BIN`)
   - Multi-version builds expect `C51_956.exe` (for 10 modules in `ms2131` and
     `lib2027`), `C51_952.exe`, and `LX51_952.exe` (for S-series targets) in
     `KEIL_BIN` alongside `C51.exe`, `A51.EXE`, `LX51.exe`, and `Ohx51.exe`.
   - Reading the C sources, register tables, and hardware manual does not
     require Keil or ROM dumps.
2. **User-supplied SPI flash dumps**: Dump the SPI NOR flash from your own
   device(s) and place the images under `roms/`:
   - `roms/ms2131.bin`
   - `roms/lib2027.bin`
   - `roms/b31s.bin`
   - `roms/b30s.bin`
   - `roms/z6.bin`
3. **Python 3** (stdlib only for setup, hygiene, and oracles; `numpy` for
   `s8cmp`) and **zsh** (for shell wrappers under `tools/`).

## Build and Verify

Verify your ROM dumps and extract `.gitignore`d build inputs (`build/roms/*.code`,
`assets/<target>/hdcp_keys.h`, and `assets/z6/osd_logo.bin`):

```sh
make setup
```

Build and byte-verify flat MS2131 targets (0-byte diff against both carved code
and full 3C C3 flash container):

```sh
make verify-ms2131
make verify-lib2027
```

Verify banked S-series targets (module layout, pre-LCP place tables, and flash
container roundtrip):

```sh
make verify-b31s
make verify-b30s
make verify-z6
```

Run the full regression gate against `targets/gate/`:

```sh
make verify-gate
```

Run non-Keil checks (no ROMs or Keil install required):

```sh
make check-non-keil
```

Verify a single function interactively:

```sh
tools/c51match 0006 src/ms2131/vector_gap_routines.c _regClearBits - CODE SMALL 'OPTIMIZE(8,SPEED)'
tools/s8match --target b31s B1:97D4 src/ms2131s/hdmi_input.c _hdcp_keys_set - CODE SYMBOLS LARGE 'OPTIMIZE(9,SPEED)' OBJECTADVANCED 'C51VER(952)'
```

## Layout

- `src/ms2131/` - flat MS2131 and LIB V2.0.27 matching C51 sources and manifests
- `src/ms2131s/` - banked MS2131S (`b31s`, `z6`) matching C51 sources and manifests
- `src/ms2130s/` - banked MS2130S (`b30s`) matching C51 sources and manifests
- `targets/` - per-target link order, anchors, banked module maps, place tables, and gate baselines
- `data/regs/` - verified non-S and S-series MMIO/SFR register tables
- `tools/` - ROM setup, Keil wrappers, per-function oracles, linker/image drivers, and hygiene checks
- `docs/` - hardware reference manual and technical notes (`docs/notes/`)
- `REFERENCES.md` - public upstream research repositories
- `roms/`, `assets/`, `build/` - `.gitignore`d user ROMs, extracted assets, and build outputs

## Legal Notice

See [LICENSE](LICENSE). Original tooling, verification scripts, metadata tables,
and hardware documentation (`tools/`, `docs/`, `targets/`, `data/`) are licensed
under the MIT License. The C reconstructions under `src/` are published strictly
for hardware documentation, interoperability research, and open-source
firmware development; they contain no vendor ROM images, binary blobs,
HDCP private keys, OSD artwork, or vendor SDK files.
