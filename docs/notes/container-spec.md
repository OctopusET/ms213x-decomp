# MS2109 / MS213x On-Flash Container Specification

Byte-level specification of the firmware container used by MacroSilicon / Ultrasemi MS2109, MS2130, MS2131, MS2130S, and MS2131S across all surveyed variants: MS2109 I2C EEPROM (`V1`), MS2130/MS2131 flat SPI flash (`V2`), MS213xS 98356-byte banked SPI flash (`V3a`), and 116736/137216-byte vendor distributables (`V3b`).

Evidence tags used below:

- `MEASURED`: live MS2130/MS2131 hardware dump cross-checked against host-visible USB behaviour.
- `CORPUS`: byte-level derivation across the firmware image corpus.
- `PRODUCER`: decompiled `USBVideoDownloadTool` / `MS_USB3.0UpgradeTool` packaging and flashing logic.
- `CONSUMER`: 8051 firmware code path reading the field.
- `PRIOR ART`: third-party open tools (`ms-tools`, `ms213x_flash`, `ms21xx-firmware`, `ms213x_community`, `hagibis_ms2130_patch`).
- `HYPOTHESIS`: unestablished; stated with its settling test.

A claim is `PROVEN` only when at least two independent evidence classes agree.

## 1. Corpus

19 MS2109/MS213x images (17 primary corpus files plus 2 public full-chip MS2130 dumps from `hagibis_ms2130_patch`), plus 2 MS9132 ISP loader controls:

| File | Bytes | MD5 (12) | Variant |
|---|---|---|---|
| `MS2109-CLEAN-FIRMWARE.bin` | 1776 | `b890ad6335cb` | V1 EEPROM |
| `MS2130-CLEAN-FIRMWARE.bin` | 64468 | `ca96518094c4` | V2 flat |
| `ms2130_sample_20230221 0082 F2B5H.bin` | 64468 | `cde191b562fb` | V2 flat |
| `MS2130 4K.bin` | 53806 | `0515b4fe747f` | V2 flat (corrupt code sum; header sum `0x2627` valid) |
| `MS2130 4K2.bin` | 53806 | `d1ab46b86bc0` | V2 flat |
| `MS2130_undated_backup_19e3_a48a.bin` | 53889 | `0b15c5085e0a` | V2 flat (live MS2130 truncated backup) |
| `OCap_20250218.bin` | 53647 | `6b96501593ee` | V2 flat |
| `ms2130_lib_V2.0.26_ZNXC001_C1-1 USB3_20250226_1412,bin.bin` | 53219 | `198cdedc7462` | V2 flat |
| `MS2131_LIB_V2_0_27_Demo_GPIO0_PlugDetect_20251205_replaced_E158EDID.bin` | 64010 | `b71e7481628f` | V2 flat |
| `raw_2131_hidraw10.bin` | 65536 | `22c4e3cd54df` | V2 flat (live MS2131 full-chip dump) |
| `hagibis_ms2130_original.bin` | 65536 | -- | V2 flat (public full-chip MS2130 dump, `code_len 0xCF5B`, trailer `1B54 A5C7`) |
| `hagibis_ms2130_patched_nosharp.bin` | 65536 | -- | V2 flat (patched full-chip MS2130 dump) |
| `MS2130S_2025-04-17_backup_0e47_c046.bin` | 98356 | `bea58916e189` | V3a banked |
| `MS2130S_2025-10-29_backup_24dc_8256.bin` | 98356 | `a19b9d3e0c58` | V3a banked |
| `MS2131S_XSKJ001_20260205_1019.bin` | 98356 | `eb9db2da8d17` | V3a banked |
| `MS2130S_V1.2.4.1_ZNXC008_..._Logo_20260522_1115.bin` | 116736 | `7e0d4e849572` | V3b, 1 OSD slot |
| `MS2131S_ZNXC006_..._Logo_20260521_1410.bin` | 116736 | `c37842e38351` | V3b, 1 OSD slot |
| `29F FirmwareUpdate_MS2130S_..._ZNXC005_..._Logo_20251219_1030.bin` | 137216 | `8d589aa2d71c` | V3b, 2 OSD slots |
| `Guermok_MS2131S_ZNXC004_..._Logo_20251219_1028.bin` | 137216 | `8d589aa2d71c` | V3b, 2 OSD slots |

Notes:

- `ZNXC005` and `ZNXC004` (137216 B) are byte-identical. `MS2130 4K.bin` is a damaged copy of `MS2130 4K2.bin`. Excluding `MS2130 4K.bin`, 18 of 19 files verify both checksums.
- Controls: two MS9132 ISP loader images embedded as PE resources in `MS_USB3.0UpgradeTool` V1.3.2 / V1.4.3 (`BIN/144`, 26038 B; `BIN/145`, 25363 B; magic `3C C3`). Only `BIN/145` (resource ID `0x91`) is loaded via `FindResourceW`; `BIN/144` is unreferenced.

## 2. Universal Skeleton

```text
+0x0000           0x30       header
+0x0030           code_len   8051 code image (logical CODE 0x0000 for 3C C3; ROM 0xCC00 for MS2109)
+0x0030+code_len  2          header checksum, big-endian
+0x0032+code_len  2          code checksum, big-endian
(optional)                   0xFF padding and appended sections, outside all checksums
```

The container has no section table or directory. EDID, user data tables, OSD bitmaps, and per-unit serials sit either inside the code image at build-dependent offsets or at hardcoded raw flash offsets.

Load base (`PROVEN`): `at51 base` scores `-0x30` at `424.5` vs `65.5` runner-up, and file offset `0x30` starts with an `LJMP` (`0x02`) reset vector in every `3C C3` image. `MS2109-CLEAN` starts `90 DE 0B` and loads as a mask ROM patch at ROM `0xCC00`.

## 3. Magic Word (`0x00..0x01`)

The leading two bytes select the storage class. Byte order is chip-family-dependent (`PRODUCER`, virtual set-magic methods in `USBVideoDownloadTool`, where 16-bit little-endian constants appear byte-swapped on disk):

| Chip Class | Method | Storage 1 (24C01..16) | Storage 2 (24C32/64) | Storage 4 (SPI Flash) |
|---|---|---|---|---|
| MS2130, MS2130S, MS9132 | `FUN_0040FBF0` | `5A A5` | `69 96` | `3C C3` |
| MS9120 | `FUN_00413890` | `A5 5A` | `96 69` | `C3 3C` |
| MS2109 | `FUN_0040DB20` | `A5 5A` | `96 69` | -- |
| MS2109S | `FUN_0040F360` | `5A A5` | `69 96` | -- |
| MS2106S | `FUN_0040A3B0` | `5A A5` | -- | -- |
| MS2106XX | `FUN_0040C6C0` | `08 16` | `32 64` | -- |

