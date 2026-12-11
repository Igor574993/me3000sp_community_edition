# SPDX-License-Identifier: 0BSD
"""Pylontech battery stub: CAN (CAN2, 500 kbit/s) broadcaster and RS485 (UART2) responder.

CAN frames follow the Pylontech LV CAN protocol as the firmware decodes it
(firmware/src/app/bmscan.c BmsCan_RxPylon): 0x351 limits, 0x355 SOC/SOH, 0x356 V/I/T, 0x359 alarms +
module count + "PN", 0x35C request flags, 0x35E "PYLON"; with newer firmware also 0x372 module
counts, 0x373.. cells, 0x379 capacity. RS485 answers CID2 0x42 / 0x92 in the
layout Pylon_GetAnalog / Pylon_GetChargeMgmt read (15 cells, 5 temperatures).
"""
import struct


class Battery:
    def __init__(self):
        self.modules = 2
        self.module_ah = 50
        # Ah of each module (a mixed stack, e.g. [100, 74, 50]: US5000, US3000, US2000); None = all
        # module_ah. Used for the replies to 0x4000000 and for 0x379
        self.module_caps = None
        # every module reports a fault of its own (MODULE_FAULTS, in turn): to see each text
        self.faults_all = False
        self.soc = 65.0
        self.soh = 99
        self.temp = 25.0            # deg C
        self.current = 0.0          # A, + = charging
        self.cycles = 123
        self.chg_limit_a = 50.0     # per system
        self.dischg_limit_a = 50.0
        self.chg_voltage = 53.2
        self.dischg_voltage = 44.5
        self.alarm = [0, 0, 0, 0]
        self.can_enabled = True
        self.rs485_enabled = True
        self.online = True
        # lowest / highest cell voltage in mV (CAN 0x373, RS485 cells 1 and 2); None = from the
        # stack voltage. Set them to trip the Community Edition's cell protections.
        self.cell_min_mv = None
        self.cell_max_mv = None
        # newer Pylontech firmware (US5000 V2.3) sends its extended frames (0x373 ...) only after a
        # 0x305 of 8 zero bytes and a 0x307 "VIC" (or 8 zero bytes) from the inverter, and forgets
        # both when it restarts (online False -> True). Off: 0x373 always, as before.
        self.ext_needs_305_307 = False
        # 29-bit requests 0x4000000 (module details) and 0x5000000 (barcodes): answered by the master
        # for every module, as US5000 V2.3 does (docs/batteries/pylontech-can-protocol.md)
        self.answers_module_requests = True
        # modules (1 = the master) left out of those replies, as if the master had lost them:
        # Per-Module Details lists fewer, a Modbus read ends "not every module answered"
        self.silent_modules = set()
        # where the lowest / highest cell is (frames 0x374 / 0x375, text "GGMM": group, module);
        # None = not sent
        self.cell_min_where = None
        self.cell_max_where = None
        # the same for the lowest / highest cell temperature (0x376 / 0x377)
        self.temp_min_where = None
        self.temp_max_where = None
        # firmware version (major, minor) as newer firmware sends it: 0x35E "PYLON" + 02 03 00,
        # 0x355 with the average cycle count and the number of cells (15 per module) in bytes 4..7,
        # 0x379 the installed capacity. None: 0x35E "PYLON" + three blanks, 0x355 with 4 bytes (as
        # a US2000B), no 0x379
        self.firmware = None
        # a Pace BMS on its PYLON protocol (EcoWorthy 48V 314Ah, firmware 2.10,
        # notes/ecoworthy-fw): 0x359 8 bytes ending "pN" + 0, 0x355 8 bytes with zeros after SOC
        # and SOH, 0x35E "PYLON" + three blanks, 0x373 and 0x379 always, no 0x374..0x377; it
        # listens to nothing (no module replies). Overrides firmware / ext_needs_305_307.
        self.pace = False
        # 0x372 with newer firmware (in the extended set): (online, blocking charge, blocking
        # discharge, offline) as Pylontech V2.3 counts them (an offline module counts as blocking
        # both; offline = seen - online); None = all modules online, nothing blocked; False = no 0x372
        self.module_counts = None

    @property
    def capacity_ah(self):
        return sum(self.caps())

    def caps(self):
        c = list(self.module_caps or [])[:self.modules]
        return c + [self.module_ah] * (self.modules - len(c))

    @property
    def voltage(self):
        # simple LFP-ish curve, 15 cells
        s = self.soc / 100.0
        cell = 3.05 + 0.25 * s + (0.1 * (s - 0.9) / 0.1 if s > 0.9 else 0) - (0.15 * (0.1 - s) / 0.1 if s < 0.1 else 0)
        return round(15 * cell + self.current * 0.01, 2)

    def apply_power(self, watts, dt):
        v = max(40.0, self.voltage)
        self.current = watts / v
        dah = self.current * dt / 3600.0
        self.soc = max(0.0, min(100.0, self.soc + 100.0 * dah / self.capacity_ah))

    def cells_min_max(self):
        """(lowest, highest) cell voltage in mV: set by hand, else from the stack voltage"""
        cell = int(self.voltage * 1000 / 15)
        lo = cell - 12 if self.cell_min_mv is None else int(self.cell_min_mv)
        hi = cell + 9 if self.cell_max_mv is None else int(self.cell_max_mv)
        return min(lo, hi) & 0xFFFF, max(lo, hi) & 0xFFFF


