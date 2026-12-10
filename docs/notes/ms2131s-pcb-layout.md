# MS2131S USB-A Reference Board PCB Layout

Measured from the MacroSilicon MS2131S USB-A reference board Gerber, PADS PCB,
and OrCAD DSN files (silk `MS2131S_V1.2 2025-06-26`, PCB
`MS2131S_USB_A_V1.0_2025727`, parent `...O_REV1.0_20241016.pcb`, DSN
`V1.0_20250325`).

## Board Dimensions and Stack

- Size: 82.0 x 65.0 mm (~0.5 mm corner chamfers).
- Copper layers: 4 layers (`01_TOP`, `02_GND`, `03_PWR`, `04_Bottom`), all
  positive pours (no G36, no LPC). Stack-up thickness not specified.
- Drills: 538 round holes and 26 slots (516 vias at 0.3048 mm; 1.0 mm hole under
  U8 pad; 2.032 mm GND hole under U1). `NC_drill.rep` counts each slot twice.

## Component Placement

Coordinates in mm from bottom-left corner (top view):

| Ref | Component | Package / Notes | Position (mm) |
|---|---|---|---|
| `U1` | MS2131S | LQFP-100, pin 1 top-right, pins 1-25 right-to-left on top | (45.4, 28.7) |
| `U5` | SPI flash | SOIC-8, pin 1 bottom-right pad | (43.8, 11.4) |
| `U4` | 24 MHz crystal | XTAL-3225 | (31.0, 34.4) |
| `U8` | CJC8988 | QFN-28 | (23.8, 45.0) |
| `U11` | ES7240 | Audio ADC | (42.8, 46.5) |
| `U14` | MS7124 | Auxiliary IC | (8.6, 43.7) |
| `U22`, `U16` | LDOs | Linear regulators | (12.8, 31.7), (12.8, 22.2) |
| `U21` | TD6810 | Buck regulator | (70.9, 32.6) |
| `J1`, `J2` | `HD_IN`, `HD_OUT` | Bottom edge | (58.6, 5.0), (23.6, 5.0) |
| `J10` | USB 3.0 Type-A | Top edge (~1.2 mm overhang) | top edge |
| `J7`, `J8`, `J9`, `J6` | `Speaker_OUT`, `LINE OUT`, `MIC`, `Line_IN1` | Top edge, left to right | top edge |
| `D2`, `D3`, `D4` | LEDs (`D2` labeled `USB`) | Status LEDs | (70.6, 63.5), (47.8, 1.4), (34.2, 1.4) |

29 parts sit on the bottom side (`U1` decoupling, ferrite beads, `R7`). No
buttons populated.

## SPI Flash Access (`U5`)

`U5` is on the top side, unshielded, with no parts underneath. Copper wiring:

- `U1.57` -> `U5.5` (DI)
- `U1.58` -> `U5.6` (CLK)
- `U1.59` -> `U5.2` (DO)
- `U1.60` -> `U5.1` (CS#)
- `U5` pins 3, 7, 8 and `C4` share one VCC island; pin 4 is GND.

SOIC-8 clip clearances: 0.84 mm from left lead tips to `C4` (beside pins 4/5),
3.5 mm on the right to the `J1` mounting slot, 6.35 mm to `U1`.

## Test Points and Exposed Copper

- `TP6` `VDD33`: (21.1, 29.6)
- `TP7` `AVDD25`: (20.3, 21.2)
- `TP8` `VDD11`: (61.2, 36.1)
- No UART, SPI, I2C, or I2S test pads.
- 6 open vias on top, 12 on bottom.
- Bottom soldermask openings under `U1` (x 41.7-47.8, y 27.2-31.8) and at
  (x 8.4-16.8, y 18.8-35.0).

## DSN vs PCB Reconciliation

- 150 of 154 DSN parts pair with 156 PCB parts; layout-only are fiducials
  `M1..M6`, DSN-only are `J14`, `D6`, `R178`, `R179`.
- 21 two-pin passives have pins 1/2 swapped (benign).
- 7 layout net names (`MIC_DET` and six `N1733...` autonames) are absent from
  the DSN, indicating the PCB netlist came from an earlier DSN revision
  (`INFERRED`). The PCB joins `C144`/`C98`/`C99`/`R24` to `MIC` on `J9`.
- Distinct from the retail MS2131S card (`MS2131S_USB_V1.0`, chip `U2`, `C69`
  220 uF, test point `DVDD11`).

## Source CAD Binary Format Notes

- **PADS binary** (Gerbers report PADS VX.2.5 build 12793778): section table at
  `0x3A` with 16-byte entries (`u32 count`, `u32 bytes`), data from `0x4B2`;
  156 parts at `0x24890` (stride `0x70`, side flag at `+0x20`), 112 nets at
  `0x28CD0` (stride `0x1A8`), 464 pin-pair edges at `0x34664` (stride `0x44`).
  Units are `1/38100` mil; Gerber inches = `pcb / 38.1e6 + (2.24939, 26.34664)`.
- **OrCAD DSN**: hierarchy occurrence records are keyed by the 4-byte instance
  ID following `<sym>.Normal\0` in page records (yielding board refdes). Package
  pin lists live in `Cache/Packages` (`u16 count`, then `u16 length`, number,
  NUL, flag per pin; `package_pin = list[abs(index) - 1]`). Instance properties
  store `u16 n` followed by `n` `(name, value)` `u32` indexes into the GBK
  Library string list.
