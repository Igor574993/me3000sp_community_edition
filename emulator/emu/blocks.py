# SPDX-License-Identifier: 0BSD
"""Faster execution of the firmware: Thumb code translated into Python functions.

A stretch of instructions ("block") becomes the source of one Python function, with the flags in
local variables and RAM access inline. It follows B and BL, leaves through the taken side of a
forward conditional branch and ends at an indirect or backward branch. What the translator does not
know inline is done by the closures of cpu.py.

The result is the same as that of Cpu.run, instruction for instruction: a block is only entered when
the code there has started BlockCpu.hot times, the slice has at least as many instructions left as
the block is long and the CPU is not inside an IT block (else one instruction is done the old way),
a slice ends at the same instruction (irq_dirty, stop), and cpu.cycles, which the peripherals read as
the time, is brought up to date at the same points. The test group "lockstep" of
firmware/tools/releasetest.py runs both side by side and compares them. ME3K_INTERPRETER=1 in the environment, or Machine(blocks=False), switches this module off.
"""
import struct

from .cpu import Cpu, M32, MASK_ONLY, SLICE, decode16, decode32, decode_imm_shift, expand_imm_c, shift_c, sx
from .memory import (FLASH_SIZE, RAM1_BASE, RAM1_SIZE, RAM2_BASE, RAM2_SIZE, u16_from, u16_into, u32_from,
                     u32_into)

MAXLEN = 48            # most instructions in a block
_CODE = {}             # source -> factory (shared by every Cpu of the process)
_PACK = {}
COND = {0: ('Z', 'Z'), 1: ('Z', 'not Z'), 2: ('C', 'C'), 3: ('C', 'not C'), 4: ('N', 'N'), 5: ('N', 'not N'),
        6: ('V', 'V'), 7: ('V', 'not V'), 8: ('CZ', 'C and not Z'), 9: ('CZ', '(not C or Z)'),
        10: ('NV', 'N == V'), 11: ('NV', 'N != V'), 12: ('NZV', '(not Z and N == V)'),
        13: ('NZV', '(Z or N != V)')}
ATTR = {'N': 'n', 'Z': 'z', 'C': 'c', 'V': 'v'}


def _packer(n):
    s = _PACK.get(n)
    if s is None:
        s = _PACK[n] = struct.Struct('<%dI' % n)
    return s


class _Stop(Exception):
    """the instruction at this pc cannot start or continue a block"""


class _NoIT(Exception):
    """this IT block is left to the single-step loop"""


