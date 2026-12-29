# SPDX-License-Identifier: 0BSD
"""Pre-flash checks of the GCC image against the original ARM.bin (read-only, no emulation).

  1. image: size <= the limit (to the end of flash sector 0x70000..0x77FFF, release.MAX_SIZE), same initial SP, every vector entry is the same-named handler
  2. assembly port (SVC / PendSV / task start ...): same instructions as the original
  3. islands: these blocks are byte-identical to the original (calls relocated) and at the same position in a
     flash line (their loops' speed), and no function in them has a CE_MODIFIED in
     its C source (that change would not be in the image)
  4. optimiser check: every function compiled at -O0 (nothing removed) and at the shipped level
     (default Og); reported when the shipped code lost a call, a reference to a global or a loop
     that the -O0 code has (inlined static functions are followed)
  5. code scan of the linked image: udf (trap) instructions, functions that run off their end
  6. size table: original function size vs GCC size, outliers listed

usage: flashcheck.py [--opt Og] [--layout islands] [--sizes N]     (needs both obj trees:
       gccbuild.py --opt O0  and  gccbuild.py --opt Og --link)
Output: summary on stdout, details in build/flashcheck.txt. Guardrails: bounded subprocess
calls (timeout per objdump), no loops over unbounded data.
"""
import re
import struct
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import gccbuild
import me3k

RE = me3k.RE
OBJDUMP = str(gccbuild.GCC_BIN / ("arm-none-eabi-objdump" + gccbuild.EXE))
NM = str(gccbuild.GCC_BIN / ("arm-none-eabi-nm" + gccbuild.EXE))
# assembly routines of the uC/OS port: bytes of instructions in the original (the literal pool /
# padding after them is not code). SVC_Handler: only the range check is compared, the dispatch is
# `lsl r0,#2; add r0,pc; ldr pc,[r0,#2]` in the original and `ldr r1,=svc_table; ldr pc,[r1,r0,lsl #2]`
# here (same table order, entries with the Thumb bit: checked below).
ASM_FUNCS = {"SVC_Handler": 6, "OSStartHighRdy": 50, "PendSV_Handler": 78, "OS_SvcEnterCritical": 26,
             "OS_SvcExitCritical": 28, "OS_SvcSetPrivileged": 10, "OS_SetUnprivileged": 10, "OS_TaskEntry": 10,
             "JumpToImage": 8, "JumpToImage2": 8}
SVC_TABLE = ["PendSV_Handler", "OSStartHighRdy+0xA", "OS_SvcEnterCritical", "OS_SvcExitCritical",
             "OS_SvcSetPrivileged"]
# calls the compiler adds or removes by itself (struct copies, division, float helpers ...)
BUILTIN = re.compile(r"^(mem(cpy|set|move|clr|cmp)|__aeabi_|__gnu_|__(u?div|u?mod|mul|ashl|lshr|ashr|fix|float|"
                     r"extend|trunc|add|sub|cmp|eq|ne|lt|le|gt|ge|unord|clz|ctz|pop|bswap)\w*|strlen|strcpy|"
                     r"strcat|strncpy|__popcount\w*)$")
# optimiser differences that were looked at
OPT_REVIEWED = {("Home_DrawStatus", "calls missing: sprintf"): "sprintf(buf, \"%s\", x) compiled as a string copy",
                ("OSTaskDel", "calls missing: OS_Dummy"): "OS_Dummy is an empty function",
                # the Community Edition's files, built -Os
                ("CE_Pyl_Get", "loops 5 -> 4"): "the zeroing of b unrolled; the read-again loop against the CAN interrupt stays",
                ("CE_TmReg_Reset", "loops 1 -> 0"): "a 3-byte copy unrolled",
                ("CE_TmMenu", "loops 1 -> 0"): "the keys of the 3 windows set unrolled",
                ("CE_BuildDate", "loops 2 -> 1"): "the month search over the constant __DATE__ folded",
                ("CE_Row1InUse", "calls missing: Clock_ToTimeT"): "CE_Soft_HomeHint(0) / CE_RunOnce_HomeText(0): no buffer, the text part is dead"}
