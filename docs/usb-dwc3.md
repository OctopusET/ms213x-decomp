# USB 3.0 DWC3 Gadget Controller and Streamer

Hardware and firmware reference for the Synopsys DesignWare USB 3.0 (DWC3)
device controller, SFR Window A/B bus bridges, hardware USB streamer blocks,
EP0 control state machine, and USB 2.0-to-3.0 re-enumeration across
`ms2131`, `lib2027`, `b31s`, `b30s`, and `z6`.

Cross-references: [memory-map.md](memory-map.md), [uvc-uac.md](uvc-uac.md),
[hid-vendor-protocol.md](hid-vendor-protocol.md),
[s-series-diff.md](s-series-diff.md), [registers.md](registers.md).

---

## 1. Controller Overview and Bus Bridges

The USB device core is a Synopsys DWC3 SuperSpeed gadget controller driven by
an 8051 port of Linux 5.x `drivers/usb/dwc3/` (`core.c`, `gadget.c`, `ep0.c`)
(`PROVEN`, `src/ms2131/dwc3_core.c:L1-L292`, `src/ms2131/dwc3_gadget.c:L1-L1589`,
`src/ms2131/usb_device_ctrl.c:L1-L618`).

- **Hardware capabilities (`GHWPARAMS3`, `0xC14C`)**: Reads `0x0514A085` on
  live S-series silicon (`MEASURED`, `docs/notes/s-series-map.md`):
  - `NUM_EPS` (`[17:12]`): 10 physical endpoints (0..9).
  - `NUM_IN_EPS` (`[22:18]`): 5 IN physical endpoints (1, 3, 5, 7, 9).
  - Transfer resources: 10.
- **No direct XDATA mapping**: Neither the DWC3 register bank (`0xC110..0xC89F`)
  nor the controller's internal DMA RAM (`0x0000..0xFFFF`) is directly mapped
  into 8051 XDATA. Both are accessed through two 8051 SFR port pairs (`PROVEN`,
  `src/ms2131/sfr_reg_window.c:L1-L500`, `src/ms2131s/sfr_reg_window.c:L1-L338`):

| SFR | Symbol | Bus Target | Access Model | Status | Notes |
|---|---|---|---|---|---|
| `0xD1..0xD4` | `REGA_D0..REGA_D3` | Window A (DWC3 regs) | 32-bit LE, non-incrementing | PROVEN | DWC3 register space `0xC110..0xC89F` (`src/ms2131/sfr_reg_window.c:L82-L152`) |
| `0xD5..0xD6` | `REGA_ADDR_L/H` | Window A address | 16-bit LE byte offset | PROVEN | Address latched before reading/writing `D0..D3`; bracketed with `EA` |
| `0xD9..0xDC` | `REGB_D0..REGB_D3` | Window B (DMA RAM) | 32-bit LE, auto-increment on `D3` | PROVEN | Separate 16-bit controller DMA RAM, not 8051 XDATA (`src/ms2131/sfr_reg_window.c:L155-L315`) |
| `0xDD..0xDE` | `REGB_ADDR_L/H` | Window B address | 16-bit LE byte offset | PROVEN | Commits/advances word on `REGB_D3` write or read (`src/ms2131/spi_master.c:L212-L238`) |

Firmware compiles two identical Window A accessor pairs to avoid Keil C51
overlay collisions between main-loop and `INT0` call trees (`PROVEN`,
`src/ms2131/sfr_reg_window.c:L82-L152`, `src/ms2131s/sfr_reg_window.c:L72-L205`):
- `reg_read32` / `reg_write32`: main-loop overlay frame (`dwc3_core.c`,
  `dwc3_gadget.c` init/stop).
- `reg_read32_b` / `reg_write32_b`: ISR-safe non-overlaid frame (`usb_event`,
  `usb_device_ctrl.c`, `dwc3_gadget.c` runtime).

Window B helpers (`src/ms2131/sfr_reg_window.c:L155-L500`,
`src/ms2131s/sfr_reg_window.c:L207-L338`):
- `portb_read32(addr)` / `hw_store_b(addr, val)`: single 32-bit DMA RAM word.
- `pb_write_desc(addr, trb)`: writes one 16-byte `struct dwc3_trb` (4 words).
- `portb_write_block(len, buf)`: writes EP0 IN payload to DMA `0xFD00`.
- `portb_read_block_fb(len, buf)`: reads EP0 OUT payload from DMA `0xFB00`.
- `portb_read_block_0(len, buf)`: reads HID Feature OUT payload from DMA `0x0000`.
- `portb_write_block_4000(len, buf)` (S-only): writes SDRAM/HID Feature IN data
  to DMA `0x4000` (`src/ms2131s/vendor_cmd_channel.c:L798-L815`).

---

## 2. Core Initialization and DWC3 Register Map

### 2.1 Bring-Up Sequence (`usb_core_init` / `usb_start`)

`usb_start()` (`src/ms2131/housekeeping_and_timer0.c:L168-L178`,
`src/ms2131s/housekeeping_and_timer0.c:L108-L132`) runs:

1. `usb_state_reload()`: zeroes `dev_config` via `dev_cfg_defaults()`, clears
   `alt_video`, `alt_aud`, `vs_dirty`, `stream_live`, `ep0_stall`, and on S
   sets `0xF73C |= 0x02` and `0xF73D |= 0x03` (`PROVEN`,
   `src/ms2131s/housekeeping_and_timer0.c:L108-L132`).
2. `usb_f2_init()`: writes `0xF209 = 2`, `0xF221 = 3` (all variants); `lib2027`
   also writes `0xF20E = 8` and pulses `0xF00B` bit 0 (`PROVEN`,
   `src/ms2131/usb_uvc_stream.c:L398-L422`, `src/ms2131s/usb_uvc_stream.c:L307-L328`).
