# SPDX-License-Identifier: 0BSD
"""Find the functions the emulator hooks in another vendor firmware version.

The emulator replaces eleven firmware functions by host code (EEPROM / clock chip bit-banging,
LCD bus cycle, busy-wait delays, the idle loop). It knows their addresses in V360. Another
version has them elsewhere; without the hooks the image still runs, but about 100 times slower
than real time, and the EEPROM, the clock and the display do not work.

This module searches the functions in such an image and stores the result next to it as a small
symbol file, the same kind a firmware build writes for a rebuilt image:

    ARM.bin  ->  ARM.sym
    # ME3000SP emulator hooks, found by emu/hookfind.py
    # image-sha256 aa962e54...
    0x183D0 OSTaskIdleHook code
    0x1C518 SoftDelay code
    ...

Machine reads ARM.sym at start (emu/machine.py); the GUI offers to create it when an image has
no hooks. The image-sha256 line ties a generated file to its image: for another image it is
ignored. A symbol file written by a build has no such line and is never overwritten.

How a function is found: every position whose first bytes equal the V360 function's is scored by
the share of equal bytes over the function's length (calls and literal addresses differ between
versions, so the match is not exact); the only best match with at least 70 % is taken.
OSTaskIdleHook is the call inside the idle loop. Older versions (seen in V290) organise the
EEPROM routines differently (no retry wrapper around the read, a write that compares first, no
separate verify), so functions that are not found directly are taken from the calls of a caller
that is found: read and write from Eeprom_CheckMarker, the page write from the write routine,
the page fill from Eeprom_Fill, the clock chip read from Rtc_ReadClock. They have the same
arguments and result, which is all the hooks rely on.

The V360 image is the reference (../reference/firmware_V360); its SHA-256 is checked.

command line:  python -m emu.hookfind IMAGE [--write]      (from the emulator folder)
Standard library only; reads the image, one pass per function.
"""
import hashlib
import os
import re
import struct
import sys

BASE = 0x18000
V360_SHA256 = '6ae23c9e722b562c28b81bd228a6a06be78c5000cb1e5b9633bdd146448d130e'
REFERENCE = os.path.normpath(os.path.join(os.path.dirname(__file__), '..', '..', 'reference', 'firmware_V360',
                                          'ES3000firmware', 'ARM.bin'))
# function -> (V360 address, length compared)
TARGETS = {
    'SoftDelay': (0x1D0B8, 22), 'DelayLoop': (0x1D0CE, 30),
    'Eeprom_ReadRaw': (0x551B8, 120), 'Eeprom_WritePage': (0x224E8, 120),
    'Eeprom_FillPage': (0x2238C, 120), 'Eeprom_VerifyWrite': (0x22588, 120),
    'Rtc_ReadRegs': (0x42E1C, 120), 'Rtc_WriteRegs': (0x42F14, 120),
    'LCD_WriteCmd': (0x506FC, 88), 'LCD_WriteData': (0x50758, 88),
}
CALLERS = {'Eeprom_CheckMarker': (0x22414, 86), 'Eeprom_Fill': (0x22348, 68), 'Rtc_ReadClock': (0x42E88, 100)}
OPTIONAL = {'Eeprom_VerifyWrite'}     # a version without it verifies by reading
IDLE_LOOP = 0x3953C                   # OS_TaskIdle loop head: svc 2; OSIdleCtr++; svc 3; bl OSTaskIdleHook
HEAD = 6                              # bytes that must be equal at the start of a candidate
MIN_SCORE = 0.70


MARK = '# ME3000SP emulator hooks, found by emu/hookfind.py'


def hook_file(image_path):
    return os.path.splitext(image_path)[0] + '.sym'


def sym_state(image_path, img):
    """The symbol file next to an image: None (there is none), 'build' (written by a firmware
    build: trusted), 'found' (written here for exactly this image) or 'stale' (written here for
    another image: must not be used)."""
    try:
        with open(hook_file(image_path), encoding='utf-8', errors='replace') as f:
            head = f.read(400)
    except OSError:
        return None
    m = re.search(r'^# image-sha256 ([0-9a-f]{64})', head, re.M)
    if not head.startswith(MARK) or not m:
        return 'build'
    return 'found' if m.group(1) == hashlib.sha256(img).hexdigest() else 'stale'


def reference():
    """The V360 image, or None when it is not there / not the right file."""
    try:
        with open(REFERENCE, 'rb') as f:
            d = f.read()
    except OSError:
        return None
    return d if hashlib.sha256(d).hexdigest() == V360_SHA256 else None


def _bl_target(img, off):
    if off + 4 > len(img):
        return None
    h1, h2 = struct.unpack_from('<HH', img, off)
    if (h1 & 0xF800) != 0xF000 or (h2 & 0xD000) != 0xD000:
        return None
    s, j1, j2 = (h1 >> 10) & 1, (h2 >> 13) & 1, (h2 >> 11) & 1
    i1, i2 = 1 - (j1 ^ s), 1 - (j2 ^ s)
    imm = (s << 24) | (i1 << 23) | (i2 << 22) | ((h1 & 0x3FF) << 12) | ((h2 & 0x7FF) << 1)
    if s:
        imm -= 1 << 25
    return BASE + off + 4 + imm


