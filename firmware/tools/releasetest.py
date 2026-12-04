# SPDX-License-Identifier: 0BSD
"""Functional tests of a packaged Community Edition image in the emulator (used by mkrelease.py).

usage: releasetest.py IMAGE GROUP... [--jobs N]
       groups: boot rs485 battery cells display update timing restart rs485dead (or: all)

With several groups, they run as separate processes, N at a time (default: the number of cores, at
most 4); --jobs 1 runs them one after the other in this process.

IMAGE is an ARM.bin with its ARM.sym next to it; for "update" also its ARM.hex. Nothing else is
needed: the EEPROM the tests start from is made by the image itself (first start with an empty
EEPROM, set-up wizard). Sofar's V3.60 (reference/) serves as the control: where it has the fault a
test looks for, the test must see the fault there, else the test itself is worthless and fails.

  boot     first start, wizard, second start, 60 s of running; the Timing start minute is repaired
  rs485    Meter Control in every state of its two copies, also as an update from V3.40 leaves them;
           the requests of a logger; Passive commands reach the DSPs, also when repeated
  battery  the limits to the DSPs: normal, silent battery, pause
  cells    cell voltage protections: start, hold, end of a block; the Modbus replies; an RS485 client
           charging through a block
  display  the home screen while a cell protection or the pause holds; the pause in the Modbus replies
  update   the way to the boot loader: the update mark and the restart come in every case, without
           a key; the question "skip DSP update" only when it belongs there
  timing   the Timing Mode menu with the keys: refused windows, editing, Save / Back, a reboot; a window
           that is OFF is standby; Sofar's Modbus registers with a window OFF
  restart  Sofar's daily restart: the energy counters saved first (V3.60 as the control), cancelled when
           no longer idle, never into an update that starts meanwhile, the 40 s time-out of the
           interrupt, Sofar's rules unchanged
  rs485dead  RS485 dead until a restart: the driver enable switched on again by a read-or-write of port 2,
           the scheduler out of step after two interrupts before one task switch (V3.60 as the control
           for both), the bus guard, function 4 with a reply longer than its buffer

Prints PASS / FAIL per check; exit code 1 if one failed. Guardrails: every case has a limit of
emulated time and the whole run one of wall-clock time (WALL seconds).
"""
import os
import shutil
import struct
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "emulator"))
from emu.machine import CCLK, Machine                            # noqa: E402
from emu.sdcard import SECTOR, FatVolume, make_fat16_image       # noqa: E402

V360 = os.path.join(ROOT, "reference", "firmware_V360", "ES3000firmware", "ARM.bin")
WALL = 900
T0 = time.time()
TMP = tempfile.mkdtemp(prefix="me3k_reltest_")
failed = total = 0


def check(name, ok, detail=""):
    global failed, total
    total += 1
    failed += not ok
    print("%s  %s%s" % ("PASS" if ok else "FAIL", name, "  [%s]" % (detail,) if detail != "" and not ok else ""), flush=True)


def new_file(suffix):
    fd, p = tempfile.mkstemp(suffix=suffix, dir=TMP)
    os.close(fd)
    return p


machines = []


def cleanup():
    """Windows does not delete open files: close the card images first."""
    for m in machines:
        sd = getattr(m, "sd", None)
        for o in (sd, getattr(sd, "image", None), getattr(sd, "f", None), getattr(sd, "file", None)):
            if hasattr(o, "close"):
                try:
                    o.close()
                except OSError:
                    pass
    shutil.rmtree(TMP, ignore_errors=True)


def run(m, secs):
    """Emulated time with the wall-clock limit."""
    end = m.cpu.cycles + int(secs * CCLK)
    while m.cpu.cycles < end:
        if time.time() - T0 > WALL:
            raise SystemExit("FAIL  wall-clock limit of %d s reached" % WALL)
        m.run_for(min(1.0, (end - m.cpu.cycles) / CCLK))


def machine(image, ee, **kw):
    p = new_file(".ee")
    with open(p, "wb") as f:
        f.write(ee)
    m = Machine(image, p, log=None, **kw)
    m.dsp.model.pv_override = 0                                  # independent of the host's clock
    m.ee_path = p
    machines.append(m)
    return m


def keys(m, seq, gap=0.7):
    for k in seq.split(","):
        m.click(k)
        run(m, gap)


def base_eeprom(image):
    """First start with an empty EEPROM and through the set-up wizard; returns (EEPROM, machine)."""
    m = machine(image, b"\xff" * 0x8000)
    run(m, 3)
    keys(m, ",".join(["ok"] * 14), 0.6)
    run(m, 2)
    link = m.status()["linkOk"]
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        return bytearray(f.read()), m, link


def put(ee, addr, data):
    """both copies"""
    ee = bytearray(ee)
    for a in (addr, addr + 0x4000):
        ee[a:a + len(data)] = data
    return ee


def crc(b):
    c = 0xFFFF
    for x in b:
        c ^= x
        for _ in range(8):
            c = (c >> 1) ^ 0xA001 if c & 1 else c >> 1
    return struct.pack("<H", c)


def ask(m, fc, a, b, secs=1.2):
    """one request to the Modbus slave; the reply if it is complete and has a good CRC, else b''"""
    m.modbus_tx.clear()
    q = struct.pack(">BBHH", m.mem.read8(m.syms.addr("g_modbusAddr")), fc, a, b)
    m.uart[3].feed(q + crc(q))
    run(m, secs)
    r = bytes(m.modbus_tx)
    return r if len(r) > 4 and crc(r[:-2]) == r[-2:] and r[:2] == q[:2] else b""


def answers(m):
    return len(ask(m, 3, 0x210, 1)) == 7


def alive(m, what):
    """Everything still runs: the tasks, the DSP link, the clock, RS485. The key task only runs when a
    key is pressed; the DSP link task only now and then, its work shows in the polling."""
    tasks = {"keys": 0, "supervisor": 2, "calendar": 3, "RS485": 4, "UART0": 5, "indicators": 6}
    base = m.syms.addr("g_taskAlive")
    seen, polls, secs = {n: set() for n in tasks}, m.dsp.cmd_counts.get(0x20, 0), set()
    for i in range(24):
        if i == 6:
            m.click("back")
        run(m, 0.5)
        for n, k in tasks.items():
            seen[n].add(m.mem.read16(base + 2 * k))
        secs.add(m.mem.read8(m.syms.addr("g_clockBcd")))
    dead = [n for n, s in seen.items() if len(s) < 2]
    check("%s: every task is running" % what, not dead, dead)
    polls = m.dsp.cmd_counts.get(0x20, 0) - polls
    check("%s: the DSPs are polled about once a second" % what, 9 <= polls <= 16, polls)
    check("%s: the clock goes on" % what, len(secs) >= 10, len(secs))
    check("%s: RS485 answers" % what, answers(m))


# ------------------------------------------------------------------------------------ boot
def boot(image):
    ee, m, link = base_eeprom(image)
    check("first start: the link to the DSPs is up", link == 1)
    check("first start: the display is on and drawn", m.lcd.on and any(m.lcd.ram))
    check("wizard: battery found (PYLON) and CAN running", m.status()["batteryType"] == 1 and m.status()["canStarted"] == 1, m.status())
    m = machine(image, ee)
    n = m.dsp.model
    run(m, 60)
    check("second start: 60 s without a restart", m.reboots == 0, m.reboots)
    alive(m, "after 60 s")
    check("second start: home screen", m.r8("g_menuSel") == 0 and any(m.lcd.ram))
    check("the DSPs get the battery's current limits", (n.arm_chg_a, n.arm_dis_a) == (50.0, 50.0), (n.arm_chg_a, n.arm_dis_a))
    good = ee[0x2010]
    bad = bytearray(ee)
    bad[0x2010] = 0x55                                           # what the boot loader leaves behind
    for name, img, want in (("image", image, True), ("control V3.60", V360, False)):
        m = machine(img, bad)
        run(m, 12)
        m.eeprom.save()
        with open(m.ee_path, "rb") as f:
            back = f.read()[0x2010] == good
        if good != 0x55:
            check("Timing start minute after an update: %s" % ("repaired" if want else "%s has the fault" % name), back == want)


def raw(m, q):
    """one request as given (CRC added); the whole reply, whatever it is"""
    m.modbus_tx.clear()
    m.uart[3].feed(q + crc(q))
    run(m, 1.2)
    return bytes(m.modbus_tx)


def ce_block(m):
    """the Community Edition's registers 0x1270..0x128F, read in one request; [] if the reply is not complete"""
    r = ask(m, 3, 0x1270, 32)
    return list(struct.unpack(">32H", r[3:67])) if len(r) == 69 else []


