# HDMI Receiver, PHY, and Loop-Out Transmitter

Hardware and register reference for the MS213x HDMI receiver (`0xE000..0xEFFF`),
analog RX equalizer (`0xF507..0xF5EA`), HDCP 1.x block, and HDMI loop-out
transmitter (`0xFB00..0xFB7F`, `0xFD00..0xFD06`, `0xFDE0..0xFDEE`). Related:
[edid-ddc.md](edid-ddc.md), [video-pipeline.md](video-pipeline.md),
[clocks-pll.md](clocks-pll.md), [audio-asrc-mixer.md](audio-asrc-mixer.md),
[registers.md](registers.md).

## 1. HDMI RX Controller (`0xE000..0xEFFF`)

The HDMI receiver is a Synopsys DWC HDMI RX core mapped at XDATA `+0xE000`,
matching the MacroSilicon MS7200 SDK register offsets (`PROVEN`:
`src/ms2131/hdmi_rx_config.c:L1-L114`, `src/ms2131/hdmi_rx_phy.c:L1-L760`,
`src/ms2131s/ms7200.c:L1-L269`, `src/ms2131s/ms7200_drv_hdmi_rx.c:L1-L1618`).

### 1.1 32-Bit MMIO Access Bridge

Every register in `0xE000..0xEFFF` is a 32-bit little-endian word accessed via
`read32` / `write32` (`src/ms2131/reg32_port.c:L61-L98`). The 8051 core executes
byte `MOVX` accesses in ascending offset order (`+0, +1, +2, +3`); HID `0xB5`
reads in `0xE000..0xEFFF` also route through 32-bit aligned word reads
([hid-vendor-protocol.md](hid-vendor-protocol.md)).

### 1.2 Core Control, Bring-Up, and Soft Reset

