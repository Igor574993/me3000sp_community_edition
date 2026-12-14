# SPDX-License-Identifier: 0BSD
"""Find ARM Compiler library code (armlib / microlib / fplib members) in the firmware.

Dumps each library archive once with fromelf (cached in build/lib_<archive>.txt), splits it into
code sections, and looks for every section whose bytes (relocated words masked) appear in the
firmware at the start of a function that is not matched yet. A library section is the original
object code itself, so a match here is the proof for that function: --record writes
config/libfuncs.tsv, and verify.py checks those patterns against ARM.bin (LIB lines).

usage: armlib.py [--libs mc_w,c_w,...] [--min N] [--tsv names.tsv] [--record] [--all]
  --all   also report sections found at addresses that are already matched / not function starts
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re
import subprocess
import sys
from pathlib import Path

import me3k

LIBDIR = me3k.ARMCC_BIN.parent / "lib" / "armlib"
DEFAULT_LIBS = "mc_w,mf_w,c_w,fz_ws,f_ws,fz_wm,m_ws,h_w"
RECORD = me3k.RE / "config" / "libfuncs.tsv"

_SEC = re.compile(r"^\*\* Section #\d+ '([^']+)' \((\w+)\)(.*)$")
_LINE = me3k._LINE
_REL = me3k._REL


class LibSec:
    def __init__(self, lib, member, name):
        self.lib, self.member, self.name = lib, member, name
        self.data = bytearray()
        self.mask = bytearray()
        self.labels = []           # (offset, name)
        self.relocs = []


def dump(lib: str) -> str:
    cache = me3k.RE / "build" / f"lib_{lib}.txt"
    if not cache.exists():
        cache.parent.mkdir(exist_ok=True)
        out = subprocess.run([str(me3k.ARMCC_BIN / "fromelf.exe"), "--cpu=Cortex-M3", "--text", "-c", "-r",
                              str(LIBDIR / f"{lib}.l")], capture_output=True, text=True, env=me3k.tool_env()).stdout
        cache.write_text(out)
    return cache.read_text()


def parse(lib: str) -> list[LibSec]:
    secs, member_secs = [], {}
    cur = rel_for = None
    member = 0
    for line in dump(lib).splitlines():
        if line.startswith("** ELF Header Information"):
            member += 1
            member_secs = {}
            cur = rel_for = None
            continue
        m = _SEC.match(line)
        if m:
            name, typ, flags = m.groups()
            cur = rel_for = None
            if typ == "SHT_PROGBITS" and "SHF_EXECINSTR" in flags:
                cur = LibSec(lib, member, name)
                member_secs[name] = cur
                secs.append(cur)
            elif typ == "SHT_REL" and name.startswith(".rel"):
                rel_for = member_secs.get(name[4:])
            continue
        if cur is not None:
            m = _LINE.match(line)
            if m:
                hx, mn = m.group(2), m.group(3)
                if mn.startswith("DCD"):
                    b = int(hx, 16).to_bytes(4, "little")
                elif mn.startswith("DCB"):
                    b = bytes([int(hx, 16)])
                elif len(hx) == 4:
                    b = int(hx, 16).to_bytes(2, "little")
                elif len(hx) == 8:
                    b = int(hx[:4], 16).to_bytes(2, "little") + int(hx[4:], 16).to_bytes(2, "little")
                else:
                    continue
                cur.data += b
                continue
            ml = re.match(r"^    ([A-Za-z_$][\w$.]*)$", line)
            if ml and not ml.group(1).startswith("$") and ml.group(1) != cur.name:
                cur.labels.append((len(cur.data), ml.group(1)))
        elif rel_for is not None:
            m = _REL.match(line)
            if m:
                rel_for.relocs.append((int(m.group(1), 16), m.group(2), m.group(3).strip()))
    for s in secs:
        s.mask = bytearray(len(s.data))
        for off, typ, _ in s.relocs:
            if typ == "R_ARM_NONE":
                continue
            for i in range(4):
                if off + i < len(s.mask):
                    s.mask[off + i] = 1
    return [s for s in secs if s.data]


def pattern_hex(data, mask) -> str:
    return "".join("??" if mask[i] else f"{data[i]:02x}" for i in range(len(data)))


def matches_at(fw, addr, data, mask) -> bool:
    st = addr - me3k.FLASH_BASE
    if st < 0 or st + len(data) > len(fw):
        return False
    return all(mask[i] or fw[st + i] == data[i] for i in range(len(data)))


def evidence(fw, addr, s, syms):
    """Bytes of proof for a section placed at addr: unmasked bytes + 4 per call whose firmware
    target is the named symbol. None if a call goes to a known symbol's wrong address."""
    if not matches_at(fw, addr, s.data, s.mask):
        return None
    ev = sum(1 for m in s.mask if not m)
    for off, typ, sym in s.relocs:
        if typ in ("R_ARM_THM_CALL", "R_ARM_THM_JUMP24"):
            fo = addr - me3k.FLASH_BASE + off
            hw1, hw2 = int.from_bytes(fw[fo:fo + 2], "little"), int.from_bytes(fw[fo + 2:fo + 4], "little")
            nop = fw[fo:fo + 4] == b"\xaf\xf3\x00\x80"
            if not nop and ((hw1 & 0xF800) != 0xF000 or (hw2 & 0xC000) != 0xC000 and (hw2 & 0xD000) != 0x9000):
                ev -= 2                              # not a BL / B.W: armlink inlined a tiny callee
                continue
            t = syms.get(sym)
            if t is None:
                continue
            fo = addr - me3k.FLASH_BASE + off
            if fw[fo:fo + 4] == b"\xaf\xf3\x00\x80":        # armlink turned a B.W to the next insn into nop.w
                got = addr + off + 4
            else:
                got = me3k.thumb_branch_target(fw, fo, addr + off)
            ev += 4 if got == t.addr else -4
    return ev


