# HID Vendor Control Protocol

Wire protocol specification for the MacroSilicon MS2130 / MS2131 / MS2130S /
MS2131S HID Feature Report vendor channel, safe read-only host access rules,
and `open-ms213x` volatile RAM configuration (`0xA0`, Section 8).

Cross-references: [usb-dwc3.md](usb-dwc3.md), [uvc-uac.md](uvc-uac.md),
[memory-map.md](memory-map.md), [spi-flash.md](spi-flash.md),
[registers.md](registers.md).

---

## 1. USB HID Transport, VID/PIDs, and Host Access

### 1.1 Known VID/PIDs and Linux `hidraw` Access

Every MacroSilicon MS213x capture device exposes a vendor-defined HID interface
(`if_hid = 4` in normal composite UVC+UAC+HID mode, `if_hid_only = 0` in
HID-only recovery/flash mode after opcode `0xFC` or mask-ROM boot) (`PROVEN`):

| VID:PID | Device / Mode | Status |
|---|---|---|
| `345f:2130` | MS2130 (non-S, no loop-out) | MEASURED |
| `345f:2131` | MS2131 (`ms2131`, `lib2027`) | MEASURED |
| `345f:2132` | MS2130S (`b30s`) | MEASURED |
| `345f:2133` | MS2131S (`b31s`, `z6`) | MEASURED |
| `345f:0001` | Non-S and S `0xFC` HID-only mode (`src/ms2131/usb_uvc_stream.c:L167-L175`) plus S blank-flash ROM mode | MEASURED |
| `534d:2130` | Non-S ROM / blank flash mode | MEASURED |
| `534d:2109` | MS2109 (legacy, EEPROM `A5 5A`) | MEASURED |
| `2b89:5348`, `32ed:*` | OEM VID/PID overrides via flash header `0x04..0x07` (e.g. UGREEN, ezcap) | MEASURED |

**Linux transport (`MEASURED`)**: Use `/dev/hidrawN` with `HIDIOCSFEATURE`
(`SET_REPORT`, Feature) and `HIDIOCGFEATURE` (`GET_REPORT`, Feature). Using
`hidraw` leaves kernel `usbhid`, `uvcvideo`, and `snd-usb-audio` attached so
live capture runs concurrently with read-only register inspection. A udev rule
numbered before `73-seat-late.rules` (e.g. `71-`) can grant `TAG+="uaccess"` on
matching `usb` and `hidraw` nodes.

**`GET_REPORT` buffer length (`MEASURED`)**:
- Live silicon captures on MS2131S over Linux `hidraw` use exact 9-byte
  `HIDIOCGFEATURE(9)` (`bytearray([0x01] + [0]*8)`) and receive
  `[0x01, r0..r7]`.
- Under libusb/HIDAPI, some host tools issue a 64-byte `GET_REPORT` on S parts;
  requesting more than 9 bytes on non-S MS2130 can return trailing bytes beyond
  the 8-byte `cmd_buf`.
- Under `hidapi` (`hid_send_feature_report` / `hid_get_feature_report`), the
  first byte of the caller buffer is always the Report ID (`0x00` for unnumbered
  23-byte descriptors, `0x01` for 54-byte descriptors); the OS strips `0x00` on
  the wire for unnumbered reports and keeps `0x01` on the wire for numbered
  reports.

---

## 2. Speed-Dependent Framing and Critical Safety Hazards

### 2.1 Framing Modes by Variant and USB Link Speed

Firmware selects between two HID report descriptors and two EP0 class handlers
based on chip family, `hid_only`, and `dwc->speed` (`PROVEN`,
`src/ms2131/hid_set_report.c:L31-L41`, `src/ms2131/hid_class_request.c:L32-L53`,
`src/ms2131s/usb_ep0_control.c:L337-L345`, `L618-L639`, `L882-L892`):

| Family & Mode | USB Speed | Report Desc | Handler | `SET_REPORT` `wValue` & Wire Payload | `GET_REPORT` Wire Reply |
|---|---|---|---|---|---|
| Non-S (`ms2131`/`lib2027`), normal (`hid_only=0`) | Any (SS/HS/FS) | 23 B (`hid_report_alt`, unnumbered 8 B) | `vendor_cmd_receive` / `ep0_send_status` | `0x0300`, 8 B `[cmd0..cmd7]` | 8 B `[r0..r7]` |
| Non-S, HID-only (`hid_only=1`, IF 0, PID `0x0001`) | Any | 54 B (`hid_report_vs`, IDs 1/2/3) | `hid_feature_out` / `hid_feature_in` | `0x0301`: 9 B `[0x01, cmd0..cmd7]`; `0x0302`: 64 B; `0x0303`: 4096 B | `0x0301`: 9 B `[0x01, r0..r7]`; `0x0302`/`03`: `[0x03, data...]` |
| S-series (`b31s`/`b30s`/`z6`), normal or HID-only | **SS (5) or HS (3)** | **54 B (`hid_report_vs`, IDs 1/2/3)** | **`hid_feature_out` / `hid_feature_in`** | **`0x0301`**: 9 B `[0x01, cmd0..cmd7]`; `0x0302`/`03`: bulk | **`0x0301`**: 9 B `[0x01, r0..r7]` (shifted +1); `0x0302`/`03`: bulk |
| S-series (`b31s`/`b30s`/`z6`) | **FS (2)** | 23 B (`hid_report_alt`) | `vendor_cmd_receive` / `ep0_send_status` | `0x0300`, 8 B `[cmd0..cmd7]` (sending `[0x01, ...]` executes unknown opcode `0x01`) | 8 B `[r0..r7]` (**Host tools MUST refuse FS on S PIDs**) |

### 2.2 CRITICAL SAFETY HAZARD 1: S-Series `wValue != 0x0301` Flash Write

In `hid_feature_out()` (`PROVEN`, `src/ms2131s/vendor_cmd_channel.c:L744-L791`,
`src/ms2130s/vendor_cmd_channel.c:L692-L739`):

```c
if (setup.wValue.w == HID_REPORT_CMD) {   /* 0x0301 ONLY */
    /* copy bytes [1..8] into cmd_buf[0..7] and run vendor_cmd_exec() */
} else {
    /* NO REPORT-ID CHECK, NO ARMING GUARD! */
    /* Immediately runs flash_write(hid_spi_adr, ...) -> WREN 0x06 + PP 0x02 */
}
```

Sending any `SET_REPORT` with `wValue != 0x0301` -- including standard non-S
Report ID 0 (`wValue = 0x0300`) -- to an S-series device at HS or SS falls into
the `else` branch and immediately issues SPI NOR `WREN` (`0x06`) and Page
Program `PP` (`0x02`) at whatever address sits in `hid_spi_adr` (`0x000000`
after reset, overwriting the firmware header in flash).

