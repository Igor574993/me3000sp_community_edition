# SPDX-License-Identifier: 0BSD
"""Function-by-function differential test of a rebuilt image against the original ARM.bin.

For each function present in both images (same name in config/symbols.txt and in the rebuilt
ELF), its original code (in the V360 image) and its rebuilt code (in the GCC image) run in the
emulator's Cortex-M3 interpreter on the same fuzzed inputs (tools/equiv.py machinery: inputs =
argument registers, every memory byte read before written, results of stubbed callees) and must
behave alike:
  - the same calls, by callee NAME, with the same arguments (pointers into the frame compared by
    content, pointers to flash constants by the text / bytes behind them, function pointers by
    name);
  - the same memory at every call and at return, the same peripheral accesses, the same return
    value (unless void), callee-saved registers and sp restored.
Code addresses differ between the images, so every function address stored to or loaded from
memory is turned into a neutral tag (the same on both sides). C library helpers whose use
depends on the compiler (memcpy / memset / memclr / memmove / strlen / strcpy / strcat / sprintf /
vsprintf / malloc / free) are executed by the harness instead of being compared as calls, so an
inlined copy and a library call give the same memory.

usage: equivimg.py ELF [FUNC ...] [--time S] [--runs N] [--out FILE] [--resume] [--skip REGEX]
Without FUNC: every common function (long; results are appended to --out, default
build/equivimg.txt, one line per function, and --resume skips names already there).
"""
import bisect
import dataclasses                  # noqa: F401  (before the path below: initial_decompilation/dis.py hides Python's own dis)
import re
import struct
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
sys.path.insert(1, str(Path(__file__).parent / "initial_decompilation"))   # equiv.py, regmap.py
import equiv                       # noqa: E402  (limits, Mem, mix, small, solve, guardrails)
import gcc_gen                     # noqa: E402  (the pinned constant pieces)
import gccbuild                    # noqa: E402
import me3k                        # noqa: E402
import regmap                      # noqa: E402

from emu.cpu import Cpu, CpuFault  # noqa: E402  (equiv put ..\emulator on sys.path)

M32 = 0xFFFFFFFF
RET = 0x7FF00
SP0, STK_LO = equiv.SP0, equiv.STK_LO
TAG = 0xE8000000                    # function-pointer tags: TAG + 4 * index | 1
HEAP = 0x2F000000                   # malloc results of the harness
CODE_LO, CODE_HI = 0x18000, 0x80000


def in_code_area(v):
    """Flash that holds code in one of the two images, i.e. everything but the pinned constants
    (the same bytes at the same address in both): V3.60 has its code below 0x59DCA, the GCC build
    also in the holes between the constant pieces and behind them (gcc/me3k.ld)."""
    if not 0x18000 <= v < 0x80000:
        return False
    if v < gcc_gen.CONST_LO or v >= gcc_gen.CONST_HI:
        return True
    return gcc_gen.in_hole(v)
LIB = {"memcpy": "cpy", "MemCopy": "cpy", "__aeabi_memcpy": "cpy", "__aeabi_memcpy4": "cpy",
       "__aeabi_memcpy8": "cpy", "memmove": "cpy", "__aeabi_memmove": "cpy", "__aeabi_memmove4": "cpy",
       "memset": "set", "__aeabi_memset": "aset", "__aeabi_memset4": "aset", "__aeabi_memset8": "aset",
       "__aeabi_memclr": "clr", "__aeabi_memclr4": "clr", "__aeabi_memclr8": "clr",
       "strlen": "strlen", "strcpy": "strcpy", "strcat": "strcat", "sprintf": "sprintf",
       "__2sprintf": "sprintf", "vsprintf": "vsprintf", "__c89vsprintf": "vsprintf",
       "malloc": "malloc", "free": "free", "strncpy": "strncpy", "snprintf": "snprintf",
       "__2snprintf": "snprintf", "vsnprintf": "vsnprintf"}

# C library functions without debug information in the GCC image: their argument counts
LIB_ARITY = {"mktime": 1, "localtime": 1, "gmtime": 1, "time": 1, "memcmp": 3, "strcmp": 2,
             "strncmp": 3, "strchr": 2, "strstr": 2, "atoi": 1, "abs": 1, "rand": 0, "srand": 1}

# libgcc / armlib helpers that do the same job under other names
ALIAS = {"__floatsisf": "i2f", "__aeabi_i2f": "i2f", "__floatunsisf": "i2f", "__aeabi_ui2f": "i2f",
         "__floatsidf": "i2d", "__aeabi_i2d": "i2d", "__floatunsidf": "i2d", "__aeabi_ui2d": "i2d",
         "__udivmoddi4": "uldivmod", "__aeabi_uldivmod": "uldivmod"}
LIBRARY_RE = re.compile(r"^(__aeabi_|_printf|__2s|_fp_|_d|_f|__ARM|__rt_|__scatter|__c89|_sputc|_ll_|"
                        r"_memset|_sbrk|_svfprintf|memcpy$|memset$|strlen$|strcpy$|strcat$|strncpy$|"
                        r"sprintf$|snprintf$|vsprintf$|malloc$|free$|MemCopy$)")


def is_periph(a):
    """LPC17xx peripheral space: APB 0x40000000.., AHB 0x50000000.., GPIO 0x2009C000.., PPB."""
    return (0x40000000 <= a < 0x40100000 or 0x50000000 <= a < 0x50200000 or 0x2009C000 <= a < 0x200A0000
            or 0xE0000000 <= a < 0xE0100000)


