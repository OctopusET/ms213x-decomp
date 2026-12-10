#!/usr/bin/env python3
"""The controls of tools/s8match (S stage 1 plan 6.1): the target's own listings mutated, paired
with the wrong name, tried at other entries and without address hints, a stale place table,
the compile cache and the command line.

usage: s8ctl.py <target> [--jobs N] [--dir DIR] [subcommand...]
  --jobs     processes that judge mutants (default 16); every compile runs in the main
             process, one at a time
  --dir      output directory (default work/scratch/s8ctl)
  cli        usage errors, a missing .c or .reg, a syntax error, a function not in the listing,
             C51VER(959), a cached log with Eval or without a serial
  cache      a header edit with the .c untouched changes the verdict, the header back gives
             the cached one; a .reg edit compiles again (video_status_get, VIDEO_MUTE)
  stale      in a copy of the tree, a header of a placed row edited, then the place table
             moved away: s8match exits 1 naming it both times
  del        every single item deletion of the EXACT/RELOC listings; pair deletions,
             insertions, swaps, opcode changes, duplicates; CALL f; RET against JMP f
  calls      calls renamed to placed, unplaced and runtime names, two callees swapped, one
             unplaced name for two callees, fall-in entry code deleted
  shifts     data symbol operands moved by one (one use, every use, a HIGH or LOW half),
             renamed; absolute operands and constants changed; again with cross keys off
  wrongpair  one function's name and address with another's listing; jumps, conditional
             jumps and DW table entries to the wrong label
  negctl     every EXACT/RELOC listing at every other entry its bytes reach
  nohint     the target placed with every addr '-' (rows placed elsewhere or not at all);
             listings without their first instructions, hinted where that suffix starts
All subcommands when none is given. Mutant kinds are those of round s5's oracle and its refuter
(work/scratch/s5/oracle/mut.py, del_all.py, negctl.py; refute-oracle/my_mut.py, my_suffix.py,
my_wrongpair.py), seeded alike. Each mutant is judged as s8match judges it: every entry
searched, the verdict against the place table without the function. A verdict other than MISS
passes when the mutant should give it (CONST for a changed constant, a twin's listing at the
twin's address, a fold LX51 makes), when open= names the binding it moved (bytes cannot tell),
or when ctl-known.tsv in the target's decomp directory lists it (ctl, func, kind, item, why);
else it is a FAIL. negctl: no hit at another entry may hold. Writes DIR/<subcommand>.tsv, and
for cli, cache and stale a tree copy with its own compile cache under DIR. One summary line per
count; exit 1 on a FAIL.
"""
import collections, copy, glob, multiprocessing as mp, os, random, re, shutil, subprocess, sys, tempfile, zlib

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.realpath(__file__))))
sys.path[0] = ROOT + '/tools'       # not this directory first: its dis.py hides the standard library's
import s8oracle as so   # noqa: E402

SUBS = ['cli', 'cache', 'stale', 'del', 'calls', 'shifts', 'wrongpair', 'negctl', 'nohint']
argv = sys.argv[1:]


def opt(k, d):
    if k not in argv:
        return d
    i = argv.index(k)
    v = argv[i + 1]
    del argv[i:i + 2]
    return v


JOBS = int(opt('--jobs', '16'))
DIR = os.path.abspath(opt('--dir', ROOT + '/build/s8ctl'))
if not argv or argv[0] not in so.TARGETS or set(argv[1:]) - set(SUBS):
    sys.exit(__doc__.split('\n\n')[1] + '\ntargets: ' + ', '.join(so.TARGETS))
TGT, RUN = argv[0], [s for s in SUBS if s in argv[1:]] or SUBS
I = so.Img(TGT)
TREE = so.load_place(I)
ROWS = {r['func']: r for r in so.tsv(I.manifest)}
NEAR = {f: I.parse_addr(r['addr'])[0] if r['addr'] != '-' else None for f, r in ROWS.items()}
KNOWN = {tuple(r[k] for k in ('ctl', 'func', 'kind', 'item')) for r in so.tsv(I.dir + '/ctl-known.tsv')} \
    if os.path.isfile(I.dir + '/ctl-known.tsv') else set()
LST, BASE, GOOD, FAILS, LISTINGS = {}, {}, [], [], {}
CONSTOK = {'imm', 'swap', 'xdata_abs+1', 'dir+1', 'bit+1', 'cjne_imm+1'}
FOLD = {'tail_callret', 'callret_tail'}
KINDS = {'del': {'opc', 'swap', 'dup', 'ins_xjmp_next', 'ins_one', 'ins_ret', 'del_pair', 'swap_far'} | FOLD,
         'calls': {'call_to_placed', 'call_to_unplaced', 'call_swap_pair', 'call_rt_other', 'call_unplaced2',
                   'fallin_del'},
         'shifts': {'imm', 'xdata_abs+1', 'xdata_sym+1', 'xdata_symall+1', 'xdata_rename_known', 'lo+1', 'hi+1',
                    'pair_rename', 'fresh_rename', 'dir+1', 'bit+1', 'cjne_imm+1'},
         'wrongpair': {'jcc_label', 'jcc_invert', 'jmp_label', 'dw_label'}}


def say(sub, text):
    print('%-9s %s' % (sub, text), flush=True)


def pmap(fn, xs):
    with mp.get_context('fork').Pool(JOBS) as p:
        return list(p.imap(fn, xs, chunksize=1))


