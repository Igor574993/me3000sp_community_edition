# SPDX-License-Identifier: 0BSD
"""Arguments of every call to a function, firmware-wide (register tracker from menumap.py).

Each argument prints as a symbol/constant when it is known at the BL (pool word, immediate,
address arithmetic), else as an expression ('[g_x]' = value loaded from g_x, '?r5' = unknown).
Typical use: EEPROM maps (buffer, EEPROM address, length), parameter tables, who passes what.

usage: python tools/initial_decompilation/callargs.py <fn|0xaddr> [--args N] [--names a,b,c] [--sort ARG] [--tsv out.tsv]
  --names   labels for r0..r3 (default a0,a1,a2,a3)
  --sort    sort rows by this argument when it is a constant (e.g. --sort a1)
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import argparse
from collections import defaultdict

import me3k
import menumap


def fmt(fw, sym, v):
    if v.is_const():
        w = v.c() & 0xFFFFFFFF
        if w & 1 and sym.code_name(w):
            return sym.code_name(w)
        if w > 0xFFFF:
            return sym.describe(fw, w)
        return f"0x{w:X}" if w > 9 else str(w)
    return menumap.expr(v)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("fn")
    ap.add_argument("--args", type=int, default=3)
    ap.add_argument("--names", default="a0,a1,a2,a3")
    ap.add_argument("--sort")
    ap.add_argument("--tsv")
    a = ap.parse_args()
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    sym = me3k.Symbolizer(syms)
    rows = me3k.ghidra_insns()
    name, target = me3k.resolve_function(a.fn, syms)
    names = a.names.split(",")
    regs = ["r0", "r1", "r2", "r3"][:a.args]

    byfn = defaultdict(list)
    for r in rows:
        byfn[r.function or f"?{r.addr:X}"].append(r)
    found = []
    for fn, ins in byfn.items():
        caller = sym.code_name(ins[0].addr) or fn

        def hook(i, tgt, args, caller=caller):
            if tgt == target:
                found.append((caller, i.addr, [args[r] for r in regs]))
        if any(i.mnemonic == "bl" and i.operands == f"0x{target:08x}" for i in ins):
            menumap.scan(fw, sym, ins, 0, 1, 0, [], 0, 0, on_call=hook)
    if a.sort and a.sort in names:
        k = names.index(a.sort)
        found.sort(key=lambda f: (not f[2][k].is_const(), f[2][k].c() if f[2][k].is_const() else 0))
    print(f"{len(found)} calls to {name}")
    lines = []
    for caller, addr, args in found:
        vals = [fmt(fw, sym, v) for v in args]
        lines.append((caller, addr, vals))
        print(f"  {caller:<26} 0x{addr:05X}  " + "  ".join(f"{n}={v}" for n, v in zip(names, vals)))
    if a.tsv:
        with open(a.tsv, "w", encoding="utf-8", newline="\n") as f:
            f.write("caller\taddr\t" + "\t".join(names[:len(regs)]) + "\n")
            for caller, addr, vals in lines:
                f.write(f"{caller}\t0x{addr:05X}\t" + "\t".join(vals) + "\n")


if __name__ == "__main__":
    main()