def uptime(m):
    """Community Edition registers 0x1270 / 0x1271: seconds since the start (a client sees a restart)"""
    secs = lambda: m.cpu.cycles / CCLK                           # emulated time since the start
    r = ask(m, 3, 0x1270, 2)
    up = struct.unpack(">I", r[3:7])[0] if len(r) == 9 else -1
    check("uptime 0x1270 / 0x1271: seconds since the start", 0 < up and abs(up - secs()) <= 3, (r.hex(), round(secs(), 1)))
    run(m, 5)
    r = ask(m, 3, 0x1270, 2)
    up2 = struct.unpack(">I", r[3:7])[0] if len(r) == 9 else -1
    check("uptime goes on with the time", 5 <= up2 - up <= 8, (up, up2))
    r = ask(m, 3, 0x1271, 1)
    check("uptime low word alone", len(r) == 7 and abs(struct.unpack(">H", r[3:5])[0] - (secs() % 65536)) <= 3, r.hex())
    a = m.mem.read8(m.syms.addr("g_modbusAddr"))
    r = raw(m, struct.pack(">BBHHB", a, 0x10, 0x1270, 1, 2) + b"\0\0")
    check("uptime is read only: a write gets exception 0x90 / 2", r[1:3] == b"\x90\x02", r.hex())
    r = ask(m, 3, 0x1270, 3)
    check("uptime and the RS485 bus guard count 0x1272 in one request; the count is 0", len(r) == 11 and r[7:9] == b"\0\0", r.hex())
    b = ce_block(m)
    with open(m.image_path, "rb") as f:
        mark = f.read()[-32:].split(b"\0")[0].decode()          # FWR_COMM_ED_v1.4 DSP_V360
    major, minor = mark.split("_v")[1].split(" ")[0].split(".")[:2]
    heap = 0x20084000 - m.syms.addr("__heap_start")
    check("the whole block 0x1270..0x128F in one request: version %s.%s, free heap, the unused registers 0"
          % (major, minor), len(b) == 32 and b[3] == int(major) << 8 | int(minor) and b[4] == heap and not any(b[13:]),
          b)
    check("... the uptime in it is the same as read alone", abs((b[0] << 16 | b[1]) - secs()) <= 3, b[:2])
    r = raw(m, struct.pack(">BBHH", a, 3, 0x1270, 33))
    check("one register more than the block: exception 0x83 / 2", r[1:3] == b"\x83\x02", r.hex())
    r = raw(m, struct.pack(">BBHH", a, 3, 0x1290, 1))
    check("register after the block: exception 0x83 / 2", r[1:3] == b"\x83\x02", r.hex())
    r = raw(m, struct.pack(">BBHH", a, 3, 0x1270, 98))
    check("more registers than the reply buffer holds: exception 0x83 / 3", r[1:3] == b"\x83\x03", r.hex())
    r = raw(m, struct.pack(">BBHHB", a, 0x10, 0x1275, 1, 2) + b"\x0c\xe4")
    check("the block is read only: a write gets exception 0x90 / 2", r[1:3] == b"\x90\x02", r.hex())


# ----------------------------------------------------------------------------------- rs485
def rs485(image):
    ee, _, _ = base_eeprom(image)

    def meter(img, main, copy):
        e = bytearray(ee)
        e[0x1307], e[0x5307] = main, copy
        m = machine(img, e)
        run(m, 14)
        return m
    ON, OFF = 0x55, 0xAA
    for main, copy in ((OFF, OFF), (0xFF, 0xFF), (0x00, 0x00), (OFF, 0xFF), (0xFF, OFF), (OFF, ON), (ON, ON), (ON, OFF), (0x12, ON)):
        want = main if main in (ON, OFF) else copy if copy in (ON, OFF) else OFF
        m = meter(image, main, copy)
        got = answers(m)
        v = m.mem.read8(m.syms.addr("g_meterCtrl"))
        m.eeprom.save()
        with open(m.ee_path, "rb") as f:
            e2 = f.read()
        check("Meter Control stored %02X / %02X: %s" % (main, copy, "slave answers" if want == OFF else "external meter, slave silent"),
              got == (want == OFF) and v == want and (e2[0x1307], e2[0x5307]) == (main, copy), (got, hex(v)))
    check("control: V3.60 is silent with FF / FF (updated from V3.40)", not answers(meter(V360, 0xFF, 0xFF)))
    m = meter(V360, OFF, OFF)
    r = raw(m, struct.pack(">BBHH", m.mem.read8(m.syms.addr("g_modbusAddr")), 3, 0x1270, 2))
    check("control: V3.60 has no uptime register (exception 0x83 / 2)", r[1:3] == b"\x83\x02", r.hex())
    m = meter(image, 0xFF, 0xFF)
    check("heartbeat", len(ask(m, 0x49, 0x2201, 0x2202)) == 7)
    for reg, n in ((0x200, 86), (0x20D, 9), (0x210, 1), (0x255, 1), (0x200, 1), (0x200, 43)):
        r = ask(m, 3, reg, n)
        check("read %d registers from 0x%03X" % (n, reg), len(r) == 5 + 2 * n and r[2] == 2 * n, len(r))
    check("read beyond the last register: no answer", not ask(m, 3, 0x200, 87))
    ok = sum(answers(m) for _ in range(40))
    check("40 requests one after the other", ok == 40, ok)
    uptime(m)
    check("not in Passive mode: command refused with 1", ask(m, 0x42, 0x103, 0)[4:5] == b"\1")
    m.mem.write8(m.syms.addr("g_storageMode"), 3)
    run(m, 2)
    n = m.dsp.model
    for name, c, v, cmd, chg, dis in (("standby", 0x100, 0x5555, 1, 0, 0), ("charge 1700 W", 0x102, 1700, 3, 1700, 0),
                                      ("discharge 500 W", 0x101, 500, 2, 0, 500), ("auto", 0x103, 0, 0, 0, 0), ("charge 250 W", 0x102, 250, 3, 250, 0)):
        for rep in ("", ", repeated"):
            r = ask(m, 0x42, c, v)
            run(m, 2)
            check("Passive: %s%s reaches the DSPs" % (name, rep), r[4:5] == b"\0" and (n.cmd, n.cmd_chg_w, n.cmd_dis_w) == (cmd, chg, dis),
                  (r.hex(), n.cmd, n.cmd_chg_w, n.cmd_dis_w))
    check("no restart", m.reboots == 0)
    alive(m, "after the requests")


# --------------------------------------------------------------------------------- battery
# records as ce_menu.c writes them: cell limits on, 3.550 / 3.145 V (CE_Prot_Pack); pause on (CE_Pause_Toggle)
LIMITS = bytes([0x43, 0x45, 1, 0x35, 0x50, 0x31, 0x45, 0x62])
PAUSE = bytes([0x43, 0x45, 1, 0x35, 0, 0, 0, 0x36])


def start(img, e, cells=(3300, 3320)):
    """40 s with a Pylontech battery whose cells the test sets in m.cell (mV)"""
    m = machine(img, e)
    m.cell = list(cells)
    send = m.can2.send_frame
    m.can2.send_frame = lambda cid, data, *a, **k: send(
        cid, struct.pack("<HHHH", *m.cell, 297, 299) if cid == 0x373 else data, *a, **k)
    run(m, 40)
    return m


def lim(m):
    return m.dsp.model.arm_chg_a, m.dsp.model.arm_dis_a


def battery(image):
    ee, _, _ = base_eeprom(image)
    m = machine(image, ee)
    sent = []
    m.can2.on_tx = lambda cid, data, ext: sent.append((cid, bytes(data), ext))
    run(m, 20)
    del sent[:]
    run(m, 10)
    vic = sent.count((0x307, bytes.fromhex("1234567856494300"), False))
    check("Pylontech: 0x307 'VIC' once a second besides 0x305 (newer batteries send their cell data only then)",
          8 <= vic <= 12 and sent.count((0x305, bytes(8), False)) >= 8, (vic, len(sent)))

    def frame_35a_first(m):
        """0x35A before the battery's name, as when the inverter starts listening in the middle of
        a burst: the battery types seen and the writes of the type to the EEPROM"""
        seen, writes = set(), []
        write = m.eeprom.write
        m.eeprom.write = lambda a, d: (writes.append((a, bytes(d))) if a in (0x31, 0x4031) else None, write(a, d))[1]
        m.battery.can_enabled = False
        run(m, 1.5)
        for k in range(3):
            m.mem.write8(m.syms.addr("g_pylonNameSeen"), 0)
            m.can2.send_frame(0x35A, bytes.fromhex("AAAAAA0200000000"))
            for i in range(6):
                run(m, 0.25)
                seen.add(m.mem.read16(m.syms.addr("g_bms")))
        m.battery.can_enabled = True
        run(m, 5)
        m.eeprom.write = write
        return seen, writes
    r = frame_35a_first(m)
    check("Pylontech: 0x35A before its name never switches the battery type to General Lithium", r == ({1}, []), r)
    c = frame_35a_first(start(V360, ee))
    check("control: in V3.60 it does (type 4, written to the EEPROM)", 4 in c[0] and c[1], c)
    m = start(image, ee)
    check("normal: the battery's own limits", lim(m) == (50.0, 50.0), lim(m))
    m.battery.chg_limit_a, m.battery.dischg_limit_a = 20, 10
    run(m, 15)
    check("the battery lowers its limits: passed on", lim(m) == (20.0, 10.0), lim(m))
    m.battery.online = False
    run(m, 90)
    check("the battery falls silent: 0 A", lim(m) == (0.0, 0.0), lim(m))
    m.battery.online = True
    run(m, 25)
    check("the battery is back: its limits", lim(m) == (20.0, 10.0), lim(m))
    m = start(V360, ee)
    m.battery.chg_limit_a, m.battery.dischg_limit_a = 20, 10
    run(m, 15)
    m.battery.online = False
    run(m, 90)
    check("control: V3.60 offers a silent battery more than it asked for", min(lim(m)) > 20, lim(m))
    m = start(image, put(ee, 0x3E30, PAUSE))
    check("paused: 0 A, also after a restart", lim(m) == (0.0, 0.0), lim(m))
    run(m, 30)
    check("paused: stays at 0 A", lim(m) == (0.0, 0.0), lim(m))
    check("registers: the pause shows in the state", ce_block(m)[8] & 8 == 8, ce_block(m)[8])
    alive(m, "paused")


