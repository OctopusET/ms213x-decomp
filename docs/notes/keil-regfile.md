# Keil Global Register Optimization (`REGFILE`)

Keil C51 performs inter-procedural register optimization across translation units via a plain-text `REGFILE` written by the linker (`BL51` or `LX51`) and consumed on a second compile pass.

## 1. Two-Pass Mechanism

```
C51  ... OBJECT(m.obj)                 pass 1, no register knowledge
BL51 m.obj,... TO out REGFILE(p.reg)   linker emits callee register usage
C51  ... REGFILE(p.reg)                pass 2 consumes it
```

`LX51` accepts the same `REGFILE(p.reg)` directive (`tools/s8link --ld 'REGFILE(Z:\path\out.reg)'`).

Empirical license limits measured on the evaluation install before moving to the licensed install:
- `C51.exe`: no code-size cap (compiled a 3893-byte module cleanly); `OPTIMIZE(8)` is active (levels 6, 7, and 8 emit distinct code despite the `license limits optimization to level 6` string in the binary).
- `BL51.exe`: rejects linked images at `0x800` bytes (`FATAL ERROR L250`), but still writes `REGFILE` for smaller links.

## 2. File Formats and Bit-Mask Encoding

`C51` reads both the `BL51` and `LX51` formats.

### BL51 Format

One CRLF-terminated line per public function, with two spaces between fields:

```
<4 hex digits>  <SYMBOL>
```

`<SYMBOL>` is the uppercased Keil public name: `H` for `void h(void)`, `_K` for a function taking register parameters.

16-bit mask decoding (measured by hand-crafted masks):

| Bits | Meaning |
|---|---|
| 15 | Record valid. If clear, `C51` ignores the line and spills to `DATA`. |
| 14..8 | Other resources (`ACC`, `B`, `DPTR`, flags). Does not affect which `Rn` register a caller picks. |
| 7..0 | Clobber bitmap: bit `N` set means `R(7-N)` is clobbered by the callee. |

The caller allocates the highest-numbered `Rn` left untouched by the callee (`R0` is never selected). A hand-written `BL51` record needs only `0x8000 | clobber_bitmap`:

| Mask | Caller keeps local in | Emitted move (from `R7` param) |
|---|---|---|
| `8000` | `R7` | none (argument already in `R7`) |
| `8001` | `R6` | `ae 07` (`MOV R6,AR7`) |
| `8003` | `R5` | `ad 07` (`MOV R5,AR7`) |
| `8007` | `R4` | `ac 07` (`MOV R4,AR7`) |
| `800f` | `R3` | `ab 07` (`MOV R3,AR7`) |
| `801f` | `R2` | `aa 07` (`MOV R2,AR7`) |
| `803f` | `R1` | `a9 07` (`MOV R1,AR7`) |
| `807f` | spills to `DATA` | `8f xx` (`MOV direct,R7`) |
| `80ff` | spills to `DATA` | `8f xx` (`MOV direct,R7`) |

### LX51 Format

`LX51 REGFILE(f)` writes lines of the form:

```
$XXXXXXXX  name
```

- Symbol `name` preserves source case.
- Low byte bit order is reversed relative to `BL51`: bit `N` set means `RN` is clobbered.
- `LX51` emits a record only for functions whose callees all carry register information, so the table grows across passes (for example, 133 entries on pass 1 to 254 entries on pass 2).

## 3. Invertibility and Matched Examples

Because the caller's register save instruction directly reflects the highest free register, the required `REGFILE` entry can be read straight off the target binary without linking the whole image. For example, `aa 07` (`MOV R2,AR7`) at `0xF000` implies callee `0xEBFC` clobbers `R7..R3`, giving `BL51` mask `801F`.

Verified object-level matches (all differing bytes are linker-resolved externals or `XDATA` addresses):

- `0xF000` (11 bytes, 17 callers), regfile `801F  H`:
  - Target: `aa 07 12 eb fc 12 eb fc da f8 22`
  - Built:  `aa 07 12 00 00 12 00 00 da f8 22`
  - Source: `void g(unsigned char n) { do { h(); h(); } while (--n); }`
