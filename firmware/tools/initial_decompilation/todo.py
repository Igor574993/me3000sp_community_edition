# SPDX-License-Identifier: 0BSD
"""List functions not yet matched (from out/functions.csv minus MATCH lines in build/verify_report.txt).

usage: python tools/initial_decompilation/todo.py [--min N] [--max N] [--sort size|addr] [--range lo-hi] [-n N] [--stats]
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import csv
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))   # firmware/


def matched():
    done = set()
    p = os.path.join(ROOT, "build", "verify_report.txt")
    if os.path.exists(p):
        for line in open(p, encoding="utf-8", errors="replace"):
            m = re.match(r"(MATCH|NEAR|SAME|UNLINKED|LIB|INSIDE)\s+\S+\s+0x([0-9A-Fa-f]+)", line)
            if m:
                done.add(int(m.group(2), 16))
    return done


def main():
    a = sys.argv[1:]
    def opt(name, default=None):
        if name in a:
            i = a.index(name)
            return a[i + 1]
        return default
    lo_sz = int(opt("--min", "0"))
    hi_sz = int(opt("--max", "1000000"))
    sort = opt("--sort", "size")
    n = int(opt("-n", "40"))
    rng = opt("--range")
    done = matched()
    rows = []
    total = dsz = 0
    for r in csv.DictReader(open(os.path.join(ROOT, "out", "functions.csv"))):
        e = int(r["entry"], 16)
        sz = int(r["size"])
        total += sz
        if e in done:
            dsz += sz
            continue
        if not (lo_sz <= sz <= hi_sz):
            continue
        if rng:
            lo, hi = (int(x, 16) for x in rng.split("-"))
            if not (lo <= e < hi):
                continue
        rows.append((e, r["name"], sz))
    if "--stats" in a:
        print(f"done {len(done)} fns; todo {len(rows)} fns in filter; ghidra total {total} B, matched {dsz} B")
        return
    rows.sort(key=(lambda x: x[2]) if sort == "size" else (lambda x: x[0]))
    for e, name, sz in rows[:n]:
        print(f"0x{e:05X} {sz:6d} {name}")
    print(f"({len(rows)} functions, {sum(r[2] for r in rows)} bytes)")


if __name__ == "__main__":
    main()
