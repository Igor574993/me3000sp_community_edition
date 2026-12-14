# SPDX-License-Identifier: 0BSD
"""Side-by-side: compiled function vs the original ARM.bin bytes at its symbols.txt address.

Instruction lines marked '*' differ (BL offsets and literal-pool words are relocated, so they
are shown but not marked). Original side is the firmware bytes, aligned to the compiled layout,
with the Ghidra disassembly from out/instructions.tsv where an instruction starts there.

usage: python tools/initial_decompilation/compare.py <file.c> <function> [--diff [N]]
  --diff [N]   print only the differing lines with N lines of context (default 2)
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import csv
import sys
from pathlib import Path

import me3k


def main():
    src, fn = Path(sys.argv[1]), sys.argv[2]
    if not src.is_absolute():
        src = (Path.cwd() / src) if (Path.cwd() / src).exists() else me3k.RE / src
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    if fn not in syms:
        raise SystemExit(f"{fn} not in symbols.txt")
    base = syms[fn].addr
    obj = me3k.OBJ_DIR / "_compare.o"
    ok, msgs = me3k.compile_c(src, obj)
    for m in msgs:
        if "Error" in m or "Warning" in m:
            print(m)
    if not ok:
        raise SystemExit(1)
    sec = me3k.read_object(obj).get(fn)
    if sec is None:
        raise SystemExit(f"{fn} not found in compiled {src.name}")
    ghidra = {}
    with open(me3k.RE / "out" / "instructions.tsv", newline="") as f:
        for row in csv.DictReader(f, delimiter="\t"):
            a = int(row["addr"], 16)
            if base <= a < base + len(sec.data) + 64:
                ghidra[a] = f"{row['mnemonic']} {row['operands']}"
    lines, marks = [], []
    for ins in sec.insns:
        orig = me3k.fw_halfwords(fw, base + ins.off, ins.size)
        relocated = ins.mnemonic in ("BL", "DCD")
        mark = " " if orig == ins.hex or relocated else "*"
        marks.append(mark == "*")
        lines.append(f"{mark}+{ins.off:<5X}{ins.hex:<10} {me3k.compact(ins.text)[:38]:<38}| {orig:<10} "
                     f"{ghidra.get(base + ins.off, '')}")
    print(f"{'':1}{'off':<6}{'compiled':<10} {'':<38}| original @0x{base:05X}")
    if "--diff" in sys.argv:
        i = sys.argv.index("--diff")
        ctx = int(sys.argv[i + 1]) if i + 1 < len(sys.argv) and sys.argv[i + 1].isdigit() else 2
        keep = {j for j, m in enumerate(marks) if m for j in range(j - ctx, j + ctx + 1)}
        last = None
        for j in sorted(k for k in keep if 0 <= k < len(lines)):
            if last is not None and j != last + 1:
                print("  ...")
            print(lines[j])
            last = j
    else:
        print("\n".join(lines))
    size_note = "" if len(sec.data) == me3k.slot_end(base, me3k.load_symbols()[1], 1 << 32) - base \
        else f" (slot to next symbol: {me3k.slot_end(base, me3k.load_symbols()[1], 1 << 32) - base})"
    print(f"{sum(marks)} differing instructions; compiled {len(sec.data)} bytes{size_note}")


if __name__ == "__main__":
    main()
