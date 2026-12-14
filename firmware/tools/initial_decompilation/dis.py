# SPDX-License-Identifier: 0BSD
"""Annotated disassembly of original functions (from out/instructions.tsv + ARM.bin).

Literal-pool loads show the word and what it is (symbol, symbol+offset, function pointer,
string, peripheral or constant); BL shows the callee name; ADR shows strings; local branches
show their target offset, and branch targets are marked with '>'. Offsets are relative to the
function entry, the same as in compare.py / shape.py. A summary of pool words and callees ends
each listing - the externs a C file for this function needs.

usage: python tools/initial_decompilation/dis.py <name|0xaddr> [more ...] [--bytes] [--summary] [--grep RE] [--range +A:+B]
  --summary   header + pool + calls only
  --grep RE   only instruction lines matching RE (on the printed line)
  --range +A:+B  only offsets A..B (hex, inclusive)
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re
import sys

import me3k

ABS = re.compile(r"\[0x([0-9a-f]+)\]")
TARGET = re.compile(r"(?:^|,)0x([0-9a-f]+)$")
BRANCHES = ("b", "bl", "b.w", "cbz", "cbnz") + tuple(
    "b" + c + s for c in ("eq", "ne", "cs", "cc", "hs", "lo", "mi", "pl", "vs", "vc", "hi", "ls",
                          "ge", "lt", "gt", "le") for s in ("", ".w"))


def listing(fw, rows, sym, name, entry, show_bytes, summary=False, grep=None, rng=None):
    ins = me3k.function_insns(rows, entry)
    lo, hi = ins[0].addr, ins[-1].addr + ins[-1].size
    targets = set()
    for r in ins:
        m = TARGET.search(r.operands)
        if r.mnemonic in BRANCHES and m and lo <= int(m.group(1), 16) < hi:
            targets.add(int(m.group(1), 16))
    pool, calls = {}, {}
    print(f"== {name} @0x{entry:05X}  ({hi - lo} bytes of code, {len(ins)} instructions)")
    for r in ins:
        note = ""
        m = ABS.search(r.operands)
        t = TARGET.search(r.operands)
        if m and r.mnemonic.startswith(("ldr", "adr")):
            a = int(m.group(1), 16)
            if r.mnemonic.startswith("adr"):
                note = sym.describe(fw, a) if not me3k.c_string(fw, a) else f'"{me3k.c_string(fw, a)}"'
            elif me3k.in_flash(fw, a):
                w = me3k.word(fw, a)
                note = f"= {sym.describe(fw, w)}"
                pool[a] = (w, sym.describe(fw, w))
        elif r.mnemonic in BRANCHES and t:
            a = int(t.group(1), 16)
            if lo <= a < hi:
                note = f"-> +{a - entry:X}"
            else:
                callee = sym.code_name(a) or f"FUN_{a:08x}"
                note = f"-> {callee}"
                if r.mnemonic.startswith("bl"):
                    calls[callee] = a
        mark = ">" if r.addr in targets else " "
        b = f"{r.hex:<9} " if show_bytes else ""
        text = f"{r.mnemonic} {r.operands}"
        line = f"{mark}+{r.addr - entry:<4X} {b}{text:<34}{'; ' + note if note else ''}"
        off = r.addr - entry
        if summary or (rng and not rng[0] <= off <= rng[1]) or (grep and not grep.search(line)):
            continue
        print(line)
    if pool:
        print("  pool:  " + ", ".join(f"{d}" for _, (w, d) in sorted(pool.items())))
    if calls:
        print("  calls: " + ", ".join(calls))
    print()


def main():
    argv = sys.argv[1:]
    grep = rng = None
    for k, a in enumerate(argv):
        if a == "--grep":
            grep = re.compile(argv[k + 1])
        elif a == "--range":
            lo, hi = argv[k + 1].replace("+", "").split(":")
            rng = (int(lo, 16), int(hi, 16))
    skip = {k + 1 for k, a in enumerate(argv) if a in ("--grep", "--range")}
    args = [a for k, a in enumerate(argv) if not a.startswith("--") and k not in skip]
    if not args:
        raise SystemExit(__doc__)
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    sym = me3k.Symbolizer(syms)
    rows = me3k.ghidra_insns()
    for a in args:
        name, entry = me3k.resolve_function(a, syms)
        listing(fw, rows, sym, name, entry, "--bytes" in sys.argv, "--summary" in sys.argv, grep, rng)


if __name__ == "__main__":
    main()
