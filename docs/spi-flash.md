# SPI Master, JEDEC NOR Flash, and Firmware Containers

Hardware SPI master controller (`SFR 0xC7..0xCA`), pad multiplexing (`0xF01F`),
JEDEC SPI NOR command layer, on-flash container specifications (V2 flat, V3a
banked, V3b banked+OSD, and V1 EEPROM contrast), and raw flash regions outside
the code container.

## 1. SPI Master Hardware Block (`SFR 0xC7..0xCA`)

`PROVEN` across all matched trees (`src/ms2131/spi_master.c:L106-L239`,
`src/ms2131s/spi_master.c:L9-L173`, `src/ms2131/lut_pad_spi_init.c:L23-L68`,
`src/ms2131s/lut_pad_spi_init_b1.c:L81-L111`):

| SFR | Name | Access | Status | Description |
|---|---|---|---|---|
| `0xC7` | `SPIM_CFG` | R/W | MEASURED | SPI master config: init ORs `0xD0` (`[7,6,4]`, `UNVERIFIED`: individual bit roles); burst macros clear bit 6 (`0x40`) then OR `0xD0`. `MEASURED`: boots `0x10` uninitialized on MS2130S (SPI opcodes wedge 8051) vs `0xD0` on MS2130/MS2131/MS2131S. In `z6` `spi_flash_cfg_init(div, mode)`: `[1:0] = div[1:0]`, `[3:2] = mode[1:0]` (`src/ms2131s/lut_pad_spi_init_b1.c:L102-L110`) |
| `0xC8` | `SPIM_CMD` | R/W | MEASURED | Command/status (bit-addressable): bit 7 (`SPIM_DONE`, `0xC8.7`) polled until 1 for completion; single-byte path clears via `SETB C8.7`; 4-byte burst path writes `0xC0` (`SPIM_CMD_NEXT`; `UNVERIFIED`: bit 6 meaning) (`src/ms2131/spi_master.c:L112-L126`, `L169-L171`) |
| `0xC9` | `SPIM_DATA` | R/W | MEASURED | Shift FIFO: 1-byte TX/RX in single-byte mode (`SPIM_CTRL[7:6] = 0`); 4-byte TX/RX FIFO in burst mode (`SPIM_CTRL[7:6] = 3`) (`src/ms2131/spi_master.c:L109`, `L165-L175`) |
| `0xCA` | `SPIM_CTRL` | R/W | MEASURED | Mode/divider control: `[7:6] = 0xC0` enables 4-byte burst FIFO, `0x00` selects single-byte mode (`src/ms2131/spi_master.c:L114`, `L125`, `L134-L137`). In `z6` `spi_flash_cfg_init(div, mode)`: `[1:0] = div[3:2]` (`src/ms2131s/lut_pad_spi_init_b1.c:L105-L107`) |

### 1.1 Transfer Sequences

