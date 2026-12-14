# SPDX-License-Identifier: 0BSD
"""Pylontech battery stub: CAN (CAN2, 500 kbit/s) broadcaster and RS485 (UART2) responder.

CAN frames follow the Pylontech LV CAN protocol as the firmware decodes it
(firmware/src/app/bmscan.c BmsCan_RxPylon): 0x351 limits, 0x355 SOC/SOH, 0x356 V/I/T, 0x359 alarms +
module count + "PN", 0x35C request flags, 0x35E "PYLON"; with newer firmware also 0x372 module
counts, 0x373.. cells, 0x379 capacity. RS485 answers CID2 0x42 / 0x92 in the
layout Pylon_GetAnalog / Pylon_GetChargeMgmt read (15 cells, 5 temperatures).
"""
import struct

from . import pace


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
        # a Pace BMS on its PYLON protocol (EcoWorthy 48V 314Ah, firmware 2.10, read from
        # its decompiled firmware): 0x359 8 bytes ending "pN" + 0, 0x355 8 bytes with zeros after SOC
        # and SOH, 0x35E "PYLON" + three blanks, 0x373 and 0x379 always, no 0x374..0x377; it
        # listens to nothing (no module replies). Overrides firmware / ext_needs_305_307.
        self.pace = False
        # 0x372 with newer firmware (in the extended set): (online, blocking charge, blocking
        # discharge, offline) as Pylontech V2.3 counts them (an offline module counts as blocking
        # both; offline = seen - online); None = all modules online, nothing blocked; False = no 0x372
        self.module_counts = None
        # the module table (list of Pack, the emulator GUI): when set, every frame is derived from
        # the packs as a V2.3 master does (modules, soc, temp, cells, faults, 0x372, 0x379 ...);
        # None = the stack-level values above, as the release tests set them. Ignored with pace.
        self.packs = None
        # an EcoWorthy (Pace BMS 2.10) stack, list of pace.PacePack (the emulator GUI): its own
        # frames, timing, limits and sleep (emu/pace.py). None = not. Separate from `pace` above,
        # the release tests' stack-level Pace path, which stays as it was.
        self.pace_packs = None
        self.pace_params = dict(pace.PACE_PARAMS)
        self.pace_state = pace.PaceState()
        self.pace_since_power = 0.0      # s since the last power step (apply_power)

    @property
    def capacity_ah(self):
        return sum(self.caps())

    def caps(self):
        ps = self.pace_packs            # read once: the GUI thread may switch the battery type
        if ps is not None:
            return [p.ah for p in pace.on_link(ps)]
        packs = self._packs()
        if packs is not None:
            return [p.ah for p in packs]
        c = list(self.module_caps or [])[:self.modules]
        return c + [self.module_ah] * (self.modules - len(c))

    def _packs(self):
        """the module table in use, or None (stack-level values)"""
        return None if self.pace or not self.packs else list(self.packs)

    def talking(self):
        """connected, and with the module table not every module offline (the master is one of them)"""
        ps = self.pace_packs
        if ps is not None:
            return self.online and not self.pace_state.asleep and pace.master_on(ps)
        packs = self._packs()
        return self.online and (packs is None or not all(p.offline for p in packs))

    def pace_pass(self, dt):
        """the EcoWorthy master's own pass (checks, latches, 24 h timer), on the battery's clock"""
        ps = self.pace_packs
        if ps:
            # no power step for 5 s (the DSPs silent): no current flows
            self.pace_since_power += dt
            cur = self.current if self.pace_since_power < 5.0 else 0.0
            pace.update(ps, self.pace_state, self.pace_params, cur, dt, len(ps) == 1, move=False)

    def present(self):
        """the battery's voltage is there for the inverter (connected, not asleep)"""
        return self.online and not (self.pace_packs is not None and self.pace_state.asleep)

    @property
    def voltage(self):
        ps = self.pace_packs
        if ps is not None:
            return pace.stack_voltage(ps) or 50.0
        return _stack_voltage(self.soc, self.current)

    def limits(self):
        """(charge, discharge) current limit in A as the battery sends them (0x351): with the module
        table 0 for a direction no module accepts"""
        ps = self.pace_packs
        if ps is not None:
            return pace.limits(ps, self.pace_state, self.pace_params)[:2]
        packs = self._packs()
        if packs is None:
            return self.chg_limit_a, self.dischg_limit_a
        return (self.chg_limit_a if any(p.accepts(1) for p in packs) else 0.0,
                self.dischg_limit_a if any(p.accepts(-1) for p in packs) else 0.0)

    def apply_power(self, watts, dt):
        ps = self.pace_packs
        v = max(40.0, pace.stack_voltage(ps) or 50.0) if ps is not None else max(40.0, self.voltage)
        self.current = watts / v
        if ps is not None:
            self.pace_since_power = 0.0
            self.current = pace.update(ps, self.pace_state, self.pace_params, self.current, dt, len(ps) == 1,
                                       sleep=False)
            self._sync_pace(ps)
            return
        packs = self._packs()
        if packs is None:
            dah = self.current * dt / 3600.0
            self.soc = max(0.0, min(100.0, self.soc + 100.0 * dah / self.capacity_ah))
            return
        # spread by capacity over the modules whose MOSFET for this direction is on and that are
        # not full (charging) / empty (discharging)
        d = 1 if self.current > 0 else -1
        take = [p for p in packs if p.accepts(d) and (p.soc < 100.0 if d > 0 else p.soc > 0.0)]
        if not take:
            self.current = 0.0
        elif self.current:
            ah = sum(p.ah for p in take)
            dsoc = 100.0 * self.current * dt / 3600.0 / ah
            for p in take:
                p.soc = max(0.0, min(100.0, p.soc + dsoc))
        self.sync()

    def set_soc(self, soc):
        """the SOC of the whole stack: every module set to it (module table), else the stack value"""
        soc = max(0.0, min(100.0, float(soc)))
        ps = self.pace_packs
        for p in (ps if ps is not None else self._packs()) or []:
            p.soc = soc
        self.soc = soc
        self.sync()

    def sync(self):
        """with the module table: the stack-level values others read (soc, temp, modules) from it"""
        ps = self.pace_packs
        if ps is not None:
            return self._sync_pace(ps)
        packs = self._packs()
        if packs is None:
            return
        self.modules = len(packs)
        on = [p for p in packs if not p.offline] or packs
        self.soc = sum(p.soc * p.ah for p in on) / sum(p.ah for p in on)
        self.temp = sum(p.temp for p in on) / len(on)

    def _sync_pace(self, ps):
        on = pace.on_link(ps) or ps
        if not on:
            return
        self.modules = len(pace.on_link(ps))
        self.soc = sum(p.soc for p in on) / len(on)
        self.temp = sum(p.temp for p in on) / len(on)

    def cells_min_max(self):
        """(lowest, highest) cell voltage in mV: set by hand, else from the stack voltage"""
        ps = self.pace_packs
        if ps is not None:
            cells = [p.cells() for p in pace.on_link(ps)] or [(0, 0)]
            return min(c[0] for c in cells), max(c[1] for c in cells)
        packs = self._packs()
        if packs is not None:
            on = [p for p in packs if not p.offline] or packs
            cells = [p.cells(self.current) for p in on]
            return min(c[0] for c in cells) & 0xFFFF, max(c[1] for c in cells) & 0xFFFF
        cell = int(self.voltage * 1000 / 15)
        lo = cell - 12 if self.cell_min_mv is None else int(self.cell_min_mv)
        hi = cell + 9 if self.cell_max_mv is None else int(self.cell_max_mv)
        return min(lo, hi) & 0xFFFF, max(lo, hi) & 0xFFFF