3. `usb_core_init()` (`src/ms2131/dwc3_core.c:L274-L292`,
   `src/ms2131s/dwc3_core.c:L82-L100`):
   - `usb_ctx_init()` initializes `dwc` (`XDATA 0x11AC` `ms2131` / `0x11AE`
     `lib2027` / `0x11BC` S), sets `dwc->regs = 0`,
     `dwc->maximum_speed = USB_SPEED_SUPER` (5).
   - `dwc3_cache_hwparams()`: reads `GHWPARAMS3` (`0xC14C`), computes
     `num_eps = (reg >> 12) & 0x3F` (10).
   - `dwc3_alloc_event_buffers()` (`init_pair`): sets `ev_buf.dma = 0xFA00`,
     `ev_buf.length = 256` (64 4-byte events).
   - `dwc3_core_init()`:
     - `dwc3_core_soft_reset()`: sets `DCTL` (`0xC704`) bit 30 (`CSFTRST`),
       polls up to 1000 iterations until clear.
     - `dwc3_event_buffers_setup()`: writes `GEVNTADRLO(0) = 0xFA00`,
       `GEVNTADRHI(0) = 0`, `GEVNTSIZ(0) = 256`, `GEVNTCOUNT(0) = 0`.
     - Sets `GUCTL2` (`0xC19C`) bit 14 (`RST_ACTBITLATER = 0x4000`).
     - Programs `GUSB2PHYCFG(0)` (`0xC200`) to `0x0000140F`: `PHYIF` 16-bit
       UTMI+ (bit 3), `USBTRDTIM = 5` (`[13:10] = 5`), bits `[2:0] = 7`
       (`PROVEN`, `src/ms2131/dwc3_core.c:L231`).
     - Clears `GUCTL1` (`0xC11C`) bit 1 (`&= ~0x02`).
   - `dwc3_set_prtcap_device()`: sets `GCTL` (`0xC110`) `PRTCAPDIR [13:12] = 2`
     (Device mode).
   - `dwc3_gadget_init()`: sets `ep0_trb = 0xF800`, calls
     `dwc3_gadget_init_endpoints(num_eps, USB_SPEED_SUPER)`, sets `DCFG[2:0]`
     via `dwc3_gadget_set_speed()`.
   - `__dwc3_gadget_start()`: clears `DCTL.RUN_STOP` if needed, sets
     `DCTL.RUN_STOP` (bit 31) and polls `DSTS[22]` (`DEVCTRLHLT`) until clear,
     enables EP0 OUT (0) and EP0 IN (1) with `ACTION_INIT`, writes
     `DALEPENA = 0xFFFF`, posts first Control-Setup TRB via
     `dwc3_ep0_out_start()`, enables device interrupts `DEVTEN = 0x0C56`.
   - `dwc3_gusb3pipectl_suspend()`: writes `GUSB3PIPECTL(0)` (`0xC2C0`) --
     **non-S vs S difference** (`PROVEN`):
     - `ms2131`/`lib2027`: `|= 0x01020000` (`REQP1P2P3 | SUSPHY`,
       `src/ms2131/dwc3_core.c:L258-L266`).
     - `b31s`/`b30s`/`z6`: `|= 0x01000000` (`REQP1P2P3` only; `SUSPHY` bit 17
       not set, `src/ms2131s/dwc3_core.c:L174-L182`).
4. Post-core XDATA setup: `0xF082 = 0`, `0xF21B = 0x3F` (dropped to `0x3C`
   after `usb_idle_timeout`), `0xF215 = 1`, enables `EX0 = 1`.

### 2.2 DWC3 Register Map (Window A, `0xC110..0xC89F`)

| Addr | Name | Access | Status | Description |
|---|---|---|---|---|
| `0xC110` | `DWC3_GCTL` | R/W | PROVEN | Global control; `[13:12]` `PRTCAPDIR` set to 2 (device) (`src/ms2131/dwc3_core.c:L244-L253`) |
| `0xC11C` | `DWC3_GUCTL1` | R/W | PROVEN | Global user control 1; init clears bit 1 (`&= ~0x02`) (`src/ms2131/dwc3_core.c:L233-L235`) |
| `0xC14C` | `DWC3_GHWPARAMS3` | R | MEASURED | Live `0x0514A085`: `[17:12]` `NUM_EPS=10`, `[22:18]` `NUM_IN_EPS=5` (`docs/notes/s-series-map.md`) |
| `0xC19C` | `DWC3_GUCTL2` | R/W | PROVEN | Global user control 2; init sets bit 14 `RST_ACTBITLATER` (`0x4000`) (`src/ms2131/dwc3_core.c:L227-L229`) |
| `0xC200` | `DWC3_GUSB2PHYCFG` | R/W | PROVEN | USB2 PHY 0 config; init writes `0x0000140F` (`PHYIF` 16-bit, `TRDTIM=5`); `conndone` sets bit 6 `SUSPHY` (`src/ms2131/dwc3_gadget.c:L1436-L1438`) |
| `0xC2C0` | `DWC3_GUSB3PIPECTL` | R/W | PROVEN | USB3 PIPE 0 control; non-S sets `0x01020000` (`REQP1P2P3\|SUSPHY`), S sets `0x01000000` (`REQP1P2P3` only) (`src/ms2131s/dwc3_core.c:L174-L182`) |
| `0xC400` | `DWC3_GEVNTADRLO` | R/W | PROVEN | Event buffer 0 DMA addr low (`0x0000FA00`) (`src/ms2131/dwc3_core.c:L175-L185`) |
| `0xC404` | `DWC3_GEVNTADRHI` | R/W | PROVEN | Event buffer 0 DMA addr high (`0x00000000`) |
| `0xC408` | `DWC3_GEVNTSIZ` | R/W | PROVEN | Event buffer 0 size (256 bytes = 64 entries); bit 31 `INTMASK` |
| `0xC40C` | `DWC3_GEVNTCOUNT` | R/W | PROVEN | Pending event byte count `[15:0]`; ack written with `DWC3_GEVNTCOUNT_EHB \| n` (`0x80000000 \| n`) (`src/ms2131/usb_event_ring.c:L62-L78`) |
| `0xC700` | `DWC3_DCFG` | R/W | PROVEN | Device config: `[2:0]` `DEVSPD` (4=SS, 0=HS, 1=FS), `[9:3]` `DEVADDR`, `[21:17]` `NUMP` |
| `0xC704` | `DWC3_DCTL` | R/W | PROVEN | Device control: `[31]` `RUN_STOP`, `[30]` `CSFTRST`, `[28:24]` `HIRD_THRES` (cleared on SS), `[8:5]` `ULSTCHNGREQ`, `[4:1]` `TSTCTRL`, `[12:9]` U1/U2 bits |
| `0xC708` | `DWC3_DEVTEN` | R/W | PROVEN | Device event enable; programmed to `0x00000C56` (bits 11, 10, 6, 4, 2, 1) (`src/ms2131/dwc3_gadget.c:L1582-L1589`) |
| `0xC70C` | `DWC3_DSTS` | R | PROVEN | Device status: `[2:0]` `CONNECTSPD` (0=HS, 1/3=FS, 4=SS, 5=SSP), `[16:3]` `SOFFN`, `[21:18]` `USBLNKST`, `[22]` `DEVCTRLHLT` |
| `0xC710` | `DWC3_DGCMDPAR` | R/W | PROVEN | Generic device command parameter (dead/linked-out helper in `src/ms2131/dwc3_gadget.c:L349-L379`) |
| `0xC714` | `DWC3_DGCMD` | R/W | PROVEN | Generic device command (dead/linked-out helper) |
| `0xC720` | `DWC3_DALEPENA` | R/W | PROVEN | Active physical endpoint enable bitmask; firmware writes `0x0000FFFF` (`src/ms2131/dwc3_gadget.c:L1429`, `L1484`) |
| `0xC800..0xC89F` | `-` | R/W | PROVEN | Per-EP command blocks (`ep = 0..9`, stride `0x10`): `+0x00` `DEPCMDPAR2`, `+0x04` `DEPCMDPAR1`, `+0x08` `DEPCMDPAR0`, `+0x0C` `DEPCMD` (`src/ms2131/dwc3_gadget.c:L131-L135`) |

