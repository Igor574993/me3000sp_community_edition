# SPDX-License-Identifier: 0BSD
"""Scores candidate implementations of one function against ARM.bin.

Every *.c in <folder> is compiled; the score is the number of differing instructions
(BL offsets and literal-pool words ignored, they are relocated). 0 = candidate MATCH; confirm
by moving it into src/ and running verify.py.

usage: python tools/initial_decompilation/variants.py <folder> <function> [top_n]
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import os
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import me3k


def score(src: Path, fn: str, fw: bytes, base: int):
    obj = me3k.OBJ_DIR / "variants" / (src.stem + ".o")
    ok, msgs = me3k.compile_c(src, obj)
    if not ok:
        return None, next((m for m in msgs if "Error" in m), "compile error")
    sec = me3k.read_object(obj).get(fn)
    if sec is None:
        return None, "function not in object"
    d = sum(1 for i in sec.insns
            if i.mnemonic not in ("BL", "DCD") and me3k.fw_halfwords(fw, base + i.off, i.size) != i.hex)
    return d, len(sec.data)


def main():
    folder, fn = Path(sys.argv[1]), sys.argv[2]
    top = int(sys.argv[3]) if len(sys.argv) > 3 else 15
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    base = syms[fn].addr
    srcs = sorted(folder.glob("*.c"))
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:   # each job runs armcc/fromelf
        results = list(pool.map(lambda s: score(s, fn, fw, base), srcs))
    rows = [(d if d is not None else 10**6, s.name, info) for s, (d, info) in zip(srcs, results)]
    rows.sort()
    for d, name, info in rows[:top]:
        print(f"{'ERR' if d == 10**6 else d:>5}  {name:<60} {info}")
    print(f"{len(rows)} variants, {sum(1 for r in rows if r[0] == 0)} with 0 differences")


if __name__ == "__main__":
    main()
