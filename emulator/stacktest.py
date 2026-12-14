# SPDX-License-Identifier: 0BSD
"""Checks of the emulated Pylontech battery (emu/bms.py) without a firmware image (a few seconds).

  python stacktest.py            compare with stack_golden.json, check the module table (packs)
  python stacktest.py --record   write stack_golden.json from the code as it is (only when a change
                                 of the frames is intended)

The golden file holds every frame the battery sends for a set of stack-level setups (the way the
release tests drive it, Battery.packs None): CAN broadcast, the replies to 0x4000000 / 0x5000000,
RS485 0x42 / 0x92 per address and the SOC after some charging. The module table (Battery.packs)
must leave them byte for byte unchanged.
"""
import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from emu import bms                      # noqa: E402

GOLDEN = os.path.join(HERE, 'stack_golden.json')
results = []


def check(name, ok, detail=''):
    results.append(ok)
    print('%s  %s %s' % ('PASS' if ok else 'FAIL', name, '' if ok else detail))


class FakeCan:
    def __init__(self):
        self.on_tx = None
        self.out = []

    def send_frame(self, cid, data, ext=False):
        self.out.append(('%X' % cid, bytes(data).hex(), bool(ext)))


class FakeUart:
    def __init__(self):
        self.on_tx = None
        self.out = []

    def feed(self, data, delay=0):
        self.out.append(bytes(data).decode('latin1'))


def rs485_request(adr, cid2):
    body = '%02X%02X%02X%02X%04X' % (0x20, adr, 0x46, cid2, 0)
    return ('~' + body + '%04X' % bms._chksum(body) + '\r').encode()


# stack-level setups as the release tests use them (firmware/tools/releasetest.py _stack7 etc.)
def setups():
    def s7(b):
        b.modules, b.module_caps, b.firmware, b.cycles, b.soc = 7, [100, 74, 50, 50, 50, 50, 100], (2, 3), 882, 82
        b.cell_min_where, b.cell_max_where, b.temp_min_where, b.temp_max_where = "0105", "0101", "0101", "010C"
        b.cell_min_mv, b.cell_max_mv = 3310, 3345
    out = {
        'default': lambda b: None,
        'stack7': s7,
        'stack7_soc5_current': lambda b: (s7(b), setattr(b, 'soc', 5), setattr(b, 'current', -20.0)),
        'faults_all_10': lambda b: (s7(b), setattr(b, 'modules', 10), setattr(b, 'module_caps', None),
                                    setattr(b, 'faults_all', True)),
        'silent_last': lambda b: (s7(b), setattr(b, 'silent_modules', {7})),
        'no_answer': lambda b: (s7(b), setattr(b, 'answers_module_requests', False)),
        'counts_1chg': lambda b: (s7(b), setattr(b, 'module_counts', (7, 1, 0, 0))),
        'counts_off': lambda b: (s7(b), setattr(b, 'module_counts', False)),
        'pace': lambda b: (s7(b), setattr(b, 'pace', True), setattr(b, 'soh', 100), setattr(b, 'modules', 1),
                           setattr(b, 'module_caps', [314])),
        'alarm_hot': lambda b: (s7(b), setattr(b, 'alarm', [0x08, 0, 0, 0]), setattr(b, 'temp', 47.0)),
        'old_fw_cells_auto': lambda b: (setattr(b, 'modules', 3), setattr(b, 'soc', 95.0)),
        'ext_needs': lambda b: (s7(b), setattr(b, 'ext_needs_305_307', True)),
    }
    return out


def capture(setup):
    b = bms.Battery()
    setup(b)
    can = FakeCan()
    pc = bms.PylonCan(can, b, clock=lambda: 0, period_s=1.0)
    rec = {}
    pc.tick(0)
    rec['broadcast'] = can.out[:]
    if b.ext_needs_305_307:
        can.out.clear()
        pc.on_inverter_frame(0x305, bytes(8), False)
        pc.on_inverter_frame(0x307, bytes(8), False)
        pc.next = 0
        pc.tick(0)
        rec['broadcast_after_305_307'] = can.out[:]
    for cid in (0x4000000, 0x5000000):
        can.out.clear()
        pc.on_inverter_frame(cid, bytes(8), True)
        rec['reply_%X' % cid] = can.out[:]
    uart = FakeUart()
    rs = bms.PylonRs485(uart, b)
    for adr in range(2, b.modules + 3):
        for cid2 in (0x42, 0x92, 0x47):
            for ch in rs485_request(adr, cid2):
                rs.on_byte(ch)
    rec['rs485'] = uart.out[:]
    soc = []
    for w in (3000, -2500):
        for _ in range(3):
            b.apply_power(w, 60.0)
            soc.append(round(b.soc, 6))
    rec['soc_after_power'] = soc
    rec['current'] = round(b.current, 6)
    return rec


