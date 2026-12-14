# SPDX-License-Identifier: 0BSD
"""Printable strings in the firmware image, with the functions that reference them.

  strings.py [REGEX] [-i] [--min N] [--noref]

REGEX filters the strings (Python re, search). References come from out\\xrefs.tsv (exact
address of the string). --noref also lists strings with no recorded reference.
Example: strings.py "0:/|\\.txt|\\.csv|\\.log" -i
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import argparse
import re
import sys

import me3k


def load_xrefs() -> dict[int, list[str]]:
    refs: dict[int, list[str]] = {}
    path = me3k.RE / "out" / "xrefs.tsv"
    if not path.exists():
        return refs
    for line in path.read_text().splitlines():
        a, _, rest = line.partition("\t")
        try:
            addr = int(a, 16)
        except ValueError:
            continue
        refs[addr] = [p.split()[1] for p in rest.split(" | ") if len(p.split()) > 1]
    return refs


def load_functions() -> list[tuple[int, int, str]]:
    out = []
    path = me3k.RE / "out" / "functions.csv"
    for line in path.read_text().splitlines()[1:]:
        f = line.split(",")
        out.append((int(f[3], 16), int(f[4], 16), f[1]))
    return sorted(out)


def pool_refs(fw: bytes) -> dict[int, list[int]]:
    """word value -> flash addresses where it is stored (literal pools, pointer tables)."""
    import struct
    refs: dict[int, list[int]] = {}
    lo, hi = me3k.FLASH_BASE, me3k.FLASH_BASE + len(fw)
    for o in range(0, len(fw) - 3, 2):
        v = struct.unpack_from("<I", fw, o)[0]
        if lo <= v < hi:
            refs.setdefault(v, []).append(me3k.FLASH_BASE + o)
    return refs


def containing(funcs, addr: int) -> str | None:
    import bisect
    i = bisect.bisect_right(funcs, (addr, 0xFFFFFFFF, "")) - 1
    if i >= 0:
        lo, hi, name = funcs[i]
        if lo <= addr <= hi + 0x100:   # literal pools sit just after the body
            return name
    return None


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("regex", nargs="?")
    ap.add_argument("-i", action="store_true", help="ignore case")
    ap.add_argument("--min", type=int, default=4)
    ap.add_argument("--noref", action="store_true")
    a = ap.parse_args()
    fw = me3k.firmware()
    refs = load_xrefs()
    funcs = load_functions()
    words = pool_refs(fw)
    rx =re.compile(a.regex, re.I if a.i else 0) if a.regex else None
    pat = re.compile(rb"[\x20-\x7e\t\r\n]{%d,}" % a.min)
    n = 0
    for m in pat.finditer(fw):
        s = m.group().decode()
        addr = me3k.FLASH_BASE + m.start()
        if rx and not rx.search(s):
            continue
        # a reference may point into the middle of a run (packed strings): collect those too
        who = []
        for off in range(len(m.group())):
            who += refs.get(addr + off, [])
            for w in words.get(addr + off, []):
                fn = containing(funcs, w)
                who.append(fn if fn else f"tbl@0x{w:X}")
        if not who:
            # strings in a function's own section (loaded with ADR): name the function they sit in
            fn = containing(funcs, addr)
            if fn:
                who.append(f"in {fn}")
        if not who and not a.noref:
            continue
        n += 1
        uniq = sorted(set(who))
        more = f" +{len(uniq) - 6}" if len(uniq) > 6 else ""
        print(f"0x{addr:05X}  {s.strip()[:70]!r:<74} {', '.join(uniq[:6])}{more}")
    print(f"{n} strings")


if __name__ == "__main__":
    sys.exit(main())
