"""Judge C51 functions against a packed, banked S image, with LX51's packing undone.

Image: physical offsets, common 0x0000-0x7FFF, bank 0 0x8000-0xFFFF, bank 1 0x10000-0x17FFF,
printed C:, B0:, B1:, and D: for the window both banks hold alike (common code past 0x8000).
Listing: C51 OBJECTADVANCED with CODE SYMBOLS. It has no byte column and generic CALL, JMP, xJMP
and xJcc whose width the linker picks; every other instruction is assembled into a template.
judge() walks one listing function and the image together (Matcher). place() places a whole
tree of functions; Tree holds the others' placements and link bindings for check().
compile_c() compiles with tools/c51, cached by the include closure of the source.
Targets (image, sources, rows, place table) come from work/scripts/target.py, those whose oracle
is s8match. Library: 00-library.tsv in the target's decomp directory, routine addresses and the
bytes a ledger leaves out.
"""
import collections, copy, functools, hashlib, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.append(ROOT + '/tools/lib')      # last: avoids shadowing stdlib
from mcs51dis import LEN   # noqa: E402
import target   # noqa: E402

TARGETS = sorted(n for n, t in target.TARGETS.items() if t.get('oracle') == 's8match')
CACHE = ROOT + '/build/s8match'
AJMP = {0x01, 0x21, 0x41, 0x61, 0x81, 0xA1, 0xC1, 0xE1}
ACALL = {x + 0x10 for x in AJMP}
UJMP = AJMP | {0x02, 0x80}
CALLS = ACALL | {0x12}
INVJ = {0x60: 0x70, 0x70: 0x60, 0x40: 0x50, 0x50: 0x40, 0x20: 0x30, 0x30: 0x20}
REL2 = {0x40, 0x50, 0x60, 0x70, 0x80} | set(range(0xD8, 0xE0))
REL3 = {0x10, 0x20, 0x30, 0xB4, 0xB5, 0xB6, 0xB7, 0xD5} | set(range(0xB8, 0xC0))
SWITCH = [0x0100, 0x0111, 0x0122, 0x0133]           # L51_BANK ?B_SWITCH0..3
# runtime routines with inline data after the call: switch records of n bytes, or 4 constant bytes
INLINE = {'?C?CCASE': 3, '?C?ICASE': 4, '?C?LCASE': 6, '?C?LSTKXDATA': 0, '?C?LSTKPTR': 0,
          '?C?LSTKOPTR': 0, '?C?LSTKIDATA': 0, '?C?LSTKPDATA': 0}
# MS2131 -> S register relocations, note 97 section 5
RELOC = [(0xF100, 0xF16F, 0x600), (0xF6B0, 0xF6EA, 0x5D0), (0xF800, 0xF827, 0x600),
         (0xF0A0, 0xF0A5, -0x1E1C), (0xD040, 0xD063, 0x2820)]
MAXSTEP, SEARCHSTEP, MAXDEPTH, PREFIX_MAX, MIN_EVIDENCE = 400000, 30000, 10, 16, 3
FALLIN_MAX = 3      # tail calls LX51 turned into running on, one into the next


def tsv(path):
    lines = [ln.rstrip('\n').split('\t') for ln in open(path) if not ln.startswith('#')]
    return [dict(zip(lines[0], x)) for x in lines[1:]]


def reloc16(a, b):
    return any(lo <= a <= hi and a + d == b for lo, hi, d in RELOC)


# ---------------------------------------------------------------- image
class Ins:
    __slots__ = ('n', 'b', 'op', 't', 'tl', 'ctx')


class Img:
    def __init__(self, name):
        t = target.get(name)
        self.target, self.dir, self.src, self.define = name, t['decomp'], t['src'], t['define']
        self.manifest, self.place, self.assets = t['manifest'], t['place'], t['assets']
        d = self.code = target.image(t)
        self.mirror, i = [], 0
        while i < 0x8000:
            if d[0x8000 + i] == d[0x10000 + i] != 0xFF:
                j = i
                while j < 0x8000 and d[0x8000 + j] == d[0x10000 + j]:
                    j += 1
                k = j
                while k > i and d[0x8000 + k - 1] == 0xFF:
                    k -= 1
                if k - i >= 64:
                    self.mirror.append((0x8000 + i, 0x8000 + k))
                i = j
            else:
                i += 1
        self.thunks, i = {}, 0x0144          # interbank table entry -> callee
        while d[i] == 0x90 and d[i + 3] == 0x21 and (0x100 | d[i + 4]) in SWITCH:
            self.thunks[i] = self.phys((d[i + 1] << 8) | d[i + 2], SWITCH.index(0x100 | d[i + 4]))
            i += 5
        self.thunk_end = i
        lib = tsv(self.dir + '/00-library.tsv')
        self.lib = {self.parse_addr(r['addr'])[0]: r['name'] for r in lib}
        self.libaddr = {n: a for a, n in self.lib.items()}
        self.libu = {n.upper(): a for n, a in self.libaddr.items()}       # C names: _abs is _ABS
        self.libbytes = {self.parse_addr(r['addr'])[0] + i for r in lib for i in range(int(r['size']))}
        self.calls, self.jumps = descend(self)
        self.targets = set(self.calls) | set(self.jumps) | set(self.thunks.values())
        self.entries = sorted(x for x in self.targets
                              if x not in self.lib and not 0x100 <= x < self.thunk_end)

    def compile(self, src, dirs, regfile=None):
        """compile_c with a row's manifest directives and the target's define"""
        inc = [self.assets] if os.path.isdir(self.assets) else []
        return compile_c(src, s_directives(dirs) + ([self.define] if self.define else []), CACHE, regfile, inc)

    def libname(self, name):
        """the library address of a runtime routine or library function name, else None"""
        return self.libu.get(name.upper())

    def in_mirror(self, t):
        return any(lo <= t < hi for lo, hi in self.mirror)

    def bank_of(self, p):
        if 0x8000 <= p < 0x10000:
            return None if self.in_mirror(p) else 0
        return 1 if p >= 0x10000 else None

    def phys(self, t, ctx):
        if t < 0x8000 or self.in_mirror(t):
            return t
        return 0x8000 * ((ctx or 0) + 1) + (t - 0x8000)

    def name(self, p):
        return target.fmt_addr(p, self.in_mirror(p))

    def parse_addr(self, s):
        """a banked address (D6); the flat form names no S address"""
        if ':' not in s:
            raise ValueError(s)
        return target.parse_addr(s)

    def dec(self, p, ctx):
        """the instruction at phys p, executing with bank ctx (for common and window code)"""
        i = Ins()
        op = self.code[p]
        i.n, i.op, i.b = LEN[op], op, self.code[p:p + LEN[op]]
        i.ctx = ctx if self.bank_of(p) is None else self.bank_of(p)
        la = p if p < 0x10000 else p - 0x8000
        t = None
        if op in (0x02, 0x12):
            t = (i.b[1] << 8) | i.b[2]
        elif op in AJMP or op in ACALL:
            t = ((la + 2) & 0xF800) | ((op >> 5) << 8) | i.b[1]
        elif op in REL2:
            t = (la + 2 + (i.b[1] ^ 0x80) - 0x80) & 0xFFFF
        elif op in REL3:
            t = (la + 3 + (i.b[2] ^ 0x80) - 0x80) & 0xFFFF
        i.tl, i.t = t, None if t is None else self.phys(t, i.ctx)
        return i

    def resolve_call(self, i):
        """(callee, through the interbank table) of a call or jump"""
        if i.tl is not None and 0x0144 <= i.tl < self.thunk_end and (i.tl - 0x0144) % 5 == 0:
            return self.thunks[i.tl], True
        return i.t, False

    def stubs(self, t):
        """t and the addresses its jump stubs lead to"""
        out = [t]
        for _ in range(4):
            x = self.dec(t, self.bank_of(t))
            if x.op not in UJMP:
                break
            t = self.resolve_call(x)[0]
            out.append(t)
        return out

    def lands(self, t, a):
        """t reaches a directly or through jump stubs"""
        return a in self.stubs(t)


def descend(I):
    """call and jump targets (phys -> sites) by recursive descent from the reset and IRQ vectors"""
    c = I.code
    regions = [0, 0x8000] + [x for m in I.mirror for x in m] + [0x10000] \
        + [x + 0x8000 for m in I.mirror for x in m] + [0x18000]
    ends = {}
    for lo, hi in zip(regions, regions[1:]):
        e = hi
        while e > lo and c[e - 1] == 0xFF:
            e -= 1
        ends[lo] = (hi, e)

    def rend(p):
        return next(e for lo, (hi, e) in ends.items() if lo <= p < hi)

    inline = {I.libaddr[n]: k for n, k in INLINE.items() if n in I.libaddr}
    calls, jumps = collections.defaultdict(set), collections.defaultdict(set)
    ins, owner, pend = set(), bytearray(len(c)), []
    work = [0] + [v for v in (3, 0xB, 0x13, 0x1B, 0x23, 0x2B) if c[v] == 0x02]

    def target(x, p):
        """phys target, or None for common code naming a bank address without a thunk"""
        if x.tl < 0x8000 or I.in_mirror(x.tl) or I.bank_of(p) is not None:
            return I.phys(x.tl, I.bank_of(p))
        pend.append((p, x.tl))
        return None

    def push(t, p, d):
        if t is not None and t < len(c):
            d[t].add(p)
            work.append(t)

    while work:
        p = work.pop()
        while p < len(c) and p not in ins and p < rend(p) and not any(owner[p:p + LEN[c[p]]]):
            x = I.dec(p, I.bank_of(p))
            ins.add(p)
            owner[p:p + x.n] = b'\1' * x.n
            nxt = p + x.n
            if x.op in CALLS or x.op in UJMP:
                if x.tl in I.thunks:
                    push(I.thunks[x.tl], p, calls)      # tail calls through the table too
                elif x.tl not in SWITCH:
                    push(target(x, p), p, calls if x.op in CALLS else jumps)
                if x.op in UJMP:
                    break
                k = inline.get(x.t)
                if k == 0:
                    owner[nxt:nxt + 4] = b'\2' * 4
                    p = nxt + 4
                    continue
                if k:
                    q = nxt
                    while True:
                        a = (c[q] << 8) | c[q + 1]
                        d = (c[q + 2] << 8) | c[q + 3] if a == 0 else a
                        bk = I.bank_of(p)
                        push(I.phys(d, bk) if d >= 0x8000 and bk is not None else d, p, jumps)
                        q += 4 if a == 0 else k
                        if a == 0:
                            break
                    owner[nxt:q] = b'\2' * (q - nxt)
                    break
            elif x.op in REL2 or x.op in REL3:
                push(target(x, p), p, jumps)
            elif x.op in (0x22, 0x32):
                break
            elif x.op == 0x73:
                # JMP @A+DPTR: the table of LJMP / AJMP entries at the last MOV DPTR,# before it
                dp = next((a for a in sorted((a for a in ins if p - 24 <= a < p), reverse=True)
                           if c[a] == 0x90), None)
                if dp is not None:
                    tb = (c[dp + 1] << 8) | c[dp + 2]
                    q = tp = I.phys(tb, I.bank_of(p)) if tb >= 0x8000 and I.bank_of(p) is not None else tb
                    lim, n = None, 0
                    while (lim is None or q < lim) and (c[q] == 0x02 or c[q] in AJMP) and n <= 300:
                        y, n = I.dec(q, I.bank_of(q)), n + 1
                        work.append(q)
                        jumps[q].add(p)
                        if y.t > tp and (lim is None or y.t < lim):
                            lim = y.t
                        q += y.n
                break
            p = nxt
        if not work:
            # common code calling into a bank without a thunk: legal when all callers of the
            # function holding it run in one bank
            for src, tl in pend:
                ent = max((e for e in calls if e <= src), default=None)
                bks = {I.bank_of(x) for x in calls.get(ent, ())}
                if len(bks) == 1 and None not in bks:
                    t = I.phys(tl, bks.pop())
                    calls[t].add(src)
                    work.append(t)
            pend = []
    return calls, jumps