def state_text(m):
    """the state text the Community Edition draws in row 0 while a block holds ("" = the original's)"""
    a = m.syms.addr("s_stateText")
    return bytes(m.mem.read8(a + i) for i in range(20)).split(b"\0")[0].decode("ascii", "replace").rstrip()


def cell_text(m):
    """the cell voltage drawn next to the battery: "H3.60V" / "L3.10V" ("" = none)"""
    a = m.syms.addr("s_cellText")
    return bytes(m.mem.read8(a + i) for i in range(10)).split(b"\0")[0].decode("ascii", "replace").rstrip()


def resume_text(m):
    """the "Resume: ..." line under the state ("" = not shown)"""
    a = m.syms.addr("s_resumeText")
    return bytes(m.mem.read8(a + i) for i in range(28)).split(b"\0")[0].decode("ascii", "replace").rstrip()


def passive(m, fc, cmd, val):
    """reply to Sofar function 0x42 ("passive mode" command) / 0x49: (reasons, result) or None.
    result 0 accepted, 1 not in Passive, 3 busy; reasons 0x10 / 0x20 / 0x40 = high cell / low cell / pause"""
    r = ask(m, fc, cmd, val)
    return (r[3], r[4]) if len(r) == 7 else None


def cells(image):
    ee, _, _ = base_eeprom(image)
    m = start(image, ee)
    m.cell[:] = 2500, 3700
    run(m, 15)
    check("cell limits off (default): cells change nothing", lim(m) == (50.0, 50.0), lim(m))
    b = ce_block(m)
    check("registers: lowest / highest cell 2500 / 3700 mV, fresh; protections off, no block; default limits",
          b[5:13] == [2500, 3700, b[7], 0, 3550, 3155, 0, 0] and b[7] <= 2, b[5:13])
    dflt = (m.mem.read16(m.syms.addr("s_protMax")), m.mem.read16(m.syms.addr("s_protMin")))
    check("cell limits never saved: defaults 3550 / 3155 mV", dflt == (3550, 3155), dflt)
    lim_ee = put(ee, 0x3E10, LIMITS)
    m = start(image, lim_ee)
    check("cell limits stored as on: switched on", m.mem.read8(m.syms.addr("s_protOn")) == 1)
    check("cell limits on, cells fine: limits unchanged", lim(m) == (50.0, 50.0), lim(m))
    m.cell[0] = 3100
    run(m, 15)
    check("low cell 3.100 V (limit 3.145): no discharge, charge stays", lim(m) == (50.0, 0.0), lim(m))
    b = ce_block(m)
    check("registers: protections on + discharging blocked, limits 3550 / 3145 mV, about 30 min left of the low-cell block",
          b[5:7] == [3100, 3320] and b[8:11] == [1 | 4, 3550, 3145] and b[11] == 0 and 1700 <= b[12] <= 1800, b[5:13])
    m = start(image, lim_ee)
    m.cell[1] = 3600
    run(m, 15)
    check("high cell 3.600 V (limit 3.550): no charge, discharge stays", lim(m) == (0.0, 50.0), lim(m))
    b = ce_block(m)
    check("registers: protections on + charging blocked, about 30 min left of the high-cell block",
          b[5:7] == [3300, 3600] and b[8] == 1 | 2 and 1700 <= b[11] <= 1800 and b[12] == 0, b[5:13])
    m.can2.send_frame = lambda *a, **k: None                      # the battery falls silent
    run(m, 15)
    b = ce_block(m)
    check("registers: no frame for more than 10 s: cell voltages 0, the age counts on", b[5:7] == [0, 0] and 12 <= b[7] <= 20, b[5:8])
    for what, k, trip, calm, want, tick in (("low", 0, 3100, 3300, (50.0, 0.0), "s_protDisTick"), ("high", 1, 3600, 3320, (0.0, 50.0), "s_protChgTick")):
        m = start(image, lim_ee)
        m.cell[k] = trip
        run(m, 12)
        m.cell[k] = calm                                         # fine again: the block has to stay for its hold time
        run(m, 45)
        check("%s cell, 45 s after it has recovered: still blocked" % what, lim(m) == want, lim(m))
        m.mem.write32(m.syms.addr(tick), m.mem.read32(m.syms.addr(tick)) - 20 * 60 * 100 & 0xFFFFFFFF)    # 20 min earlier
        run(m, 5)
        check("%s cell, 21 min after the last bad reading: still blocked (hold 30 min)" % what, lim(m) == want, lim(m))
        m.mem.write32(m.syms.addr(tick), m.mem.read32(m.syms.addr(tick)) - 0x10000000 & 0xFFFFFFFF)      # hold time over
        run(m, 15)
        check("%s cell, hold time over: released" % what, lim(m) == (50.0, 50.0), lim(m))
    m = start(image, lim_ee)
    m.cell[:] = 0, 65000
    run(m, 15)
    check("impossible cell values are not believed", lim(m) == (50.0, 50.0), lim(m))

    PASSIVE_MODE = m.syms.addr("g_passive") + 1
    m = start(image, lim_ee)
    m.mem.write8(m.syms.addr("g_storageMode"), 3)                # work mode Passive
    ok = passive(m, 0x42, 0x102, 1000)
    check("passive charge, cells fine: accepted, no cell reason", ok is not None and ok[1] == 0 and not ok[0] & 0x30, ok)
    m.cell[1] = 3600
    run(m, 15)
    ch, dis, hb = passive(m, 0x42, 0x102, 1000), passive(m, 0x42, 0x101, 1000), passive(m, 0x49, 0x2201, 0x2202)
    check("high cell blocks charging: a charge command is BUSY with reason 0x10, the mode is taken over",
          ch is not None and ch[1] == 3 and ch[0] & 0x30 == 0x10, (ch, m.mem.read8(PASSIVE_MODE)))
    check("... a discharge command is accepted without the high-cell reason (it does not hold discharging), "
          "the heartbeat in discharge mode neither",
          dis is not None and dis[1] == 0 and dis[0] & 0x70 == 0 and m.mem.read8(PASSIVE_MODE) == 1
          and hb is not None and hb[0] & 0x70 == 0, (dis, hb))
    passive(m, 0x42, 0x102, 1000)
    hb = passive(m, 0x49, 0x2201, 0x2202)
    sb = passive(m, 0x42, 0x100, 0x5555)
    check("... in charge mode the heartbeat carries 0x10; a standby command carries no reason",
          hb is not None and hb[0] & 0x70 == 0x10 and sb is not None and sb[1] == 0 and sb[0] & 0x70 == 0, (hb, sb))
    m = start(image, lim_ee)
    m.mem.write8(m.syms.addr("g_storageMode"), 3)
    m.cell[0] = 3100
    run(m, 15)
    dis, ch = passive(m, 0x42, 0x101, 1000), passive(m, 0x42, 0x102, 1000)
    check("low cell blocks discharging: a discharge command is BUSY with reason 0x20, a charge command accepted "
          "without the low-cell reason",
          dis is not None and dis[1] == 3 and dis[0] & 0x70 == 0x20 and ch is not None and ch[1] == 0
          and ch[0] & 0x70 == 0 and m.mem.read8(PASSIVE_MODE) == 2, (dis, ch))
    m.mem.write8(m.syms.addr("g_storageMode"), 0)
    np = passive(m, 0x42, 0x102, 1000)
    check("not in Passive: result 1 as before", np is not None and np[1] == 1, np)

    # A client on RS485 (emulator/emu/rs485client.py, the GUI's "RS485 client" tab) charges in Passive
    # mode, the battery's highest cell goes too high (emulator battery: cell_max_mv), then recovers.
    from emu import rs485client as rc
    m = machine(image, lim_ee)
    run(m, 30)
    m.mem.write8(m.syms.addr("g_storageMode"), 3)
    c = rc.Rs485Client(lambda: m)

    def client(seconds):
        for _ in range(int(seconds * 10)):
            run(m, 0.1)
            c.tick()

    def batt_w():
        return c.reading(0x20D, 10, True)
    c.connect()
    c.command(rc.CMD_CHARGE, 1000)
    client(15)
    check("RS485 client: CHARGE 1000 W in Passive, cells fine: accepted, the battery charges",
          c.last_cmd and c.last_cmd[2] == (c.last_cmd[2][0], 0) and batt_w() == 1000, (c.last_cmd, batt_w()))
    m.battery.cell_max_mv = 3600                                 # above the limit of 3.550 V
    client(20)
    check("high cell: the protection stops charging", batt_w() == 0 and m.mem.read8(m.syms.addr("s_protChgBlock")) == 1,
          (batt_w(), lim(m)))
    check("... the home screen says \"Charge (high cell)\", next to the battery the highest cell",
          state_text(m) == "Charge (high cell)" and cell_text(m) == "H3.60V", (state_text(m), cell_text(m)))
    c.command(rc.CMD_CHARGE, 1000)
    client(3)
    res = c.last_cmd[2] if c.last_cmd else None
    check("CHARGE while the high-cell protection holds: BUSY [BAT_CELL_HIGH], the mode stays charge",
          res is not None and res[1] == 3 and res[0] & 0x10 and m.mem.read8(m.syms.addr("g_passive") + 1) == 2,
          (res and rc.result_text(*res), m.mem.read8(m.syms.addr("g_passive") + 1)))
    m.battery.cell_max_mv = 3320                                 # back inside the limit
    m.mem.write32(m.syms.addr("s_protChgTick"), m.mem.read32(m.syms.addr("s_protChgTick")) - 0x10000000 & 0xFFFFFFFF)
    client(20)                                                   # hold time over: no new command
    check("the cell recovers: the inverter charges again by itself, without a new command",
          batt_w() == 1000 and c.failed == 0, (batt_w(), c.failed, c.last_error))
    check("... and the home screen shows the plain state again", state_text(m) == "", state_text(m))
    alive(m, "RS485 client and cell protection")



