# SPDX-License-Identifier: 0BSD
"""Stub of the inverter's DSP side of the internal link (UART1, 9600 8N1).

Frames from the ARM: 55 AA 01 len day cmd <data...> sum16(LE, byte sum from the 01 byte).
Answers: 01 n cmd ... sum16(LE). Layouts come from the matched code in firmware/src/app/ilink_req.c
(fixed 6-byte acks, hello 0x10, parameter read 0x60 / write 0x06) and from FUN_0003edfc
(realtime poll 0x20: 0x8A-byte answer whose words become Modbus registers 0x200..).

The DSP also gets a small power-flow model so the screens show live numbers.

The eight "today" energy counters behave like the DSP's own (Sofar V3.60, read from its code): they
are saved to the DSP's EEPROM only every energy_save_s seconds; the hello (0x10) reads them back from
there, so what was counted since the last save is lost at every hello; a frame whose day byte differs
from the stored day clears them; command 0x50 clears them. The save period is 15 minutes (45001 passes of a 20 ms loop).

"Charging refused" / "discharging refused" (alert register 0x22B bits 6 and 7) follow the master DSP's
rule (its routine at 0x3E909D): see PowerModel.refusals. The delays refuse_set_s / refuse_dis_set_s /
refuse_clear_s are the DSP's counts of its 20 ms main loop (firmware/docs/dsp.md, Timing).
The DSP uses its own battery voltage, the SOC and the limits the controller sends, never the BMS's
voltage or current; it scales the current limits (charge x 253/256, discharge x 247/256).
"""
import math
import struct
import time

from . import hostclock

BIG_PARAMS = (0x36, 0x37, 0x3A, 0x3B)


def bsum(data):
    return sum(data) & 0xFFFF