# ---------------------------------------------------------------- listing
LINE = re.compile(r'^\s{10,}(?P<flag>[RE])?\s+(?P<mn>[A-Za-z]+)\b[ \t]*(?P<ops>.*?)\s*$')
LABEL = re.compile(r'^\s+(?P<lab>[?A-Za-z_][?\w]*):\s*$')
FBEG = re.compile(r'^\s*; FUNCTION (\S+) \(BEGIN\)')
FEND = re.compile(r'^\s*; FUNCTION (\S+) \(END\)')
SYMROW = re.compile(r'^(\s*)([?\w]+)[ .]*\s+(PUBLIC|STATIC|EXTERN|AUTO|PARAM|SFR16|SFR|SBIT|ABSBIT|NUMBER|'
                    r'LABEL|MEMBER|TYPEDEF|\* TAG \*|\* REG \*)\s+(\S+)\s+(\S+)\s+(\S+)')
SFR = {'ACC': 0xE0, 'B': 0xF0, 'PSW': 0xD0, 'SP': 0x81, 'DPL': 0x82, 'DPH': 0x83, 'P0': 0x80,
       'P1': 0x90, 'P2': 0xA0, 'P3': 0xB0, 'IE': 0xA8, 'IP': 0xB8, 'TCON': 0x88, 'TMOD': 0x89,
       'TL0': 0x8A, 'TL1': 0x8B, 'TH0': 0x8C, 'TH1': 0x8D, 'PCON': 0x87, 'SCON': 0x98, 'SBUF': 0x99}
SBITS = {'CY': 0xD7, 'AC': 0xD6, 'F0': 0xD5, 'RS1': 0xD4, 'RS0': 0xD3, 'OV': 0xD2, 'P': 0xD0,
         'EA': 0xAF, 'ET1': 0xAB, 'EX1': 0xAA, 'ET0': 0xA9, 'EX0': 0xA8, 'TR1': 0x8E, 'TR0': 0x8C,
         'TF1': 0x8F, 'TF0': 0x8D, 'IT0': 0x88, 'IT1': 0x8A, 'IE0': 0x89, 'IE1': 0x8B}
SPACE = {'XDATA': 'XD', 'DATA': 'DT', 'IDATA': 'ID', 'PDATA': 'PD', 'CODE': 'CO'}
REG = ['R%d' % i for i in range(8)]


def num(s):
    m = re.match(r'^([0-9][0-9A-Fa-f]*)H$', s) or re.match(r'^(\d+)$', s)
    if m:
        return int(m.group(1), 16 if s.endswith('H') else 10)
    m = re.match(r'^([01]+)B$', s)
    return int(m.group(1), 2) if m else None


class Items(list):
    """one function's listing items; unit: every function of its listing by name, so a tail
    call can try its callee's own listing (Matcher.runs_into). A copy shares the unit."""
    unit = {}

    def __deepcopy__(self, memo):
        c = Items(copy.deepcopy(list(self), memo))
        c.unit = self.unit
        return c