class Gen:
    def __init__(self, cpu, pc):
        self.cpu = cpu
        self.mem = cpu.mem
        self.pc0 = pc
        self.L = []
        self.k = 0                  # instructions before the one being translated
        self.fl = dict.fromkeys('NZCV', 'attr')
        self.eager = False
        self.in_it = False
        self.it_after = 0
        self.u = 0
        self.goto = None
        self.bl_ret = None
        self.pcs = set()
        self.fb = []                # fall-back closures
        self.env = {}
        self.done = False

    # ---- flags: 'attr' (the cpu attribute is current), 'clean' / 'dirty' (the local variable is
    # current; dirty = newer than the attribute) or the source of an expression that gives the value
    def need(self, flags):
        for f in flags:
            st = self.fl[f]
            if st == 'attr':
                self.L.append('%s = c.%s' % (f, ATTR[f]))
                self.fl[f] = 'clean'
            elif st not in ('clean', 'dirty'):
                self.L.append('%s = %s' % (f, st))
                self.fl[f] = 'dirty'

    def setflag(self, f, expr):
        if self.eager:
            self.L.append('%s = %s' % (f, expr))
            self.fl[f] = 'dirty'
        else:
            self.fl[f] = expr

    def local(self, flags):
        """the lines before assigned the local variables"""
        for f in flags:
            self.fl[f] = 'dirty'

    def flush_src(self):
        out = []
        for f in 'NZCV':
            st = self.fl[f]
            if st in ('attr', 'clean'):
                continue
            e = f if st == 'dirty' else st
            out.append('c.%s = %s' % (ATTR[f], ('1 if %s else 0' % e) if f == 'Z' else e))
        return out

    def flush(self):
        self.L += self.flush_src()
        for f in 'NZCV':
            st = self.fl[f]
            if st == 'dirty':
                self.fl[f] = 'clean'
            elif st != 'clean':
                self.fl[f] = 'attr'

    def forget(self):
        self.fl = dict.fromkeys('NZCV', 'attr')

    def uniq(self):
        self.u += 1
        return self.u

    def early(self, indent, extra=()):
        """source of an early end after the current instruction (k + 1 instructions done)"""
        out = [indent + s for s in list(extra) + self.flush_src()]
        if self.it_after:
            out.append(indent + 'c.itstate = %d' % self.it_after)
        out.append(indent + 'return %d' % ~(self.k + 1))
        return out

    def side(self, cond, tgt):
        """leave the block for tgt when cond holds, else go on"""
        self.L.append('if %s:' % cond)
        self.L += ['    ' + x for x in self.flush_src()]
        self.L.append('    r[15] = %d' % tgt)
        self.L.append('    return %d' % (self.k + 1))

    def ret(self):
        self.flush()
        self.L.append('return %d' % (self.k + 1))
        self.done = True

    # ---- fall-back to the closure of cpu.py
    def fallback(self, pc, size, hw1, hw2, ends):
        """ends: None = goes on, 'pc' = may change the pc, 'exit' = always ends the slice"""
        if self.in_it:
            raise _NoIT()
        f = decode16(self.cpu, pc, hw1) if size == 2 else decode32(self.cpu, pc, hw1, hw2)
        name = 'f%d' % len(self.fb)
        self.fb.append(f)
        self.flush()
        self.L.append('r[15] = %d' % (pc + size))
        self.L.append('%s(c)' % name)
        self.forget()
        if ends == 'exit':
            self.L.append('return %d' % ~(self.k + 1))
            self.done = True
        else:
            self.L.append('if c.irq_dirty or c.stop: return %d' % ~(self.k + 1))
            if ends == 'pc':
                self.L.append('return %d' % (self.k + 1))
                self.done = True

    # ---- memory
    def load(self, addr, size, nxt, dst, sign=False, after=()):
        """dst: source with %s for the value; after: lines that complete the instruction"""
        L = self.L
        lim = {1: 0, 2: 1, 4: 3}[size]
        if size == 1:
            g = lambda arr: '%s[o]' % arr
            ga = 'flash[a]'
        else:
            u = 'u32' if size == 4 else 'u16'
            g = lambda arr: '%s(%s, o)[0]' % (u, arr)
            ga = '%s(flash, a)[0]' % u
        L.append('a = %s' % addr)
        L.append('o = a - %d' % RAM1_BASE)
        L.append('if 0 <= o < %d: v = %s' % (RAM1_SIZE - lim, g('ram1')))
        L.append('else:')
        L.append('    o = a - %d' % RAM2_BASE)
        L.append('    if 0 <= o < %d: v = %s' % (RAM2_SIZE - lim, g('ram2')))
        L.append('    elif a < %d: v = %s' % (FLASH_SIZE - lim, ga))
        L.append('    else:')
        L.append('        r[15] = %d' % nxt)
        L.append('        v = rd%d(a)' % (size * 8))
        L.append('        if c.irq_dirty or c.stop:')
        if sign:
            sb = 0x80 if size == 1 else 0x8000
            val = '(v - ((v & %d) << 1)) & 4294967295' % sb
        else:
            val = 'v'
        comp = [dst % val] + list(after)
        L += self.early('            ', comp)
        L += comp

    def store(self, addr, size, nxt, val, after=()):
        L = self.L
        lim = {1: 0, 2: 1, 4: 3}[size]
        if size == 1:
            p = lambda arr: '%s[o] = %s' % (arr, val)
        else:
            p = lambda arr: 'p%d(%s, o, %s)' % (size * 8, arr, val)
        L.append('a = %s' % addr)
        L.append('o = a - %d' % RAM1_BASE)
        L.append('if 0 <= o < %d: %s' % (RAM1_SIZE - lim, p('ram1')))
        L.append('else:')
        L.append('    o = a - %d' % RAM2_BASE)
        L.append('    if 0 <= o < %d: %s' % (RAM2_SIZE - lim, p('ram2')))
        L.append('    else:')
        L.append('        r[15] = %d' % nxt)
        L.append('        wr%d(a, %s)' % (size * 8, val))
        L.append('        if c.irq_dirty or c.stop:')
        L += self.early('            ', after)
        L += list(after)

    def push(self, regs, base_reg, nxt, pc, size, hw1, hw2, wb=True):
        """STMDB base!, {regs}: every word in one of the RAM blocks, else the closure"""
        n = len(regs)
        cnt = 4 * n
        pk = 'pk%d' % n
        self.env[pk] = _packer(n).pack_into
        vals = ', '.join('r[%d]' % i for i in regs)
        L = self.L
        L.append('a = (r[%d] - %d) & 4294967295' % (base_reg, cnt))
        L.append('o = a - %d' % RAM1_BASE)
        L.append('if 0 <= o <= %d:' % (RAM1_SIZE - cnt))
        L.append('    %s(ram1, o, %s)' % (pk, vals))
        if wb:
            L.append('    r[%d] = a' % base_reg)
        L.append('else:')
        L.append('    o = a - %d' % RAM2_BASE)
        L.append('    if 0 <= o <= %d:' % (RAM2_SIZE - cnt))
        L.append('        %s(ram2, o, %s)' % (pk, vals))
        if wb:
            L.append('        r[%d] = a' % base_reg)
        L.append('    else:')
        f = decode16(self.cpu, pc, hw1) if size == 2 else decode32(self.cpu, pc, hw1, hw2)
        name = 'f%d' % len(self.fb)
        self.fb.append(f)
        L.append('        r[15] = %d' % nxt)
        L.append('        %s(c)' % name)
        L.append('        if c.irq_dirty or c.stop:')
        L += self.early('            ')

    def pop(self, regs, nxt, pc, size, hw1, hw2):
        """LDMIA sp!, {regs} (sp not in regs); with pc: ends the block"""
        n = len(regs)
        cnt = 4 * n
        up = 'up%d' % n
        self.env[up] = _packer(n).unpack_from
        haspc = regs[-1] == 15
        if haspc and self.in_it:
            raise _NoIT()
        tg = ', '.join(('t' if i == 15 else 'r[%d]' % i) for i in regs) + (',' if n == 1 else '')
        L = self.L
        f = decode16(self.cpu, pc, hw1) if size == 2 else decode32(self.cpu, pc, hw1, hw2)
        name = 'f%d' % len(self.fb)
        self.fb.append(f)
        if haspc:
            self.flush()
        L.append('a = r[13]')
        L.append('o = a - %d' % RAM1_BASE)
        L.append('if 0 <= o <= %d: %s = %s(ram1, o)' % (RAM1_SIZE - cnt, tg, up))
        L.append('else:')
        L.append('    o = a - %d' % RAM2_BASE)
        L.append('    if 0 <= o <= %d: %s = %s(ram2, o)' % (RAM2_SIZE - cnt, tg, up))
        L.append('    else:')
        L.append('        r[15] = %d' % nxt)
        L.append('        %s(c)' % name)
        if haspc:
            L.append('        if c.irq_dirty or c.stop: return %d' % ~(self.k + 1))
            L.append('        return %d' % (self.k + 1))
            L.append('r[13] = (a + %d) & 4294967295' % cnt)
            L.append('if t >= 4026531840 and c.ipsr:')
            L.append('    r[15] = %d' % nxt)
            L.append('    c.exception_return(t)')
            L.append('    return %d' % ~(self.k + 1))
            L.append('r[15] = t & -2')
            L.append('return %d' % (self.k + 1))
            self.done = True
        else:
            L.append('        if c.irq_dirty or c.stop:')
            L += self.early('            ')
            L.append('        a = None')
            L.append('if a is not None: r[13] = (a + %d) & 4294967295' % cnt)

    # ---- flag arithmetic
    def addflags(self, a, b, carry, dst):
        """res = a + b + carry with NZCV; dst: register number or None. The flags are only worked
        out where somebody needs them (a later instruction, or a way out of the block)."""
        L = self.L
        i = self.uniq()
        L.append('a%d = %s' % (i, a))
        if isinstance(b, int):
            bs = str(b)
        else:
            L.append('b%d = %s' % (i, b))
            bs = 'b%d' % i
        L.append('x%d = a%d + %s%s' % (i, i, bs, (' + %s' % carry) if carry not in (0, '0') else ''))
        L.append('v%d = x%d & 4294967295' % (i, i))
        if dst is not None:
            L.append('r[%d] = v%d' % (dst, i))
        self.setflag('N', 'v%d >> 31' % i)
        self.setflag('Z', 'v%d == 0' % i)
        self.setflag('C', 'x%d >> 32' % i)
        self.setflag('V', '((a%d ^ v%d) & (%s ^ v%d)) >> 31' % (i, i, bs, i))

    def nz(self, expr, dst=None):
        """v = expr, optionally to a register, N and Z from it"""
        i = self.uniq()
        self.L.append('v%d = %s' % (i, expr))
        if dst is not None:
            self.L.append('%s = v%d' % (dst, i))
        self.setflag('N', 'v%d >> 31' % i)
        self.setflag('Z', 'v%d == 0' % i)

    # ---- one instruction; returns its size
    def ins(self, pc):
        mem = self.mem
        hw = mem.read16(pc)
        if (hw >> 11) >= 0x1D:
            self.ins32(pc, hw, mem.read16(pc + 2))
            return 4
        self.ins16(pc, hw)
        return 2

    def ins16(self, pc, hw):
        L = self.L
        op = hw >> 11
        pc4 = (pc + 4) & M32
        nxt = pc + 2
        fb = lambda ends=None: self.fallback(pc, 2, hw, 0, ends)
        it = self.in_it
        if op <= 2:
            d = hw & 7
            m = (hw >> 3) & 7
            typ, amt = decode_imm_shift(op, (hw >> 6) & 31)
            if it:
                if typ == 0:
                    L.append('r[%d] = (r[%d] << %d) & 4294967295' % (d, m, amt) if amt else 'r[%d] = r[%d]' % (d, m))
                elif typ == 1:
                    L.append('r[%d] = r[%d] >> %d' % (d, m, amt))
                else:
                    L.append('r[%d] = shift_c(r[%d], %d, %d, 0)[0]' % (d, m, typ, amt))
                return
            if typ == 0 and amt == 0:
                self.nz('r[%d]' % m, 'r[%d]' % d)
            elif typ == 0:
                i = self.uniq()
                L.append('x%d = r[%d] << %d' % (i, m, amt))
                self.setflag('C', '(x%d >> 32) & 1' % i)
                self.nz('x%d & 4294967295' % i, 'r[%d]' % d)
            elif typ == 1:
                i = self.uniq()
                L.append('x%d = r[%d]' % (i, m))
                self.setflag('C', '(x%d >> %d) & 1' % (i, amt - 1))
                self.nz('x%d >> %d' % (i, amt), 'r[%d]' % d)
            else:
                i = self.uniq()
                L.append('x%d = r[%d]' % (i, m))
                L.append('t, C = shift_c(x%d, %d, %d, 0)' % (i, typ, amt))
                self.local('C')
                self.nz('t', 'r[%d]' % d)
            return
        if op == 3:
            d = hw & 7
            n = (hw >> 3) & 7
            x = (hw >> 6) & 7
            sub = (hw >> 9) & 1
            imm = (hw >> 10) & 1
            if it:
                L.append('r[%d] = (r[%d] %s %s) & 4294967295' % (d, n, '-' if sub else '+', x if imm else 'r[%d]' % x))
            elif not imm and not sub:
                self.addflags('r[%d]' % n, 'r[%d]' % x, 0, d)
            elif not imm:
                self.addflags('r[%d]' % n, 'r[%d] ^ 4294967295' % x, 1, d)
            elif not sub:
                self.addflags('r[%d]' % n, x, 0, d)
            else:
                self.addflags('r[%d]' % n, x ^ M32, 1, d)
            return
        if op <= 7:
            d = (hw >> 8) & 7
            imm = hw & 0xFF
            if op == 4:
                L.append('r[%d] = %d' % (d, imm))
                if not it:
                    self.setflag('N', '0')
                    self.setflag('Z', '1' if imm == 0 else '0')
            elif op == 5:
                self.addflags('r[%d]' % d, imm ^ M32, 1, None)
            elif it:
                L.append('r[%d] = (r[%d] %s %d) & 4294967295' % (d, d, '+' if op == 6 else '-', imm))
            elif op == 6:
                self.addflags('r[%d]' % d, imm, 0, d)
            else:
                self.addflags('r[%d]' % d, imm ^ M32, 1, d)
            return
        if op == 8:
            if not (hw & 0x400):
                o = (hw >> 6) & 0xF
                d = hw & 7
                m = (hw >> 3) & 7
                rd, rm = 'r[%d]' % d, 'r[%d]' % m
                if o in (0, 1, 12, 14, 15, 13):
                    e = {0: '%s & %s', 1: '%s ^ %s', 12: '%s | %s', 14: '%s & ~%s & 4294967295',
                         13: '(%s * %s) & 4294967295'}.get(o)
                    e = e % (rd, rm) if e else '%s ^ 4294967295' % rm
                    if it:
                        L.append('%s = %s' % (rd, e))
                    else:
                        self.nz(e, rd)
                elif o in (2, 3, 4, 7):
                    typ = {2: 0, 3: 1, 4: 2, 7: 3}[o]
                    if it:
                        L.append('%s = shift_c(%s, %d, %s & 255, 0)[0]' % (rd, rd, typ, rm))
                    else:
                        self.need('C')
                        L.append('t, C = shift_c(%s, %d, %s & 255, C)' % (rd, typ, rm))
                        self.local('C')
                        self.nz('t', rd)
                elif o == 5:
                    self.need('C')
                    if it:
                        L.append('%s = (%s + %s + C) & 4294967295' % (rd, rd, rm))
                    else:
                        self.addflags(rd, rm, 'C', d)
                elif o == 6:
                    self.need('C')
                    if it:
                        L.append('%s = (%s + (%s ^ 4294967295) + C) & 4294967295' % (rd, rd, rm))
                    else:
                        self.addflags(rd, rm + ' ^ 4294967295', 'C', d)
                elif o == 8:
                    self.nz('%s & %s' % (rd, rm))
                elif o == 9:
                    if it:
                        L.append('%s = (-%s) & 4294967295' % (rd, rm))
                    else:
                        self.addflags(rm + ' ^ 4294967295', 0, 1, d)
                elif o == 10:
                    self.addflags(rd, rm + ' ^ 4294967295', 1, None)
                else:
                    self.addflags(rd, rm, 0, None)
                return
            sub = (hw >> 8) & 3
            m = (hw >> 3) & 0xF
            rm = str(pc4) if m == 15 else 'r[%d]' % m
            if it and (sub == 3 or d_is_pc(hw)):
                raise _NoIT()
            if sub == 3:
                self.flush()
                L.append('t = %s' % rm)
                if (hw >> 7) & 1:
                    L.append('r[14] = %d' % ((pc + 2) | 1))
                L.append('if t >= 4026531840 and c.ipsr:')
                L.append('    r[15] = %d' % nxt)
                L.append('    c.exception_return(t)')
                L.append('    return %d' % ~(self.k + 1))
                L.append('r[15] = t & -2')
                L.append('return %d' % (self.k + 1))
                self.done = True
                return
            d = (hw & 7) | ((hw >> 4) & 8)
            rd = str(pc4) if d == 15 else 'r[%d]' % d
            if sub == 0:
                if d == 15:
                    L.append('r[15] = (%s + %s) & 4294967294' % (rd, rm))
                    self.ret()
                else:
                    L.append('r[%d] = (%s + %s) & 4294967295' % (d, rd, rm))
            elif sub == 1:
                self.addflags(rd, rm + ' ^ 4294967295', 1, None)
            else:
                if d == 15:
                    L.append('r[15] = %s & -2' % rm)
                    self.ret()
                else:
                    L.append('r[%d] = %s' % (d, rm))
            return
        if op == 9:
            t = (hw >> 8) & 7
            addr = (pc4 & ~3) + (hw & 0xFF) * 4
            L.append('r[%d] = %d' % (t, self.mem.read32(addr)))
            return
        if op in (10, 11):
            t = hw & 7
            n = (hw >> 3) & 7
            m = (hw >> 6) & 7
            o = (hw >> 9) & 7
            addr = '(r[%d] + r[%d]) & 4294967295' % (n, m)
            dst = 'r[%d] = %%s' % t
            if o == 0:
                self.store(addr, 4, nxt, 'r[%d]' % t)
            elif o == 1:
                self.store(addr, 2, nxt, 'r[%d] & 65535' % t)
            elif o == 2:
                self.store(addr, 1, nxt, 'r[%d] & 255' % t)
            elif o == 3:
                self.load(addr, 1, nxt, dst, sign=True)
            elif o == 4:
                self.load(addr, 4, nxt, dst)
            elif o == 5:
                self.load(addr, 2, nxt, dst)
            elif o == 6:
                self.load(addr, 1, nxt, dst)
            else:
                self.load(addr, 2, nxt, dst, sign=True)
            return
        if 12 <= op <= 17:
            t = hw & 7
            n = (hw >> 3) & 7
            imm5 = (hw >> 6) & 31
            size = {12: 4, 13: 4, 14: 1, 15: 1, 16: 2, 17: 2}[op]
            k = imm5 * size
            addr = '(r[%d] + %d) & 4294967295' % (n, k) if k else 'r[%d]' % n
            if op in (12, 14, 16):
                self.store(addr, size, nxt, 'r[%d]%s' % (t, {4: '', 1: ' & 255', 2: ' & 65535'}[size]))
            else:
                self.load(addr, size, nxt, 'r[%d] = %%s' % t)
            return
        if op in (18, 19):
            t = (hw >> 8) & 7
            k = (hw & 0xFF) * 4
            addr = '(r[13] + %d) & 4294967295' % k if k else 'r[13]'
            if op == 18:
                self.store(addr, 4, nxt, 'r[%d]' % t)
            else:
                self.load(addr, 4, nxt, 'r[%d] = %%s' % t)
            return
        if op == 20:
            L.append('r[%d] = %d' % ((hw >> 8) & 7, ((pc4 & ~3) + (hw & 0xFF) * 4) & M32))
            return
        if op == 21:
            L.append('r[%d] = (r[13] + %d) & 4294967295' % ((hw >> 8) & 7, (hw & 0xFF) * 4))
            return
        if op in (22, 23):
            sub = (hw >> 8) & 0xF
            if sub == 0:
                k = (hw & 0x7F) * 4
                L.append('r[13] = (r[13] %s %d) & 4294967295' % ('-' if hw & 0x80 else '+', k))
                return
            if sub in (1, 3, 9, 11):
                n = hw & 7
                tgt = pc4 + ((((hw >> 9) & 1) << 6) | (((hw >> 3) & 31) << 1))
                if it:
                    raise _NoIT()
                self.side('%sr[%d]' % ('' if hw & 0x800 else 'not ', n), tgt)
                return
            if sub == 2:
                o = (hw >> 6) & 3
                d = hw & 7
                m = (hw >> 3) & 7
                if o == 0:
                    L.append('v = r[%d] & 65535' % m)
                    L.append('r[%d] = (v - ((v & 32768) << 1)) & 4294967295' % d)
                elif o == 1:
                    L.append('v = r[%d] & 255' % m)
                    L.append('r[%d] = (v - ((v & 128) << 1)) & 4294967295' % d)
                elif o == 2:
                    L.append('r[%d] = r[%d] & 65535' % (d, m))
                else:
                    L.append('r[%d] = r[%d] & 255' % (d, m))
                return
            if sub in (4, 5):
                regs = [i for i in range(8) if hw & (1 << i)]
                if hw & 0x100:
                    regs.append(14)
                if not regs:
                    return fb()
                self.push(regs, 13, nxt, pc, 2, hw, 0)
                return
            if sub in (12, 13):
                regs = [i for i in range(8) if hw & (1 << i)]
                if hw & 0x100:
                    regs.append(15)
                if not regs:
                    return fb()
                self.pop(regs, nxt, pc, 2, hw, 0)
                return
            if sub == 6:
                return fb('exit' if (hw & 0xFFE8) == 0xB660 else 'pc')
            if sub == 10:
                return fb()
            if sub == 15:
                if hw & 0xF:
                    raise _Stop()               # IT: the single-step loop handles the IT block
                if (hw >> 4) & 0xF == 3:
                    return fb('pc')             # WFI
                return                          # NOP and other hints
            return fb('pc')
        if op in (24, 25):
            return fb()
        if op in (26, 27):
            cc = (hw >> 8) & 0xF
            if cc == 0xF:
                return fb('exit')               # SVC
            if cc == 0xE:
                return fb('pc')
            tgt = (pc4 + sx(hw & 0xFF, 8) * 2) & M32
            if it:
                raise _NoIT()
            self.need(COND[cc][0])
            if tgt <= pc:                       # a loop: the branch back ends the block
                self.flush()
                L.append('r[15] = %d if %s else %d' % (tgt, COND[cc][1], nxt))
                L.append('return %d' % (self.k + 1))
                self.done = True
            else:
                self.side(COND[cc][1], tgt)
            return
        if op == 28:
            if it:
                raise _NoIT()
            self.goto = (pc4 + sx(hw & 0x7FF, 11) * 2) & M32
            return
        return fb('pc')

    # ---- 32-bit instructions
    def operand2(self, hw1, hw2, imm, need_carry):
        """(source of the value | int, source lines before it, carry: None unchanged | int | 'C' set by the lines)"""
        if imm:
            imm12 = (((hw1 >> 10) & 1) << 11) | (((hw2 >> 12) & 7) << 8) | (hw2 & 0xFF)
            val, cy = expand_imm_c(imm12, 0)
            return val, [], (None if imm12 >> 10 == 0 else cy)
        imm5 = (((hw2 >> 12) & 7) << 2) | ((hw2 >> 6) & 3)
        typ, amt = decode_imm_shift((hw2 >> 4) & 3, imm5)
        m = hw2 & 0xF
        if m == 15:
            return None, None, None
        rm = 'r[%d]' % m
        if typ == 0 and amt == 0:
            return rm, [], None
        if need_carry or typ == 4:
            return 'b', ['b, C = shift_c(%s, %d, %d, C)' % (rm, typ, amt)], 'C'
        if typ == 0:
            return '((%s << %d) & 4294967295)' % (rm, amt), [], None
        if typ == 1 and amt < 32:
            return '(%s >> %d)' % (rm, amt), [], None
        return 'shift_c(%s, %d, %d, 0)[0]' % (rm, typ, amt), [], None

    def dp(self, pc, hw1, hw2, imm):
        L = self.L
        op = (hw1 >> 5) & 0xF
        s = (hw1 >> 4) & 1
        n = hw1 & 0xF
        d = (hw2 >> 8) & 0xF
        logical = op in (0, 1, 2, 3, 4)
        test = d == 15 and s and op in (0, 4, 8, 13)
        if (d == 15 and not test) or (n == 15 and op not in (2, 3)) or op not in (0, 1, 2, 3, 4, 8, 10, 11, 13, 14):
            return False
        need_c = bool(s and logical)
        if not imm and need_c:
            imm5 = (((hw2 >> 12) & 7) << 2) | ((hw2 >> 6) & 3)
            if decode_imm_shift((hw2 >> 4) & 3, imm5) != (0, 0):
                self.need('C')
        b, pre, cy = self.operand2(hw1, hw2, imm, need_c)
        if b is None:
            return False
        if cy == 'C' and not need_c:
            self.need('C')                       # RRX reads the carry
            L.append('C0 = C')
            L += pre
            L.append('C = C0')
        else:
            L += pre
        rn = 'r[%d]' % n
        bs = str(b)
        if logical:
            if op == 0:
                e = '%s & %s' % (rn, bs)
            elif op == 1:
                e = '%s & ~%s & 4294967295' % (rn, bs)
            elif op == 2:
                e = bs if n == 15 else '%s | %s' % (rn, bs)
            elif op == 3:
                e = ('%s ^ 4294967295' % bs) if n == 15 else '%s | (%s ^ 4294967295)' % (rn, bs)
            else:
                e = '%s ^ %s' % (rn, bs)
            if not s:
                L.append('r[%d] = %s' % (d, e))
                return True
            self.nz(e, None if test else 'r[%d]' % d)
            if cy == 'C':
                self.local('C')
            elif cy is not None:
                self.setflag('C', str(cy))
            return True
        dst = None if test else d
        if op == 8:
            if s:
                self.addflags(rn, b, 0, dst)
            else:
                L.append('r[%d] = (%s + %s) & 4294967295' % (d, rn, bs))
        elif op == 13:
            if s:
                self.addflags(rn, (b ^ M32) if isinstance(b, int) else bs + ' ^ 4294967295', 1, dst)
            else:
                L.append('r[%d] = (%s - %s) & 4294967295' % (d, rn, bs))
        elif op == 10:
            self.need('C')
            if s:
                self.addflags(rn, b, 'C', dst)
            else:
                L.append('r[%d] = (%s + %s + C) & 4294967295' % (d, rn, bs))
        elif op == 11:
            self.need('C')
            nb = (b ^ M32) if isinstance(b, int) else '(%s ^ 4294967295)' % bs
            if s:
                self.addflags(rn, nb, 'C', dst)
            else:
                L.append('r[%d] = (%s + %s + C) & 4294967295' % (d, rn, nb))
        else:
            if s:
                self.addflags(rn + ' ^ 4294967295', b, 1, dst)
            else:
                L.append('r[%d] = (%s - %s) & 4294967295' % (d, bs, rn))
        return True

    def ins32(self, pc, hw1, hw2):
        L = self.L
        nxt = pc + 4
        pc4 = pc + 4
        rd_f = (hw2 >> 8) & 0xF
        rt_f = (hw2 >> 12) & 0xF

        def fb(ends=None):
            self.fallback(pc, 4, hw1, hw2, ends)

        def fb_auto():
            fb('pc' if rd_f == 15 or rt_f == 15 else None)
        op1 = (hw1 >> 11) & 3
        if op1 == 1:
            if (hw1 & 0x0600) == 0x0000:
                if hw1 & 0x40:                              # dual, exclusive, table branch
                    o1 = (hw1 >> 7) & 3
                    o2 = (hw1 >> 4) & 3
                    if o1 == 1 and o2 == 1:
                        return fb('pc')
                    return fb_auto()
                o = (hw1 >> 7) & 3
                w = (hw1 >> 5) & 1
                load = (hw1 >> 4) & 1
                n = hw1 & 0xF
                regs = [i for i in range(16) if hw2 & (1 << i)]
                if n == 13 and w and regs and 13 not in regs:
                    if o == 2 and not load and 15 not in regs:
                        return self.push(regs, 13, nxt, pc, 4, hw1, hw2)
                    if o == 1 and load:
                        return self.pop(regs, nxt, pc, 4, hw1, hw2)
                return fb('pc' if (load and 15 in regs) else None)
            if (hw1 & 0x0600) == 0x0200:
                if self.dp(pc, hw1, hw2, False):
                    return
                return fb_auto()
            return fb('pc')
        if op1 == 2:
            if hw2 & 0x8000:
                k = hw2 & 0x5000
                s = (hw1 >> 10) & 1
                j1 = (hw2 >> 13) & 1
                j2 = (hw2 >> 11) & 1
                if k == 0:
                    if (hw1 >> 7) & 7 != 7:
                        cc = (hw1 >> 6) & 0xF
                        if cc >= 14:
                            return fb('pc')
                        imm = (s << 20) | (j2 << 19) | (j1 << 18) | ((hw1 & 0x3F) << 12) | ((hw2 & 0x7FF) << 1)
                        tgt = (pc4 + sx(imm, 21)) & M32
                        if self.in_it:
                            raise _NoIT()
                        self.need(COND[cc][0])
                        if tgt <= pc:
                            self.flush()
                            L.append('r[15] = %d if %s else %d' % (tgt, COND[cc][1], nxt))
                            L.append('return %d' % (self.k + 1))
                            self.done = True
                        else:
                            self.side(COND[cc][1], tgt)
                        return
                    op = (hw1 >> 4) & 0x7F
                    if op in (0x38, 0x39):
                        return fb('exit')                   # MSR
                    if op in (0x3E, 0x3F):
                        return fb()                         # MRS
                    return fb('pc')
                i1 = 1 - (j1 ^ s)
                i2 = 1 - (j2 ^ s)
                imm = (s << 24) | (i1 << 23) | (i2 << 22) | ((hw1 & 0x3FF) << 12) | ((hw2 & 0x7FF) << 1)
                tgt = (pc4 + sx(imm, 25)) & M32
                if self.in_it:
                    raise _NoIT()
                if k == 0x1000:
                    self.goto = tgt
                    return
                if k == 0x5000:
                    L.append('r[14] = %d' % ((pc + 4) | 1))
                    self.goto = tgt
                    self.bl_ret = pc + 4
                    return
                return fb('pc')
            if hw1 & 0x0200:                                # plain immediate
                op = (hw1 >> 4) & 0x1F
                n = hw1 & 0xF
                d = rd_f
                imm12 = (((hw1 >> 10) & 1) << 11) | (((hw2 >> 12) & 7) << 8) | (hw2 & 0xFF)
                if d == 15:
                    return fb_auto()
                if op in (0, 0xA):
                    k = imm12 if op == 0 else -imm12
                    if n == 15:
                        L.append('r[%d] = %d' % (d, (((pc + 4) & ~3) + k) & M32))
                    else:
                        L.append('r[%d] = (r[%d] + %d) & 4294967295' % (d, n, k))
                    return
                if op == 4:
                    L.append('r[%d] = %d' % (d, (n << 12) | imm12))
                    return
                if op == 0xC:
                    L.append('r[%d] = (r[%d] & 65535) | %d' % (d, d, ((n << 12) | imm12) << 16))
                    return
                lsb = (((hw2 >> 12) & 7) << 2) | ((hw2 >> 6) & 3)
                w5 = hw2 & 0x1F
                if op == 0x1C and n != 15:
                    L.append('r[%d] = (r[%d] >> %d) & %d' % (d, n, lsb, (1 << (w5 + 1)) - 1))
                    return
                return fb_auto()
            if self.dp(pc, hw1, hw2, True):
                return
            return fb_auto()
        # op1 == 3
        if (hw1 & 0xFE00) == 0xF800:
            sign = (hw1 >> 8) & 1
            big = (hw1 >> 7) & 1
            size = (hw1 >> 5) & 3
            load = (hw1 >> 4) & 1
            n = hw1 & 0xF
            t = rt_f
            if size == 3 or t == 15 or t == 13 or (n == 15 and not load):
                return fb('pc')
            nb = 1 << size
            if not load and sign:
                return fb('pc')
            val = 'r[%d]%s' % (t, ('', ' & 255', ' & 65535')[0 if size == 2 else size + 1])
            dst = 'r[%d] = %%s' % t
            if n == 15:
                k = hw2 & 0xFFF
                addr = (((pc + 4) & ~3) + (k if big else -k)) & M32
                v = (self.mem.read8, self.mem.read16, self.mem.read32)[size](addr)
                if sign:
                    sb = 0x80 if size == 0 else 0x8000
                    v = (v - ((v & sb) << 1)) & M32
                L.append('r[%d] = %d' % (t, v))
                return
            if big:
                k = hw2 & 0xFFF
                addr = '(r[%d] + %d) & 4294967295' % (n, k) if k else 'r[%d]' % n
                if load:
                    self.load(addr, nb, nxt, dst, sign=bool(sign))
                else:
                    self.store(addr, nb, nxt, val)
                return
            if hw2 & 0x800:
                p = (hw2 >> 10) & 1
                u = (hw2 >> 9) & 1
                w = (hw2 >> 8) & 1
                k = hw2 & 0xFF
                if not u:
                    k = -k
                if n == t and w:
                    return fb()
                L.append('base = r[%d]' % n)
                L.append('off = (base + %d) & 4294967295' % k)
                after = ['r[%d] = off' % n] if w else []
                if load:
                    # the closure writes the base back before the register: the same when n != t
                    self.load('off' if p else 'base', nb, nxt, dst, sign=bool(sign), after=after)
                else:
                    self.store('off' if p else 'base', nb, nxt, val, after=after)
                return
            if (hw2 >> 6) & 0x3F == 0:
                m = hw2 & 0xF
                sh = (hw2 >> 4) & 3
                if m in (13, 15):
                    return fb()
                addr = '(r[%d] + %s) & 4294967295' % (n, ('(r[%d] << %d)' % (m, sh)) if sh else 'r[%d]' % m)
                if load:
                    self.load(addr, nb, nxt, dst, sign=bool(sign))
                else:
                    self.store(addr, nb, nxt, val)
                return
            return fb('pc')
        if (hw1 & 0xFF00) == 0xFA00:
            o1 = (hw1 >> 4) & 0xF
            o2 = (hw2 >> 4) & 0xF
            n = hw1 & 0xF
            d = rd_f
            m = hw2 & 0xF
            if d in (13, 15) or m in (13, 15):
                return fb_auto()
            if o2 & 8 and o1 in (0, 1, 4, 5) and ((hw2 >> 4) & 3) == 0 and n == 15:
                bits = 16 if o1 < 4 else 8
                mask = (1 << bits) - 1
                if (o1 & 1) == 0:
                    L.append('v = r[%d] & %d' % (m, mask))
                    L.append('r[%d] = (v - ((v & %d) << 1)) & 4294967295' % (d, 1 << (bits - 1)))
                else:
                    L.append('r[%d] = r[%d] & %d' % (d, m, mask))
                return
            return fb_auto()
        if (hw1 & 0xFF80) == 0xFB00:
            o1 = (hw1 >> 4) & 7
            o2 = (hw2 >> 4) & 3
            n = hw1 & 0xF
            a = rt_f
            d = rd_f
            m = hw2 & 0xF
            if d in (13, 15) or n in (13, 15) or m in (13, 15) or a == 13:
                return fb('pc')
            if o1 == 0 and o2 == 0:
                if a == 15:
                    L.append('r[%d] = (r[%d] * r[%d]) & 4294967295' % (d, n, m))
                else:
                    L.append('r[%d] = (r[%d] * r[%d] + r[%d]) & 4294967295' % (d, n, m, a))
                return
            if o1 == 0 and o2 == 1 and a != 15:
                L.append('r[%d] = (r[%d] - r[%d] * r[%d]) & 4294967295' % (d, a, n, m))
                return
            return fb('pc')
        if (hw1 & 0xFF80) == 0xFB80:
            o1 = (hw1 >> 4) & 7
            o2 = (hw2 >> 4) & 0xF
            n = hw1 & 0xF
            m = hw2 & 0xF
            if 15 in (n, m, rd_f) or 13 in (n, m, rd_f, rt_f):
                return fb('pc')
            if o1 == 3 and o2 == 0xF:
                L.append('b = r[%d]' % m)
                L.append('r[%d] = (r[%d] // b) if b else 0' % (rd_f, n))
                return
            if o1 == 2 and o2 == 0 and rt_f != 15:
                L.append('v = r[%d] * r[%d]' % (n, m))
                L.append('r[%d] = v & 4294967295' % rt_f)
                L.append('r[%d] = v >> 32' % rd_f)
                return
            return fb_auto()
        return fb('pc')


