# SPDX-License-Identifier: 0BSD
"""Translation validation for __not_perfect_bin_ functions: proves that the compiled function
computes exactly what the original does when they differ only in register allocation.

usage: regmap.py file.c FuncName [-v]

Both sides are disassembled by the same fromelf: the original bytes (at the compiled layout,
same size required) are assembled with armasm DCI/DCD into an object first. Then both control
flow graphs are walked in lockstep from the entry, carrying a register correspondence M
(compiled register -> original register holding the same value; identity on entry):
  - every instruction pair must be the same operation with the same non-register operands
    (immediates, offsets, shifts, branch targets, pool slots);
  - every register read must correspond under M (so stores write the same value to the same
    address - memory and stack stay identical - and comparisons set the same flags);
  - a write maps the two destination registers to each other (IT-conditional writes keep a
    pair only if it already corresponded);
  - a call needs its argument registers r0..r(n-1) to be identity-mapped (n from the callee's
    definition in src/, else 4), then r0-r3, r12, lr are clobbered and r0 = r0 (result);
  - push needs identity for the pushed registers, pop restores identity; a return needs r0
    identity (unless the function is void) and r4-r11 identity;
  - at control-flow joins the correspondences are intersected, to a fixpoint;
  - literal-pool / data words must be byte-identical except relocated words (checked by verify).
Prints PROVEN or the first failure. Anything it cannot model (table branches, ldm/stm with
writeback ...) is a failure: review by hand then."""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import me3k

REGS = ['r%d' % i for i in range(13)] + ['lr']
# argument registers of ARM run-time ABI helpers (fixed by the AEABI spec, IHI 0043)
AEABI = {'__aeabi_memcpy': 3, '__aeabi_memcpy4': 3, '__aeabi_memcpy8': 3, '__aeabi_memmove': 3,
         '__aeabi_memmove4': 3, '__aeabi_memmove8': 3, '__aeabi_memset': 3, '__aeabi_memset4': 3,
         '__aeabi_memset8': 3, '__aeabi_memclr': 2, '__aeabi_memclr4': 2, '__aeabi_memclr8': 2,
         '__aeabi_uidiv': 2, '__aeabi_idiv': 2, '__aeabi_uidivmod': 2, '__aeabi_idivmod': 2,
         '__aeabi_ldivmod': 4, '__aeabi_uldivmod': 4, '__aeabi_llsl': 3, '__aeabi_llsr': 3, '__aeabi_lasr': 3,
         '__aeabi_lmul': 4, '__aeabi_i2f': 1, '__aeabi_ui2f': 1, '__aeabi_f2iz': 1, '__aeabi_f2uiz': 1,
         '__aeabi_fadd': 2, '__aeabi_fsub': 2, '__aeabi_fmul': 2, '__aeabi_fdiv': 2,
         '__aeabi_i2d': 1, '__aeabi_ui2d': 1, '__aeabi_d2iz': 2, '__aeabi_d2uiz': 2, '__aeabi_f2d': 1,
         '__aeabi_d2f': 2, '__aeabi_dadd': 4, '__aeabi_dsub': 4, '__aeabi_dmul': 4, '__aeabi_ddiv': 4}
CALLEE_SAVED = ['r%d' % i for i in range(4, 12)]
RX = re.compile(r'\b(r1[0-2]|r[0-9]|sp|lr|pc)\b')


def src_defs():
    """name -> (number of argument registers, returns_void) for functions defined in src/."""
    out = {}
    for f in (me3k.RE / 'src').rglob('*.c'):
        t = f.read_text(errors='replace').replace('\r\n', '\n')
        for m in re.finditer(r'^([A-Za-z_][\w \*]*?)\b(\w+)\s*\(([^;{)]*)\)\s*\{', t, re.M):
            ret, name, ps = m.group(1).strip(), m.group(2), m.group(3).strip()
            if ps in ('', 'void'):
                n = 0
            elif re.search(r'\.\.\.|long long|int64|uint64|double', ps):
                n = 4
            else:
                n = min(4, ps.count(',') + 1)
                if re.search(r'\b[A-Z]\w*_t\s+\w+\s*(,|$)', ps) and not re.search(r'\*', ps):
                    n = 4          # struct passed by value: may use more registers
            out[name] = (n, re.sub(r'\bstatic\b|\binline\b|__\w+', '', ret).strip() == 'void')
    return out


