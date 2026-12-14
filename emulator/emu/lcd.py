# SPDX-License-Identifier: 0BSD
"""ST7586S-style grey-scale LCD controller as driven by the firmware (lcd.c in the RE tree).

Commands: 0x2A column range (4 data bytes, 3-pixel units), 0x2B row range (4 bytes), 0x2C memory
write; every data byte then holds 3 pixels (bits 7:6, 4:3, 1:0). The visible area is 80 column
units (240 px) starting at g_lcdColOffset, rows 0..159.
"""

COLS = 128      # controller column addresses (3 px each)
ROWS = 160


class Lcd:
    def __init__(self):
        self.ram = bytearray(COLS * ROWS)
        self.cmd = None
        self.args = []
        self.c0, self.c1 = 0, COLS - 1
        self.r0, self.r1 = 0, ROWS - 1
        self.col = 0
        self.row = 0
        self.writing = False
        self.on = False
        self.inverse = False
        self.mono = False
        self.dirty = True
        self.version = 0
        self.cmd_count = 0
        self.data_count = 0

    def write_cmd(self, c):
        self.cmd_count += 1
        self.cmd = c
        self.args = []
        self.writing = False
        if c == 0x2C:
            self.writing = True
            self.col = self.c0
            self.row = self.r0
        elif c == 0x29:
            self.on = True
            self._touch()
        elif c == 0x28:
            self.on = False
            self._touch()
        elif c == 0x21:
            self.inverse = True
            self._touch()
        elif c == 0x20:
            self.inverse = False
            self._touch()
        elif c == 0x39:
            self.mono = True
        elif c == 0x38:
            self.mono = False
        elif c == 0x01:
            self.on = False

    def _touch(self):
        self.dirty = True
        self.version += 1

    def write_data(self, d):
        self.data_count += 1
        if self.writing:
            if 0 <= self.row < ROWS and 0 <= self.col < COLS:
                i = self.row * COLS + self.col
                if self.ram[i] != d:
                    self.ram[i] = d
                    self.dirty = True
                    self.version += 1
            self.col += 1
            if self.col == self.c1 + 1 or self.col >= COLS:
                self.col = self.c0
                self.row += 1
                if self.row > self.r1:
                    self.row = self.r0
            return
        self.args.append(d)
        a = self.args
        if self.cmd == 0x2A and len(a) == 4:
            self.c0 = (a[0] << 8) | a[1]
            self.c1 = (a[2] << 8) | a[3]
        elif self.cmd == 0x2B and len(a) == 4:
            self.r0 = (a[0] << 8) | a[1]
            self.r1 = (a[2] << 8) | a[3]

    def pixels(self, col_offset):
        """Return rows of 240 pixel levels (0..3) for the visible window."""
        out = []
        ram = self.ram
        for y in range(ROWS):
            base = y * COLS
            row = []
            for x in range(80):
                c = col_offset + x
                b = ram[base + c] if c < COLS else 0
                row.append((b >> 6) & 3)
                row.append((b >> 3) & 3)
                row.append(b & 3)
            out.append(row)
        return out

    def save_png(self, path, col_offset, scale=3):
        import struct
        import zlib
        rows = self.pixels(col_offset)
        pal = [(0xB8, 0xD8, 0x9C), (0x7A, 0x96, 0x68), (0x46, 0x5A, 0x3C), (0x16, 0x20, 0x14)]
        w, h = 240 * scale, ROWS * scale
        raw = bytearray()
        for y in range(h):
            raw.append(0)
            src = rows[y // scale]
            for x in range(w):
                raw.extend(pal[src[x // scale]])

        def chunk(t, d):
            c = struct.pack('>I', len(d)) + t + d
            return c + struct.pack('>I', zlib.crc32(t + d) & 0xFFFFFFFF)
        png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
        png += chunk(b'IDAT', zlib.compress(bytes(raw), 6)) + chunk(b'IEND', b'')
        with open(path, 'wb') as f:
            f.write(png)

    def ascii_art(self, col_offset, step=2):
        rows = self.pixels(col_offset)
        lines = []
        for y in range(0, ROWS, step * 2):
            lines.append(''.join('#' if rows[y][x] or (y + 1 < ROWS and rows[y + 1][x]) else ' '
                                 for x in range(0, 240, step)))
        return '\n'.join(lines)
