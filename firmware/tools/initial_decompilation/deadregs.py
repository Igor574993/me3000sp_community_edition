# SPDX-License-Identifier: 0BSD
"""Safety check for a not-1:1 (__not_perfect_bin_) function: are the registers that hold
different values after each differing region dead?
usage: deadregs.py file.c FuncName [--void] [--allow r5,r6] [--callargs 0x1D0B8=1,...]
For every run of differing instructions (compare.py '*' lines) it takes the registers written by
those instructions on either side, then walks the ORIGINAL code from the end of the run along
every path (fall-through + branch targets). A register is dead on a path when it is written before
it is read; reading it, a call (bl/blx reads r0-r3) or a return (reads r0 unless --void) while it
is still live = UNSAFE. Conditional (IT) writes do not kill. Unknown instructions = UNSAFE.
--allow: registers renamed consistently over the whole function (callee-saved swap) - skipped,
check those by hand (push/pop lists must be equal).
Runs separated by <= 3 identical instructions are merged (and listed with --show for review).
Prints SAFE or the paths that fail."""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re, subprocess, sys

args = [a for a in sys.argv[1:] if not a.startswith('--')]
void = '--void' in sys.argv
callargs = {}
# argument counts of callees defined in src/ (verified code: a function never reads more
# argument registers than it has parameters; 64-bit / struct / variadic parameters -> 4)
def _src_callargs():
    import pathlib
    out = {}
    for f in pathlib.Path('src').rglob('*.c'):
        for m in re.finditer(r'^[A-Za-z_][\w \*]*?\b(\w+)\s*\(([^;{)]*)\)\s*\{', f.read_text(errors='replace').replace('\r\n', '\n'), re.M):
            name, ps = m.group(1), m.group(2).strip()
            if ps in ('', 'void'):
                n = 0
            elif re.search(r'long long|64|double|\.\.\.|_t\s+\w+\s*$', ps) and not re.search(r'int(8|16|32)_t|u(8|16|32)', ps):
                n = 4
            else:
                n = min(4, ps.count(',') + 1)
            out[name] = n
    return out
_byname = _src_callargs()
if '--callargs' in sys.argv:
    for kv in sys.argv[sys.argv.index('--callargs') + 1].split(','):
        k, v = kv.split('=')
        callargs[int(k, 16)] = int(v)
allow = set()
if '--allow' in sys.argv:
    allow = set(sys.argv[sys.argv.index('--allow') + 1].split(','))
out = subprocess.run([sys.executable, 'tools/initial_decompilation/compare.py', args[0], args[1]],
                     capture_output=True, text=True).stdout.splitlines()

ins = {}        # offset -> (diff, ours_text, orig_text)
enc = {}        # offset -> (ours hex, orig hex)
order = []
for l in out:
    m = re.match(r'([* ])\+([0-9A-F]+)\s+([0-9a-f]+)\s+(.*?)\s*\|\s*([0-9a-f]*)\s*(.*)$', l)
    if not m:
        continue
    off = int(m.group(2), 16)
    ins[off] = (m.group(1) == '*', m.group(4).strip().lower(), m.group(6).strip().lower())
    enc[off] = (m.group(3), m.group(5))
    order.append(off)
if not order:
    sys.exit('no compare output')
base = None
for off in order:
    t = ins[off][2]
    mm = re.search(r'\b(?:b|bl|beq|bne)(?:\.w)?\s+0x([0-9a-f]+)', t)
    if mm and not t.startswith('bl'):
        pass
# base address: firmware symbol address, from compare's right side branch targets is ambiguous,
# so take it from symbols.txt
sys.path.insert(0, 'tools/initial_decompilation')
import me3k
syms, _ = me3k.load_symbols()
base = syms[args[1]].addr
for _n, _c in _byname.items():
    if _n in syms and syms[_n].is_code:
        callargs.setdefault(syms[_n].addr & ~1, _c)
nxt = {order[i]: order[i + 1] for i in range(len(order) - 1)}

