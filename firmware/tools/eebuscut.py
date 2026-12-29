# SPDX-License-Identifier: 0BSD
"""What happens when two users meet on the EEPROM / clock chip bus (bit-banged I2C, P0.27 / P0.28).

The image's own routines run on the emulator's CPU; the EEPROM (24C256) and the clock chip are modelled bit by
bit on the two pins (the whole emulator replaces these routines instead, each done in one go). One routine is cut
at every access to a port, inside a read-modify-write too, and at steps of every delay; there another one runs
from start to end, as an interrupt or as a task of higher priority (a task only where the lock is free, or if its
routine takes none; which task can really interrupt which is not looked at). Afterwards the whole EEPROM, the clock registers, and what was read are compared.

P0.27 / P0.28 are open drain on the LPC1768: whoever pulls low wins. One thing the data sheets leave open is run both
ways: a STOP inside a byte stores the whole bytes before it, or nothing.

usage: eebuscut.py [ARM.bin] [--only TEXT] [--twr MS] [-j N] [-v]        exit 1 when anything was damaged
"""
import argparse
import multiprocessing
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'emulator'))
from emu.cpu import Cpu                                           # noqa: E402
from emu.memory import Memory                                     # noqa: E402
from emu.periph import Gpio                                       # noqa: E402
from emu.symbols import Symbols                                   # noqa: E402

BASE = 0x18000
MS = 100000                     # CPU cycles in a millisecond
RET = 0x7FF00                   # return address of a call from here: unused flash
STACK, BUF, HEAP = 0x10007000, 0x10007400, 0x10007800
SDA, SCL, WP = 1 << 27, 1 << 28, 1 << 30
MAX_INSTR = 3000000             # one run; the longest needs a few 100,000
WALL = 600                      # seconds, the whole program
MIRROR = 0x4000
LOCK = 0x10006000               # what g_mtx0 points to (never read: the lock is modelled here)


class Blocked(Exception):
    """the second routine waits for the lock: it runs later, at the cut point behind the lock's return"""


class Chip:
    """an I2C slave: line levels in, `pull` (holds SDA low) out"""

    def __init__(self, addr):
        self.addr = addr
        self.pull = False
        self.sda = self.scl = 1
        self.reset()

    def reset(self):
        self.mode = 'idle'      # idle, in (receives), ack (acknowledges), out (sends), mack (master's acknowledge)
        self.nbyte = self.bits = self.sh = 0
        self.level = 1
        self.pull = False

    def line(self, scl, sda, now):
        """called after every change of a line"""
        if scl and self.scl and sda != self.sda:
            if not sda:
                self.start(now)
            else:
                self.stop(now)
        elif scl and not self.scl:
            self.level = sda
        elif self.scl and not scl:
            self.fall(now)
        self.scl, self.sda = scl, sda

    def start(self, now):
        self.reset()
        if not self.busy(now):
            self.mode = 'in'
        self.fresh = True       # the fall of SCL that ends the START is no bit

    def stop(self, now):
        if self.mode == 'in' and self.nbyte:
            self.end_write(now, self.bits == 0)
        self.reset()

    def fall(self, now):
        m = self.mode
        if m == 'idle':
            return
        if m == 'in':
            if self.fresh:
                self.fresh = False
                return
            self.sh = (self.sh << 1 | self.level) & 0xFF
            self.bits += 1
            if self.bits == 8:
                if self.nbyte == 0 and self.sh & 0xFE != self.addr:
                    self.reset()
                    return
                self.byte(self.nbyte, self.sh)
                self.nbyte += 1
                self.mode, self.pull = 'ack', True
        elif m == 'ack':
            self.pull = False
            self.bits = 0
            if self.nbyte == 1 and self.sh & 1:
                self.send()
            else:
                self.mode = 'in'
        elif m == 'out':
            self.bits += 1
            if self.bits == 8:
                self.mode, self.pull = 'mack', False
            else:
                self.pull = not (self.out >> (7 - self.bits)) & 1
        elif m == 'mack':
            if self.level:
                self.reset()
            else:
                self.send()

    def send(self):
        self.mode, self.bits, self.out = 'out', 0, self.next()
        self.pull = not self.out >> 7


