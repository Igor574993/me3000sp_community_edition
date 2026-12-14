# SPDX-License-Identifier: 0BSD
"""Functions whose literal pools (or pointer tables) hold a value or a value in a range.

  wordrefs.py <value|lo-hi> [...]        e.g. wordrefs.py 0x40088000-0x40088FFF 0x40030000-0x40030FFF

Works for peripheral addresses, RAM globals, constants (out\\xrefs.tsv only covers some data).
Prints per function the distinct values found.
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import struct
import sys

import me3k
from strings import containing, load_functions


def main() -> None:
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    ranges = []
    for arg in sys.argv[1:]:
        lo, _, hi = arg.partition("-")
        ranges.append((int(lo, 0), int(hi or lo, 0)))
    fw = me3k.firmware()
    funcs = load_functions()
    periph = me3k.peripherals()
    syms, _ = me3k.load_symbols()
    by_addr = {s.addr: s.name for s in syms.values()}
    hits: dict[str, set[int]] = {}
    for o in range(0, len(fw) - 3, 4):           # pools are word aligned
        v = struct.unpack_from("<I", fw, o)[0]
        if any(lo <= v <= hi for lo, hi in ranges):
            where = me3k.FLASH_BASE + o
            fn = containing(funcs, where) or f"tbl@0x{where:X}"
            hits.setdefault(fn, set()).add(v)
    for fn in sorted(hits, key=lambda n: (n.startswith("tbl"), n)):
        vals = ", ".join(f"0x{v:X}" + (f" {periph.get(v) or by_addr.get(v)}" if (periph.get(v) or by_addr.get(v)) else "")
                         for v in sorted(hits[fn]))
        print(f"{fn:<28} {vals}")
    print(f"{len(hits)} functions/tables")


if __name__ == "__main__":
    sys.exit(main())