**Mandatory host-tool rule**:
1. Read the HID report descriptor length via `HIDIOCGRDESCSIZE` /
   `HIDIOCGRDESC` (or USB descriptor) before sending any `SET_REPORT`.
2. 54 B descriptor -> use Report ID 1 (`0x0301`) only for commands.
3. 23 B descriptor -> use Report ID 0 (`0x0300`) only on known non-S PIDs
   (`345f:2130`, `345f:2131`, `534d:2130`); refuse Report ID 0 on any S-series
   PID (`345f:2132`, `345f:2133`, `345f:0001`).
4. Read chip ID (`0xFF00..0xFF02` via `0xB5`) as the first probe after framing
   verification.

### 2.3 CRITICAL SAFETY HAZARD 2: In-Place `cmd_buf` Shift on S `GET_REPORT`

On S-series (`b31s`/`b30s`/`z6`), when replying to `GET_REPORT` for Report ID 1
(`wValue = 0x0301`), `hid_feature_in()` shifts `cmd_buf` (`XDATA 0x12C2`) right
by 1 byte in place (`PROVEN`, `src/ms2131s/vendor_cmd_channel.c:L677-L686`;
non-S HID-only `hid_feature_in()` instead calls `spi_read` into `&cmd_buf[1]`,
`src/ms2131/vendor_cmd_channel.c:L729-L733`):

```c
for (i = 8; i != 0; i--)
    cmd_buf[i] = cmd_buf[i - 1];
cmd_buf[0] = 1;
portb_write_block(9, cmd_buf);
```

- Calling `GET_REPORT(0x0301)` twice without an intervening `SET_REPORT(0x0301)`
  shifts the reply right a second time and corrupts the returned bytes.
- Every `SET_REPORT` + `GET_REPORT` transaction must execute under mutual
  exclusion: in-process exclusive lock and cross-process `flock(LOCK_EX)` on
  the open `/dev/hidrawN` file descriptor.
- Because `cmd_buf[0..7]` shifts to wire bytes `[1..8]`, every reply byte
  offset documented below for `cmd_buf[k]` appears on the wire at `report[k]`
  in raw 8-byte mode (`0x0300`) and at **`report[k + 1]`** in Report ID 1 mode
  (`0x0301`, e.g. `0xB5` 4-byte XDATA payload sits at `cmd_buf[3..6]` =
  `report[4..7]` on S HS/SS; `MEASURED` on live MS2131S).

### 2.4 CRITICAL SAFETY HAZARD 3: Stock MS2130S `0xF4` SPI Master Uninitialized Wedge

`MEASURED`, `PROVEN` (`src/ms2130s/main.c:L489`,
`src/ms2130s/spi_master.c:L166-L173`):

- Stock MS2130S (`b30s`) boots with `usb_desc_stage(150, 0)` (`with_serial = 0`)
  and has no `0x19000` LED mode log, so `spi_flash_master_init()`
  (`SPIM_CFG |= 0xD0; P3.2 = 0;`) never runs at boot.