# ---------------------------------------------------------------- the calibration
def listing(f):
    r = ROWS[f]
    k = (r['srcfile'], r['directives'], r['regfile'])
    if k not in LISTINGS:
        reg = os.path.join(I.src, r['regfile']) if r['regfile'] not in ('', '-') else None
        L = I.compile(os.path.join(I.src, r['srcfile']), r['directives'], reg)
        LISTINGS[k] = so.Listing(L).funcs if L else {}
    return LISTINGS[k].get(f) or None


def base(f):
    return f, so.judge_row(I, f, LST[f], TREE, NEAR[f])


def calibrate():
    """every row's listing (compiled one at a time) and its verdict as s8match gives it"""
    LST.update((f, listing(f)) for f in ROWS)
    BASE.update(pmap(base, [f for f in ROWS if LST[f]]))
    GOOD.extend(f for f in ROWS if f in BASE and BASE[f][0]['verdict'] in ('EXACT', 'RELOC'))
    c = collections.Counter(BASE[f][0]['verdict'] if f in BASE else 'NOFUNC' for f in ROWS)
    say('calib', '%d rows: %s; %d EXACT/RELOC listings mutated' % (len(ROWS), ', '.join(
        '%d %s' % (c[v], v) for v in ('EXACT', 'RELOC', 'CONST', 'WEAK', 'STUB', 'MISS', 'NOFUNC') if c[v]), len(GOOD)))


# ---------------------------------------------------------------- mutants
def real(items):
    return [i for i, x in enumerate(items) if x['kind'] != 'end']


def delete(items, i):
    m = copy.deepcopy(items)
    lab = m[i]['labels']
    del m[i]
    if i < len(m):
        m[i]['labels'] = lab + m[i]['labels']
    elif lab:
        m.append(dict(kind='end', labels=lab, text='END'))
    return m