def assemble_original(fw, base, sec, tmpdir):
    """Object whose section holds the original bytes with the compiled instruction layout."""
    lines = ['\tAREA |i.orig|, CODE, READONLY, ALIGN=2', '\tTHUMB', '\tEXPORT orig', 'orig']
    for i in sec.insns:
        a = base + i.off - me3k.FLASH_BASE
        if i.mnemonic.startswith('DCD'):
            lines.append('\tDCD 0x%08X' % int.from_bytes(fw[a:a + 4], 'little'))
        elif i.mnemonic.startswith('DCW') or i.size == 2 and i.mnemonic.startswith('DC'):
            lines.append('\tDCW 0x%04X' % int.from_bytes(fw[a:a + 2], 'little'))
        elif i.mnemonic.startswith('DCB'):
            lines.append('\tDCB 0x%02X' % fw[a])
        elif i.size == 2:
            lines.append('\tDCI.N 0x%04X' % int.from_bytes(fw[a:a + 2], 'little'))
        else:
            hw1 = int.from_bytes(fw[a:a + 2], 'little')
            hw2 = int.from_bytes(fw[a + 2:a + 4], 'little')
            lines.append('\tDCI.W 0x%04X%04X' % (hw1, hw2))
    lines.append('\tEND')
    s = tmpdir / '_regmap_orig.s'
    s.write_text('\n'.join(lines) + '\n')
    o = tmpdir / '_regmap_orig.o'
    ok, msgs = me3k.compile_c(s, o)
    if not ok:
        raise SystemExit('armasm failed: ' + ' / '.join(msgs[:3]))
    return me3k.read_object(o)['orig']


class Fail(Exception):
    pass


_GROWS = None
_ARITY = {}


def rw(text):
    """Conservative (reads, writes, kind, target) for one fromelf instruction text; kind is
    seq / jump / cond / call / ret / stop (stop = cannot follow)."""
    mn = text.split()[0].upper().split('.')[0]
    body = text[len(text.split()[0]):].split(';')[0]
    r = RX.findall(body)
    ops = split_ops(body)
    t = target(text)
    if mn in ('BL', 'BLX'):
        return [], [], 'call', t
    if mn == 'B':
        return [], [], 'jump', t
    if re.fullmatch('B' + COND, mn):
        return [], [], 'cond', t
    if mn in ('CBZ', 'CBNZ'):
        return r[:1], [], 'cond', t
    if mn == 'BX' or (mn == 'POP' and 'pc' in r):
        return ['r0'], [x for x in reglist(ops[0]) if x != 'pc'] if mn == 'POP' else [], 'ret', None
    if mn.startswith('IT') or mn == 'NOP':
        return [], [], 'seq', None
    if mn in ('TBB', 'TBH') or mn.startswith(('LDM', 'STM')):
        return r, [], 'stop', None
    if mn == 'PUSH':
        return r, [], 'seq', None
    if mn == 'POP':
        return [], reglist(ops[0]), 'seq', None
    if mn.startswith(('STR', 'CMP', 'CMN', 'TST', 'TEQ')):
        return r, [], 'seq', None
    if mn.startswith('LDRD'):
        return r[2:], r[:2], 'seq', None
    if mn.startswith('LDR'):
        return r[1:], r[:1], 'seq', None
    if mn in ('UMULL', 'SMULL'):
        return r[2:], r[:2], 'seq', None
    if not r:
        return [], [], 'stop', None
    two = len([x for x in ops if not re.match(r'(LSL|LSR|ASR|ROR|RRX)\b', x)]) == 2
    if mn in ('BFI', 'BFC', 'MOVT') or mn.startswith(('UMLAL', 'SMLAL')) or (
            two and re.match('|'.join(ALU2), mn)):
        return r, r[:1], 'seq', None
    return r[1:], r[:1], 'seq', None