# functions that continue into the next one by design, as in the original
FALL_OK = {"OSStartHighRdy": "svc 0 never returns here; the handler code follows",
           "__aeabi_dsub": "libgcc: flips the sign and continues in __aeabi_dadd",
           "__aeabi_fsub": "libgcc: flips the sign and continues in __aeabi_fadd",
           "Delay1ms": "island: original bytes"}
BRANCH = re.compile(r"^(b|bl|blx|bx|cbz|cbnz|b[a-z]{2}|b\.n|b\.w|b[a-z]{2}\.[nw])$")


def run(cmd, timeout=120):
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)
    if r.returncode or not r.stdout.strip():     # a failed objdump / nm must not read as "nothing found"
        raise SystemExit("flashcheck: %s failed (rc %d): %s" % (Path(cmd[0]).name, r.returncode, r.stderr.strip()[:300]))
    return r.stdout


def parse_objects(objdir):
    """{file: {function: {"calls", "data", "loops", "insns", "stores"}}} from the object files."""
    res = {}
    for obj in sorted(objdir.glob("*.o")):
        out = run([OBJDUMP, "-d", "-r", "--no-show-raw-insn", str(obj)])
        funcs, cur, sec = {}, None, None
        for line in out.splitlines():
            m = re.match(r"Disassembly of section (\S+):", line)
            if m:
                sec = m.group(1)
                continue
            m = re.match(r"^[0-9a-f]+ <([^>]+)>:", line)
            if m:
                name = m.group(1)
                if sec and sec.startswith(".text") and not name.startswith((".", "$")):
                    cur = funcs.setdefault(name, {"calls": set(), "data": set(), "loops": set(), "insns": 0,
                                                  "stores": 0})
                else:
                    cur = None
                continue
            if cur is None:
                continue
            m = re.match(r"^\s+([0-9a-f]+):\s+(R_ARM_\w+)\s+(\S+)", line)
            if m:
                typ, sym = m.group(2), m.group(3).split("+")[0].split("-")[0]
                if sym.startswith((".", "$")):
                    continue
                (cur["calls"] if typ in ("R_ARM_THM_CALL", "R_ARM_THM_JUMP24") else cur["data"]).add(sym)
                continue
            m = re.match(r"^\s+([0-9a-f]+):\s+(\S+)\s*(.*)", line)
            if m:
                a, mn, ops = int(m.group(1), 16), m.group(2), m.group(3)
                if mn.startswith("."):
                    continue
                cur["insns"] += 1
                if mn.startswith(("str", "stm", "push")) and not mn.startswith("push"):
                    cur["stores"] += 1
                if BRANCH.match(mn) and mn.split(".")[0] not in ("bl", "blx", "bx"):
                    t = re.search(r"\b([0-9a-f]+) <", ops)
                    if t and int(t.group(1), 16) <= a:
                        cur["loops"].add(int(t.group(1), 16))
        res[obj.name] = funcs
    return res


