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
    print('%d checks, %d failed' % (len(results), results.count(False)))
    return 1 if False in results else 0


if __name__ == '__main__':
    sys.exit(main())