def callee_arity(addr, fw, defs_by_addr, depth=0):
    """Number of argument registers the original function at addr can read (r0..r3 read before
    written on some path, calls included). Defined-in-src callees use their C definition."""
    global _GROWS
    addr &= ~1
    if addr in defs_by_addr:
        return defs_by_addr[addr]
    if addr in _ARITY:
        return _ARITY[addr]
    if depth > 4:
        return 4
    _ARITY[addr] = 4                      # recursion guard (conservative)
    if _GROWS is None:
        _GROWS = me3k.ghidra_insns()
    try:
        rows = me3k.function_insns(_GROWS, addr)
    except SystemExit:
        return 4
    lines = ['\tAREA |i.orig|, CODE, READONLY, ALIGN=2', '\tTHUMB', '\tEXPORT orig', 'orig']
    if addr % 4:
        lines = ['\tAREA |i.orig|, CODE, READONLY, ALIGN=1', '\tTHUMB', '\tEXPORT orig', 'orig']
    for g in rows:
        a = g.addr - me3k.FLASH_BASE
        if g.size == 2:
            lines.append('\tDCI.N 0x%04X' % int.from_bytes(fw[a:a + 2], 'little'))
        elif g.size == 4:
            lines.append('\tDCI.W 0x%04X%04X' % (int.from_bytes(fw[a:a + 2], 'little'),
                                                int.from_bytes(fw[a + 2:a + 4], 'little')))
        else:
            return 4
    lines.append('\tEND')
    s = me3k.OBJ_DIR / '_regmap_callee.s'
    s.write_text('\n'.join(lines) + '\n')
    o = me3k.OBJ_DIR / '_regmap_callee.o'
    ok, _ = me3k.compile_c(s, o)
    if not ok:
        return 4
    ins = {i.off: i for i in me3k.read_object(o)['orig'].insns}
    used = set()
    seen = set()
    stack = [(0, frozenset(['r0', 'r1', 'r2', 'r3']))]
    while stack:
        off, un = stack.pop()
        while un and (off, un) not in seen:
            seen.add((off, un))
            if off not in ins:
                used |= un
                break
            rd_, wr_, kind, t = rw(ins[off].text)
            if kind == 'stop':
                used |= un
                break
            if kind == 'call':
                n = callee_arity(addr + t, fw, defs_by_addr, depth + 1) if t is not None else 4
                used |= un & {'r%d' % k for k in range(n)}
                un = un - {'r0', 'r1', 'r2', 'r3'}
                off += ins[off].size
                continue
            used |= un & set(rd_)
            if kind == 'ret':
                break
            un = un - set(wr_)
            if kind in ('jump', 'cond'):
                if t is None:
                    used |= un
                    break
                stack.append((t, un))
                if kind == 'jump':
                    break
            off += ins[off].size
    n = max([int(x[1]) + 1 for x in used], default=0)
    _ARITY[addr] = n
    return n


def split_ops(rest):
    rest = rest.split(';')[0].strip()
    out, depth, cur = [], 0, ''
    for ch in rest:
        if ch in '[{':
            depth += 1
        elif ch in ']}':
            depth -= 1
        if ch == ',' and depth == 0:
            out.append(cur.strip())
            cur = ''
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def reglist(s):
    r = []
    for part in s.strip('{} !^').split(','):
        part = part.strip()
        if '-' in part:
            a, b = part.split('-')
            r += ['r%d' % k for k in range(int(a[1:]), int(b[1:]) + 1)]
        elif part:
            r.append(part)
    return r


def target(text):
    m = re.search(r';\s*0x([0-9a-f]+)\s*$', text)
    return int(m.group(1), 16) if m else None


COND = r'(EQ|NE|CS|CC|HS|LO|MI|PL|VS|VC|HI|LS|GE|LT|GT|LE|AL)'
ALU2 = ('ADD', 'ADC', 'SUB', 'SBC', 'AND', 'ORR', 'ORN', 'EOR', 'BIC', 'LSL', 'LSR', 'ASR', 'ROR', 'MUL')