`DEPCMD` command codes used by firmware (`src/ms2131/dwc3.h:L78-L85`,
`src/ms2131/dwc3_gadget.c:L381-L455`):
- `0x01` `SETEPCONFIG` (`ACTION_INIT=0`, `ACTION_RESTORE=1`, `ACTION_MODIFY=2`)
- `0x02` `SETTRANSFRESOURCE` (`param0 = 1`)
- `0x04` `SETSTALL`
- `0x05` `CLEARSTALL`
- `0x06` `STARTTRANSFER` (returns `resource_index` in `DEPCMD[22:16]`; isoc encodes target microframe in `[31:16]`)
- `0x07` `UPDATETRANSFER` (`resource_index` in `[22:16]`)
- `0x08` `ENDTRANSFER` (`resource_index` in `[22:16]`, bit 11 `HIPRI_FORCERM`, bit 8 `CMDIOC`)
- `0x09` `STARTNEWCONFIG` (`XFER_RSC_IDX` in `[22:16]`: 0 for EP0, 2 for streaming EPs)

---

## 3. Event Ring and Interrupt Dispatch

### 3.1 `INT0` Entry and Ring Drain

DWC3 asserts 8051 `INT0` (vector `0x0003`, `IE0`):
- `ms2131`/`lib2027`: `usb_isr` (`src/ms2131/usb_isr.c:L45-L48`) directly invokes
  `usb_event()`.
- `b31s`/`b30s`/`z6`: `usb_isr` (`src/ms2131s/usb_isr.c:L12-L15`) invokes bank-1
  entry `usb_event_api()`, which calls `usb_event()` (`src/ms2131s/housekeeping_and_timer0.c:L178-L194`).

`usb_event()` (`src/ms2131/usb_event_ring.c:L62-L78`,
`src/ms2131s/housekeeping_and_timer0.c:L178-L194`):
1. Reads `n = reg_read32_b(DWC3_GEVNTCOUNT(0)) & 0xFFFF`.
2. Acknowledges immediately by writing `DWC3_GEVNTCOUNT_EHB | n` (`0x80000000 + n`)
   to `GEVNTCOUNT(0)` (`0xC40C`).
3. Drops the batch if `(n & 3) != 0` (misaligned event count).
4. Loops `n / 4` times: reads 32-bit LE event from DMA `0xFA00 + evt_ofs` via
   `portb_read32`, wraps `evt_ofs = (evt_ofs + 4) & 0xFF`, stores the 32-bit
   value through `*evt_slot_ptr` into `cur_event[0..3]` (`DATA 0x11..0x14`),
   and calls `usb_event_dispatch()`.

**Byte-order note (`PROVEN`)**: Keil C51 stores `unsigned long` big-endian, so
`cur_event[3]` holds DWC3 event bits `[7:0]`, `cur_event[2]` holds `[15:8]`,
`cur_event[1]` holds `[23:16]`, and `cur_event[0]` holds `[31:24]`
(`src/ms2131/usb_event_dispatch.c:L26-L40`,
`src/ms2131s/housekeeping_and_timer0.c:L147-L176`).

- `cur_event[3] & 0x01 != 0`: Device Event (`DEVT`) -> `dwc3_gadget_interrupt()`.
- `cur_event[3] & 0x01 == 0`: Endpoint Event (`DEPEVT`) -> `usb_ep_event()`.

### 3.2 Device Events (`DEVT`, `dwc3_gadget_interrupt`)

`DEVTEN` (`0xC708`) enables bits 1 (Reset), 2 (ConnectDone), 4 (Wakeup),
6 (EOPF/Suspend), 10 (ErraticErr), and 11 (CmdCmplt) = `0x0C56` (`PROVEN`,
`src/ms2131/dwc3_gadget.c:L1582-L1589`,
`src/ms2131s/dwc3_gadget.c:L1400-L1407`).

Event type = `(cur_event[2] & 0x1F)` (bits `[12:8]` of the DWC3 event word)
(`src/ms2131/dwc3_devt_dispatch.c:L42-L90`,
`src/ms2131s/dwc3_gadget.c:L1486-L1519`):

| DEVT Type | Name | Handler / Action | Status | Source |
|---|---|---|---|---|
| 0 | Disconnect | No-op | PROVEN | `src/ms2131s/dwc3_gadget.c:L1492` |
| 1 | USB Reset | `dwc3_gadget_reset_interrupt()`: clears `DCTL.TSTCTRL`, `dwc3_clear_stall_all_ep()`, stops EP 7, 5, 4, sets `ISO_PKT_SIZE16 = 0x80`, clears `DCFG.DEVADDR`; S also clears `alt_video = 0` when `stream_gate != 0` | PROVEN | `src/ms2131/dwc3_gadget.c:L1445-L1469`, `src/ms2131s/dwc3_gadget.c:L1142-L1169` |
| 2 | ConnectDone | `dwc3_gadget_conndone_interrupt()`: maps `DSTS[2:0]` (`0->HS(3)`, `4->SS(5)`, else `FS(2)`), clears `DCTL.HIRD_THRES` on SS, sets `reenum_if_usb2 = 1` (`lib2027` & S), writes `DALEPENA = 0xFFFF`, calls `usb_config_desc_load()`, re-inits EPs, re-enables EP0 0/1 with `ACTION_MODIFY`, sets `GUSB2PHYCFG0.SUSPHY` | PROVEN | `src/ms2131/dwc3_gadget.c:L1407-L1443`, `src/ms2131s/dwc3_gadget.c:L1448-L1484` |
| 3 | LinkStsChng | No-op | PROVEN | `src/ms2131s/dwc3_gadget.c:L1493` |
| 4 | Wakeup | Clears `dev_asleep = 0`, sets `last_bus_evt = 1` | PROVEN | `src/ms2131s/dwc3_gadget.c:L1502-L1505` |
| 6 | EOPF / Suspend | Sets `dev_asleep = 1` and `last_bus_evt = 1` if `usb_state == USB_STATE_CONFIGURED` | PROVEN | `src/ms2131s/dwc3_gadget.c:L1506-L1511` |
| 8, 11 | Overflow | `nop_handler()` | PROVEN | `src/ms2131s/dwc3_gadget.c:L1512-L1515` |
| 14 (`0x0E`) | Vendor / Reserved | No-op | PROVEN | `src/ms2131s/dwc3_gadget.c:L1494` |
| Other | Unknown | Sets `ep0_stall = 1` | PROVEN | `src/ms2131s/dwc3_gadget.c:L1516-L1518` |