class Eeprom(Chip):
    def __init__(self, data, wp, tail, twr):
        super().__init__(0xA0)
        self.d, self.wp, self.tail, self.twr = data, wp, tail, twr
        self.ptr, self.until, self.page = 0, 0, []
        self.split = False

    def busy(self, now):
        return now < self.until

    def byte(self, i, v):
        if i == 0:
            self.page = []
        elif i == 1:
            self.hi = v
        elif i == 2:
            self.ptr = (self.hi << 8 | v) & 0x7FFF
        else:
            self.page.append(v)

    def end_write(self, now, whole):
        if self.page and not whole:
            self.split = True                   # only then does it matter which rule holds
        if not self.page or not (whole or self.tail):
            return
        if self.wp():
            return
        for v in self.page:
            self.d[self.ptr] = v
            self.ptr = self.ptr & ~63 | (self.ptr + 1) & 63
        self.until = now + int(self.twr * MS)

    def next(self):
        v = self.d[self.ptr]
        self.ptr = (self.ptr + 1) & 0x7FFF
        return v


class Clock(Chip):
    """PCF8563 (0xA2) or DS1307 (0xD0): registers, written byte by byte; the time stands still"""

    def __init__(self, addr, regs):
        super().__init__(addr)
        self.d, self.ptr, self.top = regs, 0, 15 if addr == 0xA2 else 63   # the last register

    def busy(self, now):
        return False

    def byte(self, i, v):
        if i == 1:
            self.ptr = v & self.top
        elif i > 1:
            self.d[self.ptr] = v
            self.ptr = (self.ptr + 1) & self.top

    def end_write(self, now, whole):
        pass

    def next(self):
        v = self.d[self.ptr]
        self.ptr = (self.ptr + 1) & self.top
        return v


class Pins(Gpio):
    def __init__(self, rig):
        super().__init__()
        self.rig = rig

    def lines(self):
        o, d = self.out[0], self.dir[0]
        scl = 0 if d & SCL and not o & SCL else 1
        sda = 0 if d & SDA and not o & SDA else 1
        return scl, sda

    def settle(self):
        now = self.rig.cpu.cycles
        chips = self.rig.chips
        for _ in range(8):                      # a chip's answer changes the line for the others
            scl, sda = self.lines()
            if any(c.pull for c in chips):
                sda = 0
            if all(c.scl == scl and c.sda == sda for c in chips):
                return
            for c in chips:
                c.line(scl, sda, now)
        raise RuntimeError('the lines do not settle')

    def read(self, off, size):
        self.rig.point()
        scl, sda = self.lines()
        if any(c.pull for c in self.rig.chips):
            sda = 0
        self.ext[0] = (SCL if scl else 0) | (SDA if sda else 0)
        v = super().read(off, size)
        if off & 0x1C == 0x14 and off < 0x20:   # FIOPIN shows the line, also of an output
            v = v & ~(SDA | SCL) | self.ext[0]
        return v

    def write(self, off, v, size):
        self.rig.point()
        self.rig.bus += 1
        super().write(off, v, size)
        if off < 0x20:
            self.settle()