class PylonCan:
    """Broadcasts the Pylontech frame set once per period on the CAN controller."""

    def __init__(self, can, battery, clock, log=None, period_s=1.0):
        self.can = can
        self.battery = battery
        self.clock = clock
        self.log = log or (lambda s: None)
        from .periph import CCLK
        self.period = int(period_s * CCLK)
        self.next = 0
        self.tx_seen = {}
        self.got_zero_305 = False       # the battery's flags "inverter present" / "Victron"
        self.got_vic_307 = False
        self.module_requests = []      # (cycles, 0x4000000 / 0x5000000) the inverter sent, the last 200
        can.on_tx = self.on_inverter_frame

    def on_inverter_frame(self, cid, data, ext):
        self.tx_seen[cid] = data.hex()
        b = self.battery
        if not (b.online and b.can_enabled):
            return
        if ext:
            if cid in (0x4000000, 0x5000000):
                self.module_requests.append((self.clock(), cid))
                del self.module_requests[:-200]
            if b.answers_module_requests and not b.pace and cid in (0x4000000, 0x5000000):
                self.module_reply(cid)
            return
        if cid == 0x305 and bytes(data) == bytes(8):
            self.got_zero_305 = True
        if cid == 0x307 and bytes(data) in (bytes(8), bytes.fromhex("1234567856494300")):
            self.got_vic_307 = True

    def module_reply(self, cid):
        for i, d in _module_frames(self.battery, cid):
            self.can.send_frame(i, d, ext=True)

    def next_event(self):
        return self.next

    def tick(self, now):
        if now < self.next:
            return
        self.next = now + self.period
        b = self.battery
        if not (b.online and b.can_enabled):
            self.got_zero_305 = self.got_vic_307 = False      # off: the flags are gone
            return
        self.can.send_frame(0x351, struct.pack('<HhhH', int(b.chg_voltage * 10), int(b.chg_limit_a * 10),
                                               int(b.dischg_limit_a * 10), int(b.dischg_voltage * 10)))
        fw = b.firmware and not b.pace
        self.can.send_frame(0x355, struct.pack('<HH', int(b.soc), b.soh)
                            + (struct.pack('<HH', b.cycles, 15 * b.modules) if fw else
                               bytes(4) if b.pace else b''))
        self.can.send_frame(0x356, struct.pack('<hhh', int(b.voltage * 100), int(b.current * 10),
                                               int(b.temp * 10)))
        self.can.send_frame(0x359, bytes(b.alarm) + (bytes((b.modules, ord('p'), ord('N'), 0)) if b.pace
                                                     else bytes((b.modules, ord('P'), ord('N')))))
        flags = 0xC0
        if b.soc < 10:
            flags |= 0x20      # charge immediately
        self.can.send_frame(0x35C, bytes((flags, 0)))
        self.can.send_frame(0x35E, b'PYLON' + (bytes((b.firmware[0], b.firmware[1], 0)) if fw else b'   '))
        # lowest / highest cell voltage (mV) and temperature (K): sent by recent battery
        # firmware; the vendor's inverter firmware ignores it, the Community Edition shows it
        if b.ext_needs_305_307 and not b.pace and not (self.got_zero_305 and self.got_vic_307):
            return
        lo, hi = b.cells_min_max()
        self.can.send_frame(0x373, struct.pack('<HHHH', lo, hi,
                                               int(b.temp) - 1 + 273, int(b.temp) + 1 + 273))
        for cid, where in ((0x374, b.cell_min_where), (0x375, b.cell_max_where),
                           (0x376, b.temp_min_where), (0x377, b.temp_max_where)):
            if where is not None and not b.pace:
                self.can.send_frame(cid, where.encode('latin1')[:8].ljust(8, bytes(1)))
        if fw or b.pace:
            self.can.send_frame(0x379, struct.pack('<I', b.capacity_ah))
        if fw and b.module_counts is not False:
            self.can.send_frame(0x372, struct.pack('<HHHH', *(b.module_counts or (b.modules, 0, 0, 0))))