`hdmi_rx_config` initializes the DWC controller after asserting `0xF061[1:0] = 1`
(`src/ms2131/hdmi_rx_config.c:L86-L114`,
`src/ms2131s/ms7200_drv_hdmi_rx.c:L419-L448`):

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xE000` | `0xE000` | `HDMI_SETUP_CTRL` | R/W | MEASURED | Bit 0 `HOT_PLUG_DETECT` (`MEASURED`: `0x00` HPD low while wedged -> `0x01` active lock); `hdmi_rx_controller_hpd_set` also drives `0xF063[3]` (`src/ms2131/hdmi_rx_hpd.c:L30-L47`, `src/ms2131s/ms7200_drv_hdmi_rx.c:L1297-L1304`) |
| `0xE080` | `0xE080` | `HDMI_MODE_RECOVER` | R/W | PROVEN | Init `0x30150020` (MS7200 SDK writes `0x30110000`) |
| `0xE084` | `0xE084` | `HDMI_ERROR_PROTECT` | R/W | PROVEN | Init `0x00003F18` (`UNVERIFIED`: individual bitfields) |
| `0xE090` | `0xE090` | `HDMI_SYNC_CTRL` | R/W | MEASURED | `[29:28]` HDCP data enable: 1 pass, 2 block (`MEASURED`: `0x10000014` locked; `src/ms2131/hdcp_data_enable.c:L34-L42`, `src/ms2131s/ms7200_drv_hdmi_rx.c:L520-L526`) |
| `0xE094` | `0xE094` | `HDMI_CKM_EVLTM` | R/W | MEASURED | Init `0x0112FFF0`: clock measure evaluation window (`MEASURED`: `0x0112FFF0` on MS2131S) |
| `0xE098` | `0xE098` | `HDMI_CKM_F` | R/W | MEASURED | Init `0xFFFF0800`: clock range 12..380 MHz at 24 MHz ref (`MEASURED`: `0xFFFF0800` on MS2131S) |
| `0xE0A8` | `0xE0A8` | `HDMI_DCM_CTRL` | R/W | PROVEN | `[5:2]` init 2: clear deep-color status after 2 frames |
| `0xE0B0` | `0xE0B0` | `HDMI_VM_CFG_CH_0_1` | R/W | MEASURED | Video mute fill for ch 0/1; bit 15 (`0x8000`) set for YCbCr 4:4:4 (`Y=2`) or 4:2:0 (`Y=3`; `MEASURED`: `0x00008000` on 4K60 Y420 vs `0x00000000` RGB) |
| `0xE0B4` | `0xE0B4` | `HDMI_VM_CFG_CH_2` | R/W | PROVEN | Video mute fill for ch 2; bit 15 (`0x8000`) set for YCbCr 4:2:2 (`Y=1`) or 4:4:4 (`Y=2`) |
| `0xE144` | `0xE144` | `MD_HCTRL2` | R/W | MEASURED | Init `0x0000223A`: horizontal mode detect thresholds |
| `0xE16C` | `0xE16C` | `MD_VTH` | R/W | MEASURED | Init `0x00000A92`: vertical mode detect thresholds |
| `0xE174` | `0xE174` | `MD_IL_CTRL` | R/W | MEASURED | `[31:24]` init `0x11`: interlace detect control |
| `0xE240` | `0xE240` | `AUD_FIFO_CTRL` | R/W | PROVEN | Bit 0 audio FIFO reset (set then clear); S `hdmi_rx_config` also sets bit 17 (`SUBPACKET_OVR_SPK_ALLOC_EN`, `src/ms2131s/ms7200_drv_hdmi_rx.c:L433`) |
| `0xE258` | `0xE258` | `AUD_MUTE_CTRL` | R/W | PROVEN | `[6:5]` init 0: automatic mute select disabled |
| `0xE260` | `0xE260` | `AUD_SAO_CTRL` | R/W | PROVEN | `[10:1]` init 0: I2S and S/PDIF output disables (0 = enabled) |
| `0xE27C` | `0xE27C` | `AUD_FIFO_STS` | R | MEASURED | `[4:0]` audio FIFO status flags (`MEASURED` P4: `0x06` during live 48 kHz HDMI PCM vs `0x00` silent/idle) |
| `0xE330` | `0xE330` | `PDEC_ACRM_CTRL` | R/W | PROVEN | `[4:2]` init 5: CTS change interrupt threshold |
| `0xE33C` | `0xE33C` | `PDEC_ERR_FILTER` | R/W | PROVEN | `[11:0]` init `0xFFF`: packet error filter mask |
| `0xE400` | `0xE400` | `CEAVID_CONFIG` | R/W | PROVEN | Bit 31 video FIFO reset; bit 1 toggled by `ceavid_bit1_apply` (`UNVERIFIED`: role); `[5:2]` odd/interlace/Vpol/Hpol in dead `input_timing_program` |
| `0xEFF0` | `0xEFF0` | `SW_RST` | W | MEASURED | Soft reset word; reads back 0 after write (`docs/notes/s-series-map.md`) |

`SW_RST` (`0xEFF0`) bit mask (`PROVEN`, `src/ms2131/video.h:L222-L227`,
`src/ms2131s/ms7200.c:L95-L101`):

- Bit 0 (`0x0001`): `HDMI_RX_CTRL_MAIN`
- Bit 1 (`0x0002`): `HDMI_RX_CTRL_MODET`
- Bit 2 (`0x0004`): `HDMI_RX_CTRL_HDMI`
- Bit 4 (`0x0010`): `HDMI_RX_CTRL_AUD` -- S `hdmirx_init` adds a trailing audio reset (`0x10UL`) that non-S omits.
- Bit 7 (`0x0080`): `HDMI_RX_CTRL_VID`
- Bit 8 (`0x0100`): `HDMI_RX_CTRL_HDCP`

System-register side writes around `hdmi_rx_config` (`UNVERIFIED`: hardware
roles, `docs/notes/register-naming.md`): `0xF061[1:0] = 1` before;
`0xF060[1:0] = 3` and `0xF065[3] = 1` after; `stream_start` sets `0xF061[2]`,
`0xF063[1]`, `0xF061[3]` (`src/ms2131/hdmi_input_regs.c:L44-L53`). `MEASURED`
(P6): `0xF024` (`SRC_DETECT`) reads `0x01` whenever an HDMI source 5 V cable is
plugged (including prior to RX HPD assertion) vs `0x00` unplugged across all 4
chips (`data/regs/ms213x-names.tsv:L113`).

`HDMI_VM_CFG_CH_0_1` (`0xE0B0`) and `HDMI_VM_CFG_CH_2` (`0xE0B4`) set the
AVMUTE black fill midpoint chroma (`0x8000`) per input color space (`PROVEN`,
`src/ms2131/hdmi_rx_phy.c:L1081-L1112`):

| Input Color Space (`Y`) | `HDMI_VM_CFG_CH_0_1` (`0xE0B0`) | `HDMI_VM_CFG_CH_2` (`0xE0B4`) |
|---|---|---|
| `0` (`HDMI_RGB`) | `0x0000` | `0x0000` |
| `1` (`HDMI_YCBCR422`) | `0x0000` | `0x8000` |
| `2` (`HDMI_YCBCR444`) | `0x8000` | `0x8000` |
| `3` (`HDMI_YUV420`) | `0x8000` | `0x0000` |

### 1.3 Clock and Mode Detection (`0xE09C`, `0xE0BC`, `0xE148..0xE19F`)

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xE09C` | `0xE09C` | `HDMI_CKM_RESULT` | R | MEASURED | Bit 17 `CLOCK_IN_RANGE`; `[15:0]` count in 24 MHz reference window (`MEASURED` P1: strictly 24 MHz on 48 MHz MS2131S) |
| `0xE0BC` | `0xE0BC` | `HDMI_STS` | R | MEASURED | `[31:28]` DCM color depth (4..7 -> 8/10/12/16 bpc); `[9:8]` sync polarity (`MEASURED` P9: `11` `+H+V` vs `00` `-H-V`) |
| `0xE148` | `0xE148` | `MD_HT0` | R | MEASURED | `[31:16]` (`0xE14A`) line period in 384 MHz (16 * 24 MHz) ticks (`MEASURED` P1 on 48 MHz MS2131S) |
| `0xE14C` | `0xE14C` | `MD_HT1` | R | MEASURED | `[31:16]` (`0xE14E`) `htotal` in pixels |
| `0xE15C` | `0xE15C` | `MD_VSC` | R | MEASURED | VSYNC width in **24 MHz** clocks (`MEASURED` P1; `data/regs/ms213x-names.tsv:L51`) |
| `0xE160` | `0xE160` | `MD_VTC` | R | MEASURED | 24-bit LE frame duration in 24 MHz clocks (`fps = 24000000 / val`; `MEASURED` P1 on 48 MHz MS2131S) |
| `0xE168` | `0xE168` | `MD_VAL` | R | MEASURED | `[15:0]` `vactive` lines |
| `0xE170` | `0xE170` | `MD_VTL` | R | MEASURED | `[15:0]` `vtotal` lines |
| `0xE180` | `0xE180` | `MD_STS` | R | MEASURED | `& 0x1107 == 0x1107` sync valid; bit 3 `ILACE` (1 = interlaced; `MEASURED`: `0x00007F07` on locked 1080p60) |
| `0xE184` | `0xE184` | `MD_HTIMING1` | R | MEASURED | `[15:0]` `hactive`, `[31:16]` `hblank` |
| `0xE188` | `0xE188` | `MD_HTIMING2` | R | MEASURED | `[15:0]` `hfront`, `[31:16]` `hsync` |
| `0xE18C` | `0xE18C` | `MD_VTIMING1` | R | MEASURED | `[15:0]` `vactive`, `[31:16]` `vblank` |
| `0xE190` | `0xE190` | `MD_VTIMING2` | R | MEASURED | `[15:0]` `vfront`, `[31:16]` `vsync` |
| `0xE194` | `0xE194` | `MD_VTIMING3` | R | MEASURED | `[15:0]` `vback` |
| `0xE198` | `0xE198` | `MD_HTIMING1_LL` | R | MEASURED | `[15:0]` `hactive`, `[31:16]` `hblank`; read by `measure_into` (`src/ms2131/hdmi_rx_phy.c:L627-L647`) |
| `0xE19C` | `0xE19C` | `MD_HTIMING2_LL` | R | MEASURED | `[15:0]` `hfront`, `[31:16]` `hsync`; matches `MD_HTIMING2` on 23/23 modes |
| `0xE408` | `0xE408` | `CEAVID_HCONFIG_LO` | R/W | PROVEN | `(hblank << 16) | hactive`; dead `input_timing_program` only |
| `0xE40C` | `0xE40C` | `CEAVID_HCONFIG_HI` | R/W | PROVEN | `(hfront << 16) | hsync`; dead `input_timing_program` only |
| `0xE410` | `0xE410` | `CEAVID_VCONFIG_LO` | R/W | PROVEN | `(vblank << 16) | vactive`; dead `input_timing_program` only |
| `0xE414` | `0xE414` | `CEAVID_VCONFIG_HI` | R/W | PROVEN | `(vfront << 16) | vsync`; dead `input_timing_program` only |

Timing formulas (`MEASURED` P1/P9, `PROVEN`, `src/ms2131/hdmi_rx_phy.c:L677-L689`,
`src/ms2131s/ms7200_drv_hdmi_rx.c:L1428-L1434`, `L1493-L1498`, `data/regs/ms213x-names.tsv:L49-L68`):

