# SPDX-License-Identifier: 0BSD
"""Differential test: does a compiled function behave like the original ARM.bin code?

For functions that cannot be made 1:1 and are not regmap-PROVEN (different size, other
instructions). Both versions run in the Cortex-M3 interpreter of ..\\emulator (emu/cpu.py) on the
same inputs; the observable behaviour must be identical:
  - the sequence of calls leaving the function (target, argument registers by callee arity,
    stack words for variadic / >4-argument callees, data behind pointers into the own frame),
  - the state of all non-stack memory at every call and at return (running hash + final dump),
  - the ordered list of peripheral accesses (addresses >= 0x40000000),
  - the return value (unless void), callee-saved registers and sp at return.
Callees are stubs (they return input-controlled values and clobber r1-r3/r12 the same way on
both sides) and write one input-controlled byte behind arguments that point into the caller's
frame; `--real a,b` runs the named callees as real firmware code instead. `--budget N` limits
the steps of one run (use a small value for task loops that never return). `--arity f=N` gives
the argument count of a callee that is not in src yet (default: derived from its code, 8 words
when unsure).
Inputs (argument registers, every memory byte read before written, callee results) come from a
seeded hash; a small coverage-guided fuzzer mutates them with constants taken from the code
until the instruction coverage stops growing. Prints SAME-EFFECT with the coverage reached, or
the first difference. A test, not a proof: read the coverage figure and review the diff.

usage: equiv.py file.c Func [--runs N] [--time SEC] [--stale N] [--budget STEPS] [--arity f=N,g=M] [--seed S] [--real f,g] [--loose-stack] [-v]
Guardrails: per-run limits (BUDGET, MAX_*), a wall clock for the whole test (--time, default 180 s)
and a hard memory limit for the process (MEM_LIMIT_MB, Windows job object -> MemoryError).
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import random
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import me3k
import regmap

sys.path.insert(0, str(me3k.RE.parent / 'emulator'))
from emu.cpu import Cpu, CpuFault  # noqa: E402

M32 = 0xFFFFFFFF
NEW = 0x70000                 # where the compiled copy is placed (free flash)
RET = 0x7FF00                 # return address of the function under test
SP0 = 0x30000000              # stack top (nothing real lives here)
STK_LO = SP0 - 0x10000
BUDGET = 300000               # loop iterations per run (instructions + stubbed calls)
MAX_IO = 20000                # peripheral accesses per run
MAX_CALLS = 5000              # calls per run
MAX_BYTES = 200000            # distinct memory bytes written per run
MAX_LOG = 4000                # input keys remembered per run
MAX_CORPUS = 1500             # kept inputs
MEM_LIMIT_MB = 1500           # hard limit for this process (Windows job object)
TIME_LIMIT_S = 180            # default wall clock for the whole test (--time)


def limit_memory(mb):
    """Hard cap on the memory of this process: allocation fails (MemoryError) instead of taking
    the machine down. Windows job object; returns False if it could not be set."""
    try:
        import ctypes
        from ctypes import wintypes as W

        class BASIC(ctypes.Structure):
            _fields_ = [('PerProcessUserTimeLimit', ctypes.c_int64), ('PerJobUserTimeLimit', ctypes.c_int64),
                        ('LimitFlags', W.DWORD), ('MinimumWorkingSetSize', ctypes.c_size_t),
                        ('MaximumWorkingSetSize', ctypes.c_size_t), ('ActiveProcessLimit', W.DWORD),
                        ('Affinity', ctypes.c_size_t), ('PriorityClass', W.DWORD), ('SchedulingClass', W.DWORD)]

        class IOC(ctypes.Structure):
            _fields_ = [(n, ctypes.c_uint64) for n in ('a', 'b', 'c', 'd', 'e', 'f')]

        class EXT(ctypes.Structure):
            _fields_ = [('Basic', BASIC), ('Io', IOC), ('ProcessMemoryLimit', ctypes.c_size_t),
                        ('JobMemoryLimit', ctypes.c_size_t), ('PeakProcessMemoryUsed', ctypes.c_size_t),
                        ('PeakJobMemoryUsed', ctypes.c_size_t)]
        k = ctypes.WinDLL('kernel32', use_last_error=True)
        k.CreateJobObjectW.restype = W.HANDLE
        k.CreateJobObjectW.argtypes = [ctypes.c_void_p, W.LPCWSTR]
        k.GetCurrentProcess.restype = W.HANDLE
        k.SetInformationJobObject.argtypes = [W.HANDLE, ctypes.c_int, ctypes.c_void_p, W.DWORD]
        k.AssignProcessToJobObject.argtypes = [W.HANDLE, W.HANDLE]
        job = k.CreateJobObjectW(None, None)
        info = EXT()
        info.Basic.LimitFlags = 0x100                     # JOB_OBJECT_LIMIT_PROCESS_MEMORY
        info.ProcessMemoryLimit = mb << 20
        return bool(job and k.SetInformationJobObject(job, 9, ctypes.byref(info), ctypes.sizeof(info))
                    and k.AssignProcessToJobObject(job, k.GetCurrentProcess()))
    except Exception:
        return False


def mix(a, seed):
    x = (a * 0x9E3779B1 ^ seed * 0x85EBCA6B ^ 0x5BD1E995) & M32
    x ^= x >> 15
    x = (x * 0x2C1B3C6D) & M32
    x ^= x >> 12
    x = (x * 0x297A2D39) & M32
    return x ^ (x >> 15)


def small(h):
    """Byte value with a bias to the values flags usually have."""
    k = (h >> 8) & 7
    if k < 2:
        return 0
    if k < 4:
        return 1 + ((h >> 11) & 3)
    return h & 0xFF


class Mem:
    """Sparse memory: flash image + bytes written + hash-defined inputs."""

    def __init__(self, flash):
        self.flash = flash
        self.reset(0, {})

    def reset(self, seed, inp):
        self.seed = seed
        self.inp = inp
        self.w = {}               # non-stack bytes written
        self.stk = {}             # stack bytes written
        self.h = 0                # running hash of w
        self.io = []              # ordered peripheral accesses
        self.pcount = {}
        self.readlog = {}         # input keys read: key -> size

    # -- bytes
    def _rb(self, a):
        if a < 0x80000:
            return self.flash[a]
        if STK_LO <= a < SP0:
            return self.stk.get(a, 0)
        v = self.w.get(a)
        if v is not None:
            return v
        v = self.inp.get(('m', a))
        if v is not None:
            return v
        return small(mix(a, self.seed))

    def _wb(self, a, v):
        if a < 0x80000:
            return
        if STK_LO <= a < SP0 + 0x100:
            self.stk[a] = v
            return
        old = self.w.get(a)
        if old is not None:
            self.h ^= mix(a * 257 + old, 77)
        self.w[a] = v
        self.h ^= mix(a * 257 + v, 77)

    def _pread(self, a, size):
        k = self.pcount.get(a, 0)
        self.pcount[a] = k + 1
        key = ('p', a, k)
        v = self.inp.get(key)
        if v is None:
            v = mix(a + k * 7919, self.seed)
            if v & 0x300 == 0:
                v = 0
        v &= (1 << (8 * size)) - 1
        if len(self.readlog) < MAX_LOG:
            self.readlog[key] = (size, v)
        self.io.append(('r', a, size))
        return v

    def _note(self, a, size, v):
        if not (STK_LO <= a < SP0) and a not in self.w and ('m', a) not in self.readlog and len(self.readlog) < MAX_LOG:
            self.readlog[('m', a)] = (size, v)

    def read8(self, a):
        if a >= 0x40000000:
            return self._pread(a, 1)
        v = self._rb(a)
        if a >= 0x80000:
            self._note(a, 1, v)
        return v

    def read16(self, a):
        if a < 0x80000:
            return self.flash[a] | (self.flash[a + 1] << 8)
        if a >= 0x40000000:
            return self._pread(a, 2)
        v = self._rb(a) | (self._rb(a + 1) << 8)
        self._note(a, 2, v)
        return v

    def read32(self, a):
        if a < 0x80000 - 3:
            return struct.unpack_from('<I', self.flash, a)[0]
        if a >= 0x40000000:
            return self._pread(a, 4)
        rb = self._rb
        v = rb(a) | (rb(a + 1) << 8) | (rb(a + 2) << 16) | (rb(a + 3) << 24)
        self._note(a, 4, v)
        return v

    def write8(self, a, v):
        if a >= 0x40000000:
            self.io.append(('w', a, 1, v & 0xFF))
            return
        self._wb(a, v & 0xFF)

    def write16(self, a, v):
        if a >= 0x40000000:
            self.io.append(('w', a, 2, v & 0xFFFF))
            return
        self._wb(a, v & 0xFF)
        self._wb(a + 1, (v >> 8) & 0xFF)

    def write32(self, a, v):
        if a >= 0x40000000:
            self.io.append(('w', a, 4, v & M32))
            return
        wb = self._wb
        wb(a, v & 0xFF)
        wb(a + 1, (v >> 8) & 0xFF)
        wb(a + 2, (v >> 16) & 0xFF)
        wb(a + 3, (v >> 24) & 0xFF)


def enc_branch(hw2_old, off):
    """Thumb-2 BL / B.W encoding for a byte offset from pc (place + 4)."""
    s = (off >> 24) & 1
    i1 = (off >> 23) & 1
    i2 = (off >> 22) & 1
    imm10 = (off >> 12) & 0x3FF
    imm11 = (off >> 1) & 0x7FF
    j1 = (~(i1 ^ s)) & 1
    j2 = (~(i2 ^ s)) & 1
    hw1 = 0xF000 | (s << 10) | imm10
    hw2 = (hw2_old & 0xD000) | (j1 << 13) | (j2 << 11) | imm11
    return struct.pack('<HH', hw1, hw2)


def place(sec, fn, syms, flash, rel_path):
    data = bytearray(sec.data)
    for r in sec.relocs:
        if r.type == 'R_ARM_NONE':
            continue
        key = f'{rel_path}:{r.sym}' if r.sym.startswith('.') else r.sym
        if r.sym == fn:
            taddr, code = NEW, True
        elif key in syms:
            taddr, code = syms[key].addr, syms[key].is_code
        else:
            raise SystemExit(f"reloc to '{key}' not in symbols.txt")
        if r.type in ('R_ARM_THM_CALL', 'R_ARM_THM_JUMP24'):
            hw2 = struct.unpack_from('<H', data, r.offset + 2)[0]
            data[r.offset:r.offset + 4] = enc_branch(hw2, (taddr & ~1) - (NEW + r.offset + 4))
        elif r.type == 'R_ARM_ABS32':
            addend = struct.unpack_from('<I', data, r.offset)[0]
            struct.pack_into('<I', data, r.offset, (taddr + addend + (1 if code else 0)) & M32)
        else:
            raise SystemExit(f'unsupported relocation {r.type}')
    flash[NEW:NEW + len(data)] = data
    return len(data)


class Runner:
    def __init__(self, cpu, mem, arity, real, void):
        self.cpu, self.mem, self.arity, self.real, self.void = cpu, mem, arity, real, void

    def run(self, lo, hi, seed, inp, sites=None):
        cpu, mem = self.cpu, self.mem
        mem.reset(seed, inp)
        self.lo, self.hi = lo, hi
        r = cpu.r
        saved = []
        for i in range(13):
            v = inp.get(('r', i))
            if v is None:
                h = mix(0x1000 + i, seed)
                v = small(h) if (i < 4 and h & 0x10000) else (0x20100000 + 0x1000 * i + (h & 0xFFC) if i < 4 and h & 0x60000 else h)
            r[i] = v
            mem.readlog[('r', i)] = (4, v)
        saved = list(r[4:12])
        r[13], r[14], r[15] = SP0, RET | 1, lo
        cpu.n = cpu.z = cpu.c = cpu.v = cpu.q = 0
        cpu.itstate = 0
        calls = []
        cmplog = []
        cov = set()
        cache, cond, decode_at = cpu.cache, cpu.cond, cpu.decode_at
        flash = mem.flash
        n = 0
        ncall = 0
        status = 'ok'
        real_ret = None
        try:
            while True:
                n += 1
                if n > BUDGET or len(mem.io) > MAX_IO or len(calls) > MAX_CALLS or len(mem.w) > MAX_BYTES \
                        or len(mem.stk) > MAX_BYTES:
                    status = 'timeout'
                    break
                pc = r[15]
                if real_ret is not None:
                    if pc == real_ret[0] and r[13] == real_ret[1]:
                        real_ret = None
                        continue
                elif not (lo <= pc < hi):
                    if pc == RET:
                        break
                    tgt = pc
                    ar = self.arity(tgt)
                    args = []
                    for k in range(min(ar, 4)):
                        args.append(self.norm(r[k]))
                    if ar > 4:
                        for k in range(ar - 4):
                            args.append(self.norm(mem.read32(r[13] + 4 * k)))
                    calls.append((tgt, tuple(args), mem.h, len(mem.io)))
                    if tgt in self.real:
                        real_ret = (r[14] & ~1, r[13])
                    else:
                        key = ('c', ncall)
                        v = inp.get(key)
                        h = mix(0x2000 + ncall, seed)
                        if v is None:
                            v = small(h) if h & 0x30000 else h
                        if len(mem.readlog) < MAX_LOG:
                            mem.readlog[key] = (4, v)
                        # out-parameters: a stub writes one input-controlled byte behind every
                        # argument that points into the caller's frame (u8 *err and the like)
                        for k in range(min(ar, 4)):
                            a = r[k]
                            if STK_LO <= a < SP0:
                                okey = ('o', ncall, k)
                                ov = inp.get(okey)
                                if ov is None:
                                    ov = small(mix(0x7000 + ncall * 4 + k, seed))
                                if len(mem.readlog) < MAX_LOG:
                                    mem.readlog[okey] = (1, ov & 0xFF)
                                mem.stk[a] = ov & 0xFF
                        r[0] = v
                        r[1] = mix(0x3000 + ncall, seed)
                        r[2] = mix(0x4000 + ncall, seed)
                        r[3] = mix(0x5000 + ncall, seed)
                        r[12] = mix(0x6000 + ncall, seed)
                        cpu.n, cpu.z, cpu.c, cpu.v = h & 1, (h >> 1) & 1, (h >> 2) & 1, (h >> 3) & 1
                        r[15] = r[14] & ~1
                        ncall += 1
                        continue
                    ncall += 1
                else:
                    cov.add(pc - lo)
                    if flash[pc + 1] == 0xDF and not cpu.itstate:      # svc: an event, registers kept
                        calls.append((('svc', flash[pc]), (r[0],), mem.h, len(mem.io)))
                        r[15] = pc + 2
                        continue
                    if sites is not None:
                        st = sites.get(pc - lo)
                        if st is not None and len(cmplog) < 400:
                            x = r[st[0]]
                            y = st[1] if st[2] else r[st[1]]
                            if x != y:
                                cmplog.append((x, y))
                e = cache.get(pc)
                if e is None:
                    e = decode_at(pc)
                r[15] = pc + e[1]
                it = cpu.itstate
                if it:
                    if it & 0xF == 0:
                        cpu.itstate = 0
                        e[0](cpu)
                    else:
                        if cond(it >> 4):
                            e[0](cpu)
                        if it & 7 == 0:
                            cpu.itstate = 0
                        elif cpu.itstate == it:
                            cpu.itstate = (it & 0xE0) | ((it << 1) & 0x1F)
                else:
                    e[0](cpu)
        except CpuFault as ex:
            status = 'fault: %s' % ex
        end = {'status': status.split(':')[0], 'ret': None if self.void else r[0],
               'saved': tuple(r[4:12]) == tuple(saved), 'sp': r[13] == SP0}
        return {'calls': calls, 'end': end, 'w': dict(mem.w), 'io': list(mem.io), 'cov': cov,
                'log': dict(mem.readlog), 'status': status, 'n': n, 'cmp': cmplog}

    def norm(self, v):
        """Pointers into the own frame: compare the data behind them, not the address."""
        mem = self.mem
        if STK_LO <= v < SP0:
            return ('stk', bytes(mem.stk.get(v + i, 0) for i in range(min(48, SP0 - v))), 0)
        if self.lo <= (v & ~1) < self.hi and v & 1:
            return ('own', b'code', v)                # pointer to the function itself
        if 0x18000 <= v < 0x80000 and not v & 1:
            # constant in flash (maybe the function's own literal / string): equal when the address
            # is equal or the text behind it is (a string may sit in the function or elsewhere)
            f = mem.flash
            e = f.find(b'\0', v, v + 256)
            return ('rom', bytes(f[v:e if e >= 0 else v + 256]), v)
        return v


def solve(inp, keys, x, y, rng, consts=()):
    """Find an input that holds x (directly, or as two adjacent bytes) and make it y."""
    vals = dict(keys)
    cand = [k for k, (size, v) in keys if v == x or (size < 4 and v == x & ((1 << 8 * size) - 1) and x < (1 << 8 * size))]
    pairs = []
    if x < 0x10000:
        for k, (size, v) in keys:
            if k[0] == 'm' and size == 1:
                o = vals.get(('m', k[1] + 1))
                if o is not None and o[0] == 1:
                    if (v << 8) | o[1] == x:
                        pairs.append((k[1], 'big'))
                    if (o[1] << 8) | v == x:
                        pairs.append((k[1], 'little'))
    if not cand and not pairs:
        # the compared value may be an input minus a constant of the code (sub r0,r0,#K; cmp r0,#n)
        off = [(k, (v - x) & M32) for k, (size, v) in keys if size == 4 and ((v - x) & M32) in consts]
        if off:
            k, d = off[rng.randrange(len(off))]
            cand = [k]
            y = (y + d) & M32
    if pairs and (not cand or rng.random() < 0.5):
        a, order = pairs[rng.randrange(len(pairs))]
        bs = (y & 0xFFFF).to_bytes(2, order)
        inp[('m', a)], inp[('m', a + 1)] = bs[0], bs[1]
    elif cand:
        k = cand[rng.randrange(len(cand))]
        if k[0] == 'm':
            for b in range(vals[k][0]):
                inp[('m', k[1] + b)] = (y >> (8 * b)) & 0xFF
        else:
            inp[k] = y


def same_arg(p, q):
    if p == q:
        return True
    if isinstance(p, tuple) and isinstance(q, tuple):
        return p[0] == q[0] and (p[1] == q[1] or (p[0] != 'stk' and p[2] == q[2]))
    # a plain number that happens to look like a pointer into one side's code: compare the values
    a = p[2] if isinstance(p, tuple) and p[0] != 'stk' else p
    b = q[2] if isinstance(q, tuple) and q[0] != 'stk' else q
    return a == b


def same_call(x, y):
    return x[0] == y[0] and x[2:] == y[2:] and len(x[1]) == len(y[1]) and all(same_arg(p, q) for p, q in zip(x[1], y[1]))


def first_diff(a, b, names, loose):
    tmo = a['end']['status'] == 'timeout' or b['end']['status'] == 'timeout'
    if tmo and a['end']['status'] != b['end']['status']:
        return 'one side timed out: %s / %s' % (a['status'], b['status'])
    for i, (x, y) in enumerate(zip(a['calls'], b['calls'])):
        if x == y or same_call(x, y):
            continue
        nm = names.get(x[0], str(x[0]))
        if x[0] != y[0]:
            return 'call #%d: target %s vs %s' % (i, nm, names.get(y[0], str(y[0])))
        if not all(same_arg(p, q) for p, q in zip(x[1], y[1])):
            if loose and all(p == q or (isinstance(p, tuple) and isinstance(q, tuple)) for p, q in zip(x[1], y[1])):
                if x[2:] == y[2:]:
                    continue
            return 'call #%d to %s: arguments %s vs %s' % (i, nm, fmt(x[1]), fmt(y[1]))
        if x[2] != y[2]:
            return 'call #%d to %s: memory state differs at the call: %s' % (i, nm, memdiff(a, b))
        return 'call #%d to %s: peripheral access count differs' % (i, nm)
    if tmo:                                # both ran out of budget: the common call prefix was compared
        return None
    if len(a['calls']) != len(b['calls']):
        return 'number of calls %d vs %d' % (len(a['calls']), len(b['calls']))
    if a['end'] != b['end']:
        return 'end state %s vs %s' % (a['end'], b['end'])
    if a['status'] != b['status']:
        return 'status %s vs %s' % (a['status'], b['status'])
    if a['io'] != b['io']:
        for i, (x, y) in enumerate(zip(a['io'], b['io'])):
            if x != y:
                return 'peripheral access #%d: %s vs %s' % (i, x, y)
        return 'peripheral access count %d vs %d' % (len(a['io']), len(b['io']))
    if a['w'] != b['w']:
        return 'memory at return: ' + memdiff(a, b)
    return None


def fmt(args):
    return '(' + ', '.join((x[0] + ':' + x[1][:12].hex()) if isinstance(x, tuple) else '0x%X' % x for x in args) + ')'


def memdiff(a, b):
    ks = sorted(set(a['w']) | set(b['w']))
    d = [k for k in ks if a['w'].get(k) != b['w'].get(k)]
    return ', '.join('[%08X] %s vs %s' % (k, a['w'].get(k), b['w'].get(k)) for k in d[:6]) + \
        (' ... (%d bytes; final states only)' % len(d) if d else 'order of stores only')


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('-')]
    opt = {}
    av = sys.argv[1:]
    for k in ('--runs', '--seed', '--real', '--time', '--stale', '--budget', '--arity'):
        if k in av:
            opt[k] = av[av.index(k) + 1]
            args.remove(opt[k])
    src, fn = Path(args[0]), args[1]
    runs = int(opt.get('--runs', 3000))
    global BUDGET
    BUDGET = int(opt.get('--budget', BUDGET))
    rng = random.Random(int(opt.get('--seed', 1)))
    verbose = '-v' in av
    fw = me3k.firmware()
    syms, starts = me3k.load_symbols()
    base = syms[fn].addr
    obj = me3k.OBJ_DIR / '_equiv.o'
    ok, msgs = me3k.compile_c(src, obj)
    if not ok:
        raise SystemExit('armcc failed: ' + ' / '.join(m for m in msgs if 'Error' in m)[:400])
    sec = me3k.read_object(obj)[fn]
    flash = bytearray(b'\xFF' * 0x80000)
    flash[me3k.FLASH_BASE:me3k.FLASH_BASE + len(fw)] = fw
    try:
        rel = src.resolve().relative_to(me3k.RE / 'src').as_posix()
    except ValueError:
        rel = src.name
    size_new = place(sec, fn, syms, flash, rel)
    size_old = me3k.slot_end(base, starts, me3k.FLASH_BASE + len(fw)) - base

    names = {s.addr & ~1: n for n, s in syms.items() if s.is_code}
    names[NEW] = names[base] = fn
    defs = regmap.src_defs()
    text = src.read_text(errors='replace')
    m = re.search(r'^([A-Za-z_][\w \*]*?)\b%s\s*\(' % re.escape(fn), text, re.M)
    void = bool(m) and re.sub(r'\bstatic\b|__\w+', '', m.group(1)).strip() == 'void'
    defs_by_addr = {syms[n].addr & ~1: v[0] for n, v in defs.items() if n in syms and syms[n].is_code}
    variadic = {a for a, n in names.items() if n in ('__2sprintf', 'sprintf', 'LCD_Printf', '__2printf', 'likely_LCD_Printf')}
    acache = {}
    for item in filter(None, opt.get('--arity', '').split(',')):      # callee=N: argument count known
        nm, cnt = item.split('=')
        acache[syms[nm].addr & ~1] = int(cnt)

    def arity(t):
        t &= ~1
        if t in acache:
            return acache[t]
        if t in (base, NEW):
            n = defs.get(fn, (4, 0))[0]
        elif t in variadic:
            n = 12
        elif names.get(t) in regmap.AEABI:
            n = regmap.AEABI[names[t]]
        elif t in names and me3k.FLASH_BASE <= t < me3k.FLASH_BASE + len(fw):
            n = regmap.callee_arity(t, fw, defs_by_addr)
            if n == 4 and names[t] not in defs:
                n = 8                         # may take stack arguments: compare 4 stack words too
        else:
            n = 4
        acache[t] = n
        return n

    real = set()
    for nm in filter(None, opt.get('--real', '').split(',')):
        real.add(syms[nm].addr & ~1)
    mem = Mem(flash)
    cpu = Cpu(mem)
    R = Runner(cpu, mem, arity, real, void)
    consts = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 16, 32, 0x55, 0xAA, 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0xFFFF,
              0x7FFFFFFF, 0x80000000, M32}
    for i in sec.insns:
        for mm in re.finditer(r'#(-?0x[0-9a-f]+|-?\d+)', i.text):
            v = int(mm.group(1), 0) & M32
            consts |= {v, (v + 1) & M32, (v - 1) & M32}
    constset = frozenset(consts) - {0}
    consts = sorted(consts)
    sites = {}
    rn = lambda s: {'sp': 13, 'lr': 14, 'pc': 15}.get(s) if s in ('sp', 'lr', 'pc') else int(s[1:])
    for i in sec.insns:
        s = i.text.lower()
        mm = re.match(r'(?:cmp|cmn|teq)\S*\s+(r\d+),\s*#(-?0x[0-9a-f]+|-?\d+)', s) or \
            re.match(r'subs?\S*\s+r\d+,\s*(r\d+),\s*#(-?0x[0-9a-f]+|-?\d+)', s)
        if mm:
            sites[i.off] = (rn(mm.group(1)), int(mm.group(2), 0) & M32, True)
            continue
        mm = re.match(r'cmp\S*\s+(r\d+),\s*(r\d+)\s*$', s)
        if mm:
            sites[i.off] = (rn(mm.group(1)), rn(mm.group(2)), False)
        mm = re.match(r'(cbz|cbnz)\s+(r\d+)', s)
        if mm:
            sites[i.off] = (rn(mm.group(2)), 0, True)
    all_old = {i.off for i in sec.insns if not i.mnemonic.startswith('DC')}   # compiled instruction offsets
    corpus = [({}, 1, [], [])]
    cov_old, cov_new = set(), set()
    timeouts = faults = 0
    loose = '--loose-stack' in av
    last_gain = 0
    import time
    stale = int(opt.get('--stale', 1 << 30))     # stop after this many runs without a new path
    t_end = time.time() + float(opt.get('--time', TIME_LIMIT_S))
    done = 0
    for it in range(runs):
        if time.time() > t_end or it - last_gain > stale:
            break
        done = it + 1
        inp0, seed0, keys0, cmps0 = corpus[rng.randrange(len(corpus))] if it else corpus[0]
        inp = dict(inp0)
        seed = seed0
        if it:
            if rng.random() < 0.15:
                seed = rng.randrange(1 << 30)
                inp = {}
            elif cmps0 and rng.random() < 0.5:
                # input-to-state: make a compared value equal (or next) to what it was compared with
                x, y = cmps0[rng.randrange(len(cmps0))]
                if rng.random() < 0.3:
                    x, y = y, x
                y = (y + rng.choice((0, 0, 0, 1, -1))) & M32
                solve(inp, keys0, x, y, rng, constset)
            else:
                # mutate inputs the parent run really read
                keys = [(k, sv[0]) for k, sv in keys0]
                for _ in range(rng.choice((1, 1, 1, 2, 3))):
                    if not keys:
                        break
                    key, size = keys[rng.randrange(len(keys))]
                    v = consts[rng.randrange(len(consts))] if rng.random() < 0.85 else rng.getrandbits(32)
                    if key[0] == 'm':
                        if rng.random() < 0.4:          # wider field than the read, maybe big-endian
                            size = rng.choice((2, 2, 4))
                            if rng.random() < 0.6:
                                v = int.from_bytes((v & ((1 << 8 * size) - 1)).to_bytes(size, 'little'), 'big')
                        for b in range(size):
                            inp[('m', key[1] + b)] = (v >> (8 * b)) & 0xFF
                    else:
                        inp[key] = v
        a = R.run(base, base + size_old, seed, inp)
        b = R.run(NEW, NEW + size_new, seed, inp, sites)
        d = first_diff(a, b, names, loose)
        if d:
            print('DIFFERENT %s (run %d, seed %d): %s' % (fn, it, seed, d))
            if verbose:
                print('  inputs:', {k: v for k, v in sorted(inp.items(), key=str)})
                print('  original calls:', [(names.get(c[0], hex(c[0])), fmt(c[1])) for c in a['calls']][:40])
                print('  compiled calls:', [(names.get(c[0], hex(c[0])), fmt(c[1])) for c in b['calls']][:40])
            return 1
        if a['end']['status'] == 'timeout':
            timeouts += 1
        elif a['end']['status'] != 'ok':
            faults += 1
            if verbose and faults < 4:
                print('  note: both sides ended with', a['status'])
        if not (a['cov'] <= cov_old and b['cov'] <= cov_new):
            cov_old |= a['cov']
            cov_new |= b['cov']
            if len(corpus) < MAX_CORPUS:
                corpus.append((inp, seed, list(a['log'].items()), b['cmp']))
            last_gain = it
    n_new = len(all_old)
    pct = 100.0 * len(cov_new) / max(1, n_new)
    print('SAME-EFFECT %s: %d runs, 0 differences; coverage %d/%d compiled instructions (%.0f%%), '
          '%d original instruction addresses; sizes %d / slot %d; %d timeouts, %d faults (both sides); last new path at run %d'
          % (fn, done, len(cov_new), n_new, pct, len(cov_old), size_new, size_old, timeouts, faults, last_gain))
    if verbose:
        miss = sorted(all_old - cov_new)
        print('  not covered (compiled offsets):', ' '.join('+0x%X' % o for o in miss[:60]))
    return 0


if __name__ == '__main__':
    if not limit_memory(MEM_LIMIT_MB):
        print('warning: no memory limit set for this process')
    try:
        sys.exit(main())
    except MemoryError:
        print('ABORTED: memory limit of %d MB reached' % MEM_LIMIT_MB)
        sys.exit(3)
