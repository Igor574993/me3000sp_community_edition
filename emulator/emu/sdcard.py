# SPDX-License-Identifier: 0BSD
"""SD card for the emulated board: SPI-mode protocol model, FAT16 formatter, a small FAT reader
for the host side, and corruption / fault injection.

The firmware's driver (firmware/src/app/mmc_sd.c, ALIENTEK MMC_SD.c on SSP0, CS = P0.16) uses CMD0,
CMD8, CMD55/ACMD41, CMD1, CMD58, CMD59, CMD16, CMD9 (presence check), CMD17 and CMD24.
The card image is a plain file (raw dump of a card: MBR + FAT partition), read and written
sector by sector, so a real card dump (dd / Win32DiskImager) also works.
"""
import os
import random
import struct

SECTOR = 512

# fault modes for the card itself (protocol level)
FAULTS = {
    'ok': 'working card',
    'dead': 'card inserted but never answers (MISO stuck high)',
    'stuck_low': 'card holds MISO low (shorted / crashed controller)',
    'read_error': 'every block read returns an error token',
    'write_error': 'every block write is rejected (write error response)',
    'write_busy': 'card stays busy after a write (never finishes programming)',
    'flaky': '1 in 20 block reads/writes fail',
}


class SdCard:
    def __init__(self, path=None, log=None):
        self.path = path
        self.log = log or (lambda s: None)
        self.inserted = False
        self.fault = 'ok'
        self.f = None
        self.nsect = 0
        self.reset()
        self.stats = {'cmd': 0, 'read': 0, 'write': 0, 'errors': 0, 'init': 0}
        self.last_cmd = None

    # ------------------------------------------------------------------ media
    def insert(self, path=None):
        if path:
            self.path = path
        if not self.path:
            raise ValueError('no image path')
        if not os.path.exists(self.path):
            make_fat16_image(self.path)
        self.f = open(self.path, 'r+b')
        self.f.seek(0, 2)
        self.nsect = self.f.tell() // SECTOR
        self.inserted = True
        self.reset()
        self.log('SD: card inserted (%s, %d MB)' % (os.path.basename(self.path), self.nsect // 2048))

    def eject(self):
        if self.f:
            self.f.close()
        self.f = None
        self.inserted = False
        self.reset()
        self.log('SD: card ejected')

    def reset(self):
        self.out = []           # bytes queued on MISO
        self.cmdbuf = []
        self.idle = True        # in idle state until ACMD41 completes
        self.acmd = False
        self.acmd41_count = 0
        self.state = 'cmd'      # cmd | wtoken | wdata
        self.wbuf = bytearray()
        self.waddr = 0
        self.hc = True          # SDHC: block addressing
        self.busy = 0

    def read_sector(self, n):
        if n >= self.nsect:
            return None
        self.f.seek(n * SECTOR)
        return self.f.read(SECTOR)

    def write_sector(self, n, data):
        if n >= self.nsect:
            return False
        self.f.seek(n * SECTOR)
        self.f.write(data)
        self.f.flush()
        return True

    # ------------------------------------------------------------------ SPI
    def exchange(self, mosi, cs_low):
        """One SPI byte. Returns MISO."""
        if not self.inserted:
            return 0xFF
        if self.fault == 'dead':
            return 0xFF
        if self.fault == 'stuck_low':
            return 0x00
        if not cs_low:
            return 0xFF
        if self.out:
            miso = self.out.pop(0)
        elif self.busy:
            miso = 0x00
            if self.fault != 'write_busy':
                self.busy -= 1
        else:
            miso = 0xFF
        self._input(mosi)
        return miso

    def _input(self, b):
        if self.state == 'wtoken':
            if b == 0xFE:
                self.state = 'wdata'
                self.wbuf = bytearray()
            return
        if self.state == 'wdata':
            self.wbuf.append(b)
            if len(self.wbuf) == SECTOR + 2:
                self.state = 'cmd'
                self._finish_write()
            return
        if not self.cmdbuf:
            if (b & 0xC0) != 0x40:
                return
        self.cmdbuf.append(b)
        if len(self.cmdbuf) == 6:
            cmd = self.cmdbuf[0] & 0x3F
            arg = struct.unpack('>I', bytes(self.cmdbuf[1:5]))[0]
            self.cmdbuf = []
            self._command(cmd, arg)

    def _r1(self):
        return 0x01 if self.idle else 0x00

    def _queue(self, *data):
        self.out = [0xFF] + list(data)      # NCR = 1 byte

    def _command(self, cmd, arg):
        self.stats['cmd'] += 1
        acmd = self.acmd
        self.acmd = False
        self.last_cmd = ('ACMD%d' if acmd else 'CMD%d') % cmd
        if cmd == 0:
            self.reset()
            self.stats['init'] += 1
            self._queue(0x01)
        elif cmd == 8:
            self._queue(self._r1(), 0x00, 0x00, 0x01, arg & 0xFF)
        elif cmd == 55:
            self.acmd = True
            self._queue(self._r1())
        elif cmd == 41 and acmd:
            self.acmd41_count += 1
            if self.acmd41_count >= 3:
                self.idle = False
            self._queue(self._r1())
        elif cmd == 1:
            self.idle = False
            self._queue(0x00)
        elif cmd == 58:
            ocr = 0x80FF8000 | (0x40000000 if self.hc else 0)
            self._queue(self._r1(), *struct.pack('>I', ocr))
        elif cmd in (59, 16, 12, 13):
            self._queue(self._r1()) if cmd != 13 else self._queue(self._r1(), 0x00)
        elif cmd == 9 or cmd == 10:
            if self.idle:
                self._queue(0x05)            # not initialised: illegal command
                return
            reg = self._csd() if cmd == 9 else b'\x03SDEMU-SD\x10\x00\x00\x00\x01\x01\x23\x00'
            reg = reg[:16]
            self._queue(0x00, 0xFF, 0xFE, *reg, 0xFF, 0xFF)
        elif cmd == 17:
            if self.idle:
                self._queue(0x05)
                return
            sec = arg if self.hc else arg // SECTOR
            data = self.read_sector(sec)
            self.stats['read'] += 1
            if data is None:
                self._queue(0x40)            # address error
                return
            if self.fault == 'read_error' or (self.fault == 'flaky' and random.random() < 0.05):
                self.stats['errors'] += 1
                self._queue(0x00, 0xFF, 0xFF, 0x01)   # data error token
                return
            self._queue(0x00, 0xFF, 0xFF, 0xFE, *data, 0xFF, 0xFF)
        elif cmd == 24:
            if self.idle:
                self._queue(0x05)
                return
            self.waddr = arg if self.hc else arg // SECTOR
            self.state = 'wtoken'
            self._queue(0x00)
        else:
            self._queue(0x04 | (0x01 if self.idle else 0))    # illegal command

    def _finish_write(self):
        self.stats['write'] += 1
        data = bytes(self.wbuf[:SECTOR])
        if self.fault == 'write_error' or (self.fault == 'flaky' and random.random() < 0.05):
            self.stats['errors'] += 1
            self.out = [0x0D]                # data rejected, write error
            return
        ok = self.write_sector(self.waddr, data)
        self.out = [0x05 if ok else 0x0D]
        self.busy = 20                      # programming time (bytes of 0x00)

    def _csd(self):
        # CSD v2 (SDHC): C_SIZE in 512 KB units
        c_size = max(1, self.nsect // 1024) - 1
        csd = bytearray(16)
        csd[0] = 0x40
        csd[1] = 0x0E
        csd[3] = 0x32
        csd[4] = 0x5B
        csd[5] = 0x59
        csd[7] = (c_size >> 16) & 0x3F
        csd[8] = (c_size >> 8) & 0xFF
        csd[9] = c_size & 0xFF
        csd[10] = 0x7F
        csd[11] = 0x80
        csd[12] = 0x0A
        csd[13] = 0x40
        csd[15] = 0x01
        return bytes(csd)


# ====================================================================== FAT16 formatter
def make_fat16_image(path, size_mb=64, label=b'ME3000SP   '):
    total = size_mb * 2048
    start = 2048                    # partition start (1 MB aligned)
    psize = total - start
    spc = 4                         # 2 KB clusters
    rsvd = 4
    nfats = 2
    root_ent = 512
    root_secs = root_ent * 32 // SECTOR
    fatsz = 1
    while True:
        data = psize - rsvd - nfats * fatsz - root_secs
        clusters = data // spc
        need = (clusters + 2) * 2
        nf = (need + SECTOR - 1) // SECTOR
        if nf <= fatsz:
            break
        fatsz = nf
    if not (4085 <= clusters < 65525):
        raise ValueError('size not suitable for FAT16')
    with open(path, 'wb') as f:
        f.seek(total * SECTOR - 1)          # the full size, zeros: one byte at the end (truncate writes
        f.write(b'\0')                      # all the zeros on Windows, about 30 times slower; same file)
        mbr = bytearray(SECTOR)
        # one partition, type 0x06 (FAT16 > 32 MB), LBA
        entry = struct.pack('<B3sB3sII', 0x00, b'\xfe\xff\xff', 0x06, b'\xfe\xff\xff', start, psize)
        mbr[446:446 + 16] = entry
        mbr[510:512] = b'\x55\xaa'
        f.seek(0)
        f.write(mbr)
        bs = bytearray(SECTOR)
        bs[0:3] = b'\xeb\x3c\x90'
        bs[3:11] = b'MSDOS5.0'
        struct.pack_into('<HBHBHHBHHHII', bs, 11, SECTOR, spc, rsvd, nfats, root_ent, 0, 0xF8, fatsz,
                         63, 255, start, psize)
        struct.pack_into('<BBBI11s8s', bs, 36, 0x80, 0, 0x29, random.getrandbits(32), label, b'FAT16   ')
        bs[510:512] = b'\x55\xaa'
        f.seek(start * SECTOR)
        f.write(bs)
        for i in range(nfats):
            f.seek((start + rsvd + i * fatsz) * SECTOR)
            f.write(struct.pack('<HH', 0xFFF8, 0xFFFF))
        # volume label entry in the root directory
        f.seek((start + rsvd + nfats * fatsz) * SECTOR)
        f.write(label + bytes([0x08]) + bytes(20))


# ====================================================================== FAT reader (host side)
class FatVolume:
    """Minimal read-only FAT12/16/32 reader for listing and extracting files from an image."""

    def __init__(self, path):
        self.f = open(path, 'rb')
        self.base = 0
        bs = self._sec(0)
        if bs[510:512] != b'\x55\xaa':
            raise ValueError('no boot signature in sector 0')
        if not (bs[0] in (0xEB, 0xE9)) or bs[54:57] != b'FAT' and bs[82:85] != b'FAT':
            # MBR: first partition
            lba = struct.unpack_from('<I', bs, 446 + 8)[0]
            self.base = lba
            bs = self._sec(0)
            if bs[510:512] != b'\x55\xaa':
                raise ValueError('partition has no boot signature')
        (self.bps, self.spc, self.rsvd, self.nfats, self.root_ent, tot16, _, fatsz16) = \
            struct.unpack_from('<HBHBHHBH', bs, 11)
        tot32 = struct.unpack_from('<I', bs, 32)[0]
        fatsz32 = struct.unpack_from('<I', bs, 36)[0]
        if self.bps != SECTOR or self.spc == 0 or self.nfats == 0:
            raise ValueError('bad BPB (bytes/sector %d, sectors/cluster %d)' % (self.bps, self.spc))
        self.fatsz = fatsz16 or fatsz32
        self.tot = tot16 or tot32
        self.root_secs = (self.root_ent * 32 + SECTOR - 1) // SECTOR
        self.fat_start = self.rsvd
        self.root_start = self.rsvd + self.nfats * self.fatsz
        self.data_start = self.root_start + self.root_secs
        self.clusters = (self.tot - self.data_start) // self.spc
        if self.clusters < 4085:
            self.type = 12
        elif self.clusters < 65525:
            self.type = 16
        else:
            self.type = 32
            self.root_clust = struct.unpack_from('<I', bs, 44)[0]

    def close(self):
        self.f.close()

    def _sec(self, n, count=1):
        self.f.seek((self.base + n) * SECTOR)
        return self.f.read(SECTOR * count)

    def fat_entry(self, c):
        if self.type == 16:
            off = c * 2
            s = self._sec(self.fat_start + off // SECTOR)
            return struct.unpack_from('<H', s, off % SECTOR)[0]
        if self.type == 32:
            off = c * 4
            s = self._sec(self.fat_start + off // SECTOR)
            return struct.unpack_from('<I', s, off % SECTOR)[0] & 0x0FFFFFFF
        off = c + c // 2
        s = self._sec(self.fat_start + off // SECTOR, 2)
        v = struct.unpack_from('<H', s, off % SECTOR)[0]
        return (v >> 4) if c & 1 else (v & 0xFFF)

    def eoc(self, v):
        return v >= {12: 0xFF8, 16: 0xFFF8, 32: 0x0FFFFFF8}[self.type]

    def chain(self, c, limit=1 << 20):
        seen = set()
        out = []
        while 2 <= c < self.clusters + 2 and len(out) < limit:
            if c in seen:
                raise ValueError('cluster chain loops at cluster %d' % c)
            seen.add(c)
            out.append(c)
            c = self.fat_entry(c)
            if self.eoc(c):
                break
        return out

    def _cluster_data(self, c):
        return self._sec(self.data_start + (c - 2) * self.spc, self.spc)

    def _dir_bytes(self, clust):
        if clust == 0 and self.type != 32:
            return self._sec(self.root_start, self.root_secs)
        if clust == 0:
            clust = self.root_clust
        return b''.join(self._cluster_data(c) for c in self.chain(clust))

    def listdir(self, clust=0):
        data = self._dir_bytes(clust)
        out = []
        lfn = {}
        for i in range(0, len(data), 32):
            e = data[i:i + 32]
            if e[0] == 0:
                break
            if e[0] == 0xE5:
                lfn = {}
                continue
            attr = e[11]
            if attr == 0x0F:
                seq = e[0] & 0x1F
                part = (e[1:11] + e[14:26] + e[28:32]).decode('utf-16-le', 'replace')
                lfn[seq] = part.split('\x00')[0].replace('￿', '')
                continue
            if attr & 0x08:
                lfn = {}
                continue
            if lfn:
                name = ''.join(lfn[k] for k in sorted(lfn))
            else:
                base = e[0:8].decode('ascii', 'replace').rstrip()
                ext = e[8:11].decode('ascii', 'replace').rstrip()
                name = base + ('.' + ext if ext else '')
            lfn = {}
            if name in ('.', '..'):
                continue
            clust = struct.unpack_from('<H', e, 26)[0] | (struct.unpack_from('<H', e, 20)[0] << 16)
            size = struct.unpack_from('<I', e, 28)[0]
            out.append({'name': name, 'dir': bool(attr & 0x10), 'clust': clust, 'size': size,
                        'entry_off': i})
        return out

    def walk(self, clust=0, prefix='/'):
        for e in self.listdir(clust):
            yield prefix + e['name'], e
            if e['dir']:
                yield from self.walk(e['clust'], prefix + e['name'] + '/')

    def read_file(self, e):
        data = b''.join(self._cluster_data(c) for c in self.chain(e['clust']))
        return data[:e['size']]


# ====================================================================== corruption
CORRUPTIONS = {
    'blank': 'erase the whole card to 0x00 (no partition, no file system)',
    'garbage_boot': 'overwrite the MBR and the FAT boot sector with random bytes',
    'garbage_fat': 'fill both FAT copies with random bytes',
    'garbage_all': 'random bytes over the first 4 MB (MBR, FATs, root, first files)',
    'loop_chain': 'make every file/directory cluster chain loop back to its first cluster',
    'huge_size': 'set every file size to 0xFFFFFF00 (4 GB)',
}


def corrupt_image(path, mode):
    size = os.path.getsize(path)
    rnd = random.Random(1234)
    if mode == 'blank':
        with open(path, 'r+b') as f:
            for off in range(0, size, 1 << 20):
                f.seek(off)
                f.write(bytes(min(1 << 20, size - off)))
        return
    if mode == 'garbage_all':
        with open(path, 'r+b') as f:
            f.seek(0)
            f.write(bytes(rnd.getrandbits(8) for _ in range(min(size, 4 << 20))))
        return
    v = FatVolume(path)
    base = v.base
    entries = list(v.walk())
    v.close()
    with open(path, 'r+b') as f:
        if mode == 'garbage_boot':
            f.seek(0)
            f.write(bytes(rnd.getrandbits(8) for _ in range(SECTOR)))
            f.seek(base * SECTOR)
            f.write(bytes(rnd.getrandbits(8) for _ in range(SECTOR)))
        elif mode == 'garbage_fat':
            f.seek((base + v.fat_start) * SECTOR)
            f.write(bytes(rnd.getrandbits(8) for _ in range(v.nfats * v.fatsz * SECTOR)))
        elif mode == 'loop_chain':
            for name, e in entries:
                c = e['clust']
                if c < 2 or v.type != 16:
                    continue
                for k in range(v.nfats):
                    f.seek((base + v.fat_start + k * v.fatsz) * SECTOR + c * 2)
                    f.write(struct.pack('<H', c))
        elif mode == 'huge_size':
            # rewrite the size field of every file entry (root and subdirectories)
            v = FatVolume(path)
            for name, e in entries:
                if e['dir']:
                    continue
                parent = name.rsplit('/', 1)[0]
                pclust = 0
                for pn, pe in entries:
                    if pn == parent and pe['dir']:
                        pclust = pe['clust']
                off = e['entry_off']
                if pclust == 0:
                    sec = v.root_start + off // SECTOR
                else:
                    chain = v.chain(pclust)
                    cbytes = v.spc * SECTOR
                    sec = v.data_start + (chain[off // cbytes] - 2) * v.spc + (off % cbytes) // SECTOR
                f.seek((base + sec) * SECTOR + off % SECTOR + 28)
                f.write(struct.pack('<I', 0xFFFFFF00))
            v.close()
        else:
            raise ValueError(mode)


# ====================================================================== update card
def make_update_card(path, files):
    """New FAT16 card image with /ES3000firmware (long name) and 8.3 files in it: {name: bytes}."""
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
            c = alloc(len(data)) if data else 0             # an empty file has no cluster
            b, _, x = name.upper().partition(".")
            d[64 + 32 * i:96 + 32 * i] = entry((b.ljust(8) + x.ljust(3)).encode(), 0x20, c, len(data), 0x10)
            if data:
                at(data0 + (c - 2) * spc)
                f.write(data)
        at(data0 + (dclus - 2) * spc)
        f.write(d)
        for k in range(nfats):
            at(fat0 + k * fatsz)
            f.write(fat)


def arm_hex(image, base=0x18000):
    """the Intel hex form (ARM.hex) of an application image, as firmware/tools/bin2hex.py writes it"""
    def record(typ, addr, data):
        b = bytes([len(data), addr >> 8 & 0xFF, addr & 0xFF, typ]) + data
        return b':' + (b + bytes([-sum(b) & 0xFF])).hex().upper().encode()
    out, upper = [], None
    for off in range(0, len(image), 16):
        if (base + off) >> 16 != upper:
            upper = (base + off) >> 16
            out.append(record(4, 0, struct.pack('>H', upper)))
        out.append(record(0, (base + off) & 0xFFFF, image[off:off + 16]))
    out.append(record(5, 0, image[7:3:-1]))
    out.append(b':00000001FF')
    return b'\r\n'.join(out) + b'\r\n'
