"""Build targets: one source tree, one image each.

ms2131      2023-12-16 flat MS2131 build
lib2027     MS2131 LIB V2.0.27 flat build
b31s        MS2131S banked build, rebuilt from src/ms2131s
b31s-cal    b31s image judged by tools/s8match against src/ms2131 calibration rows
b31s-cal27  b31s-cal with the lib2027 branch of src/ms2131 (D16)
b30s        MS2130S banked build, rebuilt from src/ms2130s
b30s-cal    b30s image judged by tools/s8match against src/ms2131s calibration rows
z6          MS2131S_ZNXC006 (Audio48K + Logo, V3b), rebuilt from src/ms2131s with MS2131S_ZNXC006
z6-cal      z6 image judged by tools/s8match against src/ms2131s calibration rows

Keys: img the carved code file (build/roms/<target>.code), its code at off (0 if absent), size
bytes; src, manifest; link the s8link files (targets/<target>); decomp the image's tables
(00-library.tsv, 00-index.tsv under targets/<target>/meta); define the DEFINE every C compile
gets; oracle the tool that judges a row (c51match or s8match, D11); names the register names
tools/regheader writes into src; flash the user-supplied reference flash file (roms/<target>.bin);
assets the extracted non-redistributable per-ROM asset directory (assets/<target>).
hdr is the flash container header (docs/notes/container-spec.md), the build parameters
tools/s8image does not take from the code: VID/PID 0xFFFF keep the compiled-in IDs; flags bit 7
= external SPI flash; stamp is the packaging time, YY MM DD HH, outside the header checksum;
video/audio override the product strings of the two USB interfaces, None leaves the slot blank.

Addresses: a bare 4 digit address is the flat MS2131 form; an S table writes C:, B0: or B1:
(D6). s8oracle prints D: for the window both banks hold alike, which is not Keil's D: (DATA).
A physical address indexes the S code: common 0x0000-0x7FFF, bank 0 0x8000-0xFFFF, bank 1
0x10000-0x17FFF. h386, window and slots read a banked link or image in that layout.

usage: target.py NAME     print the target as shell assignments (tools/c51match, tools/progress)
"""
import os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def wineprefix():
    return os.path.expanduser(os.environ.get('WINEPREFIX', '~/.wine'))


def keil_root():
    if os.environ.get('KEIL_ROOT'):
        return os.path.expanduser(os.environ['KEIL_ROOT'])
    if os.environ.get('KEIL_BIN'):
        return os.path.dirname(os.path.expanduser(os.environ['KEIL_BIN']).rstrip('/'))
    return os.path.join(wineprefix(), 'drive_c', 'Keil_v5', 'C51')


def keil_bin():
    if os.environ.get('KEIL_BIN'):
        return os.path.expanduser(os.environ['KEIL_BIN'])
    return os.path.join(keil_root(), 'BIN')


def keil_inc():
    return os.path.join(keil_root(), 'INC')


def keil_lib():
    return os.path.join(keil_root(), 'LIB')


def resolve_src(src_dir, rel):
    """Resolve a manifest source path: KEIL:<subpath> resolves under KEIL_ROOT."""
    if rel.startswith('KEIL:'):
        return os.path.normpath(os.path.join(keil_root(), rel[5:]))
    return os.path.normpath(os.path.join(src_dir, rel))


MS = dict(src='src/ms2131', names='data/regs/ms213x-names.tsv', oracle='c51match')
# ?C_INITSEG record runs in the image, owners from records 1-112 joined to the RAM map
CHAIN = ('USB_APP', 'VIDEO_MODE_TABLE', 'HDMI_INPUT', 'HOUSEKEEPING_AND_TIMER0', 'USB_GLOBALS',
         'FPS_SERVO_TIMER1', 'HDMI_RX_EQ', 'VIDEO_OUT_TIMING', 'AUDIO_CLOCK', 'IEC958_FS_CODE',
         'HDMI_TX_DDC', 'PIXEL_CLOCK_PLL', 'DWC3_GADGET', 'USB_EP0_CONTROL', 'VENDOR_CMD_CHANNEL',
         'UVC_UAC_REQUESTS')
