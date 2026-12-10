# 8051 Memory Map, Banking, and Indirect Bus Bridges

Memory architecture of the MacroSilicon MS2130/MS2131 (non-S, V2) and
MS2130S/MS2131S (S-series, V3) 8051 MCU cores, covering CODE banking,
reset/startup invariants, fixed XDATA RAM locations, and the four hardware bus
bridges into DWC3 registers, USB DMA RAM, external SDRAM, and HDMI RX MMIO.

## 1. Address Spaces Overview

The MCU is an 8051 core with four standard MCS-51 spaces plus two indirect
off-core address spaces reached through SFR/XDATA bridges (`PROVEN`):

| Space | Range | Size | Access Mechanism | Notes |
|---|---|---|---|---|
| `DATA` / `IDATA` | `0x00..0xFF` | 256 B | Direct (`0x00..0x7F`), Indirect `@Ri` (`0x00..0xFF`), bit-addressable (`0x20..0x2F` -> bits `0x00..0x7F`) | Cleared `0x7F..0x01` by `STARTUP.A51` at reset; stack grows upward from `SP + 1` |
| `SFR` | `0x80..0xFF` | 128 B | Direct addressing only | MCS-51 core SFRs plus vendor GPIO, Timer 1 (`0xBC..0xBF`), SPI master (`0xC7..0xCA`), Window A (`0xD1..0xD6`), Window B (`0xD9..0xDE`), and S-only `0xFA`, `0xFC..0xFF` (`docs/notes/s-series-map.md`) |
| `CODE` (V2 non-S) | `0x0000..0xFFFF` | 64 KiB | Instruction fetch, `MOVC` | Flat unbanked space loaded from flash `0x0030..0x0030+code_len-1` |
| `CODE` (V3 S-series) | `0x0000..0x7FFF` + 2x `0x8000..0xFFFF` | 96 KiB populated | Instruction fetch, `MOVC` (banked by `SFR 0xFF`) | 32 KiB always-mapped common + switchable 32 KiB upper window (`docs/notes/s-series-map.md`) |
| `XDATA` SRAM | `0x0000..0x7FFF` | 32 KiB window (low ~11 KiB used + `0x3F02`/`0x7F02`) | `MOVX @DPTR` / `MOVX @Ri` | NOT cleared at reset (`docs/notes/s-series-map.md`). Flash header mirrored by boot ROM at `0x1FD0..0x1FFF` |
| `XDATA` Paged Window | `0x8000..0x8FFF` | 4 KiB (1024 x 32-bit words) | `MOVX` while `WIN_PAGE_HI` (`0xF058`) bit 7 = 1 | Maps one 4 KiB page of external SDRAM (`src/ms2131/paged_word_window.c:L58-L105`) |
| `XDATA` MMIO | `0xD000..0xFFFF` | 12 KiB | `MOVX` (`0xE000..0xEFFF` 32-bit LE) | Peripheral registers: ASP, PLLs, ASRC, HDMI RX, system/clocks, scaler/OTG, USB streamer, MJPEG, EDID, HDMI TX, DDC/SERM, chip ID |
| DWC3 Regs (WinA) | `0xC110..0xC89F` | 32-bit LE | Indirect via `SFR 0xD1..0xD6` | Synopsys DWC3 global, event, device, and endpoint registers (`src/ms2131/sfr_reg_window.c:L61-L67`) |
| USB DMA RAM (WinB) | `0x0000..0xFFFF` | 64 KiB (separate from XDATA) | Indirect auto-incrementing via `SFR 0xD9..0xDE` | Controller-local RAM for video/audio/HID/EP0 buffers, TRB pools, and event ring (`docs/notes/s-series-map.md`) |

## 2. CODE Space Layout and S-Series Banking

### 2.1 Flat V2 Layout (`ms2131`, `lib2027`)

`PROVEN` and `MEASURED` on live MS2130/MS2131 dumps:

- Flash offset `0x0030` maps directly to logical `CODE 0x0000`. The 48-byte
  container header (`0x0000..0x002F`) and 4-byte checksum trailer are never
  mapped into CODE space.
- Zero instruction-aligned accesses to `SFR 0xFF` exist in any V2 image, no
  bank switch stubs exist at `0x0100`, and no thunk table exists at `0x0144`.
- Keil C51 startup (`reset_entry` -> `?C_START`) sits high in the image
  (`0xA7B6`/`0xA7FD` on `ms2131`, `0xA9AB`/`0xA9F2` on `lib2027`).

### 2.2 Banked V3 Layout (`b31s`, `b30s`, `z6`)

`PROVEN` across all S-series images (`docs/notes/s-series-map.md`,
`tools/s8image:L6-L9`):

```text
Flash Offset          Size      Logical CODE         Active When
---------------------------------------------------------------------------
0x00000..0x0002F      0x0030    (not mapped)         Mirrored to XDATA 0x1FD0..0x1FFF by boot ROM
0x00030..0x0802F      0x8000    C:0x0000..0x7FFF     Always visible (common area)
0x08030..0x1002F      0x8000    B0:0x8000..0xFFFF    SFR 0xFF == 0 (bank 0)
0x10030..0x1802F      0x8000    B1:0x8000..0xFFFF    SFR 0xFF == 1 (bank 1)
0x18030..0x18033      0x0004    (not mapped)         Container trailer (hsum16 BE, csum16 BE)
0x18034..             var       (not mapped)         V3b only: 0xFF pad + OSD slots at 0x1A000+
```

Address conversion (`PROVEN`):

- Common (`logical < 0x8000`): `file = 0x30 + logical`.
- Bank `b` (`logical >= 0x8000`, `b in {0, 1}`):
  `file = 0x30 + 0x8000 * (b + 1) + (logical - 0x8000)`.