class Listing:
    """One compiled module: functions as item lists. Each data operand names a link symbol:
    the module segment ?XD?MOD (file level variables), a function's own segment ?XD?_FN?MOD
    (its locals), or an external name. Offsets inside a segment come from the SYMBOLS table,
    so one function's locals, and one module's variables, share one base. A symbol also binds
    the name other modules use for it: a PUBLIC variable its own name, a function's locals in
    the model's space ?FN?BYTE (?FN?BIT for bits), the callers' key for its parameters. A symbol
    in a line without the R / E flag is absolute (_at_): its SYMBOLS address is compared as a
    constant."""

    def __init__(self, path):
        text = open(path, errors='replace').read()
        self.mod = re.match(r'\s*C51 COMPILER V\S+\s+(\S+)', text).group(1)
        inv = re.search(r'COMPILER INVOKED BY:(.*(?:\n\s+-.*)*)', text)
        inv = re.sub(r'\n\s+-', '', inv.group(1)) if inv else ''
        self.space = next((sp for m, sp in (('LARGE', 'XD'), ('COMPACT', 'PD')) if re.search(r'\b%s\b' % m, inv)), 'DT')
        self.sfr, self.bits, self.top, self.loc = dict(SFR), dict(SBITS), {}, collections.defaultdict(dict)
        self.symtab(path)
        self.funcs = self.parse(path)

    def symtab(self, path):
        on, cur = False, None
        for line in open(path, errors='replace'):
            if line.startswith('NAME ') and 'CLASS' in line:
                on = True
            elif on and line.startswith('MODULE INFORMATION'):
                break
            m = SYMROW.match(line) if on else None
            if not m:
                continue
            ind, name, cls, sp, ty, off = m.groups()
            o = int(off[:-1], 16) if off.endswith('H') else None
            space = 'BI' if ty == 'BIT' else SPACE.get(sp)
            if not ind:
                cur = name if ty == 'PROC' else None
                if cls in ('SFR', 'SFR16'):
                    self.sfr[name.upper()] = o
                elif cls in ('SBIT', 'ABSBIT'):
                    self.bits[name.upper()] = o
                elif cls in ('PUBLIC', 'STATIC') and ty != 'PROC' and space and o is not None:
                    self.top[name] = ('?%s?%s' % (space, self.mod), o, ((name, 0),) if cls == 'PUBLIC' else ())
            elif cur and space and o is not None and cls in ('AUTO', 'PARAM', 'STATIC'):
                seg = self.mod if cls == 'STATIC' else '%s?%s' % (cur.upper(), self.mod)
                alt = ((('?%s?BIT' if space == 'BI' else '?%s?BYTE') % cur, o),) \
                    if cls != 'STATIC' and space in ('BI', self.space) else ()
                self.loc[cur][name] = ('?%s?%s' % (space, seg), o, alt)

    def expr(self, s, fn, flag):
        """-> ('abs', value) or ('sym', (key, offset, part, alts)); part HIGH / LOW of key + offset,
        alts the other keys of the same symbol as (key, offset)"""
        s, part = s.strip(), None
        m = re.match(r'^(HIGH|LOW)\s*\(?\s*(.*?)\s*\)?$', s)
        if m:
            part, s = m.group(1), m.group(2)
        name, off = None, 0
        for sg, t in re.findall(r'([+-]?)\s*([?\w]+)', s):
            v = num(t)
            if v is None and name is not None:
                return 'sym', (name + '|' + t, off, part, ())
            if v is None:
                name = t
            else:
                off += -v if sg == '-' else v
        alts = ()
        if name is not None:
            seg = self.loc[fn].get(name) or self.top.get(name)
            if seg and not flag:
                off, name = off + seg[1], None            # _at_ object
            elif seg:
                alts = tuple((a, d + off) for a, d in seg[2])
                name, off = seg[0], off + seg[1]
        if name is None:
            return 'abs', (off >> 8) & 0xFF if part == 'HIGH' else off & 0xFF if part == 'LOW' else off
        return 'sym', (name, off, part, alts)

    def field(self, s, kind, fn, flag):
        s = s.strip()
        u = s.upper().lstrip('/')
        if kind == 'dir':
            m = re.match(r'^AR([0-7])$', u)
            if m:
                return 'abs', int(m.group(1)), 'dir'
            if u in self.sfr:
                return 'abs', self.sfr[u], 'dir'
        if kind == 'bit':
            s = s.lstrip('/')
            if u in self.bits:
                return 'abs', self.bits[u], 'bit'
            m = re.match(r'^(\w+)\.([0-7])$', u)
            if m and (m.group(1) in self.sfr or num(m.group(1)) is not None):
                return 'abs', self.sfr.get(m.group(1), num(m.group(1))) + int(m.group(2)), 'bit'
            if num(u) is not None:
                return 'abs', num(u), 'bit'
        e = self.expr(s.lstrip('#'), fn, flag)
        return (e[0], e[1] & 0xFF if e[0] == 'abs' and kind == 'imm8' else e[1], kind)

    def asm(self, mn, o, fn, flag):
        """-> template fields of one instruction, or None (generic branch)"""
        u = [x.upper() for x in o]
        F = lambda b: ('fix', b)
        D = lambda x: self.field(x, 'dir', fn, flag)
        B = lambda x: self.field(x, 'bit', fn, flag)
        I8 = lambda x: self.field(x, 'imm8', fn, flag)
        rn = lambda x: x in REG
        ri = lambda x: x in ('@R0', '@R1')
        if mn in ('NOP', 'RET', 'RETI'):
            return [F({'NOP': 0, 'RET': 0x22, 'RETI': 0x32}[mn])]
        if mn in ('RR', 'RRC', 'RL', 'RLC', 'SWAP', 'DA') and u == ['A']:
            return [F({'RR': 0x03, 'RRC': 0x13, 'RL': 0x23, 'RLC': 0x33, 'SWAP': 0xC4, 'DA': 0xD4}[mn])]
        if mn in ('MUL', 'DIV') and u == ['AB']:
            return [F(0xA4 if mn == 'MUL' else 0x84)]
        if mn in ('INC', 'DEC'):
            b = 0x00 if mn == 'INC' else 0x10
            x = u[0]
            if x == 'A':
                return [F(b + 4)]
            if x == 'DPTR' and mn == 'INC':
                return [F(0xA3)]
            if ri(x):
                return [F(b + 6 + int(x[2]))]
            if rn(x):
                return [F(b + 8 + int(x[1]))]
            return [F(b + 5), D(o[0])]
        if mn in ('ADD', 'ADDC', 'SUBB', 'ORL', 'ANL', 'XRL'):
            b = {'ADD': 0x20, 'ADDC': 0x30, 'SUBB': 0x90, 'ORL': 0x40, 'ANL': 0x50, 'XRL': 0x60}[mn]
            if u[0] == 'A':
                y = u[1]
                if y.startswith('#'):
                    return [F(b + 4), I8(o[1])]
                if ri(y):
                    return [F(b + 6 + int(y[2]))]
                if rn(y):
                    return [F(b + 8 + int(y[1]))]
                return [F(b + 5), D(o[1])]
            if u[0] == 'C' and mn in ('ORL', 'ANL'):
                if u[1].startswith('/'):
                    return [F(0xA0 if mn == 'ORL' else 0xB0), B(o[1])]
                return [F(0x72 if mn == 'ORL' else 0x82), B(o[1])]
            if u[1] == 'A':
                return [F(b + 2), D(o[0])]
            if u[1].startswith('#'):
                return [F(b + 3), D(o[0]), I8(o[1])]
        if mn == 'MOV':
            x, y = u[0], u[1]
            if x == 'A':
                if y.startswith('#'):
                    return [F(0x74), I8(o[1])]
                if ri(y):
                    return [F(0xE6 + int(y[2]))]
                if rn(y):
                    return [F(0xE8 + int(y[1]))]
                return [F(0xE5), D(o[1])]
            if x == 'DPTR' and y.startswith('#'):
                e = self.expr(o[1].strip().lstrip('#'), fn, flag)
                if e[0] == 'abs':
                    return [F(0x90), ('abs', (e[1] >> 8) & 0xFF, 'imm16hi'), ('abs', e[1] & 0xFF, 'imm16lo')]
                return [F(0x90), ('sym', e[1], 'imm16hi'), ('sym', e[1], 'imm16lo')]
            if x == 'C':
                return [F(0xA2), B(o[1])]
            if y == 'C':
                return [F(0x92), B(o[0])]
            if ri(x):
                if y == 'A':
                    return [F(0xF6 + int(x[2]))]
                if y.startswith('#'):
                    return [F(0x76 + int(x[2])), I8(o[1])]
                return [F(0xA6 + int(x[2])), D(o[1])]
            if rn(x):
                if y == 'A':
                    return [F(0xF8 + int(x[1]))]
                if y.startswith('#'):
                    return [F(0x78 + int(x[1])), I8(o[1])]
                return [F(0xA8 + int(x[1])), D(o[1])]
            if y == 'A':
                return [F(0xF5), D(o[0])]
            if y.startswith('#'):
                return [F(0x75), D(o[0]), I8(o[1])]
            if ri(y):
                return [F(0x86 + int(y[2])), D(o[0])]
            if rn(y):
                return [F(0x88 + int(y[1])), D(o[0])]
            return [F(0x85), D(o[1]), D(o[0])]
        if mn == 'MOVX':
            if u == ['A', '@DPTR']:
                return [F(0xE0)]
            if u == ['@DPTR', 'A']:
                return [F(0xF0)]
            if u[0] == 'A' and ri(u[1]):
                return [F(0xE2 + int(u[1][2]))]
            if ri(u[0]) and u[1] == 'A':
                return [F(0xF2 + int(u[0][2]))]
        if mn == 'MOVC':
            return [F({'@A+DPTR': 0x93, '@A+PC': 0x83}[u[1]])]
        if mn in ('CLR', 'SETB', 'CPL'):
            acc = {'CLR': 0xE4, 'CPL': 0xF4}.get(mn)
            if u == ['A'] and acc:
                return [F(acc)]
            if u == ['C']:
                return [F({'CLR': 0xC3, 'SETB': 0xD3, 'CPL': 0xB3}[mn])]
            return [F({'CLR': 0xC2, 'SETB': 0xD2, 'CPL': 0xB2}[mn]), B(o[0])]
        if mn in ('PUSH', 'POP'):
            return [F(0xC0 if mn == 'PUSH' else 0xD0), D(o[0])]
        if mn == 'XCH':
            y = u[1]
            if ri(y):
                return [F(0xC6 + int(y[2]))]
            if rn(y):
                return [F(0xC8 + int(y[1]))]
            return [F(0xC5), D(o[1])]
        if mn == 'XCHD' and ri(u[1]):
            return [F(0xD6 + int(u[1][2]))]
        if mn == 'JMP' and u == ['@A+DPTR']:
            return [F(0x73)]
        return None

    def cond(self, mn, o, fn, flag):
        """a conditional jump, fixed or generic -> (opcode, operand fields, label)"""
        u, g = [x.upper() for x in o], mn[1:] if mn.startswith('X') else mn
        lab = o[-1]
        if g in ('JZ', 'JNZ', 'JC', 'JNC', 'JGE', 'JLT'):
            return {'JZ': 0x60, 'JNZ': 0x70, 'JC': 0x40, 'JNC': 0x50, 'JGE': 0x50, 'JLT': 0x40}[g], [], lab
        if g in ('JB', 'JNB', 'JBC'):
            return {'JB': 0x20, 'JNB': 0x30, 'JBC': 0x10}[g], [self.field(o[0], 'bit', fn, flag)], lab
        if g in ('CJNE', 'JNE'):
            x, y = u[0], u[1]
            if x == 'A':
                if y.startswith('#'):
                    return 0xB4, [self.field(o[1], 'imm8', fn, flag)], lab
                return 0xB5, [self.field(o[1], 'dir', fn, flag)], lab
            if x in ('@R0', '@R1'):
                return 0xB6 + int(x[2]), [self.field(o[1], 'imm8', fn, flag)], lab
            return 0xB8 + int(x[1]), [self.field(o[1], 'imm8', fn, flag)], lab
        if g == 'DJNZ':
            if u[0] in REG:
                return 0xD8 + int(u[0][1]), [], lab
            return 0xD5, [self.field(o[0], 'dir', fn, flag)], lab
        raise ValueError('cond %s %s' % (mn, o))

    def parse(self, path):
        funcs, cur, pend, inasm = {}, None, [], False
        for line in open(path, errors='replace'):
            line = line.rstrip('\r\n')
            if 'ASSEMBLY LISTING OF GENERATED OBJECT CODE' in line:
                inasm = True
                continue
            if not inasm or line.startswith('C51 COMPILER') or line.startswith('\x0c'):
                continue
            m = FBEG.match(line)
            if m:
                cur, pend = m.group(1), []
                funcs[cur] = Items()
                continue
            if FEND.match(line):
                if cur is not None and pend:
                    funcs[cur].append(dict(kind='end', labels=pend, text='END'))
                cur, pend = None, []
                continue
            if cur is None:
                if line.startswith('NAME ') and 'CLASS' in line:
                    break
                continue
            if line.lstrip().startswith(';'):
                continue
            m = LABEL.match(line)
            if m:
                pend.append(m.group('lab'))
                continue
            m = LINE.match(line)
            if not m:
                continue
            mn, flag = m.group('mn').upper(), m.group('flag') or ''
            ops = m.group('ops').split(';')[0].strip()
            o = split_ops(ops)
            it = dict(mn=mn, labels=pend, text=(mn + ' ' + ops).strip())
            pend = []
            if mn in ('DB', 'DW'):
                it.update(kind=mn.lower(), val=self.expr(ops.lstrip('#'), cur, flag))
            elif mn in ('CALL', 'JMP', 'XJMP', 'LJMP', 'SJMP') and ops.upper() != '@A+DPTR':
                it.update(kind={'CALL': 'call', 'JMP': 'tail', 'XJMP': 'jmp'}.get(mn, mn.lower()), tgt=ops)
            elif mn.startswith('XJ') or mn in ('XDJNZ', 'JZ', 'JNZ', 'JC', 'JNC', 'JB', 'JNB', 'JBC', 'CJNE', 'DJNZ'):
                opc, fields, lab = self.cond(mn, o, cur, flag)
                it.update(kind='jcc', gen=mn.startswith('X'), opc=opc, fields=fields, tgt=lab)
            else:
                t = self.asm(mn, o, cur, flag)
                if t is None:
                    raise ValueError('cannot assemble %r in %s' % (line, path))
                it.update(kind='ins', tpl=t)
            funcs[cur].append(it)
        for items in funcs.values():
            items.unit = funcs
        return funcs


def split_ops(s):
    out, depth, cur = [], 0, ''
    for ch in s:
        depth += (ch == '(') - (ch == ')')
        if ch == ',' and depth == 0:
            out.append(cur.strip())
            cur = ''
        else:
            cur += ch
    return out + [cur.strip()] if cur.strip() else out


KEIL_INC = target.keil_inc()
INCLUDE = re.compile(rb'^\s*#\s*include\s*(?:"([^"]+)"|<([^>]+)>|(\S+))', re.M)


@functools.lru_cache(None)
def listdir(d):
    return os.listdir(d) if os.path.isdir(d) else []


def closure(src, inc_dirs=()):
    """every file the preprocessor may read for src: src and its includes, transitively, each
    #include taken whatever #if surrounds it. None if an include is computed or not found."""
    out, todo = {}, [os.path.realpath(src)]
    while todo:
        p = todo.pop()
        if p in out:
            continue
        out[p] = open(p, 'rb').read()
        for q, a, m in INCLUDE.findall(out[p]):
            if m:
                return None                     # #include MACRO
            name = (q or a).decode()
            dirs = ([os.path.dirname(p), os.path.dirname(src)] + list(inc_dirs) if q else []) + [KEIL_INC]
            hit = next((os.path.join(d, f) for d in dirs for f in listdir(d) if f.lower() == name.lower()), None)
            if hit is None:
                return None
            todo.append(os.path.realpath(hit))
    return out