REG = r'\b(r1[0-2]|r[0-9]|lr|ip|sb|sl|fp)\b'
ALIAS = {'ip': 'r12', 'sb': 'r9', 'sl': 'r10', 'fp': 'r11'}

def regs(s):
    return [ALIAS.get(r, r) for r in re.findall(REG, s)]

def reglist(s):
    out = []
    for part in re.findall(r'\{([^}]*)\}', s)[0].split(','):
        part = part.strip()
        if '-' in part:
            a, b = part.split('-')
            out += ['r%d' % i for i in range(int(a[1:]), int(b[1:]) + 1)]
        elif part:
            out.append(ALIAS.get(part, part))
    return out

def effect(t):
    """(reads, writes, kind, target) for an original-side instruction text."""
    if not t:
        return None
    op = t.split()[0]
    rest = t[len(op):].strip()
    opb = op.split('.')[0]
    tgt = None
    mm = re.search(r'0x([0-9a-f]+)\s*$', rest)
    if mm:
        tgt = int(mm.group(1), 16)
    if opb in ('b',) or re.fullmatch(r'b(eq|ne|cs|cc|hs|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le)', opb):
        return [], [], 'jump' if opb == 'b' else 'cond', tgt
    if opb in ('cbz', 'cbnz'):
        return regs(rest.split(',')[0]), [], 'cond', tgt
    if opb in ('bl', 'blx'):
        n = callargs.get(tgt & ~1, 4) if tgt is not None else 4
        return ['r0', 'r1', 'r2', 'r3'][:n], ['r0', 'r1', 'r2', 'r3', 'r12', 'lr'], 'call', None
    if opb == 'bx':
        return (['r0'] if not void else []) + regs(rest), [], 'ret', None
    if opb == 'tbb' or opb == 'tbh':
        return regs(rest), [], 'unknown', None
    if opb == 'push':
        return reglist(rest), [], 'seq', None
    if opb == 'pop':
        rl = reglist(rest)
        if 'pc' in rest:
            return ([] if void else ['r0']), rl, 'ret', None
        return [], rl, 'seq', None
    if opb.startswith('it'):
        return [], [], 'it', len(opb) - 1
    if opb in ('nop',):
        return [], [], 'seq', None
    if opb.startswith(('str', 'stm', 'cmp', 'cmn', 'tst', 'teq')):
        r = regs(rest)
        w = []
        if '!' in rest or (opb.startswith('stm') and '!' in rest):
            w = [r[0]] if opb.startswith('stm') else []
        return r, w, 'seq', None
    if opb.startswith('ldm'):
        return regs(rest.split(',')[0]), reglist(rest), 'seq', None
    if opb.startswith('ldrd'):
        r = regs(rest)
        return r[2:], r[:2], 'seq', None
    if opb.startswith(('ldr', 'mov', 'mvn', 'add', 'sub', 'rsb', 'adc', 'sbc', 'and', 'orr', 'eor', 'bic',
                       'lsl', 'lsr', 'asr', 'ror', 'mul', 'mla', 'mls', 'sdiv', 'udiv', 'uxt', 'sxt',
                       'ubfx', 'sbfx', 'bfc', 'bfi', 'neg', 'adr', 'clz', 'rev', 'umull', 'smull', 'orn')):
        r = regs(rest)
        if not r and re.match(r'(add|sub)', opb) and rest.startswith('sp'):
            return [], [], 'seq', None          # add/sub sp,#n
        if not r:
            return None
        if 'pc' in rest.split(',')[0]:
            return None
        if opb.startswith(('umull', 'smull')):
            return r[2:], r[:2], 'seq', None
        reads = r[1:]
        nops = len([x for x in re.split(r',(?![^\[]*\])', rest) if x.strip()])
        if nops == 2 and re.match(r'(add|sub|adc|sbc|and|orr|orn|eor|bic|lsl|lsr|asr|ror|mul)', opb):
            reads = r          # two-operand form: rd = rd op x
        if opb.startswith(('bfi', 'bfc', 'mla', 'mls')) or opb.startswith('movt'):
            reads = r          # read-modify-write of rd
        if opb.startswith('ldr') and '!' in rest or (opb.startswith('ldr') and re.search(r'\],\s*#', rest)):
            return reads, [r[0], r[1]], 'seq', None
        return reads, [r[0]], 'seq', None
    return None

