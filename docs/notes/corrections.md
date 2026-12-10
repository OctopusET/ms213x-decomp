# Technical Corrections Ledger

Every substantive claim made during analysis and later disproved, paired with what replaced it and the evidence that settled it. Cite entries by title, not by number.

## 1. Hardware, Registers, and Protocol

### `0xF100..0xF14B` is the per-endpoint USB DMA streamer, not a PLL or RGB LED block

- **Was**: `0xF100..0xF14B` was classified as a PLL / fractional divider (from inline constant calls near `0xF140..0xF14B` mistaken for float helpers), and `0xF120..0xF12A` on non-S was associated with `RGBLed`.
- **Is**: `0xF100..0xF14B` consists of three `0x20`-byte per-endpoint USB DMA streamer blocks: `0xF100..0xF10D` (slot 5), `0xF120..0xF12E` (isochronous video streamer: `uvc_stream_start` `0x4DD6` writes buffer address `0xF128:0xF129`, transfer window `0xF126:0xF127`, packet size `0xF12A`), and `0xF140..0xF14B` (slot 4). The `lcall 0x1126` inline-byte sites are `?C?LSTKXDATA` (long constant store), not float helpers; `uvc_ep_program` writes ring bases, lengths, and buffer pointers to both `0xF140..0xF14B` and `0xF100..0xF10D`. MS2130 constants (`F100=5`, `F10D=0xFA`, `F140=0x0D`, `F14B=0x8A`, `F120=0x80/0x05/0x89`) are EP 5, 4, and 7 streamer setups. The fractional-N PLL is at `0xD140..0xD150`. On the S die, `0xF120..0xF12A` is a separate memory fill engine (Section 2).

### `0xFD80` and `0xFDE0` are two separate I2C engines, not one shared bus

- **Was**: `0xFDE0` was described as a single shared I2C master serving both DDC (`0x50`) and an audio codec via slave-address register `0xFD80`.
- **Is**: page `0xFDxx` holds two independent I2C engines with distinct status registers (`0xFD17` vs `0xFD1C`), distinct acknowledge masks written to `0xFD20` (`0x0C` vs `0x03`), and separate driver routines. `0xFD80` is the DDC master (so `0xFD81` `ddc_offset` is unaffected by `0xFDE0`); `0xFDE0` is a second serial master.

### `0xFDE0` is a board-option serial master, not an MS2131-family feature or DDC/PLL mailbox

- **Was**: `0xFDE0` was attributed to the MS2131 chip family and named a "DDC/PLL mailbox" (`mbox_exec`, `MBOX_*`, `ddc_bus_select`), with `0xFDE3` reported unreferenced and the bus assumed to drive an I2C codec at `0x34`.
- **Is**:
  - **Board option, not family**: present in all four MS2131 images and in `MS2130S_V1.2.4.1_ZNXC005`, while same-chip same-version `MS2130S_V1.2.4.1_ZNXC008` never touches any of its nine registers.
  - **Bus master**: `0xFDE1` = register index, `0xFDE2..0xFDE3` = 16-bit write argument (`0xFDE3` written via `INC DPTR` in `0x3CB6`), `0xFDE4..0xFDE5` = 16-bit read result, `0xFDE6` = go (`0x01` read, `0x10` write), `0xFD1C[1:0]` = status, `0xFD20` = ack, `0xFD04[1:0]` = mode (`0xEAA4` `serial_master_mode_apply`, `0xEC54` `serm_mode_select`, `0x8478` external device PLL setup). Renamed `serm_read16`/`serm_write16`/`SERM_*`.
  - **Codec bus**: on MS2131 `0xFDE0` sends 16-bit words with no slave address; the bit-banged I2C writer at `0xCA27` sends 8-bit address `0x20` (LK621 ADC) using a 24-pair table at `0x1B93`.

### `0x7EA8` is the audio route applier and `0xF0A0..0xF0A6` are the mixer, not pads

- **Was**: `0x7EA8` was read as a pin-function selector driving pad registers `0xF0A0..0xF0A6`, and the `0x20` bit-banged device and MS2131S I2S bring-up were unidentified.
- **Is**: `0x7EA8` applies the vendor `audio_route_t` configuration (`mix3_mode` `1..7` via `0xB6DA` writes `0xF0A0..0xF0A3`; `i2s1_mode` `9..12` writes `0xF0A4..0xF0A6`). Live MS2131 reads `08 FF 09 FF 08 00 01` (`mix3_mode = 5`, `i2s1_mode = 9`). The `0x20` bit-banged device is the LK621 ADC (`lk621_en`). The MS2131S I2S bring-up is `z6 B1:D6A8`, executed at every boot. See [audio-routing.md](audio-routing.md).

### Reference schematic netlist is in the OrCAD DSN; mic codec is `I2SIN_SD0`

- **Was**: the OrCAD DSN schematic was thought to contain placed graphics without pin connectivity, leaning toward `I2SIN_SD1` for the mic codec.
- **Is**: DSN pages carry wire endpoints, net aliases, and pin hotspots. CJC8988 `ADCDAT` connects to `I2SIN_SD0` (1-based `I2SIN1` in route tables), ES7240 line ADC connects to `I2SIN_SD1`, and `GPIO14` connects to the mic jack detect contact. See [audio-routing.md](audio-routing.md).

### MS91xx GPL host driver corrections (HID `0xFE`, SPI SFRs, I2C sbits, `0xF01F`, `0xFB07`)

Cross-checking MacroSilicon's GPL MS91xx driver against MS2131 firmware and live dumps ([host-driver.md](host-driver.md)):