def display(image):
    """the home screen while a cell protection or the pause holds the battery, and the pause in the
    Modbus replies"""
    ee, _, _ = base_eeprom(image)
    lim_ee = put(ee, 0x3E10, LIMITS)

    # Auto mode, no PV, the house draws from the battery, the lowest cell goes too low: the screen
    # must say so steadily (not flip to "Charge" at 0 W) and show the lowest cell next to the battery
    m = start(image, lim_ee)
    m.dsp.model.pv_override = 0
    m.dsp.model.load_w = 800
    run(m, 10)
    m.cell[0] = 3100
    run(m, 12)
    samples = set()
    for i in range(30):
        run(m, 1)
        samples.add((state_text(m), cell_text(m)[:1]))
    check("Auto, house load, low cell: steadily \"Disch. (low cell)\", next to the battery the lowest cell (L)",
          samples == {("Disch. (low cell)", "L")}, sorted(samples))

    # the state text for every state the DSPs can report while the low cell blocks discharging
    m = start(image, lim_ee)
    m.cell[0] = 3100
    run(m, 15)
    seen, cells_seen, resume = {}, set(), {}
    for st in (4, 3, 2, 0):
        m.dsp.model.state = st
        run(m, 3)
        seen[st] = state_text(m)
        cells_seen.add(cell_text(m)[:1])
        resume[st] = resume_text(m)[:9]
    check("low cell: the Resume line only while the inverter goes the blocked way (not while it charges)",
          resume == {4: "Resume: >", 3: "Resume: >", 2: "", 0: "Resume: >"}, resume)
    m.cell[1] = 3600                                             # the high cell as well: both blocks
    m.dsp.model.state = 2
    run(m, 15)
    check("both blocks, the inverter charges: \"Charge (high cell)\" and the high cell's Resume line",
          state_text(m) == "Charge (high cell)" and resume_text(m).startswith("Resume: <"),
          (state_text(m), resume_text(m)))
    m.cell[1] = 3320
    m.dsp.model.state = 5
    run(m, 3)
    seen[5] = state_text(m)
    m.dsp.model.state = None
    check("low cell: Discharge / Check discharge -> \"Disch. (low cell)\", Standby -> \"Standby (low cell)\", "
          "Charge and EPS keep their own text",
          seen == {4: "Disch. (low cell)", 3: "Disch. (low cell)", 2: "", 0: "Standby (low cell)", 5: ""}, seen)
    check("low cell: next to the battery always the lowest cell (L), in every state but EPS", cells_seen == {"L"}, cells_seen)
    m = start(image, put(lim_ee, 0x3E30, PAUSE))
    m.dsp.model.state = 2
    run(m, 3)
    check("paused: Charge -> \"Charge (paused)\"", state_text(m) == "Charge (paused)", state_text(m))

    # paused: Sofar's status line must not write into row 1 under "PAUSED" (it wrote its "*" / " "
    # there with every refresh while the state was its own, e.g. a fault)
    row1 = []

    def watch(c):
        if c.r[2] == 1:
            row1.append(1)
        return False
    a = m.syms.addr("LCD_DrawTextAligned")
    m.cpu.hooks[a] = watch
    m.cpu.cache.pop(a, None)
    m.dsp.model.state = 6
    run(m, 3)
    row1.clear()
    run(m, 5)
    del m.cpu.hooks[a]
    m.cpu.cache.pop(a, None)
    check("paused during a fault: Sofar's status line leaves row 1 to \"PAUSED\"", len(row1) == 0, len(row1))
    m.dsp.model.state = None

    # paused: the Modbus replies say so (reason 0x40), charge and discharge commands are BUSY
    m.mem.write8(m.syms.addr("g_storageMode"), 3)
    run(m, 2)
    ch, dis, hb = passive(m, 0x42, 0x102, 1000), passive(m, 0x42, 0x101, 1000), passive(m, 0x49, 0x2201, 0x2202)
    check("paused: CHARGE and DISCHARGE are BUSY [BAT_PAUSED], the heartbeat carries the reason",
          ch is not None and ch[1] == 3 and ch[0] & 0x40 and dis is not None and dis[1] == 3 and dis[0] & 0x40
          and hb is not None and hb[0] & 0x40, (ch, dis, hb))
    au = passive(m, 0x42, 0x103, 0x5555)                         # AUTO: the mode becomes 7 (band auto) soon
    run(m, 3)
    hb = passive(m, 0x49, 0x2201, 0x2202)
    check("paused: AUTO carries the reason too, also once the mode has become band auto (7)",
          au is not None and au[1] == 0 and au[0] & 0x40 and hb is not None and hb[0] & 0x40
          and m.mem.read8(m.syms.addr("g_passive") + 1) == 7, (au, hb, m.mem.read8(m.syms.addr("g_passive") + 1)))

    # standby: a cell block is named only for the direction Sofar's energy manager asks for
    def reason(m):
        a = m.syms.addr("s_reasonLine")
        return bytes(m.mem.read8(a + i) for i in range(40)).split(b"\0")[0].decode("ascii", "replace")
    m = start(image, lim_ee)
    m.mem.write8(m.syms.addr("g_storageMode"), 3)
    passive(m, 0x42, 0x100, 0x5555)                              # Passive: standby command
    m.cell[1] = 3600
    run(m, 15)
    m.dsp.model.state = 0
    run(m, 3)
    check("high cell, standby commanded: no \"Standby (high cell)\", Sofar's reason instead",
          state_text(m) == "" and reason(m) == "Passive: standby command", (state_text(m), reason(m)))
    passive(m, 0x42, 0x102, 1000)                                # charge commanded
    run(m, 3)
    check("high cell, charge commanded, Standby: \"Standby (high cell)\"", state_text(m) == "Standby (high cell)",
          state_text(m))
    m.dsp.model.state = None
    m = start(image, lim_ee)                                     # Auto mode
    m.cell[:] = 3100, 3600                                       # both blocks
    run(m, 15)
    m.dsp.model.state = 0
    run(m, 3)
    check("both blocks, Standby in Auto: \"Standby (low cell)\" and next to the battery the lowest cell (L)",
          state_text(m) == "Standby (low cell)" and cell_text(m)[:1] == "L", (state_text(m), cell_text(m)))
    m.dsp.model.state = None


# ---------------------------------------------------------------------------------- update

    # Build Information: the heap never handed to malloc, of the size of the heap area
    m = machine(image, ee)
    run(m, 20)
    A = m.syms.addr
    size = 0x20084000 - A("__heap_start")
    r = _build_info(m)
    first = r.get(6, "")
    m.mem.write32(A("heap_top"), A("__heap_start") + 1000)       # as if malloc had taken 1000 bytes
    r2 = _build_info(m)
    m.mem.write32(A("heap_top"), 0x20084000)                     # all of it
    r3 = _build_info(m)
    check("Build Information: \"Free heap\" is the heap never handed to malloc, of its size; the other lines are there",
          first == "Free heap    %d of %d" % (size, size) and r2.get(6) == "Free heap    %d of %d" % (size - 1000, size)
          and r3.get(6) == "Free heap    0 of %d" % size and r.get(0) == "Build Information" and r.get(2, "").startswith("Version")
          and r.get(5, "").startswith("DSP versions V3.60  V3.60") and r.get(7, "").startswith("HW sub-revision v")
          and 8 not in r, (r, r2.get(6), r3.get(6)))


def _build_info(m):
    """Community Extras -> Build Information from the home screen; the text of every row as it is drawn"""
    A, cpu, rows = m.syms.addr, m.cpu, {}
    draw = A("LCD_DrawText") & ~1
    prev = cpu.hooks.get(draw)

    def hook(c):
        s = bytes(m.mem.read8(c.r[2] + i) for i in range(40)).split(b"\0")[0].decode("ascii", "replace")
        rows[c.r[1] & 0xFF] = s.rstrip()
        return prev(c) if prev else False
    if not m.backlight:
        _key(m, "back")
    _key(m, "back")
    found = _go_line(m, "CE_MainMenu_OkExtras", 8)
    _key(m, "ok")
    found = _go_line(m, "CE_BuildInfo", 12) and found
    cpu.hooks[draw] = hook
    cpu.cache.pop(draw, None)
    _key(m, "ok")
    if prev:
        cpu.hooks[draw] = prev
    else:
        del cpu.hooks[draw]
    cpu.cache.pop(draw, None)
    _key(m, "back", 3)
    run(m, 1)
    return rows if found else {}