fails = []
visited_any = 0

def walk(start, live, path):
    """DFS over original code from offset start with set of live (must-not-be-read) registers."""
    global visited_any
    stack = [(start, frozenset(live), 0)]
    seen = set()
    while stack:
        off, lv, itc = stack.pop()
        while True:
            if not lv:
                break
            if (off, lv, itc) in seen:
                break
            seen.add((off, lv, itc))
            visited_any += 1
            if off not in ins:
                fails.append('%s: fell off function at +0x%X live %s' % (path, off, sorted(lv)))
                break
            t = ins[off][2]
            if not t:          # second half of a 4-byte instruction shown on its own line
                off = nxt.get(off, -1)
                continue
            e = effect(t)
            if e is None:
                fails.append('%s: +0x%X unknown "%s" live %s' % (path, off, t, sorted(lv)))
                break
            rd, wr, kind, tgt = e
            bad = lv & set(rd)
            if bad:
                fails.append('%s: +0x%X "%s" reads %s' % (path, off, t, sorted(bad)))
                break
            if kind == 'it':
                itc = tgt
                off = nxt.get(off, -1)
                continue
            cond = itc > 0
            if itc:
                itc -= 1
            if not cond:
                lv = lv - set(wr)
            if kind == 'ret':
                if not cond:
                    break
            if kind == 'unknown':
                fails.append('%s: +0x%X table branch "%s" live %s' % (path, off, t, sorted(lv)))
                break
            if kind in ('jump', 'cond') and tgt is not None:
                toff = tgt - base
                stack.append((toff, lv, 0))
                if kind == 'jump' and not cond:
                    break
            off = nxt.get(off, -1)

# differing runs
runs = []
cur = []
for off in order:
    if ins[off][0]:
        cur.append(off)
    elif cur:
        runs.append(cur)
        cur = []
if cur:
    runs.append(cur)
# merge runs separated by <= 3 identical instructions (one source statement)
merged = []
for r in runs:
    gap = order[order.index(merged[-1][-1]) + 1:order.index(r[0])] if merged else []
    if merged and len(gap) <= 3 and not any(re.match(r'(b|cb|pop|bx|tb)', ins[g][2] or '') for g in gap + [merged[-1][-1]]):
        merged[-1] = merged[-1] + order[order.index(merged[-1][-1]) + 1:order.index(r[0])] + r
    else:
        merged.append(r)
runs = merged
if '--rename' in sys.argv:
    # --rename r5:r6 : the compiled code is the original with these callee-saved registers
    # swapped everywhere. SAFE when every differing line becomes identical after the swap and
    # the push / pop lines are identical (so both registers are saved and restored).
    a_, b_ = sys.argv[sys.argv.index('--rename') + 1].split(':')
    def sw(t):
        t = re.sub(r'\b%s\b' % a_, '@A', t)
        t = re.sub(r'\b%s\b' % b_, a_, t)
        return t.replace('@A', b_)
    def n2(t):
        t = re.sub(r'^([a-z]+)\.w\b', r'\1', t)
        t = re.sub(r'^(asr|lsl|lsr|ror) (r\d+),(r\d+), ?\1 (#\S+)', r'\1 \2,\3,\4', t)
        t = re.sub(r'\b(push|pop) \{([^}]*)\}', lambda m: m.group(1) + ' {' + ','.join(sorted(reglist('{' + m.group(2) + '}'))) + '}', t)
        t = re.sub(r'#0x([0-9a-f]+)', lambda m: '#%d' % int(m.group(1), 16), t)
        t = re.sub(r'\b(bl?|b\w\w|cbn?z (r\d+),) ?\S+$', r'\1 T', t)
        t = re.sub(r'ldr (r\d+),(=\S+|\[0x[0-9a-f]+\])', r'ldr \1,=LIT', t)   # pool words: checked by verify
        return t.replace(' ', '')
    def uses(t):
        return re.search(r'\b(%s|%s)\b' % (a_, b_), t)
    def symmetric(t):      # push/pop naming both registers is unchanged by the swap
        return re.match(r'(push|pop)', t) and set(reglist(t)) >= {a_, b_}
    bad = [o for o in order if ins[o][1] and ins[o][2] and not ins[o][1].startswith(('dcd', 'dcw')) and (
           (ins[o][0] and n2(sw(ins[o][1])) != n2(ins[o][2])) or        # differing: equal after swap
           (not ins[o][0] and uses(ins[o][2]) and not symmetric(ins[o][2])))]   # identical bytes: must not use them
    for o in bad:
        print('+0x%X differs after rename: "%s" vs "%s"' % (o, ins[o][1], ins[o][2]))
    pp = [o for o in order if re.match(r'(push|pop)', ins[o][2]) and n2(ins[o][1]) != n2(ins[o][2])]
    for o in pp:
        print('+0x%X push/pop differs' % o)
    print('SAFE (consistent rename %s<->%s)' % (a_, b_) if not bad and not pp else 'UNSAFE')
    sys.exit(0)


