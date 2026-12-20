# SPDX-License-Identifier: 0BSD
"""Does the emulator's fast execution (emulator/emu/blocks.py) do the same as its plain interpreter?

  python firmware/tools/lockstep.py <image.bin> [--fuzz PROGRAMS] [--seed N]

Every other test relies on it, so it is compared, not trusted. Group "lockstep" of releasetest.py runs:
1. machines: two emulated inverters with the same image and keys, one with the plain interpreter and
   the slices of old; registers, flags, masks and cycles are compared at every stop, RAM, screen and
   EEPROM at intervals. Once with normal slices, once with slices of random length.
2. fuzz: random programs (arithmetic, memory, IT blocks, branches, stack, calls, peripheral accesses
   that end the slice in the middle of a block) on two bare CPUs. Also calls with BX LR / POP {pc}
   returns (taken in an IT block too), a branch as the last instruction of an IT block, TBB / TBH,
   LDR pc from a table, MSR / MRS BASEPRI, SVC with a handler, and RAM / peripheral addresses loaded
   as constants. Every one of these forms must run in enough programs (coverage), and a deliberately
   wrong translation must be found (mutation): the comparison is not empty.
"""
import hashlib
import os
import random
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "emulator"))
from emu.blocks import BlockCpu              # noqa: E402
from emu.cpu import Cpu, CpuFault            # noqa: E402
from emu.memory import Memory                # noqa: E402

FIELDS = ("r", "n", "z", "c", "v", "q", "itstate", "ipsr", "primask", "basepri", "faultmask", "control", "msp", "psp", "cycles", "active",
          "irq_dirty", "stop")


def cpu_state(c):
    return tuple(tuple(getattr(c, f)) if f in ("r", "active") else int(getattr(c, f)) for f in FIELDS)


def difference(a, b):
    out = []
    for f, x, y in zip(FIELDS, cpu_state(a), cpu_state(b)):
        if f == "r":
            out += ["r%d %x/%x" % (i, p, q) for i, (p, q) in enumerate(zip(x, y)) if p != q]
        elif x != y:
            out.append("%s %s/%s" % (f, x, y))
    return ", ".join(out)


# ------------------------------------------------------------------------------------- two inverters
def machines(make, secs, events, slices=None, hot=None):
    """make(blocks) -> Machine. events: [(second, key)]. slices: a Random for slices of random length.
    hot: BlockCpu.hot for this run (0: everything translated at once). Returns '' or what differs."""
    old = BlockCpu.hot
    if hot is not None:
        BlockCpu.hot = hot
    try:
        return _machines(make, secs, events, slices)
    finally:
        BlockCpu.hot = old


def _machines(make, secs, events, slices):
    from emu.machine import CCLK
    a, b = make(False), make(True)
    b.rtc.t0 = a.rtc.t0
    b.sqw.last, b.sqw.off = a.sqw.last, a.sqw.off               # the 1 Hz edges from the same start

    def data(m):
        return hashlib.sha256(bytes(m.mem.ram1) + bytes(m.mem.ram2) + bytes(m.lcd.ram) + bytes(m.eeprom.data)).digest()
    end = int(secs * CCLK)
    events = list(events)
    n = 0
    while a.cpu.cycles < end:
        while events and a.cpu.cycles >= events[0][0] * CCLK:
            k = events.pop(0)[1]
            a.click(k)
            b.click(k)
        if slices:
            k = slices.choice((1, 2, 3, 5, 7, 11, 19, 37, 20000))
            done = a.step_chunk(k), b.step_chunk(k)
        else:
            nb, na = b.step_chunk(until=end), 0
            while a.cpu.cycles < b.cpu.cycles:
                na += a.step_chunk()
            done = na, nb
        n += 1
        # irq_dirty is left out: the plain one stops more often
        d = "" if done[0] == done[1] and cpu_state(a.cpu)[:-2] == cpu_state(b.cpu)[:-2] else "instructions %d/%d %s" % (done + (difference(a.cpu, b.cpu),))
        if not d and (a.reboots != b.reboots or n % 2000 == 0 and data(a) != data(b)):
            d = "RAM, screen, EEPROM or restarts"
        if d:
            return "stop %d, %.4f s, at %08x: %s" % (n, a.cpu.cycles / CCLK, a.cpu.last_pc, d)
    return "" if data(a) == data(b) else "RAM, screen or EEPROM at the end"


# ------------------------------------------------------------------------------------------ fuzzing
BASE, SIZE, SP, IO = 0x18000, 0x400, 0x10004000, 0x40000000
VTOR = 0x10000                                                       # vector table of the fuzz CPUs (SVC)
FORMS = ("call bx", "call pop", "it branch", "tbb", "ldr pc", "basepri", "svc", "const addr")
_MARKS = {}                                                          # the marks of the program that runs (mutation)