- `0xEC03` (15 bytes, 28 callers), regfile `8000  E3CB`:
  - Target: `12 e3 cb 00 00 ef 1f 70 01 1e ef 4e 70 f5 22`
  - Built:  `12 00 00 00 00 ef 1f 70 01 1e ef 4e 70 f5 22`
  - Source: `void d(unsigned int n) { e3cb(); do { _nop_(); _nop_(); n--; } while (n); }` (`while (--n)` differs by one byte: `ef` vs `14`)
- `0x30DB` (10 bytes), regfile `8000  D9A`:
  - Target: `12 0d 9a 90 1a f6 e0 04 f0 22`
  - Built:  `12 00 00 90 00 00 e0 04 f0 22`
  - Source: `void t3(void) { d9a(); ctr++; }` with `ctr` as `unsigned char xdata`

Spilled locals in `DATA` produce relocatable listing operands (`0000 8F00 R MOV n,R7`, `0008 D500F7 R DJNZ n,?C0003`). Shifting `_DATA_GROUP_` from `0x0008` to `0x0010` alters only those fixup bytes (`8f 08 ... d5 08` vs `8f 10 ... d5 10`), so `DATA` placement is masked out during per-function matching.

Harness: `tools/c51func <file.c> <_funcname> [regfile] [directives...]` (or `tools/bl51` to generate a register file from a real link).

## 4. Related Per-Module vs Per-Function Properties

Empirical checks established which controls partition translation units:

- Tail-call fold (`LJMP`/`AJMP` replacing `LCALL` + `RET`): active at `OPTIMIZE(8)` and above, never at 7 or below (checked across levels 0..11 on `SPEED` and `SIZE`). `0xF016` ends `02 e8 96` (requires level 8+); `0xF000` and `0xEC03` need level 6+; `OPTIMIZE(0)` emits a stack frame absent from the firmware.
- `LCALL` + `RET` is NOT a reliable marker for `OPTIMIZE <= 7`:
  1. At `OPTIMIZE(9)` and above, callers of extracted `ComNNNN` common blocks emit `LCALL L?xxxx; RET` alongside ordinary `LJMP` tail calls in the same module.
  2. `#pragma OPTIMIZE(n)` takes effect mid-file (`a` at 8 -> `LJMP`, `b` after `#pragma OPTIMIZE(7)` -> `LCALL; RET`, `c` after `#pragma OPTIMIZE(8)` -> `LJMP`).
- Memory model (`SMALL`, `COMPACT`, `LARGE`) IS strictly per-TU: `#pragma LARGE` after the first C statement fails with `ERROR C252: misplaced primary control, line ignored`. However, most functions are model-insensitive (in an early 311-function sample, 254 of 268 `CODE SMALL` functions also matched under `LARGE`, leaving only 49 forced directives).
- Compiler common blocks (`?PR?MODULE`) are strictly per-TU and never shared across modules without `OBJECTADVANCED`: two modules with identical repeated code emit separate byte-identical segments (`CODE 08E1H 0008H UNIT ?PR?CM1` and `CODE 08E9H 0008H UNIT ?PR?CM2`). Synthesized blocks are distinguished from source functions by entering mid-expression with caller state live (`MOV A,Rn`, `MOVX A,@DPTR`, `INC DPTR`, ALU ops on `A`, `MOV C,bit`).

## 5. Why No Single Generated `REGFILE` Builds the Image

Testing a real two-pass `LX51` `REGFILE` flow on the matching link produced the following diffs:

| Configuration | Result |
|---|---|
| Pass 2, every module consumes generated `REGFILE` | 43 functions in 15 modules differ |
| Pass 2, only the 7 hand-`.reg` modules consume generated `REGFILE` | 13 functions differ (`HDMI_TX_DDC`: `serm_read16`, `serm_write16`, `serm_write16_muxed`, `pll_program`, `hd_tx_shell_set_color_depth`, `ddc_read`, `ddc_read_seg`, `ddc_read_byte`, `ddc_write_byte`; `REG_MODIFY_BOOL`: `regModifyBool`; `USB_UVC_STREAM`: `usb_ram_init`) |
| Hand symbol subset with `LX51`-generated values | 6 bytes differ (`usb_ram_init` places `i` in `R3` instead of `R5`) |

No single generated `REGFILE`, at any pass count or consumer subset, reproduces the whole image. Three independent contradictions prove the vendor compiled modules against different (or stale) register files:

1. **Incompatible `_regSetBits` masks across two consumers.**
   - `reg_modify_bool` (`regModifyBool`, 31 bytes) requires `R2` free: low bytes `D8`, `F8`, `F9`, `FA`, `FB` match; `FC`, `FE`, `FF` fail.
   - `video_mode_apply` (`csc_config`, 76 bytes) requires `R2` and `R1` clobbered (or no record): `FE`, `FF`, or absent match; `D8` and `F8..FC` fail.
   - `LX51` emits `D8` once `frame_rate_mode.c` and `vector_gap_routines.c` consume a `REGFILE`, and emits no record prior to that.
2. **Impossible visibility combination in `hdmi_tx_ddc`.**
   - `hdmi_tx_ddc` must NOT see `_DELAY_UNITS`: `LX51` writes `$18000CF9` from pass 1 onward (even with no `REGFILE` anywhere), which breaks 9 functions; of 10 values tested, only `$1E000CFF` (equivalent to absent) matches.
   - `hdmi_tx_ddc` MUST see `_regModifyDirect`, which `LX51` writes only after `hdmi_input_regs` consumes a `REGFILE`.
   - `hdmi_tx_ddc` must NOT see `$0E0008D8` for `_regSetBits`, `_regClearBits`, or `_regModifyBool`.
   - No single pass of a shared `REGFILE` produces this combination.
3. **`_streamer_sfr_mode` cannot be generated with `R5` free.**
   - `usb_ram_init` keeps `i` in `R5` across `_streamer_sfr_mode`: low bytes `C0`, `C8`, `D0` match; `E0` and `F0` fail.
   - Because the firmware reads `vs_halted` before loading `attr` in each arm, `C51` allocates a temporary in the highest free register (`R5`), marking `R5` clobbered.
   - Every C spelling that preserves the 91 bytes emits `E0` or `F0` (tested ~30+ forms: `data` qualifier, declaration order, reusing `attr` in the second arm, extra unused local, etc.). Every form emitting `C0` (no temporary, `if`/`else`, block scope, `static`, `volatile`, `?:`, `idata`) alters the code bytes.
   - A memory temporary leaves a store; a register local takes `R5` because `C51` packs `char` locals down from `R6`; a temporary in `R6` pushes `attr` to `R5`. The clobber mask counts every allocated register even if the peephole later removes its instruction.
   - Only abusing `sfr ACC` (`ACC = vs_halted; attr = 0xCC; if (ACC)`) preserves the 91 bytes while emitting `C0`, relying on `C51` not clobbering `A` across statements (unsafe, not used). The vendor's `C0` record is almost certainly a stale `REGFILE` entry, matching causes 1 and 2.

### Resulting Per-Module `REGFILE` Policy

Per-module `.reg` files are required because record visibility is not derivable from a single link pass. Every record value except one is taken verbatim from the 4-pass `LX51` fixed point (with the 7 consumer modules plus `frame_rate_mode.c` and `vector_gap_routines.c`):
- Verbatim `LX51` values: `_reg_read`, `_regModifyDirect`, `_REGSETBITS`, `_REGCLEARBITS`, `_usb_ep_slot`, `_pll_slot_select`, `_csc_code`.
- Dropped: `_PLL_GATE` (`LX51` emits none and `hdmi_out_disable` builds without it).
- Hand-maintained exception: `$0E0008C0  _streamer_sfr_mode` (cause 3 above).