def firmware_card(files):
    """FAT16 card with /ES3000firmware (long name) and 8.3 files in it."""
    path = new_file(".img")
    make_fat16_image(path)
    v = FatVolume(path)
    base, spc, fat0, nfats, fatsz, root0, data0 = v.base, v.spc, v.fat_start, v.nfats, v.fatsz, v.root_start, v.data_start
    v.close()
    with open(path, "r+b") as f:
        def at(n):
            f.seek((base + n) * SECTOR)

        def sector(n):
            at(n)
            return bytearray(f.read(SECTOR))

        def entry(short, attr, clus, size, ntres=0):
            return short + bytes([attr, ntres]) + bytes(9) + struct.pack("<HHHI", 0, 0x5C21, clus, size)
        at(fat0)
        fat = bytearray(f.read(fatsz * SECTOR))
        nxt = 2

        def alloc(nbytes):
            nonlocal nxt
            n = max(1, (nbytes + spc * SECTOR - 1) // (spc * SECTOR))
            for i in range(n):
                struct.pack_into("<H", fat, 2 * (nxt + i), 0xFFFF if i == n - 1 else nxt + i + 1)
            nxt += n
            return nxt - n
        long_name, short, cs = "ES3000firmware", b"ES3000~1   ", 0
        for c in short:
            cs = (((cs & 1) << 7) + (cs >> 1) + c) & 0xFF
        u = [ord(ch) for ch in long_name] + [0]
        u += [0xFFFF] * (-len(u) % 13)
        parts, ents = len(u) // 13, []
        for i in range(parts, 0, -1):
            p = u[(i - 1) * 13:i * 13]
            e = bytearray(32)
            e[0], e[11], e[13] = i | (0x40 if i == parts else 0), 0x0F, cs
            struct.pack_into("<5H", e, 1, *p[0:5])
            struct.pack_into("<6H", e, 14, *p[5:11])
            struct.pack_into("<2H", e, 28, *p[11:13])
            ents.append(bytes(e))
        dclus = alloc(1)
        ents.append(entry(short, 0x10, dclus, 0))
        root = sector(root0)
        for i, e in enumerate(ents):
            root[32 + 32 * i:64 + 32 * i] = e                    # after the volume label
        at(root0)
        f.write(root)
        d = bytearray(spc * SECTOR)
        d[0:32], d[32:64] = entry(b".          ", 0x10, dclus, 0), entry(b"..         ", 0x10, 0, 0)
        for i, (name, data) in enumerate(files.items()):
            c = alloc(len(data))
            b, _, x = name.upper().partition(".")
            d[64 + 32 * i:96 + 32 * i] = entry((b.ljust(8) + x.ljust(3)).encode(), 0x20, c, len(data), 0x10)
            at(data0 + (c - 2) * spc)
            f.write(data)
        at(data0 + (dclus - 2) * spc)
        f.write(d)
        for k in range(nfats):
            at(fat0 + k * fatsz)
            f.write(fat)
    return path


def update(image):
    ee, _, _ = base_eeprom(image)
    with open(image, "rb") as f:
        own_bin = f.read()
    with open(os.path.splitext(image)[0] + ".hex", "rb") as f:
        own_hex = f.read()
    OWN, OTHER = {"ARM.hex": own_hex, "ARM.bin": own_bin}, {"ARM.bin": bytes(1024)}
    DSP = {"DSPM.bin": bytes(range(256)) * 8, "DSPS.bin": bytes(range(255, -1, -1)) * 8}
    HOOKED = ("DspUpg_SendFile", "DspUpg_RxAnswer")

    def case(files, dsp="silent", versions=None, then="", secs=45, card="in"):
        """Start the update from the menu, then press the given keys. Returns what happened.
        card: "in" from the start, "late" = put in right before the last OK, "none"."""
        m = machine(image, ee, sd_image=firmware_card(files), sd_inserted=card == "in")
        if versions is not None:
            m.dsp.serial = versions
        r = {"marks": set(), "sent": 0, "restart": None, "early": False}
        write = m.eeprom.write

        def w(a, d):
            if len(d) == 1 and d[0] == 0xAA and a in (0x2000, 0x6000):
                r["marks"].add(a)
            return write(a, d)
        m.eeprom.write = w
        hooks = {"silent": "DspUpg_RxAnswer", "good": "DspUpg_SendFile"}

        def hook(c):                                             # the answer 0 after 40 ms, so that the watchdog stays fed
            r["sent"] += 1
            c.r[0] = 0
            c.cycles += CCLK // 25
            return True
        a = m.syms.addr(hooks[dsp])
        m.cpu.hooks[a] = hook
        m.cpu.cache.pop(a, None)
        run(m, 25)
        if not m.backlight:
            keys(m, "back")
        keys(m, "back,down,down,down,ok")
        keys(m, "up,ok," + "up," * 8 + "ok,up,up,ok," + "up," * 6 + "ok")
        r["early"] = bool(m.reboots or r["marks"])
        if card == "late":
            m.sd.insert()
            m.mem.write8(m.syms.addr("g_stateFlags") + 0x13, 0)  # the firmware's own look at the card (every 10 s) is not due
            r["known"] = not (m.mem.read8(m.syms.addr("g_invStatus") + 0x46) & 0x80)
        m.click("ok")                                            # Update(This Inverter)
        run(m, 4)
        r["asked"] = m.reboots == 0 and not r["marks"] and r["sent"] == 0
        for k in then.split(",") if then else ():
            keys(m, k)
        t = m.cpu.cycles
        while m.reboots == 0 and m.cpu.cycles - t < secs * CCLK:
            run(m, 0.5)
        r["restart"] = m.reboots
        r["mark"] = r["marks"] == {0x2000, 0x6000}
        return r

    def same_version(r):
        return {k: r[k] for k in ("mark", "restart", "sent", "early", "asked")}
    r = case(OTHER)
    check("a vendor file, no DSP files: mark and restart without a key", r["mark"] and r["restart"] == 1 and not r["early"], same_version(r))
    r = case({**OTHER, **DSP}, secs=150)
    check("a vendor file, the DSPs never answer: mark and restart without a key", r["mark"] and r["restart"] == 1 and r["sent"] > 0, same_version(r))
    r = case({**OTHER, **DSP}, dsp="good")
    check("a vendor file with DSP files: the DSPs are updated, mark, restart", r["mark"] and r["restart"] == 1 and r["sent"] >= 2, same_version(r))
    r = case({**OWN, **DSP}, dsp="good", secs=20)
    check("this package, DSPs on V360: it asks, and nothing happens without a key", r["asked"] and not r["marks"] and r["restart"] == 0 and r["sent"] == 0, same_version(r))
    r = case({**OWN, **DSP}, dsp="good", then="ok")
    check("... OK (skip): no DSP update, mark, restart", r["asked"] and r["sent"] == 0 and r["mark"] and r["restart"] == 1, same_version(r))
    r = case({**OWN, **DSP}, dsp="good", then="down,ok")
    check("... Down, OK (force): the DSPs are updated, mark, restart", r["sent"] >= 2 and r["mark"] and r["restart"] == 1, same_version(r))
    r = case({**OWN, **DSP}, dsp="good", then="back", secs=20)
    check("... Back: nothing is started", not r["marks"] and r["restart"] == 0 and r["sent"] == 0, same_version(r))
    for v in (b"V340V340", b"V360V340", b"V340V360"):
        r = case({**OWN, **DSP}, dsp="good", versions=v)
        check("this package, DSPs on %s / %s: no question, the DSPs are updated, mark, restart" % (v[:4].decode(), v[4:].decode()),
              r["sent"] >= 2 and r["mark"] and r["restart"] == 1 and not r["early"], same_version(r))
    r = case({**OWN, **DSP}, dsp="good", then="ok", card="late")
    check("the card put in right before OK (the firmware has not seen it yet): it asks all the same; OK (skip): no DSP update, mark, restart",
          not r["known"] and r["asked"] and r["sent"] == 0 and r["mark"] and r["restart"] == 1, {**same_version(r), "known": r["known"]})
    r = case({**OWN, **DSP}, dsp="good", card="none", secs=30)
    check("no card: nothing is started and nothing is marked", not r["marks"] and r["restart"] == 0 and r["sent"] == 0, same_version(r))
    r = case({"README.txt": b"nothing"}, secs=45)
    check("no ARM file on the card: no update mark", not r["marks"], same_version(r))


# --------------------------------------------------------------------------------- restart
LIFE = 41 * 4                    # g_energyStats: block 4 (lifetime) starts at word 40; word 41 = its first counter


def _dr_setup(img, ee, passive=True):
    """a running inverter; in Passive mode it is in standby, so the DSPs report state 0 Wait"""
    m = machine(img, ee)
    run(m, 15)
    if passive:
        m.mem.write8(m.syms.addr("g_storageMode"), 3)
    run(m, 15)
    return m


def _dr_trigger(m, hhmm=(0x12, 0x20), done=0):
    """the 150 s counter of the daily restart just before its turn, clock and done flag as given
    (12:20: outside 00:00..00:04 and not a minute x5, when the energy counters are saved anyway)"""
    m.mem.write8(m.syms.addr("g_clockBcd") + 2, hhmm[0])
    m.mem.write8(m.syms.addr("g_clockBcd") + 1, hhmm[1])
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), done)
    m.mem.write16(m.syms.addr("g_dailyRestartTicks"), 599)