def _stack_voltage(soc, current):
    # simple LFP-ish curve, 15 cells
    s = soc / 100.0
    cell = 3.05 + 0.25 * s + (0.1 * (s - 0.9) / 0.1 if s > 0.9 else 0) - (0.15 * (0.1 - s) / 0.1 if s < 0.1 else 0)
    return round(15 * cell + current * 0.01, 2)


# ---------------------------------------------------------------------------- the module table
# Pylontech models and their capacity (Ah)
MODELS = {'US2000': 50, 'US3000': 74, 'US5000': 100}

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

# A module's condition, one setting for everything it reports (docs/batteries/pylontech-can-protocol.md):
# (status word, flags byte 3: 0x40 charge MOSFET on, 0x20 discharge MOSFET on, 0x80 offline, error code).
# "preset N" = MODULE_FAULTS[N] (the scenario "Every module a fault").
CONDITIONS = {
    'OK': (0, 0x60, 0),
    'Charging off': (0, 0x20, 0),
    'Discharging off': (0, 0x40, 0),
    'Both off': (0, 0x00, 0),
    'Offline': (0, 0xE0, 0),
    'Over voltage': (0x0100, 0x20, 0),
    'Under voltage': (0x0200, 0x40, 0),
    'Over temperature': (0x0400, 0x00, 0),
    'Under temperature': (0x0800, 0x20, 0),
    'Charge over current': (0x1000, 0x20, 0),
    'Discharge over current': (0x2000, 0x40, 0),
    'High temperature alarm': (0x0008, 0x60, 0),
    'Low temperature alarm': (0x0004, 0x60, 0),
    'Fault (error code)': (0x0080, 0x00, 1 << 16),
}