- **HID `0xFE`**: "no HID command `0xFE`" holds only for `USBVideoDownloadTool` (which uses `01 FF FF` / `01 FD FD` for images >= 512 KiB). `usb_device_hid.h` names `0xFE` `ERASE_FLASH_ALL`, and MS2131 implements it (`vendor_cmd_channel.c`).
- **SPI master SFRs**: `0xC8` is command/status (bit 7 polled for done, `0xC0` written after every word), `0xC9` is data, and `0xCA[7:6]` is mode -- refuting the earlier `0xC8 SPI_CFG` and `0xCA SPI_DAT` guesses.
- **`i2c_bitbang.c` sbit names**: `P2` is pin data and `P3` is direction (`1` = input), so `P2.3`/`P2.4` are `sda`/`scl` and `P3.3`/`P3.4` are their directions (the code is correct; the names were inverted).
- **`0xF01F = 0x10` as MS2131/MS2130 difference**: all 26 MS2131 dumps from 2026-09-29 read `0x00`. Firmware save/restore at `0x3D4F` brackets USB descriptor staging (and `0xCA27` clears bit 7 only). Host flashers set bit 4 without clearing it, so the `0x10` seen on 2026-09-05 is likely host-flasher residue (`HYPOTHESIS`).
- **`0xFB00..0xFB0E`**: HDMI transmitter bank (not "Unidentified"); `0xFB07` bit 1 is TX video mute (`1` = muted).

### HDMI TX is `0xFB00` behind an indirection; `0xD090` (`0x7870`) is dead code

- **Was**: `0xD090..0xD0AB` (driven by `0x7870..0x7967` with nibble ramp `32 54 76` at `0xD098`) was hypothesized as the HDMI loop-out transmitter because MS2130 never writes it.
- **Is**:
  - With a live loop-out chain (source -> MS2131 -> MS2130S locked at 1920x1080@30, hblank 280, vblank 45), `0xD080..0xD0CF` read unchanged and `0xD000..0xD3FF` changed `0` of `1024` bytes (while `0xE000` changed 67, `0xF800` 258, `0xFC00` 22).
  - The loop-out E-DDC master is `0xFD80` (`0xFD80 = 0x50`, `0xFD88` segment pointer; `MOV DPTR,#0xFD8x` counts: MS2131 13, MS2131S 12, MS2130 0, MS2130S 0).
  - The HDMI transmitter bank is **`0xFB00`**, accessed with zero `MOV DPTR,#0xFBxx` immediates via helper `0x3AC7` (`0xFB00 + ([0x1027] << 8)`, 26 call sites, `[0x1027] = 0x00`). `0x6746` builds AVI InfoFrames (`82/02/0D`, seed `0x91`, send `0xFB0E.6`) and `0xBD17` builds Audio InfoFrames (`84/01/0A`, seed `0x8F`, send `0xFB0E.5`); locked MS2131 reads `0xFB08..0xFB0F = 00 01 84 0a 00 00 60 00` (all zero when unlocked or on MS2130).
  - `0x7870` (`0x7863`, keying a 20 x 18 B IEC 60958 rate table at `0xF31E` to write `0xD091..0xD093` and `0xD096..0xD09A`) is dead code: reached only via `0xDD3C` from `0x7EA8` cases `8, 10, 12, 15`, while all callers pass `5, 7, 9`.

### HDMI PHY `0xE2E0` and `0xD0AF` indirect writes were already in the dumps

- **Was**: `0xE2E0` and `0xD0AF` indirect writes were listed as the primary unrecovered blocker to open HDMI capture firmware.
- **Is**: `0xE2E0` reads `0x0018001A` (`1a 00 18 00` LE) in all non-S dumps, computed at `0x9458` as `(xtal_MHz << 16) | (xtal_MHz * 11 / 10)` (verified by emulation at 12, 24, 27 MHz). The `0xD0AF` writes are eight literal `(index, value)` pairs: `(0x02,0x2260)`, `(0x27,0x1394)`, `(0x28,0x24DA)`, `(0x29,0x1291)`, `(0x2A,0x324A)`, `(0x2B,0x0002)`, `(0x2C,0x0100)`, `(0x2D,0x0000)`, plus `(0x08,0x0020)` and three `0x111F` writes via `0xEFDC`.

### Pad configuration block was shifted by one register

- **Was**: bring-up documented `F017=F018=F019=0x22; F01A=F01B=0x88; F01C=0x82`, and `0xF01D` was claimed to read `0x00`.
- **Is**: `0x33FD` writes `0x22` four times, giving `F017..F01A = 0x22`, `F01B..F01C = 0x88`, `F01D = 0x82` (confirmed in all 11 live dumps: `22 22 22 22 88 88 82`).

### `0xF900` is the DDC EDID RAM, gated by `0xF062` bit 7

- **Was**: `0xF900..0xFAFF` was reported as not being EDID RAM because it read `0x00` or `0xFF`.
- **Is**: `0xF062` bit 7 gates the window (`regSetBits(0xF062, 0x80)` at `0xC90A`, `regClearBits` at `0xC928`). With `0xF062 = 0x80`, `0xF900` reads all 256 EDID bytes matching XDATA `0x22F0` (`00 ff ff ff ff ff ff 00 21 57 31 21 ...`, block 0 checksum `0x2D`).

### `B7_1` frame buffer: exact pixel match, requires open UVC stream, temporal mosaic