### 3.3 Endpoint Events (`DEPEVT`, `usb_ep_event`)

Bit extraction in `usb_ep_event()` (`src/ms2131/usb_uvc_stream.c:L480-L523`,
`src/ms2131s/usb_uvc_stream.c:L253-L294`):
- `evt_ep_number = (cur_event[3] >> 1) & 0x1F` (DWC3 bits `[5:1]`).
- `evt_kind = ((cur_event[2] & 0x03) << 2) + ((cur_event[3] >> 6) & 0x03)` (DWC3 bits `[9:6]`).
- `evt_sub = cur_event[2] >> 4` (DWC3 bits `[15:12]`, event status / command type).

Routing:
- `evt_ep_number <= 1`: calls `dwc3_ep0_interrupt()` (Section 6).
- `evt_ep_number >= 2`:
  - `XferInProgress` (2): ignored if `(cur_event[2] & 0x80)` (`DEPEVT_STATUS_LST`
    or `MISSED_ISOC`) or `dep->flags == DWC3_EP_END_TRANSFER_PENDING`; otherwise
    re-arms `EP_VIDEO_IN` (7) via `usb_stream_arm()` or `EP_HID_IN` (9) via
    `int_ep_arm()`.
  - `XferNotReady` (3): calls `ep_xfer_not_ready()`, saves
    `dep->frame_number = (*evt_slot_ptr) >> 16`, then calls `uvc_stream_start(7)`
    for `EP_VIDEO_IN` or `uvc_ep_program(ep)` for `EP_AUDIO_IN` (5) /
    `EP_AUDIO_OUT` (4) (`src/ms2131/usb_uvc_stream.c:L453-L478`,
    `src/ms2131s/usb_uvc_stream.c:L458-L472`).
  - `EPCmdCmplt` (7): when command type `(cur_event[0] & 0x0F)` equals
    `DWC3_DEPCMD_ENDTRANSFER` (8), clears `stream_live = 0` (if `EP_VIDEO_IN`),
    `resource_index`, `trb_enqueue`, `DWC3_EP_END_TRANSFER_PENDING`, and
    `DWC3_EP_TRANSFER_STARTED`.

---

## 4. Physical-to-Logical Endpoint Table and DMA RAM Map

### 4.1 Controller State (`struct dwc3` and `struct dwc3_ep`)

`struct dwc3` lives at XDATA `0x11AC` (`ms2131`, pointer `dwc` at `0x12A8`),
`0x11AE` (`lib2027`, pointer `dwc` at `0x12A9`), or `0x11BC` (S-series, pointer
`dwc` at `0x12B7`) (`PROVEN`, `src/ms2131/usb_globals.c:L31-L82`,
`src/ms2131s/usb_globals.c:L25-L77`).
- `eps[0..9]` starts at `dwc + 0x03`, stride 21 bytes (`0x15`) per
  `struct dwc3_ep` (`number`, `trb_pool`, `flags`, `maxpacket`, `type`,
  `maxburst`, `bInterval`, `resource_index`, `trb_enqueue`, `frame_number`).
- `dwc->speed` sits at `dwc + 0xE4` (`XDATA 0x1290` `ms2131` / `0x1292`
  `lib2027` / `0x12A0` S) and holds Linux `enum usb_device_speed`: 0=UNKNOWN,
  1=LOW, 2=FULL, 3=HIGH, 5=SUPER, 6=SUPER_PLUS (`src/ms2131/dwc3.h:L18-L24`).
- `usb_ep_slot(bEndpointAddress)` (`src/ms2131/usb_ep_slot.c:L53-L96`,
  `src/ms2131s/usb_device_ctrl.c:L45-L90`) and its inverse `ep_usb_number(sel)`
  (`src/ms2131s/dwc3_gadget.c:L1529-L1538`) map between USB endpoint numbers in
  `dev_config.ep_num[0..3]` (`{1, 2, 3, 4}`) and physical slots 0..9.

### 4.2 Physical Endpoint Allocation

| Phys EP | Logical USB EP | Function | Transfer Type | MPS (SS / HS / FS) | Burst / Interval | TRB Pool (DMA) | Ring Shape | Status |
|---|---|---|---|---|---|---|---|---|
| 0 | `0x00` (EP0 OUT) | Control OUT / SETUP | Control | 512 / 64 / 64 | 0 / 0 | `0xF800` | Single TRB | PROVEN |
| 1 | `0x80` (EP0 IN) | Control IN | Control | 512 / 64 / 64 | 0 / 0 | `0xF800` | Single TRB (shared with EP0) | PROVEN |
| 2 | `0x01` (EP1 OUT) | Unused in stock desc | Bulk | 1024 / 512 / 64 | 0 / 0 | `0xF830` | 2 TRB + Link | PROVEN |
| 3 | `0x81` (EP1 IN) | Unused in stock desc | Bulk | 1024 / 512 / 64 | 0 / 0 | `0xF860` | 1 TRB + Link | PROVEN |
| 4 | `0x02` (EP2 OUT) | UAC Playback (S-ready) | Isoc | Non-S 192; S `alt_bytes_out` | 0 / `bInterval=4` (1 ms) | `0xF890` | 2 TRB + Link | PROVEN |
| 5 | `0x82` (EP2 IN) | UAC Capture | Isoc | `alt_bytes` (192 or 576) | 0 / `bInterval=4` (1 ms) | `0xF8C0` | 2 TRB + Link | PROVEN |
| 6 | `0x03` (EP3 OUT) | Unused in stock desc | Bulk | 1024 / 512 / 64 | 0 / 0 | `0xF8F0` | 2 TRB + Link | PROVEN |
| 7 | `0x83` (EP3 IN) | UVC Video | Bulk (`stream_gate==0`) or Isoc (`!=0`) | Bulk: 1024 / 512 / 64; Isoc: `iso_mult*1024` | SS Bulk burst 16 (`maxburst=15`) | `0xF920` | 2 TRB + Link | PROVEN |
| 8 | - | Unassigned | - | - | - | `0xF950` | - | PROVEN |
| 9 | `0x84` (EP4 IN) | HID Interrupt IN | Interrupt | 64 / 64 / 64 | 0 / gadget 10 (desc 16) | `0xF950` | 1 TRB + Link | PROVEN |

