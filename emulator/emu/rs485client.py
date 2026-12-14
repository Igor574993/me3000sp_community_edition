# SPDX-License-Identifier: 0BSD
"""A client on the inverter's RS485 port (UART3, the Modbus slave), like an external controller
such as Sofar2mqtt: it reads the information registers, sends the heartbeat and remote-controls
the inverter in Passive mode (Sofar function 0x42).

The machine runs in its own thread in the GUI. The client only gives bytes to the machine through
machine.cmd_queue (run by the machine thread between two pieces of emulation) and reads the
firmware's replies from machine.modbus_tx. Times are emulated seconds, so it behaves the same at
any emulation speed. Call tick() often (the GUI does it every 100 ms; headless after run_for).

Names of the reply values as in the firmware (include/me3k_enums.h, docs/rs485-modbus.md).
"""
import struct
from collections import deque

CCLK = 96_000_000

FN_READ = 0x03
FN_WRITE = 0x10
FN_PASSIVE = 0x42
FN_HEARTBEAT = 0x49

CMD_STANDBY, CMD_DISCHARGE, CMD_CHARGE, CMD_AUTO = 0x0100, 0x0101, 0x0102, 0x0103
PARAM_STANDBY = 0x5555
COMMANDS = {CMD_STANDBY: 'STANDBY', CMD_DISCHARGE: 'DISCHARGE', CMD_CHARGE: 'CHARGE', CMD_AUTO: 'AUTO'}

RESULTS = {0: 'ACCEPT', 1: 'INVALID_MODE (not in Passive)', 2: 'CRC_FAIL', 3: 'BUSY', 4: 'INVALID_DATA'}
REASONS = ((0x01, 'CHARGE_EN'), (0x02, 'DISCH_EN'), (0x04, 'BAT_FULL'), (0x08, 'BAT_EMPTY'),
           (0x10, 'BAT_CELL_HIGH'), (0x20, 'BAT_CELL_LOW'), (0x40, 'BAT_PAUSED'))

REG_FIRST, REG_COUNT = 0x200, 0x56          # 0x200..0x255, as the client reads them in one request
# per-module data of a Pylontech stack (Community Edition, docs/rs485-modbus.md): write 1 / 2 to
# 0x1300, poll the state 0x1301, then read 0x1300..0x1307, 16 registers a module from 0x1500 and,
# after a write of 2, 8 a module from 0x1700 (serial numbers)
REG_MOD_CMD, REG_MOD_DATA, REG_MOD_SERIAL = 0x1300, 0x1500, 0x1700
MOD_STATES = {0: 'never asked', 1: 'busy', 2: 'done', 3: 'done, not every module answered',
              4: 'no answer from the battery', 5: 'not possible (not Pylontech, or no CAN)'}
MOD_POLL_S = 1.0                            # how often the client asks for the state while busy
MOD_TIMEOUT_S = 30.0                        # a read still busy after this is given up

RUN_STATES = {0: 'Wait', 1: 'Check charge', 2: 'Charge', 3: 'Check discharge', 4: 'Discharge', 5: 'EPS',
              6: 'Fault', 7: 'Permanent fault'}


