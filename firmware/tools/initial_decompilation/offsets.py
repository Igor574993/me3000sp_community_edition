# SPDX-License-Identifier: 0BSD
"""Struct layout finder: every access to a global through its literal-pool address, firmware-wide.

For each function it follows registers loaded with an address inside [sym, sym+span) through
moves / adds until they are overwritten, and records each [reg,#off] load or store: offset,
width (u8/s8/u16/s16/u32/u64), read/write counts, bit-field ops (UBFX/BFI/LSRS on the loaded
value), indexed accesses ([rN,rM,lsl #k] = array), and the address being passed to a call.
Straight-line tracking (state is dropped at branch targets), so a few accesses can be missed;
the report is for laying out a struct, verify.py remains the proof.

usage: python tools/initial_decompilation/offsets.py <symbol|0xaddr> [--span 0xNN] [--funcs]
  --span   bytes to cover (default: up to the next data symbol, max 0x200)
  --funcs  list functions per offset in full (default: first 4)
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re
import sys
from collections import defaultdict

import me3k

MEM = re.compile(r"^(ldr|str)(b|h|sb|sh|d|ex|exb|exh)?(\.w)?$")
ADDR = re.compile(r"\[(r\d+|sp|lr|ip)(?:,#(-?0x[0-9a-f]+|-?\d+))?\](!?)")
IDX = re.compile(r"\[(r\d+),(r\d+)(?:,lsl #(0x[0-9a-f]+|\d+))?\]")
POOL = re.compile(r"\[0x([0-9a-f]+)\]$")
REG = re.compile(r"^(r\d+|sp|lr|ip|pc)")
NO_DEST = {"cmp", "cmn", "tst", "teq", "cbz", "cbnz", "push", "nop", "bx", "it", "ite", "itt",
           "itte", "ittt", "itee", "ite", "dmb", "dsb", "isb", "svc", "bkpt", "cpsid", "cpsie"}
WIDTH = {None: "u32", "b": "u8", "h": "u16", "sb": "s8", "sh": "s16", "d": "u64",
         "ex": "u32", "exb": "u8", "exh": "u16"}


def num(s):
    return int(s, 0) if s else 0


def regs_in_list(ops):
    m = re.search(r"\{(.*?)\}", ops)
    out = []
    if m:
        for part in m.group(1).split(","):
            part = part.strip()
            if "-" in part:
                a, b = part.split("-")
                out += [f"r{i}" for i in range(int(a[1:]), int(b[1:]) + 1)]
            else:
                out.append(part)
    return out


def analyse(fw, rows, lo, hi):
    acc = defaultdict(lambda: {"R": 0, "W": 0, "width": set(), "bits": set(), "funcs": []})
    notes = defaultdict(set)          # misc: indexed / passed
    by_fn = defaultdict(list)
    for r in rows:
        by_fn[r.function].append(r)
    for fn, ins in by_fn.items():
        fn = fn or "?"
        targets = set()
        for r in ins:
            m = re.search(r"0x([0-9a-f]+)$", r.operands)
            if m and (r.mnemonic.startswith("b") or r.mnemonic.startswith("cb")) and r.mnemonic not in ("bl", "blx", "bx", "bfi", "bic", "bics"):
                targets.add(int(m.group(1), 16))
        st = {}                       # reg -> offset from sym
        loaded = {}                   # reg -> offset its value was loaded from
        used = set()                  # regs already used as a memory base (stale at calls)
        for r in ins:
            if r.addr in targets:
                st.clear(); loaded.clear()
            mn = r.mnemonic.lower()
            base_mn = mn.split(".")[0]
            ops = r.operands
            dest = REG.match(ops).group(1) if REG.match(ops) else None
            pm = POOL.search(ops)
            if base_mn.startswith("ldr") and pm and me3k.in_flash(fw, int(pm.group(1), 16)):
                w = me3k.word(fw, int(pm.group(1), 16))
                st.pop(dest, None); loaded.pop(dest, None)
                used.discard(dest)
                if lo <= w < hi:
                    st[dest] = w - lo
                continue
            mm = MEM.match(base_mn) or MEM.match(mn)
            if mm:
                kind, wsuf = mm.group(1), mm.group(2)
                a = ADDR.search(ops)
                ix = IDX.search(ops)
                if a and a.group(1) in st:
                    used.add(a.group(1))
                    off = st[a.group(1)] + num(a.group(2))
                    e = acc[off]
                    e["R" if kind == "ldr" else "W"] += 1
                    e["width"].add(WIDTH.get(wsuf, "u32"))
                    if fn not in e["funcs"]:
                        e["funcs"].append(fn)
                    if kind == "ldr":
                        st.pop(dest, None)
                        loaded[dest] = off
                    elif dest in loaded and loaded[dest] == off:
                        pass
                    continue
                if ix and ix.group(1) in st:
                    notes[st[ix.group(1)]].add(f"indexed {WIDTH.get(wsuf, 'u32')} [i<<{num(ix.group(3))}] in {fn}")
                if kind == "ldr" and dest:
                    st.pop(dest, None); loaded.pop(dest, None)
                    if base_mn == "ldrd":
                        pass
                continue
            if base_mn in ("ubfx", "sbfx", "bfi", "lsrs", "lsr", "lsls", "lsl", "ands", "and", "tst"):
                p = [x.strip() for x in ops.split(",")]
                src = p[1] if base_mn != "tst" else p[0]
                if base_mn == "bfi" and p[0] in loaded:
                    acc[loaded[p[0]]]["bits"].add(f"w{num(p[2][1:])}:{num(p[3][1:])}")
                elif src in loaded and len(p) >= 3:
                    if base_mn in ("ubfx", "sbfx"):
                        acc[loaded[src]]["bits"].add(f"r{num(p[2][1:])}:{num(p[3][1:])}")
                    elif base_mn.startswith("lsr"):
                        acc[loaded[src]]["bits"].add(f">>{num(p[2][1:])}")
                    elif p[-1].startswith("#"):
                        acc[loaded[src]]["bits"].add(f"&{p[-1][1:]}")
            if base_mn in ("bl", "blx"):
                callee = ops
                m = re.match(r"0x([0-9a-f]+)", ops)
                if m:
                    callee = sym.code_name(int(m.group(1), 16)) or ops
                for reg in ("r0", "r1", "r2", "r3"):
                    if reg in st and reg not in used:
                        notes[st[reg]].add(f"&+0x{st[reg]:X} passed in {reg} to {callee} ({fn})")
                for reg in ("r0", "r1", "r2", "r3", "ip", "lr"):
                    st.pop(reg, None); loaded.pop(reg, None)
                continue
            if base_mn in ("pop", "ldm", "ldmia", "ldmfd"):
                for reg in regs_in_list(ops):
                    st.pop(reg, None); loaded.pop(reg, None)
                continue
            if base_mn in ("stm", "stmia", "stmea"):
                continue
            p = [x.strip() for x in ops.split(",")]
            if base_mn in ("mov", "movs") and len(p) == 2 and p[1] in st:
                st[p[0]] = st[p[1]]; loaded.pop(p[0], None); used.discard(p[0])
                continue
            if base_mn in ("add", "adds", "addw", "sub", "subs", "subw") and p and p[-1].startswith("#"):
                srcr = p[1] if len(p) == 3 else p[0]
                if srcr in st:
                    k = num(p[-1][1:])
                    st[p[0]] = st[srcr] + (k if base_mn.startswith("add") else -k)
                    loaded.pop(p[0], None); used.discard(p[0])
                    continue
            if base_mn.startswith("b") and base_mn not in ("bfi", "bic", "bics", "bfc"):
                continue
            if base_mn in NO_DEST or base_mn.startswith("str"):
                continue
            if dest:
                st.pop(dest, None); loaded.pop(dest, None)
    return acc, notes


def main():
    args = [a for i, a in enumerate(sys.argv[1:], 1) if not a.startswith("--") and sys.argv[i - 1] != "--span"]
    if not args:
        raise SystemExit(__doc__)
    global sym
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    sym = me3k.Symbolizer(syms)
    if args[0] in syms:
        name, lo = args[0], syms[args[0]].addr
    else:
        lo = int(args[0], 16)
        name = sym.data_name(lo) or f"0x{lo:X}"
    if "--span" in sys.argv:
        span = int(sys.argv[sys.argv.index("--span") + 1], 0)
    else:
        nxt = [a for a, _ in sym.data if a > lo]
        span = min((min(nxt) - lo) if nxt else 0x200, 0x200)
    rows = me3k.ghidra_insns()
    acc, notes = analyse(fw, rows, lo, lo + span)
    full = "--funcs" in sys.argv
    print(f"{name} @0x{lo:X}, span 0x{span:X}: {len(acc)} offsets accessed")
    for off in sorted(set(acc) | set(notes)):
        if off in acc:
            e = acc[off]
            fns = e["funcs"] if full else e["funcs"][:4]
            more = "" if full or len(e["funcs"]) <= 4 else f" +{len(e['funcs']) - 4} more"
            bits = f" bits {' '.join(sorted(e['bits']))}" if e["bits"] else ""
            print(f"  +0x{off:<4X} {'/'.join(sorted(e['width'])):<8} R{e['R']:<3} W{e['W']:<3}{bits:<22} "
                  f"{', '.join(fns)}{more}")
        ns = sorted(notes.get(off, ()))
        for n in (ns if full else ns[:4]):
            print(f"  +0x{off:<4X} {n}")
        if not full and len(ns) > 4:
            print(f"  +0x{off:<4X} ... {len(ns) - 4} more (--funcs)")


if __name__ == "__main__":
    main()