# (status word, flags byte 3, error code) of k4 in the reply to 0x4000000, one per module with
# Battery.faults_all: every status bit, the offline flag, a MOSFET off, the error bits with a name
# and one without, and a module with many bits at once; the first 16 are the most telling
MODULE_FAULTS = [
    (0x0008, 0x60, 0), (0x0100, 0x20, 0), (0x0200, 0x40, 0), (0x0400, 0x20, 0), (0x0800, 0x20, 0),
    (0x1000, 0x20, 0), (0x2000, 0x40, 0), (0x4000, 0x00, 0), (0x0000, 0xE0, 0),
    (0x0080, 0x20, 1 << 10), (0x0080, 0x40, 1 << 11), (0x0080, 0x00, 1 << 16), (0x0080, 0x60, 1 << 5),
    (0x7F3F, 0x00, 0x00030C21), (0x0001, 0x60, 0), (0x0004, 0x60, 0),
    (0x0002, 0x60, 0), (0x0010, 0x60, 0), (0x0020, 0x60, 0),
]


def _module_frames(b, cid):
    """the reply of a V2.3 master to 0x4000000 / 0x5000000: [(29-bit id, 8 bytes)]"""
    out = []
    lo, hi = b.cells_min_max()
    caps = b.caps()
    for m in range(1, b.modules + 1):
        if m in b.silent_modules:
            continue
        base = (cid & 0x0F000000) + 0x10000 + m * 0x100
        if cid == 0x4000000:
            # varied a little per module, as a real stack is; the current shared by capacity
            ah = caps[m - 1]
            t = int(b.temp * 10)
            cur = int(b.current * 10 * ah / sum(caps))
            soc = max(0, min(100, int(b.soc) + (m % 3) - 1))
            status = 0x08 if b.alarm[0] & 0x08 and m == 2 else 0      # high temperature alarm
            flags, err = 0x60, 0                                        # both MOSFETs on
            if b.faults_all:
                status, flags, err = MODULE_FAULTS[(m - 1) % len(MODULE_FAULTS)]
            mosfet = t + 30 if ah != 50 else -1000                      # US2000: no MOSFET sensor
            out += [(base + 1, struct.pack('<HHhH', lo + m % 3, hi - (m % 2) * 2, cur, int(b.voltage * 100))),
                    (base + 2, struct.pack('<hhhh', t + 10, t - 10, mosfet, t + 20)),
                    (base + 3, struct.pack('<HHHH', 0, soc, b.soh if m == 1 else 0, ah)),
                    (base + 4, struct.pack('<HBBI', status, 0, flags, err))]
        else:
            code = ('PPTBH0%010d' % (1000 + m)).encode()[:16].ljust(16, bytes(1))
            out += [(base + 1, code[:8]), (base + 2, code[8:]), (base + 3, bytes((0xFF,)) * 8),
                    (base + 4, bytes((0xFF,)) * 8), (base + 5, bytes((0x02, 0x03, 0, 0, 0x45, 0x1A, 0, 0)))]
    return out