def _dr_wait(m, secs):
    """run until the controller restarts or secs pass; the seconds it took, or None"""
    r0, t0 = m.reboots, m.cpu.cycles
    for _ in range(int(secs * 4)):
        run(m, 0.25)
        if m.reboots > r0:
            return (m.cpu.cycles - t0) / CCLK
    return None


def restart(image):
    """Sofar's daily restart: the Community Edition saves the energy counters first (in a task)"""
    ee, _, _ = base_eeprom(image)
    st = lambda m: m.mem.read16(m.syms.addr("g_invStatus"))     # noqa: E731
    life = lambda m: m.mem.read32(m.syms.addr("g_energyStats") + LIFE)   # noqa: E731
    for name, img in (("image", image), ("control V3.60", V360)):
        m = _dr_setup(img, ee)
        check("restart (%s): in Passive standby the DSPs report Wait" % name, st(m) == 0, st(m))
        m.mem.write32(m.syms.addr("g_energyStats") + LIFE, life(m) + 123457)
        want = life(m)
        _dr_trigger(m)
        took = _dr_wait(m, 6)
        run(m, 20)
        if img == image:
            check("daily restart: done within 2 s of the decision", took is not None and took <= 2.0, took)
            check("daily restart: the energy counters were saved first (lifetime counter kept)", life(m) == want, (life(m), want))
            check("daily restart: done for today saved", m.mem.read8(m.syms.addr("g_dailyRestartDone")) == 1)
        else:
            check("control: V3.60 restarts too, but loses the counter changes since the last save",
                  took is not None and life(m) != want, (took, life(m), want))
    # not idle any more when the task looks: cancelled, decided again later
    m = _dr_setup(image, ee, passive=False)
    check("restart: in Auto the inverter is not in Wait", st(m) != 0, st(m))
    m.mem.write8(m.syms.addr("s_drState"), 1)
    took = _dr_wait(m, 3)
    check("daily restart: a request is cancelled when the inverter is no longer in Wait",
          took is None and m.mem.read8(m.syms.addr("s_drState")) == 0, (took, m.mem.read8(m.syms.addr("s_drState"))))
    # the task does not finish (here: waits for an energy save): after 40 s the original's way
    m = _dr_setup(image, ee)
    m.mem.write32(m.syms.addr("g_energyStats") + LIFE, life(m) + 7)
    want = life(m)
    m.mem.write8(m.syms.addr("g_energySaveBusy"), 1)
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 0)
    m.mem.write8(m.syms.addr("s_drCalls"), 158)
    m.mem.write8(m.syms.addr("s_drState"), 1)
    took = _dr_wait(m, 3)
    run(m, 20)
    check("daily restart: time-out in the interrupt restarts the original's way (records saved, counters not)",
          took is not None and took < 1.5 and m.mem.read8(m.syms.addr("g_dailyRestartDone")) == 1 and life(m) != want,
          (took, m.mem.read8(m.syms.addr("g_dailyRestartDone")), life(m), want))
    # Sofar's rules unchanged
    m = _dr_setup(image, ee)
    _dr_trigger(m, done=1)
    check("daily restart: not a second time the same day", _dr_wait(m, 3) is None and m.mem.read8(m.syms.addr("s_drState")) == 0)
    m.eeprom.write(0x130A, bytes([1]))                           # as saved by yesterday's restart
    m.eeprom.write(0x530A, bytes([1]))
    ctx = []                                                     # exception number at each write of the flag (0 = a task)
    write = m.eeprom.write
    m.eeprom.write = lambda a, d: (ctx.append(m.cpu.ipsr) if a in (0x130A, 0x530A) else None, write(a, d))[1]
    _dr_trigger(m, hhmm=(0x00, 0x02), done=1)
    took = _dr_wait(m, 3)
    m.eeprom.write = write
    check("daily restart: none in 00:00..00:04, the done flag is re-armed there",
          took is None and m.mem.read8(m.syms.addr("g_dailyRestartDone")) == 0, (took, m.mem.read8(m.syms.addr("g_dailyRestartDone"))))
    check("daily restart: the re-armed done flag is saved by the task, not in the interrupt (both copies)",
          m.eeprom.read(0x130A, 1)[0] == 0 and m.eeprom.read(0x530A, 1)[0] == 0 and ctx == [0, 0],
          (m.eeprom.read(0x130A, 1)[0], m.eeprom.read(0x530A, 1)[0], ctx))
    flags5 = m.syms.addr("g_stateFlags") + 5
    m.mem.write8(flags5, m.mem.read8(flags5) | 0x08)             # an update runs
    _dr_trigger(m)
    took = _dr_wait(m, 3)
    m.mem.write8(flags5, m.mem.read8(flags5) & ~0x08)
    check("daily restart: none while an update runs", took is None and m.mem.read8(m.syms.addr("s_drState")) == 0, took)
    check("restart: no other restart in these cases", m.reboots == 0, m.reboots)
    # an update starts, or the inverter leaves Wait, while the task saves: the interrupt has the last word
    drs = lambda m: m.mem.read8(m.syms.addr("s_drState"))        # noqa: E731
    done = lambda m: m.mem.read8(m.syms.addr("g_dailyRestartDone"))   # noqa: E731
    ee_done = lambda m: (m.eeprom.read(0x130A, 1)[0], m.eeprom.read(0x530A, 1)[0])   # noqa: E731

    def hold(m, on):
        a = m.syms.addr("g_stateFlags") + 5
        m.mem.write8(a, (m.mem.read8(a) | 0x08) if on else (m.mem.read8(a) & ~0x08))

    def until_records_saved(m):
        """a decision, then run in 5 ms steps until the task has written Sofar's records (done flag set)"""
        _dr_trigger(m)
        for _ in range(600):
            run(m, 0.005)
            if done(m) == 1:
                return True
        return False

    m = _dr_setup(image, ee)                                     # before the records: the task waits for an energy save
    m.mem.write8(m.syms.addr("g_energySaveBusy"), 1)
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 0)
    m.mem.write8(m.syms.addr("s_drCalls"), 0)
    m.mem.write8(m.syms.addr("s_drState"), 1)
    run(m, 1.2)
    hold(m, True)                                                # "Start Update" now
    run(m, 0.5)
    m.mem.write8(m.syms.addr("g_energySaveBusy"), 0)
    took = _dr_wait(m, 4)
    check("daily restart: none when an update starts while the task saves (request dropped, not done today)",
          took is None and drs(m) == 0 and done(m) == 0, (took, drs(m), done(m)))
    m = _dr_setup(image, ee)                                     # after the records: the interrupt refuses GO
    ok = until_records_saved(m)
    hold(m, True)
    took = _dr_wait(m, 3)
    check("daily restart: none when an update starts after the records were saved; the done flag is taken back (EEPROM too)",
          ok and took is None and drs(m) == 0 and done(m) == 0 and ee_done(m) == (0, 0), (ok, took, drs(m), done(m), ee_done(m)))
    hold(m, False)
    _dr_trigger(m)
    took = _dr_wait(m, 6)
    run(m, 20)
    check("daily restart: after a refusal the next decision restarts as usual (the EEPROM lock was given back)",
          took is not None and took <= 2.0 and done(m) == 1, (took, done(m)))
    m = _dr_setup(image, ee)
    ok = until_records_saved(m)
    m.mem.write16(m.syms.addr("g_invStatus"), 2)                 # the DSPs report Charge now
    took = _dr_wait(m, 3)
    check("daily restart: none when the inverter leaves Wait after the records were saved",
          ok and took is None and drs(m) == 0 and done(m) == 0, (ok, took, drs(m), done(m)))


# ---------------------------------------------------------------------------------- timing
DSPCMD_STANDBY, DSPCMD_DISCHARGE = 1, 2                          # include/me3k_enums.h


def _sym(m, s):
    return m.syms.addr(s)


def _key(m, k, n=1):
    for _ in range(n):
        m.click(k)
        run(m, 0.5)


def _ok_fn(m):
    """the OK handler of the selected menu line (MenuLine_t: ok first, 20 bytes)"""
    return m.mem.read32(_sym(m, "g_menu") + 20 * m.mem.read8(_sym(m, "g_menuSel"))) & ~1


def _go_line(m, fn, n=20):
    """Down until the selected line opens fn"""
    want = _sym(m, fn) & ~1
    for _ in range(n):
        if _ok_fn(m) == want:
            return True
        _key(m, "down")
    return _ok_fn(m) == want


def _screen(m):
    return m.mem.read32(_sym(m, "g_curScreen")) & ~1


def _tm(m):
    """the six Timing values (start, end, power of charge, then discharge), ON/OFF bits, work mode"""
    return ([m.mem.read16(_sym(m, "g_timingCfg") + 6 * i) for i in range(6)], m.mem.read8(_sym(m, "s_tmOn")),
            m.mem.read8(_sym(m, "g_storageMode")))


