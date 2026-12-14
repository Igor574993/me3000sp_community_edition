# SPDX-License-Identifier: 0BSD
"""A stand-in for the inverter's Wi-Fi module on UART0: the module built into older ME3000SP
units, or the plug-in stick (9-pin D-sub) of newer ones. Both are Hi-Flying style serial-to-Wi-Fi
modules with Solarman's firmware (docs/wifi-module.md, docs/wifi-interface.md).

What it does, as the real module does it:

- Normal (pass-through) mode: it polls the inverter every poll_s seconds with a plain Modbus read
  (address 1, function 0x03, registers 0x0200..), like the logger does for the portal. The
  controller answers, shows the Wi-Fi logo, and the Community Edition's Wi-Fi Module screen says
  "seen .. s ago". Bytes from the inverter go "to the network": only the replies are counted.
- "+++" from the inverter at the start of a burst: answer "a"; then "a": answer "+ok", command
  mode. In command mode it does not poll.
- Command mode: "AT+NAME" CR LF answered "+ok=value" or "+ERR=code", each followed by CR LF CR LF;
  "AT+" alone "+ERR=-2". AT+ENTM goes back to pass-through. Only read-only queries are answered
  with values; a set ("AT+X=...") changes nothing here and is answered "+ERR=-1", except
  AT+TMODE=throughput / =cmd (the stored work mode).
- start_mode 'cmd' makes it come up in command mode, as the module tried on an inverter did after
  restarts (its stored work mode). It keeps its mode over a restart of the control board: it is
  powered on its own.

The values are invented (no real network names, IDs or passwords). Times are emulated, so it
behaves the same at any emulation speed.
"""
import struct
from collections import deque

from .periph import CCLK

VALUES = {                                    # read-only queries: answer of "+ok=" (None = +ERR=-2)
    'WSLK': 'EmuRouter(02:00:00:00:00:01)',
    'WANN': 'DHCP,192.168.1.50,255.255.255.0,192.168.1.1',
    'LANN': '10.10.100.254,255.255.255.0',
    'WMODE': 'APSTA',
    'WAP': '11BGN,AP_EMU0000001,Auto',
    'MID': 'EMU0000001',
    'VER': '4.01.51',
    'LVER': 'YZKJ-1.0',
    'WAKEY': 'WPA2PSK,AES,12345678',
    'WSKEY': 'WPA2PSK,AES,emulated-router',
    'WSSID': None,                            # +ERR=-2 on the module tried
    'WEBU': 'admin,admin',
    'UART': '9600,8,1,None,NFC',
    'NETP': 'TCP,Server,8899,10.10.100.254',
    'WSLQ': 'Normal, 75%',
    'H': 'AT+H: help. Emulated module: WSLK WANN LANN WMODE WAP MID VER LVER WAKEY WSKEY WEBU UART NETP WSLQ TMODE ENTM',
}