- **`B0:FFD0..FFFF` mirror (`PROVEN`)**: Every shipping S container copies
  `C:7FD0..7FFF` (file `0x8000..0x802F`) into `B0:FFD0..FFFF` (file
  `0x10000..0x1002F`). Neither LX51 nor OHX51 emits this copy; `tools/s8image`
  synthesizes it at pack time (`tools/s8image:L56-L58`,
  `tools/lib/target.py:L52-L54`).
- **Common overflow (`D:`) (`PROVEN`)**: When common code overflows `0x8000`,
  LX51 duplicates the overflow identically at the same upper logical address in
  both Bank 0 and Bank 1 so common callers can `LCALL` it without a bank switch:
  - `b31s`: `D:DDD9..E044` (`tools/lib/target.py:L206-L208`).
  - `z6`: `D:DFF3..E971` (2,431 B; common and bank 0 are full to within 24 B of
    `0x8000`/`0x10000`; `src/ms2131s/README.md:L73-L74`).
  - `b30s`: None (54,808 B total code fits with no common overflow;
    `src/ms2130s/README.md:L26`, `L37`).
- **`MOVC` bank sharing (`PROVEN`)**: On S-series, `MOVC` follows `SFR 0xFF`
  because the common C51 inline-literal helper (`?C?LSTKXDATA`, e.g. `z6`
  `C:18B0`) pops its caller's return address and fetches 4 literal bytes
  directly from Bank 0 or Bank 1 (`docs/notes/s-series-map.md`).

### 2.3 `SFR 0xFF` (`BANK`) and Keil `L51_BANK.A51` Mechanism

`PROVEN` (`docs/notes/s-series-map.md`):

- Bank switching uses stock Keil `L51_BANK.A51` V2.22 configured with
  `?B_MODE 4`, `?B_NBANKS 4`, and `SWITCHn = MOV 0FFH,#n`.
- **Four 17-byte switch stubs** sit at `0x0100..0x0143` (stride `0x11`),
  identical across all S images except for the IRAM shadow byte `sh`
  (`?B_CURRENTBANK`):

```text
Stub 0 (0x0100, tag 0x0A, bank 0):
  0x0100  C0 sh        PUSH sh          ; caller's bank tag -> synthetic return PCL
  0x0102  74 01        MOV  A,#0x01
  0x0104  C0 E0        PUSH ACC         ; 0x01 -> synthetic return PCH
  0x0106  C0 82        PUSH DPL         ; callee PCL
  0x0108  C0 83        PUSH DPH         ; callee PCH
  0x010A  75 sh 0A     MOV  sh,#0x0A    ; update shadow BEFORE hardware SFR 0xFF
  0x010D  75 FF 00     MOV  0xFF,#0     ; switch hardware bank
  0x0110  22           RET              ; jumps to DPH:DPL (callee)

Stub 1 at 0x0111 (tail 0x011B, tag 0x1B, bank 1)
Stub 2 at 0x0122 (tail 0x012C, tag 0x2C, bank 2 -- never targeted)
Stub 3 at 0x0133 (tail 0x013D, tag 0x3D, bank 3 -- never targeted)
```

- **Return path**: When the callee executes `RET`, it pops `0x01:<saved_sh>`
  into PC, landing on the caller's stub tail (`0x010A`, `0x011B`, `0x012C`, or
  `0x013D`), which restores `sh` and `SFR 0xFF` and returns to the caller.
  Callee return registers (`R4..R7`, `CY`) survive untouched; forward path
  clobbers `ACC` and `DPTR`; net stack cost is 4 bytes while active (vs 2 bytes
  for a plain `LCALL`).
- **Interrupt-safety invariant (`PROVEN`)**: Writing `sh` BEFORE `SFR 0xFF` is
  mandatory, and every ISR body must reside in common (`< 0x8000`). If an
  interrupt fires between `MOV sh,#new` and `MOV 0xFF,#new`, any nested
  cross-bank call inside the ISR restores bank `new`, and the resumed stub
  writes `MOV 0xFF,#new` idempotently. Reversing the write order corrupts the
  bank on ISR return.
- **IRAM shadow byte (`?B_CURRENTBANK`)**: Linker-allocated in DATA and varies
  by build (`0x1A` on `b30s`, `0x1F` on `b31s` and `z6`;
  `src/ms2130s/README.md:L26`, `src/ms2131s/README.md:L23`, `L67`). Always
  decode it from `code[0x0101]` rather than hardcoding.
- **5-byte interbank thunk table (`0x0144`)**: Contiguous entries of
  `90 hh ll 21 nn` (`MOV DPTR,#target; AJMP stub_n`, `tools/lib/target.py:L223-L234`):
  - `b31s`: 102 slots (3 `REMOVEUNUSED` null slots `[25, 34, 36]` at `C:01C1`,
    `C:01EE`, `C:01F8` holding `90 00 00 21 00`; `src/ms2131s/README.md:L25-L26`).
  - `b30s`: 75 slots, 0 nulls (`src/ms2130s/README.md:L29`).
  - `z6`: 104 slots, 3 nulls `[25, 34, 36]` (`src/ms2131s/README.md:L68-L69`).
- **Dead `_SWITCHBANK` at `0x00F1..0x00FD` (`PROVEN`)**: Stock `L51_BANK.A51`
  lookup helper (`table {0x0A, 0x1B, 0x2C, 0x3D}` at `0x00FA`); zero callers in
  every S image.

## 3. Reset, Interrupt Vectors, and Startup

### 3.1 Interrupt Vector Table (`0x0000..0x002B`)

`PROVEN`:

| CODE Offset | Vector | Role | Notes |
|---|---|---|---|
| `0x0000` | `RESET` | `LJMP reset_entry` | High in image on V2; always `0x001E` on V3 |
| `0x0003` | `IE0` (`EX0`) | `LJMP usb_isr` | DWC3 USB event interrupt (`INT0`) |
| `0x000B` | `TF0` (`ET0`) | `LJMP timer0_isr` | XDATA Timer 0 tick (`0xF054` ack) |
| `0x0013` | `IE1` (`EX1`) | `LJMP int1_isr` | Frame/picture-control interrupt (`0xF055` ack) |
| `0x001B` | `TF1` (`ET1`) | `LJMP fps_lock_irq` | Timer 1 1 s interrupt (full servo on V2; 26 B stub on V3) |
| `0x0023` | `RI/TI` (`ES`) | Unusable on V3 | Overwritten by V3 `STARTUP.A51` (`DJNZ R0` operand); `ES` is never enabled |

The 5-byte vector gaps (`0x0006`, `0x000E`, `0x0016`) hold linker-placed
routines such as `regClearBits` (`0x0006` non-S), `fracpll_disable` (`0x0016`
non-S), `usb_hook_nop` (`C:0009` S), and `irq_enable` (`C:0016` S)
(`src/ms2131/ms213x.h:L16`, `src/ms2131/fracpll_enable.c:L5`,
`src/ms2131s/housekeeping_and_timer0.c:L95-L101`, `src/ms2131s/main.c:L708-L713`).
All ISR bodies reside in common (`< 0x8000`) on V3.

### 3.2 `STARTUP.A51` and `?C_INITSEG`

`PROVEN`:

1. **IRAM-only zeroing**: `MOV R0,#0x7F; CLR A; loop: MOV @R0,A; DJNZ R0,loop`
   clears IRAM `0x01..0x7F` only. **XDATA is never cleared at reset.**
   Consequently:
   - `REENUM_FLAG` survives soft reset when written by firmware or HID.
   - The flash header mirror at `X:0x1FD0..0x1FFF` populated by boot ROM before
     jumping to `CODE 0x0000` remains intact.
   - Uninitialized XDATA globals retain power-on/prior-session garbage (measured
     in `b30s`, where seven unread-before-write bytes plus `X:0x1F00` are read
     before first write; `docs/notes/s-series-map.md`).
2. **Stack pointer**: `MOV SP,#sp` sets `SP = 0x4B` (`ms2131`, `lib2027`,
   `b31s`, `b30s`, leaving 52 B stack `0x4C..0x7F`) or `SP = 0x58` (`z6`,
   leaving 39 B stack `0x59..0x7F`; `src/ms2131s/README.md:L66-L67`).
3. **V3 bank seed**: V3 inserts `LCALL 0x010A` at `C:0027` to initialize
   `?B_CURRENTBANK = 0x0A` and `SFR 0xFF = 0` before entering `?C_START`.
4. **`?C_INITSEG` table** (`?C_START` = `reset + 0x47` on V2, `C:0068` on V3):
   Standard Keil `INIT.A51` bytecode with 4 record types (`op & 0xC0`: `0x00`
   IDATA, `0x40` XDATA, `0x80` PDATA, `0xC0` BIT; `op == 0x00` terminates;
   `op & 0x20` extends length to 13 bits). Record counts: 112 (`ms2131`), 115
   (`lib2027`), 168 (`b31s`), 138 (`b30s`), 178 (`z6`) (`src/ms2131/README.md`,
   `src/ms2131s/README.md:L24`, `L70`, `src/ms2130s/README.md:L27`,
   `tools/lib/target.py:L43-L48`, `L113-L116`). After `?C_INITSEG` finishes,
   control falls through to `LJMP main`.

`open-ms213x` SDCC firmware must use DPTR-only startup (avoiding
`MOVX @Ri` / `__XPAGE` writes that clobber `P2` GPIOs), shadow-first bank
trampolines on S-series, and preserve `X:0x1FD0..0x1FFF` and `B0:FFD0..FFFF`.

## 4. Fixed and Key XDATA / DATA RAM Locations

C51 places variables within each module segment by `(sum of symbol chars) mod
127` ascending (later declaration first on ties), and LX51 places segments
largest-first, first-fit around pinned/absolute objects (`docs/notes/ram-map.md`).
Key fixed or host-visible RAM objects across variants (`PROVEN` / `MEASURED`):