- Live silicon readback on MS2130S (`345f:2132`): `SFR 0xC7` (`SPIM_CFG`) =
  `0x10` (missing enable bits `0xD0`), `SFR 0xB0` (`P3`) = `0xFF` (`P3.2 = 1`,
  CS# left as input), and `PIN_MUX` (`0xF01F`) = `0x00`. By contrast, MS2130,
  MS2131, and MS2131S boot with `SPIM_CFG = 0xD0` and `P3 = 0xFA` (V2 via
  `0xFC40` serial read; MS2131S via `0x19000` `mode_log_valid`/`mode_load`).
- Sending `0xF4` (`FLASH_SIZE`) -- or any SPI opcode (`0x34`, `0xE7`+Report 3
  flash, `0xF5`, `0xF6`, `0xF7`, `0xF8`, `0xFB`, `0xFE`, `0xFF`) -- enters
  `spi_xfer_byte()` and spins forever in `while (!SPIM_DONE);` inside the EP0
  `SET_REPORT` handler. The USB device stays enumerated while every subsequent
  HID request returns `ETIMEDOUT` until physical USB replug.
- **Mandatory host-tool rule**: Before sending `0xF4` or any SPI opcode, read
  `SFR 0xC7` (`0xC5`) and `PIN_MUX 0xF01F` (`0xB5`). Refuse SPI opcodes unless
  `(SPIM_CFG & 0xD0) == 0xD0` (prevents 8051 wedge) and `(PIN_MUX & 0x10) != 0`
  (SPI pads muxed; when `SPIM_CFG = 0xD0` and `PIN_MUX[4] = 0`, `0xF4` does not
  hang but clocks floating `0xFF` and returns size 0).

### 2.5 CRITICAL QUIRK: Stock V2 `0xF800..0xF83F` Keil-CSE 1-Transfer Read Pipeline Lag

`MEASURED`, `PROVEN` (`src/ms2131/vendor_cmd_channel.c:L327`, `L376-L384`):

- In `vendor_cmd_exec()`, MacroSilicon declared `unsigned char xdata *ptr;`
  without `volatile`. Under Keil C51 `OPTIMIZE(9,SPEED)`, common-subexpression
  elimination removes the second `*ptr` read after the four `_nop_()`
  instructions in the `0xF800..0xF83F` arm: stock MS2130 and MS2131 binaries
  issue only one `MOVX A, @DPTR` per USB `0xB5` request, then `00 00 00 00 F0 22`
  stores the same stale accumulator `A` to `cmd_buf[3]` a second time.
- Because the V2 hardware `0xF800..0xF83F` MJPEG register bridge is 1-read-deep
  pipelined, every single V2 `0xB5` read to `0xF800..0xF83F` returns the
  previous `0xF8xx` address's latched byte and latches the newly requested
  address for the following transfer (`MEASURED` on live MS2130 and MS2131:
  single-pass `0xF820..0xF825` reads `00 00 D0 02 F0 00` forward and
  `00 00 00 F0 02 D0` in reverse, shifting idle 720x240 `D0 02 F0 00` at
  `0xF821..0xF824` by +1 byte into `0xD000 x 0xF002`).
- **Unaffected windows (`MEASURED`, `PROVEN`)**: V2 `0xF300..0xF4FF` calls
  `spin2(1)` between reads (`src/ms2131/vendor_cmd_channel.c:L385-L390`),
  preventing CSE (0 lag verified live). V3 (MS2130S/MS2131S) `0xFE00..0xFE6F`
  (`src/ms2131s/vendor_cmd_channel.c:L377-L385`,
  `src/ms2130s/vendor_cmd_channel.c:L349-L357`) reloads `DPL/DPH` after the four
  `_nop_()` instructions and executes two `MOVX A, @DPTR` reads (0 lag).
- **Mandatory host-tool rule**: For V2 (MS2130/MS2131) reads in
  `0xF800..0xF83F`, issue two consecutive `0xB5` requests per address and take
  byte 0 (`cmd_buf[3]`) of the 2nd reply. This is idempotent on both stock V2
  firmware and fixed V2 firmware (`volatile unsigned char xdata *ptr`).

---

## 3. Complete Vendor Opcode Reference (22 Non-S / 23 S)

All commands are 8 bytes in `cmd_buf[0..7]` (`PROVEN`,
`src/ms2131/vendor_cmd_channel.c:L322-L620`,
`src/ms2131s/vendor_cmd_channel.c:L322-L629`,
`src/ms2130s/vendor_cmd_channel.c:L294-L594`). Multi-byte addresses and counts
are big-endian (BE); Window A/B (`0xB7`/`0xB8`) and PHY (`0xB9`/`0xBA`) data
values are little-endian (LE).

| Opcode | Request `cmd_buf[0..7]` | Reply `cmd_buf[0..7]` | Effect and Line Citations (`2131` / `2131s` / `2130s`) | Status |
|---|---|---|---|---|
| `0x1n` (`0x10..0x1F`) | `[0x1n, aH, aL, d0..d4]` | Echo | Write `n = cmd[0] & 0x0F` bytes (`n <= 5`) to IDATA (`aH == 0`) or XDATA (`aH != 0`, alias `0xF202 -> 0xD002`) (`src/ms2131/vendor_cmd_channel.c:L340-L357`, `src/ms2131s/vendor_cmd_channel.c:L342-L358`, `src/ms2130s/vendor_cmd_channel.c:L314-L330`) | PROVEN |
| `0x34` | `[0x34, a2, a1, a0, d0..d3]` | Echo | SPI NOR flash write 4 bytes at 24-bit BE address (`src/ms2131/vendor_cmd_channel.c:L562-L567`, `src/ms2131s/vendor_cmd_channel.c:L564-L569`, `src/ms2130s/vendor_cmd_channel.c:L532-L537`) | PROVEN |
| `0xA6` | `[0xA6, ...]` | Unchanged | **S-series only**: empty `return;` stub (absent on non-S) (`src/ms2131s/vendor_cmd_channel.c:L616-L617`, `src/ms2130s/vendor_cmd_channel.c:L580-L581`) | PROVEN |
| `0xB5` | `[0xB5, aH, aL, ...]` | `[0xB5, aH, aL, d0..d3, x]` | Read 4 bytes from IDATA (`aH == 0`) or XDATA (`aH != 0`); special windows below (`src/ms2131/vendor_cmd_channel.c:L363-L445`, `src/ms2131s/vendor_cmd_channel.c:L363-L446`, `src/ms2130s/vendor_cmd_channel.c:L335-L414`) | MEASURED |
| `0xB6` | `[0xB6, aH, aL, d, ...]` | Echo | Write 1 byte to IDATA (`aH == 0`) or XDATA (`0xF202 -> 0xD002`); escape `[0xB6, 0xDD, 0xFF, 0x5A]` sets `REENUM_FLAG = 1` (`src/ms2131/vendor_cmd_channel.c:L447-L462`, `src/ms2131s/vendor_cmd_channel.c:L448-L463`, `src/ms2130s/vendor_cmd_channel.c:L416-L431`) | PROVEN |
| `0xB7` | `[0xB7, sel, aH, aL, ...]` | `[0xB7, sel, aH, aL, d0..d3]` | Read 32-bit LE via Window A (`sel == 0`, DWC3 regs) or Window B (`sel != 0`, DMA RAM); mutates address SFR (`src/ms2131/vendor_cmd_channel.c:L464-L474`, `src/ms2131s/vendor_cmd_channel.c:L465-L475`, `src/ms2130s/vendor_cmd_channel.c:L433-L443`) | PROVEN |
| `0xB8` | `[0xB8, sel, aH, aL, d0..d3]` | Echo | Write 32-bit LE via Window A (`sel == 0`) or Window B (`sel != 0`) (`src/ms2131/vendor_cmd_channel.c:L476-L484`, `src/ms2131s/vendor_cmd_channel.c:L477-L485`, `src/ms2130s/vendor_cmd_channel.c:L445-L453`) | PROVEN |
| `0xB9` | `[0xB9, sel, reg, ...]` | `[0xB9, sel, reg, lo, hi, ...]` | Read 16-bit LE from HDMI RX PHY `IREG` (`sel == 0`) or TX serial master `0xFDE0` (`sel != 0`, called twice; **omitted on `b30s`**) (`src/ms2131/vendor_cmd_channel.c:L486-L495`, `src/ms2131s/vendor_cmd_channel.c:L487-L496`, `src/ms2130s/vendor_cmd_channel.c:L455-L463`) | PROVEN |
| `0xBA` | `[0xBA, sel, reg, lo, hi, ...]` | Echo | Write 16-bit LE to HDMI RX PHY `IREG` (`sel == 0`) or TX serial master (`sel != 0`; **omitted on `b30s`**) (`src/ms2131/vendor_cmd_channel.c:L497-L503`, `src/ms2131s/vendor_cmd_channel.c:L498-L504`, `src/ms2130s/vendor_cmd_channel.c:L465-L472`) | PROVEN |
| `0xC5` | `[0xC5, sfr, ...]` | `[0xC5, sfr, val, ...]` | Read whitelisted 8051 SFR (23 non-S / 27 S; unknown SFR ignored) (`src/ms2131/vendor_cmd_channel.c:L505-L507`, `src/ms2131s/vendor_cmd_channel.c:L506-L508`, `src/ms2130s/vendor_cmd_channel.c:L474-L476`) | MEASURED |
| `0xC6` | `[0xC6, sfr, val, ...]` | Echo | Write whitelisted 8051 SFR (23 non-S / 26 S; `0xFD` R/O) (`src/ms2131/vendor_cmd_channel.c:L509-L511`, `src/ms2131s/vendor_cmd_channel.c:L510-L512`, `src/ms2130s/vendor_cmd_channel.c:L478-L480`) | PROVEN |
| `0xD5` | `[0xD5, a2, a1, a0, ...]` | `[w0_b0..b3, w1_b0..b3]` | Read 2 x 32-bit SDRAM words via paged window (`0xF057`/`0xF058` + `SFR 0x8E`) (`src/ms2131/vendor_cmd_channel.c:L513-L521`, `src/ms2131s/vendor_cmd_channel.c:L514-L522`, `src/ms2130s/vendor_cmd_channel.c:L482-L490`) | PROVEN |
| `0xD6` | `[0xD6, a2, a1, a0, d0..d3]` | Echo | Write 1 x 32-bit SDRAM word via paged window (`src/ms2131/vendor_cmd_channel.c:L523-L530`, `src/ms2131s/vendor_cmd_channel.c:L524-L531`, `src/ms2130s/vendor_cmd_channel.c:L492-L499`) | PROVEN |
| `0xE7` | `[0xE7, a3..a0, c1, c0, sel]` | Echo | Arm bulk Report 2/3 transfer: `hid_spi_adr = BE32([1..4])`, `hid_spi_todo = BE16([5..6])`; S adds `hid_mem_sel = [7]` (0=flash, nonzero=SDRAM) (`src/ms2131/vendor_cmd_channel.c:L532-L536`, `src/ms2131s/vendor_cmd_channel.c:L533-L538`, `src/ms2130s/vendor_cmd_channel.c:L501-L506`) | PROVEN |
| `0xF4` | `[0xF4, ...]` | Differs (Sec. 4.2) | JEDEC `0x9F` flash size (`0x10..0x18` -> 64 KiB..16 MiB, else 0) + clears `hid_spi_todo = 0` (`src/ms2131/vendor_cmd_channel.c:L538-L546`, `src/ms2131s/vendor_cmd_channel.c:L540-L548`, `src/ms2130s/vendor_cmd_channel.c:L508-L516`) | MEASURED |
| `0xF5` | `[0xF5, a2, a1, a0, ...]` | `[d0..d7]` (overwrites all 8 B) | SPI NOR read 8 bytes at 24-bit BE address (`src/ms2131/vendor_cmd_channel.c:L548-L553`, `src/ms2131s/vendor_cmd_channel.c:L550-L555`, `src/ms2130s/vendor_cmd_channel.c:L518-L523`) | MEASURED |
| `0xF6` | `[0xF6, a2, a1, a0, d, ...]` | Echo | SPI NOR write 1 byte at 24-bit BE address (`src/ms2131/vendor_cmd_channel.c:L555-L560`, `src/ms2131s/vendor_cmd_channel.c:L557-L562`, `src/ms2130s/vendor_cmd_channel.c:L525-L530`) | PROVEN |
| `0xF7` | `[0xF7, sub, ...]` | `sub==0`: `[d0..d7]` | 4 KiB flash burst read: `sub != 0` fills 4 KiB RAM buffer from flash `[2..4]` BE (`len` `[5..6]`); `sub == 0` reads 8 B at offset `[2..3]` BE (`src/ms2131/vendor_cmd_channel.c:L569-L571`, `src/ms2131s/vendor_cmd_channel.c:L571-L573`, `src/ms2130s/vendor_cmd_channel.c:L539-L541`) | MEASURED |
| `0xF8` | `[0xF8, sub, ...]` | Echo | 4 KiB flash burst write: `sub != 0` sets `wdest`/`wlen`; `sub == 0` appends 6 bytes `[2..7]` and flushes when `wfill >= wlen` (`src/ms2131/vendor_cmd_channel.c:L573-L575`, `src/ms2131s/vendor_cmd_channel.c:L575-L577`, `src/ms2130s/vendor_cmd_channel.c:L543-L545`) | PROVEN |
| `0xFB` | `[0xFB, a2, a1, a0, ...]` | Echo | Checked 4 KiB sector erase (`0x20`, marker `0x55`), fallback checked 64K/32K block erase (`0xD8`/`0x52`, marker `0xAA`) (`src/ms2131/vendor_cmd_channel.c:L577-L587`, `src/ms2131s/vendor_cmd_channel.c:L579-L589`, `src/ms2130s/vendor_cmd_channel.c:L547-L553`) | PROVEN |
| `0xFC` | `[0xFC, flag, ...]` | Echo | Set `hid_only = flag`; if previously 0, sets `REENUM_FLAG = 1`. **S also sets `PIN_MUX 0xF01F \|= 0x10` and calls `spi_flash_master_init()`** (`src/ms2131/vendor_cmd_channel.c:L589-L596`, `src/ms2131s/vendor_cmd_channel.c:L591-L600`, `src/ms2130s/vendor_cmd_channel.c:L555-L564`) | PROVEN |
| `0xFD` | `[0xFD, ...]` | `[0xFD, 0xFD, pending, ...]` | Writes `cmd_buf[1] = 0xFD`, `cmd_buf[2] = erase_pending`, and clears `hid_spi_todo = 0` (safe disarm) (`src/ms2131/vendor_cmd_channel.c:L598-L602`, `src/ms2131s/vendor_cmd_channel.c:L602-L606`, `src/ms2130s/vendor_cmd_channel.c:L566-L570`) | MEASURED |
| `0xFE` | `[0xFE, ...]` | Echo | Immediate checked chip erase (`0xC7`/`0x60`, marker `0x5A`) (`src/ms2131/vendor_cmd_channel.c:L604-L606`, `src/ms2131s/vendor_cmd_channel.c:L608-L610`, `src/ms2130s/vendor_cmd_channel.c:L572-L574`) | PROVEN |
| `0xFF` | `[0xFF, ...]` | Echo | Deferred chip erase: sets `erase_pending = 1` (executed on next `housekeeping_pass()`) (`src/ms2131/vendor_cmd_channel.c:L608-L610`, `src/ms2131s/vendor_cmd_channel.c:L612-L614`, `src/ms2130s/vendor_cmd_channel.c:L576-L578`) | PROVEN |
| Other | `[op, ...]` | Unchanged | Calls `cmd_unknown(cmd_buf)` (leaves `cmd_buf` unchanged) (`src/ms2131/vendor_cmd_unknown.c:L26-L30`) | PROVEN |

No opcode reads 8051 CODE memory directly (`PROVEN`).

---

## 4. Per-Opcode Quirks and Variant Differences

### 4.1 `0xB5` (`READ_DATA`) Special Address Windows

1. **IDATA aliasing (`aH == 0x00`) (`PROVEN`)**: When `cmd_buf[1] == 0x00`,
   `0xB5` dereferences an 8051 `idata` pointer (`0x00..0xFF`), not XDATA.
   XDATA `0x0000..0x00FF` is unreachable via `0xB5`
   (`src/ms2131/vendor_cmd_channel.c:L368-L377`).
2. **HDMI RX 32-bit window (`0xE000..0xEFFF`) (`PROVEN`)**:
   - 4-byte aligned (`(aL & 3) == 0`): reads `XBYTE[base]`, runs 4 `_nop_()`,
     then reads 4 bytes into `cmd_buf[3..6]`.
   - Unaligned (`(aL & 3) != 0`): reads `XBYTE[base & ~3]` twice separated by 4
     `_nop_()`, then returns only 1 valid byte in `cmd_buf[3]`
     (`src/ms2131/vendor_cmd_channel.c:L397-L438`,
     `src/ms2131s/vendor_cmd_channel.c:L398-L439`).
3. **1-byte double-read windows (`MEASURED`, `PROVEN`)**: Only `cmd_buf[3]` is
   valid (a single byte is read twice with a delay between reads):
   - `0xF300..0xF4FF` (all variants): `spin2(1)` between reads (0 pipeline lag
     verified on live MS2130, MS2131, and MS2130S).
   - `0xF800..0xF83F` (non-S) vs `0xFE00..0xFE6F` (S) (MJPEG encoder block):
     source places 4 `_nop_()` between reads
     (`src/ms2131/vendor_cmd_channel.c:L327`, `L376-L384`,
     `src/ms2131s/vendor_cmd_channel.c:L377-L385`,
     `src/ms2130s/vendor_cmd_channel.c:L349-L357`). On stock V2 (MS2130/MS2131),
     non-`volatile` `ptr` lets Keil C51 CSE drop the second `MOVX A, @DPTR`
     read, causing a 1-transfer pipeline lag (Section 2.5); hosts must read
     each V2 `0xF800..0xF83F` address twice and keep byte 0 of the 2nd reply.
     V3 `0xFE00..0xFE6F` executes both reads (0 lag), but when UVC streaming is
     stopped (`0xF004 = 0x00`, `0xF00B = 0x07`, `0xF00C = 0x00`,
     `0xF01D = 0xB6`) the MJPEG block is clock-gated and every address in
     `0xFE00..0xFE6F` repeats the single last latched byte (`0x00`, `0x01`, or
     `0xFF`; `MEASURED` P5 on live MS2131S).

### 4.2 `0xF4` (`FLASH_SIZE`) 1-Byte `cmd_buf` Shift

`0xF4` exists on both non-S and S-series, but writes `cmd_buf` at offsets that
differ by 1 byte (`PROVEN`, `src/ms2131/vendor_cmd_channel.c:L538-L546`,
`src/ms2131s/vendor_cmd_channel.c:L540-L548`):

| Mode | `cmd_buf` Layout | On-Wire `GET_REPORT` Bytes |
|---|---|---|
| Non-S normal (`0x0300`, 8 B) | `[0xF4, 0xF4, s3, s2, s1, s0, x, x]` | `[0xF4, 0xF4, s3, s2, s1, s0, x, x]` (`size32` BE at `[2..5]`) |
| Non-S HID-only (`0x0301`, 9 B) | `[0xF4, 0xF4, s3, s2, s1, s0, x, x]` | `[0x01, 0xF4, 0xF4, s3, s2, s1, s0, x, x]` (`size32` BE at `[3..6]`) |
| **S HS/SS (`0x0301`, 9 B)** | **`[0xF4, s3, s2, s1, s0, x, x, x]`** | **`[0x01, 0xF4, s3, s2, s1, s0, x, x, x]` (`size32` BE at `[2..5]`)** |
| S FS (`0x0300`, 8 B, refused) | `[0xF4, s3, s2, s1, s0, x, x, x]` | `[0xF4, s3, s2, s1, s0, x, x, x]` (`size32` BE at `[1..4]`) |

S firmware shifts `cmd_buf` left by 1 byte inside `case 0xF4` so that after
`hid_feature_in()` prepends Report ID `0x01`, the HS/SS on-wire reply bytes
`[1..5]` (`[0xF4, s3, s2, s1, s0]`) match non-S raw `[1..5]`.
`MEASURED` (Section 2.4): do not send `0xF4` until `(SFR 0xC7 & 0xD0) == 0xD0`
(stock MS2130S boots `0x10` and wedges inside `while (!SPIM_DONE);`).

### 4.3 `0xE7` Bulk Transfers, `spi_flash_stream`, and Final-Chunk Bug

- **Hardcoded Report ID `0x03` (`PROVEN`)**: `spi_flash_stream()` writes byte 0
  of DMA `0x4000` (`HID_FEATURE_IN_BUF`) as constant 3 (`STREAM_REPORT_ID`),
  even when servicing Report ID 2 (`0x0302`) (`src/ms2131/spi_master.c:L215-L239`,
  `src/ms2131s/spi_master.c:L136-L160`).
- **S-series SDRAM bulk mode (`hid_mem_sel`: `DATA 0x3B` on `b31s`/`b30s`,
  `DATA 0x26` on `z6`) (`PROVEN`)**: When `cmd_buf[7] != 0` in `0xE7`, Report
  2/3 transfers read/write SDRAM via `sdram_read()`/`sdram_write()` through
  `portb_write_block_4000()` / `portb_read_block_0()`, advancing the word
  address by `(wLength - 4) / 4` (`src/ms2131s/vendor_cmd_channel.c:L706-L732`,
  `L770-L789`, `targets/z6/00-place.tsv:L42`).
- **Final-chunk address bug (`MEASURED`, `PROVEN`)**: In `hid_feature_in()` when
  `hid_spi_todo < chunk_len`, firmware executes `hid_spi_todo = 0` before
  `hid_spi_adr += hid_spi_todo`, so `hid_spi_adr` does not advance on the final
  short chunk (`src/ms2131/vendor_cmd_channel.c:L737-L748`,
  `src/ms2131s/vendor_cmd_channel.c:L696-L719`). `MEASURED` on live MS2131S
  SuperSpeed Linux `hidraw`: a 98,356 B (24x4095 + 76 B) `0xE7` + Report 3
  transfer completed in 201 ms (~489 KB/s) with `IDATA 0x39..0x3F` reading
  `hid_spi_todo = 0x0000`, `hid_mem_sel = 0x00`, and `hid_spi_adr = 0x00017FE8`
  (24 * 4095, omitting the final 76 B advance).
- **Bulk flash host auto-probe**: On S HS/SS, host tools may use `0xE7`
  (`hid_mem_sel = 0`) + Report 3 (`0x0303`, 4095 B payload) for fast flash
  dumps after verifying `(SPIM_CFG & 0xD0) == 0xD0` and `(PIN_MUX & 0x10) != 0`,
  cross-checking the first 8 bytes against `0xF5` and falling back to `0xF7` /
  `0xF5` on mismatch.

### 4.4 `0xC5` / `0xC6` Whitelisted 8051 SFRs

Unlisted SFR addresses are silently ignored (`PROVEN`,
`src/ms2131/vendor_cmd_channel.c:L655-L724`,
`src/ms2131s/vendor_cmd_channel.c:L890-L957`,
`src/ms2130s/vendor_cmd_channel.c:L831-L896`). `SFR 0xFF` (`BANK`) is not
whitelisted.

| SFRs | Access | Availability | Description |
|---|---|---|---|
| `0x80`, `0x90`, `0xA0`, `0xB0` | R/W | All | GPIO ports `P0`, `P1`, `P2`, `P3` |
| `0xA1`, `0xA2`, `0xB1`, `0xB2` | R/W | All | Port configs `P1_CFG`, `SFR_A2` (`0x00` V2 / `0x64` V3), `P3_CFG`, `SFR_B2` |
| `0x88`, `0x89`, `0x98`, `0x99` | R/W | All | `TCON`, `TMOD`, `SCON`, `SBUF` |
| `0x8E`, `0xAA`, `0xBA` | R/W | All | `SFR_8E` (`INFERRED`: MOVX stretch), `SFR_AA`, `SFR_BA` |
| `0xBC`, `0xBD`, `0xBE`, `0xBF` | R/W | All | 32-bit Timer 1 `T1_BC..T1_BF` (`MEASURED`: live running ~24/~48 MHz counter on read) |
| `0xC7`, `0xC8`, `0xC9`, `0xCA` | R/W | All | SPI Master `SPIM_CFG` (`0x10` MS2130S / `0xD0` others), `SPIM_CMD`, `SPIM_DATA`, `SPIM_CTRL` |
| `0xFA`, `0xFC`, `0xFE` | R/W | **S only** | Clock/misc SFRs (`MEASURED` P12: `0xFA=0x01`, `0xFC=0x00` 24 MHz MS2130S / `0x01` 48 MHz MS2131S, `0xFE=0x00`) |
| `0xFD` | **R/O** | **S only** | Read via `0xC5` only (`MEASURED` P12: idle `0x02` on MS2130S/MS2131S; not in `0xC6` write switch) |

### 4.5 Other Opcode Quirks and Stock Boot Gates

- **`0xB9` / `0xBA` on `b30s` (`PROVEN`)**: `b30s` omits HDMI TX, so the
  `sel != 0` arm is empty; `0xB9` with `sel != 0` returns uninitialized stack
  bytes in `cmd_buf[3..4]` (`src/ms2130s/vendor_cmd_channel.c:L455-L463`). On
  `ms2131`/`lib2027`/`b31s`/`z6`, `0xB9` with `sel != 0` calls `serm_read16()`
  twice and keeps the second result.
- **Stock boot gate state (`MEASURED`, `PROVEN`)**: On all 4 chips (MS2130,
  MS2131, MS2130S, MS2131S), `PIN_MUX` (`0xF01F` bit 4, SPI pin mux) and
  `EDID_GATE` (`0xF062` bit 7, upstream EDID RAM gate) boot cleared (`0x00`).
  MS2130S also boots with `SFR 0xC7` (`SPIM_CFG`) = `0x10` (disabled; Section
  2.4) while MS2130/MS2131/MS2131S boot `0xD0`. Strictly read-only host tools
  never toggle `0xF01F`, `0xF062`, or `0xC7`, and refuse SPI opcodes unless
  both `(SPIM_CFG & 0xD0) == 0xD0` and `(PIN_MUX & 0x10) != 0`.

---

## 5. Safe Read-Only Host Whitelist

Strictly read-only host clients enforce an opcode whitelist containing only
side-effect-free inspection opcodes:

- **Allowed read-only opcodes**:
  - `0xB5` (`READ_DATA`): XDATA/IDATA inspection (host avoids write-1-to-clear
    or read-clear interrupt status registers; on V2 `0xF800..0xF83F`, host must
    issue two consecutive reads per address and keep byte 0 of the 2nd reply,
    Section 2.5).
  - `0xC5` (`READ_SFR_DATA`): whitelisted 8051 SFR reads.
  - `0xF4` (`FLASH_SIZE`): JEDEC `0x9F` flash capacity + clears `hid_spi_todo`
    (must verify `(SFR 0xC7 & 0xD0) == 0xD0` and `(PIN_MUX & 0x10) != 0` first;
    Section 2.4).
  - `0xF5` (`READ_FLASH_EIGHT_BYTES`): 8-byte SPI NOR flash read (same pre-flight
    `SPIM_CFG` + `PIN_MUX` guard).
  - `0xF7` (`READ_FLASH_BURST`): 4 KiB flash read burst fill and 8-byte drain
    (same pre-flight `SPIM_CFG` + `PIN_MUX` guard).
  - `0xFD` (`ERASE_PENDING_GET`): erase status read + clears `hid_spi_todo = 0`.
  - `0xE7` (`mem_sel = 0`) + Report 3 (`0x0303`): flash-only bulk read on S
    HS/SS (same pre-flight `SPIM_CFG` + `PIN_MUX` guard), verified against `0xF5`
    on the first 8 bytes.
- **Excluded non-pure reads (disallowed in read-only mode)**:
  - `0xB7`: mutates Window A/B SFR address latches (`0xD5/D6` or `0xDD/DE`),
    racing with `INT0` if not gated.
  - `0xD5`: mutates `0xF057`/`0xF058` SDRAM page registers and `SFR 0x8E`.
  - `0xB9`: triggers an HDMI RX `IREG` or TX serial master bus transaction and
    clears `0xEFE8` interrupt status.
- **Open-firmware volatile RAM config (`0xA0`, Section 8)**:
  - Subcommands `0x00..0x02` (`GET_INFO`, `GET_LIVE`, `GET_DEFAULT`) are
    strictly read-only.
  - Subcommands `0x03..0x04` (`SET_KEY`, `RESET_RAM`) mutate volatile RAM only
    and require a pre-flight `0xA0 0x00` probe that refuses stock firmware and
    `P2.1 == 0` recovery mode; subcommands `>= 0x05` are rejected at the host
    wire layer.

---

## 6. Five-Variant Matrix

| Feature | `ms2131` | `lib2027` | `b31s` | `b30s` | `z6` |
|---|---|---|---|---|---|
| Normal HS/SS framing | Raw 8 B (`0x0300`, 23 B desc) | Raw 8 B (`0x0300`, 23 B desc) | Report 1 (`0x0301`, 54 B desc) | Report 1 (`0x0301`, 54 B desc) | Report 1 (`0x0301`, 54 B desc) |
| `wValue=0x0300` at HS/SS | Safe (executes cmd) | Safe (executes cmd) | **HAZARD: `flash_write`** | **HAZARD: `flash_write`** | **HAZARD: `flash_write`** |
| Boot `SPIM_CFG` (`SFR 0xC7`) | `0xD0` (`0xFC40` serial read) | `0xD0` (`0xFC40` serial read) | `0xD0` (`0x19000` mode log) | **`0x10` (HAZARD: `0xF4` wedges)** | `0xD0` (`0x19000` mode log) |
| `cmd_buf` XDATA addr | `0x12B4` | `0x12B5` | `0x12C2` | `0x12C2` | `0x12C2` |
| `0xF4` `cmd_buf` offsets | `[1]=0xF4, [2..5]=sz` | `[1]=0xF4, [2..5]=sz` | `[0]=0xF4, [1..4]=sz` | `[0]=0xF4, [1..4]=sz` | `[0]=0xF4, [1..4]=sz` |
| `0xB5` 2nd double-read range | `0xF800..0xF83F` (**1-xfer CSE lag**) | `0xF800..0xF83F` (**1-xfer CSE lag**) | `0xFE00..0xFE6F` (0 lag) | `0xFE00..0xFE6F` (0 lag) | `0xFE00..0xFE6F` (0 lag) |
| `0xC5` / `0xC6` SFR count | 23 R / 23 W | 23 R / 23 W | 27 R / 26 W | 27 R / 26 W | 27 R / 26 W |
| `0xE7` SDRAM (`hid_mem_sel`) | Absent | Absent | Present (`[7]`) | Present (`[7]`) | Present (`[7]`) |
| `0xB9`/`0xBA` `sel != 0` TX | Present (`serm`) | Present (`serm`) | Present (`serm`) | **Omitted (empty)** | Present (`serm`) |
| `0xFC` SPI init | Sets `hid_only` + reenum | Sets `hid_only` + reenum | +`0xF01F\|=0x10` + `spi_flash_master_init` | +`0xF01F\|=0x10` + `spi_flash_master_init` | +`0xF01F\|=0x10` + `spi_flash_master_init` |
| `0xA6` opcode | Unknown (`cmd_unknown`) | Unknown (`cmd_unknown`) | Empty `return;` | Empty `return;` | Empty `return;` |

---

## 7. Known Errata

- `CONTRADICTED` (`0xF4` is not S-series only): Earlier notes claimed `0xF4`
  existed only on S parts. `PROVEN`: `case HID_OP_FLASH_SIZE` is present on
  both non-S and S (`src/ms2131/vendor_cmd_channel.c:L538-L546`), with the
  1-byte `cmd_buf` offset shift documented in Section 4.2.
- `PROVEN` (S-series `wValue=0x0300` flash-corruption trap): Never send Report
  ID 0 to an S-series device at HS/SS (`src/ms2131s/vendor_cmd_channel.c:L744-L791`).
- `MEASURED` (stock MS2130S `0xF4` SPI wedge, Section 2.4): Stock MS2130S boots
  with `SFR 0xC7 = 0x10` and `PIN_MUX = 0x00`; sending `0xF4` or any SPI opcode
  spins forever in `while (!SPIM_DONE);` until USB replug
  (`src/ms2130s/main.c:L489`, `src/ms2130s/spi_master.c:L166-L173`).
- `MEASURED` (stock V2 `0xF800..0xF83F` 1-transfer CSE pipeline lag, Section 2.5):
  Non-`volatile` `ptr` in `src/ms2131/vendor_cmd_channel.c:L327, L376-L384`
  causes Keil C51 CSE to emit a single `MOVX A, @DPTR` per `0xB5` request;
  every single-pass V2 `0xF800..0xF83F` read returns the previous `0xF8xx`
  address's byte (hosts must issue two `0xB5` reads per address and keep the
  2nd reply).