def todo_functions():
    import csv
    done = set()
    rep = me3k.RE / "build" / "verify_report.txt"
    for line in rep.read_text().splitlines():
        m = re.match(r"(MATCH|UNLINKED|LIB)\s+\S+\s+0x([0-9A-Fa-f]+)", line)
        if m:
            done.add(int(m.group(2), 16))
    fns = {}
    with open(me3k.RE / "out" / "functions.csv", newline="") as f:
        for row in csv.DictReader(f):
            a = int(row.get("entry") or row.get("address") or list(row.values())[1], 16)
            fns[a] = row
    return fns, done


def main():
    args = sys.argv[1:]
    opt = lambda k, d=None: args[args.index(k) + 1] if k in args else d
    libs = re.split(r"[,+]", opt("--libs", DEFAULT_LIBS))
    min_len = int(opt("--min", "4"))
    rng = [int(x, 16) for x in opt("--range").split("-")] if opt("--range") else None
    fw = me3k.firmware()
    syms, starts = me3k.load_symbols()
    G["fw"], G["syms"] = fw, syms
    by_addr = {s.addr: s.name for s in syms.values() if s.is_code}
    _, done = todo_functions()
    code_starts = sorted(a for a in by_addr)
    found = {}
    all_secs = []
    for lib in libs:
        for s in parse(lib):
            all_secs.append(s)
            if len(s.data) < min_len:
                continue
            anchor = None                       # longest run of unmasked bytes, for bytes.find
            run = best = 0
            for i in range(len(s.data) + 1):
                if i < len(s.data) and not s.mask[i]:
                    run += 1
                else:
                    if run > best:
                        best, anchor = run, i - run
                    run = 0
            if best < 2:
                continue
            key = bytes(s.data[anchor:anchor + min(best, 16)])
            pos = fw.find(key)
            while pos != -1:
                addr = me3k.FLASH_BASE + pos - anchor
                if addr % 2 == 0 and (evidence(fw, addr, s, syms) or 0) >= 8:
                    if "--all" in args or (addr in by_addr and addr not in done) or (rng and rng[0] <= addr < rng[1]):
                        k = (addr, len(s.data))
                        if k not in found or evidence(fw, addr, s, syms) > evidence(fw, addr, found[k], syms):
                            found[k] = s
                pos = fw.find(key, pos + 1)
    chosen = tile(found)
    # second pass inside the range: sections without an anchor (all calls) or too short to be
    # evidence alone (.ARM.Collect$$ pieces, 2-byte stubs) are accepted right after a chosen one
    if rng:
        tried = set()
        for _ in range(20):
            ends_at = {a + n for (a, n) in found} | {rng[0]}
            ends_at |= {e + 2 for e in ends_at if fw[e - me3k.FLASH_BASE:e - me3k.FLASH_BASE + 2] in (b"\x00\x00", b"\x00\xbf")}
            added = False
            for g in sorted(ends_at):
                if not rng[0] <= g < rng[1] or g in tried:
                    continue
                tried.add(g)
                if False:
                    continue
                for s in all_secs:
                    k = (g, len(s.data))
                    if k in found and evidence(fw, g, found[k], syms) >= (evidence(fw, g, s, syms) or 0):
                        continue
                    ev = evidence(fw, g, s, syms)
                    if ev is None:
                        continue
                    if ev >= 4 or (ev >= 2 and s.name.startswith((".ARM.Collect", "!!"))):
                        found[(g, len(s.data))] = s
                        added = True
            if not added:
                break
            chosen = tile(found)
    if "--overlap" in args:
        chosen = list(found.items())
    rows = []
    if rng and "--all" not in args:
        chosen = [c for c in chosen if rng[0] <= c[0][0] < rng[1]]
    for (addr, _), s in sorted(chosen, key=lambda kv: kv[0]):
        names = [n for o, n in s.labels if o == 0] or [s.name]
        cur = by_addr.get(addr, "?")
        rows.append((addr, s, names[0], cur))
        extra = ", ".join(f"+{o:X} {n}" for o, n in s.labels if o)
        print(f"0x{addr:05X} {len(s.data):5}  {cur:<26} {s.lib}:{s.name:<28} {names[0]}  {extra}")
    report(rows, rng, args, opt, syms, by_addr)