| Object | `ms2131` | `lib2027` | `b31s` | `b30s` | `z6` | Size / Description |
|---|---|---|---|---|---|---|
| `REENUM_FLAG` | `X:0x7F02` | `X:0x7F02` | `X:0x3F02` | `X:0x3F02` | `X:0x3F02` | 1 B; set to `1` by HID `0xFC` / `0xB6 DD FF 5A` or stuck EP to trigger `usb_reenumerate()` (`src/ms2131/housekeeping_and_timer0.c:L68`, `src/ms2131s/housekeeping_and_timer0.c:L51`) |
| `dev_config` | `X:0x118F` (27 B) | `X:0x118F` (28 B) | `X:0x118F` (42 B) | `X:0x118F` (42 B) | `X:0x118F` (42 B) | `struct dev_cfg` endpoint/interface/audio settings (`src/ms2131s/usb_globals.c:L26`; `lib2027` adds 1 B `lib_18`, plus `reenum_if_usb2` at `X:0x11AC`) |
| `dwc3_controller` | `X:0x11AC` | `X:0x11AE` | `X:0x11BC` | `X:0x11BC` | `X:0x11BC` | `struct dwc3` (246 B); `dwc->speed` at `+0xE4` (`X:0x1290` `ms2131`, `X:0x1292` `lib2027`, `X:0x12A0` S) (`src/ms2131/dwc3.h:L180-L209`, `src/ms2131s/dwc3.h:L181-L210`) |
| `cmd_buf` | `X:0x12B4` | `X:0x12B5` | `X:0x12C2` | `X:0x12C2` | `X:0x12C2` | 8 B HID vendor command buffer, followed by `hid_data_rest[56]` (`src/ms2131/usb_globals.c:L75-L76`, `src/ms2131s/usb_globals.c:L70-L71`) |
| `config_desc` | `X:0x1341` (1545 B) | `X:0x1342` (1545 B) | `X:0x1350` (2048 B) | `X:0x1350` (2048 B) | `X:0x1350` (2048 B) | Staged active USB configuration descriptor (`src/ms2131/usb_globals.c:L82`, `src/ms2131s/usb_globals.c:L77`) |
| `mode_table` | `X:0x194A` (294 B, 14 entries) | `X:0x1A76` (294 B, 14 entries) | CODE (15 entries) | CODE (16 entries) | CODE (15 entries) | Output timing mode lookup table (`src/ms2131/video_mode_table.c:L7`) |
| `ep0_had_data_stage` | - | - | `X:0x1EAD` | `X:0x1F85` | `X:0x1ECE` | 1 B; S-series EP0 no-rearm flag after data stage (`src/ms2131s/usb_device_ctrl.c:L10-L16`, `targets/b30s/00-place.tsv:L116-L118`, `docs/notes/s-series-map.md`) |
| `aud_mute_req` | - | - | - | - | `X:0x1ED0` | 1 B; `z6` UAC mute shadow synchronized across OSD splash (`src/ms2131s/osd_logo.c:L68`, `L191-L192`) |
| `path_mode_reg` | - | - | `X:0x1F00` | `X:0x1F00` | `X:0x1F00` | 1 B; S-series video path mode bitmask (`0x01` slow/nosig, `0x02` scaler, `0x10` NV12, `0x20` RGB24, `0x24/28/44/48` direct MJPEG; `src/ms2130s/hdmi_input.c:L43`, `docs/notes/s-series-map.md`) |
| `?XD?MAIN` date stamp | `X:0x1FC0..0x1FC3` | `X:0x1FC0..0x1FC3` | `X:0x1FC0..0x1FC3` | `X:0x1FC0..0x1FC3` | `X:0x1FC0..0x1FC3` | 4 B written by `main()`: `fwdate_mark` (1 or 11 on `z6`), `year % 100`, `month` (1..12), `day` (1..31) (`src/ms2131s/main.c:L20-L23`, `L602-L632`) |
| Flash header mirror | `X:0x1FD0..0x1FFF` | `X:0x1FD0..0x1FFF` | `X:0x1FD0..0x1FFF` | `X:0x1FD0..0x1FFF` | `X:0x1FD0..0x1FFF` | 48 B copied by boot ROM from flash `0x00..0x2F`. Firmware reads only `0x1FD4..0x1FD7` (VID/PID), `0x1FE0` (video string), `0x1FF0` (audio string) (`src/ms2131s/main.c:L24-L31`, `docs/notes/container-spec.md`) |
| `aksv_3c18_reg` | - | - | - | - | `X:0x3C18` | 1 B; `_at_ 0x3C18` in `src/ms2131s/hdmi_input.c:L19`, `L747`, `L3368-L3372` (`UNVERIFIED`: purpose) |
| `cpu_mhz` | `DATA 0x2E` | `DATA 0x2F` | `DATA 0x43` | `DATA 0x1C` | `DATA 0x2E` | Active CPU clock in MHz (24 or 48) (`src/ms2131/housekeeping_and_timer0.c:L56`, `src/ms2131s/cpu_clock.c:L17`, `src/ms2130s/pixel_clock_pll.c:L66`, `src/ms2131s/pixel_clock_pll.c:L21`) |
| `cur_format` / `iso_mult` | `DATA 0x30` / `DATA 0x4B` | `DATA 0x30` / `DATA 0x4B` | `DATA 0x30` / `DATA 0x4B` | `DATA 0x30` / `DATA 0x4B` | `DATA 0x30` / `DATA 0x4B` | Active UVC format (`DATA 0x30`) and payload burst multiplier (15 non-S, 16 S; `src/ms2131s/README.md:L80-L81`) |

## 5. XDATA MMIO Region Map (`0xD000..0xFFFF`)

High-level peripheral map (`PROVEN` / `MEASURED`; per-register index in
[registers.md](registers.md) and relocation details in
[s-series-diff.md](s-series-diff.md)):

