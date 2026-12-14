# SPDX-License-Identifier: 0BSD
"""Stores into a table of handlers (default g_menu, 20-byte records), firmware-wide.

Each function is scanned linearly with a small register tracker: every register holds a linear
form (constant + coef*term, where a term is a loaded memory location such as
'[g_menuLast]' or an unknown register '?r5'). A store whose address falls inside the table
prints as  entry[<index expr>].<field> = <value>  with the value resolved to a function name
when it is a code pointer. Branches are ignored (fine for armcc -O0 code, which reloads
constants for every statement), so treat odd results as hints.

Stores to the extra byte globals given with --var (default: g_menuSel / g_menuLast) are
listed too, so a screen's 'select line N' assignments show up next to its handler installs.

usage: python tools/initial_decompilation/menumap.py [--table SYM] [--rec N] [--count N] [--fields ok,back,up,down,x]
                               [--var SYM[+span]] [--fn NAME|0xADDR ...] [--by-handler]
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import argparse
import re
from collections import defaultdict

import me3k

REG = r"(r\d+|sp|lr|pc|r1[0-2])"
POOL = re.compile(r"^(r\d+),\[0x([0-9a-f]+)\]$")
IMM = re.compile(r"^(r\d+),#(-?0x[0-9a-f]+|-?\d+)$")
MOVR = re.compile(r"^(r\d+),(r\d+)$")
ADD3 = re.compile(r"^(r\d+),(r\d+),(r\d+)(?:,\s*lsl #(0x[0-9a-f]+|\d+))?$")
ADD2 = re.compile(r"^(r\d+),(r\d+)$")
ADDI = re.compile(r"^(r\d+),(r\d+),#(-?0x[0-9a-f]+|-?\d+)$")
ADDI2 = re.compile(r"^(r\d+),#(-?0x[0-9a-f]+|-?\d+)$")
LSL = re.compile(r"^(r\d+),(r\d+),#(0x[0-9a-f]+|\d+)$")
MEM_OFF = re.compile(r"^(r\d+),\[(r\d+|sp)(?:,#(-?0x[0-9a-f]+|-?\d+))?\](!?)$")
MEM_IDX = re.compile(r"^(r\d+),\[(r\d+),(r\d+)(?:,\s*lsl #(0x[0-9a-f]+|\d+))?\]$")
MEM_POST = re.compile(r"^(r\d+),\[(r\d+)\],#(-?0x[0-9a-f]+|-?\d+)$")


def num(s):
    return int(s, 0)


class Lin(dict):
    """term -> coefficient; term '1' is the constant."""

    @staticmethod
    def const(v):
        return Lin({"1": v})

    @staticmethod
    def term(t):
        return Lin({t: 1})

    def c(self):
        return self.get("1", 0)

    def is_const(self):
        return all(k == "1" for k in self)

    def __add__(self, o):
        r = Lin(self)
        for k, v in o.items():
            r[k] = r.get(k, 0) + v
            if r[k] == 0 and k != "1":
                del r[k]
        return r

    def scale(self, n):
        return Lin({k: v * n for k, v in self.items()})


def expr(lin, div=1):
    parts = []
    for k, v in sorted(lin.items(), key=lambda kv: kv[0] != "1"):
        if k == "1":
            if v // div:
                parts.append(str(v // div))
            continue
        q = v / div
        q = int(q) if q == int(q) else q
        parts.append(k if q == 1 else f"{q}*{k}")
    return " + ".join(parts) or "0"


def scan(fw, sym, ins, table, rec, count, fields, varlo, varhi, new_handlers=None, owner="", on_call=None):
    """Track registers through ins; report table/var stores. on_call(insn, target, args) is called
    at every BL with args = {"r0".."r3": Lin} (target None for BLX)."""
    regs = {}
    out = []
    tlo, thi = table, table + rec * count

    # callee-saved registers written more than once are variables (loop counters, locals)
    writes = defaultdict(int)
    for i in ins:
        d = i.operands.split(",", 1)[0]
        if re.fullmatch(r"r([4-9]|1[01])", d) and not i.mnemonic.startswith(("str", "cmp", "tst", "push", "pop", "b")):
            writes[d] += 1
    var_regs = {r for r, n in writes.items() if n > 1}

    def get(r):
        if r == "sp":
            return Lin.term("sp")
        if r in var_regs:
            return Lin.term(r)
        return regs.get(r) or Lin.term(f"?{r}")

    def loaded(addr_lin, width):
        lang = [k for k in addr_lin if k.startswith("[g_language")]
        if len(addr_lin) == 2 and lang and addr_lin[lang[0]] == 4:
            s = me3k.lang_text(fw, addr_lin.c())
            if s is not None:
                return Lin.term(f'txt"{s.strip()}"')
        if addr_lin.is_const():
            a = addr_lin.c()
            return Lin.term(f"[{sym.data_name(a) or hex(a)}]")
        return Lin.term(f"[{expr(addr_lin)}]")

    def value_name(v):
        if v.is_const():
            w = v.c()
            n = sym.code_name(w) if w & 1 else None
            if n:
                return n
            if me3k.in_flash(fw, w & ~1) and w & 1:
                return f"FUN_{w & ~1:08x}"
            return hex(w) if w > 9 else str(w)
        return expr(v)

    def store(r, addr, insn, width):
        a = addr.c()
        if tlo <= a < thi:
            off = a - tlo
            idx = Lin(addr)
            idx["1"] = off // rec * rec
            if idx["1"] == 0 and len(idx) > 1:
                del idx["1"]
            field = off % rec
            fname = fields[field // 4] if field % 4 == 0 and field // 4 < len(fields) else f"+0x{field:X}"
            v = get(r)
            if new_handlers is not None and v.is_const() and v.c() & 1 and me3k.in_flash(fw, v.c()) \
                    and not sym.code_name(v.c()):
                new_handlers.setdefault(v.c() & ~1, set()).add(owner)
            out.append((insn.addr, f"[{expr(idx, rec)}].{fname} = {value_name(get(r))}"))
        elif varlo <= a < varhi and addr.is_const():
            out.append((insn.addr, f"{sym.data_name(a)} = {value_name(get(r))}  ({width})"))

    for i in ins:
        m, o = i.mnemonic, i.operands.replace(" ", "") if "lsl" not in i.operands else i.operands
        base = m.rstrip("s").split(".")[0] if m not in ("movs", "adds", "subs", "lsls") else m[:-1]
        if base == "ldr" and POOL.match(o):
            d, a = POOL.match(o).groups()
            regs[d] = Lin.const(me3k.word(fw, int(a, 16)))
            continue
        if base.startswith("adr"):
            mm = re.match(r"^(r\d+),\[?0x([0-9a-f]+)\]?$", o)
            if mm:
                regs[mm.group(1)] = Lin.const(int(mm.group(2), 16))
                continue
        if base == "add":
            mm = re.match(r"^(r\d+),sp,#(0x[0-9a-f]+|\d+)$", o)
            if mm:
                regs[mm.group(1)] = Lin.term("sp") + Lin.const(num(mm.group(2)))
                continue
        if base == "mov" and re.match(r"^(r\d+),sp$", o):
            regs[o.split(",")[0]] = Lin.term("sp")
            continue
        if base in ("mov", "movw") and IMM.match(o):
            d, v = IMM.match(o).groups()
            regs[d] = Lin.const(num(v))
            continue
        if base == "mov" and MOVR.match(o):
            d, s = MOVR.match(o).groups()
            regs[d] = get(s)
            continue
        if base in ("uxtb", "uxth", "sxtb", "sxth") and MOVR.match(o):
            d, s = MOVR.match(o).groups()
            regs[d] = get(s)
            continue
        if base == "add":
            mm = ADD3.match(o)
            if mm:
                d, a, b, sh = mm.groups()
                regs[d] = get(a) + get(b).scale(1 << (num(sh) if sh else 0))
                continue
            mm = ADDI.match(o)
            if mm:
                d, a, v = mm.groups()
                regs[d] = get(a) + Lin.const(num(v))
                continue
            mm = ADDI2.match(o)
            if mm:
                d, v = mm.groups()
                regs[d] = get(d) + Lin.const(num(v))
                continue
            mm = ADD2.match(o)
            if mm:
                d, s = mm.groups()
                regs[d] = get(d) + get(s)
                continue
        if base == "sub":
            mm = ADDI.match(o)
            if mm:
                d, a, v = mm.groups()
                regs[d] = get(a) + Lin.const(-num(v))
                continue
            mm = ADDI2.match(o)
            if mm:
                d, v = mm.groups()
                regs[d] = get(d) + Lin.const(-num(v))
                continue
        if base == "lsl" and LSL.match(o):
            d, s, n = LSL.match(o).groups()
            regs[d] = get(s).scale(1 << num(n))
            continue
        if m.startswith("str"):
            width = "b" if m.startswith("strb") else "h" if m.startswith("strh") else "w"
            mm = MEM_OFF.match(o)
            if mm:
                r, b, off, wb = mm.groups()
                store(r, get(b) + Lin.const(num(off) if off else 0), i, width)
                continue
            mm = MEM_IDX.match(o)
            if mm:
                r, b, x, sh = mm.groups()
                store(r, get(b) + get(x).scale(1 << (num(sh) if sh else 0)), i, width)
                continue
            mm = MEM_POST.match(o)
            if mm:
                store(mm.group(1), get(mm.group(2)), i, width)
                continue
            continue
        if m.startswith("ldr"):
            mm = MEM_OFF.match(o)
            if mm:
                d, b, off, _ = mm.groups()
                regs[d] = loaded(get(b) + Lin.const(num(off) if off else 0), m)
                continue
            mm = MEM_IDX.match(o)
            if mm:
                d, b, x, sh = mm.groups()
                regs[d] = loaded(get(b) + get(x).scale(1 << (num(sh) if sh else 0)), m)
                continue
        if m.startswith(("bl", "blx")):
            if on_call:
                tgt = int(o, 16) if re.fullmatch(r"0x[0-9a-f]+", o) else None
                on_call(i, tgt, {r: get(r) for r in ("r0", "r1", "r2", "r3")})
            for r in ("r0", "r1", "r2", "r3", "r12"):
                regs.pop(r, None)
            continue
        # anything else that writes a register: forget it
        d = o.split(",", 1)[0]
        if re.fullmatch(r"r\d+", d) and not m.startswith(("cmp", "cmn", "tst", "teq", "b", "push", "pop", "str", "tbb", "tbh")):
            regs[d] = Lin.term(f"?{d}@{i.addr - ins[0].addr:X}")
    return out


def texts(fw, ins):
    seen = []
    for i in ins:
        mm = POOL.match(i.operands) if i.mnemonic.startswith("ldr") else None
        if mm:
            w = me3k.word(fw, int(mm.group(2), 16))
            s = me3k.c_string(fw, w, 40) or me3k.lang_text(fw, w)
            if s and s.strip() and s not in seen:
                seen.append(s.strip())
    return seen


def tree(fw, sym, syms, byfn, table, a, fields, varlo, varhi):
    by_entry = {ins[0].addr: ins for ins in byfn.values()}
    name_of = lambda e: sym.code_name(e) or f"FUN_{e:08x}"
    installs = {}                      # entry -> [(field, idx expr, handler entry)]
    for e, ins in by_entry.items():
        res = scan(fw, sym, ins, table, a.rec, a.count, fields, varlo, varhi)
        items = []
        for _, t in res:
            m = re.match(r"\[(.*)\]\.(\w+) = (\S+)$", t)
            if m and m.group(3) in syms:
                items.append((m.group(2), m.group(1), syms[m.group(3)].addr))
        if items:
            installs[e] = items
    BL = re.compile(r"^0x([0-9a-f]+)$")

    def callees(e):
        out = []
        for i in by_entry.get(e, []):
            if i.mnemonic in ("bl", "b.w") and BL.match(i.operands):
                t = int(i.operands, 16)
                if t != e and t not in out:
                    out.append(t)
        return out

    gate = syms.get("g_pwdOkScreen")

    def gated(e):
        """screen stored to g_pwdOkScreen by e (opened after the password prompt)."""
        if not gate:
            return []
        out = []
        for _, t in scan(fw, sym, by_entry.get(e, []), table, a.rec, a.count, fields, gate.addr, gate.addr + 4):
            m = re.match(r"g_pwdOkScreen = (\S+)", t)
            if m and m.group(1) in syms:
                out.append(syms[m.group(1)].addr)
        return out

    def opened(h):
        """installers reached from handler h: itself, or via up to 2 calls; password targets too."""
        if h in installs:
            return [h]
        found = []
        for c in [h] + callees(h):
            for g in gated(c):
                if g in installs and g not in found:
                    found.append(g)
        for c in callees(h):
            if c in installs:
                if not (found and c == syms.get("Menu_Password", gate).addr):
                    found.append(c)
            else:
                for d in callees(c):
                    for g in gated(d):
                        if g in installs and g not in found:
                            found.append(g)
                    if d in installs and d not in found and not (found and d == syms.get("Menu_Password", gate).addr):
                        found.append(d)
        return found

    root, _ = me3k.resolve_function(a.tree, syms)[1], None
    seen = set()

    def show(e, depth, indent):
        title = " | ".join(texts(fw, by_entry.get(e, [])))[:110]
        mark = " (see above)" if e in seen else ""
        print(f"{indent}{name_of(e)}{mark}  {title}")
        if e in seen or depth >= a.depth:
            return
        seen.add(e)
        groups = defaultdict(list)
        for field, idx, h in installs.get(e, []):
            if field in ("ok", "back") or field not in ("up", "down"):
                groups[(field, h)].append(idx)
        for (field, h), idxs in groups.items():
            targets = [t for t in opened(h) if t != e]
            if not targets:
                continue
            for t in targets:
                print(f"{indent}  {field}[{','.join(sorted(set(idxs)))[:20]}] via {name_of(h)} ->")
                show(t, depth + 1, indent + "    ")

    show(root, 0, "")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--table", default="g_menu")
    ap.add_argument("--rec", type=lambda s: int(s, 0), default=20)
    ap.add_argument("--count", type=lambda s: int(s, 0), default=64)
    ap.add_argument("--fields", default="ok,back,up,down,text")
    ap.add_argument("--var", default="g_menuSel+4", help="SYM[+span]: byte globals to list stores to")
    ap.add_argument("--fn", nargs="*", help="only these functions")
    ap.add_argument("--by-handler", action="store_true", help="index: handler -> installers")
    ap.add_argument("--strings", action="store_true", help="also list strings each function loads")
    ap.add_argument("--tree", metavar="FN", help="screen tree from this installer: handler -> screens it opens")
    ap.add_argument("--depth", type=int, default=6)
    ap.add_argument("--new-handlers", metavar="TSV",
                    help="write handler addresses that have no code symbol yet (names TSV for set_symbols)")
    a = ap.parse_args()

    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    sym = me3k.Symbolizer(syms)
    rows = me3k.ghidra_insns()
    table = syms[a.table].addr if a.table in syms else int(a.table, 16)
    vname, _, span = a.var.partition("+")
    varlo = syms[vname].addr if vname in syms else (int(vname, 16) if vname else 0)
    varhi = varlo + (int(span, 0) if span else 1) if vname else 0
    fields = a.fields.split(",")

    byfn = defaultdict(list)
    prev = None
    for r in rows:
        key = r.function
        if not key:              # code outside Ghidra functions: one block per contiguous run
            if prev is None or prev.function or r.addr != prev.addr + prev.size:
                run = r.addr
            key = f"(no function) 0x{run:05X}"
        byfn[key].append(r)
        prev = r
    want = None
    if a.fn:
        want = {me3k.resolve_function(f, syms)[0] for f in a.fn}
    if a.tree:
        return tree(fw, sym, syms, byfn, table, a, fields, varlo, varhi)
    handlers = defaultdict(set)
    new_handlers = {}
    for fn, ins in byfn.items():
        name = sym.code_name(ins[0].addr) or fn or f"(no function) 0x{ins[0].addr:05X}"
        if want and name not in want and fn not in want:
            continue
        res = scan(fw, sym, ins, table, a.rec, a.count, fields, varlo, varhi, new_handlers, name)
        if not res or not any("]." in t for _, t in res) and not want:
            continue
        if a.strings:
            seen = []
            for i in ins:
                mm = POOL.match(i.operands) if i.mnemonic.startswith("ldr") else None
                if mm:
                    w = me3k.word(fw, int(mm.group(2), 16))
                    s = me3k.c_string(fw, w, 40) or me3k.lang_text(fw, w)
                    if s and s not in seen:
                        seen.append(s)
            res.append((ins[0].addr, "strings: " + " | ".join(repr(s) for s in seen)))
        if a.by_handler:
            for _, t in res:
                if " = " in t and "]." in t:
                    handlers[t.split(" = ", 1)[1]].add(name)
            continue
        print(f"== {name} @0x{ins[0].addr:05X}")
        for addr, t in res:
            print(f"  +{addr - ins[0].addr:<4X} {t}")
    for h, fns in sorted(handlers.items()):
        print(f"{h:<24} <- {', '.join(sorted(fns))}")
    if a.new_handlers:
        with open(a.new_handlers, "w", encoding="utf-8", newline="\n") as f:
            for addr, by in sorted(new_handlers.items()):
                f.write(f"0x{addr:X}\tFUN_{addr:08x}\tcode\t{a.table} handler, installed by {', '.join(sorted(by))}\n")
        print(f"{len(new_handlers)} handlers without a code symbol -> {a.new_handlers}")


if __name__ == "__main__":
    main()
