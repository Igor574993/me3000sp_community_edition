# SPDX-License-Identifier: 0BSD
"""ARMv7-M (Cortex-M3) Thumb-2 interpreter.

Instructions are decoded once per address into Python closures (flash code never changes) and
kept in a cache. Exceptions follow the ARMv7-M model: 8-word stack frame, EXC_RETURN values in
LR, MSP/PSP banking, priorities from NVIC/SCB (see nvic.py). Only the integer instruction set
that the Cortex-M3 has is implemented (no FPU, no DSP extension).
"""
import struct

from .memory import FLASH_SIZE, RAM1_BASE, RAM1_SIZE, RAM2_BASE, RAM2_SIZE

M32 = 0xFFFFFFFF


class CpuFault(Exception):
    pass


def sx(v, bits):
    m = 1 << (bits - 1)
    return (v & (m - 1)) - (v & m)


def ror32(v, n):
    n &= 31
    return ((v >> n) | (v << (32 - n))) & M32 if n else v


def expand_imm_c(imm12, carry):
    """ThumbExpandImm_C -> (value, carry)"""
    if imm12 >> 10 == 0:
        i8 = imm12 & 0xFF
        t = (imm12 >> 8) & 3
        if t == 0:
            return i8, carry
        if t == 1:
            return (i8 << 16) | i8, carry
        if t == 2:
            return (i8 << 24) | (i8 << 8), carry
        return i8 * 0x01010101, carry
    v = ror32(0x80 | (imm12 & 0x7F), imm12 >> 7)
    return v, v >> 31


def shift_c(v, typ, n, carry):
    """Shift_C: typ 0 LSL, 1 LSR, 2 ASR, 3 ROR, 4 RRX. Returns (result, carry)."""
    if typ == 4:
        return ((carry << 31) | (v >> 1)), v & 1
    if n == 0:
        return v, carry
    if typ == 0:
        if n > 32:
            return 0, 0
        r = (v << n)
        return r & M32, (r >> 32) & 1
    if typ == 1:
        if n > 32:
            return 0, 0
        return (v >> n) if n < 32 else 0, (v >> (n - 1)) & 1
    if typ == 2:
        if n >= 32:
            b = v >> 31
            return (M32 if b else 0), b
        s = v - ((v & 0x80000000) << 1)
        return (s >> n) & M32, (v >> (n - 1)) & 1
    r = ror32(v, n)
    return r, r >> 31


def decode_imm_shift(typ, imm5):
    if typ == 0:
        return 0, imm5
    if typ == 1:
        return 1, imm5 or 32
    if typ == 2:
        return 2, imm5 or 32
    if imm5 == 0:
        return 4, 1
    return 3, imm5


SLICE = 20000             # most instructions in one slice
MASK_ONLY = 2