| XDATA Range | Non-S Block | S-Series Block | Reference |
|---|---|---|---|
| `0xD080..0xD0AF` | Audio serial port (`0xD090..0xD0AC`, `UAC_MUTE 0xD09D`) | Same (`b30s` omits ASP init; `0xD09D` kept) | [audio-asrc-mixer.md](audio-asrc-mixer.md) |
| `0xD100..0xD25F` | Integer PLL slots 0/1/2/8 + slot-4 frac PLL (`0xD140..0xD156`) | 6x uniform frac PLLs (`0xD100 + 0x40 * n`, `n=0..5`) | [clocks-pll.md](clocks-pll.md) |
| `0xD280..0xD2A7` | Unmapped | Audio ASRC / mixer / pad mux (`AUD_MIX1..3` at `0xD284..0xD289`) | [audio-asrc-mixer.md](audio-asrc-mixer.md) |
| `0xDF00..0xDFFF` | Bus-float `0xFF` (`MEASURED` P8 across all 4 chips; no rev/part ID) | Same (`MEASURED` P8) | [registers.md](registers.md) |
| `0xE000..0xEFFF` | Synopsys DWC HDMI RX (32-bit LE port, MS7200 SDK) | Same (adds `0xE240` bit 17) | [hdmi-rx-tx.md](hdmi-rx-tx.md) |
| `0xF000..0xF0FF` | System control, `CLK_GATE 0xF00E`, `PIN_MUX 0xF01F`, `0xF030..0xF03D` input stage, Timer 0 (`0xF051..0xF054`), paged window (`0xF057..0xF058`), `EDID_GATE 0xF062`, `AUD_MIX 0xF0A0`, `AUD_CTRL 0xF0B0` | Same except `0xF026..0xF028` and `0xF0A0..0xF0A6` removed/relocated; `0xF025..0xF027` reused for audio rate presets | [clocks-pll.md](clocks-pll.md), [s-series-diff.md](s-series-diff.md) |
| `0xF100..0xF16F` | USB hardware streamer (`0xF100` aud IN, `0xF120` video ISO, `0xF140` aud OUT) | Relocated to `0xF700..0xF76F`; replaced by `0xF120..0xF12A` SDRAM fill DMA (`z6`), `0xF130..0xF136` input stage, `0xF141..0xF151` frame tick | [usb-dwc3.md](usb-dwc3.md), [osd-logo-dma.md](osd-logo-dma.md) |
| `0xF200..0xF223` | USB PHY/bring-up (`0xF209..0xF221`; `0xF224..0xF2FF` read `0xFF`) | Same (`docs/notes/register-naming.md`) | [usb-dwc3.md](usb-dwc3.md) |
| `0xF500..0xF5FF` | RX front end (`0xF500`), SDRAM window 1 (`0xF580`), RX EQ (`0xF5C0..0xF5FF`) | Same | [video-pipeline.md](video-pipeline.md), [hdmi-rx-tx.md](hdmi-rx-tx.md) |
| `0xF600..0xF6FF` | 1-stage scaler (`0xF601..0xF663`), OTG (`0xF621..0xF651`), mirrors (`0xF6A2/A4`), VEHC picture (`0xF6B0..0xF6EA`) | 2-stage scaler (`0xF604..0xF637`), OTG (`0xF638..0xF65D`); VEHC relocated `+0x5D0` to `0xFC80..0xFCBA` | [video-pipeline.md](video-pipeline.md) |
| `0xF700..0xF76F` | `0xF720..0xF72F` reads 800x600 geometry (`MEASURED` P11; not ISO streamer) | USB hardware streamer (relocated `+0x600` from `0xF100`; `MEASURED` P11) | [usb-dwc3.md](usb-dwc3.md) |
| `0xF800..0xF89F` | MJPEG encoder (`0xF800..0xF827`), audio rate publish (`0xF841..0xF847`) | SDRAM window 2 (`0xF860..0xF89F`, direct MJPEG); MJPEG relocated `+0x600` to `0xFE00` | [video-pipeline.md](video-pipeline.md) |
| `0xF900..0xFAFF` | Upstream EDID RAM (512 B, write-only via `EDID_GATE 0xF062[7]`) | Same | [edid-ddc.md](edid-ddc.md) |
| `0xFB00..0xFB7F` | HDMI TX shell (MS7210 SDK) | Same (`b31s`/`z6`; omitted in `b30s`) | [hdmi-rx-tx.md](hdmi-rx-tx.md) |
| `0xFC00..0xFCFF` | Audio clock divider & AUPLL (`0xFC00..0xFC3B`) | Same + VEHC picture controls (`0xFC80..0xFCBA`) | [audio-asrc-mixer.md](audio-asrc-mixer.md), [video-pipeline.md](video-pipeline.md) |
| `0xFD00..0xFDFF` | TX misc (`0xFD00..0xFD06`), DDC master (`0xFD80..0xFDA7`), TX serial master (`0xFDE0..0xFDEE`) | Same (`b31s`/`z6`; omitted in `b30s`) | [hdmi-rx-tx.md](hdmi-rx-tx.md), [edid-ddc.md](edid-ddc.md) |
| `0xFE00..0xFEBF` | Unmapped | MJPEG encoder (`0xFE00..0xFE67`) + SDRAM window 3 (`0xFE80..0xFEBF`, NV12 UV) | [video-pipeline.md](video-pipeline.md) |
| `0xFF00..0xFF1F` | `CHIP_ID` (`A7/B7 13 0A`), `0xFF10..0xFF13` = `02 01 00 00` (`CPU_CLK_SEL` `0xFF13`) (`MEASURED`) | `CHIP_ID` (`C7 13 0A`); `0xFF10..0xFF13` = `FF FF FF FF`, `0xFF13` replaced by `SFR 0xFC` (`MEASURED`) | [clocks-pll.md](clocks-pll.md) |

## 6. Indirect Bus Bridges

### 6.1 Bridge SFR Summary