Source: `src/ms2131/dwc3_gadget.c:L1009-L1160`, `src/ms2131s/dwc3_gadget.c:L782-L833`.
Every TRB pool allocates `0x30` bytes (3 x 16 B `struct dwc3_trb`): TRB0,
TRB1 (ping-pong), and Link TRB (`TRBCTL_LINK_TRB`) looping back to TRB0
(`src/ms2131/dwc3.h:L138-L143`). EP 3 and EP 9 use single-TRB rings (TRB0 +
Link TRB at `+0x10`).

### 4.3 Window B Controller DMA RAM Map

Window B (`SFR 0xD9..0xDE`) addresses a private 64 KiB controller DMA RAM space
separate from 8051 XDATA (`PROVEN`, `src/ms2131/dwc3.h:L117-L128`,
`src/ms2131s/dwc3.h:L118-L129`, `src/ms2131/usb_uvc_stream.c:L111-L138`,
`src/ms2131s/usb_uvc_stream.c:L52-L82`):

| Non-S DMA | S DMA | Size (Non-S / S) | Buffer / Purpose | Status | Source |
|---|---|---|---|---|---|
| `0x0000` | `0x0000` | `0x7800` / `0x7400` | Video ping-pong buffer 0; also `HID_FEATURE_OUT_BUF` (shared when not streaming) | PROVEN | `src/ms2131/usb_device_ctrl.c:L106`, `src/ms2131s/dwc3_gadget.c:L1562` |
| `0x4000` | `0x4000` | <= 4096 B | `HID_FEATURE_IN_BUF` (Report 2/3 SPI flash / S SDRAM bulk IN; overlaps video buffer 0) | PROVEN | `src/ms2131/spi_master.c:L141-L145`, `src/ms2131s/vendor_cmd_channel.c:L798-L815` |
| `0x7800` | `0x7400` | `0x7800` / `0x7400` | Video ping-pong buffer 1; also `EP_HID_IN` (EP 9) interrupt payload buffer | PROVEN | `src/ms2131/streamer_window.c:L58`, `src/ms2131s/dwc3_gadget.c:L1562` |
| `0xF000` | `0xE800` | `0x0200` / `0x0400` | `EP_AUDIO_IN` (EP 5) half 0 | PROVEN | `src/ms2131/usb_uvc_stream.c:L129-L136`, `src/ms2131s/usb_uvc_stream.c:L72-L80` |
| `0xF200` | `0xEC00` | `0x0200` / `0x0400` | `EP_AUDIO_IN` (EP 5) half 1 (total ring `0x0400` non-S / `0x0800` S) | PROVEN | `src/ms2131s/usb_uvc_stream.c:L72-L80` |
| `0xF400` | `0xF000` | `0x0200` / `0x0400` | `EP_AUDIO_OUT` (EP 4) half 0 | PROVEN | `src/ms2131/usb_uvc_stream.c:L129-L136`, `src/ms2131s/usb_uvc_stream.c:L72-L80` |
| `0xF600` | `0xF400` | `0x0200` / `0x0400` | `EP_AUDIO_OUT` (EP 4) half 1 (total ring `0x0400` non-S / `0x0800` S) | PROVEN | `src/ms2131s/usb_uvc_stream.c:L72-L80` |
| `0xF800..0xF97F` | `0xF800..0xF97F` | `0x0180` | 8 TRB pools (`0x30` B each, EP0/1 at `0xF800`, EP2..7 at `0xF830..0xF920`, EP9 at `0xF950`) | PROVEN | `src/ms2131/dwc3_gadget.c:L1009-L1080` |
| `0xFA00..0xFAFF` | `0xFA00..0xFAFF` | `0x0100` | DWC3 event ring (64 x 4 B events, `GEVNTADRLO = 0xFA00`) | PROVEN | `src/ms2131/dwc3_core.c:L175-L185` |
| `0xFB00..0xFCFF` | `0xFB00..0xFCFF` | `0x0200` | `DWC3_EP0_OUT_BUF` (8 B SETUP packet + EP0 OUT data stage) | PROVEN | `src/ms2131/usb_setup_fetch.c:L41-L59` |
| `0xFD00..0xFFFF` | `0xFD00..0xFFFF` | `0x0300` (768 B; wraps in vendor) | `DWC3_EP0_IN_BUF` (EP0 IN replies: descriptors, UVC/UAC, HID Report 0/1) | PROVEN | `src/ms2131/dwc3.h:L126`, `src/ms2131/usb_device_ctrl.c:L231` |

S-series doubles each audio half from `0x200` to `0x400` bytes to accommodate
576-byte 96 kHz / 24-bit and 6-channel UAC packets, shifting `EP_AUDIO_IN` down
to `0xE800` and shrinking each video ping-pong half from `0x7800` (30 KiB) to
`0x7400` (29 KiB) (`PROVEN`, `src/ms2131s/usb_uvc_stream.c:L56-L70`). In vendor
`src/`, `portb_write_block()` starts at `0xFD00` (768 B below `0xFFFF`), so
1,198..1,784 B config descriptors wrap past `0xFFFF` into `0x0000` during
enumeration before video streaming starts (`src/ms2131/sfr_reg_window.c:L225-L242`,
`src/ms2131/usb_ep0_control.c:L444-L446`).

`open-ms213x` avoids that wraparound and isolates HID IN:
- **V2 (MS2130/MS2131)**: keeps `DMA_EP0_IN_BUF` at `0xFD00` (768 B,
  `0xFD00..0xFFFF`, fitting 690 B base / 716 B UVC-XU SS and 652 B / 678 B HS
  descriptors) and places `DMA_HID_IN_BUF` at `0xEC00` instead of sharing
  `VIDEO_DMA_B`.
- **V3 (MS2130S/MS2131S)**: relocates `DMA_EP0_IN_BUF` to `0xF000` (2,048 B,
  `0xF000..0xF7FF`, reclaiming the unused `AUD_OUT` window, fitting 1,240 B
  base / 1,266 B UVC-XU SS and 1,150 B / 1,176 B HS descriptors) and places
  `DMA_HID_IN_BUF` at `0xE400` below `AUD_IN` (`0xE800..0xEFFF`).

---

## 5. Hardware USB Streamer Blocks (`0xF100` Non-S / `0xF700` S)

Three dedicated hardware DMA streamer engines push video and audio packets
between the video/audio pipelines and Window B DMA RAM without 8051 CPU copy,
and update the DWC3 TRB rings directly. Between non-S and S-series, the entire
streamer block relocates by `+0x600` (`0xF100..0xF16F -> 0xF700..0xF76F`)
(`PROVEN`, `src/ms2131/ms213x_regs.h:L135-L143`,
`src/ms2131s/ms213x_regs.h:L118-L126`, `src/ms2131/usb_uvc_stream.c:L233-L452`,
`src/ms2131s/usb_uvc_stream.c:L110-L251`).