- `PROVEN` (opcode `0x1n` vs flash erase): `0x10..0x1F` is multi-byte
  IDATA/XDATA write (`n = cmd[0] & 0x0F`), not flash erase (`0xFB`/`0xFE`/`0xFF`
  are flash erase).
- `PROVEN` (opcode `0x34` / `0xF6` / `0xF8`): `0x34` is 4-byte SPI NOR flash
  write, `0xF6` is 1-byte SPI NOR flash write, and `0xF8` is 4 KiB SPI NOR
  burst write (not EEPROM/I2C or reboot).

---

## 8. Open-Firmware Volatile RAM Configuration (`0xA0`)

`open-ms213x` adds vendor opcode `0xA0` on the existing
8-byte `cmd_buf[0..7]` channel (raw 8 B Report ID 0 `0x0300` on flat V2 normal
mode; numbered 9 B Report ID 1 `0x0301`, wire `[0x01, cmd_buf[0..7]]`, on
S-series SS/HS/FS and on V2/V3 `P2.1 == 0` recovery mode).

### 8.1 Stock vs Open Firmware Detection and Safety Guarantees

- `PROVEN`: `0xA0` is unused across all 5 matched stock builds (`ms2131`,
  `lib2027`, `b31s`, `b30s`, `z6`). All five fall through to
  `default: cmd_unknown(cmd_buf);` (`src/ms2131/vendor_cmd_channel.c:L612-L614`,
  `src/ms2131s/vendor_cmd_channel.c:L619-L621`,
  `src/ms2130s/vendor_cmd_channel.c:L583-L585`,
  `src/ms2131/vendor_cmd_unknown.c:L26-L30`), leaving `cmd_buf` unchanged
  (`[0xA0, 0x00, ...]`). Hosts also treat an EP0 STALL as non-supporting.