# status bit -> (0x359 byte, bit): the master ORs its modules (protocol doc, "Status bits")
_STATUS_359 = {8: (0, 1), 9: (0, 2), 10: (0, 3), 11: (0, 4), 13: (0, 7), 12: (1, 0), 7: (1, 3),
               3: (2, 3), 2: (2, 4), 5: (2, 7), 4: (3, 0)}


def _word_35a(st):
    """a module's state in the layout of 0x35A, bytes 0-3: 2-bit fields, 2 = OK, 1 = active"""
    w = 0x02AAAAAA
    for bit, pos in ((8, 2), (9, 4), (10, 6), (11, 8), (13, 14), (12, 16), (7, 22)):
        if st & (1 << bit):
            w ^= 3 << pos
    return w


def condition_bits(name):
    """(status, flags, error) of a condition name; unknown names read as OK"""
    if name.startswith('preset '):
        try:
            return MODULE_FAULTS[int(name.split()[1]) % len(MODULE_FAULTS)]
        except (ValueError, IndexError):
            return CONDITIONS['OK']
    return CONDITIONS.get(name, CONDITIONS['OK'])


def condition_label(name):
    """what the GUI shows for a condition; "preset N" spelled out"""
    if not str(name).startswith('preset '):
        return name
    st, fl, err = condition_bits(name)
    words = [n for bit, n in ((8, 'over volt'), (9, 'under volt'), (10, 'over temp'), (11, 'under temp'),
                              (12, 'chg over curr'), (13, 'dis over curr'), (14, 'locked'), (0, 'low volt alarm'),
                              (1, 'high volt alarm'), (2, 'low temp alarm'), (3, 'high temp alarm'),
                              (4, 'chg curr alarm'), (5, 'dis curr alarm'), (7, 'error')) if st & (1 << bit)]
    if fl & 0x80:
        words.append('offline')
    elif fl & 0x60 != 0x60:
        words.append({0x40: 'dis off', 0x20: 'chg off', 0: 'both off'}[fl & 0x60])
    if err:
        words.append('err %X' % err)
    return 'Fault %s: %s' % (name.split()[1], ', '.join(words[:2]) + (' ...' if len(words) > 2 else ''))