def spread(idx, k):
    if len(idx) <= k:
        return idx
    return [idx[(i * (len(idx) - 1)) // (k - 1)] for i in range(k)] if k > 1 else idx[:1]


def shift(f, nm):
    """a sym field of key nm with every offset (its own and its other keys') one higher"""
    if f[0] != 'sym' or f[1][0] != nm:
        return f
    name, off, part, alts = f[1]
    return 'sym', (name, off + 1, part, tuple((a, o + 1) for a, o in alts)), f[2]


ONE = [op for op in range(256) if so.LEN[op] == 1 and op not in (0x22, 0x32, 0x73, 0xA5)]


def lens(items, K=3):
    """round s4's lens: K positions per kind, spread over the function"""
    out = []
    ins = [i for i, it in enumerate(items) if it['kind'] == 'ins' and it['tpl'][0][1] not in (0x22, 0x32)]
    for i in spread([i for i in ins if any(f[0] == 'abs' and f[2] == 'imm8' for f in items[i]['tpl'])], K):
        m = copy.deepcopy(items)
        t = m[i]['tpl']
        k = next(k for k, f in enumerate(t) if f[0] == 'abs' and f[2] == 'imm8')
        t[k] = ('abs', t[k][1] ^ 0x01, 'imm8')
        out.append(('imm', i, m, None))
    for i in spread([i for i in ins if len(items[i]['tpl']) == 1], K):
        m = copy.deepcopy(items)
        op = m[i]['tpl'][0][1]
        m[i]['tpl'] = [('fix', next((op ^ x for x in (0x01, 0x10, 0x02, 0x08) if (op ^ x) in ONE),
                                    ONE[0] if ONE[0] != op else ONE[1]))]
        out.append(('opc', i, m, None))
    for i in spread(ins, K):
        out.append(('del', i, delete(items, i), None))
    sw = [i for i in ins if i + 1 < len(items) and items[i + 1]['kind'] == 'ins' and not items[i + 1]['labels']
          and items[i]['tpl'] != items[i + 1]['tpl']]
    for i in spread(sw, K):
        m = copy.deepcopy(items)
        a, b = m[i], m[i + 1]
        a['tpl'], b['tpl'], a['text'], b['text'] = b['tpl'], a['tpl'], b['text'], a['text']
        out.append(('swap', i, m, None))
    for i in spread(ins, K):
        m = copy.deepcopy(items)
        c = copy.deepcopy(m[i])
        c['labels'] = []
        m.insert(i + 1, c)
        out.append(('dup', i, m, None))
    return out


def refuter(func, items, rnd, placed, known):
    """round s4's refuter: deletions, jumps, calls, data symbols with their other keys"""
    out, R = [], real(items)
    out.append(('del_first', R[0], delete(items, R[0]), None))
    out.append(('del_last', R[-1], delete(items, R[-1]), None))
    rets = [i for i in R[:-1] if items[i]['kind'] == 'ins' and items[i]['tpl'][0][1] == 0x22]
    for i in rnd.sample(rets, min(2, len(rets))):
        out.append(('del_ret_mid', i, delete(items, i), None))
    calls = [i for i in R if items[i]['kind'] in ('call', 'tail') and not items[i]['tgt'].startswith('?C?')]
    rtc = [i for i in R if items[i]['kind'] in ('call', 'tail') and items[i]['tgt'].startswith('?C?')]
    for i in rnd.sample(calls, min(1, len(calls))):
        out.append(('del_call', i, delete(items, i), None))
    jcc = [i for i in R if items[i]['kind'] == 'jcc']
    for i in rnd.sample(jcc, min(1, len(jcc))):
        out.append(('del_jcc', i, delete(items, i), None))
        same = next((x['labels'] for x in items if items[i]['tgt'] in x['labels']), [])
        labs = sorted({lab for x in items for lab in x['labels']} - set(same))
        if labs:
            m = copy.deepcopy(items)
            m[i]['tgt'] = rnd.choice(labs)
            out.append(('jcc_label', i, m, None))
        inv = so.INVJ.get(items[i]['opc'])
        if inv is not None:
            m = copy.deepcopy(items)
            m[i]['opc'] = inv
            out.append(('jcc_invert', i, m, None))
    names = sorted({items[i]['tgt'] for i in calls})
    for i in rnd.sample(calls, min(1, len(calls))):
        own = items[i]['tgt']
        m = copy.deepcopy(items)
        m[i]['tgt'] = rnd.choice(sorted(set(placed) - {own, func} - set(names)))
        out.append(('call_to_placed', i, m, ('c', m[i]['tgt'])))
        m = copy.deepcopy(items)
        m[i]['tgt'] = '_not_in_tree_%d' % i
        out.append(('call_to_unplaced', i, m, ('c', m[i]['tgt'])))
    if len(names) >= 2:
        a, b = rnd.sample(names, 2)
        m = copy.deepcopy(items)
        for x in m:
            if x['kind'] in ('call', 'tail') and x['tgt'] in (a, b):
                x['tgt'] = b if x['tgt'] == a else a
        out.append(('call_swap_pair', -1, m, ('c', a)))
    for i in rnd.sample(rtc, min(1, len(rtc))):
        m = copy.deepcopy(items)
        m[i]['tgt'] = rnd.choice(sorted(n for n in set(I.libaddr) - {items[i]['tgt']} if n.startswith('?C?')))
        out.append(('call_rt_other', i, m, None))
    movdptr = [i for i in R if items[i]['kind'] == 'ins' and items[i]['tpl'][0][1] == 0x90]
    dabs = [i for i in movdptr if items[i]['tpl'][1][0] == 'abs']
    for i in rnd.sample(dabs, min(1, len(dabs))):
        m = copy.deepcopy(items)
        t = m[i]['tpl']
        v = ((t[1][1] << 8) | t[2][1]) + 1
        t[1], t[2] = ('abs', (v >> 8) & 0xFF, 'imm16hi'), ('abs', v & 0xFF, 'imm16lo')
        out.append(('xdata_abs+1', i, m, None))
    dsym = [i for i in movdptr if items[i]['tpl'][1][0] == 'sym'
            and not re.match(r'^\?C\d+$', items[i]['tpl'][1][1][0])]
    for i in rnd.sample(dsym, min(1, len(dsym))):
        nm = items[i]['tpl'][1][1][0]
        key = ('d', nm)
        uses = sum(1 for x in items for f in (x.get('tpl') or []) if f[0] == 'sym' and f[1][0] == nm)
        tag = '%s:%s' % ('known' if key in known else 'free', 'multi' if uses > 2 else 'single')
        m = copy.deepcopy(items)
        m[i]['tpl'] = [shift(f, nm) for f in m[i]['tpl']]
        out.append(('xdata_sym+1:' + tag, i, m, key))
        m = copy.deepcopy(items)
        for x in m:
            if x['kind'] == 'ins':
                x['tpl'] = [shift(f, nm) for f in x['tpl']]
        out.append(('xdata_symall+1:' + tag.split(':')[0], i, m, key))
        same = {nm} | {a for a, _ in items[i]['tpl'][1][1][3]}       # its own names are no rename
        ext = sorted(k[1] for k in known if k[0] == 'd' and not k[1].startswith('?') and k[1] not in same)
        m = copy.deepcopy(items)
        t = m[i]['tpl']
        o, part = rnd.choice(ext), t[1][1][2]
        t[1], t[2] = ('sym', (o, 0, part, ()), 'imm16hi'), ('sym', (o, 0, part, ()), 'imm16lo')
        out.append(('xdata_rename_known', i, m, ('d', o)))
    return out


def mk(mn, kind, text, **kw):
    return dict(mn=mn, labels=[], text=text, kind=kind, **kw)


def symf(it):
    return [(k, f) for k, f in enumerate(it.get('tpl') or []) if f[0] == 'sym' and not re.match(r'^\?C\d+$', f[1][0])]


def mine(func, items, rnd, known):
    """round s5's refuter: halves, renames, insertions, far swaps, folds, fall-ins"""
    out, R = [], real(items)
    ins = [i for i in R if items[i]['kind'] == 'ins']
    hl = [(i, k, f) for i in ins for k, f in symf(items[i]) if f[2] == 'imm8' and f[1][2] in ('HIGH', 'LOW')]
    for part in ('LOW', 'HIGH'):
        for i, k, f in spread([x for x in hl if x[2][1][2] == part], 2):
            m = copy.deepcopy(items)
            n, o, p, alts = f[1]
            m[i]['tpl'][k] = ('sym', (n, o + 1, p, tuple((a, d + 1) for a, d in alts)), 'imm8')
            out.append(('lo+1' if part == 'LOW' else 'hi+1', i, m, ('d', n, o, part)))
    ext = sorted(k[1] for k in known if k[0] == 'd')
    for nm in sorted({f[1][0] for _, _, f in hl})[:2]:
        o = rnd.choice([x for x in ext if x != nm]) if len(ext) > 1 else None
        if o is None:
            continue
        m = copy.deepcopy(items)
        for it in m:
            if it['kind'] == 'ins':
                it['tpl'] = [('sym', (o, f[1][1], f[1][2], ()), f[2])
                             if f[0] == 'sym' and f[1][0] == nm and f[2] == 'imm8' else f for f in it['tpl']]
        out.append(('pair_rename', -1, m, ('d', o)))
    dsym = [i for i in ins if items[i]['tpl'][0][1] == 0x90 and items[i]['tpl'][1][0] == 'sym'
            and not re.match(r'^\?C\d+$', items[i]['tpl'][1][1][0])]
    for i in spread(dsym, 1):
        m = copy.deepcopy(items)
        t = m[i]['tpl']
        part = t[1][1][2]
        t[1], t[2] = ('sym', ('?XD?NOSUCH', 0, part, ()), 'imm16hi'), ('sym', ('?XD?NOSUCH', 0, part, ()), 'imm16lo')
        out.append(('fresh_rename', i, m, ('d', '?XD?NOSUCH')))
    for i in [i for i in R if items[i]['labels'] and i > R[0]][:3]:
        m = copy.deepcopy(items)
        m.insert(i, mk('XJMP', 'jmp', 'XJMP ' + items[i]['labels'][0], tgt=items[i]['labels'][0]))
        out.append(('ins_xjmp_next', i, m, None))
    for n, i in enumerate(spread(R[1:], 3)):
        mn, text, op = [('CLR', 'CLR A', 0xE4), ('INC', 'INC A', 0x04), ('MOV', 'MOV A,R7', 0xEF),
                        ('NOP', 'NOP', 0x00)][(n + len(R)) % 4]
        m = copy.deepcopy(items)
        m.insert(i, mk(mn, 'ins', text, tpl=[('fix', op)]))
        out.append(('ins_one', i, m, None))
    for i in spread(R[1:-1], 2):
        m = copy.deepcopy(items)
        m.insert(i, mk('RET', 'ins', 'RET', tpl=[('fix', 0x22)]))
        out.append(('ins_ret', i, m, None))
    labs = sorted({lab for x in items for lab in x['labels']})
    for i in [i for i in R if items[i]['kind'] == 'jmp'][:2]:
        same = next((x['labels'] for x in items if items[i]['tgt'] in x['labels']), [])
        other = [lab for lab in labs if lab != items[i]['tgt'] and lab not in same]
        if other:
            m = copy.deepcopy(items)
            m[i]['tgt'] = rnd.choice(other)
            out.append(('jmp_label', i, m, None))
    for kind, want in (('dir+1', 'dir'), ('bit+1', 'bit')):
        c = [(i, k) for i in ins for k, f in enumerate(items[i]['tpl']) if f[0] == 'abs' and f[2] == want]
        for i, k in spread(c, 1):
            m = copy.deepcopy(items)
            f = m[i]['tpl'][k]
            m[i]['tpl'][k] = ('abs', (f[1] + 1) & 0xFF, want)
            out.append((kind, i, m, None))
    cj = [i for i in R if items[i]['kind'] == 'jcc' and items[i]['opc'] in {0xB4, 0xB6, 0xB7} | set(range(0xB8, 0xC0))]
    for i in spread([i for i in cj if items[i]['fields'] and items[i]['fields'][0][0] == 'abs'], 1):
        m = copy.deepcopy(items)
        f = m[i]['fields'][0]
        m[i]['fields'][0] = ('abs', (f[1] + 1) & 0xFF, f[2])
        out.append(('cjne_imm+1', i, m, None))
    dp = [i for i in ins if i + 1 < len(items) and items[i + 1]['kind'] == 'ins' and not items[i + 1]['labels']]
    for i in spread(dp, 2):
        m = copy.deepcopy(items)
        lab = m[i]['labels']
        del m[i:i + 2]
        if i < len(m):
            m[i]['labels'] = lab + m[i]['labels']
        out.append(('del_pair', i, m, None))
    sf = [(i, j) for i in ins for j in range(i + 2, i + 5) if j in ins and items[i]['tpl'] != items[j]['tpl']
          and all(items[x]['kind'] == 'ins' and not items[x]['labels'] for x in range(i + 1, j + 1))]
    for i, j in spread(sf, 2):
        m = copy.deepcopy(items)
        m[i]['tpl'], m[j]['tpl'], m[i]['text'], m[j]['text'] = m[j]['tpl'], m[i]['tpl'], m[j]['text'], m[i]['text']
        out.append(('swap_far', i, m, ('swap', j)))
    dws = [i for i in R if items[i]['kind'] == 'dw' and items[i]['val'][0] == 'sym'
           and re.match(r'^\?C\d+$', items[i]['val'][1][0])]
    for i in spread(dws, 1):
        other = [lab for lab in labs if lab != items[i]['val'][1][0]]
        m = copy.deepcopy(items)
        v = m[i]['val'][1]
        m[i]['val'] = ('sym', (rnd.choice(other), v[1], v[2], v[3]))
        out.append(('dw_label', i, m, None))
    for i in [i for i in R if items[i]['kind'] == 'tail'][:1]:
        m = copy.deepcopy(items)
        t = m[i]
        m[i:i + 1] = [dict(mn='CALL', labels=t['labels'], text='CALL ' + t['tgt'], kind='call', tgt=t['tgt']),
                      mk('RET', 'ins', 'RET', tpl=[('fix', 0x22)])]
        out.append(('tail_callret', i, m, None))
    for i in [i for i in R if items[i]['kind'] == 'call' and i + 1 < len(items) and items[i + 1]['kind'] == 'ins'
              and items[i + 1]['tpl'][0][1] == 0x22 and not items[i + 1]['labels']][:1]:
        m = copy.deepcopy(items)
        t = m[i]
        m[i:i + 2] = [dict(mn='JMP', labels=t['labels'], text='JMP ' + t['tgt'], kind='tail', tgt=t['tgt'])]
        out.append(('callret_tail', i, m, None))
    if any('fallin' in n for n in BASE[func][0]['notes']):
        for i in [i for i in R if items[i]['kind'] == 'call' and not items[i]['tgt'].startswith('?C?')
                  and i - 1 in ins and not items[i]['labels']]:
            m = copy.deepcopy(items)
            m[i]['tgt'] = '_not_placed_%d' % i
            out.append(('fallin_del', i, delete(m, i - 1), ('c', '_not_placed_%d' % i)))
    calls = [i for i in R if items[i]['kind'] in ('call', 'tail') and not items[i]['tgt'].startswith('?C?')]
    pairs = [(a, b) for a in calls for b in calls if a < b and items[a]['tgt'] != items[b]['tgt']]
    if pairs:
        a, b = rnd.choice(pairs)
        m = copy.deepcopy(items)
        m[a]['tgt'] = m[b]['tgt'] = '_one_unplaced'
        out.append(('call_unplaced2', a, m, ('c', '_one_unplaced')))
    return out


def mutants(f):
    items = LST[f]
    known = TREE.without(f).known()
    return lens(items) + refuter(f, items, random.Random(zlib.crc32(f.encode())), sorted(TREE.placed), known) \
        + mine(f, items, random.Random(zlib.crc32(('mine' + f).encode())), known)


def equiv(f, moved, r):
    """a half + 1 that gives the same byte at the base the unmutated verdict binds, at its address"""
    b0 = BASE[f][0]
    b = b0['binds'].get(moved[:2])
    if b is None or r.get('entry') != b0['entry']:
        return False
    sh = 8 if moved[3] == 'HIGH' else 0
    return ((b + moved[2] + 1) >> sh) & 0xFF == ((b + moved[2]) >> sh) & 0xFF


def classify(ctl, f, kind, i, items, m, moved, r, opn):
    v, k = r['verdict'], kind.split(':')[0]
    a, b = (items[i]['tpl'], items[moved[1]]['tpl']) if k == 'swap_far' else (None, None)
    same_op = a is not None and a[0] == b[0] and len(a) == len(b)
    if v == 'MISS' or v == 'CONST' and (k in CONSTOK or same_op):
        return 'ok'
    own = r.get('entry') == BASE[f][0]['entry']
    if k in FOLD and own:
        return 'fold'
    if k in ('hi+1', 'lo+1') and equiv(f, moved, r):
        return 'equiv'
    names = {o.split('@')[0].split('=')[0] for o in opn}
    need = {x['tgt'] for x, y in zip(items, m) if x.get('tgt') != y.get('tgt')} if k == 'call_swap_pair' \
        else {moved[1]} if moved and moved[0] in ('c', 'd') else None
    if need and need <= names and own:
        return 'open'
    return 'known' if (ctl, f, kind, str(i)) in KNOWN else 'FAIL'


def judge(f, items, near='row'):
    r, also, opn = so.judge_row(I, f, items, TREE, NEAR[f] if near == 'row' else near)
    return r, opn, so.line(I, r, also, opn)


def text(items, i):
    return items[i]['text'] if isinstance(i, int) and 0 <= i < len(items) else ''


def work(job):
    sub, f = job
    items, out = LST[f], []
    gen = []
    if sub == 'del':
        R = real(items)
        for i in R:
            pos = 'first' if i == R[0] else 'last' if i == R[-1] else 'mid'
            nxt = items[i]['kind'] == 'jmp' and i + 1 < len(items) and items[i]['tgt'] in items[i + 1]['labels']
            gen.append(('del:' + pos + (':jmp-to-next-label' if nxt else ''), i, delete(items, i), None))
    if sub == 'wrongpair':
        for kind, g in PAIRS.get(f, []):
            r, opn, ln = judge(f, LST[g])
            ok = r['verdict'] == 'MISS' or r['verdict'] == 'CONST' and kind != 'twin'
            twin = kind == 'twin' and r.get('entry') == BASE[f][0]['entry']
            out.append((f, kind, g, '', 'ok' if ok else 'twin' if twin else
                        'known' if (sub, f, kind, g) in KNOWN else 'FAIL', ln))
    gen += [x for x in mutants(f) if x[0].split(':')[0] in KINDS.get(sub, ())]
    for kind, i, m, moved in gen:
        if not real(m):
            out.append((f, kind, str(i), text(items, i), 'skip', 'EMPTY'))
            continue
        r, opn, ln = judge(f, m)
        out.append((f, kind, str(i), text(items, i), classify(sub, f, kind, i, items, m, moved, r, opn), ln))
    return out


def report(sub, res, cols=('func', 'kind', 'item', 'text', 'class', 's8match')):
    os.makedirs(DIR, exist_ok=True)
    with open('%s/%s.tsv' % (DIR, sub), 'w') as fo:
        fo.write('\t'.join(cols) + '\n')
        fo.writelines('\t'.join(x) + '\n' for x in res)
    for (k, v), n in sorted(collections.Counter((x[1], x[5].split()[0]) for x in res).items()):
        say(sub, '%-28s %-6s %d' % (k, v, n))
    c = collections.Counter(x[4] for x in res)
    say(sub, '%d judged: %s' % (len(res), ', '.join('%s %d' % kv for kv in sorted(c.items()))))
    seen = {(sub, x[0], x[1], x[2]) for x in res}
    for k in sorted(k for k in KNOWN if k[0] == sub and k not in seen):
        say(sub, 'ctl-known row not reproduced: %s' % ' '.join(k[1:]))
    for x in res:
        if x[4] in ('FAIL', 'known'):
            say(sub, '%s: %s' % (x[4], '  '.join(x[:4] + x[5:])))
    FAILS.extend(x for x in res if x[4] == 'FAIL')
    return res


def mutate(sub):
    if sub == 'wrongpair':
        pairs()
    res = report(sub, sorted(x for xs in pmap(work, [(sub, f) for f in GOOD]) for x in xs))
    if sub == 'shifts':
        # s4's matcher: one key per data operand, so callers, callees and extern users are not compared
        bind_sym, KINDS['alias'] = so.Matcher.bind_sym, {'xdata_sym+1', 'xdata_symall+1'}
        so.Matcher.bind_sym = lambda self, s, sym, part, val: self.bind(s, ('d', sym[0]), sym[1], part, val)
        try:
            off = sum(x[5].startswith('EXACT') for xs in pmap(work, [('alias', f) for f in GOOD]) for x in xs)
        finally:
            so.Matcher.bind_sym = bind_sym
        on = sum(x[5].startswith('EXACT') for x in res if x[1].startswith('xdata_sym'))
        say(sub, 'cross keys off: %d EXACT data symbol shifts, %d with them, %d fewer' % (off, on, off - on))


PAIRS = {}


def pairs():
    """round s5's refuter (my_wrongpair.py): twins (listings equal up to label names), two siblings
    of the same file, one function of another file"""
    def shape(f):
        lab, out = {lab: i for i, it in enumerate(LST[f]) for lab in it['labels']}, []
        for it in LST[f]:
            d = {k: v for k, v in it.items() if k not in ('labels', 'text')}
            if 'tgt' in d and d['tgt'] in lab:
                d['tgt'] = lab[d['tgt']]
            out.append(repr(sorted(d.items())))
        return tuple(out)
    allf = [f for f in ROWS if LST[f]]
    sh = {f: shape(f) for f in allf}
    groups = collections.defaultdict(list)
    for f in allf:
        groups[sh[f]].append(f)
    rnd, src = random.Random(5), {f: r['srcfile'] for f, r in ROWS.items()}
    for f in GOOD:
        p = PAIRS.setdefault(f, [])
        p += [('twin', g) for g in groups[sh[f]] if g != f]
        sib = sorted(g for g in allf if g != f and src[g] == src[f] and sh[g] != sh[f])
        p += [('sibling', g) for g in rnd.sample(sib, min(2, len(sib)))]
        p.append(('other', rnd.choice(sorted(g for g in allf if src[g] != src[f]))))


# ---------------------------------------------------------------- other entries, no hints
def other_entries(f):
    items, own, t, out = LST[f], BASE[f][0]['entry'], TREE.without(f), []
    for h in so.search(I, items, NEAR[f]):
        if h['entry'] == own:
            continue
        good, why = so.choose(I, f, items, [h], t)
        at, held = I.name(h['entry']), ' '.join(OWNER.get(h['entry'], [])) or 'no row'
        out.append((f, 'other-entry', at, h['verdict'],
                    'ok' if not good else 'known' if ('negctl', f, 'other-entry', at) in KNOWN else 'FAIL',
                    'rejected: ' + next(iter(why.values()))[1][:120] if not good else
                    'HOLDS %s %s, held by %s' % (good[0]['verdict'], at, held)))
    return out


OWNER = collections.defaultdict(list)


def negctl():
    for f, (r, _, _) in BASE.items():
        if r['verdict'] != 'MISS':
            OWNER[r['entry']].append(f)
    res = sorted(x for xs in pmap(other_entries, GOOD) for x in xs)
    report('negctl', res, ('func', 'kind', 'hit', 'byte_verdict', 'class', 'decision'))
    say('negctl', '%d listings, %d entries; %d hits at other entries in %d listings, %d hold'
        % (len(GOOD), len(I.entries), len(res), len({x[0] for x in res}), sum(x[4] != 'ok' for x in res)))


def hitless(f):
    return f, so.search(I, LST[f], None)


def suffixes(f):
    """the listing without its first k plain instructions, near = where that suffix starts"""
    items, out = LST[f], []
    q, k = BASE[f][0]['entry'], 0
    while k < 3 and items[k]['kind'] == 'ins' and I.code[q] == items[k]['tpl'][0][1] \
            and so.LEN[I.code[q]] == len(items[k]['tpl']):
        q, k = q + len(items[k]['tpl']), k + 1
        m = copy.deepcopy(items[k:])
        if not real(m):
            break
        m[0]['labels'] = []
        r, opn, ln = judge(f, m, near=q)
        cls = 'ok' if r['verdict'] == 'MISS' else 'known' if ('nohint', f, 'suffix', str(k)) in KNOWN else 'FAIL'
        out.append((f, 'suffix', str(k), '%s %s' % (I.name(q), 'entry' if q in I.targets else 'no-entry'), cls, ln))
    return out


def nohint():
    hits = dict(pmap(hitless, [f for f in ROWS if LST[f]]))
    t = so.place(I, {f: (ROWS[f]['srcfile'], LST[f], None) for f in hits}, hits)
    now = {r['func']: r['addr'] for r in t.rows}
    moved, lost = [], []
    for r in TREE.rows:
        if r['func'] not in now:
            lost.append(r)
        elif now[r['func']] != r['addr']:
            moved.append(r)
    new = sorted(set(now) - TREE.placed)
    with open(DIR + '/nohint-place.tsv', 'w') as fo:
        fo.write('func\taddr\taddr_without_hints\n')
        fo.writelines('%s\t%s\t%s\n' % (r['func'], I.name(r['addr']), I.name(now[r['func']]) if r['func'] in now
                                         else '-') for r in TREE.rows)
        fo.writelines('%s\t-\t%s\n' % (f, I.name(now[f])) for f in new)
    say('nohint', 'without addr hints: %d of %d placed rows placed alike, %d elsewhere, %d not placed; %d newly placed'
        % (len(TREE.rows) - len(moved) - len(lost), len(TREE.rows), len(moved), len(lost), len(new)))
    for r in moved:
        say('nohint', 'elsewhere: %s %s -> %s' % (r['func'], I.name(r['addr']), I.name(now[r['func']])))
    for r in lost:
        say('nohint', 'not placed: %s %s %s' % (r['func'], I.name(r['addr']), r['verdict']))
    for f in new:
        say('nohint', 'newly placed: %s %s' % (f, I.name(now[f])))
    report('nohint', sorted(x for xs in pmap(suffixes, [f for f in GOOD if BASE[f][0]['prefix'] == 0]) for x in xs))


# ---------------------------------------------------------------- the tree copy: cli, cache, stale
COPY = None


def tree_copy():
    """a copy of what s8match reads under DIR, with its own compile cache: sources and tables
    copied, the image, assets, the tools and tools/lib linked"""
    global COPY
    if COPY:
        return COPY
    os.makedirs(DIR, exist_ok=True)
    COPY = tempfile.mkdtemp(prefix='tree.', dir=DIR)
    rel = lambda p: os.path.join(COPY, os.path.relpath(p, ROOT))
    t = so.target.get(TGT)
    links = [ROOT + '/tools/' + x for x in ('s8match', 's8oracle.py', 'c51')] + [ROOT + '/tools/lib', t['img']]
    if os.path.isdir(t['assets']):
        links.append(t['assets'])
    for p in links:
        os.makedirs(os.path.dirname(rel(p)), exist_ok=True)
        os.symlink(p, rel(p))
    for p in (t['src'], t['decomp'], t['manifest'], t['place']):
        if not os.path.exists(rel(p)):
            os.makedirs(os.path.dirname(rel(p)), exist_ok=True)
            (shutil.copytree if os.path.isdir(p) else shutil.copy2)(p, rel(p))
    return COPY


def s8m(log, what, *args, target=TGT):
    """tools/s8match of the copy -> (rc, its output, compiles it ran)"""
    env = {k: v for k, v in os.environ.items() if k != 'C51MATCH_TARGET'}
    if target:
        env['C51MATCH_TARGET'] = target
    n = len(glob.glob(COPY + '/build/s8match/*/*.log'))
    p = subprocess.run([COPY + '/tools/s8match'] + list(args), capture_output=True, text=True, env=env,
                       stdin=subprocess.DEVNULL)
    out = (p.stdout + p.stderr).strip()
    new = len(glob.glob(COPY + '/build/s8match/*/*.log')) - n
    log.write('== %s\n$ C51MATCH_TARGET=%s s8match %s\n%s\nrc=%d compiles=%d\n' % (what, target, ' '.join(args), out,
                                                                                 p.returncode, new))
    return p.returncode, out, new


def expect(sub, what, ok, got):
    say(sub, '%-4s %s: %s' % ('ok' if ok else 'FAIL', what, got))
    if not ok:
        FAILS.append((sub, what, got))


def row_args(f, src, reg='-'):
    r = ROWS[f]
    return [r['addr'], src, f, reg] + r['directives'].split()


def cli():
    d = tree_copy() + '/cli'
    os.makedirs(d)
    for n, body in (('ok.c', 'void ok_fn(void)\n{\n}\n'), ('broken.c', 'void broken_fn(void)\n{\n  int x = ;\n}\n')):
        open('%s/%s' % (d, n), 'w').write(body)
    ok = [d + '/ok.c', 'ok_fn', '-', 'CODE', 'SMALL']
    with open(DIR + '/cli.txt', 'w') as log:
        for what, args, kw, want in (
                ('no arguments', [], {}, (1, 'usage: s8match')),
                ('three arguments', ['-', d + '/ok.c', 'ok_fn'], {}, (1, 'usage: s8match')),
                ('no target', ['-'] + ok, {'target': None}, (1, 'target None is not one of')),
                ('target ms2131 (c51match)', ['-'] + ok, {'target': 'ms2131'}, (1, 'target ms2131 is not one of')),
                ('address without an area', ['5D58'] + ok, {}, (1, 'is not C:')),
                ('missing .c', ['-', d + '/nosuch.c', 'f', '-'], {}, (0, 'MISS - compile-failed', 0)),
                ('missing .reg', ['-', d + '/ok.c', 'ok_fn', d + '/nosuch.reg'], {}, (0, 'MISS - compile-failed', 0)),
                ('syntax error', ['-', d + '/broken.c', 'broken_fn', '-'], {}, (0, 'MISS - compile-failed', 1)),
                ('function not in the listing', ['-', d + '/ok.c', 'nosuch', '-', 'CODE', 'SMALL'], {},
                 (0, 'MISS - function-not-in-listing', 1)),
                ('C51VER(959)', ['-'] + ok + ['C51VER(959)'], {}, (1, 'only C51VER(952) and C51VER(956)', 0))):
            rc, out, new = s8m(log, what, *args, **kw)
            good = rc == want[0] and (out == want[1] if rc == 0 else want[1] in out) \
                and (len(want) < 3 or new == want[2])
            expect('cli', what, good, 'rc %d, %s, %d compiles' % (rc, out.splitlines()[-1][:70], new))
        lg = sorted(glob.glob(COPY + '/build/s8match/ok/*.log'))
        expect('cli', 'one cached ok.c listing to plant banners in', len(lg) == 1, ' '.join(map(os.path.basename, lg)))
        for what, sub in (('cached log saying Eval', r'\1Eval Version'), ('cached log without a serial', r'\1')):
            t = open(lg[0]).read()
            open(lg[0], 'w').write(re.sub(r'(C51 COMPILER V\S+ - )SN: \S+', sub, t))
            rc, out, new = s8m(log, what, '-', *ok)
            expect('cli', what, rc == 1 and 'banner without a licence serial' in out and new == 0,
                   'rc %d, %s' % (rc, out[:70]))
            open(lg[0], 'w').write(t)
        n = glob.glob(COPY + '/build/s8match/*/*.log')
        expect('cli', 'compile logs with an SN line, none Eval', bool(n) and all(so.banner(x) for x in n),
               '%d logs' % len(n))


def cache():
    f, h, macro, val = 'video_status_get', 'ms213x_regs.h', 'VIDEO_MUTE', '0xF6E0'
    if f not in ROWS:
        return expect('cache', 'row %s' % f, False, 'not in the manifest')
    copied = {}

    def take(f, d):
        os.makedirs(d)
        src = os.path.join(I.src, ROWS[f]['srcfile'])
        for p in so.closure(src):
            if os.path.dirname(p) == os.path.realpath(I.src):
                copied[os.path.basename(p)] = shutil.copy2(p, d)
        return copied[os.path.basename(src)]
    d = tree_copy() + '/cache'
    base = so.line(I, *so.judge_row(I, f, listing(f), TREE, NEAR[f]))
    with open(DIR + '/cache.txt', 'w') as log:
        src = take(f, d + '/hdr')
        hp = d + '/hdr/' + h
        t = open(hp).read()
        rc, a, n1 = s8m(log, 'copy of %s and its headers' % ROWS[f]['srcfile'], *row_args(f, src))
        expect('cache', 'copy as in the source tree', rc == 0 and a == base and n1 == 1,
               '%s, %d compile' % (a[:60], n1))
        open(hp, 'w').write(re.sub(r'(#define\s+%s\s+)\S+' % macro, r'\g<1>' + val, t, count=1))
        rc, b, n2 = s8m(log, '%s %s in %s, the .c untouched' % (macro, val, h), *row_args(f, src))
        expect('cache', 'header edited: the verdict changes', rc == 0 and b != a and n2 == 1,
               '%s, %d compile' % (b[:60], n2))
        open(hp, 'w').write(t)
        rc, c, n3 = s8m(log, 'header back', *row_args(f, src))
        expect('cache', 'header back: the first verdict, from the cache', c == a and n3 == 0,
               '%s, %d compiles' % (c[:60], n3))
        g = next(g for g in ROWS if ROWS[g]['regfile'] not in ('', '-') and g in TREE.placed)
        src = take(g, d + '/reg')
        reg = shutil.copy2(os.path.join(I.src, ROWS[g]['regfile']), d + '/reg')
        ns = [s8m(log, '%s with a copy of %s' % (g, ROWS[g]['regfile']), *row_args(g, src, reg))]
        ns.append(s8m(log, 'again', *row_args(g, src, reg)))
        open(reg, 'a').write('\n')
        ns.append(s8m(log, 'a blank line appended to the .reg', *row_args(g, src, reg)))
        expect('cache', '.reg edit compiles again (%s)' % g, [x[2] for x in ns] == [1, 0, 1],
               'compiles %s; %s' % ([x[2] for x in ns], ns[2][1][:50]))


def stale():
    d = tree_copy()
    with open(DIR + '/stale.txt', 'w') as log:
        rc, a, _ = s8m(log, 'the copy as it is', '-', d + '/nosuch.c', 'f', '-')
        expect('stale', 'the copy stamps as the tree (s8match runs)', rc == 0 and a == 'MISS - compile-failed', a)
        hs = lambda r: sorted(p for p in so.closure(os.path.join(I.src, r['srcfile'])) if p.endswith('.h')
                              and os.path.dirname(p) == os.path.realpath(I.src))
        r = next(r for r in sorted(TREE.rows, key=lambda r: r['addr']) if hs(r))
        hp = os.path.join(d, os.path.relpath(I.src, ROOT), os.path.basename(hs(r)[0]))
        open(hp, 'a').write('/* s8ctl stale */\n')
        place = os.path.relpath(I.place, ROOT)
        h = os.path.basename(hp)
        rc, a, _ = s8m(log, '%s edited (%s includes it)' % (h, r['func']), '-', d + '/nosuch.c', 'f', '-')
        expect('stale', 'header %s edited' % h, rc == 1 and 'stale' in a and place in a, 'rc %d, %s' % (rc, a))
        os.rename(os.path.join(d, place), os.path.join(d, place) + '.away')
        rc, a, _ = s8m(log, 'place table moved away', '-', d + '/nosuch.c', 'f', '-')
        expect('stale', 'place table moved away', rc == 1 and 'no place table' in a and place in a,
               'rc %d, %s' % (rc, a))


if __name__ == '__main__':
    if set(RUN) - {'cli', 'cache', 'stale'}:
        calibrate()
    for sub in RUN:
        {'cli': cli, 'cache': cache, 'stale': stale, 'negctl': negctl, 'nohint': nohint}.get(sub, lambda: mutate(sub))()
    say('s8ctl', '%s: %d FAIL' % (' '.join(RUN), len(FAILS)))
    sys.exit(1 if FAILS else 0)