- `MEASURED`: Live 4-chip verification on stock MS2130 (`345f:2130`, unnumbered
  Report ID 0), MS2131 (`345f:2131`, Report ID 0), MS2130S (`345f:2132`,
  numbered Report ID 1), and MS2131S (`345f:2133`, Report ID 1) confirms
  probing `0xA0 0x00` returns echoed `cmd_buf[1] == 0x00` (no `0x80` ACK) with
  zero hangs and zero register or telemetry state changes.
- **Deterministic open-firmware ACK (`cmd_buf[1] = sub | 0x80`)**: Open
  firmware sets bit 7 of the subcommand byte in every `0xA0` reply. Hosts must
  send read-only `0xA0 0x00` (`GET_INFO`) first and verify
  `cmd_buf[0] == 0xA0`, `cmd_buf[1] == 0x80`, and `cmd_buf[2] != 0`
  (`schema_ver`) before issuing `SET_KEY` (`0x03`) or `RESET_RAM` (`0x04`). An
  echoed `cmd_buf[1] == 0x00` or EP0 STALL identifies stock firmware, where
  mutating subcommands must be refused.
- **Strictly volatile RAM (zero flash writes)**: `SET_KEY` and `RESET_RAM`
  mutate only XDATA `cfg_live` and set `cfg_dirty` for `cfg_apply_pending()` in
  `main()`. Changes revert to embedded `"MSCF"` defaults on USB replug. Open
  firmware compiles zero SPI NOR write/erase opcodes, and no flash-save
  subcommand exists (`sub >= 0x05` returns `CFG_ERR_BAD_KEY = 1`).