```text
f_TMDS (10 kHz)  = (HDMI_CKM_RESULT & 0xFFFF) * 2400 / 4095    (valid if bit 17 == 1)
hfreq  (Hz)      = 384000000 / (MD_HT0 >> 16)
vfreq  (Hz)      = 24000000 / (MD_VTC & 0xFFFFFF)
sync_polarity    = ((HDMI_STS >> 7) & 0x06) | ((~MD_STS >> 3) & 0x01)
  bit 0 = 1 progressive, 0 interlaced (PROVEN)
  bits 2:1 = V/H polarity from HDMI_STS[9:8] (MEASURED P9: 11=+H+V, 00=-H-V)
color_depth_code = ((HDMI_STS >> 28) & 0x0F) - 4   (if in 4..7 -> 0=8b, 1=10b, 2=12b, 3=16b)
```

`MEASURED` (P1 & P9 on live 48 MHz MS2131S, `SFR 0xFC = 0x01`,
`0xE2E0 = 0x00300034`, `0xF052 = 0x00EA`): ALL DWC HDMI RX measurement counters
stay strictly on the **24 MHz XTAL** (and **384 MHz = 16 * 24 MHz** for
`MD_HT0[31:16]`) across 6 active HDMI modes, with coherent porch readback (0
torn retries) including 3840x2160p60 YCbCr 4:2:0 horizontal doubling
(`MD_HTIMING1 = 1920 + 280`, `0xE0B0 = 0x00008000`, `AVI Y=3 -> h_mul=2`).
`HDMI_STS[9:8]` tracks `0b11` (`+H+V`) vs `0b00` (`-H-V`) across all tested
modes (MS2131S EDID DTD byte 17 for 2560x1440p60 is `0x18`, `-H-V`; asymmetric
`+H-V`/`-H+V` modes are absent from the default EDID, with bit 8 HSYNC / bit 9
VSYNC matching Synopsys DWC HDMI RX and `src/ms2131s/ms7200_drv_hdmi_rx.c:L1432`):

| HDMI Mode | `0xE09C` (`CKM_RESULT`) | TMDS (24 MHz) | `MD_HT0>>16` -> Hfreq (384 MHz) | `0xE15C` (`MD_VSC`) | `0xE160` (`MD_VTC`) -> Vfreq | `0xE0BC` (`HDMI_STS`) | Sync `[9:8]` |
|---|---|---|---|---|---|---|---|
| 3840x2160p60 (Y420) | `0x0003C5FF` (50687) | 297.07 MHz | 2844 -> 135.02 kHz | 1778 (10.00 ln) | 400009 -> 59.999 Hz | `0x0F004740` | `11` (`+H+V`) |
| 2560x1440p60 (RGB) | `0x0003A121` (41249) | 241.75 MHz | 4321 -> 88.87 kHz | 1350 (5.00 ln) | 400007 -> 59.999 Hz | `0x0F004440` | `00` (`-H-V`) |
| 1920x1080p60 (RGB) | `0x000362FF` (25343) | 148.53 MHz | 5689 -> 67.50 kHz | 1777 (5.00 ln) | 400009 -> 59.999 Hz | `0x0F004740` | `11` (`+H+V`) |
| 1024x768p60 (RGB) | `0x00032B55` (11093) | 65.01 MHz | 7940 -> 48.36 kHz | 2977 (6.00 ln) | 399983 -> 60.003 Hz | `0x0F004440` | `00` (`-H-V`) |
| 720x480p60 (RGB) | `0x00031205` (4613) | 27.04 MHz | 12190 -> 31.50 kHz | 4571 (6.00 ln) | 400010 -> 59.999 Hz | `0x0F004040` | `00` (`-H-V`) |
| 640x480p60 (RGB) | `0x000310CD` (4301) | 25.21 MHz | 12191 -> 31.50 kHz | 1524 (2.00 ln) | 400010 -> 59.999 Hz | `0x0F004440` | `00` (`-H-V`) |

`struct video_timing` (24 bytes, `src/ms2131/video.h:L22-L40`,
`src/ms2131s/video.h:L29-L47`) holds measured and programmed modes:
`polarity` (u8), `hactive`, `vactive`, `htotal`, `vtotal`, `pixclk` (10 kHz),
`vfreq` (0.01 Hz), `hoffset`, `voffset`, `hsyncwidth`, `vsyncwidth` (all u16).