def compile_c(src, dirs, cache, regfile=None, inc_dirs=()):
    """-> listing path, or None when C51 reports an error or writes no object. dirs: C51
    directives. Cached under cache/ by the include closure of src, the register file and the
    directives, so a header edit compiles again; no cache when the closure is not known. The
    log keeps the banner; one without a serial, or saying Eval, stops the run (exit 1)."""
    inc_arg = (['INCDIR(%s)' % ';'.join('Z:' + os.path.realpath(d).replace('/', '\\') for d in inc_dirs)]
               if inc_dirs else [])
    dirs = list(dirs) + inc_arg + (['REGFILE(Z:%s)' % os.path.realpath(regfile).replace('/', '\\')] if regfile else [])
    cl = closure(src, inc_dirs)
    key = b''.join(p.encode() + b'\0' + t for p, t in sorted(cl.items())) if cl else os.urandom(16)
    key += ' '.join(dirs).encode() + (open(regfile, 'rb').read() if regfile else b'')
    h = hashlib.sha1(key).hexdigest()[:12]
    od = os.path.join(cache, os.path.basename(src).rsplit('.', 1)[0])
    os.makedirs(od, exist_ok=True)
    lst, obj, log = ['%s/%s.%s' % (od, h, x) for x in ('lst', 'obj', 'log')]
    if not os.path.exists(log):
        w = lambda p: 'Z:' + os.path.realpath(p).replace('/', '\\')
        tmp = ['%s/%s.%d.%s' % (od, h, os.getpid(), x) for x in ('lst', 'obj', 'log')]
        with open(tmp[2], 'w') as lg:
            lg.write(' '.join(dirs) + '\n')
            lg.flush()
            subprocess.run([ROOT + '/tools/c51', w(src), 'OBJECT(%s)' % w(tmp[1]), 'PRINT(%s)' % w(tmp[0])]
                           + dirs, stdout=lg, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, timeout=600)
        if not banner(tmp[2]):
            raise SystemExit('compiler banner without a licence serial: ' + tmp[2])
        for a, b in zip(tmp, (lst, obj, log)):
            if os.path.exists(a):
                os.replace(a, b)
    if not banner(log):
        raise SystemExit('compiler banner without a licence serial: ' + log)
    t = open(log, errors='replace').read()
    ok = os.path.exists(obj) and os.path.exists(lst) and re.search(r'\b0 ERROR\(S\)', t) and 'FATAL' not in t
    return lst if ok else None


def stamp(I):
    """sha1 of what a place table is placed from: the manifest, the target's define, and every
    file the rows' sources may read (include closures) and their register files, by path
    relative to the source directory (Keil's headers and assets by logical prefix), so a copy
    of the tree stamps alike"""
    files, srcdir, inc = {}, os.path.realpath(I.src), os.path.realpath(KEIL_INC)
    assetdir = os.path.realpath(I.assets)
    inc_dirs = [assetdir] if os.path.isdir(assetdir) else []
    rows = tsv(I.manifest)
    for f in {r['srcfile'] for r in rows}:
        src = os.path.realpath(os.path.join(I.src, f))
        cl = closure(src, inc_dirs) if os.path.isfile(src) else {src: b'missing'}
        if cl is None:
            raise SystemExit('%s: an #include closure() cannot follow, no stamp' % src)
        files.update(cl)
    for f in {r['regfile'] for r in rows} - {'', '-'}:
        p = os.path.realpath(os.path.join(I.src, f))
        files[p] = open(p, 'rb').read() if os.path.isfile(p) else b'missing'
    def rel(p):
        if p.startswith(inc + '/'):
            return 'KEIL/' + os.path.relpath(p, inc)
        if p.startswith(assetdir + '/'):
            return 'ASSETS/' + os.path.relpath(p, assetdir)
        return os.path.relpath(p, srcdir)
    out = ['define\t' + I.define, 'manifest\t' + hashlib.sha1(open(I.manifest, 'rb').read()).hexdigest()]
    out += sorted('%s\t%s' % (rel(p), hashlib.sha1(t).hexdigest()) for p, t in files.items())
    return hashlib.sha1('\n'.join(out).encode()).hexdigest()


def load_place(I):
    """the target's place table; exit 1 if it is missing or its stamp is not the sources' (D9)"""
    p = os.path.relpath(I.place, ROOT)
    if not os.path.isfile(I.place):
        raise SystemExit('no place table %s: tools/s8place %s' % (p, I.target))
    was = placed_stamp(I.place)
    if was == 'edited':
        raise SystemExit('edited place table %s: its rows are not the ones s8place wrote; tools/s8place %s'
                         % (p, I.target))
    if was != stamp(I):
        raise SystemExit('stale place table %s: placed from another manifest, source, header or .reg; '
                         'tools/s8place %s' % (p, I.target))
    return Tree.load(I, I.place)


def placed_stamp(path):
    """the sources' stamp the table was placed from, 'edited' if the rest of the file is not
    the body s8place hashed into the stamp line, None without a stamp line"""
    with open(path) as f:
        ln, body = f.readline().split(), f.read()
    if ln[:2] != ['#', 'stamp'] or len(ln) < 4:
        return None
    return ln[2] if ln[3] == hashlib.sha1(body.encode()).hexdigest() else 'edited'


def banner(log):
    t = open(log, errors='replace').read()
    return re.search(r'C51 COMPILER V\S+ - SN: \S', t) and 'Eval' not in t


def s_directives(dirs):
    """MS2131 manifest directives as the S build takes them: OMF2 -> OBJECTADVANCED, CODE SYMBOLS
    for the listing; C51VER(952) and C51VER(956) stay and pick V9.52 or V9.56 (tools/c51), else
    the install's V9.60.7.0"""
    t = [x for x in dirs.split() if x not in ('OMF2', 'CODE', 'SYMBOLS', 'OBJECTADVANCED')]
    if any(x.upper().startswith('C51VER(') and x.upper() not in ('C51VER(952)', 'C51VER(956)') for x in t):
        raise SystemExit('only C51VER(952) and C51VER(956) run from the licensed install (tools/c51)')
    return ['CODE', 'SYMBOLS'] + t + ['OBJECTADVANCED']


# ---------------------------------------------------------------- matcher
class Fail(Exception):
    pass


class State:
    __slots__ = ('li', 'pc', 'ctx', 'frames', 'binds', 'labels', 'pend', 'trans', 'consumed', 'diffs',
                 'chains', 'skips', 'resume', 'ev', 'notes', 'own_max', 'rimm', 'via')

    def clone(self):
        s = State()
        for k in ('li', 'pc', 'ctx', 'frames', 'resume', 'ev', 'own_max'):
            setattr(s, k, getattr(self, k))
        s.binds = {k: list(v) for k, v in self.binds.items()}
        s.labels, s.chains = dict(self.labels), set(self.chains)
        for k in ('pend', 'trans', 'consumed', 'diffs', 'skips', 'notes', 'rimm', 'via'):
            setattr(s, k, list(getattr(self, k)))
        return s


def solve(cons):
    """value of a link symbol from its uses (part, offset, byte or word); Fail on disagreement"""
    full = None
    for part, off, val in cons:
        if part == 'full':
            if full is not None and (val - off - full) & 0x1FFFF:
                raise Fail('bound twice')
            full = val - off
    # HIGH (x+a) and LOW (x+b) fix x too: the high byte up to a carry between the offsets
    for h in (c for c in cons if c[0] == 'hi' and full is None):
        for l in (c for c in cons if c[0] == 'lo' and full is None):
            x = ((h[2] << 8) | l[2]) - l[1]
            full = next((y for y in (x, x - 0x100, x + 0x100) if ((y + h[1]) >> 8) & 0xFF == h[2]), None)
    if full is None:
        if len({(p, o) for p, o, v in cons}) != len(set(cons)):
            raise Fail('byte bound twice')
        return None
    for part, off, val in cons:
        if part != 'full' and ((full + off) >> (8 if part == 'hi' else 0)) & 0xFF != val:
            raise Fail('%s byte' % part)
    return full