def _ascii_hex(data):
    return ''.join('%02X' % x for x in data)


def _chksum(s):
    return ((~sum(s.encode()) + 1) & 0xFFFF)


def _length(info_chars):
    n = info_chars & 0xFFF
    lchk = (~((n & 0xF) + ((n >> 4) & 0xF) + ((n >> 8) & 0xF)) + 1) & 0xF
    return (lchk << 12) | n


def pylon_frame(adr, cid1, rtn, info):
    info_s = _ascii_hex(info)
    body = '%02X%02X%02X%02X%04X' % (0x20, adr, cid1, rtn, _length(len(info_s))) + info_s
    return ('~' + body + '%04X' % _chksum(body) + '\r').encode()


class PylonRs485:
    """Answers the inverter's Pylontech RS485 polls on UART2 (modules at addresses 2..)."""

    def __init__(self, uart, battery, log=None):
        self.uart = uart
        self.battery = battery
        self.log = log or (lambda s: None)
        self.buf = bytearray()
        self.requests = 0
        uart.on_tx = self.on_byte

    def on_byte(self, b):
        if b == 0x7E:
            self.buf = bytearray(b'~')
            return
        if not self.buf:
            return
        self.buf.append(b)
        if b == 0x0D:
            frame = bytes(self.buf)
            self.buf = bytearray()
            self.handle(frame)

    def handle(self, frame):
        try:
            s = frame[1:-1].decode()
            adr = int(s[2:4], 16)
            cid2 = int(s[6:8], 16)
        except (ValueError, UnicodeDecodeError):
            return
        b = self.battery
        if not (b.online and b.rs485_enabled):
            return
        idx = adr - 2
        if idx < 0 or idx >= b.modules:
            return
        self.requests += 1
        if cid2 == 0x42:
            cells = [int(b.voltage / 15 * 1000)] * 15
            cells[0], cells[1] = b.cells_min_max()
            temps = [int((b.temp + 273.1) * 10)] * 5
            per_mod_i = b.current / b.modules
            cap_mah = b.module_ah * 1000
            rem_mah = int(cap_mah * b.soc / 100.0)
            info = bytes((0x11, adr, 15))
            info += b''.join(struct.pack('>H', c) for c in cells)
            info += bytes((5,)) + b''.join(struct.pack('>H', t) for t in temps)
            info += struct.pack('>hHH', int(per_mod_i * 10), int(b.voltage * 1000) & 0xFFFF, rem_mah & 0xFFFF)
            info += bytes((2,)) + struct.pack('>HH', cap_mah & 0xFFFF, b.cycles)
            out = pylon_frame(adr, 0x46, 0, info)
        elif cid2 == 0x92:
            per_chg = b.chg_limit_a / b.modules
            per_dis = b.dischg_limit_a / b.modules
            info = bytes((adr,)) + struct.pack('>HHhhB', int(b.chg_voltage * 1000), int(b.dischg_voltage * 1000),
                                               int(per_chg * 10), -int(per_dis * 10), 0xC0)
            out = pylon_frame(adr, 0x46, 0, info)
        else:
            out = pylon_frame(adr, 0x46, 4, b'')     # RTN 4 = CID2 invalid
        self.uart.feed(out, 300_000)