### 1.4 Packet Decoder and InfoFrames (`0xE344..0xE3CC`)

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xE344` | `0xE344` | `PDEC_ASP_ERR` | R | PROVEN | Audio sub-packet error counter; `> 0x80` for 40 polls under HDCP triggers video reset |
| `0xE360` | `0xE360` | `PDEC_STS` | R | MEASURED | Bit 28 `DVIDET` (`hdmi_flag = !DVIDET`); `MEASURED` P4: `0x10000001` idle -> `0x00010001` active silent -> `0x00000001` active 48 kHz PCM -> `0x00210001` post-audio silent; companion `PDEC_AUD_STS (0xE364)` reads `0x00` / `0x81` (bit 7+0) / `0x01` |
| `0xE368` | `0xE368` | `PDEC_VSI_PAYLOAD0` | R | PROVEN | `[7:5]` `HDMI_Video_Format` (`1=4Kx2K, 2=3D`), `[15:8]` `HDMI_VIC` (1..4), `[23:20]` `3D_Structure` |
| `0xE380` | `0xE380` | `PDEC_GCP_AVMUTE` | R | MEASURED | Bit 1 `GCP_AVMUTE`; `[7:4]` `CD3:0` color depth (0 forces 8-bit; `MEASURED` P4: `0x00` idle, `0x01` active HDMI; `src/ms2131/gcp_avmute_sharpness.c:L32-L35`) |
| `0xE390` | `0xE390` | `PDEC_ACR_CTS` | R | MEASURED | `[19:0]` latched ACR `CTS` (`MEASURED` P4: 148500 on 1080p60 48 kHz PCM; stays latched/stale after audio stops) |
| `0xE394` | `0xE394` | `PDEC_ACR_N` | R | MEASURED | `[19:0]` latched ACR `N`; `fs = f_TMDS * N / (128 * CTS)` (`MEASURED` P4: 6144 on 48 kHz PCM; stays latched/stale after audio stops) |
| `0xE3A0` | `0xE3A0` | `PDEC_AVI_HB` | R | MEASURED | AVI header/PB5: `[27:24]` `PR`, `[29:28]` `CN`, `[31:30]` `YQ` (`MEASURED` P4: `0x00D70D02` 1080p60, `0x00A60D02` 4K60 Y420) |
| `0xE3A4` | `0xE3A4` | `PDEC_AVI_PB` | R | MEASURED | AVI PB1..PB4: `[1:0]` `S`, `[6:5]` `Y`, `[13:12]` `M`, `[15:14]` `C`, `[19:18]` `Q`, `[22:20]` `EC`, `[23]` `ITC`, `[30:24]` `VIC` (`MEASURED` P4: `0x10800800` 1080p60 RGB, `0x61808860` 4K60 Y420) |
| `0xE3C8` | `0xE3C8` | `PDEC_AIF_PB0` | R | MEASURED | Audio InfoFrame: `[2:0]` `CC`, `[9:8]` `SS`, `[12:10]` `SF`, `[31:24]` `CA` (`MEASURED` P4: `0x00000000` on CTA-861 PB1=0 source while `PDEC_AIF_HB 0xE3C4` flips `0x00710A01 -> 0x01710A01` when audio starts) |

`MEASURED` (P4 on live MS2131S):

| Link State | `0xE360` (`PDEC_STS`) | `0xE364` (`PDEC_AUD_STS`) | `0xE27C` (`AUD_FIFO_STS`) | `0xE390` (`ACR_CTS`) | `0xE394` (`ACR_N`) | `0xE3C4` (`AIF_HB`) |
|---|---|---|---|---|---|---|
| Idle unplugged | `0x10000001` | `0x00000000` | `0x00` | 0 | 0 | `0x00000000` |
| 4K60 Y420 silent | `0x00010001` | `0x00000000` | `0x00` | 0 | 0 | `0x00710A01` |
| 1080p60 RGB silent | `0x00010001` | `0x00000000` | `0x00` | 0 | 0 | `0x00710A01` |
| 1080p60 RGB + 48 kHz PCM | `0x00000001` | `0x00000081` | `0x06` | 148500 | 6144 | `0x01710A01` |
| Post-audio silent (640x480) | `0x00210001` | `0x00000001` | `0x00` | 148502 (stale) | 6144 (stale) | `0x01710A01` |

`MEASURED` (P4 stale-ACR erratum): Once audio stops, `PDEC_ACR_N` and
`PDEC_ACR_CTS` remain latched even across subsequent mode changes, whereas
`AUD_FIFO_STS` (`0xE27C`) clears to `0x00` and `PDEC_AUD_STS` (`0xE364`) clears
bit 7 (`0x81 -> 0x01`). Host tools must gate active HDMI audio rate calculation
on `(AUD_FIFO_STS & 0x1F) != 0 || (PDEC_AUD_STS & 0x80) != 0` to avoid decoding
stale ACR ratios into bogus rates on silent modes.

`struct hdmi_info` (21 bytes, `src/ms2131/video.h:L48-L91`,
`src/ms2131s/video.h:L55-L98`) stores decoded packet fields: `hdmi_flag`,
`vic`, `video_format`, `hdmi_vic`, `aspect_ratio`, `color_space`,
`color_depth`, `colorimetry`, `clk_rpt`, `scan_info`, `audio_mode`,
`audio_rate`, `audio_bits`, `audio_channels`, `audio_speaker_locations`,
`avi_it_content`, `avi_q_yq`, plus 3D/reserved fields.

Build difference in `hdmi_rx_controller_get_input_config`: `lib2027` forces
`color_space = HDMI_RGB` when `!hdmi_flag` (`PDEC_STS.DVIDET == 1`,
`src/ms2131/hdmi_rx_phy.c:L882-L890`, `docs/notes/colour-path-diff.md`).
`ms2131`, `b31s`, `b30s`, and `z6` read `PDEC_AVI_PB[6:5]` unconditionally.

Quirk (`PROVEN`): `pdec_get_audio_sample_packet` reads `XBYTE[0x0052..0x0054]`
(inherited MS7200 MISC offsets that land in low XDATA RAM on MS213x,
`src/ms2131/pdec_get_4Kx2K_vic.c:L46-L65`,
`src/ms2131s/ms7200_drv_hdmi_rx.c:L1581-L1596`).

### 1.5 Event File (Interrupt Status and Clear)

Four 32-bit status/W1C-clear register pairs sit at `0xEF80..0xEFE8` (`PROVEN`,
`src/ms2131/hdmi_rx_phy.c:L1115-L1205`,
`src/ms2131s/ms7200_drv_hdmi_rx.c:L1321-L1366`,
`src/ms2131s/ms7200_drv_hdmi_rx.c:L1601-L1642`):

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xEF80` | `0xEF80` | `PDEC_ISTS` | R | PROVEN | Packet decoder interrupt status |
| `0xEF88` | `0xEF88` | `PDEC_ICLR` | W1C | PROVEN | Packet decoder interrupt clear |
| `0xEFB0` | `0xEFB0` | `AFIFO_ISTS` | R | PROVEN | Audio FIFO interrupt status |
| `0xEFB8` | `0xEFB8` | `AFIFO_ICLR` | W1C | PROVEN | Audio FIFO interrupt clear |
| `0xEFC8` | `0xEFC8` | `MD_ISTS` | R | PROVEN | Mode detect status; masked by `MDT_VALID_ISTS = 0xFE6F` |
| `0xEFD0` | `0xEFD0` | `MD_ICLR` | W1C | PROVEN | Mode detect interrupt clear |
| `0xEFE0` | `0xEFE0` | `HDMI_ISTS` | R | MEASURED | HDMI/PHY status; `[30:28]` IREG done code (1 = done); reads `0x00040010` idle (`UNVERIFIED` idle bits) |
| `0xEFE8` | `0xEFE8` | `HDMI_ICLR` | W1C | PROVEN | HDMI/PHY interrupt clear (`0x70000000` acks IREG) |

### 1.6 HDMI 2.0 Character Error Detector (`0xE800..0xE828`)