class Rig:
    def __init__(self, path, twr):
        self.twr = twr
        image = open(path, 'rb').read()
        self.syms = Symbols(os.path.splitext(path)[0] + '.sym')
        self.mem = Memory()
        self.mem.load(image, BASE)
        self.gpio = Pins(self)
        self.mem.map(self.gpio)
        self.cpu = Cpu(self.mem)
        self.chips = []
        a = self.a
        h = self.cpu.hooks
        h[a('SoftDelay')] = self.soft_delay
        h[a('DelayLoop')] = self.delay_loop
        h[a('OSMutexPend')] = self.pend
        h[a('OSMutexPost')] = self.post
        h[a('OSSemPost')] = lambda c: True
        h[a('malloc')] = self.malloc
        h[a('free')] = self.free
        h[RET] = self.ret
        self.cut = None
        self.reset()

    def a(self, name):
        v = self.syms.addr(name)
        if v is None:
            raise RuntimeError('no symbol ' + name)    # (a SystemExit would hang the pool)
        return v & ~1

    def reset(self, tail=False, rtc=0xA2):
        self.ee = bytearray((i * 7 + (i >> 8) * 13 + 5) & 0xFF for i in range(0x8000))
        self.regs = bytearray(64)
        self.regs[0:9] = bytes((0, 0, 0x30, 0x59, 0x23, 0x28, 0x02, 0x12, 0x26))
        if rtc == 0xD0:
            self.regs[0:7] = bytes((0x30, 0x59, 0x23, 0x02, 0x28, 0x12, 0x26))
        g = self.gpio
        g.dir[0], g.out[0] = SDA | SCL, SDA | SCL
        g.dir[1], g.out[1] = WP, WP
        self.eechip = Eeprom(self.ee, lambda: g.out[1] & WP, tail, self.twr)
        self.chips = [self.eechip, Clock(rtc, self.regs)]
        self.held = False
        self.mem.write32(self.syms.addr('g_mtx0'), LOCK)
        self.early = False                      # a routine that had to wait had already written to a port
        self.n = 0                              # cut points passed
        self.bus = 0                            # writes to a port
        self.cut = self.inject = None
        self.nested = False
        self.heap = HEAP
        self.times = []
        self.cpu.cycles = 10 * MS

    # -------------------------------------------------------------- the image's helpers
    def soft_delay(self, c):
        for _ in range(4 * (c.r[0] & 0xFFFF)):  # a cut point every quarter of a millisecond
            c.cycles += MS // 4
            self.point()
        return True

    def delay_loop(self, c):
        c.cycles += c.r[0] * (MS // 1000)
        return True

    def pend(self, c):
        err = 0
        to = c.r[2]
        self.lock_ok(c)
        self.point()
        if self.mem.read8(self.a('OSIntNesting')):
            err = 2                             # OS_ERR_PEND_ISR
        elif self.held:
            if not self.nested:
                raise RuntimeError('waits for a lock it holds itself')
            raise Blocked
        else:
            self.held = True
        self.mem.write8(to, err)
        return True

    def lock_ok(self, c):
        if c.r[0] != LOCK:
            raise RuntimeError('takes or gives back another lock than g_mtx0 (called from %05X)' % c.r[14])

    def post(self, c):
        self.lock_ok(c)
        c.r[0] = 2
        if not self.mem.read8(self.a('OSIntNesting')):
            self.held = False
            c.r[0] = 0
            keep = c.r[0]
            self.point()
            c.r[0] = keep
        return True

    def malloc(self, c):
        c.r[0] = self.heap                      # nested calls free in the opposite order
        self.heap += 0x100
        if self.heap > 0x10008000:
            raise RuntimeError('out of buffers')
        return True

    def free(self, c):
        self.heap -= 0x100
        return True

    def ret(self, c):
        c.stop = True
        c.r[14] = RET | 1
        return True

    # -------------------------------------------------------------- calls and cuts
    def call(self, name, *args):
        c = self.cpu
        for i, v in enumerate(args):
            c.r[i] = v
        c.r[14] = RET | 1
        c.r[15] = self.a(name)
        c.itstate = 0
        left = MAX_INSTR
        c.stop = False
        while not c.stop:
            left -= c.run(min(left, 100000))
            if left <= 0:
                raise RuntimeError('%s does not end' % name)
        c.stop = False
        return c.r[0]

    def point(self):
        """a place where the running routine can be interrupted"""
        if self.nested:
            return
        self.n += 1
        if self.cut is None:
            self.times.append(self.cpu.cycles)
        if self.n - 1 != self.cut:
            return
        c = self.cpu
        keep = list(c.r), c.n, c.z, c.c, c.v, c.q, c.itstate, c.irq_dirty, c.stop
        self.nested = True
        bus = self.bus
        c.r[13] = (c.r[13] - 0x80) & ~7
        try:
            self.inject()
        except Blocked:                         # taking the lock must be the first thing it does
            self.early |= self.bus != bus
        self.nested = False
        c.r[:], c.n, c.z, c.c, c.v, c.q, c.itstate, c.irq_dirty, c.stop = \
            keep[0], keep[1], keep[2], keep[3], keep[4], keep[5], keep[6], keep[7], keep[8]


# ------------------------------------------------------------------ the routines that meet
class Op:
    """run(rig) does it; check(rig, want_ee, want_regs) -> list of faults, and puts what it changes into want_*"""

    def __init__(self, name, buf):
        self.name, self.buf = name, buf


class Write(Op):
    def __init__(self, name, buf, addr, n, seed):
        super().__init__(name, buf)
        self.addr, self.data = addr, bytes((seed + 29 * i) & 0xFF for i in range(n))

    def run(self, rig):
        rig.mem.write_bytes(self.buf, self.data)
        self.r = rig.call('Eeprom_Write', self.buf, self.addr, len(self.data)) & 0xFF

    def want(self, ee, regs):
        ee[self.addr:self.addr + len(self.data)] = self.data

    def faults(self, before, regs):
        return ['write reported as failed'] if self.r else []


class Read(Op):
    def __init__(self, name, buf, addr, n):
        super().__init__(name, buf)
        self.addr, self.n = addr, n

    def run(self, rig):
        rig.mem.write_bytes(self.buf, bytes(self.n))
        self.r = rig.call('Eeprom_ReadRaw', self.buf, self.addr, self.n) & 0xFF
        self.got = rig.mem.read_bytes(self.buf, self.n)

    def want(self, ee, regs):
        pass

    def faults(self, before, regs):
        if self.r:
            return ['read reported as failed']
        if self.got == bytes(before[self.addr:self.addr + self.n]):
            return []
        return ['read: all FF, reported as good' if set(self.got) == {0xFF} else 'read: wrong bytes, reported as good']


class Fill(Op):
    def __init__(self, name, buf, addr, n):
        super().__init__(name, buf)
        self.addr, self.n = addr, n

    def run(self, rig):
        self.r = rig.call('Eeprom_Fill', self.addr, self.n, 0) & 0xFF

    def want(self, ee, regs):
        ee[self.addr:self.addr + self.n] = bytes(self.n)

    def faults(self, before, regs):
        return ['fill reported as failed'] if self.r else []


class Midnight(Op):
    """the TIMER3 interrupt's SoftClock_Tick at 23:59:59: up to CE 4.2 it saves three totals there; an image whose
    interrupt leaves the bus alone has nothing to cut with (Rig.bus counts the accesses)"""
    TOTALS = (('PvEnergyTotalBase_Save', 'g_pvEnergyTotal', 0x193, 0x00012345),
              ('EnergyTotalBBase_Save', 'g_energyTotalB', 0x19F, 0x0A1B2C3D),
              ('EnergyTotalCBase_Save', 'g_energyTotalC', 0x1A7, 0x00FEDCBA))

    def __init__(self):
        super().__init__('midnight interrupt (3 totals)', 0)

    def run(self, rig):
        nest, addr, w8 = rig.a('OSIntNesting'), rig.syms.addr, rig.mem.write8
        for _, var, _, v in self.TOTALS:
            rig.mem.write32(addr(var), v)
        for i, v in enumerate((0x59, 0x59, 0x23, 1, 0x28, 0x12, 0x26)):
            w8(addr('g_clockBcd') + i, v)
        w8(addr('g_stateFlags'), 0xFF)          # the divider's last step (b0); b1: a tick
        w8(addr('g_stateFlags') + 1, 0xFF)
        bus = rig.bus
        w8(nest, 1)
        rig.call('SoftClock_Tick')
        w8(nest, 0)
        if rig.mem.read8(addr('g_clockBcd') + 2) or rig.mem.read32(addr('g_energyTotalCBase')) != self.TOTALS[2][3]:
            raise RuntimeError('SoftClock_Tick did not reach midnight')
        self.saved = rig.bus != bus

    def want(self, ee, regs):
        if not self.saved:
            return
        for _, _, at, v in self.TOTALS:
            for k in (0, MIRROR):
                ee[at + k:at + k + 4] = v.to_bytes(4, 'little')

    def faults(self, before, regs):
        return []


class ClockRead(Op):
    def __init__(self, chip, buf):
        super().__init__('clock read, %s' % ('PCF8563' if chip == 0xA2 else 'DS1307'), buf)
        self.chip = chip

    def run(self, rig):
        rig.mem.write_bytes(self.buf, bytes(8))
        if self.chip == 0xA2:
            rig.call('Pcf8563_ReadTime', self.buf)
        else:
            rig.call('Rtc_ReadRegs', self.buf, 0, 7)
        self.got = rig.mem.read_bytes(self.buf, 7)

    def want(self, ee, regs):
        pass

    def faults(self, before, regs):
        if self.chip == 0xA2:
            sec, mi, hr, day, wday, mon, yr = regs[2:9]
            want = bytes((sec, mi, hr, wday, day, mon, yr))
        else:
            want = bytes(regs[0:7])
        if self.got == want:
            return []
        t = self.got

        def bad(v, lo, hi):
            return v & 15 > 9 or not lo <= v <= hi
        ok = not (bad(t[0], 0, 0x59) or bad(t[1], 0, 0x59) or bad(t[2], 0, 0x23) or bad(t[4], 1, 0x31)
                  or bad(t[5], 1, 0x12) or bad(t[6], 0, 0x99))
        return ['clock: wrong but possible time' if ok else 'clock: impossible time (noticed)']


class ClockWrite(Op):
    def __init__(self, chip, buf):
        super().__init__('clock write, %s' % ('PCF8563' if chip == 0xA2 else 'DS1307'), buf)
        self.chip = chip

    def run(self, rig):
        if self.chip == 0xA2:
            rig.call('Rtc_WriteReg', 0x17, 4)
        else:
            rig.mem.write_bytes(self.buf, bytes((0x11, 0x22, 0x13, 0x04, 0x25, 0x06, 0x27)))
            rig.call('Rtc_WriteRegs', self.buf, 0, 7)

    def want(self, ee, regs):
        if self.chip == 0xA2:
            regs[4] = 0x17
        else:
            regs[0:7] = bytes((0x11, 0x22, 0x13, 0x04, 0x25, 0x06, 0x27))

    def faults(self, before, regs):
        return []


def one(rig, first, second, cut, tail, rtc):
    """-> (set of faults, cut points passed, was the second one run)"""
    rig.reset(tail, rtc)
    before, regs0 = bytes(rig.ee), bytes(rig.regs)
    rig.cpu.r[13] = STACK
    done = []

    def inject():
        second.run(rig)
        done.append(1)
    rig.cut, rig.inject = cut, inject
    first.run(rig)
    want_ee, want_regs = bytearray(before), bytearray(regs0)
    first.want(want_ee, want_regs)
    faults = ['first: ' + f for f in first.faults(before, regs0)]
    if done:
        second.want(want_ee, want_regs)
        faults += ['second: ' + f for f in second.faults(before, regs0)]
    if rig.early:
        faults.append('second: writes to a port before it has the lock')
    diff = [i for i in range(0x8000) if rig.ee[i] != want_ee[i]] if rig.ee != want_ee else []
    if diff:
        own = {i for op in (first, second) for i in range(getattr(op, 'addr', 0), getattr(op, 'addr', 0)
                                                          + (getattr(op, 'n', 0) or len(getattr(op, 'data', b''))))}
        own |= {at + k + i for _, _, at, _ in Midnight.TOTALS for k in (0, MIRROR) for i in range(4)}
        out = [i for i in diff if i not in own]
        faults.append('EEPROM: FOREIGN bytes changed' if out else 'EEPROM: own bytes wrong')
    if rig.regs != want_regs:
        faults.append('clock chip: registers wrong')
    return faults, rig.n, bool(done)


def table():
    b1, b2 = BUF, BUF + 0x100
    victims = [Write('EEPROM write, 8 bytes', b1, 0x1320, 8, 0x31), Write('EEPROM write over a page end', b1, 0x13F9, 14, 0x52),
               Read('EEPROM read, 8 bytes', b1, 0x1320, 8), Fill('EEPROM fill, 65 bytes', b1, 0x1440, 65)]
    clocks = [(0xA2, ClockRead(0xA2, b1)), (0xA2, ClockWrite(0xA2, b1)),
              (0xD0, ClockRead(0xD0, b1)), (0xD0, ClockWrite(0xD0, b1))]
    pairs = [(v, Midnight(), 0xA2) for v in victims] + [(c, Midnight(), t) for t, c in clocks]
    pairs += [(v, w, 0xA2) for v in victims for w in (Read('EEPROM read', b2, 0x1500, 8),
                                                      Write('EEPROM write', b2, 0x1500, 8, 0x77),
                                                      Fill('EEPROM fill', b2, 0x1500, 8))]
    pairs += [(v, c, t) for v in victims for t, c in ((0xA2, ClockRead(0xA2, b2)), (0xA2, ClockWrite(0xA2, b2)),
                                                      (0xD0, ClockRead(0xD0, b2)), (0xD0, ClockWrite(0xD0, b2)))]
    pairs += [(c, w, t) for t, c in clocks for w in (Read('EEPROM read', b2, 0x1500, 8),
                                                     Write('EEPROM write', b2, 0x1500, 8, 0x77))]
    return pairs


def part(job):
    """every `step`-th cut of one pair, from `k` on -> (index, cuts, time, the weights where the second one ran,
    [(fault, cut, weight, rule)]); rule: True = a STOP inside a byte stores the bytes before it"""
    image, twr, index, k, step, end = job
    first, second, rtc = table()[index]
    rig = Rig(image, twr)
    faults, total, _ = one(rig, first, second, None, False, rtc)
    if faults:
        raise RuntimeError('%s <- %s: wrong without a cut: %s' % (first.name, second.name, faults))
    # a cut stands for the time since the point before it: nothing on the lines changes in between
    t = [10 * MS] + rig.times
    found, ran = [], []
    for cut in range(k, total, step):
        if time.time() > end:
            raise RuntimeError('time limit: not finished')
        w = t[cut + 1] - t[cut]
        faults, _, done = one(rig, first, second, cut, False, rtc)
        if done:
            ran.append(w)
        found += [(f, cut, w, False) for f in faults]
        if rig.eechip.split:
            faults, _, _ = one(rig, first, second, cut, True, rtc)
        found += [(f, cut, w, True) for f in faults]
    return index, total, t[-1] - t[0], ran, found


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('image', nargs='?', default=os.path.join(HERE, '..', 'gcc', 'build', 'Og', 'islands', 'ARM.bin'))
    ap.add_argument('--only', default='', help='only pairs with this text in their names')
    ap.add_argument('--twr', type=float, default=4.5, help="the EEPROM's own write time in ms (the firmware waits 5)")
    ap.add_argument('-j', type=int, default=max(1, (os.cpu_count() or 4) - 2), help='processes (all processors but two)')
    ap.add_argument('-v', action='store_true', help='some cut points of every fault')
    o = ap.parse_args()
    t0 = time.time()
    pairs = table()
    pick = [i for i, (a, b, _) in enumerate(pairs) if o.only.lower() in ('%s  <-  %s' % (a.name, b.name)).lower()]
    jobs = [(o.image, o.twr, i, k, 4, t0 + WALL) for i in pick for k in range(4)]
    got = {}
    with multiprocessing.Pool(o.j) as pool:
        for index, total, span, ran, found in pool.imap_unordered(part, jobs):
            g = got.setdefault(index, [total, span, [], []])
            g[2] += ran
            g[3] += found
    print('per cent: the share of the first routine\'s time in which the second one does this, if it comes in')
    damaged = 0
    for i in pick:
        total, span, ran, found = got[i]
        print('%s  <-  %s: %d cuts, the second ran at %d of them, %.0f %% of %.1f ms' % (
            pairs[i][0].name, pairs[i][1].name, total, len(ran), 100 * sum(ran) / span, span / MS))
        damaged += bool(found)
        for f in sorted({x[0] for x in found}):
            s = [100 * sum(w for g, _, w, rule in found if g == f and rule == q) / span for q in (False, True)]
            cuts = sorted({c for g, c, _, _ in found if g == f})
            other = '   (%.1f or %.1f %%, by the rule for a STOP inside a byte)' % tuple(s) if abs(s[0] - s[1]) >= 0.05 else ''
            print('    %5.1f %%  %5d cuts  %s%s%s' % (max(s), len(cuts), f, other, '  ' + str(cuts[:10]) if o.v else ''))
    print('%d of %d pairs with a fault; %.0f s' % (damaged, len(pick), time.time() - t0))
    return 1 if damaged else 0


if __name__ == '__main__':
    multiprocessing.freeze_support()
    sys.exit(main())