class Cpu:
    def __init__(self, mem, nvic=None):
        self.mem = mem
        self.nvic = nvic
        self.r = [0] * 16
        self.n = self.z = self.c = self.v = self.q = 0
        self.itstate = 0
        self.ipsr = 0
        self.primask = 0
        self.faultmask = 0
        self.basepri = 0
        self.control = 0
        self.msp = 0
        self.psp = 0
        self.cycles = 0
        self.cache = {}
        self.hooks = {}
        self.stop = False
        self.irq_dirty = True     # True: end the slice; MASK_ONLY: only priorities changed (PRIMASK, SVC)
        self.quiet = False        # set by the machine: no exception was pending at the start of the slice
        self.quiet_until = 0      # ... and nothing is due before this cycle
        self.deadline = 0         # where the slice ends at the latest
        self.vtor = 0
        self.active = []          # active exception numbers, innermost last
        self.on_wfi = None
        self.trace = None
        self.last_pc = 0

    # ------------------------------------------------------------------ registers / state
    def reset(self, vtor=0):
        self.vtor = vtor
        sp = self.mem.read32(vtor)
        pc = self.mem.read32(vtor + 4)
        self.msp = sp & ~3
        self.r[13] = self.msp
        self.r[15] = pc & ~1
        self.r[14] = M32
        self.control = 0
        self.ipsr = 0
        self.active = []

    def xpsr(self):
        it = self.itstate
        return ((self.n << 31) | (self.z << 30) | (self.c << 29) | (self.v << 28) | (self.q << 27)
                | ((it & 3) << 25) | (1 << 24) | ((it >> 2) << 10) | self.ipsr)

    def set_apsr(self, v):
        self.n = (v >> 31) & 1
        self.z = (v >> 30) & 1
        self.c = (v >> 29) & 1
        self.v = (v >> 28) & 1
        self.q = (v >> 27) & 1

    def cond(self, cc):
        if cc == 0:
            return self.z
        if cc == 1:
            return not self.z
        if cc == 2:
            return self.c
        if cc == 3:
            return not self.c
        if cc == 4:
            return self.n
        if cc == 5:
            return not self.n
        if cc == 6:
            return self.v
        if cc == 7:
            return not self.v
        if cc == 8:
            return self.c and not self.z
        if cc == 9:
            return (not self.c) or self.z
        if cc == 10:
            return self.n == self.v
        if cc == 11:
            return self.n != self.v
        if cc == 12:
            return (not self.z) and self.n == self.v
        if cc == 13:
            return self.z or self.n != self.v
        return True

    def _sp_sel_thread(self):
        return (self.control >> 1) & 1

    # ------------------------------------------------------------------ exceptions
    def write_pc(self, v):
        """Interworking PC write (BX, POP pc, LDR pc, LDM pc)."""
        if (v & 0xF0000000) == 0xF0000000 and self.ipsr:
            self.exception_return(v)
        else:
            self.r[15] = v & ~1

    def exception_entry(self, num, ret_addr=None):
        mem = self.mem
        r = self.r
        if ret_addr is None:
            ret_addr = r[15]
        xpsr = self.xpsr()
        sp = r[13]
        if sp & 4:
            sp -= 4
            xpsr |= 1 << 9
        sp = (sp - 32) & M32
        mem.write32(sp, r[0])
        mem.write32(sp + 4, r[1])
        mem.write32(sp + 8, r[2])
        mem.write32(sp + 12, r[3])
        mem.write32(sp + 16, r[12])
        mem.write32(sp + 20, r[14])
        mem.write32(sp + 24, ret_addr & ~1)
        mem.write32(sp + 28, xpsr)
        if self.ipsr:
            r[14] = 0xFFFFFFF1
            r[13] = sp
        elif self._sp_sel_thread():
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
        mem = self.mem
        r = self.r
        num = self.active.pop() if self.active else 0
        mode = exc & 0xF
        if mode == 1:          # handler, MSP
            sp = r[13]
        elif mode == 9:        # thread, MSP
            sp = r[13]
        elif mode == 0xD:      # thread, PSP
            self.msp = r[13]
            sp = self.psp
        else:
            raise CpuFault('bad EXC_RETURN %08x' % exc)
        r[0] = mem.read32(sp)
        r[1] = mem.read32(sp + 4)
        r[2] = mem.read32(sp + 8)
        r[3] = mem.read32(sp + 12)
        r[12] = mem.read32(sp + 16)
        r[14] = mem.read32(sp + 20)
        pc = mem.read32(sp + 24)
        xpsr = mem.read32(sp + 28)
        sp += 32
        if xpsr & (1 << 9):
            sp += 4
        sp &= M32
        r[13] = sp
        if mode == 0xD:
            self.psp = sp
            self.control |= 2
        elif mode == 9:
            self.control &= ~2
        r[15] = pc & ~1
        self.set_apsr(xpsr)
        self.itstate = ((xpsr >> 25) & 3) | (((xpsr >> 10) & 0x3F) << 2)
        self.ipsr = xpsr & 0x1FF if mode == 1 else 0
        if mode != 1:
            self.ipsr = 0
        # back from a peripheral's interrupt: its line may still be active (NVIC select)
        self.irq_dirty = True if num >= 16 else MASK_ONLY

    # ------------------------------------------------------------------ run loop
    def decode_at(self, pc):
        mem = self.mem
        # a bus fault on the chip; here it stops the run instead of walking unmapped memory (every
        # step would add a translated block and an unmapped-access entry: gigabytes in a minute)
        if not (pc < FLASH_SIZE or RAM1_BASE <= pc < RAM1_BASE + RAM1_SIZE
                or RAM2_BASE <= pc < RAM2_BASE + RAM2_SIZE or pc in self.hooks):
            raise CpuFault('execute from unmapped %08x' % pc)
        hw1 = mem.read16(pc)
        if (hw1 >> 11) >= 0x1D:
            hw2 = mem.read16(pc + 2)
            fn = decode32(self, pc, hw1, hw2)
            size = 4
        else:
            fn = decode16(self, pc, hw1)
            size = 2
        hook = self.hooks.get(pc)
        if hook is not None:
            orig = fn
            r = self.r

            def fn(c, hook=hook, orig=orig, mem=mem):
                mem.io_seen = True          # a hook may change anything
                if hook(c):
                    c.r[15] = c.r[14] & ~1
                else:
                    orig(c)
        e = (fn, size)
        if pc < 0x80000:
            self.cache[pc] = e
        return e

    def run(self, count):
        """Execute up to count instructions (stops early on self.stop / irq_dirty).

        The firmware switches interrupts off and on thousands of times a second. After such a CPS,
        MSR or SVC instruction a new slice would find nothing to do if no exception was pending, no peripheral
        was accessed and nothing is due yet: then the loop starts the new slice itself (the cycle
        counter is brought up to date at the same instruction, so the result is the same)."""
        total = 0
        mem = self.mem
        r = self.r
        cache = self.cache
        cond = self.cond
        decode_at = self.decode_at
        n = 0
        self.irq_dirty = False
        while n < count:
            pc = r[15]
            e = cache.get(pc)
            if e is None:
                e = decode_at(pc)
            r[15] = pc + e[1]
            it = self.itstate
            if it:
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
            else:
                e[0](self)
            n += 1
            if self.irq_dirty or self.stop:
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


# ---------------------------------------------------------------------- helpers for closures
def _add_flags(c, a, b, carry):
    res = a + b + carry
    rr = res & M32
    c.n = rr >> 31
    c.z = 1 if rr == 0 else 0
    c.c = res >> 32
    c.v = ((a ^ rr) & (b ^ rr)) >> 31
    return rr


def _nz(c, v):
    c.n = v >> 31
    c.z = 1 if v == 0 else 0


def _undef(pc, hw):
    def f(c):
        raise CpuFault('undefined instruction %04x at %08x' % (hw, pc))
    return f


def _ldm(c, r, rd32, base, regs, wb_reg):
    a = base
    for i in regs:
        v = rd32(a)
        a += 4
        if i == 15:
            if wb_reg is not None:
                r[wb_reg] = a & M32
                wb_reg = None
            c.write_pc(v)
        else:
            r[i] = v
    if wb_reg is not None:
        r[wb_reg] = a & M32


def regval_fn(r, reg, pc):
    """Return a getter for register reg (r15 = pc+4)."""
    if reg == 15:
        k = (pc + 4) & M32
        return lambda: k
    return lambda: r[reg]