Used during RX PHY bring-up and stability checks (`PROVEN`,
`src/ms2131/hdmi_rx_phy.c:L651-L672`, `src/ms2131/hdmi_rx_phy.c:L1045-L1065`,
`src/ms2131s/ms7200_drv_hdmi_rx.c:L1183-L1238`):

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xE800` | `0xE800` | `HDMI20_CONTROL` | R/W | PROVEN | `[11:8]` error detect enable, bit 12 clear mask, bit 14 clear swsel, bit 15 clear pulse |
| `0xE808` | `0xE808` | `SCDC_CONFIG` | R/W | PROVEN | Bit 0 set with `[11:8]` in `errdet_read_enable` |
| `0xE824` | `0xE824` | `SCDC_REGS1` | R | PROVEN | `[31:16]` ch 0 character error count; bit 31 (count bit 15) = valid |
| `0xE828` | `0xE828` | `SCDC_REGS2` | R | PROVEN | `[15:0]` ch 1, `[31:16]` ch 2 character error counts (bit 15 of each = valid) |

## 2. HDMI RX PHY Gen3, Analog EQ, and HDCP 1.x

### 2.1 PHY Gen3 Control and Indirect `IREG` Port (`0xE2C0..0xE2E4`)

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xE2C0` | `0xE2C0` | `SNPS_PHYG3_CTRL` | R/W | PROVEN | Written `0x52` before PHY programming, `0x50` after (`UNVERIFIED`: bit 1 exact meaning) |
| `0xE2C8` | `0xE2C8` | `IREG_INDEX` | R/W | PROVEN | 8-bit PHY register index |
| `0xE2CC` | `0xE2CC` | `IREG_WDATA` | W | PROVEN | 16-bit write data zero-extended to 32 bits |
| `0xE2D0` | `0xE2D0` | `IREG_RDATA` | R | MEASURED | 16-bit read data; reads `0x4440` after boot across all 4 parts |
| `0xE2D4` | `0xE2D4` | `IREG_CMD` | W | PROVEN | 1 = write, 2 = read (written last; reads back 0) |
| `0xE2E0` | `0xE2E0` | `I2CM_PHYG3_SS_CNTS` | R/W | MEASURED | `(cpu_mhz << 16) | (cpu_mhz * 11 / 10)`: `0x0018001A` at 24 MHz, `0x00300034` at 48 MHz |
| `0xE2E4` | `0xE2E4` | `PHY_MODE` | R/W | PROVEN | `[3:0]` active PHY EQ preset index |

`IREG` transaction protocol (`PROVEN`, `src/ms2131/hdmi_rx_phy.c:L411-L470`):

1. Clear `HDMI_ICLR = 0x70000000`.
2. Write `IREG_INDEX = reg`; for write, also `IREG_WDATA = val`.
3. Write `IREG_CMD = 1` (write) or `2` (read).
4. Poll `HDMI_ISTS[30:28]` up to 5000 `delay_units(1)` iterations until nonzero;
   value 1 (`IREG_DONE`) indicates success; write `HDMI_ICLR = 0x70000000`.
5. For read, fetch `IREG_RDATA & 0xFFFF`.

Indirect PHY registers programmed by `clock_rate_apply` / `rx_bringup`
(`PROVEN`, `src/ms2131/hdmi_rx_phy.c:L1018-L1044`,
`src/ms2131/hdmi_rx_phy.c:L1379-L1444`,
`src/ms2131s/ms7200_drv_hdmi_rx.c:L494-L519`,
`src/ms2131s/ms7200_drv_hdmi_rx.c:L1371-L1438`):

- `0x02` (`PHY_CMU_CONFIG`): `0x2260`
- `0x03` (`PHY_SYSTEM_CONFIG`): `[6:5]` color depth code (0..3)
- `0x08` (`PHY_MAIN_FSM_OVERRIDE2`): `0x20`
- `0x0D` (`PHY_OVL_PROT_CTRL`): bit 1 set (`|= 0x0002`)
- `0x27..0x2D` (`MPLL_PARAMETERS2..8`): `0x1394, 0x24DA, 0x1291, 0x324A, 0x0002, 0x0100, 0x0000`
- `0x31 / 0x51 / 0x71` (ch 0/1/2 EQ control 0, indexed by `PHY_MODE[3:0]`):
  - mode 0: `0x111F`
  - mode 1: `0x011F` (with toggle)
  - mode 2, 14: `0x211F`
  - mode 13: `0x001F`
  - mode 15: `0x411F` if `f_TMDS < 170 MHz`, else `0x211F`
- `0x32 / 0x52 / 0x72` (`PHY_EQCTRL1`): `[2:0] = 4` at init; `0x4445` if
  `f_TMDS > 200 MHz` else `0x4444` in `rx_bringup`.

`lib2027` adds `rx_phy_reinit` when repeated `phy_mode_step` retries fail to
clear character errors (`src/ms2131/hdmi_rx_phy.c:L476-L498`).

### 2.2 Analog RX Equalizer Tap Sweep (`0xF507..0xF5EA`)

The analog RX front-end sits at `0xF500..0xF5FF` (MS2109 `0xF9A0..0xF9DF`
relocated by `-0x3E0`, `docs/notes/register-naming.md`). Hardware roles of
individual bytes outside `RX_EQ_TAP` are `UNVERIFIED`.

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF5C0` | `0xF5C0` | - | R/W | INFERRED | Bit 0 strobe written before `delay_units(60)` wait and polled as ready verdict |
| `0xF5C1` | `0xF5C1` | `RX_EQ_TAP` | R/W | PROVEN | `[4:0]` analog EQ tap 0..31 (`src/ms2131/hdmi_rx_eq_train.c:L30-L89`) |
| `0xF5C2` | `0xF5C2` | - | R/W | UNVERIFIED | Fallback `0x20` (`rx_eq_defaults`; idle silicon dump reads `0x30`) |
| `0xF5C3` | `0xF5C3` | - | R/W | UNVERIFIED | `[3:0]` cleared to 0 in `rx_eq_defaults` |
| `0xF5CF` | `0xF5CF` | - | R/W | UNVERIFIED | Bit 7 reset pulse (`rx_reset_pulse`, 1 delay unit); `[3:0] = 2` in fallback; bit 5 driven by `f5ed_f5cf_enable` |
| `0xF5D6` | `0xF5D6` | - | R/W | UNVERIFIED | Written `0x03` in `rx_eq_defaults` |
| `0xF5E0` | `0xF5E0` | - | R/W | UNVERIFIED | `[6:4]` cleared in `rx_eq_defaults` |

`rx_eq_train` sweep algorithm (`PROVEN`, `src/ms2131/hdmi_rx_eq_train.c:L40-L89`,
`src/ms2131s/hdmi_rx_eq.c:L148-L248`):

1. Iterate `tap = 0..31`: write `RX_EQ_TAP[4:0] = tap`, pulse `0xF5CF[7]` for
   `delay_units(1)`, assert `0xF5C0[0]`, wait `delay_units(60)`, read
   `0xF5C0[0]` as pass/fail.
2. Find the longest contiguous circular run of passing taps (wrapping 31 -> 0).
3. Program the run midpoint `(best_start + best_len / 2) & 0x1F` and pulse
   `0xF5CF[7]`.
4. If no tap passes, `source_scan` falls back to `rx_eq_defaults` (tap 0,
   `0xF5C2 = 0x20`, `0xF5C3[3:0] = 0`, `0xF5D6 = 0x03`, `0xF5CF[3:0] = 2`,
   `0xF5E0[6:4] = 0`; `src/ms2131/hdmi_rx_eq.c:L79-L89`).

S-series `source_scan` (`src/ms2131s/hdmi_rx_eq.c:L67-L94`) absorbs the
`0xF015/0xF014/0xF003/0xF00B/hdmi_rx_setup/f5ed_f5cf_enable` bring-up preamble
directly inside `hdmi_rx_eq.c`.

### 2.3 HDCP 1.x Receiver (`0xE0C0..0xE0FC`)

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xE0C0` | `0xE0C0` | `HDCP_CTRL` | R/W | PROVEN | Bit 0 HDCP encryption enable |
| `0xE0CC` | `0xE0CC` | `HDCP_BKSV1` | W | PROVEN | 8-byte KSV window: `ksv[0]` at `+0` (`0xE0CC`), `ksv[4..1]` at `+4..+7` (`0xE0D0`) |
| `0xE0D8` | `0xE0D8` | `HDCP_KEY1` | W | MEASURED | Write-only 40 x 7-byte private key port (`+0` bits `[23:0]` = bytes 0..2, `+4` = bytes 3..6); reads `0x00` on silicon |
| `0xE0FC` | `0xE0FC` | `HDCP_STS` | R | PROVEN | Bit 9 HDCP encryption active status |