def optimiser_check(opt, out):
    o0 = parse_objects(RE / "gcc" / "build" / "O0" / "obj")
    og = parse_objects(RE / "gcc" / "build" / opt / "obj")
    flagged = n = 0
    for fname in sorted(o0):
        f0, f1 = o0[fname], og.get(fname, {})
        # The Community Edition's own files are built -Os (gccbuild.flags_for): small functions are
        # inlined although they stay, equal bodies are folded into one (a tail call to it), and work
        # moves into clones (.constprop, .isra, .part). For them the shipped side is followed into the
        # functions of the same file it calls that the function did not call at -O0 (clones, folded
        # bodies), and a call that is missing counts as inlined when what the callee used at -O0 is
        # used by the shipped function or the ones it reaches. A callee that uses no call or global
        # at all cannot be checked that way: such a missing call is listed (opt-ok, inlined).
        small = "port__ce_" in fname
        gone = {n_ for n_ in f0 if n_ not in f1}          # inlined (static) or unused at the shipped level

        def reach(name, seen):
            """(calls, globals) of a shipped function, through the clones and folded bodies of this file
            it calls (callees of this file it did not call at -O0)"""
            if name in seen:
                return set(), set()
            seen.add(name)
            fn = f1.get(name) or f0.get(name.split(".")[0])
            if not fn:
                return set(), set()
            c_, d_ = set(fn["calls"]), set(fn["data"])
            before = closure(name.split(".")[0], "calls") if name.split(".")[0] in f0 else set()
            for c in fn["calls"]:
                if c not in before and (c in f1 or c.split(".")[0] in f0):
                    c2, d2 = reach(c, seen)
                    c_ |= c2
                    d_ |= d2
            return c_, d_

        def closure(name, key, seen=None):
            seen = seen or set()
            if name in seen or name not in f0:
                return set()
            seen.add(name)
            s = set(f0[name][key])
            for c in f0[name]["calls"]:
                if c in gone:
                    s |= closure(c, key, seen)
            return s

        for name in sorted(f0):
            if name in gone:
                continue
            n += 1
            a, b = f0[name], f1[name]
            calls0 = {c for c in closure(name, "calls") if c not in gone and not BUILTIN.match(c)}
            calls1 = {c for c in b["calls"] if not BUILTIN.match(c)}
            data0, data1 = closure(name, "data"), b["data"] | b["calls"]
            vacuous = set()
            if small:
                rc, rd = reach(name, set())
                calls1 |= {c for c in calls0 if c in rc}
                data1 |= rc | rd
                # a callee inlined: its calls and globals are reached; the call itself is then no loss
                for c in calls0 - calls1:
                    used = (closure(c, "data") | closure(c, "calls")) - {c} if c in f0 else None
                    if used is not None and used <= rc | rd:
                        calls1.add(c)
                        if not used:
                            vacuous.add(c)
            loops0 = len(a["loops"]) + sum(len(f0[c]["loops"]) for c in a["calls"] if c in gone and c in f0)
            notes = []
            if calls0 - calls1:
                notes.append("calls missing: " + ", ".join(sorted(calls0 - calls1)))
            lost = {d for d in data0 - data1 if d not in gone and not BUILTIN.match(d)}
            if lost:
                notes.append("globals not referenced: " + ", ".join(sorted(lost)))
            if len(b["loops"]) < len(a["loops"]):
                notes.append("loops %d -> %d" % (len(a["loops"]), len(b["loops"])))
            if notes and (name, "; ".join(notes)) in OPT_REVIEWED:
                out.append("opt-ok %-33s %-28s %s (%s)" % (name, fname.split("__")[-1], "; ".join(notes),
                                                         OPT_REVIEWED[(name, "; ".join(notes))]))
            elif notes:
                flagged += 1
                out.append("OPT   %-34s %-28s %s" % (name, fname.split("__")[-1], "; ".join(notes)))
            if vacuous:
                out.append("opt-ok %-33s %-28s calls missing: %s (inlined; they use no call or global to compare)"
                           % (name, fname.split("__")[-1], ", ".join(sorted(vacuous))))
        for name in sorted(gone):
            users = [x for x in f0 if name in f0[x]["calls"]]
            if not users:
                out.append("OPT   %-34s %-28s not in the shipped object and not called in this file at -O0"
                           % (name, fname.split("__")[-1]))
    return n, flagged


def elf_functions(elf):
    """{name: (addr, size)} of the function symbols."""
    res = {}
    for line in run([NM, "-S", "--defined-only", str(elf)]).splitlines():
        f = line.split()
        if len(f) == 4 and f[2] in "tT":
            res[f[3]] = (int(f[0], 16) & ~1, int(f[1], 16))
        elif len(f) == 3 and f[1] in "tT":            # assembly symbols carry no size
            res.setdefault(f[2], (int(f[0], 16) & ~1, 0))
    return res