- **Was**: `B7_1` was fitted as `v4l2 = 1.607 * B7_1 - 50.5` (`R^2 = 0.99998`) and claimed readable without an open UVC stream.
- **Is**:
  - `B7_1` is byte-identical to the output frame (modal bytes within 1 count across 5 test colours). The linear fit came from unsettled early frames (`v4l2-ctl --stream-count=3`); discard ~40 initial frames before measuring pixels.
  - Without an open UVC stream, `B7_1` returns `Y=16, Cb=Cr=128`. With a stream open, the pipeline overwrites the buffer concurrently (6 rapid 64-byte reads at one offset return 6 colours; header byte 11 cycles `0..7` with no spatial correlation).

### `0xE160`, `0xF6A2`, and `0xF070` field widths and domains

- **`0xE160`**: 24-bit LE frame period at 24 MHz (`fps = 24e6 / value`, exact to 2 decimals across 23 modes; 24 MHz crystal on XTIN pin 28 / XTOUT pin 29), not 16-bit at 26 MHz / 64.
- **`0xF6A2`**: output `htotal` (`2370`, tracks requested capture format; whole `0xF6Ax` block is output-side; `0xF6A4` = `1125` vtotal), not input `htotal` (`0xE14E` = `2200`).
- **`0xF070`**: 24-bit LE frame size in bytes (confirmed on 438 MJPEG frames; YUYV sizes are multiples of 256 so byte 0 was always `0x00`, which hid the width when reading `0xF071` as 16-bit `pixel/128`).

### USB serial provenance across families

- **Was**: `20210623` / `20210621` were assumed to be fixed USB serials on all devices, then later assumed never reported anywhere.
- **Is**: non-S parts report per-unit serials stored at flash `0xFC40..0xFC47` ([container-spec.md](container-spec.md)); their images still contain unused `20210623`/`20210621` descriptors (e.g., MS2130 `0x01CA4`, `0x01CB9`). S-series parts report those build-constant UTF-16LE flash descriptors directly (`20210629` on MS2130S, `20210623` on MS2131S).

### Timers, UVC/UAC `0xF8xx`, `0xEF80` events, `0xFC00` audio clock, and `GHWPARAMS3`

- **SFR `0xBC..0xBF` / `0xF051..0xF054`**: timer 1 and timer 0 registers, not free-running counters.
- **`0xF8xx`**: UVC + UAC payload configuration, not MJPEG-only (`0xAFF5` writes UAC sample rate to `0xF842..0xF847` and sets `0xF841.3` in all video modes; `0x7FA8` writes `0xF804`, `0xF805`, `0xF80C`, `0xF80D`, `0xF820`, `0xF823`, `0xF824` in MJPEG).
- **`0xEF80..0xEF83`** (previously `0xEF80`/`0xEF82`): write-one-to-clear event word (firmware tests bits `2..4, 15, 18, 19, 22..25, 27` and writes back to `0xEF88`), not free-running counters.
- **`0xFC00..0xFC3B`**: audio clock generator and serial engine (`0x73DB` driven by HDMI audio sample rate, `0xFC01.4` ACR validity, `0xFC3B.0` clock measurement), not a USB streaming engine.
- **`GHWPARAMS3`**: `0x0514A085` (10 endpoints, 5 IN, 10 transfer resources) in live RAM (`0x129C` MS2130S, `0x128C` MS2131/MS2130; `num_eps` `0x12AC = 0x0A`), not 16 endpoints (`0x10 << 12`).

### MS2109 magic byte order table was byte-swapped

- **Was**: an earlier summary transcribed storage-1/2 magics as 16-bit constants and storage-4 as bytes, claiming `MS2109-CLEAN` (`A5 5A`) was in MS2109S order.
- **Is**: on-disk bytes from `USBVideoDownloadTool`'s set-magic methods are MS2130/MS2130S/MS9132 (`FUN_0040FBF0`) `5A A5 / 69 96 / 3C C3`, MS9120 (`FUN_00413890`) `A5 5A / 96 69 / C3 3C`, MS2109 (`FUN_0040DB20`) `A5 5A / 96 69`, MS2109S (`FUN_0040F360`) `5A A5 / 69 96`, MS2106S (`FUN_0040A3B0`) `5A A5`, MS2106XX (`FUN_0040C6C0`) `08 16 / 32 64`. `A5 5A` is the normal MS2109 order. See [container-spec.md](container-spec.md).

## 2. S-Series Architecture and Behaviour

### HID report ID 0 reaches flash program at SS/HS; Full Speed uses raw path

- **Was**: report ID 0 on MS213xS was initially described as simply unsupported, and later described unconditionally as routing to flash page program without distinguishing link speed.
- **Is**: S `SET_REPORT` first tests link speed `gadget[0xE4]` = XDATA `0x12A0` (`b31s C:78A4`, `b30s C:4FBC`, `z6 C:7B95`). At SuperSpeed (`5`) or High Speed (`3`), `wValue` other than `0x0301`/`0x0302` (`z6 C:4431`) enters `flash_write` (`C:44A5` -> thunk `0x0293` -> `B1:B685`), issuing `WREN 0x06`, `PP 0x02` at IRAM `0x27..0x2A` with 0 data bytes, and `RDSR 0x05`, leaving WEL set (verified on `b31s` and `b30s`). At Full Speed (`2`), all S images take the raw MS2131 path where report 0 executes all opcodes (including `F6`/`FE`) and report 1 (`01 ..`) hits no case. Host rule: report ID 1 only, and only at SS/HS (never point report-0 tools at `345f:2132`/`2133`). See [s-series-map.md](s-series-map.md).

### Bench S builds do program the `0xFE80` window block

- **Was**: `b31s` and `b30s` were reported to have no `0xFE8x` writes because they lack the Logo fill engine.
- **Is**: fill engine and logo are absent, but all five censused S images (`z6`, `xs`, `b31s`, `z8`, `b30s`) store window offset `0x0900` (`b31s B1:83D3`) and write 24 `0xFE8x` registers on the NV12 path (`b30s B1:95A7` writes `F861`, `F86B`, `FE81`, `FE8B` on UVC commit; `z8`, `b30s`, `xs` also address `FE99`/`FE9A + offset`).