`hdmi_rx_controller_hdcp_init` writes `HDCP_BKSV1`, streams 40 x 56-bit keys
through `HDCP_KEY1`, and toggles `HDMI_SYNC_CTRL[29:28]`
(`src/ms2131/hdmi_rx_phy.c:L503-L533`,
`src/ms2131s/ms7200_drv_hdmi_rx.c:L968-L995`).

Variant strap and key-load behavior:

- `ms2131`, `lib2027`: `hdcp_strap_load` checks active-low `P2.1`
  (`strap_p2_1`); `ms2131` passes `(hdcp_ksv, hdcp_keys)` while `lib2027`
  passes `(0, 0)` to `hdcp_keys_set` (`PROVEN`,
  `src/ms2131/hdcp_strap.c:L27-L53`).
- `b31s`, `z6`: `hdcp_default_keys` checks active-low `P0.5` (`hdcp_strap`);
  when low, calls `hdcp_keys_set(0, 0)` (`PROVEN`,
  `src/ms2131s/uvc_uac_requests.c:L66-L78`).
- `b30s`: `hdcp_default_keys` checks active-low `P2.1` (`hdcp_strap`) instead
  of `P0.5` (`PROVEN`, `src/ms2130s/uvc_uac_requests.c:L64-L74`).
- `z6`: adds XDATA hardware register `aksv_3c18_reg` at `0x3C18`, cleared on RX
  bring-up/clock-loss and held high on AKSV (`PROVEN`,
  `src/ms2131s/hdmi_input.c:L18-L19`).

## 3. HDMI Loop-Out Transmitter (MS2131, MS2131S Only)

Present in `ms2131`, `lib2027`, `b31s`, and `z6`. Completely absent in `b30s`
(0 accesses to `0xFBxx`, `0xFD06`, `0xFDEx`; `docs/notes/s-series-map.md`).

### 3.1 MS7210 TX Shell (`0xFB00..0xFB7F`)

Banked at `0xFB00 + hdmi_bank * 0x100`; `hdmi_bank` is initialized to 0 and
never changed (`PROVEN`, `src/ms2131/hdmi_tx_ddc.c:L1-L760`,
`src/ms2131s/hdmi_tx_ddc.c:L18-L515`):

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xFB02` | `0xFB02` | `HD_TX_SHELL_STATUS` | R | PROVEN | Bit 0 downstream sink HPD (`hd_tx_shell_hpd`) |
| `0xFB03` | `0xFB03` | `HD_TX_SHELL_DVI` | R/W | PROVEN | Bit 0: 1 = DVI mode, 0 = HDMI mode (`!hdmi_flag`) |
| `0xFB05` | `0xFB05` | `HD_TX_SHELL_DC_DBG` | R/W | PROVEN | Bit 0 set by `hd_tx_shell_init` |
| `0xFB06` | `0xFB06` | `HD_TX_SHELL_SWRST` | R/W | PROVEN | `[2:1]` TX audio soft reset |
| `0xFB07` | `0xFB07` | `HD_TX_SHELL_AVMUTE` | R/W | MEASURED | Bit 1 video mute (1 = muted; `0x06` reset, `0x00` locked); bit 2 audio mute (`PROVEN` from SDK, `UNVERIFIED` on silicon) |
| `0xFB08` | `0xFB08` | `HD_TX_SHELL_MODE` | R/W | PROVEN | `[7:6]` color space (forced 0 if 4:2:2 + deep color); bit 2 deep-color enable; `[1:0]` color depth |
| `0xFB09` | `0xFB09` | `HD_TX_SHELL_INFO_VER` | W | PROVEN | InfoFrame version (`AVI=2, AIF=1, VSIF=1`) |
| `0xFB0A` | `0xFB0A` | `HD_TX_SHELL_INFO_TYPE` | W | PROVEN | InfoFrame type (`AVI=0x82, AIF=0x84, VSIF=0x81`) |
| `0xFB0B` | `0xFB0B` | `HD_TX_SHELL_INFO_LEN` | W | PROVEN | InfoFrame length (`AVI=13, AIF=10, VSIF=0x1B`) |
| `0xFB0D` | `0xFB0D` | `HD_TX_SHELL_INFO_PACK` | W | PROVEN | Sequential InfoFrame byte port: checksum first, then payload bytes |
| `0xFB0E` | `0xFB0E` | `HD_TX_SHELL_CTRL` | R/W | PROVEN | Bit 6 AVI InfoFrame enable; bit 5 Audio InfoFrame enable |
| `0xFB0F` | `0xFB0F` | `HD_TX_SHELL_CFG` | R/W | PROVEN | Bit 0 Vendor-Specific InfoFrame (VSIF) enable |
| `0xFB30` | `0xFB30` | `HD_TX_AUDIO_CFG` | R/W | PROVEN | Bit 0: 1 = S/PDIF, 0 = I2S |
| `0xFB31` | `0xFB31` | `HD_TX_AUDIO_RATE` | R/W | PROVEN | Bit 7 audio enable; `[6:0]` one-hot rate (`01=192k, 02=96k, 04=48k/44.1k, 08=176.4k, 10=88.2k, 40=32k`) |
| `0xFB32` | `0xFB32` | `HD_TX_AUDIO_CH_EN` | R/W | PROVEN | `[3:0]` channel mask: non-S `1/3/7/F` (2/4/6/8 ch); S `1` if `<=2 ch` else `0x0F` (`src/ms2131s/hdmi_tx_ddc.c:L1323-L1328`) |
| `0xFB35` | `0xFB35` | `HD_TX_AUDIO_CFG_I2S` | R/W | PROVEN | `[5:4]` sample length; always cleared to 0 due to inherited SDK constant condition |
| `0xFB70` | `0xFB70` | `HD_TX_SHELL_VOLUME_CFG0` | R/W | PROVEN | Bit 0 set by `hd_tx_shell_init` (S/PDIF format fix) |

InfoFrame differences across variants (`PROVEN`):

- **AVI InfoFrame (`0x82`)**: `lib2027` remaps PB4 VIC `64 -> 1`, `79 -> 4`,
  and `129 -> 16` (`129` is unreachable because `vic` is masked to 7 bits;
  `docs/notes/colour-path-diff.md`). All builds zero PB4 when `vic >= 64`
  (VESA cut-off).
- **Audio InfoFrame (`0x84`)**: Non-S writes `m->audio_channels` into PB1 and
  0 into PB2. S (`b31s`, `z6`) packs `CT[7:4] | CC[2:0]` into PB1 (`CC=0` if
  `audio_channels & 0x80`) and `SF[4:2] | SS[1:0]` into PB2 gated by bit 7 of
  `audio_rate` and `audio_bits` (`src/ms2131s/hdmi_tx_ddc.c:L364-L404`).
- **VSIF (`0x81`)**: 27-byte payload carrying IEEE OUI `03 0C 00` (HDMI
  Licensing), `video_format << 5`, and `hdmi_vic`.

### 3.2 Loop-Out CSC and TX Misc (`0xF03C..0xF03D`, `0xFD00..0xFD06`)

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xF03C` | `0xF03C` | `CSC_CTRL` | R/W | PROVEN | `[1:0]` input CS, `[3:2]` TX output CS (clamped to sink EDID YCC caps): `0=RGB, 1=YCbCr 4:4:4, 2=YCbCr 4:2:2` |
| `0xF03D` | `0xF03D` | `PIXEL_REP_CTRL` | R/W | PROVEN | `[7:4]` pixel repetition `PR`; bit 3 always set (`0x08`; `UNVERIFIED`: bit role) |
| `0xFD00` | `0xFD00` | `HD_TX_MISC_CLK` | R/W | PROVEN | Bits 2 and 0 (`0x05`) video/audio clock enables; cleared by `hd_tx_stop` (`UNVERIFIED`: bit assignment) |
| `0xFD01` | `0xFD01` | `HD_TX_MISC_RST` | R/W | PROVEN | `[1:0]` active-low video/audio reset (1 = released); bit 2 set for HBR audio (`UNVERIFIED`) |
| `0xFD02` | `0xFD02` | `HD_TX_MISC_ACLK` | R/W | PROVEN | `[1:0]` audio clock source: `0=I2S, 3=HBR, 1=DSD, 1=DST`; bit 4 set / bit 2 cleared at boot with `0xFD05[3:0]=0xF` |
| `0xFD06` | `0xFD06` | - | W | UNVERIFIED | Written `0x55` at TX bring-up |

