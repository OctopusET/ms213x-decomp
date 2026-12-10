"""MCS-51 instruction lengths and operand roles.

ROLE strings, one char per operand byte after the opcode:
  'c' code address byte (LJMP/LCALL/AJMP/ACALL target, link fixup)
  'p' MOV DPTR,#imm16 byte (link fixup for XDATA, constant for peripherals)
  'd' direct / bit address byte (link fixup when below 0x80)
  'r' relative branch offset (position independent, never masked)
  '.' plain immediate or don't care
"""

LEN = [1] * 256
ROLE = ['' for _ in range(256)]


def _set(op, n, role):
    LEN[op] = n
    ROLE[op] = role


_T = {
    0x00: (1, ''), 0x02: (3, 'cc'), 0x03: (1, ''), 0x04: (1, ''),
    0x05: (2, 'd'), 0x10: (3, 'dr'), 0x12: (3, 'cc'), 0x13: (1, ''),
    0x14: (1, ''), 0x15: (2, 'd'), 0x20: (3, 'dr'), 0x22: (1, ''),
    0x23: (1, ''), 0x24: (2, '.'), 0x25: (2, 'd'), 0x30: (3, 'dr'),
    0x32: (1, ''), 0x33: (1, ''), 0x34: (2, '.'), 0x35: (2, 'd'),
    0x40: (2, 'r'), 0x42: (2, 'd'), 0x43: (3, 'd.'), 0x44: (2, '.'),
    0x45: (2, 'd'), 0x50: (2, 'r'), 0x52: (2, 'd'), 0x53: (3, 'd.'),
    0x54: (2, '.'), 0x55: (2, 'd'), 0x60: (2, 'r'), 0x62: (2, 'd'),
    0x63: (3, 'd.'), 0x64: (2, '.'), 0x65: (2, 'd'), 0x70: (2, 'r'),
    0x72: (2, 'd'), 0x73: (1, ''), 0x74: (2, '.'), 0x75: (3, 'd.'),
    0x80: (2, 'r'), 0x82: (2, 'd'), 0x83: (1, ''), 0x84: (1, ''),
    0x85: (3, 'dd'), 0x90: (3, 'pp'), 0x92: (2, 'd'), 0x93: (1, ''),
    0x94: (2, '.'), 0x95: (2, 'd'), 0xA0: (2, 'd'), 0xA2: (2, 'd'),
    0xA3: (1, ''), 0xA4: (1, ''), 0xA5: (1, ''), 0xB0: (2, 'd'),
    0xB2: (2, 'd'), 0xB3: (1, ''), 0xB4: (3, '.r'), 0xB5: (3, 'dr'),
    0xC0: (2, 'd'), 0xC2: (2, 'd'), 0xC3: (1, ''), 0xC4: (1, ''),
    0xC5: (2, 'd'), 0xD0: (2, 'd'), 0xD2: (2, 'd'), 0xD3: (1, ''),
    0xD4: (1, ''), 0xD5: (3, 'dr'), 0xE0: (1, ''), 0xE4: (1, ''),
    0xE5: (2, 'd'), 0xF0: (1, ''), 0xF4: (1, ''), 0xF5: (2, 'd'),
}
for _op, (_n, _r) in _T.items():
    _set(_op, _n, _r)

for _hi in range(8):
    _set(0x01 + (_hi << 5), 2, 'c')          # AJMP
    _set(0x11 + (_hi << 5), 2, 'c')          # ACALL
for _lo in (0x06, 0x07):                      # @Ri forms
    for _base in (0x00, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x90, 0xC0,
                  0xD0, 0xE0, 0xF0, 0x80, 0xB0, 0xA0):
        pass
# @Ri and Rn forms, 1 byte, except the ones listed below
for _base in (0x00, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x80, 0x90,
              0xC0, 0xD0, 0xE0, 0xF0):
    for _o in range(6, 16):
        _set(_base + _o, 1, '')
_set(0x76, 2, '.'); _set(0x77, 2, '.')
for _n in range(8):
    _set(0x78 + _n, 2, '.')                   # MOV Rn,#imm
    _set(0x88 + _n, 2, 'd')                   # MOV direct,Rn
    _set(0xA8 + _n, 2, 'd')                   # MOV Rn,direct
    _set(0xB8 + _n, 3, '.r')                  # CJNE Rn,#imm,rel
    _set(0xD8 + _n, 2, 'r')                   # DJNZ Rn,rel
_set(0x86, 2, 'd'); _set(0x87, 2, 'd')        # MOV direct,@Ri
_set(0xA6, 2, 'd'); _set(0xA7, 2, 'd')        # MOV @Ri,direct
_set(0xB6, 3, '.r'); _set(0xB7, 3, '.r')      # CJNE @Ri,#imm,rel
_set(0xD6, 1, ''); _set(0xD7, 1, '')          # XCHD

assert all(len(ROLE[i]) == LEN[i] - 1 for i in range(256)), 'role/len mismatch'

TERMINATORS = {0x22, 0x32, 0x02, 0x80}        # RET RETI LJMP SJMP
TERMINATORS |= {0x01 + (h << 5) for h in range(8)}   # AJMP

REL = {0x40, 0x50, 0x60, 0x70, 0x80}
REL |= {0x10, 0x20, 0x30}
REL |= {0xB4, 0xB5, 0xB6, 0xB7} | {0xB8 + n for n in range(8)}
REL |= {0xD5} | {0xD8 + n for n in range(8)}


def rel_target(buf, addr):
    """Target of a relative branch at addr, or None."""
    op = buf[addr]
    if op not in REL:
        return None
    n = LEN[op]
    off = buf[addr + n - 1]
    if off > 127:
        off -= 256
    return addr + n + off
