# SPDX-License-Identifier: 0BSD
"""Does a change to the emulator leave every result exactly as it was? (A/B check)

  python tools/abcheck.py record  <image> <file.json> [group ... | all] [--jobs N] [--interpreter]
  python tools/abcheck.py compare <image> <file.json> [group ... | all] [--jobs N] [--interpreter]

Runs groups of releasetest.py, each in its own process, with the clock fixed (ME3K_FIXED_CLOCK, the
same moment for every run), random seeded and PYTHONHASHSEED=0. For every machine a group makes it
keeps a signature over every slice (cycles, pc, sp, r0, the instructions done, PRIMASK, BASEPRI,
IPSR: where a slice ends is part of the behaviour, since the peripherals read the time there) and a
hash of the state at the end (RAM, screen, EEPROM, registers, flags, interrupt controller, the SD
card image, the RS485 replies, LEDs, the clock chip, the DSP commands), and the PASS / FAIL lines of
the group. The file also holds the image's SHA-256: compare refuses another image. record writes them, compare runs again and names the first difference. A change
meant to be invisible (speed) must compare equal; record twice first to see that the runs repeat.
--interpreter runs on the plain interpreter: its file must equal the one of the fast execution.
Group lockstep stops its fuzz after 300 s: on a busy PC it may run fewer programs and then differ."""
import hashlib
import json
import os
import random
import struct
import subprocess
import sys
import time
import zlib
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
FIXED = "%d" % time.mktime((2026, 6, 15, 10, 0, 0, 0, 0, -1))   # a summer morning, local time (as releasetest.FIXED)
MARK = "ABCHECK "


def _state(m):
    """hash of the state at the end"""
    c, s = m.cpu, m.scs
    h = hashlib.sha256()
    for b in (m.mem.ram1, m.mem.ram2, m.lcd.ram, m.eeprom.data, m.rtc.ram, bytes(m.modbus_tx)):
        h.update(bytes(b))
    h.update(repr((list(c.r), c.n, c.z, c.c, c.v, c.q, c.itstate, c.ipsr, c.primask, c.basepri, c.faultmask,
                   c.control, c.msp, c.psp, c.cycles, list(c.active), s.pend, s.enabled, list(s.ipr),
                   list(s.shpr), s.pendsv, s.pendst, m.reboots, sorted(m.leds.items()), m.rtc.offset,
                   sorted(m.dsp.cmd_counts.items()), m.sqw.edges, m.syscon.regs.get(0x140, 0))).encode())
    sd = getattr(m, "sd", None)
    if sd is not None and getattr(sd, "f", None) is not None:
        try:
            sd.f.flush()
        except (OSError, ValueError):
            pass
    if sd is not None and sd.path and os.path.exists(sd.path):
        with open(sd.path, "rb") as f:
            crc = 0
            for blk in iter(lambda: f.read(1 << 20), b""):
                crc = zlib.crc32(blk, crc)
        h.update(b"%08x" % crc)
    return h.hexdigest()[:16]


def _one(image, name):
    """in the group's own process: run it with the signatures, print them as one line"""
    random.seed(1)
    sys.path.insert(0, HERE)
    import releasetest as rt
    from emu.machine import Machine
    made = []
    init, step = Machine.__init__, Machine.step_chunk
    pack = struct.Struct("<QIIIqIII").pack

    def init_(self, *a, **k):
        self._ab = [0, 0]
        made.append(self)
        init(self, *a, **k)

    def step_(self, *a, **k):
        done = step(self, *a, **k)
        c, ab = self.cpu, self._ab
        ab[0] = zlib.crc32(pack(c.cycles, c.r[15], c.r[13], c.r[0], done or 0, c.primask, c.basepri, c.ipsr), ab[0])
        ab[1] += 1
        return done
    Machine.__init__, Machine.step_chunk = init_, step_
    try:
        rt.GROUPS[name](image)
        states = [[m._ab[1], "%08x" % m._ab[0], _state(m)] for m in made]   # before cleanup deletes the card images
    finally:
        rt.cleanup()
    print(MARK + json.dumps({"checks": rt.total, "failed": rt.failed, "machines": states}), flush=True)


