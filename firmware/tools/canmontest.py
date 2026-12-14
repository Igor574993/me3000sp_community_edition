# SPDX-License-Identifier: 0BSD
"""Tests of the CAN Monitor, a build option (docs/pylontech-can.md), in the emulator.

usage: canmontest.py IMAGE [PICTURE_DIR]
IMAGE is an ARM.bin built with `gccbuild --opt Og --link --define CE_CAN_MONITOR`, its ARM.sym next
to it. Checks: recording only while the screen is up, pages, 29-bit / empty / short frames, more
than 24 IDs, saving to the SD card, no card, the 10-minute menu timeout and its reset. Takes about
5 minutes. PICTURE_DIR gets screenshots."""
import os, re, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__))
img = os.path.abspath(sys.argv[1])
out = os.path.abspath(sys.argv[2]) if len(sys.argv) > 2 else None
sys.argv = [sys.argv[0], img, "x"]
g = {"__file__": os.path.join(HERE, "releasetest.py"), "__name__": "releasetest"}
exec(compile(open(g["__file__"], encoding="utf-8").read(), g["__file__"], "exec"), g)
run, keys, machine, check = g["run"], g["keys"], g["machine"], g["check"]
g["WALL"] = 1500
if out:
    os.makedirs(out, exist_ok=True)
ee, _, _ = g["base_eeprom"](img)
if not open(img[:-4] + ".sym", encoding="utf-8").read().count(" CE_Can_Draw "):
    sys.exit("%s was built without CE_CAN_MONITOR" % img)


def shot(m, n):
    if out:
        m.lcd.save_png(os.path.join(out, n + ".png"), m.mem.read8(m.syms.addr("g_lcdColOffset")))


def start(card=True):
    m = machine(img, ee, **({"sd_image": g["firmware_card"]({"README.txt": b"x"}), "sd_inserted": True} if card else {}))
    run(m, 30)
    return m


def v8(m, n):
    return m.mem.read8(m.syms.addr(n))


def open_(m):
    if not m.backlight:
        keys(m, "back")
    keys(m, "back,up,ok")                                          # main menu, wrap to Community Extras
    shot(m, "0_extras")
    keys(m, "down,down,down,down,down,ok")                         # CAN Monitor, after SD Card Event Log
    run(m, 0.5)


m = start()
fn = m.syms.addr("CE_Can_Draw") | 1
up = lambda m: m.mem.read32(m.syms.addr("g_uiPeriodicFn")) == fn
check("before it is opened: nothing recorded", v8(m, "s_canN") == 0)
open_(m)
check("the screen is open", up(m))
run(m, 8)
shot(m, "1_pylontech")
check("the 7 IDs of the emulated battery", v8(m, "s_canN") == 7, v8(m, "s_canN"))
for i in (0x370, 0x371, 0x372, 0x374, 0x375, 0x379):
    m.can2.send_frame(i, struct.pack("<HHHH", i, 2, 3, 4))
    run(m, 0.02)
m.can2.send_frame(0x7373, struct.pack("<HHHH", 3301, 3320, 297, 299), ext=True)
run(m, 0.02)
m.can2.send_frame(0x305, b"")
run(m, 0.02)
m.can2.send_frame(0x123, b"\x01\x02\x03")
run(m, 2)
shot(m, "2_more")
keys(m, "down")
run(m, 1)
shot(m, "3_page2")
keys(m, "down")
run(m, 1)
shot(m, "4_page3")
n = v8(m, "s_canN")
check("more IDs, also 29-bit, empty and short frames", n == 16, n)
keys(m, "down")
run(m, 1)
check("Down on the last page: first page", v8(m, "g_menuSel") == 0)
keys(m, "up")
run(m, 1)
check("Up on the first page: last page", v8(m, "g_menuSel") == 2, v8(m, "g_menuSel"))
keys(m, "ok")
run(m, 40)
shot(m, "5_saved")
check("OK: the list was saved", v8(m, "s_canSave") == 0xFF, hex(v8(m, "s_canSave")))
keys(m, "back")
run(m, 1)
shot(m, "6_back")
check("Back: the screen is closed, menu timeout as before", not up(m) and m.mem.read32(m.syms.addr("g_menuTimeout")) == 6000)
before = bytes(m.mem.read8(m.syms.addr("s_can") + i) for i in range(480))
run(m, 6)
m.can2.send_frame(0x555, b"12345678")
run(m, 4)
check("closed: 10 s of frames, nothing recorded", bytes(m.mem.read8(m.syms.addr("s_can") + i) for i in range(480)) == before)
check("the event log is still off", v8(m, "s_evLogOn") == 0 and v8(m, "s_canWriting") == 0)
m.sd.f.flush()
data = open(m.sd.path, "rb").read()
lines = sorted({x.decode("latin1") for x in re.findall(rb"\d\d:\d\d:\d\d,CAN [0-9A-F]{3,8} [0-8] [0-9A-F]*[^,\r\n]*", data)})
for x in lines:
    print("      ", x)
check("the card holds one line per ID", len(lines) == 16 and any("00007373 8 E50CF80C29012B01" in x for x in lines), len(lines))
check("a line of the list that was shown", any("CAN 373 8 " in x for x in lines) and any("CAN 123 3 010203 1" in x for x in lines) and any("CAN 305 0  1" in x for x in lines))
g["alive"](m, "after using it")
check("no restart", m.reboots == 0)

keys(m, "back")
open_(m) if not up(m) else None
check("opened again: the list starts empty", up(m) and v8(m, "s_canN") <= 8, v8(m, "s_canN"))
for i in range(40):
    m.can2.send_frame(0x400 + i, b"abcdefgh")
    run(m, 0.01)
run(m, 2)
shot(m, "7_full")
check("more than 24 IDs: 24 kept, the rest counted as 'more'", v8(m, "s_canN") == 24 and v8(m, "s_canMore") == 1)
check("nothing behind the list was overwritten", v8(m, "s_canWriting") == 0 and m.mem.read32(m.syms.addr("g_menuTimeout")) == 60000)
t0 = m.cpu.cycles
m.mem.write32(m.syms.addr("g_menuTimeout"), 60000)
while up(m) and (m.cpu.cycles - t0) / g["CCLK"] < 680:
    run(m, 5)
sec = (m.cpu.cycles - t0) / g["CCLK"]
run(m, 3)
shot(m, "8_after_timeout")
check("without a key it closes after about 10 minutes", 560 < sec < 660, int(sec))
check("then the menu timeout is the original one again", m.mem.read32(m.syms.addr("g_menuTimeout")) == 6000)
check("no restart in 10 minutes", m.reboots == 0)

m = start(card=False)
open_(m)
m.battery.can_enabled = False
keys(m, "ok")
run(m, 4)
shot(m, "9_nocard")
check("no card: it says so", v8(m, "s_canSave") == 0xFE, hex(v8(m, "s_canSave")))
m.mem.write8(m.syms.addr("s_canN"), 0)
run(m, 2)
shot(m, "10_empty")
g["cleanup"]()
print("%d checks, %d failed" % (g["total"], g["failed"]))
sys.exit(1 if g["failed"] else 0)
