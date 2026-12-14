# SPDX-License-Identifier: 0BSD
"""Call graph from out/instructions.tsv (BL / B.W to function entries).

usage:
  python tools/initial_decompilation/calls.py callers <name|0xaddr>      who calls it
  python tools/initial_decompilation/calls.py callees <name|0xaddr>      what it calls
  python tools/initial_decompilation/calls.py range <0xlo> <0xhi>        functions in an address range, size, #callers, #callees
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import csv
import re
import sys
from collections import defaultdict

import me3k

TARGET = re.compile(r"0x([0-9a-f]+)")


def load():
    syms, _ = me3k.load_symbols()
    funcs = {}            # entry -> name
    with open(me3k.RE / "out" / "functions.csv", newline="") as f:
        for row in csv.DictReader(f):
            funcs[int(row["entry"], 16)] = (row["name"], int(row["size"]))
    callers, callees = defaultdict(set), defaultdict(set)
    name_at = {e: n for e, (n, _) in funcs.items()}
    entry_of = {n: e for e, n in name_at.items()}
    with open(me3k.RE / "out" / "instructions.tsv", newline="") as f:
        for row in csv.DictReader(f, delimiter="\t"):
            mn = row["mnemonic"].lower()
            if mn not in ("bl", "b.w", "blx"):
                continue
            m = TARGET.search(row["operands"])
            if not m:
                continue
            t = int(m.group(1), 16)
            if t not in name_at or not row["function"]:
                continue
            src = row["function"]
            if mn == "b.w" and name_at[t] == src:
                continue
            callers[name_at[t]].add(src)
            callees[src].add(name_at[t])
    return funcs, name_at, entry_of, callers, callees


def resolve(x, name_at, entry_of):
    if x.lower().startswith("0x"):
        return name_at.get(int(x, 16), x)
    return x


def main():
    funcs, name_at, entry_of, callers, callees = load()
    cmd = sys.argv[1]
    if cmd in ("callers", "callees"):
        n = resolve(sys.argv[2], name_at, entry_of)
        graph = callers if cmd == "callers" else callees
        for c in sorted(graph.get(n, ()), key=lambda s: entry_of.get(s, 0)):
            print(f"0x{entry_of.get(c, 0):05X} {c}")
        print(f"{len(graph.get(n, ()))} {cmd} of {n}")
    elif cmd == "range":
        lo, hi = int(sys.argv[2], 16), int(sys.argv[3], 16)
        for e in sorted(a for a in funcs if lo <= a < hi):
            n, size = funcs[e]
            print(f"0x{e:05X} {size:5}  callers={len(callers.get(n, ())):3} callees={len(callees.get(n, ())):3}  {n}")


if __name__ == "__main__":
    main()