class PMem(equiv.Mem):
    """equiv.Mem with the real peripheral map (random pointer inputs elsewhere are plain memory).
    Below the application (0..0x18000, the bootloader area, 0xFF in both images) fuzzed buffer
    pointers land often: that range is writable RAM here, as a real caller's buffer would be."""

    def _rb(self, a):
        if a < 0x18000:
            return self.w.get(a, 0xFF)
        return equiv.Mem._rb(self, a)

    def _initial(self, a):
        if a < 0x18000:
            return 0xFF
        v = self.inp.get(("m", a))
        return v if v is not None else equiv.small(equiv.mix(a, self.seed))

    def _wb(self, a, v):
        """Only bytes that differ from the initial memory count as written: a read-modify-write
        that stores a byte back unchanged (e.g. a 32-bit bit-field update) is no write."""
        if 0x18000 <= a < 0x80000 or STK_LO <= a < SP0 + 0x100:
            equiv.Mem._wb(self, a, v)
            return
        old = self.w.get(a)
        if old is not None:
            self.h ^= equiv.mix(a * 257 + old, 77)
            del self.w[a]
        if v != self._initial(a):
            self.w[a] = v
            self.h ^= equiv.mix(a * 257 + v, 77)

    def read8(self, a):
        if is_periph(a):
            return self._pread(a, 1)
        v = self._rb(a)
        if a >= 0x80000:
            self._note(a, 1, v)
        return v

    def read16(self, a):
        if 0x18000 <= a < 0x80000:
            return self.flash[a] | (self.flash[a + 1] << 8)
        if is_periph(a):
            return self._pread(a, 2)
        v = self._rb(a) | (self._rb(a + 1) << 8)
        self._note(a, 2, v)
        return v

    def read32(self, a):
        if 0x18000 <= a < 0x80000 - 3:
            return struct.unpack_from("<I", self.flash, a)[0]
        if is_periph(a):
            return self._pread(a, 4)
        rb = self._rb
        v = rb(a) | (rb(a + 1) << 8) | (rb(a + 2) << 16) | (rb(a + 3) << 24)
        w = self.w
        if in_code_area(v) and not (STK_LO <= a < SP0) and a not in w and a + 1 not in w                 and a + 2 not in w and a + 3 not in w:
            v |= 0x20000000                 # fuzzed input word: no pointer into the code area
        self._note(a, 4, v)
        return v

    def write8(self, a, v):
        if is_periph(a):
            self.io.append(("w", a, 1, v & 0xFF))
        else:
            self._wb(a, v & 0xFF)

    def write16(self, a, v):
        if is_periph(a):
            self.io.append(("w", a, 2, v & 0xFFFF))
        else:
            self._wb(a, v & 0xFF)
            self._wb(a + 1, (v >> 8) & 0xFF)

    def write32(self, a, v):
        if is_periph(a):
            self.io.append(("w", a, 4, v & M32))
            return
        for i in range(4):
            self._wb(a + i, (v >> (8 * i)) & 0xFF)


class Side:
    """One image: flash, name <-> address maps, its own Mem / Cpu."""

    def __init__(self, flash, funcs):
        self.flash = flash
        self.funcs = funcs                         # name -> (addr, end)
        self.starts = sorted((a, n) for n, (a, e) in funcs.items())
        self.keys = [a for a, _ in self.starts]
        self.at = {a: n for n, (a, e) in funcs.items()}
        self.mem = PMem(flash)
        self.cpu = Cpu(self.mem)

    def name_of(self, addr):
        addr &= ~1
        if addr in self.at:
            return self.at[addr]
        i = bisect.bisect_right(self.keys, addr) - 1
        if i >= 0:
            n = self.starts[i][1]
            if addr < self.funcs[n][1]:
                return "%s+0x%X" % (n, addr - self.funcs[n][0])
        return "0x%X" % addr


class Tags:
    def __init__(self):
        self.by_name, self.names = {}, []

    def tag(self, name):
        if name not in self.by_name:
            self.by_name[name] = TAG + 4 * len(self.names) + 1
            self.names.append(name)
        return self.by_name[name]

    def name(self, v):
        k = (v - TAG - 1) // 4
        return self.names[k] if TAG <= v < TAG + 4 * len(self.names) + 4 and 0 <= k < len(self.names) else None


def address_taken(side, code_ranges):
    """Functions whose address (| 1) appears as an aligned word in code / constants."""
    f, out = side.flash, {}
    for lo, hi in code_ranges:
        for a in range(lo & ~3, hi, 4):
            w = struct.unpack_from("<I", f, a)[0]
            if w & 1 and (w - 1) in side.at:
                out[w - 1] = side.at[w - 1]
    return out


STRTAG = 0xEC000000                 # string-literal tags: STRTAG | 24-bit hash of the text


def no_code_ptr(v):
    """A fuzzed value inside the code area would be a pointer to bytes that differ between the two
    images (and may equal a function address in one of them): move it to plain memory."""
    return v | 0x20000000 if in_code_area(v) else v


def install_translation(side, tags, taken):
    """32-bit loads and stores of function addresses of this image become tags (by name), and
    stores of pointers to string literals in the code area become tags by their text, so data
    that holds 'this function' / 'this text' compares equal although the addresses differ."""
    mem = side.mem
    r32, w32 = mem.read32, mem.write32
    at = dict(taken)                    # address-taken functions; test() adds the tested function
    side.taken = taken                  # itself (a screen function stores its own address)
    side.ptr_at = at
    side.self_range = (0, 0)
    strs = {}                           # tag -> address in this image
    flash = side.flash
    # addresses the image itself refers to (aligned literal words): only those can be pointers to
    # string literals; a fuzzed value that happens to point at printable bytes is just a number
    lits = set()
    for a in range(0x18000, len(flash) - 3, 4):
        w = flash[a] | flash[a + 1] << 8 | flash[a + 2] << 16 | flash[a + 3] << 24
        if in_code_area(w):
            lits.add(w)

    def str_tag(v):
        own = side.self_range                # armcc addresses its own nearby strings with adr
        if not (v in lits or own[0] <= v < own[1]) or (v - 1) in at or v in at:
            return None
        e = flash.find(b"\0", v, v + 128)
        if e <= v or not all(32 <= c < 127 for c in flash[v:e]):
            return None
        h = 0
        for c in flash[v:e]:
            h = (h * 131 + c) & 0xFFFFFF
        tag = STRTAG | h
        strs[tag] = v
        return tag

    def read32(a):
        v = r32(a)
        if STK_LO <= a < SP0:
            return v
        if v & 1 and CODE_LO <= v < CODE_HI and (v - 1) in at:
            return tags.tag(at[v - 1])
        if v & 0xFF000000 == STRTAG and v in strs:
            return strs[v]
        return v

    def write32(a, v):
        v &= M32
        if not (STK_LO <= a < SP0) and not is_periph(a):   # register values are numbers
            if v & 1 and CODE_LO <= v < CODE_HI and (v - 1) in at:
                v = tags.tag(at[v - 1])
            else:
                v = str_tag(v) or v
        w32(a, v)
    mem.read32, mem.write32 = read32, write32


