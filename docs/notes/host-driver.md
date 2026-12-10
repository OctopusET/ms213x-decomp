# MacroSilicon MS91xx Host Driver vs MS2131 Firmware

Static cross-check of MacroSilicon's GPL-2.0 Linux host driver (`macrosilicon-usbdisplay`: FrameBuffer 3.0.2.9, 3.0.2.11; DRM 3.0.2.7, 3.0.3.13 / tree 3.0.3.12; line numbers refer to DRM 3.0.3.12 `usb_hal/` unless noted) against the MS2131 2023-12-16 image (`ours`), `MS2131 LIB V2.0.27` (`lib`), and live MS2131 register/RAM dumps (2026-09-05 and 2026-09-29).

All four driver releases share `usb_device_hid.h`. Release 3.0.2.7 lacks flash, SFR, and GPIO helpers; 3.0.2.11 and 3.0.3.12 add `read_flash`, SFR accessors, `usb_hal_init_gpio`, `usb_hal_resume_gpio`, and custom timing reads. The driver targets MS9132/9133/9135 (USB-to-HDMI, chip ID at `0xFF00`) and MS9120/912A/912C (chip ID at `0xF000`). Only the MS9132 branch is comparable to the MS2131: `0xF000..0xF002` reads `FF FF FF` on MS2131, so the MS912x `0xF0xx` map does not apply.

## Summary

- **HID channel**: identical 8-byte command block and opcode layout; every opcode the driver uses except display opcode `0xA6` has a matching MS2131 handler.
- **SPI flash bring-up**: the host driver sequence matches MS2131 `0xEEC9` + `0xE630` bit for bit (`P3.2` out, `P2.2` high, `0xC7` bits 7, 6, 4, `0xC8 = 0xC0`, `0xCA` bits 7:6 clear, `0xF01F` bit 4 set and bit 7 clear), plus the undo sequence.
- **`0xFB07` bit 1**: HDMI TX video mute (`1` = muted), matching the MS2131 loop-out transmitter.
- **Timing record**: `misctiming_t` is the MS2131's 21-byte timing record prefixed by a VIC byte (same fields, order, and units) and names the `flags` bits.
- **VESA VICs `64..129`**: MacroSilicon's internal VESA mode IDs explain `lib`'s loop-out AVI remap (`64 -> 1`, `79 -> 4`, `129 -> 16`; [colour-path-diff.md](colour-path-diff.md)).
- **Flash `0xFC40` / `0xFC50`**: MS2131 stores its 8-digit serial at `0xFC40`; MS913x stores custom timings at `0xFC50` (never read by MS2131).

Adoptable (`SAME`): `0xFB07` bit 1, `0xF01F` bit 4, `0xFF00`, `P2.2`, `P3.2`, and the roles of SFR `0xC8` and `0xCA` (contradicting the old `SPI_CFG`/`SPI_DAT` guesses). `CONFLICT` (do not adopt): DATA `0x30..0x32`, `0xF037`, `0xF030`, `0xF031`, `0xF507`.

## 1. HID Command Channel

Transport (`usb_device.c:238`): `SET_REPORT` then `GET_REPORT`, Feature report ID `0` (`wValue 0x0300`), `wIndex 0`, 8 bytes, no leading report ID byte.

On MS2131, `hid_class_req` (`0xEBE5`) routes `SET_REPORT` to `hid_feature_out` only when `wIndex` matches the HID interface (`0x119C`) and bit `0x22.5` is set; all other requests go to `0xEF93`, which reads `wLength` bytes into `cmd` and calls `vendor_cmd_exec`. `GET_REPORT` (`0xE314`) makes the same check and falls back to `0xF056`, returning `cmd[0..7]`.

"Layout" evidence means the host driver constructs and parses the packet; "number" means the opcode is only defined in `usb_device_hid.h` and matched against MS2131 behaviour.