class Pack:
    """One module of the stack (the emulator GUI's table). Cells None = from the module's SOC."""
    FIELDS = ('model', 'soc', 'temp', 'cell_min_mv', 'cell_max_mv', 'condition', 'answers')

    def __init__(self, model='US5000', soc=65.0, temp=25.0, cell_min_mv=None, cell_max_mv=None,
                 condition='OK', answers=True):
        # every field checked on its own: a bad one falls back to its default, the others stay
        self.model = model if model in MODELS else 'US5000'
        self.soc = _num(soc, 0.0, 100.0, 65.0)
        self.temp = _num(temp, -40.0, 90.0, 25.0)
        self.cell_min_mv = _mv(cell_min_mv)
        self.cell_max_mv = _mv(cell_max_mv)
        self.condition = condition if (condition in CONDITIONS or (
            isinstance(condition, str) and condition.startswith('preset '))) else 'OK'
        self.answers = answers if isinstance(answers, bool) else True

    @property
    def ah(self):
        return MODELS[self.model]

    @property
    def bits(self):
        return condition_bits(self.condition)

    @property
    def offline(self):
        return bool(self.bits[1] & 0x80)

    def accepts(self, direction):
        """its MOSFET for charging (1) / discharging (-1) is on, and it is online"""
        fl = self.bits[1]
        return not fl & 0x80 and bool(fl & (0x40 if direction > 0 else 0x20))

    def cells(self, current=0.0):
        """(lowest, highest) cell mV: set by hand, else from its SOC (as the stack-level rule)"""
        cell = int(_stack_voltage(self.soc, current) * 1000 / 15)
        lo = cell - 12 if self.cell_min_mv is None else self.cell_min_mv
        hi = cell + 9 if self.cell_max_mv is None else self.cell_max_mv
        return min(lo, hi), max(lo, hi)

    def to_dict(self):
        return {k: getattr(self, k) for k in self.FIELDS}

    @classmethod
    def from_dict(cls, d):
        d = d if isinstance(d, dict) else {}
        return cls(**{k: d[k] for k in cls.FIELDS if k in d})

    def copy(self):
        return Pack.from_dict(self.to_dict())


MAX_PACKS = 16


def _num(x, lo, hi, default):
    """a finite number within lo..hi, else default (bools, texts and nan included)"""
    if isinstance(x, bool):
        return default
    try:
        x = float(x)
    except (TypeError, ValueError):
        return default
    return max(lo, min(hi, x)) if x == x and abs(x) != float('inf') else default


def _mv(x):
    """a cell voltage in mV (2000..4000), None = from the SOC (also for anything not a number)"""
    if x is None or x == '':
        return None
    v = _num(x, 2000, 4000, None)
    return None if v is None else int(v)


def packs_from_settings(s):
    """the module table from settings.json: "stack": {"kind", "packs": [...]}, else migrated once
    from the old keys (modules slider, mixed stack, SOC, temperature); 1..16 packs"""
    st = s.get('stack') if isinstance(s.get('stack'), dict) else None
    if st and isinstance(st.get('packs'), list) and st['packs']:
        return [Pack.from_dict(d) for d in st['packs'][:MAX_PACKS]]
    sl = s.get('sliders', {}) if isinstance(s.get('sliders'), dict) else {}
    try:
        n = max(1, min(MAX_PACKS, int(sl.get('mods', 2))))
        soc, temp = float(sl.get('soc', 65)), float(sl.get('btemp', 25))
    except (TypeError, ValueError):
        n, soc, temp = 2, 65.0, 25.0
    models = ['US5000', 'US3000', 'US2000', 'US2000'] if s.get('b_mixed') else ['US5000']
    return [Pack(models[i % len(models)], soc, temp) for i in range(n)]


def stack_kind_from_settings(s):
    st = s.get('stack') if isinstance(s.get('stack'), dict) else None
    if st and st.get('kind') in STACK_KINDS:
        return st['kind']
    return STACK_KINDS[1] if s.get('b_newfw', True) else STACK_KINDS[0]


# the battery as a whole (GUI): what its firmware sends; EcoWorthy = emu/pace.py
STACK_KINDS = ('Pylontech, older firmware', 'Pylontech V2.3', 'EcoWorthy 314 Ah (Pace BMS 2.10)')
PACE_KIND = STACK_KINDS[2]


def stack_settings(kind, packs):
    return {'kind': kind, 'packs': [p.to_dict() for p in packs]}


