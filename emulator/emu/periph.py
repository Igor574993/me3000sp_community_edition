# SPDX-License-Identifier: 0BSD
"""LPC17xx peripheral models: system control, GPIO, UART, CAN, timers, ADC, SSP and the Cortex-M
system control space (NVIC, SCB, SysTick).

Every device has base/size and read(off, size)/write(off, value, size). Devices with timed
behaviour implement next_event() -> absolute cycle or None, and tick(now).
"""
from collections import deque

CCLK = 96_000_000       # core clock of the board: OS_CPU_StartWithSysTick scales the 100 MHz
                        # SysTick calibration value by 96/100, and the timers use PR = 23999
                        # for 1 ms at PCLK = CCLK / 4 = 24 MHz


def _merge(old, off, v, size):
    """Merge a sub-word write into a 32-bit register."""
    if size == 4:
        return v & 0xFFFFFFFF
    sh = (off & 3) * 8
    m = ((1 << (size * 8)) - 1) << sh
    return (old & ~m) | ((v << sh) & m)


def _extract(v, off, size):
    if size == 4:
        return v
    return (v >> ((off & 3) * 8)) & ((1 << (size * 8)) - 1)


class Device:
    name = 'dev'
    irq = None

    def __init__(self, base, size=0x4000, name=None):
        self.base = base
        self.size = size
        if name:
            self.name = name
        self.regs = {}

    def read(self, off, size):
        return _extract(self.read_reg(off & ~3), off, size)

    def write(self, off, v, size):
        o = off & ~3
        self.write_reg(o, _merge(self.regs.get(o, 0), off, v, size) if size != 4 else v)

    def read_reg(self, o):
        return self.regs.get(o, 0)

    def write_reg(self, o, v):
        self.regs[o] = v

    def next_event(self):
        return None

    def tick(self, now):
        pass

    def irq_level(self):
        return False


# ---------------------------------------------------------------------------------- SYSCON
class SysCon(Device):
    name = 'SYSCON'

    def __init__(self):
        super().__init__(0x400FC000)
        self.regs[0x180] = 0x1          # RSID: power-on reset
        self.regs[0xC4] = 0x042887DE    # PCONP reset value

    def read_reg(self, o):
        r = self.regs
        if o == 0x88:     # PLL0STAT: MSEL/NSEL, enable/connect, locked
            con = r.get(0x80, 0)
            return (r.get(0x84, 0) & 0xFF7FFF) | ((con & 3) << 24) | (1 << 26)
        if o == 0xA8:     # PLL1STAT
            con = r.get(0xA0, 0)
            return (r.get(0xA4, 0) & 0x7F) | ((con & 3) << 8) | (1 << 10)
        if o == 0x1A0:    # SCS: main oscillator ready
            return r.get(0x1A0, 0) | (1 << 6)
        return r.get(o, 0)

    def write_reg(self, o, v):
        if o == 0x180:    # RSID: write 1 to clear
            self.regs[o] = self.regs.get(o, 0) & ~v
            return
        if o == 0x140:    # EXTINT: write 1 to clear
            self.regs[o] = self.regs.get(o, 0) & ~v
            return
        self.regs[o] = v

    def pclk(self, periph_bit):
        """periph_bit = bit position pair index in PCLKSEL0/1 (0..31)."""
        if periph_bit < 16:
            sel = (self.regs.get(0x1A8, 0) >> (periph_bit * 2)) & 3
        else:
            sel = (self.regs.get(0x1AC, 0) >> ((periph_bit - 16) * 2)) & 3
        return CCLK // {0: 4, 1: 1, 2: 2, 3: 8}[sel]


# PCLKSEL index of each peripheral (PCLKSEL0: 0..15, PCLKSEL1: 16..31)
PCLK_TIMER0, PCLK_TIMER1, PCLK_UART0, PCLK_UART1 = 1, 2, 3, 4
PCLK_TIMER2, PCLK_TIMER3, PCLK_UART2, PCLK_UART3 = 22, 23, 24, 25


