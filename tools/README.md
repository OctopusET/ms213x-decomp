# Tools

Build, linking, packaging, oracle, and hygiene tools for `ms213x-decomp`.

## Setup and Verification

| Tool | Purpose |
|---|---|
| `setup_roms.py` | Verify `roms/*.bin` against `roms.sha256`, carve `build/roms/<target>.code`, and extract `assets/<target>/hdcp_keys.h` (plus `assets/z6/osd_logo.bin`) |
| `verify_docs.py` | Verify `docs/*.md` (7-bit ASCII, LF-only, relative links/anchors, repo path citations/line ranges, register table cross-check). `--hygiene` checks all tracked files for ASCII/LF, forbidden binaries, and sensitive leaks |
| `verify-gate` | Full regression gate against baselines in `targets/gate/` |

## Keil C51 / A51 / LX51 Wrappers

All wrappers run headless under Wine and honour `WINEPREFIX`, `KEIL_ROOT`, and
`KEIL_BIN` (commercial Keil C51 license required for full builds).

| Tool | Purpose |
|---|---|
| `c51` | `C51.exe` wrapper; handles `C51VER(952)` / `C51VER(956)` and optional `C51LOG` logging |
| `a51` | `A51.EXE` wrapper (serialized via `build/.a51.lock`) |
| `lx51` | `LX51.exe` wrapper |
| `bl51` | `BL51.EXE` wrapper |

## Per-Function Oracles and Progress

| Tool | Purpose |
|---|---|
| `c51match` | Compile one C function (or dispatch `.A51` to `a51match`) and compare bytes against flat MS2131/`lib2027` with link fixups masked |
| `a51match` | Assemble `STARTUP.A51` or `INIT.A51` from `KEIL_ROOT/LIB` and compare |
| `c51pack` | Two-build `OBJECTADVANCED` comparison rig for flat targets (`--stubs FILE`) |
| `s8match` | Compile one C function and judge against a banked S image (`b31s`, `b30s`, `z6`) with LX51 code packing undone |
| `s8place` | Build or `--check` a banked target's `targets/<target>/00-place.tsv` |
| `s8oracle.py` | Pre-LCP matching oracle and place-table library used by `s8match` and `s8place` |
| `c51rows` | Run every manifest row through its target oracle as a diffable TSV |
| `progress` | Run every manifest row and report honest proven-byte totals |

## Whole-Image Linking, Packaging, and Audits

| Tool | Purpose |
|---|---|
| `s8link` | Compile all modules and link with LX51 + OHX51 against `C51L.LIB`; diff against `build/roms/<target>.code` |
| `s8image` | Wrap `s8link` output into a 3C C3 flash container (V2/V3a/V3b) and verify SHA-256 against `roms/<target>.bin`; supports `--roundtrip FILE` |
| `s8cmp` | Classify segment placement and byte differences from an `s8link` build |
| `s8initcmp` | Align and compare `?C_INITSEG` records between linked image and ROM |
| `s8datacheck` | Check place-table data bindings against a banked `s8link` `.map` file |
| `s8modcheck` | Verify banked `targets/<target>/{groups.txt,members.tsv}` invariants |
| `s8order` | Derive module link order from an `s8link` build |
| `s8twin` | Verify token-level parity for shared functions and headers across `src/ms2131`, `src/ms2131s`, and `src/ms2130s` |
| `c51regaudit` | Verify every `.reg` entry still matches a symbol used in its module |
| `regheader` | Generate or `--check` `src/<tree>/ms213x_regs.h` from `data/regs/*.tsv` |
| `evidence` | Count `MEASURED` / `PROVEN` / `INFERRED` / `GUESS` comment tags across `src/` |

## Shared Libraries (`tools/lib/`)

| Module | Purpose |
|---|---|
| `target.py` | Target definitions, Keil path resolution, banked address helpers |
| `c51mask.py` | Per-operand relocation masking for C51 listings |
| `mcs51dis.py` | 8051 instruction length and disassembly tables |
| `mcs51len.py` | 8051 instruction length lookup table |
| `s8ctl.py` | Mutation and negative-control test suite for `s8match` |
