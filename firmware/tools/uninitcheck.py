# SPDX-License-Identifier: 0BSD
"""Find scalar locals that can be read before they are written (undefined behaviour that GCC
uses to drop code without any warning, e.g. the table read of LCD_IconArrowLeft).

Every source is compiled with -ftrivial-auto-var-init=zero and -fdump-tree-ssa (the first dump
in SSA form, before any folding). There every scalar local without an initialiser starts as
`x_N = .DEFERRED_INIT (...)`; when that x_N is used anywhere (directly or through a PHI), some
path reads the variable before any assignment: exactly the values the optimiser is free to
invent. (Later dumps do not show it any more: the value is folded and the code removed.) Locals that live in memory (arrays, structs,
anything whose address is passed to a callee) are not folded by GCC: the generated code reads the
stack like the original does, so they are only counted.

usage: uninitcheck.py [--opt Og] [--only regex] [--define NAME]...   -> build/uninitcheck.txt, exit 1 if any
--define: a build option (gccbuild --define), so that the code of CE_SOFT_LOG / CE_CAN_MONITOR is checked too.
Guardrails: per-compile timeout, 8 workers, dumps in gcc/build/uninit (overwritten).
"""
import concurrent.futures as cf
import os
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import gccbuild

RE = gccbuild.RE


def scan(src, opt, outdir, defs=()):
    stem = src.relative_to(RE).as_posix().replace("/", "__").rsplit(".", 1)[0]
    dump = outdir / (stem + ".ssa")
    cmd = [gccbuild.GCC] + [f for f in gccbuild.COMMON if f != "-g"] + [
        "-" + opt, *defs, "-ftrivial-auto-var-init=zero", "-fdump-tree-ssa=" + str(dump), "-c", str(src),
        "-o", os.devnull]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=180)
    if r.returncode or not dump.exists():
        return src, None, r.stderr[-300:]
    hits, mem = [], 0
    text = dump.read_text(errors="replace")
    for part in re.split(r"(?m)^;; Function ", text)[1:]:
        fn = part.split(" ", 1)[0]
        for m in re.finditer(r'(?m)^\s*(\w+_\d+) = \.DEFERRED_INIT \(.*&"(\w+)"', part):
            ssa = m.group(1)
            uses = len(re.findall(r"(?<![\w.])%s(?![\w])" % re.escape(ssa), part)) - 1
            if uses > 0:
                hits.append((fn, m.group(2)))
        mem += len(re.findall(r'(?m)^\s*\w+ = \.DEFERRED_INIT', part))
    return src, (hits, mem), ""


def main():
    av = sys.argv[1:]
    opt = av[av.index("--opt") + 1] if "--opt" in av else "Og"
    only = re.compile(av[av.index("--only") + 1]) if "--only" in av else None
    defs = ["-D" + av[i + 1] for i, a in enumerate(av[:-1]) if a == "--define"]
    outdir = RE / "gcc" / "build" / "uninit"
    outdir.mkdir(parents=True, exist_ok=True)
    srcs = [s for s in gccbuild.sources() if s.suffix == ".c" and (not only or only.search(s.as_posix()))]
    out, mem = [], 0
    with cf.ThreadPoolExecutor(max_workers=8) as ex:
        for src, res, err in ex.map(lambda s: scan(s, opt, outdir, defs), srcs):
            if res is None:
                print("ERROR", src.name, err)
                return 2
            mem += res[1]
            out += ["%-34s %-14s %s" % (fn, var, src.name) for fn, var in res[0]]
    out = sorted(set(out))
    ok = {}
    rv = RE / "config" / "uninit_reviewed.txt"
    if rv.exists():
        for l in rv.read_text().splitlines():
            f = l.split("	")
            if len(f) >= 3 and not l.startswith("#"):
                ok[(f[0], f[1])] = f[2]
    reviewed = [l for l in out if tuple(l.split()[:2]) in ok]
    out = [l for l in out if tuple(l.split()[:2]) not in ok]
    print("%d reviewed cases (config/uninit_reviewed.txt)" % len(reviewed))
    (RE / "build" / "uninitcheck.txt").write_text("\n".join(out) + ("\n" if out else ""))
    print("%d files: %d register variables can be read before they are written (build/uninitcheck.txt); "
          "%d in-memory locals (arrays, structs, out-parameters) are not folded by the compiler; the shipped "
          "build zero-initialises them (-ftrivial-auto-var-init=zero)" % (len(srcs), len(out), mem))
    for l in out:
        print("  " + l)
    return 1 if out else 0


if __name__ == "__main__":
    sys.exit(main())