B31S = dict(img='build/roms/b31s.code', off=0, size=0x18000,
            flash='roms/b31s.bin', assets='assets/b31s', decomp='targets/b31s/meta',
            oracle='s8match',
            # B0:FFD0-FFFF is the container's copy of C:7FD0-7FFF, which no LX51 or OHX51
            # output has: compared against FF, out of the ledger (D12)
            views=('C:0000-7FFF', 'B0:8000-FFFF', 'B1:8000-FFFF'), ff='B0:FFD0-FFFF',
            runtime=dict(STARTUP='C:0000-0002,C:001E-002C', INIT='C:002D-00AC',
                         L51_BANK='C:00F1-00FD,C:0100-0143'),
            inline4=(0x1937, 0x194E, 0x1968, 0x1982, 0x1BF0, 0x1C09),
            cases=(0x1AAA, 0x1AD0, 0x1AFD), initseg=0x1C64,
            hdr=dict(vid=0xFFFF, pid=0xFFFF, flags=0x80, reserved=b'\0\0\0',
                     stamp=(25, 7, 15, 11), video=None, audio=None))
B30S = dict(img='build/roms/b30s.code', off=0, size=0x18000,
            flash='roms/b30s.bin', assets='assets/b30s', decomp='targets/b30s/meta',
            oracle='s8match',
            views=('C:0000-7FFF', 'B0:8000-FFFF', 'B1:8000-FFFF'), ff='B0:FFD0-FFFF',
            runtime=dict(STARTUP='C:0000-0002,C:001E-002C', INIT='C:002D-00AC',
                         L51_BANK='C:00F1-00FD,C:0100-0143'),
            inline4=(0x1673, 0x168A, 0x16A4, 0x16BE, 0x1920, 0x1939),
            cases=(0x17DA, 0x1800, 0x182D), initseg=0x1994,
            hdr=dict(vid=0xFFFF, pid=0xFFFF, flags=0x80, reserved=b'\0\0\0',
                     stamp=(20, 25, 8, 26), video=None, audio=None))
Z6 = dict(img='build/roms/z6.code', off=0, size=0x18000,
          flash='roms/z6.bin', assets='assets/z6', osd='assets/z6/osd_logo.bin',
          decomp='targets/z6/meta', oracle='s8match',
          views=('C:0000-7FFF', 'B0:8000-FFFF', 'B1:8000-FFFF'), ff='B0:FFD0-FFFF',
          runtime=dict(STARTUP='C:0000-0002,C:001E-002C', INIT='C:002D-00AC',
                       L51_BANK='C:00F1-00FD,C:0100-0143'),
          inline4=(0x18B0, 0x18C7, 0x18E1, 0x18FB, 0x1B69, 0x1B82),
          cases=(0x1A23, 0x1A49, 0x1A76), initseg=0x1BDD,
          hdr=dict(vid=0xFFFF, pid=0xFFFF, flags=0x80, reserved=b'\0\0\0',
                   stamp=(20, 26, 5, 21), video=None, audio=None))

