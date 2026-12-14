# SPDX-License-Identifier: 0BSD
"""Simulate a switch dispatch (compare tree + tbb) from a dis listing.
usage: swsim.py dis.txt FUNCADDR REG LO HI
REG = register holding the switch value at entry (e.g. r5). Prints value -> body offset groups."""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re, sys
import me3k

fw = me3k.firmware()
lines = open(sys.argv[1], encoding='utf-8-sig').read().splitlines()
base = int(sys.argv[2], 16)
reg0 = sys.argv[3]
lo, hi = int(sys.argv[4], 0), int(sys.argv[5], 0)
ins = {}
order = []
for l in lines:
    m = re.match(r'^\s*>?\+(\w+)\s+(.*?)\s*(;.*)?$', l)
    if m:
        off = int(m.group(1), 16)
        ins[off] = (m.group(2).strip(), m.group(3) or '')
        order.append(off)
nxt = {order[i]: order[i + 1] for i in range(len(order) - 1)}
def pool(c):
    m = re.search(r'= (0x[0-9A-Fa-f]+)', c)
    return int(m.group(1), 16) if m else None
def imm(s):
    return int(s.replace('#', ''), 0)
def u32(x): return x & 0xffffffff
def s32(x):
    x &= 0xffffffff
    return x - (1 << 32) if x & 0x80000000 else x

DEBUG = len(sys.argv) > 8
START = int(sys.argv[7], 16) if len(sys.argv) > 7 else -1
END = int(sys.argv[6], 16) if len(sys.argv) > 6 else -1
def a_ok(args):
    return args.startswith('r0,') or args.startswith('r1,') or args.startswith('r2,')

def run(v):
    R = {reg0: v}
    flags = None
    pc = START if START >= 0 else order[0]
    seen = 0
    started = False
    while seen < 400:
        seen += 1
        t, c = ins[pc]
        op, _, args = t.partition(' ')
        if op.startswith('cmp') or op in ('tbb', 'tbh'):
            started = True
        if started and op not in ('cmp', 'cmp.w', 'beq', 'bne', 'bgt', 'blt', 'bge', 'ble', 'bcs', 'bcc', 'bhi', 'bls', 'b', 'b.w', 'tbb', 'tbh', 'subs', 'sub.w', 'subw', 'movw', 'mov.w', 'cbz', 'cbnz'):
            return pc
        if started and op in ('subs', 'sub.w', 'subw') and not (a_ok(args)) or (started and 'r5' in args and op.startswith('sub') and not ins[nxt[pc]][0].startswith('cmp')):
            return pc
        a = [x.strip() for x in re.split(r',(?![^\[]*\])', args)] if args else []
        if DEBUG: print(hex(pc), t, R, flags)
        tgt = re.search(r'-> \+(\w+)', c)
        tgt = int(tgt.group(1), 16) if tgt else None
        if op in ('push', 'push.w', 'mov', 'movs') and len(a) == 2 and a[1].startswith('#'):
            R[a[0]] = imm(a[1])
        elif op in ('mov',) and len(a) == 2:
            R[a[0]] = R.get(a[1], 0)
        elif op.startswith('push'):
            pass
        elif op in ('movw', 'mov.w'):
            R[a[0]] = imm(a[1])
        elif op == 'ldr' and '[sp' in args and not started:
            pass
        elif op == 'ldr' and '[0x' in args:
            R[a[0]] = pool(c)
        elif op in ('subs', 'sub.w', 'subw', 'sub') and len(a) == 3:
            y = imm(a[2]) if a[2].startswith('#') else R[a[2]]
            R[a[0]] = u32(R[a[1]] - y)
        elif op in ('subs', 'sub.w', 'subw') and len(a) == 2:
            R[a[0]] = u32(R[a[0]] - imm(a[1]))
        elif op in ('adds', 'add', 'add.w') and len(a) == 2:
            y = imm(a[1]) if a[1].startswith('#') else R[a[1]]
            R[a[0]] = u32(R[a[0]] + y)
        elif op in ('adds', 'add.w') and len(a) == 3:
            y = imm(a[2]) if a[2].startswith('#') else R[a[2]]
            R[a[0]] = u32(R[a[1]] + y)
        elif op in ('cmp', 'cmp.w'):
            if a[0] not in R or (not a[1].startswith('#') and a[1] not in R): return pc
            x = R[a[0]]; y = imm(a[1]) if a[1].startswith('#') else R[a[1]]
            flags = (x, y)
        elif op == 'cbz' or op == 'cbnz':
            if a[0] not in R: return pc
            z = R[a[0]] == 0
            if (op == 'cbz') == z:
                pc = tgt; continue
        elif op in ('beq', 'bne', 'bgt', 'blt', 'bge', 'ble', 'bcs', 'bcc', 'bhi', 'bls', 'b', 'b.w'):
            x, y = flags if flags else (0, 0)
            cond = {'beq': x == y, 'bne': x != y, 'bgt': s32(x) > s32(y), 'blt': s32(x) < s32(y),
                    'bge': s32(x) >= s32(y), 'ble': s32(x) <= s32(y), 'bcs': u32(x) >= u32(y),
                    'bcc': u32(x) < u32(y), 'bhi': u32(x) > u32(y), 'bls': u32(x) <= u32(y),
                    'b': True, 'b.w': True}[op]
            if cond:
                if op == 'b' and tgt == END: return pc
                pc = tgt; continue
        elif op == 'tbh':
            idx = R['r0']
            tab = base + pc + 4 - me3k.FLASH_BASE + idx * 2
            off = fw[tab] | fw[tab + 1] << 8
            pc = pc + 4 + off * 2
            continue
        elif op == 'tbb':
            idx = R[a[0].split(',')[1].strip(' ]')] if ',' in a[0] else R['r0']
            tab = base + pc + 4
            off = fw[tab - me3k.FLASH_BASE + idx]
            pc = pc + 4 + off * 2
            continue
        elif op == 'nop':
            pass
        else:
            return pc
        pc = nxt[pc]
    return None

if DEBUG:
    print(run(lo)); sys.exit()
res = {}
for v in range(lo, hi + 1):
    res.setdefault(run(v), []).append(v)
for k in sorted(res, key=lambda k: (k is None, k or 0)):
    vs = res[k]
    rng = []
    for v in vs:
        if rng and v == rng[-1][1] + 1: rng[-1][1] = v
        else: rng.append([v, v])
    s = ' '.join(hex(a) if a == b else '%x-%x' % (a, b) for a, b in rng)
    print('+%X' % k if k is not None else 'None', ':', s[:200])
