# SPDX-License-Identifier: 0BSD
"""Test of the Soft charge log, a build option (docs/pylontech-charging.md), in the emulator.

usage: softlogtest.py IMAGE
IMAGE is an ARM.bin built with `gccbuild --opt Og --link --define CE_SOFT_LOG`, its ARM.sym next
to it. Checks: lines reach the SD card every 5 s and at every change, with all columns, and
softlog.py reads them. Takes about a minute."""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
img = os.path.abspath(sys.argv[1])
sys.argv = [sys.argv[0], img, "x"]
import releasetest as rt   # noqa: E402

if not open(img[:-4] + ".sym", encoding="utf-8").read().count(" s_softLogWriting "):
    sys.exit("%s was built without CE_SOFT_LOG" % img)
ee, _, _ = rt.base_eeprom(img)
m = rt.machine(img, rt.put(ee, 0x3E50, rt.SOFT), sd_image=rt.firmware_card({"README.txt": b"x"}), sd_inserted=True)
m.battery.cell_min_mv, m.battery.cell_max_mv = 3300, 3320
m.dsp.model.pv_override = 3000
rt.run(m, 75)                                # no line in the first minute
m.battery.cell_max_mv = 3525
rt.run(m, 20)
m.battery.cell_max_mv = 3545
rt.run(m, 25)
m.sd.f.flush()
raw = open(m.sd.path, "rb").read()
lines = [x.decode("latin1") for x in re.findall(rb"\d\d:\d\d:\d\d,SC2,[-0-9A-Za-z,;._]*", raw)]
lines = [x for x in lines if x.count(",") >= 2 + 27 + 14 - 1]     # the raw card also holds lines cut by a sector
lines = list(dict.fromkeys(lines))       # and can hold a sector twice (an old copy outside the file)
en = [x.decode("latin1").split(",") for x in re.findall(rb"\d\d:\d\d:\d\d,EN0?,[-0-9,]*", raw)]
rt.check("the counter lines: EN0 once after the start (flag, 6 saved, 6 from the DSPs), then EN with 12 values",
         any(x[1] == "EN0" and len(x) >= 2 + 13 for x in en) and sum(x[1] == "EN0" for x in set(map(tuple, en))) == 1
         and all(len(x) >= 2 + 12 for x in en), en[:2])
for x in lines[:2] + lines[-4:]:
    print(x)
f = [x.split(",") for x in lines]
phases = [int(x[2]) for x in f]
rt.check("lines on the card: bulk first, then taper, at the end a rest \"cell full\"; one at every change of phase or level",
         len(lines) >= 10 and phases[0] == 1 and 2 in phases and phases[-1] == 4 and f[-1][5] == "3"
         and len(set((x[2], x[3]) for x in f)) >= 3, (len(lines), phases))
rt.check("every line has the 27 columns of Soft charge and the 14 of the event log",
         all(len(x) >= 2 + 27 + 14 for x in f), sorted(set(len(x) for x in f)))
last = f[-1]
rt.check("the columns: cells 3300 / 3545 mV, charge voltage, temperatures, protection bytes as 8 hex digits, charge power, "
         "the clocks not running in a rest",
         last[9:11] == ["3300", "3545"] and int(last[18]) > 400 and last[19].lstrip("-").isdigit() and len(last[22]) == 8
         and last[23].isdigit() and last[24] == "-1" and last[26] == "-1", last[2:30])
out = os.path.join(rt.TMP, "Ev_softlogtest.csv")
with open(out, "wb") as fh:
    fh.write("\r\n".join(lines).encode("latin1"))
r = subprocess.run([sys.executable, os.path.join(HERE, "softlog.py"), out], capture_output=True, text=True)
print(r.stdout[-2200:], r.stderr[-400:])
rt.check("softlog.py reads the lines: the rest \"cell full\" and one change to 0 A",
         r.returncode == 0 and "rest: cell full" in r.stdout and "Rests begun (each is one change to 0 A): 1" in r.stdout, r.returncode)
rt.alive(m, "logging build")
rt.cleanup()
print("softlogtest: %s" % ("FAIL: %s" % rt.failed if rt.failed else "ok"))
sys.exit(1 if rt.failed else 0)