| SFR | Name | Access | Status | Description |
|---|---|---|---|---|
| `0x8E` | - | R/W | INFERRED | Wait-state / MOVX stretch control (by Dallas/Synopsys `CKCON` analogy; `UNVERIFIED`: exact cycle count). Firmware brackets paged SDRAM window ops with `|= 0x07` / `&= 0xF9` (`src/ms2131/vendor_cmd_channel.c:L517-L520`, `src/ms2131s/vendor_cmd_channel.c:L186-L189`) |
| `0xD1` | `REGA_D0` | R/W | PROVEN | SFR Window A data byte 0 (LSB, 32-bit LE) (`src/ms2131/sfr_reg_window.c:L62`) |
| `0xD2` | `REGA_D1` | R/W | PROVEN | SFR Window A data byte 1 (`src/ms2131/sfr_reg_window.c:L63`) |
| `0xD3` | `REGA_D2` | R/W | PROVEN | SFR Window A data byte 2 (`src/ms2131/sfr_reg_window.c:L64`) |
| `0xD4` | `REGA_D3` | R/W | PROVEN | SFR Window A data byte 3 (MSB) (`src/ms2131/sfr_reg_window.c:L65`) |
| `0xD5` | `REGA_ADDR_L` | W | PROVEN | SFR Window A 16-bit DWC3 register address low byte (`src/ms2131/sfr_reg_window.c:L66`) |
| `0xD6` | `REGA_ADDR_H` | W | PROVEN | SFR Window A 16-bit DWC3 register address high byte (`src/ms2131/sfr_reg_window.c:L67`) |
| `0xD9` | `REGB_D0` | R/W | PROVEN | SFR Window B data byte 0 (LSB, 32-bit LE) (`src/ms2131/sfr_reg_window.c:L72`) |
| `0xDA` | `REGB_D1` | R/W | PROVEN | SFR Window B data byte 1 (`src/ms2131/sfr_reg_window.c:L73`) |
| `0xDB` | `REGB_D2` | R/W | PROVEN | SFR Window B data byte 2 (`src/ms2131/sfr_reg_window.c:L74`) |
| `0xDC` | `REGB_D3` | R/W | PROVEN | SFR Window B data byte 3 (MSB; commits 32-bit word and auto-increments address by 4) (`src/ms2131/sfr_reg_window.c:L75`) |
| `0xDD` | `REGB_ADDR_L` | W | PROVEN | SFR Window B 16-bit USB DMA RAM address low byte (`src/ms2131/sfr_reg_window.c:L76`) |
| `0xDE` | `REGB_ADDR_H` | W | PROVEN | SFR Window B 16-bit USB DMA RAM address high byte (`src/ms2131/sfr_reg_window.c:L77`) |
| `0xFF` | `BANK` | W | PROVEN | S-series upper 32 KiB CODE bank select (`0` or `1`; `UNVERIFIED`: bits `[7:1]` / readability; `docs/notes/s-series-map.md`) |

### 6.2 SFR Window A: DWC3 Controller Registers (`0xC110..0xC89F`)

`PROVEN` (`src/ms2131/sfr_reg_window.c:L84-L152`,
`src/ms2131s/sfr_reg_window.c:L72-L107`, `L171-L205`):

- Non-incrementing 32-bit little-endian register port to Synopsys DWC3 MMIO.
- Every access disables global interrupts (`EA = 0`), writes `REGA_ADDR_L`,
  `REGA_ADDR_H`, transfers `REGA_D0..REGA_D3` in ascending byte order, then
  restores `EA`. Interrupt disabling is mandatory because `usb_isr` shares the
  same address latch.
- Firmware maintains two identical function pairs: `reg_read32`/`reg_write32`
  (locals in `_XDATA_GROUP_` overlay for `main` context) and
  `reg_read32_b`/`reg_write32_b` (non-overlaid locals for `INT0`/shared
  context).
- Exposed to host via HID `0xB7`/`0xB8` with `sel = 0`
  (`src/ms2131/vendor_cmd_channel.c:L464-L484`).

### 6.3 SFR Window B: USB Controller DMA RAM (`0x0000..0xFFFF`)

`PROVEN` and `MEASURED` (`src/ms2131/sfr_reg_window.c:L155-L283`,
`src/ms2131/regbank_base.c:L32-L55`, `src/ms2131/usb_uvc_stream.c:L121-L133`,
`src/ms2131s/usb_uvc_stream.c:L62-L76`, `src/ms2131/dwc3.h:L38-L40`,
`L125-L126`, `src/ms2131s/dwc3_gadget.c:L693-L715`, `docs/notes/s-series-map.md`):

- **Separate address space**: Window B addresses the USB controller's internal
  64 KiB DMA RAM, NOT 8051 XDATA. Live silicon proof: on an enumerated MS2130S
  at High-Speed, reading XDATA `0xF800..0xF80F` and `0xFA00..0xFA3F` via HID
  `0xB5` returns `0x00` even while active EP0 TRBs (`DMA 0xF800`) and the DWC3
  event ring (`DMA 0xFA00`) are running (`docs/notes/s-series-map.md`).
- **Auto-increment**: Setting `REGB_ADDR_L/H` once allows streaming consecutive
  32-bit words by reading/writing `REGB_D0`, `REGB_D1`, `REGB_D2`, `REGB_D3` in
  order; accessing `REGB_D3` (`0xDC`) commits the word and advances the address
  by 4. `pb_write_desc` writes a 16-byte `struct dwc3_trb` in one burst, and
  `spi_flash_stream` streams 4-byte SPI bursts directly into `DMA 0x4000`
  starting with `REGB_D0 = 3` (Report ID 3) followed by `(D1, D2, D3, D0)`
  unaligned shifts (`src/ms2131/spi_master.c:L215-L239`).
- Every routine guards the address latch with `EA = 0` / restore.
- Exposed to host via HID `0xB7`/`0xB8` with `sel != 0`.

Controller DMA RAM buffer layout (`PROVEN`):