def d_is_pc(hw):
    return ((hw & 7) | ((hw >> 4) & 8)) == 15


def _it_block(g, a, hw, hooks, seen):
    """the IT instruction at a and the instructions it governs, as conditional source; returns the
    address after them, or None when one of them is not for a block (then nothing was added)"""
    save = (len(g.L), dict(g.fl), len(g.fb), g.k, g.u, set(g.env))
    states = []
    s = hw & 0xFF
    while s:
        states.append(s)
        s = 0 if s & 7 == 0 else (s & 0xE0) | ((s << 1) & 0x1F)
    g.need('NZCV')
    g.eager = g.in_it = True
    g.k += 1
    b = a + 2
    done = [a]
    try:
        for j, s in enumerate(states):
            if b in hooks or b in seen or b >= FLASH_SIZE - 4 or (g.mem.read16(b) & 0xFF00) == 0xBF00:
                raise _NoIT()
            g.it_after = states[j + 1] if j + 1 < len(states) else 0
            at = len(g.L)
            g.goto = None
            size = g.ins(b)
            if g.done or g.goto is not None:
                raise _NoIT()
            cc = s >> 4
            if cc < 14 and len(g.L) > at:
                g.L[at:] = ['if %s:' % COND[cc][1]] + ['    ' + x for x in g.L[at:]]
            done.append(b)
            b += size
            g.k += 1
    except (_NoIT, _Stop):
        del g.L[save[0]:]
        g.fl = save[1]
        del g.fb[save[2]:]
        g.k, g.u = save[3], save[4]
        for n in set(g.env) - save[5]:
            del g.env[n]
        g.done = False
        g.goto = None
        b = None
    else:
        g.local('NZCV')
        seen.update(done)
    g.eager = g.in_it = False
    g.it_after = 0
    return b


