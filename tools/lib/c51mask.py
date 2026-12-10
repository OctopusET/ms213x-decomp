"""Which bytes of a C51 listing line the LINKER fills, and which the source wrote.

One implementation, imported by every tool that needs it. Two tools each reimplementing this
is how they come to disagree, and a row accepted by one and rejected by the other is worse
than either being wrong on its own.

A line flagged R or E has at least one operand the linker resolves, and C51 prints those bytes
as 0x00 while printing every operand it already knows. Masking every zero byte of the line is
too wide: the source's own literal in MOV direct,#00H is masked with it, and a forged source
matched 0x86E8 (four MOV 0C9H,#0FFH) with four writes of zero to unrelated RAM. Mask a zero
byte only when the operand it belongs to names a symbol. See work/analysis/56-the-tool-audit.md.
"""
import re

IMPLICIT = {'A', 'AB', 'C', 'DPTR', '@DPTR', '@A+DPTR', 'PC',
            'R0', 'R1', 'R2', 'R3', 'R4', 'R5', 'R6', 'R7', '@R0', '@R1'}

# byte index -> index of the TEXTUAL operand it encodes, for every three byte opcode.
# MOV direct,direct is encoded src,dst, the reverse of how it is written, and getting that
# backwards would mask the wrong half of MOV setup_type,USB_WIN0.
THREE = {0x02: (0, 0), 0x12: (0, 0), 0x90: (1, 1), 0x75: (0, 1), 0x85: (1, 0),
         0x43: (0, 1), 0x53: (0, 1), 0x63: (0, 1),
         0x10: (0, 1), 0x20: (0, 1), 0x30: (0, 1),
         0xB4: (1, 2), 0xB5: (1, 2), 0xB6: (1, 2), 0xB7: (1, 2), 0xD5: (0, 1)}
for _op in range(0xB8, 0xC0):
    THREE[_op] = (1, 2)          # CJNE Rn,#imm,rel

LINE = re.compile(r'^([0-9A-F]{4}) ([0-9A-F]+)\s+([REB])?\s')
TEXT = re.compile(r'^[0-9A-F]{4} [0-9A-F]+\s+(?:[REB]\s+)?(\S+)(?:\s+(\S.*?))?\s*$')


def symbolic(t):
    """True when this operand names something the linker resolves, not a literal."""
    t = t.strip()
    if not t or t.upper() in IMPLICIT:
        return False
    if t.startswith('#'):
        t = t[1:]
    if t.startswith('/'):
        t = t[1:]
    m = re.match(r'(?i)^(?:HIGH|LOW)\s+(.*)$', t)
    if m:
        t = m.group(1)
    t = t.strip()
    # Keil prints numbers as 0CH, 00H, 0FFH, or plain decimal. Anything else is a name.
    return not (re.fullmatch(r'[0-9][0-9A-Fa-f]*[Hh]', t) or re.fullmatch(r'[0-9]+', t))


def byte_operand(op, n, ops):
    """Map each encoded byte to its textual operand, or None when the shape is unknown."""
    if n == 3 and op in THREE:
        a, b = THREE[op]
        return {1: a, 2: b} if max(a, b) < len(ops) else None
    if n == 2:
        # One encoded byte: it belongs to the single operand the opcode does not imply.
        cand = [i for i, t in enumerate(ops) if t.strip().upper() not in IMPLICIT]
        return {1: cand[0]} if len(cand) == 1 else None
    return None


def operand_symbol(line):
    """The symbol a relocated line names, and the constant added to it, or None.

    Keil prints `LCALL _regModify`, `MOV DPTR,#frame_dim+086H`, `MOV R6,#HIGH edid_ram`.
    Returns (name, bias, half) where half is 'HIGH', 'LOW' or None.
    """
    t = TEXT.match(line.rstrip('\n'))
    if not t or not t.group(2):
        return None
    ops = [x.strip() for x in t.group(2).split(',')]
    for o in ops:
        o = o.lstrip('#')
        m = re.match(r'(?i)^(HIGH|LOW)\s+(.*)$', o)
        half = m.group(1).upper() if m else None
        if m:
            o = m.group(2).strip()
        g = re.match(r'^([A-Za-z_?][\w?]*)(?:\+0*([0-9A-Fa-f]+)H)?$', o)
        if g and not re.fullmatch(r'(?i)[0-9][0-9a-f]*h?|A|AB|B|C|DPTR|DPL|DPH|PC|R[0-7]|AR[0-7]',
                                  g.group(1)):
            return (g.group(1), int(g.group(2), 16) if g.group(2) else 0, half)
    return None


def line_mask(line, bs, reloc):
    """Per byte: True where the linker fills this byte of the line.

    reloc comes from the listing's R or E column, and under OMF2 that column is not always
    printed: C51 resolves the DISPLACEMENT of a bit-addressed branch itself and leaves the bit
    address for the linker, and then prints no flag. `30 00 0D E JNB reset_armed,?C0064` under
    OMF51 becomes `30 00 0B JNB reset_armed,?C0064` under OMF2, still with a zero operand the
    linker must fill. So an unflagged line whose operand NAMES A SYMBOL is treated as relocated
    too. That cannot loosen an OMF51 row: there an unflagged operand is one C51 already
    resolved, so its byte is not zero and the v == 0 guard below refuses it anyway.
    """
    if not reloc:
        g = operand_symbol(line)
        if g and any(v == 0 for v in bs[1:]):
            reloc = True
    # A fixed-up line whose bytes are ALL zero carries no opcode: it is pure relocatable data,
    # a jump table DW entry. Any real instruction has a nonzero opcode at index 0.
    all_zero = reloc and bs and not any(bs)
    t = TEXT.match(line.rstrip('\n'))
    ops = [x.strip() for x in (t.group(2) or '').split(',')] if t else []
    bo = byte_operand(bs[0], len(bs), ops) if reloc and not all_zero else None
    out, unknown = [], reloc and not all_zero and bo is None
    for i, v in enumerate(bs):
        if not reloc or v != 0:
            out.append(False)
        elif all_zero:
            out.append(True)
        elif bo is not None:
            out.append(i in bo and symbolic(ops[bo[i]]))
        else:
            out.append(i > 0)        # unknown shape: the old, wider rule
    return out, unknown
