# SPDX-License-Identifier: 0BSD
"""End-to-end checks of the emulator against the real firmware image (takes ~1-2 minutes).

  python selftest.py [--shots DIR]
"""
import argparse
import json
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from emu.machine import Machine, CCLK, G       # noqa: E402

IMAGE = os.path.join(HERE, '..', 'reference', 'firmware_V360', 'ES3000firmware', 'ARM.bin')
results = []


def check(name, ok, detail=''):
    results.append(ok)
    print('%s  %s %s' % ('PASS' if ok else 'FAIL', name, detail))


def keys(m, seq, gap=0.6):
    for k in seq:
        m.click(k)
        m.run_for(gap)


def screen_has_ink(m):
    return any(m.lcd.ram)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--shots')
    a = ap.parse_args()
    tmp = tempfile.mkdtemp()
    ee = os.path.join(tmp, 'eeprom.bin')

    def shot(m, name):
        if a.shots:
            m.lcd.save_png(os.path.join(a.shots, name + '.png'), m.mem.read8(G['g_lcdColOffset']))

    # ---- 1. first boot with a blank EEPROM: setup wizard
    m = Machine(IMAGE, ee, log=None)
    m.run_for(3)
    st = m.status()
    check('DSP internal link up', st['linkOk'] == 1)
    check('LCD initialised and drawn', m.lcd.on and screen_has_ink(m))
    shot(m, '1_wizard')
    keys(m, ['ok'] * 12)          # 12 digits of the date/time editor
    keys(m, ['ok'])               # country
    keys(m, ['ok'])               # battery type (auto-detected PYLON)
    m.run_for(2)
    st = m.status()
    check('battery auto-detected as Pylontech from CAN 0x35E', st['batteryType'] == 1, str(st['batteryType']))
    check('CAN RX started after first realtime poll', st['canStarted'] == 1)
    shot(m, '2_wizard_done')
    # the DSPs' parameters in a file (GUI): a discharge depth of 90 % is there after a new start, 0x39 is not
    m.keep_dsp(ee + '.dsp')
    p = bytearray(m.dsp.params.get(0x3B, b'').ljust(64, b'\0'))
    p[18:22] = bytes((0, 90, 0, 90))
    m.dsp.params[0x3B] = m.dsp.stored[0x3B] = bytes(p)
    m.dsp.on_b2(6, bytes((0, 100, 2, 0x20)))             # live values: in the RAM copy only
    m.dsp.params[0x39] = bytes((0, 0x80))
    m.save()
    n = Machine(IMAGE, ee, log=None)
    n.keep_dsp(ee + '.dsp')
    n.run_for(12)
    b = G['g_bms']
    got = n.mem.read16(b + 0x12), n.mem.read16(b + 0x14), n.dsp.model.depth_off, n.dsp.params[0x39]
    kept = json.load(open(ee + '.dsp'))['3B'] == p.hex() != m.dsp.params[0x3B].hex()
    check('DSP parameters kept: discharge depth 90 % after a new start', kept and got == (90, 90, 90, bytes(2)), str((kept, got)))
    n = Machine(IMAGE, os.path.join(tmp, 'none.bin'), log=None)
    n.keep_dsp(ee + '.dsp')
    check('... not used without the settings EEPROM (first boot)', 0x3B not in n.dsp.params)
    with open(ee + '.dsp', 'w') as f:
        f.write('{"3B": 5')
    n = Machine(IMAGE, ee, log=None)
    n.keep_dsp(ee + '.dsp')
    check('... a damaged file is left out', 0x3B not in n.dsp.params)

    # ---- 2. second boot: init screen, then home
    m = Machine(IMAGE, ee, log=None)
    m.dsp.model.pv_override = 3000      # independent of the host's time of day
    m.run_for(12)
    shot(m, '3_home')
    regs = m.modbus_regs()
    check('home screen reached (init countdown elapsed)', m.r8('g_menuSel') == 0 and screen_has_ink(m))
    check('Modbus 0x206 grid voltage 230.0 V', regs[6] == 2300, str(regs[6]))
    check('Modbus 0x210 SOC from battery', 60 <= regs[0x10] <= 70, str(regs[0x10]))
    check('charging: charge LED on, fault LED off', m.leds['CHARGE'] == 1 and m.leds['FAULT'] == 0, str(m.leds))
    bms_v = m.mem.read16(G['g_bms'] + 0x2E)
    check('g_bms.voltage from CAN 0x356', abs(bms_v / 10 - m.battery.voltage) < 0.6, '%d' % bms_v)

    # ---- 3. menus
    keys(m, ['back'])
    shot(m, '4_main_menu')
    keys(m, ['ok'])
    shot(m, '5_settings')
    check('settings list opened', m.r8('g_menuSel') == 0)
    keys(m, ['ok'])
    shot(m, '6_password')
    keys(m, ['back', 'back', 'back'])

    # ---- 4. discharge
    m.dsp.model.pv_override = 0
    m.dsp.model.load_w = 2500
    m.run_for(8)
    st = m.status()
    check('discharging state 4', st['state'] == 4, str(st['state']))
    check('discharging: discharge LED on', m.leds['DISCHARGE'] == 1, str(m.leds))
    shot(m, '7_discharge')

    # ---- 4b. grid over-voltage: the DSP trips, the ARM shows GridOVP
    m.dsp.model.grid_v = 270
    m.run_for(6)
    st = m.status()
    regs = m.modbus_regs()
    check('grid 270 V: Modbus fault1 bit0 (GridOVP), state 6 Fault',
          regs[1] & 1 and st['state'] == 6, 'fault1 %04X state %d' % (regs[1], st['state']))
    check('grid 270 V: fault LED on, battery idle', m.leds['FAULT'] == 1 and m.dsp.model.batt_w == 0,
          '%s %d W' % (m.leds, m.dsp.model.batt_w))
    shot(m, '7b_grid_ovp')
    m.dsp.model.grid_v = 230
    m.run_for(5)
    check('grid back: state 1 Check during reconnect', m.status()['state'] == 1, str(m.status()['state']))
    m.run_for(62)
    check('grid back: running again after reconnect delay', m.status()['state'] == 4 and m.leds['FAULT'] == 0,
          '%d %s' % (m.status()['state'], m.leds))

    # ---- 5. Pylontech over RS485 when the battery stops talking CAN
    m.battery.can_enabled = False
    n0 = m.pylon_485.requests
    m.run_for(90)
    check('RS485 Pylontech fallback polled', m.pylon_485.requests > n0 + 3, '%d requests' % (m.pylon_485.requests - n0))
    m.battery.soc = 40
    m.run_for(15)
    check('SOC follows RS485 answers', 38 <= m.modbus_regs()[0x10] <= 42, str(m.modbus_regs()[0x10]))

    # ---- 6. a client on the Modbus port (UART3) remote-controls the inverter (GUI tab "RS485 client")
    from emu import rs485client as rc
    c = rc.Rs485Client(lambda: m)

    def run_client(seconds):
        for _ in range(int(seconds * 10)):
            m.run_for(0.1)
            c.tick()
    c.connect()
    run_client(3)
    check('RS485 client: registers read, heartbeat answered',
          c.regs.get(0x210) == m.modbus_regs()[0x10] and c.last_heartbeat == (c.last_heartbeat[0], 0) and c.failed == 0,
          '%s %s %d failed' % (c.regs.get(0x210), c.last_heartbeat, c.failed))
    c.command(rc.CMD_CHARGE, 1000)
    run_client(2)
    check('RS485 client: charge outside Passive -> INVALID_MODE', c.last_cmd[2] and c.last_cmd[2][1] == 1, str(c.last_cmd))
    m.mem.write8(m.syms.addr('g_storageMode'), 3)          # work mode Passive (the menu writes this byte)
    c.command(rc.CMD_CHARGE, 1000)
    run_client(15)
    check('RS485 client: charge 1000 W in Passive accepted, battery charges',
          c.last_cmd[2] and c.last_cmd[2][1] == 0 and c.reading(0x20D, 10, True) == 1000,
          '%s %s W' % (c.last_cmd, c.reading(0x20D, 10, True)))
    c.command(rc.CMD_STANDBY)
    run_client(12)
    check('RS485 client: standby accepted, battery idle', c.last_cmd[2] and c.last_cmd[2][1] == 0
          and c.reading(0x20D, 10, True) == 0, '%s %s W' % (c.last_cmd, c.reading(0x20D, 10, True)))
    c.disconnect()
    n = c.ok
    run_client(12)
    check('RS485 client: nothing is sent after disconnect', c.ok == n and c.failed == 0, '%d %d' % (c.ok - n, c.failed))

    print('\n%d/%d checks passed' % (sum(results), len(results)))
    return 0 if all(results) else 1


if __name__ == '__main__':
    sys.exit(main())