def classify(mn):
    """base mnemonic (no .W, no S/condition suffix kept separately)."""
    m = mn.upper().split('.')[0]
    return m


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('-')]
    src, fn = Path(args[0]), args[1]
    verbose = '-v' in sys.argv
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    base = syms[fn].addr
    tmp = me3k.OBJ_DIR
    obj = tmp / '_regmap.o'
    ok, msgs = me3k.compile_c(src, obj)
    if not ok:
        raise SystemExit('armcc failed: ' + ' / '.join(m for m in msgs if 'Error' in m)[:300])
    sec = me3k.read_object(obj)[fn]
    orig = assemble_original(fw, base, sec, tmp)
    A = {i.off: i for i in sec.insns}
    B = {i.off: i for i in orig.insns}
    defs = src_defs()
    defs_by_addr = {syms[n].addr & ~1: v[0] for n, v in defs.items() if n in syms and syms[n].is_code}
    reloc_sym = {r.offset: r.sym for r in sec.relocs}
    nargs_self, void_self = defs.get(fn, (4, False))
    relocs = {r.offset for r in sec.relocs}

    # data words: identical except relocated ones
    for i in sec.insns:
        if i.mnemonic.startswith('DC') and i.off not in relocs:
            a = base + i.off - me3k.FLASH_BASE
            if bytes(sec.data[i.off:i.off + i.size]) != fw[a:a + i.size]:
                print('FAIL data word +0x%X differs' % i.off)
                return 1
    for o, i in A.items():
        if o not in B or B[o].size != i.size:
            print('FAIL layout differs at +0x%X' % o)
            return 1

    def norm(t, off=None):
        t = t.split(';')[0].strip()
        if off is not None:
            t = re.sub(r'\[pc,#(0x[0-9a-f]+|\d+)\]', lambda m: '[POOL_%X]' % (((off + 4) & ~3) + int(m.group(1), 0)), t)
            t = re.sub(r'\[pc,#-(0x[0-9a-f]+|\d+)\]', lambda m: '[POOL_%X]' % (((off + 4) & ~3) - int(m.group(1), 0)), t)
        return RX.sub('R', t).replace(' ', '')

    def step(o, M, pair=None):
        """Process the instruction pair at offset o under correspondence M (dict). Returns list
        of (successor offset, new M)."""
        a, b = pair if pair else (A[o], B[o])
        ta, tb = a.text, b.text
        mn = classify(a.mnemonic)
        if mn.startswith('DC'):
            raise Fail('+0x%X: executes into data' % o)
        if mn != classify(b.mnemonic):
            raise Fail('+0x%X: different operation "%s" / "%s"' % (o, ta, tb))
        nxt = o + a.size
        # calls (relocated in ours: names differ in text; target checked by verify)
        if mn in ('BL', 'BLX'):
            callee = reloc_sym.get(o, ta.split()[1] if len(ta.split()) > 1 else '')
            if callee in AEABI:
                n = AEABI[callee]
            elif callee in defs:
                n = defs[callee][0]
            elif callee in syms:
                n = callee_arity(syms[callee].addr, fw, defs_by_addr)
            elif re.search(r'\{pc\}([+-])0x([0-9a-f]+)', ta):
                mm = re.search(r'\{pc\}([+-])0x([0-9a-f]+)', ta)      # fromelf {pc} = this instruction
                n = callee_arity(base + o + (1 if mm.group(1) == '+' else -1) * int(mm.group(2), 16), fw, defs_by_addr)
            else:
                n = 4
            for k in range(n):
                r = 'r%d' % k
                if M.get(r) != r:
                    raise Fail('+0x%X: call %s argument %s does not correspond' % (o, callee, r))
            M = {x: y for x, y in M.items() if x not in ('r0', 'r1', 'r2', 'r3', 'r12', 'lr')
                 and y not in ('r0', 'r1', 'r2', 'r3', 'r12', 'lr')}
            M['r0'] = 'r0'
            return [(nxt, M)]
        if norm(ta, a.off) != norm(tb, b.off):
            # branches: same target required (texts include {pc}+x which is equal at equal offsets)
            raise Fail('+0x%X: operands differ "%s" / "%s"' % (o, ta, tb))
        ra = RX.findall(ta.split(';')[0])
        rb = RX.findall(tb.split(';')[0])
        if len(ra) != len(rb):
            raise Fail('+0x%X: register count differs' % o)
        ops_a = split_ops(ta[len(a.mnemonic):])
        itc = M.pop('#it', 0)
        cond = itc > 0
        if cond:
            itc -= 1
        M = dict(M)

        def rd(x, y):
            if x in ('sp', 'pc') or y in ('sp', 'pc'):
                if x != y:
                    raise Fail('+0x%X: sp/pc differs' % o)
                return
            if M.get(x) != y:
                raise Fail('+0x%X: "%s" / "%s" reads %s / %s which do not correspond' % (o, ta, tb, x, y))

        def wr(x, y):
            if x in ('sp', 'pc') or y in ('sp', 'pc'):
                if x != y:
                    raise Fail('+0x%X: sp/pc write differs' % o)
                return
            if cond and M.get(x) == y:
                return
            for k in [k for k, v in M.items() if k == x or v == y]:
                del M[k]
            if not cond:
                M[x] = y

        def done(succ):
            out = []
            for s in succ:
                m2 = dict(M)
                if itc and s == nxt:
                    m2['#it'] = itc
                out.append((s, m2))
            return out

        pairs = list(zip(ra, rb))
        if mn == 'NOP':
            return done([nxt])
        if mn.startswith('IT'):
            M['#it'] = len(mn) - 1
            return [(nxt, dict(M))]
        # branches
        if re.fullmatch(r'B' + COND + '?', mn) or mn == 'B':
            t = target(ta)
            if t is None or t != target(tb):
                raise Fail('+0x%X: branch target' % o)
            if mn == 'B' and not cond:
                return done([t])
            return done([t, nxt])
        if mn in ('CBZ', 'CBNZ'):
            rd(*pairs[0])
            t = target(ta)
            if t != target(tb):
                raise Fail('+0x%X: branch target' % o)
            return done([t, nxt])
        if mn == 'BX':
            rd(*pairs[0])
            if pairs[0][0] != 'lr':
                raise Fail('+0x%X: indirect branch' % o)
            ret_check(o, M)
            return []
        if mn in ('TBB', 'TBH'):
            rd(*pairs[1])                       # index register (pairs[0] is pc)
            if pairs[0][0] != 'pc':
                raise Fail('+0x%X: table branch not pc-based' % o)
            tab = o + 4
            sz = 1 if mn == 'TBB' else 2
            # entry count from the bounds check right before: CMP idx,#n ; BCS/BHS/BHI default
            prev = sorted(x for x in A if x < o)
            nent = None
            if len(prev) >= 2:
                c, bc = A[prev[-2]].text, A[prev[-1]].text
                mc = re.match(r'CMP\s+(r\d+),#(0x[0-9a-f]+|\d+)', c)
                if mc and mc.group(1) == pairs[1][0] and re.match(r'B(CS|HS)\b', bc):
                    nent = int(mc.group(2), 0)
                elif mc and mc.group(1) == pairs[1][0] and re.match(r'BHI\b', bc):
                    nent = int(mc.group(2), 0) + 1
            if nent is None:
                raise Fail('+0x%X: table branch without a recognised bounds check' % o)
            succ, k, lowest = [], 0, None
            while k < nent:
                p = tab + k * sz
                a_ = base + p - me3k.FLASH_BASE
                if bytes(sec.data[p:p + sz]) != fw[a_:a_ + sz]:
                    raise Fail('+0x%X: branch table entry %d differs' % (o, k))
                e = int.from_bytes(sec.data[p:p + sz], 'little')
                t = tab + 2 * e
                succ.append(t)
                lowest = t if lowest is None else min(lowest, t)
                k += 1
                if k > 1024:
                    raise Fail('+0x%X: table too long' % o)
            return done(sorted(set(succ)))
        if mn == 'PUSH':
            for x, y in pairs:
                if x != y or (x != 'lr' and M.get(x) != x) or (x == 'lr' and M.get('lr') != 'lr'):
                    raise Fail('+0x%X: pushed register %s does not correspond' % (o, x))
            return done([nxt])
        if mn == 'POP':
            lst = reglist(ops_a[0])
            for x in lst:
                if x == 'pc':
                    continue
                for k in [k for k, v in M.items() if k == x or v == x]:
                    del M[k]
                M[x] = x
            if 'pc' in lst:
                if cond:
                    raise Fail('+0x%X: conditional return' % o)
                ret_check(o, M)
                return []
            return done([nxt])
        if re.match(r'(LDM|STM)', mn):
            raise Fail('+0x%X: ldm/stm (not modelled)' % o)
        if re.match(r'STR', mn) or re.match(r'(CMP|CMN|TST|TEQ)', mn):
            for x, y in pairs:
                rd(x, y)
            if re.match(r'STR', mn) and ('!' in ta or re.search(r'\],', ta)):
                wb = pairs[2] if mn.startswith('STRD') else pairs[1]      # base: read above, now base+imm
                wr(*wb)
            return done([nxt])
        if re.match(r'LDR', mn):
            nw = 2 if mn.startswith('LDRD') else 1
            if pairs and pairs[0] == ('pc', 'pc') and re.match(r'LDR\s+pc,\[sp\],#', ta) and not cond:
                ret_check(o, M)                    # return: ldr pc,[sp],#n (frame with stacked args)
                return []
            if '!' in ta or re.search(r'\],', ta):
                if len(pairs) != nw + 1 or pairs[nw][0] in [x for x, _ in pairs[:nw]]:
                    raise Fail('+0x%X: writeback form not modelled' % o)
                rd(*pairs[nw])
                for x, y in pairs[:nw]:
                    wr(x, y)
                wr(*pairs[nw])                     # base = base + imm on both sides
                return done([nxt])
            for x, y in pairs[nw:]:
                rd(x, y)
            for x, y in pairs[:nw]:
                if x == 'pc':
                    raise Fail('+0x%X: load to pc' % o)
                wr(x, y)
            return done([nxt])
        if mn in ('UMULL', 'SMULL', 'UMLAL', 'SMLAL'):
            if mn in ('UMLAL', 'SMLAL'):
                for x, y in pairs:
                    rd(x, y)
            else:
                for x, y in pairs[2:]:
                    rd(x, y)
            for x, y in pairs[:2]:
                wr(x, y)
            return done([nxt])
        # data processing: rd first
        if not pairs:
            raise Fail('+0x%X: cannot model "%s"' % (o, ta))
        rmw = mn in ('BFI', 'BFC', 'MOVT')            # MLA/MLS rd = rn*rm +- ra: rd not read
        two = len([x for x in ops_a if not re.match(r'(LSL|LSR|ASR|ROR|RRX)\b', x)]) == 2
        if two and re.match('|'.join(ALU2), mn) and not mn.startswith(('MOV', 'MVN')):
            rmw = True
        if pairs[0][0] == 'pc':
            raise Fail('+0x%X: writes pc' % o)
        for x, y in (pairs if rmw else pairs[1:]):
            rd(x, y)
        wr(*pairs[0])
        return done([nxt])

    def step_any(o, M):
        """step, or - when the pair at o and the next pair are the same two independent
        non-branch, non-store instructions in swapped order - both swapped pairs at once."""
        try:
            return step(o, M)
        except Fail as first:
            o2 = o + A[o].size
            if o2 not in A or A[o2].size != A[o].size:
                raise first
            ea, eb = rw(A[o].text), rw(A[o2].text)
            if ea[2] != 'seq' or eb[2] != 'seq' or A[o].text.upper().startswith(('STR', 'PUSH', 'POP')) \
                    or A[o2].text.upper().startswith(('STR', 'PUSH', 'POP')):
                raise first
            if set(ea[1]) & (set(eb[0]) | set(eb[1])) or set(eb[1]) & set(ea[0]):
                raise first
            fa, fb = rw(B[o].text), rw(B[o2].text)
            if set(fa[1]) & (set(fb[0]) | set(fb[1])) or set(fb[1]) & set(fa[0]):
                raise first
            try:
                (s1, m1), = step(o, M, (A[o], B[o2]))
                (s2, m2), = step(o2, m1, (A[o2], B[o]))
            except Fail:
                raise first
            print('note: +0x%X/+0x%X independent instructions in swapped order' % (o, o2))
            return [(s2, m2)]

    def ret_check(o, M):
        if not void_self and M.get('r0') != 'r0':
            raise Fail('+0x%X: return value r0 does not correspond' % o)
        for r in CALLEE_SAVED:
            if M.get(r) != r:
                raise Fail('+0x%X: callee-saved %s not restored to the same value' % (o, r))

    start = {r: r for r in REGS}
    state = {0: start}
    work = [0]
    visits = 0
    try:
        while work:
            o = work.pop()
            visits += 1
            if visits > 200000:
                raise Fail('no fixpoint')
            if o not in A:
                raise Fail('branch into the middle of an instruction / outside (+0x%X)' % o)
            for s, m2 in step_any(o, dict(state[o])):
                if s not in state:
                    state[s] = m2
                    work.append(s)
                else:
                    old = state[s]
                    new = {k: v for k, v in old.items() if m2.get(k) == v}
                    if new != old:
                        state[s] = new
                        work.append(s)
    except Fail as e:
        print('FAIL', e)
        return 1
    ndiff = sum(1 for o in A if A[o].hex != B[o].hex and o not in relocs)
    print('PROVEN (%d instructions reached, %d differ in encoding; %s)' % (
        len(state), ndiff, 'void' if void_self else 'returns r0'))
    return 0


if __name__ == '__main__':
    sys.exit(main())
