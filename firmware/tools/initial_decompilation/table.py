# SPDX-License-Identifier: 0BSD
"""Dump constant data from the firmware image as typed rows (struct arrays, pointer tables).

  table.py <addr|sym[+off]> "<field:fmt> ..." [-n COUNT]   typed rows; fmt = struct char
                                                          (B H I b h i), Ns (N raw bytes, hex),
                                                          T (10-language text table, 40 bytes: English shown)
                                                          or S (pointer to a string)
  table.py <addr|sym[+off]> --hex N                       raw hex dump, 16 bytes per line

Values that are addresses of known symbols print as &name[+off]. RAM addresses read the initial
value (decompressed scatter-load data), so RAM tables such as the menu texts can be dumped.
Example: table.py 0x6336C "frames:I count:B fmt:B tmo:H" -n 7
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import argparse
import struct
import sys

import me3k


def parse_addr(arg: str, syms) -> int:
    base, _, off = arg.partition("+")
    if base.lower().startswith("0x"):
        a = int(base, 16)
    elif base in syms:
        a = syms[base].addr
    else:
        raise SystemExit(f"unknown symbol {base}")
    return a + (int(off, 0) if off else 0)


def label(v: int, by_addr: list) -> str:
    best = None
    for a, n in by_addr:
        if a <= v and v - a < 0x400:
            if best is None or a > best[0]:
                best = (a, n)
    if best is None:
        return ""
    a, n = best
    return f" &{n}" + (f"+0x{v - a:X}" if v != a else "")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("addr")
    ap.add_argument("fields", nargs="?")
    ap.add_argument("-n", type=lambda x: int(x, 0), default=1)
    ap.add_argument("--hex", type=lambda x: int(x, 0))
    a = ap.parse_args()
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    addr = parse_addr(a.addr, syms)
    if a.hex is not None:
        blob = me3k.read_mem(fw, addr, a.hex)
        if blob is None:
            raise SystemExit(f"0x{addr:X}+{a.hex}: not in flash or initialised RAM")
        for i in range(0, a.hex, 16):
            chunk = blob[i:min(i + 16, a.hex)]
            txt = "".join(chr(c) if 32 <= c < 127 else "." for c in chunk)
            print(f"0x{addr + i:05X}  {chunk.hex(' '):<47}  {txt}")
        return
    if not a.fields:
        raise SystemExit("give a field list or --hex N")
    fields = []
    for f in a.fields.split():
        name, _, fmt = f.partition(":")
        fields.append((name, fmt or "I"))
    sfmt = {"T": "40s", "S": "I"}
    fmt_all = "<" + "".join(sfmt.get(f, f) for _, f in fields)
    size = struct.calcsize(fmt_all)
    by_addr = sorted((s.addr, s.name) for s in syms.values())
    print(f"0x{addr:X}: {a.n} x {size} bytes")
    for i in range(a.n):
        blob = me3k.read_mem(fw, addr + i * size, size)
        if blob is None:
            raise SystemExit(f"0x{addr + i * size:X}: not in flash or initialised RAM")
        vals = struct.unpack(fmt_all, blob)
        parts = []
        for (name, fmt), v in zip(fields, vals):
            if fmt == "T":
                p = struct.unpack("<10I", v)[me3k.LANG_EN]
                parts.append(f'{name}="{me3k.c_string(fw, p, 60) if me3k.in_flash(fw, p) else "?"}"')
            elif fmt == "S":
                parts.append(f'{name}="{me3k.c_string(fw, v, 60)}"' if me3k.in_flash(fw, v) else f"{name}=0x{v:X}")
            elif isinstance(v, bytes):
                parts.append(f"{name}={v.hex(' ')}")
            elif fmt in "Ii" and v > 0xFFFF:
                parts.append(f"{name}=0x{v:X}{label(v, by_addr)}")
            else:
                parts.append(f"{name}={v} (0x{v & 0xFFFFFFFF:X})" if v > 9 else f"{name}={v}")
        print(f"[{i}] @0x{addr + i * size:X}  " + "  ".join(parts))


if __name__ == "__main__":
    sys.exit(main())
