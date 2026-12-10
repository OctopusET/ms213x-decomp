"""MCS-51 decoder that renders in the same style as the Ghidra 8051 listing.

decode() returns (length, text, kind, targets) where kind is one of
fall, jump, cjump, call, ret, ijump.  targets are absolute code addresses.
"""

LEN = [1] * 256
_T = {
    0x00: 1, 0x01: 2, 0x02: 3, 0x03: 1, 0x04: 1, 0x05: 2, 0x06: 1, 0x07: 1,
    0x10: 3, 0x11: 2, 0x12: 3, 0x13: 1, 0x14: 1, 0x15: 2, 0x16: 1, 0x17: 1,
    0x20: 3, 0x21: 2, 0x22: 1, 0x23: 1, 0x24: 2, 0x25: 2, 0x26: 1, 0x27: 1,
    0x30: 3, 0x31: 2, 0x32: 1, 0x33: 1, 0x34: 2, 0x35: 2, 0x36: 1, 0x37: 1,
    0x40: 2, 0x41: 2, 0x42: 2, 0x43: 3, 0x44: 2, 0x45: 2, 0x46: 1, 0x47: 1,
    0x50: 2, 0x51: 2, 0x52: 2, 0x53: 3, 0x54: 2, 0x55: 2, 0x56: 1, 0x57: 1,
    0x60: 2, 0x61: 2, 0x62: 2, 0x63: 3, 0x64: 2, 0x65: 2, 0x66: 1, 0x67: 1,
    0x70: 2, 0x71: 2, 0x72: 2, 0x73: 1, 0x74: 2, 0x75: 3, 0x76: 2, 0x77: 2,
    0x80: 2, 0x81: 2, 0x82: 2, 0x83: 1, 0x84: 1, 0x85: 3, 0x86: 2, 0x87: 2,
    0x90: 3, 0x91: 2, 0x92: 2, 0x93: 1, 0x94: 2, 0x95: 2, 0x96: 1, 0x97: 1,
    0xA0: 2, 0xA1: 2, 0xA2: 2, 0xA3: 1, 0xA4: 1, 0xA5: 1, 0xA6: 2, 0xA7: 2,
    0xB0: 2, 0xB1: 2, 0xB2: 2, 0xB3: 1, 0xB4: 3, 0xB5: 3, 0xB6: 3, 0xB7: 3,
    0xC0: 2, 0xC1: 2, 0xC2: 2, 0xC3: 1, 0xC4: 1, 0xC5: 2, 0xC6: 1, 0xC7: 1,
    0xD0: 2, 0xD1: 2, 0xD2: 2, 0xD3: 1, 0xD4: 1, 0xD5: 3, 0xD6: 1, 0xD7: 1,
    0xE0: 1, 0xE1: 2, 0xE2: 1, 0xE3: 1, 0xE4: 1, 0xE5: 2, 0xE6: 1, 0xE7: 1,
    0xF0: 1, 0xF1: 2, 0xF2: 1, 0xF3: 1, 0xF4: 1, 0xF5: 2, 0xF6: 1, 0xF7: 1,
}
for _op, _n in _T.items():
    LEN[_op] = _n
# Rn column 0x?8-0x?F: only mov Rn,#imm / mov dir,Rn / mov Rn,dir / cjne / djnz take operands
for _hi, _n in {0x7: 2, 0x8: 2, 0xA: 2, 0xB: 3, 0xD: 2}.items():
    for _lo in range(8, 16):
        LEN[(_hi << 4) | _lo] = _n

# Directs the Ghidra 8051 listing prints by name.  Bit addresses stay numeric.
def _load_names():
    """Symbolic names from ms213x-names.tsv, beside this file. Absent file is fine."""
    import os
    sfr, xdata, code = {}, {}, {}
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'ms213x-names.tsv')
    try:
        for line in open(p):
            if line.startswith('#') or not line.strip():
                continue
            f = line.rstrip('\n').split('\t')
            if len(f) < 4:
                continue
            {'sfr': sfr, 'xdata': xdata, 'code': code}.get(f[0], {})[int(f[2], 16)] = f[3]
    except OSError:
        pass
    return sfr, xdata, code