# ---------------------------------------------------------------------------- what the battery sends
class _Mod:
    """one module as the frames need it (0x4000000 reply, RS485 0x42 / 0x92)"""
    __slots__ = ('m', 'k1', 'k2', 'k3', 'k4', 'answers', 'rs', 'lim')


class _View:
    """the stack as the frames need it, from the stack-level values or from the module table"""
    __slots__ = ('modules', 'soc', 'soh', 'v356', 'cells', 't373', 'where', 'alarm', 'capacity',
                 'counts', 'limits', 'flags35c', 'mods', 'alarmed')


def _view(b):
    packs = b._packs()
    return _legacy_view(b) if packs is None else _packs_view(b, packs)


def _legacy_view(b):
    """the stack-level values, exactly as before the module table (stack_golden.json)"""
    v = _View()
    v.modules, v.soc, v.soh = b.modules, b.soc, b.soh
    v.v356 = (int(b.voltage * 100), int(b.current * 10), int(b.temp * 10))
    lo, hi = v.cells = b.cells_min_max()
    v.t373 = (int(b.temp) - 1 + 273, int(b.temp) + 1 + 273)
    v.where = (b.cell_min_where, b.cell_max_where, b.temp_min_where, b.temp_max_where)
    v.alarm = bytes(b.alarm)
    v.alarmed = None                                          # which module is not known: no 0x37A..0x37F
    v.capacity = b.capacity_ah
    v.counts = None if b.module_counts is False else (b.module_counts or (b.modules, 0, 0, 0))
    v.limits = (b.chg_limit_a, b.dischg_limit_a)
    v.flags35c = 0xC0 | (0x20 if b.soc < 10 else 0)       # 0x20: charge immediately
    caps = b.caps()
    v.mods = []
    cells15 = [int(b.voltage / 15 * 1000)] * 15
    cells15[0], cells15[1] = lo, hi
    for m in range(1, b.modules + 1):
        # varied a little per module, as a real stack is; the current shared by capacity
        ah = caps[m - 1]
        t = int(b.temp * 10)
        soc = max(0, min(100, int(b.soc) + (m % 3) - 1))
        status = 0x08 if b.alarm[0] & 0x08 and m == 2 else 0      # high temperature alarm
        flags, err = 0x60, 0                                        # both MOSFETs on
        if b.faults_all:
            status, flags, err = MODULE_FAULTS[(m - 1) % len(MODULE_FAULTS)]
        x = _Mod()
        x.m, x.answers = m, m not in b.silent_modules
        x.k1 = (lo + m % 3, hi - (m % 2) * 2, int(b.current * 10 * ah / sum(caps)), int(b.voltage * 100))
        x.k2 = (t + 10, t - 10, t + 30 if ah != 50 else -1000, t + 20)   # US2000: no MOSFET sensor
        x.k3 = (0, soc, b.soh if m == 1 else 0, ah)
        x.k4 = (status, flags, err)
        x.rs = (cells15, [int((b.temp + 273.1) * 10)] * 5, b.current / b.modules, int(b.voltage * 1000),
                b.module_ah * 1000, int(b.module_ah * 1000 * b.soc / 100.0), True)
        x.lim = (b.chg_limit_a / b.modules, b.dischg_limit_a / b.modules)
        v.mods.append(x)
    return v