# ---------------------------------------------------------------------------------- GPIO
class Gpio(Device):
    """5 ports x 0x20: FIODIR, FIOMASK (+0x10), FIOPIN (+0x14), FIOSET (+0x18), FIOCLR (+0x1C)."""
    name = 'GPIO'

    def __init__(self):
        super().__init__(0x2009C000)
        self.dir = [0] * 5
        self.mask = [0] * 5
        self.out = [0] * 5
        self.ext = [0] * 5          # externally driven input levels
        self.listeners = []         # fn(port, old_out, new_out)

    def pin(self, port, bit):
        return (self.value(port) >> bit) & 1

    def value(self, port):
        d = self.dir[port]
        return (self.out[port] & d) | (self.ext[port] & ~d & 0xFFFFFFFF)

    def set_input(self, port, bit, level):
        if level:
            self.ext[port] |= 1 << bit
        else:
            self.ext[port] &= ~(1 << bit)

    def _set_out(self, port, new):
        old = self.out[port]
        self.out[port] = new & 0xFFFFFFFF
        if old != new:
            for fn in self.listeners:
                fn(port, old, new)

    def read(self, off, size):
        port = off >> 5
        reg = (off & 0x1F) & ~3
        if port >= 5:
            return 0
        if reg == 0:
            v = self.dir[port]
        elif reg == 0x10:
            v = self.mask[port]
        elif reg in (0x14, 0x18):
            v = self.value(port) & ~self.mask[port] if reg == 0x14 else self.out[port]
        else:
            v = 0
        return _extract(v, off, size)

    def write(self, off, v, size):
        port = off >> 5
        reg = (off & 0x1F) & ~3
        if port >= 5:
            return
        sh = (off & 3) * 8
        bits = ((v << sh) & (((1 << (size * 8)) - 1) << sh)) if size != 4 else v
        m = ~self.mask[port]
        if reg == 0:
            self.dir[port] = _merge(self.dir[port], off, v, size)
        elif reg == 0x10:
            self.mask[port] = _merge(self.mask[port], off, v, size)
        elif reg == 0x14:
            wm = (((1 << (size * 8)) - 1) << sh) if size != 4 else 0xFFFFFFFF
            wm &= m
            self._set_out(port, (self.out[port] & ~wm) | (bits & wm))
        elif reg == 0x18:
            self._set_out(port, self.out[port] | (bits & m))
        elif reg == 0x1C:
            self._set_out(port, self.out[port] & ~(bits & m))


