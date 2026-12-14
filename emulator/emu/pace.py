# SPDX-License-Identifier: 0BSD
"""EcoWorthy 48V 314Ah battery (Shenzhen Pace BMS, firmware P21887 V130 2.10) on its PYLON CAN setting.

Behaviour from the decompiled firmware: the master (DIP address 1)
sends one frame every 200 ms - 0x359, 0x351, 0x355, 0x356, 0x35C, 0x35E, 0x373, 0x379, all DLC 8,
a cycle of 1.6 s - and listens to nothing (no CAN receive handler: 0x305 / 0x307 and the module
requests change nothing). Limits, 0x35C flags and 0x359 bits follow bms_summary_update /
pylon_359_protection / pylon_359_alarm; protections and alarms come from the packs' own cells,
voltage and temperature (protect_voltage_check) or from a condition set by hand. A single pack
sleeps after 24 h below 0.5 A (sleep_check_idle24h) until its button is pressed.

The thresholds live in the battery's parameter page, not in the firmware file: PACE_PARAMS are
assumed values (16 x 3.55 V = 56.8 V charge voltage, 100 A per pack). Simplified: protections
trip at once (the firmware waits 10 checks), no current-based automatic protection, no balancing.
"""
import struct

CELLS = 16
PACK_AH = 314
MAX_PACKS = 15                  # the master polls addresses 2..15

PACE_PARAMS = {
    'cell_high_alarm': 3550, 'cell_ov': 3600, 'cell_ov_release': 3380,      # mV (OV: PowerMega 314 manual)
    'cell_low_alarm': 2900, 'cell_uv': 2700, 'cell_uv_release': 2950,      # UV: manual
    'pack_high_alarm': 56.8, 'pack_ov': 58.4, 'pack_ov_release': 54.0,      # V (OV / UV: manual)
    'pack_low_alarm': 46.4, 'pack_uv': 43.2, 'pack_uv_release': 47.2,
    'chg_curr_alarm': 110, 'dis_curr_alarm': 160,                           # A, per pack
    'chg_ot': 60, 'chg_ot_release': 50, 'chg_ut': 0, 'dis_ut': -20,        # C, protections
    'dis_ot': 60,                                    # chg_ot 60 / 50: manual
    'temp_high_alarm': 50, 'temp_low_alarm': 3,                             # C, alarms
}

# a condition set by hand = the protection / alarm flags it raises (ORed with the automatic ones)
CONDITIONS = {
    'OK': (),
    'Not on the link': ('offline',),
    'Cell over voltage': ('cell_ov',),
    'Pack over voltage': ('pack_ov',),
    'Cell under voltage': ('cell_uv',),
    'Pack under voltage': ('pack_uv',),
    'Charge over current': ('chg_oc',),
    'Discharge over current': ('dis_oc',),
    'Short circuit': ('short',),
    'Charge over temperature': ('chg_ot',),
    'Charge under temperature': ('chg_ut',),
    'Discharge over temperature': ('dis_ot',),
    'Discharge under temperature': ('dis_ut',),
    'BMS fault': ('fault',),
    'Cell high alarm': ('cell_high',),
    'Pack high alarm': ('pack_high',),
    'Cell low alarm': ('cell_low',),
    'Pack low alarm': ('pack_low',),
    'Charge current alarm': ('chg_curr',),
    'Discharge current alarm': ('dis_curr',),
    'High temperature alarm': ('temp_high',),
    'Low temperature alarm': ('temp_low',),
}
BLOCK_CHG = {'cell_ov', 'pack_ov', 'chg_oc', 'chg_ot', 'chg_ut', 'fault'}           # mask 0x95 / 0x75
BLOCK_DIS = {'cell_uv', 'pack_uv', 'dis_oc', 'short', 'dis_ot', 'dis_ut', 'fault'}   # mask 0x6a / 0x7a
HALVE_CHG = {'cell_high', 'pack_high', 'chg_curr'}                                 # alarm & 0x15
HALVE_DIS = {'cell_low', 'pack_low', 'dis_curr'}                                   # alarm & 0x2a
# 0x359 (byte, bit): never over voltage (0.1) nor high voltage (2.1); no flag for a short circuit
FLAG_359 = {'cell_uv': (0, 2), 'pack_uv': (0, 2), 'chg_ot': (0, 3), 'dis_ot': (0, 3), 'chg_ut': (0, 4),
            'dis_ut': (0, 4), 'dis_oc': (0, 7), 'chg_oc': (1, 0), 'fault': (1, 3),
            'cell_low': (2, 2), 'pack_low': (2, 2), 'temp_high': (2, 3), 'temp_low': (2, 4),
            'dis_curr': (2, 7), 'chg_curr': (3, 0)}