DIRECT, XDATA, CODESYM = _load_names()
DIRECT.setdefault(0xE0, 'ACC')


def _d(x):
    return DIRECT.get(x, '0x%02x' % x)


def _x(a):
    """A 16 bit DPTR immediate, named when it is a register we have established."""
    return XDATA.get(a, '0x%04x' % a)


def _c(a):
    """A call or jump target, named when it is a known entry or helper."""
    return CODESYM.get(a, '0x%04x' % a)


def _b(x):
    return 'CY' if x == 0xD7 else '0x%02x' % x


def _i(x):
    return '#' + hex(x)


def decode(buf, a):
    """Decode one instruction at code address a (== file offset)."""
    op = buf[a]
    n = LEN[op]
    p1 = buf[a + 1] if n > 1 and a + 1 < len(buf) else 0
    p2 = buf[a + 2] if n > 2 and a + 2 < len(buf) else 0
    nxt = a + n
    rel = (nxt + ((p1 ^ 0x80) - 0x80)) & 0xFFFF          # 2-byte relative forms
    rel2 = (nxt + ((p2 ^ 0x80) - 0x80)) & 0xFFFF         # 3-byte relative forms
    lo, hi = op & 0x0F, op >> 4
    abs11 = (nxt & 0xF800) | ((op >> 5) << 8) | p1
    abs16 = (p1 << 8) | p2

    if lo >= 8:                                          # register column
        r = 'R%d' % (lo - 8)
        m = {
            0x0: ('INC %s' % r, 'fall', ()),
            0x1: ('DEC %s' % r, 'fall', ()),
            0x2: ('ADD A,%s' % r, 'fall', ()),
            0x3: ('ADDC A,%s' % r, 'fall', ()),
            0x4: ('ORL A,%s' % r, 'fall', ()),
            0x5: ('ANL A,%s' % r, 'fall', ()),
            0x6: ('XRL A,%s' % r, 'fall', ()),
            0x7: ('MOV %s,%s' % (r, _i(p1)), 'fall', ()),
            0x8: ('MOV %s,%s' % (_d(p1), r), 'fall', ()),
            0x9: ('SUBB A,%s' % r, 'fall', ()),
            0xA: ('MOV %s,%s' % (r, _d(p1)), 'fall', ()),
            0xB: ('CJNE %s,%s,0x%04x' % (r, _i(p1), rel2), 'cjump', (rel2,)),
            0xC: ('XCH A,%s' % r, 'fall', ()),
            0xD: ('DJNZ %s,0x%04x' % (r, rel), 'cjump', (rel,)),
            0xE: ('MOV A,%s' % r, 'fall', ()),
            0xF: ('MOV %s,A' % r, 'fall', ()),
        }[hi]
        return n, m[0], m[1], m[2]

    if lo == 1:
        if op & 0x10:
            return n, 'ACALL 0x%04x' % abs11, 'call', (abs11,)
        return n, 'AJMP 0x%04x' % abs11, 'jump', (abs11,)

    t = {
        0x00: ('NOP', 'fall', ()),
        0x02: ('LJMP %s' % _c(abs16), 'jump', (abs16,)),
        0x03: ('RR A', 'fall', ()),
        0x04: ('INC A', 'fall', ()),
        0x05: ('INC %s' % _d(p1), 'fall', ()),
        0x06: ('INC @R0', 'fall', ()),
        0x07: ('INC @R1', 'fall', ()),
        0x10: ('JBC %s,0x%04x' % (_b(p1), rel2), 'cjump', (rel2,)),
        0x12: ('LCALL %s' % _c(abs16), 'call', (abs16,)),
        0x13: ('RRC A', 'fall', ()),
        0x14: ('DEC A', 'fall', ()),
        0x15: ('DEC %s' % _d(p1), 'fall', ()),
        0x16: ('DEC @R0', 'fall', ()),
        0x17: ('DEC @R1', 'fall', ()),
        0x20: ('JB %s,0x%04x' % (_b(p1), rel2), 'cjump', (rel2,)),
        0x22: ('RET', 'ret', ()),
        0x23: ('RL A', 'fall', ()),
        0x24: ('ADD A,%s' % _i(p1), 'fall', ()),
        0x25: ('ADD A,%s' % _d(p1), 'fall', ()),
        0x26: ('ADD A,@R0', 'fall', ()),
        0x27: ('ADD A,@R1', 'fall', ()),
        0x30: ('JNB %s,0x%04x' % (_b(p1), rel2), 'cjump', (rel2,)),
        0x32: ('RETI', 'ret', ()),
        0x33: ('RLC A', 'fall', ()),
        0x34: ('ADDC A,%s' % _i(p1), 'fall', ()),
        0x35: ('ADDC A,%s' % _d(p1), 'fall', ()),
        0x36: ('ADDC A,@R0', 'fall', ()),
        0x37: ('ADDC A,@R1', 'fall', ()),
        0x40: ('JC 0x%04x' % rel, 'cjump', (rel,)),
        0x42: ('ORL %s,A' % _d(p1), 'fall', ()),
        0x43: ('ORL %s,%s' % (_d(p1), _i(p2)), 'fall', ()),
        0x44: ('ORL A,%s' % _i(p1), 'fall', ()),
        0x45: ('ORL A,%s' % _d(p1), 'fall', ()),
        0x46: ('ORL A,@R0', 'fall', ()),
        0x47: ('ORL A,@R1', 'fall', ()),
        0x50: ('JNC 0x%04x' % rel, 'cjump', (rel,)),
        0x52: ('ANL %s,A' % _d(p1), 'fall', ()),
        0x53: ('ANL %s,%s' % (_d(p1), _i(p2)), 'fall', ()),
        0x54: ('ANL A,%s' % _i(p1), 'fall', ()),
        0x55: ('ANL A,%s' % _d(p1), 'fall', ()),
        0x56: ('ANL A,@R0', 'fall', ()),
        0x57: ('ANL A,@R1', 'fall', ()),
        0x60: ('JZ 0x%04x' % rel, 'cjump', (rel,)),
        0x62: ('XRL %s,A' % _d(p1), 'fall', ()),
        0x63: ('XRL %s,%s' % (_d(p1), _i(p2)), 'fall', ()),
        0x64: ('XRL A,%s' % _i(p1), 'fall', ()),
        0x65: ('XRL A,%s' % _d(p1), 'fall', ()),
        0x66: ('XRL A,@R0', 'fall', ()),
        0x67: ('XRL A,@R1', 'fall', ()),
        0x70: ('JNZ 0x%04x' % rel, 'cjump', (rel,)),
        0x72: ('ORL CY,%s' % _b(p1), 'fall', ()),
        0x73: ('JMP @A+DPTR', 'ijump', ()),
        0x74: ('MOV A,%s' % _i(p1), 'fall', ()),
        0x75: ('MOV %s,%s' % (_d(p1), _i(p2)), 'fall', ()),
        0x76: ('MOV @R0,%s' % _i(p1), 'fall', ()),
        0x77: ('MOV @R1,%s' % _i(p1), 'fall', ()),
        0x80: ('SJMP 0x%04x' % rel, 'jump', (rel,)),
        0x82: ('ANL CY,%s' % _b(p1), 'fall', ()),
        0x83: ('MOVC A,@A+PC', 'fall', ()),
        0x84: ('DIV AB', 'fall', ()),
        0x85: ('MOV %s,%s' % (_d(p2), _d(p1)), 'fall', ()),
        0x86: ('MOV %s,@R0' % _d(p1), 'fall', ()),
        0x87: ('MOV %s,@R1' % _d(p1), 'fall', ()),
        0x90: ('MOV DPTR,#%s' % _x(abs16), 'fall', ()),
        0x92: ('MOV %s,CY' % _b(p1), 'fall', ()),
        0x93: ('MOVC A,@A+DPTR', 'fall', ()),
        0x94: ('SUBB A,%s' % _i(p1), 'fall', ()),
        0x95: ('SUBB A,%s' % _d(p1), 'fall', ()),
        0x96: ('SUBB A,@R0', 'fall', ()),
        0x97: ('SUBB A,@R1', 'fall', ()),
        0xA0: ('ORL CY,/%s' % _b(p1), 'fall', ()),
        0xA2: ('MOV CY,%s' % _b(p1), 'fall', ()),
        0xA3: ('INC DPTR', 'fall', ()),
        0xA4: ('MUL AB', 'fall', ()),
        0xA5: ('.DB 0xa5', 'ret', ()),
        0xA6: ('MOV @R0,%s' % _d(p1), 'fall', ()),
        0xA7: ('MOV @R1,%s' % _d(p1), 'fall', ()),
        0xB0: ('ANL CY,/%s' % _b(p1), 'fall', ()),
        0xB2: ('CPL %s' % _b(p1), 'fall', ()),
        0xB3: ('CPL CY', 'fall', ()),
        0xB4: ('CJNE A,%s,0x%04x' % (_i(p1), rel2), 'cjump', (rel2,)),
        0xB5: ('CJNE A,%s,0x%04x' % (_d(p1), rel2), 'cjump', (rel2,)),
        0xB6: ('CJNE @R0,%s,0x%04x' % (_i(p1), rel2), 'cjump', (rel2,)),
        0xB7: ('CJNE @R1,%s,0x%04x' % (_i(p1), rel2), 'cjump', (rel2,)),
        0xC0: ('PUSH %s' % _d(p1), 'fall', ()),
        0xC2: ('CLR %s' % _b(p1), 'fall', ()),
        0xC3: ('CLR CY', 'fall', ()),
        0xC4: ('SWAP A', 'fall', ()),
        0xC5: ('XCH A,%s' % _d(p1), 'fall', ()),
        0xC6: ('XCH A,@R0', 'fall', ()),
        0xC7: ('XCH A,@R1', 'fall', ()),
        0xD0: ('POP %s' % _d(p1), 'fall', ()),
        0xD2: ('SETB %s' % _b(p1), 'fall', ()),
        0xD3: ('SETB CY', 'fall', ()),
        0xD4: ('DA A', 'fall', ()),
        0xD5: ('DJNZ %s,0x%04x' % (_d(p1), rel2), 'cjump', (rel2,)),
        0xD6: ('XCHD A,@R0', 'fall', ()),
        0xD7: ('XCHD A,@R1', 'fall', ()),
        0xE0: ('MOVX A,@DPTR', 'fall', ()),
        0xE2: ('MOVX A,@R0', 'fall', ()),
        0xE3: ('MOVX A,@R1', 'fall', ()),
        0xE4: ('CLR A', 'fall', ()),
        0xE5: ('MOV A,%s' % _d(p1), 'fall', ()),
        0xE6: ('MOV A,@R0', 'fall', ()),
        0xE7: ('MOV A,@R1', 'fall', ()),
        0xF0: ('MOVX @DPTR,A', 'fall', ()),
        0xF2: ('MOVX @R0,A', 'fall', ()),
        0xF3: ('MOVX @R1,A', 'fall', ()),
        0xF4: ('CPL A', 'fall', ()),
        0xF5: ('MOV %s,A' % _d(p1), 'fall', ()),
        0xF6: ('MOV @R0,A', 'fall', ()),
        0xF7: ('MOV @R1,A', 'fall', ()),
    }[op]
    return n, t[0], t[1], t[2]
