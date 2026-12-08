# SPDX-License-Identifier: 0BSD
"""Test of the module log, a build option (gcc/port/ce_menu.c, CE_Mod_Log), in the emulator.

usage: modlogtest.py IMAGE
IMAGE is an ARM.bin built with `gccbuild --opt Og --link --define CE_MODULE_LOG`, its ARM.sym next
to it. The emulated battery (2 modules) answers 0x4000000 / 0x5000000 as Pylontech's US5000 V2.3
does. Checks: no request in the first minute, then 0x5000000 and a minute later 0x4000000 (29-bit,
8 zero bytes), nothing else changes in what the inverter sends, the replies reach the SD card,
modlog.py decodes them. About 2.5 emulated minutes."""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
img = os.path.abspath(sys.argv[1])
sys.argv = [sys.argv[0], img, "x"]
import releasetest as rt   # noqa: E402

if not open(img[:-4] + ".sym", encoding="utf-8").read().count(" s_modKind "):
    sys.exit("%s was built without CE_MODULE_LOG" % img)
ee, _, _ = rt.base_eeprom(img)
m = rt.machine(img, ee, sd_image=rt.firmware_card({"README.txt": b"x"}), sd_inserted=True)
m.battery.modules, m.battery.soc, m.battery.cell_min_mv, m.battery.cell_max_mv = 2, 77.0, 3301, 3322
sent, old = [], m.can2.on_tx


def tx(cid, data, ext):
    sent.append((m.cpu.cycles / rt.CCLK, cid, bytes(data), ext))
    if old:
        old(cid, data, ext)


m.can2.on_tx = tx
rt.run(m, 150)
m.sd.f.flush()
ext = [(round(t), c, d) for t, c, d, x in sent if x]
rt.check("requests: none in the first minute, then 0x5000000 and 0x4000000 a minute apart, 29-bit, 8 zero bytes",
         len(ext) == 2 and ext[0][1] == 0x5000000 and ext[1][1] == 0x4000000 and ext[0][0] >= 60
         and 55 <= ext[1][0] - ext[0][0] <= 65 and all(d == bytes(8) for _, _, d in ext), ext)
std = sorted(set(c for t, c, d, x in sent if not x))
rt.check("the standard frames are those of a normal build (0x305, 0x307, 0x71F)", std == [0x305, 0x307, 0x71F], std)
raw = open(m.sd.path, "rb").read()
md = list(dict.fromkeys(x.decode("latin1") for x in re.findall(rb"\d\d:\d\d:\d\d,MD[045],[0-9A-F,]*", raw)))
full = {"MD0": 2 + 11, "MD4": 2 + 5, "MD5": 2 + 6}        # the raw card also holds lines cut by a sector
md = [x for x in md if len(x.split(",")) >= full[x.split(",")[1]] + 1]
for x in md:
    print(x[:110])
k0 = [x.split(",") for x in md if ",MD0," in x]
rt.check("MD0 lines: 0x5000000 with frames 1..5 of modules 1 and 2 (1F), 0x4000000 with 1..4 (0F), group 1",
         [x[2:6] for x in k0] == [["5", "1", "1F", "1F"], ["4", "1", "0F", "0F"]], [x[2:12] for x in k0])
rt.check("one MD5 and one MD4 line per module, each frame 16 hex digits",
         sum(",MD5," in x for x in md) == 2 and sum(",MD4," in x for x in md) == 2
         and all(len(f) == 16 for x in md if ",MD0," not in x
                 for f in x.split(",")[3:7 if ",MD4," in x else 8]), len(md))
out = os.path.join(rt.TMP, "Ev_modlogtest.csv")
with open(out, "wb") as fh:
    fh.write("\r\n".join(md).encode("latin1"))
r = subprocess.run([sys.executable, os.path.join(HERE, "modlog.py"), out], capture_output=True, text=True)
print(r.stdout[-1500:], r.stderr[-400:])
rt.check("modlog.py decodes them: barcodes, cells, SOC about 77 %, SOH, 50 Ah, MOSFETs on",
         r.returncode == 0 and "PPTBH" in r.stdout and "3.301" in r.stdout and re.search(r"SOC 7[0-9] %", r.stdout)
         and "cap 50 Ah" in r.stdout and "chg on" in r.stdout and "firmware 2.3, internal 69.26" in r.stdout and "offline no" in r.stdout and "Answered: 2" in r.stdout, r.returncode)
rt.alive(m, "module log build")
rt.cleanup()
print("modlogtest: %s" % ("FAIL: %s" % rt.failed if rt.failed else "ok"))
sys.exit(1 if rt.failed else 0)