# ---------------------------------------------------------------------- 16-bit decoder
def decode16(cpu, pc, hw):
    r = cpu.r
    mem = cpu.mem
    rd8, rd16, rd32 = mem.read8, mem.read16, mem.read32
    wr8, wr16, wr32 = mem.write8, mem.write16, mem.write32
    op = hw >> 11
    pc4 = (pc + 4) & M32

    if op <= 2:   # shift by immediate
        d = hw & 7
        m = (hw >> 3) & 7
        imm5 = (hw >> 6) & 31
        typ, amt = decode_imm_shift(op, imm5)
        if typ == 0 and amt == 0:
            def f(c):
                v = r[m]
                r[d] = v
                if not c.itstate:
                    _nz(c, v)
            return f

        def f(c):
            v, cy = shift_c(r[m], typ, amt, c.c)
            r[d] = v
            if not c.itstate:
                c.n = v >> 31
                c.z = 1 if v == 0 else 0
                c.c = cy
        return f

    if op == 3:
        d = hw & 7
        n = (hw >> 3) & 7
        x = (hw >> 6) & 7
        sub = (hw >> 9) & 1
        imm = (hw >> 10) & 1
        if not imm and not sub:
            def f(c):
                a = r[n]
                b = r[x]
                if c.itstate:
                    r[d] = (a + b) & M32
                else:
                    r[d] = _add_flags(c, a, b, 0)
        elif not imm and sub:
            def f(c):
                a = r[n]
                b = r[x]
                if c.itstate:
                    r[d] = (a - b) & M32
                else:
                    r[d] = _add_flags(c, a, b ^ M32, 1)
        elif imm and not sub:
            def f(c):
                a = r[n]
                if c.itstate:
                    r[d] = (a + x) & M32
                else:
                    r[d] = _add_flags(c, a, x, 0)
        else:
            nx = x ^ M32

            def f(c):
                a = r[n]
                if c.itstate:
                    r[d] = (a - x) & M32
                else:
                    r[d] = _add_flags(c, a, nx, 1)
        return f

    if op <= 7:   # mov/cmp/add/sub imm8
        d = (hw >> 8) & 7
        imm = hw & 0xFF
        if op == 4:
            def f(c):
                r[d] = imm
                if not c.itstate:
                    c.n = 0
                    c.z = 1 if imm == 0 else 0
        elif op == 5:
            nimm = imm ^ M32

            def f(c):
                _add_flags(c, r[d], nimm, 1)
        elif op == 6:
            def f(c):
                if c.itstate:
                    r[d] = (r[d] + imm) & M32
                else:
                    r[d] = _add_flags(c, r[d], imm, 0)
        else:
            nimm = imm ^ M32

            def f(c):
                if c.itstate:
                    r[d] = (r[d] - imm) & M32
                else:
                    r[d] = _add_flags(c, r[d], nimm, 1)
        return f

    if op == 8:
        if not (hw & 0x400):
            return _dp16(r, hw)
        sub = (hw >> 8) & 3
        if sub == 3:
            m = (hw >> 3) & 0xF
            link = (hw >> 7) & 1
            get = regval_fn(r, m, pc)
            ret = (pc + 2) | 1
            if link:
                def f(c):
                    t = get()
                    r[14] = ret
                    c.write_pc(t)
            else:
                def f(c):
                    c.write_pc(get())
            return f
        d = (hw & 7) | ((hw >> 4) & 8)
        m = (hw >> 3) & 0xF
        getm = regval_fn(r, m, pc)
        getd = regval_fn(r, d, pc)
        if sub == 0:
            if d == 15:
                def f(c):
                    r[15] = (getd() + getm()) & M32 & ~1
            else:
                def f(c):
                    r[d] = (getd() + getm()) & M32
        elif sub == 1:
            def f(c):
                _add_flags(c, getd(), getm() ^ M32, 1)
        else:
            if d == 15:
                def f(c):
                    r[15] = getm() & ~1
            else:
                def f(c):
                    r[d] = getm()
        return f

    if op == 9:   # LDR literal
        t = (hw >> 8) & 7
        addr = (pc4 & ~3) + (hw & 0xFF) * 4

        def f(c):
            r[t] = rd32(addr)
        return f

    if op in (10, 11):   # load/store register offset
        t = hw & 7
        n = (hw >> 3) & 7
        m = (hw >> 6) & 7
        o = (hw >> 9) & 7
        if o == 0:
            def f(c): wr32((r[n] + r[m]) & M32, r[t])
        elif o == 1:
            def f(c): wr16((r[n] + r[m]) & M32, r[t] & 0xFFFF)
        elif o == 2:
            def f(c): wr8((r[n] + r[m]) & M32, r[t] & 0xFF)
        elif o == 3:
            def f(c):
                v = rd8((r[n] + r[m]) & M32)
                r[t] = (v - ((v & 0x80) << 1)) & M32
        elif o == 4:
            def f(c): r[t] = rd32((r[n] + r[m]) & M32)
        elif o == 5:
            def f(c): r[t] = rd16((r[n] + r[m]) & M32)
        elif o == 6:
            def f(c): r[t] = rd8((r[n] + r[m]) & M32)
        else:
            def f(c):
                v = rd16((r[n] + r[m]) & M32)
                r[t] = (v - ((v & 0x8000) << 1)) & M32
        return f

    if 12 <= op <= 17:   # load/store immediate
        t = hw & 7
        n = (hw >> 3) & 7
        imm5 = (hw >> 6) & 31
        if op == 12:
            k = imm5 * 4
            def f(c): wr32((r[n] + k) & M32, r[t])
        elif op == 13:
            k = imm5 * 4
            def f(c): r[t] = rd32((r[n] + k) & M32)
        elif op == 14:
            def f(c): wr8((r[n] + imm5) & M32, r[t] & 0xFF)
        elif op == 15:
            def f(c): r[t] = rd8((r[n] + imm5) & M32)
        elif op == 16:
            k = imm5 * 2
            def f(c): wr16((r[n] + k) & M32, r[t] & 0xFFFF)
        else:
            k = imm5 * 2
            def f(c): r[t] = rd16((r[n] + k) & M32)
        return f

    if op == 18 or op == 19:   # SP relative
        t = (hw >> 8) & 7
        k = (hw & 0xFF) * 4
        if op == 18:
            def f(c): wr32((r[13] + k) & M32, r[t])
        else:
            def f(c): r[t] = rd32((r[13] + k) & M32)
        return f

    if op == 20:   # ADR
        d = (hw >> 8) & 7
        v = ((pc4 & ~3) + (hw & 0xFF) * 4) & M32

        def f(c): r[d] = v
        return f

    if op == 21:   # ADD Rd, SP, #imm
        d = (hw >> 8) & 7
        k = (hw & 0xFF) * 4

        def f(c): r[d] = (r[13] + k) & M32
        return f

    if op in (22, 23):
        return _misc16(cpu, pc, hw)

    if op == 24 or op == 25:   # STM / LDM
        n = (hw >> 8) & 7
        regs = [i for i in range(8) if hw & (1 << i)]
        if op == 24:
            def f(c):
                a = r[n]
                for i in regs:
                    wr32(a, r[i])
                    a += 4
                r[n] = a & M32
        else:
            wb = None if n in regs else n

            def f(c):
                _ldm(c, r, rd32, r[n], regs, wb)
        return f

    if op in (26, 27):
        cc = (hw >> 8) & 0xF
        if cc == 0xF:   # SVC
            def f(c):
                c.exception_entry(11)
            return f
        if cc == 0xE:
            return _undef(pc, hw)
        tgt = (pc4 + sx(hw & 0xFF, 8) * 2) & M32

        def f(c):
            if c.cond(cc):
                r[15] = tgt
        return f

    if op == 28:   # B
        tgt = (pc4 + sx(hw & 0x7FF, 11) * 2) & M32

        def f(c):
            r[15] = tgt
        return f

    return _undef(pc, hw)