def crc16(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return struct.pack('<H', crc)


def s16(v):
    return v - 0x10000 if v & 0x8000 else v


def reasons_text(hi):
    return ' '.join(n for bit, n in REASONS if hi & bit)


def result_text(hi, lo):
    t = RESULTS.get(lo, 'result %d' % lo)
    r = reasons_text(hi)
    return t + (' [' + r + ']' if r else '')


class Rs485Client:
    def __init__(self, machine_fn, addr=1, poll_s=5.0, heartbeat_s=9.0, timeout_s=1.5, log=None):
        self.machine_fn = machine_fn         # callable: the current Machine (the GUI replaces it on reset)
        self.addr = addr
        self.poll_s = poll_s
        self.heartbeat_s = heartbeat_s
        self.timeout_s = timeout_s
        self.heartbeat = True                # send function 0x49 (else Passive mode times out after 60 s)
        self.connected = False
        self.queue = deque()                 # (frame, kind, expected reply length)
        self.pending = None                  # (frame, kind, expected, sent at emulated seconds)
        self.regs = {}                       # register -> value of the last good read
        self.regs_time = None
        self.last_cmd = None                 # (command, param, (hi, lo) or None, emulated time)
        self.last_heartbeat = None           # (hi, lo)
        self.ok = self.failed = 0
        self.last_error = ''
        self.frames = deque(maxlen=200)      # (emulated s, 'TX'/'RX'/'--', text)
        self.log = log or (lambda s: None)
        self._next_poll = self._next_hb = 0.0
        self._machine = None
        # per-module read (read_modules): None, or {'phase': 'write' / 'poll' / 'read' / 'done',
        # 'serials', 'started', 'next', 'reads': [(first register, count), ...]}
        self.mod_job = None
        self.mod_ctrl = {}                   # 0x1300..0x1307 of the last finished read
        self.mod_data = {}                   # module -> its 16 registers
        self.mod_serial = {}                 # module -> serial number (text)
        self.mod_status = ''                 # what the per-module read is doing / did
        self.mod_polls = 0                   # state reads of the last read

    # ------------------------------------------------------------ control
    def connect(self):
        self.connected = True
        self._machine = self.machine_fn()
        self.queue.clear()
        self.pending = None
        self._next_poll = self._next_hb = 0.0
        self.last_error = ''
        self._note('--', 'connected, Modbus address %d' % self.addr)

    def disconnect(self):
        self.connected = False
        self.queue.clear()
        self.pending = None
        self._note('--', 'disconnected')

    def command(self, cmd, param=0):
        """Passive-mode command (function 0x42) as the client sends it: standby / auto with 0x5555."""
        if cmd in (CMD_STANDBY, CMD_AUTO):
            param = PARAM_STANDBY
        self._send(FN_PASSIVE, cmd, param & 0xFFFF, ('cmd', cmd, param))

    def read_now(self):
        self._next_poll = 0.0

    def read_modules(self, serials=False):
        """Per-module data: write 1 (2 with the serial numbers) to 0x1300, poll 0x1301 until the read
        has finished, then read the control registers and every module that answered."""
        if not self.connected:
            self.connect()
        self.mod_job = {'phase': 'write', 'serials': serials, 'started': None, 'next': 0.0, 'reads': []}
        self.mod_polls = 0
        self.mod_status = 'writing %d to 0x1300' % (2 if serials else 1)
        self._send_write(REG_MOD_CMD, 2 if serials else 1, ('mw',))

    def _send_write(self, reg, value, kind):
        """function 0x10, one register; reply: address, 0x10, register, count, CRC (8 bytes)"""
        q = struct.pack('>BBHHBH', self.addr, FN_WRITE, reg, 1, 2, value)
        self.queue.appendleft((q + crc16(q), kind, 8))

    def _send_read(self, reg, count, kind):
        q = struct.pack('>BBHH', self.addr, FN_READ, reg, count)
        self.queue.append((q + crc16(q), kind, 5 + 2 * count))

    def _mod_tick(self, t):
        j = self.mod_job
        if not j or j['phase'] != 'poll' or t < j['next'] or self.pending or self.queue:
            return
        if t - j['started'] > MOD_TIMEOUT_S:
            self.mod_status = 'gave up: still busy after %.0f s' % MOD_TIMEOUT_S
            self.mod_job = None
            return
        j['next'] = t + MOD_POLL_S
        self.mod_polls += 1
        self._send_read(REG_MOD_CMD + 1, 1, ('ms',))

    def _mod_done(self, kind, data, t):
        j = self.mod_job
        if j is None:
            return
        regs = [struct.unpack_from('>H', data, 3 + 2 * i)[0] for i in range(data[2] // 2)] if kind[0] != 'mw' else []
        if kind[0] == 'mw':
            j['phase'], j['started'], j['next'] = 'poll', t, t + MOD_POLL_S
            self.mod_status = 'busy'
        elif kind[0] == 'ms':
            st = regs[0]
            if st in (0, 1):
                self.mod_status = 'busy (%d state reads)' % self.mod_polls
                return
            if st == 5:
                self.mod_status = MOD_STATES[5]
                self.mod_job = None
                return
            j['phase'] = 'read'
            self._send_read(REG_MOD_CMD, 8, ('mc',))
        elif kind[0] == 'mc':
            c = self.mod_ctrl = dict(zip(('cmd', 'state', 'reads', 'age', 'answered', 'reported',
                                          'master_fw', 'mask'), regs))
            n = c['mask'].bit_length()
            self.mod_data = {}
            if j['serials']:
                self.mod_serial = {}
            for first in range(0, n, 6):               # 6 modules (96 registers) a request
                cnt = min(6, n - first)
                self._send_read(REG_MOD_DATA + 16 * first, 16 * cnt, ('md', first + 1))
            if j['serials']:
                for first in range(0, n, 12):          # 12 modules (96 registers) a request
                    self._send_read(REG_MOD_SERIAL + 8 * first, 8 * min(12, n - first), ('mn', first + 1))
            j['reads'] = n
            if not n:
                self._mod_finish()
        elif kind[0] == 'md':
            for i in range(len(regs) // 16):
                self.mod_data[kind[1] + i] = regs[16 * i:16 * i + 16]
            if not j['serials'] and not any(k[0] == 'md' for _, k, _ in self.queue):
                self._mod_finish()
        elif kind[0] == 'mn':
            for i in range(len(regs) // 8):
                raw = b''.join(struct.pack('>H', v) for v in regs[8 * i:8 * i + 8])
                self.mod_serial[kind[1] + i] = raw.split(b'\0')[0].decode('latin1')
            if not any(k[0] == 'mn' for _, k, _ in self.queue):
                self._mod_finish()

    def _mod_finish(self):
        c = self.mod_ctrl
        self.mod_status = '%s: %d of %d modules, read #%d, %d state reads' % (
            MOD_STATES.get(c.get('state'), '?'), c.get('answered', 0), c.get('reported', 0),
            c.get('reads', 0), self.mod_polls)
        self.mod_job = None
        self.log('RS485 client: modules ' + self.mod_status)

    def module_rows(self):
        """one text line a module of the last per-module read"""
        out = []
        for m in sorted(self.mod_data):
            r = self.mod_data[m]
            if r[8] == 0xFFFF:
                out.append('%2d  no data' % m)
                continue
            out.append('%2d  SOC %3d %%  SOH %3s  %3d Ah  %6.2f V  %7.1f A  cells %4d..%4d mV  '
                       '%5.1f..%5.1f C  status %04X flags %04X err %08X  %ss old  %s' % (
                           m, r[9], r[10] or '--', r[11], r[3] / 100, s16(r[2]) / 10, r[0], r[1],
                           s16(r[5]) / 10, s16(r[4]) / 10, r[12], r[13], r[14] << 16 | r[15], r[8],
                           self.mod_serial.get(m, '')))
        return out

    # ------------------------------------------------------------ engine
    def now(self, m):
        return m.cpu.cycles / CCLK

    def tick(self):
        m = self.machine_fn()
        if m is None:
            return
        if m is not self._machine:           # board reset / other firmware: start over
            self._machine = m
            self.pending = None
            self._next_poll = self._next_hb = 0.0
        if not self.connected:
            return
        t = self.now(m)
        self._mod_tick(t)
        if self.pending:
            frame, kind, expected, sent = self.pending
            data = self._reply(m)
            if data is not None and len(data) >= 5 and data[1] == frame[1] | 0x80 and crc16(data[:3]) == data[3:5]:
                self._done(kind, None, 'exception %d' % data[2])
            elif data is not None and len(data) >= expected:
                data = data[:expected]
                if crc16(data[:-2]) != data[-2:] or data[0] != frame[0] or data[1] != frame[1]:
                    self._done(kind, None, 'bad reply ' + data.hex(' '))
                else:
                    self._note('RX', data.hex(' '))
                    self._done(kind, data, None)
            elif t < sent or t - sent > self.timeout_s:
                self._done(kind, None, 'no answer within %.1f s%s' % (
                    self.timeout_s, ' (Meter Control on? Then the port is a master)' if not data else
                    ', %d bytes' % len(data)))
            return
        if self.heartbeat and t >= self._next_hb:
            self._next_hb = t + self.heartbeat_s
            self._send(FN_HEARTBEAT, 0x2201, 0x2202, ('hb',))
        if t >= self._next_poll:
            self._next_poll = t + self.poll_s
            self._send(FN_READ, REG_FIRST, REG_COUNT, ('read',))
        if self.queue:
            frame, kind, expected = self.queue.popleft()
            self.pending = (frame, kind, expected, t)
            self._note('TX', frame.hex(' '))

            def put(m=m, frame=frame):
                m.modbus_tx.clear()
                m.uart[3].feed(frame)
            m.cmd_queue.append(put)

    def _send(self, fn, a, b, kind):
        q = struct.pack('>BBHH', self.addr, fn, a, b)
        expected = 5 + 2 * b if fn == FN_READ else 7
        item = (q + crc16(q), kind, expected)
        if kind[0] == 'cmd':
            self.queue.appendleft(item)      # a command goes before the periodic requests
        elif not any(k == kind for _, k, _ in self.queue):
            self.queue.append(item)

    def _reply(self, m):
        try:
            with m.lock:
                return bytes(m.modbus_tx)
        except RuntimeError:
            return None

    def _done(self, kind, data, err):
        m = self._machine
        t = self.now(m)
        self.pending = None
        if err:
            self.failed += 1
            self.last_error = err
            self._note('--', err)
            if kind[0] == 'cmd':
                self.last_cmd = (kind[1], kind[2], None, t)
            if kind[0] in ('mw', 'ms', 'mc', 'md', 'mn') and self.mod_job:
                self.mod_status = 'failed: ' + err
                self.mod_job = None
                self.queue = deque(x for x in self.queue if x[1][0] not in ('ms', 'mc', 'md', 'mn'))
            return
        self.ok += 1
        self.last_error = ''
        if kind[0] == 'read':
            n = data[2] // 2
            self.regs = {REG_FIRST + i: struct.unpack_from('>H', data, 3 + 2 * i)[0] for i in range(n)}
            self.regs_time = t
        elif kind[0] == 'hb':
            self.last_heartbeat = (data[3], data[4])
        elif kind[0] in ('mw', 'ms', 'mc', 'md', 'mn'):
            self._mod_done(kind, data, t)
        else:
            self.last_cmd = (kind[1], kind[2], (data[3], data[4]), t)
            self.log('RS485 client: %s %d -> %s' % (COMMANDS.get(kind[1], hex(kind[1])), kind[2],
                                                   result_text(data[3], data[4])))
            self.read_now()

    def _note(self, d, text):
        m = self._machine
        self.frames.append((self.now(m) if m else 0.0, d, text))

    # ------------------------------------------------------------ readings
    def reading(self, reg, scale=1.0, signed=False):
        v = self.regs.get(reg)
        if v is None:
            return None
        return (s16(v) if signed else v) * scale

    def readings(self):
        """(label, value text) of the registers the client uses, scaled as it scales them."""
        def f(reg, scale, unit, signed=False, fmt='%.0f'):
            v = self.reading(reg, scale, signed)
            return '-' if v is None else (fmt % v) + unit
        st = self.regs.get(0x200)
        return [
            ('Run state (0x200)', '-' if st is None else '%d %s' % (st, RUN_STATES.get(st, ''))),
            ('Battery SOC (0x210)', f(0x210, 1, ' %')),
            ('Battery power (0x20D)', f(0x20D, 10, ' W', True) + '  (+ charge, - discharge)'),
            ('Battery voltage (0x20E)', f(0x20E, 0.01, ' V', fmt='%.2f')),
            ('Battery current (0x20F)', f(0x20F, 0.01, ' A', True, fmt='%.2f')),
            ('Battery temperature (0x211)', f(0x211, 1, ' C', True)),
            ('Battery cycles (0x22C)', f(0x22C, 1, '')),
            ('Grid power (0x212)', f(0x212, 10, ' W', True) + '  (+ export, - import)'),
            ('Grid voltage (0x206)', f(0x206, 0.1, ' V', fmt='%.1f')),
            ('Grid frequency (0x20C)', f(0x20C, 0.01, ' Hz', fmt='%.2f')),
            ('House load (0x213)', f(0x213, 10, ' W', True)),
            ('PV power (0x215)', f(0x215, 10, ' W', True)),
            ('PV today (0x218)', f(0x218, 0.01, ' kWh', fmt='%.2f')),
            ('Inverter temperature (0x238)', f(0x238, 1, ' C', True)),
        ]