`csc_config` (`src/ms2131/video_mode_apply.c:L32-L44`,
`src/ms2131s/hdmi_tx_ddc.c:L1353-L1364`) precedes `CSC_CTRL` with two enable
writes: non-S sets `0xF005[5]` and `0xF00D[5]`; S sets `0xF005[5]` and
`0xF00B[5]`. Note the MS7210 color-space encoding swaps 4:2:2 and 4:4:4
relative to CTA-861 `Y` (`csc_code`: `0->0, 1->2, 2->1`).

### 3.3 TX PHY Serial Master (`0xFDE0..0xFDEE`, `0xFD04`, `0xFD1C`, `0xFD20`)

The TX PHY is configured through a dedicated 16-bit I2C-like serial master
separate from the DDC engine (`PROVEN`, `src/ms2131/hdmi_tx_pll.c:L36-L49`,
`src/ms2131/hdmi_tx_ddc.c:L188-L410`, `src/ms2131s/hdmi_tx_ddc.c:L29-L46`):

| Non-S Addr | S Addr | Name | Access | Status | Description |
|---|---|---|---|---|---|
| `0xFD04` | `0xFD04` | `SERM_MODE` | R/W | PROVEN | `[1:0]` mode: `1=HOLD` (before PHY writes / `hd_tx_stop`), `0=RUN0` (+10 delay units), `2=RUN`; bit 3 cleared by `hd_tx_phy_init`; bit 2 set at bring-up |
| `0xFD1C` | `0xFD1C` | `SERM_STATUS` | R | PROVEN | `[1:0]` polled up to 5000 `delay_units(1)` until nonzero; 2 = `BUS_OK` |
| `0xFD1F` | `0xFD1F` | - | W | UNVERIFIED | Written `0x0F` at serial master init |
| `0xFD20` | `0xFD20` | `SERIAL_STATUS_ACK` | W | PROVEN | Shared W1C ack: `0x03` clears `SERM_STATUS`, `0x0C` clears `DDC_STATUS` |
| `0xFDE0` | `0xFDE0` | - | W | UNVERIFIED | Written `0x55` at serial master init |
| `0xFDE1` | `0xFDE1` | `SERM_REG` | W | PROVEN | Target 8-bit TX PHY register index |
| `0xFDE2` | `0xFDE2` | `SERM_ARG` | W | PROVEN | 16-bit BE write argument (`0xFDE2` high, `0xFDE3` low) |
| `0xFDE4` | `0xFDE4` | `SERM_RESULT` | R | PROVEN | 16-bit BE read result (`0xFDE4` high, `0xFDE5` low) |
| `0xFDE6` | `0xFDE6` | `SERM_GO` | W | PROVEN | `0x01` = read, `0x10` = write |
| `0xFDE9` | `0xFDE9` | `SERM_CTRL` | R/W | PROVEN | Bit 3 cleared before loading timing words |
| `0xFDEB` | `0xFDEB` | `SERM_TIMING_A` | W | PROVEN | 16-bit BE: 4.0 us (`tHIGH`) in CPU clock cycles |
| `0xFDED` | `0xFDED` | `SERM_TIMING_B` | W | PROVEN | 16-bit BE: 4.7 us (`tLOW`) in CPU clock cycles |

TX PHY setup sequence (`hdmi_mode_apply` -> `hd_tx_phy_init` ->
`serm_pll_program`):