| DMA Address (Non-S) | DMA Address (S-Series) | Size | Consumer / Buffer |
|---|---|---|---|
| `0x0000` | `0x0000` | up to 4096 B / video half | Shared: `HID_FEATURE_OUT_BUF` (EP0 HID Report 2/3 OUT) and `VIDEO_DMA_A` (UVC video ping-pong half A) (`src/ms2131/usb_uvc_stream.c:L124`, `src/ms2131s/usb_device_ctrl.c:L23`) |
| `0x4000` | `0x4000` | up to 4096 B | `HID_FEATURE_IN_BUF` (EP0 HID Report 2/3 IN; `spi_flash_stream` target `0x40` page) (`src/ms2131/spi_master.c:L144`, `src/ms2131s/usb_device_ctrl.c:L22`) |
| `0x7800` | `0x7400` | `0x7800` (non-S) / `0x7400` (S) | `VIDEO_DMA_B` (UVC video ping-pong half B; also used by `int_ep_arm` for EP4 HID interrupt) (`src/ms2131/usb_uvc_stream.c:L125-L126`, `src/ms2131s/usb_uvc_stream.c:L68-L69`) |
| `0xF000`, `0xF200` | `0xE800`, `0xEC00` | 2x `0x200` (non-S) / 2x `0x400` (S) | `AUD_IN_DMA` ping-pong buffers for EP2 IN (`0x82` UAC capture; total `0x400` non-S, `0x800` S) (`src/ms2131/usb_uvc_stream.c:L129-L132`, `src/ms2131s/usb_uvc_stream.c:L72-L75`) |
| `0xF400`, `0xF600` | `0xF000`, `0xF400` | 2x `0x200` (non-S) / 2x `0x400` (S) | `AUD_OUT_DMA` ping-pong buffers for EP2 OUT (`0x02` UAC playback; total `0x400` non-S, `0x800` S) (`src/ms2131/usb_uvc_stream.c:L130-L132`, `src/ms2131s/usb_uvc_stream.c:L73-L75`) |
| `0xF800..0xF97F` | `0xF800..0xF97F` | 8 x `0x30` (3 TRBs/pool) | `trb_pool_base(n)`: `k=0` (`0xF800` EP0 OUT/IN), `k=1` (`0xF830` EP1 OUT), `k=2` (`0xF860` EP1 IN), `k=3` (`0xF890` EP2 OUT), `k=4` (`0xF8C0` EP2 IN), `k=5` (`0xF8F0` EP3 OUT), `k=6` (`0xF920` EP3 IN), `k=7` (`0xF950` EP4/HID IN) (`src/ms2131/regbank_base.c:L42-L55`, `src/ms2131s/dwc3_gadget.c:L693-L715`) |
| `0xFA00..0xFAFF` | `0xFA00..0xFAFF` | 256 B (64 x 4 B) | `DWC3_EVENT_BUF_DMA` hardware event ring (`src/ms2131/dwc3.h:L38-L40`) |
| `0xFB00..0xFCFF` | `0xFB00..0xFCFF` | `0x0200` (512 B) | `DWC3_EP0_OUT_BUF` (EP0 SETUP packets and OUT data stage; `portb_read_block_fb`) (`src/ms2131/dwc3.h:L125`, `src/ms2131/sfr_reg_window.c:L246-L262`) |
| `0xFD00..0xFFFF` | `0xFD00..0xFFFF` | `0x0300` (768 B; wraps in vendor) | `DWC3_EP0_IN_BUF` (EP0 IN data stage; `portb_write_block`) (`src/ms2131/dwc3.h:L126`, `src/ms2131/sfr_reg_window.c:L225-L242`) |

Note for `open-ms213x`: relocating EP0 IN to `0xF000`
(2,048 B, reclaiming unused `AUD_OUT_DMA`) on S-series avoids vendor wraparound
on full configuration descriptors, and assigning a dedicated HID IN buffer
(`0xEC00` V2 / `0xE400` V3) avoids sharing `VIDEO_DMA_B` ([usb-dwc3.md](usb-dwc3.md)).

### 6.4 Paged SDRAM Word Window (`0xF057`/`0xF058` -> XDATA `0x8000..0x8FFF`)