class PowerModel:
    """Very small plant model: PV follows a day curve, the battery covers PV - load within the
    BMS current limits, the grid takes the rest."""

    def __init__(self):
        self.pv_peak_w = 3000
        self.load_w = 800
        self.pv_override = None      # fixed PV power if not None
        self.grid_v = 230.0
        self.grid_hz = 50.0
        self.state = None            # None = derived
        self.fault = [0, 0, 0, 0, 0]
        self.inv_temp = 35
        self.hs_temp = 41
        self.want_w = 0
        self.batt_w = 0
        self.grid_w = 0
        self.pv_w = 0
        self.passive_w = None        # passive-mode battery power request (W, + charge)
        self.bms_fault = False       # ARM reports BMS communication lost
        self.bms_fault_state = 6     # what the stub reports then: 6 = Fault (DSPS fault ID52, DSPM 3EBE4B, in every state)
        self.arm_chg_a = None        # current limits the ARM passes on (from the BMS)
        self.arm_dis_a = None
        self.arm_soc = None          # SOC the ARM got from the BMS; the DSP has no SOC of its own
        self.arm_min_v = None        # min discharge voltage from the ARM (V); the DSP clamps it to 42.0 .. 52.0
        self.arm_max_v = None        # max charge voltage from the ARM (V); clamped 48.0 .. 58.9
        # battery parameter block (parameter 0x3B) as the DSP holds it; None until the ARM writes it.
        # A real DSP always has values (its EEPROM); without them the stub applies no voltage / depth rule.
        self.over_v = None           # over-voltage protection, V (clamped 50.0 .. 59.2)
        self.depth_off = None        # discharge depth off-grid, %
        self.chg_refused = False     # alert bit 6
        self.dis_refused = False     # alert bit 7
        self.refuse_set_s = 5.0      # 251 passes of the DSP's 20 ms main loop
        self.refuse_dis_set_s = 50.0   # 2501 passes for a battery with a BMS
        self.refuse_clear_s = 0.4    # 21 passes
        self.refused_now = False     # the direction it is asked to run is refused: standby
        self.outage = False          # no grid (set by a test or the GUI): EPS operation if it is enabled
        self.eps_run = False         # state 5
        self.eps_byte = 0xAA         # the controller's EPS setting, 0x55 = enabled
        self._refuse_t = [0.0, 0.0, 0.0, 0.0]
        # energy-manager command from the ARM (g_unk_2007c1e0 and set-points, every realtime poll):
        # 0 auto (self consumption, grid offset), 1 standby, 2 discharge at dis_w, 3 charge at chg_w
        self.cmd = None
        self.cmd_chg_w = 0
        self.cmd_dis_w = 0
        self.cmd_offset_w = 0
        # Grid protection is done by the DSP (it measures the grid); the ARM only shows the fault
        # bits it gets in fault word 1: bit0 GridOVP, bit1 GridUVP, bit2 GridOFP, bit3 GridUFP
        # (event_scan). The real trip limits are country parameters; these are generic EN 50549-
        # style values (assumption). After the grid is back in range the DSP waits reconnect_s
        # in "Check" before running again.
        self.grid_protect = True
        self.ov_v, self.uv_v = 264.5, 184.0
        self.of_hz, self.uf_hz = 51.5, 47.5
        self.reconnect_s = 60.0
        self.grid_trip = 0           # current protection bits
        self.reconnect_left = 0.0
        # "today" counters in kWh, in the order of the controller's record: battery discharge,
        # battery charge, bought, sold, generation, load, two unused. Sent as 0.01 kWh.
        self.e = [0.0] * 8
        self.e_saved = [0] * 8       # the DSP's EEPROM copy, 0.01 kWh
        self.e_day = None            # day of the month stored with it (None: takes the first one sent)
        self.energy_save_s = 900.0   # the DSP saves this often (45001 passes of 20 ms)
        self.e_since_save = 0.0
        self.clock = time.time       # the machine sets this to emulated seconds
        self._last = None

    def pv_now(self):
        if self.pv_override is not None:
            return self.pv_override
        f = hostclock.fixed()
        # ME3K_FIXED_CLOCK: emulated time (the machine sets clock to emulated seconds before it is used)
        t = time.localtime() if f is None else time.localtime(f + self.clock())
        h = t.tm_hour + t.tm_min / 60.0
        if 6 <= h <= 20:
            return int(self.pv_peak_w * math.sin(math.pi * (h - 6) / 14.0))
        return 0

    def grid_bits(self):
        if not self.grid_protect:
            return 0
        bits = 0
        if self.grid_v > self.ov_v:
            bits |= 1
        if self.grid_v < self.uv_v:
            bits |= 2
        if self.grid_hz > self.of_hz:
            bits |= 4
        if self.grid_hz < self.uf_hz:
            bits |= 8
        return bits

    def faults(self):
        """Fault words as reported to the ARM: injected ones plus the grid protection bits."""
        f = list(self.fault)
        f[0] |= self.grid_trip
        if self.outage and self.eps_byte != 0x55:
            f[0] |= 2                  # no grid, EPS switched off: "EPS wanted" cleared, grid protection on: Fault
                                       # with GridUVP (seen on inverters; DSPM 3EBE95, 3EB04C). A refusal in EPS
                                       # keeps "EPS wanted": Standby, no fault (seen 2026-12-05)
        if self.bms_fault:
            f[3] |= 1 << 3             # ID52: DSPS takes the controller's armFaults bit 6 (3ED21C), no gate
        return f

    def grid_down(self):
        return bool(self.grid_trip) or self.reconnect_left > 0 or self.outage

    def step(self, battery):
        now = self.clock()
        dt = 0.0 if self._last is None else max(0.0, min(10.0, now - self._last))
        self._last = now
        bits = self.grid_bits()
        if bits:
            self.reconnect_left = self.reconnect_s
        elif self.grid_trip:
            self.reconnect_left = self.reconnect_s   # back in range: start the reconnect wait
        else:
            self.reconnect_left = max(0.0, self.reconnect_left - dt)
        self.grid_trip = bits
        pv = self.pv_now()
        if self.outage:
            # no grid. EPS (state 5) runs from the battery when the controller's EPS byte is 0x55 and
            # discharging is not refused (DSPM 3EBE95, 3E8E4C, 3EBABF); the load decides the power.
            # A refusal, or EPS switched off, ends it. The controller's "battery does not answer" (ID52)
            # puts DSPM in Fault before anything else (3EBABF -> 3EBE4B -> 3EBDF9): the output stops.
            # Not modelled: the changeover time, the country's wait after a fault, and the fault a real
            # inverter ended in when EPS started against a 0 A limit.
            pv = 0
            if self.eps_byte != 0x55 or self.dis_refused or self.bms_fault or not battery.present():
                self.eps_run = False
            else:
                self.eps_run = True
            want = -self.load_w if self.eps_run else 0
        elif self.grid_down():
            pv = 0                                     # disconnected from the grid: nothing runs
            want = 0
        elif self.passive_w is not None:
            want = self.passive_w
        elif self.cmd == 1:
            want = 0                                   # standby
        elif self.cmd == 2:
            want = -self.cmd_dis_w                     # discharge at the commanded power
        elif self.cmd == 3:
            want = self.cmd_chg_w                      # charge at the commanded power (grid if needed)
        else:
            # auto: cover PV - load; the offset shifts the grid target (assumption: + = export)
            want = pv - self.load_w - self.cmd_offset_w
        v = max(40.0, battery.voltage)
        bat_chg, bat_dis = battery.limits()           # as 0x351 says (0 when no module takes it)
        chg_a = bat_chg if self.arm_chg_a is None else min(bat_chg, self.arm_chg_a)
        dis_a = bat_dis if self.arm_dis_a is None else min(bat_dis, self.arm_dis_a)
        if self.bms_fault or not battery.present():
            chg_a = dis_a = 0          # no battery power without a BMS
        chg_lim_w = chg_a * v
        dis_lim_w = dis_a * v
        chg_a *= 253.0 / 256.0
        dis_a *= 247.0 / 256.0
        self.refusals(battery, dt, want, chg_a, dis_a)
        self.refused_now = (self.chg_refused and want > 0) or (self.dis_refused and want < 0)
        if self.refused_now:
            want = 0
        if battery.soc <= 5 and want < 0:
            want = 0                                   # the stub's battery is empty
        self.want_w = want                             # the direction it is told to run, before the limits
        bw = max(-dis_lim_w, min(chg_lim_w, want))
        if self.outage:
            if self.dis_refused:
                self.eps_run = False
            bw = want if self.eps_run else 0          # EPS: the load is not limited
        bw = max(-3000, min(3000, bw))
        self.pv_w = pv
        self.batt_w = int(bw)
        self.grid_w = int(pv - self.load_w - bw)     # + export, - import
        battery.apply_power(self.batt_w, dt)
        h = dt / 3600.0 / 1000.0
        e = self.e
        e[0 if bw < 0 else 1] += abs(bw) * h
        e[3 if self.grid_w > 0 else 2] += abs(self.grid_w) * h
        e[4] += pv * h
        e[5] += self.load_w * h
        self.e_since_save += dt
        if self.e_since_save >= self.energy_save_s:
            self.energy_save()

    def refusals(self, battery, dt, want, chg_a, dis_a):
        """The master DSP's rule for the alert bits 6 (charging refused) and 7 (discharging refused)."""
        v = battery.voltage if battery.present() else 0.0
        soc = self.arm_soc
        t = self._refuse_t

        def timed(i, cond, limit):
            t[i] = t[i] + dt if cond else 0.0
            return t[i] >= limit

        over = None if self.over_v is None else max(50.0, min(59.2, self.over_v))
        if not self.chg_refused:
            cond = (over is not None and v >= over) or soc == 100 or (want > 0 and chg_a == 0)
            if timed(0, cond, self.refuse_set_s):
                self.chg_refused, t[1] = True, 0.0
        else:
            cond = (over is None or v < over - 1.5) and (soc is None or soc < 96) and chg_a > 0
            if timed(1, cond, self.refuse_clear_s):
                self.chg_refused, t[0] = False, 0.0
        min_v = None if self.arm_min_v is None else max(42.0, min(52.0, self.arm_min_v))
        depth = self.depth_off
        if not self.dis_refused:
            ok = ((min_v is None or v > min_v) and (depth is None or soc is None or soc + depth >= 101)
                  and not (want < 0 and dis_a == 0))
            if timed(2, not ok, self.refuse_dis_set_s):
                self.dis_refused, t[3] = True, 0.0
        else:
            cond = ((min_v is None or v > min_v + 1.5) and (depth is None or soc is None or soc + depth > 102)
                    and dis_a > 0)
            if timed(3, cond, self.refuse_clear_s):
                self.dis_refused, t[2] = False, 0.0

    def alert_bits(self):
        # bits 4 / 5: the direction the DSP is asked to run and allows (it leaves standby on them)
        want = getattr(self, "want_w", 0)
        return ((0x10 if want > 20 else 0) | (0x20 if want < -20 else 0)
                | (0x40 if self.chg_refused else 0) | (0x80 if self.dis_refused else 0))

    def energy_counts(self):
        return [int(x * 100) for x in self.e]

    def energy_save(self):
        self.e_saved = self.energy_counts()
        self.e_since_save = 0.0

    def energy_clear(self, day=None):
        """new day or command 0x50: zero the counters and the EEPROM copy"""
        self.e = [0.0] * 8
        self.e_saved = [0] * 8
        if day is not None:
            self.e_day = day

    def energy_hello(self, day):
        """The hello reads the counters back from the EEPROM. Returns what the reply carries: these
        values; on another day than the stored one they are cleared after the reply was built."""
        self.e = [x / 100.0 for x in self.e_saved]
        out = self.energy_counts()
        if self.e_day is None:
            self.e_day = day
        elif day != self.e_day:
            self.energy_clear(day)
        return out

    def energy_day(self, day):
        """every exchange: another day than the stored one clears the counters"""
        if self.e_day is None:
            self.e_day = day
        elif day != self.e_day:
            self.energy_clear(day)

    def run_state(self, battery=None):
        if self.state is not None:
            return self.state
        if any(self.faults()):
            return 6
        if self.outage:
            return 5 if self.eps_run else 0
        if self.reconnect_left > 0:
            return 1       # grid back in range, reconnect countdown
        if self.bms_fault:
            return self.bms_fault_state
        if battery is not None and not battery.present():
            return 0       # no battery voltage: wait (assumption)
        if self.cmd == 1:
            return 0       # standby commanded (e.g. Passive mode without a remote command)
        if self.refused_now:
            return 0       # the real DSP leaves Charge / Discharge when its alert bit 6 / 7 is set
        if self.batt_w > 20:
            return 2       # charging
        if self.batt_w < -20:
            return 4       # discharging
        # 0 W: the state of the direction it is told to run, until a refusal (above) ends it.
        if self.want_w < -20:
            return 4
        return 2


