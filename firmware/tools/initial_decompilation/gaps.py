# SPDX-License-Identifier: 0BSD
"""Image bytes not covered by a verified function (MATCH / NEAR / SAME / LIB lines of
build/verify_report.txt). For each gap: size, how many of its bytes Ghidra disassembled as
instructions (out/instructions.tsv) and the symbols inside - to find code that never became a
function, and to see what is data (tables, strings, RAM initial values, vectors).

usage: gaps.py [--min N] [--code]      --code: only gaps where Ghidra has instructions
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import csv
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import me3k


def main():
    av = sys.argv[1:]
    minsize = int(av[av.index('--min') + 1]) if '--min' in av else 16
    only_code = '--code' in av
    fw = me3k.firmware()
    base, end = me3k.FLASH_BASE, me3k.FLASH_BASE + len(fw)
    syms, starts = me3k.load_symbols()
    cov = bytearray(len(fw))
    for line in (me3k.RE / 'build' / 'verify_report.txt').read_text().splitlines():
        m = re.match(r'(MATCH|NEAR|SAME|LIB)\s+(\S+)\s+0x([0-9A-F]+)\s+(\d+) bytes', line)
        if not m:
            continue
        a, n = int(m.group(3), 16), int(m.group(4))
        if m.group(1) == 'SAME':                       # compiled size differs: take the original slot
            n = me3k.slot_end(a, starts, end) - a
        for i in range(a - base, min(a - base + n, len(fw))):
            cov[i] = 1
    code = bytearray(len(fw))
    with open(me3k.RE / 'out' / 'instructions.tsv', newline='') as f:
        for row in csv.reader(f, delimiter='\t'):
            try:
                a = int(row[0], 16)
            except (ValueError, IndexError):
                continue
            n = int(row[1]) if len(row) > 1 and row[1].isdigit() else 2
            for i in range(a - base, min(a - base + max(n, 2), len(fw))):
                if 0 <= i < len(fw):
                    code[i] = 1
    by_addr = sorted((s.addr, n) for n, s in syms.items() if base <= s.addr < end)
    gaps = []
    i = 0
    while i < len(fw):
        if cov[i]:
            i += 1
            continue
        j = i
        while j < len(fw) and not cov[j]:
            j += 1
        gaps.append((i, j))
        i = j
    total = sum(j - i for i, j in gaps)
    tcode = sum(sum(code[i:j]) for i, j in gaps)
    print('covered %d of %d bytes (%.2f%%); %d gaps, %d bytes, of which %d bytes are Ghidra instructions'
          % (len(fw) - total, len(fw), 100.0 * (len(fw) - total) / len(fw), len(gaps), total, tcode))
    for i, j in gaps:
        n = j - i
        c = sum(code[i:j])
        if n < minsize or (only_code and c < 8):
            continue
        if n <= 3 and not c:
            continue
        names = [nm for a, nm in by_addr if base + i <= a < base + j]
        blank = all(b in (0x00, 0xFF) for b in fw[i:j])
        print('0x%05X..0x%05X %6d bytes  code %5d  %s%s' % (base + i, base + j, n, c, 'padding ' if blank else '',
                                                           ', '.join(names[:4]) + (' ...(%d)' % len(names) if len(names) > 4 else '')))


if __name__ == '__main__':
    main()