### S `0xF130` is not `0xF030` moved

- **Was**: `F030 -> F130`, `F031 -> F131`, `F03A -> F135` were read as direct register relocations.
- **Is**: `0xF130[1:0]` is the input colour code (`0` RGB, `1` 4:4:4, `2` 4:2:2, `3` 4:2:0; `z6 B1:D1FA` `regModify F130, 0x03`; harness MS2131 `0x4288` vs `z6 B1:D194`, `z8 B1:A8AB`), matching MS2131 `0xF039[1:0]` below 2160 lines; the 4:2:0 flag is `0xF131` bit 5 (MS2131 `0xF030` bit 5). Only `F030.4 -> F130.4` remains a candidate pairing (`UNPROVEN`). `z8` and `b30s` write `0xF130[1:0]` a second time in `frame_rate_apply`.

### S PLL lock wait differs in `XSKJ001`

- **Was**: all S images were said to share one lock-wait routine polling `base + 0x16[2:0] == 7` up to 100 times (`z6 B1:D981`).
- **Is**: seven images have that routine, while `xs` (`XSKJ001`, `B1:A131`) retries up to 10 times (`[0x1D75] < 10`) when status bit 1 is clear, toggling `0xF00E` bit `n` off/on (`B1:A187..A1AD`, `B1:A178 20 e1 35`; 1100 polls and 20 `0xF00E` writes at status `0`/`1`), and its instance 5 routine falls through into it.

### S `0xF620..0xF64F` is a live timing block

- **Was**: S `0xF620..0xF64F` was paired with unused non-S `0xF720..0xF74F` as a block firmware never writes.
- **Is**: S firmware writes `0xF622..0xF65C` on every mode apply (`out_timing_apply`, stage-2 sizes). Live MS2130S dumps confirm it: `2026-09-30` reads `F638=0320`, `F63A=020D`, `F640..F646 = 64 704 20 500` (RGB24 640x480@30); `2026-09-06` reads `F638=3000`, `F63A=1640` (NV12 2560x1080@60). Only the idle unstreamed MS2131S dump held reset defaults.

### `0xF07F`, `0xF080`, `0xF152`, `0xF9A3`, `0xFDFC`, `0xFEE4`, `0xFE90` are byte-scan false hits

- **Was**: these seven addresses were reported as MS2131S-only registers.
- **Is**: no S image (`z6`, `z4`, `xs`, `b31s`, `z8`, `b30s`) accesses any of them. Every raw `90 hi lo` lies inside another instruction: `z6 B1:B54E 74 90` (`F07F`), `B1:D5C9 90 1B 90` (`F080`), `C:6762 12 47 90` (`F152`), `B0:A73B 12 8D 90` (`F9A3`), `B0:8D3A B1 90` (`FDFC`), `C:4060 34 90` (`FEE4`), `b31s C:7263 12 6F 90` (`FE90`).

### Bank 0 of ZNXC builds is not full; S bank switch is `L51_BANK.A51` and `MOVC` follows SFR `0xFF`

- **Was**: ZNXC bank 0 was measured as 32744 B ("full to within 24 B"), `0x00F1` was called dead library code, and `MOVC` banking was marked untested.
- **Is**:
  - `z6` bank 0 holds 14565 non-`0xFF` bytes and ends at `0xB082`; `0xDFF3..0xE971` (2431 B; `z4`: `0xE00D..0xEA19`) is duplicated common overflow, and `0xFFD0..0xFFE7` copies `C:7FD0..7FE7`. Only common is full.
  - `0x00F1` (`_SWITCHBANK`) and `0x0100..0x0143` match `C51/LIB/L51_BANK.A51` V2.22 mode 4 byte for byte.
  - `MOVC` follows SFR `0xFF`: `z6 C:18B0` fetches 4 inline bytes by `MOVC` after its return address from 58 bank-0 and 14 bank-1 call sites.

### `0xE2E0 = 48` on MS2131S is CPU clock, not a 48 MHz crystal

- **Was**: `0xE2E0 = 0x00300034` on MS2131S was read as a 48 MHz crystal or PLL reference.
- **Is**: `0xE2E0` is written from `cpu_clock_set`'s argument (`(clk_MHz << 16) | (clk_MHz * 11 / 10)`). `z4`, `z6`, `z8`, `b31s` call `cpu_clock_set(48)` (programming PLL 0 and `SFR 0xFC = 1`, replacing MS2131 `0xFF13` bit 0); `xs`, `s0417`, `s1029`, `b30s` call `cpu_clock_set(24)`. Whether measurement counters behind `fps = 24e6 / E160` use crystal or CPU clock on S remains unmeasured.

### `0xF120..0xF12A` on the S die is a memory fill engine, not an RGB LED block

- **Was**: `0xF120..0xF12A` in Guermok Logo builds was labeled an "RGBLed" hardware block.
- **Is**: `z6 B1:DD3B..DE0C` drives it as a memory fill engine (32-bit word, 24-bit length, 24-bit start, `F120 = 0x03`, poll bit 1): fills `0x100000` words with `0x80008000`, or for NV12 `0x0A0000` words then `0x040000` words of `0x80808080`. The RGB LED is bit-banged on port pins.

### `?C?LMUL` is in `C51L.LIB` and the S library region starts at `0x12E0`

