# SPDX-License-Identifier: 0BSD
"""Static worst-case stack depth per task of the GCC image.

From the disassembly of the linked ELF: frame of every function (push / sub sp / vpush in the
whole body), call graph from bl / b.w to other functions; a function with an indirect call (blx
rX) may call any function whose address is stored in the image outside the vector table (menu
handlers, callbacks) - pessimistic. Depth = longest path; recursion is reported. Each task also
needs 68 bytes for an exception frame + the context saved by the switch (r4-r11, nesting word).

usage: stackcheck.py [--opt Og] [--layout islands]
"""
import re
import struct
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import gccbuild

RE = gccbuild.RE
OBJDUMP = str(gccbuild.GCC_BIN / ("arm-none-eabi-objdump" + gccbuild.EXE))
TASKS = [("Task05", "Task05_Keys", 1024), ("Task06", "Task06_InternalLink", 4096), ("Task07", "Task07_Rs485", 1024),
         ("Task08", "Task08_Supervisor", 2048), ("Task09", "Task09_Calendar", 2048), ("Task10", "Task10_Uart0", 1024),
         ("Task11", "Task11_Indicators", 512), ("Task12", "Task12_Poll", 1024), ("Task13", "Task_Prio13", 1024),
         ("OS idle", "OS_TaskIdle", 1024), ("OS stat", "OS_TaskStat", 1024)]


def main():
    av = sys.argv[1:]
    opt = av[av.index("--opt") + 1] if "--opt" in av else "Og"
    layout = av[av.index("--layout") + 1] if "--layout" in av else "islands"
    d = RE / "gcc" / "build" / opt / layout
    dis = subprocess.run([OBJDUMP, "-d", "--no-show-raw-insn", str(d / "me3k.elf")], capture_output=True, text=True,
                         timeout=300).stdout
    frame, calls, indirect, addr = {}, {}, set(), {}
    cur = None
    for line in dis.splitlines():
        m = re.match(r"^([0-9a-f]+) <([^>]+)>:", line)
        if m:
            cur = m.group(2)
            addr[int(m.group(1), 16)] = cur
            frame[cur], calls[cur] = 0, set()
            continue
        m = re.match(r"^\s+[0-9a-f]+:\s+(\S+)\s*(.*)", line)
        if not m or cur is None:
            continue
        mn, ops = m.group(1), m.group(2).split("@")[0]
        if mn.startswith(("push", "stmdb")) and ("sp!" in ops or mn.startswith("push")):
            frame[cur] += 4 * len(re.findall(r"\b(r\d+|sl|fp|ip|lr)\b", ops.replace("sp!", "")))
        elif mn.startswith("sub") and re.match(r"sp, (sp, )?#(\d+)", ops):
            frame[cur] += int(re.match(r"sp, (sp, )?#(\d+)", ops).group(2))
        elif mn in ("bl", "b.w", "b", "b.n") or re.match(r"^b(eq|ne|cs|cc|hi|ls|ge|lt|gt|le|mi|pl)", mn):
            t = re.search(r"<([^>+]+)>", ops)
            if t and t.group(1) != cur:
                calls[cur].add(t.group(1))
        elif mn == "blx" and not ops.strip().startswith("<"):
            indirect.add(cur)
    img = (d / "ARM.bin").read_bytes()
    taken = set()
    for off in range(0xCC, len(img) - 3, 4):
        w = struct.unpack_from("<I", img, off)[0]
        if w & 1 and (w - 1) in addr:
            taken.add(addr[w - 1])
    tasks = {t[1] for t in TASKS}
    taken -= tasks
    memo, onpath, recursive = {}, [], set()

    def depth(f):
        if f in memo:
            return memo[f]
        if f in onpath:
            recursive.add(f)
            return 0, [f]
        onpath.append(f)
        best, chain = 0, []
        nxt = set(calls.get(f, ()))
        if f in indirect:
            nxt |= taken
        for c in nxt:
            if c in frame:
                dv, ch = depth(c)
                if dv > best:
                    best, chain = dv, ch
        onpath.pop()
        memo[f] = (frame.get(f, 0) + best, [f] + chain)
        return memo[f]

    sys.setrecursionlimit(10000)
    bad = 0
    print("%-8s %-22s %6s %6s  deepest path" % ("task", "entry", "worst", "stack"))
    for name, entry, size in TASKS:
        if entry not in frame:
            print("%-8s %-22s not found" % (name, entry))
            continue
        dv, chain = depth(entry)
        dv += 68
        flag = "" if dv <= size else "  <-- exceeds"
        bad += dv > size
        print("%-8s %-22s %6d %6d  %s%s" % (name, entry, dv, size, " > ".join(chain[:9]), flag))
    if recursive:
        print("recursion through:", ", ".join(sorted(recursive))[:300])
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