class Matcher:
    """Walk one listing function and the image from an entry; every listing item consumes image
    bytes, or the image is un-packed first:

      inline   image ACALL/LCALL with no listing counterpart: a linker block, left at its RET
      follow   image AJMP/LJMP/SJMP with no listing counterpart: a merged tail, longer than the
               jump (LX51 never trades a 1 byte RET for a 2 byte jump)
      fold     listing CALL f [RET] against image JMP f, also as a block's last instruction
      fallin   listing CALL f where the image runs into f (entry code moved into the callee, or a
               callee placed next; at a function end, its own or a merged tail's, only into a
               referenced entry, or for a tail call into an entry nothing references where f's
               own listing, in the same unit, matches: LX51 drops the LJMP to f placed next)
      island   listing xJcc L against image `Jinv $+n; JMP t`
      chain    a jump target that is itself a jump to the label; skip: a jump that is a chain link

    Generic CALL/JMP widths are free; every link symbol is bound, one value per function, and
    known values (the tree's) must agree. Absolute operands are compared byte for byte and a
    difference is recorded, not fatal. Anything else fails; the search backtracks and keeps the
    deepest failure as the first difference. The listing must end in a flow end (RET, RETI, a
    jump or a tail call, no label after it), and every image byte consumed gets a class:
    p equal to what the listing and the tree determine, m read from the image (link symbols,
    callees no row places, the linker's own calls and jumps), d an absolute operand that differs."""

    def __init__(self, I, items, entry, ctx, known, maxstep, funcs=frozenset(), nested=0, all_items=None):
        self.I, self.L, self.entry, self.ctx0 = I, items, entry, ctx
        self.known, self.maxstep, self.funcs, self.nested = known, maxstep, funcs, nested
        self.all_items = all_items or {}
        self.best, self.steps = None, 0

    def fail(self, s, why, ins=None):
        it = self.L[s.li] if s.li < len(self.L) else None
        rec = (s.li, why, s.pc, it['text'] if it else '<end>', ins.b.hex() if ins is not None else '')
        if self.best is None or rec[0] > self.best[0]:
            self.best = rec
        raise Fail(why)

    def tag(self, s):
        if not s.frames:
            return 'own'
        return 'blk' if any(f[0] == 'C' for f in s.frames) else 'tail'

    def consume(self, s, p, n, cls, tag=None):
        tg = tag or self.tag(s)
        s.consumed.append((p, n, tg, cls))
        if tg == 'own':
            s.own_max = max(s.own_max, p + n)

    def call_cls(self, name, ins, n=None):
        """a call or jump to name: p when the tree or the library fixes where name is"""
        n = n or ins.n
        # a callee only other functions' votes put somewhere is open (open_binds): read, not proven
        if name.startswith('?C?') or self.I.libname(name) is not None or self.known.get(('c', name)) in self.funcs:
            return 'p' * n
        return ('p' if ins.op in (0x02, 0x12, 0x80) else 'm') + 'm' * (n - 1)

    def bind_sym(self, s, sym, part, val):
        """a data operand: its key and the other keys of the same symbol"""
        name, off, half, alts = sym
        for k, o in ((name, off),) + alts:
            self.bind(s, ('d', k), o, part, val)

    def bind(self, s, key, off, part, val):
        cons = s.binds.setdefault(key, [])
        cons.append((part, off, val))
        try:
            v = solve(cons + ([('full', 0, self.known[key])] if key in self.known and key[0] == 'd' else []))
        except Fail as e:
            self.fail(s, '%s %s' % (key[1], e) + (' (the tree has %X)' % self.known[key] if key in self.known else ''))
        if key[0] == 'c' and key in self.known and v is not None and not self.I.lands(v, self.known[key]):
            self.fail(s, 'call to %s at %s, the tree places it at %s'
                      % (key[1], self.I.name(v), self.I.name(self.known[key])))

    def bind_call(self, s, name, t, ins=None):
        lib = self.I.libname(name)
        if (name.startswith('?C?') or lib is not None) and lib != t:
            self.fail(s, 'runtime %s is not at %s' % (name, self.I.name(t or 0)), ins)
        if t in self.I.lib and lib != t:
            self.fail(s, 'call to %s lands on runtime %s' % (name, self.I.lib[t]), ins)
        self.bind(s, ('c', name), 0, 'full', t)

    def mark_label(self, s, it):
        if it['labels']:
            acc = frozenset([s.pc] + s.trans)
            for lab in it['labels']:
                s.labels[lab] = acc
            keep = []
            for lab, t, site in s.pend:
                if lab in s.labels:
                    self.check_target(s, lab, t, site)
                else:
                    keep.append((lab, t, site))
            s.pend = keep
        s.trans = []

    def check_target(self, s, lab, t, site):
        # a jump to the next instruction (80 00) is a listing jump to the label after it, never a
        # chain link the linker made, nor the start of a chain
        noop = lambda q: (lambda x: x.op in UJMP and x.t == q + x.n)(self.I.dec(q, s.ctx))
        seen = []
        for _ in range(8):
            if t in s.labels[lab]:
                s.chains.update(seen)
                s.via.extend((q, lab) for q in seen)
                return
            j = self.I.dec(t, s.ctx)
            if j.op not in UJMP or noop(t) or noop(site):
                break
            seen.append(t)
            t = j.t
        self.fail(s, 'jump target of %s (%s) is not label %s' % (self.I.name(site), self.I.name(t), lab))

    def target(self, s, lab, t, site):
        if lab in s.labels:
            self.check_target(s, lab, t, site)
        else:
            s.pend.append((lab, t, site))

    def flow_end(self, s, nxt):
        """the listing's flow ended (RET, jump, tail); nxt follows the last consumed instruction"""
        if any(f[0] == 'C' for f in s.frames):
            self.fail(s, 'flow ends inside a called block')
        if s.frames:
            f0 = s.frames[0]
            if sum(c[1] for c in s.consumed[f0[4]:]) <= f0[5]:
                self.fail(s, 'merged tail not longer than the jump to it')
            s.pc, s.ctx, s.frames = f0[1], f0[2], ()
        else:
            s.pc = nxt
        s.trans, s.resume = [], True

    def cmp_fields(self, s, it, fields, b, start, cls):
        """compare template fields with image bytes b[start:]; -> evidence bytes. cls: the byte
        classes of the instruction, set here for its operands"""
        ev, k = 0, start
        while k - start < len(fields):
            f, v = fields[k - start], b[k]
            if f[0] == 'fix':
                if v != f[1]:
                    self.fail(s, 'byte %d: %02x != %02x' % (k, v, f[1]))
                ev += 1
            elif f[0] == 'abs':
                if f[2] == 'imm16hi':
                    lv, iv = (f[1] << 8) | fields[k - start + 1][1], (v << 8) | b[k + 1]
                    if lv != iv:
                        s.diffs.append((s.li, s.pc + k, 'reloc16' if reloc16(lv, iv) else 'const16', lv, iv))
                        cls[k] = cls[k + 1] = 'd'
                    ev, k = ev + 2, k + 2
                    continue
                if f[2] == 'imm8' and b[0] & 0xF8 == 0x78:
                    s.rimm.append((s.li, b[0] & 7, f[1], v))
                if v != f[1]:
                    s.diffs.append((s.li, s.pc + k, {'imm8': 'const8', 'dir': 'direct'}.get(f[2], f[2]), f[1], v))
                    cls[k] = 'd'
                ev += 1
            elif f[0] == 'sym':
                name, off, part, alts = f[1]
                if f[2] == 'imm16hi':
                    val = (v << 8) | b[k + 1]
                    if re.match(r'^\?C\d+$', name):          # a code label: jump table base
                        self.target(s, name, self.I.phys(val, s.ctx), s.pc)
                    else:
                        self.bind_sym(s, f[1], 'full', val)
                        cls[k] = cls[k + 1] = 'm'
                    k += 2
                    continue
                self.bind_sym(s, f[1], ('hi' if part == 'HIGH' else 'lo') if f[2] == 'imm8' else 'full', v)
                cls[k] = 'm'
            k += 1
        return ev

    def run(self):
        s = State()
        s.li, s.pc, s.ctx, s.frames, s.resume, s.ev, s.own_max = 0, self.entry, self.ctx0, (), False, 0, self.entry
        s.binds, s.labels, s.chains = {}, {}, set()
        s.pend, s.trans, s.consumed, s.diffs, s.skips, s.notes, s.rimm, s.via = [], [], [], [], [], [], [], []
        stack = [s]
        while stack and self.steps <= self.maxstep:
            s = stack.pop()
            try:
                if isinstance(s, tuple):
                    s, fn = s
                    fn(s)
                r = self.walk(s, stack)
                if r is not None:
                    return r
            except Fail:
                continue
        return None

    def option(self, stack, s, fn):
        """push an alternative: fn applied to a clone of s when it is resumed"""
        stack.append((s.clone(), fn))

    def walk(self, s, stack):
        L, I = self.L, self.I
        while True:
            self.steps += 1
            if self.steps > self.maxstep:
                self.fail(s, 'search limit')
            if len(s.frames) > MAXDEPTH:
                self.fail(s, 'unpack depth')
            if s.li >= len(L):
                return self.finish(s)
            it = L[s.li]
            k = it['kind']
            if k == 'end':
                self.mark_label(s, it)
                s.li += 1
                continue
            ins = I.dec(s.pc, s.ctx)
            if ins.op == 0x22 and any(f[0] == 'C' for f in s.frames):   # a linker block returns
                self.consume(s, s.pc, 1, 'm')
                fr = list(s.frames)
                while fr[-1][0] != 'C':
                    fr.pop()
                f = fr.pop()
                s.frames, s.pc, s.ctx = tuple(fr), f[1], f[2]
                continue
            res, s.resume = s.resume, False
            if k == 'ins':
                tpl = it['tpl']
                if ins.op == tpl[0][1] and ins.n == len(tpl):
                    self.mark_label(s, it)
                    cls = ['p'] * ins.n
                    s.ev += self.cmp_fields(s, it, tpl, ins.b, 0, cls)
                    self.consume(s, s.pc, ins.n, ''.join(cls))
                    s.li += 1
                    s.pc += ins.n
                    if ins.op in (0x22, 0x32):
                        self.flow_end(s, s.pc)
                    continue
                self.unpack(s, stack, ins, res)
            elif k in ('db', 'dw'):
                self.data(s, it, k == 'dw')
            elif k == 'call':
                self.do_call(s, stack, ins, it, res)
            elif k == 'tail':
                self.do_tail(s, stack, ins, it)
            elif k in ('jmp', 'ljmp', 'sjmp'):
                self.do_jmp(s, stack, ins, it)
            elif k == 'jcc':
                self.do_jcc(s, stack, ins, it, res)
            else:
                self.fail(s, 'item kind ' + k, ins)

    def data(self, s, it, word):
        self.mark_label(s, it)
        n = 2 if word else 1
        v = int.from_bytes(self.I.code[s.pc:s.pc + n], 'big')
        val, cls = it['val'], 'p'
        if val[0] == 'abs':
            if v != val[1] & (0xFFFF if word else 0xFF):
                s.diffs.append((s.li, s.pc, 'data%d' % (8 * n), val[1], v))
                cls = 'd'
            s.ev += n
        elif word and re.match(r'^\?C\d+$', val[1][0]):
            self.target(s, val[1][0], self.I.phys(v, s.ctx), s.pc)
        else:
            self.bind_sym(s, val[1], 'full' if word else 'hi' if val[1][2] == 'HIGH' else 'lo', v)
            cls = 'm'
        self.consume(s, s.pc, n, cls * n, 'data' if self.tag(s) == 'own' else None)
        if self.tag(s) == 'own':
            s.own_max = max(s.own_max, s.pc + n)
        s.li += 1
        s.pc += n

    # ------------------------------------------------------------ un-packing moves
    def can_inline(self, s, t):
        # a linker block never starts where a function of the table starts (the judged one too)
        if t is None or t in self.I.lib or t in self.funcs \
                or 0x0100 <= (t if t < 0x10000 else t - 0x8000) < self.I.thunk_end:
            return False
        return not any(k[0] == 'c' and any(c[0] == 'full' and c[2] == t for c in v) for k, v in s.binds.items())

    def inline(self, s, ins):
        t, thunk = self.I.resolve_call(ins)
        if thunk or not self.can_inline(s, t):
            self.fail(s, 'image calls %s, listing has no call' % self.I.name(t or 0), ins)
        s.trans.append(s.pc)
        self.consume(s, s.pc, ins.n, 'm' * ins.n)
        s.frames += (('C', s.pc + ins.n, s.ctx, s.li),)
        s.pc, s.ctx = t, ins.ctx

    def follow(self, s, ins):
        t, thunk = self.I.resolve_call(ins)
        if thunk or t is None or t in self.I.lib:
            self.fail(s, 'image jumps to %s, listing has no jump' % self.I.name(t or 0), ins)
        if t == s.pc + ins.n:           # no tail is merged into the bytes that follow anyway
            self.fail(s, 'image jumps to the next instruction, listing has no jump', ins)
        if s.pc == self.entry:
            s.notes.append('entry-jump')
        s.trans.append(s.pc)
        self.consume(s, s.pc, ins.n, 'm' * ins.n)
        s.frames += (('J', s.pc + ins.n, s.ctx, s.li, len(s.consumed), ins.n),)
        s.pc, s.ctx = t, ins.ctx

    def as_follow(self, c):
        self.follow(c, self.I.dec(c.pc, c.ctx))

    def as_inline(self, c):
        self.inline(c, self.I.dec(c.pc, c.ctx))

    def skip(self, s, ins):
        s.skips.append(s.pc)
        self.consume(s, s.pc, ins.n, 'm' * ins.n, 'island' if not s.frames else None)
        s.pc += ins.n
        s.resume = True

    def unpack(self, s, stack, ins, res):
        """the listing item does not match the image instruction as it stands"""
        if ins.op in CALLS:
            self.inline(s, ins)
        elif ins.op in UJMP and res:
            self.option(stack, s, self.as_follow)
            self.skip(s, ins)
        elif ins.op in UJMP:
            self.follow(s, ins)
        else:
            self.fail(s, 'mismatch', ins)

    def do_call(self, s, stack, ins, it, res):
        L = self.L
        nxt_ret = s.li + 1 < len(L) and L[s.li + 1]['kind'] == 'ins' and L[s.li + 1]['tpl'][0][1] == 0x22
        inC = s.frames and s.frames[-1][0] == 'C'
        if ins.op in CALLS:
            if inC:
                self.option(stack, s, self.fallin)
            self.option(stack, s, self.as_inline)
            self.mark_label(s, it)
            self.bind_call(s, it['tgt'], self.I.resolve_call(ins)[0], ins)
            self.consume(s, s.pc, ins.n, self.call_cls(it['tgt'], ins))
            s.li += 1
            s.pc += ins.n
            return
        if ins.op in UJMP:
            if inC:
                self.option(stack, s, self.fallin)
            if inC or nxt_ret:
                self.option(stack, s, self.as_follow)
                self.mark_label(s, it)
                self.bind_call(s, it['tgt'], self.I.resolve_call(ins)[0], ins)
                self.consume(s, s.pc, ins.n, self.call_cls(it['tgt'], ins))
                s.notes.append('fold')
                if inC:
                    f = s.frames[-1]
                    s.frames, s.pc, s.ctx = s.frames[:-1], f[1], f[2]
                    s.li += 1
                else:                                   # CALL f; RET folded into JMP f
                    if L[s.li + 1]['labels']:      # no RET is left for a jump to them
                        s.labels.update({lab: frozenset() for lab in L[s.li + 1]['labels']})
                    s.li += 2
                    self.flow_end(s, s.pc + ins.n)
                return
            if res:
                self.option(stack, s, self.as_follow)
                self.skip(s, ins)
            else:
                self.follow(s, ins)
            return
        # the image runs into the callee
        rest_empty = all(x['kind'] == 'end' for x in L[s.li + 2:])
        if inC:
            self.fallin(s)
        elif self.tail_ends(s) and nxt_ret and rest_empty and s.pc in self.I.targets:
            self.mark_label(s, it)
            self.bind_call(s, it['tgt'], s.pc, ins)
            s.notes.append('fallin')
            s.li = len(L)
        else:
            self.fail(s, 'listing calls %s, image has no call' % it['tgt'], ins)

    def tail_ends(self, s):
        """the listing may end here: in the function's own bytes, or in a merged tail longer
        than the jump to it, no called block open (C:6582 ends in ep0_data_stage_submit's tail,
        which runs into dwc3_ep0_start_trans)"""
        if not s.frames:
            return True
        f0 = s.frames[0]
        return all(f[0] == 'J' for f in s.frames) and sum(c[1] for c in s.consumed[f0[4]:]) > f0[5]

    def fallin(self, s):
        """listing CALL f inside a called block: the block is entry code of f, the image runs into f"""
        it = self.L[s.li]
        self.mark_label(s, it)
        self.bind_call(s, it['tgt'], s.pc)
        s.notes.append('fallin' if s.pc in self.I.targets else 'fallin-unref')
        f = s.frames[-1]
        s.frames, s.pc, s.ctx = s.frames[:-1], f[1], f[2]
        s.li += 1

    def as_tail_fallin(self, c):
        it = self.L[c.li]
        ins = self.I.dec(c.pc, c.ctx)
        if not self.runs_into(c, it):
            self.fail(c, 'listing tail jumps to %s' % it['tgt'], ins)
        self.mark_label(c, it)
        self.bind_call(c, it['tgt'], c.pc, ins)
        c.notes.append('fallin')
        c.li = len(self.L)

    def do_tail(self, s, stack, ins, it):
        """listing JMP f (a tail call): CALL f; RET"""
        if ins.op in UJMP:
            self.option(stack, s, self.as_follow)
            self.mark_label(s, it)
            self.bind_call(s, it['tgt'], self.I.resolve_call(ins)[0], ins)
            self.consume(s, s.pc, ins.n, self.call_cls(it['tgt'], ins))
            s.li += 1
            self.flow_end(s, s.pc + ins.n)
            return
        if ins.op in CALLS:                    # LX51 never unfolds a tail JMP into CALL; RET
            if not s.frames and all(x['kind'] == 'end' for x in self.L[s.li + 1:]):
                self.option(stack, s, self.as_tail_fallin)
            self.inline(s, ins)
            return
        if not s.frames and all(x['kind'] == 'end' for x in self.L[s.li + 1:]) and self.runs_into(s, it):
            self.mark_label(s, it)
            self.bind_call(s, it['tgt'], s.pc, ins)
            s.notes.append('fallin')
            s.li = len(self.L)
            return
        self.fail(s, 'listing tail jumps to %s' % it['tgt'], ins)

    def runs_into(self, s, it):
        """the image runs into the tail call's callee at s.pc: an entry a call or jump names, a
        placed cross-unit function entry, or an unnamed entry whose callee listing comes out EXACT
        or RELOC there; its bindings join s (B0:8F97 regModifyDirect runs into xwrite at B0:8FB1,
        C:67EE usb_get_status runs into _dwc3_ep0_handle_status at C:67F0). That listing's own
        tail may run on the same way, FALLIN_MAX levels in all (B1:BD55 into B1:BD5A into B1:BD68)"""
        if s.pc in self.I.targets:
            return True
        callee = getattr(self.L, 'unit', {}).get(it['tgt'])
        if not callee:
            if s.pc in self.funcs or self.known.get(('c', it['tgt'])) == s.pc:
                return True
            callee = self.all_items.get(it['tgt'])
        if self.nested >= FALLIN_MAX or not callee:
            return False
        r = judge(self.I, callee, s.pc, s.ctx, self.known, self.maxstep, self.funcs,
                  nested=self.nested + 1, all_items=self.all_items)
        if r['verdict'] not in ('EXACT', 'RELOC') or r['entry'] != s.pc:
            return False
        for k, v in sorted(r['binds'].items()):
            self.bind(s, k, 0, 'full', v)
        return True

    def do_jmp(self, s, stack, ins, it):
        k, lab = it['kind'], it['tgt']
        if (ins.op in UJMP) if k == 'jmp' else ins.op == {'ljmp': 0x02, 'sjmp': 0x80}[k]:
            if k == 'jmp':
                self.option(stack, s, self.as_follow)
            self.mark_label(s, it)
            self.target(s, lab, ins.t, s.pc)
            self.consume(s, s.pc, ins.n, 'p' * ins.n)
            s.li += 1
            if k == 'ljmp' and s.li < len(self.L) and self.L[s.li]['kind'] == 'ljmp':
                s.pc += ins.n                  # inside a jump table: no flow end between entries
            else:
                self.flow_end(s, s.pc + ins.n)
            return
        if ins.op in CALLS:
            self.inline(s, ins)
            return
        # LX51 keeps a jump to the next instruction (80 00), so a listing jump never vanishes
        self.fail(s, 'listing jumps, image does not', ins)

    def do_jcc(self, s, stack, ins, it, res):
        opc, fields, lab = it['opc'], it['fields'], it['tgt']
        if ins.op == opc:
            self.mark_label(s, it)
            cls = ['p'] * ins.n
            s.ev += 1 + self.cmp_fields(s, it, fields, ins.b, 1, cls)
            self.target(s, lab, ins.t, s.pc)
            self.consume(s, s.pc, ins.n, ''.join(cls))
            s.li += 1
            s.pc += ins.n
            return
        if it['gen'] and INVJ.get(opc) == ins.op:
            j = self.I.dec(s.pc + ins.n, s.ctx)
            if j.op in UJMP and ins.t == s.pc + ins.n + j.n:
                self.mark_label(s, it)
                cls = ['p'] * (ins.n + j.n)
                s.ev += 1 + self.cmp_fields(s, it, fields, ins.b, 1, cls)
                self.target(s, lab, j.t, s.pc)
                self.consume(s, s.pc, ins.n + j.n, ''.join(cls))
                s.notes.append('island')
                s.li += 1
                s.pc += ins.n + j.n
                return
        if ins.op in CALLS:
            self.inline(s, ins)
        elif ins.op in UJMP and res:
            self.option(stack, s, self.as_follow)
            self.skip(s, ins)
        elif ins.op in UJMP:
            self.follow(s, ins)
        else:
            self.fail(s, 'conditional jump differs', ins)

    def finish(self, s):
        last = self.L[-1]
        if not (last['kind'] in ('tail', 'jmp', 'ljmp', 'sjmp')
                or last['kind'] == 'ins' and last['tpl'][0][1] in (0x22, 0x32)):
            self.fail(s, 'listing ends without a flow end (RET, RETI, jump or tail call, no label after)')
        if s.pend:
            lab, t, site = s.pend[0]
            self.fail(s, 'label %s never reached (jump at %s)' % (lab, self.I.name(site)))
        if any(f[0] == 'C' for f in s.frames):
            self.fail(s, 'listing ended inside a called block')
        for q in s.skips:
            if q not in s.chains:
                self.fail(s, 'skipped jump %s is no chain link' % self.I.name(q))
        # a chain link is a jump the linker put between a jump and its label; one at a label of
        # this listing means the image jumps to that label instead
        for q, lab in s.via:
            other = next((x for x, a in s.labels.items() if q in a), None)
            if other is not None:
                self.fail(s, 'jump to %s reaches it through %s, label %s' % (lab, self.I.name(q), other))
        return s