| Opcode | Vendor Name | Driver Use | MS2131 (`vendor_cmd_channel.c`) | Evidence |
|---|---|---|---|---|
| `0xB5` | `READ_DATA` | `B5 aH aL`, reply `data[4]` at `[3..6]` (`:289`) | `aH=0`: IDATA; else XDATA, 4 bytes into `cmd[3..6]` (`0xF800..0xF83F` & `0xF300..0xF4FF` read twice; `0xExxx` word base) | layout + behaviour |
| `0xB6` | `WRITE_ONE_BYTE` | `B6 aH aL d` (`:812`) | `aH=0`: IDATA; `DD FF 5A` resets (`0x7F02`); `0xF202 -> 0xD002`; else XDATA | layout + behaviour |
| `0x12..0x15` | `WRITE_TWO..FIVE_BYTES` | none | `(op & 0xF0) == 0x10`: writes `op & 0x0F` bytes from `cmd[3]` to `aH:aL` (MS2131 also accepts `0x16..0x1F`, reading past `cmd[7]`) | number |
| `0xB7`, `0xB8` | `READ/WRITE_USB3_REG` | none | 32-bit R/W: `cmd[1]` selects SFR window A (`0xD1..0xD6`) or B (`0xD9..0xDE`), addr `cmd[2..3]`, val `cmd[4..7]` LE | number |
| `0xB9`, `0xBA` | `READ/WRITE_HDMI_PHY_REG` | none | `cmd[1]=0`: `phy_read`/`phy_reg_write` (`0xE2C8..0xE2D4`); else `0xFDE0` serial master; val `cmd[3..4]` LE | number (one arm) |
| `0xC5`, `0xC6` | `READ/WRITE_SFR_DATA` | `C5 s` reply `[2]`; `C6 s v` (`:385`, `:415`) on `0xA0`, `0xB0`, `0xB1`, `0xC7`, `0xC8`, `0xCA` | `host_sfr_read`/`write`, 23-SFR whitelist (all six included) | layout + behaviour |
| `0xD5`, `0xD6` | `READ/WRITE_SDRAM_DATA` | none | Paged word window (`0xF057`/`0xF058`, SFR `0x8E[2:0]`): word index `cmd[1..3]`; `D5` 2 words -> `cmd[0..7]`, `D6` 1 word `cmd[4..7]` | number |
| `0xE5`, `0xE6` | `READ/WRITE_EEPROM_DATA` | none (I2C EEPROM) | No case (`cmd_unknown`, buffer unchanged) | ABSENT |
| `0xF5` | `READ_FLASH_EIGHT_BYTES` | `F5 a23 a15 a7`, 8-byte reply in `[0..7]` (`:348`) | `submit(addr, 8, cmd)`, overwrites all 8 bytes | layout + behaviour |
| `0xF6` | `WRITE_FLASH_ONE_BYTE` | none | `flash_write(addr, 1, &cmd[4])` | number |
| `0x34` | `WRITE_FLASH_FOUR_BYTES` | none | `flash_write(addr, 4, &cmd[4])` | number |
| `0xF7`, `0xF8` | `READ/WRITE_FLASH_BURST` | none | `flash_read_stream`, `flash_write_stream` | number |
| `0xFB` | `ERASE_FLASH_ONE_SECTION` | none | Sector erase, then block erase if non-zero | number |
| `0xFE` | `ERASE_FLASH_ALL` | none | `flash_erase_chip_checked` | number |
| `0xA6 00..07` | Video trigger/info/mode/transfer/enable/power | display pipeline | No case (`cmd_unknown`) | ABSENT |

MS2131 opcodes absent from `usb_device_hid.h`: `0xE7`, `0xF4`, `0xFC`, `0xFD`, `0xFF`.

Implications (see [corrections.md](corrections.md)):