def _tm_open(m):
    """home -> main menu -> Enter Setting -> Work Mode Set -> Timing Mode"""
    _key(m, "back")
    m.mem.write8(_sym(m, "g_menuSel"), 0)
    _key(m, "ok")
    found = _go_line(m, "Settings_OkWorkMode")
    _key(m, "ok")
    for _ in range(6):
        sel = m.mem.read8(_sym(m, "g_menuSel"))
        if sel == 2:
            break
        _key(m, "down" if sel < 2 else "up")
    _key(m, "ok")
    return found


def _tm_value(m, digits):
    """on a value line of a window: OK, the four digits (Up presses, wrapping as the editor does), OK each"""
    _key(m, "ok")
    for d in digits:
        f, i = m.mem.read8(_sym(m, "g_menuSel")), m.mem.read8(_sym(m, "s_tmDigit"))
        now = m.mem.read8(_sym(m, "s_tmDig") + i)
        first = m.mem.read8(_sym(m, "s_tmDig"))
        if f < 3:
            mx = (2, 3 if first >= 2 else 9, 5, 9)[i]
        else:
            mx = 3 if i == 0 else (0 if first >= 3 else 9)
        if (d - now) % (mx + 1):
            _key(m, "up", (d - now) % (mx + 1))
        _key(m, "ok")


def _tm_save(m):
    for _ in range(6):
        if m.mem.read8(_sym(m, "g_menuSel")) == 4:
            break
        _key(m, "down")
    _key(m, "ok")


def timing(image):
    """the Timing Mode menu of the Community Edition (gcc/port/ce_menu.c, CE_TimingMenu_Open)"""
    ee, _, _ = base_eeprom(image)
    m = machine(image, ee)
    run(m, 20)
    m.mem.write8(_sym(m, "g_dailyRestartDone"), 1)          # Sofar's daily restart in standby: done today
    menu, win = _sym(m, "CE_TmMenu") & ~1, _sym(m, "CE_TmWin") & ~1
    check("Timing: Work Mode Set has the Timing Mode line", _tm_open(m))
    check("Timing: a new inverter's windows (10:30 - 10:30) are refused when selected; the reason shows",
          _tm(m)[2] == 0 and _screen(m) != menu, _tm(m))
    _key(m, "ok")
    check("Timing: OK opens the overview, not active", _screen(m) == menu)
    _key(m, "ok")                                                # charge window
    _key(m, "down")
    _tm_value(m, [0, 5, 3, 0])                                   # Start 05:30
    _key(m, "down")
    _tm_value(m, [1, 4, 5, 9])                                   # End 14:59
    _key(m, "down")
    _tm_value(m, [1, 2, 3, 4])                                   # Power 1234
    check("Timing: values are only edited, not stored, before Save", _tm(m)[0][0] == 0x1030
          and m.mem.read16(_sym(m, "s_tmEdit")) == 0x0530, _tm(m))
    _key(m, "up", 3)
    _key(m, "ok")                                                # Window OFF
    _tm_save(m)                                                  # refused: the discharge window is 10:30 - 10:30
    _key(m, "ok")
    check("Timing: Save refused because of the other window; OK opens it on the line to fix, entries kept",
          _screen(m) == win and m.mem.read8(_sym(m, "s_tmWin")) == 1 and m.mem.read8(_sym(m, "g_menuSel")) == 2
          and m.mem.read16(_sym(m, "s_tmEdit")) == 0x0530, (m.mem.read8(_sym(m, "s_tmWin")), m.mem.read8(_sym(m, "g_menuSel"))))
    _key(m, "up")
    _tm_value(m, [1, 5, 0, 0])                                   # Start 15:00 (back to back with 14:59)
    _key(m, "down")
    _tm_value(m, [1, 9, 4, 5])                                   # End 19:45
    _key(m, "down")
    _tm_value(m, [2, 5, 0, 0])                                   # Power 2500
    _tm_save(m)
    want = ([0x0530, 0x1459, 1234, 0x1500, 0x1945, 2500], 2, 2)
    check("Timing: Save stores both windows and activates Timing mode", _tm(m) == want and _screen(m) == menu, _tm(m))
    _key(m, "down")
    _key(m, "ok")                                                # discharge window
    _key(m, "ok")                                                # Window OFF ...
    _key(m, "back")                                              # ... and Back: cancelled
    check("Timing: Back drops the changes of a window", _tm(m) == want and _screen(m) == menu, _tm(m))
    _key(m, "ok")
    _key(m, "down", 3)                                           # Power
    _key(m, "ok")
    _key(m, "up")
    _key(m, "ok")
    _key(m, "back", 2)                                           # previous digit, then cancel the value
    check("Timing: Back on the first digit cancels the value", m.mem.read16(_sym(m, "s_tmEdit") + 10) == 2500
          and m.mem.read8(_sym(m, "s_tmDigit")) == 0xFF)
    _key(m, "back")
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        e = f.read()
    check("Timing: EEPROM has the windows and the ON/OFF record (0x3E40) in both copies",
          e[0x2010:0x201C] == e[0x6010:0x601C] == struct.pack("<6H", *want[0])
          and e[0x3E40:0x3E48] == e[0x7E40:0x7E48] == bytes([0x43, 0x45, 2, 0x36, 0, 0, 0, 0x38]), (e[0x2010:0x201C].hex(), e[0x3E40:0x3E48].hex()))
    # Community Extras -> Reboot Device: everything stays
    for _ in range(4):                                           # overview -> Work Mode Set -> Enter Setting -> menu -> home
        _key(m, "back")
    run(m, 2)
    _key(m, "back")
    found = _go_line(m, "CE_MainMenu_OkExtras", 8)
    _key(m, "ok")
    found = _go_line(m, "CE_Reboot_Ask", 12) and found
    _key(m, "ok")
    r0 = m.reboots
    _key(m, "ok")
    for _ in range(30):
        run(m, 1)
        if m.reboots > r0:
            break
    run(m, 30)
    check("Timing: after Reboot Device the windows, ON/OFF and the work mode are unchanged",
          found and m.reboots == r0 + 1 and _tm(m) == want, (found, m.reboots, _tm(m)))
    # the energy manager: a window that is OFF is no window (standby), Sofar would discharge at its power
    m.mem.write8(_sym(m, "g_dailyRestartDone"), 1)
    now = m.mem.read8(_sym(m, "g_clockBcd") + 2) << 8 | m.mem.read8(_sym(m, "g_clockBcd") + 1)
    # the charge window lies where the clock is not (the clock is the host's: 01:00..02:00 failed at night)
    chg = (0x0100, 0x0200) if now >= 0x0300 else (0x0400, 0x0500)
    for i, v in enumerate([chg[0], chg[1], 1000, 0x0000, 0x2359, 800]):
        m.mem.write16(_sym(m, "g_timingCfg") + 6 * i, v)
    m.mem.write8(_sym(m, "s_tmOn"), 3)
    run(m, 65)
    on = m.mem.read8(_sym(m, "g_dspCmdMode")), m.mem.read16(_sym(m, "g_dspDischargePowerW"))
    m.mem.write8(_sym(m, "s_tmOn"), 1)
    run(m, 65)
    off = m.mem.read8(_sym(m, "g_dspCmdMode"))
    check("Timing: in a discharge window that is ON the DSPs are told to discharge (800 W)", on == (DSPCMD_DISCHARGE, 800), on)
    check("Timing: in a discharge window that is OFF the DSPs are told standby", off == DSPCMD_STANDBY, off)
    # Modbus (Sofar's registers 0x1201..0x1206, 0x1200 = 2): overlapping windows refused, unless one is OFF
    a = m.mem.read8(_sym(m, "g_modbusAddr"))

    def wr(reg, val):
        return raw(m, struct.pack(">BBHHBH", a, 0x10, reg, 1, 2, val))[1:3]
    for reg, val in ((0x1201, 0x0600), (0x1202, 0x0F00), (0x1203, 0x0F00), (0x1204, 0x1100), (0x1205, 1000), (0x1206, 1000)):
        wr(reg, val)
    m.mem.write8(_sym(m, "s_tmOn"), 3)
    refused = wr(0x1200, 2)
    m.mem.write8(_sym(m, "s_tmOn"), 1)
    accepted = wr(0x1200, 2)
    check("Timing: Modbus work mode 2 with overlapping windows: refused (exception 3), as by Sofar", refused == b"\x90\x03", refused.hex())
    check("Timing: ... accepted when the overlapping window is OFF", accepted[:1] == b"\x10", accepted.hex())
    check("Timing: no unexpected restart", m.reboots == 1, m.reboots)


# ------------------------------------------------------------------------------- rs485dead
def _half_duplex_answers(m):
    """A request on the real bus: while the inverter drives it (P2.13 high) it hears nothing."""
    if m.gpio.out[2] >> 13 & 1:
        run(m, 1.2)
        return False
    return answers(m)


def _pin_race(m, secs=3):
    """The interrupt that ends a reply, between the read and the write of a `FIOSET |= ...` on port 2
    in a task: the read still sees P2.13 (RS485 driver enable) high, the interrupt clears it, the write
    sets it again. Done here for the first such read; returns how many there were."""
    g, cpu, seen = m.gpio, m.cpu, [0]
    rd = g.read

    def read(off, size):
        v = rd(off, size)
        if off == 0x58 and size == 4 and not cpu.ipsr:
            seen[0] += 1
            if seen[0] == 1:
                v |= 1 << 13
        return v
    g.read = read
    run(m, secs)
    g.read = rd
    return seen[0]