def same_reordered(run):
    """The differing lines of the run are the same instructions (same registers) in another
    order, none reads what another writes, and at most one is a literal load (so a literal
    cannot have moved to another register) -> the state after the run is identical."""
    def n(t):
        return re.sub(r'ldr (r\d+),(=\S+|\[0x[0-9a-f]+\])', r'ldr \1,=LIT', re.sub(r'^([a-z]+)\.w\b', r'\1', t)).replace(' ', '')
    a = [n(ins[o][1]) for o in run if ins[o][0] and ins[o][1]]
    b = [n(ins[o][2]) for o in run if ins[o][0] and ins[o][2]]
    if sorted(a) != sorted(b) or sum('=LIT' in x for x in a) > 1:
        return False
    effs = [effect(ins[o][2]) for o in run if ins[o][0] and ins[o][2]]
    if any(e is None or e[2] != 'seq' for e in effs):
        return False
    for i, e in enumerate(effs):
        for j, f in enumerate(effs):
            if i != j and set(e[1]) & (set(f[0]) | set(f[1])):
                return False
    return True


def renamed(run):
    """Is there one register bijection P with P(ours) == orig for every differing line of the
    run? Literal loads compare by pool slot (imm field of the encoding), so the same word.
    Registers read before they are written in the run (live-in, equal on entry) and registers of
    the identical lines inside the run must be fixed points of P."""
    P = {}
    def norm(t, o, side):
        t = re.sub(r'^([a-z]+)\.w\b', r'\1', t)
        t = re.sub(r'#0x([0-9a-f]+)', lambda m: '#%d' % int(m.group(1), 16), t)
        if re.match(r'ldr r\d+,(=|\[0x)', t):
            h = enc[o][side]
            t = 'ldr ' + regs(t)[0] + ',=SLOT' + (h[-2:] if len(h) == 4 else h[-3:])
        t = re.sub(r'\b(bl?|b\w\w|cbn?z (r\d+),) ?\S+$', r'\1 T', t)
        return t.replace(' ', '')
    for o in run:
        if not ins[o][0]:
            continue
        a, b = norm(ins[o][1], o, 0), norm(ins[o][2], o, 1)
        ra, rb = re.findall(r'\br\d+\b', a), re.findall(r'\br\d+\b', b)
        if re.sub(r'\br\d+\b', 'R', a) != re.sub(r'\br\d+\b', 'R', b) or len(ra) != len(rb):
            return None
        for x, y in zip(ra, rb):
            if P.setdefault(x, y) != y:
                return None
    if len(set(P.values())) != len(P):
        return None
    moved = {x for x, y in P.items() if x != y}
    done = set()
    for o in run:
        e = effect(ins[o][1])
        if e is None:
            return None
        if not ins[o][0] and set(regs(ins[o][1])) & moved:
            return None             # identical line using a renamed register
        if (set(e[0]) - done) & moved:
            return None             # live-in value read through a renamed register
        done |= set(e[1])
    return P