def cstr(mem, a, limit=512):
    out = bytearray()
    while len(out) < limit:
        b = mem.read8((a + len(out)) & M32)
        if b == 0:
            break
        out.append(b)
    return bytes(out)


def mini_printf(mem, fmt, args):
    """The integer printf subset the firmware uses (%d %i %u %x %X %c %s %%, flags 0 - + space,
    width / precision incl. *)."""
    out = bytearray()
    i, ai = 0, 0

    def nxt():
        nonlocal ai
        v = args(ai)
        ai += 1
        return v
    while i < len(fmt):
        c = fmt[i]
        if c != 0x25:
            out.append(c)
            i += 1
            continue
        m = re.match(rb"%([-+ #0]*)(\*|\d+)?(?:\.(\*|\d+))?(hh|h|ll|l)?([diuxXcsp%])", fmt[i:])
        if not m:
            out.append(c)
            i += 1
            continue
        flags, width, prec, _, conv = m.groups()
        i += m.end()
        if conv == b"%":
            out.append(0x25)
            continue
        w = nxt() if width == b"*" else int(width) if width else 0
        if w & 0x80000000:
            w = -(0x100000000 - w)
        p = nxt() if prec == b"*" else int(prec) if prec else None
        v = nxt()
        if conv in b"di":
            v = v - (1 << 32) if v & 0x80000000 else v
            s = str(abs(v)).encode()
            if p is not None:
                s = s.rjust(p, b"0")
            s = (b"-" if v < 0 else b"+" if b"+" in flags else b" " if b" " in flags else b"") + s
        elif conv == b"u":
            s = str(v).encode()
        elif conv in b"xXp":
            s = ("%x" % v).encode()
            if conv == b"X":
                s = s.upper()
        elif conv == b"c":
            s = bytes([v & 0xFF])
        else:
            s = cstr(mem, v)
            if p is not None:
                s = s[:p]
        if w < 0:
            flags, w = flags + b"-", -w
        if len(s) < w:
            if b"-" in flags:
                s = s.ljust(w)
            elif b"0" in flags and conv not in b"cs" and p is None:
                sign = s[:1] if s[:1] in (b"-", b"+", b" ") else b""
                s = sign + s[len(sign):].rjust(w - len(sign), b"0")
            else:
                s = s.rjust(w)
        out += s
    return bytes(out)


def run_lib(kind, side, r):
    mem = side.mem
    if kind in ("cpy", "set", "aset", "clr"):
        if kind == "cpy":
            d, s, n = r[0], r[1], r[2]
            buf = [mem.read8((s + i) & M32) for i in range(min(n, 4096))]
            for i, b in enumerate(buf):
                mem.write8((d + i) & M32, b)
        else:
            d, n, c = (r[0], r[2], r[1]) if kind == "set" else (r[0], r[1], r[2]) if kind == "aset" else (r[0], r[1], 0)
            for i in range(min(n, 4096)):
                mem.write8((d + i) & M32, c & 0xFF)
        return r[0]
    if kind == "strlen":
        return len(cstr(mem, r[0]))
    if kind in ("strcpy", "strcat"):
        s = cstr(mem, r[1]) + b"\0"
        d = r[0] + (len(cstr(mem, r[0])) if kind == "strcat" else 0)
        for i, b in enumerate(s):
            mem.write8((d + i) & M32, b)
        return r[0]
    if kind == "strncpy":
        s, n = cstr(mem, r[1]), min(r[2], 4096)
        s = (s + b"\0" * n)[:n]
        for i, b in enumerate(s):
            mem.write8((r[0] + i) & M32, b)
        return r[0]
    if kind in ("snprintf", "vsnprintf"):             # bounded variants: drop the size argument
        r = [r[0], r[2], r[3], 0] if kind == "snprintf" else [r[0], r[2], r[3], 0]
        kind = "sprintf3" if kind == "snprintf" else "vsprintf"
    if kind in ("sprintf", "vsprintf", "sprintf3"):
        fmt = cstr(mem, r[1])
        if kind == "sprintf3":                       # snprintf(buf, n, fmt, a0, [sp]...)
            sp = side.cpu.r[13]
            args = lambda k: r[2] if k == 0 else mem.read32((sp + 4 * (k - 1)) & M32)
        elif kind == "sprintf":
            sp = side.cpu.r[13]
            args = lambda k: (r[2], r[3])[k] if k < 2 else mem.read32((sp + 4 * (k - 2)) & M32)
        else:
            ap = r[2]
            args = lambda k: mem.read32((ap + 4 * k) & M32)
        s = mini_printf(mem, fmt, args) + b"\0"
        for i, b in enumerate(s):
            mem.write8((r[0] + i) & M32, b)
        return len(s) - 1
    if kind == "malloc":
        side.heap = getattr(side, "heap", HEAP) + 0x1000
        return side.heap
    return 0                                      # free


