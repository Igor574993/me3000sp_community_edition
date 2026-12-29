# SPDX-License-Identifier: 0BSD
"""Functional tests of a packaged Community Edition image in the emulator (used by mkrelease.py).

usage: releasetest.py IMAGE GROUP... [--jobs N] [--selftest] [--interpreter]
       groups: boot eebus lockstep rs485 meter battery cells temps forcesoc forcesocmenu forcesocsafe batpick
               batvolt batvoltx batsafe lowbat display update updatewarn updatefile timing runonce restart
               rs485dead rs485stats rs485fast rs485defer softcharge softend energy eps can305 wifi pylontech
               modules batmsg celog rstwhy stuck service langtext
               (or: all; updates = update updatewarn updatefile)

With several groups, they run as separate processes, N at a time (default: the cores this process may use);
the longest groups (SLOW) are started first. --jobs 1 runs them one after the
other in this process. --selftest adds the emulator's own self-test (emulator/selftest.py, which runs
Sofar's V3.60, not IMAGE) as one more process in the same batch.

The emulated clock starts at 15 June 2026 10:00 (local time) in every run, not at the PC's time
(ME3K_FIXED_CLOCK, emulator/emu/hostclock.py): a run at night no longer crosses midnight or meets the daily
restart, and runs repeat exactly. Tests that need another time set it (_rtc_at). ME3K_FIXED_CLOCK set
beforehand is kept; ME3K_FIXED_CLOCK=host gives the PC's time back.

--interpreter runs the groups on the emulator's plain interpreter instead of its faster translated code
(emulator/emu/blocks.py), about half as fast. The release scripts run "boot" this way for every image that
is given out, so that no image depends on the translator alone.

IMAGE is an ARM.bin with its ARM.sym next to it; for "update", "updatewarn" and "updatefile" also its ARM.hex. Nothing else is
needed: the EEPROM the tests start from is made by the image itself (first start with an empty
EEPROM, set-up wizard). Sofar's V3.60 (reference/) serves as the control: where it has the fault a
test looks for, the test must see the fault there, else the test itself is worthless and fails.

  eebus    over a midnight no function that uses the bus of the EEPROM and the clock chip runs in an interrupt, and the
           totals Sofar saved there are saved (tasks that meet on the bus: tools/eebuscut.py)
  stuck    a task with two locks that is raised through one of them gives both back
  service  "SD Card Fault!", the battery update and the factory password prompts: the DSP exchange goes on
  langtext System Information in every language: the texts fit their buffers
  forcesoc Force charge at SOC: 15 / 19 % by default as in V3.60 (control), 5 / 9 %, a charge started by the voltage
           ends as Sofar's, Time-of-use, Passive, home screen
  forcesocmenu  ... its EEPROM record, the screen Low Battery Limits and its questions, the list, the Discharge Depth screen
  forcesocsafe  ... depth and setting that do not fit, a request of the battery, other battery types, held keys, Modbus 0x13
  batpick       the message after a battery type was picked: every type of the three lists, the depth kept, lowered or default
  batvolt       PYLON's voltages and currents in Battery Parameter: the screens say what the battery replaces or limits, and it does
  batvoltx      ... the same screens for the other battery types, the Trina list, Chinese
  batsafe       Low Battery Limits writes the DSPs' battery block back as it was, never the garbage of a PCC frame
  lowbat   Low Battery Limits when the DSPs or the EEPROM do not take a write, half way too; the DSPs' block not as expected
  boot     first start, wizard, second start, 60 s of running; the Timing start minute is repaired
  rs485    Meter Control in every state of its two copies, also as an update from V3.40 leaves them;
           the requests of a logger; Passive commands reach the DSPs, also when repeated
  meter    an external meter on RS485 (Meter Control ON, a fake meter of the 4-byte float type): the
           power the controller takes from it, also above 3,276.7 W where V3.60 wraps round (control);
           with country 2 (Anti Reflux in place of Meter Control) Down from the Anti Reflux line reaches
           the PCC line (V3.60 stops there: control)
  battery  the limits to the DSPs: normal, silent battery, pause
  cells    cell voltage protections: start, hold, end of a block; the Modbus replies; an RS485 client
           charging through a block
  temps    Cell Temp protections: off by default, the limits themselves allowed, cold and hot holds after 10
           readings, the release (3 C inside, 10 min), stale and impossible readings, the battery's charge
           request and Sofar's 24 h charge win (also in Passive), Passive BUSY
  display  the home screen while a cell protection or the pause holds; the pause in the Modbus replies
  eps      a low cell while EPS runs: SOC 0 to the DSPs, their stop, the block afterwards, the log lines
  update   the way to the boot loader: the update mark and the restart come in every case, without
           a key; the question "skip DSP update" only when it belongs there; the end of an update after 45 s (row 1 counts down)
  updatewarn  the warning before an update when the file this boot loader needs is missing or empty: every
           combination of ARM.hex / ARM.bin with boot loader 1.0, 2.0 and an unknown one, every way out
  updatefile  the whole file read before an update: damaged, incomplete and wrong files warn, the packages and
           other files that keep the rules do not; the texts; a card that cannot be read, pulled out or is too
           slow; another task's mount meanwhile; Back; the DSP exchange goes on
  timing   the Timing Mode menu with the keys: refused windows, editing, Save / Back, a reboot; a window
           that is OFF is standby; Auto windows; Sofar's Modbus registers with a window OFF
  runonce  the work mode Run Once with the keys: charge and discharge at the set power, the end by time,
           SOC limit, Stop or a clock set back; a restart during a run and after it (standby at once)
  restart  Sofar's daily restart: the energy counters saved first (V3.60 as the control), cancelled when
           no longer idle, never into an update that starts meanwhile, the 40 s time-out of the
           interrupt, Sofar's rules unchanged
  rs485dead  RS485 dead until a restart: the driver enable switched on again by a read-or-write of port 2,
           the scheduler out of step after two interrupts before one task switch (V3.60 as the control
           for both), the bus guard, function 4 with a reply longer than its buffer
  softcharge  Soft charge (the top of a Pylontech charge by the highest cell): the menu, the levels down and up,
           the hold, every end of it, the rest and what ends it, a restart during the rest, Passive commands,
           missing and wrong cell data, other batteries
  can305   Community Extras -> CAN 0x305 Values: off by default (8 zero bytes), the menu, the SMA Sunny Island
           layout (voltage, current negative while charging, temperature, SOC) against the Modbus registers,
           kept over a restart, off again; a Pylontech that sends its cell data only after a zero 0x305
           and a 0x307 (US5000 V2.3) and restarts: 5 zero frames once after 20 s without cell data, none
           while cell data arrives, one burst only for a battery without cell data, none with the setting off
  wifi     Community Extras -> Wi-Fi Module with the emulated module on UART0: Module Details (normal mode,
           command mode, no module; only read-only queries, always AT+ENTM); Wi-Fi Link cut: nothing
           answered or sent, no Wi-Fi logo, no serial update also when RS485 starts it, the menu with the
           password, Restore / Cut stored, kept over a restart; Updates by Wi-Fi: off by default (0x0438 /
           0x0439 refused with exception 7, no update; the module's requests that change something refused, reading,
           the clock and passive-mode commands allowed, RS485 not affected), on (accepted, the update runs, stubbed), the menu
           with the password, stored in both copies
  pylontech  Community Extras -> Pylontech Batteries: Stack Details pages 1 to 3 (values, the module of the lowest /
           highest cell, right-aligned rows), OK on page 1 -> Module State -> Per-Module Details and back, also
           from the home screen; Per-Module Details: the list (model by capacity, state, a second page), a
           module's pages, the status page of a module with a fault; the 29-bit requests only while the screen
           is open, 0x5000000 for the serials, never two within 2 s; "No answer" from a battery that does not
           answer
  batmsg   the battery's own protection messages (0x359): home screen, Module State, Stack Details page 3, the two
           lines on the SD card, flapping and the hourly limit, a silent battery, another battery type, Pace;
           the red LED with the text; Sofar's Event List and register 0x23D unchanged
  celog    the lines on the SD card about what the Community Edition does by itself (cell limits, rest of Soft charge,
           Run Once, pause, bus guard, start): beginning, end and its reason, only with SD Card Event Log on
  rstwhy   why it restarted: System Information page 3, registers 0x1288 / 0x1289, the start line of the SD card log;
           power on (with and without a backup cell), power dip, Reboot Device, update, daily restart, DSP link lost
           (also when the jump ends in a watchdog reset), watchdog, crash
  rs485stats  System Information page 4, the RS485 statistics: what good requests, a wrong CRC, a stray byte before a
           request (shifted), a cut request, another address count; live, layout, OK = reset, the live draw stopped
           when the page is left
  rs485fast the RS485 fast wake: a request answered 10..40 ms after it (lone, back to back), none on a busy
           bus, after a bad CRC or with a deferred function waiting; the 160 ms work keeps its cadence
  rs485defer the functions the once-a-second task carries out for RS485 (0x01, 0x04, 0x07, 0x08, 0x13, 0x31, 0x32): another
           request meanwhile does not change the table sent to the DSPs, is answered itself, and is never mixed into
           the first one's reply (that one is left out)
  softend  Soft charge when somebody else ends the charge (the DSPs, the battery, Max cell voltage) in bulk,
           in the taper and in the hold; never more than one 0 A per charge
  modules  the per-module registers over Modbus (0x1300 starts a read, 0x1500.. the modules, 0x1700.. the
           serial numbers), the emulator's RS485 client reading them
  lockstep the emulator's fast execution against its plain interpreter: random programs, and two machines
           with this image side by side under the same keys
  energy   the "today" energy counters do not go back when the controller restarts (the DSPs read theirs
           back from their EEPROM at every hello; V3.60 as the control), they follow the DSPs into a new day

Prints PASS / FAIL per check; exit code 1 if one failed. Guardrails: every case has a limit of
emulated time and the whole run one of wall-clock time (WALL seconds).
"""
import os
import re
import shutil
import struct
import sys
import tempfile
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
FIXED = "%d" % time.mktime((2026, 6, 15, 10, 0, 0, 0, 0, -1))   # a summer morning, local time
os.environ.setdefault("ME3K_FIXED_CLOCK", FIXED)                 # before the emulator is imported; the groups' processes too
sys.path.insert(0, os.path.join(ROOT, "emulator"))
from emu.machine import CCLK, Machine                            # noqa: E402
from emu.sdcard import FatVolume, make_update_card                           # noqa: E402

V360 = os.path.join(ROOT, "reference", "firmware_V360", "ES3000firmware", "ARM.bin")
WALL = 900
T0 = time.time()
TMP_PREFIX, TMP_OWNER = "me3k_reltest_", "owner.pid"


def _alive(pid):
    """Whether process pid still runs (a reused pid only keeps a folder until a later run)."""
    if os.name == "nt":                                           # os.kill(pid, 0) would end it on Windows
        import ctypes
        k32 = ctypes.WinDLL("kernel32", use_last_error=True)
        h = k32.OpenProcess(0x1000, False, pid)                   # PROCESS_QUERY_LIMITED_INFORMATION
        if not h:
            return ctypes.get_last_error() == 5                   # access denied: it exists
        code = ctypes.c_ulong()
        ok = k32.GetExitCodeProcess(h, ctypes.byref(code))
        k32.CloseHandle(h)
        return not ok or code.value == 259                        # STILL_ACTIVE
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except OSError:
        return True
    return True


def clean_old_tmp():
    """Folders of earlier runs that were stopped before their own cleanup (their SD card images can take
    gigabytes). A folder is removed only when the run that made it has ended: its owner.pid names a process
    that is gone, or it has no owner.pid and is older than a day (made before owner.pid existed). Runs in
    parallel (mkrelease.py) keep theirs."""
    base, freed, n = tempfile.gettempdir(), 0, 0
    try:
        names = [d for d in os.listdir(base) if d.startswith(TMP_PREFIX)]
    except OSError:
        return
    for d in names:
        path = os.path.join(base, d)
        try:
            with open(os.path.join(path, TMP_OWNER)) as f:
                if _alive(int(f.read().strip())):
                    continue
        except (OSError, ValueError):
            try:
                if time.time() - os.path.getmtime(path) < 86400:
                    continue
            except OSError:
                continue
        size = 0
        for root, _, files in os.walk(path):
            for fn in files:
                try:
                    size += os.path.getsize(os.path.join(root, fn))
                except OSError:
                    pass
        shutil.rmtree(path, ignore_errors=True)
        if not os.path.exists(path):
            freed, n = freed + size, n + 1
    if n:
        print("removed %d temp folder%s of earlier runs (%.1f MB)" % (n, "" if n == 1 else "s", freed / 1e6), flush=True)


clean_old_tmp()
TMP = tempfile.mkdtemp(prefix=TMP_PREFIX)
with open(os.path.join(TMP, TMP_OWNER), "w") as _f:
    _f.write(str(os.getpid()))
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


def settle(m, done, secs=12):
    """run on in steps of 0.5 s until done() is true, secs at most: for a state that follows an event
    by a time that is not exact to the second (the DSPs' change of state, a screen redraw)"""
    for _ in range(int(secs * 2)):
        if done():
            return True
        run(m, 0.5)
    return bool(done())


# the task stacks (src/app/main.c, ucos_ii.c), in bytes: painted at OSStart, the untouched part read at the end
STACKS = [("Task05", "g_stkTask05", 1024), ("Task06", "g_stkTask06", 4096), ("Task07", "g_stkTask07", 1536),
          ("Task08", "g_stkTask08", 2048), ("Task09", "g_stkTask09", 2048), ("Task10", "g_stkTask10", 2048),
          ("Task11", "g_stkTask11", 1024), ("Task12", "g_stkTask12", 1024), ("Task13", "g_stkTask13", 1024),
          ("OS idle", "OSTaskIdleStk", 1024), ("OS stat", "OSTaskStatStk", 1024)]
STK_PAINT = 0x5AA5C33C
STK_IRQ = 272 + 4      # stackcheck.py "one": the deepest interrupt with its frame (TIMER3); usable = array - 4


def _stack_use(m):
    """bytes of each task stack written since it was painted (the stacks grow down from the top)"""
    out = {}
    for name, sym, size in STACKS:
        a = m.syms.addr(sym)
        i = 0
        while i < size // 4 and m.mem.read32(a + 4 * i) == STK_PAINT:
            i += 1
        out[name] = size - 4 * i
    return out


def _stack_layout_fits(m):
    """the STACKS sizes are those of the image under test: another layout (Sofar's V3.60, older
    Community Edition images: Task11 where Task07 now grows) would be painted over its tasks' frames.
    Their rejection needs the original g_stkTask11 / g_stkTask12 lines in config/symbols.txt (V3.60
    has no ARM.sym). Only the bases are compared: the last stack of a region (Task13, Task11, OS
    stat) is not checked against what follows it."""
    bases = [m.syms.addr(sym) for _, sym, _ in STACKS]
    if None in bases or len(set(bases)) != len(bases):
        return False
    return all(b + size <= n for (_, _, size), b in zip(STACKS, bases) for n in bases if n > b)


def _stack_paint(m):
    """at OSStart: paint the stacks below the frames OSTaskCreate has put at their tops. A restart builds a new
    CPU and RAM: what was used is kept first, and the new CPU gets the hook again. Machines of
    another stack layout are not painted nor measured."""
    m.stk_peak, m.stk_painted = {}, False
    if not _stack_layout_fits(m):
        return
    at = m.syms.addr("OSStart") & ~1

    def hook(c):
        for _, sym, size in STACKS:
            a = m.syms.addr(sym)
            for i in range(size // 4 - 32):                      # the top 128 bytes: the initial frame
                m.mem.write32(a + 4 * i, STK_PAINT)
        m.stk_painted = True
        return False
    reboot = m.reboot

    def reboot_(*a, **k):
        if m.stk_painted:
            for n, v in _stack_use(m).items():
                m.stk_peak[n] = max(m.stk_peak.get(n, 0), v)
        m.stk_painted = False
        r = reboot(*a, **k)
        m.cpu.hooks[at] = hook
        return r
    m.reboot = reboot_
    m.cpu.hooks[at] = hook


def stack_peaks():
    """the highest use of every task stack over the machines of this run"""
    peak = {}
    for m in machines:
        use = dict(m.stk_peak)
        if getattr(m, "stk_painted", False):
            for k, v in _stack_use(m).items():
                use[k] = max(use.get(k, 0), v)
        for k, v in use.items():
            peak[k] = max(peak.get(k, 0), v)
    return peak


def machine(image, ee, **kw):
    p = new_file(".ee")
    with open(p, "wb") as f:
        f.write(ee)
    m = Machine(image, p, log=None, **kw)
    m.dsp.model.pv_override = 0                                  # independent of the host's clock
    m.ee_path = p
    _stack_paint(m)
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
        ee = bytearray(f.read())
    # Cell Volt protections and Soft charge are ON without a stored choice. The tests start from an inverter where
    # both were switched off (the records the menu writes), and switch on what they test; FRESH has the EEPROM as
    # the first start left it.
    FRESH[image] = bytes(ee)
    return put(put(ee, 0x3E10, PROT_OFF), 0x3E50, SOFT_OFF), m, link


FRESH = {}
PROT_OFF = bytes([0x43, 0x45, 0, 0x35, 0x50, 0x31, 0x55, 0x71])   # off, 3.550 V, 3.155 V
SOFT_OFF = bytes([0x43, 0x45, 0, 0x35, 0x20, 0x05, 0x37, 0x97])   # off, 3.520 V, 5 points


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
    key is pressed; the DSP link task only now and then, its work shows in the polling.
    A task runs when its counter goes up between two looks. Once a minute Task09 copies the counters
    to g_taskAlive[7..13] and clears them: counts made just before that (the one key press) are back
    at 0 at the next look, so after a clearing (a counter went down or a copy changed) the copy is
    compared with the counter of the last look: higher means it ran. A task that stopped keeps its
    counter, and its copy is that same number: not running."""
    tasks = {"keys": 0, "supervisor": 2, "calendar": 3, "RS485": 4, "UART0": 5, "indicators": 6}
    base = m.syms.addr("g_taskAlive")

    def look():
        return {n: (m.mem.read16(base + 2 * k), m.mem.read16(base + 2 * (7 + k))) for n, k in tasks.items()}

    last, ran, polls, secs = look(), set(), m.dsp.cmd_counts.get(0x20, 0), set()
    for i in range(24):
        if i == 6:
            m.click("back")
        run(m, 0.5)
        now = look()
        cleared = any(now[n][0] < last[n][0] or now[n][1] != last[n][1] for n in tasks)   # Task09 ran between the looks
        for n in tasks:
            c0, (c1, p1) = last[n][0], now[n]
            if (c1 > c0 and not cleared) or (cleared and (p1 > c0 or c1 > 0)):
                ran.add(n)
        last = now
        secs.add(m.mem.read8(m.syms.addr("g_clockBcd")))
    dead = [n for n in tasks if n not in ran]
    check("%s: every task is running" % what, not dead, dead)
    polls = m.dsp.cmd_counts.get(0x20, 0) - polls
    check("%s: the DSPs are polled about once a second" % what, 9 <= polls <= 16, polls)
    check("%s: the clock goes on" % what, len(secs) >= 10, len(secs))
    check("%s: RS485 answers" % what, answers(m))


# ------------------------------------------------------------------------------------ boot
def _wdt_race(image, ee):
    """The timer interrupt (TIMER3, which feeds the watchdog itself) becomes due between the two writes of a
    task's feed (Settings_LoadAll at the start). On the chip the interrupt's 0xAA after the task's 0xAA breaks the
    sequence and resets at once, unless the task's feed keeps the interrupt out: in a task (unprivileged) the
    feed's own cpsid does nothing."""
    m = machine(image, ee)
    a = m.syms.addr("WDT_Feed") & ~1
    at = None
    for k in range(a, a + 0x20, 2):                              # movs rX, #0xAA; strb rX, [rN, #8] (WDFEED)
        hw = m.mem.read16(k)
        if hw & 0xF8FF == 0x20AA and m.mem.read16(k + 2) & 0xFFC7 == 0x7200 | (hw >> 8 & 7):
            at = k + 2
            break
    t3 = next(t for t in m.timers if t.name == "TIMER3")
    shot, taken = [], []

    def hook(c):                                                 # at the store of 0xAA
        if not c.ipsr and c.control & 1 and m.wdt.armed and (m.scs.enabled >> 4) & 1 and not shot:
            shot.append(c.cycles)                                # a task's feed (not main's WDT_Start)
            t3.ir |= 1                                           # MR0 match: its interrupt is due now
            c.irq_dirty = True
        elif c.ipsr == 20 and shot and not taken:                # the interrupt's own feed: it did come
            taken.append(c.cycles - shot[0])
        return False
    if at:
        m.cpu.hooks[at] = hook
    run(m, 5)
    check("watchdog: a task's feed with the timer interrupt due between its 0xAA and 0x55: no restart, the "
          "interrupt comes right after the feed (within 1 ms)",
          at is not None and len(shot) == 1 and taken and taken[0] < CCLK // 1000 and m.reboots == 0,
          (at, len(shot), taken, m.reboots))


def boot(image):
    ee, m, link = base_eeprom(image)
    check("first start: the link to the DSPs is up", link == 1)
    check("first start: the display is on and drawn", m.lcd.on and any(m.lcd.ram))
    check("wizard: battery found (PYLON) and CAN running", m.status()["batteryType"] == 1 and m.status()["canStarted"] == 1, m.status())
    m = machine(image, ee)
    n = m.dsp.model
    e0 = m.sqw.edges
    run(m, 60)
    edges = m.sqw.edges - e0
    check("second start: 60 s without a restart", m.reboots == 0, m.reboots)
    rtc = lambda x: x.mem.read16(x.syms.addr("g_invStatus") + 0x46) & 0x20  # noqa: E731  armFaults.rtcFault
    check("the clock chip's 1 Hz pulse (EINT2) wakes Task08: one a second, no clock fault", 59 <= edges <= 61 and not rtc(m),
          (edges, rtc(m)))
    alive(m, "after 60 s")
    f = machine(image, ee)
    f.rtc_sqw = False                                            # a chip whose output has stopped
    reg0 = []
    w = f.rtc.write
    f.rtc.write = lambda reg, data: (reg0.append(data[0]) if reg == 0 else None, w(reg, data))[1]
    run(f, 30)
    stop_start = any(a & 0x80 and not b & 0x80 for a, b in zip(reg0, reg0[1:]))
    check("... without it Task08 wakes on its time-out: clock fault (ID 96), the oscillator stopped and started, no restart",
          rtc(f) and f.reboots == 0 and stop_start, (rtc(f), f.reboots, [hex(x) for x in reg0]))
    alive(f, "without the 1 Hz pulse")
    _wdt_race(image, ee)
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
    check("the whole block 0x1270..0x128F in one request: version %s.%s, free heap, restart reason power on "
          "(0x1288 = 1, 0x1289 = 0xFFFF not known), Cell Temp limits 0x128A = 45 << 8 | 5, the unused registers 0"
          % (major, minor), len(b) == 32 and b[3] == int(major) << 8 | int(minor) and b[4] == heap and not any(b[13:18])
          and b[23] == 0 and b[24] == 1 and b[25] == 0xFFFF and b[26] == 45 << 8 | 5 and not any(b[27:]),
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
            # the command and its power can reach the DSPs in different exchanges: wait up to 6 s
            # for both (a fixed 2 s failed once with the command there and the power not yet)
            for _ in range(12):
                run(m, 0.5)
                if (n.cmd, n.cmd_chg_w, n.cmd_dis_w) == (cmd, chg, dis):
                    break
            check("Passive: %s%s reaches the DSPs" % (name, rep), r[4:5] == b"\0" and (n.cmd, n.cmd_chg_w, n.cmd_dis_w) == (cmd, chg, dis),
                  (r.hex(), n.cmd, n.cmd_chg_w, n.cmd_dis_w))
    _fc10_and_queue(m)
    check("no restart", m.reboots == 0)
    alive(m, "after the requests")


def _fc10_and_queue(m):
    """Sofar's clock read (FC 0x10 with register count 0) and the DSP command queue (oldest first)"""
    a = m.mem.read8(m.syms.addr("g_modbusAddr"))
    r = raw(m, struct.pack(">BBHH", a, 0x10, 0x8000, 0))
    check("clock read: FC 0x10, register 0x8000, count 0 -> 7 BCD bytes", len(r) == 12 and r[1:3] == b"\x10\x07"
          and crc(r[:-2]) == r[-2:], r.hex())
    r = raw(m, struct.pack(">BBHH", a, 0x10, 0x1234, 0))
    check("... the same frame for another register: no reply (as Sofar's)", r == b"", r.hex())
    # a write whose byte count and first data byte equal the CRC of its first 6 bytes (registers nobody has)
    reg = next(g for g in range(0x1604, 0x1F00) if crc(struct.pack(">BBHH", a, 0x10, g, 2))[0] == 4)
    q = struct.pack(">BBHH", a, 0x10, reg, 2)
    r = raw(m, q + crc(q) + b"\0\0\0")
    check("a write to 0x%04X whose bytes 6..7 look like a clock read's CRC is a write: exception 2 (Sofar's: no reply)"
          % reg, r[1:3] == b"\x90\x02" and crc(r[:-2]) == r[-2:], r.hex())

    seen = []

    def rec(name):
        def hook(c):
            seen.append((name, c.r[0] if name == "work mode" else None))
            return True                                          # not run: only the order counts
        return hook
    hooks = {"ILink_SetReactiveModeLocked": rec("mode"), "ILink_SetReactivePowerLocked": rec("power"), "WorkMode_Set": rec("work mode")}
    for n, h in hooks.items():
        m.cpu.hooks[m.syms.addr(n)] = h
    try:
        r = raw(m, struct.pack(">BBHHBHH", a, 0x10, 0x1600, 2, 4, 1, 100))
        run(m, 1.5)
        check("one write of 0x1600 (reactive mode) and 0x1601 (power): mode first, then power (Sofar's: power first)",
              r[1:2] == b"\x10" and [s[0] for s in seen] == ["mode", "power"], (r.hex(), seen))
        seen.clear()
        q = m.syms.addr("g_dspCmdQueue")
        m.mem.write32(q, 0x1200 | 0 << 16)                      # two work mode writes before the next run
        m.mem.write32(q + 4, 0x1200 | 3 << 16)
        m.mem.write8(q + 0x50, 2)
        run(m, 1.5)
        check("two work mode writes within a second: carried out in the order written, the newer one last (Sofar's: newest first)",
              seen == [("work mode", 0), ("work mode", 3)] and m.mem.read8(q + 0x50) == 0, seen)
    finally:
        for n in hooks:
            del m.cpu.hooks[m.syms.addr(n)]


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
    m.battery.temp = -5.0
    run(m, 5)
    t = ask(m, 3, 0x211, 1)[3:5]
    check("Pylontech at -5 degC: register 0x211 reads -5 (Sofar's: 6548)", t == b"\xff\xfb", t.hex())


def state_text(m):
    """the state text the Community Edition draws in row 0 while a block holds ("" = the original's)"""
    a = m.syms.addr("s_stateText")
    return bytes(m.mem.read8(a + i) for i in range(20)).split(b"\0")[0].decode("ascii", "replace").rstrip()


def held_bars(m):
    """the home screen shows a plain line, no arrows, between the battery and the inverter
    (CE_Home_BattHeld; seen in the emulator's screenshots)"""
    a = m.syms.addr("s_battLine")                               # not in images before 1.6
    return a is not None and m.mem.read8(a) == 1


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


# Cell Temp protections on, 5 / 45 C (CE_Temp_Save)
TEMPS_ON = bytes([0x43, 0x45, 1, 0x05, 0x45, 0, 0, 0x51])


def temps(image):
    """Cell Temp protections: OFF by default; a cold cell holds charging only; the battery's charge request wins"""
    ee, _, _ = base_eeprom(image)

    def go(e, sd=False, secs=40):
        m = machine(image, e, sd_image=firmware_card({"README.txt": b"x"}), sd_inserted=True) if sd else machine(image, e)
        m.temp, m.force, m.drop = [297, 299], 0, False
        send = m.can2.send_frame

        def frame(cid, data, *a, **k):
            if cid == 0x373:
                if m.drop:                                       # 0x373 stops, the other frames go on
                    return None
                data = bytes(data[:4]) + struct.pack("<HH", *m.temp)
            elif cid == 0x35C and m.force:
                data = bytes([data[0] | 0x20]) + bytes(data[1:])
            return send(cid, data, *a, **k)
        m.can2.send_frame = frame
        run(m, secs)
        return m
    m = go(ee)
    m.temp[:] = 273, 275                                         # 0 C
    run(m, 15)
    check("Cell Temp protections off (no record): a cell at 0 C changes nothing",
          m.mem.read8(m.syms.addr("s_tempOn")) == 0 and lim(m) == (50.0, 50.0), lim(m))
    m = go(put(ee, 0x3EB0, TEMPS_ON))
    m.temp[:] = 278, 318                                         # 5 C and 45 C: the limits themselves are allowed
    run(m, 15)
    check("on, coldest cell 5 C = Min, hottest 45 C = Max: no hold (below / above only)", lim(m) == (50.0, 50.0), lim(m))
    m.temp[:] = 276, 280                                         # 3 C
    run(m, 15)
    b = ce_block(m)
    check("on, coldest cell 3 C (min 5 C): charging held at 0 A, discharging stays; 0x1278 = on + cold, 0x128A = 45 << 8 | 5",
          lim(m) == (0.0, 50.0) and b[8] == 0x40 | 0x80 and b[26] == 45 << 8 | 5, (lim(m), b[8:9], b[26:27]))
    m.force = 1
    run(m, 6)
    forced = lim(m)
    m.force = 0
    run(m, 6)
    again = lim(m)
    check("the battery asks to be charged (0x35C force charge I): the hold gives way; held again after",
          forced[0] > 0 and again == (0.0, 50.0), (forced, again))
    m.mem.write16(m.syms.addr("g_forceChargeTimers") + 2, 5)    # Sofar's charge after 24 h of standby
    run(m, 65)                                                   # the energy manager runs once a minute: it sets forcedCharge
    wake = lim(m)
    m.mem.write16(m.syms.addr("g_forceChargeTimers") + 2, 0)
    run(m, 6)
    check("Sofar's charge after 24 h of standby: the hold gives way (else it would never end); held again after",
          wake[0] > 0 and lim(m) == (0.0, 50.0), (wake, lim(m)))
    m.mem.write8(m.syms.addr("s_tempOn"), 0)
    run(m, 6)
    b = ce_block(m)
    check("switched off: charging at once, 0x1278 without the temperature bits", lim(m) == (50.0, 50.0) and b[8] == 0, (lim(m), b[8:9]))
    check("no restart", m.reboots == 0, m.reboots)

    on = put(ee, 0x3EB0, TEMPS_ON)
    m = go(on)
    m.temp[:] = 276, 280                                         # 3 C
    run(m, 6.5)
    early = lim(m)
    run(m, 8.5)
    check("a hold needs 10 readings in a row: not after 6, held after 15 s", early == (50.0, 50.0) and lim(m) == (0.0, 50.0), (early, lim(m)))
    m.temp[:] = 280, 284                                         # 7 C: 2 C inside, not enough
    tick = m.syms.addr("s_tempHitTick")
    run(m, 3)
    m.mem.write32(tick, m.mem.read32(tick) - 11 * 60 * 100 & 0xFFFFFFFF)    # the last reading at the limit 11 min ago
    run(m, 3)
    seven = lim(m)
    held7 = m.mem.read8(m.syms.addr("s_tempChg"))
    m = go(on)                                                   # 8 C at once, the 10 minutes not over: held
    m.temp[:] = 276, 280
    run(m, 15)
    m.temp[:] = 281, 285                                         # 8 C: 3 C inside
    run(m, 8)
    soon = m.mem.read8(m.syms.addr("s_tempChg")), lim(m)
    m.mem.write32(tick, m.mem.read32(tick) - 11 * 60 * 100 & 0xFFFFFFFF)
    run(m, 8)
    check("released only 3 C inside and 10 min after the last reading at the limit: held at 7 C after 10 min, "
          "held at 8 C before 10 min, free at 8 C after",
          seven == (0.0, 50.0) and held7 == 1 and soon == (1, (0.0, 50.0))
          and m.mem.read8(m.syms.addr("s_tempChg")) == 0 and lim(m)[0] > 0, (seven, held7, soon, lim(m)))
    m = go(on)
    m.temp[:] = 300, 320                                         # 47 C
    run(m, 15)
    b = ce_block(m)
    check("hottest cell 47 C (max 45 C): charging held; 0x1278 = on + hot", lim(m) == (0.0, 50.0) and b[8] == 0x40 | 0x100, (lim(m), b[8:9]))
    m.can2.send_frame = lambda *a, **k: None                      # the battery falls silent
    run(m, 15)
    check("no temperatures for more than 10 s: the function stands aside", m.mem.read8(m.syms.addr("s_tempChg")) == 0, m.mem.read8(m.syms.addr("s_tempChg")))
    m = go(on)
    m.temp[:] = 233, 240                                         # -40 C: a broken sensor
    run(m, 15)
    check("a reading of -40 C is not believed", lim(m) == (50.0, 50.0), lim(m))

    m = go(ee)                                                   # the control: protection off, the same cold
    m.mem.write8(m.syms.addr("g_storageMode"), 3)                # work mode Passive
    m.temp[:] = 276, 280
    run(m, 15)
    ctl = passive(m, 0x42, 0x102, 1000)
    check("Passive, protection off, the same cold cell: a charge command is accepted", ctl is not None and ctl[1] == 0, ctl)
    m = go(on)
    m.mem.write8(m.syms.addr("g_storageMode"), 3)                # work mode Passive
    m.temp[:] = 276, 280
    run(m, 15)
    ch, dis0 = passive(m, 0x42, 0x102, 1000), passive(m, 0x42, 0x101, 1000)
    check("Passive, cold hold: a charge command is BUSY without a reason bit (0x1278 has it); a discharge command is accepted",
          ch is not None and ch[1] == 3 and ch[0] & 0xF0 == 0 and dis0 is not None and dis0[1] == 0, (ch, dis0))
    m.mem.write16(m.syms.addr("g_forceChargeTimers") + 2, 5)    # Sofar's charge after 24 h of standby, in Passive too
    run(m, 65)
    wake = lim(m)
    run(m, 6 * 60)                                               # its 5 minutes run down, as they could not while held
    dis = passive(m, 0x42, 0x101, 1000)
    check("Passive, cold hold, Sofar's charge after 24 h of standby: the hold gives way, the 5 minutes run down, "
          "then a discharge command is accepted again (else Passive stays locked) and charging is held again",
          wake[0] > 0 and m.mem.read16(m.syms.addr("g_forceChargeTimers") + 2) == 0 and dis is not None and dis[1] == 0
          and lim(m)[0] == 0.0, (wake, m.mem.read16(m.syms.addr("g_forceChargeTimers") + 2), dis, lim(m)))
    temps_more(image, ee, go)



def _fc_start(image, e, soc, depth=80, volt=48.0):
    """A Pylontech whose SOC and voltage stay where the test puts them (m.battery.soc, .v): the emulated battery is
    below 46.6 V at a low SOC, which starts the charge by itself"""
    m = machine(image, e)
    b, cls = m.battery, type(m.battery)
    b.v = volt
    b.__class__ = type("FixedBattery", (cls,), {
        "voltage": property(lambda s: s.v),
        "apply_power": lambda s, watts, dt: setattr(s, "current", watts / 48.0)})
    b.soc = soc
    m.asks = False                                               # 0x35C "charge me": when the test says so (the emulated
    send = m.can2.send_frame                                     # battery does below 10 %, a real one below 5 %)
    m.can2.send_frame = lambda i, d, *a, **k: send(i, bytes([d[0] & 0xCF | (0x20 if m.asks else 0)]) + bytes(d[1:]) if i == 0x35C else d, *a, **k)
    run(m, 25)
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 1)           # Sofar's daily restart: done today
    m.mem.write16(m.syms.addr("g_bms") + 0x12, depth)            # Discharge Depth, EPS and on-grid: the DSPs refuse
    m.mem.write16(m.syms.addr("g_bms") + 0x14, depth)
    m.dsp.model.depth_off = depth                                # by the latter, in every work mode
    _fc_block(m)
    return m


def _fc_block(m, on=None, off=None):
    """the DSPs' battery block (parameter 0x3B) as g_bms has it; on, off: other depths, in the DSPs only"""
    a = m.syms.addr("g_bms")
    w = [m.mem.read16(a + 2 * i) for i in range(18)]
    w[0] = m.mem.read16(a + 0x24) or 1                           # the type code
    w[9], w[10] = w[9] if off is None else off, w[10] if on is None else on
    m.dsp.params[0x3B] = struct.pack(">18H", *w) + bytes(28)


def _fc(m, soc, volt=48.0):
    """the two flags (1 = forced charge, 2 = discharging blocked) after the energy manager's next pass, which comes with
    the clock's next minute: the clock is put 3 s before it once the values have gone to the DSPs and back"""
    m.battery.soc, m.battery.v = soc, volt
    run(m, 5)
    t = m.rtc.now()
    m.rtc.offset += 57 - t.tm_sec
    m.mem.write8(m.syms.addr("g_clockBcd"), 0x57)
    minute = m.mem.read8(m.syms.addr("g_clockBcd") + 1)
    run(m, 7)
    if m.mem.read8(m.syms.addr("g_clockBcd") + 1) == minute:
        return -1                                                # no new minute, so no pass: fails every check
    return m.mem.read8(m.syms.addr("g_sysFlags") + 2) >> 5 & 3


def _fc_low(m, soc):
    """46.5 V long enough to count with a setting below 15 %"""
    _fc(m, soc, 46.5)
    run(m, 50)
    return _fc(m, soc, 46.5)


def _fc_line(m):
    a = m.syms.addr("s_reasonLine")
    return bytes(m.mem.read8(a + i) for i in range(40)).split(b"\0")[0].decode("ascii", "replace")


def _fc_rec(soc):
    return bytes([0x43, 0x45, soc, 0x42, 0, 0, 0, 0x42 + soc])


def _fc_open(m):
    """Community Extras -> Pylontech Batteries -> Low Battery Limits (password); found, the rows"""
    found, rows = _extras(m, "CE_PylMenu_Open") and _go_line(m, "CE_LowBat_Open", 6), {}
    _key(m, "ok")
    for k in PASSWORD:
        rows = _lb_rows(m, lambda: _key(m, k))
    return found, rows


def _lb_rows(m, fn):
    """as _rows, for the screen Low Battery Limits: a number drawn over the end of its row is put into it, "<80%>" """
    a, rows = m.syms.addr("LCD_DrawText") & ~1, {}

    def hook(c):
        t = bytes(m.mem.read8(c.r[2] + i) for i in range(40)).split(b"\0")[0].decode("ascii", "replace")
        col, row = c.r[0] & 0xFF, c.r[1] & 0xFF
        rows[row] = (rows.get(row, "").ljust(col)[:col] + "<%s>" % t if c.r[3] & 0xFF else t).rstrip()
        return False
    m.cpu.hooks[a] = hook
    m.cpu.cache.pop(a, None)
    fn()
    del m.cpu.hooks[a]
    m.cpu.cache.pop(a, None)
    return rows


def _lb(m):
    """what the screen Low Battery Limits has: picked line, 1 = being changed, on-grid, EPS, Force charge at SOC"""
    return tuple(m.mem.read8(m.syms.addr("s_lowBat") + i) for i in range(5))


def _lb_set(m, line, want):
    """pick line 0..2, OK, and change its number with the keys; not saved yet; the three numbers"""
    for _ in range(3):
        if _lb(m)[0] != line:
            _key(m, "down")
    run(m, 0.6)                                                  # OK counts half a second after the screen appeared
    _key(m, "ok")
    run(m, 0.6)
    for _ in range(100):
        v = _lb(m)[2 + line]
        if v == want:
            break
        _key(m, "up" if v < want else "down")
    return _lb(m)[2:]


def _fc_depth_menu(m, rows=None):
    """Enter Setting -> Battery Parameter (password) -> PYLON -> Discharge Depth; the rows of that screen"""
    if not m.backlight:
        _key(m, "back")
    _key(m, "back")
    m.mem.write8(_sym(m, "g_menuSel"), 0)
    _key(m, "ok")
    found = _go_line(m, "Menu_Settings_OkBattery", 20)
    _key(m, "ok")
    for k in PASSWORD:
        _key(m, k)
    _key(m, "ok", 2)
    found = _go_line(m, "Menu_BatDischargeDepth", 8) and found
    (rows if rows is not None else {}).update(_rows(m, lambda: _key(m, "ok")))
    return found


def forcesoc(image):
    ee, _, _ = base_eeprom(image)
    MAN = ((16, 48.0), (15, 48.0), (16, 48.0), (18, 48.0), (19, 48.0), (30, 48.0), (17, 46.6), (17, 46.5), (17, 48.0), (17, 49.6),
           (17, 49.7), (30, 46.5), (30, 48.0))
    seen = {}
    for name, img in (("CE", image), ("V3.60", V360)):
        m = _fc_start(img, ee, 30)
        seen[name] = [_fc(m, s, v) for s, v in MAN]
    check("without a stored choice as V3.60 (control): SOC 16 no charge, 15 charge, 16 and 18 still, 19 off; at 17 "
          "46.6 V no charge, 46.5 V charge, 49.6 V still, 49.7 V off; discharging blocked below 20 (depth 80 %)",
          seen["CE"] == seen["V3.60"] == [2, 3, 3, 3, 2, 0, 2, 3, 3, 3, 2, 3, 0], seen)

    five = put(ee, 0x3ED0, _fc_rec(5))
    m = _fc_start(image, five, 30, 90)
    r = [_fc(m, s) for s in (15, 10, 9, 6, 5)]
    line = _fc_line(m)
    check("5 %, depth 90 %: discharging free at 15 and 10, blocked at 9 and 6 without a charge, charge at 5; home screen "
          "\"Force chrg: SOC 5%\"", r == [0, 0, 2, 2, 3] and line == "Force chrg: SOC 5%", (r, line))
    a = _fc(m, 8)
    line = _fc_line(m)
    r = [a, _fc(m, 9), _fc(m, 10)]
    check("... still charging at 8 (\"Force chrg until SOC 9%\"), off at 9 with discharging blocked, free at 10: no cycle",
          r == [3, 2, 0] and line == "Force chrg until SOC 9%", (r, line))

    # started by the voltage: ends as Sofar's
    r = [_fc(m, 12, 46.5), _fc(m, 12, 48.0), _fc(m, 12, 46.5)]
    run(m, 50)
    r += [_fc(m, 12, 46.5), _fc(m, 12, 48.0)]
    line = _fc_line(m)
    r += [_fc(m, 18, 48.0), _fc(m, 19, 48.0)]
    check("5 %, 46.5 V at SOC 12 in one pass: nothing; in two, 55 s apart: charge, and on with 48.0 V until 19 % "
          "(\"until SOC 19%\"), not off and on every minute", r == [0, 0, 0, 3, 3, 3, 0] and line == "Force chrg until SOC 19%", (r, line))
    r = [_fc_low(m, 12), _fc(m, 12, 49.7)]
    check("... or until 49.7 V", r == [3, 0], r)
    _fc(m, 12, 46.5)
    run(m, 120)                                                  # its passes meanwhile: 46.5 V too, so this charges
    m.battery.v = 48.0
    r = [_fc(m, 12, 48.0), _fc(m, 19, 48.0), _fc(m, 5), _fc(m, 7, 46.5), _fc(m, 9, 46.5), _fc(m, 9, 48.0)]
    check("... a charge started at 5, one low pass meanwhile: not ended while low, but still at 9", r == [3, 0, 3, 3, 3, 2], r)
    r = [_fc(m, 5, 48.0), _fc(m, 9, 48.0)]
    check("... a later charge started by the SOC ends at 9 again", r == [3, 2], r)
    # a Time-of-use rule takes over during a charge started by the voltage: not remembered afterwards
    r = [_fc_low(m, 12)]
    rule = m.syms.addr("g_touSchedule")
    for i, v in enumerate([1, 0, 0, 23, 59, 100, 0, 0, 1, 11, 31] + [1] * 7):       # all day, 0 W: hold
        m.mem.write16(rule + 2 * i, v)
    m.mem.write8(m.syms.addr("g_storageMode"), 1)
    r.append(_fc(m, 12, 48.0))
    on = sv(m, "g_touNoRule") == 0
    m.mem.write16(rule, 0)                                       # the rule is over
    r += [_fc(m, 12, 48.0), _fc(m, 5, 48.0), _fc(m, 9, 48.0)]
    check("5 %, a Time-of-use rule between: the charge started by the voltage is forgotten, the next one ends at 9",
          on and r == [3, 2, 0, 3, 2], (on, r))
    # the rule charges with its own power, and its flag is taken over by the low-battery rule
    r = [_fc_low(m, 12)]
    for i, v in enumerate([1, 0, 0, 23, 59, 100, 1000, 0, 1, 11, 31] + [1] * 7):    # all day, 1000 W up to 100 %
        m.mem.write16(rule + 2 * i, v)
    r.append(_fc(m, 12, 48.0))
    w = m.mem.read16(m.syms.addr("g_dspChargePowerW"))
    m.mem.write8(m.syms.addr("g_storageMode"), 0)
    m.mem.write8(m.syms.addr("g_storageModePrev"), 0)
    r += [_fc(m, 12, 48.0)]
    m.mem.write16(rule, 0)
    m.mem.write16(rule + 12, 0)
    m.mem.write16(rule, 1)                                       # one low pass, then a rule for two minutes, one low pass
    r2 = [_fc(m, 12, 46.5)]
    m.mem.write8(m.syms.addr("g_storageMode"), 1)
    run(m, 115)
    m.mem.write8(m.syms.addr("g_storageMode"), 0)
    m.mem.write8(m.syms.addr("g_storageModePrev"), 0)
    r2 += [_fc(m, 12, 46.5)]
    m.mem.write16(rule, 0)
    check("... two low passes with a rule of two minutes between: no charge", r2 == [0, 0], r2)
    check("... a rule that charges with 1000 W: its charge is not carried on to 19 %", w == 1000 and r[0] == 3 and r[1] & 1
          and r[2] == 0, (w, r))
    m.mem.write8(m.syms.addr("g_storageMode"), 3)
    r = _fc(m, 14, 49.0)                                         # the DSPs take discharging back at 13 % and above 48.5 V
    ok = passive(m, 0x42, 0x101, 1000)
    c = _fc(m, 5, 48.0)
    busy = passive(m, 0x42, 0x101, 1000)
    check("5 %, Passive: a discharge command accepted at SOC 14, BUSY during the charge at 5",
          r == 0 and ok is not None and ok[1] == 0 and c == 3 and busy is not None and busy[1] == 3, (r, ok, c, busy))
    # the setting raised during a charge, and lowered
    m.mem.write8(m.syms.addr("s_fcSoc"), 15)
    r = [_fc(m, 12, 48.0)]
    m.mem.write8(m.syms.addr("s_fcSoc"), 5)
    r.append(_fc(m, 12, 48.0))
    check("changed during a charge at SOC 12: 15 % keeps it, 5 % ends it with the next pass", r == [3, 0], r)
    alive(m, "Force charge at SOC")
    m = _fc_start(image, five, 30, 90)
    m.mem.write8(m.syms.addr("g_productSN"), ord("T"))           # the Trina variant: the two voltages only
    r = [_fc(m, 5), _fc_low(m, 12), _fc(m, 19), _fc(m, 19, 49.7)]
    check("Trina variant with 5 % stored: the setting has no effect (SOC 5 no charge; 46.5 V charge until 49.7 V)",
          sv(m, "g_oemTrina") == 1 and -1 not in r and [x & 1 for x in r] == [0, 1, 1, 0], (sv(m, "g_oemTrina"), r))


def forcesocmenu(image):
    ee, _, _ = base_eeprom(image)
    five = put(ee, 0x3ED0, _fc_rec(5))
    # the record
    bad = {"5 %": (five, 5), "none": (ee, 15), "4 %": (put(ee, 0x3ED0, _fc_rec(4)), 15), "16 %": (put(ee, 0x3ED0, _fc_rec(16)), 15),
           "check": (put(ee, 0x3ED0, _fc_rec(5)[:7] + b"\x46"), 15), "first copy": (bytearray(five), 5)}
    bad["first copy"][0][0x3ED2] = 0x0F
    got = {k: (sv(_fc_start(image, e, 30), "s_fcSoc"), w) for k, (e, w) in bad.items()}
    check("record: 5 read; none, 4, 16 and a wrong check = 15; a damaged first copy: the second counts",
          all(g == w for g, w in got.values()), got)

    # ---- the screen Low Battery Limits
    b = _sym(machine(image, ee), "g_bms")

    def now(m):
        return sv(m, "s_fcSoc"), _ee_now(m)[0x3ED2], m.mem.read16(b + 0x14), m.mem.read16(b + 0x12), m.dsp.model.depth_off

    LIST = ["Stack Details", "Per-Module Details", "Cell Volt Protection OFF", "Cell Temp Protection OFF", "Soft Charge          OFF"]
    ON, EPS, SOC = "Discharge Depth        %3s", "EPS (power cut) depth  %3s", "Force charge at SOC    %3s"
    m = _fc_start(image, ee, 45)
    found, rows = _fc_open(m)
    check("Low Battery Limits (password): 80, EPS 80, 15; the first line picked, where it stops and its default",
          found and [rows.get(i, "") for i in range(9)] == ["Low Battery Limits", "<" + ON % "80%" + ">", EPS % "80%", SOC % "15%", "",
                                                            "Stops at SOC 20%", "Default: 80%", "", "OK: change      Back: exit"], rows)
    r = []
    for k in ("down", "down", "down", "up", "up"):
        rows = _lb_rows(m, lambda: _key(m, k))
        r.append((_lb(m)[0], [i for i in (1, 2, 3) if rows[i][:1] == "<"], rows.get(5), rows.get(6)))
    power, grid = (1, [2], "Power cut: stops at 20%", "Default: 80%"), (2, [3], "From grid, 15% up to 19%", "Default: 15%")
    check("... Up and Down pick a line, round at the ends; the texts are those of the line; no number changes",
          r == [power, grid, (0, [1], "Stops at SOC 20%", "Default: 80%"), grid, power] and _lb(m)[2:] == (80, 80, 15), r)
    r = _lb_set(m, 2, 10)
    rows = _lb_rows(m, lambda: _key(m, "down", 8))
    low = _lb(m)
    _key(m, "up", 12)
    check("... Force charge at SOC, OK: only the number is inverted; 5 to 15", r == (80, 80, 10) and rows.get(3) == (SOC % "").rstrip().ljust(23) + "< 5%>"
          and rows.get(5) == "From grid, 5% up to 9%" and rows.get(8) == "OK: save      Back: cancel" and low == (2, 1, 80, 80, 5)
          and _lb(m)[4] == 15, (r, rows, low, _lb(m)))
    _key(m, "down", 5)
    _key(m, "back")
    r = _lb(m), now(m)[0]
    _lb_set(m, 2, 8)
    rows = _lb_rows(m, lambda: _key(m, "ok"))
    run(m, 1)
    check("... Back: 15 again, nothing saved; changed to 8, OK: saved without a question, the line picked again", r == ((2, 0, 80, 80, 15), 15)
          and _lb(m) == (2, 0, 80, 80, 8) and now(m) == (8, 8, 80, 80, 80) and "Go deeper than normal?" not in rows.values(), (r, _lb(m), now(m)))
    r = [_lb_set(m, 0, 83)]
    _key(m, "up", 3)
    r.append(_lb(m)[2:])
    _key(m, "down", 16)
    r.append(_lb(m)[2:])
    _key(m, "back")
    check("... 8 chosen below what the depth allows: it stays 8 at 83 and 86, and at 70", r == [(83, 83, 8), (86, 86, 8), (70, 70, 8)], r)
    _lb_set(m, 2, 15)
    _key(m, "ok")
    run(m, 1)
    r = [_lb_set(m, 0, 83)]
    rows = _lb_rows(m, lambda: _key(m, "up"))
    _key(m, "down")
    text = [rows.get(7)]
    rows = _lb_rows(m, lambda: _key(m, "up", 12))
    r.append(_lb(m)[2:])
    text += [rows.get(5), rows.get(7), rows.get(1), rows.get(3)]
    _key(m, "down", 10)
    r.append(_lb(m)[2:])
    _key(m, "back")
    check("... on-grid 83: EPS goes with it, the setting down to 12; at most 90 with 5; down to 80: 15 again", r == [(83, 83, 12), (90, 90, 5), (80, 80, 15)]
          and text == ["Deeper: more battery wear.", "Stops at SOC 10%", "DEEP: wear, may switch off", (ON % "").rstrip().ljust(23) + "<90%>",
                       SOC % "5%"], (r, text))
    _key(m, "back")
    check("... Back: the list, with the depth", _screen(m) == _sym(m, "CE_PylMenu") & ~1 and _pyl_list(m) == LIST + ["Low Battery Limits   80%"],
          _pyl_list(m))

    def again(m):
        _go_line(m, "CE_LowBat_Open", 6)
        _key(m, "ok")
        for k in PASSWORD:
            _key(m, k)
    again(m)
    _lb_set(m, 0, 70)
    _key(m, "ok")
    run(m, 1)
    r = [now(m)[2:], _lb_set(m, 1, 80)]
    _key(m, "down", 12)
    r.append(_lb(m)[2:])
    _key(m, "up", 10)
    _key(m, "ok")
    run(m, 1)
    words = m.dsp.params[0x3B][18:22]
    r += [now(m)[2:], _lb_set(m, 0, 75)]
    check("... on-grid 70 saved: EPS too; EPS 80 on its own, never below on-grid; on-grid 75: EPS stays 80", words == bytes([0, 80, 0, 70]) and r
          == [(70, 70, 70), (70, 80, 15), (70, 70, 15), (70, 80, 80), (75, 80, 15)], r)
    m = _fc_start(image, ee, 45, 80)
    _fc_block(m, 70, 80)
    _fc_open(m)
    r = [_lb(m)[2:], _lb_set(m, 0, 82)]
    _key(m, "down", 12)
    r.append(_lb(m)[2:])
    _key(m, "back")
    r.append(_lb_set(m, 1, 90))
    ask = _lb_rows(m, lambda: _key(m, "ok"))
    _key(m, "back")
    r += [_lb(m), now(m)[0]]
    _key(m, "back")
    r.append(_lb(m))
    check("... 70 / 80 stored: on-grid 82 takes EPS along, back at 70 it is 80 again; EPS 90: 5 %; the question, Back: the change, Back: undone",
          r == [(70, 80, 15), (82, 82, 13), (70, 80, 15), (70, 90, 5), (1, 1, 70, 90, 5), 15, (1, 0, 70, 80, 15)], r)
    check("... only EPS is deep: the question says so", [ask.get(i) for i in range(9)]
          == ["Go deeper than normal?", ON % "70%", EPS % "90%", SOC % "5%", "In a power cut only 10%", "stays in the battery: more",
              "wear, may switch off.", "Rated for 90%? See manual.", "OK: save      Back: change"], ask)
    m = _fc_start(image, ee, 45)
    _fc_open(m)
    r = _lb_set(m, 0, 90)
    ask = _lb_rows(m, lambda: _key(m, "ok"))
    run(m, 1)
    m.dsp.model.depth_off = None
    _key(m, "ok")
    run(m, 3)
    e = _ee_now(m)
    check("... 90: the question", r == (90, 90, 5) and [ask.get(i) for i in range(9)]
          == ["Go deeper than normal?", ON % "90%", SOC % "5%", "Only 10% stays in the", "battery: more wear, may", "switch off, and nothing is",
              "left for a power cut.", "Rated for 90%? See manual.", "OK: save      Back: change"], (r, ask))
    check("... OK: 5 % in both copies, 90 / 90 % at the DSPs, the line picked again", now(m) == (5, 5, 90, 90, 90)
          and e[0x3ED0:0x3ED8] == e[0x7ED0:0x7ED8] == _fc_rec(5) and _lb(m) == (0, 0, 90, 90, 5), (now(m), e[0x3ED0:0x3ED8].hex(), _lb(m)))
    _lb_set(m, 2, 7)
    r = _lb(m)
    _key(m, "back")
    r2 = _lb_set(m, 0, 88)
    rows = _lb_rows(m, lambda: _key(m, "ok"))
    run(m, 1)
    check("... with 90 the setting cannot go above 5; back to 88: no question, 7", r[4] == 5 and r2 == (88, 88, 7) and now(m) == (7, 7, 88, 88, 88)
          and "Go deeper than normal?" not in rows.values(), (r, r2, now(m)))
    _key(m, "back")
    got = []
    for one in ("s_protOn", "s_tempOn", "s_softOn"):             # one at a time: each line shows its own switch
        for s in ("s_protOn", "s_tempOn", "s_softOn"):
            m.mem.write8(m.syms.addr(s), s == one)
        _key(m, "back")
        _key(m, "ok")
        got.append([t[-3:] for t in _pyl_list(m)[2:]])
    check("... each switch ON alone: ON on its own line only; 88%", got == [[" ON", "OFF", "OFF", "88%"], ["OFF", " ON", "OFF", "88%"],
          ["OFF", "OFF", " ON", "88%"]], got)
    m.mem.write16(b + 0x24, 0)
    _key(m, "back")
    _key(m, "ok")
    none = _pyl_list(m)[5]
    again(m)
    _key(m, "back")
    run(m, 1)
    r = _pyl_list(m)[5]
    check("... the depth was never read: --; after the screen, which reads it: 88%", none == "Low Battery Limits    --"
          and r == "Low Battery Limits   88%", (none, r))

    m = _fc_start(image, e, 45, 90)
    m.battery.online = False                                     # its 0x351 would replace words 1 and 5
    run(m, 3)
    own = bytearray(m.dsp.params[0x3B])                          # words that differ from g_bms: they must come back as they are
    own[2:4], own[6:8], own[10:12], own[34:36] = b"\x01\x11", b"\x02\x13", b"\x02\x1B", b"\x00\x77"
    was = m.dsp.params[0x3B] = bytes(own)
    rest = [m.mem.read16(b + i) for i in (0, 2, 6, 8, 10, 12, 14, 16)]
    _fc_open(m)
    r = _lb(m)[2:], _lb_set(m, 0, 80)
    rows = _lb_rows(m, lambda: _key(m, "ok"))
    run(m, 3)
    sent = m.dsp.stored[0x3B]
    check("after a restart 90 / 90 / 5; back to 80: 80 and 15 come with it, no question, saved", r == ((90, 90, 5), (80, 80, 15))
          and "Go deeper than normal?" not in rows.values() and now(m) == (15, 15, 80, 80, 80), (r, rows, now(m)))
    check("... only the two depths of the DSPs' block are changed, the other battery parameters stay", sent[:18] == was[:18]
          and sent[18:22] == bytes([0, 80, 0, 80]) and sent[22:36] == was[22:36]
          and [m.mem.read16(b + i) for i in (0, 2, 6, 8, 10, 12, 14, 16)] == rest, (was.hex(), sent.hex()))
    # ---- what asks, equal numbers after a save, the texts that say why a key does nothing
    def asks(m, line, want):
        _lb_set(m, line, want)
        q = "Go deeper than normal?" in _lb_rows(m, lambda: _key(m, "ok")).values()
        run(m, 1)
        return q
    m = _fc_start(image, ee, 45)
    _fc_open(m)
    r = [asks(m, 0, 81)]
    _key(m, "ok")
    run(m, 2)
    r += [now(m), asks(m, 0, 70), asks(m, 1, 80), asks(m, 1, 90)]
    _key(m, "ok")
    run(m, 2)
    r += [asks(m, 0, 80), asks(m, 0, 85)]
    check("81 asks; 70 / 90: 80 / 90 does not (80 is not above 80), 85 / 90 does", r == [True, (14, 14, 81, 81, 81), False, False, True, False, True], r)
    m = _fc_start(image, ee, 45, 80)
    _fc_block(m, 70, 80)
    _fc_open(m)
    _lb_set(m, 0, 80)
    _key(m, "ok")
    run(m, 1)
    r = _lb_set(m, 0, 70)
    check("70 / 80, on-grid 80 saved, then 70 again: EPS goes with it, as after opening the screen anew", r == (70, 70, 15), r)
    m = _fc_start(image, five, 45, 90)
    _fc_open(m)
    r = _lb_set(m, 2, 5), _lb_rows(m, lambda: _key(m, "up")).get(7), _lb(m)[4]
    _key(m, "back")
    _lb_set(m, 1, 90)
    r += (_lb_rows(m, lambda: _key(m, "down")).get(7),)
    m = _fc_start(image, ee, 45)
    _fc_open(m)
    _lb_set(m, 1, 80)
    r += _lb_rows(m, lambda: _key(m, "down")).get(7), _lb(m)[2:]
    check("Force charge at SOC cannot go up at 90, EPS not down to below on-grid: the screen says why", r == ((90, 90, 5),
          "Higher: lower the depths", 5, "Not below Discharge Depth", "Not below Discharge Depth", (80, 80, 15)), r)

    # ---- Peak Shaving (work mode 4) looks at the EPS depth only
    r = []
    for mode in (0, 4):
        m = _fc_start(image, five, 45, 80)
        _fc_block(m, 70, 90)
        m.mem.write8(_sym(m, "g_storageMode"), mode)
        rows = _fc_open(m)[1]
        r.append(rows.get(5))
        _lb_set(m, 0, 85)
        rows = _lb_rows(m, lambda: _key(m, "ok"))
        r.append(rows.get(4))
        _key(m, "back")
        _key(m, "back")
        run(m, 1)
        _key(m, "back")
        r.append(_pyl_list(m)[5][-3:])
    check("70 / EPS 90 in Self-use and in Peak Shaving: where it stops, the question, the list", r == ["Stops at SOC 30%", "In a power cut only 10%",
          "70%", "Peak Shaving: EPS counts", "Only 10%", "90%"], r)

    # ---- one depth stored too deep; the note stays until it is saved
    r = []
    for on, eps in ((70, 90), (90, 70)):
        m = _fc_start(image, ee, 45, 80)
        _fc_block(m, on, eps)
        rows = _fc_open(m)[1]
        r.append((_lb(m)[2:], rows.get(7)))
        run(m, 0.6)
        _key(m, "ok")
        run(m, 1)
        rows = _lb_rows(m, lambda: (_key(m, "ok"), run(m, 2)))
        r.append((m.dsp.params[0x3B][21], m.dsp.params[0x3B][19], rows.get(7)))
    check("70 / EPS 90 and 90 / EPS 70 stored with 15 %: \"save to lower\"; OK, OK does", r == [((70, 80, 15), "Stored 90%: save to lower"), (70, 80, ""),
          ((70, 70, 15), "Stored 90%: save to lower"), (70, 70, "")], r)
    m = _fc_start(image, ee, 45, 90)
    _fc_open(m)
    _lb_set(m, 2, 6)
    rows = _lb_rows(m, lambda: _key(m, "down"))
    check("90 stored, Force charge at SOC lowered to 5: it still says that a save lowers the depth", _lb(m)[2:] == (80, 80, 5)
          and rows.get(7) == "Stored 90%: save to lower", (_lb(m), rows))
    r = []
    for back in (False, True):                                   # changed over RS485 (Modbus 0x13) while the screen is open
        if back:
            _lb_set(m, 0, 75)
        _fc_block(m, *((70, 70) if back else (80, 80)))
        m.mem.write16(b + 0x14, 70 if back else 80)
        m.mem.write16(b + 0x12, 70 if back else 80)
        run(m, 0.6)
        rows = _lb_rows(m, lambda: (_key(m, "back" if back else "ok"), run(m, 2)))
        r.append((_lb(m)[1:], rows.get(7), sv(m, "s_fcSoc"), m.dsp.params[0x3B][18:22]))
    check("... changed elsewhere meanwhile: OK, or Back, shows those numbers first and saves nothing", r
          == [((0, 80, 80, 15), "", 15, bytes([0, 80] * 2)), ((0, 70, 70, 15), "", 15, bytes([0, 70] * 2))], r)

    m = _fc_start(image, ee, 45, 90)                             # 90 % set by Sofar's remote access
    found, rows = _fc_open(m)
    r = _lb(m)[2:]
    run(m, 0.6)
    _key(m, "ok")
    run(m, 1)
    _key(m, "ok")
    run(m, 2)
    check("90 % stored with 15 %: the depth in use, 80, and \"Stored 90%: save to lower\"; OK, OK: 80 / 80 stored without a question",
          r == (80, 80, 15) and rows.get(7) == "Stored 90%: save to lower" and now(m)[2:] == (80, 80, 80) and sv(m, "s_fcSoc") == 15
          and _lb(m) == (0, 0, 80, 80, 15), (r, rows, now(m)))

    # ---- Discharge Depth: the maximum goes with it
    got = {}
    hint = {}
    for f in (15, 10, 5):
        m = _fc_start(image, put(ee, 0x3ED0, _fc_rec(f)), 45)
        seen = {}
        found = _fc_depth_menu(m, seen)
        got[f] = found, m.mem.read8(_sym(m, "g_batteryTypeSetting"))
        hint[f] = seen.get(5), seen.get(8)
        _key(m, "up", 3)                                          # the tens digit: up to the maximum
        got[f] += (_fc_num(m),)
        if f == 10:
            _key(m, "ok", 3)
            hint["85"] = _rows(m, lambda: _key(m, "ok")).get(3)
        if f == 5:
            h, b = _sym(m, "g_batteryTypeSetting"), _sym(m, "g_bms")
            pair = lambda a: (m.mem.read16(a + 0x14), m.mem.read16(a + 0x12))   # noqa: E731
            _key(m, "ok", 2)                                      # both digits of on-grid
            _key(m, "back")                                       # Back at the EPS number
            got["half"] = pair(h)
            _go_line(m, "Menu_BatDischargeDepth", 8)
            _key(m, "ok")
            _key(m, "up", 3)
            _key(m, "ok", 3)
            ask1 = _rows(m, lambda: _key(m, "ok"))                # the last digit of EPS: the question
            got["ask"] = [ask1.get(i) for i in range(9)], pair(h)
            _key(m, "back")
            got["cancel"] = pair(h), _ok_fn(m) == _sym(m, "Menu_BatDischargeDepth") & ~1
            nav0 = m.mem.read8(_sym(m, "g_navSel"))
            _key(m, "ok")
            _key(m, "up", 3)
            _key(m, "ok", 4)
            run(m, 1)
            rows = _rows(m, lambda: _key(m, "ok"))
            got["take"] = pair(h), rows.get(3) == "Success"
            _key(m, "ok")                                         # "Success"
            got["nav"] = m.mem.read8(_sym(m, "g_navSel")) - nav0
            _go_line(m, "Menu_BatDischargeDepth", 8)              # opened again before Save: 90, not the stored 80
            glass = _lcd_numbers(m)
            shown, step = {}, m.syms.addr("NumEdit_Step") & ~1
            m.cpu.hooks[step] = lambda c: (shown.__setitem__(c.r[1] & 0xFF, _fc_num(m)), False)[1]
            m.cpu.cache.pop(step, None)
            _key(m, "ok")
            del m.cpu.hooks[step]
            m.cpu.cache.pop(step, None)
            got["pending"] = shown.get(1), shown.get(3), pair(b)
            got["glass"] = glass()
            _key(m, "back")
            found = _go_line(m, "BatParam_Apply", 8)
            rows = _rows(m, lambda: _key(m, "ok"))
            run(m, 5)
            got["saved"] = found, "DOD" in str(rows), pair(b), m.dsp.model.depth_off
            sent = struct.unpack(">18H", m.dsp.params[0x3B][:36])
            got["block"] = sent[0], sent[9], sent[10], m.mem.read16(b + 0x24)
            kept = _ee_now(m), m.dsp.params[0x3B]
            m.mem.write16(b + 0x14, 80)                           # PYLON picked again on the way: the depths stay
            m.dsp.model.depth_off = None
            _key(m, "back", 3)
            found = _fc_depth_menu(m)
            _key(m, "down")                                       # on-grid 70; EPS keeps its 90, Down stops at 70, Up again
            _key(m, "ok", 2)
            got["eps"] = [_fc_num(m)]
            _key(m, "down", 5)
            got["eps"].append(_fc_num(m))
            _key(m, "up", 3)
            _key(m, "ok")
            rows = _rows(m, lambda: _key(m, "ok"))
            run(m, 1)
            _key(m, "ok")
            got["eps"] += [rows.get(1), pair(h)]
            _key(m, "ok")
            found = _go_line(m, "BatParam_Apply", 8) and found
            _key(m, "ok")
            run(m, 5)
            got["again"] = found, pair(b), m.dsp.model.depth_off
    check("Discharge Depth (PYLON): the menu goes to 80 with 15 %, 85 with 10 %, 90 with 5 %",
          all(got[f][0] and got[f][1] == 1 and got[f][2] == 95 - f for f in (15, 10, 5)), got)
    check("... Back at the EPS number: nothing taken", got["half"] == (80, 80), got["half"])
    check("... 90 %, OK on the last digit: the question; Back: nothing taken, the list again; OK: taken, the list again",
          got["ask"] == (["Check the battery's DOD", "Discharge Depth        90%", "Normal maximum is 80%.", "At 90% only 10% stays in",
                          "the battery. It wears", "faster and may switch off.", "Is it rated for 90%? See", "its data sheet.",
                          "OK: accept Back: cancel"], (80, 80))
          and got["cancel"] == ((80, 80), True) and got["take"] == ((90, 90), True) and got["nav"] == 0, got)
    check("... opened again before Save the screen shows 90 % for both, still 80 % stored", got["pending"] == (90, 90, (80, 80)), got["pending"])
    check("... and that is what is drawn: 90% at the right edge in rows 1 and 3", got["glass"] == {1: (23, "90%"), 3: (23, "90%")}, got["glass"])
    check("... Save does not ask: 90 / 90 % stored and sent to the DSPs", got["saved"] == (True, False, (90, 90), 90), got["saved"])
    check("... the block sent: type code 1, EPS and on-grid depth 90", got["block"] == (1, 90, 90, 1), got["block"])
    m = machine(image, kept[0])                                  # the inverter restarted, the DSPs' table as saved
    m.dsp.params[0x3B] = kept[1]
    run(m, 25)
    r = sv(m, "s_fcSoc"), m.mem.read16(_sym(m, "g_bms") + 0x14), m.mem.read16(_sym(m, "g_bms") + 0x12)
    check("... after a restart: 5 % and 90 / 90 % read back from the DSPs", r == (5, 90, 90), r)
    check("... PYLON picked again keeps 80 / EPS 90 %; on-grid 70: EPS starts at 90, not below 70; 70 / 90 taken and stored",
          got["eps"] == [90, 70, "EPS Discharge Depth    90%", (70, 90)] and got["again"] == (True, (70, 90), 90), (got["eps"], got["again"]))
    check("... the hint: 80 and 85 % with the way to more, none at 90 %; the question also at 85 %",
          hint == {15: ("Max 80%. To go deeper, use", "Pylontech Batteries"), 10: ("Max 85%. To go deeper, use", "Pylontech Batteries"),
                   5: (None, None), "85": "At 85% only 15% stays in"}, hint)
    m = _fc_start(image, ee, 45)                                 # 80 % and the default: as Sofar's
    seen = {}
    found = _fc_depth_menu(m, seen)
    check("80 %, setting 15 %: the Discharge Depth screen says where to get more", found and [seen.get(i) for i in (5, 6, 7, 8)]
          == ["Max 80%. To go deeper, use", "Low Battery Limits in", "Community Extras,", "Pylontech Batteries"], seen)
    rows = _rows(m, lambda: _key(m, "ok", 4))
    check("... 80 % accepted without a question", "DOD" not in str(rows) and rows.get(3) == "Success", rows)
    _key(m, "ok")
    found = _go_line(m, "BatParam_Apply", 8) and found
    rows = _rows(m, lambda: _key(m, "ok"))
    check("Save with 80 %: no warning", found and "battery's DOD" not in str(rows) and _ok_fn(m) == _sym(m, "Menu_BackToSettings") & ~1, rows)
    m = _fc_start(image, ee, 45, 90)                             # 90 % set by Sofar's remote access, the setting at 15 %
    m.mem.write16(m.syms.addr("g_bms") + 0x14, 85)
    seen = {}
    found = _fc_depth_menu(m, seen)
    check("a stored depth of 85 %, EPS 90 %, and 15 %: the Discharge Depth screen says \"Stored: 85%, EPS 90%\" "
          "and shows 80", found and seen.get(5) == "Stored: 85%, EPS 90%" and seen.get(6) == "Lower: OK, then Save" and seen.get(7) == "To keep it: Community" and seen.get(8) == "Extras, Low Battery Limits"
          and _fc_num(m) == 80, (seen, _fc_num(m)))
    _key(m, "ok", 5)                                             # the way back
    found = _go_line(m, "BatParam_Apply", 8)
    rows = _rows(m, lambda: _key(m, "ok"))
    run(m, 5)
    b = _sym(m, "g_bms")
    r = m.mem.read16(b + 0x14), m.mem.read16(b + 0x12), m.dsp.model.depth_off
    check("... OK, then Save: 80 / 80 % stored without a question", found and "battery's DOD" not in str(rows) and r == (80, 80, 80), (r, rows))
    got = {}
    for name, on, off, volt in (("70 / EPS 90", 70, 90, None), ("never read", 0, 0, 0)):
        m = _fc_start(image, ee, 45)
        m.mem.write16(b + 0x14, on)
        m.mem.write16(b + 0x12, off)
        if volt is not None:
            m.mem.write16(b + 0x24, volt)                    # the type code from the DSPs
        ok = _fc_depth_menu(m)
        got[name] = ok, m.mem.read16(_sym(m, "g_batteryTypeSetting") + 0x14), m.mem.read16(_sym(m, "g_batteryTypeSetting") + 0x12)
        _key(m, "back")
    check("PYLON picked again with 15 %: 70 / EPS 90 % stored gives 70 / 80; a battery block that was never read gives 80 / 80",
          got == {"70 / EPS 90": (True, 70, 80), "never read": (True, 80, 80)}, got)

    # another battery type
    m = _fc_start(image, five, 45)
    step = m.syms.addr("CE_PylMenu") & ~1
    m.mem.write16(m.syms.addr("g_bms"), 5)
    m.cpu.hooks[step] = lambda c: (m.mem.write16(m.syms.addr("g_bms"), 5), False)[1]
    m.cpu.cache.pop(step, None)
    rows = _rows(m, lambda: _extras(m, "CE_PylMenu_Open"))
    check("another battery type: the list says \"Battery type is not PYLON\"", rows.get(8) == "Battery type is not PYLON", rows)
    ok = _pyl_list(m)[5]
    door = m.syms.addr("CE_LowBat_AfterPassword") & ~1
    m.cpu.hooks[door] = m.cpu.hooks[step]
    m.cpu.cache.pop(door, None)
    _go_line(m, "CE_LowBat_Open", 6)
    _key(m, "ok")
    for k in PASSWORD:
        rows = _lb_rows(m, lambda: _key(m, k))
    r = rows.get(3), m.mem.read16(b + 0x14), sv(m, "s_fcSoc")
    run(m, 0.6)
    _key(m, "ok")
    check("... its line shows --, its screen says so too, and OK goes back to the list", ok == "Low Battery Limits    --"
          and r == ("Battery type is not PYLON", 80, 5) and _screen(m) == _sym(m, "CE_PylMenu") & ~1, (ok, r))
    m = _fc_start(image, five, 45)
    m.mem.write8(m.syms.addr("g_productSN"), ord("T"))
    _, rows = _fc_open(m)
    check("the Trina variant: \"Not used by this inverter\"", rows.get(3) == "Not used by this inverter", rows)


def _screen_text(m, fn):
    """the rows after fn, texts drawn one after the other in a row put together; "" = nothing in that row"""
    draw, clear, rows = m.syms.addr("LCD_DrawText") & ~1, m.syms.addr("LCD_Clear") & ~1, {}

    def hook(c):
        t = bytes(m.mem.read8(c.r[2] + i) for i in range(60)).split(b"\0")[0].decode("gb2312", "replace")
        col, row = c.r[0] & 0xFF, c.r[1] & 0xFF
        rows[row] = rows.get(row, "").ljust(col)[:col] + t
        return False
    m.cpu.hooks[draw], m.cpu.hooks[clear] = hook, lambda c: (rows.clear(), False)[1]
    for a in (draw, clear):
        m.cpu.cache.pop(a, None)
    fn()
    for a in (draw, clear):
        del m.cpu.hooks[a]
        m.cpu.cache.pop(a, None)
    return [rows.get(i, "") for i in range(9)]


def _type_list(m):
    """home -> Enter Setting -> Battery Parameter (password): the list of the battery types"""
    if not m.backlight:
        _key(m, "back")
    _key(m, "back")
    m.mem.write8(_sym(m, "g_menuSel"), 0)
    _key(m, "ok")
    found = _go_line(m, "Menu_Settings_OkBattery", 20)
    _key(m, "ok")
    for k in PASSWORD:
        _key(m, k)
    return found and _ok_fn(m) == _sym(m, "Menu_BatteryParam_Ok") & ~1


def _pick_text(name, depth=""):
    return [name + " selected", "", "Default values are loaded.", depth, "", "Nothing is saved until you", "choose Save in the list.", "",
            "OK: continue  Back: cancel"]


def batpick(image):
    """the message after a battery type was picked in Battery Parameter; its Back undoes the pick"""
    ee, _, _ = base_eeprom(image)
    KEPT, LOWER = "Discharge Depth is kept.", "Discharge Depth lowered."
    # every line of the three lists; PYLON is stored
    for variant, sn, trina, types in (("Sofar", None, 0, (0, 2, 1, 3, 4, 5, 6)), ("Azzurro", ord("Z"), 0, (0, 2, 1, 4, 5, 6)), ("Trina", ord("T"), 1, (0, 1, 4, 6))):
        m, lines, writes = _fc_start(image, ee, 45), len(types), []
        if sn:
            m.mem.write8(_sym(m, "g_productSN"), sn)
        m.mem.write8(_sym(m, "g_oemTrina"), trina)
        found = _type_list(m)
        last = m.mem.read8(_sym(m, "g_menuLast"))
        block, stored = m.dsp.params[0x3B], _ee_now(m)
        bad, names = [], []
        state = lambda: (m.mem.read_bytes(_sym(m, "g_batteryTypeSetting"), 0x44), m.mem.read8(_sym(m, "g_stateFlags") + 2) & 2,   # noqa: E731
                         m.mem.read8(_sym(m, "g_navSel")), m.mem.read8(_sym(m, "g_menuSel")), _ok_fn(m), _back_fn(m))
        hooks = {"BatSet_SendToDsp": lambda c: (writes.append("block"), False)[1],
                 "Eeprom_Write": lambda c: (c.r[1] & 0x3FFF in (0x31, 0x33, 0x49) and writes.append(hex(c.r[1])), False)[1]}   # type, wizard done, PYLON-AH
        for n, h in hooks.items():
            m.cpu.hooks[_sym(m, n) & ~1] = h
            m.cpu.cache.pop(_sym(m, n) & ~1, None)
        for i in range(last + 1):
            m.mem.write8(_sym(m, "g_menuSel"), i)
            name = m.mem.read32(_sym(m, "g_menu") + 20 * i + 16)
            name = bytes(m.mem.read8(name + k) for k in range(40)).split(b"\0")[0].decode("gb2312", "replace")
            names.append(name)
            before = state()
            _key(m, "ok")
            _key(m, "back")                                      # the same type list, line and values as before the pick
            if state() != before:
                bad.append((name, "Back did not undo it", before, state()))
            got = _screen_text(m, lambda: _key(m, "ok"))
            typ = m.mem.read16(_sym(m, "g_batteryTypeSetting"))
            want = _pick_text(name, KEPT if typ == 1 else "")
            h, d = _sym(m, "g_batteryTypeSetting"), _sym(m, "k_batTypes") + 0x24 * typ
            same = [m.mem.read16(h + 2 + 2 * k) == m.mem.read16(d + 2 * k) for k in range(18)]   # the defaults of the type, in the edit block
            if got != want or max(map(len, got)) > 26 or i >= lines or typ != types[i] or not all(same):
                bad.append((name, got))
            _key(m, "ok")                                        # the parameter list
            if not _go_line(m, "BatParam_Apply", 14):
                bad.append((name, "no parameter list"))
            if i == last:                                        # cancel: Back moves to Save, Back again leaves
                m.mem.write8(_sym(m, "g_menuSel"), 0)
                _key(m, "back")
                on_save = _ok_fn(m) == _sym(m, "BatParam_Apply") & ~1
                _key(m, "back")
                left = on_save and _go_line(m, "Menu_Settings_OkBattery", 20)
                break
            m.mem.write8(_sym(m, "g_menuSel"), 0)
            _key(m, "ok")                                        # its first line: the types again
            if _ok_fn(m) != _sym(m, "Menu_BatteryParam_Ok") & ~1:
                bad.append((name, "no type list"))
        check("%s list: each of %d types: its name, its type and its defaults, nothing saved; the depth is kept only for PYLON, "
              "which is stored; at most 26 columns" % (variant, lines), found and last + 1 == lines and not bad, (last + 1, bad))
        check("... names: " + ", ".join(names) + "; Back twice in the list leaves; no pick sent a battery block or stored a battery setting",
              left and not writes and len(set(names)) == lines and m.dsp.params[0x3B] == block and _ee_now(m)[0x3E00:0x3F00] == stored[0x3E00:0x3F00]
              and m.mem.read16(_sym(m, "g_bms")) == 1, (left, writes, names))

    # Back on the message: the first pick, then a second one with a change not saved yet
    m = _fc_start(image, ee, 45)
    found, h = _type_list(m), _sym(m, "g_batteryTypeSetting")
    m.mem.write8(_sym(m, "g_menuSel"), 4)
    _key(m, "ok")
    draw, marked = _sym(m, "Menu_DrawLine") & ~1, {}
    m.cpu.hooks[draw] = lambda c: (marked.__setitem__(c.r[1] & 0xFF, c.r[3] & 0xFF), False)[1]      # row, highlighted
    m.cpu.cache.pop(draw, None)
    shown = _screen_text(m, lambda: _key(m, "back"))
    del m.cpu.hooks[draw]
    m.cpu.cache.pop(draw, None)
    names = [bytes(m.mem.read8(m.mem.read32(_sym(m, "g_menu") + 20 * i + 16) + k) for k in range(40)).split(b"\0")[0].decode() for i in range(7)]
    check("Back on the message: all types on the screen again, the cursor on the one picked, only that line highlighted",
          found and m.mem.read8(_sym(m, "g_menuSel")) == 4 and marked == {i: int(i == 4) for i in range(7)}
          and all(n in r for n, r in zip(names, shown)), (names, shown, marked))
    _key(m, "back")
    check("... Back again: Enter Setting, on Battery Parameter", _ok_fn(m) == _sym(m, "Menu_Settings_OkBattery") & ~1, hex(_ok_fn(m)))
    found = _type_list(m)
    _key(m, "ok", 2)                                             # PYLON, continue
    m.mem.write16(h + 0x14, 55)                                  # on-grid depth changed, not saved
    m.mem.write8(_sym(m, "g_menuSel"), 0)
    _key(m, "ok")
    m.mem.write8(_sym(m, "g_menuSel"), 6)
    _key(m, "ok")
    other = m.mem.read16(h), m.mem.read16(h + 0x14)
    _key(m, "back")
    again = m.mem.read16(h), m.mem.read16(h + 0x14)
    _key(m, "back")
    in_list = _ok_fn(m) == _sym(m, "Menu_BatteryParam") & ~1
    check("a change not saved yet, another type, Back: the change is there again, Back leads to the parameter list",
          found and other == (6, 50) and again == (1, 55) and in_list, (other, again, in_list))
    found = _go_line(m, "BatParam_Apply", 14)
    _key(m, "ok")
    run(m, 3)
    check("... Save stores PYLON with that change", found and (m.mem.read16(_sym(m, "g_bms")), m.mem.read16(_sym(m, "g_bms") + 0x14)) == (1, 55),
          (m.mem.read16(_sym(m, "g_bms")), m.mem.read16(_sym(m, "g_bms") + 0x14)))

    # Chinese: the name from the list, the rest in English
    m = _fc_start(image, ee, 45)
    m.mem.write8(_sym(m, "g_language"), 0)
    found = _type_list(m)
    m.mem.write8(_sym(m, "g_menuSel"), 6)
    name = m.mem.read32(_sym(m, "g_menu") + 20 * 6 + 16)
    name = bytes(m.mem.read8(name + k) for k in range(40)).split(b"\0")[0]
    got = _screen_text(m, lambda: _key(m, "ok"))
    check("Chinese: the type's Chinese name, the rest in English, at most 26 columns", found and any(c > 0x7F for c in name)
          and got[0].split() == [name.decode("gb2312"), "selected"] and len(name) + 9 <= 26 and got[1:] == _pick_text("")[1:], got)

    # the depth line says what the edit block got
    b = "g_bms"
    for text, f, on, off, code, want, pair in (
            ("80 / 80", 15, 80, 80, 1, KEPT, (80, 80)), ("60 / EPS 70", 15, 60, 70, 1, KEPT, (60, 70)), ("90 / 90 with 5 %", 5, 90, 90, 1, KEPT, (90, 90)),
            ("90 / 90 with 15 %", 15, 90, 90, 1, LOWER, (80, 80)), ("70 / EPS 90 with 15 %", 15, 70, 90, 1, LOWER, (70, 80)),
            ("70 / EPS 60", 15, 70, 60, 1, LOWER, (60, 60)), ("block never read", 15, 0, 0, 0, "", (80, 80)), ("damaged, 300", 15, 300, 80, 1, "", (80, 80))):
        m = _fc_start(image, put(ee, 0x3ED0, _fc_rec(f)), 45)
        found = _type_list(m)
        for o, v in ((0x14, on), (0x12, off), (0x24, code)):
            m.mem.write16(_sym(m, b) + o, v)
        got = _screen_text(m, lambda: _key(m, "ok"))
        h = _sym(m, "g_batteryTypeSetting")
        r = m.mem.read16(h + 0x14), m.mem.read16(h + 0x12)
        check("PYLON again, stored %s: \"%s\"" % (text, want or "Default values are loaded."),
              found and got == _pick_text("PYLON", want) and r == pair, (got, r))


VOLT_SCREENS = "Menu_BatMaxChargeV", "Menu_BatOverVProt", "Menu_BatMinDischargeV"
AMP_SCREENS = "Menu_BatMaxChargeA", "Menu_BatMaxDischargeA"


def _volt_list(m, line):
    """the type list, the type in that line, the whole parameter list (installer)"""
    found = _type_list(m)
    m.mem.write8(_sym(m, "g_menuSel"), line)
    _key(m, "ok", 2)
    m.mem.write8(_sym(m, "g_accessLevel"), 3)
    _key(m, "back")                                              # drawn again, now the whole list
    return found and _go_line(m, "BatParam_Apply", 14)


def _volt_screen(m, fn):
    """rows 1..8 of a number screen of the parameter list, None = the list does not have it; back in the list"""
    m.mem.write8(_sym(m, "g_menuSel"), 0)
    if not _go_line(m, fn, 14):
        return None
    rows = _screen_text(m, lambda: _key(m, "ok"))
    _key(m, "back")
    return rows[1:] if max(map(len, rows)) <= 26 and rows[0].strip() else ("not opened or too long", rows)


WHY = ["Your value is used only", "until the battery reports."]
WHY_NOT = ["", "", "", "Your value is used only", "until the battery sends it"]      # nothing (fresh) from the battery
AMP_ONLY = ["", "", "", "The battery can lower it.", "", "", "", ""]


def _volts(v):
    return ["Battery sets this:" + ("%d.%dV" % divmod(v, 10)).rjust(8), "", "", *WHY]


def _hint(on):
    return ["", "Cell Volt Protection" + on.rjust(6), "See Community Extras"]


def _amps(*v):
    return [["Battery allows:" + ("%d.%dA" % divmod(a, 10)).rjust(11), "", "", "The lower value is used.", "", "", "", ""] for a in v]


def _volt_save(m, own):
    """these values into the edit block, Save, home"""
    for o, v in own.items():
        m.mem.write16(_sym(m, "g_batteryTypeSetting") + o, v)
    found = _go_line(m, "BatParam_Apply", 14)
    _key(m, "ok")
    return _ro_to_home(m) and found


def batvolt(image):
    """PYLON: battery voltages and currents: what the screens say, and that it is so"""
    ee, _, _ = base_eeprom(image)
    m = _fc_start(image, ee, 45)
    m.mem.write8(_sym(m, "s_protOn"), 1)
    m.battery.chg_voltage, m.battery.chg_limit_a, m.battery.dischg_limit_a = 54.7, 41.0, 42.5   # none is a default
    run(m, 5)
    b, own = _sym(m, "g_bms"), {0x06: 500, 0x08: 3000, 0x0A: 520, 0x0C: 480, 0x0E: 2500}
    now = lambda: {o: m.mem.read16(b + o) for o in own}   # noqa: E731
    found = _volt_list(m, 2)
    got = [_volt_screen(m, f) for f in VOLT_SCREENS]
    check("PYLON sends 54.7 V: Max Charge(V) says 54.7, Over(V)Protection 55.7 V, both when the setting counts; Min Discharge(V) says nothing",
          found and got == [_volts(547) + [""] * 3, _volts(557) + _hint("ON"), [""] * 8], got)
    got = [_volt_screen(m, f) for f in AMP_SCREENS]
    check("... Max Charge(A), Max Discharge(A): the battery's 41.0 and 42.5 A, the lower value is used", got == _amps(410, 425), got)
    check("... the settings are higher: the DSPs get the battery's 41.0 / 42.5 A and 54.7 V", lim(m) == (41.0, 42.5) and m.dsp.model.arm_max_v == 54.7,
          (lim(m), m.dsp.model.arm_max_v))
    m.battery.chg_limit_a, m.battery.dischg_limit_a = 0.0, 123.4
    m.mem.write8(_sym(m, "s_protOn"), 0)
    run(m, 12)                                                   # 10 A a frame
    got = [_volt_screen(m, f) for f in (*AMP_SCREENS, "Menu_BatOverVProt")]
    top = m.mem.read16(b + 0x0E) / 100
    check("... 0.0 and 123.4 A: shown so; the DSPs get 0 A and the setting, %.0f A; Cell Volt Protection off: OFF" % top,
          got == _amps(0, 1234) + [_volts(557) + _hint("OFF")] and lim(m) == (0.0, top), (got, lim(m)))

    # editing: only the number in row 3 is drawn again
    m.mem.write8(_sym(m, "g_menuSel"), 0)
    _go_line(m, "Menu_BatMaxChargeV", 14)
    _key(m, "ok")
    drawn, a, c0 = [], _sym(m, "LCD_DrawText") & ~1, _sym(m, "LCD_Clear") & ~1
    m.cpu.hooks[a] = lambda c: (drawn.append(c.r[1] & 0xFF), False)[1]
    m.cpu.hooks[c0] = lambda c: (drawn.append("clear"), False)[1]
    for x in (a, c0):
        m.cpu.cache.pop(x, None)
    end = _lcd_numbers(m)
    for k in ("down", "ok", "up"):
        _key(m, k)
    digits = end()
    for x in (a, c0):
        del m.cpu.hooks[x]
        m.cpu.cache.pop(x, None)
    check("... the digits edited: nothing cleared, no text drawn outside row 3", set(drawn) <= {3} and set(digits) == {3}, (drawn, digits))
    _key(m, "back")

    # saved while the battery sends: its voltages again, the lower currents stay
    m.battery.chg_limit_a, m.battery.dischg_limit_a = 41.0, 42.5
    vars_ = []
    f = _sym(m, "InternalLink_SendLocked") & ~1
    m.cpu.hooks[f] = lambda c: (vars_.append((c.r[0] & 0xFF, bytes(m.mem.read8(c.r[1] + i) for i in range(4)))) if c.r[2] & 0xFFFF == 4 else None, False)[1]
    m.cpu.cache.pop(f, None)
    found = _volt_save(m, own)
    block = struct.unpack(">18H", m.dsp.stored[0x3B][:36])
    del vars_[:]
    run(m, 12)
    r = now(), lim(m), m.dsp.model.arm_max_v, [struct.unpack(">H", d[2:])[0] for _, d in vars_][-1:]
    check("50.0 / 52.0 V, 30 / 25 A saved: sent to the DSPs, then the battery's 54.7 / 55.7 V again, also in the DSPs; 48.0 V, 30 and 25 A stay",
          found and (block[3], block[5]) == (500, 520) and r == ({**own, 0x06: 547, 0x0A: 557}, (30.0, 25.0), 54.7, [557]), (block, r))

    # saved while it is silent: the settings, until it sends
    m.battery.online = False
    run(m, 15)
    found = _volt_list(m, 2)
    found = _volt_save(m, own) and found
    run(m, 10)
    r = now()
    found = _volt_list(m, 2) and found
    got = [_volt_screen(m, f) for f in VOLT_SCREENS + AMP_SCREENS]
    check("saved while the battery is silent: 50.0 / 52.0 V stay in use; no number of the battery on any screen, \"until the battery sends it\"",
          found and r == own and got == [WHY_NOT + [""] * 3, WHY_NOT + _hint("OFF"), [""] * 8, AMP_ONLY, AMP_ONLY], (r, got))
    m.battery.online = True
    run(m, 15)
    got = _volt_screen(m, "Menu_BatMaxChargeV")
    check("... it sends again: 54.7 / 55.7 V in use and on the screen", now() == {**own, 0x06: 547, 0x0A: 557} and got == _volts(547) + [""] * 3, (now(), got))


def batsafe(image):
    """Low Battery Limits writes the DSPs' battery block back: as it was, but never the garbage of a PCC frame (its effect: from the listing)"""
    ee, _, _ = base_eeprom(image)
    w16 = lambda p, i: p[2 * i] << 8 | p[2 * i + 1]   # noqa: E731

    def save(volt=None, garbage=False, words=(), online=True, bms=None, refuse=False, rs485=False):
        """90 / 90 saved; words: of the DSPs' block before; bms: g_bms.overVProt before, with 148 Ah (not on RS485); refuse: the DSPs refuse the block. The machine, the block read last, the blocks written, the 0xB2 / 6 after"""
        m = _fc_start(image, ee, 45)
        m.battery.chg_voltage = volt or m.battery.chg_voltage
        run(m, 3)
        if not online:
            m.battery.online = False
            run(m, 3)
        if rs485:                                                # four modules, heard on RS485 only
            m.battery.modules = 4
            m.battery.can_enabled = False
            run(m, 90)
        p = bytearray(m.dsp.params[0x3B])
        for i, v in words:
            p[2 * i:2 * i + 2] = v.to_bytes(2, "big")
        m.dsp.params[0x3B] = bytes(p)
        if bms is not None:
            m.mem.write16(m.syms.addr("g_bms") + 0x0A, bms)
            if not rs485:
                m.mem.write16(m.syms.addr("g_bms") + 2, 148)     # not the default
        m.dsp.pcc_overrun, log, real = garbage, [], m.dsp.handle

        def handle(c, d, f):
            if c == 0x60 and d[0] == 0x3B:
                if garbage:
                    m.dsp.on_b2(4, bytes((0, 0x81, 0, 0, 0, 10, 0, 0, 0, 0, 0, 0)))
                log.append(("read", m.dsp.params[0x3B]))
            elif c == 6 and d[0] == 0x3B or c == 0xB2 and d[0] == 6:
                log.append((c, bytes(d[1:])))
                if refuse and c == 6:
                    return m.dsp.reply(bytes((1, 3, 6, d[0], 0x66)))
            return real(c, d, f)
        _fc_open(m)
        _lb_set(m, 0, 90)
        m.dsp.handle = handle
        _key(m, "ok")
        run(m, 1)
        _key(m, "ok")
        run(m, 4)
        at = [i for i, x in enumerate(log) if x[0] == 6]
        was = [x[1] for x in log[:at[0]] if x[0] == "read"][-1] if at else b""
        return m, was, [log[i][1] for i in at], [x[1] for x in log[at[0]:] if x[0] == 0xB2] if at else []
    same = lambda a, b: a[:18] == b[:18] and a[22:36] == b[22:36] and b[18:22] == bytes((0, 90, 0, 90))   # noqa: E731

    m, was, wrote, _ = save(54.7)
    check("PYLON sends 54.7 V: the block goes back once, as read (word 5: 55.7 V), only the depths are changed",
          len(wrote) == 1 and w16(was, 5) == 557 and same(was, wrote[0]), (was.hex(), [x.hex() for x in wrote]))
    m, was, wrote, _ = save(54.7, True)
    cap = m.mem.read16(m.syms.addr("g_bms") + 2)
    check("... the PCC frame came just before (81 / 0 in words 1 and 5): the values in use, 55.7 V, are stored, the rest as read",
          len(wrote) == 1 and (w16(was, 1), w16(was, 5)) == (0x81, 0) and (w16(wrote[0], 1), w16(wrote[0], 5)) == (cap, 557) and cap > 0
          and same(was[:2] + wrote[0][2:4] + was[4:10] + wrote[0][10:12] + was[12:], wrote[0]), (cap, was.hex(), [x.hex() for x in wrote]))
    m, was, wrote, _ = save(None, False, ((3, 560),))
    check("Max Charge(V) 56.0 stored, the battery sends 53.2 V: its 54.2 V is no garbage, the block goes back as read",
          len(wrote) == 1 and (w16(was, 3), w16(was, 5)) == (560, 542) and same(was, wrote[0]), (was.hex(), [x.hex() for x in wrote]))
    m, was, wrote, b2 = save(None, True, ((3, 550),), False, 555)
    check("a silent battery, garbage: the values in use, 148 Ah and 55.5 V, are stored and are in the DSPs", len(wrote) == 1 and w16(wrote[0], 1) == 148 and w16(wrote[0], 5) == 555 == w16(m.dsp.params[0x3B], 5)
          and b2 == [], ([x.hex() for x in wrote], [x.hex() for x in b2]))
    got = [[w16(x, i) for x in save(None, True, ((3, v),), False, 0)[2] for i in (1, 5)] for v in (532, 550, 590)]
    check("... none in use (never read): 100 Ah and 54.0 V; with 55.0 / 59.0 V as Max Charge(V) 56.0 / 59.3 V", got == [[100, 540], [100, 560], [100, 593]], got)
    m, was, wrote, b2 = save(None, True, (), True, 0, False, True)
    run(m, 20)
    p, g = m.dsp.params[0x3B], m.syms.addr("g_bms")
    ah = m.mem.read16(g + 2), w16(p, 1)
    check("... on RS485, four modules: the defaults stored are in use too (54.0 V), and the DSPs get the battery's capacity with it, never a 0",
          len(wrote) == 1 and w16(wrote[0], 5) == 540 == m.mem.read16(g + 0x0A) == w16(p, 5) and ah[0] == ah[1] == 4 * m.battery.module_ah != 100
          and b2 and all(w16(x, 1) == 540 for x in b2), ([x.hex() for x in wrote], [x.hex() for x in b2], ah, m.battery.module_ah))
    m, was, wrote, b2 = save(None, True, (), False, 555, True)
    bad = sv(m, "s_lowBatRetry"), m.mem.read16(m.syms.addr("g_bms") + 0x12), m.dsp.stored[0x3B][19], len(wrote), len(set(wrote))
    del m.dsp.handle
    m.dsp.pcc_overrun = False
    for _ in range(3):
        _key(m, "ok")
        run(m, 1)
    run(m, 3)
    p = m.dsp.stored[0x3B]
    check("... the DSPs refuse it: 3 tries of 3 frames, all the same, the depth in use stays 80; again: 90 and 55.5 V", bad == (1, 80, 80, 9, 1) and p[18:22] == bytes((0, 90, 0, 90))
          and w16(p, 5) == 555 and m.mem.read16(m.syms.addr("g_bms") + 0x12) == 90, (bad, p.hex()))
    m, was, wrote, b2 = save(None, False, ((3, 500), (5, 520), (1, 230)), False)
    check("... the owner's own 50.0 / 52.0 V and 230 Ah stay", len(wrote) == 1 and (w16(wrote[0], 1), w16(wrote[0], 3), w16(wrote[0], 5)) == (230, 500, 520)
          and same(was, wrote[0]) and b2 == [], ([x.hex() for x in wrote], [x.hex() for x in b2]))
    got = {}
    for v3, v5, want in ((470, 470, 470), (589, 593, 593), (460, 469, 540), (532, 531, 540), (532, 594, 540)):   # the menu allows 47.0 .. 59.3, not below Max Charge(V)
        m, was, wrote, b2 = save(None, False, ((3, v3), (5, v5)), False, 0)
        got[v3, v5] = [w16(x, 5) for x in wrote] == [want] or [x.hex() for x in wrote]
    check("... 47.0 / 47.0 and 58.9 / 59.3 V stay; 46.9 V, 0.1 V below Max Charge(V) and 59.4 V, which the menu does not allow, do not",
          all(x is True for x in got.values()), got)


def batvoltx(image):
    """the same screens: other battery types, picked or stored, the Trina list, Chinese"""
    ee, _, _ = base_eeprom(image)
    m = _fc_start(image, ee, 45)
    b, h = _sym(m, "g_bms"), _sym(m, "g_batteryTypeSetting")
    found = _volt_list(m, 5)
    got = [_volt_screen(m, f) for f in VOLT_SCREENS]
    line = ["The battery sets this.", "", "", *WHY, "", "", ""]
    check("Dowell picked, PYLON still stored: the line without a number on all three, no hint about Pylontech's cells",
          found and m.mem.read16(h) == 5 and got == [line] * 3, got)
    m = _fc_start(image, ee, 45)
    found = _volt_list(m, 6)
    got = [_volt_screen(m, f) for f in VOLT_SCREENS + AMP_SCREENS]
    check("DEFAULT (lead acid) picked: no such line on any of the five, the settings count", found and m.mem.read16(h) == 6 and got == [[""] * 8] * 5, got)
    got = {}
    for i, typ, name in ((0, 0, "AMASS"), (1, 2, "LG"), (3, 3, "Alpha"), (4, 4, "General")):
        m = _fc_start(image, ee, 45)
        got[name] = _volt_list(m, i), m.mem.read16(h) == typ, [_volt_screen(m, f) for f in VOLT_SCREENS + AMP_SCREENS]
    check("the other types with a BMS have none of the three voltages; the currents: \"The battery can lower it.\"",
          all(v == (True, True, [None] * 3 + [AMP_ONLY] * 2) for v in got.values()), got)

    m = _fc_start(image, ee, 45)                                 # Trina's list and Chinese
    m.mem.write8(_sym(m, "g_productSN"), ord("T"))
    m.mem.write8(_sym(m, "g_oemTrina"), 1)
    m.mem.write8(_sym(m, "g_language"), 0)
    m.mem.write8(_sym(m, "s_protOn"), 1)
    found = _volt_list(m, 1)
    got = [_volt_screen(m, f) for f in VOLT_SCREENS + AMP_SCREENS]
    check("Trina, Chinese: the same lines, in English", found and m.mem.read16(h) == 1
          and got == [_volts(532) + [""] * 3, _volts(542) + _hint("ON"), [""] * 8, *_amps(500, 500)], got)

    # Dowell stored
    m = _fc_start(image, ee, 45)
    m.battery.online = False                                     # a Pylontech that is heard sets the type back to PYLON
    run(m, 15)
    for o, v in ((0, 5), (0x24, m.mem.read16(_sym(m, "k_batTypes") + 0x24 * 5 + 0x22)), (0x06, 551), (0x0A, 561), (0x0C, 478)):
        m.mem.write16(b + o, v)
    found = _volt_list(m, 5)
    got = [_volt_screen(m, f) for f in VOLT_SCREENS]
    check("Dowell stored, silent: no number", found and got == [WHY_NOT + [""] * 3] * 3, got)
    _ro_to_home(m)
    m.mem.write8(_sym(m, "s_protOn"), 1)
    found = _volt_list(m, 2)
    got = [_volt_screen(m, f) for f in VOLT_SCREENS + AMP_SCREENS]
    check("PYLON picked, Dowell stored: no number, the hint about the cells", found and m.mem.read16(h) == 1 and m.mem.read16(b) == 5
          and got == [line[:5] + [""] * 3, line[:5] + _hint("ON"), [""] * 8, AMP_ONLY, AMP_ONLY], got)
    _ro_to_home(m)
    found = _volt_list(m, 5)
    r = []
    for f in VOLT_SCREENS:                                       # a 0x351 of a Dowell: 55.3 V, 20 A, 20 A, 47.6 V
        m.can2.send_frame(0x351, struct.pack("<HhhH", 553, 200, 200, 476))
        run(m, 1)
        r.append(_volt_screen(m, f))
    check("... it sends 55.3 V and 47.6 V: these and 56.3 V on the three screens", r == [_volts(v) + [""] * 3 for v in (553, 563, 476)], (r, m.mem.read16(b)))


def _lcd_numbers(m):
    """from now on the texts drawn with LCD_DrawTextMask (Sofar's number editor); call the result: {row: (column, text)}"""
    a, seen = m.syms.addr("LCD_DrawTextMask") & ~1, {}

    def hook(c):
        s = bytes(m.mem.read8(c.r[3] + i) for i in range(12)).split(b"\0")[0].decode("ascii", "replace")
        seen[c.r[1] & 0xFF] = c.r[0] & 0xFF, s
        return False
    m.cpu.hooks[a] = hook
    m.cpu.cache.pop(a, None)

    def end():
        del m.cpu.hooks[a]
        m.cpu.cache.pop(a, None)
        return seen
    return end


def forcesocsafe(image):
    """depth and setting that do not fit, a battery in use, the battery's own request, other battery types, held keys, Modbus 0x13"""
    ee, _, _ = base_eeprom(image)
    five = put(ee, 0x3ED0, _fc_rec(5))
    b = machine(image, ee).syms.addr("g_bms")
    pair = lambda m, a: (m.mem.read16(a + 0x14), m.mem.read16(a + 0x12))   # noqa: E731

    # ---- 90 % stored with 15 % set (remote access, a lost record): the controller stops at 80 %
    m = _fc_start(image, ee, 30, 90)
    r = [_fc(m, s) for s in (20, 19)]
    r += [_fc(m, s) for s in (15, 19, 20, 22)]
    check("90 % stored with 15 %: discharging blocked below 20, charge 15..19, still blocked at 19: no cycle, as with 80 % stored",
          r == [0, 2, 3, 2, 0, 0], r)
    m.dsp.model.pv_override = 0
    m.battery.soc = 19
    _fc(m, 19)
    m.mem.write16(m.syms.addr("g_dspDischargePowerW"), 0)
    m.dsp.model.dis_refused = True
    run(m, 8)
    said = _fc_line(m)
    check("... home screen: \"DOD limit: SOC 19% < 20%\"", said == "DOD limit: SOC 19% < 20%", (said, sv(m, "g_invStatus")))
    m.mem.write8(m.syms.addr("g_productSN"), ord("T"))
    m.mem.write16(b + 0x14, 90)
    r = [_fc(m, 19, 49.7), _fc(m, 11), _fc(m, 9)]
    check("... the Trina variant: the stored depth counts", r == [0, 0, 2], r)

    # ---- a battery in use: one point up or down with every pass
    def use(e, depth, soc, n):
        m, socs, chg = _fc_start(image, e, soc, depth), [], 0
        for _ in range(n):
            f = _fc(m, soc)
            if f < 0:
                return m, [f], 0
            chg += f & 1
            soc += 1 if f & 1 else -1 if not f & 2 and soc > 100 - depth else 0        # the DSPs stop at 100 - depth
            socs.append(soc)
        return m, socs, chg
    m, socs, chg = use(five, 90, 13, 8)
    check("5 %, 90 %, house load: down to 10 and it stays there without a charge", socs == [12, 11, 10, 10, 10, 10, 10, 10] and chg == 0, (socs, chg))
    r = [_fc(m, 5), _fc(m, 6), _fc(m, 7), _fc(m, 8), _fc(m, 9), _fc(m, 9)]
    check("... idle drain down to 5: charged to 9, then no more", r == [3, 3, 3, 3, 2, 2], r)

    # ---- the battery asks for a charge itself (0x35C)
    m = _fc_start(image, five, 30, 90)
    m.asks = True
    r = [_fc(m, 5), _fc(m, 9), _fc(m, 12)]
    line = _fc_line(m)
    r += [_fc(m, 18), _fc(m, 19), _fc(m, 5), _fc(m, 13)]
    m.asks = False
    r += [_fc(m, 13)]
    check("5 %, the battery asks for a charge: on past 9 (\"until SOC 19%\"), at the latest to 19, or until it no longer asks",
          r == [3, 3, 3, 3, 0, 3, 3, 0] and line == "Force chrg until SOC 19%", (r, line))

    # ---- other work modes: Timing and Peak Shaving
    m = _fc_start(image, five, 30, 90)
    m.mem.write8(m.syms.addr("g_storageMode"), 2)
    r = [_fc(m, 5), _fc(m, 9), _fc(m, 11)]
    check("5 %, 90 %, Timing: charge at 5, ended at 9 and blocked, free at 11", r == [3, 2, 0], r)
    m.mem.write8(m.syms.addr("g_storageMode"), 4)
    r = [_fc(m, 5), _fc(m, 8), _fc(m, 9)]
    check("... Peak Shaving: charge at 5, ended at 9 (its on-grid depth never blocks: the DSPs' EPS depth does)", r == [3, 3, 0], (r, sv(m, "g_storageMode")))

    # ---- other battery types keep their depths too
    got = {}
    for name, typ, code_down, on, off, want in (("lead acid", 6, 6, 20, 30, (20, 30)), ("General", 4, 4, 60, 70, (60, 70)),
                                                ("Alpha, 95 stored", 3, 3, 95, 95, (90, 90)), ("lead acid, on-grid above EPS", 6, 6, 60, 40, (40, 40)),
                                                ("lead acid, damaged", 6, 6, 300, 40, (50, 50))):
        m = _fc_start(image, ee, 45)
        m.battery.online = False                                 # a Pylontech that is heard sets the type back to PYLON
        run(m, 1)
        tab = _sym(m, "k_batTypes")
        code = m.mem.read16(tab + 0x24 * typ + 0x22)
        for o, v in ((0, typ), (0x24, code), (0x14, on), (0x12, off)):
            m.mem.write16(b + o, v)
        m.mem.write16(_sym(m, "g_batteryTypeSetting"), typ)
        keep, pick = _sym(m, "CE_Force_KeepDepth") & ~1, _sym(m, "BatType_CopyName") & ~1

        def force_type(c, m=m, typ=typ, code=code, on=on, off=off):
            m.mem.write16(b, typ)                                # the CAN receiver may have set PYLON again
            m.mem.write16(b + 0x24, code)
            m.mem.write16(b + 0x14, on)
            m.mem.write16(b + 0x12, off)
            m.mem.write16(_sym(m, "g_batteryTypeSetting"), typ)
            return False
        m.cpu.hooks[pick] = force_type
        m.cpu.cache.pop(pick, None)
        seen = {}
        ok = _fc_depth_menu(m, seen)
        got[name] = ok, pair(m, _sym(m, "g_batteryTypeSetting")), any("Low Battery" in str(v) or "To go deeper" in str(v) or "Stored:" in str(v) for v in seen.values())
        got[name] = got[name] == (True, want, False) or got[name]
    check("another battery type picked again keeps its stored depths (at most 90, on-grid at most EPS; damaged: the defaults), no hint",
          all(v is True for v in got.values()), got)

    # ---- EPS follows a lowered on-grid number when the two were equal
    m = _fc_start(image, five, 45, 90)
    _fc_depth_menu(m)
    _key(m, "down")
    _key(m, "ok", 2)
    r = _fc_num(m)
    _key(m, "ok", 2)
    h = _sym(m, "g_batteryTypeSetting")
    check("90 / 90 stored, on-grid lowered to 80: EPS starts at 80, OK takes 80 / 80", r == 80 and pair(m, h) == (80, 80), (r, pair(m, h)))

    # ---- the type or the setting changes under the open editor: the limit counts again when the numbers are taken
    _key(m, "ok")
    _go_line(m, "Menu_BatDischargeDepth", 8)
    _key(m, "ok")
    _key(m, "up", 3)
    _key(m, "ok", 4)                                             # the question for 90 / 90
    m.mem.write8(m.syms.addr("s_fcSoc"), 15)
    run(m, 1)
    _key(m, "ok")
    run(m, 0.5)
    check("the limit is 80 by the time the question is accepted: 80 / 80 taken", pair(m, h) == (80, 80), pair(m, h))

    # ---- OK held down
    deep = lambda e, on=80: (lambda m: (_fc_open(m), _lb_set(m, 0, 90), m)[2])(_fc_start(image, e, 45, on))   # noqa: E731
    saved = lambda m: (sv(m, "s_fcSoc"), _ee_now(m)[0x3ED2] if _ee_now(m)[0x3ED0:0x3ED2] == b"CE" else 15,   # noqa: E731
                       *pair(m, b), m.dsp.params[0x3B][21], m.dsp.params[0x3B][19])
    m = _fc_start(image, ee, 45)
    _fc_open(m)
    run(m, 0.6)
    m.click("ok", 3000)
    run(m, 4)
    r = [_lb(m)]
    _key(m, "up", 10)
    m.click("ok", 2500)                                          # the question
    run(m, 3)
    r += [_ok_fn(m) == _sym(m, "CE_LowBat_AskOk") & ~1, saved(m)]
    _key(m, "ok")
    run(m, 3)
    check("OK held: the change begins and is not saved; held again: the question, not answered; the next OK saves",
          r == [(0, 1, 80, 80, 15), True, (15, 15, 80, 80, 80, 80)] and saved(m) == (5, 5, 90, 90, 90, 90), (r, saved(m)))
    _lb_set(m, 0, 80)
    m.click("ok", 2500)
    run(m, 4)
    check("OK held to save 80: saved, and no new change begun", _lb(m) == (0, 0, 80, 80, 15) and saved(m) == (15, 15, 80, 80, 80, 80), (_lb(m), saved(m)))
    m = _fc_start(image, five, 45)
    _fc_depth_menu(m)
    _key(m, "up", 3)
    _key(m, "ok", 3)
    m.click("ok", 2500)
    run(m, 3)
    held = pair(m, h)
    _key(m, "ok")
    check("... the same for the question of Discharge Depth", held == (80, 80) and pair(m, h) == (90, 90), (held, pair(m, h)))

    m = deep(ee)                                                 # the light goes off with the question on the screen
    _key(m, "ok")
    run(m, 62)
    dark = not m.backlight
    m.click("ok", 1500)
    run(m, 2)
    check("the light off, OK held for 1.5 s: only the light", dark and m.backlight and _ok_fn(m) == _sym(m, "CE_LowBat_AskOk") & ~1
          and sv(m, "s_fcSoc") == 15, (dark, m.backlight, sv(m, "s_fcSoc")))
    m = _fc_start(image, ee, 45)                                 # the question of the cell voltage limits
    _extras(m, "CE_PylMenu_Open")
    _go_line(m, "CE_ProtMenu_Open", 6)
    _key(m, "ok")
    for k in PASSWORD:
        _key(m, k)
    found = _go_line(m, "CE_ProtEdit_Max", 6)
    _key(m, "ok")
    _key(m, "up", 12)
    old = sv(m, "s_protMax", 2)
    m.click("ok", 2500)
    run(m, 3)
    held = _ok_fn(m) == _sym(m, "CE_ProtEdit_AskOk") & ~1, sv(m, "s_protMax", 2)
    _key(m, "ok")
    check("... the same for the question of the cell voltage limits", found and held == (True, old) and sv(m, "s_protMax", 2) > old,
          (found, held, old, sv(m, "s_protMax", 2)))

    # ---- Run Once: its lowest stop SOC goes by the depth in use
    m = _fc_start(image, ee, 45, 90)
    _ro_open(m)
    _ro_line(m, 0)
    _key(m, "ok")                                                # Discharge
    m.mem.write8(_sym(m, "s_roEdSoc"), 12)
    _ro_line(m, 5)
    _key(m, "ok")
    p = m.mem.read32(_sym(m, "s_roMsg"))
    said = bytes(m.mem.read8(p + i) for i in range(30)).split(b"\0")[0].decode("ascii", "replace") if p else ""
    check("Run Once with 90 % stored and 15 %: stop at 12 % refused, \"Discharge Depth: min 20%\"", said == "Discharge Depth: min 20%", said)

    # ---- Modbus 0x13, the battery block
    m = _fc_start(image, ee, 45)
    a = m.mem.read8(m.syms.addr("g_modbusAddr"))
    was = bytearray(m.dsp.params[0x3B][:38])
    ram = lambda: bytes(m.mem.read8(b + i) for i in range(38))   # noqa: E731
    before = ram()[:2] + ram()[18:22]
    ask = lambda blk, n=19: raw(m, struct.pack(">BBHH", a, 0x13, 0x10B0, n) + bytes(blk[:2 * n]))   # noqa: E731
    bad = {}
    for what, off, val, n in (("EPS 255", 18, 255, 19), ("on-grid 101", 20, 101, 19), ("on-grid 256", 20, 256, 19), ("type 0x77", 0, 0x77, 19),
                              ("17 words", 20, 70, 17)):
        blk = bytearray(was)
        blk[off:off + 2] = struct.pack(">H", val)
        r = ask(blk, n)
        if r or m.dsp.params[0x3B][:36] != was[:36] or ram()[:2] + ram()[18:22] != before:
            bad[what] = r.hex()
    check("0x13 to 0x10B0: a depth above 100 %, an unknown type code or less than 18 words is refused, nothing changed", not bad, bad)
    blk = bytearray(was)
    blk[18:22] = bytes([0, 75, 0, 70])
    handle = m.dsp.handle
    m.dsp.handle = lambda c, d, f: None if c == 6 else handle(c, d, f)
    m.modbus_tx.clear()
    r = ask(blk)
    run(m, 5)
    r = bytes(m.modbus_tx) or r
    m.dsp.handle = handle
    held = ram()[:2] + ram()[18:22] == before
    r2 = ask(blk, 18)
    run(m, 2)
    check("... the DSPs do not take it: no reply, g_bms unchanged; they do (18 words): EPS 75, on-grid 70", not r and held and r2[1:2] == b"\x13"
          and pair(m, b) == (70, 75) and m.dsp.params[0x3B][18:22] == bytes([0, 75, 0, 70]), (r.hex(), held, r2.hex(), pair(m, b)))
    alive(m, "Force charge at SOC, safety")


def lowbat(image):
    """the screen Low Battery Limits when a write fails, half way too, or the DSPs' battery block is not as expected"""
    ee, _, _ = base_eeprom(image)
    five, ten = put(ee, 0x3ED0, _fc_rec(5)), put(ee, 0x3ED0, _fc_rec(10))
    b = machine(image, ee).syms.addr("g_bms")
    pair = lambda m, a: (m.mem.read16(a + 0x14), m.mem.read16(a + 0x12))   # noqa: E731
    deep = lambda e, on=80: (lambda m: (_fc_open(m), _lb_set(m, 0, 90), m)[2])(_fc_start(image, e, 45, on))   # noqa: E731
    saved = lambda m: (sv(m, "s_fcSoc"), _ee_now(m)[0x3ED2] if _ee_now(m)[0x3ED0:0x3ED2] == b"CE" else 15,   # noqa: E731
                       *pair(m, b), m.dsp.params[0x3B][21], m.dsp.params[0x3B][19])
    # ---- the DSPs do not take the depths: nothing that does not fit is ever stored
    def dsp(m, how, ram=False):
        """from now on: refuse = 0x66 (ram: the block stays in the DSPS' RAM), lost = taken, no reply, silent = none at all"""
        real = m.dsp.__class__.handle.__get__(m.dsp)

        def handle(c, d, f):
            if how == "silent" and c in (6, 0x60):
                return None
            if c != 6 or how == "well":
                return real(c, d, f)
            if ram or how == "lost":
                m.dsp.params[0x3B] = bytes(d[1:])
            if how == "lost":
                m.dsp.stored[0x3B] = bytes(d[1:])
            return m.dsp.reply(bytes((1, 3, 6, d[0], 0x66))) if how == "refuse" else None
        m.dsp.handle = handle

    got = {}
    for how, ram in (("refuse", False), ("refuse", True), ("lost", False), ("silent", False)):
        m = deep(ee)                                             # deeper: the setting first
        _key(m, "ok")
        run(m, 1)
        dsp(m, how, ram)
        rows = _lb_rows(m, lambda: (_key(m, "ok"), run(m, 9)))
        r = sv(m, "s_fcSoc"), pair(m, b), [rows.get(i) for i in (2, 3, 4, 5)]
        dsp(m, "well")
        run(m, 1)
        _key(m, "ok")                                            # the change again
        back = _lb(m)
        run(m, 1)
        _key(m, "ok")
        run(m, 1)
        _key(m, "ok")
        run(m, 3)
        got[how, ram] = r == (5, (80, 80), ["Force charge saved: 5%", "Depth NOT saved: the power", "boards did not confirm.", "Please try again."]) \
            and back == (0, 1, 90, 90, 5) and saved(m) == (5, 5, 90, 90, 90, 90) or (r, back, saved(m))
    check("deeper, the depths refused / kept in RAM / no reply / silent: 5 % saved, the depths not, and it says so; then again: all",
          all(v is True for v in got.values()), got)
    got = {}
    for how, ram in (("refuse", False), ("refuse", True), ("lost", False), ("silent", False)):
        m = _fc_start(image, five, 45, 90)                       # back to the default: the depths first
        _fc_open(m)
        _lb_set(m, 0, 80)
        run(m, 1)
        dsp(m, how, ram)
        rows = _lb_rows(m, lambda: (_key(m, "ok"), run(m, 9)))
        r = [sv(m, "s_fcSoc"), pair(m, b), [rows.get(i, "") for i in (2, 3, 4, 5)]]
        _key(m, "ok")
        run(m, 1)
        _key(m, "ok")                                            # once more: still not
        run(m, 9)
        r.append(sv(m, "s_fcSoc"))
        wrote = []
        dsp(m, "well")
        well = m.dsp.handle
        m.dsp.handle = lambda c, d, f: (wrote.append(1) if c == 6 else None, well(c, d, f))[1]
        run(m, 1)
        _key(m, "ok")
        run(m, 1)
        _key(m, "ok")
        run(m, 3)
        got[how, ram] = r[0] == r[3] == 5 and r[2] == ["", "Not saved: the power", "boards did not confirm.", "Please try again."] \
            and len(wrote) == 1 and saved(m) == (15, 15, 80, 80, 80, 80) or (r, len(wrote), saved(m))
    check("back to 80 and 15, the same four: 15 % is not saved before the DSPs confirmed 80, even if their block reads 80",
          all(v is True for v in got.values()), got)

    # ---- the EEPROM does not take the setting
    def ee_dead(m, fn, only=0):
        """the EEPROM takes nothing while fn runs; only: not the record at that address"""
        wr = m.syms.addr("Eeprom_Write") & ~1
        m.cpu.hooks[wr] = lambda c: only in (0, c.r[1]) and (c.r.__setitem__(0, 1), c.r.__setitem__(15, c.r[14] & ~1), True)[2]
        m.cpu.cache.pop(wr, None)
        rows = _lb_rows(m, fn)
        del m.cpu.hooks[wr]
        m.cpu.cache.pop(wr, None)
        run(m, 0.6)                                              # OK counts half a second after the message appeared
        return [rows.get(i, "") for i in (2, 3, 4, 5)]
    m = deep(ee)
    _key(m, "ok")
    run(m, 1)
    r = ee_dead(m, lambda: _key(m, "ok")), saved(m)
    for _ in range(3):
        _key(m, "ok")
        run(m, 1)
    check("deeper, the EEPROM write fails: \"Not saved\", the depths stay 80; tried again: 5, 90 / 90", r == (["", "Not saved: the memory",
          "did not take the value.", "Please try again."], (15, 15, 80, 80, 80, 80)) and saved(m) == (5, 5, 90, 90, 90, 90), (r, saved(m)))
    m = _fc_start(image, five, 45, 90)
    _fc_open(m)
    _lb_set(m, 0, 80)
    run(m, 1)
    r = ee_dead(m, lambda: _key(m, "ok")), saved(m)
    for _ in range(2):
        _key(m, "ok")
        run(m, 1)
    check("back, the EEPROM write fails: the depths are 80, the setting still 5, and it says so; tried again: 15", r == (["Discharge Depth saved.",
          "Force charge NOT saved:", "memory did not take it.", "Please try again."], (5, 5, 80, 80, 80, 80))
          and saved(m) == (15, 15, 80, 80, 80, 80), (r, saved(m)))

    # ---- the DSPs' block: not there, another type's, an unknown type code, not what g_bms has
    m = _fc_start(image, five, 45)
    dsp(m, "silent")
    _, rows = _fc_open(m)
    run(m, 9)
    _key(m, "ok")
    check("the DSPs are silent when the screen opens: nothing to edit, OK goes back to the list", _screen(m) == _sym(m, "CE_PylMenu") & ~1
          and sv(m, "s_fcSoc") == 5, rows)
    m = _fc_start(image, five, 45)
    m.dsp.params[0x3B] = bytes([0, 3]) + m.dsp.params[0x3B][2:]
    _, rows = _fc_open(m)
    check("another battery type's block at the DSPs: \"The power boards do not answer.\"", rows.get(2) == "The power boards do not", rows)
    m = _fc_start(image, ten, 45, 85)
    m.mem.write16(b + 0x24, 0x77)
    _fc_block(m)                                                 # an unknown type code, taken for PYLON
    m.mem.write16(b + 0x24, 1)
    _fc_open(m)
    r = _lb(m)[2:]
    _lb_set(m, 0, 84)
    _key(m, "ok")
    run(m, 2)
    check("an unknown type code in the block does not matter", r == (85, 85, 10) and saved(m) == (11, 11, 84, 84, 84, 84), (r, saved(m)))
    m = _fc_start(image, five, 45, 80)
    _fc_block(m, 70, 90)                                         # an acknowledgement was lost
    _fc_open(m)
    check("the DSPs have 70 / EPS 90, g_bms still 80: the screen shows theirs", _lb(m)[2:] == (70, 90, 5), _lb(m))
    m = _fc_start(image, five, 45, 80)
    _fc_block(m, 90, 70)
    _fc_open(m)
    r = _lb(m)[2:]
    m = _fc_start(image, five, 45, 80)
    _fc_block(m, 300, 400)
    _, rows = _fc_open(m)
    check("on-grid 90 above EPS 70: 70 / 70, where the DSPs stop; damaged depths: 90, \"save to lower\"", r == (70, 70, 5)
          and _lb(m)[2:] == (90, 90, 5) and rows.get(7) == "Stored 100%: save to lower", (r, _lb(m), rows))

    # ---- Back after a save that failed half way: what is stored now
    m = deep(ee)
    _key(m, "ok")
    run(m, 1)
    dsp(m, "refuse")
    _key(m, "ok")
    run(m, 5)
    _key(m, "ok")
    _key(m, "back")
    r = _lb(m), saved(m)
    dsp(m, "well")
    _lb_set(m, 2, 15)
    _key(m, "ok")
    run(m, 2)
    check("deeper, the depths refused, Back: 80 / 80 / 5 as stored; 15 again: saved", r == ((0, 0, 80, 80, 5), (5, 5, 80, 80, 80, 80))
          and saved(m) == (15, 15, 80, 80, 80, 80), (r, saved(m)))

    got = {}
    for how, ram, want in (("refuse", True, 90), ("lost", False, 90), ("silent", False, None)):   # Back asks the DSPs what they have
        m = deep(ee)
        _key(m, "ok")
        run(m, 1)
        dsp(m, how, ram)
        _key(m, "ok")
        run(m, 9)
        _key(m, "ok")
        rows = _lb_rows(m, lambda: (_key(m, "back"), run(m, 9)))
        got[how] = want and _lb(m) == (0, 0, want, want, 5) or not want and rows.get(2) == "The power boards do not" or (_lb(m), rows)
    check("deeper, refused but kept in RAM / the reply lost, Back: 90, as the DSPs have it; silent: it says so", all(v is True for v in got.values()), got)
    m = _fc_start(image, ee, 45, 88)
    _fc_open(m)
    _lb_set(m, 2, 5)
    run(m, 1)
    dsp(m, "refuse")
    _key(m, "ok")
    run(m, 5)
    _key(m, "ok")
    _key(m, "back")
    run(m, 1)
    check("88 stored with 15 %; 5 saved, the depth not, Back: 88, which now fits", _lb(m) == (2, 0, 88, 88, 5), _lb(m))
    m = deep(ee)                                                 # OK held on a message: it stays, nothing is tried again
    _key(m, "ok")
    run(m, 1)
    dsp(m, "refuse")
    writes = []
    h = m.dsp.handle
    m.dsp.handle = lambda c, d, f: (writes.append(1) if c == 6 else None, h(c, d, f))[1]
    rows = _lb_rows(m, lambda: (m.click("ok", 4000), run(m, 6)))
    check("OK held while a save fails: the message stays, one save (3 x 3 tries), not more", rows.get(3) == "Depth NOT saved: the power"
          and _ok_fn(m) == _sym(m, "CE_LowBat_MessageOk") & ~1 and len(writes) == 9, (rows, len(writes)))
    m = _fc_start(image, five, 45, 90)
    _fc_open(m)
    _lb_set(m, 0, 80)
    run(m, 1)
    ee_dead(m, lambda: _key(m, "ok"))
    _key(m, "ok")
    _key(m, "back")
    r = _lb(m), _lb_set(m, 0, 81)
    check("back to 80, 15 % not stored, Back: 80 / 80 / 5; on-grid 81: still 5", r == ((0, 0, 80, 80, 5), (81, 81, 5)), r)

    # ---- a higher setting is saved only with depths that the DSPs confirmed; both copies of the record
    m = _fc_start(image, five, 45, 80)                           # 90 could still be in their EEPROM
    _fc_open(m)
    _lb_set(m, 2, 15)
    writes = []
    h = m.dsp.handle
    m.dsp.handle = lambda c, d, f: (writes.append(1) if c == 6 else None, h(c, d, f))[1]
    _key(m, "ok")
    run(m, 2)
    r = len(writes), saved(m)
    _lb_set(m, 2, 10)
    _key(m, "ok")
    run(m, 2)
    check("setting up: the depths are written though they look right; down: not", r == (1, (15, 15, 80, 80, 80, 80)) and len(writes) == 1
          and saved(m)[0] == 10, (r, len(writes), saved(m)))
    got = {}
    for bad in (0x3ED0, 0x7ED0):                                 # only one of the two copies can be written
        for e, on, want in ((ee, 80, 90), (five, 90, 80)):
            m = _fc_start(image, e, 45, on)
            _fc_open(m)
            _lb_set(m, 0, want)
            if want == 90:
                _key(m, "ok")                                    # the question
                run(m, 1)
            rows = ee_dead(m, lambda: _key(m, "ok"), bad)
            r = rows, sv(m, "s_fcSoc"), m.dsp.params[0x3B][19]
            for _ in range(3 if want == 90 else 2):
                _key(m, "ok")
                run(m, 1)
            x = _ee_now(m)
            f = 5 if want == 90 else 15
            one = ["Force charge: one of its", "two copies NOT saved.", "Please try again."]
            text = ["Discharge Depth NOT saved.", *one] if want == 90 else ["Discharge Depth saved.", *one] if bad == 0x7ED0 else \
                ["Discharge Depth saved.", "Force charge NOT saved:", "memory did not take it.", "Please try again."]   # the old 5 is in use
            got[bad, want] = x[0x3ED0:0x3ED8] == x[0x7ED0:0x7ED8] == _fc_rec(f) and r[0] == text and r[2] == 80 \
                and saved(m) == (f, f, want, want, want, want) or (r, saved(m), x[0x3ED0:0x3ED8].hex(), x[0x7ED0:0x7ED8].hex())
    check("one copy of the record fails, 80 -> 90 and 90 -> 80: it says so, the depths fit; tried again: both copies", all(v is True for v in got.values()), got)
    half = bytearray(five)
    half[0x7ED0:0x7ED8] = _fc_rec(15)
    m = _fc_start(image, half, 45)
    _fc_open(m)
    _lb_set(m, 0, 60)
    r = ee_dead(m, lambda: (_key(m, "ok"), run(m, 2)), 0x7ED0)[:2]
    _key(m, "ok")
    _key(m, "back")
    r += [_lb(m), saved(m)]
    _lb_set(m, 0, 70)
    rows = ee_dead(m, lambda: (_key(m, "ok"), run(m, 2)), 0x7ED0)
    check("the second copy cannot be repaired: shallower is saved, deeper is not, and it says so", r == ["Discharge Depth saved.",
          "Force charge: one of its", (0, 0, 60, 60, 5), (5, 5, 60, 60, 60, 60)] and saved(m) == (5, 5, 60, 60, 60, 60)
          and rows[:2] == ["Discharge Depth NOT saved.", "Force charge: one of its"], (r, saved(m), rows))
    m = _fc_start(image, ee, 45, 90)
    _fc_open(m)
    _lb_set(m, 2, 5)
    r = ee_dead(m, lambda: _key(m, "ok"), 0x7ED0)[:2]
    _key(m, "ok")
    _key(m, "back")
    run(m, 1)
    r.append(_lb(m))
    m = _fc_start(image, ee, 45)
    _fc_open(m)
    _lb_set(m, 2, 10)
    dsp(m, "silent")
    rows = _lb_rows(m, lambda: (_key(m, "ok"), run(m, 9)))
    r.append([rows.get(i) for i in (2, 3, 4, 5)])
    _key(m, "ok")
    run(m, 1)
    rows = _lb_rows(m, lambda: (_key(m, "ok"), run(m, 9)))       # and again: the setting is saved already
    r.append([rows.get(i, "") for i in (2, 3, 4)])
    check("90 stored with 15 %, 5 in one copy only, Back: 90, which is in use now; only the setting changed and the DSPs silent: the depths are "
          "\"not confirmed\"", r == ["Discharge Depth NOT saved.", "Force charge: one of its", (2, 0, 90, 90, 5), ["Force charge saved: 10%",
          "Depths not confirmed by", "the power boards.", "Please try again."], ["", "Depths not confirmed by", "the power boards."]], r)
    m = _fc_start(image, ee, 45)
    _fc_open(m)
    _lb_set(m, 2, 10)
    r = []
    for _ in range(2):
        r.append(ee_dead(m, lambda: _key(m, "ok"), 0x7ED0)[:3])
        _key(m, "ok")
        run(m, 1)
    _key(m, "ok")
    run(m, 1)
    e = _ee_now(m)
    check("15 -> 10, the second copy fails twice: said twice; then both", r == [["", "Force charge: one of its", "two copies NOT saved."]] * 2
          and e[0x3ED0:0x3ED8] == e[0x7ED0:0x7ED8] == _fc_rec(10) and _lb(m) == (2, 0, 80, 80, 10), (r, _lb(m)))

    half = bytearray(five)                                       # the copies differ; the first is damaged by the write, the second fails
    half[0x7ED0:0x7ED8] = _fc_rec(15)
    m = _fc_start(image, half, 45, 90)
    _fc_open(m)
    run(m, 0.6)
    _key(m, "ok")
    run(m, 1)
    wr = m.syms.addr("Eeprom_Write") & ~1

    def torn(c):
        if c.r[1] == 0x3ED0:
            m.mem.write8(c.r[0] + 7, 0x46)
            return False
        if c.r[1] != 0x7ED0:
            return False
        m.mem.write8(c.r[0] + 7, _fc_rec(5)[7])
        c.r[0], c.r[15] = 1, c.r[14] & ~1
        return True
    m.cpu.hooks[wr] = torn
    m.cpu.cache.pop(wr, None)
    rows = _lb_rows(m, lambda: (_key(m, "ok"), run(m, 2)))
    del m.cpu.hooks[wr]
    m.cpu.cache.pop(wr, None)
    check("the other copy's 15 comes into use by the failed write: not shown as saved", sv(m, "s_fcSoc") == 15 and rows.get(3) == "Not saved: the memory",
          (sv(m, "s_fcSoc"), rows))

    # ---- depths changed over RS485 (g_bms and the DSPs) while the question is open, and after a save that failed
    def other(m, v):
        _fc_block(m, v, v)
        m.mem.write16(b + 0x14, v)
        m.mem.write16(b + 0x12, v)
    m = deep(ee)
    _key(m, "ok")
    run(m, 1)
    other(m, 50)
    _key(m, "ok")
    run(m, 2)
    r = [_lb(m), m.dsp.params[0x3B][18:22], sv(m, "s_fcSoc")]
    m = _fc_start(image, ee, 45, 80)
    _fc_open(m)
    _lb_set(m, 0, 75)
    dsp(m, "refuse")
    _key(m, "ok")
    run(m, 5)
    _key(m, "ok")
    _key(m, "back")
    run(m, 1)
    dsp(m, "well")
    r.append(_lb(m))
    other(m, 50)
    _key(m, "ok")
    run(m, 1)
    r += [_lb(m), m.dsp.params[0x3B][18:22]]
    check("changed elsewhere behind the question, or after a failed save: OK shows 50 and saves nothing", r == [(0, 0, 50, 50, 15), bytes([0, 50] * 2), 15,
          (0, 0, 80, 80, 15), (0, 0, 50, 50, 15), bytes([0, 50] * 2)], r)
    half = bytearray(five)
    half[0x7ED0:0x7ED8] = _fc_rec(15)
    m = _fc_start(image, half, 45)
    _fc_open(m)
    _lb_set(m, 0, 90)
    _key(m, "ok")
    run(m, 1)
    _key(m, "ok")
    run(m, 2)
    e = _ee_now(m)
    check("the second copy says 15, 90 / 90 / 5 saved: both say 5", e[0x3ED0:0x3ED8] == e[0x7ED0:0x7ED8] == _fc_rec(5)
          and saved(m) == (5, 5, 90, 90, 90, 90), (e[0x7ED0:0x7ED8].hex(), saved(m)))

    m = deep(ee)
    _key(m, "ok")
    m.battery.online = False                                     # a Pylontech that is heard sets the type back to PYLON
    was = m.dsp.params[0x3B]
    hold = _sym(m, "CE_LowBat_AskOk") & ~1
    m.cpu.hooks[hold] = lambda c: (m.mem.write16(b, 3), False)[1]
    m.cpu.cache.pop(hold, None)
    run(m, 1)
    rows = _lb_rows(m, lambda: _key(m, "ok"))
    run(m, 1)
    check("another battery type by the time of OK: nothing saved", m.dsp.params[0x3B] == was and sv(m, "s_fcSoc") == 15
          and rows.get(2) == "Not saved: the battery", (sv(m, "s_fcSoc"), rows))
    alive(m, "Low Battery Limits")


def _pyl_list(m):
    """the texts of the lines of the list on the screen (g_menu[].text)"""
    out = []
    for i in range(m.mem.read8(_sym(m, "g_menuLast")) + 1):
        a = m.mem.read32(_sym(m, "g_menu") + 20 * i + 16)
        out.append(bytes(m.mem.read8(a + k) for k in range(40)).split(b"\0")[0].decode("ascii", "replace"))
    return out


def _fc_num(m):
    """the value of Sofar's number editor (g_numEdit.value)"""
    return struct.unpack("<i", bytes(m.mem.read8(_sym(m, "g_numEdit") + 8 + i) for i in range(4)))[0]


def _ee_now(m):
    """the emulated EEPROM as it is now"""
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        return f.read()


def _ce_lines(m):
    """the Community Edition's lines in the SD card event log (the text up to the first comma)"""
    m.sd.f.flush()
    v = FatVolume(m.sd.path)
    raw = b"".join(v.read_file(e) for n, e in v.walk() if "EV_" in n.upper() and n.upper().endswith(".CSV"))
    v.close()
    return [x[9:].split(b",")[0].decode("ascii", "replace") for x in raw.split(b"\n") if x[8:12] == b",CE "]


def temps_more(image, ee, go):
    """Cell Temp protections: the menu, the editor, the home screen, the SD card lines, Time-of-use, Soft
    charge, EPS"""
    # ---- menu: Community Extras -> Pylontech Batteries -> Cell Temp protections (password)
    m = go(ee)
    rows = {}
    found = _extras(m, "CE_PylMenu_Open") and _go_line(m, "CE_TempMenu_Open", 6)
    _key(m, "ok")
    for k in PASSWORD:
        rows = _rows(m, lambda: _key(m, k))
    check("menu: Cell Temp protections (password) says OFF and the defaults 5 / 45 C",
          found and _screen(m) == _sym(m, "CE_TempMenu") & ~1 and rows.get(4) == "Protections are OFF"
          and rows.get(5) == "Min 5 C   Max 45 C", rows)
    rows = _rows(m, lambda: _key(m, "ok"))                       # Enable
    e = _ee_now(m)
    check("menu: Enable switches it on and stores the record in both copies of the EEPROM",
          sv(m, "s_tempOn") == 1 and rows.get(4) == "Protections are ON" and e[0x3EB0:0x3EB8] == TEMPS_ON == e[0x7EB0:0x7EB8],
          (rows.get(4), e[0x3EB0:0x3EB8].hex()))
    _key(m, "down")
    _key(m, "ok")                                                # Min charge temp
    _key(m, "up", 3)
    _key(m, "ok")
    e = _ee_now(m)
    check("editor: Min charge temp 5 -> 8 C with Up, OK saves it (both copies) and 0x128A says 45 << 8 | 8",
          sv(m, "s_tempMin") == 8 and e[0x3EB0:0x3EB8] == e[0x7EB0:0x7EB8] == bytes([0x43, 0x45, 1, 0x08, 0x45, 0, 0, 0x54])
          and ce_block(m)[26] == 45 << 8 | 8, (sv(m, "s_tempMin"), e[0x3EB0:0x3EB8].hex(), ce_block(m)[26]))
    _key(m, "down")
    _key(m, "ok")                                                # Max charge temp
    _key(m, "down", 30)
    low = sv(m, "s_tempEditVal")
    _key(m, "back")
    check("editor: Max charge temp goes no lower than 20 C (and Min + 7 C); Back cancels",
          low == 20 and sv(m, "s_tempMax") == 45, (low, sv(m, "s_tempMax")))
    _key(m, "up")
    _key(m, "ok")                                                # Min charge temp
    _key(m, "up", 30)
    high = sv(m, "s_tempEditVal")
    _key(m, "ok")
    m2 = go(_ee_now(m))
    check("editor: Min charge temp goes no higher than 25 C (and Max - 7 C); saved, and after a restart on with 25 / 45 C",
          high == 25 and sv(m2, "s_tempOn") == 1 and sv(m2, "s_tempMin") == 25 and sv(m2, "s_tempMax") == 45,
          (high, sv(m2, "s_tempOn"), sv(m2, "s_tempMin"), sv(m2, "s_tempMax")))

    # ---- home screen and SD card lines: cold, then warm again; hot, then no data
    m = go(put(put(ee, 0x3EB0, TEMPS_ON), 0x3E20, EVLOG), sd=True, secs=75)
    m.dsp.model.pv_override = 3000                               # sun: the inverter would charge
    run(m, 10)
    m.temp[:] = 276, 280                                         # 3 C
    run(m, 15)
    st, rs = state_text(m), resume_text(m)
    check("home screen, cold hold: \"... (cold)\" and \"Resume: >7C, 10m\"",
          st in ("Charge (cold)", "Standby (cold)") and rs == "Resume: >7C, 10m", (st, rs))
    m.temp[:] = 283, 285                                         # 10 C
    tick = m.syms.addr("s_tempHitTick")
    run(m, 2)
    m.mem.write32(tick, m.mem.read32(tick) - 11 * 60 * 100 & 0xFFFFFFFF)
    run(m, 8)
    check("... released: the home screen lines are gone", state_text(m) == "" and resume_text(m) == "", (state_text(m), resume_text(m)))
    got = [x for x in _ce_lines(m) if "cell temp" in x]
    check("SD card: \"CE cell temp: charging off at 3C (min 5C)\", then \"... allowed again ... at 10C\"",
          len(got) == 2 and got[0] == "CE cell temp: charging off at 3C (min 5C)"
          and re.fullmatch(r"CE cell temp: charging allowed again.* at 10C", got[1]), got)
    m.temp[:] = 300, 320                                         # 47 C
    run(m, 15)
    st, rs = state_text(m), resume_text(m)
    check("home screen, hot hold: \"... (hot)\" and \"Resume: <43C, 10m\"",
          st in ("Charge (hot)", "Standby (hot)") and rs == "Resume: <43C, 10m", (st, rs))
    m.drop = True                                                # 0x373 stops
    run(m, 15)
    got = [x for x in _ce_lines(m) if "cell temp" in x][2:]
    check("SD card: \"... charging off at 47C (max 45C)\", then without cell data \"... hold ended ... (no cell data)\"",
          len(got) == 2 and got[0] == "CE cell temp: charging off at 47C (max 45C)"
          and re.fullmatch(r"CE cell temp: charging hold ended.*\(no cell data\)", got[1]) and lim(m)[0] > 0, (got, lim(m)))

    # ---- Time-of-use: a charge rule is not given way to, not even with Sofar's 24 h charge due
    m = go(put(ee, 0x3EB0, TEMPS_ON))
    rule = m.syms.addr("g_touSchedule")
    for i, v in enumerate([1, 0, 0, 23, 59, 100, 1000, 0, 1, 11, 31] + [1] * 7):
        m.mem.write16(rule + 2 * i, v)
    m.mem.write8(m.syms.addr("g_storageMode"), 1)               # Time-of-use
    _rtc_at(m, 12, 0)                                            # inside the rule's 00:00..23:59, whatever the host's time
    m.temp[:] = 276, 280
    run(m, 70)
    rule_on = sv(m, "g_touNoRule") == 0
    held = lim(m)
    m.mem.write16(m.syms.addr("g_forceChargeTimers") + 2, 5)    # Sofar's charge after 24 h of standby
    run(m, 65)
    check("Time-of-use, a charge rule now, cold hold: charging held at 0 A; also with Sofar's 24 h charge due",
          rule_on and held[0] == 0.0 and lim(m)[0] == 0.0, (sv(m, "g_touNoRule"), held, lim(m)))

    # ---- Soft charge: a cold hold in the taper is not a full battery (no rest)
    m = soft_start(image, put(put(ee, 0x3EB0, TEMPS_ON), 0x3E50, SOFT))
    temp = [297, 299]
    send = m.can2.send_frame
    m.can2.send_frame = lambda cid, data, *a, **k: send(cid, bytes(data[:4]) + struct.pack("<HH", *temp) if cid == 0x373 else data, *a, **k)
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 1)          # Sofar's daily restart in standby: done today
    m.battery.cell_max_mv = 3525                                 # over the target 3.520 V: the taper
    run(m, 10)
    taper = soft(m)
    temp[:] = 276, 280
    run(m, 6 * 60)
    held = soft(m), lim(m)
    check("Soft charge in the taper, then a cold hold for 6 minutes: charging held at 0 A, Soft charge does not rest",
          taper[0] >= 1 and held[1][0] == 0.0 and held[0][1] == 0 and sv(m, "s_softRest") == 0 and m.reboots == 0,
          (taper, held, sv(m, "s_softRest"), m.reboots))

    # ---- EPS: charging held, the discharge limit untouched
    m = go(put(put(ee, 0x3EB0, TEMPS_ON), 0x35, b"U"))           # EPS Mode on
    md = m.dsp.model
    md.load_w = 600
    md.outage = True
    run(m, 15)
    m.temp[:] = 276, 280
    run(m, 15)
    check("EPS runs, cold hold: charging held, the discharge limit untouched, EPS goes on",
          md.run_state(m.battery) == 5 and md.arm_chg_a == 0 and md.arm_dis_a > 10 and sv(m, "s_tempChg") == 1,
          (md.run_state(m.battery), md.arm_chg_a, md.arm_dis_a, sv(m, "s_tempChg")))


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
    m = start(image, lim_ee)
    m.cell[1] = 3600
    run(m, 12)
    blocked = lim(m)
    m.cell[:] = 0, 0                                             # from now on only frames of zeros
    run(m, 15)
    b = ce_block(m)
    check("a block, then only readings of zeros (no cells): they are no cell data, the age counts on and after 10 s "
          "the block ends", blocked == (0.0, 50.0) and lim(m) == (50.0, 50.0) and b[8] & 6 == 0 and b[7] >= 10,
          (blocked, lim(m), b[7:9]))
    # a reading that cannot be cells (1.500 / 3.600 V) right after good ones: the registers serve nothing (not the
    # bad values; nor the older good ones), the age stays that of the last good reading; back with the next good one
    m = start(image, ee)
    m.cell[:] = 3300, 3320
    run(m, 2)
    good = ce_block(m)[5:7]
    bad = []
    for wrong in ((1400, 3600), (3400, 5600), (3400, 3300)):     # below 1.500 V; above 5.500 V; lowest above highest
        m.cell[:] = wrong
        run(m, 3)
        bad.append(ce_block(m)[5:8])
        m.cell[:] = 3300, 3320
        run(m, 3)
    back = ce_block(m)[5:7]
    check("registers: readings that cannot be cells (1.400 V; 5.600 V; lowest above highest) after good ones: lowest / "
          "highest 0, the age counts from the last good one; the values are back with the next good reading",
          good == [3300, 3320] and all(x[:2] == [0, 0] and 2 <= x[2] <= 5 for x in bad) and back == [3300, 3320],
          (good, bad, back))
    # 1.800 V: outside the protections' range (2.000 .. 4.500 V) but shown: the registers serve it, the
    # protections (on, low limit 3.145 V) ignore it and block nothing
    m = start(image, lim_ee)
    m.cell[:] = 1800, 3320
    run(m, 15)
    b = ce_block(m)
    check("a cell of 1.800 V: served (0x1275 = 1800, age fresh), the protections ignore it (no block)",
          b[5:7] == [1800, 3320] and b[7] <= 2 and b[8] & 6 == 0 and lim(m) == (50.0, 50.0), (b[5:9], lim(m)))
    m.cell[:] = 3300, 4800                                       # above the protections' 4.500 V, below 5.500 V
    run(m, 15)
    b = ce_block(m)
    check("a cell of 4.800 V: served (0x1276 = 4800), the protections ignore it (no block)",
          b[5:7] == [3300, 4800] and b[8] & 6 == 0 and lim(m) == (50.0, 50.0), (b[5:9], lim(m)))
    m.cell[:] = 1500, 5500                                       # the edges of the shown range are in it
    run(m, 3)
    check("cells of exactly 1.500 and 5.500 V: served", ce_block(m)[5:7] == [1500, 5500], ce_block(m)[5:7])

    # a cell of 1.200 V (outside every range): the home screen shows no cell; the Cell Volt page says what the
    # battery sends instead of "No cell data" (row 7); a frame of zeros there is still "No cell data"
    def prot_row7(m, opener="CE_ProtMenu_Open", page="CE_ProtMenu"):
        """the Cell Volt protections (or Soft charge) page (password) as it opens: (found, its row 7)"""
        found = _extras(m, "CE_PylMenu_Open") and _go_line(m, opener, 6)
        _key(m, "ok")
        rows = {}
        for k in PASSWORD:
            rows = _rows(m, lambda: _key(m, k))
        return found and _screen(m) == _sym(m, page) & ~1, rows.get(7, "")

    def age373(m):
        return (m.mem.read32(m.syms.addr("OSTime")) - m.mem.read32(m.syms.addr("s_pyl373Tick"))) & 0xFFFFFFFF
    m = start(image, lim_ee)
    before = cell_text(m)                                        # the home screen draws a cell at all
    m.cell[:] = 1200, 3320
    run(m, 15)
    home = cell_text(m)
    ok, r7 = prot_row7(m)
    check("a cell of 1.200 V: no cell on the home screen; the Cell Volt page says \"Cell out of range: 1.200 V\" "
          "(26 columns); nothing blocked", ok and before != "" and home == "" and r7 == "Cell out of range: 1.200 V"
          and lim(m) == (50.0, 50.0), (ok, before, home, r7, lim(m)))
    for cells, want, what in (((3300, 4800), "Cell out of range: 4.800 V", "a highest cell of 4.800 V"),
                              ((3400, 3300), "No cell data: not active", "a lowest cell above the highest")):
        m = start(image, lim_ee)
        m.cell[:] = cells
        run(m, 15)
        ok, r7 = prot_row7(m)
        check("%s: the Cell Volt page says \"%s\"; nothing blocked" % (what, want),
              ok and r7 == want and age373(m) <= 200 and lim(m) == (50.0, 50.0), (ok, r7, age373(m), lim(m)))
    m = start(image, lim_ee)
    m.cell[:] = 0, 0
    run(m, 15)
    home = cell_text(m)
    ok, r7 = prot_row7(m)
    fresh = age373(m)
    check("a frame of zeros (fresh, sent each second): no cell on the home screen (was \"L0.00V\"), the Cell Volt "
          "page \"No cell data: not active\"", ok and home == "" and r7 == "No cell data: not active" and fresh <= 200,
          (ok, home, r7, fresh))
    m = start(image, put(lim_ee, 0x3E50, SOFT))                  # Soft charge on
    m.cell[:] = 1200, 3320
    run(m, 15)
    ok, r7 = prot_row7(m, "CE_SoftMenu_Open", "CE_SoftMenu")
    check("Soft charge on, a cell of 1.200 V: its page says \"Cell out of range: 1.200 V\"",
          ok and r7 == "Cell out of range: 1.200 V", (ok, r7))
    m = start(image, put(lim_ee, 0x3E30, PAUSE))                 # Pause Battery Current on
    m.cell[1] = 3600
    run(m, 12)
    blocked = ce_block(m)[8]
    send = m.can2.send_frame
    m.can2.send_frame = lambda cid, data, *a, **k: None if cid == 0x373 else send(cid, data, *a, **k)   # 0x373 stops
    run(m, 15)
    check("paused, a block, then no cell data: the block ends there too (0x1278 without the block bits)",
          blocked & 2 and ce_block(m)[8] & 6 == 0, (blocked, ce_block(m)[8]))
    m = start(image, ee)
    shown = cell_text(m)
    send = m.can2.send_frame
    m.can2.send_frame = lambda cid, data, *a, **k: None if cid == 0x373 else send(cid, data, *a, **k)   # only 0x373 stops
    run(m, 15)
    check("home screen: the cell next to the battery goes when 0x373 stops for 10 s (the other frames go on)",
          shown != "" and cell_text(m) == "", (shown, cell_text(m)))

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
    # the DSPs refuse to charge at a limit of 0 A and leave Charge for Standby (as the real ones do)
    check("... the home screen says \"Standby (high cell)\", next to the battery the highest cell",
          state_text(m) == "Standby (high cell)" and cell_text(m) == "H3.60V", (state_text(m), cell_text(m)))
    check("... and a plain line in place of the battery arrows (no current flows)", held_bars(m))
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
    check("... and the battery arrows again", not held_bars(m))
    alive(m, "RS485 client and cell protection")



def display(image):
    """the home screen while a cell protection or the pause holds the battery, and the pause in the
    Modbus replies"""
    ee, _, _ = base_eeprom(image)
    lim_ee = put(ee, 0x3E10, LIMITS)

    # "Run firmware update again": never during a normal start (the handshake with the DSPs takes a
    # moment), and with DSPs that do not answer only after 5 seconds of "Communicate Fail"
    HINT = "Run firmware update again"
    m = machine(image, lim_ee)
    seen = 0
    for _ in range(80):
        run(m, 0.25)
        seen += resume_text(m) == HINT
    check("home screen: no \"%s\" during a normal start (20 s, 4 looks a second)" % HINT, seen == 0, seen)
    m = machine(image, lim_ee)
    m.uart[1].on_tx = lambda b: None              # the DSPs stay silent
    first = None
    for i in range(160):
        run(m, 0.25)
        if first is None and resume_text(m) == HINT:
            first = (i + 1) * 0.25
    check("home screen: with silent DSPs \"%s\" comes, and not in the first 5 seconds" % HINT,
          first is not None and first >= 5.0, first)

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
        resume[st] = resume_text(m)[:16]
    check("low cell: the Resume line only while the inverter goes the blocked way (not while it charges), "
          "at the voltage that ends the block (LIMITS: min 3.145 V + 0.100)",
          resume == {4: "Resume at 3.245V", 3: "Resume at 3.245V", 2: "", 0: "Resume at 3.245V"}, resume)
    m.cell[1] = 3600                                             # the high cell as well: both blocks
    m.dsp.model.state = 2
    run(m, 15)
    check("both blocks, the inverter charges: \"Charge (high cell)\" and the high cell's Resume line",
          state_text(m) == "Charge (high cell)" and resume_text(m).startswith("Resume at 3.450V,"),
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
    run(m, 15)
    m.dsp.model.state = 0
    run(m, 3)
    check("Standby by a Passive command, cells fine, no current: a plain line in place of the battery arrows",
          held_bars(m) and state_text(m) == "", (held_bars(m), state_text(m)))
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

    # System Information: the heap never handed to malloc, of the size of the heap area
    m = machine(image, ee)
    run(m, 20)
    A = m.syms.addr
    size = 0x20084000 - A("__heap_start")
    r = {k: " ".join(v.split()) for k, v in _build_info(m).items()}   # values are right-aligned
    first = r.get(6, "")
    m.mem.write32(A("heap_top"), A("__heap_start") + 1000)       # as if malloc had taken 1000 bytes
    r2 = {k: " ".join(v.split()) for k, v in _build_info(m).items()}
    m.mem.write32(A("heap_top"), 0x20084000)                     # all of it
    r3 = {k: " ".join(v.split()) for k, v in _build_info(m).items()}
    check("System Information: \"Free heap\" is the heap never handed to malloc, of its size; the other lines are there",
          first == "Free heap %d of %d" % (size, size) and r2.get(6) == "Free heap %d of %d" % (size - 1000, size)
          and r3.get(6) == "Free heap 0 of %d" % size and r.get(0) == "Build Information 1 of 4" and r.get(2, "").startswith("Version CE ")
          and r.get(5) == "DSP versions V3.64 V3.64" and r.get(4) == "Based on Sofar V3.64"
          and r.get(7) == "Board old, Wi-Fi inside" and r.get(8, "").startswith("Screen setup v"), (r, r2.get(6), r3.get(6)))

    # page 2: an unknown boot loader can be saved to the SD card, a known one is not offered
    def page2(crc, fault="ok", card=True, after="ok", secs=8):
        """System Information page 2, then the keys; returns (machine, rows of page 2, rows after the keys)"""
        m = machine(image, ee, sd_image=firmware_card({"README.txt": b"x"}), sd_inserted=card)
        fake_boot(m, crc)
        run(m, 15)
        rows, draw, prev = {}, m.syms.addr("LCD_DrawText") & ~1, None
        if not m.backlight:
            _key(m, "back")
        _key(m, "back")
        _go_line(m, "CE_MainMenu_OkExtras", 8)
        _key(m, "ok")
        _go_line(m, "CE_BuildInfo", 12)
        _key(m, "ok")
        prev = m.cpu.hooks.get(draw)

        def hook(c):
            rows[c.r[1] & 0xFF] = bytes(m.mem.read8(c.r[2] + i) for i in range(40)).split(b"\0")[0].decode("ascii", "replace").rstrip()
            return prev(c) if prev else False
        m.cpu.hooks[draw] = hook
        m.cpu.cache.pop(draw, None)
        _key(m, "down")
        first = dict(rows)
        rows.clear()
        m.sd.fault = fault
        for k in after.split(","):
            rows.clear()
            _key(m, k)
            settle(m, lambda: {"Thank you! Saved as", "The file was not saved."} & set(rows.values()), secs)
            run(m, 3)                                          # ... and it stays, without a restart
        return m, first, rows

    def saved(m):
        m.sd.eject()
        v = FatVolume(m.sd.path)
        got = {n: v.read_file(e) for n, e in v.walk() if "BOOT-" in n}
        v.close()
        return got
    ASK = {5: "You have an unknown boot", 6: "loader. Press OK to share", 7: "it with the community."}
    for crc, what in ((0x5B677999, "1.0"), (0x632F017E, "2.0"), (0xFFE9C95E, "2.0"), (0xE31D6B26, "2.0")):
        m, first, rows = page2(crc)
        check("System Information page 2, boot loader %s (%08X): nothing is offered, OK leaves, no file" % (what, crc),
              first.get(1, "").endswith(what) and not set(ASK) & set(first) and rows.get(0) != "Thank you! Saved as" and saved(m) == {}, (first, rows))
    m, first, rows = page2(None)
    flash = bytes(m.mem.flash[:0x18000])
    name = "BOOT-%08X.BIN" % zlib.crc32(flash)
    rows, up = dict(rows), m.mem.read16(m.syms.addr("g_menuTimeout"))
    _key(m, "back")
    files = saved(m)
    check("... an unknown one: it asks to share it; OK saves the 96 KB under their CRC-32 and says what to do; Back",
          {k: first.get(k) for k in ASK} == ASK and first.get(1, "").endswith("?") and rows.get(0) == "Thank you! Saved as" and rows.get(1) == name
          and rows.get(6) == "tiny.cc/me3000boot" and list(files.values()) == [flash] and list(files)[0].endswith(name) and m.reboots == 0
          and (up, m.mem.read16(m.syms.addr("g_menuTimeout"))) == (30000, 6000), (first, rows, {k: len(v) for k, v in files.items()}, up))
    m, first, rows = page2(None, after="back")
    check("... Back instead of OK: no file", saved(m) == {}, rows)
    m, first, rows = page2(None, card=False)
    bad = rows.get(1)
    m.sd.insert()
    rows.clear()
    _key(m, "ok")
    run(m, 8)
    check("... no card: it says so; card in, OK: saved", bad == "The file was not saved." and rows.get(0) == "Thank you! Saved as"
          and list(saved(m).values()) == [flash], (bad, rows))
    for fault in ("write_error", "write_busy", "read_error", "dead", "flaky"):
        m, first, rows = page2(None, fault=fault, secs=40)
        ok = rows.get(0) == "Thank you! Saved as"
        check("... card fault %s: never a false \"Saved\", no restart" % fault, m.reboots == 0
              and (ok or rows.get(1) == "The file was not saved.") and (not ok or list(saved(m).values()) == [flash]), (rows, m.reboots))


def _build_info(m):
    """Community Extras -> System Information from the home screen; the text of every row as it is drawn"""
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
    make_update_card(path, files)
    return path


def fake_boot(m, crc):
    """the emulator's stand-in boot loader passes for the one with this CRC-32 (None: an unknown one)"""
    m.set_boot(crc)
    assert crc is None or zlib.crc32(bytes(m.mem.flash[:0x18000])) == crc


def _warnings(case, same_version, to_menu, start, V364, OWN, FULL, DSP, BOOT1, BOOT2):
    own_hex, own_bin = OWN["ARM.hex"], OWN["ARM.bin"]
    # the warning before an update that is likely to brick (it only warns)
    NO_HEX, ONE, NO_BIN, NO_HEX2, NONE = 1, 2, 3, 4, 5           # UPD_... in ce_menu.c
    h, b = V364["ARM.hex"], V364["ARM.bin"]
    V2B, V2C = 0xFFE9C95E, 0xE31D6B26                            # the other builds of 2.0: handled as 2.0
    names = {BOOT1: "boot loader 1.0", BOOT2: "boot loader 2.0", None: "an unknown boot loader",
             V2B: "boot loader 2.0 (FFE9C95E)", V2C: "boot loader 2.0 (E31D6B26)"}
    expect = {                                                   # (ARM.hex, ARM.bin): boot loader 1.0, 2.0, unknown
        ("none", "none"): (NONE, NONE, NONE), ("none", "empty"): (NO_HEX, NO_BIN, ONE), ("none", "good"): (NO_HEX, 0, ONE),
        ("empty", "none"): (NO_HEX, NO_HEX2, ONE), ("empty", "empty"): (NO_HEX, NO_BIN, ONE), ("empty", "good"): (NO_HEX, 0, ONE),
        ("good", "none"): (0, 0, ONE), ("good", "empty"): (0, NO_BIN, ONE), ("good", "good"): (0, 0, 0)}
    cases = []
    for (hx, bn), wants in expect.items():
        files = {"README.txt": b"x"}
        if hx != "none":
            files["ARM.hex"] = h if hx == "good" else b""
        if bn != "none":
            files["ARM.bin"] = b if bn == "good" else b""
        cases += [(boot, files, want, "ARM.hex %s, ARM.bin %s" % (hx, bn)) for boot, want in zip((BOOT1, BOOT2, None), wants)]
        if (hx, bn) in (("none", "good"), ("empty", "none"), ("good", "empty")):
            cases += [(boot, files, wants[1], "ARM.hex %s, ARM.bin %s" % (hx, bn)) for boot in (V2B, V2C)]
    # One inverter stands on the Update menu; each case gives it a card and a boot loader and presses OK. Only
    # a case in which the update runs (and restarts) needs a new one.
    m, crcs = None, {}
    for boot, files, want, what in cases + [(BOOT1, DSP, NONE, "only DSP files")]:
        if m is None:
            m = start({"README.txt": b"x"}, 10)
            to_menu(m)
        a = m.syms.addr
        m.sd.eject()
        m.sd.insert(firmware_card(files))
        m.mem.write8(a("g_invStatus") + 0x46, m.mem.read8(a("g_invStatus") + 0x46) | 0x80)   # "no card" until it is looked for
        fake_boot(m, boot)
        m.mem.write8(a("s_biBootDone"), boot in crcs)            # the firmware works the CRC out (2.5 s here), once for
        m.mem.write32(a("s_biBootCrc"), crcs.get(boot, 0))       # each boot loader; then it gets the number it found
        m.mem.write8(a("s_updWarn"), 0)
        m.eeprom.write(0x2000, b"\x55")
        m.click("ok")                                            # Update(This Inverter)
        t, mark = m.cpu.cycles, 0x55
        while m.cpu.cycles - t < 20 * CCLK and m.reboots == 0 and m.mem.read16(a("g_menuTimeout")) != 30000:
            if m.eeprom.read(0x2000, 1)[0] == 0xAA:              # (before the restart: the new start may end the update at once)
                mark = 0xAA
            run(m, 0.25)
        run(m, 0.5)
        got = m.mem.read8(a("s_updWarn")) if m.mem.read16(a("g_menuTimeout")) == 30000 else 0
        if m.reboots == 0:
            mark = m.eeprom.read(0x2000, 1)[0]
            crcs.setdefault(boot, m.mem.read32(a("s_biBootCrc")))
        check("%s, %s: %s" % (names[boot], what, "warning" if want else "no warning, the update runs"),
              got == want and (m.reboots, mark) == ((0, 0x55) if want else (1, 0xAA)), (got, m.reboots, "%02X" % mark))
        if got and m.reboots == 0:
            keys(m, "back", 0.4)                                 # the Update menu again
        else:
            m = None
    A = {"ARM.bin": b, **DSP}
    for keys_, what in (("back", "Back on page 1"), ("ok,back", "Back on page 2"), ("ok,ok", "Cancel (the default)"), ("ok,down,up,ok", "Down, Up, Cancel")):
        r = case(A, dsp="good", boot=BOOT1, then=keys_, secs=4, up=10)
        check("the warning, %s: nothing is started" % what, r["warned"] == NO_HEX and not r["marks"] and r["sent"] == 0 and r["restart"] == 0
              and r["timeout"] == 6000, {**same_version(r), "timeout": r["timeout"]})
    r = case(A, dsp="good", boot=BOOT1, then="ok,down,ok", up=10)
    check("the warning, Update anyway: the DSPs are updated, mark, restart", r["warned"] == NO_HEX and r["sent"] >= 2 and r["mark"] and r["restart"] == 1,
          same_version(r))
    m = start({"ARM.bin": b}, 10)                                # the time-out: 30000 ticks are waited for; not all of them are run
    fake_boot(m, BOOT1)
    to_menu(m)
    keys(m, "ok", 4)
    a = m.syms.addr
    dly = m.mem.read32(a("OSTCBPrioTbl") + 4 * 6) + 0x2A         # Task06 (menu): OSTCBDly
    left, up = m.mem.read16(dly), m.mem.read16(a("g_menuTimeout"))
    m.mem.write16(dly, 50)
    run(m, 12)                                                   # the light goes out, 10 s later the home screen
    end = m.mem.read16(a("g_menuTimeout"))
    check("the warning, no key for 5 minutes: closed, nothing is started, the menu timeout is Sofar's again",
          29000 < left <= 30000 and up == 30000 and end == 6000 and m.reboots == 0 and m.eeprom.read(0x2000, 1)[0] != 0xAA, (left, up, end, m.reboots))
    # a card that starts only at the 4th try, the last one ArmUpdate_Start makes: the warning must not be passed over
    m = start({"ARM.bin": b}, 10)
    fake_boot(m, BOOT1)
    to_menu(m)
    a, calls = m.syms.addr, []
    m.sd.eject()
    m.mem.write8(a("g_invStatus") + 0x46, m.mem.read8(a("g_invStatus") + 0x46) | 0x80)

    def slow_card(cpu):
        calls.append(m.cpu.r[14])
        if len(calls) == 4:
            m.sd.insert()
        return False
    m.cpu.hooks[a("SD_Init") & ~1] = slow_card
    m.cpu.cache.pop(a("SD_Init") & ~1, None)
    m.click("ok")
    settle(m, lambda: m.mem.read16(a("g_menuTimeout")) == 30000 or m.reboots, 20)
    check("a card that starts at the 4th try: still the warning, nothing is started", len(calls) >= 4 and m.mem.read8(a("s_updWarn")) == NO_HEX
          and m.mem.read16(a("g_menuTimeout")) == 30000 and m.reboots == 0 and m.eeprom.read(0x2000, 1)[0] != 0xAA, ([m.syms.name(x) if hasattr(m.syms, "name") else hex(x) for x in calls], m.mem.read8(a("s_updWarn")), m.mem.read16(a("g_menuTimeout")), m.reboots))
    # the question about the DSPs looks at the file that will be installed
    for boot, files, want, what in ((BOOT1, FULL, 1, "this package"), (None, FULL, 1, "this package"),
                                    (BOOT2, {"ARM.hex": own_hex, "ARM.bin": b}, 0, "ARM.hex of this package, ARM.bin of Sofar"),
                                    (BOOT1, {"ARM.hex": h, "ARM.bin": own_bin}, 0, "ARM.bin of this package, ARM.hex of Sofar"),
                                    (None, {"ARM.hex": own_hex, "ARM.bin": b}, 0, "ARM.hex of this package, ARM.bin of Sofar")):
        r = case({**files, **DSP}, dsp="good", boot=boot, secs=1 if want else 20, up=10, then="" if want else "ok,down,ok")
        check("%s, %s: %s" % (names[boot], what, "it asks about the DSPs" if want else
                              "warning (not the same firmware); Update anyway: no question, the DSPs are updated"),
              r["warned"] == (0 if want else 10) and (r["asked"] and r["sent"] == 0 if want else r["sent"] >= 2 and r["mark"]), {**same_version(r), "warned": r["warned"]})


def hex_record(typ, addr, data):
    b = bytes([len(data), addr >> 8 & 0xFF, addr & 0xFF, typ]) + data
    return b":" + (b + bytes([-sum(b) & 0xFF])).hex().upper().encode() + b"\r\n"


def hex_files():
    """name -> (ARM.hex, its image or None). With an image: the boot loaders install exactly that, no warning. None:
    a warning; they would install something else, hang or stop, or (5 of them) install it by luck. (All of them were
    run through both original boot loaders.)"""
    R = hex_record
    img = struct.pack("<II", 0x10008000, 0x18101) + bytes((i * 7 + (i >> 8) * 3) & 0xFF for i in range(8, 3000))
    big = img + bytes((i * 5 + (i >> 8)) & 0xFF for i in range(3000, 0x8000 + 700))

    def mk(b, n=16, tail=None, start=0x18000):
        out, up = [], None
        for o in range(0, len(b), n):
            if (start + o) >> 16 != up:
                up = (start + o) >> 16
                out.append(R(4, 0, struct.pack(">H", up)))
            out.append(R(0, (start + o) & 0xFFFF, b[o:o + n]))
        return out + ([R(5, 0, b[7:3:-1]), R(1, 0, b"")] if tail is None else tail)
    L = mk(img)
    j = b"".join
    bad = bytearray(L[90])
    bad[20] = ord("0") if bad[20] != ord("0") else ord("1")
    page = [i for i, x in enumerate(L) if x[3:7] == b"8200"][0]      # the record at a page start
    good = {"16 bytes a record, as bin2hex.py writes it": (j(L), img), "32 bytes a record": (j(mk(img, 32)), img), "8 bytes a record": (j(mk(img, 8)), img),
            "no start address record": (j(mk(img, tail=[R(1, 0, b"")])), img), "a 3 record in place of the 5": (j(mk(img, tail=[R(3, 0, bytes(4)), R(1, 0, b"")])), img),
            "across a 64 KB border": (j(mk(big)), big), "the same address record again at a page start": (j(L[:page] + [L[0]] + L[page:]), img)}
    wrong = {"one wrong digit in the middle": j(L[:90] + [bytes(bad)] + L[91:]), "a line missing": j(L[:90] + L[91:]), "a line twice": j(L[:90] + [L[90]] + L[90:]),
             "two lines swapped": j(L[:90] + [L[91], L[90]] + L[92:]), "a page missing, the addresses say so": j(L[:page] + L[page + 16:]),
             "line ends LF only": j(L).replace(b"\r\n", b"\n"), "lower case": j(L).lower(), "cut off in a line": j(L)[:4321], "cut off after a line": j(L[:90]),
             "no end record": j(L[:-1]), "no last CR LF": j(L)[:-2], "an empty line at the end": j(L) + b"\r\n", "text after the end": j(L) + b"hello\r\n", "twice in one file": j(L) * 2,
             "an empty line at the start": b"\r\n" + j(L), "a UTF-8 mark at the start": b"\xef\xbb\xbf" + j(L), "no address record": j(L[1:]), "the wrong address": j(mk(img, start=0x10000)),
             "33 bytes a record": j(mk(img, 33)), "records across a page border": j([L[0], R(0, 0x8000, img[:8])] + [R(0, 0x8008 + o, img[8 + o:24 + o]) for o in range(0, 2960, 16)] + L[-2:]),
             "an address record in the middle of a page": j(L[:90] + [L[0]] + L[90:]), "a start record in the middle of a page": j(L[:90] + [L[-2]] + L[90:]),
             "a record of type 2": j(L[:1] + [R(2, 0, bytes(2))] + L[1:]), "a record of type 6": j(L[:1] + [R(6, 0, bytes(2))] + L[1:]),
             "addresses by type 2 records, as objcopy writes them": j([R(2, 0, b"\x10\0")] + L[1:-2] + [R(3, 0, bytes(4)), R(1, 0, b"")]),
             "an address record of 255 bytes": j([R(4, 0, b"\0\1" + bytes(253))] + L[1:]), "only an end record": R(1, 0, b""),
             "the firmware itself (ARM.bin renamed)": img, "a web page": b"<!DOCTYPE html><html><body>404</body></html>\r\n" * 60,
             "stack address of another controller": j(mk(struct.pack("<I", 0x20005000) + img[4:])), "start address outside": j(mk(img[:4] + struct.pack("<I", 0x08000101) + img[8:]))}
    return {**good, **{k: (v, None) for k, v in wrong.items()}}


def updatefile(image):
    """the whole file read before an update (CE_Update_Content in ce_menu.c)"""
    ee, _, _ = base_eeprom(image)
    BAD_HEX, BAD_BIN, READ_HEX, READ_BIN, DIFFER, NOT, LEFT = range(6, 13)   # UPD_... in ce_menu.c
    V1, V2 = 0x5B677999, 0x632F017E
    names = {V1: "boot loader 1.0", V2: "boot loader 2.0", None: "an unknown boot loader"}
    m = machine(image, ee, sd_image=firmware_card({"README.txt": b"x"}), sd_inserted=True)
    run(m, 10)
    a = m.syms.addr
    if not m.backlight:
        keys(m, "back")
    keys(m, "back,down,down,down,ok", 0.3)
    keys(m, "up,ok," + "up," * 8 + "ok,up,up,ok," + "up," * 6 + "ok", 0.3)
    started, crcs = [], {}

    def no_update(c):                                            # the update itself is not run: back to the Update menu
        started.append(m.mem.read16(m.mem.read32(a("g_semTask08")) + 2))   # seconds waiting for the supervisor task (OSEventCnt)
        return True
    m.cpu.hooks[a("ArmUpdate_Start") & ~1] = no_update
    m.cpu.cache.pop(a("ArmUpdate_Start") & ~1, None)

    rows = {}

    def text(c):                                                 # LCD_DrawText(column, row, text, inverted)
        rows[c.r[1] & 0xFF] = bytes(m.mem.read8(c.r[2] + i) for i in range(28)).split(b"\0")[0].decode("latin1").rstrip()
        return False
    m.cpu.hooks[a("LCD_DrawText") & ~1] = text
    m.cpu.cache.pop(a("LCD_DrawText") & ~1, None)

    def look(files, boot=V1, during=None, secs=45, second=False):
        """OK on Update(This Inverter) with this card. Returns the warning (0: none, the update starts). during(m): called once,
        when the first file (second: the second one) is being read"""
        started.clear()
        rows.clear()
        look.wait, last, sec = 0, 0, 0
        m.sd.fault = None
        m.sd.eject()
        m.sd.insert(firmware_card(files))
        m.mem.write8(a("g_invStatus") + 0x46, m.mem.read8(a("g_invStatus") + 0x46) | 0x80)
        fake_boot(m, boot)
        m.mem.write8(a("s_biBootDone"), boot in crcs)
        m.mem.write32(a("s_biBootCrc"), crcs.get(boot, 0))
        m.mem.write8(a("s_updWarn"), 0xEE)
        m.mem.write32(a("s_uf"), 0)
        m.click("ok")
        t = m.cpu.cycles
        while m.cpu.cycles - t < secs * CCLK and m.reboots == 0 and not started and m.mem.read8(a("s_updWarn")) == 0xEE:
            run(m, 0.02 if during else 0.1)
            ev = m.mem.read32(a("g_semTask08"))                  # the clock chip's interrupt each second (EINT2), which the emulator
            if (m.cpu.cycles - t) // CCLK > sec:                 # does not have: OSSemPost when nobody waits (OSEventGrp 0)
                sec += 1
                if m.mem.read8(ev + 1) == 0:
                    m.mem.write16(ev + 2, m.mem.read16(ev + 2) + 1)
            look.wait = max(look.wait, m.mem.read16(ev + 2))
            n = m.mem.read32(a("s_uf"))
            if second and n < last:
                second, n = False, 0
            last = n
            if during and not second and n > 1500:
                during(m)
                during = None
        look.secs = (m.cpu.cycles - t) / CCLK
        run(m, 0.3)
        crcs.setdefault(boot, m.mem.read32(a("s_biBootCrc")))
        got = m.mem.read8(a("s_updWarn"))
        look.rows = [rows.get(i, "") for i in range(1, 8)]
        if got and m.mem.read16(a("g_menuTimeout")) == 30000:
            keys(m, "back", 0.4)
        return None if during else got

    files = hex_files()
    img = files["16 bytes a record, as bin2hex.py writes it"][1]
    H = files["16 bytes a record, as bin2hex.py writes it"][0]
    for what, (h, data) in files.items():
        got = look({"ARM.hex": h})
        check("ARM.hex, %s: %s" % (what, "no warning" if data else "warning"), got == (0 if data else BAD_HEX) and bool(started) == bool(data), (got, started))
    flip = bytearray(img)
    flip[1234] ^= 4
    other = img[:2000]
    X = files["one wrong digit in the middle"][0]
    web = files["a web page"][0]
    for what, f, wants in (                                      # boot loader 1.0, 2.0, unknown
            ("both good", {"ARM.hex": H, "ARM.bin": img}, (0, 0, 0)),
            ("ARM.hex damaged, ARM.bin good", {"ARM.hex": X, "ARM.bin": img}, (BAD_HEX, 0, BAD_HEX)),
            ("ARM.hex damaged, no ARM.bin", {"ARM.hex": X}, (BAD_HEX, BAD_HEX, 2)),
            ("ARM.bin one bit wrong", {"ARM.hex": H, "ARM.bin": bytes(flip)}, (DIFFER, DIFFER, DIFFER)),
            ("ARM.bin cut off", {"ARM.hex": H, "ARM.bin": other}, (DIFFER, DIFFER, DIFFER)),
            ("ARM.bin with a byte more", {"ARM.hex": H, "ARM.bin": img + b"\xff"}, (DIFFER, DIFFER, DIFFER)),
            ("ARM.bin a web page", {"ARM.hex": H, "ARM.bin": web}, (DIFFER, BAD_BIN, BAD_BIN)),
            ("ARM.bin is ARM.hex renamed, alone", {"ARM.bin": H}, (1, BAD_BIN, 2)),
            ("ARM.bin alone", {"ARM.bin": img}, (1, 0, 2)),
            ("ARM.bin to the end of the flash", {"ARM.bin": img + b"\xff" * (425984 - len(img))}, (1, 0, 2)),
            ("ARM.bin a byte longer than the flash", {"ARM.bin": img + b"\xff" * (425985 - len(img))}, (1, BAD_BIN, 2))):
        for boot, want in zip((V1, V2, None), wants):
            got = look(f, boot)
            check("%s, %s: %s" % (names[boot], what, "warning %d" % want if want else "no warning"), got == want and bool(started) == (not want), (got, started))

    d = os.path.dirname(os.path.abspath(image))
    ref = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "reference", "firmware_")
    for what, d in (("this package", d),) + tuple((v, os.path.join(ref + v, "ES3000firmware")) for v in ("v290", "v300", "V360", "V364")):
        f = {n: open(os.path.join(d, n), "rb").read() for n in ("ARM.hex", "ARM.bin")}
        n0, s0, w0 = m.dsp.rx_frames, m.eeprom.read(0x2000, 1), m.sd.stats["write"]
        got = look(f, V1)
        frames = m.dsp.rx_frames - n0
        check("%s: at most one second waits for the supervisor task afterwards" % what, started and started[0] <= 1 < look.wait, (started, look.wait))
        check("%s: nothing is written to the card" % what, m.sd.stats["write"] == w0, m.sd.stats)
        check("%s: no warning; the exchange with the DSPs goes on meanwhile" % what, got == 0 and started and frames >= int(look.secs) - 1 and look.secs < 10
              and m.reboots == 0 and m.eeprom.read(0x2000, 1) == s0, (got, frames, look.secs))
        if what == "this package":
            own = f

    def at(fn):
        return lambda m: fn()
    both = {"ARM.hex": H, "ARM.bin": img}
    big = files["across a 64 KB border"][0]
    for boot, want in ((V1, READ_HEX), (V2, READ_HEX)):
        got = look({"ARM.hex": big}, boot, at(lambda: setattr(m.sd, "fault", "read_error")))
        check("%s, the card stops giving data: warning, cannot be read" % names[boot], got == want and not started, got)
    got = look({"ARM.hex": big, "ARM.bin": files["across a 64 KB border"][1]}, V2, at(lambda: setattr(m.sd, "fault", "read_error")))
    check("boot loader 2.0, the same with ARM.bin", got == READ_BIN and not started, got)
    real, count = m.sd.read_sector, [0]

    def once(n):                                                 # one sector not given, then given
        count[0] += 1
        return None if count[0] == 1 else real(n)
    got = look({"ARM.hex": big}, V1, at(lambda: setattr(m.sd, "read_sector", once)))
    m.sd.read_sector = real
    check("one read that fails and works at the next try: no warning", got == 0 and started and count[0] > 1, (got, count))

    def bent(n):                                                 # one sector with a wrong bit, the second time right
        count[0] += 1
        b = bytearray(real(n))
        b[100] ^= count[0] == 1
        return bytes(b)
    count[0] = 0
    got = look({"ARM.hex": big}, V1, at(lambda: setattr(m.sd, "read_sector", bent)))
    m.sd.read_sector = real
    check("one wrong bit on the way from the card, right at the second reading: no warning", got == 0 and started and count[0] > 100, (got, count))
    late = lambda: m.mem.write32(a("OSTime"), m.mem.read32(a("OSTime")) + 3100)   # noqa: E731
    dead = lambda: setattr(m.sd, "fault", "read_error")          # noqa: E731
    for boot, fn, what, want in ((V1, dead, "ARM.bin cannot be read", 0), (V2, late, "ARM.hex too slow", 0), (None, dead, "ARM.bin cannot be read", READ_BIN),
                                 (None, late, "ARM.bin too slow", NOT), (V1, lambda: m.click("back"), "Back during ARM.bin", LEFT)):
        got = look(own, boot, at(fn), second=True)
        check("%s, the second file, %s: %s" % (names[boot], what, {0: "no warning, it is not the one installed", LEFT: "ended"}.get(want, "warning")),
              got == want and bool(started) == (not want), (got, started))
    brick, blank = ["This is likely to BRICK"], ["the inverter: blank screen", "until a card with a good", "file is put in."]
    wrong, could = ["damaged, or not for this", "inverter."], ["This could BRICK the", "inverter.", "", "Boot loader not known."]
    differ = ["ARM.hex and ARM.bin on", "this card are not the same", "firmware. One of them may", "be damaged or from another", "version.", ""]
    never = brick + ["the inverter. A good card", "may NOT repair it.", "", "ARM.hex on this card is"] + wrong
    for boot, f, fn, want in ((V1, {"ARM.hex": X}, None, never), (V2, {"ARM.hex": X}, None, never),
                              (V2, {"ARM.bin": web}, None, brick + blank + ["ARM.bin on this card is"] + wrong),
                              (None, {"ARM.hex": X, "ARM.bin": img}, None, could + ["ARM.hex on this card is"] + wrong),
                              (None, {"ARM.hex": H, "ARM.bin": web}, None, could + ["ARM.bin on this card is"] + wrong),
                              (V1, {"ARM.hex": big}, dead, brick + blank + ["", "ARM.hex on this card", "cannot be read."]),
                              (V2, {"ARM.bin": files["across a 64 KB border"][1]}, dead, brick + blank + ["", "ARM.bin on this card", "cannot be read."]),
                              (V1, {"ARM.hex": H, "ARM.bin": other}, None, differ + ["This inverter uses ARM.hex"]),
                              (V2, {"ARM.hex": H, "ARM.bin": other}, None, differ + ["This inverter uses ARM.bin"]),
                              (None, {"ARM.hex": H, "ARM.bin": other}, None, differ + [""]),
                              (V1, {"ARM.hex": big}, late, ["The files on this card", "could not be checked.", "", "If they are damaged, the", "update can BRICK the", "inverter.", ""])):
        look(f, boot, at(fn) if fn else None)
        check("%s, the text of the warning: %s" % (names[boot], " ".join(want[-3:]).strip()), look.rows == want, look.rows)

    def mount():                                                 # what f_mount of another task does to an open file: a new volume id
        i = a("g_sdFatFs") + 6
        m.mem.write16(i, (m.mem.read16(i) + 1) & 0xFFFF)
    got = look({"ARM.hex": big}, V1, at(mount))
    check("another task mounts the card meanwhile: no warning", got == 0 and started, got)
    n0 = m.dsp.rx_frames
    got = look(own, V1, at(m.sd.eject))
    check("the card is pulled out meanwhile: warning, cannot be read, within 10 s", got == READ_HEX and not started and look.secs < 10, (got, look.secs))
    got = look(own, V1, at(lambda: m.mem.write32(a("OSTime"), m.mem.read32(a("OSTime")) + 3100)))
    check("a card too slow for the 30 s: warning, could not be checked", got == NOT and not started, got)
    got = look(own, V1, at(lambda: m.click("back")))
    check("Back during the check: ended, nothing is started, the Update menu again", got == LEFT and not started and look.secs < 3
          and m.mem.read16(a("g_menuTimeout")) == 6000, (got, look.secs))
    check("the Update menu works again", look(both) == 0 and bool(started), started)
    check("nothing was marked, no restart", m.eeprom.read(0x2000, 1)[0] == 0x55 and m.reboots == 0, m.reboots)


def updatewarn(image):
    update(image, warnings=True)


def small_firmware(tail=b""):
    """A firmware of 3 KB that only loops, for the cases in which the size does not matter: the files are read
    as a whole before an update (5 s for a full package, updatefile does that). tail: the last bytes (marker)"""
    b = bytearray(struct.pack("<II", 0x10008000, 0x18101) + b"\xfe\xe7" * 1500)   # every instruction: b .
    b[len(b) - len(tail):] = tail
    return {"ARM.hex": b"".join(hex_record(*r) for r in [(4, 0, b"\0\1")] + [(0, 0x8000 + o, bytes(b[o:o + 16])) for o in range(0, len(b), 16)]
                                + [(5, 0, bytes(b[7:3:-1])), (1, 0, b"")]), "ARM.bin": bytes(b)}


def update(image, warnings=False):
    ee, _, _ = base_eeprom(image)
    with open(image, "rb") as f:
        own_bin = f.read()
    with open(os.path.splitext(image)[0] + ".hex", "rb") as f:
        own_hex = f.read()
    FULL = {"ARM.hex": own_hex, "ARM.bin": own_bin}
    def sofar(ver):
        d = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "reference", "firmware_" + ver, "ES3000firmware")
        return {n: open(os.path.join(d, n), "rb").read() for n in ("ARM.hex", "ARM.bin")}
    V364 = small_firmware(sofar("V364")["ARM.bin"][-32:])         # "Sofar's" and "this package": by their last bytes
    OWN, OTHER = small_firmware(own_bin[-32:]), {"ARM.bin": V364["ARM.bin"]}
    BOOT1, BOOT2 = 0x5B677999, 0x632F017E
    DSP = {"DSPM.bin": bytes(range(256)) * 8, "DSPS.bin": bytes(range(255, -1, -1)) * 8}
    HOOKED = ("DspUpg_SendFile", "DspUpg_RxAnswer")

    def start(files, up):
        m = machine(image, ee, sd_image=firmware_card(files), sd_inserted=True)
        run(m, up)
        return m

    def to_menu(m, gap=0.3):
        """home screen -> Software Update, password 0715: the Update menu, its first line selected"""
        if not m.backlight:
            keys(m, "back")
        keys(m, "back,down,down,down,ok", gap)
        keys(m, "up,ok," + "up," * 8 + "ok,up,up,ok," + "up," * 6 + "ok", gap)

    waiting = []                                                 # an inverter on the Update menu that a case has left as it was

    def case(files, dsp="silent", versions=None, then="", secs=45, card="in", boot=BOOT2, up=12):
        """Start the update from the menu, then press the given keys. Returns what happened.
        card: "in" from the start, "late" = put in right before the last OK, "none".
        boot: CRC of the boot loader (None: unknown); warned = the warning page is up; up: seconds of running before the keys."""
        old = waiting.pop() if waiting and versions is None and card == "in" else None
        if old:                                                  # its next card
            m = old
            m.sd.eject()
            m.sd.insert(firmware_card(files))
            f = m.syms.addr("g_invStatus") + 0x46
            m.mem.write8(f, m.mem.read8(f) | 0x80)               # "no card" until it is looked for
            m.mem.write8(m.syms.addr("s_biBootDone"), 0)
            m.mem.write32(m.syms.addr("s_uf"), 0)
        else:
            m = machine(image, ee, sd_image=firmware_card(files), sd_inserted=card == "in")
        fake_boot(m, boot)
        if versions is not None:
            m.dsp.serial = versions
        r = {"marks": set(), "sent": 0, "restart": None, "early": False}
        write = m.eeprom.write

        def w(a, d):
            if len(d) == 1 and d[0] == 0xAA and a in (0x2000, 0x6000) and m.mem.read8(m.syms.addr("s_updNew")) == 0xAA:
                r["marks"].add(a)                                # (announced: CE_UpdMark_New)
            return write(a, d)
        m.eeprom.write = w
        hooks = {"silent": "DspUpg_RxAnswer", "good": "DspUpg_SendFile"}

        def hook(c):                                             # the answer 0 after 40 ms, so that the watchdog stays fed
            r["sent"] += 1
            c.r[0] = 0
            c.cycles += CCLK // 25
            return True
        for n in HOOKED:
            if m.syms.addr(n) in m.cpu.hooks:
                del m.cpu.hooks[m.syms.addr(n)]
            m.cpu.cache.pop(m.syms.addr(n), None)
        a = m.syms.addr(hooks[dsp])
        m.cpu.hooks[a] = hook
        m.cpu.cache.pop(a, None)
        if not old:
            run(m, up)
            to_menu(m)
        r["early"] = bool(m.reboots or r["marks"])
        if card == "late":
            m.sd.insert()
            m.mem.write8(m.syms.addr("g_stateFlags") + 0x13, 0)  # the firmware's own look at the card (every 10 s) is not due
            r["known"] = not (m.mem.read8(m.syms.addr("g_invStatus") + 0x46) & 0x80)
        m.click("ok")                                            # Update(This Inverter)
        settle(m, lambda: m.mem.read32(m.syms.addr("s_uf")) or m.mem.read16(m.syms.addr("g_menuTimeout")) == 30000 or m.reboots, 4)
        settle(m, lambda: r["sent"] or r["marks"] or m.reboots or m.mem.read16(m.syms.addr("g_menuTimeout")) == 30000,
               4 if len(files.get("ARM.hex", b"")) < 100000 else 9)   # the files are read (a full package: 5 s)
        r["asked"] = m.mem.read32(m.syms.addr("g_menu")) & ~1 == m.syms.addr("CE_UpdAsk_Ok") & ~1 and m.reboots == 0 and not r["marks"] and r["sent"] == 0
        r["warned"] = m.mem.read8(m.syms.addr("s_updWarn")) if m.mem.read16(m.syms.addr("g_menuTimeout")) == 30000 else 0
        for k in then.split(",") if then else ():
            keys(m, k)
        r["timeout"] = m.mem.read16(m.syms.addr("g_menuTimeout"))
        t = m.cpu.cycles
        while m.reboots == 0 and m.cpu.cycles - t < secs * CCLK:
            run(m, 0.5)
        r["restart"] = m.reboots
        r["mark"] = r["marks"] == {0x2000, 0x6000}
        m.eeprom.write = write
        if card == "in" and versions is None and not (m.reboots or r["marks"] or r["sent"] or r["early"]):
            on_menu = lambda: m.mem.read32(m.syms.addr("g_menu")) & ~1 == m.syms.addr("CE_Update_Start") & ~1   # noqa: E731
            for _ in range(2):
                if not on_menu():
                    keys(m, "back", 0.4)
            if on_menu():
                waiting[:] = [m]
        return r

    def same_version(r):
        return {k: r[k] for k in ("mark", "restart", "sent", "early", "asked")}
    if warnings:                                                 # group "updatewarn"
        _warnings(case, same_version, to_menu, start, V364, OWN, FULL, DSP, BOOT1, BOOT2)
        return
    r = case(OTHER)
    check("a vendor file, no DSP files: mark and restart without a key", r["mark"] and r["restart"] == 1 and not r["early"], same_version(r))
    r = case({**OTHER, **DSP}, secs=150)
    check("a vendor file, the DSPs never answer: mark and restart without a key", r["mark"] and r["restart"] == 1 and r["sent"] > 0, same_version(r))
    r = case({**OTHER, **DSP}, dsp="good")
    check("a vendor file with DSP files: the DSPs are updated, mark, restart", r["mark"] and r["restart"] == 1 and r["sent"] >= 2, same_version(r))
    r = case({**OWN, **DSP}, dsp="good", secs=20)
    dspv = own_bin[-32:].split(b"\0")[0].split(b"DSP_")[1]          # the DSP version this image wants (V364)
    check("this package, DSPs on %s (as the image wants): it asks, and nothing happens without a key" % dspv.decode(), r["asked"] and not r["marks"] and r["restart"] == 0 and r["sent"] == 0, same_version(r))
    r = case({**FULL, **DSP}, dsp="good", then="ok")             # the real package
    check("... OK (skip): no DSP update, mark, restart", r["asked"] and r["sent"] == 0 and r["mark"] and r["restart"] == 1, same_version(r))
    r = case({**OWN, **DSP}, dsp="good", then="down,ok")
    check("... Down, OK (force): the DSPs are updated, mark, restart", r["sent"] >= 2 and r["mark"] and r["restart"] == 1, same_version(r))
    r = case({**OWN, **DSP}, dsp="good", then="back", secs=20)
    check("... Back: nothing is started", not r["marks"] and r["restart"] == 0 and r["sent"] == 0, same_version(r))
    for v in (b"V340V340", b"V360V360", dspv + b"V360", b"V360" + dspv):   # V360V360: an update from CE 1.5
        r = case({**OWN, **DSP}, dsp="good", versions=v)
        check("this package, DSPs on %s / %s: no question, the DSPs are updated, mark, restart" % (v[:4].decode(), v[4:].decode()),
              r["sent"] >= 2 and r["mark"] and r["restart"] == 1 and not r["early"], same_version(r))
    r = case({**OWN, **DSP}, dsp="good", then="ok", card="late")
    check("the card put in right before OK (the firmware has not seen it yet): it asks all the same; OK (skip): no DSP update, mark, restart",
          not r["known"] and r["asked"] and r["sent"] == 0 and r["mark"] and r["restart"] == 1, {**same_version(r), "known": r["known"]})
    r = case({**OWN, **DSP}, dsp="good", card="none", secs=30)
    check("no card: nothing is started and nothing is marked", not r["marks"] and r["restart"] == 0 and r["sent"] == 0, same_version(r))
    r = case({"README.txt": b"nothing"}, secs=45, then="ok,down,ok")
    check("no ARM file on the card, Update anyway: no update mark, a restart", r["warned"] and not r["marks"] and r["restart"] == 1, same_version(r))
    for boot, name in ((BOOT1, "boot loader 1.0"), (BOOT2, "boot loader 2.0"), (None, "an unknown boot loader")):
        r = case({"ARM.bin": own_bin}, boot=boot, card="none", secs=20)
        check("no card, %s: no warning, nothing is marked" % name, r["warned"] == 0 and not r["marks"] and r["restart"] == 0, {**same_version(r), "warned": r["warned"]})


    # the end of an update: the mark 0x55 after 45 s of running (boot loader 2.0 leaves it to the application)
    marks = lambda m: (m.eeprom.read(0x2000, 1)[0], m.eeprom.read(0x6000, 1)[0])   # noqa: E731

    def opened(mark=0xAA, pin=1, boot_crc=0x632F017E):
        m = machine(image, put(ee, 0x2000, bytes([mark])))
        build = m._build

        def b(cycles):
            build(cycles)
            m.gpio.set_input(2, 11, pin)
        m._build = b
        fake_boot(m, boot_crc)
        b(m.cpu.cycles)
        return m
    def drawn(m, secs):
        """run; every text drawn on rows 0 and 1 meanwhile: (row, text, the update mark at that moment)"""
        out, draw = [], m.syms.addr("LCD_DrawText") & ~1

        def hook(c):
            if c.r[1] & 0xFF in (0, 1):
                s = bytes(m.mem.read8(c.r[2] + i) for i in range(30)).split(b"\0")[0].decode("latin-1").strip()
                out.append((c.r[1] & 0xFF, s, m.eeprom.read(0x2000, 1)[0]))
            return False
        m.cpu.hooks[draw] = hook
        m.cpu.cache.pop(draw, None)
        run(m, secs)
        del m.cpu.hooks[draw]
        m.cpu.cache.pop(draw, None)
        return out

    def no_countdown(seen):
        """the home screen was up (a state text on row 0) and row 1 never said 'Keep SD'"""
        return any(r == 0 and s for r, s, _ in seen) and not any(r == 1 and s.startswith("Keep SD") for r, s, _ in seen)

    def writes(m):
        log, write = [], m.eeprom.write
        m.eeprom.write = lambda a, d: (log.append((a, bytes(d))) if a in (0x2000, 0x6000) else None, write(a, d))[1]
        return log
    m = opened()
    log = writes(m)
    run(m, 10.5)
    row1 = _rows(m, lambda: run(m, 1)).get(1, "").strip()   # the screen is drawn at whole seconds: 11 s
    run(m, 30.5)
    early = marks(m), len(log)
    seen = [(s, mk) for r, s, mk in drawn(m, 7) if r == 1]      # every row-1 text from 42 s to 49 s, with the mark
    run(m, 1)
    gone = [x for x in seen if x[0] == ""]
    keep = [i for i, x in enumerate(seen) if x[0].startswith("Keep SD")]
    check("an open update from the card: still open after 42 s, ended after 50 s (55, both copies, each written once)",
          early == ((0xAA, 0xAA), 0) and log == [(0x2000, b"\x55"), (0x6000, b"\x55")] and m.reboots == 0, (early, log, m.reboots))
    check("... the home screen counts it down on row 1 (\"Keep SD card in: 34 s\" at 11 s); the line is cleared, only "
          "after the mark is 0x55, and the last row-1 text is blank",
          row1 in ("Keep SD card in: 34 s", "Keep SD card in: 35 s") and keep and gone and seen[-1][0] == ""
          and ("Keep SD card in: 1 s", 0xAA) in seen and max(keep) < seen.index(gone[0])
          and all(mk == 0x55 for s, mk in gone) and all(seen[i][1] == 0xAA for i in keep),
          (row1, seen[-5:]))
    for crc in (0xFFE9C95E, 0xE31D6B26):
        m = opened(boot_crc=crc)
        run(m, 42)
        early = marks(m)
        run(m, 8)
        check("... the same with the v2 build %08X (2.0)" % crc,
              early == (0xAA, 0xAA) and marks(m) == (0x55, 0x55) and m.reboots == 0, (early, marks(m), m.reboots))
    m = opened(0xA5)
    seen = drawn(m, 15)
    check("... over the serial port (mark A5): ended at once, a restart would make boot loader 2.0 erase the application; "
          "no countdown (home screen up)", marks(m) == (0x55, 0x55) and no_countdown(seen), (marks(m), seen[-4:]))
    m = opened(0x55)
    log = writes(m)
    seen = drawn(m, 15)
    run(m, 35)
    check("... no open update: the mark is not written, no countdown (home screen up)", log == [] and marks(m) == (0x55, 0x55)
          and no_countdown(seen), (log, marks(m), seen[-4:]))
    for crc, what in ((0x5B677999, "boot loader 1.0"), (None, "an unknown boot loader")):
        m = opened(boot_crc=crc)
        seen = drawn(m, 15)
        check("... with %s: ended at once, as Sofar's firmware does; no countdown (home screen up)" % what,
              marks(m) == (0x55, 0x55) and no_countdown(seen), (marks(m), seen[-4:]))
    m = opened()
    run(m, 12)
    m.reboot("test")
    run(m, 42)
    early = marks(m)
    run(m, 8)
    check("... a restart after 12 s: still open, the 45 s start again", early == (0xAA, 0xAA) and marks(m) == (0x55, 0x55), (early, marks(m)))
    m = opened()                                                 # Community Extras -> Reboot Device before the 45 s
    run(m, 5)
    if not m.backlight:
        keys(m, "back")
    keys(m, "back", 0.4)
    found = _go_line(m, "CE_MainMenu_OkExtras", 8)
    keys(m, "ok", 0.4)
    found = found and _go_line(m, "CE_Reboot_Ask", 12)
    keys(m, "ok", 0.4)
    early, t = marks(m), m.cpu.cycles
    m.click("ok")
    while m.reboots == 0 and m.cpu.cycles - t < 30 * CCLK:
        run(m, 0.25)
    secs = m.cpu.cycles / CCLK
    check("... Reboot Device before the 45 s: the update is ended, then the restart (nothing is installed again)",
          found and early == (0xAA, 0xAA) and m.reboots == 1 and secs < 44 and marks(m) == (0x55, 0x55), (found, early, m.reboots, round(secs), marks(m)))
    m = opened(pin=0)
    run(m, 42)
    early, r0 = marks(m), m.reboots
    run(m, 8)
    late = marks(m), m.reboots
    run(m, 20)
    check("... the DSPs dead (ready pin low): the update is ended before Sofar's 60 s restart comes",
          early == (0xAA, 0xAA) and r0 == 0 and late == ((0x55, 0x55), 0) and m.reboots >= 1, (early, r0, late, m.reboots))
    m = opened()
    run(m, 5)
    log, write = [], m.eeprom.write

    def w2(a, d):
        if a in (0x2000, 0x6000):
            log.append((a, d[0]))
            if len(log) == 1:                                    # an update starts right now: CE_UpdMark_New(0xAA)
                m.mem.write8(m.syms.addr("s_updNew"), 0xAA)
                m.mem.write8(m.syms.addr("s_updOpen"), 0)
        return write(a, d)
    m.eeprom.write = w2
    run(m, 50)
    check("... a new update that starts during the writes keeps its mark", marks(m) == (0xAA, 0xAA), (marks(m), log))
    m = opened()
    run(m, 5)
    m.mem.write8(m.syms.addr("s_updNew"), 0xAA)
    m.mem.write8(m.syms.addr("s_updOpen"), 0)
    run(m, 50)
    check("... a new update that started before the 45 s is not ended by them", marks(m) == (0xAA, 0xAA), marks(m))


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


def _rtc_at(m, hh, mm):
    """the clock chip (and with it the firmware's clock, read from it every minute) at hh:mm today, whatever the
    host's time: for tests that run past a minute's resync"""
    t = m.rtc.now()
    m.rtc.offset += (hh * 60 + mm) * 60 - (t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec)
    m.mem.write8(m.syms.addr("g_clockBcd") + 2, hh // 10 << 4 | hh % 10)
    m.mem.write8(m.syms.addr("g_clockBcd") + 1, mm // 10 << 4 | mm % 10)
    m.mem.write8(m.syms.addr("g_clockBcd"), 0)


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
    m.mem.write8(m.syms.addr("s_idleForReset"), 1)              # 0 A before an update or Reboot Device: the update
    _dr_trigger(m)                                               # flag is off for 20 s and more, the inverter idles
    took = _dr_wait(m, 3)
    m.mem.write8(m.syms.addr("s_idleForReset"), 0)
    check("daily restart: none while the battery current is brought to 0 A before an update or reboot (update flag off)",
          took is None and m.mem.read8(m.syms.addr("s_drState")) == 0, (took, m.mem.read8(m.syms.addr("s_drState"))))
    m.mem.write8(m.syms.addr("s_idleForReset"), 1)              # the same with a request open at its 40 s time-out
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 0)
    m.mem.write8(m.syms.addr("s_drCalls"), 158)
    m.mem.write8(m.syms.addr("s_drState"), 1)
    took = _dr_wait(m, 3)
    m.mem.write8(m.syms.addr("s_idleForReset"), 0)
    check("daily restart: no time-out restart either while the battery current is brought to 0 A",
          took is None and m.mem.read8(m.syms.addr("s_drState")) == 0, (took, m.mem.read8(m.syms.addr("s_drState"))))
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 1)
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

    # The update mark: "Start Update" (Task06) at any instruction of CE_UpdMark_Step (Task09) ending the 45 s of an
    # earlier update: the new mark (0xAA) stays, in RAM and in both EEPROM copies. Task06 does what
    # CE_UpdMark_New + arm_update.c do: s_updNew, s_updOpen = 0, then (after waiting for s_updBusy, where the image
    # has it) the flag and its writes. Not inside a critical section: Task06 cannot run there. This proves Step's side
    # (with s_updOpen cleared it starts no writes, or finishes and leaves the mark); New's wait loop itself is only
    # simulated here.
    m = _dr_setup(image, ee)
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 1)          # no daily restart in the middle (standby)
    run(m, 40)                                                   # past the 45 s since the start
    r0 = m.reboots
    a_step = m.syms.addr("CE_UpdMark_Step") & ~1
    has_busy = m.syms.addr("s_updBusy") is not None
    ends = sorted(x & ~1 for x in m.syms.code if (x & ~1) > a_step)    # the next function: the end of this one
    end = ends[0] if ends else a_step + 0x80
    pcs, k = [], a_step
    while k < end:
        pcs.append(k)
        k += 4 if m.mem.read16(k) >> 11 >= 0x1D else 2
    bad, hit = [], 0
    for k in pcs:
        m.eeprom.write(0x2000, b"\xaa")
        m.eeprom.write(0x6000, b"\xaa")
        for n, v in (("g_armUpdateFlag", 0xAA), ("s_updNew", 0), ("s_updOpen", 1)):
            m.mem.write8(m.syms.addr(n), v)
        st = {"done": False, "later": False}

        def task06(c, k=k, st=st):
            if st["done"] or c.basepri or c.primask:
                return False
            st["done"] = True
            m.mem.write8(m.syms.addr("s_updNew"), 0xAA)
            m.mem.write8(m.syms.addr("s_updOpen"), 0)
            if has_busy and m.mem.read8(m.syms.addr("s_updBusy")):
                st["later"] = True                               # the new code waits until Step is through
            else:
                m.mem.write8(m.syms.addr("g_armUpdateFlag"), 0xAA)
                m.eeprom.write(0x2000, b"\xaa")
                m.eeprom.write(0x6000, b"\xaa")
            return False
        prev = m.cpu.hooks.get(k)
        m.cpu.hooks[k] = (lambda c, f=task06, p=prev: f(c) or (p(c) if p else False))
        m.cpu.cache.pop(k, None)
        run(m, 1.2)
        if prev:
            m.cpu.hooks[k] = prev
        elif k in m.cpu.hooks:
            del m.cpu.hooks[k]
        m.cpu.cache.pop(k, None)
        if not st["done"]:
            continue
        hit += 1
        if st["later"]:
            if m.mem.read8(m.syms.addr("s_updBusy")):
                bad.append((hex(k), "busy"))
            m.mem.write8(m.syms.addr("g_armUpdateFlag"), 0xAA)
            m.eeprom.write(0x2000, b"\xaa")
            m.eeprom.write(0x6000, b"\xaa")
            run(m, 1.2)                                          # Step must not touch the mark again
        got = (m.mem.read8(m.syms.addr("g_armUpdateFlag")), m.eeprom.read(0x2000, 1)[0], m.eeprom.read(0x6000, 1)[0])
        if got != (0xAA, 0xAA, 0xAA):
            bad.append((hex(k), [hex(x) for x in got]))
    m.mem.write8(m.syms.addr("s_updNew"), 0)
    check("update mark: \"Start Update\" at any of the %d instructions of the 45 s end (%d reached): the new mark stays "
          "(RAM and both EEPROM copies)" % (len(pcs), hit), hit > 10 and not bad and m.reboots == r0, (bad[:6], m.reboots - r0))

    # Reboot Device while a task holds the EEPROM bus for good: it restarts anyway, without an EEPROM write (on the
    # device every one would wait for ever; the emulator's EEPROM shortcuts skip the bus lock, so they are watched)
    m = machine(image, ee)
    run(m, 20)
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 1)
    ev = m.mem.read32(m.syms.addr("g_mtx0"))
    free = m.mem.read16(ev + 2) & 0xFF == 0xFF
    calls, held = [], [False]
    for name in ("Eeprom_ReadRaw", "Eeprom_WritePage", "Eeprom_FillPage", "Eeprom_VerifyWrite"):
        a_ee = m.syms.addr(name) & ~1
        prev = m.cpu.hooks.get(a_ee)
        m.cpu.hooks[a_ee] = (lambda c, n=name, p=prev: (calls.append((n, m.mem.read8(m.syms.addr("OSPrioCur"))))
                                                        if held[0] else None, p(c) if p else False)[1])
        m.cpu.cache.pop(a_ee, None)
    _ro_to_home(m)
    _key(m, "back")
    found = _go_line(m, "CE_MainMenu_OkExtras", 8)
    _key(m, "ok")
    found = _go_line(m, "CE_Reboot_Ask", 12) and found
    _key(m, "ok")
    m.mem.write16(ev + 2, (m.mem.read16(ev + 2) & 0xFF00) | 1)   # taken, by priority 1 (no task: nobody gives it back)
    m.mem.write32(ev + 4, m.mem.read32(m.syms.addr("OSTCBPrioTbl") + 4 * 13))
    held[0] = True
    r0 = m.reboots
    _key(m, "ok")
    took = None
    for i in range(40):
        run(m, 1)
        if m.reboots > r0:
            took = i + 1
            break
    held[0] = False
    calls = [x for x in calls if x[1] <= 6]                      # the menu task's (6, or raised by a mutex); not the others' saves
    run(m, 20)
    why = ask(m, 3, 0x1288, 1)
    check("Reboot Device with the EEPROM bus held for good: restarts (Reboot Device, 0x1288 = 3) without an EEPROM write",
          found and free and took is not None and not calls and why[3:5] == b"\x00\x03", (found, free, took, calls[:4], why.hex()))

    # The bus taken by a task between the probe's post and the first save (EnergyStats_StampAll): on the device the
    # page write pends it for ever. The emulator's EEPROM shortcuts skip that pend, so while the bus is held they let
    # Sofar's own code run (its OSMutexPend with no time-out). The deadline, 10 s once the saves begin (40 TIMER3
    # calls, CE_ResetDeadline_Check), restarts the controller, "Last restart" Reboot Device (written by the check).
    # Checked by hand (2026-12-20): an image without the deadline (36680e6) never restarts here.
    m = machine(image, ee)
    run(m, 20)
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 1)
    ev = m.mem.read32(m.syms.addr("g_mtx0"))
    st = {"at": None, "armed": False}
    a_st = m.syms.addr("EnergyStats_StampAll") & ~1
    prev = m.cpu.hooks.get(a_st)

    def take_bus(c, prev=prev):
        if st["armed"] and st["at"] is None and m.mem.read8(m.syms.addr("OSPrioCur")) <= 6:   # the menu task's call
            # owner priority 1 (no task has it: nobody posts) with Task13's TCB; 1 is above every pender, so no
            # priority inheritance touches that TCB
            m.mem.write16(ev + 2, (m.mem.read16(ev + 2) & 0xFF00) | 1)
            m.mem.write32(ev + 4, m.mem.read32(m.syms.addr("OSTCBPrioTbl") + 4 * 13))
            st["at"] = m.cpu.cycles
        return prev(c) if prev else False
    m.cpu.hooks[a_st] = take_bus
    m.cpu.cache.pop(a_st, None)
    for name in ("Eeprom_ReadRaw", "Eeprom_WritePage", "Eeprom_FillPage", "Eeprom_VerifyWrite"):
        a_ee = m.syms.addr(name) & ~1
        p_ee = m.cpu.hooks.get(a_ee)
        if p_ee:                                                 # held: Sofar's code (it pends the bus); else the shortcut
            m.cpu.hooks[a_ee] = (lambda c, p=p_ee: False if st["at"] is not None else p(c))
            m.cpu.cache.pop(a_ee, None)
    _ro_to_home(m)
    _key(m, "back")
    found = _go_line(m, "CE_MainMenu_OkExtras", 8)
    _key(m, "ok")
    found = _go_line(m, "CE_Reboot_Ask", 12) and found
    _key(m, "ok")                                                # "Reboot Device?"
    r0 = m.reboots
    st["armed"] = True                                           # from the answer on, not during the navigation
    _key(m, "ok")                                                # yes
    took = None
    for i in range(160):                                         # 40 s in 0.25 s steps
        run(m, 0.25)
        if m.reboots > r0:
            took = m.cpu.cycles
            break
    if m.cpu.hooks.get(a_st) is take_bus:                       # a restart builds the hooks anew
        del m.cpu.hooks[a_st]
        m.cpu.cache.pop(a_st, None)
    after = (took - st["at"]) / CCLK if took is not None and st["at"] is not None else None
    run(m, 20)
    why = ask(m, 3, 0x1288, 1)
    # the restart comes ~1.45 s after the deadline: TIMER3 checks it every 0.25 s, then the watchdog runs out its
    # ~1 s time-out (no more feeds); the same offset made the 2 s final pend measure 3.45 s: 10 s -> ~11.45 s
    check("Reboot Device with the EEPROM bus taken right after the probe: deadline 10 s (restart counted 11..12 s; "
          "Reboot Device, 0x1288 = 3)",
          found and after is not None and 11.0 <= after <= 12.0 and why[3:5] == b"\x00\x03", (found, after, why.hex()))

    # The link to the DSPs held for good when Reboot Device begins: ILink_Exchange (bringing the battery to 0 A)
    # pends it with no time-out. The first deadline, 45 s from the start, restarts the controller anyway.
    # Checked by hand (2026-12-20): an image whose deadline is set after the battery wait restarts only after
    # ~60 s, through Sofar's DSP-link watchdog (0x1288 = 6, "DSP link").
    m = machine(image, ee)
    run(m, 20)
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 1)
    _ro_to_home(m)
    _key(m, "back")
    found = _go_line(m, "CE_MainMenu_OkExtras", 8)
    _key(m, "ok")
    found = _go_line(m, "CE_Reboot_Ask", 12) and found
    _key(m, "ok")                                                # "Reboot Device?"
    ev = m.mem.read32(m.syms.addr("g_mtxInternalLink"))
    for i in range(40):                                          # free (owner byte 0xFF): no task is in a frame
        if m.mem.read16(ev + 2) & 0xFF == 0xFF:
            break
        run(m, 0.005)
    m.mem.write16(ev + 2, (m.mem.read16(ev + 2) & 0xFF00) | 1)   # owner priority 1 (nobody posts) with Task13's TCB,
    m.mem.write32(ev + 4, m.mem.read32(m.syms.addr("OSTCBPrioTbl") + 4 * 13))   # as for the EEPROM bus above
    r0, t0 = m.reboots, m.cpu.cycles
    _key(m, "ok")                                                # yes
    took = None
    for i in range(280):                                         # 70 s in 0.25 s steps
        run(m, 0.25)
        if m.reboots > r0:
            took = (m.cpu.cycles - t0) / CCLK
            break
    run(m, 20)
    why = ask(m, 3, 0x1288, 1)
    check("Reboot Device with the link to the DSPs held for good: the 45 s deadline restarts it (counted 45..48 s; "
          "Reboot Device, 0x1288 = 3)",
          found and took is not None and 45.0 <= took <= 48.0 and why[3:5] == b"\x00\x03", (found, took, why.hex()))

    # A start before the battery has reported: Sofar's rule "force charge at SOC <= 15 % or under 46.6 V" read SOC 0
    # and 0 V, switched force charge on until its next pass (up to a minute), and every Passive command was BUSY.
    def fc(m):
        return (m.mem.read8(m.syms.addr("g_sysFlags") + 2) >> 5) & 1        # g_sysFlags.b2.forcedCharge
    ee0, m0, _ = base_eeprom(image)
    pas = put(ee0, 0x3E, bytes([3]))                                       # work mode Passive, stored
    table = m0.dsp.params[0x3B]     # the DSPs' battery table as the set-up wrote it (PYLON): the stub starts with an
                                    # empty one, which would make the battery type 0 until the battery talks
    m = machine(image, pas)
    m.dsp.params[0x3B] = table
    m.battery.online = False                                               # the battery has not checked in yet
    busy, flag = [], 0
    for s in range(5, 91, 5):
        if s == 30:
            m.battery.online = True
        run(m, 5)
        r = passive(m, 0x42, 0x103 if s % 10 else 0x101, 0)                # AUTO and discharge 0 W in turn
        flag |= m.mem.read8(m.syms.addr("g_sysFlags") + 2) & 0x60          # forcedCharge, dischargeBlocked
        if r is None or r[1] != 0:
            busy.append((s, r))
    check("start in Passive, the battery silent for 30 s: no force charge, discharging not blocked, every AUTO and "
          "discharge command accepted", not busy and not flag, (busy, flag))
    m = machine(image, pas)
    m.dsp.params[0x3B] = table
    m.battery.online = False
    run(m, 100)
    early = fc(m)
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 1)                     # keep Sofar's daily restart out of it
    run(m, 150)
    check("... a battery that stays silent: after 2 minutes Sofar's rule runs as before (force charge)",
          early == 0 and fc(m) == 1, (early, fc(m)))
    m = machine(image, pas)
    m.dsp.params[0x3B] = table
    m.battery.soc = 10.0                                                   # really low
    run(m, 90)
    r = passive(m, 0x42, 0x103, 0)
    check("... a battery that reports SOC 10 %: force charge as before (Passive commands BUSY)",
          fc(m) == 1 and r is not None and r[1] == 3, (fc(m), r))

    # Module Details reads the Wi-Fi module: the daily restart waits for the end of the read (AT+ENTM)
    m = _dr_setup(image, ee)
    m.set_wifi("pass")
    run(m, 10)
    found = _extras(m, "CE_WifiMenu_Open") and _go_line(m, "CE_Wifi_Show", 3)
    _key(m, "ok")
    run(m, 1)
    busy = sv(m, "s_wfStep") != 0 or sv(m, "s_wfReq") != 0
    _rtc_at(m, 12, 18)                                           # the second decision too away from 00:00..00:04
    _dr_trigger(m)                                               # held now: decided again 150 s later
    took = _dr_wait(m, 200)
    sent = list(m.wifi.at_log)
    check("daily restart during a Wi-Fi Module read: not during the read (the next decision), the module is left in normal mode",
          found and busy and took is not None and took > 100 and sent and sent[-1] == "AT+ENTM" and m.wifi.mode == "pass",
          (found, busy, took, sent[-3:], m.wifi.mode))
    # ... but not for good: a read asked for that never runs (Task10 does not take it) holds it 10 s at most
    m = _dr_setup(image, ee)
    task10 = m.syms.addr("CE_Wifi_Task10") & ~1

    def no_read(c):
        c.r[0] = 0                                               # "this turn is not the read's"
        return True
    m.cpu.hooks[task10] = no_read
    m.cpu.cache.pop(task10, None)
    found = _extras(m, "CE_WifiMenu_Open") and _go_line(m, "CE_Wifi_Show", 3)
    _key(m, "ok")
    req = sv(m, "s_wfReq")
    _rtc_at(m, 12, 18)
    _dr_trigger(m)
    took = _dr_wait(m, 200)
    check("... a read that never makes progress does not hold it for good (restart at the next decision, 150 s)",
          found and req == 1 and took is not None and took > 100, (found, req, took))

    # Sofar's daily restart puts the update mark back to 0x55 (DailyRestart_SaveFlags): not once an update has begun
    m = _dr_setup(image, ee)
    m.eeprom.write(0x2000, b"\xAA")
    m.eeprom.write(0x6000, b"\xAA")
    m.mem.write8(m.syms.addr("s_updNew"), 0xAA)                 # "Start Update" has just written its mark
    log, write = [], m.eeprom.write
    m.eeprom.write = lambda a, d: (log.append((a, bytes(d))) if a in (0x2000, 0x6000) else None, write(a, d))[1]
    _dr_trigger(m)
    took = _dr_wait(m, 10)
    check("daily restart right after \"Start Update\" wrote its mark: the mark stays 0xAA (no 0x55 written)",
          took is not None and not any(d == b"\x55" for a, d in log), (took, log))


# ---------------------------------------------------------------------------------- timing
DSPCMD_STANDBY, DSPCMD_DISCHARGE, DSPCMD_CHARGE = 1, 2, 3         # include/me3k_enums.h


def _sym(m, s):
    return m.syms.addr(s)


def _key(m, k, n=1):
    for _ in range(n):
        m.click(k)
        run(m, 0.5)


def _ok_fn(m):
    """the OK handler of the selected menu line (MenuLine_t: ok first, 20 bytes)"""
    return m.mem.read32(_sym(m, "g_menu") + 20 * m.mem.read8(_sym(m, "g_menuSel"))) & ~1


def _back_fn(m):
    """the Back handler of the selected menu line"""
    return m.mem.read32(_sym(m, "g_menu") + 20 * m.mem.read8(_sym(m, "g_menuSel")) + 4) & ~1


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
    """the six Timing values of windows 1 and 2 (start, end, power), ON/OFF bits, work mode, type bits,
    window 3 (start, end, power)"""
    return ([m.mem.read16(_sym(m, "g_timingCfg") + 6 * i) for i in range(6)], m.mem.read8(_sym(m, "s_tmOn")),
            m.mem.read8(_sym(m, "g_storageMode")), m.mem.read8(_sym(m, "s_tmType")),
            [m.mem.read16(_sym(m, "s_tm3") + 2 * i) for i in range(3)])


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
    check("Timing: the windows of an earlier version carry over: 1 Charge and 2 Discharge, both ON; 3 Discharge, OFF",
          _tm(m)[1] == 3 and _tm(m)[3] == 6 and _tm(m)[4] == [0, 0, 0], _tm(m))
    _key(m, "ok")                                                # window 1
    _key(m, "down")
    _tm_value(m, [0, 5, 3, 0])                                   # Start 05:30
    _key(m, "down")
    _tm_value(m, [1, 4, 5, 9])                                   # End 14:59
    _key(m, "down")
    _tm_value(m, [1, 2, 3, 4])                                   # Power 1234
    check("Timing: values are only edited, not stored, before Save", _tm(m)[0][0] == 0x1030
          and m.mem.read16(_sym(m, "s_tmEdit")) == 0x0530, _tm(m))
    _key(m, "up", 3)
    _key(m, "ok", 3)                                             # Window: Charge -> Discharge -> Auto -> OFF
    _tm_save(m)                                                  # refused: window 2 is 10:30 - 10:30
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
    want = ([0x0530, 0x1459, 1234, 0x1500, 0x1945, 2500], 2, 2, 7, [0, 0, 0])   # window 1 OFF (last Discharge)
    check("Timing: Save stores both windows and activates Timing mode", _tm(m) == want and _screen(m) == menu, _tm(m))
    _key(m, "ok")                                                # window 2 (the overview stays on it)
    _key(m, "ok")                                                # Window: Discharge -> OFF ...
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
    # window 3: Charge, 21:00 - 22:00, 500 W
    _key(m, "down")
    _key(m, "ok")
    _key(m, "ok")                                                # Window: OFF -> Charge
    _key(m, "down")
    _tm_value(m, [2, 1, 0, 0])
    _key(m, "down")
    _tm_value(m, [2, 2, 0, 0])
    _key(m, "down")
    _tm_value(m, [0, 5, 0, 0])
    _tm_save(m)
    want = (want[0], 6, 2, 3, [0x2100, 0x2200, 500])
    check("Timing: window 3 switched ON as a charge window and saved", _tm(m) == want and _screen(m) == menu, _tm(m))
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        e = f.read()
    check("Timing: EEPROM has windows 1 and 2, the ON/OFF and type record (0x3E40) and window 3 (0x3E80) in both copies",
          e[0x2010:0x201C] == e[0x6010:0x601C] == struct.pack("<6H", *want[0])
          and e[0x3E40:0x3E48] == e[0x7E40:0x7E48] == bytes([0x43, 0x45, 2, 0x36, 0x0B, 0x41, 0, 0x38])
          and e[0x3E80:0x3E88] == e[0x7E80:0x7E88] == bytes([0x43, 0x45, 0x21, 0, 0x22, 0, 0x01, 0xF4]),
          (e[0x2010:0x201C].hex(), e[0x3E40:0x3E48].hex(), e[0x3E80:0x3E88].hex()))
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
    # window 3 to Auto with the keys: Power shows "--", OK on it does nothing, Save stores byte 6 (Auto) and the
    # window OFF in the old fields (a version without Auto keeps it OFF)
    m.mem.write8(_sym(m, "g_dailyRestartDone"), 1)
    _tm_open(m)
    if _screen(m) != menu:
        _key(m, "ok")
    _key(m, "down", 2)                                           # window 3
    _key(m, "ok")
    _key(m, "ok")                                                # Window: Charge -> Discharge
    rows = _rows(m, lambda: _key(m, "ok"))                       # -> Auto: the window is drawn again
    _key(m, "down", 3)                                           # Power
    pw = m.mem.read16(_sym(m, "s_tmEdit") + 2 * (2 * 3 + 2))
    _key(m, "ok")
    still = m.mem.read8(_sym(m, "s_tmDigit")), _screen(m) == win, m.mem.read8(_sym(m, "g_menuSel"))
    _tm_save(m)
    e = _ee_now(m)
    check("Timing: window 3 set to Auto with the keys: Power shows \"--\", OK on it opens no editor, Save stores Auto "
          "(type bit 6, ON) and byte 6 = 0xA4 with the window OFF in the record (both copies), the power kept",
          any(v.rstrip().endswith("--") for v in rows.values()) and still == (0xFF, True, 3)
          and _tm(m)[1] & 4 and _tm(m)[3] & 0x40 and _tm(m)[4][2] == pw == 500
          and e[0x3E40:0x3E48] == e[0x7E40:0x7E48] and e[0x3E42] & 4 == 0 and e[0x3E46] == 0xA4,
          (rows, still, _tm(m), pw, e[0x3E40:0x3E48].hex()))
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
    # types: window 2 as a second charge window; window 3 alone as a discharge window
    m.mem.write8(_sym(m, "s_tmOn"), 3)
    m.mem.write8(_sym(m, "s_tmType"), 4)
    run(m, 65)
    two = m.mem.read8(_sym(m, "g_dspCmdMode")), m.mem.read16(_sym(m, "g_dspChargePowerW"))
    for i, v in enumerate((0x0000, 0x2359, 700)):
        m.mem.write16(_sym(m, "s_tm3") + 2 * i, v)
    m.mem.write8(_sym(m, "s_tmOn"), 4)
    m.mem.write8(_sym(m, "s_tmType"), 6)
    run(m, 65)
    three = m.mem.read8(_sym(m, "g_dspCmdMode")), m.mem.read16(_sym(m, "g_dspDischargePowerW"))
    check("Timing: window 2 set to Charge: the DSPs are told to charge with its power (800 W)", two == (DSPCMD_CHARGE, 800), two)
    check("Timing: window 3 alone, Discharge: the DSPs are told to discharge with its power (700 W)", three == (DSPCMD_DISCHARGE, 700), three)
    # window 3 Auto (type bit 6), right after the discharge window: Auto, no power left over
    m.mem.write8(_sym(m, "s_tmType"), 0x46)
    run(m, 65)
    aut = (m.mem.read8(_sym(m, "g_dspCmdMode")), m.mem.read16(_sym(m, "g_dspChargePowerW")),
           m.mem.read16(_sym(m, "g_dspDischargePowerW")))
    check("Timing: window 3 Auto after it discharged: the DSPs are told Auto, both powers 0", aut == (DSPCMD_AUTO, 0, 0), aut)
    for i, v in enumerate((0, 0, 0)):
        m.mem.write16(_sym(m, "s_tm3") + 2 * i, v)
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
    # Modbus, the Community Edition's Timing registers 0x1282..0x1287 (windows 1 06:00-15:00 ON, 2 OFF)
    def wr_tm(on, types, s3, e3, p3, apply=1):
        return raw(m, struct.pack(">BBHHB6H", a, 0x10, 0x1282, 6, 12, on, types, s3, e3, p3, apply))[1:3]
    r1 = wr_tm(5, 6, 0x0E00, 0x1000, 900)                        # window 3 14:00 - 16:00 overlaps window 1
    after1 = ask(m, 3, 0x1282, 5)
    r2 = wr_tm(5, 6, 0x1200, 0x1400, 900)                        # 18:00 - 20:00 does not
    after2 = ask(m, 3, 0x1282, 5)
    r3 = wr(0x1284, 0x1800)                                      # 24:00
    r4 = wr(0x1287, 2)
    check("Timing: CE registers, window 3 overlapping window 1: refused (exception 3), nothing changes",
          r1 == b"\x90\x03" and after1[3:5] == b"\x00\x01", (r1.hex(), after1.hex()))
    check("Timing: CE registers, window 3 18:00 - 20:00 ON: accepted, read back", r2[:1] == b"\x10"
          and after2[3:13] == struct.pack(">5H", 5, 6, 0x1200, 0x1400, 900) and _tm(m)[4] == [0x1800, 0x2000, 900],
          (r2.hex(), after2.hex(), _tm(m)))
    check("Timing: CE registers, a time 24:00 and apply 2: exception 3", r3 == r4 == b"\x90\x03", (r3.hex(), r4.hex()))
    # window 3 Auto over Modbus (0x1283 bit 6): read back; the record keeps it OFF for older versions (byte 6 = 0xA4);
    # a write of 0..7 clears Auto; Auto on a window that is OFF is dropped
    r5 = wr_tm(5, 0x46, 0x1200, 0x1400, 900)
    rb5 = ask(m, 3, 0x1282, 2)
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        e = f.read()
    r6 = wr_tm(5, 6, 0x1200, 0x1400, 900)
    rb6 = ask(m, 3, 0x1283, 1)
    r7 = wr_tm(1, 0x46, 0x1200, 0x1400, 900)
    rb7 = ask(m, 3, 0x1282, 2)
    check("Timing: CE registers, window 3 Auto: read back as 0x46, saved as OFF with byte 6 = 0xA4 (both copies); "
          "types 6 clear Auto; Auto on a window that is OFF is dropped",
          r5[:1] == r6[:1] == r7[:1] == b"\x10" and rb5[3:7] == struct.pack(">2H", 5, 0x46)
          and e[0x3E40:0x3E48] == e[0x7E40:0x7E48] == bytes([0x43, 0x45, 1, 0x36, 0x06, 0x3C, 0xA4, 0x37])
          and rb6[3:5] == b"\x00\x06" and rb7[3:7] == struct.pack(">2H", 1, 6),
          (r5.hex(), rb5.hex(), e[0x3E40:0x3E48].hex(), rb6.hex(), r7.hex(), rb7.hex()))
    check("Timing: no unexpected restart", m.reboots == 1, m.reboots)
    # written values expire after 60 s without apply: a late apply is refused and takes nothing; an exception drops
    # what was written before it (state here: window 1 06:00-15:00 ON, window 3 18:00-20:00 OFF)
    r8 = wr(0x1284, 0x1000)
    run(m, 62)
    r9 = wr(0x1287, 1)
    late = _tm(m)[4][0]
    r10 = wr(0x1284, 0x1000)
    r11 = wr(0x1287, 1)
    soon = _tm(m)[4][0]
    check("Timing: CE registers, an apply 62 s after the last write: refused (exception 3), nothing taken; "
          "written and applied at once: taken", r8[:1] == r10[:1] == r11[:1] == b"\x10" and r9 == b"\x90\x03"
          and late == 0x1800 and soon == 0x1600, (r8.hex(), r9.hex(), hex(late), r10.hex(), r11.hex(), hex(soon)))
    r12 = wr(0x1284, 0x1200)                                     # staged
    r13 = wr(0x1285, 0x1800)                                     # 24:00: refused, drops the staged start too
    r14 = wr(0x1287, 1)
    check("Timing: CE registers, a value refused: what was written before it is dropped (apply takes nothing)",
          r12[:1] == r14[:1] == b"\x10" and r13 == b"\x90\x03" and _tm(m)[4][0] == 0x1600, (r12.hex(), r13.hex(), r14.hex(), _tm(m)[4]))
    # a window that is ON with start = end: refused like an overlap (the menu's Save refuses it too)
    r15 = wr_tm(4, 6, 0x0000, 0x0000, 900)                       # window 3 alone, 00:00 - 00:00
    on15 = _tm(m)[1]
    for reg, val in ((0x1201, 0x0600), (0x1202, 0x0600)):        # Sofar's registers: window 1 06:00 - 06:00
        wr(reg, val)
    m.mem.write8(_sym(m, "s_tmOn"), 1)
    r16 = wr(0x1200, 2)
    check("Timing: a window ON with start = end: refused (exception 3) by the CE apply and by Sofar's 0x1200 = 2, "
          "nothing changes", r15 == r16 == b"\x90\x03" and on15 == 1, (r15.hex(), r16.hex(), on15))
    # an earlier version's ON/OFF record (CE 1.4 / 1.5: window 1 OFF, window 2 ON) carries over
    rec = bytes([0x43, 0x45, 2, 0x36, 0, 0, 0, 0x38])
    ee2 = bytearray(ee)
    ee2[0x3E40:0x3E48] = ee2[0x7E40:0x7E48] = rec
    m2 = machine(image, bytes(ee2))
    run(m2, 20)
    check("Timing: the record of CE 1.5 (window 1 OFF, 2 ON) carries over: types Charge, Discharge, Discharge, window 3 OFF",
          _tm(m2)[1] == 2 and _tm(m2)[3] == 6 and _tm(m2)[4] == [0, 0, 0], _tm(m2))
    # the record with window 3 Auto (as saved above) is read back as Auto, ON; a byte 6 without the 0xA0 tag is no Auto
    got = []
    for b6 in (0xA4, 0x5C):
        ee2[0x3E40:0x3E48] = ee2[0x7E40:0x7E48] = bytes([0x43, 0x45, 1, 0x36, 0x06, 0x3C, b6, 0x37])
        m3 = machine(image, bytes(ee2))
        run(m3, 20)
        got.append((_tm(m3)[1], _tm(m3)[3]))
    check("Timing: a saved Auto window 3 loads as Auto and ON; byte 6 without the tag loads no Auto",
          got == [(5, 0x46), (1, 6)], got)
    _tm_modbus(image, ee)
    _shared_data(image, ee)


def _tm_modbus(image, ee):
    """Windows 1 and 2 over Modbus: 0x1201..0x1206 are kept apart until 0x1200 = 2 takes them; what was not written
    stays as saved. Before, they were built from the digits of Sofar's editor: 0 after a start, old after a save in
    the menu, so work mode 2 alone overwrote the saved windows. RAM and both EEPROM copies are compared."""
    saved = [0x0530, 0x1459, 1234, 0x1500, 0x1945, 2500]

    def start(on=3, mirror=None):
        """a start with the windows as saved, ON bits, window 3 21:00 - 22:00, 500 W"""
        e = bytearray(ee)
        e[0x2010:0x201C] = struct.pack("<6H", *saved)
        e[0x6010:0x601C] = struct.pack("<6H", *(mirror or saved))
        r4 = 6 | (on & 4) << 1
        e[0x3E40:0x3E48] = e[0x7E40:0x7E48] = bytes([0x43, 0x45, on & 3, 0x36, r4, 0x36 + r4, 0, 0x36 + (on & 3)])
        e[0x3E80:0x3E88] = e[0x7E80:0x7E88] = bytes([0x43, 0x45, 0x21, 0, 0x22, 0, 0x01, 0xF4])
        m = machine(image, bytes(e))
        run(m, 20)
        m.mem.write8(_sym(m, "g_dailyRestartDone"), 1)
        return m

    def wr(m, reg, *vals):
        return raw(m, struct.pack(">BBHHB%dH" % len(vals), m.mem.read8(_sym(m, "g_modbusAddr")), 0x10, reg, len(vals),
                                  2 * len(vals), *vals))[1:3]

    def state(m):
        """(work mode, windows 1 and 2 in RAM, the same in both EEPROM copies)"""
        run(m, 2)                                                # Task08 takes the command within a second
        e, t = _ee_now(m), _tm(m)
        return t[2], t[0], e[0x2010:0x201C] == e[0x6010:0x601C] == struct.pack("<6H", *t[0])

    def home(m):
        """overview -> Work Mode Set -> Enter Setting -> menu -> home (one Back more opens the menu again)"""
        for _ in range(4):
            _key(m, "back")
        run(m, 2)
        return _ro_at_home(m)

    def pend(m):
        a = m.syms.addr("s_tmPendSet")
        return m.mem.read8(a) if a else None                     # None: an image before this fix
    ok, bad = b"\x10\x12", b"\x90\x03"

    m = start(4)
    r, st = wr(m, 0x1200, 2), state(m)
    check("Timing over Modbus: work mode 2 alone after a start, only window 3 ON: windows 1 and 2 stay as saved",
          r == ok and st == (2, saved, True) and _tm(m)[1] == 4, (r.hex(), st, _tm(m)[1]))
    m = start(mirror=saved[:5] + [100])
    r, st = wr(m, 0x1200, 2), state(m)
    check("... with windows 1 and 2 ON: accepted, the saved windows; a wrong second EEPROM copy is repaired",
          r == ok and st == (2, saved, True), (r.hex(), st))
    m = start()
    r, st0 = wr(m, 0x1201, 0x0600), state(m)
    r2, st = wr(m, 0x1200, 2), state(m)
    check("... only 0x1201 written after a start: nothing changes before 0x1200 = 2, then the other five stay as saved",
          r == r2 == ok and st0 == (0, saved, True) and st == (2, [0x0600] + saved[1:], True), (r.hex(), st0, r2.hex(), st))

    # six different values, one by one, then others in one request with the work mode first
    for reg, v in zip(range(0x1201, 0x1207), (0x010B, 0x0C22, 0x0D21, 0x1738, 1111, 2222)):
        wr(m, reg, v)
    r, st = wr(m, 0x1200, 2), state(m)
    check("... all six one by one: each in its place", r == ok and st == (2, [0x0111, 0x1234, 1111, 0x1333, 0x2356, 2222], True),
          (r.hex(), st))
    r, st = wr(m, 0x1200, 2, 0x020C, 0x0A1E, 0x0B1F, 0x1423, 333, 444), state(m)
    now = [0x0212, 0x1030, 333, 0x1131, 0x2035, 444]
    rb = ask(m, 3, 0x1201, 6)
    check("... 0x1200..0x1206 in one request: each in its place, read back", r == ok and st == (2, now, True)
          and rb[3:15] == struct.pack(">6H", 0x020C, 0x0A1E, 0x0B1F, 0x1423, 333, 444), (r.hex(), st, rb.hex()))
    wr(m, 0x1200, 0)
    run(m, 2)
    r, st = wr(m, 0x1200, 2, 0x0300, 0x0C00, 0x0A00, 0x0E00, 555, 666), state(m)
    p = pend(m)
    check("... in one request, the new windows overlapping: OK, but Task08 refuses them: mode and windows stay, the values are kept",
          r == ok and st == (0, now, True) and p == 0x3F, (r.hex(), st, p))
    r = wr(m, 0x1200, 2, 0x020C, 0x0A1E, 0x0B1F, 0x1423, 333, 444)
    r1 = wr(m, 0x1201, 0x0100, 0x0200, 0x0300, 0x0400, 700, 800)
    r2, st = wr(m, 0x1200, 2), state(m)
    now = [0x0100, 0x0200, 700, 0x0300, 0x0400, 800]
    check("... the next one-request write is refused at the work mode; the values first, then the mode: taken",
          r == bad and r1 == r2 == ok and st == (2, now, True), (r.hex(), r1.hex(), r2.hex(), st))
    # selected again: no EEPROM write; the checks run in the OS critical section
    ew, wrote, bp = m.eeprom.write, [], []
    m.eeprom.write = lambda a, d: (wrote.append(a) if a & 0x3FFF in range(0x2010, 0x201C) else None, ew(a, d))[1]
    k = _sym(m, "CE_Timing_WindowsOk") & ~1
    prev0 = m.cpu.hooks.get(k)
    m.cpu.hooks[k] = lambda c: (bp.append(c.basepri), prev0(c) if prev0 else False)[1]
    r, st = wr(m, 0x1200, 2), state(m)
    check("... work mode 2 again: no EEPROM write; every check with the other tasks kept out (BASEPRI)",
          r == ok and st == (2, now, True) and not wrote and len(bp) >= 3 and all(bp), (r.hex(), st, wrote, bp))
    # the same over the Wi-Fi port (Task10), with Updates by Wi-Fi on (off: refused, group wifi)
    m.mem.write8(_sym(m, "s_wfUpd"), 1)
    for reg, v in ((0x1201, 0x0132), (0x1200, 2)):
        q = struct.pack(">BBHHBH", m.mem.read8(_sym(m, "g_modbusAddr")), 0x10, reg, 1, 2, v)
        m.uart[0].feed(q + crc(q))
        run(m, 3)
    st = state(m)
    check("... over the Wi-Fi port: 0x1201, then the work mode: taken, the others stay", st == (2, [0x0150] + now[1:], True), st)

    # window 3, the types and ON/OFF are not touched; window 3 counts in the check
    m = start(7)
    m.mem.write8(_sym(m, "s_tmType"), 0x46)                      # window 3 Auto
    before, e0 = _tm(m), _ee_now(m)
    r, r1, st = wr(m, 0x1201, 0x0600), wr(m, 0x1200, 2), state(m)
    after, e1 = _tm(m), _ee_now(m)
    want = [0x0600] + saved[1:]
    check("... window 3, the types and ON/OFF stay as they are (RAM and EEPROM)", r == r1 == ok and st == (2, want, True)
          and before[1] == 7 and before[1:2] + before[3:] == after[1:2] + after[3:]
          and all(e0[a:a + 8] == e1[a:a + 8] for a in (0x3E40, 0x7E40, 0x3E80, 0x7E80)), (r.hex(), r1.hex(), st, before, after))
    r, r1, st = wr(m, 0x1204, 0x151E), wr(m, 0x1200, 2), state(m)
    check("... window 2 to 21:30, into window 3 (21:00): refused (exception 3), nothing changes",
          r == ok and r1 == bad and st == (2, want, True), (r.hex(), r1.hex(), st))

    # refused values
    m = start()
    got = [wr(m, reg, v) for reg, v in ((0x1201, 0x1800), (0x1202, 0xA000), (0x1203, 0x003C), (0x1205, 0x8000), (0x1206, 3001))]
    r, st = wr(m, 0x1200, 2), state(m)
    check("... 24:00, 0xA000, 00:60, 0x8000 W, 3001 W: exception 3, none of it is taken",
          got == [bad] * 5 and r == ok and st == (2, saved, True), ([x.hex() for x in got], r.hex(), st))
    wr(m, 0x1200, 0)
    r = wr(m, 0x1203, 0x0E00)                                    # 14:00, inside window 1
    r1, st = wr(m, 0x1200, 2), state(m)
    r2 = wr(m, 0x1203, 0x0F1E, 0x1900)                           # 15:30 is kept, 25:00 refused
    r3, st3 = wr(m, 0x1200, 2), state(m)
    want = saved[:3] + [0x1530] + saved[4:]
    check("... overlapping: refused (exception 3), nothing changes; corrected in one value and tried again: taken "
          "(a value before a refused one in the same request counts)", r == ok and r1 == r2 == bad and st == (0, saved, True)
          and r3 == ok and st3 == (2, want, True), (r.hex(), r1.hex(), st, r2.hex(), r3.hex(), st3))

    # the menu: an edit saved while Timing is the work mode; old Modbus values are not applied by it
    m = start()
    _tm_open(m)
    _key(m, "ok")                                                # window 1
    _key(m, "down")
    _tm_value(m, [0, 6, 0, 0])
    locked = wr(m, 0x1201, 0x0700)
    _tm_save(m)
    at_home = home(m)
    want = [0x0600] + saved[1:]
    st = state(m)
    r = wr(m, 0x1200, 0)
    st0 = state(m)
    r1 = wr(m, 0x1200, 2)
    st2 = state(m)
    check("... an edit saved in the menu while Timing is the work mode, then mode 0 and 2 over Modbus: the edit stays "
          "(0x1201 with the menu open: exception 7)", locked == b"\x90\x07" and st == st2 == (2, want, True)
          and at_home and r == r1 == ok and st0 == (0, want, True), (locked.hex(), at_home, r.hex(), r1.hex(), st, st0, st2))
    r = wr(m, 0x1200, 0)
    r1 = wr(m, 0x1201, 0x0700)                                   # written, never activated
    st0, p = state(m), pend(m)
    opened = _tm_open(m) and _screen(m) == _sym(m, "CE_TmMenu") & ~1
    st = state(m)
    at_home = home(m)
    r2 = wr(m, 0x1200, 2)
    st2 = state(m)
    check("... a value written and never activated: Timing Mode selected in the menu applies the saved windows and drops it",
          opened and at_home and r == r1 == r2 == ok and st0 == (0, want, True) and p == 1 and st == st2 == (2, want, True),
          (opened, at_home, r.hex(), r1.hex(), r2.hex(), st0, p, st, st2))

    # Sofar's Passive time-out on an 'F' serial goes back to the mode before: the saved windows
    for name, v in (("valid", 0x0F1E), ("overlapping", 0x0E00)):
        m = start()
        wr(m, 0x1201, 0x051E, 0x0E3B, 0x0F00, 0x132D, 1234, 2500)   # as saved: an image before this fix needs them
        wr(m, 0x1200, 2)
        run(m, 2)
        timing0 = _tm(m)[2]
        m.mem.write8(_sym(m, "g_productSN") + 3, ord("F"))
        m.mem.write16(_sym(m, "g_passive") + 8, 6)               # time-out 6 s
        wr(m, 0x1200, 3)
        r = wr(m, 0x1203, v)
        passive = _tm(m)[2]
        run(m, 10)
        st = state(m)
        check("... Passive time-out back to Timing ('F' serial), %s value written and not activated: the saved windows"
              % name, r == ok and (timing0, passive) == (2, 3) and st == (2, saved, True), (r.hex(), timing0, passive, st))

    # a save in the menu drops them itself, in its critical section
    if pend(m) is None:
        check("... a save in the menu drops values written before it", False, "no s_tmPendSet in this image")
        return
    m = start()
    _tm_open(m)
    _key(m, "ok")
    m.mem.write16(_sym(m, "s_tmPend"), 0x0700)
    m.mem.write8(_sym(m, "s_tmPendSet"), 1)
    seen = []
    store = _sym(m, "Eeprom_Write") & ~1
    prev = m.cpu.hooks.get(store)
    m.cpu.hooks[store] = lambda c: (seen.append(pend(m)) if c.r[1] & 0x3FFF in range(0x2010, 0x201C) else None,
                                      prev(c) if prev else False)[1]
    _key(m, "down")
    _tm_value(m, [0, 6, 0, 0])
    _tm_save(m)
    check("... a save in the menu drops values written before it, before its first EEPROM write of the windows",
          seen and not any(seen) and _tm(m)[0] == want, (seen, _tm(m)))


def _shared_data(image, ee):
    """Data shared between a task and an interrupt or another task.
    - g_stateFlags: the TIMER3 interrupt sets the minute flag in the byte from which Task09 clears flags (a load,
      change, store). The interrupt is made due at every instruction of Task09_Calendar's once-a-second path in
      turn (the second flag's clear among them; once each, with the clock at 59 s so that its tick ends a
      minute): every minute the interrupt counts must reach Task09's minute jobs. Sofar's store undid a flag set
      between its load and store. The other clears (minute .. year) run only after a rollover and are not swept;
      stateflags.py checks that they use SF_SET like this one.
    - Timing Mode over Modbus: the check of an apply runs in the OS critical section (the other port's task,
      RS485 against Wi-Fi, cannot change the written values between the check and the take-over).
    - Two Timing saves at once: while one apply writes its window record to the EEPROM, another save (the other
      port, or the menu) takes its values into RAM and writes its record first. The EEPROM must end with what RAM
      holds; before, the first save's older record was written last (the windows changed at the next restart)."""
    m = machine(image, ee)
    run(m, 15)
    m.mem.write8(_sym(m, "g_dailyRestartDone"), 1)
    name = lambda a: m.syms.name(a).split("+")[0]                # noqa: E731
    flags, clk = _sym(m, "g_stateFlags"), _sym(m, "g_clockBcd")
    t3 = next(t for t in m.timers if t.name == "TIMER3")
    st = {"armed": True, "at": 0, "fired": 0, "sets": 0, "jobs": 0, "stop": False, "used": set()}

    def hook(k, fn):
        prev = m.cpu.hooks.get(k)

        def h(c):
            fn(c, k)
            return prev(c) if prev else False
        m.cpu.hooks[k] = h

    def at_task09(c, k):
        if st["armed"] and not st["stop"] and c.ipsr == 0 and k not in st["used"]:
            st["used"].add(k)
            st["armed"], st["at"] = False, c.cycles
            st["fired"] += 1
            m.mem.write8(clk, 0x59)                              # the next tick of the soft clock ends a minute:
            m.mem.write8(flags, m.mem.read8(flags) | 3)          # divider bits 0 and 1 set, the tick ends a second
            t3.ir |= 1                                           # and it is due now: taken right after this instruction
            c.irq_dirty = True
        elif not st["armed"] and c.cycles - st["at"] > 2 * CCLK and not m.mem.read8(flags + 1) >> 3 & 1:
            st["armed"] = True                                   # a lost flag (b1.min clear): go on with the next one

    def at_bcdinc(c, k):
        if c.r[0] == clk + 1:                                    # Bcd_IncN(&g_clockBcd.min): the interrupt ended a minute
            st["sets"] += 1

    def at_minute(c, k):
        st["jobs"] += 1
        st["armed"] = True
    a = _sym(m, "Task09_Calendar") & ~1
    end = next(x for x in m.syms.code if x > a + 1)
    for k in range(a, end, 2):
        hook(k, at_task09)
    hook(_sym(m, "Bcd_IncN") & ~1, at_bcdinc)
    hook(_sym(m, "Task09_MinuteJobs") & ~1, at_minute)
    # Timing apply over Modbus (window 3 18:00 - 20:00, the only one ON): BASEPRI at the check
    apply_bp = []
    hook(_sym(m, "CE_Tm_Clash") & ~1, lambda c, k: apply_bp.append(c.basepri)
         if name(c.r[14]) in ("CE_TmReg_Apply", "CE_WriteHoldingReg") else None)
    run(m, 100)
    st["stop"] = True
    run(m, 3)                                                    # the last forced minute's jobs
    pending = m.mem.read8(flags + 1) >> 3 & 1                    # b1.min set and not yet seen by Task09 (a minute
    sets, jobs = st["sets"], st["jobs"]                          # that ended just now)
    a485 = m.mem.read8(_sym(m, "g_modbusAddr"))
    r = raw(m, struct.pack(">BBHHB5H", a485, 0x10, 0x1282, 5, 10, 4, 6, 0x1200, 0x1400, 900))[1:2]
    r2 = raw(m, struct.pack(">BBHHBH", a485, 0x10, 0x1287, 1, 2, 1))[1:2]
    run(m, 5)
    tm3, other = _sym(m, "s_tm3"), (0x0700, 0x0900, 500)       # the other save: window 3 07:00 - 09:00, 500 W
    rec = b"CE" + struct.pack(">3H", *other)
    ew, raced = m.eeprom.write, []

    def race(a, d):
        if a == 0x3E80 and not raced:                            # CE_TM3_ADDR: the first save's record arrives
            raced.append(bytes(d))
            for i, v in enumerate(other):                        # meanwhile the other save took its values ...
                m.mem.write16(tm3 + 2 * i, v)
            ew(0x3E80, rec)                                      # ... and wrote its record (both copies)
            ew(0x7E80, rec)
        return ew(a, d)
    m.eeprom.write = race
    r3 = raw(m, struct.pack(">BBHHB5H", a485, 0x10, 0x1282, 5, 10, 4, 6, 0x1100, 0x1400, 900))[1:2]
    r4 = raw(m, struct.pack(">BBHHBH", a485, 0x10, 0x1287, 1, 2, 1))[1:2]
    run(m, 5)
    m.eeprom.write = ew
    ram = b"CE" + struct.pack(">3H", *[m.mem.read16(tm3 + 2 * i) for i in range(3)])
    eep = (m.eeprom.read(0x3E80, 8), m.eeprom.read(0x7E80, 8))
    check("shared flags: the timer interrupt due at every instruction of Task09's once-a-second path: each minute it ends "
          "reaches the minute jobs (no flag undone by Task09's store)",
          st["fired"] >= 20 and sets >= st["fired"] and sets == jobs + pending and m.reboots == 0,
          (st["fired"], sets, jobs, pending, m.reboots))
    check("Timing over Modbus: the apply's check runs with the other tasks and interrupts kept out (BASEPRI)",
          r == r2 == b"\x10" and apply_bp and all(apply_bp), (r.hex(), r2.hex(), apply_bp))
    check("Timing: two saves at once (another save wrote its windows while this one wrote its own): the EEPROM "
          "record (both copies) ends as RAM holds it",
          r3 == r4 == b"\x10" and raced and raced[0] != rec and eep == (ram, ram) and ram == rec,
          (r3.hex(), r4.hex(), [x.hex() for x in raced], ram.hex(), [x.hex() for x in eep]))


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
    m.mem.write8(A("g_uart3TxIntStat"), 1)
    m.gpio.out[2] |= 1 << 13
    run(m, 1.0)
    check("bus guard: a transmit interrupt that never comes (bytes left in the ring): the same",
          not pin(m) and ring(m)[:2] == [0, 0] and m.mem.read8(A("g_uart3TxIntStat")) == 0 and _half_duplex_answers(m)
          and guard() == 2, (pin(m), ring(m), guard()))
    ok = sum(len(ask(m, 3, 0x200, n)) == 5 + 2 * n for n in (86, 1, 43, 9, 86, 2) * 3)
    check("bus guard: 18 replies of 7 to 177 bytes afterwards, none cut, the guard quiet", ok == 18 and guard() == 2, (ok, guard()))
    check("no restart", m.reboots == 0, m.reboots)


# --------------------------------------------------------------------------------- soft charge
# record as ce_menu.c writes it (CE_Soft_Save): Soft charge on, target 3.520 V, recharge after 5 SOC points
SOFT = bytes([0x43, 0x45, 1, 0x35, 0x20, 0x05, 0x37, 0x98])


def soft_start(image, ee, cells=(3300, 3320), pv=3000, secs=40, nocells=False, drop=()):
    """A Pylontech battery the test drives (m.battery: cell_min_mv, cell_max_mv, chg_limit_a, soc), charged from PV.
    m.zeros   how often the charge limit at the DSPs went to 0 A (on an inverter each is a change to standby)
    m.alert   True: the DSPs report that they refuse to charge (alert bit 6 of their reply)
    m.force   True: the battery asks for a forced charge (frame 0x35C)
    m.nocells True: the battery sends no frame 0x373
    drop      CAN ids the battery never sends"""
    m = machine(image, ee)
    m.battery.cell_min_mv, m.battery.cell_max_mv = cells
    m.dsp.model.pv_override = pv
    m.zeros, m.alert, m.force, m.nocells = 0, False, False, nocells
    realtime, reply, send = m.dsp.realtime, m.dsp.reply, m.can2.send_frame

    def realtime_(data):
        before = m.dsp.model.arm_chg_a
        realtime(data)
        if before and m.dsp.model.arm_chg_a == 0:
            m.zeros += 1

    def reply_(payload):
        if m.alert and len(payload) == 0x88 and payload[2] == 0x20:
            payload = bytearray(payload)
            payload[0x42] |= 0x40
        reply(payload)

    def send_(cid, data, *a, **k):
        if (cid == 0x373 and m.nocells) or cid in drop:
            return None
        return send(cid, bytes((0xE0, 0)) if cid == 0x35C and m.force else data, *a, **k)
    m.dsp.realtime, m.dsp.reply, m.can2.send_frame = realtime_, reply_, send_
    run(m, secs)
    return m


def sv(m, name, size=1):
    a = m.syms.addr(name)
    return m.mem.read8(a) if size == 1 else m.mem.read16(a) if size == 2 else m.mem.read32(a)


def soft(m):
    """(level 0..4, reason of the rest, charge limit at the DSPs in A)"""
    return sv(m, "s_softLevel"), sv(m, "s_softRest"), lim(m)[0]


def earlier(m, tick, secs):
    """move a clock of the firmware into the past: the waiting time is over"""
    a = m.syms.addr(tick)
    m.mem.write32(a, m.mem.read32(a) - int(secs * 100) & 0xFFFFFFFF)


def soft_to(m, level, then=3500):
    """bring the charge to a level with the highest cell at the target (the 15 s between two steps skipped),
    then set the cell to `then` mV"""
    m.battery.cell_max_mv = 3525
    for _ in range(10):
        if sv(m, "s_softLevel") >= level:
            break
        earlier(m, "s_softStepTick", 15)
        run(m, 3)
    m.battery.cell_max_mv = then
    run(m, 3)
    return sv(m, "s_softLevel") == level


def soft_wake(m, cells=(3300, 3320)):
    """end a rest the way it ends on an inverter: the SOC drops by more than the 5 points"""
    m.battery.cell_min_mv, m.battery.cell_max_mv = cells
    m.battery.soc = max(10.0, sv(m, "s_softSocRef") - 6.0)
    run(m, 16)
    return soft(m)[:2] == (0, 0)


def _rows(m, fn):
    """the text of every LCD row drawn while fn runs"""
    A, cpu, rows = m.syms.addr, m.cpu, {}
    draw = A("LCD_DrawText") & ~1
    prev = cpu.hooks.get(draw)

    def hook(c):
        s = bytes(m.mem.read8(c.r[2] + i) for i in range(40)).split(b"\0")[0].decode("ascii", "replace")
        rows[c.r[1] & 0xFF] = s.rstrip()
        return prev(c) if prev else False
    cpu.hooks[draw] = hook
    cpu.cache.pop(draw, None)
    fn()
    if prev:
        cpu.hooks[draw] = prev
    else:
        del cpu.hooks[draw]
    cpu.cache.pop(draw, None)
    return rows


PASSWORD = ("up", "ok", "up", "ok", "up", "ok", "up", "up", "ok")   # 0001, the digits start blank


def _back_to(m, fn, n=6):
    """Back until the screen `fn` (one that sets g_curScreen) is shown"""
    want = _sym(m, fn) & ~1
    if not m.backlight:
        _key(m, "back")
    for _ in range(n):
        if _screen(m) == want:
            return True
        _key(m, "back")
    return _screen(m) == want


def _extras(m, line):
    """home -> main menu -> Community Extras -> the line that opens `line`, OK"""
    if not m.backlight:
        _key(m, "back")
    _key(m, "back")
    found = _go_line(m, "CE_MainMenu_OkExtras", 8)
    _key(m, "ok")
    found = _go_line(m, line, 12) and found
    _key(m, "ok")
    return found


def softcharge(image):
    ee, _, _ = base_eeprom(image)
    on = put(ee, 0x3E50, SOFT)

    # ---- no stored choice (a first installation): both are on
    fresh = FRESH[image]
    m = soft_start(image, fresh)
    b = ce_block(m)
    check("an inverter without a stored choice (EEPROM as the first start left it, no record at 0x3E10 / 0x3E50): Cell Volt "
          "protections and Soft charge are both ON, with 3.550 / 3.155 V and 3.520 V / 5 points; registers say so",
          fresh[0x3E10:0x3E12] != b"CE" and fresh[0x3E50:0x3E52] != b"CE" and sv(m, "s_protOn") == 1 and sv(m, "s_softOn") == 1
          and b[8] & 0x11 == 0x11 and b[9:11] == [3550, 3155] and b[13] == 1 and soft(m) == (0, 0, 50.0), (b[8:18], soft(m)))
    m.battery.cell_max_mv = 3525
    run(m, 8)
    taper = soft(m)
    m.battery.cell_max_mv = 3560
    run(m, 8)
    check("... and both act: the highest cell at 3.525 V starts the taper, at 3.560 V Max cell voltage holds charging at 0 A",
          taper[0] >= 1 and taper[1] == 0 and taper[2] <= 20.0 and lim(m)[0] == 0.0 and ce_block(m)[8] & 0x02, (taper, soft(m), lim(m)))
    m.battery.cell_max_mv = 3320
    found = _extras(m, "CE_PylMenu_Open") and _go_line(m, "CE_SoftMenu_Open", 6)
    _key(m, "ok")
    for k in PASSWORD:
        rows = _rows(m, lambda: _key(m, k))
    first = rows.get(4)
    rows = _rows(m, lambda: _key(m, "ok"))                       # the first line is now "Disable"
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        e = bytearray(f.read())
    m2 = soft_start(image, e)
    check("the menu says ON; Disable stores OFF, and after a restart Soft charge is off while Cell Volt protections, never "
          "touched, are still on",
          found and first == "Soft charge is ON" and rows.get(4) == "Soft charge is OFF" and e[0x3E50:0x3E58] == SOFT_OFF
          and sv(m2, "s_softOn") == 0 and sv(m2, "s_protOn") == 1, (first, rows.get(4), e[0x3E50:0x3E58].hex()))
    m2 = soft_start(image, put(fresh, 0x3E10, PROT_OFF))
    check("a stored OFF of Cell Volt protections stays OFF; Soft charge without a record is on",
          sv(m2, "s_protOn") == 0 and sv(m2, "s_softOn") == 1, (sv(m2, "s_protOn"), sv(m2, "s_softOn")))
    alive(m, "both on by default")

    # ---- switched off, and the menu
    m = soft_start(image, ee, (3460, 3530))
    b = ce_block(m)
    check("Soft charge switched off: a cell over the target changes nothing; registers: off, phase 0, no limit",
          lim(m)[0] == 50.0 and sv(m, "s_softOn") == 0 and b[8] & 0x30 == 0 and b[13:18] == [0, 0, 0, 0, 0],
          (lim(m), b[8:18]))
    rows = {}
    found = _extras(m, "CE_PylMenu_Open") and _screen(m) == _sym(m, "CE_PylMenu") & ~1
    found = found and _go_line(m, "CE_SoftMenu_Open", 6)
    _key(m, "ok")
    for k in PASSWORD:
        rows = _rows(m, lambda: _key(m, k))
    check("menu: Community Extras -> Pylontech Batteries -> Soft Charge settings (password) opens its page, which says OFF",
          found and _screen(m) == _sym(m, "CE_SoftMenu") & ~1 and rows.get(4) == "Soft charge is OFF"
          and rows.get(5) == "Reduce 3.520 V, rest -5 %", rows)
    rows = _rows(m, lambda: _key(m, "ok"))
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        e = f.read()
    check("menu: Enable switches it on and stores it in both copies of the EEPROM",
          sv(m, "s_softOn") == 1 and rows.get(4) == "Soft charge is ON" and e[0x3E50:0x3E58] == SOFT == e[0x7E50:0x7E58],
          (rows, e[0x3E50:0x3E58].hex()))
    run(m, 10)
    check("... and the cell that is 10 mV over the target is acted on: the taper has begun",
          soft(m)[0] >= 1 and soft(m)[1] == 0 and lim(m)[0] <= 20.0, soft(m))
    m.battery.cell_max_mv = 3545
    run(m, 22)
    rest = soft(m)
    found = _back_to(m, "CE_PylMenu") and _go_line(m, "CE_SoftMenu_Open", 6)
    _key(m, "ok")
    for k in PASSWORD:
        _key(m, k)
    rows = _rows(m, lambda: _key(m, "ok"))                       # Disable
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        e = f.read()
    run(m, 12)
    check("menu: Disable ends a rest (it was: cell full), the stored rest is cleared, the battery's limit applies again",
          found and rest[1:] == (3, 0.0) and sv(m, "s_softOn") == 0 and soft(m) == (0, 0, 50.0) and e[0x3E60:0x3E63] == b"CE\0"
          and e[0x3E52] == 0, (rest, soft(m), e[0x3E50:0x3E58].hex(), e[0x3E60:0x3E68].hex()))
    alive(m, "Soft charge menu")

    # ---- the levels, the hold, the rest
    m = soft_start(image, on)
    b = ce_block(m)
    check("on, cells far from the target: bulk with the battery's own limit (50 A); registers: on, phase 1, no limit",
          soft(m) == (0, 0, 50.0) and b[8] & 0x30 == 0x10 and b[13:18] == [1, 0xFFFF, 0, 0, 0], (soft(m), b[8:18]))
    m.battery.cell_max_mv = 3520
    run(m, 4)
    check("highest cell at the target (3.520 V) with 45 A flowing: 20 A", soft(m) == (1, 0, 20.0), soft(m))
    run(m, 8)
    check("... 12 s after the step still 20 A (15 s between two steps)", soft(m) == (1, 0, 20.0), soft(m))
    run(m, 9)
    check("... then 10 A", soft(m) == (2, 0, 10.0), soft(m))
    check("home screen while the current is held down: \"Soft charge: 10 A\" under the state",
          resume_text(m) == "Soft charge: 10 A" and state_text(m) == "", (state_text(m), resume_text(m)))
    earlier(m, "s_softStepTick", 15)
    run(m, 3)
    five = soft(m)
    earlier(m, "s_softStepTick", 15)
    run(m, 3)
    b = ce_block(m)
    check("... 5 A, then the lowest level (1 A to the DSPs); registers: phase 3 (hold), limit 1.00 A; never 0 A on the way",
          five == (3, 0, 5.0) and soft(m) == (4, 0, 1.0) and b[13:15] == [3, 100] and m.zeros == 0, (five, soft(m), b[13:18], m.zeros))
    run(m, 20)
    check("the cell stays at the target: the hold goes on", soft(m) == (4, 0, 1.0) and resume_text(m) == "Soft charge: balancing",
          (soft(m), resume_text(m)))
    found = _extras(m, "CE_PylMenu_Open") and _go_line(m, "CE_Pyl_Show", 4)
    _key(m, "ok")
    rows = _rows(m, lambda: (_key(m, "up"), run(m, 2)))
    check("Stack Details, page 4 of 4: what the page is about, the charge mode, the limit of Soft charge, the cells, the reduce voltage, minutes of balancing",
          found and rows.get(0, "").split() == ["Stack", "Details", "4", "of", "4"]
          and rows.get(1, "").strip() == "Soft charge is ON" and rows.get(2, "").split() == ["Charge", "mode", "Balancing"]
          and rows.get(3, "").split() == ["Soft", "charge", "limit", "1.00", "A"]
          and rows.get(5, "").split() == ["Highest", "cell", "3.520", "V"]
          and rows.get(6, "").split() == ["Reduce", "current", "at", "3.520", "V"]
          and rows.get(8, "").split()[:1] + rows.get(8, "").split()[2:] == ["Balancing", "of", "120", "min"]
          and all(len(rows.get(r, "")) == 26 for r in range(2, 9)), rows)   # every value ends at the right edge
    power = m.battery.apply_power                                # the battery discharges 10 A (this test's battery only)
    m.battery.apply_power = lambda watts, dt: setattr(m.battery, "current", -10.0)
    rows = _rows(m, lambda: (_key(m, "down"), _key(m, "up"), run(m, 3)))
    check("... the battery discharges during the balancing: \"Charge mode  Discharging\", the phase itself goes on (1 A kept)",
          rows.get(2, "").split() == ["Charge", "mode", "Discharging"] and rows.get(3, "").split() == ["Soft", "charge", "limit", "1.00", "A"]
          and soft(m) == (4, 0, 1.0), (rows, soft(m)))
    m.battery.apply_power = power
    rows = _rows(m, lambda: (_key(m, "down"), _key(m, "up"), run(m, 3)))
    check("... charging again: \"Charge mode  Balancing\"", rows.get(2, "").split() == ["Charge", "mode", "Balancing"], rows)
    _key(m, "back", 4)                                           # pages, Pylontech Batteries, Community Extras, main menu
    run(m, 2)
    m.battery.cell_max_mv = 3541
    run(m, 6)
    b = ce_block(m)
    ref = sv(m, "s_softSocRef")
    check("the cell 21 mV over the target at the lowest level: rest \"cell full\", 0 A; the first 0 A of this charge",
          soft(m) == (0, 3, 0.0) and m.zeros == 1, (soft(m), m.zeros))
    check("registers: on + resting, phase 4, limit 0, reason 3, charging again at the SOC of now less 5",
          b[8] & 0x30 == 0x30 and b[13:18] == [4, 0, 0, 3, ref - 5] and ref in (65, 66, 67), (b[8:18], ref))
    found = _extras(m, "CE_PylMenu_Open") and _go_line(m, "CE_Pyl_Show", 4)
    _key(m, "ok")
    rows = _rows(m, lambda: (_key(m, "up"), run(m, 2)))
    check("Stack Details, page 4 during the rest: \"Full, resting\", limit 0 A, both cells, what ended the charge, the SOC "
          "at which it is charged again; no reduce voltage",
          found and rows.get(1, "").strip() == "Soft charge is ON" and rows.get(2, "").split() == ["Charge", "mode", "Full,", "resting"]
          and rows.get(3, "").split() == ["Soft", "charge", "limit", "0.00", "A"]
          and rows.get(5, "").split() == ["Highest", "cell", "3.541", "V"] and rows.get(6, "").split()[:2] == ["Lowest", "cell"]
          and rows.get(7, "").split() == ["Ended", "by", "one", "cell", "full"]
          and rows.get(8, "").split() == ["Recharge", "at", "SOC", str(ref - 5), "%"]
          and all(len(rows.get(r, "")) == 26 for r in range(2, 9)), rows)
    _key(m, "back", 4)
    run(m, 2)
    check("home screen: \"Standby (full)\" (the DSPs left Charge at 0 A), \"Recharge at SOC ..%\", the highest cell",
          state_text(m) == "Standby (full)" and resume_text(m) == "Recharge at SOC %d%%" % (ref - 5) and cell_text(m) == "H3.54V",
          (state_text(m), resume_text(m), cell_text(m)))
    m.battery.cell_min_mv, m.battery.cell_max_mv = 3300, 3330
    run(m, 30)
    check("the cells relax far below the target: still at rest, no charging", soft(m) == (0, 3, 0.0) and m.zeros == 1, soft(m))
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        e = bytearray(f.read())
    m = soft_start(image, e, (3300, 3330))
    check("a restart of the controller (as every night): the rest goes on with the same SOC reference",
          soft(m) == (0, 3, 0.0) and sv(m, "s_softSocRef") == ref, (soft(m), sv(m, "s_softSocRef"), ref))
    m.battery.soc = 100.0
    run(m, 5)
    b = ce_block(m)
    check("the BMS corrects its SOC to 100 % during the rest: charging again at 95 %", sv(m, "s_softSocRef") == 100 and b[17] == 95,
          (sv(m, "s_softSocRef"), b[13:18]))
    m.battery.soc = 96.0
    run(m, 25)
    check("SOC 96 %: at rest", soft(m) == (0, 3, 0.0), soft(m))
    m.battery.soc = 95.0
    run(m, 22)
    check("SOC 95 %: the rest is over, the battery's own limit again", soft(m) == (0, 0, 50.0) and state_text(m) == "",
          (soft(m), state_text(m)))
    m.battery.soc = 55.0                                         # a pack with a weak cell is full at a low SOC
    ok = soft_to(m, 4, 3500)
    m.battery.cell_max_mv = 3545
    run(m, 20)
    r1 = soft(m), sv(m, "s_softSocRef")
    m.battery.cell_max_mv = 3330
    m.battery.soc = 51.0
    run(m, 25)
    r2 = soft(m)
    m.battery.soc = 50.0
    run(m, 22)
    check("full at a SOC of 55 %: the rest refers to that, 51 % is rest, 50 % charges again",
          ok and r1 == ((0, 3, 0.0), 55) and r2 == (0, 3, 0.0) and soft(m) == (0, 0, 50.0), (ok, r1, r2, soft(m)))
    alive(m, "Soft charge rest")

    # ---- which level, up again, the top left, the other ends
    m = soft_start(image, on)
    m.battery.chg_limit_a = 10.0
    run(m, 8)
    m.battery.cell_max_mv = 3520
    run(m, 4)
    check("the battery itself allows 10 A when the cell reaches the target: straight to 5 A (a level that changes nothing is skipped)",
          soft(m) == (3, 0, 5.0), soft(m))
    m.battery.cell_max_mv = 3390
    run(m, 3)
    kept = soft(m)
    earlier(m, "s_softLeftTick", 300)
    run(m, 3)
    check("the highest cell 130 mV under the target: the level stays at first, after 5 minutes all from the start",
          kept == (3, 0, 5.0) and soft(m)[:2] == (0, 0) and sv(m, "s_softTop") == 0, (kept, soft(m)))
    m.battery.chg_limit_a = 50.0
    m.dsp.model.pv_override = 950                                # 150 W over the load: about 3 A into the battery
    run(m, 10)
    amps = m.battery.current
    m.battery.cell_max_mv = 3520
    run(m, 4)
    check("only 3 A flow (little sun) when the cell reaches the target: straight to the lowest level",
          2.0 < amps < 4.5 and soft(m) == (4, 0, 1.0), (amps, soft(m)))
    m.dsp.model.pv_override = 0                                  # the house takes over: the battery discharges
    m.battery.cell_max_mv = 3380
    run(m, 3)
    earlier(m, "s_softLeftTick", 300)
    run(m, 3)
    check("a load takes over in the middle of the hold and the cells fall: all from the start, the 2-hour clock cleared",
          soft(m)[:2] == (0, 0) and sv(m, "s_softTop") == 0 and m.zeros == 0, (soft(m), sv(m, "s_softTop"), m.zeros))
    m.dsp.model.pv_override = 3000
    run(m, 8)
    m.battery.cell_max_mv = 3545
    run(m, 4)
    check("a cell that jumps 25 mV over the target in bulk: straight to the lowest level, not yet a rest",
          soft(m) == (4, 0, 1.0), soft(m))
    m.battery.cell_max_mv = 3470
    run(m, 3)
    earlier(m, "s_softBelowTick", 600)
    run(m, 3)
    check("at the lowest level the cell is 50 mV under the target for 10 minutes and not rising: one level up, 5 A",
          soft(m) == (3, 0, 5.0) and sv(m, "s_softTop") == 1, soft(m))
    m.battery.cell_max_mv = 3520
    earlier(m, "s_softStepTick", 15)
    run(m, 4)
    down = soft(m)
    m.battery.cell_max_mv = 3470
    run(m, 3)
    m.battery.cell_max_mv = 3474
    earlier(m, "s_softBelowTick", 600)
    run(m, 3)
    check("back at the target: down again; then 50 mV under it for 10 minutes but 4 mV higher than at their start: no step up",
          down == (4, 0, 1.0) and soft(m) == (4, 0, 1.0), (down, soft(m)))
    earlier(m, "s_softBelowTick", 600)
    run(m, 3)
    up = soft(m)
    m.battery.cell_max_mv = 3520
    earlier(m, "s_softStepTick", 15)
    run(m, 4)
    check("the next 10 minutes without a rise: up; at the target: down. Between two levels, never 0 A (as a stack would do)",
          up == (3, 0, 5.0) and soft(m) == (4, 0, 1.0) and m.zeros == 0, (up, soft(m), m.zeros))
    m.battery.cell_max_mv = 3470
    run(m, 3)
    m.battery.cell_max_mv = 3440                                 # the cell relaxes after the step down ...
    run(m, 3)
    m.battery.cell_max_mv = 3446                                 # ... and then rises by itself
    earlier(m, "s_softBelowTick", 600)
    run(m, 3)
    low = sv(m, "s_softBelowMv", 2)
    check("the cell falls 30 mV in the 10 minutes and is 6 mV over its lowest value at their end (lower than at their start): "
          "it rose, no step up, the 10 minutes start again",
          soft(m) == (4, 0, 1.0) and low == 3446, (soft(m), low))
    earlier(m, "s_softTopTick", 7200)
    run(m, 3)
    check("2 hours after the lowest level was first reached: rest \"2 hours\", the one 0 A of this charge",
          soft(m) == (0, 2, 0.0) and m.zeros == 1, (soft(m), m.zeros))
    ok = soft_wake(m, (3460, 3500)) and soft_to(m, 4, 3505)
    run(m, 5)
    young = soft(m)
    earlier(m, "s_softStepTick", 60)
    run(m, 3)
    check("lowest cell 3.460 V at the lowest level: after a minute there, rest \"balanced\"",
          ok and young == (4, 0, 1.0) and soft(m) == (0, 1, 0.0), (ok, young, soft(m)))
    m.battery.cell_min_mv, m.battery.cell_max_mv = 3300, 3330
    m.force = True
    run(m, 20)
    check("the battery asks for a forced charge: the rest is over", soft(m) == (0, 0, 50.0), soft(m))
    m.force = False
    run(m, 8)
    ok = soft_to(m, 1, 3470)
    run(m, 3)
    clock = sv(m, "s_softBelow")
    earlier(m, "s_softBelowTick", 600)
    run(m, 3)
    kept = soft(m)
    m.battery.cell_max_mv = 3390
    run(m, 3)
    earlier(m, "s_softLeftTick", 300)
    run(m, 3)
    check("at 20 A the cell is 50 mV under the target for 10 minutes: no step up to the battery's own limit (seen on a stack: "
          "49 A at 92 % SOC); 130 mV under it for 5 minutes: all from the start",
          ok and clock == 0 and kept == (1, 0, 20.0) and soft(m)[:2] == (0, 0), (ok, clock, kept, soft(m)))
    m.battery.cell_max_mv = 3330
    alive(m, "Soft charge levels")

    # ---- passive mode, missing and wrong cell data, other batteries
    m = soft_start(image, on)
    m.mem.write8(m.syms.addr("g_storageMode"), 3)                # work mode Passive
    ok = passive(m, 0x42, 0x102, 1000)
    m.battery.cell_max_mv = 3545
    run(m, 22)
    ch, dis = passive(m, 0x42, 0x102, 1000), passive(m, 0x42, 0x101, 1000)
    passive(m, 0x42, 0x102, 1000)
    hb = passive(m, 0x49, 0x2201, 0x2202)
    check("Passive: a charge command during a rest is BUSY with reason 0x80 and the mode is taken over; before the rest it "
          "was accepted without; a discharge command is accepted without; the heartbeat in charge mode carries 0x80",
          ok is not None and ok == (ok[0] & 0x7F, 0) and soft(m)[1] == 3 and ch is not None and ch[1] == 3 and ch[0] & 0xF0 == 0x80
          and dis is not None and dis[1] == 0 and dis[0] & 0xF0 == 0 and hb is not None and hb[0] & 0xF0 == 0x80,
          (ok, soft(m), ch, dis, hb))
    m.nocells = True
    run(m, 50)
    check("no cell data for 50 s during a rest: the rest goes on", soft(m) == (0, 3, 0.0), soft(m))
    m.mem.write8(m.syms.addr("g_storageMode"), 0)
    m.nocells = False
    ok = soft_wake(m) and soft_to(m, 2, 3500)
    m.nocells = True
    run(m, 18)
    kept = soft(m)
    run(m, 30)
    check("no cell data in the taper: the level stays for 30 s after the data counts as gone, then the function stands aside",
          ok and kept == (2, 0, 10.0) and soft(m) == (0, 0, 50.0), (ok, kept, soft(m)))
    m.nocells = False
    m.battery.cell_min_mv, m.battery.cell_max_mv = 0, 65000
    run(m, 12)
    check("impossible cell values are not believed", soft(m) == (0, 0, 50.0), soft(m))
    m.battery.cell_min_mv, m.battery.cell_max_mv = 3300, 3320
    run(m, 3)
    alive(m, "Soft charge without cell data")
    m = soft_start(image, on, (3300, 3545), nocells=True)
    check("a Pylontech battery that never sends cell voltages: bulk, nothing else", soft(m) == (0, 0, 50.0) and ce_block(m)[13] == 1,
          (soft(m), ce_block(m)[13:18]))
    # Another battery type. The emulated DSPs and battery always make the type PYLON again, so the type is set at the
    # moment the function looks at it; without that, the same cell voltage must lead to a rest (the control).
    step = m.syms.addr("CE_Task09_Step") & ~1
    m.cpu.hooks[step] = lambda c: (m.mem.write16(m.syms.addr("g_bms"), 6), False)[1]
    m.cpu.cache.pop(step, None)
    m.nocells = False
    run(m, 25)
    other = soft(m)
    del m.cpu.hooks[step]
    m.cpu.cache.pop(step, None)
    run(m, 25)
    check("battery type not PYLON, with a cell 25 mV over the target on CAN: nothing happens; as PYLON the same cell ends in a rest",
          other[:2] == (0, 0) and 50.0 <= other[2] <= 65.0 and soft(m) == (0, 3, 0.0), (other, soft(m)))
    # (the limit itself: the battery's 50 A, or on its way back from Sofar's Max Charge (A), 65 A, which the
    # firmware sets while the type is not PYLON: 10 A per 0x351 frame, so 55 / 60 / 65 A depending on when the
    # DSP frame goes out; Soft charge must not lower it)


    # Stack Details, page 4 while the inverter does not charge (on an inverter: the minute of Waiting after a start;
    # here: Standby by a Passive command): "Not charging", not the phase the next charge would continue with
    m = soft_start(image, on, secs=20)
    m.mem.write8(m.syms.addr("g_storageMode"), 3)
    passive(m, 0x42, 0x100, 0x5555)                              # Passive: standby command
    run(m, 15)
    m.dsp.model.state = 0
    run(m, 3)
    st = m.mem.read16(m.syms.addr("g_invStatus"))
    found = _extras(m, "CE_PylMenu_Open") and _go_line(m, "CE_Pyl_Show", 4)
    _key(m, "ok")
    rows = _rows(m, lambda: (_key(m, "up"), run(m, 2)))
    check("Stack Details, page 4 while the inverter is not charging: \"Soft charge is ON\", \"Charge mode  Not charging\"",
          found and st != 2 and rows.get(1, "").strip() == "Soft charge is ON"
          and rows.get(2, "").split() == ["Charge", "mode", "Not", "charging"] and len(rows.get(2, "")) == 26, (st, rows))

def softend(image):
    """somebody else ends the charge: the DSPs, the battery, the hard limit; in bulk, in the taper, in the hold"""
    ee, _, _ = base_eeprom(image)
    on = put(ee, 0x3E50, SOFT)
    m = soft_start(image, on, (3400, 3460))                      # the highest cell within 70 mV of the target
    alerts = m.syms.addr("g_invStatus")
    m.alert = True
    run(m, 6)
    got = soft(m)
    m.alert = False
    run(m, 20)
    check("the DSPs refuse to charge in bulk, cells near the top (a pack that the BMS calls 100 %): rest \"inverter\"; the DSPs "
          "change their mind: still at rest; one 0 A", got == (0, 6, 0.0) and soft(m) == (0, 6, 0.0) and m.zeros == 1,
          (got, soft(m), m.zeros, alerts))
    check("home screen and registers name it: \"Standby (full)\", reason 6",
          state_text(m) == "Standby (full)" and ce_block(m)[16] == 6, (state_text(m), ce_block(m)[13:18]))
    ok = soft_wake(m, (3300, 3400))
    run(m, 8)
    m.alert = True
    run(m, 10)
    far = soft(m)
    m.alert = False
    check("the DSPs refuse with the cells 120 mV under the target (some other reason): no rest", ok and far == (0, 0, 50.0), (ok, far))
    z = m.zeros
    ok = soft_to(m, 2, 3500)
    m.alert = True
    run(m, 6)
    got = soft(m), m.zeros - z
    m.alert = False
    check("the DSPs refuse during the taper (10 A): rest \"inverter\", one 0 A", ok and got == ((0, 6, 0.0), 1), (ok, got))
    z = m.zeros
    ok = soft_wake(m) and soft_to(m, 4, 3500)
    m.alert = True
    run(m, 6)
    got = soft(m), m.zeros - z
    m.alert = False
    check("the DSPs refuse during the hold: rest \"inverter\", one 0 A", ok and got == ((0, 6, 0.0), 1), (ok, got))
    ok = soft_wake(m, (3400, 3460))
    m.mem.write8(m.syms.addr("s_pauseOn"), 1)                    # Pause Battery Current
    run(m, 12)
    paused = lim(m)
    m.alert = True
    run(m, 10)
    got = soft(m)
    m.alert = False
    m.mem.write8(m.syms.addr("s_pauseOn"), 0)
    run(m, 12)
    check("Pause wins (0 A both ways), and DSPs that refuse while they are offered 0 A do not start a rest; charging returns",
          ok and paused == (0.0, 0.0) and got[:2] == (0, 0) and soft(m) == (0, 0, 50.0), (ok, paused, got, soft(m)))
    alive(m, "Soft charge and the DSPs")

    # ---- the battery ends the charge
    m = soft_start(image, on, (3400, 3460))
    m.battery.chg_limit_a = 0.0
    run(m, 10)
    got = soft(m)
    m.battery.chg_limit_a = 50.0
    run(m, 20)
    check("the battery sets its limit to 0 A in bulk, cells near the top: rest \"battery\"; it allows 50 A again: still at rest",
          got == (0, 4, 0.0) and soft(m) == (0, 4, 0.0) and m.zeros == 1, (got, soft(m), m.zeros))
    ok = soft_wake(m, (3300, 3400))
    run(m, 8)
    m.battery.chg_limit_a = 0.0
    run(m, 10)
    far = soft(m)
    m.battery.chg_limit_a = 50.0
    run(m, 10)
    check("the battery forbids charging with the cells far from the top (cold, for example): 0 A as it asks, no rest, and "
          "charging returns with its limit", ok and far == (0, 0, 0.0) and soft(m) == (0, 0, 50.0), (ok, far, soft(m)))
    z = m.zeros
    ok = soft_to(m, 2, 3500)
    m.battery.chg_limit_a = 0.0
    run(m, 8)
    got = soft(m), m.zeros - z
    m.battery.chg_limit_a = 50.0
    check("the battery sets 0 A during the taper: rest \"battery\", one 0 A", ok and got == ((0, 4, 0.0), 1), (ok, got))
    z = m.zeros
    ok = soft_wake(m) and soft_to(m, 4, 3500)
    m.battery.chg_limit_a = 0.0
    run(m, 8)
    got = soft(m), m.zeros - z
    m.battery.chg_limit_a = 50.0
    check("the battery sets 0 A during the hold: rest \"battery\", one 0 A", ok and got == ((0, 4, 0.0), 1), (ok, got))
    ok = soft_wake(m)
    run(m, 6)
    m.battery.chg_limit_a = 25.0                                 # a US2000C steps its own limit down, as measured
    run(m, 6)
    a = soft(m)
    m.battery.cell_max_mv = 3451
    m.battery.chg_limit_a = 10.0
    run(m, 6)
    b = soft(m)
    m.battery.cell_max_mv = 3521
    m.battery.chg_limit_a = 5.0
    run(m, 5)
    check("the battery lowers its own limit 25 -> 10 -> 5 A as the cell rises: followed, and at the target (where it says 5 A) "
          "straight to the lowest level", ok and a == (0, 0, 25.0) and b == (0, 0, 10.0) and soft(m) == (4, 0, 1.0), (ok, a, b, soft(m)))
    alive(m, "Soft charge and the battery's limit")

    # ---- the hard limit of Cell Volt protections
    m = soft_start(image, put(on, 0x3E10, LIMITS))
    m.battery.cell_max_mv = 3560
    run(m, 8)
    settle(m, lambda: state_text(m) == "Standby (high cell)")    # the DSPs leave Charge about 7.5 s after the block
    got = soft(m), sv(m, "s_protChgBlock"), state_text(m)
    m.battery.cell_max_mv = 3400
    earlier(m, "s_protChgTick", 0x100000)
    run(m, 15)
    check("Max cell voltage (3.550 V) trips before a step could act: 0 A, rest \"max cell\"; the block ends after its 30 "
          "minutes: still at rest, no restart", got == ((0, 5, 0.0), 1, "Standby (high cell)") and sv(m, "s_protChgBlock") == 0
          and soft(m) == (0, 5, 0.0) and m.zeros == 1 and state_text(m) == "Standby (full)",
          (got, sv(m, "s_protChgBlock"), soft(m), m.zeros, state_text(m)))
    ok = soft_wake(m)
    m.mem.write16(m.syms.addr("s_protMax"), 3540)
    m.battery.cell_max_mv = 3512
    run(m, 5)
    check("Max cell voltage 3.540 V: the target is held 30 mV under it, a cell at 3.512 V starts the taper",
          ok and soft(m)[0] >= 1 and soft(m)[1] == 0 and ce_block(m)[13] == 2, (ok, soft(m), ce_block(m)[13:18]))
    m.mem.write16(m.syms.addr("s_protMax"), 3400)
    m.battery.cell_min_mv, m.battery.cell_max_mv = 3300, 3310
    m.battery.chg_limit_a = 0.0
    run(m, 25)
    got = soft(m)
    m.battery.chg_limit_a = 25.0
    run(m, 5)
    check("Max cell voltage 3.400 V: the target stays at 3.450 V (not 3.370 V), so a cold battery's 0 A at 3.310 V "
          "starts no rest; charging returns", got[1] == 0 and soft(m)[1] == 0 and soft(m)[2] != 0.0,
          (got, soft(m)))
    alive(m, "Soft charge and the hard limit")
    soft_rest_more(image, on)
    soft_latch(image, on)


def _after_call(m, caller, callee, span=0x1000):
    """the address after the first `bl callee` in caller (Thumb-2 BL decoded), None if there is none"""
    a, t = m.syms.addr(caller) & ~1, m.syms.addr(callee) & ~1
    for k in range(a, a + span, 2):
        h1, h2 = m.mem.read16(k), m.mem.read16(k + 2)
        if h1 & 0xF800 != 0xF000 or h2 & 0xD000 != 0xD000:
            continue
        s = h1 >> 10 & 1
        i1, i2 = 1 ^ (h2 >> 13 & 1) ^ s, 1 ^ (h2 >> 11 & 1) ^ s
        off = (s << 24 | i1 << 23 | i2 << 22 | (h1 & 0x3FF) << 12 | (h2 & 0x7FF) << 1)
        if off & 1 << 24:
            off -= 1 << 25
        if k + 4 + off == t:
            return k + 4
    return None


def soft_latch(image, on):
    """the CAN interrupt raises the charge limit between CE_Prot_Clamp and the frame to the DSPs"""
    m = soft_start(image, on)
    m.mem.write8(m.syms.addr("s_softSocRef"), int(m.battery.soc))
    m.mem.write8(m.syms.addr("s_softRest"), 1)
    run(m, 5)
    at = _after_call(m, "ILink_Exchange", "CE_Prot_Clamp")
    seen, raised = [], []
    realtime = m.dsp.realtime

    def realtime_(data):
        realtime(data)
        seen.append(m.dsp.model.arm_chg_a)
    m.dsp.realtime = realtime_

    def hook(c):                                                 # right after the clamp: as the CAN interrupt would
        m.mem.write16(m.syms.addr("g_bmsChgLimitActive"), 500)
        raised.append(1)
        return False
    if at:
        m.cpu.hooks[at] = hook
    run(m, 10)
    if at:
        del m.cpu.hooks[at]
    check("a rest at 0 A, the charge limit raised right after CE_Prot_Clamp (the CAN interrupt): every frame to the "
          "DSPs still says 0 A",
          at is not None and len(raised) >= 5 and seen and set(seen) == {0.0} and soft(m)[1] == 1,
          (at, len(raised), sorted(set(seen)), soft(m)))


def soft_rest_more(image, on):
    """a rest and Sofar's charge after 24 h of standby; a rest without the battery's SOC"""
    def w8(m, name, v):
        m.mem.write8(m.syms.addr(name), v)
    m = soft_start(image, on)
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 1)          # Sofar's daily restart in standby: done today
    m.battery.soc = 82.0
    w8(m, "s_softSocRef", 82)
    w8(m, "s_softRest", 1)
    run(m, 10)
    rest = soft(m), lim(m)
    timer = m.syms.addr("g_forceChargeTimers") + 2
    flags = lambda: m.mem.read8(m.syms.addr("g_sysFlags") + 2) & 0x60     # forcedCharge, dischargeBlocked
    m.mem.write16(timer, 5)                                      # Sofar's charge after 24 h of standby
    run(m, 65)                                                   # the energy manager runs once a minute
    wake = soft(m), lim(m), flags()
    run(m, 6 * 60)                                               # its 5 minutes run down
    after = soft(m), lim(m), m.mem.read16(timer), flags()
    check("a rest (82 %), then Sofar's charge after 24 h of standby: the rest gives way to its 200 W charge and stays "
          "latched; the 5 minutes run down, then 0 A again, forcedCharge and dischargeBlocked clear (else discharging "
          "stays blocked)",
          rest[0] == (0, 1, 0.0) and wake[0][1] == 1 and wake[1][0] > 0 and wake[2] & 0x20 and after[0] == (0, 1, 0.0)
          and after[2] == 0 and after[3] == 0 and m.reboots == 0, (rest, wake, after, m.reboots))

    m = soft_start(image, on)
    m.mem.write8(m.syms.addr("g_dailyRestartDone"), 1)
    m.battery.soc = 98.0
    w8(m, "s_softSocRef", 98)
    w8(m, "s_softRest", 1)
    run(m, 10)
    m.mem.write16(timer, 5)
    low = []
    for _ in range(43):                                          # 7 minutes: the 0 A never lifted
        run(m, 10)
        low.append(lim(m)[0])
    check("a rest at 98 %: Sofar's run after 24 h of standby discharges 200 W there; the rest stays at 0 A all along, "
          "the 5 minutes run down, nothing stays blocked",
          set(low) == {0.0} and soft(m)[1] == 1 and m.mem.read16(timer) == 0 and flags() == 0 and m.reboots == 0,
          (sorted(set(low)), soft(m), m.mem.read16(timer), flags(), m.reboots))

    m = soft_start(image, on)
    w8(m, "s_softSocRef", int(m.battery.soc))
    w8(m, "s_softRest", 1)
    run(m, 30)
    earlier(m, "s_softNoSocTick", 700)
    run(m, 5)
    check("a rest with the battery's SOC: no 10-minute end (it waits for the SOC to fall)",
          soft(m) == (0, 1, 0.0) and sv(m, "s_softNoSoc") == 0, (soft(m), sv(m, "s_softNoSoc")))

    class Lost:                                                  # the battery's CAN frames, all at once
        gone = False

        def __contains__(self, cid):
            return self.gone
    lost = Lost()
    m = soft_start(image, on, drop=lost)
    w8(m, "s_softSocRef", int(m.battery.soc))
    w8(m, "s_softRest", 1)
    run(m, 30)
    lost.gone = True
    run(m, 30)
    held = soft(m)[1], sv(m, "s_softNoSoc")
    earlier(m, "s_softNoSocTick", 600)
    run(m, 5)
    check("a rest, then the battery's CAN frames stop: the rest is held for 10 minutes, then it ends",
          held == (1, 1) and soft(m)[1] == 0 and sv(m, "s_softNoSoc") == 0, (held, soft(m), sv(m, "s_softNoSoc")))

    m = soft_start(image, on, drop=(0x355,))
    w8(m, "s_softSocRef", 80)
    w8(m, "s_softRest", 1)
    run(m, 60)
    held = soft(m), sv(m, "s_softNoSoc")
    earlier(m, "s_softNoSocTick", 600)
    run(m, 5)
    check("a rest without the battery's SOC (no frame 0x355): held for 10 minutes, then it ends and charging returns",
          held == ((0, 1, 0.0), 1) and soft(m)[1] == 0 and soft(m)[2] > 0 and sv(m, "s_softNoSoc") == 0 and m.reboots == 0,
          (held, soft(m), sv(m, "s_softNoSoc"), m.reboots))


def energy(image):
    """The "today" energy counters do not go back when the controller restarts. The emulator's DSPs do what the
    real ones do (emulator/emu/dsp.py): save their counters now and then, and read them back at every hello."""
    ee, _, _ = base_eeprom(image)
    blk = lambda m: [m.mem.read32(m.syms.addr("g_energyStats") + 4 * i) for i in range(8)]   # noqa: E731
    shown = [0, 0, 3005, 0, 1200, 1768, 0, 0]                    # 0.01 kWh: bought 30.05, generation 12.00, load 17.68
    saved = [0, 0, 2967, 0, 1150, 1736, 0, 0]                    # what the DSPs saved some minutes earlier

    def start(img, ee):
        m = _dr_setup(img, ee)
        m.dsp.model.load_w = 0                                   # nothing counts on its own: exact figures
        m.dsp.model.e = [x / 100.0 + 0.001 for x in shown]
        m.dsp.model.e_saved = list(saved)
        run(m, 3)
        return m

    def restart_now(m):
        _dr_trigger(m)
        took = _dr_wait(m, 45)
        run(m, 25)
        return took

    for name, img in (("image", image), ("control V3.60", V360)):
        m = start(img, ee)
        check("energy (%s): the controller shows the DSPs' counters" % name, blk(m) == shown, blk(m))
        took = restart_now(m)
        raw = m.dsp.model.energy_counts()
        check("energy (%s): after the restart the DSPs are back at their saved values" % name, took is not None and raw == saved, (took, raw))
        if img != image:
            check("control: V3.60 shows them, lower than before the restart", blk(m) == saved, blk(m))
            continue
        check("after a daily restart no counter went back", blk(m) == shown, blk(m))
        m.dsp.model.e[2] += 0.25                                 # 0.25 kWh more bought
        m.dsp.model.e[5] += 0.10
        run(m, 3)
        want = [0, 0, 3030, 0, 1200, 1778, 0, 0]
        check("... and they count on from there", blk(m) == want, blk(m))
        m.dsp.model.e_saved = [0, 0, 2980, 0, 1150, 1740, 0, 0]  # the DSPs saved; then a second restart
        m.mem.write8(m.syms.addr("g_storageMode"), 3)            # Passive again: standby, as the daily restart wants
        run(m, 15)
        took = restart_now(m)
        check("a second restart the same day: nothing goes back", took is not None and blk(m) == want, (took, blk(m)))
        day = m.mem.read8(m.syms.addr("g_clockBcd") + 4)
        m.eeprom.save()
        with open(m.ee_path, "rb") as f:
            ee2 = bytearray(f.read())
        # the DSPs start a new day (they clear when the day in the frames changes): the offsets end
        new = 0x28 if day != 0x28 else 0x27                      # in the clock chip too: the firmware reads it once a minute
        m.rtc.offset += 86400 * ((new >> 4) * 10 + (new & 15) - (day >> 4) * 10 - (day & 15))
        for i in range(6):                                       # the clock task may write the old day once more
            m.mem.write8(m.syms.addr("g_clockBcd") + 4, new)
            run(m, 1)
            if not any(m.dsp.model.energy_counts()):
                break
        run(m, 2)
        cleared = m.dsp.model.energy_counts()
        m.dsp.model.e[5] = 0.031
        run(m, 3)
        check("another day in the controller's clock: the DSPs clear their counters, the controller follows, no old offset",
              cleared == [0] * 8 and blk(m) == [0, 0, 0, 0, 0, 3, 0, 0], (cleared, blk(m)))
        # a start the next day: the saved counters are yesterday's and are not added
        a = 0x2200 + 32
        stamp = int.from_bytes(ee2[a:a + 4], "little")
        check("the saved block carries today's date", stamp & 0xFF == day and ee2[0x2200 + 8:0x2200 + 12] == (3030).to_bytes(4, "little"),
              (hex(stamp), day))
        other = stamp ^ 0x00010000                               # another month
        words = [int.from_bytes(ee2[0x2200 + 4 * i:0x2204 + 4 * i], "little") for i in range(8)] + [other]
        rec = b"".join(w.to_bytes(4, "little") for w in words + [sum(words) & 0xFFFFFFFF])
        for base in (0x2200, 0x6200):
            ee2[base:base + 40] = rec
        m = machine(image, bytes(ee2))
        m.dsp.model.load_w = 0
        m.dsp.model.e = [x / 100.0 + 0.001 for x in (0, 0, 12, 0, 0, 7, 0, 0)]
        m.dsp.model.e_saved = [0, 0, 12, 0, 0, 7, 0, 0]
        run(m, 30)
        check("a start with saved counters of another date: the DSPs' values are shown as they are",
              blk(m) == [0, 0, 12, 0, 0, 7, 0, 0], blk(m))
        alive(m, "energy")
    _midnight_pv(image, ee)
    _new_year(image, ee)
    _month_end(image, ee)
    _clear_prod(image, ee)


def _new_year(image, ee):
    """New Year and the date stamp (g_lastDateStamp, EEPROM 0x57): at midnight the yearly history moves back one
    year (Task09); the first start after it must not move it again. Sofar stamped the day that ended, and the first
    DSP exchange after a start redoes the month / year when the stamp differs: the history moved a second time
    (last year 0, its total under the year before). The same with the DSPs silent over midnight. A controller
    that was off at midnight catches up exactly once at its start; Sofar's Task08 could stamp the new date before
    the first exchange looked (it depends on where the clock chip's second falls), and then the year never moved:
    checked at two start phases. (No control: in Sofar's V3.60 both depend on that phase.) Two more: a start late on
    1 January with the DSPs silent through the next midnight (Task09's stamp must not cancel the catch-up still
    owed; also with DSPs that answer while every exchange fails: Energy_Update's stamp), and a restart just before New
    Year whose first exchange falls inside the midnight pass (the exchange must leave the year to Task09: it moved
    twice)."""
    bcd = lambda v: v // 10 << 4 | v % 10                         # noqa: E731

    def at(m, y, mo, d, hh, mi, ss):
        s = m.syms.addr
        m.rtc.offset += time.mktime((y, mo, d, hh, mi, ss, 0, 0, -1)) - time.mktime(m.rtc.now())
        for off, v in ((0, ss), (1, mi), (2, hh), (4, d), (5, mo), (6, y % 100)):
            m.mem.write8(s("g_clockBcd") + off, bcd(v))
        m.mem.write8(s("g_dailyRestartDone"), 1)                 # Sofar's daily restart: done today

    def state(m):
        s = m.syms.addr
        y = [m.mem.read32(s("g_energyYearly") + 4 * i) for i in range(3)]
        stamp = bytes(m.mem.read8(s("g_lastDateStamp") + i) for i in range(4, 7))
        return m.mem.read8(s("g_yearRecIdx")), [bool(v) for v in y], stamp, bytes(m.eeprom.data[0x5B:0x5E])

    def year_end(img, silent=False):
        m = machine(img, ee)
        m.dsp.model.load_w = 0
        run(m, 20)
        at(m, 2026, 12, 31, 23, 58, 30)
        m.mem.write32(m.syms.addr("g_pvEnergyYearBase"), 50000)  # this year: 500 kWh
        if silent:
            run(m, 20)
            m.dsp.online = False                                 # the DSPs silent over midnight
        run(m, 120 if not silent else 100)                       # 00:00:30
        mid = state(m)
        m.dsp.online = True
        m.reboot("test")
        run(m, 60)
        return mid, state(m), m.reboots
    new = bytes([0x01, 0x01, 0x27])
    (i0, y0, st0, ee0), (i1, y1, _, _), rb = year_end(image)
    check("New Year: at midnight the stamp is 1 January (RAM and EEPROM); a restart then leaves the yearly history "
          "where midnight put it (last year's total in slot 1)",
          st0 == ee0 == new and y0 == [False, True, False] and (i1, y1) == (i0, y0) and rb == 1,
          (i0, y0, st0.hex(), ee0.hex(), i1, y1, rb))
    (s0, sy0, sst0, _), (s1, sy1, _, _), rb = year_end(image, silent=True)
    check("New Year with the DSPs silent over midnight: moved at midnight, stamped 1 January, the restart moves nothing",
          sst0 == new and sy0 == [False, True, False] and (s1, sy1) == (s0, sy0) and rb == 1, (s0, sy0, sst0.hex(), s1, sy1, rb))
    got = []
    for phase in (15, 15.45):                                    # where the clock chip's second falls at the start
        m = machine(image, ee)
        run(m, 20)
        at(m, 2026, 12, 31, 23, 58, 30)
        run(m, phase)
        i0 = state(m)[0]
        at(m, 2027, 1, 1, 0, 10, 0)                              # off over midnight, on again at 00:10
        m.reboot("test")
        run(m, 60)
        i1, _, st1, _ = state(m)
        m.reboot("test")
        run(m, 60)
        got.append((i0, i1, st1.hex(), state(m)[0], m.reboots))
    check("New Year with the controller off at midnight: its start moves the history once, a second start not "
          "(two start phases)", all(i1 == (i0 - 1) % 20 and st1 == new.hex() and i2 == i1 and r == 2
                                    for i0, i1, st1, i2, r in got), got)

    def before_new_year():
        m = machine(image, ee)
        m.dsp.model.load_w = 0
        run(m, 20)
        at(m, 2026, 12, 31, 23, 58, 30)
        m.mem.write32(m.syms.addr("g_pvEnergyYearBase"), 50000)
        run(m, 15)
        return m, state(m)[0]
    m, i0 = before_new_year()
    at(m, 2027, 1, 1, 23, 58, 30)                                # off over New Year, on again late on 1 January ...
    m.dsp.online = False                                         # ... with the DSPs silent through the next midnight
    m.reboot("test")
    run(m, 120)
    mid = state(m)
    m.dsp.online = True
    run(m, 60)
    i1 = state(m)[0]
    m.reboot("test")
    run(m, 60)
    i2 = state(m)[0]
    check("New Year, controller off at midnight and the DSPs silent through the next midnight after its start: the "
          "first exchange still moves the history once, a second start not",
          i1 == (i0 - 1) % 20 and i2 == i1 and m.reboots == 2, (i0, mid[0], mid[2].hex(), i1, i2, m.reboots))
    m, i0 = before_new_year()                                    # the same, but the DSPs answer and every exchange
    at(m, 2027, 1, 1, 23, 59, 25)                                # fails (a bad header: dspReplied set, so Task08 sets
    ex, flags = m.syms.addr("ILink_Exchange") & ~1, m.syms.addr("g_sysFlags")   # dspAlive, no linkStarted); under the

    def broken(c):
        m.mem.write8(flags, m.mem.read8(flags) | 0x04)           # b0.dspReplied
        c.r[0] = 1
        return True                                              # not run: failed
    st = state(m)[2]                                             # the stamp midnight must leave alone
    m.reboot("test")
    m.cpu.hooks[ex] = broken                                     # after the reboot (it builds a new CPU); 60 s link
    run(m, 50)                                                   # watchdog's restart: midnight 35 s after the start
    mid = state(m) + (m.reboots,)
    del m.cpu.hooks[ex]
    m.cpu.cache.pop(ex, None)
    run(m, 60)
    i1 = state(m)[0]
    m.reboot("test")
    run(m, 60)
    i2 = state(m)[0]
    check("... and with the DSPs answering but every exchange failing through that midnight (Energy_Update must not "
          "stamp either): the first good exchange moves the history once, a second start not",
          mid[4] == 1 and mid[2] == st and i1 == (i0 - 1) % 20 and i2 == i1 and m.reboots == 2,
          (i0, mid[0], mid[2].hex(), mid[4], i1, i2, m.reboots))
    got = []
    for lead in (0.5, 0.95):                                     # the DSPs answer this long after second :59
        m, i0 = before_new_year()
        at(m, 2026, 12, 31, 23, 59, 30)
        m.dsp.online = False
        m.reboot("test")
        clk = m.syms.addr("g_clockBcd")
        for _ in range(4000):                                    # until 23:59:59
            if m.mem.read8(clk) == 0x59:
                break
            run(m, 0.02)
        run(m, lead)
        m.dsp.online = True
        run(m, 30)
        i1 = state(m)[0]
        m.reboot("test")
        run(m, 60)
        got.append((lead, i0, i1, state(m)[0], m.reboots))
    check("New Year, restart just before midnight, the first exchange inside the midnight pass: the history moves once",
          all(i1 == (i0 - 1) % 20 and i2 == i1 and r == 2 for _, i0, i1, i2, r in got), got)


def _clear_prod(image, ee):
    """Clear Production Data (the menu's, function 0x33's and 0x30's jobs in Task08) leaves today's date in the date
    stamp: a restart on the same day must not take the day for a new year and move the yearly history"""
    s = None
    for name, job in (("the menu", None), ("function 0x33", (4, 1)), ("function 0x30", (0, 0x40))):
        m = machine(image, ee)
        s = m.syms.addr
        m.dsp.model.load_w = 0
        m.mem.write8(s("g_dailyRestartDone"), 1)
        run(m, 20)
        if job:
            f = s("g_stateFlags") + job[0]
            m.mem.write8(f, m.mem.read8(f) | job[1])
            run(m, 4)
        else:
            _key(m, "back")
            _handler(m, "Menu_ClearProd", 4)
        today = bytes(m.mem.read8(s("g_clockBcd") + i) for i in (4, 5, 6))
        stamp = bytes(m.mem.read8(s("g_lastDateStamp") + i) for i in (4, 5, 6))
        kept = bytes(m.eeprom.data[0x5B:0x5E]), bytes(m.eeprom.data[0x405B:0x405E])
        zero = m.mem.read32(s("g_energyYearly"))
        idx = m.mem.read8(s("g_yearRecIdx"))
        moved = []
        a = s("Energy_ShiftYears") & ~1
        m.reboot("test")
        m.cpu.hooks[a] = lambda c, moved=moved: moved.append(1) and False
        m.cpu.cache.pop(a, None)
        run(m, 40)
        check("Clear Production Data (%s): the date stamp is today's, a restart on that day does not move the yearly history" % name,
              stamp == today and kept == (today, today) and zero == 0 and not moved and m.mem.read8(s("g_yearRecIdx")) == idx
              and m.reboots == 1, (today.hex(), stamp.hex(), kept, zero, moved, idx, m.mem.read8(s("g_yearRecIdx")), m.reboots))


def _month_end(image, ee):
    """A month end after a start with energy in the DSPs' counters: the day is added once to the week, year and lifetime"""
    m = machine(image, ee)
    s = m.syms.addr
    m.dsp.model.load_w = 0
    at = time.mktime((2026, 1, 31, 10, 0, 0, 0, 0, -1))          # the start on the last day of January
    m.rtc.offset += at - time.mktime(m.rtc.now())
    m.dsp.model.e_saved = [0, 980, 1050, 0, 0, 70, 0, 0]
    m.dsp.model.e = [x / 100.0 + 0.001 for x in m.dsp.model.e_saved]
    m.mem.write8(s("g_dailyRestartDone"), 1)
    run(m, 20)
    blk = lambda k: [m.mem.read32(s("g_energyStats") + 40 * k + 4 * i) for i in range(8)]   # noqa: E731
    today = blk(0)
    # as after a start on the 31st with the saved date of that day: the counters of the hello wait for a new date
    hello = lambda: [m.mem.read32(s("g_dspEnergyAtHello") + 4 * i) for i in range(8)]       # noqa: E731
    for i in range(8):
        m.mem.write32(s("g_dspEnergyAtHello") + 4 * i, today[i])
    m.mem.write32(s("g_energyStatsDate"), 0x26010031)
    m.rtc.offset += time.mktime((2026, 1, 31, 23, 58, 30, 0, 0, -1)) - time.mktime(m.rtc.now())
    for off, v in ((0, 0x30), (1, 0x58), (2, 0x23), (4, 0x31), (5, 1), (6, 0x26)):
        m.mem.write8(s("g_clockBcd") + off, v)
    m.mem.write8(s("g_dailyRestartDone"), 1)
    run(m, 80)
    before = {k: blk(k) for k in (1, 3, 4)}
    pending = hello() == today and any(today)
    run(m, 20)
    date = [m.mem.read8(s("g_clockBcd") + i) for i in (5, 4)]
    grew = {k: [b - a for a, b in zip(before[k], blk(k))] for k in (3, 4)}
    check("month end: the year and the lifetime grow by the day, once (Sofar's: also by the DSPs' counters of the start)",
          pending and today[1] == 980 and date == [2, 1] and grew[3] == today and grew[4] == today and blk(2) == [0] * 8 and m.reboots == 0,
          (pending, today, date, grew, blk(2), m.reboots))
    # the controller was off over midnight (the date is yesterday's), then the DSPs say hello twice on the same day
    m.mem.write32(s("g_energyStatsDate"), 0x26010031)
    grew = []
    for _ in range(2):
        t = blk(4)
        for i in range(8):
            m.mem.write32(s("g_dspEnergyAtHello") + 4 * i, 100 + i)
        run(m, 3)
        grew.append([b - a for a, b in zip(t, blk(4))])
    check("off over midnight: the DSPs' counters are booked once, not again at a second hello of that day",
          grew == [[100 + i for i in range(8)], [0] * 8], grew)
    m.mem.write32(s("g_energyStats") + 40 * 4 + 4 * 5, 30000000)  # lifetime load 30,000 kWh
    calib = m.mem.read8(s("g_energyCalib") + 5)
    seen, a = [], s("Energy_FormatKwh") & ~1
    m.cpu.hooks[a] = lambda c: seen.append(c.r[0]) and False
    m.cpu.cache.pop(a, None)
    if not m.backlight:
        _key(m, "back")
    _key(m, "back")
    _handler(m, "Menu_Main_OkEnergyStat", 1)
    for _ in range(4):
        _key(m, "down")
    want = 30000000 * calib // 100
    check("Energy Statistic: a lifetime load of 30,000 kWh is shown (Sofar's: wrong above 21,474 kWh)",
          any(want <= v <= want + 100 for v in seen), (want, seen[-12:]))


def _midnight_pv(image, ee):
    """At midnight the month and year PV bases take the day that ended (g_energyDaily[d - 1], written at 23:59:50),
    without a restart: a day in the middle of a month, the 1st, and the last day (the month starts again at 0)"""
    m = machine(image, ee)
    s = m.syms.addr
    m.mem.write8(s("g_dailyRestartDone"), 1)                     # whatever the host's time of day
    m.dsp.model.load_w = 0
    run(m, 20)
    daily = lambda i: m.mem.read16(s("g_energyDaily") + 2 * i)  # noqa: E731
    bcd = lambda v: v // 10 << 4 | v % 10                         # noqa: E731
    for day, last in ((15, False), (1, False), (30, True)):      # June 2026: 30 days
        at = time.mktime((2026, 6, day, 23, 58, 30, 0, 0, -1))
        m.rtc.offset += at - time.mktime(m.rtc.now())
        for off, v in ((0, 0x30), (1, 0x58), (2, 0x23), (4, bcd(day)), (5, 0x06), (6, 0x26)):
            m.mem.write8(s("g_clockBcd") + off, v)
        m.mem.write8(s("g_dailyRestartDone"), 1)                 # Sofar's daily restart: done today (it would count again)
        for i in range(31):
            m.mem.write16(s("g_energyDaily") + 2 * i, 1000 + i)  # day i + 1: 10.00 + i * 0.01 kWh
        m.mem.write32(s("g_pvEnergyMonthBase"), 50000)
        m.mem.write32(s("g_pvEnergyYearBase"), 900000)
        pv = 2000 + day                                          # today's PV, 0.01 kWh (the DSP model sends none)
        m.mem.write16(s("g_invStatus") + 0x32, pv)               # g_invStatus.pvToday
        run(m, 85)                                               # 23:59:55, after the 23:59:50 write of today's value
        ended = daily(day - 1)
        before = [m.mem.read32(s(n)) for n in ("g_pvEnergyMonthBase", "g_pvEnergyYearBase")]
        run(m, 13)                                               # 00:00:08, before the daily restart's 00:05
        got = [m.mem.read32(s(n)) for n in ("g_pvEnergyMonthBase", "g_pvEnergyYearBase")]
        new_day = m.mem.read8(s("g_clockBcd") + 4)
        want = [0 if last else before[0] + ended, before[1] + ended]
        check("midnight after June %d without a restart: the month and year PV take that day (%d)%s"
              % (day, ended, ", the month starts again at 0" if last else "")
              + " (Sofar's: the day before, none after the 1st)",
              got == want and ended == pv and before == [50000, 900000] and new_day == bcd(1 if last else day + 1) and m.reboots == 0,
              (before, got, want, ended, hex(new_day), m.reboots))


def eps(image):
    """a low cell while EPS (backup) runs: the DSPs are sent SOC 0 and stop by their own rule"""
    ee, _, _ = base_eeprom(image)
    e = put(put(ee, 0x3E10, LIMITS), 0x35, b"U")           # cell limits on (3.145 V), EPS Mode on
    m = machine(image, e, sd_image=firmware_card({"README.txt": b"x"}), sd_inserted=True)
    m.cell = [3300, 3320]
    send = m.can2.send_frame
    m.can2.send_frame = lambda cid, data, *a, **k: send(
        cid, struct.pack("<HHHH", *m.cell, 297, 299) if cid == 0x373 else data, *a, **k)
    md = m.dsp.model
    md.depth_off = 80                             # a real DSP holds it in its EEPROM
    md.load_w = 600
    run(m, 70)
    soc = lambda: int(m.battery.soc)
    md.outage = True
    run(m, 15)
    check("grid gone: EPS runs (state 5), the DSPs have the battery's SOC and a discharge limit",
          md.run_state(m.battery) == 5 and abs(md.arm_soc - soc()) <= 1 and md.arm_dis_a > 10, (md.run_state(m.battery), md.arm_soc, md.arm_dis_a))
    m.cell[0] = 3100
    run(m, 12)
    reg = lambda: struct.unpack(">H", ask(m, 3, 0x210, 1)[3:5])[0]
    check("low cell in EPS: SOC 0 to the DSPs, the discharge limit untouched, EPS still on, register 0x210 the real SOC, "
          "home screen \"Low cell: EPS stops\"",
          md.arm_soc == 0 and md.arm_dis_a > 10 and md.run_state(m.battery) == 5 and md.eps_byte == 0x55 and abs(reg() - soc()) <= 1
          and resume_text(m) == "Low cell: EPS stops", (md.arm_soc, md.arm_dis_a, md.run_state(m.battery), reg(), resume_text(m)))
    run(m, 30)
    check("... EPS still runs 40 s later (the DSPs take 50 s)", md.run_state(m.battery) == 5, md.run_state(m.battery))
    run(m, 30)
    check("... then the DSPs stop: Fault with GridUVP (no grid, EPS disabled; as on the inverter 2026-12-05), the limit is 0 A, "
          "EPS reported disabled, the battery's SOC is sent again",
          md.run_state(m.battery) == 6 and md.faults()[0] & 2 and md.arm_dis_a == 0 and md.eps_byte == 0xAA and abs(md.arm_soc - soc()) <= 1 and abs(reg() - soc()) <= 1,
          (md.run_state(m.battery), md.arm_dis_a, md.eps_byte, md.arm_soc, reg()))
    m.cell[0] = 3300                              # the cell recovers without the load
    run(m, 120)
    blk = ce_block(m)
    up = (blk[0] << 16 | blk[1]) if blk else -1
    check("... and stay there while the block holds (the cell is back at 3.300 V); Sofar's daily restart, due at the first "
          "Standby of the day, does not come",
          md.run_state(m.battery) == 6 and md.arm_dis_a == 0 and md.dis_refused and up > 200, (md.run_state(m.battery), md.arm_dis_a))
    check("... home screen: \"Low cell: no EPS\"", resume_text(m) == "Low cell: no EPS", resume_text(m))
    m.mem.write8(m.syms.addr("s_protDisBlock"), 0)    # the block ends (in fact 30 minutes after the last low reading)
    run(m, 60)
    check("the block is over, still no grid: the discharge limit is back, but EPS stays disabled and does not start again",
          md.arm_dis_a > 10 and md.eps_byte == 0xAA and md.run_state(m.battery) == 6 and resume_text(m) == "Low cell: no EPS",
          (md.arm_dis_a, md.eps_byte, md.run_state(m.battery), resume_text(m)))
    md.outage = False
    run(m, 6)
    check("grid back for 6 s: EPS still disabled", md.eps_byte == 0xAA, md.eps_byte)
    run(m, 14)
    check("grid back for 20 s: EPS enabled again, the home screen line is gone", md.eps_byte == 0x55 and resume_text(m) != "Low cell: no EPS",
          (md.eps_byte, resume_text(m)))
    m.sd.f.flush()
    raw = open(m.sd.path, "rb").read()
    check("event log on the card: the lines \"CE EPS low cell ..\", \"CE EPS stopped by DSPs ..\" and \"CE EPS allowed again ..\"",
          b"CE EPS low cell 3.100V: SOC 0 to DSPs, is " in raw and b"CE EPS stopped by DSPs after" in raw and b"CE EPS allowed again: grid back" in raw,
          [x for x in raw.split(bytes([10])) if b"CE EPS" in x][:4])
    alive(m, "eps")

    # the block ends while EPS still runs (the cell recovered): the battery's SOC again, no stop
    m = machine(image, e, sd_image=firmware_card({"README.txt": b"x"}), sd_inserted=True)
    m.cell = [3300, 3320]
    send2 = m.can2.send_frame
    m.can2.send_frame = lambda cid, data, *a, **k: send2(
        cid, struct.pack("<HHHH", *m.cell, 297, 299) if cid == 0x373 else data, *a, **k)
    md = m.dsp.model
    md.depth_off = 80
    run(m, 70)
    md.outage = True
    run(m, 10)
    m.cell[0] = 3100
    run(m, 12)
    a = md.arm_soc
    m.mem.write8(m.syms.addr("s_protOn"), 0)      # the user switches the protections off
    run(m, 8)
    check("the protection switched off in EPS: SOC 0, then the battery's SOC again; EPS runs on",
          a == 0 and abs(md.arm_soc - m.battery.soc) <= 1 and md.run_state(m.battery) == 5, (a, md.arm_soc, md.run_state(m.battery)))

    # control: without EPS (on the grid) nothing changes: the SOC is the battery's, the limit goes to 0 A
    m = start(image, put(ee, 0x3E10, LIMITS))
    m.cell[0] = 3100
    run(m, 12)
    check("control, on the grid: a low cell gives 0 A and the battery's SOC",
          m.dsp.model.arm_dis_a == 0 and abs(m.dsp.model.arm_soc - m.battery.soc) <= 1, (m.dsp.model.arm_dis_a, m.dsp.model.arm_soc))

    # the grid goes away while the block holds (seen on an inverter): EPS does not start, and the screen says why
    m = machine(image, e, sd_image=firmware_card({"README.txt": b"x"}), sd_inserted=True)
    m.cell = [3300, 3320]
    send3 = m.can2.send_frame
    m.can2.send_frame = lambda cid, data, *a, **k: send3(
        cid, struct.pack("<HHHH", *m.cell, 297, 299) if cid == 0x373 else data, *a, **k)
    md = m.dsp.model
    md.depth_off = 80
    run(m, 70)
    m.cell[0] = 3100
    run(m, 12)
    m.cell[0] = 3300
    check("on the grid with the block on: no line about EPS", md.arm_dis_a == 0 and resume_text(m) != "Low cell: no EPS", (md.arm_dis_a, resume_text(m)))
    md.outage = True
    run(m, 25)
    check("the grid goes away while the block holds: EPS does not start, home screen \"Low cell: no EPS\"",
          md.eps_byte == 0xAA and md.run_state(m.battery) != 5 and resume_text(m) == "Low cell: no EPS", (md.eps_byte, md.run_state(m.battery), resume_text(m)))
    m.mem.write8(m.syms.addr("s_protDisBlock"), 0)
    run(m, 30)
    check("... nor when the block ends without the grid", md.eps_byte == 0xAA and md.run_state(m.battery) != 5, (md.eps_byte, md.run_state(m.battery)))
    md.outage = False
    run(m, 20)
    m.sd.f.flush()
    raw = open(m.sd.path, "rb").read()
    check("... grid back: EPS enabled again; event log: \"CE EPS not started ..\" and \"CE EPS allowed again ..\"",
          md.eps_byte == 0x55 and b"CE EPS not started: low cell block" in raw and b"CE EPS allowed again" in raw,
          (md.eps_byte, [x for x in raw.split(bytes([10])) if b"CE EPS" in x][:4]))


# ----------------------------------------------------------------------------------- batmsg
def batmsg(image):
    """the battery's own protection messages"""
    ee, _, _ = base_eeprom(image)
    card = lambda: dict(sd_image=firmware_card({"README.txt": b"x"}), sd_inserted=True)

    def log(m):
        m.sd.f.flush()
        v = FatVolume(m.sd.path)
        raw = b"".join(v.read_file(e) for n, e in v.walk() if "EV_" in n.upper() and n.upper().endswith(".CSV"))
        v.close()
        return [x[9:].decode("ascii", "replace").strip() for x in raw.split(b"\n") if x[8:19] == b",CE battery"]

    def row1(m, secs=4):
        """every text drawn on row 1 of the screen in that time"""
        A, cpu, seen = m.syms.addr, m.cpu, set()
        draw = A("LCD_DrawText") & ~1
        prev = cpu.hooks.get(draw)

        def hook(c):
            if c.r[1] & 0xFF == 1:
                seen.add(bytes(m.mem.read8(c.r[2] + i) for i in range(40)).split(b"\0")[0].decode("ascii", "replace").strip())
            return prev(c) if prev else False
        cpu.hooks[draw] = hook
        cpu.cache.pop(draw, None)
        run(m, secs)
        if prev:
            cpu.hooks[draw] = prev
        else:
            del cpu.hooks[draw]
        cpu.cache.pop(draw, None)
        return seen

    def clear(m):
        m.battery.alarm = [0, 0, 0, 0]
        run(m, 34)

    m = machine(image, ee, **card())
    run(m, 70)
    led = lambda: m.mem.read8(m.syms.addr("g_ledMode2"))
    head = lambda: m.mem.read8(m.syms.addr("g_eventRingHead"))
    reg = lambda: struct.unpack(">H", ask(m, 3, 0x23D, 1)[3:5])[0]
    led0 = led()
    check("no protection: no message, no line on the card", sv(m, "s_batMsgOn") == 0 and log(m) == [], log(m))
    m.battery.alarm = [0x80 | 0x18 | 0x06, 0x09, 0, 0]
    run(m, 5)
    check("all seven at once: the internal fault is named", resume_text(m) == "Battery: internal fault" and sv(m, "s_batMsgOn") == 0x7F,
          (resume_text(m), sv(m, "s_batMsgOn")))
    run(m, 8)
    got = log(m)
    check("... one line each on the card, with the values", len(got) == 7 and got[0].startswith("CE battery internal fault: cells ")
          and all("V, " in x and "C, " in x and "A, SOC " in x for x in got) and "discharge over current" in got[5] and "charge over current" in got[6],
          got)
    clear(m)
    run(m, 8)
    got = log(m)
    check("... and one each when they have ended", len(got) == 14 and all(" ended " in x and " after " in x for x in got[7:])
          and sv(m, "s_batMsgOn") == 0 and "Battery:" not in resume_text(m), (got[7:], resume_text(m)))
    for bits, text in (((2, 0), "over voltage"), ((4, 0), "under voltage"), ((8, 0), "too hot"), ((0x10, 0), "too cold"),
                       ((0x80, 0), "over current"), ((0, 1), "over current"), ((0, 8), "internal fault")):
        m.battery.alarm = [bits[0], bits[1], 0, 0]
        e0 = head()
        run(m, 5)
        ok = resume_text(m) == "Battery: " + text
        if text == "over voltage":
            check("over voltage: the red LED is on; nothing new in Sofar's Event List and register 0x23D", head() == e0 and led0 == 1 and led() == 3 and reg() == 0,
                  (e0, head(), led0, led(), reg()))
            m.battery.alarm = [0, 0, 0, 0]
            run(m, 6)
            check("... the message stays 6 s after the bit went", resume_text(m) == "Battery: over voltage", resume_text(m))
            run(m, 9)
            check("... and is gone after 15 s, for the log it is still on", "Battery:" not in resume_text(m) and sv(m, "s_batMsgOn") == 2 and led() == 1,
                  (resume_text(m), sv(m, "s_batMsgOn"), led()))
        if text == "under voltage":
            check("under voltage: Sofar's event and LED as before", head() != e0 and led() != led0, (e0, head(), led()))
        check("home screen: Battery: %s" % text, ok, resume_text(m))
        clear(m)
    got = log(m)
    check("the hourly limit: ten messages, every one with its end, then one line \"more not logged\"",
          len([x for x in got if ": cells" in x]) == 10 and len([x for x in got if " ended " in x]) == 10
          and len([x for x in got if "more not logged" in x]) == 1, got)
    m.battery.alarm = [0, 0, 0xFF, 0xFF]
    run(m, 5)
    check("warnings alone: no message", sv(m, "s_batMsgOn") == 0 and "Battery: " not in resume_text(m), resume_text(m))
    clear(m)
    # the states of the inverter; row 1 is drawn by nobody else
    md = m.dsp.model
    m.battery.alarm = [2, 0, 0, 0]
    run(m, 5)
    want = {"Battery: over voltage"}
    check("row 1 shows only the message on the grid", row1(m) == want, row1(m))
    m.mem.write8(m.syms.addr("s_pauseOn"), 1)
    run(m, 2)
    check("... before PAUSED", row1(m) == want, row1(m))
    m.mem.write8(m.syms.addr("s_pauseOn"), 0)
    alive(m, "with a message on")

    # EPS, with and without
    m = machine(image, put(ee, 0x35, b"U"), **card())
    md = m.dsp.model
    md.load_w = 600
    run(m, 70)
    md.outage = True
    run(m, 15)
    m.battery.alarm = [4, 0, 0, 0]
    run(m, 5)
    check("in EPS: the message on row 1", md.run_state(m.battery) == 5 and row1(m) == {"Battery: under voltage"}, (md.run_state(m.battery), row1(m)))
    # a battery that goes silent
    run(m, 10)
    m.battery.online = False
    run(m, 16)
    got = log(m)
    check("the battery goes silent: the message ends, the card says so", sv(m, "s_batMsgOn") == 0 and len(got) == 2
          and "no data from battery since" in got[1] and 21 <= int(got[1].split(" after ")[1].split("s")[0]) <= 26, got)   # on for 23 s, not the 10 s of silence
    m.battery.online = True
    run(m, 10)
    got = log(m)
    check("... and back with the same protection: a new message", sv(m, "s_batMsgOn") == 4 and len(got) == 3 and ": cells" in got[2], got)

    # flapping every 4 s, then the type changes
    m = machine(image, ee, **card())
    run(m, 70)
    for i in range(10):
        m.battery.alarm = [2 * (i % 2 == 0), 0, 0, 0]
        run(m, 4)
    check("flapping for 40 s: one line, the text stays", len(log(m)) == 1 and resume_text(m) == "Battery: over voltage", (log(m), resume_text(m)))
    run(m, 35)
    got = log(m)
    check("... and one end, the time counted to the last one", len(got) == 2 and 30 <= int(got[1].split(" after ")[1].split("s")[0]) <= 40, got)
    m.battery.alarm = [2, 0, 0, 0]
    run(m, 5)
    check("another message after it", len(log(m)) == 3, log(m))
    step = m.syms.addr("CE_Task09_Step") & ~1                       # the emulated battery makes the type PYLON again: set it at the step
    m.cpu.hooks[step] = lambda c: (m.mem.write16(m.syms.addr("g_bms"), 5), False)[1]
    m.cpu.cache.pop(step, None)
    run(m, 4)
    check("another battery type: the message is gone at once, no line", sv(m, "s_batMsgOn") == 0 and len(log(m)) == 3, (sv(m, "s_batMsgOn"), log(m)))
    del m.cpu.hooks[step]
    m.cpu.cache.pop(step, None)

    # in the first minute, and over a restart
    m = machine(image, ee, **card())
    m.battery.alarm = [8, 0, 0, 0]
    run(m, 40)
    check("on at the start: shown, not yet on the card", resume_text(m) == "Battery: too hot" and log(m) == [], (resume_text(m), log(m)))
    run(m, 30)
    check("... after the first minute: \"(at start)\"", len(log(m)) == 1 and log(m)[0].startswith("CE battery too hot (at start): "), log(m))

    # a card put in while a message is on
    m = machine(image, ee, sd_image=firmware_card({"README.txt": b"x"}), sd_inserted=False)
    run(m, 65)
    m.battery.alarm = [8, 0, 0, 0]
    run(m, 40)
    m.sd.insert()
    run(m, 20)
    got = log(m)
    check("a card put in later: the line says since when", len(got) == 1 and re.match(r"CE battery too hot \(since \d\d:\d\d\): cells", got[0]) is not None, got)

    # no card: nothing hangs; the menus
    m = machine(image, ee)
    run(m, 65)
    m.battery.alarm = [2, 8, 0, 8]
    run(m, 5)
    alive(m, "no card")
    check("the home screen", resume_text(m) == "Battery: internal fault", resume_text(m))
    found = _extras(m, "CE_PylMenu_Open") and _go_line(m, "CE_Pyl_Show", 4)
    _key(m, "ok", 1)
    rows = _rows(m, lambda: (_key(m, "down", 2), run(m, 2)))
    check("Stack Details 3 of 4: Errors \"OV SYS\", Warnings \"COM\"", found and rows.get(6, "").split() == ["Errors", "OV", "SYS"]
          and rows.get(7, "").split() == ["Warnings", "COM"], rows)
    m.battery.alarm = [2, 0x80, 0, 0x80]
    run(m, 3)
    rows = _rows(m, lambda: run(m, 3))
    check("... bit 7 of the second byte is nothing", rows.get(6, "").split() == ["Errors", "OV"] and rows.get(7, "").split() == ["Warnings", "none"], rows)
    _key(m, "up", 2)
    run(m, 30)
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 2)))
    check("Module State: the message and since when", rows.get(0) == "Module State" and rows.get(6) == "Battery: over voltage"
          and re.fullmatch(r"since \d\d:\d\d \(\d+ min\)", rows.get(7, "")) is not None and rows.get(8) == "OK: per-module details", rows)
    m.battery.alarm = [0, 0, 0, 0]
    rows = _rows(m, lambda: run(m, 34))
    check("... afterwards its own notes again", "Battery:" not in rows.get(6, "") and "since" not in rows.get(7, ""), rows)
    m.battery.pace = True                                        # EcoWorthy: the same bits, "pN", 8 bytes
    m.battery.alarm = [4, 0, 4, 0]
    rows = _rows(m, lambda: run(m, 6))
    check("a Pace BMS: under voltage is named too", rows.get(6) == "Battery: under voltage", rows)

    # the number of the module, from 0x37A..0x37F
    from emu.bms import Pack
    m = machine(image, ee, **card())
    b = m.battery
    b.firmware = (2, 3)
    b.packs = [Pack("US2000", 60) for _ in range(12)]
    run(m, 70)
    for n, cond, text in ((5, "Over temperature", "Battery 5: too hot"), (2, "Under temperature", "Battery 2: too cold"),
                          (3, "Over voltage", "Battery 3: over voltage"), (4, "Under voltage", "Battery 4: under voltage"),
                          (6, "Discharge over current", "Battery 6: over current"), (7, "Charge over current", "Battery 7: over current"),
                          (1, "Fault (error code)", "Battery 1: internal fault"), (12, "Fault (error code)", "Battery 12: module fault")):
        b.packs[n - 1].condition = cond
        run(m, 8)
        check("module %d, %s: \"%s\"" % (n, cond, text), resume_text(m) == text, resume_text(m))
        b.packs[n - 1].condition = "OK"
        run(m, 34)
    got = log(m)
    check("... the SD lines name it too, beginning and end", got[0].startswith("CE battery 5 too hot: cells ")
          and got[1].startswith("CE battery 5 too hot ended ") and got[-1].startswith("CE battery 12 internal fault ended "), got)
    b.packs[2].condition = b.packs[7].condition = "Over temperature"
    run(m, 8)
    one = resume_text(m)
    b.packs[2].condition = "OK"
    run(m, 5)
    check("... the red LED stays on for the second one", m.mem.read8(m.syms.addr("g_ledMode2")) == 3, m.mem.read8(m.syms.addr("g_ledMode2")))
    check("two modules: the first, then the other", (one, resume_text(m)) == ("Battery 3: too hot", "Battery 8: too hot"), (one, resume_text(m)))
    b.packs[8].condition = "Under temperature"
    run(m, 5)
    b.packs[7].condition = "OK"
    run(m, 5)
    check("two kinds, the first is over: the other one at once, the red LED stays on", resume_text(m) == "Battery 9: too cold"
          and m.mem.read8(m.syms.addr("g_ledMode2")) == 3, resume_text(m))
    b.packs[8].condition, b.packs[7].condition = "OK", "Over temperature"
    run(m, 3)
    for n in range(3):                                           # three warnings fill the battery's three places
        b.packs[n].condition = "High temperature alarm"
    run(m, 9)
    check("a module the battery no longer names: no old number", resume_text(m) == "Battery: too hot", resume_text(m))


# ----------------------------------------------------------------------------------- celog
EVLOG = bytes([0x43, 0x45, 1, 0x34, 0, 0, 0, 0x35])                # EEPROM 0x3E20: SD Card Event Log on


def celog(image):
    """what the Community Edition does by itself, on the SD card"""
    ee, _, _ = base_eeprom(image)
    on = put(put(ee, 0x3E10, LIMITS), 0x3E20, EVLOG)               # cell limits 3.550 / 3.145 V, the log on
    every = []

    def cells_by_hand(m):
        m.cell = [3300, 3320]
        send = m.can2.send_frame
        m.can2.send_frame = lambda cid, data, *a, **k: send(
            cid, struct.pack("<HHHH", *m.cell, 297, 299) if cid == 0x373 else data, *a, **k)

    def mk(e, secs=70):
        m = machine(image, e, sd_image=firmware_card({"README.txt": b"x"}), sd_inserted=True)
        cells_by_hand(m)
        run(m, secs)
        return m

    def log(m, what=b""):
        m.sd.f.flush()
        v = FatVolume(m.sd.path)
        raw = b"".join(v.read_file(e) for n, e in v.walk() if "EV_" in n.upper() and n.upper().endswith(".CSV"))
        v.close()
        # the text only: the readings follow after the comma
        got = [x[9:].split(b",")[0].decode("ascii", "replace") for x in raw.split(b"\n") if x[8:12] == b",CE " and what in x]
        every.extend(x for x in raw.split(b"\n") if x[8:12] == b",CE ")
        return got

    def w8(m, name, v):
        m.mem.write8(m.syms.addr(name), v)

    def hold_over(m, name):
        """the 30 minutes after the last reading over the limit are over"""
        m.mem.write32(m.syms.addr(name), (sv(m, "OSTime", 4) - 30 * 60 * 100 - 1) & 0xFFFFFFFF)

    # cell limits
    m = mk(on, 55)
    check("nothing in the first minute", log(m) == [], log(m))
    run(m, 15)
    check("an ordinary start: one line, with the reason", log(m) == ["CE log: inverter started (power on)"], log(m))
    m.cell[1] = 3560
    run(m, 8)
    m.cell[1] = 3400
    run(m, 22)
    hold_over(m, "s_protChgTick")
    run(m, 4)
    got = log(m)[1:]
    check("cell limit, charging: off, allowed again", len(got) == 2 and got[0] == "CE cell limit: charging off at cell 3.560V (limit 3.550V)"
          and re.fullmatch(r"CE cell limit: charging allowed again after \d+ s at cell 3\.400V", got[1]), got)
    m2 = mk(on)
    m2.cell[1] = 3560
    run(m2, 8)
    m2.cell[1] = 3400
    run(m2, 4)
    send = m2.can2.send_frame

    armed = []

    def zeros_after(cid, data, *a, **k):                          # right behind the frame that ends the block: one of zeros
        r = send(cid, data, *a, **k)
        if cid == 0x373 and armed:
            armed.clear()
            m2.cell = [0, 0]
            send(cid, data, *a, **k)
            m2.cell = [3300, 3400]
        return r
    m2.can2.send_frame = zeros_after
    hold_over(m2, "s_protChgTick")
    armed.append(1)                                              # the next 0x373 (3.400 V, hold over) ends the block
    run(m2, 4)
    got = [x for x in _ce_lines(m2) if "charging" in x]           # not through log(): not part of the every-line checks
    check("cell limit: a frame of zeros right after the one that ended the block: the line has no 0.000V reading",
          len(got) == 2 and "0.000V" not in got[1], got)
    m.cell = [3140, 3320]
    run(m, 8)
    m.mem.write16(m.syms.addr("s_protMin"), 3100)                  # as the menu does
    w8(m, "s_protDisBlock", 0)
    run(m, 3)
    got = log(m)[3:]
    check("cell limit, discharging: off; the limit edited", len(got) == 2 and got[0] == "CE cell limit: discharging off at cell 3.140V (limit 3.145V)"
          and re.fullmatch(r"CE cell limit: discharging block ended after \d+ s \(limit changed\)", got[1]), got)
    m.cell = [3090, 3320]
    run(m, 8)
    w8(m, "s_protOn", 0)
    run(m, 4)
    w8(m, "s_protOn", 1)
    run(m, 6)
    m.battery.online = False
    run(m, 16)
    got = log(m, b"block ended")[1:]
    check("... switched off; the battery silent", len(got) == 2 and got[0].endswith("(switched off)") and got[1].endswith("(no cell data)"), got)
    m.battery.online = True
    alive(m, "celog")
    w8(m, "s_protOn", 0)
    m.cell = [3300, 3320]
    run(m, 5)
    w8(m, "s_protOn", 1)
    m.cell[1] = 3560
    run(m, 8)
    n = len(log(m))
    w8(m, "s_protChgBlock", 0)                                     # the menu: the same limit saved again
    w8(m, "s_protChgCount", 0)
    run(m, 8)
    got = log(m)[n:]
    check("the same limit saved again while the cell is over it: not \"allowed again\"", len(got) == 2 and got[0].endswith("(starts again)")
          and "charging off" in got[1], got)

    # no card: what began and ended meanwhile is not told; an end while the card was out has its time
    m = machine(image, on, sd_image=firmware_card({"README.txt": b"x"}), sd_inserted=False)
    cells_by_hand(m)
    run(m, 5)
    w8(m, "s_pauseOn", 1)
    run(m, 70)
    w8(m, "s_pauseOn", 0)
    run(m, 5)
    m.cell[1] = 3560
    run(m, 20)
    path = firmware_card({"README.txt": b"x"})
    m.sd.insert(path)
    run(m, 12)
    got = log(m)
    check("card inserted later: the start, the limit with the time it began, nothing of the pause that is over",
          len(got) == 2 and got[0] == "CE log: inverter started (power on)" and re.fullmatch(r"CE cell limit: charging off \(since \d\d:\d\d\) at cell 3\.560V \(limit 3\.550V\)", got[1]), got)
    m.sd.eject()
    run(m, 5)
    w8(m, "s_protOn", 0)
    run(m, 25)
    m.sd.insert(path)
    run(m, 12)
    got = log(m)[2:]
    check("... the end while the card was out: with its time", len(got) == 1
          and re.fullmatch(r"CE cell limit: charging block ended after \d+ s \(at \d\d:\d\d\) \(switched off\)", got[0]), got)

    # the log does not change what the DSPs are told
    seen = []
    for log_on in (0, 1):
        m = mk(on if log_on else put(ee, 0x3E10, LIMITS))
        md, t = m.dsp.model, []
        for step in range(40):
            m.cell = [3300, 3560] if 4 <= step < 12 else [3100, 3320] if 24 <= step < 32 else [3300, 3320]
            w8(m, "s_pauseOn", 1 if 14 <= step < 20 else 0)
            run(m, 1)
            v = (md.arm_chg_a, md.arm_dis_a)
            if not t or t[-1] != v:
                t.append(v)
        seen.append(t)
    n = len(log(m))
    check("the limits sent to the DSPs: the same with the log on and off", seen[0] == seen[1] and len(seen[0]) >= 3 and n >= 5, (seen, n))

    # pause, the log switched off and on, the bus guard, the limit an hour
    m = mk(on)
    w8(m, "s_pauseOn", 1)
    run(m, 4)
    w8(m, "s_pauseOn", 0)
    run(m, 3)
    got = log(m)[1:]
    check("pause: both lines", len(got) == 2 and got[0] == "CE battery current paused" and re.fullmatch(r"CE battery current normal again after [3-6] s", got[1]), got)
    n = len(log(m))
    w8(m, "s_evLogOn", 0)
    w8(m, "s_pauseOn", 1)
    m.mem.write16(_sym(m, "s_guardCount"), 2)
    run(m, 20)
    check("log off: no line", len(log(m)) == n, log(m)[n:])
    w8(m, "s_evLogOn", 1)
    run(m, 4)
    got = log(m)[n:]
    check("log switched on while it is paused: one line, with the time it began; nothing about the guard before",
          len(got) == 1 and re.fullmatch(r"CE battery current paused \(since \d\d:\d\d\)", got[0]), got)
    w8(m, "s_evLogOn", 0)
    run(m, 3)
    w8(m, "s_pauseOn", 0)
    run(m, 3)
    w8(m, "s_evLogOn", 1)
    run(m, 3)
    check("log switched off before the end: no end line", len(log(m)) == n + 1, log(m)[n:])
    for c in (3, 4, 9):
        m.mem.write16(_sym(m, "s_guardCount"), c)
        run(m, 3)
    for _ in range(12):
        w8(m, "s_pauseOn", 1)
        run(m, 3)
        w8(m, "s_pauseOn", 0)
        run(m, 3)
    got = log(m)[n + 1:]
    check("bus guard: one line an hour, not counted with the others", [x for x in got if "guard" in x] == ["CE RS485 bus guard acted 3 times since the start"], got)
    check("ten beginnings an hour with their ends, then one line that says so",
          got.count("CE battery current paused") == 8 and sum("normal again" in x for x in got) == 8
          and got.count("CE log: more not logged for now") == 1 and got[-1] == "CE log: more not logged for now", got)

    # a rest of Soft charge
    m = mk(put(on, 0x3E50, SOFT))
    w8(m, "s_softSocRef", int(m.battery.soc))
    w8(m, "s_softRest", 1)
    run(m, 4)
    soc = int(m.battery.soc)
    m.battery.soc = soc - 5.5                                      # it runs down a little while it rests
    run(m, 12)
    got = log(m)[1:]
    check("Soft charge: the rest with its reason and the cells, the end with the SOC", len(got) == 2
          and got[0] == "CE Soft charge: rest (all cells full) cells 3.300 3.320V"
          and re.fullmatch(r"CE Soft charge: rest over after \d+ s at SOC %d" % (soc - 6), got[1]), got)
    m.battery.soc = soc
    m.cell[1] = 3560
    run(m, 8)
    a = (sv(m, "s_softRest"), log(m)[3:])
    m.cell[1] = 3400
    run(m, 3)
    hold_over(m, "s_protChgTick")
    run(m, 6)
    got = log(m)[3:]
    check("the cell limit also starts a rest: first only the limit, the rest when the limit is over and it goes on",
          a[0] == 5 and len(a[1]) == 1 and len(got) == 3 and "charging allowed again" in got[1] and got[2].startswith("CE Soft charge: rest (Max cell volt.)"), (a, got))
    m.cell[1] = 3560                                               # over the limit again while it rests
    run(m, 8)
    got = log(m)[6:]
    check("... the limit again during that rest: the rest is not over", len(got) == 1 and "charging off" in got[0], got)
    w8(m, "s_softOn", 0)
    run(m, 4)
    got = log(m)[7:]
    check("... Soft charge switched off: the reason", len(got) == 1 and re.fullmatch(r"CE Soft charge: rest over after \d+ s \(switched off\)", got[0]), got)

    # on before the start: a pause from the EEPROM
    m = mk(put(on, 0x3E30, PAUSE))
    run(m, 4)
    check("a pause that was on before the restart: \"(at start)\"", log(m) == ["CE log: inverter started (power on)", "CE battery current paused (at start)"], log(m))
    w8(m, "s_pauseOn", 0)
    run(m, 3)
    check("... its end: no duration, the beginning is not known", log(m)[2:] == ["CE battery current normal again"], log(m))

    # a battery message, the pause and the cell limit in the same second: none is lost
    n = len(log(m))
    m.battery.alarm = [8, 0, 0, 0]
    w8(m, "s_pauseOn", 1)
    m.mem.write16(_sym(m, "s_guardCount"), 1)
    run(m, 8)
    got = log(m)[n:]
    check("three lines due at once: all are written", len(got) == 3 and any("battery too hot" in x for x in got) and "CE battery current paused" in got
          and "CE RS485 bus guard acted 1 time since the start" in got, got)

    # a low cell in EPS: the block does not stop the battery there, and no line says so
    m = mk(put(on, 0x35, b"U"))
    md = m.dsp.model
    md.depth_off = 80
    md.outage = True
    run(m, 10)
    m.cell[0] = 3100
    run(m, 10)
    check("low cell in EPS: the EPS line, none that discharging is off", any("CE EPS low cell" in x for x in log(m)) and not any("cell limit" in x for x in log(m)), log(m))
    md.outage = False
    run(m, 25)
    got = [x for x in log(m) if "cell limit" in x]
    check("... the grid is back, the limit still holds: now discharging is off", len(got) == 1 and "discharging off at cell 3.100V" in got[0], (got, log(m)))

    # Run Once: on the menu's own path; stopped, and the time is up
    m = mk(on)
    m.mem.write8(_sym(m, "s_roMin"), 60)
    _ro_open(m)
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 4)
    st = _ro(m)
    got = log(m)[1:]
    check("Run Once: power and end", st[:2] == (5, RO_RUNNING) and len(got) == 1 and re.fullmatch(r"CE Run Once: charge \d+W until \d\d:\d\d", got[0]), (st, got))
    m.mem.write32(_sym(m, "s_roLeftS"), 1)
    run(m, 5)
    got = log(m)[2:]
    check("... ended by the time", len(got) == 1 and re.fullmatch(r"CE Run Once: ended after \d+ s \(time\)", got[0]), (got, _ro(m)))
    _ro_open(m)
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 4)
    m.mem.write32(_sym(m, "s_roEnd"), sv(m, "s_roEnd", 4) - 60)     # another run within a second
    run(m, 4)
    m.mem.write8(_sym(m, "s_roStopReq"), 1)
    run(m, 4)
    got = log(m)[3:]
    check("... another run in place of the first, then stopped: end, beginning, end", _ro(m)[1] == RO_STOPPED and len(got) == 4
          and ["until" in x for x in got] == [True, False, True, False] and got[3].endswith("(stopped)"), (got, _ro(m)))

    # Who may write to the card: Sofar's "clock set" line (Modbus function 2) is not written from the Wi-Fi
    # task (its 1 KB stack: FatFs plus nested interrupts) nor, as before, from RS485
    def evraw(m):
        m.sd.f.flush()
        v = FatVolume(m.sd.path)
        raw = b"".join(v.read_file(e) for n, e in v.walk() if "EV_" in n.upper() and n.upper().endswith(".CSV"))
        v.close()
        return raw
    m = mk(on, 20)
    clk = m.syms.addr("g_clockBcd")
    got = []
    for port, hh in ((0, 0x13), (3, 0x14)):                          # UART0 (Wi-Fi), UART3 (RS485)
        d = [m.mem.read8(clk + i) for i in (4, 5, 6)]                  # the same day: no new day's file
        q = bytes([0x88, 0x02, 0x50, 0, 0, 3, 0x00, 0x30, hh] + d)
        m.uart[port].feed(q + crc(q))
        run(m, 4)
        got.append(m.mem.read8(clk + 2))
    check("clock set by Modbus function 2 over Wi-Fi and RS485, with the event log on: set, and no line written "
          "from those tasks", got == [0x13, 0x14] and b"Calictime" not in evraw(m), (got, evraw(m).count(b"Calictime")))

    # An update has the card: Task09 neither checks it every 10 s nor writes event lines (the menu task
    # could interrupt it in the middle of a card access)
    m = mk(on, 20)
    prio = []
    cmd = m.sd._command
    m.sd._command = lambda c, a: (prio.append(m.mem.read8(m.syms.addr("OSPrioCur"))), cmd(c, a))[1]
    flags5 = m.syms.addr("g_stateFlags") + 5
    home = m.syms.addr("g_sysFlags")                                 # byte 0, bit 7: inHome
    m.mem.write8(home, m.mem.read8(home) & ~0x80)                    # in the menu, as for "Start Update"
    m.mem.write8(flags5, m.mem.read8(flags5) | 0x08)                 # serviceHold, as "Start Update" sets it
    lines = sv(m, "s_evLogLines", 2)
    run(m, 25)
    held = ([p for p in prio if p == 9], sv(m, "s_evLogLines", 2) - lines)   # Task08's energy file may come at a whole minute
    m.mem.write8(flags5, m.mem.read8(flags5) & ~0x08)
    prio.clear()
    run(m, 12)
    check("an update has the card: no card command from Task09 for 25 s, no event line; afterwards the 10 s card check again",
          held == ([], 0) and 9 in prio, (held, sorted(set(prio))))
    m.mem.write8(flags5, m.mem.read8(flags5) | 0x08)                 # serviceHold set (no path leaves it set now) ...
    m.mem.write8(home, m.mem.read8(home) | 0x80)                     # ... and the menu timed out to the home screen
    prio.clear()
    run(m, 12)
    left = 9 in prio
    m.mem.write8(flags5, m.mem.read8(flags5) & ~0x08)
    check("serviceHold left set on the home screen: the card is free again (the 10 s card check runs)", left, sorted(set(prio)))
    prio.clear()
    w8(m, "s_idleForReset", 1)                                       # the 0 A wait before an update: the flag is off then
    run(m, 12)
    w8(m, "s_idleForReset", 0)
    check("... and none during the 0 A wait before an update (update flag off)", 9 not in prio, sorted(set(prio)))   # Task08: see above

    ce = [x for x in every if b"CE battery " not in x or b"current" in x]
    ce = [x for x in ce if b"CE EPS" not in x]
    check("no comma in the new texts: the 14 readings follow the text; under 200 characters", ce and all(x.count(b",") == ce[0].count(b",") and len(x) < 200 for x in ce),
          [x for x in ce if x.count(b",") != ce[0].count(b",")][:3])


# ----------------------------------------------------------------------------------- rstwhy
def rstwhy(image):
    """why did it restart (gcc/port/ce_menu.c, CE_Rr_Step)"""
    ee, _, _ = base_eeprom(image)

    def regs(m):
        r = ask(m, 3, 0x1288, 2)
        return struct.unpack(">HH", r[3:7]) if r and len(r) >= 9 else r

    def page3(m, full=False):
        """Community Extras -> System Information, page 3 (Down twice; Up twice from page 1 too): last restart, uptime before"""
        _extras(m, "CE_BuildInfo")
        _key(m, "down")
        rows = _rows(m, lambda: _key(m, "down"))
        _key(m, "down", 2)                                        # page 4, page 1 again
        _key(m, "up")                                             # Up from page 1: page 4
        up = _rows(m, lambda: _key(m, "up"))                      # ... and page 3
        _back_to(m, "CE_Extras")
        _ro_to_home(m)
        same = all(up.get(k) == v for k, v in rows.items())       # page 4's live redraw just before the key adds its rows
        return rows if full else (rows.get(2, ""), rows.get(3, ""), same)

    def note(code):
        return 0xCE5E0000 | (~code & 0xFF) << 8 | code

    m = machine(image, put(ee, 0x3E20, EVLOG), sd_image=firmware_card({"README.txt": b"x"}), sd_inserted=True)
    run(m, 20)
    check("first start: power on, uptime before not known", regs(m) == (1, 0xFFFF), regs(m))
    rows = page3(m, True)
    check("System Information page 3 \"Restarts\": running for, last restart power on, uptime before --, the bus guard; right-justified",
          rows == {0: "Restarts            3 of 4", 1: "Running for          0 min", 2: "Last restart      power on",
                   3: "Uptime before           --", 5: "RS485 bus guard          0"}, rows)
    run(m, 130)
    check("... GPREG1 counts the minutes running, GPREG2 its complement", m.rtc_regs.get(0x48) == 2 and m.rtc_regs.get(0x4C) == 0xFFFFFFFD,
          (m.rtc_regs.get(0x48), m.rtc_regs.get(0x4C)))
    check("Reboot Device from the menu", _ro_reboot(m))
    run(m, 20)
    check("... reads Reboot Device (3), 2 min before", regs(m) == (3, 2), regs(m))
    check("... the note is cleared after 5 s", not m.rtc_regs.get(0x44), m.rtc_regs.get(0x44))
    run(m, 60)
    m.sd.f.flush()
    raw = open(m.sd.path, "rb").read()
    check("SD card log: \"CE log: inverter started (Reboot Device after 2 min)\"", b"CE log: inverter started (Reboot Device after 2 min)," in raw,
          [x for x in raw.split(b"\n") if b"started" in x][-2:])

    # the link watchdog: a jump to the boot loader, no reset; and the same jump when it ends in a watchdog reset
    for jump_rsid in (0, 4):
        m.jump_rsid = jump_rsid
        flags = m.syms.addr("g_stateFlags")
        r0 = m.reboots
        for _ in range(40):                                       # until the next quarter second finds it (a frame to the DSPs resets it)
            if m.reboots != r0:
                break
            m.mem.write8(flags + 0x16, 240)
            run(m, 0.1)
        run(m, 20)
        check("DSP link lost (jump, RSID %d)" % jump_rsid, regs(m)[0] == 6, regs(m))
    rows = page3(m)
    check("... \"Last restart DSP link lost\", \"Uptime before 0 min\"; Up twice from page 1 shows page 3",
          rows == ("Last restart DSP link lost", "Uptime before        0 min", True), rows)

    # a watchdog reset nobody announced, a crash, the reset pin
    m.reboot("watchdog")
    run(m, 10)
    check("watchdog without a note: watchdog (8)", regs(m)[0] == 8, regs(m))
    r0 = m.reboots
    m.cpu.exception_entry(3)                                     # a real HardFault: the handler, then the watchdog
    run(m, 15)
    check("a HardFault: the handler's note, the watchdog restarts it: crash (9)", m.reboots == r0 + 1 and regs(m)[0] == 9, (m.reboots - r0, regs(m)))
    run(m, 3)
    m.rtc_regs[0x44] = note(3)                                   # a restart under way (Reboot Device) that then faults
    m.cpu.exception_entry(3)
    run(m, 15)
    check("... a fault after a note keeps the note (Reboot Device, 3)", regs(m)[0] == 3, regs(m))
    m.rtc_regs[0x44] = 0xCE5E0003                               # complement wrong
    m.reboot("watchdog")
    run(m, 10)
    check("a note with a wrong check byte is not taken: watchdog", regs(m)[0] == 8, regs(m))
    m.next_rsid = 2
    m.reboot("pin")
    run(m, 10)
    check("reset pin (10)", regs(m)[0] == 10, regs(m))

    # power cycles: with a backup cell the minutes are kept; without, anything: not shown; a power dip
    run(m, 65)
    m.rtc_regs[0x44] = note(5)                                   # an old note: ignored at power-on
    m.power_cycle(cell=True)
    run(m, 10)
    check("power on with a backup cell: power on (1), the minutes before kept, an old note ignored", regs(m) == (1, 1), regs(m))
    ok = True
    for _ in range(3):
        m.power_cycle(cell=False)
        run(m, 10)
        ok = ok and regs(m) == (1, 0xFFFF)
    check("power on without a cell (random registers): power on, uptime before not known", ok, regs(m))
    m.power_cycle(rsid=8)
    run(m, 10)
    check("power dip (BOD without POR): 2", regs(m)[0] == 2, regs(m))

    # the time formats, the 5 s clear, the double start after a jump
    def restart_after(mins, how):
        m.mem.write32(m.syms.addr("OSTime"), 100 * 60 * (mins - 1) + 100 * 30)   # + the 61 s below
        run(m, 61)
        how()
        run(m, 10)

    restart_after(800, lambda: m.reboot("watchdog"))
    rows = page3(m, True)
    check("13 h 20 min before: \"Uptime before 13h 20min\"", regs(m) == (8, 800) and rows.get(3) == "Uptime before    13h 20min", (regs(m), rows))
    restart_after(65, lambda: m.reboot("watchdog"))
    check("... 1 h 5 min: \"1h 05min\"", page3(m, True).get(3) == "Uptime before     1h 05min", page3(m, True))
    restart_after(70000, lambda: m.reboot("watchdog"))
    rows = page3(m, True)
    check("... 48 days: register 0xFFFF (more than it holds), the screen \"48d 14h\"", regs(m) == (8, 0xFFFF) and rows.get(3) == "Uptime before      48d 14h",
          (regs(m), rows))
    m.rtc_regs[0x4C] = 0x12345678                                # the pair torn
    m.reboot("watchdog")
    run(m, 10)
    check("minutes and complement disagree: not known", regs(m) == (8, 0xFFFF), regs(m))
    run(m, 2)
    m.rtc_regs[0x44] = note(7)                                   # Back+OK+Up in the first 5 s: its note is not wiped
    run(m, 6)
    check("a note written in the first 5 s survives the clear", m.rtc_regs.get(0x44) == note(7), hex(m.rtc_regs.get(0x44, 0)))
    m.reboot("watchdog")
    run(m, 10)
    check("... and is the reason (Back+OK+Up, 7)", regs(m)[0] == 7, regs(m))

    m.mem.write32(m.syms.addr("OSTime"), 100 * 60 * 800 + 100 * 30)
    run(m, 61)
    m.jump_rsid = 0
    r0 = m.reboots
    for _ in range(40):
        if m.reboots != r0:
            break
        m.mem.write8(m.syms.addr("g_stateFlags") + 0x16, 240)
        run(m, 0.1)
    run(m, 2)
    m.reboot("watchdog")                                         # the second start, 2 s after the jump
    run(m, 10)
    check("DSP link lost, then a watchdog reset 2 s later: still DSP link lost", regs(m)[0] == 6, regs(m))

    # an update: from an older firmware with boot loader 1.0 (mark 0x55 already, no note): another firmware ran
    m.rtc_regs[0x50] = 0                                         # CE 1.8 does not write GPREG3
    m.reboot("watchdog")
    run(m, 10)
    check("update from an older firmware (boot loader 1.0: mark 0x55, no note): update (4), minutes not ours", regs(m) == (4, 0xFFFF), regs(m))
    m.eeprom.write(0x2000, bytes([0xAA]))
    m.rtc_regs[0x44] = note(9)
    m.reboot("watchdog")
    run(m, 10)
    check("update mark 0xAA (boot loader 2.0) outranks a crash note: update (4)", regs(m)[0] == 4, regs(m))
    m.eeprom.write(0x2000, bytes([0xAA]))
    m.reboot("watchdog")
    run(m, 10)
    check("update mark 0xAA: update (4)", regs(m)[0] == 4, regs(m))
    m.eeprom.write(0x2000, bytes([0xA5]))
    m.reboot("watchdog")
    run(m, 10)
    check("update mark 0xA5: serial update (11)", regs(m)[0] == 11, regs(m))
    m.eeprom.write(0x2000, bytes([0x55]))
    m.eeprom.write(0x6000, bytes([0x55]))

    # Sofar's daily restart
    m = _dr_setup(image, ee)
    _dr_trigger(m)
    took = _dr_wait(m, 6)
    run(m, 15)
    check("daily restart (5)", took is not None and regs(m)[0] == 5, (took, regs(m)))
    alive(m, "rstwhy")


# ----------------------------------------------------------------------------------- meter
class FakeMeter:
    """An energy meter on UART3 (slave 1): model register 0x000B != 0xA6 (the controller's type 0x5A,
    Meter_CheckReply2), CT ratio register 0x0006 = 1, power register 0x2012 = a big-endian float in 0.1 W."""
    def __init__(self, m):
        self.m, self.buf, self.power, self.polls = m, b"", 0.0, 0
        m.uart[3].on_tx = self.byte

    def byte(self, b):
        self.buf = (self.buf + bytes([b]))[-8:]
        q = self.buf
        if len(q) < 8 or q[0] != 1 or q[1] != 3 or crc(q[:6]) != q[6:]:
            return
        self.buf = b""
        reg, n = struct.unpack(">HH", q[2:6])
        if reg == 0x000B and n == 1:
            data = struct.pack(">H", 0)
        elif reg == 0x0006 and n == 1:
            data = struct.pack(">H", 1)
        elif reg == 0x2012 and n == 2:
            data = struct.pack(">f", self.power)
            self.polls += 1
        else:
            return
        r = bytes([1, 3, len(data)]) + data
        self.m.uart[3].feed(r + crc(r))


def meter(image):
    ee, _, _ = base_eeprom(image)
    ee = bytearray(ee)
    ee[0x1307] = ee[0x5307] = 0x55                                # Meter Control ON

    def watts(img, power):
        m = machine(img, ee)
        f = FakeMeter(m)
        f.power = power
        run(m, 20)
        v = m.mem.read16(m.syms.addr("g_meterPowerW"))
        return (v - 0x10000 if v & 0x8000 else v), f.polls

    def want(power):                                              # (power + 5) / 10, cut toward 0, kept to 16 bits
        w = int(power + 5)
        w = abs(w) // 10 * (1 if w >= 0 else -1)
        return max(-32767, min(32767, w))

    for power in (10000.0, -10000.0, 32000.0, 35000.0, -50000.0, 120000.0, 400000.0):
        got, polls = watts(image, power)
        check("meter %+.0f W: %+d W" % (power / 10, want(power)), polls > 0 and got == want(power), (got, polls))
    got, polls = watts(V360, 35000.0)
    check("control: V3.60 wraps round above 3,276.7 W (3,500 W -> %+d W)" % got, polls > 0 and got != want(35000.0), (got, polls))

    off = bytearray(ee)
    off[0x1307] = off[0x5307] = 0xAA
    m = machine(image, off)
    run(m, 12)
    m.uart[3].on_tx = lambda b: None                             # nobody answers
    _key(m, "back")
    value = m.syms.addr("g_numEdit")
    a = m.syms.addr("MeterCtrl_Apply") & ~1
    m.cpu.hooks[a] = lambda c: m.mem.write32(value + 8, 1) and False
    m.cpu.cache.pop(a, None)
    _handler(m, "MeterCtrl_Apply", 20)
    check("Meter Control switched on with no meter: polled without a restart, \"meter lost\"",
          m.reboots == 0 and m.mem.read8(m.syms.addr("g_meterCtrl")) == 0x55 and m.mem.read32(m.syms.addr("g_meterProto") + 12) != 0
          and m.mem.read16(m.syms.addr("g_meterPowerW")) == 0, (m.reboots, m.mem.read8(m.syms.addr("g_meterCtrl"))))

    def anti_reflux_down(img):
        e = bytearray(ee)
        e[0x28] = e[0x4028] = 2                                   # a country with the Anti Reflux line
        m = machine(img, e)
        run(m, 14)
        _key(m, "back")
        m.mem.write8(_sym(m, "g_menuSel"), 0)
        _key(m, "ok")                                             # Enter Setting
        found = _go_line(m, "Menu_AntiRefluxFromTop")
        _key(m, "down")
        return found, _ok_fn(m) == _sym(m, "Settings_OkPcc") & ~1
    found, pcc = anti_reflux_down(image)
    check("country 2: Down from the Anti Reflux line selects PCC Limit Scheme Config", found and pcc, (found, pcc))
    found, pcc = anti_reflux_down(V360)
    check("control: in V3.60 Down stays on the Anti Reflux line", found and not pcc, (found, pcc))




# --------------------------------------------------------------------------------- can305
CAN305_ON = bytes([0x43, 0x45, 1, 0x39, 0, 0, 0, 0x3A])          # as CE_Can305_Toggle writes it


def _frames305(m, secs=6):
    sent = []
    m.can2.on_tx = lambda cid, data, ext: sent.append((cid, bytes(data), ext))
    run(m, secs)
    m.can2.on_tx = None
    return [d for c, d, x in sent if c == 0x305 and not x]


def _regs305(m):
    """Modbus registers 0x20E..0x211 as the firmware holds them: V 0.01 V, I 0.01 A (+ = charge), SOC %, T degC"""
    a = _sym(m, "g_mbInfoRegs")
    v, i, soc, t = (m.mem.read16(a + 2 * r) for r in (0x0E, 0x0F, 0x10, 0x11))
    s16 = lambda x: x - 0x10000 if x & 0x8000 else x
    return v, s16(i), soc, s16(t)


def _sma305(regs, bat_t):
    """the frame CE_Can305_Fill makes of them (C division: towards zero); the temperature is the
    battery's own 0.1 degC (bat_t, frame 0x356) when register 0x211 holds its whole degrees"""
    v, i, soc, t = regs
    tt = bat_t if int(bat_t / 10) == t or (bat_t & 0xFFFF) // 10 == t & 0xFFFF else t * 10
    return struct.pack("<HhhH", v // 10, -int(i / 10), tt, soc * 10)


def can305(image):
    ee, _, _ = base_eeprom(image)
    m = soft_start(image, ee, secs=40)                            # charging from PV, Soft charge off
    m.battery.temp = 10.8                                         # the inverter's screens: 10 degC
    have = m.syms.addr("s_can305On") is not None                 # images before this setting: the checks fail
    f = _frames305(m)
    check("default (no record at 0x3E70): 0x305 is 8 zero bytes, once a second", 4 <= len(f) <= 8 and set(f) == {bytes(8)},
          (len(f), set(x.hex() for x in f)))
    # the menu: Community Extras -> CAN 0x305 Values -> Enable
    found = have and _extras(m, "CE_Can305Menu_Open")
    if found:
        _key(m, "ok")
    run(m, 3)
    m.eeprom.save()
    with open(m.ee_path, "rb") as fh:
        e = fh.read()
    check("menu: CAN 0x305 Values -> Enable switches it on and writes the record in both copies",
          bool(found) and sv(m, "s_can305On") == 1 and e[0x3E70:0x3E78] == e[0x7E70:0x7E78] == CAN305_ON,
          (found, have and sv(m, "s_can305On"), e[0x3E70:0x3E78].hex()))
    ok, why = [], []
    for _ in range(4):
        f = _frames305(m, 1.2)
        regs = _regs305(m)
        if f:
            want = _sma305(regs, 108)
            got = struct.unpack("<HhhH", f[-1])
            w = struct.unpack("<HhhH", want)
            ok.append(abs(got[0] - w[0]) <= 2 and abs(got[1] - w[1]) <= 5 and got[2:] == w[2:])
            why.append((f[-1].hex(), want.hex(), regs))
    v, i, t, soc = struct.unpack("<HhhH", f[-1]) if f else (0, 0, 0, 0)
    check("on: 0x305 = voltage 0.1 V, current 0.1 A, temperature 0.1 degC, SOC 0.1 %, little-endian, the values of "
          "the Modbus registers 0x20E..0x211", ok and all(ok) and 400 < v < 600 and 0 < soc <= 1000, why[-2:])
    check("on: the temperature with the battery's tenths: 10.8 degC -> 108 (register 0x211: 10)",
          f and t == 108 and _regs305(m)[3] == 10, (t, _regs305(m)))
    m.battery.temp = -0.5                                         # Pylontech handler: register 0x211 = 6553 (unsigned)
    f5 = _frames305(m, 3)
    t5 = struct.unpack("<HhhH", f5[-1])[2] if f5 else None
    check("on, below 0 degC: -0.5 degC -> -5 (register 0x211 holds %d)" % _regs305(m)[3], t5 == -5, (t5, _regs305(m)))
    m.battery.temp = 10.8
    run(m, 3)
    check("on, while charging from PV: the current is negative (SMA: negative while charging), register 0x20F positive",
          f and i < 0 and _regs305(m)[1] > 0, (i, _regs305(m)))
    check("on: the other frames are unchanged (0x71F 8 zero bytes, 0x307 'VIC')", _poll_rest(m), "")
    # a restart: the setting stays
    m.eeprom.save()
    with open(m.ee_path, "rb") as fh:
        e2 = fh.read()
    m2 = soft_start(image, e2, secs=30)
    f2 = _frames305(m2)
    check("after a restart: still on, 0x305 carries values", have and sv(m2, "s_can305On") == 1 and f2 and f2[-1] != bytes(8),
          [x.hex() for x in f2[-2:]])
    # Disable
    found = have and _extras(m2, "CE_Can305Menu_Open")
    if found:
        _key(m2, "ok")
    run(m2, 3)
    f3 = _frames305(m2)
    check("Disable: 8 zero bytes again", bool(found) and sv(m2, "s_can305On") == 0 and f3 and set(f3) == {bytes(8)},
          (found, [x.hex() for x in f3[-2:]]))
    # an older image (control): the record does nothing there
    m3 = soft_start(V360, put(ee, 0x3E70, CAN305_ON), secs=30)
    f4 = _frames305(m3)
    check("control: V3.60 with the record still sends 8 zero bytes", f4 and set(f4) == {bytes(8)}, [x.hex() for x in f4[-2:]])
    alive(m2, "after CAN 0x305 Values")
    can305_restart(image, ee)


def _cap305(m, secs):
    """the 0x305 frames of secs seconds; the battery stub keeps seeing what the inverter sends"""
    sent, old = [], m.can2.on_tx

    def tx(cid, data, ext):
        sent.append((cid, bytes(data), ext))
        if old:
            old(cid, data, ext)
    m.can2.on_tx = tx
    run(m, secs)
    m.can2.on_tx = old
    return [d for c, d, x in sent if c == 0x305 and not x]


def _cells_fresh(m):
    """a frame 0x373 in the last 3 s"""
    return sv(m, "s_pyl373Tick", 4) != 0 and sv(m, "OSTime", 4) - sv(m, "s_pyl373Tick", 4) <= 300


def can305_restart(image, ee):
    m = soft_start(image, put(ee, 0x3E70, CAN305_ON), secs=40)
    have = m.syms.addr("s_can305ZeroSent") is not None
    m.battery.ext_needs_305_307 = True                            # the battery's rule (US5000 V2.3) ...
    m.pylon_can.got_zero_305 = m.pylon_can.got_vic_307 = True    # ... and it has its flags already
    zs = lambda: sv(m, "s_can305ZeroSent", 4) if have else -1
    f = _cap305(m, 30)
    check("0x305 Values on, the battery sends cell data: no zero frame in 30 s", have and f and bytes(8) not in f
          and zs() == 0 and _cells_fresh(m), (len(f), zs()))
    # the battery restarts (8 s off), the inverter runs on: it forgets its flags
    m.battery.online = False
    _cap305(m, 8)
    m.battery.online = True
    f = _cap305(m, 15)
    check("battery restarted: no cell data while 0x305 carries values (15 s)", not _cells_fresh(m)
          and bytes(8) not in f[-10:], [x.hex() for x in f[-3:]])
    f = _cap305(m, 30)
    z = [i for i, x in enumerate(f) if x == bytes(8)]
    check("battery restarted: after 20 s without cell data 5 zero frames in a row, then values and the cell data again",
          zs() == 5 and len(z) == 5 and z[-1] - z[0] == 4 and f[-1] != bytes(8) and _cells_fresh(m),
          (zs(), z, len(f), _cells_fresh(m)))
    # a short restart (2 s, the battery is not missed): the same
    m.battery.online = False
    _cap305(m, 2)
    m.battery.online = True
    f = _cap305(m, 45)
    check("short battery restart (2 s): 5 zero frames once, the cell data back",
          zs() == 10 and f.count(bytes(8)) == 5 and _cells_fresh(m), (zs(), f.count(bytes(8)), _cells_fresh(m)))
    # a battery that sends no cell data at all: one burst, not more
    m.nocells = True
    f = _cap305(m, 90)
    check("no cell data at all: one burst of 5 zero frames in 90 s, not more", zs() == 15 and f.count(bytes(8)) == 5,
          (zs(), f.count(bytes(8))))
    m.nocells = False
    run(m, 5)
    check("cell data again: values only", _cells_fresh(m) and bytes(8) not in _cap305(m, 25) and zs() == 15, zs())
    alive(m, "after the battery restarts")
    # control: the setting off: 0x305 is always 8 zero bytes, the battery comes back with its cell data at once
    m2 = soft_start(image, ee, secs=40)
    m2.battery.ext_needs_305_307 = True
    m2.pylon_can.got_zero_305 = m2.pylon_can.got_vic_307 = True
    m2.battery.online = False
    _cap305(m2, 8)
    m2.battery.online = True
    _cap305(m2, 6)
    check("control, 0x305 Values off: after a battery restart the cell data is back within 6 s, no burst",
          _cells_fresh(m2) and (not have or sv(m2, "s_can305ZeroSent", 4) == 0), _cells_fresh(m2))


def _poll_rest(m):
    sent = []
    m.can2.on_tx = lambda cid, data, ext: sent.append((cid, bytes(data), ext))
    run(m, 3)
    m.can2.on_tx = None
    return (0x71F, bytes(8), False) in sent and (0x307, bytes.fromhex("1234567856494300"), False) in sent \
        and not [c for c, d, x in sent if c not in (0x305, 0x307, 0x71F)]


# ---------------------------------------------------------------------------------- wifi

# the queries the Wi-Fi Module screen may send: read-only, never a set ("=") or anything else
WIFI_READ_ONLY = {"AT+", "AT+WSLK", "AT+WANN", "AT+WMODE", "AT+WAP", "AT+MID", "AT+VER", "AT+WAKEY", "AT+WSKEY",
                  "AT+WEBU", "AT+ENTM"}


def _wifi_read(m):
    """Community Extras -> Wi-Fi Module -> Module Details, OK (read), wait for the read; the rows drawn meanwhile"""
    found = _extras(m, "CE_WifiMenu_Open") and _go_line(m, "CE_Wifi_Show", 3)
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 9)))   # in command mode: 2 s more before "AT+"
    return found, {k: " ".join(v.split()) for k, v in rows.items()}


def _wifi_link(m):
    """from Module Details (or the Wi-Fi Module list): to the list, Wi-Fi Link, the password; the rows of its page"""
    if not m.backlight:
        _key(m, "back")
    if sv(m, "g_uiPeriodicFn", 4) & ~1 == _sym(m, "CE_Wifi_Draw") & ~1:   # Module Details: it keeps g_curScreen
        _key(m, "back")
    found = _screen(m) == _sym(m, "CE_WifiMenu") & ~1 and _go_line(m, "CE_WfLink_Open", 3)
    _key(m, "ok")
    for k in PASSWORD:
        rows = _rows(m, lambda: _key(m, k))
    return found and _screen(m) == _sym(m, "CE_WfLink") & ~1, rows


WFCUT = bytes([0x43, 0x45, 1, 0x40, 0, 0, 0, 0x41])               # EEPROM 0x3E90: the Wi-Fi Link cut
WFUPD = bytes([0x43, 0x45, 1, 0x41, 0, 0, 0, 0x42])               # EEPROM 0x3EC0: Updates by Wi-Fi on


def _xmodem_stub(m):
    """FwUpdate_Xmodem is not run: it returns 0 at once; the list of calls"""
    calls, adr = [], _sym(m, "FwUpdate_Xmodem") & ~1

    def stub(c):
        calls.append(1)
        m.cpu.r[0] = 0
        return True
    m.cpu.hooks[adr] = stub
    m.cpu.cache.pop(adr, None)
    return calls


def _wifi_upd(m):
    """Community Extras -> Wi-Fi Module -> Updates by Wi-Fi, the password; (found, the menu's rows, the page's rows)"""
    for _ in range(6):                                         # to the home screen first (alive() leaves it)
        if m.backlight and _ok_fn(m) == _sym(m, "Menu_Nop") & ~1:
            break
        _key(m, "back")
    found = _extras(m, "CE_WifiMenu_Open")
    menu = []
    for i in range(m.mem.read8(_sym(m, "g_menuLast")) + 1):  # the list's lines (MenuLine_t: text at +16)
        p, s = m.mem.read32(_sym(m, "g_menu") + 20 * i + 16), b""
        while p and len(s) < 30 and m.mem.read8(p + len(s)):
            s += bytes([m.mem.read8(p + len(s))])
        menu.append(s.decode("latin-1"))
    found = found and _go_line(m, "CE_WfUpd_Open", 4)
    _key(m, "ok")
    for k in PASSWORD:
        rows = _rows(m, lambda: _key(m, k))
    return found and _screen(m) == _sym(m, "CE_WfUpd") & ~1, menu, rows


def _wifi_ask(m, q, crc_ok=True):
    """one request of the Wi-Fi module (UART0; CRC added); the whole reply"""
    out, prev = bytearray(), m.uart[0].on_tx
    m.uart[0].on_tx = lambda b: (out.append(b), prev(b) if prev else None)[1]
    c = crc(q)
    m.uart[0].feed(q + (c if crc_ok else bytes([c[0] ^ 0xFF, c[1]])))
    run(m, 1.2)
    m.uart[0].on_tx = prev
    return bytes(out)


def wifi_settings(image, ee):
    """Updates by Wi-Fi also decides if the module (the app, the cloud) may change settings"""
    handlers = ("Sofar_Fn13_WriteDspParams", "Modbus_WriteHoldingReg", "Sofar_Fn07_WriteParam3A", "Sofar_Fn21_WriteSerial",
                "Sofar_Fn30_ClearAll", "Sofar_Fn31_ClearEnergy", "Sofar_Fn32_CountryDefaults", "Sofar_Fn33_ClearProduction",
                "Sofar_Fn34_ClearEvents", "Sofar_Fn36_Handler", "Sofar_Fn38_SetWatchedEvents", "Sofar_Fn40_SetCountry",
                "Sofar_Fn51_SetEnergyHistory", "Sofar_Fn01_DspSetting")

    def watch(m):                                              # the names of the write handlers that run
        ran = []
        for name in handlers:
            adr = _sym(m, name) & ~1
            m.cpu.hooks[adr] = lambda c, name=name: (ran.append(name), False)[1]
            m.cpu.cache.pop(adr, None)
        return ran

    one = lambda reg, val: struct.pack(">BBHHBH", 1, 0x10, reg, 1, 2, val)
    few = lambda reg, n: struct.pack(">BBHHB", 1, 0x10, reg, n, 2 * n) + bytes(2 * n)
    bms = lambda m: bytes(m.mem.read8(m.syms.addr("g_bms") + i) for i in range(38))

    m = machine(image, ee)
    run(m, 15)
    a, ran = m.mem.read8(m.syms.addr("g_modbusAddr")), watch(m)
    bat = _wifi_ask(m, struct.pack(">BBHH", 1, 4, 0x10B0, 19))          # the battery settings, read
    check("module: reading the battery settings (0x04, 0x10B0) works with Updates by Wi-Fi off", len(bat) == 43 and bat[1] == 4, bat.hex())
    block = bytearray(bat[3:41])
    depth = block[21]
    block[20:22] = bytes([0, 70 if depth != 70 else 75])       # another Discharge Depth (g_bms +0x14)
    q13 = struct.pack(">BBHH", 1, 0x13, 0x10B0, 19) + bytes(block)
    eps, was = sv(m, "g_epsMode"), bms(m)
    other = 0xAA if eps == 0x55 else 0x55
    bad = {}
    for what, q in [("0x13 battery settings", q13), ("0x07", struct.pack(">BBHH", 1, 7, 0x3000, 1) + b"\0\0"),
                    ("0x21 serial", struct.pack(">BBHH", 1, 0x21, 0x2000, 1) + b"\0\0"),
                    ("0x38", struct.pack(">BBHBB", 1, 0x38, 0, 1, 0)),
                    ("0x51", struct.pack(">BBHH", 1, 0x51, 0, 1) + b"\0"),
                    ("work mode", one(0x1200, 0)), ("EPS mode", one(0x1240, other)), ("remote timeout", one(0x1216, 0xFFFF)),
                    ("battery type", one(0x1218, 0)), ("0x1210", one(0x1210, 0)), ("0x1230", one(0x1230, 0)),
                    ("remote switch", one(0x1042, 0x66)), ("update", one(0x0438, 2)),
                    ("a block with 0x1216", few(0x1215, 2)), ("a block with 0x1218", few(0x1217, 3))] + [
                    ("0x%02X" % f, struct.pack(">BBHH", 1, f, 0, 1)) for f in (1, 0x30, 0x31, 0x32, 0x33, 0x34, 0x36, 0x40)]:
        r = _wifi_ask(m, q)
        if r[1:3] != bytes([q[1] | 0x80, 7]) or len(r) != 5 or r[3:] != crc(r[:3]):
            bad[what] = r.hex()
    check("module, Updates by Wi-Fi off: 23 requests that change something refused with exception 7, no write handler run, nothing changed",
          not bad and not ran and sv(m, "g_epsMode") == eps and bms(m) == was, (bad, ran))
    r1, r2 = _wifi_ask(m, q13, crc_ok=False), _wifi_ask(m, b"\x88" + q13[1:])
    check("module: no reply to a refused request with a bad CRC or to address 0x88, nothing written", not r1 and not r2 and not ran,
          (r1.hex(), r2.hex(), ran))
    r = {what: _wifi_ask(m, q) for what, q in (("live data", struct.pack(">BBHH", 1, 3, 0x200, 10)),
         ("settings", struct.pack(">BBHH", 1, 3, 0x1200, 2)), ("clock", struct.pack(">BBHH", 1, 0x10, 0x8000, 0)))}
    check("module: live data, settings and clock can still be read", r["live data"][1:3] == b"\x03\x14"
          and r["settings"][1:3] == b"\x03\x04" and r["clock"][1:3] == b"\x10\x07", {k: v.hex() for k, v in r.items()})
    r = {f: _wifi_ask(m, struct.pack(">BBHH", 1, f, 0, 1) + (b"\0" if f == 0x60 else b"")) for f in (0x35, 0x37, 0x50, 0x60, 0x61, 0x62, 0x63)}
    check("module: the other reading functions (0x35, 0x37, 0x50, 0x60..0x63) are not refused",
          all(v[1:3] != bytes([f | 0x80, 7]) for f, v in r.items()) and r[0x35][1:2] == b"\x35" and not ran, {hex(k): v.hex() for k, v in r.items()})
    r = _wifi_ask(m, struct.pack(">BBHH", 1, 4, 0x2000, 16))
    check("module: the software version it reads and sends to the cloud (0x2008) is Sofar's \"V364\"", r[19:23] == b"V364", r[19:35])
    _wifi_ask(m, bytes([0x88, 2, 0x50, 0, 0, 3, 0x11, 0x22, 0x10, 0x05, 0x06, 0x27]))
    ck = _wifi_ask(m, struct.pack(">BBHH", 1, 0x10, 0x8000, 0))
    check("module: the clock can be set (0x02)", ck[4:6] == b"\x22\x10" and ck[7:10] == b"\x05\x06\x27", ck.hex())
    ran.clear()
    r = [_wifi_ask(m, q) for q in (one(0x1211, 0), one(0x1212, 0x5555), few(0x1219, 1), one(0x122F, 0), one(0x1300, 1))]
    check("module: passive-mode commands (0x1211, 0x1212, 0x1219, 0x122F) and 0x1300 reach the register write",
          ran == ["Modbus_WriteHoldingReg"] * 5 and r[4][1:2] == b"\x10", ([x.hex() for x in r], ran))
    ran.clear()
    r = raw(m, struct.pack(">BBHHBH", a, 0x10, 0x1240, 1, 2, other))
    check("RS485 is not affected: a settings write (0x1240) is accepted and stored", r[1:2] == b"\x10" and sv(m, "g_epsMode") == other
          and ran == ["Modbus_WriteHoldingReg"], (r.hex(), ran))
    alive(m, "after the module's refused requests")
    m = machine(image, put(ee, 0x3EC0, WFUPD))
    run(m, 15)
    ran = watch(m)
    r, q = _wifi_ask(m, q13), _wifi_ask(m, one(0x1240, other))
    check("module, Updates by Wi-Fi on: the battery settings (0x13, another Discharge Depth) and 0x1240 are written, as in Sofar's",
          r[:6] == q13[:6] and q[1:2] == b"\x10" and bms(m)[20] == block[21] and sv(m, "g_epsMode") == other
          and ran == ["Sofar_Fn13_WriteDspParams", "Modbus_WriteHoldingReg"], (r.hex(), q.hex(), ran, bms(m).hex()))
    alive(m, "after the module's accepted writes")


def wifi(image):
    """The Wi-Fi Module screen against the emulated module on UART0 (emulator/emu/wifi.py)"""
    print("\n== Wi-Fi module (UART0)")
    ee, _, _ = base_eeprom(image)

    # a module in its normal mode: polls answered; the read; back to normal mode
    m = machine(image, ee)
    m.set_wifi("pass")
    run(m, 25)
    w = m.wifi
    check("normal mode: the module's Modbus polls are answered", w.stats["polls"] >= 3
          and w.stats["replies"] == w.stats["polls"] and not w.stats["bad_replies"], w.stats)
    found, r = _wifi_read(m)
    check("Wi-Fi Module screen: router, IP, mode, own AP, module ID, firmware from the module", found
          and r.get(1) == "Router EmuRouter" and r.get(2) == "IP 192.168.1.50" and r.get(3) == "Mode APSTA"
          and r.get(5) == "Module ID EMU0000001" and r.get(6) == "Firmware 4.01.51"
          and r.get(0, "").startswith("Wi-Fi seen") and r.get(8) == "OK: read Down: passwords", r)
    sent = list(w.at_log)
    check("the read sends only read-only queries and ends with AT+ENTM",
          sent and sent[-1] == "AT+ENTM" and set(sent) <= WIFI_READ_ONLY and w.stats["enter_cmd"] == 1, sent)
    before = w.stats["replies"]
    run(m, 15)
    check("after the read the module is in normal mode and its polls are answered again",
          w.mode == "pass" and w.stats["replies"] > before, (w.mode, w.stats))

    # a module that comes up in command mode (seen on an inverter): found by "AT+", put back
    m = machine(image, ee)
    m.set_wifi("cmd")
    run(m, 25)
    check("command mode: the module does not poll", m.wifi.stats["polls"] == 0, m.wifi.stats)
    found, r = _wifi_read(m)
    check("module found in command mode: \"command mode fixed\", the values read", found
          and r.get(0) == "Wi-Fi command mode fixed" and r.get(1) == "Router EmuRouter", r)
    run(m, 15)
    sent = list(m.wifi.at_log)
    check("then AT+ENTM, normal mode, polls answered; only read-only queries", m.wifi.mode == "pass"
          and m.wifi.stats["replies"] >= 1 and set(sent) <= WIFI_READ_ONLY and sent[-1] == "AT+ENTM",
          (m.wifi.mode, m.wifi.stats, sent))

    # no module on UART0
    m = machine(image, ee)
    run(m, 25)
    found, r = _wifi_read(m)
    check("no module: \"not seen\", \"The module does not answer\"; the last row offers only the read (no passwords)",
          found and r.get(0) == "Wi-Fi not seen" and r.get(3) == "The module does not answer" and r.get(8) == "OK: read", r)

    # the module keeps its mode over a restart of the control board
    m = machine(image, ee)
    m.set_wifi("pass")
    run(m, 15)
    m.reboot("test")
    run(m, 25)
    check("after a restart of the control board the module's polls are answered again",
          m.wifi.stats["replies"] >= 4 and m.wifi.mode == "pass", m.wifi.stats)

    # Updates by Wi-Fi off (the default): Sofar's serial update refused, in one request and in two
    m = machine(image, ee)
    run(m, 15)
    xm = _xmodem_stub(m)
    a = m.mem.read8(m.syms.addr("g_modbusAddr"))
    req = sv(m, "g_fwUpdateReq", 4)
    q1 = raw(m, struct.pack(">BBHHBHH", a, 0x10, 0x0438, 2, 4, 1, 0x60))
    q2 = raw(m, struct.pack(">BBHHBH", a, 0x10, 0x0438, 1, 2, 2))
    q3 = raw(m, struct.pack(">BBHHBH", a, 0x10, 0x0439, 1, 2, 0))
    run(m, 5)
    check("Updates by Wi-Fi off (default): 0x0438 / 0x0439 refused with exception 7 (one request, two), nothing stored, no update",
          q1[1:3] == q2[1:3] == q3[1:3] == b"\x90\x07" and sv(m, "g_fwUpdatePending") == 0
          and sv(m, "g_fwUpdateReq", 4) == req and not xm, (q1.hex(), q2.hex(), q3.hex(), xm))
    m.mem.write8(m.syms.addr("g_fwUpdatePending"), 1)            # as if set some other way: Task06 drops it
    run(m, 3)
    check("Updates by Wi-Fi off: a pending update is dropped by Task06, not run",
          sv(m, "g_fwUpdatePending") == 0 and not xm, xm)
    alive(m, "Updates by Wi-Fi off, after the update requests")
    found, menu, rows = _wifi_upd(m)
    check("menu: Wi-Fi Module lists \"Updates by Wi-Fi: Off\"; its page (password) says OFF",
          found and menu[2:] == ["Updates by Wi-Fi: Off"]
          and rows.get(2) == "Updates by Wi-Fi are OFF" and rows.get(4) == "App and cloud can read," and rows.get(7) == "Wi-Fi or RS485: use SD."
          and not rows.get(8), (menu, rows))
    rows = _rows(m, lambda: _key(m, "ok"))                     # Allow updates
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        e = f.read()
    check("Allow updates: ON, stored in both copies",
          rows.get(2) == "Updates by Wi-Fi are ON" and e[0x3EC0:0x3EC8] == e[0x7EC0:0x7EC8] == WFUPD,
          (rows, e[0x3EC0:0x3EC8].hex()))
    m.reboot("test")
    run(m, 15)
    xm = _xmodem_stub(m)
    q = raw(m, struct.pack(">BBHHBHH", a, 0x10, 0x0438, 2, 4, 2, 0x60))
    req = m.mem.read8(m.syms.addr("g_fwUpdateReq"))
    run(m, 5)
    check("Updates by Wi-Fi on (kept over a restart): 0x0438 = 2, 0x0439 = 0x60 accepted (DSPM), the update runs (stubbed)",
          q[1:2] == b"\x10" and req == 2 and xm and sv(m, "g_fwUpdatePending") == 0, (q.hex(), req, xm))
    alive(m, "Updates by Wi-Fi on, after the (stubbed) update")
    found, menu, rows = _wifi_upd(m)
    rows = _rows(m, lambda: _key(m, "ok"))                     # Block updates
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        e = f.read()
    check("menu shows \"Updates by Wi-Fi: On\"; Block updates: OFF, stored in both copies",
          found and menu[2:] == ["Updates by Wi-Fi: On"]
          and rows.get(2) == "Updates by Wi-Fi are OFF" and e[0x3EC2] == 0 and e[0x7EC2] == 0,
          (menu, rows, e[0x3EC0:0x3EC8].hex()))

    wifi_settings(image, ee)

    # Wi-Fi Link cut (stored): the module asks, nothing is answered or sent on UART0, from the start
    # (Updates by Wi-Fi on, so that only the cut stops the update below)
    m = machine(image, put(put(ee, 0x3E90, WFCUT), 0x3EC0, WFUPD))
    m.set_wifi("pass")
    run(m, 25)
    w = m.wifi
    check("Wi-Fi Link cut: the module's polls get no answer, nothing at all is sent to it, no Wi-Fi logo",
          w.stats["polls"] >= 3 and w.stats["replies"] == 0 and w.stats["bytes_in"] == 0
          and sv(m, "g_uart0ActivityTimer") == 0, w.stats)
    found, r = _wifi_read(m)
    check("Wi-Fi Link cut: Module Details says \"Wi-Fi link is cut\" and sends nothing", found
          and r.get(3) == "Wi-Fi link is cut" and w.stats["bytes_in"] == 0 and not w.at_log, (r, w.stats))
    # a serial update started over RS485: the write is answered as before, the update does not start
    xm = []
    A = _sym(m, "FwUpdate_Xmodem")
    prev = m.cpu.hooks.get(A)
    m.cpu.hooks[A] = lambda c: (xm.append(1), prev(c) if prev else False)[1]
    m.cpu.cache.pop(A, None)
    a = m.mem.read8(m.syms.addr("g_modbusAddr"))
    q = raw(m, struct.pack(">BBHHBHH", a, 0x10, 0x0438, 2, 4, 2, 0x60))
    run(m, 5)
    check("Wi-Fi Link cut: a DSPM update started over RS485 (0x0438 = 2, 0x0439 = 0x60) is answered and does not start",
          q[1:2] == b"\x10" and not xm and sv(m, "g_fwUpdatePending") == 0 and w.stats["bytes_in"] == 0,
          (q.hex(), xm, w.stats))
    alive(m, "Wi-Fi Link cut, after the update request")
    # the menu: restore the link (password), polls answered again; cut it again, stored
    found, rows = _wifi_link(m)
    check("menu: Wi-Fi Module -> Wi-Fi Link (password) says the link is CUT, the module was heard",
          found and rows.get(3) == "Wi-Fi link is CUT"
          and rows.get(8, "").startswith("Module heard "), rows)
    rows = _rows(m, lambda: _key(m, "ok"))
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        e = f.read()
    before = w.stats["replies"]
    run(m, 15)
    check("Restore the Link: ON, stored in both copies, the polls answered again",
          rows.get(3) == "Wi-Fi link is ON" and e[0x3E92] == 0 and e[0x7E92] == 0
          and w.stats["replies"] > before and not w.stats["bad_replies"], (rows, e[0x3E90:0x3E98].hex(), w.stats))
    # a Module Details read that runs (it goes on after its screen closed): the cut waits for its end
    m.mem.write8(m.syms.addr("s_wfReq"), 1)
    run(m, 1)
    sent = w.stats["at_commands"]
    rows = _rows(m, lambda: _key(m, "ok"))                     # Cut the Link, while the read runs
    busy_ok = rows.get(8) == "Reading the module: wait" and sv(m, "s_wfCut") == 0
    run(m, 12)
    check("Cut the Link while a module read runs: \"Reading the module: wait\", not cut; the read ends with AT+ENTM",
          busy_ok and w.at_log and w.at_log[-1] == "AT+ENTM" and w.stats["at_commands"] > sent and w.mode == "pass",
          (rows, list(w.at_log)[-3:], w.mode))
    _key(m, "ok")                                              # Cut the Link
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        e = f.read()
    run(m, 1)
    before, sent = w.stats["replies"], w.stats["bytes_in"]
    run(m, 15)
    check("Cut the Link: stored in both copies, no answer from then on",
          e[0x3E90:0x3E98] == e[0x7E90:0x7E98] == WFCUT and w.stats["replies"] == before
          and w.stats["bytes_in"] == sent, (e[0x3E90:0x3E98].hex(), w.stats))
    polls = m.wifi.stats["polls"]
    m.reboot("test")
    run(m, 25)
    check("Wi-Fi Link cut: still cut after a restart, the module keeps polling, nothing answered",
          m.wifi.stats["replies"] == before and m.wifi.stats["bytes_in"] == sent
          and m.wifi.stats["polls"] >= polls + 3, (polls, m.wifi.stats))


# ---------------------------------------------------------------------------------- pylontech
def _modreq(m):
    """record the 29-bit frames the inverter sends: m.modreq = [(emulated seconds, id)]"""
    m.modreq = []
    tx = m.can2.on_tx

    def on_tx(cid, data, ext):
        if ext:
            m.modreq.append((m.cpu.cycles / CCLK, cid))
        return tx(cid, data, ext)
    m.can2.on_tx = on_tx


def _stack7(image, ee, **kw):
    """the mixed stack of 7 (US5000 master, US3000, 4 x US2000, US5000), V2.3 firmware"""
    m = soft_start(image, ee, cells=(3310, 3345), secs=5)
    b = m.battery
    b.modules, b.module_caps, b.firmware, b.cycles, b.soc = 7, [100, 74, 50, 50, 50, 50, 100], (2, 3), 882, 82
    b.cell_min_where, b.cell_max_where, b.temp_min_where, b.temp_max_where = "0105", "0101", "0101", "010C"
    for k, v in kw.items():
        setattr(b, k, v)
    _modreq(m)
    run(m, 15)
    return m


def _home_page(m, sel, n=10):
    """on the home screen, Down until page sel (g_menuSel) is shown"""
    if not m.backlight:
        _key(m, "down")
    for _ in range(n):
        if sv(m, "g_menuSel") == sel:
            return True
        _key(m, "down")
    return sv(m, "g_menuSel") == sel


def pylontech(image):
    ee, _, _ = base_eeprom(image)
    m = _stack7(image, ee)
    have = m.syms.addr("CE_Mod_Show") is not None                # images before Per-Module Details: the checks fail
    check("no 29-bit request while Per-Module Details is closed (20 s with a Pylontech)", have and m.modreq == [], m.modreq)

    # ---- Stack Details
    found = have and _extras(m, "CE_PylMenu_Open") and _go_line(m, "CE_Pyl_Show", 4)
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 2)))
    check("Stack Details 1 of 4: SOC, SOH, voltage, current, power, temperature, modules with the capacity of the "
          "mixed stack (474 Ah), \"Press OK for module state\"; every value at the right edge",
          found and rows.get(0, "").split() == ["Stack", "Details", "1", "of", "4"]
          and rows.get(1, "").split() == ["SOC", "82", "%"] and [rows.get(r, "").split()[0] for r in range(2, 7)]
          == ["SOH", "Voltage", "Current", "Power", "Temperature"]
          and rows.get(7, "").split() == ["Modules", "7,", "474", "Ah"] and rows.get(8, "").strip() == "Press OK for module state"
          and all(len(rows.get(r, "")) == 26 for r in range(1, 8)), rows)
    rows = _rows(m, lambda: (_key(m, "down"), run(m, 2)))
    check("Stack Details 2 of 4: lowest / highest cell voltage and temperature, each with its module (0x374..0x377: "
          "0105 -> module 5, 010C -> module 12), average cycles in row 8",
          rows.get(0, "").split() == ["Stack", "Details", "2", "of", "4"] and rows.get(1) == "Cell voltage"
          and rows.get(2, "").split() == ["low", "3.310", "V", "module", "5"]
          and rows.get(3, "").split() == ["high", "3.345", "V", "module", "1"] and rows.get(4) == "Cell temperature"
          and rows.get(5, "").split()[2:] == ["C", "module", "1"] and rows.get(6, "").split()[2:] == ["C", "module", "12"]
          and all(len(rows.get(r, "")) == 26 for r in (2, 3, 5, 6, 8)) and rows.get(8, "").split() == ["Cycles", "(average)", "882"],
          rows)
    rows = _rows(m, lambda: (_key(m, "down"), run(m, 2)))
    check("Stack Details 3 of 4: charge and discharge side by side (enabled, voltage, highest current), requests, "
          "errors, warnings, the master battery's ID and firmware \"PN, V2.3\" (0x359, 0x35E)",
          rows.get(0, "").split() == ["Stack", "Details", "3", "of", "4"] and rows.get(1, "").split() == ["Charge", "Discharge"]
          and rows.get(2, "").split() == ["Enabled", "on", "on"] and rows.get(3, "").split()[0] == "Voltage"
          and rows.get(4, "").split()[0] == "Max" and rows.get(5, "").split() == ["Requests", "none"]
          and rows.get(6, "").split() == ["Errors", "none"] and rows.get(7, "").split() == ["Warnings", "none"]
          and rows.get(8, "").split() == ["Master", "battery", "PN,", "V2.3"]
          and all(len(rows.get(r, "")) == 26 for r in range(1, 9)), rows)

    # ---- OK on page 1: Module State (0x372), OK there: Per-Module Details
    _key(m, "up", 2)
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 2)))
    check("OK on Stack Details 1 of 4 opens Module State: modules 7, online 7, nothing off (0x372), no note, "
          "\"OK: per-module details\"; no 29-bit request",
          rows.get(0, "").strip() == "Module State" and rows.get(1, "").split() == ["Modules", "7"]
          and rows.get(2, "").split() == ["Online", "7"] and rows.get(3, "").split() == ["Charging", "off", "0"]
          and rows.get(4, "").split() == ["Discharging", "off", "0"]
          and rows.get(5, "").split() == ["Offline", "or", "both", "off", "0"]
          and rows.get(6, "").strip() == rows.get(7, "").strip() == "" and rows.get(8, "").strip() == "OK: per-module details"
          and all(len(rows.get(r, "")) == 26 for r in range(1, 6)) and m.modreq == [], (rows, m.modreq))
    t0 = m.cpu.cycles / CCLK
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 4)))
    check("OK on Module State opens Per-Module Details: \"Modules: 7\", one line a module with the model "
          "from its capacity, its SOC and OK",
          rows.get(0, "").split()[:2] == ["Modules:", "7"]
          and [rows.get(r, "").split()[1:2] + rows.get(r, "").split()[3:] for r in range(1, 8)]
          == [["US5000", "OK"], ["US3000", "OK"]] + [["US2000", "OK"]] * 4 + [["US5000", "OK"]]
          and all(len(rows.get(r, "")) == 26 for r in range(1, 8)), rows)
    _key(m, "down")
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 2)))
    p1 = rows
    rows = _rows(m, lambda: (_key(m, "down"), run(m, 4)))
    check("module 2, page 1: US3000, capacity 74 Ah, SOH \"--\" (only the master sends its own); page 2: its serial "
          "number (0x5000000), state OK",
          p1.get(0, "").split() == ["Module", "2", "US3000", "1", "of", "2"] and p1.get(2, "").split() == ["SOH", "--"]
          and p1.get(3, "").split() == ["Capacity", "74", "Ah"]
          and rows.get(0, "").split()[-3:] == ["2", "of", "2"] and rows.get(6, "").split() == ["Serial", "PPTBH00000001002"]
          and rows.get(7, "").split() == ["State", "OK"], (p1, rows))
    run(m, 20)
    req = [(round(t - t0, 1), hex(i)) for t, i in m.modreq if t >= t0]
    gaps = [b[0] - a[0] for a, b in zip(req, req[1:])]
    ids = [i for _, i in req]
    check("while it is open: 0x4000000 at once and every 10 s, 0x5000000 once for the serials, never two requests "
          "within 2 s", ids[:1] == ["0x4000000"] and ids.count("0x5000000") == 1 and ids.count("0x4000000") >= 3
          and min(gaps or [0]) >= 1.95 and req[0][0] < 1.5, req)
    rows = _rows(m, lambda: (_key(m, "back", 2), run(m, 3)))
    ms = rows.get(0, "").strip() == "Module State"
    rows = _rows(m, lambda: (_key(m, "back"), run(m, 2)))
    n = len(m.modreq)
    run(m, 25)
    check("Back, Back: Module State again; Back: Stack Details 1 of 4; no 29-bit request any more (25 s)",
          ms and rows.get(0, "").split() == ["Stack", "Details", "1", "of", "4"] and len(m.modreq) == n, (rows, m.modreq[n:]))

    # ---- from the home screen
    _key(m, "back", 4)
    run(m, 2)
    found = _home_page(m, 3)
    rows = _rows(m, lambda: run(m, 2))
    ok_home = rows.get(0, "").split() == ["Stack", "Details", "1", "of", "4"]
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 2)))
    ms = rows.get(0, "").strip() == "Module State"
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 4)))
    lst = rows.get(0, "").split()[:2] == ["Modules:", "7"]
    rows = _rows(m, lambda: (_key(m, "back"), run(m, 2)))
    ms2 = rows.get(0, "").strip() == "Module State"
    rows = _rows(m, lambda: (_key(m, "back"), run(m, 2)))
    check("home screen, Stack Details 1 of 4: OK opens Module State, OK there Per-Module Details; Back, Back return "
          "to that page of the home screen", found and ok_home and ms and lst and ms2
          and rows.get(0, "").split() == ["Stack", "Details", "1", "of", "4"] and sv(m, "g_menuSel") == 3,
          (found, ok_home, ms, lst, ms2, rows))
    _key(m, "down")
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 2)))
    check("home screen, Stack Details 2 of 4: OK does nothing (Per-Module Details only through Module State)",
          rows.get(0, "").split() == ["Stack", "Details", "2", "of", "4"] and sv(m, "g_menuSel") == 4, rows)
    _key(m, "up")

    # ---- modules off (0x372): row 7 of page 1 and the note on Module State
    cases = [
        ((7, 1, 0, 0), ["Charging", "off", "1", "of", "7"], ["Charging", "off", "1"], "Charging off: a cell is",
         "a module with its charge MOSFET off"),
        ((7, 0, 2, 0), ["Discharging", "off", "2", "of", "7"], ["Discharging", "off", "2"], "Discharging off: a cell is",
         "two modules with the discharge MOSFET off"),
        ((7, 1, 1, 0), ["Chg", "off", "1,", "dischg", "off", "1"], ["Charging", "off", "1"], "Charging, discharging off:",
         "both sides"),
        ((7, 2, 1, 0), ["Chg", "off", "2,", "dischg", "off", "1"], ["Discharging", "off", "1"], "Charging, discharging off:",
         "both sides, different counts"),
        ((6, 1, 1, 1), ["Modules", "off", "1", "of", "7"], ["Offline", "or", "both", "off", "1"], "Offline: a module is",
         "an offline module (counted as blocking both by Pylontech: not counted twice)"),
        ((7, 0, 0, 0xFFFF), ["Modules", "7,", "474", "Ah"], ["Online", "--"], "No module counts from the",
         "an implausible count (0xFFFF): no counts"),
        ((0, 0, 0, 0), ["Modules", "7,", "474", "Ah"], ["Online", "--"], "No module counts from the",
         "all counts 0: no counts"),
        ((7, 1, 0, 0), ["Charging", "off", "1", "of", "7"], ["Charging", "off", "1"], "Charging off: a cell is",
         "(again, before it stops)"),
        (False, ["Modules", "7,", "474", "Ah"], ["Online", "--"], "No module counts from the",
         "no longer sent (12 s): no counts"),
    ]
    for counts, row7, ms_row, note, what in cases:
        m.battery.module_counts = counts
        p1 = _rows(m, lambda: run(m, 14 if counts is False else 5))   # the whole wait: the last text of a row wins
                                                                      # (a row is drawn when it changes)
        rows = _rows(m, lambda: (_key(m, "ok"), run(m, 2)))
        _key(m, "back")
        run(m, 1)
        check("0x372 %s: page 1 row 7 \"%s\", Module State \"%s\" and the note \"%s\"" % (what, " ".join(row7), " ".join(ms_row), note),
              p1.get(7, "").split() == row7 and (len(p1.get(7, "")) == 26 or row7[0] == "Chg") and rows.get(0, "").strip() == "Module State"
              and any(v.split() == ms_row for v in rows.values()) and rows.get(6, "").strip() == note
              and p1.get(8, "").strip() == "Press OK for module state", (p1, rows))
    m.battery.module_counts = None

    # ---- modules with faults, a second page of the list, the status page
    m = _stack7(image, ee, modules=10, module_caps=None, faults_all=True)
    found = _extras(m, "CE_PylMenu_Open") and _go_line(m, "CE_Mod_Show", 4)
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 4)))
    p1 = rows
    rows = _rows(m, lambda: (_key(m, "up"), run(m, 2)))        # Up on the first line: the last module
    check("10 modules with faults: \"1 of 2\", 8 a page; ALARM (status bit 3), PROT (bit 8); on page 2 module 9 "
          "offline: OFF", found and p1.get(0, "").split()[-3:] == ["1", "of", "2"]
          and p1.get(1, "").split()[-1:] == ["ALARM"] and p1.get(2, "").split()[-1:] == ["PROT"]
          and p1.get(8, "").split()[:1] == ["8"] and rows.get(0, "").split()[-3:] == ["2", "of", "2"]
          and rows.get(1, "").split()[:1] == ["9"] and rows.get(1, "").split()[-1:] == ["OFF"], (p1, rows))
    _key(m, "up", 8)                                              # to module 2
    rows = _rows(m, lambda: (_key(m, "ok"), _key(m, "down"), run(m, 2)))
    p2 = rows
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 2)))
    check("module 2 (over voltage): page 2 says the state and \"Press OK for details\"; OK: the status page names it",
          p2.get(0, "").split()[:2] == ["Module", "2"] and p2.get(7, "").split() == ["State", "Over", "voltage"]
          and p2.get(8) == "Press OK for details" and rows.get(0, "").split()[-1:] == ["Status"]
          and any(v.strip() == "Over voltage" for k, v in rows.items() if k > 0), (p2, rows))

    # ---- a battery that does not answer (a single US2000C)
    m = _stack7(image, ee, answers_module_requests=False, modules=1)
    found = _extras(m, "CE_PylMenu_Open") and _go_line(m, "CE_Mod_Show", 4)
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 6)))
    check("a battery that does not answer: \"No answer from the battery\" after 3 s",
          found and any(v.strip() == "No answer from the battery" for v in rows.values()), rows)

    # ---- a Pace BMS on its PYLON protocol (EcoWorthy 48V 314Ah): 0x355 padded with zeros, "pN"
    m = _stack7(image, ee, pace=True, soh=100, modules=1, module_caps=[314])
    found = _extras(m, "CE_PylMenu_Open") and _go_line(m, "CE_Pyl_Show", 4)
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 2)))
    check("Pace BMS (EcoWorthy): Stack Details 1 of 4 \"Modules 1, 314 Ah\", \"SOH --\" (constant 100), "
          "battery type stays PYLON",
          found and rows.get(7, "").split() == ["Modules", "1,", "314", "Ah"]
          and rows.get(2, "").split() == ["SOH", "--"] and sv(m, "g_bms", 2) == 1, rows)
    m.battery.soh = 97
    run(m, 3)
    rows = _rows(m, lambda: run(m, 2))
    check("Pace BMS: an SOH other than 100 is shown (\"SOH 97 %\")",
          rows.get(2, "").split() == ["SOH", "97", "%"], rows)
    rows = _rows(m, lambda: (_key(m, "down"), run(m, 2)))
    check("Pace BMS: Stack Details 2 of 4 \"Cycles (average) --\" (0x355 bytes 4..7 zero)",
          rows.get(8, "").split() == ["Cycles", "(average)", "--"], rows)
    rows = _rows(m, lambda: (_key(m, "down"), run(m, 2)))
    check("Pace BMS: Stack Details 3 of 4 \"Master battery  pN\" (0x359 'p','N', no version in 0x35E)",
          rows.get(8, "").split() == ["Master", "battery", "pN"] and len(rows.get(8, "")) == 26, rows)
    _key(m, "up", 2)
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 2)))
    check("Pace BMS: Module State without 0x372: modules 1, counts \"--\", \"No module counts from the\"",
          rows.get(1, "").split() == ["Modules", "1"] and rows.get(2, "").split() == ["Online", "--"]
          and rows.get(5, "").split() == ["Offline", "or", "both", "off", "--"]
          and rows.get(6, "").strip() == "No module counts from the" and rows.get(7, "").strip() == "battery (frame 0x372).",
          rows)
    rows = _rows(m, lambda: (_key(m, "ok"), run(m, 6)))
    check("Pace BMS: Per-Module Details still asks, then \"No answer\" with \"It looks like a Pace BMS\"",
          any("No answer" in v for v in rows.values()) and any("Pace BMS" in v for v in rows.values())
          and not any("Pylontech firmware" in v for v in rows.values()) and len(m.modreq) > 0, (rows, m.modreq))


# ---------------------------------------------------------------------------- modules (Modbus)
def _mb(m, q, secs=0.3):
    """one Modbus request (CRC added), a short wait: the whole reply"""
    m.modbus_tx.clear()
    m.uart[3].feed(q + crc(q))
    run(m, secs)
    return bytes(m.modbus_tx)


def _mbw(m, reg, val, secs=0.3):
    a = m.mem.read8(m.syms.addr("g_modbusAddr"))
    return _mb(m, struct.pack(">BBHHBH", a, 0x10, reg, 1, 2, val), secs)


def _mbr(m, reg, n, secs=0.3):
    """registers reg.. as a list, or the exception reply (bytes) when the read is refused"""
    a = m.mem.read8(m.syms.addr("g_modbusAddr"))
    r = _mb(m, struct.pack(">BBHH", a, 3, reg, n), secs)
    if len(r) == 5 + 2 * n and r[1] == 3 and crc(r[:-2]) == r[-2:]:
        return list(struct.unpack(">%dH" % n, r[3:3 + 2 * n]))
    return r


def _mbwait(m, secs=20):
    """poll 0x1301 every 0.5 s until the read has finished; the control registers 0x1300..0x1307"""
    t0 = m.cpu.cycles / CCLK
    while m.cpu.cycles / CCLK - t0 < secs:
        st = _mbr(m, 0x1301, 1, 0.5)
        if isinstance(st, list) and st[0] not in (0, 1):
            break
    return _mbr(m, 0x1300, 8)


def modules(image):
    ee, _, _ = base_eeprom(image)
    m = _stack7(image, ee)
    c = _mbr(m, 0x1300, 8)
    check("modules over Modbus, before any request: 0x1300..0x1307 = command 0, state 0 (never), 0 reads, age 0xFFFF, "
          "0 answered, 7 reported (0x359), master firmware 0x0203, mask 0; no 29-bit frame on the bus",
          c == [0, 0, 0, 0xFFFF, 0, 7, 0x0203, 0] and m.modreq == [], (c, m.modreq))

    # ---- a read: busy at once, done, one 0x4000000
    t0 = m.cpu.cycles / CCLK
    w = _mbw(m, 0x1300, 1, 0.25)
    st = _mbr(m, 0x1301, 1, 0.25)
    check("write 1 to 0x1300: accepted; the state reads 1 (busy) at once", w[1:2] == b"\x10" and st == [1], (w.hex(), st))
    c = _mbwait(m)
    t1 = m.cpu.cycles / CCLK
    req = [(round(t - t0, 1), hex(i)) for t, i in m.modreq if t >= t0]
    check("the read finishes within 4 s: state 2 (done), 1 read, 7 modules answered, mask 0x7F, age 0..1 s",
          isinstance(c, list) and c[1:5] == [2, 1, c[3], 7] and c[3] <= 1 and c[7] == 0x7F and t1 - t0 < 4.5,
          (c, round(t1 - t0, 1)))
    check("... with one CAN request 0x4000000, no 0x5000000", [i for _, i in req] == ["0x4000000"], req)
    d = _mbr(m, 0x1500, 96)
    d2 = _mbr(m, 0x1560, 32)
    ok = isinstance(d, list) and isinstance(d2, list)
    mods = [(d + d2)[16 * i:16 * i + 16] for i in range(8)] if ok else []
    b = m.battery
    lo, hi = b.cells_min_max()
    check("module registers (16 a module from 0x1500, 6 modules in one request): module 1 lowest / highest cell, "
          "voltage, SOC, SOH 99, 100 Ah; module 2 SOH 0 (only the master sends it), 74 Ah; age <= 4 s; "
          "module 8 (none): 0, age 0xFFFF",
          ok and mods[0][0] == lo + 1 and mods[0][1] == hi - 2 and abs(mods[0][3] - int(b.voltage * 100)) <= 5
          and abs(mods[0][9] - int(b.soc)) <= 1 and mods[0][10] == 99 and mods[0][11] == 100 and mods[0][8] <= 4
          and mods[1][10] == 0 and mods[1][11] == 74 and [x[11] for x in mods[:7]] == [100, 74, 50, 50, 50, 50, 100]
          and mods[0][13] == 0x6000 and mods[7] == [0] * 8 + [0xFFFF] + [0] * 7, mods)
    s = _mbr(m, 0x1700, 8)
    check("serial number registers 0x1700..: 0 before a read with 2", s == [0] * 8, s)

    # ---- with the serial numbers; the 10 s between two requests
    t0 = m.cpu.cycles / CCLK
    _mbw(m, 0x1300, 2)
    c = _mbwait(m, 25)
    s = _mbr(m, 0x1700, 16)
    txt = [b"".join(struct.pack(">H", v) for v in s[8 * i:8 * i + 8]).decode("latin1") for i in range(2)] if isinstance(s, list) else s
    req = [(round(t, 1), hex(i)) for t, i in m.modreq]
    gaps4 = [y[0] - x[0] for x, y in zip([r for r in req if r[1] == "0x4000000"], [r for r in req if r[1] == "0x4000000"][1:])]
    after = [r for r in req if r[0] >= t0 - 0.05]
    check("write 2 right after: the 0x4000000 waits until 10 s after the last, then one 0x5000000 2 s later; "
          "state 2, 2 reads; serial numbers of modules 1 and 2 (8 registers each, 2 characters a register)",
          isinstance(c, list) and c[1:3] == [2, 2] and [i for _, i in after] == ["0x4000000", "0x5000000"]
          and min(gaps4 or [0]) >= 9.9 and after[1][0] - after[0][0] >= 1.95
          and txt == ["PPTBH00000001001", "PPTBH00000001002"], (c, req, txt))

    # ---- a client that writes every 2 s: still one request in 10 s
    n0 = len(m.modreq)
    t0 = m.cpu.cycles / CCLK
    for _ in range(15):
        _mbw(m, 0x1300, 1, 2.0)
    c = _mbwait(m, 15)                                           # the last write is served too
    req = [t for t, i in m.modreq[n0:] if i == 0x4000000]
    check("a client that writes 1 every 2 s for 30 s: 0x4000000 never within 10 s of the last, 3 or 4 of them; "
          "no 0x5000000; the read counter went up by as many", 3 <= len(req) <= 4
          and min([y - x for x, y in zip(req, req[1:])] or [10]) >= 9.9
          and all(i == 0x4000000 for _, i in m.modreq[n0:]) and isinstance(c, list) and c[2] == 2 + len(req),
          ([round(t - t0, 1) for t in req], c))
    reads = c[2] if isinstance(c, list) else -1

    # ---- nothing in the background
    n0 = len(m.modreq)
    a0 = _mbr(m, 0x1303, 1)
    run(m, 20)
    a1 = _mbr(m, 0x1303, 1)
    ag = _mbr(m, 0x1508, 1)
    check("without a write nothing is sent (20 s); the age of the read (0x1303) and of module 1 (0x1508) go up",
          len(m.modreq) == n0 and isinstance(a1, list) and isinstance(a0, list) and 19 <= a1[0] - a0[0] <= 22
          and isinstance(ag, list) and ag[0] >= 20, (m.modreq[n0:], a0, a1, ag))

    # ---- refused requests
    e1 = _mbw(m, 0x1300, 3)
    e2 = _mbw(m, 0x1301, 1)
    e3 = _mbr(m, 0x1310, 1)
    e4 = _mbr(m, 0x1780, 1)
    e5 = _mbr(m, 0x1500, 98)
    e6 = _mbw(m, 0x1500, 1)
    last = _mbr(m, 0x15F0, 16)
    check("write 3 to 0x1300: exception 3; a write to 0x1301 or 0x1500: exception 2; read 0x1310 or 0x1780: "
          "exception 2; 98 registers: exception 3; module 16 (0x15F0): 0, age 0xFFFF",
          e1[1:3] == b"\x90\x03" and e2[1:3] == b"\x90\x02" and e6[1:3] == b"\x90\x02"
          and isinstance(e3, bytes) and e3[1:3] == b"\x83\x02" and isinstance(e4, bytes) and e4[1:3] == b"\x83\x02"
          and isinstance(e5, bytes) and e5[1:3] == b"\x83\x03" and last == [0] * 8 + [0xFFFF] + [0] * 7,
          (e1.hex(), e2.hex(), e3, e4, e5, e6.hex(), last))
    c = _mbr(m, 0x1301, 2)
    check("... and none of them started a read", c == [2, reads], (c, reads))

    # ---- the screen open at the same time
    found = _extras(m, "CE_PylMenu_Open") and _go_line(m, "CE_Mod_Show", 4)
    _key(m, "ok")
    run(m, 3)
    n0 = len(m.modreq)
    _mbw(m, 0x1300, 1)
    c = _mbwait(m, 15)
    run(m, 12)
    req = [t for t, i in m.modreq if i == 0x4000000]
    check("Per-Module Details open: a Modbus read is served by the screen's own requests (never two 0x4000000 "
          "within 10 s); done", found and isinstance(c, list) and c[1] == 2
          and min([y - x for x, y in zip(req, req[1:])] or [10]) >= 9.9, (found, c, [round(t, 1) for t in req[-4:]]))
    _key(m, "back", 3)

    # ---- the client side of the emulator: the whole sequence
    from emu import rs485client
    cl = rs485client.Rs485Client(lambda: m, addr=m.mem.read8(m.syms.addr("g_modbusAddr")))
    cl.heartbeat = False
    cl.poll_s = 1000
    cl.connect()
    cl._next_poll = 1e9
    cl.read_modules(serials=True)
    for _ in range(300):
        run(m, 0.1)
        cl.tick()
        if cl.mod_job is None:
            break
    rows = cl.module_rows()
    check("emulator's RS485 client, \"Read modules ... with serial numbers\": 7 lines, the serial numbers, state done",
          len(rows) == 7 and cl.mod_status.startswith("done") and all("PPTBH" in r for r in rows), (cl.mod_status, rows[:2]))

    # ---- one module missing, no answer at all
    m = _stack7(image, ee, silent_modules={7})
    n0 = len(m.modreq)
    _mbw(m, 0x1300, 1)
    for _ in range(25):
        if len(m.modreq) > n0:
            break
        run(m, 0.2)
    _mbw(m, 0x1300, 1)                                           # while the first read collects (3 s)
    run(m, 3.5)
    c1 = _mbr(m, 0x1300, 8)
    c = _mbwait(m)
    check("module 7 does not answer: state 3 (not every module), 6 answered, mask 0x3F, after the 3 s limit",
          isinstance(c, list) and c[1] == 3 and c[4] == 6 and c[7] == 0x3F, c)
    check("... a second write while that read ran asks for one more: the state stays 1 (busy) after the first has "
          "finished (counter 1), then 3 with counter 2",
          isinstance(c1, list) and c1[1:3] == [1, 1] and isinstance(c, list) and c[1:3] == [3, 2], (c1, c))

    # ---- a stack of 16: the client needs 3 requests for the modules, 2 for the serial numbers
    m = _stack7(image, ee, modules=16, module_caps=[100] * 16)
    cl = rs485client.Rs485Client(lambda: m, addr=m.mem.read8(m.syms.addr("g_modbusAddr")))
    cl.heartbeat = False
    cl.poll_s = 1000
    cl.connect()
    cl._next_poll = 1e9
    cl.read_modules(serials=True)
    for _ in range(300):
        run(m, 0.1)
        cl.tick()
        if cl.mod_job is None:
            break
    rows = cl.module_rows()
    c = _mbr(m, 0x1300, 8)
    s = _mbr(m, 0x1778, 8)
    txt = b"".join(struct.pack(">H", v) for v in s).decode("latin1") if isinstance(s, list) else s
    check("a stack of 16 with the serial numbers: state 2, 16 answered, mask 0xFFFF; module 16's serial number at "
          "0x1778; the emulator's client shows 16 lines, each with a serial number",
          isinstance(c, list) and c[1] == 2 and c[4] == 16 and c[5] == 16 and c[7] == 0xFFFF
          and isinstance(txt, str) and txt.startswith("PPTBH") and len(rows) == 16 and cl.mod_status.startswith("done")
          and all("PPTBH" in r for r in rows) and len({r.split()[-1] for r in rows}) == 16,
          (c, txt, cl.mod_status, rows[-1:]))
    m = _stack7(image, ee, answers_module_requests=False)
    _mbw(m, 0x1300, 1)
    c = _mbwait(m)
    check("a battery that does not answer: state 4, the read counted, 0 answered",
          isinstance(c, list) and c[1:3] == [4, 1] and c[4] == 0, c)

    # ---- not possible: the battery talks RS485 only (no CAN poll)
    m = _stack7(image, ee)
    m.battery.can_enabled = False
    run(m, 60)
    n0 = len(m.modreq)
    _mbw(m, 0x1300, 1)
    st1 = _mbr(m, 0x1301, 1, 2)
    run(m, 5)
    st2 = _mbr(m, 0x1301, 1)
    check("battery on RS485 only: busy, then 5 (not possible) after 5 s; no 29-bit frame",
          st1 == [1] and st2 == [5] and len(m.modreq) == n0, (st1, st2, m.modreq[n0:]))
    check("modules over Modbus: the Community Edition's registers 0x1270.. still answer", len(ce_block(m)) == 32)


# ---------------------------------------------------------------------------------- runonce
RO_RUNNING, RO_DONE, RO_SOC, RO_STOPPED = 1, 2, 3, 4                 # gcc/port/ce_menu.c, CE_RO_*
DSPCMD_AUTO = 0                                                    # include/me3k_enums.h


def _ro(m):
    """work mode, Run Once state, command to the DSPs, charge and discharge power"""
    return (m.mem.read8(_sym(m, "g_storageMode")), m.mem.read8(_sym(m, "s_roState")),
            m.mem.read8(_sym(m, "g_dspCmdMode")), m.mem.read16(_sym(m, "g_dspChargePowerW")),
            m.mem.read16(_sym(m, "g_dspDischargePowerW")))


def _ro_ee(m):
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        e = f.read()
    return e[0x3EA0:0x3EB0], e[0x7EA0:0x7EB0]


def _ro_at_home(m):
    """the home screen's keys are installed (g_menu[0].back = Home_Back)"""
    return m.mem.read32(_sym(m, "g_menu") + 4) & ~1 == _sym(m, "Home_Back") & ~1


def _ro_to_home(m, n=8):
    """Back until the home screen (from any menu; the first key may only wake the display)"""
    if not m.backlight:
        _key(m, "back")
    for _ in range(n):
        if _ro_at_home(m):
            break
        _key(m, "back")
    run(m, 1)
    return _ro_at_home(m)


def _ro_open(m):
    """home -> main menu -> Enter Setting -> Work Mode Set -> Run Once (the 6th line)"""
    _ro_to_home(m)
    _key(m, "back")
    m.mem.write8(_sym(m, "g_menuSel"), 0)
    _key(m, "ok")
    found = _go_line(m, "Settings_OkWorkMode")
    _key(m, "ok")
    found = _go_line(m, "CE_RunOnceMenu_Open", 8) and found
    _key(m, "ok")
    return found


def _ro_digit_max(f, i, d):
    """CE_Ro_DigitMax: field 1 power 0000..3000, 2 time hh:mm up to 24:00, 3 SOC 000..100"""
    if f == 1:
        return 3 if i == 0 else (0 if d[0] >= 3 else 9)
    if f == 2:
        top = d[0] >= 2 and d[1] >= 4
        return (2, 4 if d[0] >= 2 else 9, 0 if top else 5, 0 if top else 9)[i]
    return 1 if i == 0 else (0 if d[0] >= 1 else 9)


def _ro_value(m, digits):
    """on a value line: OK, the digits (Up presses, wrapping as the editor does), OK each"""
    _key(m, "ok")
    for d in digits:
        i = m.mem.read8(_sym(m, "s_roDigit"))
        now = m.mem.read8(_sym(m, "s_roDig") + i)
        mx = _ro_digit_max(m.mem.read8(_sym(m, "g_menuSel")), i, [m.mem.read8(_sym(m, "s_roDig") + k) for k in range(4)])
        if (d - now) % (mx + 1):
            _key(m, "up", (d - now) % (mx + 1))
        _key(m, "ok")


def _ro_line(m, n):
    for _ in range(8):
        if m.mem.read8(_sym(m, "g_menuSel")) == n:
            break
        _key(m, "down")


def _ro_reboot(m):
    """Community Extras -> Reboot Device, from the home screen; 1 = it restarted"""
    _ro_to_home(m)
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
    return found and m.reboots == r0 + 1


def _ro_home(m):
    """from the Run Once screen to the home screen"""
    _ro_to_home(m)
    run(m, 1)


def runonce(image):
    """the work mode Run Once (gcc/port/ce_menu.c, CE_RunOnceMenu_Open, CE_RunOnce_Step)"""
    ee, _, _ = base_eeprom(image)
    m = machine(image, ee)
    run(m, 20)
    m.mem.write8(_sym(m, "g_dailyRestartDone"), 1)
    scr = _sym(m, "CE_RoMenu") & ~1
    a = m.mem.read8(_sym(m, "g_modbusAddr"))

    def wr(reg, val):
        return raw(m, struct.pack(">BBHHBH", a, 0x10, reg, 1, 2, val))[1:3]
    check("Run Once: Work Mode Set has a 6th line that opens Run Once Mode", _ro_open(m) and _screen(m) == scr,
          (m.mem.read8(_sym(m, "g_menuSel")), hex(_screen(m))))
    check("Run Once: opening the screen does not change the work mode", _ro(m)[:2] == (0, 0), _ro(m))
    check("Run Once: Then defaults to back to the work mode in use (Auto)",
          m.mem.read8(_sym(m, "s_roEdThen")) == 1 and m.mem.read8(_sym(m, "s_roEdPrev")) == 0)
    # Time 0:03, Then: Standby (Charge, 500 W and no SOC limit are the defaults)
    _ro_line(m, 2)
    _ro_value(m, [0, 0, 0, 3])
    check("Run Once: the time edited with the digits (3 min)", m.mem.read16(_sym(m, "s_roEdMin")) == 3,
          m.mem.read16(_sym(m, "s_roEdMin")))
    _ro_line(m, 4)
    _key(m, "ok")                                                # Then: Back to Auto -> Standby
    soc = m.mem.read16(_sym(m, "g_invStatus") + 0x58)
    m.mem.write8(_sym(m, "s_roEdSoc"), max(soc, 5))
    _ro_line(m, 5)
    _key(m, "ok")
    check("Run Once: a charge with its stop SOC already reached is refused (SOC %d %%)" % soc,
          _ro(m)[:2] == (0, 0) and m.mem.read32(_sym(m, "s_roMsg")) != 0, _ro(m))
    m.mem.write8(_sym(m, "s_roEdSoc"), 0)
    _key(m, "ok")                                                # Start
    run(m, 2)
    st = _ro(m)
    check("Run Once: Start makes it the work mode; the DSPs are told to charge with 500 W at once",
          st == (5, RO_RUNNING, DSPCMD_CHARGE, 500, 0), st)
    check("Run Once: the screen shows the running layout (one line: Stop)",
          m.mem.read8(_sym(m, "s_roShownRun")) == 1 and m.mem.read8(_sym(m, "g_menuLast")) == 0)
    a1, b1 = _ro_ee(m)
    check("Run Once: the run is saved in both EEPROM copies (0x3EA0)",
          a1 == b1 and a1[:9] == bytes([0x43, 0x45, RO_RUNNING, 0, 0x01, 0xF4, 0, 3, 0]) and a1[13:15] == bytes([0, 0])
          and a1[15] == sum(a1[:15]) & 0xFF, a1.hex())
    _ro_home(m)                                                  # the Work Mode menu locks 0x1200 (exception 7)
    r = wr(0x1200, 5)
    check("Run Once: Modbus 0x1200 = 5 refused (exception 3): only Start chooses Run Once", r == b"\x90\x03", r.hex())
    home = ""
    for _ in range(10):
        run(m, 1)
        home = m.mem.read_bytes(_sym(m, "s_resumeText"), 28).split(b"\0")[0].decode("latin-1")
        if home.startswith("Run Once"):
            break
    check("Run Once: the home screen counts down on row 1 (\"Run Once: 0:03 left\")",
          home in ("Run Once: 0:03 left", "Run Once: 0:02 left"), home)
    # a restart in the middle of the run: it goes on
    ok = _ro_reboot(m)
    run(m, 10)
    st = _ro(m)
    check("Run Once: after a restart in the middle the run goes on (charge 500 W within seconds)",
          ok and st == (5, RO_RUNNING, DSPCMD_CHARGE, 500, 0), (ok, st))
    m.mem.write8(_sym(m, "g_dailyRestartDone"), 1)
    for _ in range(240):                                         # the end: standby within a second or two
        run(m, 1)
        if _ro(m)[1] != RO_RUNNING:
            break
    st = _ro(m)
    check("Run Once: after its time the run ends; Then Standby: standby, the work mode stays Run Once",
          st == (5, RO_DONE, DSPCMD_STANDBY, 0, 0), st)
    a1, b1 = _ro_ee(m)
    check("Run Once: the end is saved", a1 == b1 and a1[2] == RO_DONE, a1.hex())
    # a restart after the end: standby from the start, not Sofar's Auto until the first minute job
    ok = _ro_reboot(m)
    seen = set()
    for _ in range(20):
        run(m, 0.5)
        if m.mem.read8(_sym(m, "g_ceEnergyRan")) or m.mem.read8(_sym(m, "s_roLoaded")):
            seen.add(m.mem.read8(_sym(m, "g_dspCmdMode")))
    st = _ro(m)
    check("Run Once: after a restart once the run is over: standby from the start, never Auto",
          ok and seen == {DSPCMD_STANDBY} and st[:3] == (5, RO_DONE, DSPCMD_STANDBY), (ok, seen, st))
    m.mem.write8(_sym(m, "g_dailyRestartDone"), 1)
    run(m, 65)
    check("Run Once: still standby after the energy manager's minute", _ro(m)[2] == DSPCMD_STANDBY, _ro(m))
    # Discharge 800 W, Stop (Then is still Standby: the screen opens with the last run's choice)
    _ro_open(m)
    then = m.mem.read8(_sym(m, "s_roEdThen"))
    _ro_line(m, 0)
    _key(m, "ok")                                                # Charge -> Discharge
    _ro_line(m, 1)
    _ro_value(m, [0, 8, 0, 0])                                   # 800 W
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 2)
    st = _ro(m)
    check("Run Once: a discharge run: the DSPs are told to discharge with 800 W", then == 0
          and st == (5, RO_RUNNING, DSPCMD_DISCHARGE, 0, 800), (then, st))
    _key(m, "ok")                                                # Stop
    run(m, 2)
    st = _ro(m)
    check("Run Once: Stop ends the run within a second or two; standby", st == (5, RO_STOPPED, DSPCMD_STANDBY, 0, 0)
          and m.mem.read8(_sym(m, "s_roShownRun")) == 0, st)
    # the SOC limit ends a run (here: written while it runs)
    _ro_line(m, 0)
    _key(m, "ok")                                                # Discharge -> Charge
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 2)
    running = _ro(m)[1] == RO_RUNNING
    soc = m.mem.read16(_sym(m, "g_invStatus") + 0x58)
    m.mem.write8(_sym(m, "s_roSoc"), max(soc, 5))
    run(m, 3)
    st = _ro(m)
    check("Run Once: the stop SOC reached ends a charge run; standby", running and st == (5, RO_SOC, DSPCMD_STANDBY, 0, 0), st)
    m.mem.write8(_sym(m, "s_roSoc"), 0)
    # the clock before the start of the run (set back): the run is over
    _key(m, "ok")                                                # the layout follows the end with a key
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 2)
    running = _ro(m)[1] == RO_RUNNING
    m.mem.write32(_sym(m, "s_roEnd"), m.mem.read32(_sym(m, "s_roEnd")) + 3600)   # as if the clock went back 1 h
    run(m, 3)
    st = _ro(m)
    check("Run Once: a clock before the start of the run (set back) ends it; standby", running and st[:3] == (5, RO_DONE, DSPCMD_STANDBY), st)
    # left for another work mode over Modbus while it runs: the run is over and stays over
    _key(m, "ok")
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 2)
    running = _ro(m)[1] == RO_RUNNING
    _ro_home(m)                                                  # the Work Mode menu locks 0x1200
    r = wr(0x1200, 0)
    run(m, 3)
    st = _ro(m)
    a1, _ = _ro_ee(m)
    check("Run Once: work mode Auto written over Modbus during a run: the run is over (stopped, saved)",
          running and r[:1] == b"\x10" and st[:2] == (0, RO_STOPPED) and a1[2] == RO_STOPPED, (running, r.hex(), st))
    # Then: back to the previous work mode (Auto): Stop switches to it, saved as the work mode
    run(m, 65)
    _ro_open(m)
    then = m.mem.read8(_sym(m, "s_roEdThen")), m.mem.read8(_sym(m, "s_roEdPrev"))
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 2)
    running = _ro(m)[:2] == (5, RO_RUNNING)
    _key(m, "ok")                                                # Stop
    run(m, 2)
    st = _ro(m)
    check("Run Once: Then back to Auto: Stop ends the run and the work mode is Auto again",
          then == (1, 0) and running and st[:2] == (0, RO_STOPPED), (then, running, st))
    a1, b1 = _ro_ee(m)
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        mode = f.read()[0x3E]
    check("Run Once: Auto saved as the work mode (EEPROM 0x3E), the record says back to Auto",
          mode == 0 and a1 == b1 and a1[13:15] == bytes([0, 1]), (mode, a1.hex()))
    run(m, 65)
    check("Run Once: Auto again: the energy manager no longer holds standby", _ro(m)[2] != DSPCMD_STANDBY, _ro(m))
    # from Passive: back to Passive, in its standby; Passive never returns to Run Once
    _ro_home(m)
    r = wr(0x1200, 3)
    run(m, 3)
    _ro_open(m)
    then = m.mem.read8(_sym(m, "s_roEdThen")), m.mem.read8(_sym(m, "s_roEdPrev"))
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 2)
    running = _ro(m)[:2] == (5, RO_RUNNING)
    _key(m, "ok")                                                # Stop
    run(m, 2)
    st = _ro(m)
    check("Run Once: started from Passive, Then back to Passive: Stop returns to Passive in its standby",
          r[:1] == b"\x10" and then == (1, 3) and running and st[:3] == (3, RO_STOPPED, DSPCMD_STANDBY)
          and m.mem.read8(_sym(m, "g_passive") + 1) == 0 and m.mem.read8(_sym(m, "g_passive")) != 5,
          (r.hex(), then, running, st))
    # during a run, Passive written over Modbus: the run is over; Passive keeps Auto (not Run Once) to return to
    _ro_open(m)
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 2)
    running = _ro(m)[:2] == (5, RO_RUNNING)
    _ro_home(m)
    r = wr(0x1200, 3)
    run(m, 3)
    st = _ro(m)
    check("Run Once: Passive written over Modbus during a run: the run is over, Passive's previous mode is Auto",
          running and r[:1] == b"\x10" and st[:2] == (3, RO_STOPPED) and m.mem.read8(_sym(m, "g_passive")) == 0,
          (running, r.hex(), st, m.mem.read8(_sym(m, "g_passive"))))
    # only Start may choose Run Once: Sofar's Passive timeout on an 'F' serial returns to g_passive.unk00
    sn = _sym(m, "g_productSN") + 3
    sn0 = m.mem.read8(sn)
    m.mem.write8(sn, ord("F"))
    m.mem.write8(_sym(m, "g_passive"), 0)                        # control: the timeout returns to Auto ...
    m.mem.write16(_sym(m, "g_passive") + 8, 3)                   # remote timeout 3 s
    run(m, 8)
    ctrl = _ro(m)[0]
    wr(0x1200, 3)                                                # Passive again (WorkMode_Set sets unk00) ...
    for _ in range(10):
        run(m, 0.5)
        if _ro(m)[0] == 3:
            break
    run(m, 0.5)
    m.mem.write8(_sym(m, "g_passive"), 5)                        # ... then not to Run Once
    run(m, 8)
    st = _ro(m)
    check("Run Once: Sofar's Passive timeout returning to work mode 5 is refused (only Start chooses it); "
          "control: the same timeout returns to Auto", ctrl == 0 and st[0] == 3 and st[1] != RO_RUNNING, (ctrl, st))
    m.mem.write8(sn, sn0)
    m.mem.write16(_sym(m, "g_passive") + 8, 0xFFFF)
    m.mem.write8(_sym(m, "g_passive"), 0)
    r = wr(0x1200, 0)                                            # Auto again
    run(m, 65)
    # the Discharge Depth: a discharge stop SOC under it is refused at Start
    dep = _sym(m, "g_bms") + 0x14
    dep0 = m.mem.read16(dep)
    m.mem.write16(dep, 50)
    _ro_open(m)
    _ro_line(m, 0)
    _key(m, "ok")                                                # Discharge
    m.mem.write8(_sym(m, "s_roEdSoc"), 20)
    _ro_line(m, 5)
    _key(m, "ok")
    msg = m.mem.read_bytes(m.mem.read32(_sym(m, "s_roMsg")), 30).split(b"\0")[0].decode("latin-1") \
        if m.mem.read32(_sym(m, "s_roMsg")) else ""
    check("Run Once: a discharge stop SOC under the Discharge Depth is refused (\"Discharge Depth: min 50%\")",
          _ro(m)[:2] != (5, RO_RUNNING) and msg == "Discharge Depth: min 50%", (msg, _ro(m)))
    m.mem.write16(dep, dep0)
    m.mem.write8(_sym(m, "s_roEdSoc"), 0)
    # the end by time with Then back to Auto: 0:01 charge
    _ro_line(m, 0)
    _key(m, "ok")                                                # Charge
    _ro_line(m, 2)
    _ro_value(m, [0, 0, 0, 1])
    then = m.mem.read8(_sym(m, "s_roEdThen")), m.mem.read8(_sym(m, "s_roEdPrev"))
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 2)
    running = _ro(m)[:2] == (5, RO_RUNNING)
    for _ in range(90):
        run(m, 1)
        if _ro(m)[1] != RO_RUNNING:
            break
    run(m, 2)                                                    # the screen is redrawn once a second
    st = _ro(m)
    m.eeprom.save()
    with open(m.ee_path, "rb") as f:
        mode = f.read()[0x3E]
    check("Run Once: the time up with Then back to Auto: Auto again, saved (EEPROM 0x3E); the screen follows",
          then == (1, 0) and running and st[:2] == (0, RO_DONE) and mode == 0
          and (m.mem.read8(_sym(m, "s_roShownRun")) == 0                     # the layout followed, or the menu
               or m.mem.read32(_sym(m, "g_uiPeriodicFn")) & ~1 != _sym(m, "CE_Ro_Draw") & ~1),   # timed out meanwhile
          (then, running, st, mode, m.mem.read8(_sym(m, "s_roShownRun")), hex(_screen(m))))
    # a run that ended while the inverter was off: at the start Then applies (back to Auto)
    _ro_open(m)
    _ro_line(m, 2)
    _ro_value(m, [0, 0, 1, 0])                                   # 0:10
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 2)
    running = _ro(m)[:2] == (5, RO_RUNNING)
    _ro_home(m)
    m.rtc.offset += 3600                                         # off for an hour (the clock chip runs on)
    ok = _ro_reboot(m)
    seen = set()
    for _ in range(20):
        run(m, 0.5)
        if m.mem.read8(_sym(m, "s_roLoaded")):
            seen.add(m.mem.read8(_sym(m, "g_dspCmdMode")))
    st = _ro(m)
    check("Run Once: a run whose end passed while the inverter was off: at the start back to Auto, never a charge",
          running and ok and st[:2] == (0, RO_DONE) and DSPCMD_CHARGE not in seen, (running, ok, st, seen))
    m.rtc.offset -= 3600
    runonce_eps(image)


def runonce_eps(image):
    """Run Once while EPS runs: EPS first (Auto to the DSPs), the run goes on afterwards; Start refused in EPS"""
    ee, _, _ = base_eeprom(image)
    m = machine(image, put(ee, 0x35, b"U"))                      # EPS Mode on
    md = m.dsp.model
    md.load_w = 600
    run(m, 20)
    m.mem.write8(_sym(m, "g_dailyRestartDone"), 1)
    _ro_open(m)
    _ro_line(m, 2)
    _ro_value(m, [0, 0, 0, 5])                                   # 0:05, charge 500 W
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 3)
    before = _ro(m)
    md.outage = True
    run(m, 15)
    st = _ro(m)
    check("Run Once in EPS: the grid gone, EPS runs and the DSPs get Auto, not the charge; the run goes on",
          before[:3] == (5, RO_RUNNING, DSPCMD_CHARGE) and md.run_state(m.battery) == 5 and st[:3] == (5, RO_RUNNING, DSPCMD_AUTO),
          (before, md.run_state(m.battery), st))
    if not m.backlight:
        _key(m, "back")
    _key(m, "ok")                                                # Stop -> the set-up layout follows
    run(m, 3)
    _ro_line(m, 5)
    _key(m, "ok")                                                # Start in EPS
    msg = m.mem.read_bytes(m.mem.read32(_sym(m, "s_roMsg")), 30).split(b"\0")[0].decode("latin-1") \
        if m.mem.read32(_sym(m, "s_roMsg")) else ""
    check("Run Once in EPS: Start refused (\"Not during EPS (backup)\")", msg == "Not during EPS (backup)"
          and _ro(m)[1] != RO_RUNNING, (msg, _ro(m)))
    md.outage = False
    run(m, 30)
    st = _ro(m)
    check("Run Once after EPS: stopped during EPS with Then back to Auto: Auto, the run stopped",
          st[:2] == (0, RO_STOPPED), st)
    # a run through an outage: Auto in EPS, the charge again when the grid is back
    _ro_line(m, 5)
    _key(m, "ok")
    run(m, 3)
    md.outage = True
    run(m, 15)
    eps = _ro(m)
    md.outage = False
    for _ in range(60):
        run(m, 1)
        if _ro(m)[2] == DSPCMD_CHARGE:
            break
    st = _ro(m)
    check("Run Once: through an outage the run goes on: Auto in EPS, charge 500 W again with the grid back",
          eps[:3] == (5, RO_RUNNING, DSPCMD_AUTO) and st == (5, RO_RUNNING, DSPCMD_CHARGE, 500, 0), (eps, st))



def lockstep(image):
    """The emulator's fast execution against its plain interpreter (lockstep.py): every other group uses it."""
    import random
    import lockstep as ls
    cov = {}
    n, ins, d = ls.fuzz(800, 1, 300, cov)
    check("fast execution = interpreter: %d random programs" % n, n == 800 and not d, d or ins)
    check("... each form (calls with BX LR / POP {pc} returns, a branch ending an IT block, TBB / TBH, LDR pc from a "
          "table, BASEPRI, SVC, constant addresses) ran in at least 100 of them", all(cov.get(f, 0) >= 100 for f in ls.FORMS), cov)
    n2, _, d2 = ls.fuzz(200, 2, 120, hot=2)
    check("... %d more with translation after 2 starts (one instruction at a time, then translated)" % n2, n2 == 200 and not d2, d2)
    missed = [f for f in ls.FORMS if not ls.mutation(f)]
    check("... and a deliberately wrong translation of each form is found (it runs translated, and it is compared)", not missed, missed)
    ee = base_eeprom(image)[0]
    seq = "ok,down,ok,down,down,ok,back,back,down,ok,ok,up,ok,back,back,back,up,up,ok,down,ok,back,back".split(",")

    def pair(data):
        return lambda blocks: machine(image, data, blocks=blocks)
    d = ls.machines(pair(b"\xff" * 0x8000), 10, [(3 + 0.6 * i, "ok") for i in range(11)])
    check("fast execution = interpreter: first start and wizard", not d, d)
    d = ls.machines(pair(ee), 20, [(2 + 0.7 * i, k) for i, k in enumerate(seq)])
    check("fast execution = interpreter: start, screens and menus", not d, d)
    d = ls.machines(pair(ee), 20, [(2 + 0.7 * i, k) for i, k in enumerate(seq)], hot=0)
    check("... the same with every block translated at once (no start threshold)", not d, d)
    d = ls.machines(pair(ee), 5, [(0.5 + 0.7 * i, k) for i, k in enumerate(seq[:6])], random.Random(7))
    check("fast execution = interpreter: slices of random length", not d, d)
    d = ls.machines(pair(ee), 5, [(0.5 + 0.7 * i, k) for i, k in enumerate(seq[:6])], random.Random(7), hot=0)
    check("... the same with every block translated at once", not d, d)

# ----------------------------------------------------------------------------------- rs485stats
def rs485stats(image):
    """System Information page 4: the RS485 statistics. What each kind of traffic counts, the live redraw,
    the layout, OK = reset, the live draw stopped when the page is left. (That the replies are unchanged
    is the rs485 group's part; line errors cannot be made in the emulator.)"""
    ee, _, _ = base_eeprom(image)
    ee[0x1307] = ee[0x5307] = 0xAA                               # Meter Control off: the slave runs
    m = machine(image, ee)
    run(m, 14)
    A = m.syms.addr
    addr = m.mem.read8(A("g_modbusAddr"))
    draw = A("LCD_DrawText") & ~1
    LABELS = ("RS485   OK: reset", "Answered", "Bad CRC / shifted", "Broken frames", "Line errors", "Other bytes",
              "Slowest reply", "Longest gap", "Last request")

    def page(secs=1.2):
        """the rows page 4 draws in `secs` (live: Task08 redraws it every second), as drawn (not stripped)"""
        rows, prev = {}, m.cpu.hooks.get(draw)

        def hook(c):
            rows[c.r[1] & 0xFF] = bytes(m.mem.read8(c.r[2] + i) for i in range(40)).split(b"\0")[0].decode("ascii", "replace")
            return prev(c) if prev else False
        m.cpu.hooks[draw] = hook
        m.cpu.cache.pop(draw, None)
        run(m, secs)
        if prev:
            m.cpu.hooks[draw] = prev
        else:
            del m.cpu.hooks[draw]
        m.cpu.cache.pop(draw, None)
        return rows

    def vals(rows):
        """label -> value text (what follows the label, blanks stripped)"""
        return {k: rows[i][len(k):].strip() if rows.get(i, "").startswith(k) else None for i, k in enumerate(LABELS)}

    def num(v, k):
        try:
            return int(v[k].split()[0])
        except (TypeError, ValueError, IndexError):
            return -1

    def counts(v):
        bc = (v["Bad CRC / shifted"] or "-1/-1").split("/")
        return (num(v, "Answered"), int(bc[0]), int(bc[1]), num(v, "Broken frames"), num(v, "Line errors"), num(v, "Other bytes"))

    def live():
        return m.mem.read32(A("g_uiPeriodicFn")) & ~1, m.mem.read8(A("g_sysFlags") + 2) >> 1 & 1

    def open4():
        _extras(m, "CE_BuildInfo")
        _key(m, "up")                                            # Up from page 1: page 4

    def feed(b, secs=1.2):
        m.modbus_tx.clear()
        m.uart[3].feed(b)
        run(m, secs)
        return bytes(m.modbus_tx)

    open4()
    rows = page()
    v = vals(rows)
    check("page 4: the title row, all counters 0, no reply yet, \"Last request none yet\", no line errors",
          rows.get(0) == "RS485   OK: reset   4 of 4" and counts(v) == (0, 0, 0, 0, 0, 0)
          and v["Slowest reply"] == "--" and v["Last request"] == "none yet", rows)
    g = num(v, "Longest gap")
    check("... Longest gap is Task07's period, about 160 ms", 150 <= g <= 300 and v["Longest gap"].endswith(" ms"), v["Longest gap"])
    check("... live: Task08 redraws it (g_uiPeriodicFn = CE_Rs_Draw, liveScreen)", live() == (A("CE_Rs_Draw") & ~1, 1), live())

    # good requests: FC 0x03, Sofar's heartbeat 0x49, a passive command 0x42
    sent = 0
    for q in (struct.pack(">BBHH", addr, 3, 0x210, 1), bytes([addr, 0x49, 0x22, 0x01, 0x22, 0x02]),
              struct.pack(">BBHH", addr, 0x42, 0x0100, 0x5555), struct.pack(">BBHH", addr, 3, 0x1270, 2)):
        r = feed(q + crc(q))
        sent += len(r) > 4 and crc(r[:-2]) == r[-2:]
    v = vals(page())
    check("good requests (FC 0x03, 0x49, 0x42): Answered = the replies sent (%d), nothing else counted" % sent,
          sent >= 3 and counts(v) == (sent, 0, 0, 0, 0, 0), (sent, v))
    s = num(v, "Slowest reply")
    check("... Slowest reply: request in to reply out, ms", 0 <= s <= 300 and v["Slowest reply"].endswith(" ms"), v["Slowest reply"])
    check("... Last request a second or two ago", 0 <= num(v, "Last request") <= 3 and v["Last request"].endswith(" s ago"), v["Last request"])
    run(m, 5)
    v = vals(page())
    check("... counts up with no traffic", 5 <= num(v, "Last request") <= 9, v["Last request"])

    q = struct.pack(">BBHH", addr, 3, 0x210, 1)
    good = q + crc(q)
    bad = q + bytes([crc(q)[0] ^ 0x55, crc(q)[1]])
    r = feed(bad)
    v = vals(page())
    check("a wrong CRC: no reply, Bad CRC 1, shifted 0", r == b"" and counts(v) == (sent, 1, 0, 0, 0, 0), (r.hex(), v))

    for stray in (0x00, 0x88, addr):
        before = counts(vals(page()))
        r = feed(bytes([stray]) + good)
        tail = good[-1]                                          # the byte left over after the 8 that were taken
        other = 0 if tail in (addr, 0x00, 0x88) else 1
        v = vals(page())
        c = counts(v)
        check("a stray byte 0x%02X before a good request: no reply, Bad CRC +1, shifted +1, the byte left over is an "
              "other byte" % stray, r == b"" and c[1] == before[1] + 1 and c[2] == before[2] + 1
              and c[5] == before[5] + other and c[0] == before[0], (before, c, r.hex()))
        run(m, 1)                                                # a byte that started a frame is dropped by the time-out

    before = counts(vals(page()))
    r = feed(good[:3], 1.5)
    v = vals(page())
    check("a request cut short, then silence (the 500 ms time-out): no reply, Broken frames +1",
          r == b"" and counts(v)[3] == before[3] + 1 and counts(v)[:3] == before[:3], (before, counts(v)))

    # a request for another address, with no byte that could start a frame for us (0x00 starts one too)
    oa = next(a for a in (0x07, 0x09, 0x0B) if a != addr)
    for reg in range(0x1234, 0x1300):
        o = struct.pack(">BBHH", oa, 3, reg, oa << 8 | oa)
        o += crc(o)
        if not set(o) & {addr, 0x00, 0x88}:
            break
    before = counts(vals(page()))
    r = feed(o)
    v = vals(page())
    check("a request for another address: no reply, its %d bytes are other bytes, nothing else" % len(o),
          r == b"" and counts(v) == before[:5] + (before[5] + len(o),), (before, counts(v), o.hex()))
    check("no line errors throughout (the emulator gives no byte a framing error)", counts(v)[4] == 0, v)

    # with address 3 every FC 0x03 has byte 1 = the address: a wrong CRC alone is not "shifted"; a stray 3 before it is
    m.mem.write8(A("g_modbusAddr"), 3)
    q3 = struct.pack(">BBHH", 3, 3, 0x210, 1)
    q3 += crc(q3)
    before = counts(vals(page()))
    r1 = feed(q3)
    r2 = feed(q3[:-2] + bytes([q3[-2] ^ 0x55, q3[-1]]))
    v = vals(page())
    c = counts(v)
    check("address 3: a good FC 0x03 is answered; one with a wrong CRC: Bad CRC +1, not counted as shifted",
          len(r1) == 7 and r2 == b"" and c[0] == before[0] + 1 and c[1] == before[1] + 1 and c[2] == before[2], (before, c))
    r3 = feed(b"\x03" + q3)
    run(m, 1)
    c2 = counts(vals(page()))
    check("... a stray 3 before a good request: Bad CRC +1, shifted +1", r3 == b"" and c2[1] == c[1] + 1 and c2[2] == c[2] + 1, (c, c2))
    m.mem.write8(A("g_modbusAddr"), addr)

    # the layout: 26 columns, every value ends at the last one
    rows = page()
    check("layout: every row 26 columns, the value ends at the last column",
          all(len(rows.get(i, "")) == 26 and rows[i][-1] != " " for i in range(9)), rows)

    # OK: everything 0 (Task07 carries it out), the bus guard count is not touched
    _key(m, "ok")
    v = vals(page())
    check("OK on page 4: all counters 0, Slowest reply --, still on page 4 and live",
          counts(v) == (0, 0, 0, 0, 0, 0) and v["Slowest reply"] == "--" and v["Last request"] != "none yet"
          and live()[0] == A("CE_Rs_Draw") & ~1, v)
    r = feed(good)
    v = vals(page())
    check("... counting goes on after it", len(r) == 7 and counts(v)[0] == 1, v)
    rg = ask(m, 3, 0x1272, 1)
    check("... the bus guard register 0x1272 untouched (0)", rg[3:5] == b"\0\0", rg.hex())

    # leaving the page stops the live draw
    r1 = _rows(m, lambda: (_key(m, "down"), run(m, 2)))
    check("Down from page 4: page 1 \"Build Information 1 of 4\", the live draw stopped, no row of page 4 drawn after it",
          live() == (0, 0) and not any(x.startswith(L) for x in r1.values() for L in LABELS[1:]) and r1.get(0, "").split() == ["Build", "Information", "1", "of", "4"], (live(), r1))
    _key(m, "up")
    r1 = _rows(m, lambda: (_key(m, "up"), run(m, 2)))
    check("Up from page 4: page 3, the live draw stopped, no row of page 4 drawn after it", live() == (0, 0)
          and not any(x.startswith(L) for x in r1.values() for L in LABELS[1:]) and " ".join(r1.get(0, "").split()) == "Restarts 3 of 4",
          (live(), r1))
    _key(m, "down")
    check("... Down: page 4 live again", live()[0] == A("CE_Rs_Draw") & ~1, live())
    _key(m, "back")
    check("Back from page 4: the live draw stopped", live() == (0, 0) and _screen(m) == _sym(m, "CE_Extras") & ~1, live())
    _key(m, "ok")
    m.mem.write16(A("g_menuTimeout"), 100)                       # the menu time-out: 1 s to the dark display, 10 s more
    _key(m, "up")
    run(m, 13)
    r1 = _rows(m, lambda: run(m, 2))
    check("the menu time-out on page 4: the live draw stopped (the home screen's own liveScreen), nothing of page 4 drawn",
          live()[0] == 0 and _ro_at_home(m) and not any(v.startswith(L) for v in r1.values() for L in LABELS[1:]), (live(), r1))
    alive(m, "RS485 statistics")

    # Meter Control on: the port polls the energy meter, there is no Modbus slave to count for
    e = bytearray(ee)
    e[0x1307] = e[0x5307] = 0x55
    m = machine(image, e)
    run(m, 14)
    open4()
    rows = page()
    check("Meter Control on: \"Port energy meter\" on the last row", rows.get(8) == "Port" + " " * 10 + "energy meter", rows.get(8))


def rs485fast(image):
    """The RS485 fast wake (gcc/port/ce_rs485.c): a request answered 10..40 ms after its last
    byte when the line was quiet before it or carries only our conversation; foreign traffic, a bad frame
    or a deferred function: the 160 ms tick, as before; the periodic work stays on the 160 ms tick; at
    most 3 fast passes between two 160 ms passes."""
    import random
    ee, _, _ = base_eeprom(image)
    ee[0x1307] = ee[0x5307] = 0xAA                               # Meter Control off: the slave runs
    m = machine(image, ee)
    run(m, 14)
    A = m.syms.addr
    a = m.mem.read8(A("g_modbusAddr"))
    posts = lambda: m.mem.read32(A("s_fastPosts"))               # noqa: E731
    rnd = random.Random(30)
    char = 10 / 9600

    def req(fc=3, reg=0x200, n=10):
        q = struct.pack(">BBHH", a, fc, reg, n)
        return q + crc(q)

    def latency(q, limit=0.5):
        """ms from the end of the request on the wire to the first reply byte; None: no reply"""
        m.modbus_tx.clear()
        m.uart[3].feed(q)
        t0 = m.cpu.cycles + int(len(q) * char * CCLK)
        while not m.modbus_tx and m.cpu.cycles - t0 < limit * CCLK:
            run(m, 0.001)
        return round((m.cpu.cycles - t0) / CCLK * 1000) if m.modbus_tx else None

    def reply_done():
        n = -1
        while len(m.modbus_tx) != n:                             # until the reply has stopped growing
            n = len(m.modbus_tx)
            run(m, 0.01)

    # 1. a lone request at a random moment
    lat = []
    for _ in range(30):
        run(m, rnd.uniform(0.2, 0.5))
        lat.append(latency(req()))
        reply_done()
    srt = sorted(lat) if None not in lat else [0]
    check("a lone request: the first reply byte 10..50 ms after it, the median under 30 (30 at random moments: %s..%s, median %s ms;"
          " up to 40 ms after a 160 ms pass)" % (srt[0], srt[-1], srt[len(srt) // 2]),
          None not in lat and srt[-1] <= 50 and srt[0] >= 9 and srt[len(srt) // 2] < 30, lat)

    # 2. a client polling back to back: every request fast (300: a 160 ms pass lands in some of them)
    lat, p0 = [], posts()
    run(m, 0.3)
    for _ in range(300):
        run(m, rnd.uniform(0, 0.01))                             # a real client is not in step with the 10 ms tick
        lat.append(latency(req(3, 0x200 + rnd.randrange(16), rnd.randrange(1, 30))))
        reply_done()
    check("a client polling back to back (next request right after each reply): all fast, at most %s ms" % max(l or 999 for l in lat),
          None not in lat and max(lat) <= 50 and posts() - p0 > 0, (lat, posts() - p0))
    ok = all(m.mem.read8(A(n)) == 0 for n in ("s_fastWake",))
    check("... no fast wake left pending", ok)

    # 3. foreign traffic every 33 ms: no fast wakes (the first at most), our request then waits for the tick; fast again after 150 ms of quiet
    oa = 0x07 if a != 0x07 else 0x09
    for v in range(0x0101, 0x7F7F):                              # a frame with no byte that starts one of ours (0x00, 0x88, a)
        other = struct.pack(">BBHH", oa, 3, v, 4 << 8 | 4)
        other += crc(other)
        if not set(other) & {0, 0x88, a}:
            break
    p0 = posts()
    for _ in range(60):                                          # 2 s of frames for another device, 33 ms apart (quiet ticks between)
        m.uart[3].feed(other)
        run(m, 0.033)
    busy = posts() - p0
    check("frames for another device every 33 ms for 2 s: at most the first gets a fast wake (%d)" % busy, busy <= 1, busy)
    p0 = posts()
    l1 = latency(req())
    reply_done()
    check("... our request right after them: answered on the 160 ms tick, no fast wake (%s ms)" % l1, l1 is not None and posts() == p0, (l1, posts() - p0))
    run(m, 0.3)
    p0 = posts()
    l2 = latency(req())
    reply_done()
    check("... after 150 ms of quiet our request is fast again (%s ms)" % l2, l2 is not None and l2 <= 50, (l2, posts() - p0))

    # 3b. foreign traffic full of 0x00 / 0x88 / our address (pseudo-frames that swallow bytes): no more than one fast wake
    run(m, 0.3)
    p0 = posts()
    junk = bytes([0x00, 0x05, 0x88, 0x10, a, 0x22, 0x00, 0x00, 0x31, 0x88, 0x00, 0x07])
    for _ in range(60):
        m.uart[3].feed(junk)
        run(m, 0.033)
    busy = posts() - p0
    run(m, 0.6)
    check("frames full of 0x00 / 0x88 / our address every 33 ms for 2 s: at most one fast wake (%d)" % busy, busy <= 1, busy)
    run(m, 0.3)
    l4 = latency(req())
    reply_done()
    check("... then, after 150 ms of quiet, our request is answered fast (%s ms)" % l4, l4 is not None and l4 <= 50, l4)

    # 4. continuous foreign bytes without a gap: no fast wake
    p0 = posts()
    m.uart[3].feed(bytes([oa]) * 1000)                            # about 1 s at 9600 baud, back to back
    run(m, 1.2)
    check("1000 foreign bytes without a gap, then quiet: no fast wake (the 160 ms tick takes them)", posts() - p0 == 0, posts() - p0)
    run(m, 0.3)

    # 5. a bad-CRC request breaks the conversation: the next one back to back waits for the tick
    run(m, 0.3)
    latency(req())
    reply_done()
    q = bytearray(req())
    q[-1] ^= 0xFF
    m.modbus_tx.clear()
    m.uart[3].feed(bytes(q))
    run(m, len(q) * char + 0.06)                                 # taken by a fast pass; then at once the next (under 150 ms of quiet)
    own = m.mem.read8(A("s_ownTalk"))
    p0 = posts()
    l3 = latency(req())
    reply_done()
    check("a request with a bad CRC ends the conversation (s_ownTalk 0); the next back to back: no fast wake", own == 0 and l3 is not None and posts() == p0,
          (own, l3, posts() - p0))

    # 6. a frame split by a 50 ms pause: answered once, right
    run(m, 0.4)
    q = req()
    m.modbus_tx.clear()
    m.uart[3].feed(q[:3])
    run(m, 0.05)
    m.uart[3].feed(q[3:])
    run(m, 0.4)
    r = bytes(m.modbus_tx)
    check("a request split by a 50 ms pause: one whole reply", len(r) == 5 + 20 and r[:3] == bytes([a, 3, 20]) and r[-2:] == crc(r[:-2]), r.hex())

    # 7. a deferred function waiting for Task09: no fast wake
    run(m, 0.4)
    p0 = posts()
    m.mem.write8(A("g_modbusNoReply"), 1)
    m.uart[3].feed(req())
    run(m, 0.05)
    held = posts() - p0
    run(m, 0.5)
    check("while Task09 has a deferred function to answer (g_modbusNoReply): no fast wake", held == 0, held)

    # 7b. the bus guard keeps its ~320..480 ms while fast passes run: driver left on (P2.13), requests of an
    # unknown function every 200 ms (each after 150 ms of quiet: a fast pass; no reply turns the driver off)
    run(m, 0.4)
    nr = struct.pack(">BBHH", a, 0x7E, 0, 0)
    nr += crc(nr)
    p0 = posts()
    m.gpio.out[2] |= 1 << 13
    t0, freed = m.cpu.cycles, None
    for _ in range(100):
        if _ % 20 == 0:
            m.uart[3].feed(nr)
        run(m, 0.01)
        if not (m.gpio.out[2] >> 13) & 1:
            freed = round((m.cpu.cycles - t0) / CCLK * 1000)
            break
    check("the bus guard frees a driver left on after 2..3 of the 160 ms passes (%s ms), fast passes (%d) do not count"
          % (freed, posts() - p0), freed is not None and 300 <= freed <= 500 and posts() > p0, (freed, posts() - p0))

    # 8. the periodic work stays on the 160 ms tick: under back-to-back traffic every full pass 16 ticks apart,
    # the bus guard only in full passes, at most 3 fast passes between two 160 ms passes
    stamps, guards, passes = [], [0], []
    hooks = {}

    def hook(name, fn):
        ad = A(name) & ~1
        prev = m.cpu.hooks.get(ad)
        hooks[ad] = prev

        def h(c):
            fn()
            return prev(c) if prev else False
        m.cpu.hooks[ad] = h
        m.cpu.cache.pop(ad, None)
    now = lambda: m.mem.read32(A("OSTime"))                       # noqa: E731
    hook("CE_Rs485_Pass", lambda: stamps.append(now()))
    hook("CE_Rs485_BusGuard", lambda: guards.__setitem__(0, guards[0] + (m.mem.read8(A("s_fastPass")) == 0)))
    hook("CE_Rs485_Parse", lambda: passes.append(now()))
    for _ in range(60):
        run(m, rnd.uniform(0, 0.01))
        latency(req(3, 0x200, rnd.randrange(1, 40)))
        reply_done()
    for ad, prev in hooks.items():
        if prev:
            m.cpu.hooks[ad] = prev
        else:
            del m.cpu.hooks[ad]
        m.cpu.cache.pop(ad, None)
    d = sorted(set(b - a_ for a_, b in zip(stamps, stamps[1:])))
    dense = max(sum(1 for t in passes if s <= t < e) for s, e in zip(stamps, stamps[1:]))   # between two 160 ms passes
    check("under back-to-back requests the full passes stay 160 ms apart %s, the bus guard runs only in them (%d / %d)"
          % (d, guards[0], len(stamps)), d == [16] and guards[0] == len(stamps), (d, guards[0], len(stamps)))
    check("... at most 4 passes from one 160 ms pass to the next (%d)" % dense, dense <= 4, dense)
    # 9. the cost for the lower tasks: their passes per second idle and under back-to-back reads of 60 registers
    LOOPS = ("EnergyLog_Tick", "Task09_PeriodicJobs")            # once per pass of Task08, of Task09
    calls = {n: 0 for n in LOOPS}
    for n in LOOPS:
        ad = A(n)
        if ad is None:
            continue

        def h(c, n=n):
            calls[n] += 1
            return False
        m.cpu.hooks[ad & ~1] = h
        m.cpu.cache.pop(ad & ~1, None)

    def rates(load, secs=10):
        c0, t0 = dict(calls), m.cpu.cycles
        while m.cpu.cycles < t0 + secs * CCLK:
            if load:
                latency(req(3, 0x200, 60))
                reply_done()
            else:
                run(m, 0.5)
        dt = (m.cpu.cycles - t0) / CCLK
        return {n: round((calls[n] - c0[n]) / dt, 2) for n in LOOPS}
    idle, busy = rates(False), rates(True)
    for n in LOOPS:
        ad = A(n)
        if ad is not None and (ad & ~1) in m.cpu.hooks:
            del m.cpu.hooks[ad & ~1]
            m.cpu.cache.pop(ad & ~1, None)
    low = [n for n in LOOPS if abs(busy[n] - idle[n]) > 0.1 * idle[n] + 0.1]
    check("the lower tasks' passes per second under back-to-back reads of 60 registers as when idle (idle %s, busy %s)" % (idle, busy),
          not low and any(idle.values()), low)


# ----------------------------------------------------------------------------- rs485defer
def rs485defer(image):
    """The functions Task09 carries out for RS485 (CE_Rs485_Deferred in gcc/port/ce_rs485.c): replies as Sofar's, and
    another request that comes in while one waits for the DSPs does not change the table, is answered itself, and is
    never mixed into the first one's reply"""
    ee, _, _ = base_eeprom(image)
    ee[0x1307] = ee[0x5307] = 0xAA                               # Meter Control off: the slave runs
    m = machine(image, ee)
    run(m, 14)
    A, link = m.syms.addr, m.dsp
    a = m.mem.read8(A("g_modbusAddr"))
    real, sent, during = link.handle, [], []

    def handle(cmd, data, frame):
        """table 0x30 is written: noted; with something in during, this first try gets no answer (the firmware sends the
        table again after 0.5 s) and meanwhile the bytes come in on RS485, or the function in during is called"""
        if cmd == 0x06 and data[0] == 0x30:
            sent.append(bytes(data[1:]))
            if during:
                x = during.pop()
                x() if callable(x) else m.uart[3].feed(x)
                return None
        return real(cmd, data, frame)
    link.handle = handle

    def frame(adr, fc, reg, n, data=b""):
        q = struct.pack(">BBHH", adr, fc, reg, n) + data
        return q + crc(q)

    def go(q, meanwhile=b"", secs=3.5):
        """q on the line, meanwhile while the DSPs do not answer; all that was sent back"""
        sent.clear()
        m.modbus_tx.clear()
        if meanwhile:
            during.append(meanwhile)
        m.uart[3].feed(q)
        run(m, secs)
        during.clear()
        return bytes(m.modbus_tx)

    ta, tb, t3a = bytes(range(0x40, 0x60)), bytes(range(0x80, 0xA0)), bytes(range(0x10, 0x50))
    wa, wb = frame(a, 0x13, 0x1000, 16, ta), frame(a, 0x13, 0x1000, 16, tb)
    r3 = frame(a, 3, 0x200, 10)
    is3 = lambda r: len(r) == 25 and r[:3] == bytes((a, 3, 20)) and crc(r[:-2]) == r[-2:]   # noqa: E731

    # 1. a client that waits
    for adr in (a, 0x88, 0):
        q = frame(adr, 0x13, 0x1000, 16, ta)
        r = go(q, secs=1.5)
        check("0x13 to address 0x%02X: table 0x30 written once, the request comes back" % adr, r == q and sent == [ta], (r.hex(), len(sent)))
        r = go(frame(adr, 4, 0x1000, 16), secs=1.5)
        check("0x04 to address 0x%02X: table 0x30 read" % adr, r == bytes((adr, 4, 32)) + ta + crc(bytes((adr, 4, 32)) + ta), r.hex())
    r = go(frame(a, 4, 0x1000, 97), secs=1.8)
    check("0x04, 97 registers (the longest reply): 199 bytes, CRC right, zeros behind the table", len(r) == 199 and crc(r[:-2]) == r[-2:]
          and r[3:35] == ta and not any(r[35:197]), r.hex())
    q = frame(a, 7, 0x3000, 32, t3a)
    r = go(q, secs=1.5)
    check("0x07: table 0x3A written, the request comes back", r == q and link.params.get(0x3A) == t3a, r.hex())
    for fc in (0x31, 0x32):
        q = frame(a, fc, 0, 0)
        r = go(q, secs=1.5)
        check("0x%02X: the request comes back" % fc, r == q, r.hex())
    flag = lambda: m.mem.read8(A("g_modbusNoReply"))             # noqa: E731

    def watch(name, note):
        """note(cpu) at every call of the function; returns the function that ends it"""
        e = A(name) & ~1
        prev = m.cpu.hooks.get(e)
        m.cpu.hooks[e] = lambda c: (note(c), prev(c) if prev else False)[1]
        m.cpu.cache.pop(e, None)

        def end():
            if prev:
                m.cpu.hooks[e] = prev
            else:
                del m.cpu.hooks[e]
            m.cpu.cache.pop(e, None)
        return end
    n1 = []
    end = watch("Sofar_Fn01_DspSetting", lambda c: n1.append(1))
    r = go(frame(0x88, 1, 0x0161, 0), secs=1.5)
    end()
    check("0x01: carried out once, no reply", n1 == [1] and r == b"" and not flag(), (n1, r.hex(), flag()))
    r = go(frame(a, 8, 0, 0), secs=1.5)
    check("0x08: no reply, nothing left waiting", r == b"" and not flag(), (r.hex(), flag()))
    fl = []                                                      # the reply of Task09: the flag still set (no fast wake can cut in)
    end = watch("Uart3_Send", lambda c: fl.append(flag()))
    go(wa, secs=1.5)
    end()
    check("the reply is sent before g_modbusNoReply is cleared", fl == [1] and not flag(), (fl, flag()))

    # 2. another request while the table waits for the DSPs
    r = go(wa, r3)
    check("0x03 while a table waits for the DSPs: the DSPs get the table both times", sent == [ta, ta], [x.hex() for x in sent])
    check("... the 0x03 is answered, and no late reply behind it", is3(r), r.hex())
    r = go(wa, r3[:7])
    check("the start of a request (7 bytes) while a table waits: table and reply right", sent == [ta, ta] and r == wa, ([x.hex() for x in sent], r.hex()))
    r = go(wa, wb)
    check("a second table while the first waits: both written, in order, the second one answered", sent == [ta, ta, tb] and r == wb,
          ([x.hex() for x in sent], r.hex()))
    r = go(wa, wa)
    check("the same request again (a client's retry): one reply, not carried out again", sent == [ta, ta] and r == wa, (len(sent), r.hex()))
    r = go(wa, b"\x55\0")
    check("two stray bytes while a table waits: table and reply right", sent == [ta, ta] and r == wa, ([x.hex() for x in sent], r.hex()))

    # 3. a noise byte 0x00 before a request to address 1 reads as function 0x01; the write after it (a register nobody
    #    has: exception 2) is half in when Task09 deals with that
    w10 = struct.pack(">BBHHBHH", a, 0x10, 0x1605, 2, 4, 1, 1)
    w10 += crc(w10)
    r = go(w10, secs=0.5)
    exc = bytes((a, 0x90, 2)) + crc(bytes((a, 0x90, 2)))
    check("control: a write to a register nobody has gets exception 2", r == exc, r.hex())

    def second():
        """to 0.1 s after the next wake of Task09 (once a second, with the clock's step)"""
        s = m.mem.read8(A("g_clockBcd"))
        for _ in range(150):
            if m.mem.read8(A("g_clockBcd")) != s:
                break
            run(m, 0.01)
        run(m, 0.1)

    def cleared():
        for _ in range(200):
            if not flag():
                return True
            run(m, 0.01)
        return False
    r = go(wa, frame(a, 0x55, 0, 0))
    check("an unknown function while a table waits: the table written once, no reply, nothing left waiting", sent == [ta, ta] and r == b"" and not flag(),
          (len(sent), r.hex(), flag()))
    data = lambda n: bytes(m.mem.read8(A("g_rs485RxBuf") + i) for i in range(n))            # noqa: E731

    def half_in(first, part, buf, rest, secs):
        """Task09 finds the request first (left for it) with the next one, part of which is in, over it: the buffer starts
        with buf. Then the rest. Returns what was sent back before the rest and in all. Task09 is busy for longer now
        and then, and part is then given up (500 ms): once more"""
        for _ in range(5):
            second()
            m.uart[3].feed(first)
            run(m, 0.6)
            sent.clear()
            m.modbus_tx.clear()
            left = flag()
            m.uart[3].feed(part)
            run(m, 0.2)
            left = left and flag() and data(len(buf)) == buf
            if cleared() and left and m.mem.read8(A("g_rs485RxState")) == 6 and m.mem.read8(A("g_rs485RxTimeout")) > 10:   # 6: a frame's data
                early = bytes(m.modbus_tx), list(sent)
                m.uart[3].feed(rest)
                run(m, secs)
                return early, bytes(m.modbus_tx)
            run(m, 1)
        return None, b""
    early, r = half_in(b"\0" + frame(1, 3, 0x210, 1), w10[:9], w10[:9], w10[9:], 0.4)
    check("a write after a shifted request, half received while Task09 runs: its own answer and nothing else",
          early is not None and r == exc, (early, r.hex()))
    early, r = half_in(wa, wb[:20], wb[:20] + wa[20:22], wb[20:], 2)
    check("a table half overwritten by the next one when Task09 takes it: not written; the next one is written and answered",
          early == (b"", []) and sent == [tb] and r == wb, (early, [x.hex() for x in sent], r.hex()))

    # 4. Task07 answered another request between Task09's look at g_modbusNoReply and the copy
    if "CE_Rs485_Deferred" in m.syms.by_name:
        go(wa)                                                   # a table request stays in the buffer
        n = []
        end = watch("CE_Rs485_Deferred", lambda c: (n.append(1), m.mem.write8(A("g_modbusNoReply"), 0)))
        m.mem.write8(A("g_modbusNoReply"), 1)
        r = go(b"", secs=1.3)
        end()
        check("a request already answered is not carried out again by Task09", n == [1] and r == b"" and not sent, (n, r.hex(), len(sent)))
    else:
        check("CE_Rs485_Deferred is in the image", False)

    # a client that sends the next such request right after each reply: the DSP exchange (limits, protections) goes on
    q = frame(a, 4, 0x1000, 16)
    n, asked, waits, last = link.cmd_counts.get(0x20, 0), 0, [], None
    m.modbus_tx.clear()
    for i in range(400):                                         # 20 s
        if not flag():
            m.uart[3].feed(q)
            asked += 1
        run(m, 0.05)
        c = link.cmd_counts.get(0x20, 0)
        if c != last:
            last = c
            waits.append(i)
    longest = max(b - a for a, b in zip(waits, waits[1:] + [400])) * 0.05
    got = link.cmd_counts.get(0x20, 0) - n
    replies = len(m.modbus_tx) // 37
    check("0x04 again right after every reply: the DSPs still get their exchange at least every second pass (Sofar's: none at all)",
          got >= 8 and longest < 3.5 and asked >= 12 and replies >= 12, (got, longest, asked, replies))
    run(m, 2)

    # 5. Meter Control switched on while a table waits: the port is the meter's
    p = _call_in_task(m, "CE_Rs485_Parse", 7, [("Meter_SetProtocol",)])     # as MeterCtrl_Apply: the protocol first
    ok = settle(m, lambda: p["done"], 2)
    r = go(wa, lambda: m.mem.write8(A("g_meterCtrl"), 0x55), secs=2.5)
    m.mem.write8(A("g_meterCtrl"), 0xAA)
    check("Meter Control switched on while a table waits: written, no reply on the meter's line", ok and sent == [ta, ta] and wa not in r,
          (ok, len(sent), r.hex()))
    run(m, 1.5)
    left = flag()
    r = go(r3, secs=0.5)
    check("nothing is left waiting and 0x03 is answered afterwards", not left and is3(r), (left, r.hex()))
    check("no restart", m.reboots == 0)
    alive(m, "after the deferred functions")


# ------------------------------------------------------------------------------- stuck
def _call_in_task(m, entry, prio, calls):
    """calls [(function, r0, r1, r2)] are made one after the other by the task of priority prio, the next time it gets
    to the function entry, which then runs as usual. Returns a dict: "done" when all have returned."""
    A, cpu, st = m.syms.addr, m.cpu, dict(i=0, done=False, go=None, tcb=0, regs=None)
    f = A(entry) & ~1
    cur = lambda: m.mem.read32(A("OSTCBCur"))                    # noqa: E731

    def at_entry(c, prev=cpu.hooks.get(f)):
        if not st["done"] and st["regs"] is None:
            st["tcb"], st["regs"] = m.mem.read32(A("OSTCBPrioTbl") + 4 * prio), [c.r[i] for i in (0, 1, 2, 3, 12, 14)]
        if not st["done"] and cur() == st["tcb"]:
            if st["i"] < len(calls):
                fn, *args = calls[st["i"]]
                st["i"] += 1
                for k, v in enumerate(args):
                    c.r[k] = v
                st["go"] = A(fn) & ~1
                c.r[14] = st["go"] | 1                           # "return" into the function ...
                return True
            for k, v in zip((0, 1, 2, 3, 12, 14), st["regs"]):
                c.r[k] = v
            st["done"] = True
        return prev(c) if prev else False

    def at_call(a, prev):
        def hook(c):
            if st["go"] == a and cur() == st["tcb"]:
                st["go"] = None
                c.r[14] = f | 1                                  # ... which comes back to entry
            return prev(c) if prev else False
        return hook
    for fn in {x[0] for x in calls}:
        a = A(fn) & ~1
        cpu.hooks[a] = at_call(a, cpu.hooks.get(a))
        cpu.cache.pop(a, None)
    cpu.hooks[f] = at_entry
    cpu.cache.pop(f, None)
    return st


def _param_buffer(image, ee):
    """The battery parameters are sent (RS485 task, register 0x1218) while the screen reads the power factor table: the
    DSPs must get the battery block, not the other table"""
    m = machine(image, ee)
    run(m, 15)
    A, link = m.syms.addr, m.dsp
    for i in range(0x44):
        m.mem.write8(A("g_batteryTypeSetting") + i, m.mem.read8(A("g_bms") + i))
    h = lambda i: m.mem.read16(A("g_batteryTypeSetting") + 2 * i)                           # noqa: E731
    want = b"".join(h(i).to_bytes(2, "big") for i in [0x12] + list(range(1, 0x13)))
    link.params[0x36] = bytes((0xA0, 0xA1, 0, 95)) + bytes(range(0xA4, 0xE0))
    sent, reads, real = [], [], link.handle

    def handle(cmd, data, frame):
        if cmd == 0x06 and data[0] == 0x3B:
            sent.append(bytes(data[1:]))
        reads.extend([1] * (cmd == 0x60 and data[0] == 0x36))
        return real(cmd, data, frame)
    link.handle = handle
    text = A("g_rs485TxBuf") + 160                               # nothing uses the end of it here
    a = _call_in_task(m, "EnergyLog_Tick", 8, [("Info_DrawPowerFactor", text)] * 10)
    settle(m, lambda: reads, 3)
    busy = []                                                    # 1: a read had the link when the write began (the clash)
    e = A("BatSet_SendToDsp") & ~1
    m.cpu.hooks[e] = lambda c: busy.append(m.mem.read8(A("g_sysFlags")) & 1) and False
    m.cpu.cache.pop(e, None)
    b = _call_in_task(m, "CE_Rs485_Parse", 7, [("BatSet_SendToDsp",)])
    settle(m, lambda: a["done"] and b["done"], 12)
    show = lambda: bytes(m.mem.read8(text + i) for i in range(16)).split(b"\0")[0]          # noqa: E731
    pf = show()
    check("battery parameters sent while the screen reads another DSP table: the DSPs get the battery block",
          a["done"] and b["done"] and busy == [1] and sent and all(x == want + bytes(26) for x in sent) and pf.endswith(b" 95%"),
          (a["done"], b["done"], busy, want.hex(), [x.hex() for x in sent], pf))
    link.handle = lambda cmd, data, frame: None if cmd == 0x60 and data[0] == 0x36 else real(cmd, data, frame)
    a = _call_in_task(m, "EnergyLog_Tick", 8, [("Info_DrawPowerFactor", text)])
    settle(m, lambda: a["done"], 12)
    check("the power factor line shows -- when its table cannot be read", a["done"] and show() == b"--", (a["done"], show()))


def stuck(image):
    """Two mutexes held by one task that is raised through one of them: both are free again afterwards. Two tasks with a
    DSP parameter table each at the same time (_param_buffer)"""
    ee, _, _ = base_eeprom(image)

    def one(what, calls08, calls09, key):
        m = machine(image, ee)
        run(m, 15)
        _key(m, "back")                                          # backlight on, main menu: the key below reaches a handler
        ptr = lambda n: m.mem.read32(m.syms.addr(n))             # noqa: E731
        err = m.syms.addr("g_rs485TxBuf") + 199                  # a byte nothing uses
        real = lambda cs: [(f, ptr(a), 0, err) if f == "OSMutexPend" else (f, ptr(a)) if f == "OSMutexPost" else (f, a) for f, a in cs]   # noqa: E731
        sts = []
        if calls09:
            sts.append(_call_in_task(m, "CE_Task09_Step", 9, real(calls09)))
            settle(m, lambda: sts[0]["i"] >= 2, 3)
        if calls08:
            sts.append(_call_in_task(m, "EnergyLog_Tick", 8, real(calls08)))
        run(m, 0.4)
        if key:
            m.click("down")                                      # Task06 wants g_mtx1
        run(m, 4)
        state = {n: (m.mem.read16(ptr(n) + 2) & 0xFF, m.mem.read8(ptr(n) + 1)) for n in ("g_mtx0", "g_mtx1", "g_mtx3")}
        prios = [m.mem.read8(m.mem.read32(m.syms.addr("OSTCBPrioTbl") + 4 * i) + 0x2D) for i in (6, 8, 9)]
        check("%s: the locks are free again, nobody waits, the priorities are back" % what,
              all(x["done"] for x in sts) and set(state.values()) == {(0xFF, 0)} and prios == [6, 8, 9],
              ([x["done"] for x in sts], state, prios))
        alive(m, what)
    _param_buffer(image, ee)
    P, Q, D = "OSMutexPend", "OSMutexPost", "OSTimeDly"
    one("raised through the outer lock (key during a redraw of an event page)",
        [(P, "g_mtx1"), (P, "g_mtx3"), (D, 100), (Q, "g_mtx3"), (Q, "g_mtx1")], None, True)
    one("raised through the outer lock while waiting for the inner one",
        [(P, "g_mtx1"), (P, "g_mtx3"), (D, 5), (Q, "g_mtx3"), (Q, "g_mtx1")], [(P, "g_mtx3"), (D, 150), (Q, "g_mtx3")], True)
    one("Task09 with the event and the EEPROM lock, raised through the event lock",
        [(P, "g_mtx3"), (Q, "g_mtx3")], [(P, "g_mtx3"), (P, "g_mtx0"), (D, 150), (Q, "g_mtx0"), (Q, "g_mtx3")], False)
    one("raised through both locks, the inner one first",
        [(P, "g_mtx1"), (P, "g_mtx3"), (D, 200), (Q, "g_mtx3"), (Q, "g_mtx1")], None, True)


# ----------------------------------------------------------------------------- service
def _handler(m, fn, secs=1.0):
    """run a menu handler in the menu task: as the OK of the selected line"""
    m.mem.write32(_sym(m, "g_menu") + 20 * m.mem.read8(_sym(m, "g_menuSel")), _sym(m, fn) | 1)
    m.click("ok")
    run(m, secs)


def service(image):
    """The screens that hold the DSP exchange or ask for a factory password let go of it again"""
    ee, _, _ = base_eeprom(image)
    hold = lambda m: m.mem.read8(_sym(m, "g_stateFlags") + 5) >> 3 & 1       # noqa: E731
    fpwd = lambda m: m.mem.read8(_sym(m, "g_stateFlags") + 6) & 1            # noqa: E731

    def polls(m, secs=5):
        n = m.dsp.cmd_counts.get(0x20, 0)
        run(m, secs)
        return m.dsp.cmd_counts.get(0x20, 0) - n

    def settings(card=None):
        m = machine(image, ee, **(dict(sd_image=firmware_card(card), sd_inserted=True) if card is not None else {}))
        run(m, 12)
        _key(m, "back")
        _handler(m, "Menu_Main_OkSettings", 0.5)
        return m

    def password(m, which):
        a = _sym(m, which)
        for i in range(4):
            m.mem.write8(_sym(m, "g_pwdDigits") + i, m.mem.read8(a + i))
            m.mem.write8(_sym(m, "g_pwdShown") + i, m.mem.read8(a + i))
        m.mem.write8(_sym(m, "g_menuSel"), 3)
        _key(m, "ok")

    m = settings()
    _handler(m, "Menu_Update", 0.5)
    _handler(m, "ArmUpdate_Start", 5)
    check("inverter update without a card: the DSP exchange goes on", hold(m) == 0 and polls(m) >= 4, hold(m))
    check("... its OK looks at the card and the warnings again", m.mem.read32(_sym(m, "g_menu")) & ~1 == _sym(m, "CE_Update_Start") & ~1)
    for what, card in (("without a card", None), ("with a card without battery files", {"README.txt": b"x"})):
        m = settings(card)
        _handler(m, "Menu_Update", 0.5)
        runs = []
        a = _sym(m, "Menu_StartBmsUpdate") & ~1
        m.cpu.hooks[a] = lambda c: runs.append(1) and False
        m.cpu.cache.pop(a, None)
        m.mem.write8(_sym(m, "g_menuSel"), 1)
        _key(m, "ok")
        run(m, 20)
        check("battery update %s: ends, the DSP exchange goes on" % what, len(runs) == 1 and hold(m) == 0 and polls(m) >= 4, (len(runs), hold(m)))
        _key(m, "ok")
        run(m, 2)
        back = m.mem.read32(_sym(m, "g_menu")) & ~1 == _sym(m, "CE_Update_Start") & ~1
        sel = m.mem.read8(_sym(m, "g_menuSel"))
        check("... OK goes back to the Update menu, still on the battery's line, and does not run it again",
              len(runs) == 1 and back and sel == 1 and m.reboots == 0, (len(runs), back, sel))
    for prompt in ("Menu_OpenSub", "Menu_PasswordThen26b60"):    # PCC lock flag; System Information, page 2
        for way in ("back", "timeout", "right", "wrong, then time-out"):
            m = settings()
            _handler(m, prompt, 0.5)
            asked = fpwd(m), hold(m)
            if way == "back":
                _key(m, "back", 2)
            elif way == "right":
                password(m, "g_password2")
            elif way == "wrong, then time-out":
                m.mem.write32(_sym(m, "g_userPassword"), 0x09090909)
                password(m, "g_userPassword")
                asked = asked if fpwd(m) else ("the user password was taken",)
            if "time" in way:
                run(m, 75)
            check("%s, %s: factory passwords only while it asks, the DSP exchange never stops" % (prompt, way),
                  asked == (1, 0) and fpwd(m) == 0 and hold(m) == 0 and polls(m, 3) >= 2, (asked, fpwd(m), hold(m)))
    alive(m, "service")


# ---------------------------------------------------------------------------- langtext
def langtext(image):
    """System Information in every language: each text fits the buffer it is put together in"""
    ee, _, _ = base_eeprom(image)
    m = machine(image, ee)
    run(m, 12)
    longest = {}
    lang = [0]

    def text(a):
        n = 0
        while m.mem.read8(a + n):
            n += 1
        return n

    def value(c):
        longest[lang[0]] = max(longest.get(lang[0], 0), text(c.r[1]) + 1, text(c.r[0]) + 2)    # the value; the label with ":"
        return False

    def title(c, prev=m.cpu.hooks.get(_sym(m, "LCD_DrawTextAligned") & ~1)):
        longest[lang[0]] = max(longest.get(lang[0], 0), text(c.r[3]) + 1)
        return prev(c) if prev else False
    for fn, h in (("Info_LabelValue", value), ("LCD_DrawTextAligned", title)):
        m.cpu.hooks[_sym(m, fn) & ~1] = h
        m.cpu.cache.pop(_sym(m, fn) & ~1, None)
    _key(m, "back")
    country = m.mem.read8(_sym(m, "g_countryCode"))
    for n in range(10):
        lang[0] = n
        m.mem.write8(_sym(m, "g_language"), n)
        for mode in (0, 1, 2, 3, 4):
            m.mem.write8(_sym(m, "g_storageMode"), mode)
            m.mem.write8(_sym(m, "g_countryCode"), 200 if mode == 0 else country)
            m.mem.write8(_sym(m, "g_infoPage"), 0)
            _handler(m, "Menu_SystemInfo", 0.3)
            for _ in range(7 if mode == 0 else 2):
                m.click("down")
                run(m, 0.3)
            m.mem.write8(_sym(m, "g_countryCode"), country)
            _handler(m, "Menu_Main", 0.3)
        for tab, more in (("g_txtUpdateDsp1Fail", 4), ("g_txtUpdateDsp2Fail", 4), ("g_txtLeadLag", 6)):
            longest[n] = max(longest[n], text(m.mem.read32(_sym(m, tab) + 4 * n)) + more)
    check("every text fits its 56 bytes (longest per language %s)" % list(longest.values()),
          len(longest) == 10 and max(longest.values()) <= 56, longest)
    check("Ukrainian is longer than the original's 28 bytes: the test sees the texts", longest.get(5, 0) > 40, longest)
    alive(m, "langtext")
    for odd in (0, 1):
        _home_ticks(image, ee, odd)


def _home_ticks(image, ee, odd):
    """The home screen's two times that start with a draw, the clock tick made even or odd at every draw: "CE<version>"
    between the date and the time for a minute, "Run firmware update again" only after 5 s without the DSP link"""
    m = machine(image, ee)
    drawn, tick, draw = [], _sym(m, "OSTime"), _sym(m, "LCD_DrawText") & ~1

    def force(c):
        m.mem.write32(tick, m.mem.read32(tick) & ~1 | odd)
        return False

    def text(c, prev=m.cpu.hooks.get(draw)):
        s = bytes(m.mem.read8(c.r[2] + i) for i in range(30)).split(b"\0")[0].decode("latin-1").strip()
        drawn.append((m.cpu.cycles / CCLK, c.r[0] & 0xFF, c.r[1] & 0xFF, s))
        return prev(c) if prev else False
    # the tick is forced where each time is taken: a tick can pass while the date line is drawn
    for a, h in ((_sym(m, "CE_DateLineVersion") & ~1, force), (_sym(m, "CE_Home_DrawCell") & ~1, force), (draw, text)):
        m.cpu.hooks[a] = h
        m.cpu.cache.pop(a, None)
    run(m, 72)
    home = [t for t, _, r, s in drawn if r == 0 and s]           # the state text: the home screen is drawn
    ver = [t for t, x, r, s in drawn if (x, r) == (12, 8) and s.startswith("CE")]
    gaps = [b - a for a, b in zip(ver, ver[1:])]
    what = "odd" if odd else "even"
    dbg = any(s == "DBG" for _, _, _, s in drawn)                # a test build says "DBG" there all the time
    check("home screen first drawn at an %s tick: \"CE<version>\" in the date line at once, for a minute, then gone" % what,
          dbg or home and ver and ver[0] - home[0] < 1.5 and 57 <= ver[-1] - ver[0] <= 61 and max(gaps) < 2.5 and home[-1] > ver[-1] + 3,
          (home[:1], home[-1:], ver[:1], ver[-1:], max(gaps, default=0)))
    del drawn[:]
    ready, t0 = _sym(m, "g_sysFlags"), m.cpu.cycles / CCLK
    m.uart[1].on_tx = lambda b: None                             # the DSPs stay silent: no new handshake
    m.mem.write8(ready, m.mem.read8(ready) & ~0x20)              # b0.dspReady
    run(m, 8)
    hint = [t - t0 for t, _, r, s in drawn if r == 1 and s == "Run firmware update again"]
    check("DSP link down, seen at an %s tick: \"Run firmware update again\" only after 5 s" % what,
          hint and 4.9 <= hint[0] <= 7.5, hint[:3])


BUS_FNS = ("Eeprom_ReadRaw", "Eeprom_WritePage", "Eeprom_FillPage", "Eeprom_VerifyWrite", "Rtc_ReadRegs", "Rtc_WriteRegs",
           "Rtc_WriteReg", "Pcf8563_ReadTime")


def eebus(image):
    """One user at a time on the bus of the EEPROM and the clock chip: over a midnight no function that uses it is
    entered in an interrupt (the lock does not work there), and the three totals Sofar saved in the interrupt are
    saved all the same. Where two tasks meet on the bus only tools/eebuscut.py can show: the emulator does these
    functions in one go."""
    ee, _, _ = base_eeprom(image)
    m = machine(image, ee)
    s, rd = m.syms.addr, m.mem.read32
    m.mem.write8(s("g_dailyRestartDone"), 1)
    m.dsp.model.load_w = 0
    run(m, 20)
    at = time.mktime((2026, 6, 15, 23, 59, 40, 0, 0, -1))
    m.rtc.offset += at - time.mktime(m.rtc.now())
    for off, v in ((0, 0x40), (1, 0x59), (2, 0x23), (4, 0x15), (5, 0x06), (6, 0x26)):
        m.mem.write8(s("g_clockBcd") + off, v)
    calls = {n: 0 for n in BUS_FNS}
    inside = []

    def watch(name, prev):
        def hook(c):
            calls[name] += 1
            if m.mem.read8(s("OSIntNesting")):
                inside.append((name, "%02x:%02x:%02x" % tuple(m.mem.read8(s("g_clockBcd") + i) for i in (2, 1, 0))))
            return prev(c) if prev else False
        return hook
    for n in BUS_FNS:
        a = s(n) & ~1
        m.cpu.hooks[a] = watch(n, m.cpu.hooks.get(a))
        m.cpu.cache.pop(a, None)
    # the total = today's value + the base; at midnight the total becomes the base. Nothing sets them on an ME3000SP
    totals = (("g_pvEnergyTotalBase", 0x193, 0x00012345), ("g_energyTotalBBase", 0x19F, 0x0A1B2C3D), ("g_energyTotalCBase", 0x1A7, 0x00FEDCBA))
    for n, _, v in totals:
        m.mem.write32(s(n), v)
        m.mem.write32(s(n[:-4]), v)
    m.mem.write16(s("g_invStatus") + 0x32, 7)                    # g_invStatus.pvToday
    run(m, 15)                                                   # 23:59:55
    get = lambda: [[int.from_bytes(bytes(m.eeprom.data[a + k:a + k + 4]), "little") for k in (0, 0x4000)] for _, a, _ in totals]   # noqa: E731
    before = get()
    midnight = settle(m, lambda: m.mem.read8(s("g_clockBcd") + 2) == 0, 12)
    run(m, 2)
    want = [totals[0][2] + 7, totals[1][2], totals[2][2]]
    got, base = get(), [rd(s(n)) for n, _, _ in totals]
    check("midnight: the three totals become the bases and are in both EEPROM copies within 2 s",
          midnight and base == want and got == [[v, v] for v in want] and before != got, (midnight, before, got, base, want))
    run(m, 40)                                                   # over the clock read at :30 too
    check("... and no function that uses the EEPROM bus was entered in an interrupt, from 23:59:40 to 00:00:40",
          not inside and calls["Eeprom_WritePage"] > 6 and calls["Eeprom_ReadRaw"] and calls["Rtc_ReadRegs"] + calls["Pcf8563_ReadTime"],
          (inside[:8], len(inside), calls))
    alive(m, "eebus")


GROUPS = {"boot": boot, "eebus": eebus, "rs485": rs485, "meter": meter, "battery": battery, "cells": cells, "temps": temps, "forcesoc": forcesoc, "forcesocmenu": forcesocmenu, "forcesocsafe": forcesocsafe, "batpick": batpick, "batvolt": batvolt, "batvoltx": batvoltx, "batsafe": batsafe, "lowbat": lowbat, "display": display, "update": update, "updatewarn": updatewarn, "updatefile": updatefile,
          "timing": timing, "restart": restart, "rs485dead": rs485dead, "softcharge": softcharge, "softend": softend, "energy": energy, "eps": eps,
          "can305": can305, "wifi": wifi, "pylontech": pylontech, "batmsg": batmsg, "celog": celog, "rstwhy": rstwhy, "modules": modules,
          "runonce": runonce, "lockstep": lockstep, "rs485stats": rs485stats, "rs485fast": rs485fast, "rs485defer": rs485defer,
          "stuck": stuck, "service": service, "langtext": langtext}


# every group, the longest first (measured 2026-12-12): started in this order, the short ones fill the gaps
SLOW = ("updatefile", "update", "softcharge", "runonce", "display", "forcesoc", "forcesocmenu", "forcesocsafe", "batpick", "batvolt", "batvoltx", "batsafe", "lowbat", "restart", "cells", "temps", "updatewarn", "eps", "batmsg", "celog", "rstwhy", "softend", "can305", "timing",
        "battery", "pylontech", "wifi", "modules", "rs485", "lockstep", "meter", "energy", "rs485dead", "rs485stats", "rs485fast", "rs485defer", "service", "eebus", "stuck", "langtext", "boot")


def slow_first(names):
    """The order to start the groups in: the longest first, so that they are in the first batch and the
    short ones fill the gaps (the total time is then that of the longest group, not more)."""
    return [n for n in SLOW if n in names] + [n for n in names if n not in SLOW]


UPDATES = ("update", "updatewarn", "updatefile")                 # "updates" on the command line: all about the firmware update
SELFTEST = "emulator self-test"


def parallel(image, names, jobs, selftest=False):
    """Each group in its own process, jobs at a time, the longest first; the output in the order of the
    groups as they were asked for. selftest: emulator/selftest.py as one more process."""
    import concurrent.futures as cf
    import re
    import subprocess

    def one(name):
        t0 = time.time()
        cmd = [sys.executable, os.path.abspath(__file__), image, name]
        if name == SELFTEST:
            cmd = [sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "emulator", "selftest.py")]
        try:
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=WALL + 120)
        except subprocess.TimeoutExpired as e:            # the group hung: report it, do not stop the others
            part = e.stdout or b""
            part = part.decode(errors="replace") if isinstance(part, bytes) else part
            return 1, part + "\nFAIL %s: no end after %d s (killed)\n" % (name, WALL + 120), time.time() - t0
        out = r.stdout + r.stderr
        if name == SELFTEST:                     # its own summary line -> the one of the groups
            out += "\n%d checks, %d failed\n" % (len(re.findall(r"^(?:PASS|FAIL)", out, re.M)), len(re.findall(r"^FAIL", out, re.M)))
        return r.returncode, out, time.time() - t0
    names = list(dict.fromkeys(names))
    order = slow_first(names)
    if selftest:
        names.append(SELFTEST)
        order.insert(len(order) * 3 // 4, SELFTEST)             # a short one
    with cf.ThreadPoolExecutor(jobs) as ex:
        started = {n: ex.submit(one, n) for n in order}
        results = [started[n].result() for n in names]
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


MEM_MB = 6144                                                    # this process and every group it starts, together


def memory_limit():
    """Windows: put this process (and so every process it starts) into a job object with a memory
    limit for the whole tree: a runaway test ends with a MemoryError instead of exhausting the PC.
    Elsewhere: an address-space limit for this process."""
    if os.name != "nt":
        import resource
        resource.setrlimit(resource.RLIMIT_AS, (MEM_MB << 20, MEM_MB << 20))
        return
    import ctypes
    from ctypes import wintypes as w

    class Basic(ctypes.Structure):
        _fields_ = [("a", w.LARGE_INTEGER), ("b", w.LARGE_INTEGER), ("flags", w.DWORD), ("c", ctypes.c_size_t), ("d", ctypes.c_size_t),
                    ("e", w.DWORD), ("f", ctypes.c_size_t), ("g", w.DWORD), ("h", w.DWORD)]

    class Ext(ctypes.Structure):
        _fields_ = [("basic", Basic), ("io", ctypes.c_ulonglong * 6), ("proc", ctypes.c_size_t), ("job", ctypes.c_size_t),
                    ("p1", ctypes.c_size_t), ("p2", ctypes.c_size_t)]
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.CreateJobObjectW.restype = w.HANDLE
    k.CreateJobObjectW.argtypes = [w.LPVOID, w.LPCWSTR]
    k.SetInformationJobObject.argtypes = [w.HANDLE, ctypes.c_int, w.LPVOID, w.DWORD]
    k.AssignProcessToJobObject.argtypes = [w.HANDLE, w.HANDLE]
    k.GetCurrentProcess.restype = w.HANDLE
    h = k.CreateJobObjectW(None, None)
    e = Ext()
    e.basic.flags = 0x200                                        # JOB_OBJECT_LIMIT_JOB_MEMORY
    e.job = MEM_MB << 20
    if not h or not k.SetInformationJobObject(h, 9, ctypes.byref(e), ctypes.sizeof(e))             or not k.AssignProcessToJobObject(h, k.GetCurrentProcess()):
        raise SystemExit("cannot set the memory limit (error %d)" % ctypes.get_last_error())


def main():
    memory_limit()
    av = sys.argv[1:]
    jobs = (os.process_cpu_count() if hasattr(os, "process_cpu_count") else os.cpu_count()) or 1
    if "--jobs" in av:
        i = av.index("--jobs")
        jobs = max(1, int(av[i + 1]))
        del av[i:i + 2]
    selftest = "--selftest" in av
    plain = "--interpreter" in av
    av = [a for a in av if a not in ("--selftest", "--interpreter")]
    if plain:
        os.environ["ME3K_INTERPRETER"] = "1"                      # also for the processes of the groups
    if len(av) < 2 or not os.path.exists(av[0]):
        raise SystemExit(__doc__)
    image = os.path.abspath(av[0])
    names = list(GROUPS) if "all" in av[1:] else [g for n in av[1:] for g in (UPDATES if n == "updates" else (n,))]
    unknown = [n for n in names if n not in GROUPS]
    if unknown:
        raise SystemExit("unknown group: %s (groups: %s)" % (" ".join(unknown), " ".join(GROUPS)))
    if (jobs > 1 and len(names) > 1) or selftest:
        return parallel(image, names, jobs, selftest)
    try:
        for n in names:
            print("--- %s" % n, flush=True)
            GROUPS[n](image)
        if plain:
            check("everything ran on the plain interpreter", machines and all(type(m.cpu).__name__ == "Cpu" for m in machines),
                  {type(m.cpu).__name__ for m in machines})
        own = [m for m in machines if os.path.abspath(m.image_path) == os.path.abspath(image)]
        if own:                                                  # else not silently without a stack check
            check("the image under test has the stack layout of STACKS (its own ARM.sym, the sizes of include/me3k/os.h)",
                  any(_stack_layout_fits(m) for m in own))
        peak = stack_peaks()
        if peak:
            print("stack use, highest of %d machines: %s" % (sum(_stack_layout_fits(m) for m in machines), "  ".join(
                "%s %d/%d" % (n, peak.get(n, 0), s) for n, _, s in STACKS)))
            check("every task stack: the highest use and the deepest interrupt (%d bytes, stackcheck.py) fit" % (STK_IRQ - 4),
                  all(peak.get(n, 0) + STK_IRQ <= s for n, _, s in STACKS), peak)
    finally:
        cleanup()
    print("%d checks, %d failed" % (total, failed))
    return 1 if failed or not total else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    finally:
        cleanup()                                                 # also after a usage message and in the parent of parallel runs