def crc16(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return struct.pack('<H', crc)


class WifiModule:
    MODES = ('pass', 'cmd')

    def __init__(self, start_mode='pass', poll_s=5.0, first_poll_s=8.0, reg=0x0200, count=0x20, log=None):
        self.log = log or (lambda s: None)
        self.stored_mode = start_mode if start_mode in self.MODES else 'pass'   # AT+TMODE
        self.mode = self.stored_mode
        self.poll = int(poll_s * CCLK)
        self.first_poll = int(first_poll_s * CCLK)
        self.reg, self.count = reg, count
        self.uart = None
        self.clock = None
        self.next = 0
        self.plus_state = 0                   # 0 nothing, 1 "+++" answered "a", waiting for "a"
        self.last_rx = -CCLK                  # cycle of the last byte from the inverter
        self.burst = bytearray()              # bytes of the current burst (pass-through)
        self.line = bytearray()               # command line (command mode)
        self.stats = {'polls': 0, 'replies': 0, 'bad_replies': 0, 'at_commands': 0, 'enter_cmd': 0,
                      'entm': 0, 'bytes_in': 0}   # bytes_in: every byte the inverter sent
        self.at_log = deque(maxlen=40)        # the commands seen, newest last

    # ------------------------------------------------------------ wiring
    def attach(self, uart, clock):
        """Connect to UART0 of a (new) control board; called at every build of the machine."""
        self.uart = uart
        self.clock = clock
        uart.on_tx = self.on_byte
        self.next = clock() + self.first_poll
        self.burst = bytearray()
        self.line = bytearray()
        self.plus_state = 0

    def set_mode(self, mode):
        if mode in self.MODES:
            self.mode = mode
            self.plus_state = 0

    def _send(self, data, delay_s=0.01):
        if self.uart is not None:
            self.uart.feed(data, int(delay_s * CCLK))

    def _answer(self, ok, value=None):
        if ok:
            self._send(b'+ok' + (b'=' + value.encode('ascii') if value is not None else b'') + b'\r\n\r\n')
        else:
            self._send(b'+ERR=' + str(value).encode('ascii') + b'\r\n\r\n')

    # ------------------------------------------------------------ bytes from the inverter
    def on_byte(self, b):
        now = self.clock()
        gap = now - self.last_rx
        self.last_rx = now
        self.stats['bytes_in'] += 1
        if self.mode == 'cmd':
            if gap > CCLK // 20:              # after a pause a new command line ("+++" is dropped)
                self.line = bytearray()
            self._cmd_byte(b)
            return
        if gap > CCLK // 20:                  # a new burst after 50 ms of silence
            self._end_burst()
        self.burst.append(b)
        if self.plus_state == 1 and self.burst == b'a':
            self.plus_state = 0
            self.burst = bytearray()
            self.mode = 'cmd'
            self.line = bytearray()
            self.stats['enter_cmd'] += 1
            self.log('Wi-Fi module: command mode')
            self._send(b'+ok')                # as the module tried: "+ok" with nothing after it
            return
        if self.burst == b'+++':
            self.burst = bytearray()
            self.plus_state = 1
            self._send(b'a')
            return
        self._check_reply()

    def _end_burst(self):
        self.burst = bytearray()

    def _check_reply(self):
        """A reply to the module's poll: 01 03 n data.. crc."""
        f = self.burst
        if len(f) >= 3 and f[0] == 1 and f[1] == 0x03 and len(f) == 3 + f[2] + 2:
            if crc16(bytes(f[:-2])) == bytes(f[-2:]) and f[2] == 2 * self.count:
                self.stats['replies'] += 1
            else:
                self.stats['bad_replies'] += 1
            self.burst = bytearray()

    def _cmd_byte(self, b):
        if b in (0x0D, 0x0A):
            if self.line:
                self._command(bytes(self.line).decode('ascii', 'replace'))
            self.line = bytearray()
            return
        if len(self.line) < 200:
            self.line.append(b)

    def _command(self, text):
        self.stats['at_commands'] += 1
        self.at_log.append(text)
        if not text.upper().startswith('AT+'):
            return                            # not a command: the module stays silent
        body = text[3:]
        if not body:
            self._answer(False, -2)
            return
        name, eq, arg = body.partition('=')
        name = name.upper()
        if name == 'ENTM':
            self.mode = 'pass'
            self.burst = bytearray()
            self.next = max(self.next, self.clock() + self.poll)
            self.stats['entm'] += 1
            self.log('Wi-Fi module: pass-through mode')
            self._answer(True)
            return
        if name == 'TMODE':
            if eq:
                if arg.lower() in ('throughput', 'cmd'):
                    self.stored_mode = 'pass' if arg.lower() == 'throughput' else 'cmd'
                    self._answer(True)
                else:
                    self._answer(False, -4)
            else:
                self._answer(True, 'throughput' if self.stored_mode == 'pass' else 'cmd')
            return
        if eq:
            self._answer(False, -1)           # nothing is written in this stand-in
            return
        if name in VALUES and VALUES[name] is not None:
            self._answer(True, VALUES[name])
        else:
            self._answer(False, -2)

    # ------------------------------------------------------------ the module's own polls
    def next_event(self):
        return self.next if self.uart is not None else None

    def tick(self, now):
        if self.uart is None or now < self.next:
            return
        self.next = now + self.poll
        if self.mode != 'pass':
            return
        req = struct.pack('>BBHH', 1, 0x03, self.reg, self.count)
        self.burst = bytearray()
        self.stats['polls'] += 1
        self._send(req + crc16(req), 0)

    def power_cycle(self):
        """The module restarts: back to its stored work mode."""
        self.mode = self.stored_mode
        self.plus_state = 0
        self.line = bytearray()
        self.burst = bytearray()