def _packs_view(b, packs):
    """derived from the module table the way a Pylontech V2.3 master does it
    (docs/batteries/pylontech-can-protocol.md): counts, lowest / highest and where, ORed flags"""
    b.sync()
    v = _View()
    n = len(packs)
    on = [p for p in packs if not p.offline]
    v.modules, v.soc, v.soh = n, b.soc, b.soh
    v.v356 = (int(b.voltage * 100), int(b.current * 10), int(b.temp * 10))
    cells = [p.cells(b.current) for p in packs]
    idx = [i for i, p in enumerate(packs) if not p.offline] or list(range(n))
    i_lo = min(idx, key=lambda i: (cells[i][0], i))
    i_hi = min(idx, key=lambda i: (-cells[i][1], i))
    t_lo = min(idx, key=lambda i: (round(packs[i].temp), i))
    t_hi = min(idx, key=lambda i: (-round(packs[i].temp), i))
    v.cells = (cells[i_lo][0] & 0xFFFF, cells[i_hi][1] & 0xFFFF)
    v.t373 = (int(round(packs[t_lo].temp)) + 273, int(round(packs[t_hi].temp)) + 273)   # as set, no spread
    v.where = tuple('01%02X' % (i + 1) for i in (i_lo, i_hi, t_lo, t_hi))
    alarm = bytearray(4)
    for p in packs:
        st, fl, _ = p.bits
        for bit, (byte, b_) in _STATUS_359.items():
            if st & (1 << bit):
                alarm[byte] |= 1 << b_
        if fl & 0x80:
            alarm[3] |= 0x08                                  # internal communication fail
    v.alarm = bytes(alarm)
    # 0x37A..0x37F: the first three modules with an alarm or a protection, (state word, where)
    v.alarmed = []
    for i, p in enumerate(packs):
        st, fl, _ = p.bits
        if (st & 0x3FBF or fl & 0x80) and len(v.alarmed) < 3:
            v.alarmed.append((_word_35a(st), '01%02X' % (i + 1)))
    v.capacity = sum(p.ah for p in packs)
    online = sum(1 for p in packs if p.accepts(1) or p.accepts(-1))
    v.counts = (online, sum(1 for p in packs if not p.accepts(1)),
                sum(1 for p in packs if not p.accepts(-1)), n - online)
    v.limits = b.limits()
    v.flags35c = (0x80 if v.limits[0] > 0 else 0) | (0x40 if v.limits[1] > 0 else 0) | (0x20 if b.soc < 10 else 0)
    d = 1 if b.current > 0 else -1
    take = sum(p.ah for p in packs if p.accepts(d)) or 1
    n_chg = sum(1 for p in packs if p.accepts(1)) or 1
    n_dis = sum(1 for p in packs if p.accepts(-1)) or 1
    v.mods = []
    for m, p in enumerate(packs, 1):
        lo, hi = cells[m - 1]
        t = int(p.temp * 10)
        cur = b.current * p.ah / take if p.accepts(d) else 0.0
        x = _Mod()
        x.m, x.answers = m, p.answers
        x.k1 = (lo, hi, int(cur * 10), int(b.voltage * 100))
        x.k2 = (t, t, t + 30 if p.ah != 50 else -1000, t + 20)     # its cells all at the set temperature
        x.k3 = (0, int(p.soc), b.soh if m == 1 else 0, p.ah)
        x.k4 = p.bits
        mid = int(_stack_voltage(p.soc, b.current) * 1000 / 15)
        cells15 = [mid] * 15
        cells15[0], cells15[1] = lo, hi
        x.rs = (cells15, [int((p.temp + 273.1) * 10)] * 5, cur, int(b.voltage * 1000), p.ah * 1000,
                int(p.ah * 1000 * p.soc / 100.0), not p.offline)
        # RS485 0x92: the stack limit shared by the modules that take that direction
        x.lim = (v.limits[0] / n_chg if p.accepts(1) else 0.0, v.limits[1] / n_dis if p.accepts(-1) else 0.0)
        v.mods.append(x)
    return v