def translate(cpu, pc):
    """-> (function, number of instructions, addresses it was made from)"""
    hooks = cpu.hooks
    if pc in hooks or pc >= FLASH_SIZE - 4 or pc & 1:
        return (None, 0, {pc})
    g = Gen(cpu, pc)
    mem = cpu.mem
    a = pc
    seen = set()
    while True:
        ret, g.bl_ret = g.bl_ret, None
        if a in hooks and ret is not None and a not in seen and g.k < MAXLEN:
            # BL to a hooked function: its first instruction (the hook) by the closure the single-step
            # loop would call; when the hook returned to the caller, the block goes on there
            e = cpu.cache.get(a) or cpu.decode_at(a)
            g.flush()
            g.L.append('r[15] = %d' % (a + e[1]))
            g.L.append('f%d(c)' % len(g.fb))
            g.fb.append(e[0])
            g.forget()
            g.k += 1
            g.L.append('if c.irq_dirty or c.stop: return %d' % ~g.k)
            g.L.append('if r[15] != %d: return %d' % (ret, g.k))
            seen.add(a)
            a = ret
            continue
        if a in seen or a in hooks or a >= FLASH_SIZE - 4 or g.k >= MAXLEN:
            break
        hw = mem.read16(a)
        if (hw & 0xFF00) == 0xBF00 and hw & 0xF:
            b = _it_block(g, a, hw, hooks, seen)
            if b is None:
                break
            a = b
            continue
        seen.add(a)
        g.goto = None
        b = a + g.ins(a)
        g.k += 1
        if g.done:
            break
        if g.goto is not None:
            a = g.goto
        else:
            a = b
    seen.add(a)                                  # a hook set or removed there changes the block
    if g.k == 0:
        return (None, 0, seen)
    if not g.done:
        g.flush()
        g.L.append('r[15] = %d' % a)
        g.L.append('return %d' % g.k)
    names = sorted(g.env)
    nf = len(g.fb)
    src = ('def make(c, r, ram1, ram2, flash, rd8, rd16, rd32, wr8, wr16, wr32, u32, u16, p32, p16, shift_c, F, E):\n'
           + ''.join('    f%d = F[%d]\n' % (i, i) for i in range(nf))
           + ''.join('    %s = E[%r]\n' % (n, n) for n in names)
           + '    def blk():\n        ' + '\n        '.join(g.L) + '\n    return blk\n')
    make = _CODE.get(src)
    if make is None:
        ns = {}
        exec(compile(src, '<block %08x>' % pc, 'exec'), ns)
        make = _CODE[src] = ns['make']
    mem = cpu.mem
    fn = make(cpu, cpu.r, mem.ram1, mem.ram2, mem.flash, mem.read8, mem.read16, mem.read32,
              mem.write8, mem.write16, mem.write32, u32_from, u16_from, u32_into, u16_into, shift_c, g.fb, g.env)
    return (fn, g.k, seen)


