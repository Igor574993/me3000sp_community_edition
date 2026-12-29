# SPDX-License-Identifier: 0BSD
"""The emulated ME3000SP control board: CPU + memory map + peripherals + attached devices."""
import json
import math
import os
import re
import struct
import threading
import time
import zlib
from collections import deque

from . import hostclock
from .blocks import BlockCpu
from .cpu import SLICE, Cpu, CpuFault
from .memory import Memory
from . import periph
from .periph import CCLK
from .lcd import Lcd
from .dsp import Dsp
from .bms import Battery, PylonCan, PylonRs485
from .sdcard import SdCard
from .wifi import WifiModule
from .symbols import Symbols
from . import hookfind

IMAGE_BASE = 0x18000

# ---- firmware addresses (V360, from firmware/config/symbols.txt)
A = dict(
    SoftDelay=0x1D0B8,           # (u16 n) busy wait
    Delay_1d0ce=0x1D0CE,         # (n) busy wait used by the LCD init
    Eeprom_ReadRaw=0x551B8,      # (dst, addr, len) -> 0
    Eeprom_WritePage=0x224E8,    # (src, addr, n) -> 0
    Eeprom_FillPage=0x2238C,     # (addr, n, v) -> 0
    Eeprom_Verify=0x22588,       # (src, addr, len) -> 0 ok
    Rtc_ReadRegs=0x42E1C,        # (dst, reg, n) -> 0   (I2C 0xD0)
    Rtc_WriteRegs=0x42F14,       # (src, reg, n) -> 0
    LCD_WriteCmd=0x506FC,
    LCD_WriteData=0x50758,
    IdleLoop=0x3953C,            # OS_TaskIdle loop head
)
# first 12 bytes of each hooked function in V360: a hook is only installed when the loaded image
# has the same code there (other firmware versions have their functions elsewhere)
HOOK_SIG = dict(
    SoftDelay='10b5044601e036f0b2fd201e',
    Delay_1d0ce='10b50246002106e0002301e0',
    Eeprom_ReadRaw='f8b505460e46144600200090',
    Eeprom_WritePage='f8b504460d4616462348c06b',
    Eeprom_FillPage='f8b504460d46164600276a46',
    Eeprom_Verify='2de9fc5f06460f4614460020',
    Rtc_ReadRegs='70b504460e4615460af0f2f9',
    Rtc_WriteRegs='70b504460d4616460af076f9',
    LCD_WriteCmd='00b503461448c06940f08000',
    LCD_WriteData='00b503461448806940f08000',
    IdleLoop='022000df04480068401c0349',
)
# A rebuilt image has these functions elsewhere and with other code. When a symbol file lies next
# to the image (ARM.bin -> ARM.sym, lines "0xADDR name code|data" like the RE project's
# symbols.txt; tools/gccbuild.py writes it), the hooks are placed by name instead: they only use
# the function arguments, so they fit any build with the same function interfaces.
# hook -> function name in the symbol file. IdleLoop only speeds the idle task up (it does not
# replace code), so the per-loop call of OSTaskIdleHook is as good as the loop head.
HOOK_SYMBOL = dict(SoftDelay='SoftDelay', Delay_1d0ce='DelayLoop', Eeprom_ReadRaw='Eeprom_ReadRaw',
                   Eeprom_WritePage='Eeprom_WritePage', Eeprom_FillPage='Eeprom_FillPage',
                   Eeprom_Verify='Eeprom_VerifyWrite', Rtc_ReadRegs='Rtc_ReadRegs',
                   Rtc_WriteRegs='Rtc_WriteRegs', LCD_WriteCmd='LCD_WriteCmd', LCD_WriteData='LCD_WriteData',
                   IdleLoop='OSTaskIdleHook')
V360_SHA256 = '6ae23c9e722b562c28b81bd228a6a06be78c5000cb1e5b9633bdd146448d130e'


def hook_source(image_path, data):
    """Where the hooks of an image come from: 'sym' (ARM.sym next to it: written by a firmware
    build, or by emu/hookfind.py for exactly this image), 'v360' (the V360 code at the V360
    addresses) or None: the image would run without hooks, about 100 times slower than real
    time and without a working EEPROM, clock and display."""
    if hookfind.sym_state(image_path, data) in ('build', 'found'):
        return 'sym'
    if all(data[A[n] - IMAGE_BASE:A[n] - IMAGE_BASE + 12].hex() == HOOK_SIG[n] for n in HOOK_SIG):
        return 'v360'
    return None


def image_version(data):
    """The firmware version text of an ARM image (b'V360', b'V290', ...). It stands right before
    the BMS compatibility version and the build date: "V360\\0" "2.1.003" "Jan  8 2025".
    None when the image has no such text (then it is not a vendor image of this family)."""
    m = re.search(rb'(V\d{3})\x00\d\.\d\.\d{3}[A-Z][a-z]{2} [ \d]\d \d{4}', data)
    return m.group(1) if m else None