def _num(x, lo, hi, default):
    if isinstance(x, bool):
        return default
    try:
        x = float(x)
    except (TypeError, ValueError):
        return default
    return max(lo, min(hi, x)) if x == x and abs(x) != float('inf') else default


def _rest_cell(soc):
    """open-circuit cell voltage (V) of LFP at a SOC (%)"""
    s = max(0.0, min(100.0, soc))
    if s < 5:
        return 2.80 + s / 5 * 0.40
    if s < 95:
        return 3.20 + (s - 5) / 90 * 0.13
    return 3.33 + (s - 95) / 5 * 0.12


class PacePack:
    """One EcoWorthy pack (a row of the table; row 1 = DIP address 1 = the master).
    Same fields as bms.Pack so the GUI table and settings.json treat both alike."""
    FIELDS = ('model', 'soc', 'temp', 'cell_min_mv', 'cell_max_mv', 'condition', 'answers')
    MODELS = ('EW314',)

    def __init__(self, model='EW314', soc=65.0, temp=25.0, cell_min_mv=None, cell_max_mv=None,
                 condition='OK', answers=True):
        self.model = 'EW314'
        self.soc = _num(soc, 0.0, 100.0, 65.0)
        self.temp = _num(temp, -40.0, 90.0, 25.0)
        self.cell_min_mv = None if cell_min_mv in (None, '') else _mv(cell_min_mv)
        self.cell_max_mv = None if cell_max_mv in (None, '') else _mv(cell_max_mv)
        self.condition = condition if condition in CONDITIONS else 'OK'
        self.answers = answers if isinstance(answers, bool) else True
        self.auto = set()           # protections / alarms it found itself (not saved)
        self.current = 0.0          # its share of the current, A (not saved)

    ah = PACK_AH

    @property
    def offline(self):
        return self.condition == 'Not on the link'

    @property
    def flags(self):
        return set(CONDITIONS[self.condition]) | self.auto

    def accepts(self, direction):
        if self.offline:
            return False
        return not (self.flags & (BLOCK_CHG if direction > 0 else BLOCK_DIS))

    def cells(self, current=None):
        """(lowest, highest) cell mV: by hand, else from the SOC and its current - the highest cell
        climbs steeply at the top of a charge (more with more current), the lowest drops at the
        bottom of a discharge"""
        i = self.current if current is None else current
        k = min(1.0, abs(i) / 20.0)
        ir = i * 0.0005
        hi = _rest_cell(self.soc + 1) + ir + 0.010
        if i > 0:
            hi += (max(0.0, self.soc + 1 - 90) / 10) ** 3 * 0.35 * k
        lo = _rest_cell(self.soc - 1) + ir
        if i < 0:
            lo -= (max(0.0, 10 - (self.soc - 1)) / 10) ** 3 * 0.4 * k
        lo_mv = int(round(lo * 1000)) if self.cell_min_mv is None else self.cell_min_mv
        hi_mv = int(round(hi * 1000)) if self.cell_max_mv is None else self.cell_max_mv
        return min(lo_mv, hi_mv), max(lo_mv, hi_mv)

    def voltage(self, current=None):
        i = self.current if current is None else current
        lo, hi = self.cells(i)
        mid = _rest_cell(self.soc) + i * 0.0005
        # 14 cells at the middle value, plus the lowest and the highest
        return round((mid * 1000 * (CELLS - 2) + lo + hi) / 1000.0, 2)

    def check(self, p):
        """protect_voltage_check: the automatic protections and alarms, with their release values"""
        lo, hi = self.cells()
        v = self.voltage()
        t = self.temp
        a = self.auto

        def hyst(name, on, off):
            if on:
                a.add(name)
            elif off:
                a.discard(name)
        hyst('cell_ov', hi > p['cell_ov'], hi < p['cell_ov_release'])
        hyst('cell_high', hi > p['cell_high_alarm'], hi < p['cell_high_alarm'] - 100)
        hyst('cell_uv', lo < p['cell_uv'], lo > p['cell_uv_release'])
        hyst('cell_low', lo < p['cell_low_alarm'], lo > p['cell_low_alarm'] + 100)
        hyst('pack_ov', v > p['pack_ov'], v < p['pack_ov_release'])
        hyst('pack_high', v > p['pack_high_alarm'], v < p['pack_high_alarm'] - 1.0)
        hyst('pack_uv', v < p['pack_uv'], v > p['pack_uv_release'])
        hyst('pack_low', v < p['pack_low_alarm'], v > p['pack_low_alarm'] + 1.0)
        hyst('chg_ot', t > p['chg_ot'], t < p.get('chg_ot_release', p['chg_ot'] - 5))
        hyst('chg_ut', t < p['chg_ut'], t > p['chg_ut'] + 5)
        hyst('dis_ot', t > p['dis_ot'], t < p['dis_ot'] - 5)
        hyst('dis_ut', t < p['dis_ut'], t > p['dis_ut'] + 5)
        hyst('temp_high', t > p['temp_high_alarm'], t < p['temp_high_alarm'] - 5)
        hyst('temp_low', t < p['temp_low_alarm'], t > p['temp_low_alarm'] + 3)

    def to_dict(self):
        return {k: getattr(self, k) for k in self.FIELDS}

    @classmethod
    def from_dict(cls, d):
        d = d if isinstance(d, dict) else {}
        return cls(**{k: d[k] for k in cls.FIELDS if k in d})

    def copy(self):
        return PacePack.from_dict(self.to_dict())


