# SPDX-License-Identifier: 0BSD
"""Generate C for trivial unmatched functions (the common -O0 menu-handler shapes):

  empty            bx lr                                  -> void f(void) { }
  calls            push; bl A; bl B; ...; pop             -> void f(void) { A(); B(); }
  store + calls    push; movs r0,#K; ldr r1,=G; str{b,h} r0,[r1,#o]; bl A ...; pop
                                                          -> void f(void) { G = K; A(); }
  leaf store       movs r0,#K; ldr r1,=G; str{b,h} r0,[r1,#o]; bx lr

Functions already matched (build/verify_report.txt) are skipped. Writes one C file; run
verify.py on it afterwards and delete what does not match (use --drop-mismatch to do that).

usage: python tools/initial_decompilation/simplegen.py <out.c> [--range lo-hi] [--max-size N] [--drop-mismatch]
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re
import subprocess
import sys
from pathlib import Path

import me3k

IMM = re.compile(r"^r0,#(0x[0-9a-f]+|\d+)$")
LDR = re.compile(r"^r1,\[0x([0-9a-f]+)\]$")
STR = re.compile(r"^r0,\[r1(?:,#(0x[0-9a-f]+|\d+))?\]$")
BL = re.compile(r"^0x([0-9a-f]+)$")
WIDTH = {"strb": "uint8_t", "strb.w": "uint8_t", "strh": "uint16_t", "strh.w": "uint16_t",
         "str": "uint32_t", "str.w": "uint32_t"}


def matched():
    done = set()
    p = me3k.RE / "build" / "verify_report.txt"
    if p.exists():
        for line in p.read_text(errors="replace").splitlines():
            m = re.match(r"(MATCH|UNLINKED)\s+\S+\s+0x([0-9A-Fa-f]+)", line)
            if m:
                done.add(int(m.group(2), 16))
    return done


def data_name(sym, addr):
    n = sym.exact.get(addr)
    if n and not sym.code.get(addr):
        return n
    return f"g_unk_{addr:08x}"


def gen(fw, sym, ins, entry):
    """Return (body lines, externs dict name->decl, callees) or None."""
    ops = [(r.mnemonic, r.operands) for r in ins]
    if ops == [("bx", "lr")]:
        return [], {}, []
    i = 0
    leaf = True
    if ops and ops[0][0] == "push" and ops[0][1] in ("{r4,lr}",):
        leaf = False
        i = 1
    body, ext, calls = [], {}, []
    while i < len(ops):
        mn, op = ops[i]
        # constant arguments: movs rN,#K ... bl F (N = 0..3, any order)
        j, args = i, {}
        while j < len(ops) and ops[j][0] in ("movs", "mov.w", "movw"):
            ma = re.match(r"^r([0-3]),#(0x[0-9a-f]+|\d+)$", ops[j][1])
            if not ma or int(ma.group(1)) in args:
                break
            args[int(ma.group(1))] = int(ma.group(2), 0)
            j += 1
        if args and j < len(ops) and ops[j][0] == "bl" and not leaf \
                and sorted(args) == list(range(len(args))):
            t = BL.match(ops[j][1])
            a = int(t.group(1), 16)
            callee = sym.code_name(a) or f"FUN_{a:08x}"
            calls.append((callee, len(args)))
            body.append(f"\t{callee}({', '.join(f'{args[k]:#x}' for k in range(len(args)))});")
            i = j + 1
            continue
        m = IMM.match(op)
        if mn in ("movs", "mov.w", "movw") and m and i + 2 < len(ops):
            k = int(m.group(1), 0)
            m2 = LDR.match(ops[i + 1][1])
            m3 = STR.match(ops[i + 2][1])
            if ops[i + 1][0] == "ldr" and m2 and ops[i + 2][0] in WIDTH and m3:
                a = me3k.word(fw, int(m2.group(1), 16)) + int(m3.group(1) or "0", 0)
                if not (0x10000000 <= a < 0x20090000):
                    return None
                name = data_name(sym, a)
                ext[name] = f"extern {WIDTH[ops[i + 2][0]]} {name};"
                body.append(f"\t{name} = {k:#x};")
                i += 3
                continue
            return None
        if mn == "bl" and not leaf:
            t = BL.match(op)
            if not t:
                return None
            a = int(t.group(1), 16)
            callee = sym.code_name(a) or f"FUN_{a:08x}"
            calls.append((callee, 0))
            body.append(f"\t{callee}();")
            i += 1
            continue
        if not leaf and (mn, op) == ("pop", "{r4,pc}") and i == len(ops) - 1:
            return body, ext, calls
        if leaf and (mn, op) == ("bx", "lr") and i == len(ops) - 1:
            return (body, ext, calls) if not calls else None
        return None
    return None


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    out = Path(args[0])
    rng = None
    maxsz = 40
    if "--range" in sys.argv:
        lo, hi = sys.argv[sys.argv.index("--range") + 1].split("-")
        rng = (int(lo, 16), int(hi, 16))
    if "--max-size" in sys.argv:
        maxsz = int(sys.argv[sys.argv.index("--max-size") + 1])
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    sym = me3k.Symbolizer(syms)
    rows = me3k.ghidra_insns()
    done = matched()
    funcs = []
    import csv
    for r in csv.DictReader(open(me3k.RE / "out" / "functions.csv")):
        e = int(r["entry"], 16)
        if e in done or int(r["size"]) > maxsz or (rng and not rng[0] <= e < rng[1]):
            continue
        name = sym.code_name(e) or r["name"]
        if name.startswith("thunk_"):
            continue
        try:
            ins = me3k.function_insns(rows, e)
        except Exception:
            continue
        g = gen(fw, sym, ins, e)
        if g is not None:
            funcs.append((e, name, g))
    defined = {n for _, n, _ in funcs}
    exts, protos = {}, set()
    for _, _, (body, ext, calls) in funcs:
        exts.update(ext)
        protos.update(c for c, _ in calls if c not in defined)
    lines = ["/* Generated by tools/simplegen.py: trivial handlers (store a constant, call). */",
             "#include <stdint.h>", ""]
    lines += sorted(exts.values())
    lines += [f"extern void {p}();" for p in sorted(protos)]
    lines += [f"void {n}(void);" for _, n, _ in funcs]
    lines.append("")
    for e, name, (body, ext, calls) in sorted(funcs):
        lines += [f"/* 0x{e:05X} */", f"void {name}(void)", "{"] + body + ["}", ""]
    out.write_text("\n".join(lines), newline="\n")
    print(f"simplegen: {len(funcs)} functions -> {out}")
    if "--drop-mismatch" in sys.argv:
        rel = out.resolve().relative_to((me3k.RE / "src").resolve()).as_posix()
        res = subprocess.run([sys.executable, str(me3k.DECOMP / "verify.py"), rel, "-v"],
                             capture_output=True, text=True)
        bad = set(re.findall(r"MISMATCH\s+(\S+)", res.stdout))
        if bad:
            keep = [f for f in funcs if f[1] not in bad]
            print(f"  dropping {len(bad)} mismatches: {', '.join(sorted(bad))}")
            # regenerate without them
            sys.argv = [a for a in sys.argv if a != "--drop-mismatch"]
            text = out.read_text()
            for _, n, _ in funcs:
                if n in bad:
                    text = re.sub(rf"/\* 0x[0-9A-F]+ \*/\nvoid {re.escape(n)}\(void\)\n\{{\n(?:.*\n)*?\}}\n\n", "", text)
                    text = text.replace(f"void {n}(void);\n", "")
            out.write_text(text, newline="\n")


if __name__ == "__main__":
    main()