# Versions whose controller <-> DSP link the emulator speaks: V360, and V364 (Sofar's V3.64 and the
# Community Edition built on it; its DSP frames are the same as V360's).
SAME_LINK = (b'V360', b'V364')


def version_warning(data):
    """Text for the user when the image is another firmware version than V360 / V364, else None.
    The emulator was made from V360: its simulated DSPs and battery speak V360's protocols."""
    v = image_version(data)
    if v in SAME_LINK:
        return None
    name = v.decode() if v else 'an unknown version'
    return ('This image is %s, not V360. The emulator was built from V360: the simulated DSPs and '
            'battery answer the way V360 expects, and the internal link differs between firmware '
            'versions. Values, states and faults shown by this image may therefore be wrong, and '
            'the live values in the emulator window are read from V360 addresses. Use it to look '
            'at screens and menus, not to judge how this version behaves on a real inverter.' % name)


def check_image(data):
    """Sanity check of an application image linked at 0x18000. Returns (ok, message)."""
    if len(data) < 0x200 or len(data) > 0x80000 - IMAGE_BASE:
        return False, 'size %d bytes does not fit the application area (0x18000..0x7FFFF)' % len(data)
    sp, reset = struct.unpack_from('<II', data, 0)
    if not (0x10000000 < sp <= 0x10008000 or 0x2007C000 < sp <= 0x20084000):
        return False, 'initial stack pointer %08X is not in RAM: not an LPC17xx image for 0x18000' % sp
    if not (reset & 1) or not (IMAGE_BASE <= (reset & ~1) < IMAGE_BASE + len(data)):
        return False, 'reset vector %08X is not inside the image loaded at 0x18000' % reset
    import hashlib
    if hashlib.sha256(data).hexdigest() == V360_SHA256:
        return True, 'V360 (the version the emulator was built for)'
    return True, ('not V360: the firmware will run, but hooks (EEPROM, RTC, LCD, delays) are only '
                  'installed where the code matches V360 and the live values shown are V360 addresses')


G = dict(
    g_lcdColOffset=0x2007E150,
    g_language=0x2007C0EA,
    g_menuSel=0x2007C04C,
    g_key=0x2007C0A1,
    g_bms=0x2007F49C,
    g_canStarted=0x2007C163,
    g_sysFlags=0x2007C148,
    g_status=0x100014D6,
    g_mbInfoRegs=0x1000153C,
    g_clock=0x2007C0A6,
    g_productSN=0x10000EB8,
    g_countryCode=0x2007C0E7,
    g_storageMode=0x1000043C,    # work mode (EEPROM 0x3E): 0 Auto, 1 TOU, 2 Timing, 3 Passive, 4 Peak shaving
    g_passive=0x2007C278,        # PassiveCtrl_t: +1 mode, +2 power W, +4 auto offset W
    g_emCmd=0x2007C1E0,          # energy-manager command to the DSP: 0 auto, 1 standby, 2 discharge, 3 charge
    g_emChgW=0x2007C1E2,
    g_emDisW=0x2007C1E4,
    g_emOffsetW=0x2007C1E6,
    g_accessLevel=0x2007C0DA,    # set by Menu_PasswordCheck
    g_userPassword=0x2007C0DB,   # 4 digits, EEPROM 0x23 (default 0001)
    g_password2=0x2007C0DF,      # 4 digits, fixed (0715)
    g_password3=0x2007C0E3,      # 4 digits, fixed (5170)
    g_bmsChgLimitActive=0x2007C1E8,
    g_bmsDischgLimitActive=0x2007C1EA,
)

# LEDs (Task11): P0.8 charge, P0.22 discharge, P0.9 fault
LEDS = [(0, 8, 'CHARGE'), (0, 22, 'DISCHARGE'), (0, 9, 'FAULT')]
# keys when g_keyPinsAlt == 0: Back P0.25, OK P0.24, Up P0.26, Down P0.23 (high = pressed)
KEYS = {'back': (0, 25), 'ok': (0, 24), 'up': (0, 26), 'down': (0, 23)}