# ---------------------------------------------------------------- one function
def judge(I, items, entry, ctx, known=None, maxstep=MAXSTEP, funcs=frozenset(), nested=0, all_items=None):
    """one listing function at one entry -> dict with the byte verdict and its link bindings.
    funcs: addresses of functions proper, never a linker block. nested: above 0 for a tail
    call's callee judged where the caller runs into it, the level (Matcher.runs_into)"""
    known = known or {}
    M = Matcher(I, items, entry, ctx, known, maxstep, funcs, nested, all_items)
    s, start = M.run(), entry
    if s is None and not nested:
        # common entry code: callers' set up moved in front of the function (LX51). The function
        # proper is tried behind up to PREFIX_MAX bytes of straight code; check() confirms it.
        q = entry
        while s is None:
            x = I.dec(q, ctx)
            if x.op in (0x22, 0x32, 0x73) or (x.t is not None and x.op not in CALLS):
                break
            q += x.n
            if q - entry > PREFIX_MAX:
                break
            M2 = Matcher(I, items, q, ctx, known, maxstep, funcs, nested, all_items)
            s = M2.run()
            if s is not None:
                M, entry = M2, q
    if s is None:
        b = M.best or (0, 'no match', entry, '', '')
        return dict(verdict='MISS', start=start, entry=start, li=b[0], n=len(items), why=b[1], at=b[2],
                    lst=b[3], img=b[4], binds={})
    diffs = []
    for li, p, kind, a, b in s.diffs:
        it = items[li]
        if kind == 'const8' and it['kind'] == 'ins' and it['tpl'][0][1] & 0xF8 == 0x78:
            # an 8 bit relocation is half of a register pair (R6:R7, R4:R5, R2:R3) constant
            # whose 16 bit value relocates
            r = it['tpl'][0][1] & 7
            mate = min(((abs(x[0] - li), x[2:]) for x in s.rimm if x[1] == r ^ 1 and 0 < abs(x[0] - li) <= 2
                        and all(y['kind'] == 'ins' and y['tpl'][0][1] != 0x22 and not y['labels']
                                for y in items[min(x[0], li) + 1:max(x[0], li) + 1])), default=(0, None))[1]
            hi, lo = ((a, b), mate) if r % 2 == 0 else (mate, (a, b))
            if mate and reloc16(hi[0] << 8 | lo[0], hi[1] << 8 | lo[1]):
                kind = 'reloc8'
        diffs.append((I.name(p), kind, '%x' % a, '%x' % b))
    own, other, chain, cls = set(), set(), set(), {}
    for p, n, tg, c in s.consumed:
        (own if tg in ('own', 'data', 'island') else other).update(range(p, p + n))
        for q, x in zip(range(p, p + n), c):
            cls[q] = max(cls.get(q, 'p'), x, key='pmd'.index)     # a byte consumed twice: the worse
    other -= own
    for q in s.chains:
        chain.update(range(q, q + I.dec(q, None).n))
    seen = own | chain | other
    holes = [q for q in range(entry, s.own_max) if q not in seen]
    kinds = {d[1] for d in diffs}
    v = 'STUB' if 'entry-jump' in s.notes else 'PARTIAL' if holes else 'EXACT' if not diffs \
        else 'RELOC' if all(k.startswith('reloc') for k in kinds) else 'CONST'
    if v in ('EXACT', 'RELOC') and s.ev < MIN_EVIDENCE:
        v = 'WEAK'                        # too few compared bytes to tell this function from others
    binds = {}
    for k, cons in s.binds.items():
        x = solve(cons)
        if x is not None:
            binds[k] = x & (0x1FFFF if k[0] == 'c' else 0xFFFF)
    return dict(verdict=v, start=start, entry=entry, prefix=entry - start, n=len(items), ev=s.ev,
                own=len(own), other=len(other), bytes=own | other, own_set=own, other_set=other,
                masked={q for q, x in cls.items() if x == 'm'}, differ={q for q, x in cls.items() if x == 'd'},
                diffs=diffs, notes=collections.Counter(s.notes), binds=binds)