class Dsp:
    def __init__(self, uart, battery, log=None):
        self.uart = uart
        self.battery = battery
        self.log = log or (lambda s: None)
        self.model = PowerModel()
        self.buf = bytearray()
        self.params = {}             # the RAM copy, which 0x60 reads
        self.stored = {}             # what a 0x06 stored, where the RAM copy can be another one (0x3B)
        self.pcc_overrun = False     # 0xB2 / 4 (PCC) runs on into 0xB2 / 6: in DSPS's listing, not proven on an inverter
        self.params[0x39] = bytes(2)
        # master + slave DSP firmware versions: the ARM compares both with its own version text ("V360";
        # the Community Edition "V364"; machine.py sets this from the loaded image)
        # (k_unk_59de0) and raises status +0x46 bit 3 (fault LED) on a mismatch
        self.serial = b'V360V360'
        self.online = True
        self.rx_frames = 0
        self.cmd_counts = {}
        self.last_tx_fields = {}
        uart.on_tx = self.on_byte
        self.reply_delay = 2_000_000    # 20 ms DSP processing time (cycles at 100 MHz)

    def live_battery_words(self, d):
        """capacity and over-voltage protection (words 1 and 5 of 0x3B), in RAM only (DSPS 3ED81C)"""
        p = self.params.get(0x3B)
        if p is not None and len(p) >= 12:
            self.stored.setdefault(0x3B, p)
            self.params[0x3B] = p[:2] + d[:2] + p[4:10] + d[2:4] + p[12:]
            self.model.over_v = (d[2] << 8 | d[3]) / 10.0      # as a 0x06 (that DSPM gets the live value is assumed)

    def use_battery_params(self):
        """the battery parameters (0x3B): words 5 and 9 into the model"""
        d = self.params.get(0x3B, b'')
        if len(d) >= 20:
            w = struct.unpack('>10H', d[:20])
            self.model.over_v = w[5] / 10.0
            self.model.depth_off = w[9]

    # ---------------------------------------------------------------- framing
    def on_byte(self, b):
        if not self.online:
            self.buf.clear()
            return
        buf = self.buf
        buf.append(b)
        # resync on 55 AA
        while len(buf) >= 2 and not (buf[0] == 0x55 and buf[1] == 0xAA):
            del buf[0]
        if len(buf) == 1 and buf[0] != 0x55:
            del buf[0]
        if len(buf) < 4:
            return
        n = buf[3]
        total = 4 + n + 2       # 55 AA 01 len | day cmd data (len) | sum16
        if len(buf) < total:
            return
        frame = bytes(buf[:total])
        del buf[:total]
        body = frame[2:total - 2]
        s = frame[total - 2] | (frame[total - 1] << 8)
        if bsum(body) != s:
            self.log('DSP: bad checksum %s' % frame.hex())
            return
        self.rx_frames += 1
        self.handle(frame[5], frame[6:total - 2], frame)

    def reply(self, payload):
        """payload = bytes from the 01 byte up to (excluding) the checksum"""
        s = bsum(payload)
        self.uart.feed(bytes(payload) + bytes((s & 0xFF, s >> 8)), self.reply_delay)

    # ---------------------------------------------------------------- commands
    def handle(self, cmd, data, frame):
        self.cmd_counts[cmd] = self.cmd_counts.get(cmd, 0) + 1
        if cmd == 0x10:
            self.hello(data, frame[4])
        elif cmd == 0x20:
            self.model.energy_day(frame[4])
            self.realtime(data)
        elif cmd == 0x50:
            self.model.energy_clear()
            self.reply(bytes((1, 2, cmd, 0x55)))
        elif cmd == 0x60:
            pid = data[0] if data else 0
            big = pid in BIG_PARAMS
            n = 0x42 if big else 0x24
            val = self.params.get(pid, b'')
            val = (val + bytes(n - 2))[:n - 2]
            self.reply(bytes((1, n, 0x60, pid)) + val)
        elif cmd == 0x06:
            pid = data[0] if data else 0
            self.params[pid] = bytes(data[1:])
            if pid == 0x3B:
                self.stored[pid] = self.params[pid]
                self.use_battery_params()
            self.log('DSP: write param 0x%02X (%d bytes)' % (pid, len(data) - 1))
            self.reply(bytes((1, 3, 6, pid, 0x55)))
        elif cmd in (0x80, 0x81, 0x82, 0x83, 0x40):
            self.reply(bytes((1, 2, cmd, 0x55)))
        elif cmd == 0x84:
            self.reply(bytes((1, 2, 0x83, 0x55)))      # firmware checks 0x83 (sic)
        elif cmd == 0xB2:
            sub = data[0] if data else 0
            self.on_b2(sub, data[1:])
        else:
            self.log('DSP: unhandled cmd 0x%02X data %s' % (cmd, data.hex()))

    def on_b2(self, sub, data):
        # passive / remote commands forwarded to the DSP; no answer expected
        if (sub == 0x06 or sub == 0x04 and self.pcc_overrun) and len(data) >= 4:
            self.live_battery_words(bytes(data[:4]))
        self.log('DSP: cmd B2 sub 0x%02X %s' % (sub, data.hex()))

    def hello(self, data, day=0):
        p = bytearray(0x2D)
        p[0] = 1
        p[1] = 0x2B
        p[2] = 0x10
        p[3] = 1
        p[4:12] = self.serial
        for i, v in enumerate(self.model.energy_hello(day)):   # -> g_dspEnergyAtHello
            p[12 + 4 * i:16 + 4 * i] = struct.pack('>I', v)
        p[0x2C] = 0x55
        if data:
            self.last_tx_fields['country'] = data[0]
        self.reply(p)

    def realtime(self, data):
        """Answer to the 0x20 poll. data = the ARM's 0x1E-byte status/limits block."""
        b = self.battery
        m = self.model
        if len(data) >= 17:
            # ARM -> DSP block (FUN_0003edfc): data[9] = status +0x46 low byte (bit 6 = BMS comm
            # fault), data[12] = rotating index, data[13..14] = active charge limit when index 0,
            # data[15..16] = active discharge limit (0.01 A, big-endian)
            self.last_tx_fields['raw'] = data.hex()
            m.bms_fault = bool(data[9] & 0x40)
            m.eps_byte = data[7]                           # 0x55 EPS enabled, 0xAA disabled
            if data[12] == 0:
                m.arm_chg_a = ((data[13] << 8) | data[14]) / 100.0
            elif data[12] == 2:
                m.arm_soc = (data[13] << 8) | data[14]     # g_battSocMin (from the BMS)
                if len(data) >= 23:
                    m.arm_min_v = ((data[21] << 8) | data[22]) / 10.0
            elif data[12] == 1 and len(data) >= 23:
                m.arm_max_v = ((data[21] << 8) | data[22]) / 10.0
            m.arm_dis_a = ((data[15] << 8) | data[16]) / 100.0
            # data[8] bits 3:2 = energy-manager command; index 0 and 2 blocks carry the charge
            # (data[17..18]) and discharge (data[19..20]) powers, index 0 the auto offset [21..22]
            if len(data) >= 23:
                m.cmd = (data[8] >> 2) & 3
                if data[12] in (0, 2):
                    m.cmd_chg_w = (data[17] << 8) | data[18]
                    m.cmd_dis_w = (data[19] << 8) | data[20]
                if data[12] == 0:
                    off = (data[21] << 8) | data[22]
                    m.cmd_offset_w = off - 0x10000 if off & 0x8000 else off
        m.step(b)
        p = bytearray(0x88)
        p[0] = 1
        p[1] = 0x86
        p[2] = 0x20

        def w16(idx, v):
            struct.pack_into('>H', p, idx, int(v) & 0xFFFF)

        def w32(idx, v):
            struct.pack_into('>I', p, idx, int(v) & 0xFFFFFFFF)

        w16(3, m.run_state(b))
        for i, f in enumerate(m.faults()):
            w16(5 + 2 * i, f)
        w16(15, 0 if m.outage else m.grid_v * 10)               # 0x206 grid V, 0.1 V
        w16(17, abs(m.grid_w) / max(1.0, m.grid_v) * 100)       # 0x207 grid A, 0.01 A
        w16(19, m.grid_v * 10)                                  # 0x208.. (EPS / phase values)
        w16(21, 0)
        w16(23, 0)
        w16(25, 0)
        w16(27, m.grid_hz * 100)                                # 0x20C 0.01 Hz
        # The DSP measures battery voltage/current itself (nothing to measure when the battery is
        # disconnected); SOC is the value the ARM passed on from the BMS (assumption: the DSP
        # has no SOC estimate of its own for lithium batteries)
        volts = b.voltage if b.present() else 0
        amps = b.current if b.present() else 0
        w16(29, m.batt_w)                                       # 0x20D W (firmware /10)
        w16(31, volts * 10)                                     # 0.1 V (firmware *10 -> 0.01 V)
        w16(33, amps * 100)                                     # 0x20F 0.01 A
        w16(35, m.arm_soc or 0)                                 # 0x210 %
        w16(37, b.temp)                                         # 0x211 (non-BMS types)
        w16(39, m.grid_w)                                       # 0x212 W (/10)
        w16(41, m.load_w)                                       # 0x213
        w16(43, m.batt_w)                                       # 0x214 system IO = inverter AC power
                                                                # (= battery side; the home screen's
                                                                # battery figure, + = charging)
        w16(45, m.pv_w)                                         # 0x215 PV
        w16(47, 0)
        w16(49, 0)
        p[51] = 0
        w16(0x3F, 0)                                            # wait countdown (state 0)
        w16(0x41, m.alert_bits())                               # 0x22B alert word
        w16(0x43, b.cycles)                                     # 0x22C cycles
        w16(0x45, 3600 if m.pv_w else 0)                        # PV voltage, 0.1 V (guess)
        w16(0x57, (m.pv_w / 360.0 * 100) if m.pv_w else 0)      # 0x236 PV A
        w16(0x5B, m.inv_temp)                                   # 0x238 inverter temp
        w16(0x5D, m.hs_temp)                                    # 0x239 heat sink temp
        for i, v in enumerate(m.energy_counts()):               # -> g_energyStats[0]
            w32(0x65 + 4 * i, v)
        self.reply(p)