- **Read-only recovery mode (`P2.1 == 0`)**: Recovery boots with
  `cfg_source = 3` (`MS_CFG_SRC_RECOVERY`) and hardcoded safe defaults;
  `GET_INFO`/`GET_LIVE`/`GET_DEFAULT` remain readable while `SET_KEY` and
  `RESET_RAM` refuse modification with `CFG_ERR_RECOVERY = 4`.
- **Browser WebHID clients**: Must filter on `usagePage 0xFF00` (VID `0x345F`,
  PIDs `0x2130..0x2133`/`0x0001`), reject any opcode `!= 0xA0` or `sub > 0x04`,
  enforce descriptor-first Report ID 1 vs 0 framing (refusing Report ID 0 on
  S-series/recovery PIDs), and run the read-only `0xA0 0x00` (`GET_INFO`)
  stock-chip/recovery guard before any `SET_KEY` or `RESET_RAM`.

### 8.2 Subcommand Request and Reply Layouts (`cmd_buf[0..7]`)

In Report ID 1 mode (`0x0301`), `cmd_buf[k]` sits at wire byte `report[k + 1]`.

| Sub | Command | Request `cmd_buf[0..7]` | Reply `cmd_buf[0..7]` | Behavior |
|---|---|---|---|---|
| `0x00` | `GET_INFO` | `[A0, 00, 00, 00, 00, 00, 00, 00]` | `[A0, 80, ver, tid, cap, src, maj, min]` | Read-only probe: `ver = 1`, `tid` (`0x30`..`0x33`), `cap_flags`, `cfg_source`, `fw_ver[0..1]` |
| `0x01` | `GET_LIVE` | `[A0, 01, ofs, 00, 00, 00, 00, 00]` | `[A0, 81, ofs, b0, b1, b2, b3, err]` | Read 4 bytes of live 24 B `cfg_live` at `ofs` (0..23); tail past byte 23 zero-padded; `ofs >= 24` returns `b0..b3 = 0`, `err = 2` |
| `0x02` | `GET_DEFAULT` | `[A0, 02, ofs, 00, 00, 00, 00, 00]` | `[A0, 82, ofs, b0, b1, b2, b3, err]` | Read 4 bytes of compiled `"MSCF"` body `[22..45]` (or hard fallback if CRC invalid / recovery) at `ofs` (0..23) |
| `0x03` | `SET_KEY` | `[A0, 03, key, val, 00, 00, 00, 00]` | `[A0, 83, key, applied, 00, 00, 00, err]` | Update volatile `cfg_live[key] = val` (`key` `0x00..0x0A`), set `cfg_source = 1`, arm `cfg_dirty`; on error `applied = 0` |
| `0x04` | `RESET_RAM` | `[A0, 04, 00, 00, 00, 00, 00, 00]` | `[A0, 84, 00, 00, 00, 00, 00, err]` | Reload `"MSCF"` defaults (or hard fallback), reset `cfg_source` to 0 (or 2), arm `cfg_dirty = 0xFF` |
| `>= 0x05` | Reserved | `[A0, sub, ...]` | `[A0, sub\|80, 00, 00, 00, 00, 00, 01]` | Rejected with `CFG_ERR_BAD_KEY = 1` (zero side effects) |

