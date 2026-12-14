# SPDX-License-Identifier: 0BSD
"""Merges a TSV of names into config/symbols.txt.

TSV rows: <hex addr> <TAB> <name> <TAB> code|data [<TAB> comment]   ('#' lines ignored)
An existing entry with the same address and kind is renamed; otherwise the row is appended.
After a rename, src/**/*.c and wip/**/*.c are searched for the OLD names (matched C files call
callees by name, so a rename breaks them): they are listed, or replaced with --fix.
Next: gcc_gen and the build (gccbuild --link). With the Ghidra project of the initial
decompilation also ghidra_sync (docs/initial_decompilation/tools.md).

usage: python tools/set_symbols.py config/names_xxx.tsv [--fix]
"""
import re
import sys
from pathlib import Path

import me3k


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    table = Path(args[0])
    if not table.is_absolute():
        table = me3k.RE / table
    lines = me3k.SYMBOLS.read_text().splitlines()

    def parse(l):
        body = l.split("#", 1)[0].split()
        return (int(body[0], 16), body[1], body[2]) if len(body) >= 3 else None

    renamed = added = 0
    old_names = {}
    for row in table.read_text(encoding="utf-8-sig").splitlines():
        if not row.strip() or row.lstrip().startswith("#"):
            continue
        p = row.split("\t")
        addr, name, kind = int(p[0], 16), p[1], p[2]
        comment = f"   # {p[3]}" if len(p) > 3 and p[3] else ""
        new = f"0x{addr:05X} {name} {kind}{comment}"
        hit = None
        for i, l in enumerate(lines):
            e = parse(l)
            if not e:
                continue
            if e[1] == name and e[0] != addr:
                raise SystemExit(f"name {name} already used at 0x{e[0]:X}")
            if e[0] == addr and e[2] == kind:
                hit = i
        if hit is None:
            lines.append(new)
            added += 1
        else:
            old = parse(lines[hit])[1]
            if old != name:
                old_names[old] = name
            lines[hit] = new
            renamed += 1
    me3k.SYMBOLS.write_text("\n".join(lines) + "\n")
    print(f"symbols.txt: {renamed} renamed, {added} added")

    if not old_names:
        return
    pat = re.compile(r"\b(" + "|".join(map(re.escape, old_names)) + r")\b")
    fix = "--fix" in sys.argv
    stale = 0
    for src in sorted([*(me3k.RE / "src").rglob("*.c"), *(me3k.RE / "wip").rglob("*.c")]):
        text = src.read_bytes().decode("utf-8", "surrogateescape")     # keeps any byte as is
        hits = [(n, l) for n, l in enumerate(text.splitlines(), 1) if pat.search(l)]
        if not hits:
            continue
        stale += len(hits)
        rel = src.relative_to(me3k.RE)
        for n, l in hits:
            print(f"  {rel}:{n}: {l.strip()}")
        if fix:
            src.write_bytes(pat.sub(lambda m: old_names[m.group(1)], text).encode("utf-8", "surrogateescape"))
            print(f"  -> fixed {rel}")
    if stale and not fix:
        print(f"{stale} line(s) still use old names: rerun with --fix, then gcc_gen and the build")
    elif stale:
        print("now run: gcc_gen and the build (gccbuild --link)")


if __name__ == "__main__":
    main()
