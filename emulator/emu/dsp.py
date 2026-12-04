# SPDX-License-Identifier: 0BSD
"""Stub of the inverter's DSP side of the internal link (UART1, 9600 8N1).

Frames from the ARM: 55 AA 01 len day cmd <data...> sum16(LE, byte sum from the 01 byte).
Answers: 01 n cmd ... sum16(LE). Layouts come from the matched code in firmware/src/app/ilink_req.c
(fixed 6-byte acks, hello 0x10, parameter read 0x60 / write 0x06) and from FUN_0003edfc
(realtime poll 0x20: 0x8A-byte answer whose words become Modbus registers 0x200..).

The DSP also gets a small power-flow model so the screens show live numbers.
"""
import math
import struct
import time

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
        self.bms_fault_state = 6     # what the stub reports then (6 = Fault; assumption)
        self.arm_chg_a = None        # current limits the ARM passes on (from the BMS)
        self.arm_dis_a = None
        self.arm_soc = None          # SOC the ARM got from the BMS; the DSP has no SOC of its own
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
        self.e = {'pv_today': 0.0, 'pv_total': 1234.0, 'load_today': 0.0, 'load_total': 2345.0,
                  'imp_today': 0.0, 'imp_total': 345.0, 'exp_today': 0.0, 'exp_total': 456.0}
        self.clock = time.time       # the machine sets this to emulated seconds
        self._last = None

    def pv_now(self):
        if self.pv_override is not None:
            return self.pv_override
        t = time.localtime()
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
        return f

    def grid_down(self):
        return bool(self.grid_trip) or self.reconnect_left > 0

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
        if self.grid_down():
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
        chg_a = battery.chg_limit_a if self.arm_chg_a is None else min(battery.chg_limit_a, self.arm_chg_a)
        dis_a = battery.dischg_limit_a if self.arm_dis_a is None else min(battery.dischg_limit_a, self.arm_dis_a)
        if self.bms_fault or not battery.online:
            chg_a = dis_a = 0          # no battery power without a BMS
        chg_lim_w = chg_a * v
        dis_lim_w = dis_a * v
        if battery.soc >= 100 and want > 0:
            want = 0
        if battery.soc <= 5 and want < 0:
            want = 0
        self.want_w = want                             # the direction it is told to run, before the limits
        bw = max(-dis_lim_w, min(chg_lim_w, want))
        bw = max(-3000, min(3000, bw))
        self.pv_w = pv
        self.batt_w = int(bw)
        self.grid_w = int(pv - self.load_w - bw)     # + export, - import
        battery.apply_power(self.batt_w, dt)
        h = dt / 3600.0 / 1000.0
        self.e['pv_today'] += pv * h
        self.e['pv_total'] += pv * h
        self.e['load_today'] += self.load_w * h
        self.e['load_total'] += self.load_w * h
        if self.grid_w > 0:
            self.e['exp_today'] += self.grid_w * h
            self.e['exp_total'] += self.grid_w * h
        else:
            self.e['imp_today'] -= self.grid_w * h
            self.e['imp_total'] -= self.grid_w * h

    def run_state(self, battery=None):
        if self.state is not None:
            return self.state
        if any(self.faults()):
            return 6
        if self.reconnect_left > 0:
            return 1       # grid back in range, reconnect countdown
        if self.bms_fault:
            return self.bms_fault_state
        if battery is not None and not battery.online:
            return 0       # no battery voltage: wait (assumption)
        if self.cmd == 1:
            return 0       # standby commanded (e.g. Passive mode without a remote command)
        if self.batt_w > 20:
            return 2       # charging
        if self.batt_w < -20:
            return 4       # discharging
        # 0 W: the state of the direction it is told to run. A limit of 0 A (battery, cell protection,
        # Pause) does not change it: seen on an inverter, a passive charge command with the high cell
        # blocked stays "Charge". Before, any 0 W was "Charge", also with discharging blocked.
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
        self.params = {}
        self.params[0x39] = bytes(2)
        # master + slave DSP firmware versions: the ARM compares both with its own "V360"
        # (k_unk_59de0) and raises status +0x46 bit 3 (fault LED) on a mismatch
        self.serial = b'V360V360'
        self.versions = [0] * 8     # 8 BE32 words -> g_unk_100052cc (nonzero starts extra jobs)
        self.online = True
        self.rx_frames = 0
        self.cmd_counts = {}
        self.last_tx_fields = {}
        uart.on_tx = self.on_byte
        self.reply_delay = 2_000_000    # 20 ms DSP processing time (cycles at 100 MHz)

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
            self.hello(data)
        elif cmd == 0x20:
            self.realtime(data)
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
            self.log('DSP: write param 0x%02X (%d bytes)' % (pid, len(data) - 1))
            self.reply(bytes((1, 3, 6, pid, 0x55)))
        elif cmd in (0x80, 0x81, 0x82, 0x83, 0x40, 0x50):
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
        if sub == 0x04 and len(data) >= 2:
            pass
        self.log('DSP: cmd B2 sub 0x%02X %s' % (sub, data.hex()))

    def hello(self, data):
        p = bytearray(0x2D)
        p[0] = 1
        p[1] = 0x2B
        p[2] = 0x10
        p[3] = 1
        p[4:12] = self.serial
        for i, v in enumerate(self.versions):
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
            if data[12] == 0:
                m.arm_chg_a = ((data[13] << 8) | data[14]) / 100.0
            elif data[12] == 2:
                m.arm_soc = (data[13] << 8) | data[14]     # g_battSocMin (from the BMS)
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
        w16(15, m.grid_v * 10)                                  # 0x206 grid V, 0.1 V
        w16(17, abs(m.grid_w) / max(1.0, m.grid_v) * 100)       # 0x207 grid A, 0.01 A
        w16(19, m.grid_v * 10)                                  # 0x208.. (EPS / phase values)
        w16(21, 0)
        w16(23, 0)
        w16(25, 0)
        w16(27, m.grid_hz * 100)                                # 0x20C 0.01 Hz
        # The DSP measures battery voltage/current itself (nothing to measure when the battery is
        # disconnected); SOC is the value the ARM passed on from the BMS (assumption: the DSP
        # has no SOC estimate of its own for lithium batteries)
        volts = b.voltage if b.online else 0
        amps = b.current if b.online else 0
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
        w16(0x41, 0)
        w16(0x43, b.cycles)                                     # 0x22C cycles
        w16(0x45, 3600 if m.pv_w else 0)                        # PV voltage, 0.1 V (guess)
        w16(0x57, (m.pv_w / 360.0 * 100) if m.pv_w else 0)      # 0x236 PV A
        w16(0x5B, m.inv_temp)                                   # 0x238 inverter temp
        w16(0x5D, m.hs_temp)                                    # 0x239 heat sink temp
        e = m.e
        w32(0x65, e['pv_today'] * 100)
        w32(0x69, e['pv_total'])
        w32(0x6D, e['load_today'] * 100)
        w32(0x71, e['load_total'])
        w32(0x75, e['imp_today'] * 100)
        w32(0x79, e['imp_total'])
        w32(0x7D, e['exp_today'] * 100)
        w32(0x81, e['exp_total'])
        self.reply(p)
