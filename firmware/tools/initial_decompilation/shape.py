# SPDX-License-Identifier: 0BSD
"""Structural diff: compiled function vs original, comparing mnemonics only (registers, offsets
and immediates ignored), aligned with difflib. Shows where instructions were added or removed,
which a byte diff hides once the layout shifts.

usage: python tools/initial_decompilation/shape.py <file.c> <function>
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import csv
import difflib
import sys
from pathlib import Path

import me3k


def norm(m):
    m = m.lower().replace(".w", "").replace(".n", "")
    return {"mov": "mov", "movs": "mov", "movw": "mov"}.get(m, m)


def main():
    src, fn = Path(sys.argv[1]), sys.argv[2]
    if not src.is_absolute():
        src = me3k.RE / src
    syms, starts = me3k.load_symbols()
    base = syms[fn].addr
    end = me3k.slot_end(base, starts, 0x7FFFFFFF)
    ok, msgs = me3k.compile_c(src, me3k.OBJ_DIR / "_shape.o")
    if not ok:
        print("\n".join(msgs))
        raise SystemExit(1)
    sec = me3k.read_object(me3k.OBJ_DIR / "_shape.o")[fn]
    mine = [(i.off, norm(i.mnemonic), i.text) for i in sec.insns if i.mnemonic not in ("DCD", "DCW", "DCB")]
    orig = []
    with open(me3k.RE / "out" / "instructions.tsv", newline="") as f:
        for row in csv.DictReader(f, delimiter="\t"):
            a = int(row["addr"], 16)
            if base <= a < end and row["function"] == fn:
                orig.append((a - base, norm(row["mnemonic"]), f"{row['mnemonic']} {row['operands']}"))
    sm = difflib.SequenceMatcher(a=[m for _, m, _ in mine], b=[m for _, m, _ in orig], autojunk=False)
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == "equal":
            continue
        print(f"--- {tag}: compiled[{i1}:{i2}] vs original[{j1}:{j2}]")
        for k in range(max(i2 - i1, j2 - j1)):
            a = mine[i1 + k] if i1 + k < i2 else None
            b = orig[j1 + k] if j1 + k < j2 else None
            print(f"   {('+%X %s' % (a[0], a[2])) if a else '':<44} | {('+%X %s' % (b[0], b[2])) if b else ''}")
    print(f"compiled {len(mine)} instructions, original {len(orig)}; similarity {sm.ratio():.3f}")


if __name__ == "__main__":
    main()