class Io:
    """a peripheral whose reads depend on the history; every third access ends the slice"""
    base, size = IO, 0x4000

    def __init__(self, cpu):
        self.cpu, self.k, self.seen = cpu, 0, []

    def _hit(self):
        self.k += 1
        if self.k % 3 == 0:
            self.cpu.irq_dirty = True

    def read(self, off, size):
        self._hit()
        self.seen.append((self.cpu.cycles, off, size))
        return (self.k * 0x9E3779B1 + off) & (1 << 8 * size) - 1

    def write(self, off, v, size):
        self._hit()
        self.seen.append((self.cpu.cycles, off, v, size))


def mov32(rd, v):
    """MOVW + MOVT rd, v"""
    out = []
    for h1, x in ((0xF240, v & 0xFFFF), (0xF2C0, v >> 16 & 0xFFFF)):
        out += [h1 | (x >> 1 & 0x400) | x >> 12, (x >> 8 & 7) << 12 | rd << 8 | x & 0xFF]
    return out


def program(rnd):
    """(halfwords of a random program, the SVC handler's address, {form: addresses of its instructions})"""
    R = rnd.randrange
    out = []
    marks = {f: [] for f in FORMS}

    def simple(k=None):
        k = R(20) if k is None else k
        lo = R(0x10000)
        if k < 3:
            return [lo & 0x1FFF]                                     # shifts by a constant, add / subtract
        if k < 4:
            return [0x1800 | lo & 0x07FF]
        if k < 6:
            return [0x2000 | lo & 0x1FFF]                            # move, compare, add, subtract 8 bits
        if k < 9:
            return [0x4000 | lo & 0x03FF]                            # register arithmetic
        if k < 10:
            return [0x4400 | R(3) << 8 | (lo & 0x3F) | R(2) << 7 | R(2) << 6] if R(3) else [0x4600 | R(64)]
        if k < 11:
            return [0x4800 | lo & 0x0707]                            # literal
        if k < 12:
            return [0xB200 | lo & 0xFF] if R(2) else [0xBA00 | R(64)]
        n = 4 + R(4)                                                 # r4..r7 hold addresses
        if k < 15:
            return [(0x6000 + 0x800 * R(6)) | (lo & 0x07C0) | n << 3 | R(4)]
        if k < 16:                                                   # modified immediate / shifted register, with and without S
            op = rnd.choice((0, 1, 2, 3, 4, 8, 10, 11, 13, 14))
            h1 = (0xF000 | R(2) << 10 if R(2) else 0xEA00) | op << 5 | R(2) << 4 | R(13)
            return [h1, (lo & 0x70FF if h1 < 0xF000 and not 0 else lo & 0x70FF) & ~(0xF if h1 < 0xF000 else 0) | R(4) << 8 | (R(8) if h1 < 0xF000 else 0)]
        if k < 17:                                                   # 32-bit load / store: offset 12 bits, or 8 bits with write-back
            size, ld = R(3), R(2)
            sg = 0x100 if ld and size < 2 and R(2) else 0
            if R(2):
                return [0xF880 | sg | size << 5 | ld << 4 | n, R(4) << 12 | R(64)]
            return [0xF800 | sg | size << 5 | ld << 4 | n, R(4) << 12 | 0x800 | rnd.choice((4, 6, 1, 3, 5, 7)) << 8 | R(16)]
        if k < 18:                                                   # multiply, long multiply, divide, bit field
            return rnd.choice(([0xFB00 | R(4), rnd.choice((0xF000, 0x0000, 0x1000)) | R(4) << 8 | R(2) << 4 | R(4)],
                               [0xFBA0 | R(4), R(2) << 12 | (2 + R(2)) << 8 | R(4)], [0xFBB0 | R(4), 0xF0F0 | R(4) << 8 | R(4)],
                               [0xF3C0 | R(4), R(8) << 12 | R(4) << 8 | R(4) << 6 | R(20)],
                               [0xF240 | R(16), lo & 0x70FF | R(4) << 8], [0xF2C0 | R(16), lo & 0x70FF | R(4) << 8]))
        if k < 19:
            return [0xB400 | 1 + R(15)] if R(2) else [0xB080 | R(8)]
        return [0xBC00 | 1 + R(15)] if R(2) else [0xB000 | R(8)]
    def low():
        return simple(R(9))                                          # one 16-bit low-register instruction, no memory

    def call(form, sub):
        """BL to sub, B over it"""
        a = BASE + 2 * len(out) + 6
        marks[form] += [a + 2 * (len(sub) - 1)] + [a + 2 * i for i, h in enumerate(sub) if h & 0xFF00 == 0xBF00]
        return [0xF000, 0xF801, 0xE000 | len(sub) - 1] + sub

    def special():
        j = R(8)
        here = BASE + 2 * len(out)
        if j == 0:                                                   # returns with BX LR, also from an IT block
            body = sum((low() for _ in range(R(3))), [])
            if R(2):
                body += [0xBF08 | R(14) << 4, 0x4770]
            return call("call bx", body + [0x4770])
        if j == 1:                                                   # PUSH {..., lr} / POP {..., pc}, also from an IT block
            regs = R(16) << 4 & 0xF0
            body = sum((low() for _ in range(R(3))), [])
            if R(2):
                body += [0xBF08 | R(14) << 4, 0xBD00 | regs]
            return call("call pop", [0xB500 | regs] + body + [0xBD00 | regs])
        if j == 2:                                                   # a branch as the last instruction of an IT block
            marks["it branch"].append(here)
            return [0xBF08 | R(14) << 4, 0xE000 | R(4)]
        if j == 3:                                                   # TBB / TBH [pc, rm] with an index 0..3
            h, rm, i = R(2), R(4), R(4)
            tab = [(4 if h else 2) + k for k in range(4)]
            words = tab if h else [tab[0] | tab[1] << 8, tab[2] | tab[3] << 8]
            marks["tbb"].append(here + 2)
            return [0x2000 | rm << 8 | i, 0xE8DF, 0xF000 | h << 4 | rm] + words + [low()[0] for _ in range(4)]
        if j == 4:                                                   # LDR pc, [r1, r2, LSL #2]: a jump table in flash
            pad = [0xBF00] if (here + 14) & 2 else []
            tbl = here + 14 + 2 * len(pad)
            cases = [tbl + 8, tbl + 10]
            marks["ldr pc"].append(here + 10)
            return (mov32(1, tbl) + [0x2200 | R(2), 0xF851, 0xF022] + pad
                    + [x for c in cases for x in ((c | 1) & 0xFFFF, (c | 1) >> 16)] + [low()[0], low()[0]])
        if j == 5:                                                   # MSR BASEPRI / BASEPRI_MAX, MRS BASEPRI
            marks["basepri"].append(here + 2)
            return [0x2300 | rnd.choice((0, 8, 0x10, 0x80, 0xF8)), 0xF383, 0x8811 + R(2), 0xF3EF, 0x8011 | R(4) << 8]
        if j == 6:                                                   # SVC: the handler at the end of the program
            marks["svc"].append(here)
            return [0xDF00 | R(256)]
        n = 4 + R(4)                                                 # a RAM or peripheral address as a constant, then an access
        marks["const addr"].append(here + 8)
        v = rnd.choice((0x10001000, 0x10007F00, 0x2007C100, 0x20083F00, IO + 4 * R(16)))
        return mov32(n, v) + [(0x6000 + 0x800 * R(6)) | R(8) << 6 | n << 3 | R(4)]
    while len(out) < 60:
        k = R(14)
        if k >= 12:
            out += special()
        elif k < 8:
            out += simple()
        elif k < 10:                                                 # IT block of 1 to 4
            ins = [simple() for _ in range(1 + R(4))]
            cc = R(14)
            mask = 1 << (4 - len(ins))
            for i in range(1, len(ins)):
                mask |= (R(2)) << (4 - i)
            out += [0xBF00 | cc << 4 | mask & 0xF] + sum(ins, [])
        elif k == 10:                                                # conditional branch, compare with zero
            out += [0xD000 | R(14) << 8 | 1 + R(6)] if R(2) else [0xB100 | R(2) << 11 | R(6) << 3 | R(4)]
        else:
            out += rnd.choice(([0xB672], [0xB662], [0xF000, 0xF800 | 1 + R(4)], [0xE000 | R(5)], [0xF3EF, 0x8000 | R(4) << 8]))
    out += [0xBF00] * 10 + [0xE000 | (-(len(out) + 12)) & 0x7FF]          # and again from the start
    handler = BASE + 2 * len(out)                                    # SVC: a few instructions, return
    out += sum((low() for _ in range(R(3))), []) + [0x4770]
    return out, handler, marks