TARGETS = {
    'ms2131': dict(MS, img='build/roms/ms2131.code', size=63287,
                   manifest='src/ms2131/manifest.tsv', link='targets/ms2131',
                   decomp='targets/ms2131/meta', define='',
                   flash='roms/ms2131.bin', assets='assets/ms2131',
                   hdr=dict(vid=0xFFFF, pid=0xFFFF, flags=0x80, reserved=b'\0\0\0',
                            stamp=(23, 12, 18, 21), video='Hagibis', audio='Hagibis'),
                   inline4=(0x11FB, 0x1212, 0x122C, 0x1246, 0x14B4, 0x14CD),
                   cases=(0x136E, 0x1394, 0x13C1),
                   fixed={'?CO?MAIN': 0x001E, '?C?LIB_CODE': 0x0C5E, '?C?LDIV': 0xD250,
                          '?C_INITSEG': 0x2A59, '?CO?LUT_PAD_SPI_INIT': 0xF11E,
                          '?CO?AUDIO_SERIAL_PORT': 0xF31E, '?CO?HDCP_STRAP': 0xF486,
                          '?CO?PIXEL_CLOCK_PLL': 0xF5A3, '?CO?DWC3_GADGET': 0xF626,
                          '?CO?USB_UVC_STREAM': 0xF696, '?CO?SPI_NOR_FLASH': 0xF6CA,
                          '?CO?HDMI_INPUT': 0xF6F6, '?CO?USB_DEVICE_CTRL': 0xF71A,
                          '?CO?HDMI_RX_PHY': 0xF72E, '?CO?VIDEO_MODE_TABLE': 0xF736,
                          '?PR?USB_HOOK_NOP?MAIN': 0xF119},
                   initseg=0x2A59, chain=CHAIN, comain=0x001E),
    'lib2027': dict(MS, img='build/roms/lib2027.code', size=63958,
                    manifest='src/ms2131/manifest-lib2027.tsv', link='targets/lib2027',
                    decomp='targets/lib2027/meta', define='DEFINE(MS2131_LIB2027)',
                    flash='roms/lib2027.bin', assets='assets/lib2027',
                    hdr=dict(vid=0xFFFF, pid=0xFFFF, flags=0x80, reserved=b'\0\0\0',
                             stamp=(25, 12, 5, 13), video=None, audio=None),
                    inline4=(0x123E, 0x1255, 0x126F, 0x1289, 0x14F7, 0x1510),
                    cases=(0x13B1, 0x13D7, 0x1404),
                    fixed={'?CO?MAIN': 0x001E, '?C?LIB_CODE': 0x0C6E, '?C_INITSEG': 0x31AE},
                    initseg=0x31AE, comain=0x001E,
                    # i2c_half's record has a module of its own, after USB_GLOBALS's run
                    chain=CHAIN[:CHAIN.index('USB_GLOBALS') + 1] + ('I2C_HALF',)
                    + CHAIN[CHAIN.index('USB_GLOBALS') + 1:]),
    'b31s': dict(B31S, src='src/ms2131s', manifest='src/ms2131s/manifest.tsv',
                 place='targets/b31s/00-place.tsv', link='targets/b31s', define='',
                 names='data/regs/ms213xs-names.tsv', lx51='LX51_952.exe'),
    'b31s-cal': dict(B31S, src='src/ms2131', manifest='targets/b31s/meta/00-rows.tsv',
                     place='targets/b31s/meta/00-place.tsv', define=''),
    'b31s-cal27': dict(B31S, src='src/ms2131', manifest='targets/b31s/meta/00-rows.tsv',
                       place='targets/b31s/meta/00-place27.tsv', define='DEFINE(MS2131_LIB2027)'),
    'b30s': dict(B30S, src='src/ms2130s', manifest='src/ms2130s/manifest.tsv',
                 place='targets/b30s/00-place.tsv', link='targets/b30s', define='',
                 names='data/regs/ms213xs-names.tsv', lx51='LX51_952.exe'),
    'b30s-cal': dict(B30S, src='src/ms2131s', manifest='targets/b30s/meta/00-rows.tsv',
                     place='targets/b30s/meta/00-place.tsv', define=''),
    'z6': dict(Z6, src='src/ms2131s', manifest='src/ms2131s/manifest-z6.tsv',
               place='targets/z6/00-place.tsv', link='targets/z6',
               define='DEFINE(MS2131S_ZNXC006)',
               names='data/regs/ms213xs-names.tsv', lx51='LX51_952.exe'),
    'z6-cal': dict(Z6, src='src/ms2131s', manifest='targets/z6/meta/00-rows.tsv',
                   place='targets/z6/meta/00-place.tsv', define='',
                   names='data/regs/ms213xs-names.tsv', lx51='LX51_952.exe'),
}
# the verdicts of each oracle that assert byte identity (D5, D11); a line with diffs= never does
COUNTED = {'c51match': ('MATCH',), 's8match': ('EXACT', 'WEAK')}


def get(name):
    t = dict(TARGETS[name], name=name, counted=COUNTED[TARGETS[name]['oracle']])
    for k in ('img', 'manifest', 'link', 'decomp', 'flash', 'src', 'place', 'names', 'assets', 'osd'):
        if k in t and isinstance(t[k], str):
            t[k] = os.path.join(ROOT, t[k])
    return t


