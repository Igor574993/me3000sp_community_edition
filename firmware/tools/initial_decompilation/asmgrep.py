# SPDX-License-Identifier: 0BSD
"""Search the original firmware for an instruction sequence.

The pattern is a ';'-separated list of regexes, one per consecutive instruction, matched against
"mnemonic operands" as in out/instructions.tsv (Ghidra syntax, e.g. "bic r1,r0,#0x8").
--src limits the hits to functions already defined in src/ (to find a matched example of a
code shape and read its C).

usage: python tools/initial_decompilation/asmgrep.py "<re1>; <re2>; ..." [--src] [--max N]
example: python tools/initial_decompilation/asmgrep.py "^ldrb r0,\\[r0,#0x5\\]; ^bic r1,r0; ^ldr r0; ^strb r1,\\[r0" --src
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import argparse
import re
from collections import Counter

import me3k

DEF = re.compile(r"^[A-Za-z_][\w \*]*?\b(\w+)\s*\([^;]*\)\s*$", re.M)


def src_functions():
    names = set()
    for p in (me3k.RE / "src").rglob("*.c"):
        for m in DEF.finditer(p.read_text(errors="replace")):
            names.add(m.group(1))
    return names


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("pattern")
    ap.add_argument("--src", action="store_true")
    ap.add_argument("--max", type=int, default=40)
    a = ap.parse_args()
    pats = [re.compile(p.strip()) for p in a.pattern.split(";") if p.strip()]
    rows = me3k.ghidra_insns()
    syms, _ = me3k.load_symbols()
    sym = me3k.Symbolizer(syms)
    names = src_functions() if a.src else None
    hits = []
    texts = [f"{r.mnemonic} {r.operands}" for r in rows]
    for i in range(len(rows) - len(pats) + 1):
        if all(p.search(texts[i + k]) for k, p in enumerate(pats)):
            fn = rows[i].function or "?"
            if names is not None and fn not in names:
                continue
            hits.append((fn, rows[i].addr))
    count = Counter(fn for fn, _ in hits)
    print(f"{len(hits)} hits in {len(count)} functions")
    for fn, addr in hits[:a.max]:
        entry = syms[fn].addr if fn in syms else None
        off = f"+0x{addr - entry:X}" if entry is not None else ""
        print(f"  0x{addr:05X}  {fn}{off}")


if __name__ == "__main__":
    main()