- **Was**: 63 of 65 routines were matched in `C51L/S/C`, `?C?LMUL` was reported missing from all libraries, and library code was placed at `0x13B0`.
- **Is**: `?C?LMUL` is at `z6 0x1612` (79 B, `C51L.LIB` offset 5766, inside `0x12E0..0x1BDC`); `?C?SLDIV` is at `C:00AD` (`C51L.LIB` offset 6327); 65 of 65 modules match. Library code begins at `0x12E0` (`0x13B0` is `?C?COPY`, `0xD0` into a 246-byte module). `.LIB` files are byte-identical across Keil 9.56, 9.59, 9.60a, and 9.61.

## 3. Toolchain, Compiler, and Linker

### S-series linker is `LX51 V4.66.66.0` (9.56), not 9.61 (`V4.66.100.0`)

- **Was**: `INIT.A51`'s `INIT_IorP` at `C:0030` was cited as proving Keil C51 v9.61 built and linked S, and common-code duplication was thought to require manual forcing because `LX51 V4.66.100.0` stopped at `ERROR L138`.
- **Is**:
  - `INIT.A51`, `STARTUP.A51`, `L51_BANK.A51`, and `C51{L,S,C,BL}.LIB` are SHA-256 identical across Keil 9.56, 9.59, 9.60a, and 9.61, so they do not identify a release.
  - S objects mix C51 V9.56 (5 files) and V9.60.7.0 (`hdmi_tx_ddc.c` in MS2131S).
  - Without `OBJECTADVANCED`, `LX51` duplicates common overflow automatically. With `OBJECTADVANCED`, `V4.66.100.0` fails `L138` and produces overlapping segments (`WARNING L30`, 36/36 MS2131 links, 13/16 random small programs) from unneeded `Jcc $+4; AJMP` islands (`NOAJMP` removes all `ACALL`); `z6`/`b31s`/`z8` have 0 such islands (0/120, 0/109, 0/82).
  - On a 2046-byte banked `OBJECTADVANCED` test, `V4.66.66.0` (9.56) and `V4.66.93.0` (9.59) link cleanly while `V4.66.97.0` (9.60a) and `V4.66.100.0` (9.61) give 3 x `L30`. Licensed full-tree links separate the remaining two: `V4.66.93.0` places common overflow at bank start (16/16), while only `V4.66.66.0` places it after the banks as in S. See [s-series-map.md](s-series-map.md).

### Two C51 compilers built the MS2131 image, not one

- **Was**: the MS2131 image was assumed to be compiled solely by C51 V9.60.7.0 (Keil 9.61), and an earlier ledger entry concluded "there is no compiler difference" before older binaries were tested.
- **Is**: testing extracted C51 `V9.56.0.0` (2016), `V9.59` (2018), `V9.60a` (2019), and `V9.60.7.0` (2022) proved genuine codegen differences (`0x4989`: 561 B / 2 hunks under V9.56 and V9.60.7.0 vs 567 B / 10 hunks under V9.59 and V9.60a; 103 open rows split 48 identical / 55 differing; `0xAE7B` 129 B and `0xE7F3` 13 B matched exact under V9.56 only, while `0xB88F` and `0x7DA8` were identical across all four). Full-tree result: 10 files (621 rows) require `V9.56` (77 rows / 4417 B miss under `V9.60.7.0`), while `hdmi_tx_ddc.c` and `ep_num_fracpll.c` (120 rows) require `V9.60.7.0` (16 miss under `V9.56`, 66 under `V9.59`/`V9.60a`). No file mixes versions; six distinct codegen differences (A..F) separate them. See [keil-c51-codegen.md](keil-c51-codegen.md).

### The 0/1 template is `OMF2`, and no MS2131 row uses `OBJECTADVANCED`

- **Was**: `MOV Rn,#0 / Jcc / MOV Rn,#1` was attributed to `OBJECTADVANCED` (5 rows: `0x7626`, `0xE9AB`, `0xEB42`, `0xEE9C`, `0xEFE8`), and earlier tests had claimed `OBJECTADVANCED` for the bit-return idiom (`0xE7AA`) because `tools/c51match` could not parse blank `OBJECTADVANCED` listings.
- **Is**: `OBJECTADVANCED` implies `OMF2`, and `OMF2` alone emits the template. All five rows match under `OMF2` without `OBJECTADVANCED` (`0xEFE8` `f0b0_bit2_get`: `MATCH span=12` under `CODE SMALL "OPTIMIZE(8,SPEED)" OMF2`, vs 13 B without `OMF2`). Placement settles it: `OBJECTADVANCED` moves `0xEFE8` after CONST at `0xF72B`, whereas `OMF2` lands it at `0xEFE8` and drops whole-link diffs from 7492 to 5821 bytes. (Earlier `OMF2` misses had invalid `PACK(6)` left on the command line.)

### MS2131 was not built with `OBJECTADVANCED` + LX51 code packing

- **Was**: `OBJECTADVANCED` + LX51 packing (`?L?COMxxxx`) was considered a candidate for MS2131's shared blocks, with "tail jump into runtime" proposed as a linker discriminator.
- **Is**: across 22 already-matched MS2131 rows (156..689 B, evidence 90..589), `OBJECTADVANCED` + packing at best `MINOPTLENGTH(6)` breaks 13 of 22 rows (3886 B; only 1 row above evidence 143 survives) because `OBJECTADVANCED` disables C51's own `ComNNNN` extractor (`0x3D4F` inlines `74 32 f0 e4 a3 f0` instead of `12 33 62`). Moreover, MS2131 contains 11 `LJMP`s within `SJMP` range (`NOAJMP` blocks `ACALL`/`AJMP` but not `LJMP -> SJMP`). `0x8E2E` compiles to a tail-jumping `Com0004` without linking, refuting the linker discriminator. Earlier candidate rows `0xEC6A`, `0xEB42`, `0xEE9C` match plain C51 via `off = 1; if (hpd) off = 0;`, while `0xDBE8` and `0xB7B6` do not match under `OBJECTADVANCED` at all.