def _child(image, name, plain):
    env = dict(os.environ, ME3K_FIXED_CLOCK=FIXED, PYTHONHASHSEED="0")
    if plain:
        env["ME3K_INTERPRETER"] = "1"
    else:
        env.pop("ME3K_INTERPRETER", None)
    t0 = time.time()
    import releasetest as rt
    try:
        r = subprocess.run([sys.executable, os.path.abspath(__file__), "_one", image, name], capture_output=True, text=True,
                           env=env, cwd=os.path.dirname(HERE), timeout=rt.WALL + 120)
    except subprocess.TimeoutExpired:
        return name, {"error": "no end after %d s (killed)" % (rt.WALL + 120), "lines": "", "secs": round(time.time() - t0, 1)}
    lines = r.stdout.splitlines()
    res = next((json.loads(x[len(MARK):]) for x in lines if x.startswith(MARK)), None)
    checks = [x for x in lines if x.startswith(("PASS", "FAIL"))]
    if res is None:
        res = {"error": "rc %d: %s" % (r.returncode, (r.stderr or r.stdout)[-800:])}
    res["lines"] = hashlib.sha256("\n".join(checks).encode()).hexdigest()[:16]
    res["secs"] = round(time.time() - t0, 1)
    return name, res


def _first_diff(a, b):
    if "error" in a or "error" in b:
        return a.get("error") or b.get("error")
    for k in ("checks", "failed", "lines"):
        if a[k] != b[k]:
            return "%s: %s / %s" % (k, a[k], b[k])
    if len(a["machines"]) != len(b["machines"]):
        return "machines: %d / %d" % (len(a["machines"]), len(b["machines"]))
    for i, (x, y) in enumerate(zip(a["machines"], b["machines"])):
        if x != y:
            return "machine %d: slices %d / %d, signature %s / %s, state %s / %s" % (i, x[0], y[0], x[1], y[1], x[2], y[2])
    return ""


def main():
    av = sys.argv[1:]
    if av[:1] == ["_one"]:
        return _one(av[1], av[2])
    jobs = os.cpu_count() or 1
    if "--jobs" in av:
        i = av.index("--jobs")
        jobs = int(av[i + 1])
        del av[i:i + 2]
    plain = "--interpreter" in av
    av = [a for a in av if a != "--interpreter"]
    if len(av) < 3 or av[0] not in ("record", "compare") or not os.path.exists(av[1]):
        raise SystemExit(__doc__)
    mode, image, path = av[0], os.path.abspath(av[1]), av[2]
    sys.path.insert(0, HERE)
    import releasetest as rt
    names = av[3:] or ["all"]
    names = [g for g in rt.SLOW if g in rt.GROUPS] + [g for g in rt.GROUPS if g not in rt.SLOW] if "all" in names else names
    rt.cleanup()
    rt.memory_limit()                                            # for this process and the groups it starts
    with open(image, "rb") as f:
        sha = hashlib.sha256(f.read()).hexdigest()
    if mode == "compare":
        with open(path) as f:
            base = json.load(f)
        if base.get("_image") != sha:
            raise SystemExit("%s was recorded with another image (%s, now %s)" % (path, base.get("_image"), sha))
    with ThreadPoolExecutor(jobs) as ex:
        got = dict(ex.map(lambda n: _child(image, n, plain), names))
    if mode == "record":
        old = {}
        if os.path.exists(path):
            with open(path) as f:
                old = json.load(f)
        if old.get("_image") != sha:
            old = {}                                             # another image, or an older file: start again
        old.update(got)
        old["_image"] = sha
        with open(path, "w") as f:
            json.dump(old, f, indent=1, sort_keys=True)
        for n in names:
            r = got[n]
            print("%-11s %s" % (n, r.get("error") or "%d checks, %d failed, %d machines, %.0f s" % (
                r["checks"], r["failed"], len(r["machines"]), r["secs"])))
        return 1 if any("error" in r for r in got.values()) else 0
    bad = 0
    for n in names:
        d = "not recorded" if n not in base else _first_diff(base[n], got[n])
        bad += bool(d)
        print("%-11s %s  (%.0f s, was %.0f s)" % (n, d or "the same", got[n]["secs"], base.get(n, {}).get("secs", 0)))
    print("%d of %d groups differ" % (bad, len(names)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