### 5.1 Streamer and USB Glue MMIO Register Map

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF100` | `0xF700` | `-` | W | PROVEN | Audio IN streamer control; `uvc_ep_program(EP_AUDIO_IN)` writes `0x05` (`src/ms2131/usb_uvc_stream.c:L356`) |
| `0xF102..0xF103` | `0xF702..0xF703` | `-` | W | PROVEN | Audio IN DMA base LE16 (`0xF000` non-S / `0xE800` S) |
| `0xF104..0xF105` | `0xF704..0xF705` | `-` | W | PROVEN | Audio IN DMA ring size LE16 (`0x0400` non-S / `0x0800` S) |
| `0xF106..0xF107` | `0xF706..0xF707` | `EP5_XFER_SIZE` | W | PROVEN | Audio IN packet size LE16 (`dev_config.alt_bytes`: 192 or 576) |
| `0xF108..0xF109` | `0xF708..0xF709` | `-` | W | PROVEN | Audio IN TRB pool address LE16 (`0xF8C0`) |
| `0xF10C..0xF10D` | `0xF70C..0xF70D` | `-` | W | INFERRED | Audio IN event/aux address LE16 (`0xFA00`) (`src/ms2131/usb_uvc_stream.c:L345-L346`) |
| `0xF120` | `0xF720` | `ISO_CTL` | R/W | PROVEN | Video streamer control: `0x80` init/reset (`uvc_stream_start`), `0x89` bulk arm (`usb_stream_arm`), `0x05` isoc start (`src/ms2131/usb_uvc_stream.c:L248`, `L282`, `L435`) |
| `0xF122..0xF123` | `0xF722..0xF723` | `-` | W | PROVEN | Video DMA base LE16 (`0x0000`) |
| `0xF124..0xF125` | `0xF724..0xF725` | `ISO_WINDOW` | W | PROVEN | Video total ping-pong window LE16 (`2 * bytes`: up to `0xF000` non-S / `0xE800` S) |
| `0xF126..0xF127` | `0xF726..0xF727` | `ISO_BYTES` | W | PROVEN | Video half-buffer size LE16 (`bytes`) |
| `0xF128..0xF129` | `0xF728..0xF729` | `ISO_BUF_ADDR` | W | PROVEN | Video TRB pool address LE16 (`0xF920`) |
| `0xF12A` | `0xF72A` | `ISO_PKT_SIZE16` | W | PROVEN | Video stop/packet stride: `0x80` on reset/stop/halt clear, `0x00` on start, `(mps & 0x7FF) >> 4` on HS isoc (`src/ms2131/usb_uvc_stream.c:L255`) |
| `0xF12C` | `0xF72C` | `-` | W | INFERRED | Set to 2 when `dev_config.ep_pair != 0`, else 0 (2 B vs 12 B UVC header select) (`src/ms2131/usb_uvc_stream.c:L267`) |
| `0xF12D` | `0xF72D` | `-` | W | PROVEN | Stream mode: 1 for isoc (`stream_gate != 0`), 0 for bulk (`src/ms2131/usb_uvc_stream.c:L283`) |
| `0xF12E` | `0xF72E` | `ISO_PACKETS` | W | PROVEN | Video packets per buffer (`dev_config.iso_packets`, default 1 SS / 1 HS) |
| `-` | `0xF73C` | `-` | R/W | UNVERIFIED | S-only: `usb_start()` sets bit 1 (`\|= 0x02`) (`src/ms2131s/housekeeping_and_timer0.c:L118`) |
| `-` | `0xF73D` | `-` | R/W | UNVERIFIED | S-only: `usb_state_reload()` sets bits 1:0 (`\|= 0x03`) (`src/ms2131s/housekeeping_and_timer0.c:L121-L132`) |
| `0xF140` | `0xF740` | `-` | W | PROVEN | Audio OUT streamer control; `uvc_ep_program(EP_AUDIO_OUT)` writes `0x0D` (`src/ms2131s/usb_uvc_stream.c:L219`) |
| `0xF142..0xF143` | `0xF742..0xF743` | `-` | W | PROVEN | Audio OUT DMA base LE16 (`0xF400` non-S / `0xF000` S) |
| `0xF144..0xF145` | `0xF744..0xF745` | `-` | W | PROVEN | Audio OUT DMA ring size LE16 (`0x0400` non-S / `0x0800` S) |
| `0xF146..0xF147` | `0xF746..0xF747` | `-` | W | PROVEN | Audio OUT packet size LE16 (non-S 192, S `alt_bytes_out`) |
| `0xF148..0xF149` | `0xF748..0xF749` | `-` | W | PROVEN | Audio OUT TRB pool address LE16 (`0xF890`) |
| `0xF14B` | `0xF74B` | `-` | W | UNVERIFIED | Audio OUT aux config written `0x8A` (`src/ms2131/usb_uvc_stream.c:L372`) |
| `0xF082` | `0xF082` | `-` | W | UNVERIFIED | Cleared (`0x00`) in `usb_start()` |
| `0xF209` | `0xF209` | `-` | W | UNVERIFIED | Written `0x02` in `usb_f2_init()` (`src/ms2131/usb_uvc_stream.c:L400`) |
| `0xF20E` | `-` | `-` | W | UNVERIFIED | `lib2027` only: written `0x08` with `0xF00B` bit 0 pulse in `usb_f2_init()` (`src/ms2131/usb_uvc_stream.c:L404-L407`) |
| `0xF215` | `0xF215` | `-` | W | UNVERIFIED | Written `0x01` in `usb_start()` |
| `0xF21B` | `0xF21B` | `-` | W | UNVERIFIED | Written `0x3F` in `usb_start()`, dropped to `0x3C` on `usb_idle_timeout` (`src/ms2131/housekeeping_and_timer0.c:L114`, `L175`) |
| `0xF21E` | `0xF21E` | `-` | W | UNVERIFIED | Written `0x58` during `usb_reenumerate()` (`src/ms2131/rx_f5ed_usb_reenum.c:L64-L75`) |
| `0xF221` | `0xF221` | `-` | W | UNVERIFIED | Written `0x03` in `usb_f2_init()` (`src/ms2131/usb_uvc_stream.c:L401`) |

### 5.2 UVC Payload Header Template (`streamer_sfr_mode`)

Before starting video transfers, `usb_ram_init()` and `uvc_stream_start()` call
`streamer_sfr_mode(dev_config.ep_pair)` (`src/ms2131/streamer_window.c:L63-L106`,
`src/ms2131s/dwc3_gadget.c:L1569-L1612`) to seed the first 4 bytes at the head
of both video ping-pong halves (`0x0000` and `0x7800` non-S / `0x7400` S):

- `ep_pair == 0` (stock default): `bHeaderLength = 12`, `bmHeaderInfo = 0xCC`
  (`EOH | BIT6 | SCR | PTS`), or `0x8C` (`BIT6` cleared) when `vs_halted != 0`.
- `ep_pair != 0`: `bHeaderLength = 2`, `bmHeaderInfo = 0xC0` (`EOH | BIT6`), or
  `0x80` when `vs_halted != 0`.
- `BIT6` (`0x40`) matches UVC `ERR` in UVC 1.5 section 2.4.3.3, yet valid video
  frames stream without error under Linux `uvcvideo`, indicating the hardware
  video streamer rewrites `bmHeaderInfo` per packet (`INFERRED`,
  `src/ms2131/streamer_window.c:L11-L16`).

---

## 6. EP0 Control State Machine and Quirks

### 6.1 Phases and Data Buffer Routing

`dwc->ep0state` tracks three phases (`PROVEN`, `src/ms2131/dwc3.h:L189`,
`src/ms2131/usb_device_ctrl.c:L511-L618`,
`src/ms2131s/usb_device_ctrl.c:L475-L607`):

```text
EP0_SETUP_PHASE (1)
  |  XferComplete on EP0 OUT -> usb_setup_fetch() reads 8 B from DMA 0xFB00
  |  -> usb_setup() (standard / class / HID dispatch)
  |-- wLength == 0 (2-stage):
  |     ep0state = EP0_STATUS_PHASE (3)
  |     Wait XferNotReady on EP0 IN -> Control-Status-2 TRB -> XferComplete -> rearm SETUP
  `-- wLength > 0 (3-stage):
        ep0state = EP0_DATA_PHASE (2)
        Wait XferNotReady on EP0 IN (dir=1) or EP0 OUT (dir=0)
          -> Control-Data TRB (buffer selected by ep0_vendor_mode_request)
          -> XferComplete -> ep0_setup() (if OUT) -> ep0state = EP0_STATUS_PHASE (3)
        Wait XferNotReady on opposite EP0 dir -> Control-Status-3 TRB
          -> XferComplete -> rearm SETUP (non-S always; S SKIPS if ep0_had_data_stage!)
```