class PylonCan:
    """Broadcasts the Pylontech frame set once per period on the CAN controller."""

    def __init__(self, can, battery, clock, log=None, period_s=1.0):
        self.can = can
        self.battery = battery
        self.clock = clock
        self.log = log or (lambda s: None)
        from .periph import CCLK
        self.period = int(period_s * CCLK)
        self.cclk = CCLK
        self.next = 0
        self.tx_seen = {}
        self.got_zero_305 = False       # the battery's flags "inverter present" / "Victron"
        self.got_vic_307 = False
        self.module_requests = []      # (cycles, 0x4000000 / 0x5000000) the inverter sent, the last 200
        self.pace_index = 0            # EcoWorthy: the next frame of its cycle
        can.on_tx = self.on_inverter_frame

    def on_inverter_frame(self, cid, data, ext):
        self.tx_seen[cid] = data.hex()
        b = self.battery
        if not (b.talking() and b.can_enabled):
            return
        if ext:
            if cid in (0x4000000, 0x5000000):
                self.module_requests.append((self.clock(), cid))
                del self.module_requests[:-200]
            if b.pace_packs is not None:
                return                  # the Pace BMS has no CAN receive handler
            if b.answers_module_requests and not b.pace and cid in (0x4000000, 0x5000000):
                self.module_reply(cid)
            return
        if b.pace_packs is not None:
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
        b = self.battery
        ps = b.pace_packs                   # read once: the GUI thread may switch the battery type
        if ps is not None:
            # EcoWorthy: one frame per 200 ms send tick, the cycle of 8 over and over
            self.next = now + self.period // 5
            if b.online and not b.pace_state.asleep:
                b.pace_pass(self.period / 5 / self.cclk)     # its own clock runs whatever the inverter does
            if not (b.talking() and b.can_enabled):
                self.pace_index = 0         # after a restart (woken, reconnected) the cycle begins anew
                return
            b._sync_pace(ps)
            fr = pace.frames(ps, b.pace_state, b.pace_params, b.soc)
            cid, data = fr[self.pace_index % len(fr)]
            self.pace_index = (self.pace_index + 1) % len(fr)
            self.can.send_frame(cid, data)
            return
        self.next = now + self.period
        if not (b.talking() and b.can_enabled):
            self.got_zero_305 = self.got_vic_307 = False      # off: the flags are gone
            return
        v = _view(b)
        self.can.send_frame(0x351, struct.pack('<HhhH', int(b.chg_voltage * 10), int(v.limits[0] * 10),
                                               int(v.limits[1] * 10), int(b.dischg_voltage * 10)))
        fw = b.firmware and not b.pace
        self.can.send_frame(0x355, struct.pack('<HH', int(v.soc), v.soh)
                            + (struct.pack('<HH', b.cycles, 15 * v.modules) if fw else
                               bytes(4) if b.pace else b''))
        self.can.send_frame(0x356, struct.pack('<hhh', *v.v356))
        self.can.send_frame(0x359, v.alarm + (bytes((v.modules, ord('p'), ord('N'), 0)) if b.pace
                                              else bytes((v.modules, ord('P'), ord('N')))))
        self.can.send_frame(0x35C, bytes((v.flags35c, 0)))
        self.can.send_frame(0x35E, b'PYLON' + (bytes((b.firmware[0], b.firmware[1], 0)) if fw else b'   '))
        # lowest / highest cell voltage (mV) and temperature (K): sent by recent battery
        # firmware; the vendor's inverter firmware ignores it, the Community Edition shows it
        if b.ext_needs_305_307 and not b.pace and not (self.got_zero_305 and self.got_vic_307):
            return
        lo, hi = v.cells
        self.can.send_frame(0x373, struct.pack('<HHHH', lo, hi, *v.t373))
        for cid, where in zip((0x374, 0x375, 0x376, 0x377), v.where):
            if where is not None and not b.pace:
                self.can.send_frame(cid, where.encode('latin1')[:8].ljust(8, bytes(1)))
        if fw or b.pace:
            self.can.send_frame(0x379, struct.pack('<I', v.capacity))
        if fw and v.counts is not None:
            self.can.send_frame(0x372, struct.pack('<HHHH', *v.counts))
        if fw and v.alarmed is not None:
            for k in range(3):
                w, where = v.alarmed[k] if k < len(v.alarmed) else (0x02AAAAAA, '')
                self.can.send_frame(0x37A + 2 * k, struct.pack('<II', w, 0))
                self.can.send_frame(0x37B + 2 * k, where.encode('latin1').ljust(8, bytes(1)))