def golden():
    return {name: capture(fn) for name, fn in setups().items()}


def frames(b, extra=False):
    """{id: bytes} of one broadcast, and the reply to 0x4000000"""
    can = FakeCan()
    pc = bms.PylonCan(can, b, clock=lambda: 0)
    pc.tick(0)
    out = {int(i, 16): bytes.fromhex(d) for i, d, _ in can.out}
    can.out.clear()
    pc.on_inverter_frame(0x4000000, bytes(8), True)
    return out, [(int(i, 16), bytes.fromhex(d)) for i, d, _ in can.out]


def u16s(d):
    import struct
    return struct.unpack('<%dH' % (len(d) // 2), d)


def packs_checks():
    """the module table: every frame derived from the packs"""
    P = bms.Pack

    def stack(packs, fw=(2, 3)):
        b = bms.Battery()
        b.firmware = fw
        b.packs = packs
        return b

    # 7 modules, mixed, one with charging off, one offline, one over temperature
    packs = [P('US5000', 80), P('US3000', 70), P('US2000', 90, cell_max_mv=3480), P('US2000', 60, temp=31),
             P('US2000', 75, condition='Charging off'), P('US2000', 75, condition='Offline'),
             P('US5000', 85, temp=12, cell_min_mv=3150)]
    b = stack(packs)
    f, rep = frames(b)
    check('packs: 0x359 module count = rows', f[0x359][4] == 7, f[0x359].hex())
    check('packs: 0x379 capacity = sum of all modules (offline too)', u16s(f[0x379])[0] == 100 + 74 + 4 * 50 + 100,
          f[0x379].hex())
    on = [p for p in packs if not p.offline]
    soc = int(sum(p.soc * p.ah for p in on) / sum(p.ah for p in on))
    check('packs: 0x355 SOC = capacity-weighted mean of the online modules', u16s(f[0x355])[0] == soc,
          (u16s(f[0x355]), soc))
    check('packs: 0x372 = (6 online, 2 blocking charge, 1 blocking discharge, 1 offline)',
          u16s(f[0x372]) == (6, 2, 1, 1), u16s(f[0x372]))
    lo, hi = u16s(f[0x373])[:2]
    check('packs: 0x373 lowest / highest cell from the modules set by hand', (lo, hi) == (3150, 3480), (lo, hi))
    check('packs: 0x373 temperatures = the coldest and the hottest module, as set (K)', u16s(f[0x373])[2:] == (12 + 273, 31 + 273),
          u16s(f[0x373]))
    where = [f[i][:4].decode() for i in (0x374, 0x375, 0x376, 0x377)]
    check('packs: 0x374..0x377 name the modules that hold them', where == ['0107', '0103', '0107', '0104'], where)
    check('packs: 0x359 has internal communication fail (offline module)', f[0x359][3] & 0x08, f[0x359].hex())
    ids = sorted({(i >> 8) & 0xFF for i, _ in rep})
    check('packs: the offline module is still in the 0x4000000 reply', ids == list(range(1, 8)), ids)
    k4 = {(i >> 8) & 0xFF: d for i, d in rep if i & 0xFF == 4}
    check('packs: module 6 reply flags = offline', k4[6][3] == 0xE0, k4[6].hex())
    check('packs: module 5 reply flags = discharge MOSFET only', k4[5][3] == 0x20, k4[5].hex())
    k3 = {(i >> 8) & 0xFF: d for i, d in rep if i & 0xFF == 3}
    check('packs: module 3 reply SOC / capacity = its own', u16s(k3[3])[1::2] == (90, 50), u16s(k3[3]))
    packs[3].answers = False
    ids = sorted({(i >> 8) & 0xFF for i, _ in frames(b)[1]})
    check('packs: "Answers" off leaves only that module out', ids == [1, 2, 3, 5, 6, 7], ids)

    # conditions -> 0x359
    b = stack([P(condition='Over temperature'), P(condition='Under voltage'), P(condition='High temperature alarm')])
    a = frames(b)[0][0x359]
    check('packs: 0x359 = OR of the modules (over temp 0.3, under voltage 0.2, high temp alarm 2.3)',
          a[0] == 0x0C and a[2] == 0x08 and a[1] == 0 and a[3] == 0, a.hex())
    f = frames(b)[0]
    slots = [(f[i][:4].hex(), f[i + 1][:4]) for i in (0x37A, 0x37C, 0x37E)]
    check('packs: 0x37A..0x37F = the modules with an alarm, state (1 = active) and where; a warning has no bit',
          slots == [('6aaaaa02', b'0101'), ('9aaaaa02', b'0102'), ('aaaaaa02', b'0103')], slots)
    f = frames(stack([P(), P()]))[0]
    check('packs: 0x37A..0x37F with no alarm: AA AA AA 02 and zeros, as on a real US5000',
          f[0x37A] == bytes.fromhex('aaaaaa0200000000') and f[0x37F] == bytes(8), (f[0x37A].hex(), f[0x37F].hex()))

    # all modules block charging: 0x351 charge 0, 0x35C charge enable off, no charging
    b = stack([P(soc=50, condition='Charging off'), P(soc=50, condition='Over voltage')])
    f = frames(b)[0]
    import struct
    chg, dis = struct.unpack('<hh', f[0x351][2:6])
    check('packs: every module blocks charging: 0x351 charge 0, discharge kept', chg == 0 and dis == 500, (chg, dis))
    check('packs: 0x35C charge enable off, discharge on', f[0x35C][0] & 0xC0 == 0x40, f[0x35C].hex())
    b.apply_power(3000, 600)
    check('packs: no charging when no module takes it', b.packs[0].soc == 50 and b.current == 0,
          (b.packs[0].soc, b.current))

    # charge spreading: only the modules that take it; SOC moves by capacity share
    b = stack([P('US5000', 50), P('US2000', 50), P('US5000', 50, condition='Charging off')])
    b.apply_power(3000, 600)
    s = [round(p.soc, 3) for p in b.packs]
    check('packs: charge goes to the modules that take it, by capacity (same SOC rate)',
          s[0] == s[1] > 50 and s[2] == 50, s)
    b.apply_power(-3000, 600)
    check('packs: the "charging off" module still discharges', b.packs[2].soc < 50, [p.soc for p in b.packs])
    # an empty module takes no discharge, a full one no charge (Fable: the charge vanished into it)
    b = stack([P('US5000', 0), P('US2000', 50)])
    b.apply_power(-2500, 600)
    s = [round(p.soc, 2) for p in b.packs]
    check('packs: an empty module is left out of discharging (the other takes it all)',
          s[0] == 0 and 15 < 50 - s[1] < 22, s)
    b = stack([P('US5000', 100), P('US2000', 50)])
    b.apply_power(2500, 600)
    check('packs: a full module is left out of charging', b.packs[0].soc == 100 and b.packs[1].soc > 65,
          [p.soc for p in b.packs])
    b = stack([P('US5000', 100), P('US2000', 100)])
    b.apply_power(2500, 600)
    check('packs: all full: no current', b.current == 0)

    # the stack SOC slider
    b = stack([P('US5000', 20), P('US2000', 90)])
    b.set_soc(55)
    check('packs: set_soc sets every module', [p.soc for p in b.packs] == [55, 55] and b.soc == 55)

    # every module offline: the battery is silent (the master is one of them)
    b = stack([P(condition='Offline'), P(condition='Offline')])
    f, rep = frames(b)
    check('packs: every module offline: no CAN', f == {} and rep == [], sorted(f))

    # RS485 0x92: the limit shared by the modules that take the direction
    b = stack([P(), P(condition='Charging off'), P()])
    uart = FakeUart()
    rs = bms.PylonRs485(uart, b)
    for adr in (2, 3):
        for ch in rs485_request(adr, 0x92):
            rs.on_byte(ch)
    import struct as _s
    lims = [_s.unpack('>hh', bytes.fromhex(r[13 + 2 + 8:13 + 2 + 16]))[0] for r in uart.out]
    check('packs: RS485 0x92 charge limit 50 A / 2 modules, 0 for the one with charging off',
          lims == [250, 0], (lims, uart.out))

    # the simulated inverter: no charging when every module has charging off
    from emu.dsp import PowerModel
    now = [0.0]
    pm = PowerModel()
    pm.clock = lambda: now[0]
    pm.pv_override = 3000
    pm.load_w = 500
    b = stack([P(soc=50, condition='Charging off'), P(soc=50, condition='Charging off')])
    for i in range(5):
        now[0] += 1.0
        pm.step(b)
    check('packs: the simulated inverter does not charge when no module takes it', pm.batt_w <= 0, pm.batt_w)
    b = stack([P(soc=50), P(soc=50)])
    for i in range(5):
        now[0] += 1.0
        pm.step(b)
    check('packs: ... and charges when they do', pm.batt_w > 0, pm.batt_w)

    # labels and bad values
    check('packs: "preset N" is spelled out', bms.condition_label('preset 1') == 'Fault 1: over volt, chg off',
          bms.condition_label('preset 1'))
    q = P.from_dict({'model': 'US2000', 'soc': float('nan'), 'temp': 'x', 'cell_min_mv': True,
                     'cell_max_mv': 3300.7, 'condition': 'Offline', 'answers': 'no'})
    check('packs: a bad field falls back on its own, the others stay',
          (q.model, q.soc, q.temp, q.cell_min_mv, q.cell_max_mv, q.condition, q.answers) ==
          ('US2000', 65.0, 25.0, None, 3300, 'Offline', True), q.to_dict())

    # older firmware: no 0x372 / 0x379 / version, as the stack-level path
    f = frames(stack([P(), P()], fw=None))[0]
    check('packs: older firmware sends no 0x372 / 0x379', 0x372 not in f and 0x379 not in f, sorted(f))

    # pace wins over the table (EcoWorthy later): no module replies
    b = stack([P(), P()])
    b.pace = True
    check('packs: pace ignores the module table', b._packs() is None and frames(b)[1] == [])

    # RS485 per address: module i at address 2 + i, its own capacity; the offline one silent
    b = stack([P('US5000', 40), P('US2000', 90), P('US3000', 60, condition='Offline')])
    uart = FakeUart()
    rs = bms.PylonRs485(uart, b)
    for adr in (2, 3, 4):
        for ch in rs485_request(adr, 0x42):
            rs.on_byte(ch)
    check('packs: RS485 answers each online module at its address, not the offline one', len(uart.out) == 2,
          len(uart.out))
    check('packs: RS485 module 2 reports 50 Ah', '%04X' % 50000 in uart.out[1] and '%04X' % 50000 not in uart.out[0])

    # settings: round trip, validation, migration from the old keys
    ps = [P('US3000', 33.5, 20, 3200, None, 'preset 4', False), P()]
    s = {'stack': bms.stack_settings(bms.STACK_KINDS[0], ps)}
    back = bms.packs_from_settings(json.loads(json.dumps(s)))
    check('settings: the module table survives a save and load', [p.to_dict() for p in back] == [p.to_dict() for p in ps])
    check('settings: kind survives', bms.stack_kind_from_settings(s) == bms.STACK_KINDS[0])
    bad = {'stack': {'kind': 'x', 'packs': [{'model': 'US9', 'soc': 'a'}, {'condition': 'nonsense', 'temp': 500}] * 20}}
    back = bms.packs_from_settings(bad)
    check('settings: bad rows fall back to defaults, at most 16', len(back) == 16 and back[1].condition == 'OK'
          and back[1].temp == 90 and back[0].model == 'US5000', [p.to_dict() for p in back[:2]])
    old = {'sliders': {'mods': 7, 'soc': 82, 'btemp': 30}, 'b_mixed': True, 'b_newfw': False}
    back = bms.packs_from_settings(old)
    check('settings: migration from the old keys (7 modules, mixed, SOC, temperature, older firmware)',
          [p.model for p in back] == ['US5000', 'US3000', 'US2000', 'US2000', 'US5000', 'US3000', 'US2000']
          and all(p.soc == 82 and p.temp == 30 for p in back)
          and bms.stack_kind_from_settings(old) == bms.STACK_KINDS[0], [p.to_dict() for p in back])


def pace_checks():
    """EcoWorthy (Pace BMS 2.10): what the real one sends and does"""
    from emu import pace
    import struct
    E = pace.PacePack
    PERIOD = 1000            # PylonCan period in "cycles": 200 ms = 200

    def stack(packs):
        b = bms.Battery()
        b.pace_packs = packs
        return b

    def run(b, ms, inv=None):
        """the CAN frames sent in ms milliseconds: [(t, id, bytes)]"""
        can = FakeCan()
        pc = bms.PylonCan(can, b, clock=lambda: 0)
        pc.period = PERIOD
        out = []
        for now in range(0, ms):
            if inv and now in inv:
                for cid, data, ext in inv[now]:
                    pc.on_inverter_frame(cid, data, ext)
            n = len(can.out)
            pc.tick(now)
            out += [(now, int(i, 16), bytes.fromhex(d)) for i, d, _ in can.out[n:]]
        return out

    def last(fr, cid):
        return [d for _, i, d in fr if i == cid][-1]

    b = stack([E(soc=60)])
    fr = run(b, 3200)
    ids = [i for _, i, _ in fr]
    check('pace: the cycle 359 351 355 356 35C 35E 373 379, one frame per 200 ms',
          ids[:8] == [0x359, 0x351, 0x355, 0x356, 0x35C, 0x35E, 0x373, 0x379] and
          [t for t, _, _ in fr[:3]] == [0, 200, 400] and len(fr) == 16, (ids, [t for t, _, _ in fr[:4]]))
    check('pace: every frame DLC 8', all(len(d) == 8 for _, _, d in fr), [(hex(i), len(d)) for _, i, d in fr[:8]])
    check('pace: never 0x372, 0x374..0x377, 0x35A', not set(ids) & {0x372, 0x374, 0x375, 0x376, 0x377, 0x35A})
    d = last(fr, 0x359)
    check('pace: 0x359 = flags, 1 pack, "pN", 0', d[4:] == b'\x01pN\x00' and d[:4] == bytes(4), d.hex())
    d = last(fr, 0x355)
    check('pace: 0x355 SOC, 0, SOH 100, 0, zeros', d == bytes((60, 0, 100, 0, 0, 0, 0, 0)), d.hex())
    d = last(fr, 0x351)
    v = struct.unpack('<HHHH', d)
    check('pace: 0x351 = 56.8 V, 100 A, 150 A, 46.4 V for one pack', v == (568, 1000, 1500, 464), v)
    check('pace: 0x35C charge and discharge enable', last(fr, 0x35C) == bytes((0xC0,)) + bytes(7), last(fr, 0x35C).hex())
    check('pace: 0x35E "PYLON" + 3 spaces', last(fr, 0x35E) == b'PYLON   ')
    check('pace: 0x379 314 Ah', last(fr, 0x379) == struct.pack('<I', 314) + bytes(4))
    check('pace: 16 cells, about 51-53 V', 50.0 < b.voltage < 54.0, b.voltage)

    # listens to nothing
    inv = {10: [(0x305, bytes(8), False), (0x307, bytes(8), False)], 20: [(0x4000000, bytes(8), True)]}
    b = stack([E(soc=60)])
    fr2 = run(b, 3200, inv)
    check('pace: 0x305 / 0x307 / 0x4000000 change nothing (no reply, same frames)',
          [(i, d) for _, i, d in fr2] == [(i, d) for _, i, d in fr])

    # several packs: SOC average, voltage lowest, current sum, temperatures over all; a slave off the link
    b = stack([E(soc=80, temp=20), E(soc=60, temp=30), E(soc=70, temp=25)])
    b.apply_power(2000, 1.0)
    fr = run(b, 1600)
    v359, v355, v356, v373, v379, v351 = (last(fr, i) for i in (0x359, 0x355, 0x356, 0x373, 0x379, 0x351))
    cur = sum(p.current for p in b.pace_packs)
    check('pace: 3 packs: count 3, 942 Ah, SOC average', v359[4] == 3 and struct.unpack('<I', v379[:4])[0] == 942
          and abs(v355[0] - 70) <= 1, (v359.hex(), v379.hex(), v355.hex()))
    check('pace: 0x356 voltage = the lowest pack, current = the sum',
          struct.unpack('<h', v356[:2])[0] == int(min(p.voltage() for p in b.pace_packs) * 100)
          and abs(struct.unpack('<h', v356[2:4])[0] - int(cur * 10)) <= 1 and cur > 0, (v356.hex(), cur))
    check('pace: 0x373 temperatures over all packs', struct.unpack('<HHHH', v373)[2:] == (293, 303), v373.hex())
    check('pace: 0x351 limits x 3 packs', struct.unpack('<HHHH', v351)[1:3] == (3000, 4500), v351.hex())
    b.pace_packs[2].condition = 'Not on the link'
    fr = run(b, 1600)
    check('pace: a slave off the link: count 2, 628 Ah, limits x 2',
          last(fr, 0x359)[4] == 2 and struct.unpack('<I', last(fr, 0x379)[:4])[0] == 628
          and struct.unpack('<HHHH', last(fr, 0x351))[1] == 2000, last(fr, 0x359).hex())
    b.pace_packs[0].condition = 'Not on the link'
    check('pace: the master off the link: silent', run(b, 1600) == [])

    # 0x359 mapping: under voltage and temperatures flagged, over voltage never
    for cond, want in (('Cell over voltage', (0, 0, 0, 0)), ('Pack over voltage', (0, 0, 0, 0)),
                       ('Cell under voltage', (0x04, 0, 0, 0)), ('Charge over temperature', (0x08, 0, 0, 0)),
                       ('Discharge over current', (0x80, 0, 0, 0)), ('Charge over current', (0, 0x01, 0, 0)),
                       ('BMS fault', (0, 0x08, 0, 0)), ('Cell high alarm', (0, 0, 0, 0)),
                       ('Cell low alarm', (0, 0, 0x04, 0)), ('High temperature alarm', (0, 0, 0x08, 0)),
                       ('Charge current alarm', (0, 0, 0, 0x01)), ('Short circuit', (0, 0, 0, 0))):
        b = stack([E(soc=60, condition=cond)])
        got = tuple(last(run(b, 1600), 0x359)[:4])
        check('pace: 0x359 for "%s"' % cond, got == want, got)

    # limits: half on a high alarm, 0 and 0x35C bit 7 off when every pack blocks charging
    b = stack([E(soc=60, condition='Cell high alarm'), E(soc=60)])
    fr = run(b, 1600)
    check('pace: a cell high alarm halves the charge limit', struct.unpack('<HHHH', last(fr, 0x351))[1:3] == (1000, 3000))
    b = stack([E(soc=60, condition='Cell over voltage'), E(soc=60)])
    check('pace: one of two packs over voltage: the other may charge',
          struct.unpack('<HHHH', last(run(b, 1600), 0x351))[1] == 1000)
    b = stack([E(soc=60, condition='Cell over voltage')])
    fr = run(b, 1600)
    check('pace: every pack blocks charging: charge 0, 0x35C bit 7 off',
          struct.unpack('<HHHH', last(fr, 0x351))[1] == 0 and last(fr, 0x35C)[0] & 0x80 == 0, last(fr, 0x35C).hex())

    # a full charge ends with an automatic over voltage trip; latch until the SOC is below 96 %
    b = stack([E(soc=97)])
    for _ in range(400):
        b.apply_power(2500, 10.0)
        if 'cell_ov' in b.pace_packs[0].auto:
            break
    p = b.pace_packs[0]
    check('pace: charging at 50 A ends with a cell over voltage trip near full', 'cell_ov' in p.auto and p.soc > 97,
          (p.soc, p.cells(), p.auto))
    check('pace: ... then the charge limit is 0', b.limits()[0] == 0)
    b2 = stack([E(soc=97)])
    for _ in range(2000):
        b2.apply_power(200, 10.0)         # about 4 A: a gentle end (Soft charge)
    p2 = b2.pace_packs[0]
    check('pace: at about 4 A it reaches 100 % without a trip', p2.soc == 100 and 'cell_ov' not in p2.auto,
          (p2.soc, p2.cells(), p2.auto))
    p.soc = 100.0
    b.apply_power(2500, 1.0)
    check('pace: full and blocked at 100 %: charging stays off (latch)', b.pace_state.chg_full_latch and b.limits()[0] == 0)
    p.soc = 97.0
    p.auto.clear()
    b.apply_power(0, 1.0)
    check('pace: ... also at 97 % with the trip released', b.limits()[0] == 0, (b.limits(), p.auto))
    p.soc = 95.0
    b.apply_power(0, 1.0)
    check('pace: ... released below 96 %', b.limits()[0] > 0)

    # low SOC: discharge off below 10 %, on above 14 %; force charge bits; 29 % clears them
    b = stack([E(soc=8)])
    b.apply_power(0, 1.0)
    c, d, f = pace.limits(b.pace_packs, b.pace_state, b.pace_params)
    check('pace: SOC 8 %: discharge 0, bit 6 off, bit 5 on', d == 0 and f & 0x40 == 0 and f & 0x20, (d, hex(f)))
    b.pace_packs[0].soc = 12
    b.apply_power(0, 1.0)
    c, d, f = pace.limits(b.pace_packs, b.pace_state, b.pace_params)
    check('pace: SOC 12 %: still off, bits 5 and 4', d == 0 and f & 0x30 == 0x30, (d, hex(f)))
    b.pace_packs[0].soc = 20
    b.apply_power(0, 1.0)
    c, d, f = pace.limits(b.pace_packs, b.pace_state, b.pace_params)
    check('pace: SOC 20 %: discharge on, force bits kept', d > 0 and f & 0x30 == 0x30, (d, hex(f)))
    b.pace_packs[0].soc = 30
    b.apply_power(0, 1.0)
    check('pace: SOC 30 %: force bits cleared', pace.limits(b.pace_packs, b.pace_state, b.pace_params)[2] & 0x30 == 0)

    # sleep: one pack, < 0.5 A for 24 h; not with two; RS485 polls hold it off; the button wakes it
    b = stack([E(soc=50)])
    for _ in range(24):
        b.apply_power(0, 1.0)
        b.pace_pass(3600.0)
    check('pace: one pack idle 24 h: asleep, silent, no voltage for the inverter',
          b.pace_state.asleep and run(b, 1600) == [] and not b.present())
    b.pace_state.wake()
    check('pace: the button wakes it', not b.pace_state.asleep and len(run(b, 1600)) == 8)
    b = stack([E(soc=50), E(soc=50)])
    for _ in range(30):
        b.pace_pass(3600.0)
    check('pace: two packs never sleep', not b.pace_state.asleep)
    b = stack([E(soc=50)])
    for _ in range(25):
        b.apply_power(0, 1.0)
        b.pace_pass(3600.0 / 2)
        b.apply_power(1000, 1.0)           # 20 A now and then
        b.pace_pass(1.0)
    check('pace: current now and then: awake', not b.pace_state.asleep)

    # RS485: 0x42 with 16 cells; 0x92 refused; a poll holds off the sleep timer
    b = stack([E(soc=50)])
    uart = FakeUart()
    rs = bms.PylonRs485(uart, b)
    for cid2 in (0x42, 0x92):
        for ch in rs485_request(2, cid2):
            rs.on_byte(ch)
    check('pace: RS485 0x42 answers with 16 cells, 0x92 with RTN 4',
          len(uart.out) == 2 and uart.out[0][7:9] == '00' and uart.out[0][17:19] == '10' and uart.out[1][7:9] == '04',
          uart.out)
    check('pace: an RS485 poll restarts the host timer', b.pace_state.host_quiet_s == 0.0)
    for _ in range(30):
        for ch in rs485_request(2, 0x42):
            rs.on_byte(ch)
        b.pace_pass(3600.0 if False else 10.0)
    check('pace: RS485 polls every 10 s hold off the sleep', b.pace_state.idle_s == 0 and not b.pace_state.asleep,
          b.pace_state.idle_s)
    b2 = stack([E(soc=50)])
    can = FakeCan()
    pc = bms.PylonCan(can, b2, clock=lambda: 0)
    pc.period = PERIOD
    pc.cclk = PERIOD                      # 1000 "cycles" a second: a pass is 0.2 s
    b2.pace_state.idle_s = b2.pace_state.SLEEP_S - 1.0
    for now in range(0, 2000):
        pc.tick(now)
    check('pace: the sleep timer runs on the battery\'s own clock (no power steps)', b2.pace_state.asleep)

    # Fable's review: RS485 by address, capacity, whole percent, restart of the cycle, reset
    b = stack([E(soc=50), E(soc=60, condition='Not on the link'), E(soc=70)])
    uart = FakeUart()
    rs = bms.PylonRs485(uart, b)
    for adr in (3, 4):
        for ch in rs485_request(adr, 0x42):
            rs.on_byte(ch)
    check('pace: RS485 address 3 (pack 2, off the link) silent, address 4 answers pack 3',
          len(uart.out) == 1 and uart.out[0][3:5] == '04', uart.out)
    info = uart.out[0][13:-5]
    tail = info[-12:]
    check('pace: RS485 0x42 capacities in 3 bytes (314 Ah, 70 %)', int(tail[6:], 16) == 314000
          and int(tail[:6], 16) == 219800 and info[-22:-20] == '04', info[-24:])
    b = stack([E(soc=14.3)])
    b.pace_state.dis_low_latch = True
    b.apply_power(0, 1.0)
    check('pace: 14.3 % does not release the discharge latch (whole percent)', b.pace_state.dis_low_latch)
    b = stack([E(soc=60)])
    can = FakeCan()
    pc = bms.PylonCan(can, b, clock=lambda: 0)
    pc.period = PERIOD
    for now in range(0, 700):
        pc.tick(now)
    b.online = False
    for now in range(700, 1000):
        pc.tick(now)
    b.online = True
    can.out.clear()
    for now in range(1000, 1300):
        pc.tick(now)
    check('pace: after a silence the cycle begins again at 0x359', can.out and can.out[0][0] == '359', can.out[:2])
    st = pace.PaceState()
    st.asleep, st.chg_full_latch, st.idle_s, st.sleep_enabled = True, True, 99.0, False
    st.reset()
    check('pace: reset wakes and clears the latches, keeps the stored flag',
          not st.asleep and not st.chg_full_latch and st.idle_s == 0 and st.sleep_enabled is False)
    b = stack([E(soc=50)])
    b.current = 20.0
    for _ in range(30):
        b.pace_pass(1.0)
    check('pace: no power steps for 5 s (DSPs silent): the sleep timer runs', b.pace_state.idle_s > 20,
          b.pace_state.idle_s)
    b.pace_state.asleep = True
    check('pace: asleep: no voltage for the inverter (present False)', not b.present() and not b.talking())

    # settings
    s = {'stack': {'kind': 'x', 'pace_packs': [E(soc=33, condition='Cell low alarm').to_dict(), {'soc': 'x'}]}}
    back = pace.packs_from_settings(json.loads(json.dumps(s)))
    check('pace: settings round trip, bad field falls back',
          [(q.soc, q.condition) for q in back] == [(33, 'Cell low alarm'), (65.0, 'OK')], [q.to_dict() for q in back])
    check('pace: no settings = one pack', len(pace.packs_from_settings({})) == 1)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--record', action='store_true')
    a = ap.parse_args()
    now = golden()
    if a.record:
        with open(GOLDEN, 'w', newline='\n') as f:
            json.dump(now, f, indent=1, sort_keys=True)
            f.write('\n')
        print('written: %s (%d setups)' % (GOLDEN, len(now)))
        return 0
    with open(GOLDEN) as f:
        old = json.load(f)
    for name in sorted(old):
        o, n = old[name], json.loads(json.dumps(now.get(name)))
        diff = [k for k in sorted(set(o) | set(n or {})) if (n or {}).get(k) != o.get(k)]
        check('stack-level setup "%s": the same frames as recorded' % name, not diff, diff)
    packs_checks()
    pace_checks()
    print('%d checks, %d failed' % (len(results), results.count(False)))
    return 1 if False in results else 0


if __name__ == '__main__':
    sys.exit(main())