1. `serial_master_mode_apply(0)` writes `SERM_MODE[1:0] = 1` (`HOLD`).
2. `hd_tx_phy_init` clears `SERM_MODE[3]` and writes four fixed PHY registers:
   `0x17 = 0x0006`, `0x0E = 0x018C`, `0x09 = 0x8039`, `0x19 = 0x0003`
   (`src/ms2131/hdmi_tx_pll.c:L40-L48`; local `band` split at 165 MHz is dead).
3. `serm_pll_program(clk)` programs PHY registers `0x06`, `0x10`, `0x15` across
   four octave bands (`PROVEN`; `clk` in 10 kHz units,
   `src/ms2131/hdmi_tx_ddc.c:L308-L384`,
   `src/ms2131s/hdmi_tx_ddc.c:L1003-L1070`):

| Band | TMDS Clock Range (`clk`) | Divider | Range | Band Index |
|---|---|---|---|---|
| 0 | `<= 46.25 MHz` (`<= 4625`) | 3 | 1 | 0 |
| 1 | `46.25..92.5 MHz` (`<= 9250`) | 2 | 2 | 1 |
| 2 | `92.5..185 MHz` (`< 18500`) | 1 | 2 | 2 |
| 3 | `>= 185 MHz` (`>= 18500`) | 0 | 1 | 3 |

4. `serial_master_mode_apply(1)` writes `SERM_MODE[1:0] = 0` (`RUN0`), waits
   `delay_units(10)`, then writes `SERM_MODE[1:0] = 2` (`RUN`).

`hd_tx_stop` (`src/ms2131/hdmi_input_regs.c:L59-L64`) clears
`HD_TX_MISC_CLK[2,0]`, asserts `HD_TX_MISC_RST[1:0] = 0`, and puts `SERM_MODE`
in `HOLD`. On downstream sink hotplug, `lib2027`, `b31s`, and `z6` re-apply TX
mode and unmute `HD_TX_SHELL_AVMUTE[2:1]`, and call `hd_tx_stop` + mute on sink
unplug; `ms2131` does not re-apply TX on sink hotplug
(`docs/notes/colour-path-diff.md`).

Note for `open-ms213x`: bracket 32-bit `0xE000..0xEFFF`
quartet accesses with `EA = 0` so `usb_isr` HID `0xB5` reads cannot split an
in-flight main-loop read or write.

## 4. Variant Matrix

| Feature | `ms2131` | `lib2027` | `b31s` | `b30s` | `z6` |
|---|---|---|---|---|---|
| `I2CM_PHYG3_SS_CNTS` (`0xE2E0`) | `0x0018001A` (24 MHz) | `0x0018001A` (24 MHz) | `0x00300034` (48 MHz) | `0x0018001A` (24 MHz) | `0x00300034` (48 MHz) |
| `AUD_FIFO_CTRL[17]` in `hdmi_rx_config` | No | No | Yes | Yes | Yes |
| `hdmirx_init` trailing `SW_RST` `0x10` | No | No | Yes | Yes | Yes |
| DVI forces `HDMI_RGB` (`!hdmi_flag`) | No | Yes | No | No | No |
| `rx_phy_reinit` retry path | No | Yes | No | No | No |
| HDCP default-key strap pin | `P2.1` (low) | `P2.1` (low) | `P0.5` (low) | `P2.1` (low) | `P0.5` (low) + `X:3C18` |
| HDMI TX loop-out (`0xFBxx`/`0xFDxx`) | Yes | Yes | Yes | Omitted | Yes |
| TX `csc_config` enable pair | `F005[5]`, `F00D[5]` | `F005[5]`, `F00D[5]` | `F005[5]`, `F00B[5]` | Omitted | `F005[5]`, `F00B[5]` |
| TX Audio InfoFrame PB1/PB2 pack | Legacy (PB2=0) | Legacy (PB2=0) | Full CT/CC/SF/SS | Omitted | Full CT/CC/SF/SS |
| TX `HD_TX_AUDIO_CH_EN` mask | `1/3/7/F` | `1/3/7/F` | `1` (`<=2ch`) / `0x0F` | Omitted | `1` (`<=2ch`) / `0x0F` |
| TX AVI VIC remap `64->1, 79->4` | No | Yes | No | Omitted | No |
| TX re-apply on sink hotplug | No | Yes | Yes | Omitted | Yes |

## 5. Do Not Hallucinate / Known Errata

- `CONTRADICTED`: `MD_VSC` (`0xE15C`) counts **24 MHz** clocks, NOT 120 MHz.
  23 measured modes prove `MD_VSC / (MD_VTC / vtotal) == vsync_lines`
  (`data/regs/ms213x-names.tsv:L51`).
- `CONTRADICTED`: `PDEC_AVI_HB` (`0xE3A0`) and `PDEC_AVI_PB` (`0xE3A4`) hold
  the received AVI InfoFrame, NOT audio channel status (`docs/notes/corrections.md`).
- `CONTRADICTED`: `0xF9A3` is NOT a TX PHY register (`z6` byte-scan false hit
  from `LCALL 0x8D90; MOV R1,A; INC DPTR`; `docs/notes/s-series-map.md`).
- `PROVEN`: `PDEC_STS` (`0xE360`) bit 28 is `DVIDET` (1 = DVI, 0 = HDMI).
- `MEASURED` (P1, P4, P6, P9 on live 48 MHz MS2131S):
  - HDMI RX counters (`0xE09C`, `0xE148`, `0xE15C`, `0xE160`) stay strictly on
    **24 MHz / 384 MHz** across 6 active modes (4K60 Y420 through 640x480p60).
  - `PDEC_ACR_N`/`PDEC_ACR_CTS` remain stale/latched after HDMI audio stops even
    across mode switches; gate active audio rate decoding on `PDEC_AUD_STS`
    (`0xE364`) bit 7 (`0x81` live vs `0x01`/`0x00` silent) and `AUD_FIFO_STS`
    (`0xE27C`, `0x06` live vs `0x00` silent).
  - `SRC_DETECT` (`0xF024`) reads `0x01` whenever 5 V HDMI source is plugged
    (even before RX HPD) vs `0x00` unplugged.
  - `HDMI_STS[9:8]` (`0xE0BC`) tracks `0b11` (`+H+V`) vs `0b00` (`-H-V`) across
    all 6 modes ([registers.md](registers.md)).
- `UNVERIFIED`: Idle `HDMI_ISTS` (`0xEFE0 = 0x00040010`) bit meanings and
  asymmetric `+H-V`/`-H+V` bit ordering of `HDMI_STS[9:8]` (not exposed in the
  default MS2131S EDID; bit 8 HSYNC / bit 9 VSYNC matches DWC HDMI RX and
  `src/ms2131s/ms7200_drv_hdmi_rx.c:L1432`).