class Runner:
    def __init__(self, side, tags, arity, void, rtype=None, params=()):
        self.side, self.tags, self.arity, self.void = side, tags, arity, void
        self.params = list(params)
        self.rtype = rtype or (lambda name: (4, 1))

    def norm(self, v):
        mem = self.side.mem
        if STK_LO <= v < SP0:
            raw = bytes(mem.stk.get(v + i, 0) for i in range(min(16, SP0 - v)))
            k = raw.find(b"\0")
            if k >= 3 and all(32 <= c < 127 for c in raw[:k]):
                return ("stk", raw[:k + 1], v)       # a text buffer: compare the text
            return ("stk", b"", v)                   # out-parameter / binary buffer: not compared
        t = self.tags.name(v)
        if t:
            return ("fn", t, v)
        if v & 1 and CODE_LO <= v < CODE_HI and (v - 1) in self.side.taken:
            return ("fn", self.side.taken[v - 1], v)
        if in_code_area(v):
            f = mem.flash
            e = f.find(b"\0", v, v + 256)
            s = bytes(f[v:e if e >= 0 else v + 256])
            # an odd address is a pointer to code unless a text starts there: files built -Os
            # keep their string literals unaligned
            if not v & 1 or (e >= 0 and s and is_text(s)):
                return ("rom", s, v)
        return v

    def run(self, lo, hi, seed, inp, sites=None):
        side = self.side
        cpu, mem = side.cpu, side.mem
        mem.reset(seed, inp)
        side.heap = HEAP
        r = cpu.r
        for i in range(13):
            v = inp.get(("r", i))
            if v is None:
                h = equiv.mix(0x1000 + i, seed)
                v = equiv.small(h) if (i < 4 and h & 0x10000) else (0x20100000 + 0x1000 * i + (h & 0xFFC) if i < 4 and h & 0x60000 else h)
            r[i] = v = no_code_ptr(v)
            mem.readlog[("r", i)] = (4, v)
        for i, kind in enumerate(self.params[:4]):
            if kind and kind[0] < 4:
                bits = 8 * kind[0]
                v = r[i] & ((1 << bits) - 1)
                if kind[1] and v >> (bits - 1):
                    v |= M32 ^ ((1 << bits) - 1)
                r[i] = v
        saved = list(r[4:12])
        r[13], r[14], r[15] = SP0, RET | 1, lo
        cpu.n = cpu.z = cpu.c = cpu.v = cpu.q = 0
        cpu.itstate = 0
        calls, cmplog, cov = [], [], set()
        flash = mem.flash
        cache, cond, decode_at = cpu.cache, cpu.cond, cpu.decode_at
        n = ncall = 0
        status = "ok"
        try:
            while True:
                n += 1
                if n > equiv.BUDGET or len(mem.io) > equiv.MAX_IO or len(calls) > equiv.MAX_CALLS \
                        or len(mem.w) > equiv.MAX_BYTES:
                    status = "timeout"
                    break
                pc = r[15]
                if not (lo <= pc < hi):
                    if pc == RET:
                        break
                    name = self.tags.name(pc | 1) or side.name_of(pc)
                    if "+" in name:              # a pointer from memory into the middle of code
                        name = "0x%X" % pc
                    if name in ("OS_Svc", "__no_bin_match_but_same_effect_OS_Svc"):
                        calls.append((("svc", 0), (r[0],), mem.h, len(mem.io)))   # armcc inlines svc 0
                        r[15] = r[14] & ~1
                        continue
                    kind = LIB.get(name)
                    if kind:
                        r[0] = run_lib(kind, side, list(r[:4])) & M32
                        r[15] = r[14] & ~1
                        continue
                    ar = self.arity(name)
                    kinds = params_of(name)
                    args = [self.norm(ext(r[k], kinds[k] if k < len(kinds) else None)) for k in range(min(ar, 4))]
                    name = ALIAS.get(name, name)
                    args += [self.norm(mem.read32(r[13] + 4 * k)) for k in range(max(0, ar - 4))]
                    calls.append((name, tuple(args), mem.h, len(mem.io)))
                    key = ("c", ncall)
                    v = inp.get(key)
                    h = equiv.mix(0x2000 + ncall, seed)
                    if v is None:
                        v = equiv.small(h) if h & 0x30000 else h
                    width, signed = self.rtype(name)
                    if width < 4:                    # a real callee extends its result (AAPCS)
                        v &= (1 << (8 * width)) - 1
                        if signed and v >> (8 * width - 1):
                            v |= M32 ^ ((1 << (8 * width)) - 1)
                    if len(mem.readlog) < equiv.MAX_LOG:
                        mem.readlog[key] = (4, v)
                    for k in range(min(ar, 4)):
                        a = r[k]
                        if STK_LO <= a < SP0:
                            for bi in range(4 - (a & 3)):    # the callee fills the buffer
                                okey = ("o", ncall, k, bi)
                                ov = inp.get(okey)
                                if ov is None:
                                    ov = equiv.small(equiv.mix(0x7000 + ncall * 64 + k * 8 + bi, seed))
                                if len(mem.readlog) < equiv.MAX_LOG:
                                    mem.readlog[okey] = (1, ov & 0xFF)
                                if a + bi < SP0:
                                    mem.stk[a + bi] = ov & 0xFF
                    r[0] = no_code_ptr(v)       # r1-r3 kept: armcc used same-file callees' register use
                    cpu.n, cpu.z, cpu.c, cpu.v = h & 1, (h >> 1) & 1, (h >> 2) & 1, (h >> 3) & 1
                    r[15] = r[14] & ~1
                    ncall += 1
                    continue
                cov.add(pc - lo)
                if flash[pc + 1] == 0xDF and not cpu.itstate:
                    calls.append((("svc", flash[pc]), (r[0],), mem.h, len(mem.io)))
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
            status = "fault: %s" % ex
        ret = None if self.void else self.norm(r[0])
        end = {"status": status.split(":")[0], "ret": ret, "saved": tuple(r[4:12]) == tuple(saved), "sp": r[13] == SP0}
        return {"calls": calls, "end": end, "w": dict(mem.w), "io": list(mem.io), "cov": cov,
                "log": dict(mem.readlog), "status": status, "n": n, "cmp": cmplog}