def fuzz(programs, seed, wall=60, cov=None, hot=0):
    """Returns (programs run, instructions, '' or what differs). cov: a dict, {form: programs in which
    an instruction of it ran}. hot: BlockCpu.hot; 0 = every block translated at once (the programs are
    short, and with the default threshold the fast CPU would mostly run them one instruction at a
    time); 2: the first round of a loop one instruction at a time, then translated (the hand-over)."""
    old = BlockCpu.hot
    BlockCpu.hot = hot
    try:
        return _fuzz(programs, seed, wall, cov)
    finally:
        BlockCpu.hot = old


def _fuzz(programs, seed, wall, cov):
    from emu import blocks
    t0 = time.time()
    total = 0
    for p in range(programs):
        if time.time() - t0 > wall:
            return p, total, ""
        blocks._CODE.clear()                                         # one program's blocks are never seen again
        rnd = random.Random(seed * 1000003 + p)
        code, handler, marks = program(rnd)
        _MARKS.clear()
        _MARKS.update(marks)
        regs = [rnd.choice((0, 1, 0x80000000, 0xFFFFFFFF, rnd.getrandbits(32))) for _ in range(4)]
        regs += [rnd.choice((0x10001000, 0x10007FF0, 0x2007C100, 0x20083FF8, IO + 0x10, BASE, 0x1FFF0)) + rnd.randrange(4) * rnd.randrange(2) for _ in range(4)]
        regs += [rnd.getrandbits(32) for _ in range(5)] + [SP, BASE | 1, BASE]
        counts = [rnd.choice((1, 2, 3, 5, 9, 17, 40, 200)) for _ in range(12)]
        fill = rnd.randbytes(0x100)
        cpus = []
        for cls in (Cpu, BlockCpu):
            mem = Memory()
            c = cls(mem)
            mem.load(b"".join(h.to_bytes(2, "little") for h in code), BASE)
            mem.load((handler | 1).to_bytes(4, "little"), VTOR + 4 * 11)
            c.vtor = VTOR
            for a in range(0, 0x8000, 0x100):
                mem.ram1[a:a + 0x100] = fill
                mem.ram2[a:a + 0x100] = fill
            mem.map(Io(c))
            c.r[:] = regs
            c.msp = SP
            cpus.append(c)
        a, b = cpus
        for i, k in enumerate(counts):
            res = []
            for c in cpus:
                try:
                    res.append(c.run(k))
                except CpuFault as e:
                    res.append(str(e))
            da, db = a.mem.devs[IO >> 14].seen, b.mem.devs[IO >> 14].seen
            if res[0] != res[1] or cpu_state(a) != cpu_state(b) or a.mem.ram1 != b.mem.ram1 or a.mem.ram2 != b.mem.ram2 or da != db:
                return p, total, "seed %d program %d run %d (%d instructions): result %s/%s %s%s\n   code %s" % (
                    seed, p, i, k, res[0], res[1], difference(a, b), "" if da == db else ", peripheral accesses", " ".join("%04x" % h for h in code))
            if isinstance(res[0], str):
                break
            total += res[0]
        if cov is not None:
            for f, adrs in marks.items():
                cov[f] = cov.get(f, 0) + any(x in a.cache for x in adrs)   # the interpreter decodes what it runs
    return programs, total, ""