def _dp16(r, hw):
    o = (hw >> 6) & 0xF
    d = hw & 7
    m = (hw >> 3) & 7
    if o == 0:      # AND
        def f(c):
            v = r[d] & r[m]
            r[d] = v
            if not c.itstate:
                _nz(c, v)
    elif o == 1:    # EOR
        def f(c):
            v = r[d] ^ r[m]
            r[d] = v
            if not c.itstate:
                _nz(c, v)
    elif o in (2, 3, 4, 7):
        typ = {2: 0, 3: 1, 4: 2, 7: 3}[o]

        def f(c):
            v, cy = shift_c(r[d], typ, r[m] & 0xFF, c.c)
            r[d] = v
            if not c.itstate:
                _nz(c, v)
                c.c = cy
    elif o == 5:    # ADC
        def f(c):
            a = r[d]
            b = r[m]
            if c.itstate:
                r[d] = (a + b + c.c) & M32
            else:
                r[d] = _add_flags(c, a, b, c.c)
    elif o == 6:    # SBC
        def f(c):
            a = r[d]
            b = r[m] ^ M32
            if c.itstate:
                r[d] = (a + b + c.c) & M32
            else:
                r[d] = _add_flags(c, a, b, c.c)
    elif o == 8:    # TST
        def f(c):
            _nz(c, r[d] & r[m])
    elif o == 9:    # RSB #0
        def f(c):
            b = r[m]
            if c.itstate:
                r[d] = (-b) & M32
            else:
                r[d] = _add_flags(c, b ^ M32, 0, 1)
    elif o == 10:   # CMP
        def f(c):
            _add_flags(c, r[d], r[m] ^ M32, 1)
    elif o == 11:   # CMN
        def f(c):
            _add_flags(c, r[d], r[m], 0)
    elif o == 12:   # ORR
        def f(c):
            v = r[d] | r[m]
            r[d] = v
            if not c.itstate:
                _nz(c, v)
    elif o == 13:   # MUL
        def f(c):
            v = (r[d] * r[m]) & M32
            r[d] = v
            if not c.itstate:
                _nz(c, v)
    elif o == 14:   # BIC
        def f(c):
            v = r[d] & ~r[m] & M32
            r[d] = v
            if not c.itstate:
                _nz(c, v)
    else:           # MVN
        def f(c):
            v = r[m] ^ M32
            r[d] = v
            if not c.itstate:
                _nz(c, v)
    return f


def _misc16(cpu, pc, hw):
    r = cpu.r
    mem = cpu.mem
    rd32, wr32 = mem.read32, mem.write32
    sub = (hw >> 8) & 0xF
    pc4 = pc + 4
    if sub == 0:
        k = (hw & 0x7F) * 4
        if hw & 0x80:
            def f(c): r[13] = (r[13] - k) & M32
        else:
            def f(c): r[13] = (r[13] + k) & M32
        return f
    if sub in (1, 3, 9, 11):   # CBZ / CBNZ
        n = hw & 7
        tgt = pc4 + ((((hw >> 9) & 1) << 6) | (((hw >> 3) & 31) << 1))
        if hw & 0x800:
            def f(c):
                if r[n]:
                    r[15] = tgt
        else:
            def f(c):
                if not r[n]:
                    r[15] = tgt
        return f
    if sub == 2:
        o = (hw >> 6) & 3
        d = hw & 7
        m = (hw >> 3) & 7
        if o == 0:
            def f(c):
                v = r[m] & 0xFFFF
                r[d] = (v - ((v & 0x8000) << 1)) & M32
        elif o == 1:
            def f(c):
                v = r[m] & 0xFF
                r[d] = (v - ((v & 0x80) << 1)) & M32
        elif o == 2:
            def f(c): r[d] = r[m] & 0xFFFF
        else:
            def f(c): r[d] = r[m] & 0xFF
        return f
    if sub in (4, 5):   # PUSH
        regs = [i for i in range(8) if hw & (1 << i)]
        if hw & 0x100:
            regs.append(14)
        cnt = 4 * len(regs)

        def f(c):
            a = (r[13] - cnt) & M32
            r[13] = a
            for i in regs:
                wr32(a, r[i])
                a += 4
        return f
    if sub in (12, 13):  # POP
        regs = [i for i in range(8) if hw & (1 << i)]
        if hw & 0x100:
            regs.append(15)

        def f(c):
            _ldm(c, r, rd32, r[13], regs, 13)
        return f
    if sub == 6:   # CPS
        if (hw & 0xFFE8) == 0xB660:
            dis = (hw >> 4) & 1

            def f(c):
                if not c.ipsr and c.control & 1:
                    c.irq_dirty = MASK_ONLY # ends the slice as before (blocks.py exits here too)
                    return                  # unprivileged thread mode: CPS does nothing (ARMv7-M)
                if hw & 2:
                    c.primask = dis
                if hw & 1:
                    c.faultmask = dis
                c.irq_dirty = MASK_ONLY
            return f
        return _undef(pc, hw)
    if sub == 10:
        o = (hw >> 6) & 3
        d = hw & 7
        m = (hw >> 3) & 7
        if o == 0:
            def f(c):
                r[d] = int.from_bytes(r[m].to_bytes(4, 'little'), 'big')
        elif o == 1:
            def f(c):
                v = r[m]
                r[d] = ((v & 0x00FF00FF) << 8) | ((v >> 8) & 0x00FF00FF)
        elif o == 3:
            def f(c):
                v = r[m]
                h = ((v & 0xFF) << 8) | ((v >> 8) & 0xFF)
                r[d] = (h - ((h & 0x8000) << 1)) & M32
        else:
            return _undef(pc, hw)
        return f
    if sub == 14:   # BKPT
        def f(c):
            raise CpuFault('BKPT at %08x' % pc)
        return f
    if sub == 15:
        mask = hw & 0xF
        if mask:
            val = hw & 0xFF

            def f(c):
                c.itstate = val
            return f
        hint = (hw >> 4) & 0xF
        if hint == 3:   # WFI
            def f(c):
                if c.on_wfi:
                    c.on_wfi(c)
            return f

        def f(c):
            pass
        return f
    return _undef(pc, hw)