def _module_frames(b, cid):
    """the reply of a V2.3 master to 0x4000000 / 0x5000000: [(29-bit id, 8 bytes)]"""
    out = []
    for x in _view(b).mods:
        if not x.answers:
            continue
        m = x.m
        base = (cid & 0x0F000000) + 0x10000 + m * 0x100
        if cid == 0x4000000:
            out += [(base + 1, struct.pack('<HHhH', *x.k1)), (base + 2, struct.pack('<hhhh', *x.k2)),
                    (base + 3, struct.pack('<HHHH', *x.k3)), (base + 4, struct.pack('<HBBI', x.k4[0], 0, x.k4[1], x.k4[2]))]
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
        if not (b.talking() and b.rs485_enabled):
            return
        if b.pace_packs is not None:
            return self.handle_pace(adr, cid2)
        idx = adr - 2
        v = _view(b)
        if idx < 0 or idx >= v.modules or not v.mods[idx].rs[6]:
            return
        self.requests += 1
        cells, temps, cur, v_mv, cap_mah, rem_mah, _ = v.mods[idx].rs
        if cid2 == 0x42:
            info = bytes((0x11, adr, 15))
            info += b''.join(struct.pack('>H', c & 0xFFFF) for c in cells)
            info += bytes((5,)) + b''.join(struct.pack('>H', t) for t in temps)
            info += struct.pack('>hHH', int(cur * 10), v_mv & 0xFFFF, rem_mah & 0xFFFF)
            info += bytes((2,)) + struct.pack('>HH', cap_mah & 0xFFFF, b.cycles)
            out = pylon_frame(adr, 0x46, 0, info)
        elif cid2 == 0x92:
            per_chg, per_dis = v.mods[idx].lim
            info = bytes((adr,)) + struct.pack('>HHhhB', int(b.chg_voltage * 1000), int(b.dischg_voltage * 1000),
                                               int(per_chg * 10), -int(per_dis * 10), 0xC0)
            out = pylon_frame(adr, 0x46, 0, info)
        else:
            out = pylon_frame(adr, 0x46, 4, b'')     # RTN 4 = CID2 invalid
        self.uart.feed(out, 300_000)

    def handle_pace(self, adr, cid2):
        """Pace's PYLON RS485: 0x42 per pack (16 cells), no 0x92 (RTN 4); a host talking holds off
        the 24 h sleep"""
        b = self.battery
        packs = b.pace_packs
        idx = adr - 2
        if packs is None or idx < 0 or idx >= len(packs) or packs[idx].offline:
            return                      # the pack at that address must be there (rs485_pylon_frame)
        self.requests += 1
        b.pace_state.host_quiet_s = 0.0
        p = packs[idx]
        if cid2 == 0x42:
            lo, hi = p.cells()
            mid = int(round(pace._rest_cell(p.soc) * 1000 + p.current * 0.5))
            cells = [mid] * pace.CELLS
            cells[0], cells[1] = lo, hi
            info = bytes((0x11, adr, pace.CELLS)) + b''.join(struct.pack('>H', c & 0xFFFF) for c in cells)
            info += bytes((5,)) + b''.join(struct.pack('>H', int((p.temp + 273.1) * 10)) for _ in range(5))
            # above 65 Ah the 16-bit fields read 0xFFFF and the capacities follow in 3 bytes (user
            # defined 4), as Pylontech's protocol does; how the Pace firmware fills them: not checked
            cap = pace.PACK_AH * 1000
            rem = int(cap * p.soc / 100.0)
            info += struct.pack('>hHH', int(p.current * 10), int(p.voltage() * 1000) & 0xFFFF, 0xFFFF)
            info += bytes((4,)) + struct.pack('>HH', 0xFFFF, b.cycles)
            info += rem.to_bytes(3, 'big') + cap.to_bytes(3, 'big')
            out = pylon_frame(adr, 0x46, 0, info)
        else:
            out = pylon_frame(adr, 0x46, 4, b'')     # RTN 4 = CID2 invalid (no 0x92 on a Pace BMS)
        self.uart.feed(out, 300_000)