# ---------------------------------------------------------------- the tree
RANK = {'EXACT': 0, 'RELOC': 0, 'CONST': 1, 'WEAK': 2, 'STUB': 2}


def _folded(r):
    """callee name if r is a 0-byte LX51-folded tail wrapper sharing its callee's address"""
    if r['verdict'] != 'WEAK' or r['prefix'] or len(r['binds']) != 1:
        return None
    (k, fn), v = next(iter(r['binds'].items()))
    return fn if k == 'c' and v == r['addr'] and fn != r['func'] else None


class Tree:
    """Placed functions and their link bindings: one address per function, one value per link
    symbol. rows: dicts with func, srcfile, addr (function proper, phys), prefix, verdict, binds.
    contested: functions that hold alone but bind a data symbol other such functions bind to
    another value (addr None, verdict CONTESTED, those binds only); they are not placed, and
    their binds count against every function that binds the symbol."""

    def __init__(self, I, rows, contested=(), funcs=None):
        self.I, self.rows, self.contested = I, rows, list(contested)
        # function addresses of the whole table: kept by without(), so the judged function's own
        # body is not taken for a linker block
        self.funcs = frozenset(r['addr'] for r in rows) if funcs is None else funcs
        self.at = {r['addr']: r for r in rows if not _folded(r)}
        self.held = {a: r['func'] for r in rows if not _folded(r)
                     for a in (r['addr'], r['addr'] - r['prefix'])}
        self.placed = {r['func'] for r in rows}
        self.votes = collections.defaultdict(lambda: collections.defaultdict(list))
        for r in rows + self.contested:
            for k, v in r['binds'].items():
                self.votes[k][v].append(r['func'])

    @classmethod
    def load(cls, I, path):
        rows = []
        for r in tsv(path):
            b = {}
            for kv in r['binds'].split():
                k, v = kv.rsplit('=', 1)
                b[(k[0], k[2:])] = I.parse_addr(v)[0] if k[0] == 'c' else int(v, 16)
            rows.append(dict(r, addr=I.parse_addr(r['addr'])[0] if r['addr'] != '-' else None,
                             prefix=int(r['prefix']), binds=b))
        return cls(I, [r for r in rows if r['addr'] is not None], [r for r in rows if r['addr'] is None])

    def save(self, path, stamp):
        """the stamp line holds the sources' stamp and the sha1 of the body below it"""
        body = 'addr\tprefix\tsrcfile\tfunc\tverdict\tbinds\n'
        for r in sorted(self.rows, key=lambda r: (r['addr'], r['func'])) + sorted(self.contested, key=lambda r: r['func']):
            b = ' '.join('%s:%s=%s' % (k[0], k[1], self.I.name(v) if k[0] == 'c' else '%04X' % v)
                         for k, v in sorted(r['binds'].items()))
            body += '\t'.join([self.I.name(r['addr']) if r['addr'] is not None else '-', str(r['prefix']),
                               r['srcfile'], r['func'], r['verdict'], b]) + '\n'
        with open(path, 'w') as f:
            f.write('# stamp %s %s by tools/s8place\n' % (stamp, hashlib.sha1(body.encode()).hexdigest()) + body)

    def without(self, func):
        return Tree(self.I, [r for r in self.rows if r['func'] != func],
                    [r for r in self.contested if r['func'] != func], self.funcs)

    def owned(self, func, r):
        """a callee no row places may bind any address but one the tree holds for another
        function (its entry or entry code, through jump stubs); judge() refuses the library's"""
        for k, v in r['binds'].items():
            if k[0] == 'c' and k[1] not in self.placed and self.I.libname(k[1]) is None:
                h = next((x for x in self.I.stubs(v) if self.held.get(x, func) != func), None)
                if h is not None:
                    return 'call to %s lands on %s, which the tree holds for %s' % (k[1], self.I.name(h), self.held[h])
        return None

    def conflicts(self):
        """data symbols the placed rows bind to more than one value, callee bindings off their
        callee's row"""
        votes = Tree(self.I, self.rows).votes
        out = ['%s: %s' % (k[1], ' '.join('%04X:%s' % (v, ','.join(sorted(f))) for v, f in sorted(vs.items())))
               for k, vs in sorted(votes.items()) if k[0] == 'd' and len(vs) > 1]
        at = {r['func']: r['addr'] for r in self.rows}
        out += ['%s calls %s at %s, its row is at %s' % (r['func'], k[1], self.I.name(v), self.I.name(at[k[1]]))
                for r in self.rows for k, v in r['binds'].items()
                if k[0] == 'c' and k[1] in at and not self.I.lands(v, at[k[1]])]
        return out

    def known(self):
        """symbol -> value: a placed function's address, else what a strict majority of at least
        two other functions bind"""
        out, votes = {}, collections.defaultdict(lambda: collections.defaultdict(list))
        for r in self.rows:
            for k, v in r['binds'].items():
                votes[k][v].append(r['func'])
        for k, vs in votes.items():
            n = sum(len(f) for f in vs.values())
            v, fs = max(vs.items(), key=lambda kv: len(kv[1]))
            if len(fs) >= 2 and 2 * len(fs) > n:
                out[k] = v
        for r in self.rows:
            out[('c', r['func'])] = r['addr']
        return out

    def check(self, func, r):
        """r (a judge result of func) against the other functions; -> None, or why it fails"""
        I, a = self.I, r['entry']
        callers = sorted(self.votes.get(('c', func), {}).items())
        if callers and not any(I.lands(v, a) for v, _ in callers):
            v, fs = max(callers, key=lambda kv: len(kv[1]))
            return 'callers place %s at %s (%s)' % (func, I.name(v), ','.join(sorted(set(fs))[:3]))
        if r['prefix'] and not callers and a not in I.calls and a not in I.thunks.values():
            return 'entry code of %d bytes, no caller confirms %s' % (r['prefix'], I.name(a))
        # the row's address hint is searched too: where no image call or jump lands, only a
        # caller (one that runs into it) can start a function
        if r['start'] not in I.targets and not callers:
            return 'nothing calls or jumps to %s, no caller places %s there' % (I.name(r['start']), func)
        if a in self.at:
            callees = [k[1] for k, v in r['binds'].items() if k[0] == 'c' and v == a]
            if not (r['own'] == 0 and r['notes'].get('fallin') and callees == [self.at[a]['func']]):
                return '%s holds %s' % (I.name(a), self.at[a]['func'])
        w = self.owned(func, r)
        if w:
            return w
        for k, v in r['binds'].items():
            vs = self.votes.get(k)
            if not vs or k[0] == 'c' and k[1] in self.placed:       # placed: judge() holds it
                continue
            same = (lambda x: x == v) if k[0] == 'd' else (lambda x: I.lands(x, v) or I.lands(v, x))
            n = sum(len(f) for f in vs.values()) + 1
            mine = sum(len(f) for x, f in vs.items() if same(x)) + 1
            if mine < n and not (mine >= 2 and 2 * mine > n):
                fmt = (lambda x: '%04X' % x) if k[0] == 'd' else I.name
                o = ' '.join('%s:%s' % (fmt(x), ','.join(sorted(f)[:2])) for x, f in sorted(vs.items()) if not same(x))
                return '%s at %s, other functions %s' % (k[1], fmt(v), o)
        return None


