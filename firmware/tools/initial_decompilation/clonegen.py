# SPDX-License-Identifier: 0BSD
"""Clone generator: find unmatched functions whose instructions equal (modulo literal-pool
symbols and call targets) those of an already matched function, and write their C by copying
the matched function's source with the globals / callees renamed.

The clones are appended to the reference function's source file (with extern declarations
copied from the lines that declare the renamed identifiers). Then verify.py runs on each
touched file; clones that do not match are removed again (and the file restored if anything
else broke).

usage: python tools/initial_decompilation/clonegen.py [--max-size N] [--range lo-hi] [--dry]
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import csv
import re
import subprocess
import sys
from pathlib import Path

import me3k

POOLREF = re.compile(r"\[0x([0-9a-f]+)\]")
TARGET = re.compile(r"(?:^|,)0x([0-9a-f]+)$")
BRANCHES = ("b", "bl", "b.w", "cbz", "cbnz") + tuple(
    "b" + c + s for c in ("eq", "ne", "cs", "cc", "hs", "lo", "mi", "pl", "vs", "vc", "hi", "ls",
                          "ge", "lt", "gt", "le") for s in ("", ".w"))


def report():
    out = {}
    p = me3k.RE / "build" / "verify_report.txt"
    for line in p.read_text(errors="replace").splitlines():
        m = re.match(r"(MATCH|UNLINKED)\s+(\S+)\s+0x([0-9A-Fa-f]+)\s+\d+ bytes \((.+)\)", line)
        if m:
            out[int(m.group(3), 16)] = (m.group(2), m.group(4))
    return out


def ident_of(sym, fw, word):
    """C identifier for a pool word, or None when it is not a plain symbol address."""
    if word & 1 and sym.code_name(word):
        return sym.code_name(word)
    n = sym.code.get(word) or sym.exact.get(word)
    if n:
        return n
    if me3k.in_flash(fw, word) or 0x10000000 <= word < 0x20090000:
        if 0x10000000 <= word < 0x20090000:
            return f"g_unk_{word:08x}"
        return f"k_unk_{word:05x}"
    return None


def signature(fw, sym, ins, entry):
    sig, names = [], []
    lo, hi = ins[0].addr, ins[-1].addr + ins[-1].size
    for r in ins:
        op = r.operands
        m = POOLREF.search(op)
        if m and r.mnemonic.startswith("ldr"):
            a = int(m.group(1), 16)
            if me3k.in_flash(fw, a) and not (lo <= a < hi + 0x200 and False):
                w = me3k.word(fw, a)
                n = ident_of(sym, fw, w)
                dn = sym.data_name(w) if (n and n.startswith("g_unk_") and n == f"g_unk_{w:08x}") else None
                if dn and "+0x" in dn:
                    base, off = dn.split("+")
                    sig.append((r.mnemonic, POOLREF.sub(lambda _m: f"[SYM{off}]", op)))
                    names.append(base)
                    continue
                if n is None:
                    sig.append((r.mnemonic, POOLREF.sub(lambda _m: f"[={w:#x}]", op)))
                else:
                    sig.append((r.mnemonic, POOLREF.sub("[SYM]", op)))
                    names.append(n)
                continue
        if m and r.mnemonic.startswith("adr"):
            a = int(m.group(1), 16)
            s = me3k.c_string(fw, a) or fw[a - me3k.FLASH_BASE:a - me3k.FLASH_BASE + 8].split(b"\0")[0]
            sig.append((r.mnemonic, POOLREF.sub(lambda _m: f"[str:{s!r}]", op)))
            continue
        t = TARGET.search(op)
        if r.mnemonic in BRANCHES and t:
            a = int(t.group(1), 16)
            if lo <= a < hi:
                sig.append((r.mnemonic, TARGET.sub(f"+{a - entry:x}", op)))
            else:
                sig.append((r.mnemonic, "CALL"))
                names.append(sym.code_name(a) or f"FUN_{a:08x}")
            continue
        mi = re.match(r"^(r\d+),#(0x[0-9a-f]+|\d+)$", op)
        if r.mnemonic in ("movs", "mov.w", "movw") and mi:
            sig.append((r.mnemonic, mi.group(1) + ",#K"))
            names.append(("#", int(mi.group(2), 0)))
            continue
        sig.append((r.mnemonic, op))
    return tuple(sig), names


def find_function(text, name):
    for m in re.finditer(rf"^[^\n;#]*\b{re.escape(name)}\s*\(", text, re.M):
        start = m.start()
        i = text.find("{", m.end())
        semi = text.find(";", m.end())
        if i < 0 or (0 <= semi < i):
            continue
        depth = 0
        for j in range(i, len(text)):
            if text[j] == "{":
                depth += 1
            elif text[j] == "}":
                depth -= 1
                if depth == 0:
                    return start, j + 1
    return None


def run_verify(rel):
    r = subprocess.run([sys.executable, str(me3k.DECOMP / "verify.py"), rel, "-v"],
                       capture_output=True, text=True)
    return r.stdout + r.stderr


def main():
    maxsz = 400
    if "--max-size" in sys.argv:
        maxsz = int(sys.argv[sys.argv.index("--max-size") + 1])
    rng = None
    if "--range" in sys.argv:
        lo, hi = sys.argv[sys.argv.index("--range") + 1].split("-")
        rng = (int(lo, 16), int(hi, 16))
    subprocess.run([sys.executable, str(me3k.DECOMP / "verify.py")], capture_output=True)   # full report
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    sym = me3k.Symbolizer(syms)
    rows = me3k.ghidra_insns()
    done = report()
    refs = {}
    for e, (name, rel) in done.items():
        try:
            ins = me3k.function_insns(rows, e)
        except (Exception, SystemExit):
            continue
        s, names = signature(fw, sym, ins, e)
        refs.setdefault(s, (e, name, rel, names))
    cands = []
    for r in csv.DictReader(open(me3k.RE / "out" / "functions.csv")):
        e = int(r["entry"], 16)
        if e in done or int(r["size"]) > maxsz or (rng and not rng[0] <= e < rng[1]):
            continue
        try:
            ins = me3k.function_insns(rows, e)
        except (Exception, SystemExit):
            continue
        s, names = signature(fw, sym, ins, e)
        if s in refs and len(s) > 2:
            cands.append((e, sym.code_name(e) or r["name"], names, refs[s]))
    if "--families" in sys.argv:
        groups = {}
        for r in csv.DictReader(open(me3k.RE / "out" / "functions.csv")):
            e = int(r["entry"], 16)
            if e in done or int(r["size"]) > maxsz:
                continue
            try:
                ins = me3k.function_insns(rows, e)
            except (Exception, SystemExit):
                continue
            s, _ = signature(fw, sym, ins, e)
            if len(s) > 2:
                groups.setdefault(s, []).append((e, int(r["size"])))
        fam = sorted((g for g in groups.values() if len(g) > 1), key=lambda g: -len(g) * g[0][1])
        for g in fam:
            print(f"  {len(g)} x {g[0][1]:4} B: " + " ".join(f"0x{e:05X}" for e, _ in g))
        return
    print(f"clonegen: {len(cands)} clone candidates")
    by_file = {}
    for c in cands:
        by_file.setdefault(c[3][2], []).append(c)
    for rel, items in by_file.items():
        path = me3k.RE / "src" / rel
        text = path.read_text()
        added = []
        new_text = text
        for e, name, names, (re_, rname, _, rnames) in items:
            span = find_function(text, rname)
            if not span:
                print(f"  {name}: source of {rname} not found in {rel} (macro?)")
                continue
            body = text[span[0]:span[1]]
            mapping = {rname: name}
            cmap = {}
            ok = True
            for a, b in zip(rnames, names):
                if isinstance(a, tuple):
                    if a[1] != b[1]:
                        if cmap.get(a[1], b[1]) != b[1]:
                            ok = False
                        cmap[a[1]] = b[1]
                    continue
                if a in mapping and mapping[a] != b:
                    ok = False
                mapping[a] = b
            if not ok:
                print(f"  {name}: inconsistent renaming vs {rname}")
                continue
            pat = re.compile(r"\b(" + "|".join(re.escape(k) for k in sorted(mapping, key=len, reverse=True)) + r")\b")
            clone = pat.sub(lambda m: mapping[m.group(1)], body)
            if cmap:
                clone = re.sub(r"\b(0[xX][0-9a-fA-F]+|\d+)([uUlL]*)\b", lambda m: (f"{cmap[int(m.group(1), 0)]:#x}" + m.group(2)) if int(m.group(1), 0) in cmap else m.group(0), clone)
            decls = []
            for a, b in mapping.items():
                if a == b or a == rname or re.search(rf"\b{re.escape(b)}\b", new_text):
                    continue
                for line in text.splitlines():
                    if re.search(rf"\b{re.escape(a)}\b", line) and line.lstrip().startswith("extern") and re.sub(r"/\*.*?\*/|//.*", "", line).rstrip().endswith(";"):
                        decls.append(re.sub(rf"\b{re.escape(a)}\b", b, line))
                        break
                else:
                    m = re.search(rf"^([A-Za-z_][\w \t\*]*\b){re.escape(a)}(\s*\([^;{{]*\))\s*$", text, re.M)
                    if m:
                        decls.append(f"{m.group(1)}{b}{m.group(2)};")
                    elif a in sym.code.values() or a.startswith("FUN_"):
                        decls.append(f"extern void {b}();")
            new_text += f"\n/* 0x{e:05X}: clone of {rname} (tools/clonegen.py) */\n" + "\n".join(decls) + ("\n" if decls else "") + clone + "\n"
            added.append(name)
        if not added:
            continue
        if "--dry" in sys.argv:
            print(f"  {rel}: would add {', '.join(added)}")
            continue
        path.write_text(new_text, newline="\n")
        subprocess.run([sys.executable, str(me3k.DECOMP / "autosym.py")], capture_output=True)
        out = run_verify(rel)
        bad = set(re.findall(r"MISMATCH\s+(\S+)", out))
        err = "armcc failed" in out
        if err or (bad - set(added)):
            path.write_text(text, newline="\n")
            print(f"  {rel}: reverted ({'compile error' if err else 'broke ' + ', '.join(sorted(bad - set(added)))})")
            for l in out.splitlines():
                if 'Error' in l:
                    print('    ' + l.strip()[-160:])
            continue
        if bad:
            t2 = new_text
            for n in bad:
                t2 = re.sub(rf"\n/\* 0x[0-9A-F]+: clone of \S+ \(tools/clonegen.py\) \*/\n(?:extern[^\n]*\n)*[^\n]*\b{re.escape(n)}\s*\((?:.|\n)*?\n\}}\n", "\n", t2)
            path.write_text(t2, newline="\n")
        print(f"  {rel}: +{len(set(added) - bad)} matched" + (f", dropped {', '.join(sorted(bad))}" if bad else ""))


if __name__ == "__main__":
    main()