def _sched_race(m):
    """uC/OS-II, two interrupts before one pending switch. Task07 has taken itself out of the ready list
    and is about to call OS_Sched; UART0's interrupt (it has nothing to do) ends and asks for a switch to
    the next task; before PendSV runs, TIMER1 makes Task07 ready again. True when both were placed."""
    A, cpu, st = m.syms.addr, m.cpu, dict(arm=True, step=0)

    def sched(c, prev=cpu.hooks.get(A("OS_Sched"))):
        if st["arm"] and m.mem.read8(A("OSPrioCur")) == 7 and not c.active and not m.mem.read8(A("OSRdyTbl")) >> 7 & 1:
            st["arm"], st["step"] = False, 1
            m.scs.pend |= 1 << 5                                 # UART0
            m.scs.enabled |= 1 << 5
            c.irq_dirty = True
        return prev(c) if prev else False

    def ctxsw(c, prev=cpu.hooks.get(A("OSIntCtxSw"))):
        if st["step"] == 1 and 21 in c.active:                   # in UART0's OSIntExit: the switch is asked for
            st["step"] = 2
            m.mem.write16(A("g_timer1Cnt1"), 15)                 # this TIMER1 interrupt wakes Task07
            m.scs.pend |= 1 << 2
        return prev(c) if prev else False
    for n, f in (("OS_Sched", sched), ("OSIntCtxSw", ctxsw)):
        cpu.hooks[A(n)] = f
        cpu.cache.pop(A(n), None)
    for _ in range(30):
        run(m, 0.05)
        if st["step"] == 2:
            break
    st["arm"] = False
    return st["step"] == 2


def _out_of_step(m, samples=5):
    """The scheduler's two notes of who is running differ (looked at several times: for three
    instructions inside a switch they differ legitimately)."""
    A, n = m.syms.addr, 0
    for _ in range(samples):
        run(m, 0.01)
        n += m.mem.read32(A("OSTCBPrioTbl") + 4 * m.mem.read8(A("OSPrioCur"))) != m.mem.read32(A("OSTCBCur"))
    return n == samples


def rs485dead(image):
    """RS485 going dead until a restart: the two faults of Sofar's firmware that lead there, the bus guard
    below them, and a request that wrote behind the reply buffer."""
    ee, _, _ = base_eeprom(image)
    ee[0x1307] = ee[0x5307] = 0xAA                               # Meter Control off: the slave runs

    def slave(img):
        m = machine(img, ee)
        run(m, 14)
        return m

    def pin(m):
        return m.gpio.out[2] >> 13 & 1

    def ring(m):
        return [m.mem.read32(m.syms.addr("g_uart3Ring") + 4 * i) for i in range(4)]

    def fc4(m, reg, n, secs=2.5):
        m.modbus_tx.clear()
        q = struct.pack(">BBHH", m.mem.read8(m.syms.addr("g_modbusAddr")), 4, reg, n)
        m.uart[3].feed(q + crc(q))
        run(m, secs)
        return bytes(m.modbus_tx)

    # --- Sofar's V3.60 has the faults (else these tests look for nothing)
    c = slave(V360)
    ok0 = answers(c)
    reads = _pin_race(c)
    run(c, 5)
    check("control: V3.60 sets pins of port 2 with read-or-write; the end of a reply in between leaves the RS485 "
          "driver on for good", ok0 and reads >= 1 and pin(c) and not _half_duplex_answers(c), (ok0, reads, pin(c)))
    c.gpio.out[2] &= ~(1 << 13)
    fc4(c, 0x1000, 106)
    check("control: V3.60, function 4 with 106 registers writes behind the reply buffer (ring pointers of UART3)",
          max(ring(c)) > 255, ring(c))
    c = slave(V360)
    placed = _sched_race(c)
    bad = _out_of_step(c)
    a0 = c.mem.read16(c.syms.addr("g_taskAlive") + 8)
    run(c, 0.35)                                                 # two periods of the RS485 task
    check("control: V3.60, a second interrupt before the pending task switch: the scheduler is out of step and "
          "the RS485 task no longer runs", placed and bad and _out_of_step(c, 2) and c.mem.read16(c.syms.addr("g_taskAlive") + 8) == a0,
          (placed, bad))

    # --- this image
    m = slave(image)
    guard = lambda: (struct.unpack(">H", ask(m, 3, 0x1272, 1)[3:5] or b"\xff\xff")[0])
    check("RS485 answers; the bus guard has not acted (register 0x1272 is 0)", answers(m) and guard() == 0)
    reads = _pin_race(m, 5)
    check("no pin of port 2 is set with read-or-write: nothing can switch the RS485 driver back on",
          reads == 0 and not pin(m) and _half_duplex_answers(m) and guard() == 0, (reads, pin(m)))
    placed = _sched_race(m)
    step = _out_of_step(m)
    check("a second interrupt before the pending task switch: the scheduler stays in step", placed and not step, (placed, step))
    alive(m, "after that order of interrupts")
    for n in (99, 104, 106, 107, 125):
        fc4(m, 0x1000, n, 1.5)
    check("function 4 with 99 to 125 registers: nothing written behind the reply buffer, RS485 answers",
          max(ring(m)) <= 255 and answers(m), ring(m))
    r = fc4(m, 0x2000, 16)
    check("function 4 with a reply that fits is answered as before", len(r) == 37 and crc(r[:-2]) == r[-2:], (len(r), r[:6].hex()))
    check("... and the guard has still not acted", guard() == 0, guard())
    # the net: the driver left on with nothing to send
    m.gpio.out[2] |= 1 << 13
    run(m, 1.0)
    check("bus guard: the driver left on with nothing to send is switched off within a second; RS485 answers; "
          "counted in register 0x1272", not pin(m) and _half_duplex_answers(m) and guard() == 1, (pin(m), guard()))
    A = m.syms.addr
    m.mem.write32(A("g_uart3Ring"), 5)                           # bytes in the ring, their interrupt never comes
    m.mem.write32(A("g_uart3Ring") + 4, 2)
    m.mem.write8(A("g_uart1TxIntStat"), 1)
    m.gpio.out[2] |= 1 << 13
    run(m, 1.0)
    check("bus guard: a transmit interrupt that never comes (bytes left in the ring): the same",
          not pin(m) and ring(m)[:2] == [0, 0] and m.mem.read8(A("g_uart1TxIntStat")) == 0 and _half_duplex_answers(m)
          and guard() == 2, (pin(m), ring(m), guard()))
    ok = sum(len(ask(m, 3, 0x200, n)) == 5 + 2 * n for n in (86, 1, 43, 9, 86, 2) * 3)
    check("bus guard: 18 replies of 7 to 177 bytes afterwards, none cut, the guard quiet", ok == 18 and guard() == 2, (ok, guard()))
    check("no restart", m.reboots == 0, m.reboots)


GROUPS = {"boot": boot, "rs485": rs485, "battery": battery, "cells": cells, "display": display, "update": update,
          "timing": timing, "restart": restart, "rs485dead": rs485dead}


def parallel(image, names, jobs):
    """Each group in its own process, jobs at a time; the output in the order of the groups."""
    import concurrent.futures as cf
    import re
    import subprocess

    def one(name):
        t0 = time.time()
        r = subprocess.run([sys.executable, os.path.abspath(__file__), image, name], capture_output=True,
                           text=True, timeout=WALL + 120)
        return r.returncode, r.stdout + r.stderr, time.time() - t0
    with cf.ThreadPoolExecutor(jobs) as ex:
        results = list(ex.map(one, names))
    n_all = bad_all = 0
    code = 0
    for name, (rc, out, secs) in zip(names, results):
        print("--- %s (%.0f s)" % (name, secs))
        lines = [l for l in out.splitlines() if not l.startswith("--- ") and not re.match(r"\d+ checks, \d+ failed", l)]
        print("\n".join(lines).rstrip(), flush=True)
        m = re.search(r"^(\d+) checks, (\d+) failed", out, re.M)
        if m:
            n_all += int(m.group(1))
            bad_all += int(m.group(2))
        if rc != 0 or not m:
            code = 1
    print("%d checks, %d failed" % (n_all, bad_all))
    return 1 if code or bad_all or not n_all else 0


def main():
    av = sys.argv[1:]
    jobs = min(4, os.cpu_count() or 1)
    if "--jobs" in av:
        i = av.index("--jobs")
        jobs = max(1, int(av[i + 1]))
        del av[i:i + 2]
    if len(av) < 2 or not os.path.exists(av[0]):
        raise SystemExit(__doc__)
    image = os.path.abspath(av[0])
    names = list(GROUPS) if "all" in av[1:] else av[1:]
    unknown = [n for n in names if n not in GROUPS]
    if unknown:
        raise SystemExit("unknown group: %s (groups: %s)" % (" ".join(unknown), " ".join(GROUPS)))
    if jobs > 1 and len(names) > 1:
        return parallel(image, names, jobs)
    try:
        for n in names:
            print("--- %s" % n, flush=True)
            GROUPS[n](image)
    finally:
        cleanup()
    print("%d checks, %d failed" % (total, failed))
    return 1 if failed or not total else 0


if __name__ == "__main__":
    sys.exit(main())