# ---------------------------------------------------------------------- 32-bit decoder
def decode32(cpu, pc, hw1, hw2):
    op1 = (hw1 >> 11) & 3
    if op1 == 1:
        if (hw1 & 0x0600) == 0x0000:
            if hw1 & 0x40:
                return _ls_dual(cpu, pc, hw1, hw2)
            return _ls_multi(cpu, pc, hw1, hw2)
        if (hw1 & 0x0600) == 0x0200:
            return _dp_shifted(cpu, pc, hw1, hw2)
        return _undef(pc, (hw1 << 16) | hw2)
    if op1 == 2:
        if hw2 & 0x8000:
            return _branch_misc(cpu, pc, hw1, hw2)
        if hw1 & 0x0200:
            return _dp_plain_imm(cpu, pc, hw1, hw2)
        return _dp_mod_imm(cpu, pc, hw1, hw2)
    # op1 == 3
    if (hw1 & 0xFE00) == 0xF800:
        return _ls_single(cpu, pc, hw1, hw2)
    if (hw1 & 0xFF00) == 0xFA00:
        return _dp_reg(cpu, pc, hw1, hw2)
    if (hw1 & 0xFF80) == 0xFB00:
        return _mul(cpu, pc, hw1, hw2)
    if (hw1 & 0xFF80) == 0xFB80:
        return _long_mul(cpu, pc, hw1, hw2)
    return _undef(pc, (hw1 << 16) | hw2)


def _ls_multi(cpu, pc, hw1, hw2):
    r = cpu.r
    mem = cpu.mem
    rd32, wr32 = mem.read32, mem.write32
    o = (hw1 >> 7) & 3
    w = (hw1 >> 5) & 1
    load = (hw1 >> 4) & 1
    n = hw1 & 0xF
    regs = [i for i in range(16) if hw2 & (1 << i)]
    cnt = 4 * len(regs)
    if o == 1:   # IA
        if load:
            wb = n if (w and n not in regs) else None

            def f(c):
                _ldm(c, r, rd32, r[n], regs, wb)
        else:
            def f(c):
                a = r[n]
                for i in regs:
                    wr32(a, r[i])
                    a += 4
                if w:
                    r[n] = a & M32
        return f
    if o == 2:   # DB
        if load:
            def f(c):
                a = (r[n] - cnt) & M32
                if w and n not in regs:
                    r[n] = a
                _ldm(c, r, rd32, a, regs, None)
        else:
            def f(c):
                a = (r[n] - cnt) & M32
                b = a
                for i in regs:
                    wr32(b, r[i])
                    b += 4
                if w:
                    r[n] = a
        return f
    return _undef(pc, (hw1 << 16) | hw2)


def _ls_dual(cpu, pc, hw1, hw2):
    r = cpu.r
    mem = cpu.mem
    rd8, rd16, rd32, wr32 = mem.read8, mem.read16, mem.read32, mem.write32
    o1 = (hw1 >> 7) & 3
    o2 = (hw1 >> 4) & 3
    n = hw1 & 0xF
    if o1 == 1 and o2 == 1:   # TBB / TBH / LDREXB/H
        o3 = (hw2 >> 4) & 0xF
        m = hw2 & 0xF
        getn = regval_fn(r, n, pc)
        pc4 = pc + 4
        if o3 == 0:
            def f(c):
                r[15] = pc4 + 2 * rd8((getn() + r[m]) & M32)
            return f
        if o3 == 1:
            def f(c):
                r[15] = pc4 + 2 * rd16((getn() + 2 * r[m]) & M32)
            return f
        return _undef(pc, (hw1 << 16) | hw2)
    if o1 == 0 and o2 in (0, 1):   # STREX / LDREX
        t = (hw2 >> 12) & 0xF
        if o2 == 1:
            k = (hw2 & 0xFF) * 4

            def f(c):
                r[t] = rd32((r[n] + k) & M32)
            return f
        d = (hw2 >> 8) & 0xF
        k = (hw2 & 0xFF) * 4

        def f(c):
            wr32((r[n] + k) & M32, r[t])
            r[d] = 0
        return f
    # LDRD / STRD
    p = (hw1 >> 8) & 1
    u = (hw1 >> 7) & 1
    w = (hw1 >> 5) & 1
    load = (hw1 >> 4) & 1
    t = (hw2 >> 12) & 0xF
    t2 = (hw2 >> 8) & 0xF
    k = (hw2 & 0xFF) * 4
    if not u:
        k = -k
    if n == 15:
        addr = (((pc + 4) & ~3) + k) & M32

        def f(c):
            r[t] = rd32(addr)
            r[t2] = rd32(addr + 4)
        return f

    def f(c):
        base = r[n]
        off = (base + k) & M32
        a = off if p else base
        if load:
            r[t] = rd32(a)
            r[t2] = rd32((a + 4) & M32)
        else:
            wr32(a, r[t])
            wr32((a + 4) & M32, r[t2])
        if w:
            r[n] = off
    return f