- **Initialization (`spi_flash_master_init`)**: Sets `P3.2 = 0` (CS# output),
  `P2.2 = 1` (CS# high/idle), `SPIM_CFG |= 0xD0`, `SPIM_CTRL &= ~0xC0`,
  `SPIM_CMD = 0xC0` (`src/ms2131/lut_pad_spi_init.c:L61-L68`).
- **`z6` SPI clock/mode configuration (`spi_flash_cfg_init`)**: Sets
  `PIN_MUX |= 0x10`, writes `SPIM_CTRL[1:0] = (div & 0x0C) >> 2`,
  `SPIM_CFG[1:0] = div & 0x03`, `SPIM_CFG[3:2] = mode & 0x03`, then calls
  `spi_flash_master_init()`. `osd_logo_draw_step` calls
  `spi_flash_cfg_init(2, 0)` before streaming logo rows
  (`src/ms2131s/lut_pad_spi_init_b1.c:L102-L111`, `src/ms2131s/osd_logo.c:L243`).
- **4-byte burst mode (`spi_flash_exchange`, `spi_flash_read`)**: Splits `len`
  into `words = len >> 2` and `tail = len & 3`. For `words > 0`, asserts
  `SPIM_CTRL |= 0xC0`, toggles `SPIM_CFG` (`&= ~0x40; |= 0xD0`), pushes 4 TX
  bytes (or 4x `0xFF` dummy bytes) to `SPIM_DATA`, spins on `while (!SPIM_DONE)`
  (no hardware timeout), writes `SPIM_CMD = 0xC0`, and drains 4 RX bytes from
  `SPIM_DATA`. Trailing 0..3 bytes run in single-byte mode via
  `spi_xfer_byte`/`spi_read_byte` (`SPIM_DATA = tx; while (!SPIM_DONE); SPIM_DONE = 1; rx = SPIM_DATA;`)
  (`src/ms2131/spi_master.c:L152-L209`, `src/ms2131s/spi_master.c:L90-L100`, `L166-L173`).
- **Direct-to-USB-RAM burst (`spi_flash_stream`)**: Sets Window B to
  `DMA 0x4000` (`HID_FEATURE_IN_BUF`), writes `REGB_D0 = 3` (Report ID 3), then
  reads `(len >> 2) + 1` 4-byte SPI bursts directly into `REGB_D1, D2, D3, D0`
  (`src/ms2131/spi_master.c:L215-L239`).

### 1.2 Pin Multiplexing and Chip Select

`PROVEN` (`src/ms2131/pin_mux_select.c:L21-L44`,
`src/ms2131s/video_out_timing_api.c:L64-L85`,
`src/ms2131/spi_nor_flash.c:L86-L87`, `L494-L503`):

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF01F` | `0xF01F` | `PIN_MUX` | R/W | MEASURED | Bit 4 (`0x10`) = `PIN_MUX_SPI` connects GPIO2..5 to SPI master; bit 7 (`0x80`) = `PIN_MUX_ALT` (`UNVERIFIED`: alternate pad role). `pin_mux_select(0)` sets bit 4 and clears bit 7; `sel=1` sets bit 7 and clears bit 4; `sel>=2` clears both. |

- **Chip select (`CS#`)**: Active-low software GPIO on `P2.2` (`SFR 0xA0` bit 2),
  direction `P3.2 = 0` (`SFR 0xB0` bit 2; 0 = output, 1 = input).
  `spi_cs_low()` drives `P2.2 = 0`; `flash_cs_release()` drives `P2.2 = 1`.
- **Boot gate state (`MEASURED`, `PROVEN`)**: Stock firmware saves and restores
  `PIN_MUX` around boot flash reads (`usb_desc_stage`, `mode_log_valid`,
  `mode_load`, `mode_save`), leaving `PIN_MUX[4]` clear (`0x00`) at idle across
  all 4 chips (`lib2027` also clears `PIN_MUX[4,7]` and sets `P3 |= 0x3C`,
  `P3_CFG |= 0x3C`; `src/ms2131/hdmi_input.c:L698-L705`). S HID `0xFC`
  (`HID_ONLY_SET`) explicitly sets `PIN_MUX |= 0x10` and calls
  `spi_flash_master_init()` (`src/ms2131s/vendor_cmd_channel.c:L591-L594`).

### 1.3 Uninitialized SPI Master Wedge Hazard (Stock MS2130S)

`MEASURED`, `PROVEN` (`src/ms2130s/main.c:L489`,
`src/ms2130s/spi_master.c:L166-L173`, `src/ms2131s/main.c:L659-L662`,
`src/ms2131s/usb_app.c:L396-L419`):

- On MS2130 and MS2131 (V2), `usb_desc_stage()` runs `spi_flash_master_init()`
  at boot to read the `0xFC40` serial (`src/ms2131/hdmi_input.c:L680-L683`),
  leaving `SFR 0xC7` (`SPIM_CFG`) = `0xD0` and `SFR 0xB0` (`P3`) = `0xFA`
  (`P3.2 = 0`, CS# output) while restoring `PIN_MUX` = `0x00`.
- On MS2131S (`b31s`, `z6`), `usb_desc_stage(150, 0)` skips flash serial read,
  but boot still executes `spi_flash_master_init()` inside
  `mode_log_valid()`/`mode_load()` (`0x19000` LED mode log), leaving
  `SPIM_CFG = 0xD0`, `P3 = 0xFA`, and `PIN_MUX = 0x00`. Sending `0xF4` at idle
  does not wedge MS2131S; it clocks floating `0xFF` over unmuxed MISO and
  returns size 0.
- On stock MS2130S (`b30s`), `with_serial = 0` AND no `0x19000` log exists, so
  `spi_flash_master_init()` never runs at boot (`MEASURED`: `SFR 0xC7 = 0x10`,
  `SFR 0xB0 = 0xFF`, `PIN_MUX = 0x00`). Issuing `0xF4` or any SPI HID opcode
  enters `spi_xfer_byte()` and hangs forever in `while (!SPIM_DONE);` inside the
  EP0 `SET_REPORT` handler until physical USB replug.
- **Host pre-flight rule**: Always check BOTH `(SFR 0xC7 & 0xD0) == 0xD0` AND
  `(PIN_MUX 0xF01F & 0x10) != 0` before sending `0xF4` or any SPI flash opcode
  (see [hid-vendor-protocol.md](hid-vendor-protocol.md)).
- **`open-ms213x` note**: Unconditionally setting
  `PIN_MUX[4] = 1` and `SPIM_CFG |= 0xD0` at boot on all four chips with a
  bounded `SPIM_DONE` poll timeout eliminates the stock MS2130S `0xF4` wedge.

## 2. JEDEC SPI NOR Protocol Layer

`PROVEN` (`src/ms2131/spi_nor_flash.c:L89-L503`,
`src/ms2131s/spi_nor_flash.c:L8-L465`,
`src/ms2131/usb_event_ring.c:L41-L55`,
`src/ms2131s/lut_pad_spi_init_b1.c:L143-L157`):

| Opcode | Name | Firmware Function | Status | Details |
|---|---|---|---|---|
| `0x03` | `READ` | `flash_read`, `flash_read_to_usbram` | PROVEN | 24-bit BE address, 0 dummy bytes; `spi_read` / `flash_read_if_any` guard `len != 0` |
| `0x05` / `0x35` / `0x15` | `RDSR1` / `RDSR2` / `RDSR3` | `flash_read_status(1/2/3)` | PROVEN | Polls `SR1` bit 0 (`WIP`) after every program and erase |
| `0x06` | `WREN` | `flash_write_enable` | PROVEN | Issued before every program and erase |
| `0x02` | `PP` | `flash_page_program`, `flash_write` | PROVEN | 256 B page program; `flash_write` splits transfers across 256 B boundaries (`n = 0x100 - (addr & 0xFF)`) |
| `0x20` | `SE_4K` | `flash_erase_sector` | PROVEN | 4 KiB sector erase (`addr & 0x00FFF000`), polls `WIP` |
| `0xD8` / `0x52` | `BE_64K` / `BE_32K` | `flash_erase_block` | PROVEN | `addr` bit 31 = 0 -> `0xD8` (64 KiB, `& 0x00FF0000`); bit 31 = 1 -> `0x52` (32 KiB, `& 0x00FF8000`) |
| `0xC7` / `0x60` | `CE` | `flash_erase_chip(0/1)` | PROVEN | Chip erase (`0xC7` primary, `0x60` alternate) |
| `0x9F` | `RDID` | `spi_flash_read_id`, `spi_flash_size_bytes` | PROVEN | Returns `(mfr << 24) | (type << 16) | cap`; capacity byte `0x10..0x18` maps to `1UL << cap` = 64 KiB..16 MiB (else 0) |
| `0x01`, `0x04`, `0x0B`, `0x66`/`0x99`, `0x90`, `0x5A` | `WRSR`, `WRDI`, `READ_FAST`, `SRST`, `REMS`, `RDSFDP` | Linked-out dead code | PROVEN | Present only as `?CO?SPI_NOR_FLASH` templates removed by LX51 `REMOVEUNUSED`; firmware NEVER writes NOR status registers (`WRSR 0x01` has zero callers; `docs/notes/s-series-map.md`) |

### Checked Erase Witness Protocol (`PROVEN`)

Before erasing, the three `*_checked` helpers read the first byte of the target
region; if it already reads `0xFF`, they first program a non-`0xFF` witness
marker byte so that reading `0xFF` back proves the erase actually ran
(`src/ms2131/spi_nor_flash.c:L132-L136`, `L370-L443`):

| Helper | Witness Marker | Behavior |
|---|---|---|
| `flash_erase_block_checked(addr)` | `0xAA` | Aligns to 64K (or 32K if bit 31 set), marks if blank, erases, verifies `0xFF`; on failure flips bit 31 to retry the other block size; returns 2 if both fail, 1 if 64K succeeded, 0 if 32K succeeded |
| `flash_erase_sector_checked(addr)` | `0x55` | Aligns to 4K, marks if blank, issues `0x20`, returns `probe != 0xFF` (0 = ok) |
| `flash_erase_chip_checked()` | `0x5A` | Witness at address 0, tries `0xC7` then `0x60`, returns 1 if neither erased |

## 3. On-Flash Container Formats (V2, V3a, V3b)

`PROVEN`, `MEASURED` (`tools/s8image:L1-L80`, `docs/notes/container-spec.md`):

### 3.1 Magic Word (`0x00..0x01`)

The 2-byte magic selects storage class (not chip ID):
- **`3C C3`** (`PROVEN` / `MEASURED`): External SPI NOR flash on MS2130,
  MS2131, MS2130S, MS2131S (and MS9132).
- **`A5 5A`** (`PROVEN`, corpus): MS2109 I2C EEPROM mask-ROM patch (loads at
  ROM `0xCC00`, different header layout at `0x04..0x0F`, and includes
  `0x0C..0x0F` inside `hsum16`).

### 3.2 48-Byte `3C C3` Header (`0x00..0x2F`)

Mirrored to XDATA `0x1FD0..0x1FFF` by boot ROM before executing `CODE 0x0000`:

| Flash Offset | XDATA Mirror | Len | Endian | Field | Status | Semantics |
|---|---|---|---|---|---|---|
| `0x00` | `0x1FD0` | 2 | - | Magic | MEASURED | `3C C3` (excluded from `hsum16`) |
| `0x02` | `0x1FD2` | 2 | BE16 | `code_len_field` | PROVEN | V2: exact code byte length (`<= 0xFC00`, e.g. `0xF737` `ms2131`, `0xF9D6` `lib2027`). V3: always `0x8000` (16-bit truncation of `0x18000`; `tools/s8image:L50-L51`, `docs/notes/container-spec.md`). |
| `0x04` | `0x1FD4` | 2 | BE16 | `idVendor` | PROVEN | `0xFFFF` keeps built-in `0x345F`; any other value overrides both SS and HS device descriptors in `usb_desc_stage` (`src/ms2131/hdmi_input.c:L612-L617`; real ezcap `3C C3` overrides observed in the wild) |
| `0x06` | `0x1FD6` | 2 | BE16 | `idProduct` | PROVEN | `0xFFFF` keeps built-in PID (`0x2130..0x2133`); nonzero overrides SS/HS device descriptors (`src/ms2131/hdmi_input.c:L618-L623`) |
| `0x08` | `0x1FD8` | 1 | - | `flags` | PROVEN | `0x80` on all MS213x flash images (bit 7 = external SPI flash path in vendor tool; `UNVERIFIED`: bit 6 seen in MS9132 `0xC0`) |
| `0x09` | `0x1FD9` | 3 | - | `reserved` | PROVEN | `00 00 00` in all MS213x flash images; byte `0x0B` IS inside `hsum16` |
| `0x0C` | `0x1FDC` | 4 | - | `build_stamp` | MEASURED | **Excluded from `3C C3` `hsum16`!** Three encodings (Section 3.3 below) |
| `0x10` | `0x1FE0` | 16 | - | `video_str` | MEASURED | Product/video USB string override: byte 0 = `len + 1` (`0xFF` = use built-in; max 15 ASCII chars, `bLength = 2 * slot[0]`; `src/ms2131/hdmi_input.c:L627-L651`) |
| `0x20` | `0x1FF0` | 16 | - | `audio_str` | MEASURED | Audio USB string override: same self-counting length-prefixed ASCII format (`src/ms2131/hdmi_input.c:L653-L677`) |

Trailing bytes inside `0x10..0x1F` and `0x20..0x2F` after the declared string
are normally `0xFF`, but real device dumps can contain non-`0xFF` residue from
prior writers (`docs/notes/container-spec.md`). Those residue bytes are included
in `hsum16` and must be preserved or re-summed.

### 3.3 Build Stamp Encodings (`0x0C..0x0F`)

`MEASURED`, `PROVEN` (`docs/notes/container-spec.md`):

```text
b = hdr[0x0C:0x10]                     # 3C C3 images only
if   b == FF FF FF FF : unset
elif b[0] == 0x14     : binary century, 20 YY MM DD  (year = 2000 + b[1]; OEM scripts, e.g. b30s, z6)
elif b[0] == 0x20     : BCD century,    20 YY MM DD  (year = 2000 + bcd(b[1]); e.g. live MS2130)
else                  : binary short,   YY MM DD HH  (year = 2000 + b[0]; vendor tool & ms2131/b31s)
```

Because `0x0C..0x0F` is outside `hsum16` on `3C C3`, modifying the build stamp
does not change the checksum trailer.

### 3.4 Payload, Trailer, and Checksums

`PROVEN` (`tools/s8image:L55-L79`, `docs/notes/container-spec.md`):

```text
hsum16 = (sum(img[0x02:0x0C]) + sum(img[0x10:0x30])) & 0xFFFF   # excludes magic 0x00..0x01 and stamp 0x0C..0x0F
csum16 =  sum(img[0x30 : 0x30 + code_len])           & 0xFFFF
trailer = BE16(hsum16) || BE16(csum16)                           # 4 bytes at 0x30 + code_len
```

- **V2 flat (`ms2131`, `lib2027`)**: `0x30` header + `code_len` bytes + 4-byte
  trailer at `0x30 + code_len` (total 63,339 B for `ms2131`, 64,010 B for
  `lib2027`; full-chip 64 KiB flash dumps are 65,536 B).
- **V3a banked (`b31s`, `b30s`)**: `0x30` header (`len16 = 0x8000`) +
  `0x18000` bytes (`C:0000..7FFF` + `B0:8000..FFFF` + `B1:8000..FFFF`, with
  `B0:FFD0..FFFF` mirroring `C:7FD0..7FFF`) + 4-byte trailer at `0x18030..0x18033`
  = **98,356 bytes (`0x18034`)**.
- **V3b banked + OSD (`z6`, `ZNXC008`, `ZNXC004/005`)**: Complete 98,356 B V3a
  container (`0x00000..0x18033`), followed by `0xFF` padding
  `0x18034..0x19FFF` (8,140 B), followed by unchecksummed OSD logo slot(s)
  (`docs/notes/container-spec.md`, `tools/s8image:L63`, `L79`):
  - **1-slot V3b (`z6`, `ZNXC008`, 116,736 B = `0x1C800`)**: Slot 0 at
    `0x1A000..0x1C719` (10,010 B raw 260x77 4bpp bitmap, 130 B/row, high
    nibble = left pixel) + 230 B `0xFF` page pad (`0x1C71A..0x1C7FF`).
  - **2-slot V3b (`ZNXC004`/`ZNXC005`, 137,216 B = `0x21800`)**: Adds `0xFF`
    pad `0x1C800..0x1EFFF` + Slot 1 at `0x1F000..0x21719` (10,010 B) + 230 B
    `0xFF` pad (`0x2171A..0x217FF`).
- **Layout autodetection**: Never branch on total file size (full-chip dumps
  and V3b images exceed `0x34 + code_len`). Test `code_len = field`, then
  `field + 0x10000` (`0x18000`), verifying `csum16` at `0x30 + code_len + 2`
  (`docs/notes/container-spec.md`).
- **Boot ROM enforcement (`UNVERIFIED`)**: MS9132 ISP loaders ship with `FFFF`
  in `csum16`, and V3 chips boot despite `len16 = 0x8000`, suggesting the boot
  ROM may not enforce the trailer checksum (`docs/notes/container-spec.md`).

### 3.5 Packaging and Offline Patching Invariants

Packers and offline patchers targeting V2/V3a/V3b images (including
`open-ms213x` firmware images that roundtrip through `tools/s8image --roundtrip`)
must preserve these container invariants:

- **V2 flat**: `code_len <= 0xFC00` and `code_len != 0x8000` (avoiding V3
  autodetection ambiguity); recompute `hsum16` over `0x02..0x0B` (including
  byte `0x0B`) plus `0x10..0x2F`, and `csum16` over `0x30..0x30+code_len-1`.
- **V3a banked**: keep `BANK0 < 0xFFD0`, mirror `C:7FD0..7FFF` into
  `B0:FFD0..FFFF` before computing `csum16`, and emit the 98,356 B (`0x18034`)
  container.
- **V3b banked + OSD**: preserve any unchecksummed OSD tail past `0x18034`
  byte-for-byte (8,140 B `0xFF` pad + 10,010 B 260x77 4bpp bitmap at
  `0x1A000..0x1C719` + 230 B `0xFF` pad for 116,736 B 1-slot images).

## 4. Raw Flash Regions Outside the Code Container

| Flash Range | Size | Variants | Status | Purpose and Behaviour |
|---|---|---|---|---|
| `0x00F830..0x00FBD0` | `0x3A0` B | 2021-era MS2130 (`code_len = 0xFBA0`) | PROVEN | Legacy "User Data" table (EDID, HDCP key, strings) placed *inside* `code_len = 0xFBA0`. Not hardware-fixed: `lib2027` places code here and live MS2131 flash dumps are `0xFF` (`docs/notes/container-spec.md`). |
| `0x00FC40..0x00FC47` | 8 B | `ms2131`, `lib2027`, `MS2130_undated`, `OCap` | MEASURED | Per-unit USB serial: 8 raw decimal digit bytes (`0x00..0x09`). If byte 0 is `0xFF`, `usb_desc_stage` synthesizes 8 digits via `ram_block_digits` and writes them back; USB 2.0 string reverses the 8 digits (`MEASURED`: raw flash digits `XXXXXXXX` -> USB 2.0 `iSerial` reversed; `src/ms2131/hdmi_input.c:L330`, `L679-L696`, `docs/notes/container-spec.md`). Destroyed by truncated backups and vendor tool's forced `0x00F000` sector erase! |
| `0x018040..0x018047` | 8 B | S-series (`with_serial != 0`, disabled in `b31s`/`b30s`/`z6`) | PROVEN | S-series `SERIAL_FLASH` address in `src/ms2131s/hdmi_input.c:L471`, `L1128-L1150`. All matched S builds call `usb_desc_stage(150, 0)` with `with_serial = 0`, so this region is never read or written on stock S images. |
| `0x019000..0x0190FF` | 256 B (4 KiB sector) | `b31s`, `z6` (absent in `b30s`) | PROVEN | RGB LED mode wear-leveling log (`src/ms2131s/usb_app.c:L154-L160`, `L366-L432`): append-only byte stream (`0xFD` = mode set, `0xFE` = mode clear, `0xFF` = blank). Boot validates bytes 0..1 (`mode_log_valid`) and erases sector `0x19000` if invalid, else `mode_load` scans backward from byte 255 for the last mark. `mode_save` appends to the first `0xFF` byte (note: `unsigned char i` makes `if (i > 0xFF)` dead wrap-around code at `src/ms2131s/usb_app.c:L378-L390`). |
| `0x01A000..0x01C7FF` | 10 KiB | `z6`, `ZNXC008`, `ZNXC004/005` | PROVEN | V3b OSD logo slot 0 (260x77 4bpp + 230 B `0xFF` pad; see [osd-logo-dma.md](osd-logo-dma.md)) (`src/ms2131s/osd_logo.c:L28-L30`, `L248-L250`). |
| `0x01F000..0x0217FF` | 10 KiB | `ZNXC004`/`ZNXC005` only | PROVEN | V3b OSD logo slot 1 ("Please disable HDCP", 260x77 4bpp; `docs/notes/container-spec.md`). |

## 5. Cross-Variant Comparison Matrix

| Feature | `ms2131` | `lib2027` | `b31s` | `b30s` | `z6` |
|---|---|---|---|---|---|
| Container format | V2 flat (63,339 B) | V2 flat (64,010 B) | V3a banked (98,356 B) | V3a banked (98,356 B) | V3b banked+OSD (116,736 B) |
| `code_len` header (`0x02`) | `0xF737` | `0xF9D6` | `0x8000` (real `0x18000`) | `0x8000` (real `0x18000`) | `0x8000` (real `0x18000`) |
| `B0:FFD0..FFFF` mirror | N/A | N/A | Yes | Yes | Yes |
| SPI init at boot | `spi_flash_master_init` (`SPIM_CFG=0xD0`) | `spi_flash_master_init` + clears `PIN_MUX[4,7]` | `spi_flash_master_init` via `mode_log_valid` (`SPIM_CFG=0xD0`) | **Never called at boot** (`SPIM_CFG=0x10`; only via `0xFC`) | `spi_flash_cfg_init(2, 0)` (`SPIM_CTRL[1:0]`, `SPIM_CFG[3:0]`) |
| `0xFC40` serial read/write | Yes (`usb_desc_stage`) | Yes (`usb_desc_stage`) | No (`with_serial = 0`) | No (`with_serial = 0`) | No (`with_serial = 0`) |
| `0x19000` RGB mode log | No | No | Yes | No | Yes |
| `0x1A000` OSD logo slot 0 | No | No | No | No | Yes (10 KiB unchecksummed) |

## 6. Known Errata and Prior-Art Tool Hazards

- `MEASURED` -- **Stock MS2130S `0xF4` SPI master wedge**: Because `b30s` boots
  with `with_serial = 0` and no `0x19000` log, `spi_flash_master_init()` never
  runs (`SFR 0xC7 SPIM_CFG = 0x10`, `SFR 0xB0 P3 = 0xFF`, `PIN_MUX = 0x00`).
  Sending `0xF4` or any SPI HID opcode spins forever in `while (!SPIM_DONE);`
  inside EP0 `SET_REPORT` until USB replug. Hosts MUST verify
  `(SFR 0xC7 & 0xD0) == 0xD0` and `(PIN_MUX & 0x10) != 0` before any SPI opcode
  (Section 1.3; [hid-vendor-protocol.md](hid-vendor-protocol.md)).
- `CONTRADICTED` -- `SFR 0xC8`/`0xCA` mislabeling: Early notes mislabeled
  `SFR 0xC8` as CFG and `SFR 0xCA` as DATA. `PROVEN` mapping from matched code
  is `0xC7 = SPIM_CFG`, `0xC8 = SPIM_CMD`, `0xC9 = SPIM_DATA`, `0xCA = SPIM_CTRL`
  (`src/ms2131/spi_master.c:L111-L115`, `data/regs/ms213x-names.tsv:L32-L35`).
- `CONTRADICTED` -- `3C C3` VID/PID overrides: Early corpus analysis saw zero
  VID/PID overrides in its 17-image sample, but shipping ezcap `3C C3` images
  do populate `0x04..0x07` and override USB IDs (`docs/notes/container-spec.md`).
- `CONTRADICTED` -- MS2109 header `0x0C..0x0F`: Early notes called the MS2109
  `0x0C..0x0F` field non-date; prior-art evidence confirms it is a date on
  MS2109 (and remains included inside the `A5 5A` header checksum;
  `docs/notes/container-spec.md`).
- `PROVEN` -- Prior-art flashing tool hazards (`docs/notes/container-spec.md`):
  - `ms-tools` (`csum.go`): rejects real MS2109 `A5 5A` magic, caps flash at
    64 KiB, computes V3 trailer at `0x8030` (clobbering Bank 0 on `FixImage`),
    and uses Report ID 0 on S parts.
  - `ms213x-status --mode=write`: overwrites Bank 0 bytes `0x8030..0x8033` on
    any S-series image and falsely reports checksum success.
  - `ms213x_flash`: flashes uninitialized heap on S parts, hardcodes `__DATE__`
    offsets, truncates V2 backups before `0xFC40`, and rejects 116,736 B /
    137,216 B V3b images.
  - `qoaimei/ms21xx-firmware` (`generate.py`): drops byte `0x0B` from `hsum16`
    (`data[2:11]` instead of `data[2:12]`).
  - Official `USBVideoDownloadTool`: erases sector `0x00F000` unconditionally
    on small V2 images (destroying `0xFC40` serials) and truncates its S verify
    start index to 16 bits (`0x7F34`).
