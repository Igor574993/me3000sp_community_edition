# SPDX-License-Identifier: 0BSD
"""Variant generator + scorer: one template .c with choice points -> every combination scored.

Template syntax (anywhere in the file, may span lines, no nesting):
    @{ A @| B @| C @}          a choice point with three alternatives (an alternative may be empty)
    @{#name A @| B @}          named: every site with the same name takes the same choice
                               (all sites of one name must have the same number of alternatives)
Example:
    g.r7f_0 = @{ w >> 12 @| (w & 0xF000) >> 12 @| (unsigned int)w >> 12 @};
    @{#ah int16_t @| uint16_t @| int @} ah = 0;

Each combination is written to build/vgen/<template>/vNNNN.c (manifest.tsv maps files to
choices), compiled and scored against ARM.bin like variants.py: number of differing
instructions, relocated words ignored, 0 = candidate match (confirm with verify.py). The best
rows print with their choices so the winning combination can be read off directly.

usage: python tools/initial_decompilation/vgen.py <template.c> <function> [--top N] [--max N] [--gen-only]
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import itertools
import os
import re
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import me3k

CHOICE = re.compile(r"@\{(?:#(\w+))?(.*?)@\}", re.S)


def parse(text: str):
    """-> (pieces, groups). pieces alternate literal text and site group keys; groups: key -> alts."""
    pieces, groups, anon = [], {}, 0
    pos = 0
    for m in CHOICE.finditer(text):
        pieces.append(text[pos:m.start()])
        alts = [a.strip(" \t") for a in m.group(2).split("@|")]
        if m.group(1):
            key = m.group(1)
            if key in groups and len(groups[key]) != len(alts):
                raise SystemExit(f"choice #{key}: sites have different numbers of alternatives")
            groups.setdefault(key, alts)
            pieces.append((key, alts))
        else:
            key = f"c{anon}"
            anon += 1
            groups[key] = alts
            pieces.append((key, alts))
        pos = m.end()
    pieces.append(text[pos:])
    if "@{" in pieces[-1] or "@}" in pieces[-1]:
        raise SystemExit("unbalanced @{ / @} in template")
    return pieces, groups


def expand(text: str, limit: int = 5000):
    """-> list of (choice dict key->index, label, source text)."""
    pieces, groups = parse(text)
    keys = list(groups)
    total = 1
    for k in keys:
        total *= len(groups[k])
    if total > limit:
        raise SystemExit(f"{total} combinations > --max {limit}; split the search or raise --max")
    out = []
    for combo in itertools.product(*(range(len(groups[k])) for k in keys)):
        pick = dict(zip(keys, combo))
        src = "".join(p if isinstance(p, str) else p[1][pick[p[0]]] for p in pieces)
        label = " | ".join(f"{k}={pick[k]}:{short(groups[k][pick[k]])}" for k in keys if len(groups[k]) > 1)
        out.append((pick, label, src))
    return out


def short(s: str, n: int = 28) -> str:
    s = re.sub(r"\s+", " ", s).strip() or "(empty)"
    return s if len(s) <= n else s[:n - 3] + "..."


def score(src: Path, fn: str, fw: bytes, base: int):
    obj = me3k.OBJ_DIR / "vgen" / src.parent.name / (src.stem + ".o")
    ok, msgs = me3k.compile_c(src, obj)
    if not ok:
        return None, next((m for m in msgs if "Error" in m), "compile error")
    sec = me3k.read_object(obj).get(fn)
    if sec is None:
        return None, "function not in object"
    d = sum(1 for i in sec.insns
            if i.mnemonic not in ("BL", "DCD") and me3k.fw_halfwords(fw, base + i.off, i.size) != i.hex)
    return d, len(sec.data)


def opt(name, default):
    if name in sys.argv:
        return int(sys.argv[sys.argv.index(name) + 1])
    return default


def main():
    args = [a for i, a in enumerate(sys.argv[1:], 1)
            if not a.startswith("--") and sys.argv[i - 1] not in ("--top", "--max")]
    if len(args) < 2:
        raise SystemExit(__doc__)
    tmpl, fn = Path(args[0]), args[1]
    variants = expand(tmpl.read_text(), opt("--max", 5000))
    out = me3k.RE / "build" / "vgen" / tmpl.stem
    out.mkdir(parents=True, exist_ok=True)
    for f in out.glob("v*.c"):
        f.unlink()
    files = []
    with open(out / "manifest.tsv", "w") as man:
        for i, (_, label, src) in enumerate(variants):
            p = out / f"v{i:04d}.c"
            p.write_text(src)
            files.append((p, label))
            man.write(f"{p.name}\t{label}\n")
    print(f"{len(files)} variants in {out}")
    if "--gen-only" in sys.argv:
        return
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    if fn not in syms:
        raise SystemExit(f"{fn} not in symbols.txt")
    base = syms[fn].addr
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
        results = list(pool.map(lambda f: score(f[0], fn, fw, base), files))
    rows = sorted(((d if d is not None else 10**6), f.name, info, label)
                  for (f, label), (d, info) in zip(files, results))
    for d, name, info, label in rows[:opt("--top", 10)]:
        print(f"{'ERR' if d == 10**6 else d:>5}  {name}  {info:<6} {label}")
    zero = [r for r in rows if r[0] == 0]
    print(f"{len(rows)} variants, {len(zero)} with 0 differences"
          + (f" -> confirm: copy {out / zero[0][1]} into src/ and run verify.py" if zero else ""))


if __name__ == "__main__":
    main()