def code_scan(elf, funcs, out):
    """udf instructions and functions whose last instruction can fall through."""
    dis = run([OBJDUMP, "-d", "--no-show-raw-insn", str(elf)], timeout=300)
    cur, last, udf, fall = None, None, 0, 0
    # only real functions (STT_FUNC): constant tables in the text area are data
    rs = run([str(gccbuild.GCC_BIN / ("arm-none-eabi-readelf" + gccbuild.EXE)), "-sW", str(elf)])
    code_names = {l.split()[7] for l in rs.splitlines() if len(l.split()) >= 8 and l.split()[3] == "FUNC"}

    def close():
        nonlocal fall
        if cur and last:
            mn, ops = last
            ok = (mn in ("b", "b.n", "b.w", "bx", "tbb", "tbh", "bl")
                  or (mn.startswith(("pop", "ldmia")) and "pc" in ops) or (mn.startswith(("ldr", "mov")) and ops.startswith("pc")))
            if not ok and cur in code_names and cur not in FALL_OK:
                fall += 1
                out.append("FALL  %-34s last instruction: %s %s" % (cur, mn, ops))

    for line in dis.splitlines():
        m = re.match(r"^[0-9a-f]+ <([^>]+)>:", line)
        if m:
            close()
            cur, last = m.group(1), None
            continue
        m = re.match(r"^\s+([0-9a-f]+):\s+(\S+)\s*(.*)", line)
        if m and cur:
            a, n = funcs.get(cur, (0, 0))
            if n and int(m.group(1), 16) >= a + n:      # past the function's ELF size: constant data
                continue                                # placed after it (strings), not its code
            mn, ops = m.group(2), m.group(3).split("@")[0].split(";")[0].strip()
            if mn == "udf" or mn.startswith("udf"):
                udf += 1
                out.append("UDF   %-34s at 0x%s" % (cur, m.group(1)))
            if mn not in (".word", ".short", ".byte", "nop"):   # a literal pool: the code ends before it
                last = (mn, ops)
    close()
    return udf, fall


def mask_code(b):
    """Thumb-2 code with pc-relative literal loads and bl / b.w targets masked."""
    out, i = bytearray(b), 0
    while i + 1 < len(b):
        h = b[i] | (b[i + 1] << 8)
        if h >> 11 == 0b01001:                      # ldr rX, [pc, #imm8]
            out[i] = 0
            i += 2
        elif h >> 11 in (0b11101, 0b11110, 0b11111):
            h2 = b[i + 2] | (b[i + 3] << 8) if i + 3 < len(b) else 0
            if h >> 11 == 0b11110 and h2 & 0x8000:      # bl / b.w
                out[i:i + 4] = b"\0\0\0\0"
            i += 4
        else:
            i += 2
    return bytes(out)


def ce_changes(names):
    """-> (those of the functions whose C source says CE_MODIFIED, in the function or in the comment right above it;
    those without a C source)"""
    lost, seen = set(), set()
    for f in sorted((RE / "src").glob("**/*.c")):
        t = f.read_text(encoding="utf-8", errors="replace").replace("\r", "")
        for n in names:
            for m in re.finditer(r"^[A-Za-z_][\w \*]*\b%s\s*\([^;{]*\{" % re.escape(n), t, re.M):
                seen.add(n)
                a, b, depth = m.start(), m.end(), 1
                while depth and b < len(t):
                    depth += {"{": 1, "}": -1}.get(t[b], 0)
                    b += 1
                b = t.find("\n", b) if "\n" in t[b:] else len(t)     # a comment behind the closing brace too
                if t[:a].endswith("*/\n"):
                    a = t.rindex("/*", 0, a)
                if "CE_MODIFIED" in t[a:b]:
                    lost.add(n)
    return sorted(lost), sorted(set(names) - seen)