def pool_addr(off, h):
    """Absolute function offset of the literal word an ldr-literal at off loads (PC-relative)."""
    pc = (off + 4) & ~3
    if len(h) == 4:
        return pc + (int(h, 16) & 0xFF) * 4
    hw1, hw2 = int(h[:4], 16), int(h[4:8], 16)
    imm = hw2 & 0xFFF
    return pc + imm if hw1 & 0x80 else pc - imm


FLAGSET = ('mov', 'mvn', 'add', 'sub', 'rsb', 'adc', 'sbc', 'and', 'orr', 'orn', 'eor', 'bic',
           'lsl', 'lsr', 'asr', 'ror', 'mul', 'neg')
COMMUT = ('add', 'and', 'orr', 'eor', 'mul')


def symexec(run, side):
    """Symbolic execution of the run's instructions on one side. Returns (regs, stores, flags)
    or raises ValueError for anything it cannot model."""
    R = {}
    stores = []
    memv = [0]
    flags = [('in-flags',)]

    def val(r):
        return R.get(r, ('in', r))

    def operand(x):
        x = x.strip()
        if re.fullmatch(r'#-?(0x[0-9a-f]+|\d+)', x):
            return int(x[1:], 0)
        r = regs(x)
        if len(r) == 1 and re.fullmatch(r'(r\d+|r1[0-2]|ip|sb|sl|fp)', x):
            return val(r[0])
        m = re.fullmatch(r'(r\d+),? ?(lsl|lsr|asr|ror) ?#(0x[0-9a-f]+|\d+)', x)
        if m:
            return ('shift', m.group(2), val(m.group(1)), int(m.group(3), 0))
        raise ValueError('operand ' + x)

    def addr(x, o):
        inner = re.fullmatch(r'\[(.*)\]', x.strip())
        if not inner:
            raise ValueError('address ' + x)
        parts = [p.strip() for p in inner.group(1).split(',')]
        base = ('sp',) if parts[0] == 'sp' else val(regs(parts[0])[0])
        if len(parts) == 1:
            return ('a', base, 0)
        if parts[1].startswith('#'):
            return ('a', base, int(parts[1][1:], 0))
        idx = val(regs(parts[1])[0])
        k = 0
        if len(parts) == 3:
            k = int(re.search(r'#(0x[0-9a-f]+|\d+)', parts[2]).group(1), 0)
        if k == 0:
            return ('ax',) + tuple(sorted([base, idx], key=repr))
        return ('ax', base, idx, k)

    for o in run:
        t = ins[o][side]
        if not t or t.startswith(('dcd', 'dcw')):
            continue
        t = re.sub(r'^(asr|lsl|lsr|ror)(s?)(\.w)? (r\d+),(r\d+), ?\1 (#\S+)', r'\1\2 \4,\5,\6', t)
        op = t.split()[0]
        rest = t[len(op):].strip()
        opb = op.split('.')[0]
        ops = [x for x in re.split(r',(?![^\[]*\])', rest) if x.strip()]
        if opb in ('nop',):
            continue
        if re.match(r'ldr[a-z]*$', opb) and ops and re.match(r'(=|\[0x)', ops[1].strip()):
            R[regs(ops[0])[0]] = ('lit', pool_addr(o, enc[o][side - 1]))
            continue
        m = re.fullmatch(r'ldr(b|h|sb|sh)?', opb)
        if m and len(ops) == 2:
            R[regs(ops[0])[0]] = ('ld', m.group(1) or 'w', addr(ops[1], o), memv[0])
            continue
        m = re.fullmatch(r'str(b|h)?', opb)
        if m and len(ops) == 2:
            stores.append((m.group(1) or 'w', addr(ops[1], o), val(regs(ops[0])[0])))
            memv[0] += 1
            continue
        if opb in ('cmp', 'cmn', 'tst', 'teq'):
            flags[0] = (opb, operand(ops[0]), operand(ops[1]))
            continue
        if re.fullmatch(r'(uxt|sxt)(b|h)', opb) or opb in ('rev', 'clz'):
            R[regs(ops[0])[0]] = (opb, operand(ops[1]))
            continue
        base = None
        for b in FLAGSET:
            if opb in (b, b + 's') or (b == 'mov' and opb in ('movw', 'movt')):
                base = b
        if base is None:
            for b in ('ubfx', 'sbfx', 'bfi', 'bfc', 'mla', 'mls', 'sdiv', 'udiv'):
                if opb == b:
                    base = b
        if base is None:
            raise ValueError('cannot model "%s"' % t)
        if opb == 'movt':
            raise ValueError('movt')
        rd = regs(ops[0])[0]
        srcs = [operand(x) for x in ops[1:]]
        if base in ('bfi', 'bfc', 'mla', 'mls'):
            srcs = [val(rd)] + srcs
        elif len(ops) == 2 and base not in ('mov', 'mvn', 'neg'):
            srcs = [val(rd)] + srcs           # two-operand form rd = rd op x
        if base == 'mov':
            v = srcs[0]
        elif base == 'rsb' and len(srcs) == 2 and srcs[1] == 0:
            v = ('neg', srcs[0])
        elif base == 'neg':
            v = ('neg', srcs[0])
        elif base in COMMUT and len(srcs) == 2:
            v = (base,) + tuple(sorted(srcs, key=repr))
        else:
            v = (base,) + tuple(srcs)
        R[rd] = v
        if opb == base + 's' or (opb == 'movs'):
            flags[0] = ('nz', base, v)
    return R, stores, flags[0]