`CORPUS` and `CONSUMER` match: `MS2109-CLEAN` starts `A5 5A` (accepted by `ms-tools` `hal_patch_install.go:266-270` for `deviceType 2109`, along with `96 69`), and all 18 MS213x flash images start `3C C3`. (See [corrections.md](corrections.md) for the earlier swapped-table erratum.)

**Prior-art defect**: `ms-tools/mshal/ms213x/csum.go:22` checks only big-endian `0x5AA5`/`0x6996`/`0x3CC3`, rejecting valid `A5 5A` MS2109 images while `hal_patch_install.go` in the same repo accepts them.

## 4. Header Field Maps

The `3C C3` and `A5 5A` headers share only offsets `0x00..0x03` and `0x10..0x2F`.

### 4.1 `3C C3` Family (MS2130, MS2131, MS2130S, MS2131S, MS9132)

| Offset | Len | Endian | Field | Observed | Evidence |
|---|---|---|---|---|---|
| `0x00` | 2 | -- | Magic `3C C3` | All 18 | `PRODUCER` + `CORPUS` |
| `0x02` | 2 | BE | Code length | `0xCF5B..0xFBA0` flat; `0x8000` on all 6 S | `PRODUCER` + `CORPUS` (Section 7.3) |
| `0x04` | 2 | BE | `idVendor` | `FF FF` in all 18 | `CONSUMER` + `PRODUCER` (`PROVEN`) |
| `0x06` | 2 | BE | `idProduct` | `FF FF` in all 18 | `CONSUMER` + `PRODUCER` (`PROVEN`) |
| `0x08` | 1 | -- | Flags (bit 7 = ext SPI flash; bit 6 unknown) | `0x80` in 16/18; `0xC0` in Hagibis MS2130 dumps & MS9132 `BIN/144` | `PRODUCER` + `CORPUS` |
| `0x09` | 3 | -- | Reserved | `00 00 00` in all 18 | `CORPUS` |
| `0x0C` | 4 | -- | Build stamp (3 encodings, outside checksum) | Section 5 | `PRODUCER` + `MEASURED` |
| `0x10` | 16 | -- | Product string slot (self-counting length + ASCII) | Populated in 5 primary files | `MEASURED` + `CONSUMER` (Section 6) |
| `0x20` | 16 | -- | Audio string slot (self-counting length + ASCII) | Populated in 5 primary files | `MEASURED` + `CONSUMER` (Section 6) |

Raw header bytes `0x00..0x0F`:

```text
MS2109-CLEAN                a5 5a 06 bc 05 10 ff ff  ff ff ff ff 20 07 29 01
MS2130-CLEAN                3c c3 fb a0 ff ff ff ff  80 00 00 00 ff ff ff ff
ms2130_sample               3c c3 fb a0 ff ff ff ff  80 00 00 00 ff ff ff ff
MS2130 4K / 4K2             3c c3 d1 fa ff ff ff ff  80 00 00 00 20 23 04 22
MS2130_undated (device)     3c c3 d2 4d ff ff ff ff  80 00 00 00 20 23 06 07
hagibis_ms2130_original     3c c3 cf 5b ff ff ff ff  c0 00 00 00 18 05 1e 0a
OCap_20250218               3c c3 d1 5b ff ff ff ff  80 00 00 00 19 02 0f 0b
C1-1 ZNXC001                3c c3 cf af ff ff ff ff  80 00 00 00 19 02 1a 0e
MS2131_LIB                  3c c3 f9 d6 ff ff ff ff  80 00 00 00 19 0c 05 0d
raw_2131 (device)           3c c3 f7 37 ff ff ff ff  80 00 00 00 17 0c 12 15
MS2130S_2025-04-17          3c c3 80 00 ff ff ff ff  80 00 00 00 19 04 11 0a
MS2130S_2025-10-29          3c c3 80 00 ff ff ff ff  80 00 00 00 14 19 0a 1d
MS2131S_XSKJ001             3c c3 80 00 ff ff ff ff  80 00 00 00 1a 02 06 0a
MS2130S ZNXC008 (Logo)      3c c3 80 00 ff ff ff ff  80 00 00 00 14 1a 05 16
MS2131S ZNXC006 (Logo)      3c c3 80 00 ff ff ff ff  80 00 00 00 14 1a 05 15
ZNXC005 == ZNXC004 (Logo)   3c c3 80 00 ff ff ff ff  80 00 00 00 14 19 0c 12
```

### 4.2 `A5 5A` Family (MS2109 EEPROM / Mask ROM Patch)

| Offset | Len | Endian | Field | Observed | Evidence |
|---|---|---|---|---|---|
| `0x00` | 2 | -- | Magic `A5 5A` | `a5 5a` | `PRODUCER` + `CORPUS` |
| `0x02` | 2 | BE | Code length | `06 bc` | `CORPUS` (`0x30 + 0x6BC + 4 = 1776`) |
| `0x04` | 1 | -- | ROM hook enable bitfield | `0x05` (`bit0 \| bit2`) | `PRIOR ART` (`hal_patch_install.go:293-300`) |
| `0x05` | 1 | -- | Unknown (cleared by `EEPROMIgnoreUser`) | `0x10` | `PRIOR ART` (`hal_patch_install.go:241-244`) |
| `0x06` | 2 | BE | `idVendor` | `FF FF` | `PRIOR ART` + `PRODUCER` |
| `0x08` | 2 | BE | `idProduct` | `FF FF` | `PRIOR ART` + `PRODUCER` |
| `0x0A` | 2 | -- | Unknown | `FF FF` | `CORPUS` |
| `0x0C` | 4 | -- | Version (included in header checksum) | `20 07 29 01` | `CORPUS` (Section 5.4) |
| `0x10` | 16 | -- | Product string slot | `FF` | `PRIOR ART` |
| `0x20` | 16 | -- | Audio string slot | `FF` | `PRIOR ART` |

EEPROM hook enable bytes (`patchHookGet`, `ms-tools/mshal/hal_patch_install.go`):

- `MS2109`: byte `0x04` bit 0 -> ROM `0xCC00`, bit 2 -> in-IRQ hook ROM `0xCC20` (`MS2109-CLEAN` has `0x05`, both enabled).
- `MS2106`: byte `0x05 == 0x5A` -> ROM `0xC420`; byte `0x09 == 0x96` -> in-IRQ hook ROM `0xC4A0`.
- `MS2107`: byte `0x08` bit 0 -> ROM `0xC800`, bit 1 -> ROM `0xC810`.