_CLEAN = {}


def mutation(form, programs=200, seed=5):
    """Does the fuzz notice a wrong translation of a form? Every translated block that holds an
    instruction of it leaves r0 one too high. True when the same programs run unchanged are the same
    and the changed ones differ: the form ran translated, and what it did is compared."""
    from emu import blocks
    if (programs, seed) not in _CLEAN:
        n, _, d = fuzz(programs, seed, 120)
        _CLEAN[programs, seed] = n == programs and not d
    if not _CLEAN[programs, seed]:
        return False
    orig = blocks.translate

    def bad(cpu, pc):
        fn, k, seen = orig(cpu, pc)
        if fn is None or not seen & set(_MARKS.get(form, ())):
            return fn, k, seen

        def wrong():
            v = fn()
            cpu.r[0] = cpu.r[0] + 1 & 0xFFFFFFFF
            return v
        return wrong, k, seen
    blocks.translate = bad
    try:
        return bool(fuzz(programs, seed, 120)[2])
    finally:
        blocks.translate = orig


def main():
    av = sys.argv[1:]
    opt = {"--fuzz": 3000, "--seed": 1}
    for o in opt:
        if o in av:
            i = av.index(o)
            opt[o] = int(av[i + 1])
            del av[i:i + 2]
    cov = {}
    n, ins, d = fuzz(opt["--fuzz"], opt["--seed"], 500, cov)
    print("fuzz: %d programs, %d instructions: %s" % (n, ins, d or "the same"))
    print("coverage (programs in which the form ran): " + ", ".join("%s %d" % (f, cov.get(f, 0)) for f in FORMS))
    n2, _, d2 = fuzz(200, opt["--seed"] + 1, 120, hot=2)
    print("fuzz with translation after 2 starts: %d programs: %s" % (n2, d2 or "the same"))
    d = d or d2
    missed = [f for f in FORMS if not mutation(f)]
    print("mutation (a wrong translation of each form): %s" % ("all found" if not missed else "NOT FOUND: " + ", ".join(missed)))
    if d or missed:
        return 1
    if av:
        import releasetest as rt
        rt.lockstep(av[0])
        rt.cleanup()
        return rt.failed
    return 0


if __name__ == "__main__":
    sys.exit(main())
