# SPDX-License-Identifier: 0BSD
"""Settings map: every menu editor that uses the shared number editor (g_numEdit), firmware-wide.

For each editor screen: its title texts, max/min/decimals/unit, where the initial value comes
from, the apply callback, what the apply callback stores (RAM globals) and which EEPROM
addresses it saves (Eeprom_Write calls in the apply function or the save functions it calls,
one level down).

usage: python tools/initial_decompilation/settings.py [--md out.md]
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import argparse
import re
from collections import defaultdict

import me3k
import menumap
from callargs import fmt

FIELDS = {0x0: "max", 0x4: "min", 0x8: "value", 0xC: "dec", 0xE: "col", 0xF: "row",
          0x10: "options", 0x14: "unit", 0x18: "apply"}
RAM = (0x10000000, 0x20090000)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--md")
    a = ap.parse_args()
    fw = me3k.firmware()
    syms, _ = me3k.load_symbols()
    sym = me3k.Symbolizer(syms)
    rows = me3k.ghidra_insns()
    ed = syms["g_numEdit"].addr
    ew = syms["Eeprom_Write"].addr
    byfn = defaultdict(list)
    for r in rows:
        byfn[r.function or f"?{r.addr:X}"].append(r)
    by_entry = {ins[0].addr: ins for ins in byfn.values()}

    def stores(ins):
        return menumap.scan(fw, sym, ins, 0, 1, 0, [], RAM[0], RAM[1])

    def adr_strings(ins):
        out = []
        for i in ins:
            m = re.match(r"r\d+,\[0x([0-9a-f]+)\]$", i.operands)
            if i.mnemonic.startswith("adr") and m:
                s = me3k.c_string(fw, int(m.group(1), 16), 20)
                if s:
                    out.append(s)
        return out

    def ee_saves(e, depth=1):
        found = []

        def hook(i, tgt, args):
            if tgt == ew and args["r1"].is_const() and args["r1"].c() < 0x4000:
                found.append(f"0x{args['r1'].c():04X}/{fmt(fw, sym, args['r2'])}")
            elif tgt and depth and tgt in by_entry and tgt != e:
                found.extend(ee_saves(tgt, depth - 1))
        menumap.scan(fw, sym, by_entry.get(e, []), 0, 1, 0, [], 0, 0, on_call=hook)
        return found

    out = []
    for e, ins in sorted(by_entry.items()):
        res = stores(ins)
        f = {}
        for _, t in res:
            m = re.match(r"(\S+) = (.*?)  \((\w)\)$", t)
            if not m:
                continue
            n = m.group(1)
            base, _, off = n.partition("+0x")
            if base == "g_numEdit":
                f[FIELDS.get(int(off or "0", 16), n)] = m.group(2)
        if not f:
            continue
        if "apply" not in f:          # editors whose OK handler saves directly
            oks = [re.match(r"\[.*\]\.ok = (\S+)$", t) for _, t in
                   menumap.scan(fw, sym, ins, syms["g_menu"].addr, 20, 64, ["ok", "back", "up", "down", "text"], 0, 0)]
            oks = [m.group(1) for m in oks if m and m.group(1) in syms and m.group(1) not in
                   ("NumEdit_Ok", "Menu_Nop")]
            if not oks:
                continue
            f["apply"] = oks[0]
        name = sym.code_name(e) or f"FUN_{e:08x}"
        texts = menumap.texts(fw, ins)
        unit = f.get("unit", "")
        if not unit or unit.startswith("?"):
            units = adr_strings(ins)
            unit = units[0] if units else unit
        apply = f["apply"]
        targets, saves = [], []
        if apply in syms:
            ae = syms[apply].addr
            for _, t in stores(by_entry.get(ae, [])):
                m = re.match(r"(\S+) = (.*?)  \((\w)\)$", t)
                if m and not m.group(1).startswith(("g_menu", "g_numEdit")):
                    targets.append(f"{m.group(1)}={m.group(2)}")
            saves = ee_saves(ae)
        row = (name, " | ".join(texts)[:60], f.get("min", ""), f.get("max", ""), f.get("dec", ""), unit,
               f.get("value", ""), apply, "; ".join(dict.fromkeys(targets)), ", ".join(dict.fromkeys(saves)))
        out.append(row)
        print(f"{row[0]:<24} {row[1][:40]:<40} [{row[2]}..{row[3]} d{row[4]} {row[5]}] v={row[6][:30]:<30} "
              f"apply={row[7]} -> {row[8][:60]}  ee={row[9]}")
    if a.md:
        with open(a.md, "w", encoding="utf-8", newline="\n") as fh:
            fh.write("| screen | texts | min | max | dec | unit | initial value | apply | apply stores | EEPROM |\n")
            fh.write("|---|---|---|---|---|---|---|---|---|---|\n")
            for row in out:
                fh.write("| " + " | ".join(c.replace("|", "/") for c in row) + " |\n")


if __name__ == "__main__":
    main()