`EEPROMIgnoreUser` blanks the `0x30`-byte mirror to `0xFF` and zeroes bytes `{4, 5, 8}` (leaving MS2106 byte `0x09` untouched). Bytes `0x04`, `0x05`, `0x08`, and `0x09` collide with VID/PID slots across device types, so EEPROM parsers must branch on device type.

`MS2109-CLEAN` contains zero `90 CB xx` reads of its XDATA mirror (`0xCBD0..0xCBFF`, `hal_region.go:163-164`); the mask ROM consumes the header, so MS2109 VID/PID/string offsets are not independently verifiable from the patch payload.

### 4.3 `3C C3` Field Notes

- **Code length (`0x02..0x03`, BE16)**: `USBVideoDownloadTool` (`FUN_0041060A`) enforces `<= 0xFC00` on flash and `<= 0x0C00` on EEPROM. Flat images obey `0x30 + code_len + 4 == filesize` unless full-chip padded; S-series handling is in Section 7.3.
- **VID/PID (`0x04..0x07`, BE16, `PROVEN`)**: firmware reads the XDATA header mirror (`0x1FD4..0x1FD7`) and patches its USB device descriptor when not `0xFFFF` (verified in `raw_2131` code `0x3D81` / file `0x3DB1`, and identically at file offsets `0x03F66` `MS2130-CLEAN`, `0x03CF0` `ms2130_sample`, `0x03D8F` `MS2131_LIB`, `0x1226A`/`0x12247` MS2130S backups, `0x12BE8` `ZNXC008`, `0x13AAD` `XSKJ001`, `0x1464B` `ZNXC004/005`, `0x132D0` `ZNXC006`):

  ```text
  90 1f d4   MOV DPTR,#0x1FD4      ; mirror of header 0x04 (VID high)
  e0         MOVX A,@DPTR
  b4 ff 07   CJNE A,#0xFF,+7       ; non-FF -> apply override
  90 1f d5   MOV DPTR,#0x1FD5      ; mirror of header 0x05 (VID low)
  e0 f4      MOVX A,@DPTR ; CPL A
  60 1a      JZ +0x1A              ; both 0xFF -> keep compiled-in IDs
             ; else header[0x05] -> devdesc+8 (VID lo), header[0x04] -> devdesc+9 (VID hi)
             ; identical sequence for header[0x06..0x07] -> idProduct
  ```

  `USBVideoDownloadTool` has matching BE16 setters for `[4..5]`, `[6..7]`, and `[8..9]` (MS2109 PID), each recomputing the header checksum. `ms21xx-firmware/generate.py` matches. All 18 flash images carry `FF FF FF FF` and enumerate with compiled-in IDs (`345f:2130`/`2131`/`2132`/`2133`).
- **Flags (`0x08`)**: `CMS2130Patch::LoadFile` (`FUN_00410250`) and `CMS9132Patch::LoadFile` test `image[8] & 0x80` (`1` = external SPI flash `<= 0xFC00`, `0` = EEPROM `<= 0x0C00`); `CMS2130SPatch::LoadFile` ignores it. Bit 6 is set (`0xC0`) in both `hagibis_ms2130` dumps (which boot and capture on MS2130 silicon) and in MS9132 `BIN/144`; its meaning is unknown. Whether boot ROM requires bit 7 is untested (`ms-tools/files/ms2130_dump_rom_fw.bin` has `0x00` but is unreferenced and lacks a reset vector).
- **Reserved (`0x09..0x0B`)**: `00 00 00` in all 18 flash images; byte `0x0B` is inside the header checksum (Section 7.2).

## 5. Build Stamp (`0x0C..0x0F`)

### 5.1 Decoding Rule (`3C C3` Only)

```text
d = hdr[0x0C:0x10]
if   d == FF FF FF FF : unset
elif d[0] == 0x14     : binary century,  20 YY MM DD  (year = 2000 + d[1])
elif d[0] == 0x20     : BCD century,     20 YY MM DD  (year = 2000 + bcd(d[1]))
else                  : binary short,    YY MM DD HH  (year = 2000 + d[0])
```

The leading century byte encodes 20 in the same base as the rest of the stamp (`0x14` binary, `0x20` BCD).

### 5.2 Corpus Validation

| Image | `0x0C..0x0F` | Branch | Decoded | In-Image `__DATE__` | Filename Date |
|---|---|---|---|---|---|
| `MS2130-CLEAN` | `ff ff ff ff` | unset | -- | none | -- |
| `ms2130_sample` | `ff ff ff ff` | unset | -- | none | `20230221` |
| `MS2130 4K` / `4K2` | `20 23 04 22` | BCD CC | `2023-04-22` | none | -- |
| `MS2130_undated` (device) | `20 23 06 07` | BCD CC | `2023-06-07` | `Jun 07 2023` @`0x430` | -- |
| `raw_2131` (device) | `17 0c 12 15` | bin short | `2023-12-18 21h` | `Dec 16 2023` @`0x4E` | -- |
| `hagibis_ms2130` (2 files) | `18 05 1e 0a` | bin short | `2024-05-30 10h` | `May 29 2024` | -- |
| `OCap_20250218` | `19 02 0f 0b` | bin short | `2025-02-15 11h` | `Feb 15 2025` @`0x4E` | `20250218` |
| `C1-1 ZNXC001` | `19 02 1a 0e` | bin short | `2025-02-26 14h` | `Feb 26 2025` @`0x4E` | `20250226_1412` |
| `MS2131_LIB` | `19 0c 05 0d` | bin short | `2025-12-05 13h` | `Dec 05 2025` @`0x4E` | `20251205` |
| `MS2130S_2025-04-17` | `19 04 11 0a` | bin short | `2025-04-17 10h` | `Apr 17 2025` @`0x2EC` | -- |
| `MS2131S_XSKJ001` | `1a 02 06 0a` | bin short | `2026-02-06 10h` | `Feb 06 2026` @`0xC57` | `20260205_1019` |
| `MS2130S_2025-10-29` | `14 19 0a 1d` | bin CC | `2025-10-29` | `Oct 29 2025` @`0x2EC` | -- |
| `ZNXC008` | `14 1a 05 16` | bin CC | `2026-05-22` | `May 22 2026` @`0x300` | `20260522_1115` |
| `ZNXC006` | `14 1a 05 15` | bin CC | `2026-05-21` | `May 21 2026` @`0x37D` | `20260521_1410` |
| `ZNXC005 == ZNXC004` | `14 19 0c 12` | bin CC | `2025-12-18` | `Dec 18 2025` @`0x37D` | `20251219_1030` |
| `MS2109-CLEAN` | `20 07 29 01` | not a date | -- | none | -- |

