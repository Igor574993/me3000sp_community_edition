# SPDX-License-Identifier: 0BSD
"""Run the firmware without a GUI and print what happened.

  python headless.py [seconds] [--keys "ok,down,ok"] [--screen] [--trace] [--profile]
"""
import argparse
import collections
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from emu.machine import Machine, CCLK          # noqa: E402
from emu.cpu import CpuFault                   # noqa: E402

DEFAULT_IMAGE = os.path.join(HERE, '..', 'reference', 'firmware_V360', 'ES3000firmware', 'ARM.bin')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('seconds', type=float, nargs='?', default=5.0)
    ap.add_argument('--image', default=DEFAULT_IMAGE)
    ap.add_argument('--eeprom', default=os.path.join(HERE, 'eeprom.bin'))
    ap.add_argument('--keys', default='', help='comma list of keys pressed after boot, 1 s apart')
    ap.add_argument('--screen', action='store_true', help='print the LCD as ASCII art')
    ap.add_argument('--samples', action='store_true', help='histogram of PC samples')
    ap.add_argument('--png', help='save the final LCD image to this PNG file')
    ap.add_argument('--shots', help='directory: save the LCD after every key')
    ap.add_argument('--trace', action='append', default=[], help='log calls of this function (repeatable)')
    ap.add_argument('--sd', help='SD card image to insert (created and formatted if missing)')
    ap.add_argument('--sd-fault', help='card fault mode (see emu/sdcard.py FAULTS)')
    ap.add_argument('--key-gap', type=float, default=0.6, help='emulated seconds between keys')
    ap.add_argument('--quiet', action='store_true')
    ap.add_argument('--wifi', choices=('off', 'pass', 'cmd'), default='off',
                    help='Wi-Fi module on UART0: pass = normal mode (polls the inverter), cmd = starts in command mode')
    ap.add_argument('--make-hooks', action='store_true',
                    help='another firmware version: search the hooked functions first and store them '
                         'next to the image (ARM.sym)')
    ap.add_argument('--profile', action='store_true')
    a = ap.parse_args()

    if a.make_hooks:
        from emu import hookfind
        print(hookfind.generate(a.image)[1])
    m = Machine(a.image, a.eeprom, log=None if a.quiet else print, sd_image=a.sd, sd_inserted=bool(a.sd))
    m.set_wifi(None if a.wifi == 'off' else a.wifi)
    from emu.machine import version_warning
    if version_warning(m.image) and not a.quiet:
        print('WARNING: ' + version_warning(m.image))
    if 'IdleLoop' in m.hooks_skipped and not a.quiet:
        print('no hooks for this image: it runs about 100 times slower than real time; try --make-hooks')
    if a.sd_fault:
        m.sd.fault = a.sd_fault
    for fn in a.trace:
        m.trace_function(fn)
    hist = collections.Counter()
    t0 = time.perf_counter()
    instr = 0
    keys = [k for k in a.keys.split(',') if k]
    boot = a.seconds          # boot time; keys follow, key_gap apart

    def run(sec):
        nonlocal instr
        end = m.cpu.cycles + int(sec * CCLK)
        while m.cpu.cycles < end:
            m._process_cmds()
            instr += m.step_chunk(until=0 if a.samples else end)
            if a.samples:
                hist[m.syms.name(m.cpu.r[15]).split('+')[0]] += 1

    try:
        if a.profile:
            import cProfile
            cProfile.runctx('run(boot)', globals(), locals(), sort='tottime')
        else:
            run(boot)
        for i, k in enumerate(keys):
            if k.startswith('wait'):
                run(float(k[4:] or 1))
                continue
            m.click(k)
            run(a.key_gap)
            if a.shots:
                m.lcd.save_png(os.path.join(a.shots, 'k%02d_%s.png' % (i, k)), m.mem.read8(0x2007E150))
    except CpuFault as e:
        fault = e
    else:
        fault = None
    dt = time.perf_counter() - t0
    print('emulated %.2f s in %.2f s wall, %d instr (%.0f k/s)' % (m.cpu.cycles / CCLK, dt, instr, instr / dt / 1000))
    print('pc=%08x %s  ipsr=%d  active=%s' % (m.cpu.r[15], m.syms.name(m.cpu.r[15]), m.cpu.ipsr, m.cpu.active))
    print('status', m.status())
    print('leds', m.leds, 'lcd cmds', m.lcd.cmd_count, 'data', m.lcd.data_count)
    print('uart tx/rx', [(u.name, u.tx_count, u.rx_count) for u in m.uart])
    print('dsp cmds', {hex(k): v for k, v in m.dsp.cmd_counts.items()})
    print('can2 rx', m.can2.rx_count, 'tx', m.can2.tx_count, 'pylon485 req', m.pylon_485.requests)
    print('eeprom writes', m.eeprom.writes, ' reboots', m.reboots)
    if m.wifi:
        print('wifi', m.wifi.mode, m.wifi.stats)
    if a.sd:
        print('sd', m.sd.stats, 'last', m.sd.last_cmd, 'status+0x46 bit7 (no card) =',
              (m.mem.read8(0x100014D6 + 0x46) >> 7) & 1)
    if a.samples:
        for name, n in hist.most_common(15):
            print('  %6d %s' % (n, name))
    if a.screen:
        print(m.lcd.ascii_art(m.mem.read8(0x2007E150)))
    if a.png:
        m.lcd.save_png(a.png, m.mem.read8(0x2007E150))
        print('screen saved to', a.png)
    m.eeprom.save()
    if fault:                        # a run that faulted is no good run (mkrelease goes by the exit code)
        print('CPU FAULT:', m.fault or fault)
        sys.exit(1)


if __name__ == '__main__':
    main()