def _dp_op(cpu, pc, op, s, n, d, get_b, rn_val, name_imm):
    """Build closure for data-processing op with operand2 getter get_b(c)->(value, carry)."""
    r = cpu.r
    getn = regval_fn(r, n, pc)
    if op == 0:     # AND / TST
        if d == 15 and s:
            def f(c):
                v, cy = get_b(c)
                v &= getn()
                _nz(c, v)
                c.c = cy
            return f

        def f(c):
            b, cy = get_b(c)
            v = getn() & b
            r[d] = v
            if s:
                _nz(c, v)
                c.c = cy
        return f
    if op == 1:     # BIC
        def f(c):
            b, cy = get_b(c)
            v = getn() & ~b & M32
            r[d] = v
            if s:
                _nz(c, v)
                c.c = cy
        return f
    if op == 2:     # ORR / MOV
        if n == 15:
            def f(c):
                v, cy = get_b(c)
                r[d] = v
                if s:
                    _nz(c, v)
                    c.c = cy
            return f

        def f(c):
            b, cy = get_b(c)
            v = getn() | b
            r[d] = v
            if s:
                _nz(c, v)
                c.c = cy
        return f
    if op == 3:     # ORN / MVN
        if n == 15:
            def f(c):
                b, cy = get_b(c)
                v = b ^ M32
                r[d] = v
                if s:
                    _nz(c, v)
                    c.c = cy
            return f

        def f(c):
            b, cy = get_b(c)
            v = getn() | (b ^ M32)
            r[d] = v
            if s:
                _nz(c, v)
                c.c = cy
        return f
    if op == 4:     # EOR / TEQ
        if d == 15 and s:
            def f(c):
                b, cy = get_b(c)
                _nz(c, getn() ^ b)
                c.c = cy
            return f

        def f(c):
            b, cy = get_b(c)
            v = getn() ^ b
            r[d] = v
            if s:
                _nz(c, v)
                c.c = cy
        return f
    if op == 8:     # ADD / CMN
        if d == 15 and s:
            def f(c):
                b, _ = get_b(c)
                _add_flags(c, getn(), b, 0)
            return f

        def f(c):
            b, _ = get_b(c)
            if s:
                r[d] = _add_flags(c, getn(), b, 0)
            else:
                r[d] = (getn() + b) & M32
        return f
    if op == 10:    # ADC
        def f(c):
            b, _ = get_b(c)
            if s:
                r[d] = _add_flags(c, getn(), b, c.c)
            else:
                r[d] = (getn() + b + c.c) & M32
        return f
    if op == 11:    # SBC
        def f(c):
            b, _ = get_b(c)
            if s:
                r[d] = _add_flags(c, getn(), b ^ M32, c.c)
            else:
                r[d] = (getn() + (b ^ M32) + c.c) & M32
        return f
    if op == 13:    # SUB / CMP
        if d == 15 and s:
            def f(c):
                b, _ = get_b(c)
                _add_flags(c, getn(), b ^ M32, 1)
            return f

        def f(c):
            b, _ = get_b(c)
            if s:
                r[d] = _add_flags(c, getn(), b ^ M32, 1)
            else:
                r[d] = (getn() - b) & M32
        return f
    if op == 14:    # RSB
        def f(c):
            b, _ = get_b(c)
            if s:
                r[d] = _add_flags(c, getn() ^ M32, b, 1)
            else:
                r[d] = (b - getn()) & M32
        return f
    return None


def _dp_shifted(cpu, pc, hw1, hw2):
    r = cpu.r
    op = (hw1 >> 5) & 0xF
    s = (hw1 >> 4) & 1
    n = hw1 & 0xF
    d = (hw2 >> 8) & 0xF
    imm5 = (((hw2 >> 12) & 7) << 2) | ((hw2 >> 6) & 3)
    typ, amt = decode_imm_shift((hw2 >> 4) & 3, imm5)
    m = hw2 & 0xF
    getm = regval_fn(r, m, pc)
    if typ == 0 and amt == 0:
        def get_b(c):
            return getm(), c.c
    else:
        def get_b(c):
            return shift_c(getm(), typ, amt, c.c)
    f = _dp_op(cpu, pc, op, s, n, d, get_b, None, False)
    return f or _undef(pc, (hw1 << 16) | hw2)


def _dp_mod_imm(cpu, pc, hw1, hw2):
    op = (hw1 >> 5) & 0xF
    s = (hw1 >> 4) & 1
    n = hw1 & 0xF
    d = (hw2 >> 8) & 0xF
    imm12 = (((hw1 >> 10) & 1) << 11) | (((hw2 >> 12) & 7) << 8) | (hw2 & 0xFF)
    if imm12 >> 10 == 0:
        val, _ = expand_imm_c(imm12, 0)

        def get_b(c):
            return val, c.c
    else:
        val, cy = expand_imm_c(imm12, 0)
        t = (val, cy)

        def get_b(c):
            return t
    f = _dp_op(cpu, pc, op, s, n, d, get_b, None, True)
    return f or _undef(pc, (hw1 << 16) | hw2)


def _dp_plain_imm(cpu, pc, hw1, hw2):
    r = cpu.r
    op = (hw1 >> 4) & 0x1F
    n = hw1 & 0xF
    d = (hw2 >> 8) & 0xF
    imm12 = (((hw1 >> 10) & 1) << 11) | (((hw2 >> 12) & 7) << 8) | (hw2 & 0xFF)
    if op == 0 or op == 0xA:   # ADDW / SUBW / ADR
        k = imm12 if op == 0 else -imm12
        if n == 15:
            v = (((pc + 4) & ~3) + k) & M32

            def f(c): r[d] = v
        else:
            def f(c): r[d] = (r[n] + k) & M32
        return f
    if op == 4 or op == 0xC:   # MOVW / MOVT
        imm16 = (n << 12) | imm12
        if op == 4:
            def f(c): r[d] = imm16
        else:
            def f(c): r[d] = (r[d] & 0xFFFF) | (imm16 << 16)
        return f
    lsb = (((hw2 >> 12) & 7) << 2) | ((hw2 >> 6) & 3)
    w5 = hw2 & 0x1F
    if op == 0x14 or op == 0x1C:   # SBFX / UBFX
        width = w5 + 1
        mask = (1 << width) - 1
        if op == 0x1C:
            def f(c): r[d] = (r[n] >> lsb) & mask
        else:
            def f(c):
                v = (r[n] >> lsb) & mask
                r[d] = (v - ((v & (1 << (width - 1))) << 1)) & M32
        return f
    if op == 0x16:   # BFI / BFC
        msb = w5
        width = msb - lsb + 1
        mask = ((1 << width) - 1) << lsb
        if n == 15:
            def f(c): r[d] = r[d] & ~mask & M32
        else:
            def f(c): r[d] = (r[d] & ~mask & M32) | ((r[n] << lsb) & mask)
        return f
    if op in (0x10, 0x12, 0x18, 0x1A):   # SSAT / USAT
        sat = w5
        shl = (hw1 >> 5) & 1
        typ, amt = decode_imm_shift(2 if shl else 0, lsb)
        signed = op < 0x18
        if signed:
            hi = (1 << sat) - 1
            lo = -(1 << sat)
        else:
            hi = (1 << sat) - 1
            lo = 0

        def f(c):
            v, _ = shift_c(r[n], typ, amt, c.c)
            v = v - ((v & 0x80000000) << 1)
            if v > hi:
                v = hi
                c.q = 1
            elif v < lo:
                v = lo
                c.q = 1
            r[d] = v & M32
        return f
    return _undef(pc, (hw1 << 16) | hw2)