`GET_INFO` metadata fields:
- `tid` (`target_id`): `0x30` (`ms2130`), `0x31` (`ms2131`), `0x32` (`ms2130s`), `0x33` (`ms2131s`).
- `cap` (`cap_flags`): bit 0 (`0x01`) `MS_CAP_HDMI_TX`, bit 1 (`0x02`)
  `MS_CAP_SPDIF_OUT`, bit 2 (`0x04`) `MS_CAP_EXT_CODEC`, bit 3 (`0x08`)
  `MS_CAP_UVC_XU` (`MS_ENABLE_UVC_XU=1`), bit 4 (`0x10`) `MS_CAP_FLASH_SAVE`
  (0), bit 5 (`0x20`) `MS_CAP_S_SERIES` (banked V3 target), bit 6 (`0x40`)
  `MS_CAP_OSD` (S-series `MS_ENABLE_OSD=1`).
- `src` (`cfg_source`): 0 = `CODE_DEFAULT` (valid `"MSCF"` CRC-16), 1 =
  `RAM_OVERRIDE` (modified via `SET_KEY`), 2 = `HARD_FALLBACK` (`"MSCF"`
  header/CRC invalid at boot), 3 = `RECOVERY` (`P2.1 == 0`, read-only).

### 8.3 Policy Keys (`key_id` `0x00..0x0A`) and Error Codes (0..4)