class _Cache(dict):
    """the closure cache of Cpu: taking an entry out (a hook was set or removed there) also drops
    the blocks that cover the address"""
    cpu = None

    def pop(self, pc, *d):
        self.cpu.drop_blocks(pc)
        return dict.pop(self, pc, *d)

    def __delitem__(self, pc):
        self.cpu.drop_blocks(pc)
        dict.__delitem__(self, pc)

    def clear(self):
        self.cpu.blocks.clear()
        dict.clear(self)


class _Hooks(dict):
    """cpu.hooks: a hook set or removed takes effect at once. A block can hold an address that was
    never executed, so it is not enough that the caller takes the address out of cpu.cache."""
    cpu = None

    def __setitem__(self, pc, fn):
        dict.__setitem__(self, pc, fn)
        self.cpu.cache.pop(pc, None)

    def __delitem__(self, pc):
        dict.__delitem__(self, pc)
        self.cpu.cache.pop(pc, None)

    def _no(self, *a, **k):
        raise TypeError('cpu.hooks: use hooks[address] = function and del hooks[address]')
    pop = popitem = update = setdefault = clear = _no


_P8 = struct.Struct('<8I')


_COLD = (None, 0, ())       # code not translated yet: one instruction at a time


class BlockCpu(Cpu):
    # Code is translated when it has started this many times (one instruction at a time until then, as
    # the interpreter does): most code runs a few times only, at start-up, and its translation would
    # cost more than it saves. 0 = at once (lockstep.py, so that it compares translated code).
    hot = 16

    # exception entry and return with the frame in RAM: one pack / unpack for the 8 words
    def exception_entry(self, num, ret_addr=None):
        r = self.r
        sp = r[13]
        mem = self.mem
        o = ((sp & ~4) - 32) - RAM1_BASE
        ram = mem.ram1
        if not 0 <= o <= RAM1_SIZE - 32:
            o = ((sp & ~4) - 32) - RAM2_BASE
            ram = mem.ram2
            if not 0 <= o <= RAM2_SIZE - 32:
                return Cpu.exception_entry(self, num, ret_addr)
        if ret_addr is None:
            ret_addr = r[15]
        it = self.itstate
        xpsr = ((self.n << 31) | (self.z << 30) | (self.c << 29) | (self.v << 28) | (self.q << 27)
                | ((it & 3) << 25) | 16777216 | ((it >> 2) << 10) | self.ipsr)
        if sp & 4:
            sp -= 4
            xpsr |= 512
        sp -= 32
        _P8.pack_into(ram, o, r[0], r[1], r[2], r[3], r[12], r[14], ret_addr & ~1, xpsr)
        if self.ipsr:
            r[14] = 0xFFFFFFF1
            r[13] = sp
        elif (self.control >> 1) & 1:
            r[14] = 0xFFFFFFFD
            self.psp = sp
            r[13] = self.msp
        else:
            r[14] = 0xFFFFFFF9
            r[13] = sp
        self.ipsr = num
        self.active.append(num)
        self.itstate = 0
        r[15] = mem.read32(self.vtor + 4 * num) & ~1
        self.irq_dirty = MASK_ONLY

    def exception_return(self, exc):
        r = self.r
        mode = exc & 0xF
        sp = self.psp if mode == 0xD else r[13]
        mem = self.mem
        o = sp - RAM1_BASE
        ram = mem.ram1
        if not 0 <= o <= RAM1_SIZE - 32:
            o = sp - RAM2_BASE
            ram = mem.ram2
            if not 0 <= o <= RAM2_SIZE - 32:
                return Cpu.exception_return(self, exc)
        if mode != 1 and mode != 9 and mode != 0xD:
            return Cpu.exception_return(self, exc)
        num = self.active.pop() if self.active else 0
        if mode == 0xD:
            self.msp = r[13]
        r[0], r[1], r[2], r[3], r[12], r[14], pc, xpsr = _P8.unpack_from(ram, o)
        sp += 32
        if xpsr & 512:
            sp += 4
        sp &= M32
        r[13] = sp
        if mode == 0xD:
            self.psp = sp
            self.control |= 2
        elif mode == 9:
            self.control &= ~2
        r[15] = pc & ~1
        self.n = (xpsr >> 31) & 1
        self.z = (xpsr >> 30) & 1
        self.c = (xpsr >> 29) & 1
        self.v = (xpsr >> 28) & 1
        self.q = (xpsr >> 27) & 1
        self.itstate = ((xpsr >> 25) & 3) | (((xpsr >> 10) & 0x3F) << 2)
        self.ipsr = xpsr & 0x1FF if mode == 1 else 0
        self.irq_dirty = True if num >= 16 else MASK_ONLY

    def __init__(self, mem, nvic=None):
        Cpu.__init__(self, mem, nvic)
        self.cache = _Cache()
        self.cache.cpu = self
        self.blocks = {}          # pc -> (function, instructions, addresses it was made from)
        self.cold = {}            # pc -> starts to go before it is translated (hot)
        self.hooks = _Hooks()
        self.hooks.cpu = self
        load = mem.load

        def load_and_drop(data, base):          # flash changed: code and literals may be other ones
            if mem.flash[base:base + len(data)] == data:
                return                          # the same bytes again (the boot loader's CRC bytes): nothing changed
            load(data, base)
            self.blocks.clear()
            self.cold.clear()
            dict.clear(self.cache)
        mem.load = load_and_drop

    def drop_blocks(self, pc):
        b = self.blocks
        for k in [k for k, e in b.items() if pc in e[2]]:
            del b[k]

    def run(self, count):
        total = 0
        mem = self.mem
        r = self.r
        cache = self.cache
        cond = self.cond
        decode_at = self.decode_at
        blocks = self.blocks
        bget = blocks.get
        cold = self.cold
        cget = cold.get
        hot = self.hot
        n = 0
        self.irq_dirty = False
        while n < count:
            pc = r[15]
            it = self.itstate
            if not it:
                b = bget(pc)
                if b is None:
                    c = cget(pc, hot) - 1
                    if c > 0:                       # not translated yet: one start less to go
                        cold[pc] = c
                        b = _COLD
                    else:
                        b = blocks[pc] = translate(self, pc)
                k = b[1]
                if k and count - n >= k:
                    k = b[0]()
                    if k >= 0:
                        n += k
                        continue
                    n += ~k
                else:
                    e = cache.get(pc)
                    if e is None:
                        e = decode_at(pc)
                    r[15] = pc + e[1]
                    e[0](self)
                    n += 1
                    if not (self.irq_dirty or self.stop):
                        continue
            else:
                e = cache.get(pc)
                if e is None:
                    e = decode_at(pc)
                r[15] = pc + e[1]
                if it & 0xF == 0:
                    self.itstate = 0
                    e[0](self)
                else:
                    if cond(it >> 4):
                        e[0](self)
                    if it & 7 == 0:
                        self.itstate = 0
                    elif self.itstate == it:
                        self.itstate = (it & 0xE0) | ((it << 1) & 0x1F)
                n += 1
                if not (self.irq_dirty or self.stop):
                    continue
            if (self.irq_dirty == MASK_ONLY and self.quiet and not mem.io_seen and not self.stop
                    and self.cycles + n < self.quiet_until):
                self.cycles += n
                total += n
                n = 0
                count = min(SLICE, self.quiet_until - self.cycles)
                self.deadline = self.cycles + count
                self.irq_dirty = False
                continue
            break
        self.cycles += n
        self.last_pc = r[15]
        return total + n
