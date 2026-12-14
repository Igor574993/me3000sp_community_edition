# SPDX-License-Identifier: 0BSD
"""Turn a run of constant-argument calls in an original function into C statements:
  movs r0,#K [movs r1,#K2 ...] bl F   ->   F(K, K2);
Lines that are not part of such a run are emitted as  /* ?? <insn> */  comments.

usage: python tools/initial_decompilation/calls2c.py <fn|0xaddr> [+A:+B]
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re
import sys

import me3k

MOV = re.compile(r"^(movs|mov\.w|movw)$")


def main():
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    sym = me3k.Symbolizer(syms)
    rows = me3k.ghidra_insns()
    name, entry = me3k.resolve_function(sys.argv[1], syms)
    lo, hi = 0, 1 << 30
    if len(sys.argv) > 2:
        a, b = sys.argv[2].replace("+", "").split(":")
        lo, hi = int(a, 16), int(b, 16)
    args = {}
    for r in me3k.function_insns(rows, entry):
        off = r.addr - entry
        if not lo <= off <= hi:
            continue
        m = re.match(r"^r([0-3]),#(0x[0-9a-f]+|\d+)$", r.operands)
        if MOV.match(r.mnemonic) and m:
            args[int(m.group(1))] = int(m.group(2), 0)
            continue
        if r.mnemonic == "bl":
            t = int(r.operands, 16)
            callee = sym.code_name(t) or f"FUN_{t:08x}"
            n = max(args) + 1 if args else 0
            print(f"\t{callee}({', '.join(f'{args.get(k, 0):#x}' for k in range(n))});")
            args = {}
            continue
        print(f"\t/* ?? +{off:X} {r.mnemonic} {r.operands} */")
        args = {}


if __name__ == "__main__":
    main()