G = {}


def tile(found):
    """Weighted interval scheduling: non-overlapping sections covering the most bytes."""
    import bisect
    cands = sorted(found.items(), key=lambda kv: kv[0][0] + kv[0][1])
    ends = [a + n for (a, n), _ in cands]
    best = [0] * (len(cands) + 1)
    take = [False] * len(cands)
    prevs = []
    for i, ((a, n), sec) in enumerate(cands):
        j = bisect.bisect_right(ends, a, 0, i)
        prevs.append(j)
        w = n * 1000 + (evidence(G["fw"], a, sec, G["syms"]) or 0)
        if best[j] + w > best[i]:
            best[i + 1], take[i] = best[j] + w, True
        else:
            best[i + 1] = best[i]
    chosen = []
    i = len(cands)
    while i > 0:
        if take[i - 1]:
            chosen.append(cands[i - 1])
            i = prevs[i - 1]
        else:
            i -= 1
    return chosen


def report(rows, rng, args, opt, syms, by_addr):
    print(f"{len(rows)} library sections, {sum(len(r[1].data) for r in rows)} bytes")
    if rng:
        cov = bytearray(rng[1] - rng[0])
        for addr, s, _, _ in rows:
            for i in range(len(s.data)):
                if rng[0] <= addr + i < rng[1]:
                    cov[addr + i - rng[0]] = 1
        gaps, i = [], 0
        while i < len(cov):
            if not cov[i]:
                j = i
                while j < len(cov) and not cov[j]:
                    j += 1
                gaps.append((rng[0] + i, j - i))
                i = j
            else:
                i += 1
        print(f"coverage {sum(cov)}/{len(cov)} bytes; gaps: " +
              ", ".join(f"0x{a:05X}+{n}" for a, n in gaps))
    if opt("--tsv"):
        used = set(syms)
        with open(opt("--tsv"), "w") as f:
            for addr, s, name, cur in rows:
                per_off = {}
                for o, n in s.labels or [(0, s.name)]:
                    per_off.setdefault(o, []).append(n)
                for o, names in sorted(per_off.items()):
                    a = addr + o
                    have = by_addr.get(a)
                    if have and not have.startswith(("FUN_", "thunk_")):
                        continue
                    pick = next((n for n in names if n not in used), None)
                    if pick is None:
                        continue
                    used.add(pick)
                    f.write(f"0x{a:X}\t{pick}\tcode\tarmlib {s.lib}:{s.name}\n")
    if "--record" in args:
        old = {}
        if RECORD.exists():
            for line in RECORD.read_text().splitlines():
                if line and not line.startswith("#"):
                    a0 = int(line.split("\t")[0], 16)
                    if not (rng and rng[0] <= a0 < rng[1]):
                        old[a0] = line
        for addr, s, name, cur in rows:
            old[addr] = f"0x{addr:05X}\t{s.lib}:{s.name}\t{name}\t{pattern_hex(s.data, s.mask)}"
        RECORD.write_text("# addr\tlibrary:section\tsymbol\tbytes (?? = relocated)\n"
                          + "\n".join(old[a] for a in sorted(old)) + "\n")
        print(f"recorded {len(rows)} -> {RECORD}")


if __name__ == "__main__":
    main()
