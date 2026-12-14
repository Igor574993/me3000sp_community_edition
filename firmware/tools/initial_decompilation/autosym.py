# SPDX-License-Identifier: 0BSD
"""Add every g_unk_<8 hex> / k_unk_<5 hex> name used in src/ and wip/ that symbols.txt lacks.

The address comes from the name: g_unk_10000fcc -> 0x10000FCC data, k_unk_5a111 -> 0x5A111 data.
usage: python tools/initial_decompilation/autosym.py [--dry]
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re
import sys

import me3k

PAT = re.compile(r"\b(g_unk_([0-9a-fA-F]{8})|k_unk_([0-9a-fA-F]{5}))\b")


def main():
    text = me3k.SYMBOLS.read_text()
    have = set()
    for l in text.splitlines():
        b = l.split("#", 1)[0].split()
        if len(b) >= 2:
            have.add(b[1])
    want = {}
    for d in ("src", "wip"):
        for p in (me3k.RE / d).rglob("*.[ch]"):
            for m in PAT.finditer(p.read_text(errors="replace")):
                name = m.group(1)
                if name not in have:
                    want[name] = int(m.group(2) or m.group(3), 16)
    rows = [f"0x{a:05X} {n} data" for n, a in sorted(want.items(), key=lambda x: x[1])]
    if rows and "--dry" not in sys.argv:
        me3k.SYMBOLS.write_text(text.rstrip("\n") + "\n" + "\n".join(rows) + "\n")
    print(f"autosym: {len(rows)} added" + ("".join("\n  " + r for r in rows) if rows else ""))


if __name__ == "__main__":
    main()