def main():
    av = sys.argv[1:]
    opt = av[av.index("--opt") + 1] if "--opt" in av else "Og"
    layout = av[av.index("--layout") + 1] if "--layout" in av else "islands"
    n_sizes = int(av[av.index("--sizes") + 1]) if "--sizes" in av else 40
    d = RE / "gcc" / "build" / opt / layout
    elf, binf = d / "me3k.elf", d / "ARM.bin"
    fw, new = me3k.firmware(), binf.read_bytes()
    syms, starts = me3k.load_symbols()
    funcs = elf_functions(elf)
    by_addr = {a: n for n, (a, s) in funcs.items()}
    out, bad = [], 0

    # 1. image
    import release
    print("1. image: %d bytes (original %d, limit %d = to 0x78000)" % (len(new), len(fw), release.MAX_SIZE))
    if len(new) > release.MAX_SIZE:
        bad += 1
        print("   LONGER than the limit: the boot loader would program a flash sector (0x78000..0x7FFFF)"
              " no Sofar image used")
    vo, vn = struct.unpack_from("<51I", fw, 0), struct.unpack_from("<51I", new, 0)
    oname = {s.addr: n for n, s in syms.items() if s.is_code}
    vbad = 0
    if vo[0] != vn[0]:
        vbad += 1
        out.append("VEC   initial SP 0x%08X vs 0x%08X" % (vo[0], vn[0]))
    for i in range(1, 51):
        a, b = oname.get(vo[i] & ~1), by_addr.get(vn[i] & ~1)
        if vo[i] == 0 and vn[i] == 0:
            continue
        if i == 1:
            if b != "Reset_Handler" or not vn[i] & 1:
                vbad += 1
                out.append("VEC   reset vector 0x%08X is not Reset_Handler" % vn[i])
        elif a != b or (vo[i] & 1) != (vn[i] & 1):
            vbad += 1
            out.append("VEC   %2d: original %s, new %s" % (i, a, b))
    print("   vector table: %s" % ("same handlers in all 51 entries" if not vbad else "%d DIFFERENCES" % vbad))
    bad += vbad

    # 2. assembly port
    abad = 0
    for name in ASM_FUNCS:
        if name not in syms or name not in funcs:
            abad += 1
            out.append("ASM   %s missing" % name)
            continue
        oa = syms[name].addr
        na, ns = funcs[name]
        size = ASM_FUNCS[name]
        ob = fw[oa - me3k.FLASH_BASE:oa - me3k.FLASH_BASE + size]
        nb = new[na - me3k.FLASH_BASE:na - me3k.FLASH_BASE + size]
        k = min(len(ob), len(nb))
        # compare up to the literal pool: the instruction part is the same length in both
        mo, mn = mask_code(ob[:k]), mask_code(nb[:k])
        diff = [i for i in range(k) if mo[i] != mn[i]]
        if diff:
            out.append("ASM   %-22s %d bytes, first masked difference at +0x%X (original %s, new %s)"
                       % (name, k, diff[0], ob[diff[0]:diff[0] + 4].hex(), nb[diff[0]:diff[0] + 4].hex()))
            abad += 1
    # SVC dispatch table: original at SVC_Handler+0x10 (5 words), ours at svc_table
    ot = struct.unpack_from("<5I", fw, syms["SVC_Handler"].addr + 0x10 - me3k.FLASH_BASE)
    tb = funcs.get("svc_table", (None, 0))[0]
    if tb is None:
        tb = int(run([NM, str(elf)]).split(" svc_table")[0].split()[-2], 16)
    nt = struct.unpack_from("<5I", new, tb - me3k.FLASH_BASE)
    for i in range(5):
        want = SVC_TABLE[i].split("+")
        woff = int(want[1], 16) if len(want) > 1 else 0
        o_ok = ot[i] == (syms[want[0]].addr + woff) | 1
        n_ok = nt[i] == (funcs[want[0]][0] + woff) | 1
        if not (o_ok and n_ok):
            abad += 1
            out.append("ASM   SVC table entry %d: original 0x%X, new 0x%X, expected %s" % (i, ot[i], nt[i], SVC_TABLE[i]))
    print("2. assembly port: %d routines + SVC table, %s" % (len(ASM_FUNCS), "instruction bytes equal" if not abad
                                                             else "%d with differences (see file)" % abad))
    bad += abad

    # 3. islands
    if layout == "islands":
        import gcc_gen
        ibad = ibad2 = moved = 0
        for lo, hi in gcc_gen.ISLANDS:       # the block starts with a function: that says where it is in the image
            at = funcs[next(n for n, s in syms.items() if s.addr == lo and n in funcs)][0]
            o, n = fw[lo - me3k.FLASH_BASE:hi - me3k.FLASH_BASE], new[at - me3k.FLASH_BASE:at - me3k.FLASH_BASE + hi - lo]
            ibad += o != n
            ibad2 += mask_code(o) != mask_code(n)       # calls in them are relocated: the bl targets masked
            moved += (at - lo) % gcc_gen.FLASH_LINE != 0
        print("3. islands: %d blocks, %d byte-identical, %d differ only in relocated calls, %d DIFFERENT; %d not at the original position in a flash line"
              % (len(gcc_gen.ISLANDS), len(gcc_gen.ISLANDS) - ibad, ibad - ibad2, ibad2, moved))
        bad += ibad2 + moved
        names = [n for n, s in syms.items() if any(lo <= s.addr < hi for lo, hi in gcc_gen.ISLANDS)]
        lost, nosrc = ce_changes([n for n in names if n in funcs])
        for n in lost:
            out.append("ISLAND %s: CE_MODIFIED in its C source, but the image has Sofar's code (gcc_gen.ISLANDS)" % n)
        print("   CE changes in the C source of these functions, which would not reach the image: %s" % (", ".join(lost) or "none"))
        if nosrc or not names:
            print("   no C source found for: %s" % (", ".join(nosrc) or "any of them"))
        bad += len(lost) + len(nosrc) + (not names)
    import gcc_gen
    pieces = gcc_gen.const_pieces()          # the holes between them hold code now
    cn = sum(hi - lo for lo, hi in pieces)
    pfw = gcc_gen.patched(fw)               # with the CE's own constants (CONST_PATCHES)
    cd = sum(1 for lo, hi in pieces for i in range(lo - me3k.FLASH_BASE, hi - me3k.FLASH_BASE) if pfw[i] != new[i])
    print("   constant data 0x59DCA..0x6D238 (without the %d holes, with %d CE patches): %d of %d bytes differ (code pointers relocated)"
          % (len(gcc_gen.CONST_HOLES), len(gcc_gen.CONST_PATCHES), cd, cn))
    # a word that differs must be a code pointer (odd, into the image) before and after
    ptr = lambda b, w: b[w] & 1 and me3k.FLASH_BASE < int.from_bytes(b[w:w + 4], "little") < me3k.FLASH_BASE + len(b)
    cbad = sum(1 for w in sorted({i & ~3 for lo, hi in pieces for i in range(lo - me3k.FLASH_BASE, hi - me3k.FLASH_BASE)
                                  if pfw[i] != new[i]}) if not (ptr(pfw, w) and ptr(new, w)))
    print("   constant data: %d words DIFFERENT that are no code pointers" % cbad)
    bad += cbad

    # 4. optimiser
    n, flagged = optimiser_check(opt, out)
    print("4. optimiser check (-O0 vs -%s): %d functions, %d to look at" % (opt, n, flagged))
    bad += flagged

    # 5. code scan
    udf, fall = code_scan(elf, funcs, out)
    print("5. code scan: %d udf instructions, %d functions that may run off their end" % (udf, fall))
    bad += udf + fall

    # 6. sizes
    rows = []
    for name, s in syms.items():
        if not s.is_code or not (me3k.FLASH_BASE <= s.addr < 0x59DCA) or name not in funcs:
            continue
        osz = me3k.slot_end(s.addr, starts, me3k.FLASH_BASE + len(fw)) - s.addr
        nsz = funcs[name][1]
        if funcs[name][0] == s.addr or osz < 8:
            continue
        rows.append((nsz / osz if osz else 0, name, osz, nsz))
    rows.sort()
    tot_o, tot_n = sum(r[2] for r in rows), sum(r[3] for r in rows)
    print("6. sizes: %d functions, original %d bytes, GCC %d bytes (%.0f %%); median ratio %.2f"
          % (len(rows), tot_o, tot_n, 100.0 * tot_n / tot_o, rows[len(rows) // 2][0]))
    out.append("")
    out.append("SIZE  smallest ratios (GCC / original):")
    out += ["SIZE  %-36s %5d -> %5d  %.2f" % (r[1], r[2], r[3], r[0]) for r in rows[:n_sizes]]
    out.append("SIZE  largest ratios:")
    out += ["SIZE  %-36s %5d -> %5d  %.2f" % (r[1], r[2], r[3], r[0]) for r in rows[-n_sizes:]]
    (RE / "build").mkdir(exist_ok=True)
    (RE / "build" / "flashcheck.txt").write_text("\n".join(out) + "\n")
    print("details: build/flashcheck.txt (%d lines)" % len(out))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
