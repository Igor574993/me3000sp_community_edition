# SPDX-License-Identifier: 0BSD
"""Find where the functions of a compiled C file (typically library source) sit in the firmware.

  libmatch.py <file.c> <lo-hi> [--tsv out.tsv] [--min 0.6] [-I dir ...]

Compiles the file (calibrated flags, extra include dirs with -I), then compares every function
with every firmware function entry (out\\functions.csv) inside lo-hi: bytes covered by a
relocation are masked, the score is the share of identical bytes over the longer of the two.
Prints per compiled function the best entry: EXACT (same size, all unmasked bytes equal),
or the score. With --tsv, writes `addr name code` rows for the EXACT ones (for set_symbols.py).
Branch targets are not checked here: run verify.py once the names are in symbols.txt.
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import argparse
import subprocess
import sys
from pathlib import Path

import me3k
from strings import load_functions


def masked_bytes(sec) -> tuple[bytes, bytearray]:
    mask = bytearray(len(sec.data))
    for r in sec.relocs:
        for i in range(4):
            if r.offset + i < len(mask):
                mask[r.offset + i] = 1
    return bytes(sec.data), mask


def score(data, mask, fw, off) -> float:
    n = len(data)
    same = sum(1 for i in range(n) if mask[i] or (off + i < len(fw) and data[i] == fw[off + i]))
    return same / n


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("src")
    ap.add_argument("range")
    ap.add_argument("--tsv")
    ap.add_argument("--min", type=float, default=0.6)
    ap.add_argument("-I", action="append", default=[])
    a = ap.parse_args()
    lo, _, hi = a.range.partition("-")
    lo, hi = int(lo, 0), int(hi, 0)
    src = Path(a.src).resolve()
    obj = me3k.OBJ_DIR / "libmatch" / (src.stem + ".o")
    obj.parent.mkdir(parents=True, exist_ok=True)
    cmd = [str(me3k.ARMCC_BIN / "armcc.exe"), *me3k.CFLAGS, *me3k.INCLUDES,
           *[f"-I{d}" for d in a.I], f"-I{src.parent}", "-o", str(obj), str(src)]
    p = subprocess.run(cmd, capture_output=True, text=True, env=me3k.tool_env())
    for l in (p.stdout + p.stderr).splitlines():
        if "Error" in l:
            print(l)
    if p.returncode != 0:
        raise SystemExit("armcc failed")
    fw = me3k.firmware()
    funcs = [(lo_, hi_, n) for lo_, hi_, n in load_functions() if lo <= lo_ < hi]
    sizes = {f[0]: f[1] - f[0] + 1 for f in funcs}
    secs = list(me3k.read_object(obj).values())
    rows, exact = [], []
    taken: dict[int, str] = {}
    for sec in secs:
        data, mask = masked_bytes(sec)
        best = (0.0, None)
        for entry, _, name in funcs:
            fsize = sizes[entry]
            # cheap prefilter: sizes within 25% (the compiled size includes the literal pool)
            if abs(fsize - len(data)) > max(16, len(data) // 4):
                continue
            s = score(data, mask, fw, entry - me3k.FLASH_BASE) * min(len(data), fsize + 64) / max(len(data), fsize)
            if s > best[0]:
                best = (s, (entry, name))
        s, hit = best
        if hit and score(data, mask, fw, hit[0] - me3k.FLASH_BASE) == 1.0:
            tag = "EXACT"
            exact.append((hit[0], sec.name))
            if hit[0] in taken:
                tag = f"EXACT (also {taken[hit[0]]})"
            taken[hit[0]] = sec.name
        elif hit and s >= a.min:
            tag = f"{s:.2f}"
        else:
            tag, hit = "-", None
        where = f"0x{hit[0]:05X} {hit[1]}" if hit else ""
        rows.append((sec.name, len(data), tag, where))
    for name, n, tag, where in sorted(rows, key=lambda r: (r[2] != "EXACT" and not r[2].startswith("EXACT"), r[3])):
        print(f"{name:<24} {n:5}  {tag:<8} {where}")
    print(f"{len(exact)} exact / {len(secs)} functions")
    if a.tsv:
        Path(a.tsv).write_text("".join(f"0x{addr:X}\t{name}\tcode\n" for addr, name in sorted(exact)))
        print(f"wrote {a.tsv}")


if __name__ == "__main__":
    sys.exit(main())