SYS_NAMES = {0: 'APSR', 1: 'IAPSR', 2: 'EAPSR', 3: 'XPSR', 5: 'IPSR', 6: 'EPSR', 7: 'IEPSR',
             8: 'MSP', 9: 'PSP', 16: 'PRIMASK', 17: 'BASEPRI', 18: 'BASEPRI_MAX',
             19: 'FAULTMASK', 20: 'CONTROL'}


def _branch_misc(cpu, pc, hw1, hw2):
    r = cpu.r
    pc4 = pc + 4
    k = hw2 & 0x5000
    s = (hw1 >> 10) & 1
    j1 = (hw2 >> 13) & 1
    j2 = (hw2 >> 11) & 1
    if k == 0x0000:
        if (hw1 >> 7) & 7 != 7:
            cc = (hw1 >> 6) & 0xF
            imm = (s << 20) | (j2 << 19) | (j1 << 18) | ((hw1 & 0x3F) << 12) | ((hw2 & 0x7FF) << 1)
            tgt = (pc4 + sx(imm, 21)) & M32

            def f(c):
                if c.cond(cc):
                    r[15] = tgt
            return f
        op = (hw1 >> 4) & 0x7F
        if op in (0x38, 0x39):   # MSR
            n = hw1 & 0xF
            sysm = hw2 & 0xFF
            mask = (hw2 >> 10) & 3

            def f(c):
                v = r[n]
                if sysm >= 8 and not c.ipsr and c.control & 1:
                    c.irq_dirty = MASK_ONLY # ends the slice as before (blocks.py exits here too)
                    return                  # unprivileged thread mode: only the APSR is written
                if sysm < 8:
                    if mask & 2:
                        c.set_apsr(v)
                elif sysm == 8:
                    if c.ipsr or not (c.control & 2):
                        r[13] = v & ~3
                    c.msp = v & ~3
                elif sysm == 9:
                    if not c.ipsr and (c.control & 2):
                        r[13] = v & ~3
                    c.psp = v & ~3
                elif sysm == 16:
                    c.primask = v & 1
                elif sysm == 17:
                    c.basepri = v & 0xFF
                elif sysm == 18:
                    v &= 0xFF
                    if v and (v < c.basepri or c.basepri == 0):
                        c.basepri = v
                elif sysm == 19:
                    c.faultmask = v & 1
                elif sysm == 20:
                    old = c.control
                    nv = v & 3
                    if not c.ipsr and (old ^ nv) & 2:
                        if nv & 2:
                            c.msp = r[13]
                            r[13] = c.psp
                        else:
                            c.psp = r[13]
                            r[13] = c.msp
                    c.control = nv
                c.irq_dirty = MASK_ONLY
            return f
        if op in (0x3E, 0x3F):   # MRS
            d = (hw2 >> 8) & 0xF
            sysm = hw2 & 0xFF

            def f(c):
                if 8 <= sysm < 20 and not c.ipsr and c.control & 1:
                    r[d] = 0                # unprivileged thread mode: stack pointers and masks read 0
                    return
                if sysm < 8:
                    v = c.xpsr()
                    if sysm in (0, 2):
                        v &= 0xF8000000
                    elif sysm in (1, 3):
                        v &= 0xF80001FF
                    elif sysm == 5:
                        v &= 0x1FF
                    else:
                        v &= 0x1FF if sysm == 7 else 0
                elif sysm == 8:
                    v = r[13] if (c.ipsr or not (c.control & 2)) else c.msp
                elif sysm == 9:
                    v = r[13] if (not c.ipsr and (c.control & 2)) else c.psp
                elif sysm == 16:
                    v = c.primask
                elif sysm in (17, 18):
                    v = c.basepri
                elif sysm == 19:
                    v = c.faultmask
                elif sysm == 20:
                    v = c.control
                else:
                    v = 0
                r[d] = v
            return f
        if op == 0x3A or op == 0x3B:   # hints, DSB/DMB/ISB/CLREX
            if op == 0x3A and (hw2 & 0xFF) == 3:
                def f(c):
                    if c.on_wfi:
                        c.on_wfi(c)
                return f

            def f(c):
                pass
            return f
        return _undef(pc, (hw1 << 16) | hw2)
    i1 = 1 - (j1 ^ s)
    i2 = 1 - (j2 ^ s)
    imm = (s << 24) | (i1 << 23) | (i2 << 22) | ((hw1 & 0x3FF) << 12) | ((hw2 & 0x7FF) << 1)
    tgt = (pc4 + sx(imm, 25)) & M32
    if k == 0x1000:
        def f(c):
            r[15] = tgt
        return f
    if k == 0x5000:
        ret = (pc + 4) | 1

        def f(c):
            r[14] = ret
            r[15] = tgt
        return f
    return _undef(pc, (hw1 << 16) | hw2)


def _ls_single(cpu, pc, hw1, hw2):
    r = cpu.r
    mem = cpu.mem
    rd8, rd16, rd32 = mem.read8, mem.read16, mem.read32
    wr8, wr16, wr32 = mem.write8, mem.write16, mem.write32
    sign = (hw1 >> 8) & 1
    big = (hw1 >> 7) & 1
    size = (hw1 >> 5) & 3
    load = (hw1 >> 4) & 1
    n = hw1 & 0xF
    t = (hw2 >> 12) & 0xF
    if size == 3:
        return _undef(pc, (hw1 << 16) | hw2)

    if load:
        if size == 0:
            if sign:
                def ld(a):
                    v = rd8(a)
                    return (v - ((v & 0x80) << 1)) & M32
            else:
                ld = rd8
        elif size == 1:
            if sign:
                def ld(a):
                    v = rd16(a)
                    return (v - ((v & 0x8000) << 1)) & M32
            else:
                ld = rd16
        else:
            ld = rd32
        if t == 15:
            if size != 2:      # PLD / PLI / hints
                def f(c):
                    pass
                return f

            def put(c, v):
                c.write_pc(v)
        else:
            put = None
    else:
        st = (wr8, wr16, wr32)[size]
        smask = (0xFF, 0xFFFF, M32)[size]

    if n == 15:   # literal
        if not load:
            return _undef(pc, (hw1 << 16) | hw2)
        k = hw2 & 0xFFF
        addr = (((pc + 4) & ~3) + (k if big else -k)) & M32
        if put:
            def f(c): put(c, ld(addr))
        else:
            def f(c): r[t] = ld(addr)
        return f

    if big:   # imm12
        k = hw2 & 0xFFF
        if load:
            if put:
                def f(c): put(c, ld((r[n] + k) & M32))
            else:
                def f(c): r[t] = ld((r[n] + k) & M32)
        else:
            def f(c): st((r[n] + k) & M32, r[t] & smask)
        return f

    if hw2 & 0x800:   # imm8 with P/U/W
        p = (hw2 >> 10) & 1
        u = (hw2 >> 9) & 1
        w = (hw2 >> 8) & 1
        k = hw2 & 0xFF
        if not u:
            k = -k

        def f(c):
            base = r[n]
            off = (base + k) & M32
            a = off if p else base
            if load:
                v = ld(a)
                if w:
                    r[n] = off
                if put:
                    put(c, v)
                else:
                    r[t] = v
            else:
                st(a, r[t] & smask)
                if w:
                    r[n] = off
        return f

    if (hw2 >> 6) & 0x3F == 0:   # register offset
        m = hw2 & 0xF
        sh = (hw2 >> 4) & 3
        if load:
            if put:
                def f(c): put(c, ld((r[n] + (r[m] << sh)) & M32))
            else:
                def f(c): r[t] = ld((r[n] + (r[m] << sh)) & M32)
        else:
            def f(c): st((r[n] + (r[m] << sh)) & M32, r[t] & smask)
        return f
    return _undef(pc, (hw1 << 16) | hw2)