`ep0_vendor_mode_request()` (`PROVEN`) selects between the large HID feature
DMA buffers (`0x4000` IN / `0x0000` OUT) and standard EP0 buffers (`0xFD00` IN /
`0xFB00` OUT):

- **Non-S (`ms2131`/`lib2027`)** (`src/ms2131/usb_device_ctrl.c:L223-L240`):
  Returns 1 only when `(bmRequestType & 0x60) == 0x20` (Class),
  `wIndex.lo == dev_config.if_hid_only` (0), and `wValue == 0x0302` (Report 2)
  or `0x0303` (Report 3).
- **S-series (`b31s`/`b30s`/`z6`)** (`src/ms2131s/usb_device_ctrl.c:L196-L213`):
  Returns 1 when `(bmRequestType & 0x60) == 0x20`,
  `wIndex.lo == dev_config.if_hid_only || wIndex.lo == dev_config.if_hid`, and
  `wValue == 0x0302` or `0x0303`. This enables 63-byte and 4095-byte bulk HID
  Feature transfers on the composite HID interface (IF 4) without entering
  HID-only mode (`0xFC`).
- For non-vendor OUT data stages, firmware sets the TRB length to
  `dwc->eps[0].maxpacket` (64 HS / 512 SS) rather than `setup.wLength`
  (`src/ms2131/usb_device_ctrl.c:L238`).

### 6.2 S-Series EP0 No-Rearm Quirk (`ep0_had_data_stage`)

On S-series (`b31s`/`b30s`/`z6`), firmware maintains a 1-byte XDATA flag
`ep0_had_data_stage` (`XDATA 0x1EAD` in `b31s`, `XDATA 0x1F85` in `b30s`,
`XDATA 0x1ECE` in `z6`) (`PROVEN`, `src/ms2131s/usb_device_ctrl.c:L494-L578`,
`targets/b30s/00-place.tsv:L116-L118`):
1. `dwc3_ep0_inspect_setup()`: clears `ep0_had_data_stage = 0`.
2. `dwc3_ep0_complete_data()`: sets `ep0_had_data_stage = 1`.
3. `dwc3_ep0_complete_status()`: calls `dwc3_ep0_out_start()` **only when
   `ep0_had_data_stage == 0`** (after 2-stage control transfers; skipped after
   every 3-stage transfer). Non-S unconditionally calls `dwc3_ep0_out_start()`
   (`src/ms2131/usb_device_ctrl.c:L573-L586`).

The silicon mechanism allowing S hardware to accept the next SETUP packet
without a software `dwc3_ep0_out_start()` call is `UNVERIFIED` (wrapper or
hardware auto-rearm; no DWC3 erratum number is claimed).

### 6.3 U1/U2 Power-State Speed-Check Bug

`dwc3_ep0_handle_u1()`, `dwc3_ep0_handle_u2()`, and `dwc3_ep0_handle_status()`
compare `dwc->speed` (Linux `enum usb_device_speed`: 2=FS, 3=HS, 5=SS) against
DWC3 `DSTS` hardware speed constants `DWC3_DSTS_SUPERSPEED` (4) and
`DWC3_DSTS_SUPERSPEED_PLUS` (5) (`PROVEN`,
`src/ms2131/usb_device_ctrl.c:L306-L360`,
`src/ms2131s/usb_device_ctrl.c:L279-L334`):
- Only 5 (`USB_SPEED_SUPER`) matches by coincidence (`DWC3_DSTS_SUPERSPEED_PLUS`).
- Instead of setting `DCTL.INITU1ENA` / `DCTL.INITU2ENA`, the handlers only
  toggle software flags `lpm_u1` / `lpm_u2` in `dwc`.
- `dwc3_ep0_handle_status()` reads `DCTL`, discards it, and returns the
  software-tracked status bits.
- `open-ms213x` fixes the speed check to
  `dwc.speed == USB_SPEED_SUPER` while keeping U1/U2 tracking in software
  (`lpm_u1`/`lpm_u2`) without arming `DCTL` `INITU1ENA`/`INITU2ENA`.

---

## 7. USB 2.0 to USB 3.0 Re-Enumeration