`key_id` matches byte offsets 0..10 of the 24-byte `struct ms_cfg_body`. Body
bytes `[11..18]` (`serial_override[8]`, 8 ASCII digits or `0xFF` x 8) and
`[19..23]` (`reserved[5]`, `0x00`) are readable via `GET_LIVE`/`GET_DEFAULT`
(`ofs` 8..20) but not writable over `0xA0` (`key_id >= 0x0B` returns
`CFG_ERR_BAD_KEY`).

| `key_id` | Policy Field | Valid Range | Meaning |
|---|---|---|---|
| `0x00` | `nosig_mode` | 0..1 | 0 = colorbar, 1 = hold stream |
| `0x01` | `raw_bypass_mode` | 0..3 | bit 0 = VEHC/1:1 bypass, bit 1 = raw 4:2:2 / RGB24 |
| `0x02` | `sharpness` | 0..1 | 0 = off, 1 = stock peaking |
| `0x03` | `mjpeg_q_default` | 0..4 | 0 = auto, 1..4 = fixed Q0..Q3 (`q75`..`q25`) |
| `0x04` | `mjpeg_vehc_mode` | 0..1 | 0 = neutral desktop, 1 = stock midpoint |
| `0x05` | `spdif_out_mode` | 0..1 | 0 = off (always accepted), 1 = enable (`err = 3` if `(cap & 0x02) == 0`) |
| `0x06` | `edid_mode` | 0..1 | 0 = auto DDC filter on TX chips, 1 = force fallback EDID |
| `0x07` | `pu_def[0]` | 0..100 | UVC PU Brightness default (50 neutral) |
| `0x08` | `pu_def[1]` | 0..100 | UVC PU Contrast default (50 neutral) |
| `0x09` | `pu_def[2]` | 0..100 | UVC PU Hue default (50 neutral) |
| `0x0A` | `pu_def[3]` | 0..100 | UVC PU Saturation default (50 neutral) |

| `err` (`cmd_buf[7]`) | Symbol | Meaning |
|---|---|---|
| 0 | `CFG_ERR_OK` | Command succeeded |
| 1 | `CFG_ERR_BAD_KEY` | Unknown `key_id` (`> 0x0A`) or unknown subcommand (`>= 0x05`) |
| 2 | `CFG_ERR_RANGE` | Value out of range for `key_id`, or `ofs >= 24` in `GET_LIVE`/`GET_DEFAULT` |
| 3 | `CFG_ERR_UNSUPPORTED` | Feature not compiled in (e.g. `spdif_out_mode = 1` without `MS_CAP_SPDIF_OUT`) |
| 4 | `CFG_ERR_RECOVERY` | Write refused in `P2.1 == 0` recovery mode (`SET_KEY` / `RESET_RAM`) |