def search(I, items, near=None, funcs=frozenset(), all_items=None):
    """every entry (and near, the row's own address) where the listing comes out other than
    MISS, with no tree and the search step limit"""
    hits = []
    for e in sorted(set(I.entries) | {near} - {None}):
        r = judge(I, items, e, I.bank_of(e), maxstep=SEARCHSTEP, funcs=funcs, all_items=all_items)
        if r['verdict'] not in ('MISS', 'PARTIAL'):
            hits.append(r)
    return hits


def _rank(r):
    """0-byte LX51-folded tail wrapper ranks below any real code/stub match"""
    return 3 if r['own'] == 0 and r['notes'].get('fallin') else RANK[r['verdict']]


def choose(I, func, items, hits, tree, near=None, all_items=None):
    """the hits that hold against the tree, rejudged with its known values, best rank only.
    CONST, WEAK and STUB need a caller's binding or the row's own address (near)"""
    known = tree.known()
    ok, why, seen = [], {}, set()
    for h in sorted(hits, key=lambda h: (h['entry'], h['prefix'])):
        if h['entry'] in seen:
            continue
        seen.add(h['entry'])
        r = judge(I, items, h['start'], I.bank_of(h['start']), known, funcs=tree.funcs, all_items=all_items)
        w = 'bytes' if r['verdict'] in ('MISS', 'PARTIAL') else tree.check(func, r)
        if w is None and RANK[r['verdict']] and ('c', func) not in tree.votes and r['entry'] != near:
            w = '%s needs a caller' % r['verdict']
        if w is None:
            ok.append(r)
        else:
            why[h['entry']] = (h, r.get('why', w) if w == 'bytes' else w)
    best = min((_rank(r) for r in ok), default=None)
    return [r for r in ok if _rank(r) == best], why


def place(I, funcs, hits):
    """funcs: {func: (srcfile, items, near)}, hits: {func: search results} -> Tree. A function is
    placed when exactly one of its hits holds against the functions placed so far: callers'
    bindings, callee placements, data bindings, one function per address. EXACT/RELOC first, then
    CONST, then WEAK and STUB. The rows one round adds must also hold against each other. At the
    end every row is judged again as s8match judges it, against the tree without it; a row that
    no longer comes out unique at its address is taken out (and not placed again), until none is.
    Unplaced functions that hold alone but bind a data symbol to different values (a module
    layout that changed) are kept as CONTESTED: not placed, their binds held against the rest."""
    rows, out = [], set()
    all_items = {f: v[1] for f, v in funcs.items()}

    def judged(f, tree):
        good, _ = choose(I, f, funcs[f][1], hits[f], tree.without(f), funcs[f][2], all_items)
        return good[0] if len(good) == 1 else None

    def row(f, r):
        return dict(func=f, srcfile=funcs[f][0], addr=r['entry'], prefix=r['prefix'],
                    verdict=r['verdict'], binds=r['binds'])

    while True:
        for rank in (0, 1, 2, 3):
            while True:
                tree, new = Tree(I, rows), {}
                for f in sorted(set(funcs) - tree.placed - out):
                    good, _ = choose(I, f, funcs[f][1], hits[f], tree, funcs[f][2], all_items)
                    if len(good) == 1 and _rank(good[0]) <= rank:
                        new[f] = good[0]
                by_a = collections.defaultdict(list)
                for f, r in new.items():
                    by_a[r['entry']].append(f)
                keep = {}
                for a, fs in by_a.items():
                    if len(fs) == 1:
                        keep[fs[0]] = new[fs[0]]
                    else:
                        direct = [f for f in fs if a in tree.votes.get(('c', f), {})]
                        if len(direct) == 1:
                            keep[direct[0]] = new[direct[0]]
                new = keep
                while new:
                    t = Tree(I, rows + [row(f, r) for f, r in new.items()])
                    bad = [f for f, r in new.items() if (judged(f, t) or {}).get('entry') != r['entry']]
                    if not bad:
                        break
                    for f in bad:
                        del new[f]
                if not new:
                    break
                rows += [row(f, r) for f, r in sorted(new.items())]
        t = Tree(I, rows)
        again = {x['func']: judged(x['func'], t) for x in rows}
        bad = {x['func'] for x in rows if (again[x['func']] or {}).get('entry') != x['addr']}
        rows = [row(x['func'], again[x['func']]) for x in rows if x['func'] not in bad]
        if not bad:
            break
        out |= bad
    t = Tree(I, rows)
    alone = {f: judged(f, t) for f in sorted(set(funcs) - t.placed)}
    votes = collections.defaultdict(lambda: collections.defaultdict(list))
    for f, r in alone.items():
        for k, v in (r['binds'] if r else {}).items():
            if k[0] == 'd':
                votes[k][v].append(f)
    hot = {k for k, vs in votes.items() if len(vs) > 1}
    return Tree(I, rows, [dict(func=f, srcfile=funcs[f][0], addr=None, prefix=0, verdict='CONTESTED',
                               binds={k: v for k, v in r['binds'].items() if k in hot})
                          for f, r in alone.items() if r and hot & set(r['binds'])])


def verdict(I, func, items, hits, tree, near=None, all_items=None):
    """one function against the tree (without it) -> (result, also, rejected).
    result: the best hit that holds, or a MISS result with the reason or the first difference
    where its callers place it (else at near). also: the other hits of the same rank."""
    tree = tree.without(func)
    good, why = choose(I, func, items, hits, tree, near, all_items)
    if good:
        return good[0], [r['entry'] for r in good[1:]], why
    callers = tree.votes.get(('c', func), {})
    a = max(callers, key=lambda v: len(callers[v])) if callers else near
    if a is not None:
        a = next((h for h in sorted(why) if I.lands(a, h)), a)
        while I.dec(a, I.bank_of(a)).op in UJMP and a not in why:     # a jump stub
            a = I.resolve_call(I.dec(a, I.bank_of(a)))[0]
    rej = sorted((RANK[h['verdict']], -h['ev'], e, w) for e, (h, w) in why.items() if w != 'bytes')
    note = 'rejected %s %s: %s' % (I.name(rej[0][2]), why[rej[0][2]][0]['verdict'], rej[0][3]) if rej else ''
    if a is None:
        return dict(verdict='MISS', entry=None, binds={}, why=note or 'no entry matches'), [], why
    r = judge(I, items, a, I.bank_of(a), tree.known(), funcs=tree.funcs, all_items=all_items)
    if r['verdict'] not in ('MISS', 'PARTIAL'):
        r = dict(r, verdict='MISS', why=tree.check(func, r) or why.get(a, (0, '?'))[1])
    r['note'] = '' if rej and rej[0][2] == a else note
    return r, [], why


def open_binds(I, items, r, tree):
    """the bindings of result r that nothing but its own bytes fixes: callees no row places
    (name@address) and data symbols no other row binds under any of their keys (key=value). The
    bytes cannot tell these: two unplaced callees swapped, or every offset into a segment moved
    by the same amount, bind other values and match as well."""
    out = ['%s@%s' % (k[1], I.name(v)) for k, v in sorted(r['binds'].items())
           if k[0] == 'c' and k[1] not in tree.placed and I.libname(k[1]) is None]
    keys = {}
    for it in items:
        for f in (it.get('tpl') or it.get('fields') or []) + ([it['val']] if 'val' in it else []):
            if f[0] == 'sym' and not re.match(r'^\?C\d+$', f[1][0]):
                keys.setdefault(f[1][0], set()).update(a for a, _ in f[1][3])
    for k, alts in sorted(keys.items()):
        if ('d', k) in r['binds'] and not any(('d', x) in tree.votes for x in alts | {k}):
            out.append('%s=%04X' % (k, r['binds'][('d', k)]))
    return out


def judge_row(I, func, items, tree, near=None):
    """one listing function as s8match judges it: every entry searched (near too), the verdict
    against the tree without it -> (result, also, open)"""
    r, also, _ = verdict(I, func, items, search(I, items, near, funcs=tree.funcs), tree, near)
    return r, also, open_binds(I, items, r, tree.without(func)) if r['verdict'] != 'MISS' else []


def line(I, r, also, opn, byte_sets=False):
    """s8match's output line for a judge_row result; byte_sets adds the image ranges (--bytes)"""
    at = I.name(r['entry']) if r.get('entry') is not None else '-'
    if r['verdict'] == 'MISS':
        return 'MISS %s %s' % (at, ('item %d/%d at %s: %s | %s | %s' % (r['li'], r['n'], I.name(r['at']), r['why'],
                                                                         r['lst'], r['img'])
                                    if 'li' in r else r['why']) + (' | ' + r['note'] if r.get('note') else ''))
    return ' '.join(['%s %s evidence=%d own=%d unpacked=%d span=%d' % (r['verdict'], at, r['ev'], r['own'], r['other'],
                                                                       len(r['bytes']))]
                    + (['entry_prefix=%d' % r['prefix']] if r['prefix'] else [])
                    + (['also=' + ','.join(I.name(a) for a in also)] if also else [])
                    + (['diffs=' + ','.join('%s:%s:%s>%s' % d for d in r['diffs'])] if r['diffs'] else [])
                    + (['open=' + ','.join(opn)] if opn else [])
                    + (['%s=%s' % (k, ranges(I, r[x])) for k, x in (('own_at', 'own_set'), ('unpacked_at', 'other_set'),
                                                                     ('masked_at', 'masked'), ('differ_at', 'differ'))]
                       if byte_sets else []))


def ranges(I, addrs):
    """phys addresses -> 'C:1234-1240,B1:9000-9003', each range inside one area"""
    out, run = [], []
    for q in sorted(addrs):
        if run and q == run[-1] + 1 and I.name(q)[:2] == I.name(run[0])[:2]:
            run.append(q)
            continue
        if run:
            out.append(run)
        run = [q]
    if run:
        out.append(run)
    return ','.join('%s-%s' % (I.name(r[0]), I.name(r[-1]).split(':')[1]) for r in out) or '-'