| Symbol | Non-S RAM | S RAM | Meaning | Status | Source |
|---|---|---|---|---|---|
| `REENUM_FLAG` | `X:7F02` | `X:3F02` | Set 1 to request soft-disconnect and restart on next `housekeeping_pass()` | PROVEN | `src/ms2131/vendor_cmd_channel.c:L96`, `src/ms2131s/vendor_cmd_channel.c:L124` |
| `reenum_if_usb2` | `X:11AC` (`lib2027` only) | `X:11BA` | Armed 1 at boot and SS ConnectDone; forces one retry if host configures below SS | PROVEN | `src/ms2131/usb_ep0_control.c:L615-L619`, `src/ms2131s/usb_ep0_control.c:L406-L410` |

Triggers that set `REENUM_FLAG = 1`:
1. `usb_set_configuration()` (`lib2027` and S): if `dwc->speed != USB_SPEED_SUPER`
   and `reenum_if_usb2 != 0`, clears `reenum_if_usb2 = 0` and sets
   `REENUM_FLAG = 1` (single retry to escape a USB 2.0 fallback link).
2. `uvc_ep_program()`: after 20 consecutive `-EAGAIN` audio start retries
   (`src/ms2131/usb_uvc_stream.c:L376-L385`,
   `src/ms2131s/usb_uvc_stream.c:L225-L234`).
3. HID vendor opcode `0xFC` (`HID_OP_HID_ONLY_SET`) when transitioning
   `hid_only` from 0 to nonzero (`src/ms2131/vendor_cmd_channel.c:L589-L596`).
4. HID vendor opcode `0xB6` escape sequence `B6 DD FF 5A`
   (`src/ms2131/vendor_cmd_channel.c:L453-L456`).

`housekeeping_pass()` (`src/ms2131/housekeeping_and_timer0.c:L134-L141`,
`src/ms2131s/housekeeping_and_timer0_b1.c:L35-L39`) checks `REENUM_FLAG != 0`
(on `lib2027` and S waits `spin2(200)` when `reenum_if_usb2 == 0`), clears
`REENUM_FLAG`, and calls `usb_reenumerate()` (`src/ms2131/rx_f5ed_usb_reenum.c:L64-L75`,
`src/ms2131s/housekeeping_and_timer0.c:L201-L212`):
`soft_disconnect()` (`dwc3_gadget_run_stop(0)`) -> 2 x `spin2(200)` ->
`usb_state = 0` -> `XBYTE[0xF21E] = 0x58` -> `EA = 0` -> `stream_live = 0` ->
`usb_start()` -> `EA = 1`.

In `lib2027`, `gpio0_plug_poll()` (`src/ms2131/usb_app.c:L45`, `L255-L274`)
also polls `P2.0` (`gpio0_plug`) and triggers `usb_reenumerate()` with
`reenum_if_usb2 = 1` on plug events.

---

## 8. Five-Variant Matrix

| Feature | `ms2131` | `lib2027` | `b31s` | `b30s` | `z6` |
|---|---|---|---|---|---|
| `dwc` XDATA base | `0x11AC` | `0x11AE` | `0x11BC` | `0x11BC` | `0x11BC` |
| `GUSB3PIPECTL0` init bits | `0x01020000` (`REQP1P2P3\|SUSPHY`) | `0x01020000` | `0x01000000` (`REQP1P2P3` only) | `0x01000000` | `0x01000000` |
| Streamer MMIO base | `0xF100..0xF16F` | `0xF100..0xF16F` | `0xF700..0xF76F` (+`F73C/3D`) | `0xF700..0xF76F` (+`F73C/3D`) | `0xF700..0xF76F` (+`F73C/3D`) |
| Video DMA half 1 | `0x7800` (30 KiB) | `0x7800` (30 KiB) | `0x7400` (29 KiB) | `0x7400` (29 KiB) | `0x7400` (29 KiB) |
| Audio IN / OUT DMA | `0xF000/F200`, `0xF400/F600` | `0xF000/F200`, `0xF400/F600` | `0xE800/EC00`, `0xF000/F400` | `0xE800/EC00`, `0xF000/F400` | `0xE800/EC00`, `0xF000/F400` |
| `ep0_vendor_mode_request` | `if_hid_only` only | `if_hid_only` only | `if_hid_only \|\| if_hid` | `if_hid_only \|\| if_hid` | `if_hid_only \|\| if_hid` |
| EP0 post-data SETUP rearm | Always rearms | Always rearms | Skipped (`ep0_had_data_stage` `X:1EAD`) | Skipped (`X:1F85`) | Skipped (`X:1ECE`) |
| `REENUM_FLAG` / `reenum_if_usb2` | `X:7F02` / absent | `X:7F02` / `X:11AC` + `P2.0` poll | `X:3F02` / `X:11BA` | `X:3F02` / `X:11BA` | `X:3F02` / `X:11BA` |
| `usb_f2_init` `0xF20E` / `0xF00B` | Absent | Writes `0xF20E=8`, pulses `0xF00B[0]` | Absent | Absent | Absent |

---

## 9. Known Errata

- **Window B DMA RAM is not 8051 XDATA** (`PROVEN`): `0x0000`, `0x4000`,
  `0x7400`/`0x7800`, `0xF800`, `0xFA00`, `0xFB00`, and `0xFD00` in Section 4.3
  exist only behind SFR Window B (`0xD9..0xDE`), not via `MOVX` or HID `0xB5`.
- **S-series `ep0_had_data_stage` hardware mechanism is `UNVERIFIED`**: Firmware
  skips `dwc3_ep0_out_start()` after 3-stage control transfers (`PROVEN`,
  `src/ms2131s/usb_device_ctrl.c:L544-L561`), but why S silicon accepts the next
  SETUP packet is not confirmed; no DWC3 erratum ID is established.
- **U1/U2 speed-enum mismatch (`PROVEN` firmware bug)**: `dwc3_ep0_handle_u1`,
  `dwc3_ep0_handle_u2`, and `dwc3_ep0_handle_status` compare Linux `dwc->speed`
  (2/3/5) against DWC3 `DSTS` speed enums (4/5), so only `USB_SPEED_SUPER` (5)
  matches `DWC3_DSTS_SUPERSPEED_PLUS` (5) and hardware `DCTL` U1/U2 enables are
  never written (`src/ms2131s/usb_device_ctrl.c:L279-L334`).
- **Streamer `0xF120..0xF12A` vs S-series `0xF120..0xF12A` (`CONTRADICTED`)**:
  On non-S, `0xF120..0xF12E` is the USB video streamer. On S-series, the video
  streamer moved to `0xF720..0xF72E`, and `0xF120..0xF12A` became the SDRAM
  fill DMA engine (not an RGB LED controller; see [osd-logo-dma.md](osd-logo-dma.md)
  and [s-series-diff.md](s-series-diff.md)).