18 of 18 `3C C3` images obey the rule. All 14 stamped files with an in-image `__DATE__` (12 of 12 in the primary corpus / 11 distinct payloads, plus both `hagibis_ms2130` dumps) agree: only `raw_2131` (2-day compile-to-package gap) and `hagibis_ms2130` (1-day gap) differ at all (`ZNXC005` has 0-day gap; the 1-day difference is against its filename). `C1-1` `19 02 1a 0e` (14h) matches `_1412` in its filename; live `MS2130_undated` `20 23 06 07` matches `Jun 07 2023`, anchoring century BCD.

### 5.3 Producers and Edge Cases

- `USBVideoDownloadTool` (`0x00412703..0x0041272D`) writes only the short binary form (`tm_year % 100`, `tm_mon + 1`, `tm_mday`, `tm_hour`), and only when `image[0x0F] == 0xFF`. Century-prefixed stamps come from OEM build scripts and persist into device dumps (`MS2130_undated`, `MS2130S_2025-10-29`).
- **MS2109 (`A5 5A`)**: `20 07 29 01` is inside the header checksum (Section 7.2) and fails both `3C C3` date rules. Treat as an opaque 4-byte version field (`ms21xx-firmware/generate.py --firmware-version`).
- **Ambiguities**: short binary stamps in year 2020 (`0x14`) or 2032 (`0x20`) collide with the century-prefix tags (partially disambiguated by byte 1 `month 1..12` vs `year` and byte 3 `hour 0..23` vs `day 1..31`). Because the stamp is outside the `3C C3` header checksum, it is unauthenticated.

### 5.4 Locating In-Image `__DATE__`

Observed file offsets: `0x4E` (`MS2131_LIB`, `OCap`, `C1-1`, `raw_2131`), `0x430` (`MS2130_undated`), `0x2EC` (both 2025 MS2130S backups), `0x300` (`ZNXC008`), `0x37D` (`ZNXC004/005`, `ZNXC006`), `0xC57` (`XSKJ001`); absent in `MS2130-CLEAN`, `ms2130_sample`, `MS2130 4K/4K2`, `MS2109-CLEAN`.

Two invariants hold:

1. Whenever both exist (12 of 12 primary images), the EDID header `00 FF FF FF FF FF FF 00` begins **exactly 12 bytes** after `__DATE__` (`0x4E/0x5A`, `0x430/0x43C`, `0x2EC/0x2F8`, `0x300/0x30C`, `0x37D/0x389`, `0xC57/0xC63`).
2. On 5 of 6 MS213xS images (`XSKJ001` excepted), `__DATE__` starts one `0x00` pad byte after the interbank thunk table (`code 0x144 + 5 * nthunks + 1`).

Scan by regex `(Jan|Feb|...|Dec) [ 0-9][0-9] [12][0-9]{3}\0` rather than hardcoding offsets.

## 6. String Slots (`0x10` and `0x20`)

Each 16-byte slot holds `[lengthByte][ASCII...][residue/pad]`, where **`lengthByte` counts itself** (`nchars + 1`; max 15 ASCII characters, `lengthByte = 0x10`).

### 6.1 Firmware Override Mechanism (`CONSUMER` + `MEASURED`, `PROVEN`)

Live MS2131 and MS2130 RAM dumps confirm XDATA `0x1FD0..0x1FFF` is a byte-identical mirror of the `0x30`-byte flash header (including build stamp and string residues; `ms-tools` `hal_region.go:182-183` names it `USERCONFIG`). Across all `3C C3` images:

- Within `0x1FD0..0x1FFF`, firmware references only six addresses, each twice, all reads: `0x1FD4..0x1FD7` (VID/PID) and `0x1FE0`, `0x1FF0` (string slot length bytes). No firmware instruction writes `0x1FD0..0x1FFF`; hardware or mask ROM populates the mirror.
- Directly below the mirror, every `3C C3` image has four writes at `0x1FC0..0x1FC3` (`XDATA[0x1FC0] = 6`, `0x1FC1 = R5`, `0x1FC2 = R7`, `0x1FC3 = R7`), confirming the mirror starts at `0x1FD0`. (`90 1F FF` hits in V3b files lie inside OSD bitmap data.)

Override code (`MS2130S_2025-04-17` `0x122BA` product, `0x1236C` audio):

```text
90 1f e0 e0 f4 70 47      if header[0x10] != 0xFF -> expand header[0x11..0x10+len-1] to UTF-16LE
ef 25 e0 ff               A = R7 * 2                  ; bLength = 2 * lengthByte
90 1d 7a f0 a3 74 03 f0   descriptor[0] = bLength ; descriptor[1] = 0x03
```

Because `bLength = 2 + 2 * nchars = 2 * (nchars + 1)`, the firmware forces `lengthByte = nchars + 1` (independently matching `ms21xx-firmware/generate.py`, which writes `len(str) + 1`). Each slot overrides both USB2 and USB3 descriptors; there is no header slot for manufacturer, serial, or LANGID.

`MEASURED`: live MS2130 (`345f:2130`) and MS2131 (`345f:2131`) have `08 "Hagibis"` at `0x10`/`0x20` and enumerate as `Hagibis` despite `"USB3 Video"` in their C51 init tables. `C1-1 ZNXC001` similarly overrides `"USB3 Video"` with `"C1-1 USB3 Video"` / `"C1-1 USB3 Audio"`.

### 6.2 Populated Slots and Residue

| Image | Slot | Len | String | Trailing Bytes |
|---|---|---|---|---|
| `MS2130_undated` (device) | `0x10` | `0x08` | `Hagibis` | all `0xFF` |
| `MS2130_undated` (device) | `0x20` | `0x08` | `Hagibis` | `69 6f` (`"io"`), then `0xFF` |
| `raw_2131` (device) | `0x10` / `0x20` | `0x08` | `Hagibis` | all `0xFF` |
| `MS2130S_2025-04-17` | `0x10` / `0x20` | `0x10` | `USB3 PLUS Video` / `USB3 PLUS Audio` | full |
| `C1-1 ZNXC001` | `0x10` / `0x20` | `0x10` | `C1-1 USB3 Video` / `C1-1 USB3 Audio` | full |
| `OCap_20250218` | `0x10` | `0x0B` | `OCap Video` | `65 6f 64 65 6f` (`"eodeo"`) |
| `OCap_20250218` | `0x20` | `0x0B` | `OCap Audio` | `69 6f 6f 6f 6f` (`"ioooo"`) |