def image(t):
    if not os.path.isfile(t['img']):
        raise FileNotFoundError(
            "missing %s; place user-supplied ROMs in roms/ and run 'python3 tools/setup_roms.py'"
            % os.path.relpath(t['img'], ROOT)
        )
    off = t.get('off', 0)
    return open(t['img'], 'rb').read()[off:off + t['size']]


def parse_addr(s):
    """'C:1C64', 'B0:8000', 'B1:9F0A', 'D:DDD9' or a flat '2A59' -> (physical address, bank or
    None)"""
    r, _, v = s.strip().upper().rpartition(':')
    v = int(v, 16)
    return {'': (v, None), 'C': (v, None), 'D': (v, None), 'B0': (v, 0), 'B1': (v + 0x8000, 1)}[r]


def fmt_addr(p, window=False):
    """physical address -> 'C:', 'B0:' ('D:' in the window) or 'B1:' and four hex digits"""
    if p < 0x8000:
        return 'C:%04X' % p
    if p < 0x10000:
        return ('D:%04X' if window else 'B0:%04X') % p
    return 'B1:%04X' % (p - 0x8000)


def parse_ranges(s):
    """'C:1234-1240,B1:9000-9003' (s8match --bytes) or '-' -> the set of physical addresses"""
    out = set()
    for r in s.split(',') if s != '-' else []:
        a, b = r.split('-')
        p = parse_addr(a)[0]
        out.update(range(p, p + int(b, 16) - int(a.split(':')[-1], 16) + 1))
    return out


def h386(path):
    """OHX51 H386 file of a banked link -> physical image, 0x18000 bytes, FF where nothing is
    written: page 0 holds common and bank 0, page 1 bank 1 at 0x18000"""
    mem, base = bytearray(b'\xff' * 0x18000), 0
    for ln in open(path):
        ln = ln.strip()
        if not ln.startswith(':'):
            continue
        b = bytes.fromhex(ln[1:])
        n, a, t = b[0], b[1] << 8 | b[2], b[3]
        if t == 4:
            base = (b[4] << 8 | b[5]) << 16
        elif t == 0:
            for k in range(n):
                q = base + a + k
                if q < 0x10000:
                    mem[q] = b[4 + k]
                elif 0x18000 <= q < 0x20000:
                    mem[q - 0x8000] = b[4 + k]
    return bytes(mem)


def window(mem):
    """(lo, hi) physical bank 0 range, hi exclusive, of the common overflow both banks hold,
    else None: the longest run of bank 0 bytes equal to bank 1's, FF ends trimmed"""
    best, a = (0, 0), None
    for q in range(0x8000, 0x10001):
        if q < 0x10000 and mem[q] == mem[q + 0x8000]:
            a = q if a is None else a
        elif a is not None:
            best, a = max(best, (a, q), key=lambda x: x[1] - x[0]), None
    lo, hi = best
    while lo < hi and mem[lo] == 0xFF:
        lo += 1
    while hi > lo and mem[hi - 1] == 0xFF:
        hi -= 1
    return (lo, hi) if hi > lo else None


def slots(mem, at=0x0144):
    """interbank table: 5 byte entries MOV DPTR,#target and AJMP ?B_BANKn -> [(address, bank,
    target)]; the bank is the n of the switch entry's MOV 0FFH,#n (L51_BANK ?B_MODE 4), None
    if the entry has none; target 0 is a null slot"""
    out = []
    while mem[at] == 0x90 and mem[at + 3] & 0x1F == 0x01:
        sw = ((at + 5) & 0xF800) | (mem[at + 3] >> 5) << 8 | mem[at + 4]
        bank = next((mem[q + 2] for q in range(sw, sw + 0x20)
                     if mem[q:q + 2] == b'\x75\xff' and mem[q + 3] == 0x22), None)
        out.append((at, bank, mem[at + 1] << 8 | mem[at + 2]))
        at += 5
    return out


if __name__ == '__main__':
    t = get(sys.argv[1])
    for k in ('img', 'manifest', 'decomp', 'define', 'src', 'oracle', 'assets'):
        print("tgt_%s='%s'" % (k, t[k]))
    print("tgt_keil_root='%s'" % keil_root())
