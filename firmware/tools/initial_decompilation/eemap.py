# SPDX-License-Identifier: 0BSD
"""EEPROM map: every Eeprom_Read / Eeprom_Write call grouped by EEPROM address.

For each address: length, the RAM buffer(s), the reading and writing functions, and the UI texts
near the writers (texts loaded by the writer's callers up to --up levels, and by the menu screens
that install those callers as key handlers). Addresses >= 0x4000 are the backup copies
(primary + 0x4000) and are folded into the primary row ("mirror").

usage: python tools/initial_decompilation/eemap.py [--up N] [--tsv out.tsv] [--lo 0x0 --hi 0x8000]
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import argparse
import re
from collections import defaultdict

import calls
import me3k
import menumap
from callargs import fmt


def collect(fw, sym, rows, target):
    byfn = defaultdict(list)
    for r in rows:
        byfn[r.function or f"?{r.addr:X}"].append(r)
    out = []
    for fn, ins in byfn.items():
        caller = sym.code_name(ins[0].addr) or fn
        if not any(i.mnemonic == "bl" and i.operands == f"0x{target:08x}" for i in ins):
            continue

        def hook(i, tgt, args, caller=caller):
            if tgt == target:
                out.append((caller, args["r0"], args["r1"], args["r2"]))
        menumap.scan(fw, sym, ins, 0, 1, 0, [], 0, 0, on_call=hook)
    return out, byfn


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--up", type=int, default=3)
    ap.add_argument("--tsv")
    ap.add_argument("--md", help="write a Markdown table")
    ap.add_argument("--lo", type=lambda s: int(s, 0), default=0)
    ap.add_argument("--hi", type=lambda s: int(s, 0), default=0x8000)
    a = ap.parse_args()
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    sym = me3k.Symbolizer(syms)
    rows = me3k.ghidra_insns()
    reads, byfn = collect(fw, sym, rows, syms["Eeprom_Read"].addr)
    writes, _ = collect(fw, sym, rows, syms["Eeprom_Write"].addr)
    _, name_at, entry_of, callers, _ = calls.load()

    # handler entry -> installing screens (menu)
    by_entry = {ins[0].addr: (name, ins) for name, ins in byfn.items()}
    installed_by = defaultdict(set)
    for e, (name, ins) in by_entry.items():
        for _, t in menumap.scan(fw, sym, ins, syms["g_menu"].addr, 20, 64, ["ok", "back", "up", "down", "text"], 0, 0):
            m = re.match(r"\[.*\]\.(ok|back|up|down) = (\S+)$", t)
            if m and m.group(2) in syms:
                installed_by[m.group(2)].add(sym.code_name(e) or name)
    text_cache = {}

    def texts_of(fn):
        if fn not in text_cache:
            e = entry_of.get(fn) or (syms[fn].addr if fn in syms else None)
            ins = by_entry.get(e, (None, []))[1]
            text_cache[fn] = menumap.texts(fw, ins)
        return text_cache[fn]

    def context(fn):
        seen, frontier, found = {fn}, [fn], []
        for _ in range(a.up + 1):
            nxt = []
            for f in frontier:
                for t in texts_of(f):
                    if t not in found:
                        found.append(t)
                for s in installed_by.get(f, ()):
                    for t in texts_of(s)[:2]:
                        if t not in found:
                            found.append(t)
                for c in callers.get(f, ()):
                    if c not in seen:
                        seen.add(c)
                        nxt.append(c)
            frontier = nxt
        return found

    RAM = (0x10000000, 0x20090000)

    def store_targets(fn):
        e = entry_of.get(fn) or (syms[fn].addr if fn in syms else None)
        ins = by_entry.get(e, (None, []))[1]
        out = []
        for _, t in menumap.scan(fw, sym, ins, 0, 1, 0, [], RAM[0], RAM[1]):
            n = t.split(" = ", 1)[0]
            if n not in out and not n.startswith(("g_menu", "g_numEdit", "g_nav")):
                out.append(n)
        return out

    table = defaultdict(lambda: {"len": set(), "buf": set(), "rd": set(), "wr": set(), "mirror": False})
    for kind, lst in (("rd", reads), ("wr", writes)):
        for caller, buf, ee, ln in lst:
            if not ee.is_const():
                key = f"({menumap.expr(ee)})"
            else:
                v = ee.c()
                if not (a.lo <= v % 0x4000 < a.hi) and not (a.lo <= v < a.hi):
                    continue
                if 0x4000 <= v < 0x8000 and v != 0x7FFE:
                    table[v - 0x4000]["mirror"] = True
                    continue
                key = v
            row = table[key]
            row["len"].add(fmt(fw, sym, ln))
            b = fmt(fw, sym, buf)
            if not buf.is_const():
                tg = store_targets(caller)
                b = f"{b}->{'/'.join(tg[:2])}" if tg else b
            row["buf"].add(b)
            row[kind].add(caller)
    keys = sorted(table, key=lambda k: (isinstance(k, str), k if isinstance(k, int) else 0, str(k)))
    out = []
    for k in keys:
        r = table[k]
        ctx = []
        for w in sorted(r["wr"]):
            for t in context(w):
                if t not in ctx:
                    ctx.append(t)
        addr = f"0x{k:04X}" if isinstance(k, int) else k
        line = (addr, "/".join(sorted(r["len"])), " ".join(sorted(r["buf"])), "m" if r["mirror"] else "",
                ",".join(sorted(r["rd"])), ",".join(sorted(r["wr"])), " | ".join(ctx[:5]))
        out.append(line)
        print(f"{line[0]:<10} len={line[1]:<5} {line[3]:1} buf={line[2]:<34} rd={line[4][:28]:<28} wr={line[5][:28]:<28} {line[6][:120]}")
    if a.md:
        with open(a.md, "w", encoding="utf-8", newline="\n") as f:
            f.write("| EEPROM | len | RAM buffer | mirror | read by | written by | UI texts near the writer |\n")
            f.write("|---|---|---|---|---|---|---|\n")
            for line in out:
                cells = [c.replace("|", "/") for c in line[:6]] + [line[6].replace("|", "/")]
                f.write("| " + " | ".join(cells) + " |\n")
    if a.tsv:
        with open(a.tsv, "w", encoding="utf-8", newline="\n") as f:
            f.write("ee\tlen\tbuf\tmirror\treaders\twriters\ttexts\n")
            for line in out:
                f.write("\t".join(line) + "\n")


if __name__ == "__main__":
    main()