def is_text(b):
    """Bytes behind a pointer (up to the NUL, which is not included) that look like a string."""
    return len(b) >= 0 and all(32 <= c < 127 or c in (9, 10, 13) for c in b)


def ext(v, kind):
    """A register value as a callee with that parameter type uses it."""
    if not kind or kind[0] >= 4:
        return v
    bits = 8 * kind[0]
    v &= (1 << bits) - 1
    if kind[1] and v >> (bits - 1):
        v |= M32 ^ ((1 << bits) - 1)
    return v


def params_of(name):
    for x in (name, "__no_bin_match_but_same_effect_" + name, "__not_perfect_bin_" + name):
        if x in PARAMS:
            return PARAMS[x]
    return []


def same_arg(p, q):
    if p == q:
        return True
    if isinstance(p, tuple) and isinstance(q, tuple) and p[0] == q[0]:
        if p[0] == "stk":                              # text buffers by text; anything else unknown
            return p[1] == q[1] if (p[1] and q[1]) else True
        if p[0] == "rom":                              # pointers to text by text, numbers by value
            return p[2] == q[2] or (is_text(p[1]) and p[1] == q[1])
        return p[1] == q[1]
    pv = p[2] if isinstance(p, tuple) else p           # e.g. a number that looks like a pointer
    qv = q[2] if isinstance(q, tuple) else q
    return pv == qv and not (isinstance(p, tuple) and p[0] in ("stk", "rom"))


def first_diff(a, b):
    tmo = a["end"]["status"] == "timeout" or b["end"]["status"] == "timeout"
    for i, (x, y) in enumerate(zip(a["calls"], b["calls"])):
        if x[0] != y[0]:
            return "call #%d: %s vs %s" % (i, x[0], y[0])
        if not all(same_arg(p, q) for p, q in zip(x[1], y[1])):
            return "call #%d to %s: arguments %s vs %s" % (i, x[0], fmt(x[1]), fmt(y[1]))
        if x[2] != y[2]:
            return "call #%d to %s: memory differs before the call: %s" % (i, x[0], memdiff(a, b))
        if x[3] != y[3]:
            return "call #%d to %s: peripheral accesses differ before the call" % (i, x[0])
    if tmo:
        return None
    if len(a["calls"]) != len(b["calls"]):
        k = min(len(a["calls"]), len(b["calls"]))
        extra = (a["calls"] if len(a["calls"]) > k else b["calls"])[k][0]
        return "number of calls %d vs %d (first extra: %s)" % (len(a["calls"]), len(b["calls"]), extra)
    ea, eb = dict(a["end"]), dict(b["end"])
    if not same_arg(ea.pop("ret"), eb.pop("ret")) or ea != eb:
        return "end state %s vs %s" % (a["end"], b["end"])
    if a["io"] != b["io"]:
        for i, (x, y) in enumerate(zip(a["io"], b["io"])):
            if x != y:
                return "peripheral access #%d: %s vs %s" % (i, x, y)
        return "peripheral access count %d vs %d" % (len(a["io"]), len(b["io"]))
    if a["w"] != b["w"]:
        return "memory at return: " + memdiff(a, b)
    return None


def fmt(args):
    return "(" + ", ".join(("%s:%s=0x%X" % (x[0], x[1][:16].hex() if isinstance(x[1], bytes) else x[1], x[2]))
                           if isinstance(x, tuple) else "0x%X" % x for x in args) + ")"


def memdiff(a, b):
    ks = sorted(set(a["w"]) | set(b["w"]))
    d = [k for k in ks if a["w"].get(k) != b["w"].get(k)]
    return ", ".join("[%08X] %s vs %s" % (k, a["w"].get(k), b["w"].get(k)) for k in d[:6]) + \
        (" (%d bytes)" % len(d) if d else " order of stores only")


def load_new(elf):
    nm = str(gccbuild.GCC_BIN / ("arm-none-eabi-nm" + gccbuild.EXE))
    out = subprocess.run([nm, "-S", "--defined-only", str(elf)], capture_output=True, text=True).stdout
    funcs, nosize = {}, []
    for line in out.splitlines():
        f = line.split()
        if len(f) == 4 and f[2] in "Tt" and CODE_LO <= int(f[0], 16) < CODE_HI:
            a = int(f[0], 16) & ~1
            funcs.setdefault(f[3], (a, a + int(f[1], 16)))
        elif len(f) == 3 and f[1] in "Tt" and CODE_LO <= int(f[0], 16) < CODE_HI:
            nosize.append((int(f[0], 16) & ~1, f[2]))
    starts = sorted({a for a, _ in funcs.values()} | {a for a, _ in nosize})
    for a, n in nosize:
        i = bisect.bisect_right(starts, a)
        funcs.setdefault(n, (a, starts[i] if i < len(starts) else a + 2))
    return funcs