`PROVEN` (`src/ms2131/paged_word_window.c:L58-L105`,
`src/ms2131s/paged_word_window.c:L6-L57`,
`src/ms2131/vendor_cmd_channel.c:L513-L520`,
`src/ms2131s/vendor_cmd_channel.c:L514-L531`, `L629-L657`,
`src/ms2131s/osd_logo.c:L59-L64`, `L103-L124`):

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF057` | `0xF057` | - | W | PROVEN | `WIN_PAGE_LO`: low 8 bits of 15-bit page index (`word_index >> 10`) (`src/ms2131/paged_word_window.c:L61`, `L69`) |
| `0xF058` | `0xF058` | - | W | PROVEN | `WIN_PAGE_HI`: `[6:0]` high page bits (`word_index >> 18`), bit 7 (`0x80`) enables window at XDATA `0x8000..0x8FFF`; writing `0x00` closes the window (`src/ms2131/paged_word_window.c:L62-L71`, `L89`) |

Addressing mechanics:
- External SDRAM is addressed in units of 32-bit words (`index`, 24-bit word
  index in HID `0xD5`/`0xD6` and S `osd_logo.c`).
- Each window page holds 1024 words = 4096 bytes (`0x8000..0x8FFF`):
  - `page = index / 1024` (`index >> 10`) -> written to `0xF057` and `0xF058 | 0x80`.
  - XDATA byte address = `0x8000 + (index & 0x3FF) * 4`.
- **Doubled first-byte read (`PROVEN`)**: `winWordRead` reads byte 0 at `w`
  twice (`dst[0] = *(xdata *)w; dst[0] = *(xdata *)w;`) before reading
  `w+1..w+3` (likely discarding a stale first access on window open;
  `src/ms2131/paged_word_window.c:L75-L88`). `winWordWrite` and `z6`
  `osd_win_write32` write the 4 bytes once without doubling.
- **`SFR 0x8E` bracketing (`PROVEN` code / `INFERRED` role)**: HID `0xD5`/`0xD6`
  (both families) and S `sdram_read`/`sdram_write` (HID `0xE7` with
  `hid_mem_sel != 0`) wrap `winWordRead`/`winWordWrite` with `SFR 0x8E |= 0x07`
  before and `SFR 0x8E &= 0xF9` after (`src/ms2131s/vendor_cmd_channel.c:L186-L189`,
  `L633-L656`). Note `z6`'s `osd_win_write32` (`src/ms2131s/osd_logo.c:L116-L124`)
  does not touch `SFR 0x8E`.
- **Interrupt concurrency hazard (`UNVERIFIED`)**: HID `0xD5`/`0xD6` executes in
  `INT0` context and writes `0xF057`/`0xF058`, sharing the window register with
  `z6` main-loop `osd_win_write32` (`docs/notes/s-series-map.md`).

### 6.5 32-Bit HDMI RX MMIO Port (`0xE000..0xEFFF`)

`PROVEN` (`src/ms2131/reg32_port.c:L55-L160`,
`src/ms2131s/reg32_port.c:L13-L100`, `src/ms2131/vendor_cmd_channel.c:L395-L438`):

- The Synopsys DWC HDMI RX block (`0xE000..0xEFFF`) consists of 32-bit
  little-endian registers mapped directly in XDATA.
- Firmware reads and writes all 4 bytes sequentially (`addr+0..addr+3`) via
  `win_read`/`read32` and `win_write`/`write32`, and performs RMW via
  `reg_modify32`/`reg_set_bits32`/`reg_clear_bits32`.
- In HID `0xB5`, reads inside `0xE000..0xEFFF` perform a dummy read of the
  32-bit word base (`addr & ~3`), execute 4 NOPs, then read either 4 bytes
  (when 4-byte aligned) or the target byte after a second base read (when
  unaligned) (`src/ms2131/vendor_cmd_channel.c:L399-L438`).

## 7. Cross-Variant Comparison Matrix

| Property | `ms2131` | `lib2027` | `b31s` | `b30s` | `z6` |
|---|---|---|---|---|---|
| CODE layout | Flat 64 KiB (63,287 B) | Flat 64 KiB (63,958 B) | 3x32 KiB banked | 3x32 KiB banked | 3x32 KiB banked |
| `SFR 0xFF` banking | None | None | Yes (banks 0, 1) | Yes (banks 0, 1) | Yes (banks 0, 1) |
| `?B_CURRENTBANK` (DATA) | None | None | `0x1F` | `0x1A` | `0x1F` |
| Initial `SP` | `0x4B` | `0x4B` | `0x4B` | `0x4B` | `0x58` |
| Interbank thunk slots (`0x0144`) | None | None | 102 (3 nulls `[25,34,36]`) | 75 (0 nulls) | 104 (3 nulls `[25,34,36]`) |
| Common overflow (`D:`) | None | None | `D:DDD9..E044` | None | `D:DFF3..E971` (24 B free in C/B0) |
| `?C_INITSEG` records | 112 | 115 | 168 | 138 | 178 |
| `REENUM_FLAG` | `X:0x7F02` | `X:0x7F02` | `X:0x3F02` | `X:0x3F02` | `X:0x3F02` |
| `cmd_buf` / `config_desc` | `X:0x12B4` / `X:0x1341` (1545 B) | `X:0x12B5` / `X:0x1342` (1545 B) | `X:0x12C2` / `X:0x1350` (2048 B) | `X:0x12C2` / `X:0x1350` (2048 B) | `X:0x12C2` / `X:0x1350` (2048 B) |
| DMA `VIDEO_HALF` | `0x7800` | `0x7800` | `0x7400` | `0x7400` | `0x7400` |
| DMA Audio IN / OUT | `0xF000/F200`, `0xF400/F600` | `0xF000/F200`, `0xF400/F600` | `0xE800/EC00`, `0xF000/F400` | `0xE800/EC00`, `0xF000/F400` | `0xE800/EC00`, `0xF000/F400` |

## 8. Known Errata / Do Not Hallucinate

- **`SFR 0xFF` readability is `UNVERIFIED`**: No firmware image ever reads
  `SFR 0xFF`, and `SFR 0xFF` is deliberately excluded from the HID `0xC5`/`0xC6`
  SFR whitelist. Likewise, banks 2 and 3 are never dispatched by any image, so
  whether silicon decodes `SFR 0xFF` bits `[7:1]` is `UNVERIFIED`.
- **Window B DMA RAM is NOT 8051 XDATA (`MEASURED`)**: Never conflate
  `DMA 0x4000` (HID IN buffer), `DMA 0xE800` (S audio IN), `DMA 0xF800` (EP0
  TRB pool), or `DMA 0xFA00` (event ring) with XDATA addresses (`0xE800` is
  HDMI20 SCDC, `0xF800` is non-S MJPEG, `0xFA00` is EDID RAM)
  (`docs/notes/s-series-map.md`).
- **`SFR 0x8E` is only `INFERRED` as `CKCON`**: Calling `SFR 0x8E` a MOVX wait
  stretch register is an analogy with standard Dallas/Synopsys 8051 cores; it
  is NOT a CPU clock divider, and its exact wait-cycle encoding is `UNVERIFIED`
  (`docs/notes/s-series-map.md`).
- **XDATA is NOT zeroed at reset (`MEASURED`)**: `STARTUP.A51` clears IDATA
  only. Boot ROM copies flash `0x00..0x2F` to `X:0x1FD0..0x1FFF` before jumping
  to `CODE 0x0000`, and no firmware instruction writes `0x1FD0..0x1FFF`
  (`docs/notes/container-spec.md`).
- **HID `0xB5`/`0xB6` IDATA aliasing (`PROVEN`)**: When the high address byte
  is `0x00`, HID `0xB5` reads 8051 IDATA (`0x00..0xFF`;
  `src/ms2131/vendor_cmd_channel.c:L363-L373`) and HID `0xB6` writes 8051 IDATA
  (`src/ms2131/vendor_cmd_channel.c:L447-L452`), making XDATA `0x0000..0x00FF`
  unreachable over `0xB5`/`0xB6`.
