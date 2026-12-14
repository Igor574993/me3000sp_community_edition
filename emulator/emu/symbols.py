# SPDX-License-Identifier: 0BSD
"""Optional symbol names for traces, read from the RE project's symbols.txt (read-only)."""
import bisect
import os
import re

DEFAULT = os.path.join(os.path.dirname(__file__), '..', '..', 'firmware', 'config', 'symbols.txt')


class Symbols:
    def __init__(self, path=None):
        self.code = []
        self.names = []
        self.by_name = {}
        path = path or DEFAULT
        if not os.path.exists(path):
            return
        rows = []
        with open(path, encoding='utf-8', errors='replace') as f:
            for line in f:
                m = re.match(r'\s*0x([0-9A-Fa-f]+)\s+(\S+)\s+(code|data)', line)
                if not m:
                    continue
                a = int(m.group(1), 16)
                self.by_name[m.group(2)] = a
                if m.group(3) == 'code':
                    rows.append((a, m.group(2)))
        rows.sort()
        self.code = [a for a, _ in rows]
        self.names = [n for _, n in rows]

    def name(self, addr):
        i = bisect.bisect_right(self.code, addr) - 1
        if i < 0:
            return '?'
        off = addr - self.code[i]
        return self.names[i] + ('+0x%X' % off if off else '')

    def addr(self, name):
        return self.by_name.get(name)