def _dp_reg(cpu, pc, hw1, hw2):
    r = cpu.r
    o1 = (hw1 >> 4) & 0xF
    o2 = (hw2 >> 4) & 0xF
    n = hw1 & 0xF
    d = (hw2 >> 8) & 0xF
    m = hw2 & 0xF
    if o2 == 0 and o1 < 8:   # shift by register
        typ = o1 >> 1
        s = o1 & 1

        def f(c):
            v, cy = shift_c(r[n], typ, r[m] & 0xFF, c.c)
            r[d] = v
            if s:
                _nz(c, v)
                c.c = cy
        return f
    if o2 & 8 and o1 in (0, 1, 4, 5):   # extend (+add)
        rot = ((hw2 >> 4) & 3) * 8
        half = o1 < 4
        signed = (o1 & 1) == 0
        add = n != 15
        bits = 16 if half else 8
        mask = (1 << bits) - 1
        sb = 1 << (bits - 1)

        def f(c):
            v = ror32(r[m], rot) & mask
            if signed:
                v = (v - ((v & sb) << 1)) & M32
            if add:
                v = (v + r[n]) & M32
            r[d] = v
        return f
    if (o1 & 0xC) == 8 and (o2 & 0xC) == 8:
        a = o1 & 3
        b = o2 & 3
        if a == 1 and b == 0:
            def f(c): r[d] = int.from_bytes(r[m].to_bytes(4, 'little'), 'big')
        elif a == 1 and b == 1:
            def f(c):
                v = r[m]
                r[d] = ((v & 0x00FF00FF) << 8) | ((v >> 8) & 0x00FF00FF)
        elif a == 1 and b == 2:
            def f(c): r[d] = int('{:032b}'.format(r[m])[::-1], 2)
        elif a == 1 and b == 3:
            def f(c):
                v = r[m]
                h = ((v & 0xFF) << 8) | ((v >> 8) & 0xFF)
                r[d] = (h - ((h & 0x8000) << 1)) & M32
        elif a == 3 and b == 0:
            def f(c):
                v = r[m]
                r[d] = 32 - v.bit_length()
        else:
            return _undef(pc, (hw1 << 16) | hw2)
        return f
    return _undef(pc, (hw1 << 16) | hw2)


def _mul(cpu, pc, hw1, hw2):
    r = cpu.r
    o1 = (hw1 >> 4) & 7
    o2 = (hw2 >> 4) & 3
    n = hw1 & 0xF
    a = (hw2 >> 12) & 0xF
    d = (hw2 >> 8) & 0xF
    m = hw2 & 0xF
    if o1 == 0 and o2 == 0:
        if a == 15:
            def f(c): r[d] = (r[n] * r[m]) & M32
        else:
            def f(c): r[d] = (r[n] * r[m] + r[a]) & M32
        return f
    if o1 == 0 and o2 == 1:
        def f(c): r[d] = (r[a] - r[n] * r[m]) & M32
        return f
    return _undef(pc, (hw1 << 16) | hw2)


def _s32(v):
    return v - ((v & 0x80000000) << 1)


def _long_mul(cpu, pc, hw1, hw2):
    r = cpu.r
    o1 = (hw1 >> 4) & 7
    o2 = (hw2 >> 4) & 0xF
    n = hw1 & 0xF
    lo = (hw2 >> 12) & 0xF
    hi = (hw2 >> 8) & 0xF
    m = hw2 & 0xF
    if o1 == 1 and o2 == 0xF:   # SDIV
        def f(c):
            b = _s32(r[m])
            if b == 0:
                r[hi] = 0
            else:
                x = _s32(r[n])
                q = abs(x) // abs(b)
                if (x < 0) != (b < 0):
                    q = -q
                r[hi] = q & M32
        return f
    if o1 == 3 and o2 == 0xF:   # UDIV
        def f(c):
            b = r[m]
            r[hi] = (r[n] // b) if b else 0
        return f
    if o2 != 0:
        return _undef(pc, (hw1 << 16) | hw2)
    if o1 == 0:     # SMULL
        def f(c):
            v = (_s32(r[n]) * _s32(r[m])) & 0xFFFFFFFFFFFFFFFF
            r[lo] = v & M32
            r[hi] = v >> 32
    elif o1 == 2:   # UMULL
        def f(c):
            v = r[n] * r[m]
            r[lo] = v & M32
            r[hi] = v >> 32
    elif o1 == 4:   # SMLAL
        def f(c):
            acc = (r[hi] << 32) | r[lo]
            v = (acc + _s32(r[n]) * _s32(r[m])) & 0xFFFFFFFFFFFFFFFF
            r[lo] = v & M32
            r[hi] = v >> 32
    elif o1 == 6:   # UMLAL
        def f(c):
            acc = (r[hi] << 32) | r[lo]
            v = (acc + r[n] * r[m]) & 0xFFFFFFFFFFFFFFFF
            r[lo] = v & M32
            r[hi] = v >> 32
    else:
        return _undef(pc, (hw1 << 16) | hw2)
    return f