def _mv(x):
    v = _num(x, 2000, 4000, None)
    return None if v is None else int(v)


class PaceState:
    """what the master keeps between passes: the 0x35C latches and the sleep timer"""
    SLEEP_S = 24 * 3600.0

    def __init__(self):
        self.chg_full_latch = False     # all blocked at average SOC >= 100 %: off until < 96 %
        self.dis_low_latch = False      # lowest SOC < 10 %: off until > 14 %
        self.force5 = self.force4 = False
        self.sleep_enabled = True       # the stored flag (EEPROM): on by default
        self.idle_s = 0.0               # the 24 h timer
        self.host_quiet_s = 1e9         # since a serial (RS485) host last talked
        self.asleep = False

    def wake(self):
        """the battery's button"""
        self.asleep = False
        self.idle_s = 0.0

    def reset(self):
        """a restart of the BMS: awake, latches and timers cleared (the stored sleep flag stays)"""
        flag = self.sleep_enabled
        self.__init__()
        self.sleep_enabled = flag


def on_link(packs):
    """the packs the master sees: itself (row 1) and the slaves on the parallel link"""
    return [p for p in packs if not p.offline]


def master_on(packs):
    return bool(packs) and not packs[0].offline


def stack_voltage(packs):
    on = on_link(packs)
    return min(p.voltage() for p in on) if on else 0.0