def sym_compare(run):
    """None when the run cannot be modelled; else the set of registers whose final values differ
    (after checking stores and flags are identical)."""
    try:
        Ra, Sa, Fa = symexec(run, 1)
        Rb, Sb, Fb = symexec(run, 2)
    except (ValueError, IndexError) as e:
        return None, str(e)
    if Sa != Sb:
        return None, 'stores differ'
    if Fa != Fb:
        return None, 'flags differ'
    diff = {r for r in set(Ra) | set(Rb) if Ra.get(r, ('in', r)) != Rb.get(r, ('in', r))}
    return diff, None


for run in runs:
    # the run's own last instruction may be a branch: model everything before it
    body = run
    le = effect(ins[run[-1]][2])
    if le and le[2] in ('jump', 'cond'):
        ta = re.search(r'0x([0-9a-f]+)\s*$', ins[run[-1]][1])
        if not ta or int(ta.group(1), 16) + base != le[3] or ins[run[-1]][1].split()[0].split('.')[0] != ins[run[-1]][2].split()[0].split('.')[0]:
            fails.append('run +0x%X: branch differs' % run[0])
            continue
        body = run[:-1]
    D, why = sym_compare(body)
    if D is None:
        fails.append('run +0x%X: not proven equivalent (%s) - review by hand' % (run[0], why))
        continue
    D -= allow
    print('run +0x%X: same stores and flags; registers that differ after it: %s' % (run[0], sorted(D) or 'none'))
    if not D:
        continue
    written = set()
    for off in run:
        for side in (1, 2):
            e = effect(ins[off][side])
            if e is None:
                if ins[off][side]:
                    fails.append('run +0x%X: cannot decode "%s"' % (run[0], ins[off][side]))
                continue
            written |= set(e[1])
    written -= allow
    end = nxt.get(run[-1], -1)
    # a run ending in a branch: continue from that branch's effect (walk handles it via the
    # last instruction itself, so start at the last instruction but with nothing live; simpler:
    # start after the run, plus the branch target when the run's last original insn branches)
    last = ins[run[-1]][2]
    e = effect(last)
    starts = []
    if e and e[2] in ('jump', 'cond') and e[3] is not None:
        starts.append(e[3] - base)
        if e[2] == 'cond':
            starts.append(end)
    elif e and e[2] == 'ret':
        if not void and 'r0' in D:
            fails.append('run +0x%X ends in return with r0 different' % run[0])
    else:
        starts.append(end)
    for s in starts:
        walk(s, D, 'run +0x%X' % run[0])
for f in fails:
    print(f)
print('SAFE' if not fails else 'UNSAFE', '(%d runs)' % len(runs))