def _find(img, ref):
    """Positions of the code `ref` in img: [(score, file offset)], best first."""
    out, pos = [], img.find(ref[:HEAD])
    while pos >= 0 and len(out) < 2000:
        if pos % 2 == 0 and pos + len(ref) <= len(img):
            out.append((sum(1 for i in range(len(ref)) if img[pos + i] == ref[i]) / len(ref), pos))
        pos = img.find(ref[:HEAD], pos + 2)
    return sorted(out, reverse=True)


def _best(img, v360, addr, n):
    c = _find(img, v360[addr - BASE:addr - BASE + n])
    if c and c[0][0] >= MIN_SCORE and (len(c) == 1 or c[1][0] < c[0][0]):
        return c[0][1], c[0][0]
    return None, (c[0][0] if c else 0.0)


def _calls(img, off, n):
    out = []
    for i in range(0, n - 2, 2):
        t = _bl_target(img, off + i)
        if t is not None and BASE <= t < BASE + len(img) and t % 2 == 0:
            out.append(t)
    return out


def find_hooks(img, v360):
    """Returns (found {name: address}, missing [name], report [text line])."""
    found, missing, report = {}, [], []
    for name, (addr, n) in TARGETS.items():
        off, score = _best(img, v360, addr, n)
        if off is not None:
            found[name] = BASE + off
            report.append('%-20s 0x%05X  %.0f %% equal to V360' % (name, BASE + off, 100 * score))
        else:
            missing.append(name)
    c = {}
    for name, (addr, n) in CALLERS.items():
        off, _ = _best(img, v360, addr, n)
        if off is not None:
            c[name] = _calls(img, off, n)
    derived = {}
    cm = c.get('Eeprom_CheckMarker', [])
    if len(cm) >= 3 and cm[0] == cm[2] != cm[1]:                  # read, write, read
        derived['Eeprom_ReadRaw'] = (cm[0], 'the read routine called by Eeprom_CheckMarker')
        inner = [t for t in _calls(img, cm[1] - BASE, 140) if t != cm[0]]
        if inner:
            derived['Eeprom_WritePage'] = (inner[0], 'called by the write routine 0x%05X' % cm[1])
    if c.get('Eeprom_Fill'):
        derived['Eeprom_FillPage'] = (c['Eeprom_Fill'][0], 'called by Eeprom_Fill')
    rc = c.get('Rtc_ReadClock', [])
    twice = [t for t in rc if rc.count(t) == 2]
    if twice:
        derived['Rtc_ReadRegs'] = (twice[0], 'called twice by Rtc_ReadClock')
    for name, (addr, how) in derived.items():
        if name in missing:
            found[name] = addr
            missing.remove(name)
            report.append('%-20s 0x%05X  %s' % (name, addr, how))
    c18 = _find(img, v360[IDLE_LOOP - BASE:IDLE_LOOP - BASE + 18])
    hook = _bl_target(img, c18[0][1] + 18) if c18 and (len(c18) == 1 or c18[0][0] > c18[1][0]) else None
    if hook and BASE <= hook < BASE + len(img):
        found['OSTaskIdleHook'] = hook
        report.append('%-20s 0x%05X  called in the idle loop at 0x%05X' % ('OSTaskIdleHook', hook, BASE + c18[0][1]))
    else:
        missing.append('OSTaskIdleHook')
    for name in missing:
        report.append('%-20s not found%s' % (name, ' (optional)' if name in OPTIONAL else ''))
    return found, missing, report


def generate(image_path, write=True):
    """Search the hooks of image_path and store them. Returns (ok, text for the user).
    ok = every function except the optional ones was found."""
    with open(image_path, 'rb') as f:
        img = f.read()
    v360 = reference()
    if v360 is None:
        return False, 'The V360 reference image is missing or not the original:\n%s' % REFERENCE
    found, missing, report = find_hooks(img, v360)
    hard = [m for m in missing if m not in OPTIONAL]
    text = '\n'.join(report)
    if not found:
        return False, 'None of the functions was found: this does not look like a vendor firmware version.'
    if write:
        if sym_state(image_path, img) == 'build':
            return False, text + '\n\nnot written: %s is the symbol file of a build' % hook_file(image_path)
        lines = [MARK, '# image-sha256 %s' % hashlib.sha256(img).hexdigest(),
                 '# image-file %s' % os.path.basename(image_path)]
        lines += ['# not found: %s' % ', '.join(missing)] if missing else []
        lines += ['0x%05X %s code' % (a, n) for n, a in sorted(found.items(), key=lambda x: x[1])]
        try:
            with open(hook_file(image_path), 'w', encoding='utf-8', newline='\n') as f:
                f.write('\n'.join(lines) + '\n')
        except OSError as e:
            return False, text + '\n\ncannot write %s: %s' % (hook_file(image_path), e)
        text += '\n\nwritten: %s' % hook_file(image_path)
    return not hard, text


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    done, msg = generate(sys.argv[1], write='--write' in sys.argv)
    print(msg)
    sys.exit(0 if done else 1)