### Keil licence is bound to the install directory, not the compiler version

- **Was**: `C51 V9.56` ran in evaluation mode (failing > `0x800` B links with `L52`/`L250`), appearing to block whole-program linking.
- **Is**: copying `C51_956.exe` into the licensed Keil install directory activates the licence (linking a 4014-byte object cleanly), while copying licensed `V9.60.7.0` elsewhere drops to Eval.

### Source idioms mistaken for compiler differences

Six claimed compiler differences proved to be C source or directive choices (diagnostic: any difference uniform across all four C51 releases is a source difference):

1. **Generic pointer load (`e0 fb a3 e0 fa a3 e0 f9`)**: inlined under `SPEED`, library call under `SIZE` (11 sites matched unmasked: `2f8b`, `37a4`, `3a7c`, `7971`, `8e7f`, `9f63`, `a3f1`, `a958`, `d19c`, `d712`, `d8ed`).
2. **Extracted block ending in jump into runtime (`0x8E2E`, `0x8EC0`)**: happens when a statement follows the repeated operation at its call sites (`OPTIMIZE(9)`).
3. **Loop compare `0e ee b4 80 XX`**: `do { ... } while (++i != 128);` (vs `for`/`while` emitting `be 80 XX`).
4. **Unfolded code-pointer increment (`0x53A3`, `0xD1B6`: `90 <bd> a3 e4 93`)**: pointer walk `p++; v = *p;` (vs `bd[1]`, which folds in all builds).
5. **Spurious `ANL A,#7` (`0x38AB`, `0xE8D4`)**: source had redundant `& 7` on `(unsigned char)(s >> 5)` before a full-byte switch.
6. **`A`-first stores (`0xA275`, `0xA277`, `0xA2CC`)**: whole-module moved-load composition in `usb_device_ctrl.c` (`0xBE91`'s `A=2` site enters at `0xA277`; same under V9.56 and V9.60.7.0), not a scheduler difference.

(Unfolded `LCALL; RET` `12 xx xx 22` appears in 59 matched rows; only the `0xDCB6` interaction after a Com call remained open.)

### C51 lifts repeated runs inside a single function, including calls

- **Was**: C51 was claimed never to extract within one function or across a call (`0x202F`).
- **Is**: at `CODE SMALL OPTIMIZE(9,SPEED)`, two sites inside one function lift; the run may contain `LCALL`, exit with live `A`, and absorb a trailing `MOV DPTR`. Runs without calls become `ComNNNN` `FUNCTION` records; runs containing calls stay inside the enclosing `?PR?` segment as `L?nnnn` (unaddressable by per-function listing oracles). Budget-driven: dead-exit lifts at 9 B (not 6 B), live-`A` at 13 B (not 11 B). `0x1B03..0x2039` (1334 B) holds 9 such `L?` blocks (`0x1F2F`, `0x1F6E`, `0x1FBD`, `0x1FDB`, `0x1FEC`, `0x2003`, `0x2011`, `0x2024`, `0x202F`, 266 B total; 8 of 9 reproduced byte-exact = 249/266 B). Image-wide, 370 entries (7033 B) have >= 2 call sites all inside one function.

### One module can hold the same extracted run twice

- **Was**: C51 was assumed to extract a repeated run at most once per module, splitting `0x2F8D..0x3441` across multiple modules.
- **Is**: `hdmi_input.c` (`M_2F65`) compiles as one unit with all 133 `Com` entries aligned, including identical 10-byte runs `0x300C` (tail of `0x3007`) and `0x33D5`, plus `0x32DE` and `0x3061`. Same-module duplicate entries occur in at least 10 built modules (`hdmi_input.c`, `sfr_reg_window.c` `533C/537A` & `5240/5251`, `spi_nor_flash.c` `8E51/8E61/8EB9`, `8E58/8E98`, `8E68/8EA9`, `9596/B338`, `usb_ep0_control.c` `A9A3/A9CE`, `dwc3_core.c` `BE2D/BE37`, `dwc3_gadget.c` `2786/28ED`, `usb_uvc_stream.c` `4FD4/4FDF` & `69F5/6A00`, `uvc_uac_requests.c` `CC4C/CC9A`, `usb_device_ctrl.c` `DE9E/DECD`, `cpu_clock.c` `EC03/EC19`). The positive rule (callers of one `Com` segment share a module) still holds.

### Single-call-site outlining and inlined-function class withdrawn

- **Was**: single-call entries were argued to be static one-call functions ("32 entries gating 14 open rows / 5596 B"), and single-site Com blocks were treated as unbuildable under C51.
- **Is**:
  - `LX51` `REMOVEUNUSED` deletes an unreferenced partner while keeping the `Com` block called by surviving functions; adding the partner closed `0xB88F` and `0x7501`.
  - Of 86 single-site entries, only 3 repeat byte-for-byte (`0xB88F` alone has 6 single-site blocks: 66 B + 18 B calls vs 60 B inline); 61 candidates had fall-through predecessors and 9 were jump targets; 13 of 14 tested consumed `A`/`DPTR`; `0x2939` compiled to 7 B vs 15 B; only 3 of 30 worked as functions; 60 of 74 callable entries were already matched, leaving 13 clean single-call entries (227 B, not 5596 B).

### Tail-call module partition constraint wrong; replaced by `Com`-block witness

- **Was**: `LCALL; RET` was assumed to prove `OPTIMIZE <= 7`, forbidding those 54 functions from sharing a module with 203 tail-calling functions.
- **Is**: both premises fail: at `OPTIMIZE(9)+`, calling a `ComNNNN` block emits `LCALL; RET` alongside normal `LJMP` tail calls in the same module, and `#pragma OPTIMIZE(n)` takes effect mid-file. Only the one-way rule survives (`LJMP`/`AJMP` tail call requires level >= 8). Replaced by mid-expression `Com`-block caller grouping (`MOV A,Rn`, `MOVX A,@DPTR`, `INC DPTR`, ALU on `A`, `MOV C,bit`), yielding 20 coherent disjoint module groups (< 2.5 KB span each).

### Call-containing functions match via `REGFILE`

- **Was**: functions containing calls were deemed unmatchable at object level because global register optimization needed a licensed linker feedback loop (limiting coverage to 22.3%). Also, `0xEC03` was misdescribed as keeping a 16-bit counter in `R6:R7` across a call inside a loop.
- **Is**: `REGFILE` is plain text (`8000 | callee_clobber_bitmap`), writable by hand or BL51 eval; `0xF000` and `0xEC03` matched at object level and coverage rose to 82.8%. `0xEC03`'s loop is two `NOP`s (no call inside); `R6:R7` survives the preceding `lcall 0xE3CB`. See [keil-regfile.md](keil-regfile.md).

### Witness group W01 withdrawn (`0xEFF4` is `C51L.LIB` `abs()`); 234 B runtime excluded

- **Was**: `0xEFF4` was treated as a per-module `Com` block joining `0x4288` and `0x4501`, and `0x0C5E` (208 B) + `0x1212` (26 B) were counted as unmatched vendor code.
- **Is**: `0xEFF4` matches linked `C51L.LIB` `_ABS` byte-for-byte (`ee 30 e7 07 c3 e4 9f ff e4 9e fe 22`), and `?C?SLDIV` at `0xD250` also sits outside the `0x0C5E..0x1527` runtime block. Refined rule: a library-named entry above `0x1527` is a library function only if absent from the runtime block, preserving `0x52C0` (`?C?LLDXDATA0`, block copy `0x147F`) and `0x8E7F` (`?C?PLDXDATA`, block copy `0x14F8`) as valid module witnesses. `0x0C5E` is `?C?COPY`'s 8-loop body (entry `0x0D2E`) and `0x1212` is in the `?C?LSTKXDATA` (`0x11FB`) family; both are library code.

## 4. Decompilation, Analysis, and Tooling

### Register access helpers misidentified

- **Was**: `0xDBB4`, `0xCB62`, `0xF0B4`, `0x0006` were listed as the four bit-register helpers by call-pattern frequency, corrupting helper-reached register lists (e.g., attributing `0xFD00`/`0xFD01`/`0xFD04` to the serial group instead of only `0xFD87`/`0xFDE9`).
- **Is**: the bit helpers are `0xE4B0` `regModify(R6:R7, mask=R5, val=R3)`, `0x0006` `regClearBits`, `0xF0B4` `regSetBits`, and `0xE896` `regModifyBool` (109 sites reaching 67 peripheral registers). `0xDBB4` and `0xCB62` are 32-bit LE `read32` and `write32`.

### RAM map missed `_BIT_GROUP_` and `?C?COPY` destinations

- **Was**: `B00` (bits `0x00..0x09`) was labeled `M_3A79` public flags, `X08` (`0x10B0..0x10BF`) an `M_51C9` static, and `0x1176..0x1177` an unknown-owner segment.
- **Is**: `B00` is `_BIT_GROUP_` (`INT0` bit `0x00`, `main` `0x01..0x09`). `X08` is `pb_write_desc`'s (`0xBC48`) by-value 16-byte TRB written via `?C?COPY` (`R5:R4:R0` dest) by `0x557B`, `0x5906`, `0x9FD7`. Adding `?C?COPY` destinations mapped 1393 more bytes and split `0x1176` (`flash_write_enable`) and `0x1177` (`flash_erase_chip_checked`). See [ram-map.md](ram-map.md).

### Ghidra v1 decompilation defects

Early Ghidra v1 output had six systematic defects (C1..C6):

- **Wrong boundaries**: `0x1B03` is 1068 B (`0x1B03..0x1F2E`, not 882), `0x4DD6` 510 B (not 409), `0x557B` `0x1D0` B (not 61), `0x8224` is tail of `0x819F`. (`0x317F` and `0x3185` were erroneously flagged; both are valid `LCALL` targets on instruction boundaries, `0x3185` called from `0xEDB8` inside `0xEDAF`.)
- **Missing functions**: 11 live functions omitted (`0x1F2F`, `0x1F6E`, `0x1FEC`, `0x202F`, `0x31D0`, `0x95A5`, `0xD31A`, `0x73DB`, `0x68AC`, `0xAA61`, `0x9E8E`; `0x304A` was already indexed) plus ranges `0x7EBD..0x7F80`, `0x7E7B..0x7EA7`, `0x790E..0x7979`.
- **Inline 4-byte literals (`0x11FB`, `0x136E`)**: decoded as instructions (`0x1B03`, `0xC583`, `0xE6BE`, `0x7B00`, `0xA07B`).
- **False noreturn marks**: `0x11EF`, `0x0D6D`, `0x0E8C` truncated `0x7DA8`, `0x7863`, `0x574B`, `0xE4D8`, `0x8C67`, `0xAFF5`.
- **Wrong SFR labels**: `0xD1..0xD6` and `0xD9..0xDE` are USB3 controller windows (`0xE197` DEPCMD, `0xBC48` TRB push), not 8051 PCA registers.
- **Incomplete profile JSON**: missed helper-written `0xF100`, `0xF102`, `0xF106`, `0xF108`, `0xF140`, `0xF142`, `0xF146`, `0xF148`, `0xF14B` in `0x68AC`, `0xF120=0x89` in `0xAA61`, `0xF12A=0x80` in `0x9E8E`.

C1..C5 were resolved by a recursive-descent walk (1385 functions, 57289 B, zero overlap/holes; 129 functions retain incomplete decompiled C while disassembly is complete).

### Matching metric, oracle, and sweep defects

- **63.26% vs 47.02% proven**: early progress summed manifest claims (`34775/54970`) instead of unmasked oracle evidence (`25848/54970`), compounding 8672 masked bytes, 56 overrun rows double-claiming 1051 B (813 B across conflicting settings), 31 understated / 30 mismatched manifest sizes, and 5998 B of omitted CODE const data. The audit confirmed the inventory tiles code exactly (missing only lone `RET` at `0xF119`) and 469/490 regfile rows still match without regfiles.
- **87.28% (and 88.7%) ceiling overestimate**: adding open/unclaimed bytes in full ignored their masked operands; at the 86.9% unmasked ratio on 54970 B, the true per-function ceiling is **86.90%**.
- **93-byte PROVEN overstatement (`c51pack` count-vs-index bug)**: `c51pack` printed mask count where `c51match` expected an index list on 5 rows (`e9ab`: `2 -> {23,24}`, `7626`: `86 -> 86 indices`, `eb42`: `4 -> {3,4,6,10}`, `ee9c`: `4 -> {1,2,6,7}`, `efe8`: `2 -> {1,2}`), shifting PROVEN `46388 -> 46295` (`84.39% -> 84.22%`). Fixed with `maskidx` and verified across 1181 rows against three invariants (`evidence == span - |masked|`, all mask indices in span, all unmasked bytes equal firmware: 0 violations).
- **24 PROVEN bytes from content-matched library calls**: `?C?LLDXDATA`'s 12-byte body appears 11 times (10 module copies), letting 12 wrong-target sites across 8 rows pass content matching. Switched to address-only proof.
- **`c51xdata` regfile path and grouping bugs**: passing unjoined `.reg` paths caused silent no-regfile compiles (`23 -> 6` disagreements, `389 -> 402` agreements, `3324 -> 3384` B). Grouping by `(file, name)` instead of `(file, function, name)` flagged unrelated locals as merged objects; corrected run confirmed 414 names / 1715 sites / 3430 B, 5 ordinary locals, and 1 duplicated-module disagreement (`ptr_1ab0` at `0xD199`/`0xD8EA`). Inverse over-split check found 1 candidate (`_spi_flash_read` `0x1022` `j`/`words`).
- **Invalid translation-unit offset test**: `firmware_addr - listing_offset` measures nothing because C51 emits one `?PR?` segment per function starting at offset `0000`.
- **Silent sweep/path/regex failures**:
  - Four directive sweeps (`0x7501`, `0x53A3`, `0x8C67`, `0xB88F`, 112..120 cells each) failed on a doubled path (`src/ms2131/src/ms2131/...`) and were reported as negative results.
  - Putting `#include "ms213x_regs.h"` inside `#if MODULE == 2` broke 15 rows across 7 multi-module files (fix: include at file scope before conditionals; 1261/1261 restored).
  - Lowercase-only rename sweeps missed uppercase `DDC_BUS_SELECT` in `.reg` files, silently disabling register allocation (`0xC2B7` 99 vs 91 B, `0x3CB6` shifted).
  - Unstripped `0x` prefixes and unnormalised absolute paths dropped 6 valid verifier rows.
  - A mechanical `static`-insertion regex dropped the bodies of 668 one-line functions in 124 files (334 rows broken; 2 untracked files `0x32A2` [7/7] and `0x386D` [4/4, avoiding folding into `0x386C` `RET`] had to be reconstructed; 12 non-static file-scope variables remained).
  - A function in an assembled unit can exist in source without any row in `manifest.tsv` or `nonmatching.tsv` (`0x881D` `link_bringup`, `0xCAC5` `ep_bind`, `0xD871` `event_post`).
- **Init-table attribution**: `at51 kinit -o 0x2a59` first decoded `?C_INITSEG` (VID `0x345F`, PID `0x2131`, descriptors, link order); later `INIT.A51` byte-exact reproduction cross-checked all 112 entries.
- **Unfolded verification appendices**: documents that recorded refutations in an appendix without updating their body left disproved claims standing (e.g., `CMS2109SPatch` VID `0x345F` vs `0x534D`). Always fold verified corrections into the body.

## 5. Method Rules

- Check firmware gating writes (e.g., `0xF062` bit 7) before concluding a zero/`0xFF` window contradicts documentation.
- Validate references and field widths (8/16/24/32-bit) before fitting constants or correlations.
- Do not infer function identity from calling-pattern frequency or peripheral identity from code shape alone; read the body and run decisive hardware tests.
- If a codegen mismatch is identical across all available compiler versions, look in the C source or directives first.
- Do not invert one-way implications (`OPTIMIZE >= 8` -> tail call does not imply `LCALL; RET` -> `OPTIMIZE <= 7`).
- Verify every analysis tool against a known ground truth, report successful build counts in sweeps, reject impossible outputs (e.g., XDATA addresses outside RAM), and re-derive aggregates from raw oracle invariants.
- Cover `.reg` files case-insensitively during symbol renames, test mechanical source rewrites on a small sample first, and commit before bulk edits.
