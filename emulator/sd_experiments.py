# SPDX-License-Identifier: 0BSD
"""Does a broken SD card make the inverter look dead? Runs the firmware against a set of card
faults and file-system corruptions and reports whether the board keeps working.

  python sd_experiments.py [--seconds 290] [--only MODE ...]

For every scenario: the card is a copy of a card the firmware has already written its logs to,
the clock starts at 12:08:00 (so the daily, monthly and yearly CSV writers run at 12:08:10,
12:10:20 and 12:12:40), and the board runs for --seconds of emulated time. Measured: DSP polls
and the longest gap between two polls (the internal link stalls if a task hangs), whether a key
press is still handled, reboots, CPU faults, SD traffic.
"""
import argparse
import os
import shutil
import sys
import tempfile
import time
from concurrent.futures import ProcessPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from emu.machine import Machine, CCLK, G          # noqa: E402
from emu.sdcard import FAULTS, CORRUPTIONS, corrupt_image, FatVolume   # noqa: E402
from emu.cpu import CpuFault                       # noqa: E402

IMAGE = os.path.join(HERE, '..', 'reference', 'firmware_V360', 'ES3000firmware', 'ARM.bin')
MENU = 0x100008C8


def set_clock(m, hh, mm, ss):
    t = time.time()
    lt = time.localtime(t)
    m.rtc.offset = time.mktime((lt.tm_year, lt.tm_mon, lt.tm_mday, hh, mm, ss, 0, 0, -1)) - m.rtc.host_now()


def make_template(path, eeprom):
    """A card with the firmware's own log files on it."""
    m = Machine(IMAGE, eeprom, log=None, sd_image=path, sd_inserted=True)
    set_clock(m, 12, 8, 0)
    m.run_for(290)
    m.sd.eject()
    m.eeprom.save()


def run_scenario(args):
    name, kind, template, eeprom_src, seconds = args
    tmp = tempfile.mkdtemp()
    card = os.path.join(tmp, 'card.img')
    ee = os.path.join(tmp, 'ee.bin')
    shutil.copy(eeprom_src, ee)
    if kind != 'none':
        shutil.copy(template, card)
    if kind == 'corrupt':
        corrupt_image(card, name)
    m = Machine(IMAGE, ee, log=None, sd_image=card if kind != 'none' else None,
                sd_inserted=kind != 'none')
    if kind == 'fault':
        m.sd.fault = name
    set_clock(m, 12, 8, 0)
    polls = []
    orig = m.dsp.realtime

    def rt(data, _orig=orig):
        polls.append(m.cpu.cycles / CCLK)
        return _orig(data)
    m.dsp.realtime = rt
    key_ok = None
    fault = None
    wall = time.time()
    try:
        m.run_for(max(0, seconds - 6))
        # key check at the end: the first press after the menu timeout only switches the LCD
        # backlight back on (P1.4), so press Back up to twice and look for a new screen
        before = m.mem.read32(MENU)
        for _ in range(2):
            m.click('back')
            m.run_for(3)
            if m.mem.read32(MENU) != before:
                break
        key_ok = m.mem.read32(MENU) != before
    except CpuFault as e:
        fault = str(e)
    # DSP may be rebuilt on reboot: collect polls from the current one too
    gaps = [b - a for a, b in zip(polls, polls[1:])]
    files = '-'
    if kind != 'none':
        m.sd.eject()
        try:
            v = FatVolume(card)
            files = ', '.join(n for n, e in v.walk() if not e['dir']) or '(none)'
            v.close()
        except Exception as e:      # unreadable file system
            files = 'unreadable: %s' % e
    shutil.rmtree(tmp, ignore_errors=True)
    return {
        'name': name, 'kind': kind,
        'polls': len(polls), 'max_gap': max(gaps) if gaps else None,
        'first_poll': polls[0] if polls else None,
        'key_ok': key_ok, 'reboots': m.reboots, 'cpu_fault': fault,
        'sd': dict(m.sd.stats), 'files': files,
        'link_ok': (m.mem.read8(G['g_sysFlags']) >> 5) & 1,
        'nocard_flag': (m.mem.read8(G['g_status'] + 0x46) >> 7) & 1,
        'wall': time.time() - wall,
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--seconds', type=float, default=290)
    ap.add_argument('--only', nargs='*')
    ap.add_argument('--workers', type=int, default=os.cpu_count())
    ap.add_argument('--eeprom', default=os.path.join(HERE, 'eeprom.bin'),
                    help='settings to start from (a board past the setup wizard)')
    a = ap.parse_args()
    work = tempfile.mkdtemp()
    template = os.path.join(work, 'template.img')
    ee = os.path.join(work, 'ee.bin')
    if os.path.exists(a.eeprom):
        shutil.copy(a.eeprom, ee)
    print('preparing a card with log files on it ...', flush=True)
    make_template(template, ee)
    v = FatVolume(template)
    print('template card:', ', '.join(n for n, e in v.walk() if not e['dir']))
    v.close()
    jobs = [('no card', 'none')] + [(f, 'fault') for f in FAULTS] + [(c, 'corrupt') for c in CORRUPTIONS]
    if a.only:
        jobs = [j for j in jobs if j[0] in a.only]
    print('running %d scenarios x %.0f s emulated ...' % (len(jobs), a.seconds), flush=True)
    with ProcessPoolExecutor(max_workers=a.workers) as ex:
        results = list(ex.map(run_scenario, [(n, k, template, ee, a.seconds) for n, k in jobs]))
    print()
    print('%-14s %-7s %6s %8s %5s %7s %6s %s' % ('scenario', 'kind', 'polls', 'max gap', 'keys', 'reboots',
                                                 'link', 'SD cmds/reads/writes/errors -> files'))
    for r in results:
        sd = r['sd']
        print('%-14s %-7s %6d %7.1fs %5s %7d %6s %d/%d/%d/%d -> %s%s' % (
            r['name'], r['kind'], r['polls'], r['max_gap'] or 0, 'ok' if r['key_ok'] else 'DEAD',
            r['reboots'], 'up' if r['link_ok'] else 'DOWN', sd['cmd'], sd['read'], sd['write'], sd['errors'],
            r['files'][:70], ('  CPU FAULT ' + r['cpu_fault']) if r['cpu_fault'] else ''))
    shutil.rmtree(work, ignore_errors=True)


if __name__ == '__main__':
    main()