Trailing bytes are ignored by firmware but **included in the header checksum**. The `MS2130_undated` `0x20` residue `69 6f` reconstructs as an earlier `0A "USB Audio"` (9 chars) overwritten in place by `08 "Hagibis"`, leaving `"io"` at slot bytes 8..9. The `OCap` residues remain unexplained.

## 7. Checksums

### 7.1 Algorithm

Two truncated 16-bit additive byte sums stored big-endian immediately after the code (14 alternative algorithms x 3 regions x 11 images = 462 combinations gave 0 alternative hits):

```text
trailer[0:2] = BE16(header_sum)
trailer[2:4] = BE16(code_sum)
code_sum     = sum(image[0x30 : 0x30 + code_len]) & 0xFFFF
```

### 7.2 Header Sum Ranges

```text
3C C3 : header_sum = (sum(image[0x02:0x0C]) + sum(image[0x10:0x30])) & 0xFFFF   # excludes 0x0C..0x0F
A5 5A : header_sum =  sum(image[0x02:0x30])                          & 0xFFFF   # includes 0x0C..0x0F
```

`CORPUS` proof for `3C C3` (13 of 13 stamped primary images refute full-range inclusion; `PRODUCER` sums ten explicit loads `0x02..0x0B` at `0x005FB93A..0x005FB943` plus SIMD loop `0x10..0x2F` at `0x00412790`):

| Image | `sum[0x02:0x30]` | Date-Excluded | Stored |
|---|---|---|---|
| `MS2130-CLEAN` / `ms2130_sample` | `29F3` | `25F7` | `25F7` |
| `MS2131_LIB` | `2662` | `262B` | `262B` |
| `MS2130_undated` | `1A33` | `19E3` | `19E3` |
| `raw_2131` | `1B62` | `1B18` | `1B18` |
| `OCap_20250218` | `1113` | `10DE` | `10DE` |
| `C1-1 ZNXC001` | `0EA4` | `0E61` | `0E61` |
| `MS2130 4K2` | `2690` | `2627` | `2627` |
| `MS2130S_2025-04-17` | `0E7F` | `0E47` | `0E47` |
| `MS2130S_2025-10-29` | `2530` | `24DC` | `24DC` |
| `MS2131S_XSKJ001` | `2508` | `24DC` | `24DC` |
| `ZNXC008` | `2525` | `24DC` | `24DC` |
| `ZNXC006` | `2524` | `24DC` | `24DC` |
| `ZNXC005` / `ZNXC004` | `2527` | `24DC` | `24DC` |

`A5 5A` proof: `MS2109-CLEAN` stores `0x2702` = `sum[0x02:0x30]` (excluding `0x0C..0x0F` gives `0x26B1`, difference `0x51 = 0x20 + 0x07 + 0x29 + 0x01`). `CMS2109Patch::LoadFile` runs a single contiguous loop from index 2 (`cmp ecx, 0x22` + byte tail).

**Byte `0x0B`**: included on both families. On `MS2109-CLEAN` (where `0x0A` and `0x0B` are `0xFF`), omitting `0x0B` alone gives `0x2603` (`!= 0x2702`; omitting both `0x0B` and the date gives `0x25B2`, diff `0x150 = 0x51 + 0xFF`). On `3C C3`, bytes `0x09..0x0B` are zero in the corpus, but the producer (`0x02..0x0B`), `ms213x_flash.c:432`, and `ms-tools/csum.go:32` (`f[2:12]`) all include `0x0B`. Only `ms21xx-firmware/generate.py:156` (`data[2:11]`) drops `0x0B` (off-by-one bug).

**The `0x24DC` constant**: any blank-slot `3C C3` header with `0x80` at `0x08` and `00 00 00` at `0x09..0x0B` satisfies `header_sum = code_len_hi + code_len_lo + 0x245C`, yielding `0x24DC` for `code_len = 0x8000` (`0x80 + 0x3FC + 0x80 + 0x1FE0`). `MS2130S_2025-04-17` gives `0x0E47` because its populated string slots sum to `0x094B` (`0x24DC - 0x0E47 = 0x1695 = 0x1FE0 - 0x094B`).

### 7.3 Code Length Resolution and S-Series `0x8000`

- `V1` EEPROM (`A5 5A`) and `V2` flat (`3C C3`): `code_len = header_field`, trailer at `0x30 + field`.
- `V3` banked (`3C C3`): header field reads `0x8000`, actual `code_len = 0x18000`, trailer at `0x18030`. Verified 6 of 6 S images (`0x8030` holds 8051 code: `12 A3 6D 7B`, `12 99 85 7B`, `12 99 3A 7B`, `51 18 7B 01`, `12 9E 41 7B`, `12 A2 FB 7B`).

Three numerical readings coincide at `0x8000`: (A) `0x18000 & 0xFFFF` (16-bit truncation of true code length), (B) common area size, (C) banked window size. `PRODUCER` (`CMS2130SPatch::LoadFile`, literal `0x18000` at `0x00412771`) settles intent as **(A)** (`STRONG`): on raw 8051 input it writes `image[2] = filesize >> 8; image[3] = filesize` without ever computing common or bank size. `ms213x_flash.c:456-458` hardcodes `MS2130S_FLASH_SIZE - 0x34 = 0x18000`.

Banked layout (`PROVEN`):

```text
0x00030..0x0802F   common   -> CODE 0x0000..0x7FFF (always mapped)
0x08030..0x1002F   bank 0   -> CODE 0x8000..0xFFFF
0x10030..0x1802F   bank 1   -> CODE 0x8000..0xFFFF
0x18030..0x18033   trailer
```

No second header or bank marker exists at `0x8000`/`0x8030`/`0x10000`/`0x10030`. Logical address mapping: `offset - 0x30` in common (`< 0x8030`), `offset - 0x30 - 0x8000 * (bank + 1)` in bank windows.

### 7.4 Unrelated Filename Checksums

- `ms2130_sample_20230221 0082 F2B5H.bin`: 32-bit byte sum of the entire file (`sum(file) == 0x0082F2B5`), printed by `MS21XX&91XXDownloadTool_1.7.0` (`Check Sum(Hex):` UTF-16 resource at `0x32D324`).
- `_0e47_c046` backup names: formatted by `ms213x_flash.c:547` as `"%s_%s_backup_%04x_%04x.bin"` from `(header_sum, code_sum)`.

### 7.5 Boot ROM Enforcement

