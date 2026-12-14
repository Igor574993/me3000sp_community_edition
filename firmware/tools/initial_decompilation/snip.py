# SPDX-License-Identifier: 0BSD
"""Compile a small C snippet with the calibrated flags and print its code compactly - the fastest
way to find which source shape gives a register pattern (then plug it into the real function).

  python tools/initial_decompilation/snip.py <file.c> [fn ...]          listing of every (or the named) function
  python tools/initial_decompilation/snip.py <template.c>               file with vgen @{ A @| B @} choice points:
                                                  one line per combination and function
  python tools/initial_decompilation/snip.py -e "<C code>" [-e ...]     inline code; <stdint.h> is included
  ... --vs <name|0xaddr>[+0xOFF][:N]               also print N original instructions (default 12)
  ... --one                                       force one-line-per-function output

Compact form: literal loads as 'LDR r0,=sym', branch targets as plain offsets, DCD/padding hidden.
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re
import sys
from pathlib import Path

import me3k
import vgen

TMP = me3k.RE / "build" / "snip"


def compile_listing(src: Path, fns: list[str]):
    obj = TMP / "obj" / (src.stem + ".o")
    ok, msgs = me3k.compile_c(src, obj)
    if not ok:
        return None, [m for m in msgs if "Error" in m or "error" in m] or msgs
    secs = me3k.read_object(obj)
    out = []
    for name, sec in secs.items():
        if fns and name not in fns:
            continue
        out.append((name, [me3k.compact(i.text) for i in sec.insns
                           if i.mnemonic not in ("DCD", "DCW", "DCB")]))
    return out, None


def original(spec: str):
    m = re.fullmatch(r"([^+:]+)(?:\+(0x[0-9a-fA-F]+|\d+))?(?::(\d+))?", spec)
    if not m:
        raise SystemExit(f"--vs {spec}: expected name|0xaddr[+off][:count]")
    _, entry = me3k.resolve_function(m.group(1))
    start = entry + (int(m.group(2), 0) if m.group(2) else 0)
    n = int(m.group(3) or 12)
    rows = me3k.ghidra_insns()
    fw, sym = me3k.firmware(), me3k.Symbolizer()
    sel = [r for r in rows if r.addr >= start][:n]
    return [me3k.ghidra_compact(fw, sym, r) for r in sel]


def main():
    argv = sys.argv[1:]
    inline, vs, files, one, best = [], None, [], "--one" in argv, None
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == "-e":
            inline.append(argv[i + 1]); i += 2
        elif a == "--vs":
            vs = argv[i + 1]; i += 2
        elif a == "--best":
            best = int(argv[i + 1]); i += 2
        elif a == "--one":
            i += 1
        else:
            files.append(a); i += 1
    TMP.mkdir(parents=True, exist_ok=True)
    jobs = []                                    # (label, path, fns)
    fns = []
    if inline:
        p = TMP / "_inline.c"
        p.write_text("#include <stdint.h>\n" + "\n".join(inline) + "\n")
        jobs.append(("", p, []))
    elif files:
        src, fns = Path(files[0]), files[1:]
        text = src.read_text()
        if "@{" in text:
            one = True
            for f in TMP.glob("t*.c"):
                f.unlink()
            for k, (_, label, body) in enumerate(vgen.expand(text)):
                p = TMP / f"t{k:04d}.c"
                p.write_text(body)
                jobs.append((label, p, fns))
        else:
            jobs.append(("", src, fns))
    else:
        raise SystemExit(__doc__)
    o = original(vs) if vs else None
    if o is not None and len(jobs) > 1 and best is None:
        best = 5                                 # templates + --vs: only the closest variants
    if best is not None and o is not None:
        def norm(s):                             # mnemonic + operands; symbols and hex/dec unified
            s = s.strip().lower().replace(".w ", " ").replace(" ", "")
            s = re.sub(r"=[\w+]+", "=", s)
            s = re.sub(r"#0x([0-9a-f]+)", lambda m: "#" + str(int(m.group(1), 16)), s)
            return s
        want_m = [norm(x) for x in o]
        scored, errors = [], 0
        for label, path, want in jobs:
            res, err = compile_listing(path, want)
            if err:
                errors += 1
                continue
            for name, lines in res:
                if want and name not in want:
                    continue
                got = [norm(x) for x in lines]
                same = sum(1 for a_, b_ in zip(got, want_m) if a_ == b_)
                scored.append((len(want_m) - same, label, name, lines))
        scored.sort(key=lambda s: s[0])
        print(f"{len(scored)} compiled, {errors} errors; best {best} by instruction agreement with {vs}:")
        for diff, label, name, lines in scored[:best]:
            print(f"  {diff:3} off  {label or name}\n        {'; '.join(lines[:len(o) + 4])}")
        print(f"== original {vs}\n        " + "; ".join(o))
        return
    for label, path, want in jobs:
        res, err = compile_listing(path, want)
        if err:
            print(f"{label or path.name}: COMPILE ERROR {err[0] if err else ''}")
            continue
        for name, lines in res:
            if one:
                tag = f"{label}  [{name}]" if label else name
                print(f"{tag}\n    {'; '.join(lines)}")
            else:
                print(f"== {name}")
                for l in lines:
                    print(f"  {l}")
    if vs:
        print(f"== original {vs}")
        print("    " + "; ".join(o) if one else "\n".join("  " + l for l in o))


if __name__ == "__main__":
    main()