def dwarf_arity(elf):
    """name -> argument registers, from the DWARF of the rebuilt ELF (definitions only)."""
    od = str(gccbuild.GCC_BIN / ("arm-none-eabi-objdump" + gccbuild.EXE))
    out = subprocess.run([od, "--dwarf=info", str(elf)], capture_output=True, text=True, errors="replace").stdout
    dies, order = {}, []
    cur = None
    for line in out.splitlines():
        m = re.match(r"\s*<(\d+)><([0-9a-f]+)>: Abbrev Number: \d+ \((DW_TAG_\w+)\)", line)
        if m:
            cur = {"depth": int(m.group(1)), "tag": m.group(3)}
            dies[int(m.group(2), 16)] = cur
            order.append(cur)
            continue
        m = re.match(r"\s*<[0-9a-f]+>\s+(DW_AT_\w+)\s*:\s*(.*)$", line)
        if m and cur is not None:
            cur[m.group(1)] = m.group(2)

    def base_of(ref, depth=0):
        """(bytes, signed) of a scalar parameter type, None for anything else."""
        d = dies.get(ref)
        if d is None or depth > 8:
            return None
        if d["tag"] in ("DW_TAG_typedef", "DW_TAG_const_type", "DW_TAG_volatile_type"):
            m = re.search(r"<0x([0-9a-f]+)>", d.get("DW_AT_type", ""))
            return base_of(int(m.group(1), 16), depth + 1) if m else None
        if d["tag"] == "DW_TAG_base_type":
            enc = d.get("DW_AT_encoding", "")
            return int(d.get("DW_AT_byte_size", "4"), 0), "signed" in enc and "unsigned" not in enc
        if d["tag"] == "DW_TAG_enumeration_type":
            return int(d.get("DW_AT_byte_size", "4"), 0), False
        return None

    def size_of(ref, depth=0):
        d = dies.get(ref)
        if d is None or depth > 8:
            return 4
        if d["tag"] in ("DW_TAG_typedef", "DW_TAG_const_type", "DW_TAG_volatile_type"):
            m = re.search(r"<0x([0-9a-f]+)>", d.get("DW_AT_type", ""))
            return size_of(int(m.group(1), 16), depth + 1) if m else 4
        if d["tag"] in ("DW_TAG_structure_type", "DW_TAG_union_type"):
            return int(d.get("DW_AT_byte_size", "4"), 0)
        return 4
    res = {}
    k = 0
    while k < len(order):
        d = order[k]
        if d["tag"] == "DW_TAG_subprogram" and "DW_AT_low_pc" in d and "DW_AT_name" in d:
            name = d["DW_AT_name"].split(":")[-1].strip()
            regs, j = 0, k + 1
            kinds = []
            while j < len(order) and order[j]["depth"] > d["depth"]:
                c = order[j]
                if c["depth"] == d["depth"] + 1 and c["tag"] == "DW_TAG_formal_parameter":
                    m = re.search(r"<0x([0-9a-f]+)>", c.get("DW_AT_type", ""))
                    n_regs = max(1, (size_of(int(m.group(1), 16)) + 3) // 4) if m else 1
                    k0 = base_of(int(m.group(1), 16)) if m else None
                    if k0 is None and m:          # aggregate by value: the padding bytes are not data
                        sz = size_of(int(m.group(1), 16))
                        kinds += [(min(4, sz - 4 * i), False) if sz - 4 * i < 4 else None
                                  for i in range(n_regs)]
                    else:
                        kinds += [k0 if n_regs == 1 else None] * n_regs
                    regs += n_regs
                if c["depth"] == d["depth"] + 1 and c["tag"] == "DW_TAG_unspecified_parameters":
                    regs = 4
                j += 1
            res[name] = (regs, "DW_AT_type" not in d)
            PARAMS[name] = kinds
            rm = re.search(r"<0x([0-9a-f]+)>", d.get("DW_AT_type", ""))
            rk = base_of(int(rm.group(1), 16)) if rm else None
            if rk:                           # return type (functions made by macros, too)
                for nm in (name, name.split("__no_bin_match_but_same_effect_")[-1]):
                    RTYPES.setdefault(nm, (rk[0], 1 if rk[1] else 0))
        k += 1
    return res


def sites_of(side, lo, hi):
    """Compare sites for the input-to-state mutation (immediate / register compares, cbz)."""
    sites = {}
    a = lo
    mem = side.mem
    while a < hi:
        hw = mem.read16(a)
        if hw >> 11 >= 0x1D:
            a += 4
            continue
        if hw >> 11 == 0x05:                        # cmp rn,#imm8
            sites[a - lo] = ((hw >> 8) & 7, hw & 0xFF, True)
        elif hw >> 6 == 0x10A:                      # cmp rn,rm (low)
            sites[a - lo] = (hw & 7, (hw >> 3) & 7, False)
        elif hw & 0xF500 == 0xB100:                 # cbz / cbnz
            sites[a - lo] = (hw & 7, 0, True)
        a += 2
    return sites


def test(name, orig, new, tags, arity, void, runs, t_lim, rng):
    lo_a, hi_a = orig.funcs[name]
    lo_b, hi_b = new.funcs[name]
    prm = next((PARAMS[x] for x in (name, "__no_bin_match_but_same_effect_" + name, "__not_perfect_bin_" + name)
                if x in PARAMS), [])
    ra, rb = Runner(orig, tags, arity, void, RTYPE, prm), Runner(new, tags, arity, void, RTYPE, prm)
    added = [(s, lo) for s, lo in ((orig, lo_a), (new, lo_b)) if lo not in s.ptr_at]
    for s, lo in added:                 # the tested function's own address compares by name
        s.ptr_at[lo] = name
    orig.self_range, new.self_range = (lo_a, hi_a), (lo_b, hi_b)
    try:
        return _test(name, orig, new, tags, arity, void, runs, t_lim, rng, ra, rb, lo_a, hi_a, lo_b, hi_b)
    finally:
        for s, lo in added:
            del s.ptr_at[lo]


def _test(name, orig, new, tags, arity, void, runs, t_lim, rng, ra, rb, lo_a, hi_a, lo_b, hi_b):
    sites = sites_of(new, lo_b, hi_b)
    consts = sorted({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 16, 32, 0x55, 0xAA, 0x7F, 0x80, 0xFF, 0x100, 0xFFFF,
                     0x7FFFFFFF, 0x80000000, M32} | {v[1] for v in sites.values() if v[2]})
    constset = frozenset(consts) - {0}
    corpus = [({}, 1, [], [])]
    cov_a, cov_b = set(), set()
    t_end = time.time() + t_lim
    done = last_gain = 0
    for it in range(runs):
        if time.time() > t_end or it - last_gain > 600:
            break
        done = it + 1
        inp0, seed0, keys0, cmps0 = corpus[rng.randrange(len(corpus))] if it else corpus[0]
        inp, seed = dict(inp0), seed0
        if it:
            if rng.random() < 0.15:
                seed, inp = rng.randrange(1 << 30), {}
            elif cmps0 and rng.random() < 0.5:
                x, y = cmps0[rng.randrange(len(cmps0))]
                if rng.random() < 0.3:
                    x, y = y, x
                equiv.solve(inp, keys0, x, (y + rng.choice((0, 0, 0, 1, -1))) & M32, rng, constset)
            else:
                keys = [(k, sv[0]) for k, sv in keys0]
                for _ in range(rng.choice((1, 1, 2, 3))):
                    if not keys:
                        break
                    key, size = keys[rng.randrange(len(keys))]
                    v = consts[rng.randrange(len(consts))] if rng.random() < 0.85 else rng.getrandbits(32)
                    if key[0] == "m":
                        for b in range(size):
                            inp[("m", key[1] + b)] = (v >> (8 * b)) & 0xFF
                    else:
                        inp[key] = v
        a = ra.run(lo_a, hi_a, seed, inp)
        b = rb.run(lo_b, hi_b, seed, inp, sites)
        d = first_diff(a, b)
        if d and VERBOSE:
            print("  orig: %s, %d steps, %d calls: %s" % (a["status"], a["n"], len(a["calls"]), [c[0] for c in a["calls"]][:12]))
            print("  new:  %s, %d steps, %d calls: %s" % (b["status"], b["n"], len(b["calls"]), [c[0] for c in b["calls"]][:12]))
            print("  inputs: %s" % sorted(inp.items(), key=str)[:20])
        if d:
            return "DIFFERENT", "run %d seed %d: %s" % (it, seed, d), len(cov_b), len(sites)
        if not (a["cov"] <= cov_a and b["cov"] <= cov_b):
            cov_a |= a["cov"]
            cov_b |= b["cov"]
            last_gain = it
            if len(corpus) < equiv.MAX_CORPUS:
                corpus.append((inp, seed, list(a["log"].items()), b["cmp"]))
    n_insn = count_insns(new, lo_b, hi_b)
    return "SAME", "%d runs, coverage %d/%d instructions of the rebuilt code" % (done, len(cov_b), n_insn), 0, 0


def count_insns(side, lo, hi):
    a, n = lo, 0
    while a < hi:
        hw = side.mem.read16(a)
        a += 4 if hw >> 11 >= 0x1D else 2
        n += 1
    return n


RTYPES = {}
VERBOSE = False
VOIDS = set()
PARAMS = {}                         # name -> [(bytes, signed) or None] per argument register


def RTYPE(name):
    return RTYPES.get(name.split("+")[0], (4, 1))


def load_rtypes():
    import protocheck
    for f in sorted((me3k.RE / "src").rglob("*.c")):
        t = protocheck.strip_comments(f.read_text(errors="replace"))
        for m in protocheck.DECL.finditer(t):
            if m.group(4).strip() != ";":
                ty = protocheck.TYPES.get(protocheck.norm(m.group(1)))
                if ty and ty[0]:
                    RTYPES[m.group(2)] = ty


def merge_parts(out):
    """Append the part files of the parallel workers to out (in name order) and delete them."""
    parts = sorted(out.parent.glob(out.stem + ".part*.txt"))
    lines = []
    for q in parts:
        lines += [l for l in q.read_text().splitlines() if l.strip()]
    if lines:
        lines.sort(key=lambda l: l.split()[1] if len(l.split()) > 1 else "")
        with open(out, "a") as f:
            f.write("\n".join(lines) + "\n")
    for q in parts:
        q.unlink()
    return lines


def run_parallel(names, out, opt, elf, jobs, only):
    """The functions are independent: test them in `jobs` worker processes (each with its own
    memory limit: the job object of this process limits every process in it)."""
    jobs = min(jobs, len(names))
    procs = []
    for i in range(jobs):
        part = out.parent / ("%s.part%d.txt" % (out.stem, i))
        cmd = [sys.executable, str(Path(__file__)), str(elf), *names, "--shard", "%d/%d" % (i, jobs),
               "--out", str(part), "--jobs", "1"]
        for k in ("--time", "--runs"):
            if k in opt:
                cmd += [k, opt[k]]
        if VERBOSE:
            cmd.append("-v")
        log = open(out.parent / ("%s.part%d.log" % (out.stem, i)), "w")
        procs.append((subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT), log))
    print("%d functions in %d worker processes" % (len(names), jobs), flush=True)
    t0, last = time.time(), -1
    while any(pr.poll() is None for pr, _ in procs):
        time.sleep(5)
        n = sum(len(q.read_text().splitlines()) for q in out.parent.glob(out.stem + ".part*.txt"))
        if n != last and time.time() - t0 > 60:
            print("  %d / %d done (%.0f min)" % (n, len(names), (time.time() - t0) / 60), flush=True)
            t0, last = time.time(), n
    for _, log in procs:
        log.close()
    lines = merge_parts(out) if not only else []
    if only:
        parts = sorted(out.parent.glob(out.stem + ".part*.txt"))
        for q in parts:
            lines += q.read_text().splitlines()
            q.unlink()
    for q in out.parent.glob(out.stem + ".part*.log"):
        txt = q.read_text()
        if VERBOSE or "Traceback" in txt or "ABORTED" in txt:
            print(txt[-3000:])
        q.unlink()
    for l in sorted(lines):
        print(l)
    return max(pr.returncode or 0 for pr, _ in procs)