# ---------------------------------------------------------------------------------- UART
class Uart(Device):
    """16550-style LPC17xx UART. TX is instant (byte handed to the peer at once); RX bytes are
    delivered one at a time, each after the previous one was read and one character time has
    passed, so every byte gives the firmware one RDA interrupt (the internal-link code counts a
    semaphore post per byte)."""

    def __init__(self, base, irq, pclk_idx, name, syscon, clock):
        super().__init__(base)
        self.irq = irq
        self.name = name
        self.syscon = syscon
        self.clock = clock          # callable -> current cycle
        self.pclk_idx = pclk_idx
        self.dll = 1
        self.dlm = 0
        self.ier = 0
        self.lcr = 0x03
        self.fcr = 0
        self.fdr = 0x10
        self.scr = 0
        self.rbr = deque()
        self.pending = deque()      # bytes waiting to arrive
        self.next_rx = 0
        self.thre_pending = False
        self.on_tx = None
        self.tx_count = 0
        self.rx_count = 0

    def char_cycles(self):
        dl = (self.dlm << 8) | self.dll
        if dl == 0:
            dl = 1
        mul = self.fdr >> 4
        div = self.fdr & 0xF
        if mul == 0:
            mul = 1
        baud = self.syscon.pclk(self.pclk_idx) / (16.0 * dl) * (mul / (mul + div))
        if baud <= 0:
            baud = 9600
        return int(10 * CCLK / baud)

    def baud(self):
        return int(10 * CCLK / self.char_cycles())

    def feed(self, data, delay_cycles=0):
        """Queue bytes from the attached device."""
        now = self.clock()
        if not self.pending and not self.rbr:
            self.next_rx = max(self.next_rx, now + max(delay_cycles, self.char_cycles()))
        self.pending.extend(data)

    def next_event(self):
        if self.pending and not self.rbr:
            return self.next_rx
        return None

    def tick(self, now):
        if self.pending and not self.rbr and now >= self.next_rx:
            self.rbr.append(self.pending.popleft())
            self.rx_count += 1
            self.next_rx = now + self.char_cycles()

    def iir(self):
        if (self.ier & 1) and self.rbr:
            return 0x04
        if (self.ier & 2) and self.thre_pending:
            return 0x02
        return 0x01

    def irq_level(self):
        return self.iir() != 0x01

    def read(self, off, size):
        o = off & ~3
        dlab = self.lcr & 0x80
        if o == 0x00:
            if dlab:
                return self.dll
            if self.rbr:
                b = self.rbr.popleft()
                if not self.rbr and self.pending:
                    self.next_rx = max(self.next_rx, self.clock() + self.char_cycles() // 4)
                return b
            return 0
        if o == 0x04:
            return self.dlm if dlab else self.ier
        if o == 0x08:
            v = self.iir()
            if v == 0x02:
                self.thre_pending = False
            return v | (0xC0 if self.fcr & 1 else 0)
        if o == 0x0C:
            return self.lcr
        if o == 0x14:
            return (1 if self.rbr else 0) | 0x60
        if o == 0x1C:
            return self.scr
        if o == 0x28:
            return self.fdr
        return self.regs.get(o, 0)

    def write(self, off, v, size):
        o = off & ~3
        dlab = self.lcr & 0x80
        v &= 0xFFFFFFFF
        if o == 0x00:
            if dlab:
                self.dll = v & 0xFF
            else:
                self.tx_count += 1
                if self.on_tx:
                    self.on_tx(v & 0xFF)
                self.thre_pending = True
        elif o == 0x04:
            if dlab:
                self.dlm = v & 0xFF
            else:
                if (v & 2) and not (self.ier & 2):
                    self.thre_pending = True
                self.ier = v & 0x387
        elif o == 0x08:
            self.fcr = v
            if v & 2:
                self.rbr.clear()
        elif o == 0x0C:
            self.lcr = v & 0xFF
        elif o == 0x1C:
            self.scr = v & 0xFF
        elif o == 0x28:
            self.fdr = v & 0xFF
        else:
            self.regs[o] = v


# ---------------------------------------------------------------------------------- CAN
class Can(Device):
    """One LPC17xx CAN controller (receive buffer + 3 transmit buffers, all frames accepted)."""

    def __init__(self, base, name, clock):
        super().__init__(base)
        self.name = name
        self.clock = clock
        self.mod = 1
        self.ier = 0
        self.btr = 0x1C0000
        self.icr_flags = 0
        self.rbs = False
        self.rx = None              # (fmt, id, dlc, data)
        self.queue = deque()
        self.next_rx = 0
        self.tx_regs = {}
        self.on_tx = None
        self.frame_cycles = CCLK // 4000   # ~250 us between received frames
        self.rx_count = 0
        self.tx_count = 0

    def bitrate(self):
        brp = (self.btr & 0x3FF) + 1
        t1 = ((self.btr >> 16) & 0xF) + 1
        t2 = ((self.btr >> 20) & 7) + 1
        return CCLK / 4 / brp / (1 + t1 + t2)

    def send_frame(self, can_id, data, ext=False):
        self.queue.append((1 if ext else 0, can_id, len(data), bytes(data)))
        if not self.rbs:
            self.next_rx = max(self.next_rx, self.clock() + self.frame_cycles)

    def next_event(self):
        if self.queue and not self.rbs:
            return self.next_rx
        return None

    def tick(self, now):
        if self.queue and not self.rbs and now >= self.next_rx:
            fr = self.queue.popleft()
            if self.mod & 1:
                return          # in reset: frame lost
            self.rx = fr
            self.rbs = True
            self.rx_count += 1
            self.next_rx = now + self.frame_cycles

    def irq_level(self):
        return bool((self.rbs and (self.ier & 1)) or (self.icr_flags & self.ier & ~1))

    def _sr(self):
        rbs = 1 if self.rbs else 0
        return rbs | (1 << 2) | (1 << 3) | (rbs << 8) | (1 << 10) | (1 << 11) | (rbs << 16) | (1 << 18) | (1 << 19)

    def read(self, off, size):
        o = off & ~3
        if o == 0x00:
            v = self.mod
        elif o == 0x08:
            v = (1 if self.rbs else 0) | (1 << 2) | (1 << 3)
        elif o == 0x0C:
            v = self.icr_flags | (1 if (self.rbs and (self.ier & 1)) else 0)
            self.icr_flags = 0
        elif o == 0x10:
            v = self.ier
        elif o == 0x14:
            v = self.btr
        elif o == 0x1C:
            v = self._sr()
        elif o in (0x20, 0x24, 0x28, 0x2C):
            if not self.rx:
                v = 0
            else:
                fmt, cid, dlc, data = self.rx
                d = data + bytes(8 - len(data))
                if o == 0x20:
                    v = (fmt << 31) | (dlc << 16)
                elif o == 0x24:
                    v = cid
                elif o == 0x28:
                    v = int.from_bytes(d[0:4], 'little')
                else:
                    v = int.from_bytes(d[4:8], 'little')
        elif 0x30 <= o < 0x60:
            v = self.tx_regs.get(o, 0)
        else:
            v = self.regs.get(o, 0)
        return _extract(v, off, size)

    def write(self, off, v, size):
        o = off & ~3
        if size != 4:
            cur = self.read(o, 4) if o not in (0x0C, 0x20, 0x24, 0x28, 0x2C) else 0
            v = _merge(cur, off, v, size)
        if o == 0x00:
            self.mod = v & 0xFF
        elif o == 0x04:
            self._cmd(v)
        elif o == 0x10:
            self.ier = v & 0x7FF
        elif o == 0x14:
            self.btr = v
        elif 0x30 <= o < 0x60:
            self.tx_regs[o] = v
        else:
            self.regs[o] = v

    def _cmd(self, v):
        if v & 0x04:            # release receive buffer
            self.rbs = False
            self.rx = None
            if self.queue:
                self.next_rx = max(self.next_rx, self.clock() + self.frame_cycles // 2)
        if v & 0x01 or v & 0x10:   # transmit request / self reception request
            for k, base in ((0x20, 0x30), (0x40, 0x40), (0x80, 0x50)):
                if v & k or (k == 0x20 and not (v & 0xE0)):
                    tfi = self.tx_regs.get(base, 0)
                    tid = self.tx_regs.get(base + 4, 0)
                    da = self.tx_regs.get(base + 8, 0)
                    db = self.tx_regs.get(base + 12, 0)
                    dlc = min((tfi >> 16) & 0xF, 8)
                    data = (da.to_bytes(4, 'little') + db.to_bytes(4, 'little'))[:dlc]
                    ext = bool(tfi & 0x80000000)
                    self.tx_count += 1
                    if self.on_tx:
                        self.on_tx(tid & (0x1FFFFFFF if ext else 0x7FF), data, ext)


# ---------------------------------------------------------------------------------- timers
class Timer(Device):
    def __init__(self, base, irq, pclk_idx, name, syscon, clock):
        super().__init__(base)
        self.irq = irq
        self.name = name
        self.syscon = syscon
        self.clock = clock
        self.pclk_idx = pclk_idx
        self.ir = 0
        self.tcr = 0
        self.tc = 0
        self.pr = 0
        self.mcr = 0
        self.mr = [0, 0, 0, 0]
        self.base_cycle = 0
        self.evt = None

    def _cpt(self):
        """CPU cycles per timer tick"""
        return max(1, (CCLK // self.syscon.pclk(self.pclk_idx)) * (self.pr + 1))

    def _running(self):
        return (self.tcr & 3) == 1

    def _target(self):
        """Smallest match value above TC that has an action (or None)."""
        best = None
        for i in range(4):
            if (self.mcr >> (3 * i)) & 7 and self.mr[i] > self.tc:
                if best is None or self.mr[i] < best:
                    best = self.mr[i]
        return best

    def _reset_mr(self):
        best = None
        for i in range(4):
            if (self.mcr >> (3 * i)) & 2:
                if best is None or self.mr[i] < best:
                    best = self.mr[i]
        return best

    def _sync(self, now):
        """Advance TC to now, applying match actions (interrupt flag, reset, stop) on the way."""
        if not self._running():
            self.base_cycle = now
            return
        cpt = self._cpt()
        n = (now - self.base_cycle) // cpt
        if n <= 0:
            return
        self.base_cycle += n * cpt
        rmr = self._reset_mr()
        if rmr is not None and self.tc > rmr:
            self.tc = 0                 # overshot the reset match (re-configured while running)
        guard = 0
        while n > 0:
            tgt = self._target()
            if tgt is None or tgt - self.tc > n:
                self.tc = (self.tc + n) & 0xFFFFFFFF
                return
            n -= tgt - self.tc
            self.tc = tgt
            reset = False
            for i in range(4):
                bits = (self.mcr >> (3 * i)) & 7
                if bits and self.mr[i] == tgt:
                    if bits & 1:
                        self.ir |= 1 << i
                    if bits & 2:
                        reset = True
                    if bits & 4:
                        self.tcr &= ~1
            if reset:
                self.tc = 0
                if rmr is not None and n > rmr + 1:
                    n %= (rmr + 1)      # whole periods: flags are already set
            if not self._running():
                return
            guard += 1
            if guard > 64:
                n %= (rmr + 1) if rmr is not None else n + 1

    def _plan(self, now):
        self.evt = None
        if not self._running():
            return
        rmr = self._reset_mr()
        if rmr is not None and self.tc > rmr:
            self.tc = 0
        tgt = self._target()
        if tgt is not None:
            self.evt = self.base_cycle + (tgt - self.tc) * self._cpt()

    def next_event(self):
        return self.evt

    def tick(self, now):
        if self.evt is not None and self.evt <= now:
            self._sync(now)
            self._plan(now)

    def irq_level(self):
        return bool(self.ir & 0x3F)

    def read(self, off, size):
        o = off & ~3
        now = self.clock()
        self.tick(now)
        if o == 0x00:
            return self.ir
        if o == 0x04:
            return self.tcr
        if o == 0x08:
            self._sync(now)
            return self.tc
        if o == 0x0C:
            return self.pr
        if o == 0x14:
            return self.mcr
        if 0x18 <= o <= 0x24:
            return self.mr[(o - 0x18) >> 2]
        return self.regs.get(o, 0)

    def write(self, off, v, size):
        o = off & ~3
        now = self.clock()
        self.tick(now)
        self._sync(now)
        if o == 0x00:
            self.ir &= ~v
        elif o == 0x04:
            self.tcr = v & 3
            if v & 2:
                self.tc = 0
            self.base_cycle = now
        elif o == 0x08:
            self.tc = v
        elif o == 0x0C:
            self.pr = v
        elif o == 0x14:
            self.mcr = v
        elif 0x18 <= o <= 0x24:
            self.mr[(o - 0x18) >> 2] = v
        else:
            self.regs[o] = v
        self._plan(now)


# ---------------------------------------------------------------------------------- misc
class Adc(Device):
    name = 'ADC'

    def __init__(self):
        super().__init__(0x40034000)
        self.values = [2048] * 8

    def read_reg(self, o):
        if o == 0x04:
            return 0x80000000 | (self.values[0] << 4)
        if 0x10 <= o <= 0x2C:
            ch = (o - 0x10) >> 2
            return 0x80000000 | (self.values[ch] << 4)
        if o == 0x30:
            return 0xFF
        return self.regs.get(o, 0)


class Ssp(Device):
    """SSP with nothing on the bus (MISO high): the SD card is absent."""

    def __init__(self, base, name):
        super().__init__(base)
        self.name = name

    def read_reg(self, o):
        if o == 0x08:
            return 0xFF
        if o == 0x0C:       # SR: TFE, TNF, RNE, not busy
            return 0x07
        return self.regs.get(o, 0)


class SspSd(Device):
    """SSP0 with the SD card on it (chip select = GPIO P0.16, low = selected). Each byte takes
    its real SPI time (8 SCK periods at PCLK / (CPSR * (SCR + 1))), charged to emulated time, so
    slow card initialisation and long retry loops cost what they cost on the board."""

    def __init__(self, base, card, gpio, syscon, advance):
        super().__init__(base)
        self.name = 'SSP0'
        self.card = card
        self.gpio = gpio
        self.syscon = syscon
        self.advance = advance
        self.cr0 = 0
        self.cpsr = 2
        self.rx = []
        self.bytes = 0

    def read_reg(self, o):
        if o == 0x00:
            return self.cr0
        if o == 0x08:
            return self.rx.pop(0) if self.rx else 0xFF
        if o == 0x0C:
            return 0x03 | (0x04 if self.rx else 0)
        if o == 0x10:
            return self.cpsr
        return self.regs.get(o, 0)

    def write_reg(self, o, v):
        if o == 0x00:
            self.cr0 = v
        elif o == 0x10:
            self.cpsr = max(2, v & 0xFE)
        elif o == 0x08:
            cs_low = not ((self.gpio.out[0] >> 16) & 1)
            miso = self.card.exchange(v & 0xFF, cs_low)
            if len(self.rx) < 8:
                self.rx.append(miso)
            self.bytes += 1
            scr = (self.cr0 >> 8) & 0xFF
            pclk = self.syscon.pclk(21)
            self.advance(max(1, 8 * CCLK * self.cpsr * (scr + 1) // pclk))
        else:
            self.regs[o] = v


class Wdt(Device):
    """Watchdog. Once enabled with reset (WDMOD bits 0 and 1) and fed for the first time, the
    board is reset when no valid feed (0xAA, 0x55) arrives within the time-out, or at once when
    a feed sequence is broken: after 0xAA, any access to a watchdog register other than writing
    0x55 to WDFEED (a second 0xAA too, e.g. from an interrupt that feeds in between). The
    firmware reboots this way: it replaces its feed by two writes of 0, and the watchdog then
    runs out."""
    name = 'WDT'

    def __init__(self, clock=None, on_reset=None):
        super().__init__(0x40000000)
        self.feeds = 0
        self.clock = clock
        self.on_reset = on_reset
        self.armed = False          # enabled and fed once
        self.seq = False            # 0xAA written, 0x55 expected
        self.deadline = None

    def _period(self):
        """Time-out in CPU cycles: WDTC * 4 watchdog clocks (fixed prescaler of 4)."""
        f = {0: 4_000_000, 1: CCLK // 4, 2: 32768}.get(self.regs.get(0x10, 0) & 3, 4_000_000)
        return max(self.regs.get(0x04, 0xFF), 0xFF) * 4 * CCLK // f

    def _broken(self):
        self.seq = False
        if self.armed:
            self._reset('watchdog: broken feed sequence')

    def read_reg(self, o):
        if self.seq:
            self._broken()
        if o == 0x0C:
            return self.regs.get(0x04, 0xFF)
        return self.regs.get(o, 0)

    def write_reg(self, o, v):
        if self.seq:
            if o == 0x08 and v == 0x55:
                self.seq = False
                self.feeds += 1
                if self.regs.get(0x00, 0) & 3 == 3:
                    self.armed = True
                if self.armed and self.clock:
                    self.deadline = self.clock() + self._period()
            else:
                self._broken()
        elif o == 0x08 and v == 0xAA:
            self.seq = True
        self.regs[o] = v

    def _reset(self, reason):
        self.armed = False
        self.deadline = None
        if self.on_reset:
            self.on_reset(reason)

    def next_event(self):
        return self.deadline

    def tick(self, now):
        if self.deadline is not None and now >= self.deadline:
            self._reset('watchdog time-out')


# ---------------------------------------------------------------------------------- SCS / NVIC
class Scs(Device):
    """System control space: SysTick, NVIC, SCB. Also implements interrupt selection."""
    name = 'SCS'

    def __init__(self, cpu_ref, clock):
        super().__init__(0xE000E000, 0x1000)
        self.cpu_ref = cpu_ref
        self.clock = clock
        self.enabled = 0
        self.pend = 0               # external IRQ pending bits
        self.ipr = [0] * 64         # external IRQ priorities
        self.shpr = [0] * 16        # system handler priorities by exception number
        self.pendsv = False
        self.pendst = False
        self.aircr = 0
        self.sources = {}           # irq -> device (level sensitive)
        # SysTick
        self.st_ctrl = 0
        self.st_load = 0
        self.st_start = 0
        self.st_evt = None

    # ---- SysTick
    def _st_period(self):
        return (self.st_load & 0xFFFFFF) + 1

    def _st_plan(self, now):
        if self.st_ctrl & 1 and self.st_load:
            p = self._st_period()
            k = (now - self.st_start) // p + 1
            self.st_evt = self.st_start + k * p
        else:
            self.st_evt = None

    def next_event(self):
        return self.st_evt

    def tick(self, now):
        if self.st_evt is not None and now >= self.st_evt:
            self.st_ctrl |= 1 << 16
            if self.st_ctrl & 2:
                self.pendst = True
            self._st_plan(now)

    # ---- priorities
    def prio(self, num):
        if num == 2:
            return -2
        if num == 3:
            return -1
        if num >= 16:
            return self.ipr[num - 16] & 0xF8
        return self.shpr[num] & 0xF8

    def group(self, p):
        if p < 0:
            return p
        pg = (self.aircr >> 8) & 7
        return p & ~((2 << pg) - 1) & 0xFF

    def exec_prio(self, cpu):
        p = 256
        for num in cpu.active:
            g = self.group(self.prio(num))
            if g < p:
                p = g
        if cpu.basepri:
            g = self.group(cpu.basepri & 0xF8)
            if g < p:
                p = g
        if cpu.primask:
            p = min(p, 0)
        if cpu.faultmask:
            p = -1
        return p

    def select(self, cpu):
        """Return the exception number to take now, or None."""
        active = cpu.active
        for irq, dev in self.sources.items():
            if (self.enabled >> irq) & 1 and (16 + irq) not in active and dev.irq_level():
                self.pend |= 1 << irq
        best = None
        bp = 999
        if self.pendst:
            best, bp = 15, self.group(self.prio(15))
        if self.pendsv:
            p = self.group(self.prio(14))
            if p < bp:
                best, bp = 14, p
        pe = self.pend & self.enabled
        if pe:
            for irq in range(64):
                if (pe >> irq) & 1:
                    p = self.group(self.prio(16 + irq))
                    if p < bp:
                        best, bp = 16 + irq, p
        if best is None:
            return None
        if bp >= self.exec_prio(cpu):
            return None
        return best

    def acknowledge(self, num):
        if num == 15:
            self.pendst = False
        elif num == 14:
            self.pendsv = False
        elif num >= 16:
            self.pend &= ~(1 << (num - 16))

    # ---- registers
    def _privileged(self, cpu, off):
        # The firmware's tasks run unprivileged (OS_SetUnprivileged); there an access to the
        # SCS is a BusFault on the chip. Interrupts and the OS's SVC calls are privileged.
        if not cpu.ipsr and cpu.control & 1:
            from .cpu import CpuFault
            raise CpuFault('unprivileged access to the SCS at %08x (a BusFault on the chip)' % (0xE000E000 + off))

    def read(self, off, size):
        o = off & ~3
        now = self.clock()
        cpu = self.cpu_ref()
        self._privileged(cpu, off)
        if o == 0x10:
            v = self.st_ctrl
            self.st_ctrl &= ~(1 << 16)
        elif o == 0x14:
            v = self.st_load
        elif o == 0x18:
            if self.st_ctrl & 1:
                p = self._st_period()
                v = (p - 1) - ((now - self.st_start) % p)
            else:
                v = 0
        elif o == 0x1C:
            v = 0x000F423F          # LPC17xx STCALIB: 10 ms at 100 MHz
        elif 0x100 <= o < 0x120:
            v = (self.enabled >> ((o - 0x100) * 8)) & 0xFFFFFFFF
        elif 0x180 <= o < 0x1A0:
            v = (self.enabled >> ((o - 0x180) * 8)) & 0xFFFFFFFF
        elif 0x200 <= o < 0x220:
            v = (self.pend >> ((o - 0x200) * 8)) & 0xFFFFFFFF
        elif 0x280 <= o < 0x2A0:
            v = (self.pend >> ((o - 0x280) * 8)) & 0xFFFFFFFF
        elif 0x300 <= o < 0x320:
            act = 0
            for num in cpu.active:
                if num >= 16:
                    act |= 1 << (num - 16)
            v = (act >> ((o - 0x300) * 8)) & 0xFFFFFFFF
        elif 0x400 <= o < 0x440:
            i = o - 0x400
            v = self.ipr[i] | (self.ipr[i + 1] << 8) | (self.ipr[i + 2] << 16) | (self.ipr[i + 3] << 24)
        elif o == 0xD00:
            v = 0x412FC230
        elif o == 0xD04:
            v = (cpu.ipsr & 0x1FF) | (0x10000000 if self.pendsv else 0) | (0x04000000 if self.pendst else 0)
        elif o == 0xD08:
            v = cpu.vtor
        elif o == 0xD0C:
            v = 0xFA050000 | (self.aircr & 0x700)
        elif 0xD18 <= o <= 0xD20:
            n = 4 + (o - 0xD18)
            v = self.shpr[n] | (self.shpr[n + 1] << 8) | (self.shpr[n + 2] << 16) | (self.shpr[n + 3] << 24)
        else:
            v = self.regs.get(o, 0)
        return _extract(v, off, size)

    def write(self, off, v, size):
        o = off & ~3
        now = self.clock()
        cpu = self.cpu_ref()
        self._privileged(cpu, off)
        if size != 4 and (0x400 <= o < 0x440 or 0xD18 <= o <= 0xD20):
            # byte access to priority registers
            if 0x400 <= o < 0x440:
                for k in range(size):
                    self.ipr[off - 0x400 + k] = (v >> (8 * k)) & 0xF8
            else:
                for k in range(size):
                    self.shpr[4 + off - 0xD18 + k] = (v >> (8 * k)) & 0xF8
            cpu.irq_dirty = True
            return
        if o == 0x10:
            self.st_ctrl = (self.st_ctrl & (1 << 16)) | (v & 7)
            self.st_start = now
            self._st_plan(now)
        elif o == 0x14:
            self.st_load = v & 0xFFFFFF
            self._st_plan(now)
        elif o == 0x18:
            self.st_start = now
            self.st_ctrl &= ~(1 << 16)
            self._st_plan(now)
        elif 0x100 <= o < 0x120:
            self.enabled |= v << ((o - 0x100) * 8)
        elif 0x180 <= o < 0x1A0:
            self.enabled &= ~(v << ((o - 0x180) * 8))
        elif 0x200 <= o < 0x220:
            self.pend |= v << ((o - 0x200) * 8)
        elif 0x280 <= o < 0x2A0:
            self.pend &= ~(v << ((o - 0x280) * 8))
        elif 0x400 <= o < 0x440:
            i = o - 0x400
            for k in range(4):
                self.ipr[i + k] = (v >> (8 * k)) & 0xF8
        elif o == 0xD04:
            if v & 0x10000000:
                self.pendsv = True
            if v & 0x08000000:
                self.pendsv = False
            if v & 0x04000000:
                self.pendst = True
            if v & 0x02000000:
                self.pendst = False
        elif o == 0xD08:
            cpu.vtor = v & 0xFFFFFF80
        elif o == 0xD0C:
            if (v >> 16) == 0x05FA:
                self.aircr = v & 0x700
                if v & 4:
                    cpu.stop = True
                    cpu.reset_request = True
        elif 0xD18 <= o <= 0xD20:
            n = 4 + (o - 0xD18)
            for k in range(4):
                self.shpr[n + k] = (v >> (8 * k)) & 0xF8
        elif o == 0xF00:
            self.pend |= 1 << (v & 0x3F)
        else:
            self.regs[o] = v
        cpu.irq_dirty = True
