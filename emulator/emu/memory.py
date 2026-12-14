# SPDX-License-Identifier: 0BSD
"""LPC1768 memory map: flash, two SRAM blocks, bit-band aliases and memory-mapped peripherals."""
import struct

_U32 = struct.Struct('<I')
_U16 = struct.Struct('<H')
u32_from = _U32.unpack_from
u16_from = _U16.unpack_from
u32_into = _U32.pack_into
u16_into = _U16.pack_into

FLASH_SIZE = 0x80000
RAM1_BASE, RAM1_SIZE = 0x10000000, 0x8000
RAM2_BASE, RAM2_SIZE = 0x2007C000, 0x8000


class BusFault(Exception):
    pass


class Memory:
    def __init__(self):
        self.flash = bytearray(b'\xFF' * FLASH_SIZE)
        self.ram1 = bytearray(RAM1_SIZE)
        self.ram2 = bytearray(RAM2_SIZE)
        self.devs = {}           # (addr >> 14) -> device
        self.unmapped_log = set()
        self.io_seen = True      # a peripheral was accessed (see Cpu.run)
        self.log = None

    def load(self, data, base):
        self.flash[base:base + len(data)] = data

    def map(self, dev):
        """dev.base / dev.size (multiple of 16 KB granules)"""
        for g in range(dev.base >> 14, (dev.base + dev.size + 0x3FFF) >> 14):
            self.devs[g] = dev

    # ------------------------------------------------------------------ slow path
    def _dev(self, a):
        d = self.devs.get(a >> 14)
        if d is None:
            if a not in self.unmapped_log:
                self.unmapped_log.add(a)
                if self.log:
                    self.log('unmapped access %08x' % a)
        return d

    def _bitband(self, a):
        if 0x22000000 <= a < 0x24000000:
            off = a - 0x22000000
            return 0x20000000 + (off >> 5), (off >> 2) & 7
        if 0x42000000 <= a < 0x44000000:
            off = a - 0x42000000
            return 0x40000000 + (off >> 5), (off >> 2) & 7
        return None

    def io_read(self, a, size):
        self.io_seen = True
        bb = self._bitband(a)
        if bb:
            return (self.read8(bb[0]) >> bb[1]) & 1
        d = self._dev(a)
        if d is None:
            return 0
        return d.read(a - d.base, size)

    def io_write(self, a, v, size):
        self.io_seen = True
        bb = self._bitband(a)
        if bb:
            old = self.read8(bb[0])
            if v & 1:
                old |= 1 << bb[1]
            else:
                old &= ~(1 << bb[1])
            self.write8(bb[0], old)
            return
        d = self._dev(a)
        if d is not None:
            d.write(a - d.base, v, size)

    # ------------------------------------------------------------------ fast path
    def read32(self, a):
        if a < FLASH_SIZE:
            return u32_from(self.flash, a)[0]
        o = a - RAM1_BASE
        if 0 <= o < RAM1_SIZE - 3:
            return u32_from(self.ram1, o)[0]
        o = a - RAM2_BASE
        if 0 <= o < RAM2_SIZE - 3:
            return u32_from(self.ram2, o)[0]
        if a & 3:
            return self.read16(a) | (self.read16(a + 2) << 16)
        return self.io_read(a, 4)

    def read16(self, a):
        if a < FLASH_SIZE:
            return u16_from(self.flash, a)[0]
        o = a - RAM1_BASE
        if 0 <= o < RAM1_SIZE - 1:
            return u16_from(self.ram1, o)[0]
        o = a - RAM2_BASE
        if 0 <= o < RAM2_SIZE - 1:
            return u16_from(self.ram2, o)[0]
        return self.io_read(a, 2) & 0xFFFF

    def read8(self, a):
        if a < FLASH_SIZE:
            return self.flash[a]
        o = a - RAM1_BASE
        if 0 <= o < RAM1_SIZE:
            return self.ram1[o]
        o = a - RAM2_BASE
        if 0 <= o < RAM2_SIZE:
            return self.ram2[o]
        return self.io_read(a, 1) & 0xFF

    def write32(self, a, v):
        o = a - RAM1_BASE
        if 0 <= o < RAM1_SIZE - 3:
            u32_into(self.ram1, o, v)
            return
        o = a - RAM2_BASE
        if 0 <= o < RAM2_SIZE - 3:
            u32_into(self.ram2, o, v)
            return
        if a < FLASH_SIZE:
            return
        if a & 3:
            self.write16(a, v & 0xFFFF)
            self.write16(a + 2, v >> 16)
            return
        self.io_write(a, v, 4)

    def write16(self, a, v):
        o = a - RAM1_BASE
        if 0 <= o < RAM1_SIZE - 1:
            u16_into(self.ram1, o, v)
            return
        o = a - RAM2_BASE
        if 0 <= o < RAM2_SIZE - 1:
            u16_into(self.ram2, o, v)
            return
        if a < FLASH_SIZE:
            return
        self.io_write(a, v, 2)

    def write8(self, a, v):
        o = a - RAM1_BASE
        if 0 <= o < RAM1_SIZE:
            self.ram1[o] = v
            return
        o = a - RAM2_BASE
        if 0 <= o < RAM2_SIZE:
            self.ram2[o] = v
            return
        if a < FLASH_SIZE:
            return
        self.io_write(a, v, 1)

    # ------------------------------------------------------------------ helpers for host code
    def read_bytes(self, a, n):
        return bytes(self.read8(a + i) for i in range(n))

    def write_bytes(self, a, data):
        for i, b in enumerate(data):
            self.write8(a + i, b)

    def read_cstr(self, a, maxlen=256):
        out = bytearray()
        while len(out) < maxlen:
            b = self.read8(a + len(out))
            if b == 0:
                break
            out.append(b)
        return bytes(out)