`HYPOTHESIS`: boot ROM does not verify the code checksum (and possibly neither checksum); the trailer is a tooling contract. Evidence: `MS_USB3.0UpgradeTool` programs MS9132 ISP loader `BIN/145` (valid header sum `0x259D`, blank `FF FF` code sum vs actual `0xD9E7`; unreferenced `BIN/144` likewise has `0x2583` / `FF FF` vs `0x3266`) into SPI flash and boots it. Settling test (destructive, requires recovery): flash one modified code byte with a stale trailer.

### 7.6 Prior-Art Tool Defects (Ranked)

1. **`ms213x-status/firmware.go --mode=write` corrupts MS213xS images**: lines 32-46 compute `end = 0x30 + field = 0x8030`, overwrite `fw[0x8030:0x8034]` (start of bank 0), self-verify via `ms213x.CheckImage` at the same wrong offset, and write back over the input file.
2. **`ms-tools/mshal/ms213x/csum.go` lines 26-27**: same `0x30 + field` bug (`CheckImage` rejects all S images; `FixImage` clobbers `0x8030..0x8033` and discards `work()`'s error at line 53).
3. **`ms-tools/mshal/ms213x/csum.go:22`**: rejects valid `A5 5A` MS2109 images (Section 3).
4. **`ms21xx-firmware/generate.py:156`**: sums `data[2:11]`, omitting byte `0x0B`.
5. **`ms213x-rename`**: patches EDID in place without updating the code checksum (`main.go:82-122`, `cmd.go:108`).
6. **`ms213x_flash.c:489-492`**: hardcodes `__DATE__` offset (`0x2EC` vs `0x4E`) from connected USB PID, failing offline classification and 5 of 8 S images; never decodes header `0x0C..0x0F`.

## 8. Code Region Variants

- **V1 (MS2109 EEPROM)**: `MS2109-CLEAN` = 1776 B (`0x6F0`), fits 24C16 (2048 B). Max legal V1 (`code_len = 0x0C00`) is `0x0C34` B (needs 24C32). CTA-861 extension sits at `0x202` (`0x182 + 0x80`, tag `0x02`, valid checksum).
- **V2 (MS2130 / MS2131 flat SPI flash)**: `code_len` observed `0xCF5B`, `0xCFAF`, `0xD15B`, `0xD1FA`, `0xD24D`, `0xF737`, `0xF9D6`, `0xFBA0`. Flat 64 KiB CODE space, no `MOV 0xFF,#n` bank selects or bank stubs, `?C_START` sits high. 2021-era MS2130 builds (`code_len = 0xFBA0`) end at `0xFBD0` to enclose the User Data region under the code checksum; later builds stop earlier.
- **V3a (MS213xS banked SPI flash)**: 98356 B (`0x18034`). Common, bank 0, and bank 1 are each 32 KiB, independently `0xFF`-padded.

## 9. Flash Regions Outside the Container

### 9.1 2021-Era MS2130 "User Data" Table (`0xF830..0xFBD0`, `0x3A0` B)

Documented by `ms213x_community` at ROM `0xF800..0xFBA0` (flash `0xF830..0xFBD0`):

| ROM | Flash | Len | Field |
|---|---|---|---|
| `0xF800` | `0xF830` | `0x100` | `edid` |
| `0xF900` | `0xF930` | `0x120` | `hdcpUserKey` |
| `0xFA20` | `0xFA50` | `0x020` | `ultrasemi` |
| `0xFA40` | `0xFA70` | `0x020` | `ultrasemi_version` |
| `0xFA60` | `0xFA90` | `0x020` | `ultrasemi_magic` |
| `0xFA80..0xFB40` | `0xFAB0..0xFB70` | 6 x `0x20` | `Manufacturer`, `Produce`, `U2Produce`, `Audio`, `U2Audio`, `Serialnum`, `U2Serialnum` |
| `0xFB60` | `0xFB90` | `0x020` | `BCSH` |
| `0xFB80` | `0xFBB0` | `0x020` | `AudioRoute` |

Corpus status: populated only in `MS2130-CLEAN` and `ms2130_sample` (`www.ultrasemi.com` at `0xFA51`, `MS2130 V01.00.00`, EDID at `0xF830`); overwritten by code in `MS2131_LIB` (code ends `0xFA06`); absent from truncated V2 backups (`MS2130_undated` ends `0xD27D`, `4K2` `0xD22A`, `OCap` `0xD18B`, `C1-1` `0xCFDF`); completely `0xFF` in full-chip `raw_2131`; absent from all S images. It is a 2021-era MS2130 firmware convention, not a hardware-fixed region.

### 9.2 Per-Unit USB Serial (`0xFC40..0xFC47`, `PROVEN`)

Confirmed on two full-chip dumps of two part numbers:

- `raw_2131_hidraw10.bin` (bench MS2131): beyond trailer `0xF767`, all bytes to `0x10000` are `0xFF` except 8 bytes at `0xFC40..0xFC47` holding the device's 8 decimal serial digits (`0x00..0x09` per byte, no length byte, no terminator), matching its enumerated `iSerial` (`XXXXXXXX`). In live MS2131 XDATA dumps, the firmware stores the expanded UTF-16LE string descriptor (`bLength = 0x12`, type `0x03`) at `0x1BC3` (digits starting at `0x1BC5`) and the same digits reversed at `0x1BD5` (high-speed slot).
- `hagibis_ms2130_original.bin` (public MS2130 full-chip dump): `0xFC40..0xFC47` = `01 02 08 09 03 07 02 01` (`"12893721"`).

Firmware code path (`STRONG`): a leaf helper (`raw_2131` code `0x304A`, filling parameter block `XDATA 0x113D..0x1141` with BE16 count `8` and transient boot-buffer descriptor `01 hh ll` -> `0x1AA8`, which does not retain the raw digits in live XDATA) returns `0x0000FC40` in `R4..R7` (`7E FC 7F 40 7D 00 7C 00 22`):

| Image | File Offset | Code Addr | Transient Buffer Addr |
|---|---|---|---|
| `MS2130_undated` (live MS2130) | `0x000C6` | `0x0096` | `0x105F` |
| `MS2131_LIB` | `0x023C3` | `0x2393` | `0x1983` |
| `OCap_20250218` | `0x03883` | `0x3853` | `0x1ECB` |
| `raw_2131` (live MS2131) | `0x0308F` | `0x305F` | `0x1AA8` |

Absent from `MS2130-CLEAN`, `ms2130_sample`, `MS2130 4K/4K2`, `C1-1`, and all six S images.

**Backup and erase interaction**:

- Truncated backups (`ms213x_flash` writes `code_len + 0x34` bytes) cut off well below `0xFC40`, omitting the per-unit serial. Restoring via `ms213x_flash -w` (`0xFE` erase) risks wiping it.
- `USBVideoDownloadTool`'s erase loop (Section 10.3) erases sector `0x00F000` unconditionally when `n < 0x10` (MS2130) or `n < 0x0F` (MS2130S). However, `hagibis_ms2130_original.bin` simultaneously contains container end `0xCF8F`, 1002 bytes of stale 8051 code at `0xD000..0xD3E9`, and an intact serial at `0xFC40..0xFC47`, so either that unit was last flashed by a tool with a narrower erase scope or the serial is re-provisioned (`HYPOTHESIS`). Notably, the tool's `0xFC00` code-length cap puts the last container byte at `0x30 + 0xFC00 + 4 = 0xFC34`, leaving 12 bytes below `0xFC40` (largest corpus image `code_len = 0xFBA0` ends at `0xFBD4`; `code_len <= 0xFC0C` preserves `0xFC40`).
- Pre-registered test: a full 64 KiB read of the live bench MS2130 (`iSerial ZZZZZZZZ`) should find its 8 decimal digits as plain bytes `0x00..0x09` at `0xFC40..0xFC47`.

## 10. V3b Vendor Distributables (`116736` and `137216` B)

### 10.1 Layout

The first `0x18034` bytes are a complete, checksum-valid V3a image (trailers `24DC 4694` `ZNXC008`, `24DC 23EA` `ZNXC006`, `24DC 5F4D` `ZNXC005 == ZNXC004`). Nothing after `0x18034` is checksummed (`sum16` of slot 0 `0x855E` and slot 1 `0x4646` appear nowhere in the files):

```text
116736 B (0x1C800):
  0x00000..0x18034   0x18034   complete V3a image
  0x18034..0x1A000   0x1FCC    0xFF pad
  0x1A000..0x1C71A   0x271A    OSD slot 0 (10010 B)
  0x1C71A..0x1C800   0x00E6    0xFF page pad (230 B; 39*256 + 26 -> +0xE6 = 40 pages)

137216 B (0x21800):
  0x00000..0x18034   0x18034   complete V3a image
  0x18034..0x1A000   0x1FCC    0xFF pad
  0x1A000..0x1C71A   0x271A    OSD slot 0
  0x1C71A..0x1F000   0x28E6    0xFF pad
  0x1F000..0x2171A   0x271A    OSD slot 1 (10010 B)
  0x2171A..0x21800   0x00E6    0xFF page pad (230 B)
```

Slot 0 is byte-identical across all four V3b files (MD5 `87c7f40fdc7c1e19c38be6fa4d2b1005`); slot 1 (MD5 `0de08bef1c78ae324ad70348d6c97174`) shares slot 0's first `0x17EE` bytes and differs below.

### 10.2 OSD Bitmap Format (`PROVEN`)

Raw `260 x 77` pixels, 4 bpp, 130 bytes/row (`130 * 77 = 10010` B, 20020 nibbles), high nibble = left pixel, no header, no palette, no compression. Dimensions and flash addresses are hardcoded in firmware (`ZNXC008`, `MOV DPTR,#0x1065` at file `0x039E9`):

```text
0x039E9:  90 10 65      MOV DPTR,#0x1065
          e4 f0         XDATA[0x1065] = 0x00
          a3 74 4d f0   XDATA[0x1066] = 0x4D (77 = height)
0x039F3:  12 15 df      LCALL 0x15DF                 ; inline 32-bit literal loader
0x039F6:  00 01 a0 00   0x0001A000                   ; OSD slot 0 flash address
          ...
          7b 04 7a 01   R3=0x04, R2=0x01 -> 260      ; width
```

All inline 32-bit flash address literals across the corpus (excluding audio clock constants `0x01220A` = 74250, `0x015888` = 88200, `0x017700` = 96000, `0x02A300` = 172800, `0x02B110` = 176400, `0x02EE00` = 192000, `0x07E900` = 518400, `0x087000` = 552960):

| Image | `LCALL` File Offset | Literal File Offset | Flash Address |
|---|---|---|---|
| `ZNXC008` (116736 B) | `0x039F3` | `0x039F6` | `0x0001A000` |
| `ZNXC006` (116736 B) | `0x03AC1` | `0x03AC4` | `0x0001A000` |
| `ZNXC005`/`004` (137216 B) | `0x04AA8` | `0x04AAB` | `0x0001A000` |
| `ZNXC005`/`004` (137216 B) | `0x04ACA` | `0x04ACD` | `0x0001F000` |

Rendered artwork: slot 0 = GUERMOK wordmark over `"No Video"`; slot 1 = same wordmark over `"Please disable HDCP"`. Nibble histogram of slot 0: 16027 zeros, 2660 fifteens, 63..152 each for `1..14` (antialiased intensity or alpha ramp; which channel is untested). None of the three V3a device dumps contains either literal.

### 10.3 Vendor Flasher Erase and Write Window

`USBVideoDownloadTool` (`PRODUCER`):

```c
if (file_len < 0x80000) {
    n = (file_len >> 12) + 1;
    for (i = 0; i < n; i++) erase_4k_sector(i * 0x1000);
    if (n < 0x0F /* MS2130S */ || n < 0x10 /* MS2130 */)
        erase_4k_sector(0x00F000);
} else {
    whole_chip_erase_and_poll_250s();
}
program_full_file_in_0xFFF_chunks();
verify(); /* S verify start index truncates to 16 bits, comparing 0x10100 bytes */
```

| File Size | `n` | Sectors Erased | Slot 0 (`0x1A000`) | Slot 1 (`0x1F000`) |
|---|---|---|---|---|
| `0x18034` (V3a) | `0x19` | `0x00000..0x18FFF` | survives | survives |
| `0x1C800` (1 slot) | `0x1D` | `0x00000..0x1CFFF` | rewritten | survives |
| `0x21800` (2 slots) | `0x22` | `0x00000..0x21FFF` | rewritten | rewritten |

The tool checks firmware type and flash capacity (`Wrong firmware type!`, `Firmware size greater than Flash capacity!`) and writes the file as an opaque stream. `ms213x_flash.c:585` rejects V3b files (`size != 0x18034`); truncating a V3b file to `98356` bytes yields a checksum-valid V3a image.

## 11. Per-Image Section Tables

- **`MS2109-CLEAN-FIRMWARE.bin` (1776 B)**: `0x0000..0x0030` header (`A5 5A`, `code_len 0x06BC`, `0x04=0x05`, `0x05=0x10`, version `20 07 29 01`); `0x0030..0x06EC` patch code (ROM `0xCC00`, EDID `0x0182..0x0282` with CTA ext at `0x0202`); `0x06EC..0x06F0` trailer `2702 528D` (date included).
- **`MS2130-CLEAN-FIRMWARE.bin` / `ms2130_sample` (64468 B)**: `0x00000..0x00030` header (`code_len 0xFBA0`, stamp unset); `0x00030..0x0D400` code; `0x0D400..0x0F830` `0xFF`; `0x0F830..0x0FBD0` User Data (under code sum); `0x0FBD0..0x0FBD4` trailer `25F7 726C` / `25F7 C571`.
- **`MS2130_undated_backup_19e3_a48a.bin` (53889 B, truncated live MS2130)**: `0x00000..0x00030` header (`code_len 0xD24D`, BCD `2023-06-07`, `0x10 = 08 "Hagibis"`, `0x20 = 08 "Hagibis"` + `69 6f`); `0x00030..0x0D27D` code (`0x00096` `0xFC40` stub, `0x00430` `"Jun 07 2023\0"`, `0x0043C..0x0053C` 256 B EDID); `0x0D27D..0x0D281` trailer `19E3 A48A`.
- **`raw_2131_hidraw10.bin` (65536 B, full-chip live MS2131)**: `0x00000..0x00030` header (`code_len 0xF737`, `2023-12-18 21h`, `0x10`/`0x20` = `08 "Hagibis"`); `0x00030..0x0F767` code (`0x0004E` `"Dec 16 2023\0"`, `0x0005A..0x0015A` 256 B EDID [CTA-861 rev 3 at `0xDA`, byte-identical to XDATA `0x22F0`], `0x0305F` `0xFC40` stub); `0x0F767..0x0F76B` trailer `1B18 889A`; `0x0F76B..0x0FC40` `0xFF`; `0x0FC40..0x0FC48` 8-byte decimal serial; `0x0FC48..0x10000` `0xFF`.
- **`MS2131_LIB_V2_0_27_..._replaced_E158EDID.bin` (64010 B)**: `0x00000..0x00030` header (`code_len 0xF9D6`, `2025-12-05 13h`); `0x00030..0x0FA06` code (`0x0004E` `"Dec 05 2025\0"`, `0x0005A..0x0015A` 256 B EDID, `0x023C3` `0xFC40` stub); `0x0FA06..0x0FA0A` trailer `262B 3F29`.
- **MS2130S / MS2131S V3a (98356 B)**: `0x00000..0x00030` header (`field 0x8000`, actual `0x18000`); `0x00030..0x08030` common; `0x08030..0x10030` bank 0; `0x10030..0x18030` bank 1; `0x18030..0x18034` trailer (`0E47 C046` `2025-04-17`, `24DC 8256` `2025-10-29`, `24DC 2AC3` `XSKJ001`).
- **MS9132 ISP loaders (controls)**: `BIN/144` (26038 B, `3c c3 65 82 ff ff ff ff c0 00 00 00 ff ff ff ff`, trailer `2583 FFFF`, actual code sum `0x3266`); `BIN/145` (25363 B, `3c c3 62 df ff ff ff ff 80 00 00 00 ff ff ff ff`, trailer `259D FFFF`, actual code sum `0xD9E7`).

## 12. Reference Implementation

Handles trimmed, padded, appended, and stale-checksum containers cleanly (note: `C3 3C` MS9120 date-exclusion is unverified by corpus or producer):

```python
MAGIC_FLASH  = (b'\x3c\xc3', b'\xc3\x3c')
MAGIC_EEPROM = (b'\xa5\x5a', b'\x5a\xa5', b'\x96\x69', b'\x69\x96',
                b'\x08\x16', b'\x32\x64')

def layout(d):
    """Return (code_len, trailer_off, code_sum_verified)."""
    field = (d[2] << 8) | d[3]
    fallback = None
    for code_len in (field, field + 0x10000):
        end = 0x30 + code_len
        if end + 4 > len(d):
            continue
        if sum(d[0x30:end]) & 0xFFFF == (d[end + 2] << 8 | d[end + 3]):
            return code_len, end, True
        if end + 4 == len(d) and fallback is None:
            fallback = (code_len, end, False)
    if fallback is not None:
        return fallback
    raise ValueError("no valid layout")

def header_sum(d):
    if d[0:2] in MAGIC_FLASH:
        return (sum(d[0x02:0x0C]) + sum(d[0x10:0x30])) & 0xFFFF
    return sum(d[0x02:0x30]) & 0xFFFF

def code_sum(d, code_len):
    return sum(d[0x30:0x30 + code_len]) & 0xFFFF

def build_stamp(d):
    """Return (year, month, day, hour|None) or None. 3C C3 only."""
    if d[0:2] not in MAGIC_FLASH:
        return None
    b = d[0x0C:0x10]
    if b == b'\xff\xff\xff\xff':
        return None
    if b[0] == 0x14:
        return (2000 + b[1], b[2], b[3], None)
    if b[0] == 0x20:
        bcd = lambda x: (x >> 4) * 10 + (x & 0x0F)
        return (2000 + bcd(b[1]), bcd(b[2]), bcd(b[3]), None)
    return (2000 + b[0], b[1], b[2], b[3])

def strings(d):
    """Return (product, audio) honoring self-counting length, clamped to slot."""
    out = []
    for off in (0x10, 0x20):
        n = d[off]
        if n == 0xFF:
            out.append(None)
        else:
            n = min(n, 16)
            out.append(d[off + 1:off + n].decode('ascii', 'replace'))
    return tuple(out)
```

Checksum maintenance: editing VID/PID or string slots requires recomputing only `header_sum`; editing the `3C C3` build stamp requires no checksum change; editing EDID or code requires recomputing `code_sum`.

## 13. Open Questions

1. Does boot ROM enforce either checksum? (Requires destructive flash test with proven recovery.)
2. Does live bench MS2130 store its serial at `0xFC40`? (Read-only full 64 KiB dump.)
3. Where do MS213xS parts store a per-unit serial, if any? (Read past `0x18034`; note live S units report build-constant serials `20210629`/`20210623` -- see [corrections.md](corrections.md).)
4. Meaning of MS2109 header byte `0x05 = 0x10` and confirmation of MS2109 VID/PID/string offsets.
5. Meaning of header byte `0x08` bit 6 (`0xC0` in Hagibis MS2130 and MS9132 `BIN/144`).
6. Whether OSD 4-bit nibbles are luma or alpha (display logo over live video).
7. Whether SFR `0xFF` banks 2 and 3 decode in silicon (write `SFR 0xFF = 2` and read code memory).
8. Cause of the `OCap` string-slot residues (`eodeo` / `ioooo`).
9. Actual SPI flash capacity per product (JEDEC ID `0x9F` read; vendor tool carries no flash database).