- The earlier claim "no HID command `0xFE`" applies only to `USBVideoDownloadTool`; `0xFE` is `ERASE_FLASH_ALL` and MS2131 implements it. On MS2131, `0xFF` sets `mode_flag`, `0xFD` reports it, and `0xFC` arms and resets the part (HYPOTHESIS: `USBVideoDownloadTool`'s `FF FF` erase and `FD FD` poll after `FC 01` are served post-reset).
- `0xF6` is the 1-byte flash write.
- Opcode names support (but do not alone prove) `0xE2C8..0xE2D4` = HDMI PHY port, windows A/B = USB3 controller, and `0xF057`/`0xF058` = SDRAM window.

## 2. Registers

Classification: `SAME` (same address and behaviour), `PLAUSIBLE` (weaker match), `CONFLICT` (different use on MS2131), `ABSENT` (unused on MS2131).

### 2.1 SPI Flash Bring-Up

`msdisp_usb_drv.c:118` calls `usb_hal_init_gpio`, `usb_hal_read_custom_timing`, `usb_hal_resume_gpio` (`usb_hal_interface.c:1158`), compared with MS2131 `usb_desc_stage` (`0x3F59..0x3FEB`):

```text
Host driver (MS9132)                  MS2131 firmware (0x3F59..0x3FEB)
P3 &= ~0x04                           save 0xF01F to 0x1AA7
P2 |=  0x04                           0xE630(0): 0xF01F |= 0x10, &= ~0x80
0xC7 = 0xD1                           0xEEC9: CLR P3.2, SETB P2.2,
0xC8 = 0xC0                                   0xC7 |= 0xD0, 0xCA &= 0x3F, 0xC8 = 0xC0
0xCA = 0x00                           read 8 bytes at flash 0xFC40
0xF01F |= 0x10, &= ~0x80              restore 0xF01F
read flash 0xFC50 via 0xF5
0xF01F &= ~0x10, &= ~0x80             (matches 0xE630(>= 2))
P3 |= 0x3C ; 0xB1 |= 0x3C
```

Minor differences: host writes `0xC7` and `0xCA` whole (`0xD1`, `0x00`, including `0xC7` bit 0, whereas live MS2131 reads `0xC7 = 0xD0`) and muxes `0xF01F` last rather than first. The Windows flasher uses the same init; the GPL driver adds the undo sequence.

Settled hardware roles:

- **`P2` / `P3` / `0xB1`**: `P2` is pin data, `P3` is direction (`0` = output, `1` = input), and `0xB1` is a per-pin setting written alongside input mode (likely pull-up, unproven; also paired in `gpio_init` `0xED76` on `P3.1`/`0xB1.1`). `P2.2`/`P3.2` is SPI CS (`GPIO2/SPICS`); the undo sets `P3[5:2]` and `0xB1[5:2]` (SPI pad group `GPIO2..5`).
  - **Contradicts `i2c_bitbang.c` names**: `i2c_bitbang.c` labels `P2.3`/`P2.4` as `sda_oe`/`scl_oe` and `P3.3`/`P3.4` as `sda`/`scl`. Its logic is correct under `P2 = data`, `P3 = dir`; only the sbit names are inverted.
- **SPI master SFRs (`0xC7..0xCA`)**: `0xC8` is command/status (firmware polls bit 7 / `0xCF` for done, acks with `SETB`, writes `0xC0` after every word, matching host `0xC0`); `0xC9` is data (`MOV 0xC9,#0xFF; MOV R7,0xC9` at `0xEF38`); `0xCA[7:6]` is mode (set for burst, cleared after, matching host `0x00`).
  - **Contradicts earlier names table**: `0xC8` is not `SPI_CFG` and `0xCA` is not `SPI_DAT`.
- **`0xF01F` bits 4 and 7**: switched together in both directions. Bit 4 enables SPI on `GPIO2..5`; bit 7 selects an unidentified alternate function on those pads (`0xCA27` clears bit 7 before bit-banged codec init).

### 2.2 `0xF01F` at Rest

All 26 MS2131 dumps from 2026-09-29 (identified by `0xFDE0 = 0x55`) read `0xF01F = 0x00`, because firmware restores `0xF01F` after reading flash. Host flashers (`USBVideoDownloadTool`, `ms-tools` `ms2130enableSPI`) set bit 4 without clearing it (only this Linux driver clears it). HYPOTHESIS: the `0x10` seen on 2026-09-05 was residue from a host flash read, not an MS2131 vs MS2130 hardware difference. Read-only test: read `0xF01F`, read flash with `ms-tools`, re-read `0xF01F`.

### 2.3 `0xFB07` HDMI TX Video Mute

`MS9132_XDATA_HDMITX_MUTE = 0xFB07`, `_VIDEO_MUTE_BIT = 1`: `ms9132_set_screen_enable` clears bit 1 to show video and sets it to blank (`usb_device.c:716`). MS2131 accesses it as `TXREG(0x07)` (`hdmi_bank` always `0`, `hdmi_tx_ddc.c:136`): `ours` clears bits 1 and 2 after `hdmi_mode_apply` (`0x1CF3`, `0x1CF8`); `lib` sets both on loop-out unplug and clears both on replug ([colour-path-diff.md](colour-path-diff.md)). Live MS2131 reads `0x06` idle/no-signal (`0xFB00..0xFB06 = 00`) and `0x00` locked. `SAME` for bit 1; bit 2 always tracks bit 1 and is unnamed. Confirms `0xFB00..0xFB0E` as the HDMI TX bank.

### 2.4 Remaining Driver Registers

| Address | Driver Definition | MS2131 Behaviour | Class |
|---|---|---|---|
| `DATA 0x30..0x32` | "XDATA" SDRAM type, video port, HPD (`usb_device_hid.h:57`; read with `aH=0`, i.e. IDATA) | `cur_format`, `cur_frame`, `fps` (`usb_uvc_stream.c:143`); live `01 0B 3C` idle, `02 02 1E` at 720p30 | CONFLICT |
| `0xFF00..0xFF02` | `CHIP_ID`: MS9132 `[1..2] = 13 0A`; MS912x `[0] = A7` (912A) / `B7` (912C) | Unused by firmware; live `A7 13 0A` | SAME (named) |
| `0xF000..0xF002` | MS9120 `CHIP_ID` (`x 16 0A`) | Reads `FF FF FF` | ABSENT |
| `0xC000` | EDID (`0x80`/block) | Unreferenced. `0xC000..0xC0FF` reads `00` (rest of page `FF`) even after DDC reads sink EDID (`0xFD80=50`, `0xFD81=F8`) | ABSENT |
| `0xD003` | `FRAME_SWITCH` (non-zero = frame 1) | Unreferenced; `0xD000..0xD00F` reads `01 40 00 00 20 03 58 02 00 00 00 00 20 03 58 02` (800x600 twice) in every dump | ABSENT |
| `0xF037` bit 0 | MS9132 non-HDMI screen enable | High byte of 16-bit `IN_HWIN_START` | CONFLICT |
| `0xF507` bit 1 | MS912x HDMI mute (same polarity as `0xFB07`) | Bit 1 unused; `hdmi_rx_setup` `0xAF79` writes bit 2 | CONFLICT (reg), ABSENT (bit) |
| `0xF004` bits 7, 1 | MS912x VGA/CVBS screen enable | Bits 0 and 5 only | ABSENT |
| `0xF030` bit 0 | MS912x YPbPr enable | Inside `0x23` input format field (`scaler_input_stage.c:154`) | CONFLICT |
| `0xF005` bit 4 | MS912x digital port enable | Set at `0x3185` and `0x7F81` | PLAUSIBLE |
| `0xF016` bit 2 | Cleared in MS912x GPIO init | Bits 6 and 7 only | ABSENT |
| `0xF160.5`, `0xF031=0x34` | CVBS + S-Video init (`usb_device.c:1032`) | `0xF160` unused; `0xF031` bits 7, 0 are input format flags | ABSENT, CONFLICT |
| `SFR 0xB0 \|= 0xDC`, `0xA0 &= ~0x18`, `0xA0 \|= ~0x04` | MS912x GPIO init (last is a bug for `&= ~0x04`) | n/a | -- |

## 3. Timing Record (`misctiming_t`)

`misctiming_t` (`usb_hal_interface.h:34`) matches the MS2131 21-byte timing record (`video_mode_table.c`, `hdmi_rx_phy.c`) without its leading `vic` byte:

```text
vendor:  vic  polarity  htotal  vtotal  hactive  vactive  pixclk  vfreq  hoffset  voffset  hsync  vsync
MS2131:  --   flags     htotal  vtotal  hactive  vactive  pclk    rate   hstart   vstart   hsync  vsync
offset:  --   0x00      0x01 ...                                                                  0x13
```

Units match: `pixclk` in 10 kHz (`14850` for 1080p60), `vfreq` in 0.01 Hz, `hoffset` = `hstart` = sync + back porch. In flash the MS913x copy is little-endian; in C51 RAM/code MS2131 records are big-endian.

`edid_detailed_timing_convert` (`usb_device.c:476`) defines the `flags` (`polarity`) bits:

- Bit 0: `1` = progressive (inverted into DTD byte 17 bit 7).
- Bit 1: H sync positive (DTD digital separate sync bit 1).
- Bit 2: V sync positive (DTD digital separate sync bit 2).

MS2131 builds bit 0 from `~0xE180` bit 3 and bits 2:1 from `0xE0BC[9:8]` (`hdmi_flags_byte`), and `out_timing_apply` writes `(~flags << 4)` into `OTG_CTRL[6:5]` and `~bit0` into `OTG_CTRL[0]`.

Live `0xE0BC[9:8]` measurements: `11` at 1080p60/50/59.94, 720p60, 800x600@60 (all `+H +V`); `00` at 480p60 and 576p50 (`-H -V`); `01` at 1024x600. Polarity `1 = positive` matches; distinguishing H vs V bit assignment rests on the vendor DTD mapping (`PLAUSIBLE`).

## 4. VESA VICs `64..129` and Loop-Out AVI

`usb_device.c:45-60` defines 16 MacroSilicon VESA mode IDs above the CTA range, including `VIC_VESA_640X480_60 = 64`, `VIC_VESA_1280X720_60 = 79`, and `VIC_VESA_1920X1080_60 = 129`, passed in `A6 02` as output mode indices. `lib`'s loop-out AVI sender (`0x67D8`) remaps `0x40 -> 1`, `0x4F -> 4`, `0x81 -> 16` -- the three VESA modes with CTA VIC equivalents -- explaining why the unreachable `129` check appears in `lib` (`0xE3A4` VIC reader masks to 7 bits; shared transmitter code; see [colour-path-diff.md](colour-path-diff.md)).

## 5. Flash `0xFC40` and `0xFC50`

`usb_hal_read_custom_timing` (`usb_hal_interface.c:1223`) reads MS913x flash `0x00FC50` via `0xF5` (`MS912X_CUSTOM_TIMING_ADDR = 0x1C00`): 6-byte magic `modify`, count `'1'` or `'2'` at `+6`, timing records at `+0x10` and `+0x30`. MS2131 reads 8 bytes at flash `0xFC40` (provisioning 8 decimal digits from RAM if `0xFF`) for its USB serial (`hdmi_input.c:674`; [container-spec.md](container-spec.md)). All surveyed 64 KiB MS213x flash dumps have digits at `0xFC40` and `0xFF` at `0xFC50`, and no MS213x image references `0xFC50` or `modify`.

## 6. Other Driver Details

- `edid2blocks_temp` (`usb_device.c:171`, `#if 0`) is the MS2130 capture EDID (`HJW` `0x2130`, serial `20221213`, `"HDMI TO USB"`), byte-identical to `ms2130_code.bin` at `0x40C` except byte `0x24` (`0x03` vs `0x08`, block 0 checksum stale). The active host EDIDs use `MAC` (`0x3423`).
- Display-only constants with no MS2131 counterpart: video port/SDRAM types, six transfer modes, colour codes (`RGB565=0`, `RGB888=1`, `YUV422=2`, `YUV444=3`, packed in nibbles), bulk frame framing (`FF 00`, 12-bit col/row/w/h, trailer `FF C0`, `usb_hal_thread.c:223`), and USB IDs (VID `0x345F`, PIDs `0x9132`/`0x9133`/`0x9135`, class `0xFF`, bulk OUT EP4).

## 7. Open Hardware Tests

1. `0xF01F` flasher residue test (Section 2.2).
2. Capture a mode with opposite sync polarities (e.g. CVT 1280x768@60, `-H +V`) to distinguish `0xE0BC` bit 8 vs bit 9.
3. Issue `0xD5` at several word indices during a live still frame to verify `0xF057`/`0xF058` + SFR `0x8E` as the SDRAM window.
