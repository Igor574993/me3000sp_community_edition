# SPDX-License-Identifier: 0BSD
"""Static worst-case stack depth per task of the GCC image.

From the disassembly of the linked ELF: the frame of every function (push, stmdb sp!, sub sp, str /
strd with sp write-back), the call graph from bl / b.w. The island functions (V360 code kept at its
address, gcc/gen/islands.S, data to the disassembler) get their frame from ARM.bin disassembled as
Thumb code, up to their first return (a literal pool after it would decode as anything); their
calls come from the ELF, where the bl instructions are code. An instruction that changes sp in
another way, or an indirect jump (bx rX), stops the check (not looked for in the fixed island code):
the tool does not know its effect.

Indirect calls (blx rX) are resolved by INDIRECT: the functions the source stores into the pointer
the caller calls through (an assignment `ptr = Fn;`, also chained or in an initialiser), the
callbacks a call installs, or a list of library names. A rule that finds nothing is an error. A
caller not in INDIRECT may call any function whose address is stored in the image (pessimistic):
the menu task's key handlers, Task06 only; they are listed.

Recursion: the functions of a cycle are counted once each, all of them (a bound for one pass).
GUARD: a function that returns at once in other tasks (CE_EventLog_Enter lets only Task08, Task09
and priorities below 5 through: a mutex can raise a task there, not Task07 or Task10); its callees
beyond that test are not counted in the others. The tool checks that the test is its first call.

Interrupts run on the stack of the task they interrupt (the port has one stack pointer, it never
switches to PSP), each with a hardware frame of up to 36 bytes (32, and 4 to align). Every enabled
interrupt has its own priority, so each can interrupt the ones below it. Three figures:
  one     the deepest single interrupt: the test, a task must hold its own depth and this;
  chain   the deepest interrupt, every interrupt above it, and the deepest one below it (that it
          interrupted): rare coincidences (the deepest path of TIMER3 is Sofar's daily-restart
          time-out writing the EEPROM); a warning when it does not fit;
  all     every enabled interrupt nested at once, the bound; shown.
Each task also needs 68 bytes for the context the switch saves; usable is the array less 4 bytes
(OSTaskStkInit aligns the top down to 8).

usage: stackcheck.py [--opt Og] [--layout islands]     exit 1 when "one" does not fit, or on an error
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
NM = str(gccbuild.GCC_BIN / ("arm-none-eabi-nm" + gccbuild.EXE))
FLASH = 0x18000                                 # ARM.bin is loaded here
# task, entry function, its stack array (the size from its declaration in include/: OS_STK, 4 bytes)
TASKS = [("Task05", "Task05_Keys", "g_stkTask05"), ("Task06", "Task06_InternalLink", "g_stkTask06"),
         ("Task07", "Task07_Rs485", "g_stkTask07"), ("Task08", "Task08_Supervisor", "g_stkTask08"),
         ("Task09", "Task09_Calendar", "g_stkTask09"), ("Task10", "Task10_Uart0", "g_stkTask10"),
         ("Task11", "Task11_Indicators", "g_stkTask11"), ("Task12", "Task12_Poll", "g_stkTask12"),
         ("Task13", "Task_Prio13", "g_stkTask13"), ("OS idle", "OS_TaskIdle", "OSTaskIdleStk"),
         ("OS stat", "OS_TaskStat", "OSTaskStatStk")]
SRC_DIRS = ("src", "gcc/port")
# caller -> rules: ("assign", lvalue regex[, file name regex]) = every function assigned to it in the
# source; ("re", regex) = group 1 of every match in the source; ("names", [...]) = these functions,
# those in the image; ("none",) = nothing (OS_TaskEntry starts a task, a root of its own).
# A rule may end in "may be empty: <reason>".
INDIRECT = {
    "Task08_Supervisor": [("assign", r"g_uiPeriodicFn")],                           # the screen refresh
    "Timeout_Tick": [("assign", r"\.onTimeout2?")],
    "Meter_PollStep": [("assign", r"g_meterProto\.(?:tx|rx)")],
    "Task09_PeriodicJobs": [("assign", r"g_bmsOps\.poll2?"),                         # and the factory auto test
                            ("assign", r"g_menu\[[^\]]*\]\.(?:up|down|ok|back)", r"autotest")],
    "BmsCan_OnRx": [("assign", r"g_bmsOps\.rx\[[^\]]*\]")],
    "CAN_IRQHandler": [("assign", r"g_bmsOps\.onRx")],
    "UART_GenIntHandler": [("re", r"UART_SetupCbs\([^;]*?\(void \*\)\s*(\w+)\)")],
    "I2C_MasterHandler": [("re", r"\.callback\s*=\s*&?(\w+)", "may be empty: no transfer sets a callback")],
    "_printf_i": [("names", ["__ssputs_r", "__sfputs_r"])],                         # newlib's output functions
    "_printf_common": [("names", ["__ssputs_r", "__sfputs_r"])],
    "OS_TaskEntry": [("none",)],
}
# function -> (the task entries it works in, the call that tests it, which comes first)
GUARD = {"EventCsv_Add": ({"Task08_Supervisor", "Task09_Calendar"}, "CE_EventLog_Enter")}
# sp set from a register by design: the context switch
SP_OK = {"OSStartHighRdy", "PendSV_Handler", "OS_SvcEnterCritical", "OS_SvcExitCritical",
         "OS_SvcSetPrivileged", "OS_SetUnprivileged"}
IRQ_PRIO_RE = r"NVIC_SetPriorityEnable\(\s*([\w-]+)\s*,\s*(\w+)\s*\)"
IRQ_NUM = {"TIMER0_IRQn": 1, "TIMER1_IRQn": 2, "TIMER3_IRQn": 4, "UART0_IRQn": 5, "UART1_IRQn": 6,
           "UART2_IRQn": 7, "UART3_IRQn": 8, "EINT2_IRQn": 20, "CAN_IRQn": 25}
IRQ_FRAME = 36
SWITCH = 68


def stack_sizes():
    """{array: bytes} from the declarations `OS_STK name[N]` in include/ (N a number or a #define)"""
    text = "".join(f.read_text(encoding="utf-8", errors="replace") for f in sorted((RE / "include").rglob("*.h")))
    defs = dict(re.findall(r"^\s*#\s*define\s+(\w+)\s+(\d+)", text, re.M))
    out = {}
    for decl in re.findall(r"\bOS_STK\b([^;]*);", text):
        for name, n in re.findall(r"(\w+)\s*\[\s*(\w+)\s*\]", decl):
            v = n if n.isdigit() else defs.get(n)
            if v:
                out[name] = 4 * int(v)
    return out


def sources():
    for d in SRC_DIRS:
        for f in sorted((RE / d).rglob("*.c")):
            yield f, f.read_text(encoding="utf-8", errors="replace")


def resolve(rules, names, errors, caller):
    """the function names the rules give, among those in the image"""
    out = set()
    for rule in rules:
        if rule[0] == "none":
            continue
        got = set()
        if rule[0] == "names":
            got = {n for n in rule[1] if n in names}
        else:
            for f, text in sources():
                if rule[0] == "assign":
                    if len(rule) > 2 and not re.search(rule[2], f.name):
                        continue
                    lead = "" if rule[1].startswith("\\.") else r"(?<![\w.>])"
                    for m in re.finditer(lead + rule[1] + r"\s*=(?!=)([^;]*);", text):
                        got |= {n for n in re.findall(r"\b([A-Za-z_]\w*)\b", m.group(1)) if n in names}
                else:
                    got |= {n for n in re.findall(rule[1], text) if n in names}
        if not got and not str(rule[-1]).startswith("may be empty"):
            errors.append("INDIRECT %s: rule %r finds no function" % (caller, rule[1]))
        out |= got
    return out


def parse(lines, frame, calls, indirect, first, errors, addr, cur=None):
    """frames and calls from objdump lines; cur = the function when the lines carry no labels"""
    for line in lines:
        m = re.match(r"^([0-9a-f]+) <([^>]+)>:", line)
        if m:
            cur = m.group(2)
            addr[int(m.group(1), 16)] = cur
            frame[cur], calls[cur] = 0, set()
            continue
        m = re.match(r"^\s+([0-9a-f]+):\s+(\S+)\s*(.*)", line)
        if not m or cur is None:
            continue
        mn, ops = m.group(2), m.group(3).split("@")[0].strip()
        if mn.startswith("."):
            continue
        if mn.startswith("push") or (mn.startswith("stmdb") and ops.startswith("sp!")):
            frame[cur] += 4 * len(re.findall(r"\b(r\d+|sl|fp|ip|lr)\b", ops.replace("sp!", "")))
        elif mn.startswith("vpush"):
            frame[cur] += 4 * len(re.findall(r"\bs\d+\b", ops)) + 8 * len(re.findall(r"\bd\d+\b", ops))
        elif re.match(r"subw?(\.w)?$", mn) and re.match(r"sp, (sp, )?#(\d+)", ops):
            frame[cur] += int(re.match(r"sp, (sp, )?#(\d+)", ops).group(2))
        elif re.match(r"strd?(\.w)?$", mn) and re.search(r"\[sp, #-(\d+)\]!", ops):
            frame[cur] += int(re.search(r"\[sp, #-(\d+)\]!", ops).group(1))
        elif (re.match(r"(sub|add|mov)", mn) and re.match(r"sp, (sp, )?r", ops)) or mn.startswith("msr"):
            if cur not in SP_OK:
                errors.append("%s: sp changed in a way the tool does not follow: %s %s" % (cur, mn, ops))
        elif mn.startswith("bx") and not ops.startswith("lr") and cur not in SP_OK:
            errors.append("%s: indirect jump %s %s" % (cur, mn, ops))
        elif mn in ("bl", "b.w", "b", "b.n") or re.match(r"^b(eq|ne|cs|cc|hi|ls|ge|lt|gt|le|mi|pl)", mn):
            t = re.search(r"<([^>+]+)>", ops)
            name = t.group(1) if t else None
            if name is None:                         # the binary disassembly: an address only
                a = re.match(r"(?:0x)?([0-9a-f]+)", ops)
                name = addr.get(int(a.group(1), 16)) if a else None
            if name and name != cur:
                calls[cur].add(name)
                if mn == "bl" and cur not in first:
                    first[cur] = name
        elif mn == "blx" and not ops.startswith("<"):
            indirect.add(cur)


def main():
    av = sys.argv[1:]
    opt = av[av.index("--opt") + 1] if "--opt" in av else "Og"
    layout = av[av.index("--layout") + 1] if "--layout" in av else "islands"
    d = RE / "gcc" / "build" / opt / layout
    elf, binf = d / "me3k.elf", d / "ARM.bin"
    errors = []
    sizes, starts = {}, []
    stacks = stack_sizes()
    for line in subprocess.run([NM, "-S", "-n", str(elf)], capture_output=True, text=True).stdout.splitlines():
        f = line.split()
        if len(f) == 4:
            sizes[f[3]] = int(f[1], 16)
        if len(f) >= 3 and f[-2] in "tT":
            starts.append(int(f[0], 16) & ~1)
    dis = subprocess.run([OBJDUMP, "-d", "--no-show-raw-insn", str(elf)], capture_output=True, text=True,
                         timeout=300).stdout.splitlines()
    frame, calls, indirect, first, addr = {}, {}, set(), {}, {}
    parse(dis, frame, calls, indirect, first, errors, addr)
    # island functions: data words before their first instruction
    islands, cur, seen_insn = [], None, False
    for line in dis:
        m = re.match(r"^([0-9a-f]+) <([^>]+)>:", line)
        if m:
            cur, seen_insn = (int(m.group(1), 16), m.group(2)), False
            continue
        m = re.match(r"^\s+[0-9a-f]+:\s+(\S+)", line)
        if m and cur and not seen_insn:
            if m.group(1).startswith((".word", ".short", ".byte")):
                islands.append(cur)
                cur = None
            else:
                seen_insn = True
    starts = sorted(set(starts) | set(addr))
    for a, name in islands:
        end = a + sizes[name] if sizes.get(name) else next((s for s in starts if s > a), a + 4)
        out = subprocess.run([OBJDUMP, "-D", "--no-show-raw-insn", "-b", "binary", "-m", "arm", "-M", "force-thumb",
                              "--adjust-vma=0x%x" % FLASH, "--start-address=0x%x" % a, "--stop-address=0x%x" % end,
                              str(binf)], capture_output=True, text=True, timeout=60).stdout.splitlines()
        frame[name] = 0                          # the calls of the ELF pass stay
        known = set(calls[name])
        body = [x for x in out if re.match(r"^\s+[0-9a-f]+:", x)]
        # up to the first return: a literal pool after it would decode as anything
        stop = next((i for i, x in enumerate(body) if re.search(r"\tpop(\.w)?\s.*pc|\tbx\s+lr", x)), len(body))
        parse(body[:stop + 1], frame, calls, indirect, first, [], addr, cur=name)
        calls[name] = known | {c for c in calls[name] if c in frame}
    # OS_Svc (OS_ENTER_CRITICAL / OS_EXIT_CRITICAL, also in malloc's lock) is "svc 0": the exception
    # pushes its frame on the same stack (the port never switches to PSP); the handlers use none
    if "OS_Svc" in frame:
        frame["OS_Svc"] += IRQ_FRAME
    else:
        errors.append("OS_Svc not found: the frame of its svc is not counted")
    img = binf.read_bytes()
    taken = set()
    for off in range(0xCC, len(img) - 3, 4):
        w = struct.unpack_from("<I", img, off)[0]
        if w & 1 and (w - 1) in addr:
            taken.add(addr[w - 1])
    taken -= {t[1] for t in TASKS}
    targets = {f: resolve(INDIRECT[f], frame, errors, f) for f in INDIRECT if f in indirect}
    for f, (_, test) in GUARD.items():
        if first.get(f) != test:
            errors.append("GUARD %s: its first call is %s, not %s" % (f, first.get(f), test))

    def edges(f, entry):
        nxt = set(calls.get(f, ()))
        if f in indirect:
            nxt |= targets.get(f, taken)
        if entry is not None and f in GUARD and entry not in GUARD[f][0]:
            nxt &= {GUARD[f][1]}
        return sorted(c for c in nxt if c in frame)

    def deepest(root, entry):
        """((bytes, path), cycles) of the longest path from root; a cycle counts each function once"""
        index, low, onstack, stack, comp, n = {root: 0}, {root: 0}, {root}, [root], {}, [0]
        work = [(root, iter(edges(root, entry)))]
        while work:                                  # Tarjan's strongly connected components, without recursion
            v, it = work[-1]
            w = next(it, None)
            if w is not None:
                if w not in index:
                    n[0] += 1
                    index[w] = low[w] = n[0]
                    stack.append(w)
                    onstack.add(w)
                    work.append((w, iter(edges(w, entry))))
                elif w in onstack:
                    low[v] = min(low[v], index[w])
                continue
            work.pop()
            if work:
                low[work[-1][0]] = min(low[work[-1][0]], low[v])
            if low[v] == index[v]:
                while True:
                    x = stack.pop()
                    onstack.discard(x)
                    comp[x] = v
                    if x == v:
                        break
        groups = {}
        for x, c in comp.items():
            groups.setdefault(c, []).append(x)
        memo = {}

        def best(c):
            if c in memo:
                return memo[c]
            own = sum(frame[x] for x in groups[c])
            b, ch = 0, []
            for c2 in sorted({comp[w] for x in groups[c] for w in edges(x, entry) if comp[w] != c}):
                v2, ch2 = best(c2)
                if v2 > b:
                    b, ch = v2, ch2
            label = c if len(groups[c]) == 1 else "%s (cycle of %d)" % (sorted(groups[c])[0], len(groups[c]))
            memo[c] = (own + b, [label] + ch)
            return memo[c]
        sys.setrecursionlimit(20000)
        return best(comp[root]), [sorted(g) for g in groups.values() if len(g) > 1]

    # interrupts: the handlers (vector table) of the interrupts the source enables, with their priority
    irqs, enables, parsed = {}, 0, 0
    for _, text in sources():
        enables += len(re.findall(r"\bNVIC_SetPriorityEnable\s*\((?![^)]*\bint32_t\b)", text))   # calls, not the definition
        for m in re.finditer(IRQ_PRIO_RE, text):
            parsed += 1
            k = m.group(1)
            n = int(k) if re.fullmatch(r"-?\d+", k) else IRQ_NUM.get(k)
            if n is None:
                errors.append("interrupt %s is not in IRQ_NUM" % k)
                continue
            h = addr.get(struct.unpack_from("<I", img, 4 * (16 + n))[0] & ~1)
            if h:
                irqs[h] = (int(m.group(2), 0), deepest(h, None)[0][0] + IRQ_FRAME)
    if parsed != enables:
        errors.append("%d calls of NVIC_SetPriorityEnable, %d read (IRQ_PRIO_RE)" % (enables, parsed))
    one_h = max(irqs, key=lambda h: irqs[h][1])
    one = irqs[one_h][1]
    p1 = irqs[one_h][0]
    chain = one + sum(v for p, v in irqs.values() if p < p1) + max([v for p, v in irqs.values() if p > p1] or [0])
    allin = sum(v for _, v in irqs.values())
    print("interrupts: one %d (%s), chain %d, all %d; %s" % (one, one_h, chain, allin, ", ".join(
        "%s p%d %d" % (h, p, v) for h, (p, v) in sorted(irqs.items(), key=lambda x: x[1][0]))))
    loose = sorted(f for f in indirect if f not in INDIRECT)
    if loose:
        print("indirect calls taken as 'any function' (not in INDIRECT): " + ", ".join(loose))
    bad, warn, cycles = 0, 0, set()
    print("%-8s %-20s %5s %5s %6s %5s %6s  deepest path" % ("task", "entry", "own", "+one", "+chain", "+all", "usable"))
    for name, entry, stk in TASKS:
        if entry not in frame or stk not in stacks:
            errors.append("%s: %s or %s not in the image" % (name, entry, stk))
            continue
        (dv, path), cyc = deepest(entry, entry)
        cycles |= {", ".join(c[:4]) + (" ..." if len(c) > 4 else "") for c in cyc}
        dv += SWITCH
        usable = stacks[stk] - 4
        flag = ""
        if dv + one > usable:
            flag, bad = "  <-- exceeds", bad + 1
        elif dv + chain > usable:
            flag, warn = "  (chain: over by %d)" % (dv + chain - usable), warn + 1
        print("%-8s %-20s %5d %5d %6d %5d %6d  %s%s" % (name, entry, dv, dv + one, dv + chain, dv + allin, usable,
                                                     " > ".join(path[:6]), flag))
    if cycles:
        print("cycles (each function counted once): " + "; ".join(sorted(cycles))[:400])
    for e in errors:
        print("ERROR " + e)
    if warn:
        print("WARNING: %d task(s) would not hold the chain of interrupts (a rare coincidence)" % warn)
    return 1 if bad or errors else 0


if __name__ == "__main__":
    sys.exit(main())