def main():
    import random
    load_rtypes()
    av = sys.argv[1:]
    opt = {}
    for k in ("--time", "--runs", "--out", "--skip", "--jobs", "--shard"):
        if k in av:
            opt[k] = av[av.index(k) + 1]
            del av[av.index(k):av.index(k) + 2]
    global VERBOSE
    VERBOSE = "-v" in av
    av = [x for x in av if x != "-v"]
    resume = "--resume" in av
    av = [x for x in av if x != "--resume"]
    elf = Path(av[0])
    only = av[1:]
    binf = elf.parent / "ARM.bin" if (elf.parent / "ARM.bin").exists() else elf.with_suffix(".bin")
    fw = me3k.firmware()
    f_orig = bytearray(b"\xFF" * 0x80000)
    f_orig[0x18000:0x18000 + len(fw)] = fw
    nb = binf.read_bytes()
    f_new = bytearray(b"\xFF" * 0x80000)
    f_new[0x18000:0x18000 + len(nb)] = nb
    syms, starts = me3k.load_symbols()
    end_fw = me3k.FLASH_BASE + len(fw)
    ofuncs = {n: (s.addr, me3k.slot_end(s.addr, starts, end_fw)) for n, s in syms.items()
              if s.is_code and me3k.FLASH_BASE <= s.addr < 0x59DCA}
    ofuncs["MemCopy"] = (syms["MemCopy"].addr, syms["MemCopy"].addr + 2)
    nfuncs = load_new(elf)
    for pfx in ("__no_bin_match_but_same_effect_", "__not_perfect_bin_"):
        for n in list(nfuncs):
            if n.startswith(pfx) and n[len(pfx):] not in nfuncs:
                nfuncs[n[len(pfx):]] = nfuncs[n]
        for n in list(ofuncs):
            if n.startswith(pfx) and n[len(pfx):] not in ofuncs:
                ofuncs[n[len(pfx):]] = ofuncs[n]
    orig, new = Side(f_orig, ofuncs), Side(f_new, nfuncs)
    tags = Tags()
    install_translation(orig, tags, address_taken(orig, [(0x18000, 0x6D238)]))
    install_translation(new, tags, address_taken(new, [(0x18000, 0x18000 + len(nb))]))
    defs = regmap.src_defs()
    defs_by_addr = {syms[n].addr & ~1: v[0] for n, v in defs.items() if n in syms and syms[n].is_code}
    acache = {}

    dw = dwarf_arity(elf)
    VOIDS.update(n for n, (r, v) in dw.items() if v)
    dw = {n: r for n, (r, v) in dw.items()}
    for pfx in ("__no_bin_match_but_same_effect_", "__not_perfect_bin_"):
        for n in list(dw):
            if n.startswith(pfx):
                dw.setdefault(n[len(pfx):], dw[n])

    def arity(name):
        if name in acache:
            return acache[name]
        base = name.split("+")[0]
        if base in LIB_ARITY:
            n = LIB_ARITY[base]
        elif base.startswith("0x") or "+" in name:
            n = 0                      # call through a pointer from memory (menu handlers etc.)
        elif base in dw:
            n = dw[base]
        elif base in defs:
            n = defs[base][0]
        elif base in regmap.AEABI:
            n = regmap.AEABI[base]
        elif base in ofuncs:
            n = regmap.callee_arity(ofuncs[base][0], fw, defs_by_addr)
        else:
            n = 4
        acache[name] = min(n, 4)
        return acache[name]
    asm = {"SVC_Handler", "PendSV_Handler", "OSStartHighRdy", "OSStartHighRdy_Svc", "OS_SvcEnterCritical",
           "OS_SvcExitCritical", "OS_SvcSetPrivileged", "OS_SetUnprivileged", "OS_TaskEntry",
           "JumpToImage", "JumpToImage2"}
    names = only or sorted(n for n in ofuncs if n in nfuncs and nfuncs[n][0] != ofuncs[n][0] and n not in asm
                           and not LIBRARY_RE.match(n))
    if "--skip" in opt:
        names = [n for n in names if not re.search(opt["--skip"], n)]
    out = Path(opt.get("--out", me3k.RE / "build" / "equivimg.txt"))
    shard = opt.get("--shard")
    if shard:                                   # worker: every n-th function, results to its part file
        i, n = map(int, shard.split("/"))
        names = names[i::n]
        out = Path(opt["--out"])
    else:
        merge_parts(out)                        # results of workers of an interrupted run
    done = set()
    if resume and out.exists():
        done = {l.split()[1] for l in out.read_text().splitlines() if len(l.split()) > 1}
    names = [n for n in names if n not in done]
    jobs = int(opt.get("--jobs", 4))
    if not shard and jobs > 1 and len(names) > 1:
        return run_parallel(names, out, opt, elf, jobs, bool(only))
    rng = random.Random(1)
    runs = int(opt.get("--runs", 2000))
    t_lim = float(opt.get("--time", 20))
    f = open(out, "a") if (not only or shard) else None
    for k, name in enumerate(names):
        void = any(x in VOIDS for x in (name, "__no_bin_match_but_same_effect_" + name, "__not_perfect_bin_" + name)) \
            or defs.get(name, (4, False))[1]
        t0 = time.time()
        try:
            verdict, note, _, _ = test(name, orig, new, tags, arity, void, runs, t_lim, rng)
        except Exception as ex:                 # interpreter / harness problem: record, go on
            verdict, note = "ERROR", "%s: %s" % (type(ex).__name__, str(ex)[:200])
        line = "%-9s %s  %s  (%.0f s)" % (verdict, name, note, time.time() - t0)
        print(line, flush=True)
        if f:
            f.write(line + "\n")
            f.flush()
    return 0


if __name__ == "__main__":
    if not equiv.limit_memory(equiv.MEM_LIMIT_MB):
        print("warning: no memory limit set for this process")
    try:
        sys.exit(main())
    except MemoryError:
        print("ABORTED: memory limit of %d MB reached" % equiv.MEM_LIMIT_MB)
        sys.exit(3)