def _bcd(v):
    return ((v // 10) << 4) | (v % 10)


def _unbcd(b):
    return (b >> 4) * 10 + (b & 0xF)


class Rtc:
    """DS1307-style clock at I2C 0xD0: regs 0..6 BCD time from the host clock + offset, RAM after."""

    def __init__(self, path=None, vtime=None):
        self.path = path            # battery-backed: the offset to the host clock is kept here
        self.offset = 0.0
        # the chip counts emulated time (host clock at start-up + emulated seconds), so it stays
        # consistent with the firmware's own soft clock at any emulation speed
        self.t0 = hostclock.now()              # ME3K_FIXED_CLOCK: a fixed start (emu/hostclock.py)
        self.vtime = vtime or (lambda: hostclock.now() - self.t0)
        self.ram = bytearray(64)
        if path and os.path.exists(path):
            try:
                with open(path) as f:
                    self.offset = float(f.read().strip() or 0)
            except ValueError:
                pass

    def host_now(self):
        return self.t0 + self.vtime()

    def now(self):
        return time.localtime(self.host_now() + self.offset)

    def read(self, reg, n):
        t = self.now()
        dow = (t.tm_wday + 1) % 7 + 1
        regs = bytearray(self.ram)
        regs[0:7] = bytes((_bcd(t.tm_sec), _bcd(t.tm_min), _bcd(t.tm_hour), dow,
                           _bcd(t.tm_mday), _bcd(t.tm_mon), _bcd(t.tm_year % 100)))
        return bytes(regs[(reg + i) % 64] for i in range(n))

    def write(self, reg, data):
        for i, b in enumerate(data):
            self.ram[(reg + i) % 64] = b
        if reg <= 6 and reg + len(data) >= 7:
            r = self.ram
            try:
                tt = (2000 + _unbcd(r[6]), _unbcd(r[5]), _unbcd(r[4]), _unbcd(r[2]), _unbcd(r[1]),
                      _unbcd(r[0] & 0x7F), 0, 0, -1)
                # the new whole seconds, the phase within the second kept (the 1 Hz output stays regular)
                now = self.host_now() + self.offset
                self.offset += time.mktime(tt) - math.floor(now)
            except (OverflowError, ValueError):
                return
            if self.path:
                with open(self.path, 'w') as f:
                    f.write('%.0f\n' % self.offset)


class Sqw1Hz:
    """The clock chip's 1 Hz output on P2.12 (EINT2): a rising edge at every whole second of the chip's time
    while its oscillator runs (bit 7 of register 0 clear). It sets EXTINT bit 2; EINT2_IRQHandler clears it
    and wakes Task08, whose 1.5 s wait times out (rtcFault, the oscillator restarted) only without the edges.
    Machine.rtc_sqw = False takes the output away (a chip that has stopped)."""
    irq = 20

    def __init__(self, rtc, syscon, enabled):
        self.rtc, self.syscon, self.enabled = rtc, syscon, enabled
        self.last = self._second()
        self.off = rtc.offset
        self.edges = 0

    def _second(self):
        return math.floor(self.rtc.host_now() + self.rtc.offset)

    def next_event(self):
        r = self.rtc
        if not self.enabled() or r.ram[0] & 0x80:
            return None
        s = self._second()
        if r.offset != self.off or s < self.last:
            # the chip's time was set (a write, keeping the phase, or a test moving it): count from the
            # new second, no edge for the jump itself
            self.off = r.offset
            self.last = s
        # the cycle at which the chip's time reaches the second after the last edge
        return int(math.ceil((self.last + 1 - r.offset - r.t0) * CCLK))

    def tick(self, now):
        s = self._second()
        if s != self.last and self.enabled() and not self.rtc.ram[0] & 0x80:
            self.syscon.regs[0x140] = self.syscon.regs.get(0x140, 0) | 4
            self.edges += 1
        self.last = s

    def irq_level(self):
        return bool(self.syscon.regs.get(0x140, 0) & 4)


class Eeprom:
    def __init__(self, path):
        self.path = path
        self.data = bytearray(b'\xFF' * 0x8000)
        if path and os.path.exists(path):
            with open(path, 'rb') as f:
                d = f.read()
            self.data[:len(d)] = d[:0x8000]
        self.dirty = False
        self.writes = 0

    def write(self, addr, data):
        for i, b in enumerate(data):
            self.data[(addr + i) & 0x7FFF] = b
        self.dirty = True
        self.writes += 1

    def read(self, addr, n):
        return bytes(self.data[(addr + i) & 0x7FFF] for i in range(n))

    def save(self):
        if self.path and self.dirty:
            with open(self.path, 'wb') as f:
                f.write(self.data)
            self.dirty = False


# CRC-32 of Sofar's boot loaders (docs/bootloader.md): None = not known
BOOT_LOADERS = {'unknown': None, '1.0 (older board, ARM.hex only)': 0x5B677999,
                '2.0 (newer board, ARM.bin first)': 0x632F017E,      # labels kept: saved GUI states use them
                '2.0 (build FFE9C95E)': 0xFFE9C95E,
                '2.0 (build E31D6B26)': 0xE31D6B26}
BOOT_RESET = 0x100     # reset handler of the stand-in bootloader (flash below 0x18000 is empty)


class Machine:
    def __init__(self, image_path, eeprom_path=None, symbols_path=None, log=print, sd_image=None,
                 sd_inserted=False, blocks=None):
        # blocks: run translated code (blocks.py); False: the plain interpreter, the same result more slowly
        self.cpu_class = BlockCpu if (not os.environ.get('ME3K_INTERPRETER') if blocks is None else blocks) else Cpu
        self.log_fn = log
        self.logs = deque(maxlen=400)
        with open(image_path, 'rb') as f:
            self.image = f.read()
        self.image_path = image_path
        ok, self.image_info = check_image(self.image)
        if not ok:
            raise ValueError('%s: %s' % (os.path.basename(image_path), self.image_info))
        self.hooks_skipped = []
        # symbols of this very image, if the build left them next to it (ARM.bin -> ARM.sym)
        self.image_syms = os.path.splitext(image_path)[0] + '.sym'
        state = hookfind.sym_state(image_path, self.image)
        if state == 'stale':                 # found for another image: do not use
            self.image_info += '; %s belongs to another image and is ignored' % os.path.basename(self.image_syms)
        if symbols_path is None and state in ('build', 'found'):
            symbols_path = self.image_syms
            self.image_info += '; hooks and names from %s' % os.path.basename(self.image_syms)
        else:
            self.image_syms = None
        self.syms = Symbols(symbols_path)
        # things that survive a reboot of the control board
        self.lcd = Lcd()
        self.eeprom = Eeprom(eeprom_path)
        self.rtc = Rtc(eeprom_path + '.rtc' if eeprom_path else None, vtime=lambda: self.cpu.cycles / CCLK)
        self.dsp_file = self.dsp_saved = None   # keep_dsp
        self.rtc_sqw = True                   # the clock chip's 1 Hz output to EINT2 (Sqw1Hz)
        self.battery = Battery()
        self.wifi = None                      # Wi-Fi module on UART0 (set_wifi); powered on its own
        self.dsp = None
        self.running = False
        self.speed = 1.0
        self.realtime = True
        self.lock = threading.RLock()
        self.cmd_queue = deque()
        self.stats = {'ips': 0.0, 'vtime': 0.0}
        self.fault = None
        self.key_hold = {}
        self.reboots = 0
        self.reboot_pending = None
        # the RTC's registers keep their value through every reset and jump (GPREG0..4: the firmware's note
        # of why it restarts); RSID of the next start: 1 power-on, 4 watchdog, 0 a jump (main() cleared it)
        self.rtc_regs = {}
        self.next_rsid = 1
        self.jump_rsid = 0                    # a jump to the boot loader: 0, or 4 when it ends in a watchdog reset
        self.boot_crc = None                  # the boot loader the stand-in passes for (set_boot)
        self.sd = SdCard(sd_image, self.log)
        if sd_inserted and sd_image:
            self.sd.insert()
        self._build(0)

    def _advance(self, cycles):
        """Charge time spent by a peripheral transfer (SPI) to emulated time."""
        cpu = self.cpu
        cpu.cycles += cycles
        if cpu.cycles >= cpu.deadline:
            cpu.irq_dirty = True        # end the slice so timers/interrupts are serviced

    def _wdt_reset(self, reason):
        self.next_rsid = 4
        self.reboot_pending = reason
        self.cpu.irq_dirty = True       # end the slice: step_chunk does the reboot

    def keep_dsp(self, path):
        """Keep the DSPs' parameters (battery parameters with the discharge depth, country, ...) in this file, as real
        DSPs do in their EEPROM; call it before the first run. Without a saved settings EEPROM (first boot) the file is
        not read. Parameter 0x39 is left out: it belongs to a switch of the GUI."""
        self.dsp_file, self.dsp_saved = path, None
        if not self.eeprom.path or not os.path.exists(self.eeprom.path) or not os.path.exists(path):
            return
        try:
            with open(path, encoding='utf-8') as f:
                p = {int(k, 16): bytes.fromhex(v) for k, v in json.load(f).items()}
        except OSError as e:                  # locked, for example: the file may be good, it is left alone
            self.log('DSP parameters not read, nor saved in this run (%s): %s' % (path, e))
            self.dsp_file = None
            return
        except (ValueError, AttributeError, TypeError) as e:       # damaged: replaced by the next save
            self.log('DSP parameters not read (%s): %s' % (path, e))
            return
        p.pop(0x39, None)
        self.dsp.params.update(p)
        self.dsp.use_battery_params()
        self.dsp_saved = p

    def save(self):
        """the settings EEPROM and, with keep_dsp, the DSPs' parameters"""
        self.eeprom.save()
        if not self.dsp_file:
            return
        p = {k: bytes(v) for k, v in {**self.dsp.params, **self.dsp.stored}.items() if k != 0x39}
        if p == self.dsp_saved:
            return
        try:
            with open(self.dsp_file + '.tmp', 'w', encoding='utf-8') as f:
                json.dump({'%02X' % k: v.hex() for k, v in sorted(p.items())}, f, indent=1)
            os.replace(self.dsp_file + '.tmp', self.dsp_file)
            self.dsp_saved = p
        except OSError as e:
            self.log('DSP parameters not saved: %s' % e)

    def reboot(self, reason):
        """Restart the control board (bootloader jump / SYSRESETREQ): new CPU and peripherals,
        same EEPROM, RTC, LCD glass, battery and plant settings; emulated time continues."""
        self.reboots += 1
        if reason == 'SYSRESETREQ':
            self.next_rsid = 0
        self.log('REBOOT (%s)' % reason)
        self.save()
        self.reboot_pending = None
        self._build(self.cpu.cycles)

    def power_cycle(self, cell=True, rsid=1):
        """Switch the control board off and on: RSID power-on (rsid=9: with a brown-out); without a backup
        cell the RTC's registers hold anything afterwards."""
        if not cell:
            import random
            for o in range(0x44, 0x58, 4):
                self.rtc_regs[o] = random.getrandbits(32)
        self.next_rsid = rsid
        self.reboot('power cycle')

    def set_boot(self, crc):
        """The Community Edition knows Sofar's boot loaders by the CRC-32 of flash 0x00000..0x17FFF. They are
        not part of this project, so the stand-in gets four last bytes that give it the CRC-32 crc
        (BOOT_LOADERS); None = left as it is, an unknown boot loader. Takes effect for a firmware
        that has not looked yet: call it before running, or reboot after it."""
        self.boot_crc = crc
        self._fake_boot_crc()

    def _fake_boot_crc(self):
        if self.boot_crc is None:
            self.mem.load(bytes([0xFF] * 4), 0x17FFC)
            return
        table = []
        for i in range(256):
            for _ in range(8):
                i = i >> 1 ^ (0xEDB88320 if i & 1 else 0)
            table.append(i)
        have = zlib.crc32(bytes(self.mem.flash[:0x17FFC])) ^ 0xFFFFFFFF   # the four bytes themselves are not in it
        want = self.boot_crc ^ 0xFFFFFFFF
        for _ in range(4):                    # the CRC register four bytes back
            i = next(k for k in range(256) if table[k] >> 24 == want >> 24)
            want = (want ^ table[i]) << 8 & 0xFFFFFFFF | i
        self.mem.load(struct.pack('<I', want ^ have), 0x17FFC)

    def _rtc_dev(self):
        d = periph.Device(0x40024000, name='RTC')
        d.regs = self.rtc_regs
        return d

    def _build(self, start_cycles):
        self.mem = Memory()
        self.mem.load(self.image, IMAGE_BASE)
        # stand-in bootloader: vector table at 0 whose reset handler restarts the board
        self.mem.load(struct.pack('<II', 0x10008000, BOOT_RESET | 1), 0)
        self._fake_boot_crc()
        self.mem.log = self.log
        self.cpu = self.cpu_class(self.mem)
        cpu = self.cpu
        cpu.cycles = start_cycles
        cpu.reset_request = False
        clock = lambda: cpu.cycles

        self.syscon = periph.SysCon()
        self.syscon.regs[0x180] = self.next_rsid
        self.next_rsid = 4                    # until told otherwise: a reset the firmware does not announce
        self.gpio = periph.Gpio()
        self.scs = periph.Scs(lambda: cpu, clock)
        self.uart = [
            periph.Uart(0x4000C000, 5, periph.PCLK_UART0, 'UART0', self.syscon, clock),
            periph.Uart(0x40010000, 6, periph.PCLK_UART1, 'UART1', self.syscon, clock),
            periph.Uart(0x40098000, 7, periph.PCLK_UART2, 'UART2', self.syscon, clock),
            periph.Uart(0x4009C000, 8, periph.PCLK_UART3, 'UART3', self.syscon, clock),
        ]
        self.timers = [
            periph.Timer(0x40004000, 1, periph.PCLK_TIMER0, 'TIMER0', self.syscon, clock),
            periph.Timer(0x40008000, 2, periph.PCLK_TIMER1, 'TIMER1', self.syscon, clock),
            periph.Timer(0x40090000, 3, periph.PCLK_TIMER2, 'TIMER2', self.syscon, clock),
            periph.Timer(0x40094000, 4, periph.PCLK_TIMER3, 'TIMER3', self.syscon, clock),
        ]
        self.can1 = periph.Can(0x40044000, 'CAN1', clock)
        self.can2 = periph.Can(0x40048000, 'CAN2', clock)
        self.can2.irq = 25
        self.adc = periph.Adc()
        self.wdt = periph.Wdt(clock, self._wdt_reset)
        devs = [self.syscon, self.gpio, self.scs, self.adc, self.wdt, self.can1, self.can2,
                periph.SspSd(0x40088000, self.sd, self.gpio, self.syscon, self._advance),
                periph.Ssp(0x40030000, 'SSP1'),
                periph.Device(0x4002C000, name='PINCON'), periph.Device(0x40020000, name='SPI'),
                self._rtc_dev(), periph.Device(0x40028000, name='GPIOINT'),
                periph.Device(0x40038000, name='CANAFRAM'), periph.Device(0x4003C000, name='CANAF'),
                periph.Device(0x40040000, name='CANCOMMON'), periph.Device(0x4001C000, name='I2C0'),
                periph.Device(0x4005C000, name='I2C1'), periph.Device(0x400A0000, name='I2C2'),
                periph.Device(0x40018000, name='PWM1'), periph.Device(0x4008C000, name='DAC'),
                periph.Device(0x400B0000, name='RIT'), periph.Device(0x400B8000, name='MCPWM'),
                periph.Device(0x400BC000, name='QEI'), periph.Device(0x400A8000, name='I2S'),
                periph.Device(0x50000000, name='ENET'), periph.Device(0x50004000, name='GPDMA'),
                periph.Device(0x5000C000, name='USB'), periph.Device(0x1FFF0000, 0x4000, name='BOOTROM'),
                ] + self.uart + self.timers
        for d in devs:
            self.mem.map(d)
        self.sqw = Sqw1Hz(self.rtc, self.syscon, lambda: self.rtc_sqw)
        for d in self.uart + self.timers + [self.can2, self.sqw]:
            self.scs.sources[d.irq] = d
        self.timed = [self.scs] + self.uart + self.timers + [self.can2, self.wdt, self.sqw]

        # external hardware (the DSP keeps its plant model and parameters across reboots)
        old = self.dsp
        self.dsp = Dsp(self.uart[1], self.battery, self.log)
        # both DSPs report the version of the loaded ARM image: the ARM compares them with its own
        # version text and shows "Softver. fault" (SwVerNotConsistent) when they differ
        self.dsp.serial = (image_version(self.image) or b'V360') * 2
        if old is not None:
            self.dsp.model = old.model
            self.dsp.params = old.params
            self.dsp.stored = old.stored
            self.dsp.pcc_overrun = old.pcc_overrun
            self.dsp.online = old.online
            self.dsp.cmd_counts = old.cmd_counts
        self.dsp.model.clock = lambda: self.cpu.cycles / CCLK
        self.pylon_can = PylonCan(self.can2, self.battery, clock, self.log)
        self.pylon_485 = PylonRs485(self.uart[2], self.battery, self.log)
        self.timed.append(self.pylon_can)
        self.modbus_tx = deque(maxlen=4096)     # RS485 Modbus slave replies (UART3), not bridged
        self.uart[3].on_tx = self.modbus_tx.append
        self.uart[0].on_tx = lambda b: None
        if self.wifi is not None:             # the module keeps its mode over a restart of the board
            self.wifi.attach(self.uart[0], clock)
            self.timed.append(self.wifi)

        # straps / inputs: P2.11 = DSP ready
        self.gpio.set_input(2, 11, 1)
        self.leds = {name: 0 for _, _, name in LEDS}
        self.gpio.listeners.append(self._gpio_changed)

        for k in list(self.key_hold):        # keys still held by the user stay pressed
            self.press(k, True)
        self._install_hooks()
        cpu.on_wfi = self._idle
        cpu.reset(IMAGE_BASE)

    # ---------------------------------------------------------------- logging
    def log(self, s):
        line = '[%9.3f] %s' % (self.cpu.cycles / CCLK if hasattr(self, 'cpu') else 0, s)
        self.logs.append(line)
        if self.log_fn:
            self.log_fn(line)

    # ---------------------------------------------------------------- hooks
    def _install_hooks(self):
        cpu = self.cpu
        mem = self.mem
        r = cpu.r
        lcd = self.lcd
        h = cpu.hooks

        def soft_delay(c):
            c.cycles += (r[0] & 0xFFFF) * 120
            return True

        def delay2(c):
            c.cycles += (r[0] & 0xFFFF) * 1000
            return True

        def ee_read(c):
            dst, addr, n = r[0], r[1] & 0xFFFF, r[2] & 0xFFFF
            mem.write_bytes(dst, self.eeprom.read(addr, n))
            r[0] = 0
            return True

        def ee_write(c):
            src, addr, n = r[0], r[1] & 0xFFFF, r[2] & 0xFF
            self.eeprom.write(addr, mem.read_bytes(src, n))
            r[0] = 0
            return True

        def ee_fill(c):
            addr, n, v = r[0] & 0xFFFF, r[1] & 0xFF, r[2] & 0xFF
            self.eeprom.write(addr, bytes([v]) * n)
            r[0] = 0
            return True

        def ee_verify(c):
            src, addr, n = r[0], r[1] & 0xFFFF, r[2] & 0xFFFF
            r[0] = 0 if mem.read_bytes(src, n) == self.eeprom.read(addr, n) else 1
            return True

        def rtc_read(c):
            dst, reg, n = r[0], r[1] & 0xFF, r[2] & 0xFF
            mem.write_bytes(dst, self.rtc.read(reg, n))
            r[0] = 0
            return True

        def rtc_write(c):
            src, reg, n = r[0], r[1] & 0xFF, r[2] & 0xFF
            self.rtc.write(reg, mem.read_bytes(src, n))
            r[0] = 0
            return True

        def lcd_cmd(c):
            lcd.write_cmd(r[0] & 0xFF)
            c.cycles += 30
            return True

        def lcd_data(c):
            lcd.write_data(r[0] & 0xFF)
            c.cycles += 30
            return True

        def idle(c):
            self._idle(c)
            return False

        self.hooks_skipped = []
        for name, fn in (('SoftDelay', soft_delay), ('Delay_1d0ce', delay2), ('Eeprom_ReadRaw', ee_read),
                         ('Eeprom_WritePage', ee_write), ('Eeprom_FillPage', ee_fill),
                         ('Eeprom_Verify', ee_verify), ('Rtc_ReadRegs', rtc_read),
                         ('Rtc_WriteRegs', rtc_write), ('LCD_WriteCmd', lcd_cmd),
                         ('LCD_WriteData', lcd_data), ('IdleLoop', idle)):
            a = A[name]
            by_name = self.syms.addr(HOOK_SYMBOL[name]) if self.image_syms else None
            if by_name is not None:              # the image's own symbol file says where it is
                h[by_name & ~1] = fn
            elif mem.read_bytes(a, 12).hex() == HOOK_SIG[name]:
                h[a] = fn
            else:
                self.hooks_skipped.append(name)
        if self.hooks_skipped and self.reboots == 0:
            self.log('firmware differs from V360: hooks not installed: %s' % ', '.join(self.hooks_skipped))

        def bootloader(c):
            # the firmware jumped to the bootloader (DailyRestart_Check / LinkWatchdog_Check);
            # the real one checks for updates and starts the application again
            self.reboot_pending = 'jump to bootloader from %s' % self.syms.name((r[14] & ~1) - 4)
            self.next_rsid = self.jump_rsid
            c.stop = True
            return True
        h[BOOT_RESET] = bootloader

    def trace_function(self, name_or_addr):
        """Log every call of a firmware function (name from symbols.txt or address)."""
        if isinstance(name_or_addr, str) and not name_or_addr.startswith('0x'):
            addr = self.syms.addr(name_or_addr)
            if addr is None:
                raise KeyError(name_or_addr)
        else:
            addr = int(name_or_addr, 16) if isinstance(name_or_addr, str) else name_or_addr
        r = self.cpu.r
        prev = self.cpu.hooks.get(addr)

        def hook(c):
            self.log('call %s(%x, %x, %x, %x) from %s' % (self.syms.name(addr), r[0], r[1], r[2], r[3],
                                                         self.syms.name((r[14] & ~1) - 4)))
            return prev(c) if prev else False
        self.cpu.hooks[addr] = hook
        self.cpu.cache.pop(addr, None)

    def _idle(self, c):
        """Nothing to do until the next timed event: skip the cycles."""
        nxt = self.next_event()
        if nxt is not None and nxt > c.cycles:
            c.cycles = nxt
            c.irq_dirty = True

    @property
    def backlight(self):
        """LCD backlight: P1.4 low = on (Task06 sets it high after the menu timeout; the next key
        press only switches it back on and is otherwise ignored)."""
        return not ((self.gpio.out[1] >> 4) & 1)

    def _gpio_changed(self, port, old, new):
        for p, bit, name in LEDS:
            if p == port and ((old ^ new) >> bit) & 1:
                self.leds[name] = (new >> bit) & 1

    # ---------------------------------------------------------------- inputs
    def press(self, key, down=True):
        port, bit = KEYS[key]
        self.gpio.set_input(port, bit, 1 if down else 0)

    def click(self, key, ms=150):
        """press and release after ms of emulated time"""
        self.press(key, True)
        self.key_hold[key] = self.cpu.cycles + int(ms * CCLK / 1000)

    # ---------------------------------------------------------------- Wi-Fi module
    def set_wifi(self, mode, **kw):
        """None: no module on UART0. 'pass': a module in its normal mode (it polls the inverter).
        'cmd': a module that comes up in its command mode (as the real one did after restarts).
        Call it with the machine stopped or from the machine thread (cmd_queue)."""
        if self.wifi is not None:
            if self.wifi in self.timed:
                self.timed.remove(self.wifi)
            self.uart[0].on_tx = lambda b: None
            self.wifi = None
        if mode:
            self.wifi = WifiModule(start_mode=mode, log=self.log, **kw)
            self.wifi.attach(self.uart[0], lambda: self.cpu.cycles)
            self.timed.append(self.wifi)

    # ---------------------------------------------------------------- scheduler
    def next_event(self):
        best = None
        for d in self.timed:
            t = d.next_event()
            if t is not None and (best is None or t < best):
                best = t
        for t in self.key_hold.values():
            if best is None or t < best:
                best = t
        return best

    def service(self):
        now = self.cpu.cycles
        for d in self.timed:
            t = d.next_event()
            if t is not None and t <= now:
                d.tick(now)
        for k, t in list(self.key_hold.items()):
            if t <= now:
                self.press(k, False)
                del self.key_hold[k]

    def take_irq(self):
        cpu = self.cpu
        num = self.scs.select(cpu)
        if num is not None:
            self.scs.acknowledge(num)
            cpu.exception_entry(num)
            return True
        return False

    def step_chunk(self, max_instr=SLICE, until=0):
        """One slice. until: the caller does not need control back before this cycle (see Cpu.run)."""
        cpu = self.cpu
        scs = self.scs
        self.service()
        while self.take_irq():
            pass
        self.mem.io_seen = False
        nxt = self.next_event()
        n = max_instr
        if nxt is not None:
            n = max(1, min(n, nxt - cpu.cycles))
        cpu.deadline = cpu.cycles + n
        cpu.quiet = not (scs.pend & scs.enabled or scs.pendsv or scs.pendst)
        cpu.quiet_until = until if nxt is None else min(until, nxt)
        try:
            done = cpu.run(n)
        except CpuFault as e:
            self.fault = '%s (pc=%08x %s)' % (e, cpu.r[15], self.syms.name(cpu.r[15]))
            self.log('CPU FAULT: ' + self.fault)
            raise
        if self.reboot_pending or cpu.reset_request:
            self.reboot(self.reboot_pending or 'SYSRESETREQ')
        return done

    def run_for(self, seconds):
        """Run emulated time (no throttling). Returns instructions executed."""
        end = self.cpu.cycles + int(seconds * CCLK)
        total = 0
        while self.cpu.cycles < end and not self.cpu.stop:
            self._process_cmds()
            total += self.step_chunk(until=end)
        return total

    def _process_cmds(self):
        while self.cmd_queue:
            fn = self.cmd_queue.popleft()
            fn()

    def run_realtime(self):
        """Main loop for the GUI thread: keeps emulated time close to wall time x speed."""
        self.running = True
        t0 = time.perf_counter()
        v0 = self.cpu.cycles
        last_stat = t0
        instr = 0
        last_save = t0
        while self.running and not self.cpu.stop:
            with self.lock:
                self._process_cmds()
                for _ in range(20):
                    instr += self.step_chunk(until=self.cpu.cycles + SLICE)
            now = time.perf_counter()
            vt = (self.cpu.cycles - v0) / CCLK
            wt = (now - t0) * self.speed
            if self.realtime and vt > wt:
                time.sleep(min(0.02, (vt - wt) / self.speed))
            elif vt < wt - 1.0:
                t0 = now - vt / self.speed        # can't keep up: don't accumulate a backlog
            if now - last_stat >= 1.0:
                self.stats['ips'] = instr / (now - last_stat)
                self.stats['vtime'] = self.cpu.cycles / CCLK
                instr = 0
                last_stat = now
            if now - last_save > 5:
                self.save()
                last_save = now
        self.save()

    # ---------------------------------------------------------------- inspection
    def r8(self, name, off=0):
        return self.mem.read8(G[name] + off)

    def r16(self, name, off=0):
        return self.mem.read16(G[name] + off)

    def status(self):
        m = self.mem
        st = {
            'state': m.read16(G['g_status']),
            'linkOk': (m.read8(G['g_sysFlags']) >> 5) & 1,
            'canStarted': m.read8(G['g_canStarted']),
            'batteryType': m.read16(G['g_bms']),
            'language': m.read8(G['g_language']),
            'menuSel': m.read8(G['g_menuSel']),
            'soc_reg': m.read16(G['g_mbInfoRegs'] + 0x20),
        }
        return st

    def modbus_regs(self, first=0x200, count=0x58):
        base = G['g_mbInfoRegs']
        return [self.mem.read16(base + 2 * i) for i in range(count)]