def update(packs, st, params, current, dt, single, move=True, sleep=True):
    """move=True: share the current among the packs and move their SOC (the inverter's power step);
    then one pass of the master: check the packs, the 0x35C latches and, with sleep=True, the 24 h
    timer (the battery's own clock: the CAN send tick). current: A for the stack (+ = charging).
    Returns the current that flowed."""
    on = on_link(packs)
    if move:
        d = 1 if current > 0 else -1
        take = [p for p in on if p.accepts(d) and (p.soc < 100.0 if d > 0 else p.soc > 0.0)]
        if not take or current == 0:
            current = 0.0 if not take else current
        ah = sum(p.ah for p in take) or 1
        for p in packs:
            p.current = current * p.ah / ah if p in take else 0.0
        if current:
            dsoc = 100.0 * current * dt / 3600.0 / ah
            for p in take:
                p.soc = max(0.0, min(100.0, p.soc + dsoc))
    for p in packs:
        p.check(params)
    if on:
        # whole percent, as the firmware and 0x355 have them
        avg = int(sum(p.soc for p in on) / len(on))
        low = int(min(p.soc for p in on))
        if not any(p.accepts(1) for p in on) and avg >= 100.0:
            st.chg_full_latch = True
        elif avg < 96.0:
            st.chg_full_latch = False
        if low < 10.0:
            st.dis_low_latch = True
        elif low > 14.0:
            st.dis_low_latch = False
        v = stack_voltage(packs)
        under = v < params['pack_low_alarm']
        if 5 <= low <= 9 or under:
            st.force5 = True
        if 9 <= low <= 13 or under:
            st.force4 = True
        if low > 29 and not under:
            st.force5 = st.force4 = False
    if not sleep:
        return current
    # 24 h sleep: one pack only (a parallel link keeps both ends awake); RS485 polls hold it off
    st.host_quiet_s += dt
    fault = any('fault' in p.flags for p in packs)
    if single and st.sleep_enabled and not st.asleep and (
            (abs(current) < 0.5 and st.host_quiet_s >= 15.0) or fault):
        st.idle_s += dt
        if st.idle_s >= st.SLEEP_S:
            st.asleep = True
    else:
        st.idle_s = 0.0
    return current


def limits(packs, st, params):
    """(charge A, discharge A, 0x35C flags) as bms_summary_update"""
    on = on_link(packs)
    if not on:
        return 0.0, 0.0, 0
    n_chg = sum(1 for p in on if p.accepts(1))
    n_dis = sum(1 for p in on if p.accepts(-1))
    flags = 0
    chg_en = n_chg > 0 and not st.chg_full_latch
    dis_en = n_dis > 0 and not st.dis_low_latch
    chg = (params['chg_curr_alarm'] - 10) * n_chg if chg_en else 0.0
    dis = (params['dis_curr_alarm'] - 10) * n_dis if dis_en else 0.0
    if any(p.flags & HALVE_CHG for p in on):
        chg /= 2
    if any(p.flags & HALVE_DIS for p in on):
        dis /= 2
    if chg_en:
        flags |= 0x80
    if dis_en:
        flags |= 0x40
    if st.force5:
        flags |= 0x20
    if st.force4:
        flags |= 0x10
    return float(chg), float(dis), flags


def frames(packs, st, params, soc_avg):
    """the eight frames of one cycle, in the order the firmware sends them: [(id, 8 bytes)]"""
    on = on_link(packs)
    chg, dis, flags = limits(packs, st, params)
    prot = bytearray(2)
    alarm = bytearray(2)
    for p in on:
        for f in p.flags:
            if f in FLAG_359:
                byte, bit = FLAG_359[f]
                (prot if byte < 2 else alarm)[byte % 2] |= 1 << bit
    cells = [p.cells() for p in on] or [(0, 0)]
    temps = [p.temp for p in on] or [0.0]
    cur = sum(p.current for p in on)
    t_avg = sum(temps) / len(temps)
    out = [
        (0x359, bytes(prot) + bytes(alarm) + bytes((len(on), ord('p'), ord('N'), 0))),
        (0x351, struct.pack('<HHHH', int(round(params['pack_high_alarm'] * 10)), int(chg * 10), int(dis * 10),
                            int(round(params['pack_low_alarm'] * 10)))),
        (0x355, bytes((int(soc_avg), 0, 100, 0)) + bytes(4)),
        (0x356, struct.pack('<hhh', int(stack_voltage(packs) * 100), int(cur * 10), int(t_avg * 10)) + bytes(2)),
        (0x35C, bytes((flags,)) + bytes(7)),
        (0x35E, b'PYLON   '),
        (0x373, struct.pack('<HHHH', min(c[0] for c in cells), max(c[1] for c in cells),
                            int(round(min(temps))) + 273, int(round(max(temps))) + 273)),
        (0x379, struct.pack('<I', PACK_AH * len(on)) + bytes(4)),
    ]
    return out


def packs_from_settings(s):
    st = s.get('stack') if isinstance(s.get('stack'), dict) else None
    rows = st.get('pace_packs') if st else None
    if isinstance(rows, list) and rows:
        return [PacePack.from_dict(d) for d in rows[:MAX_PACKS]]
    return [PacePack()]
