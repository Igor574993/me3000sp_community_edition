# SPDX-License-Identifier: 0BSD
"""The field blocks g_stateFlags (0x100014B0), g_sysFlags (0x2007C148), g_invStatus and g_bms: their
declarations in include/me3k/state_flags.h, sys_flags.h, inv_status.h and bms.h against their
documentation, docs/state_flags.md, sys_flags.md, inv_status.md and bms.md (BLOCKS below).

The flags were declared in every file that used them, each file with only the bytes it needed;
now there is one declaration of each (StateFlags_t, SysFlags_t), so the compiler keeps one name
per bit. This tool
parses it (u8 / u16 fields, bit-fields, arrays, nested and anonymous structs and unions; GCC's
little-endian layout: bit-fields from bit 0 of their byte) and checks:
  - every member named in the tables of docs/state_flags.md is at the place given there;
  - every named member of the declaration (not fN / bN / byte) is in the tables;
  - no C file (or include/*.h) declares the block itself;
  - g_stateFlags bit-field bytes b0, b1, b2, b4 (the TIMER3 interrupt writes bits of them) and b5..b7
    (several tasks write bits of them): no other function writes them except through SF_SET
    (state_flags.h, an OS critical section; see SHARED);
  - g_sysFlags: no function writes one of its bytes except through SysFlags_Write / SYSF_Bn_SET (sys_flags.h),
    apart from B_PLAIN_OK; no whole-block write outside SYSW_OK; every mask matches its byte and bit.

usage: stateflags.py                          check both; exit code 1 on a problem
       stateflags.py --map [--block g_sysFlags]    the named members, by place
       stateflags.py --at 5.3 [--block g_sysFlags] the members that cover +5 bit 3 (or a byte: 8)
"""
import collections
import re
import sys
from pathlib import Path

RE = Path(__file__).resolve().parent.parent          # firmware/
SIZES = {"u8": 1, "uint8_t": 1, "int8_t": 1, "char": 1, "u16": 2, "uint16_t": 2, "int16_t": 2,
         "u32": 4, "uint32_t": 4, "int32_t": 4, "int": 4}


def generic(n):
    return bool(re.fullmatch(r"(?:b|f)\d+(?:_\d+)?|unk\w*|b|byte|bit|b1_3|cnt|cnt\d+|f1a|w\d*", n))


def strip_comments(t):
    t = re.sub(r"/\*.*?\*/", lambda m: " " + "\n" * m.group(0).count("\n"), t, flags=re.S)   # keep the line numbers
    return re.sub(r"//[^\n]*", " ", t)


def body_end(t, i):
    d = 1
    while d:
        d += {"{": 1, "}": -1}.get(t[i], 0)
        i += 1
    return i


def split_members(body):
    out, d, cur = [], 0, ""
    for ch in body:
        d += {"{": 1, "(": 1, "}": -1, ")": -1}.get(ch, 0)
        if ch == ";" and d == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def layout(body, typedefs, union=False):
    """[(name path, byte, bit or None, bits, size)], total size"""
    fields, off, bit, maxsize = [], 0, 0, 0
    for mem in split_members(body):
        m = re.match(r"(struct|union)\s*\{", mem)
        if m:
            e = body_end(mem, m.end())
            sub, ssize = layout(mem[m.end():e - 1], typedefs, m.group(1) == "union")
            for n in (x.strip() for x in mem[e:].split(",")):
                arr = re.match(r"(\w+)\s*\[(\w+)\]", n)
                name = arr.group(1) if arr else n
                if bit:
                    off, bit = off + 1, 0
                start = 0 if union else off
                if not name:            # anonymous: its members belong to the enclosing one
                    fields += [(p, start + b, bi, nb, sz) for p, b, bi, nb, sz in sub]
                else:
                    fields += [(name + "." + p, start + b, bi, nb, sz) for p, b, bi, nb, sz in sub]
                    fields.append((name, start, None, None, ssize))
                if union:
                    maxsize = max(maxsize, ssize)
                else:
                    off += ssize * (int(arr.group(2), 0) if arr else 1)
            continue
        typ, rest = re.match(r"(\w+)\s+(.*)$", mem, re.S).groups()
        if typ in typedefs:
            sub, ssize = typedefs[typ]
            for n in (x.strip() for x in rest.split(",")):
                if bit:
                    off, bit = off + 1, 0
                fields += [(n + "." + p, off + b, bi, nb, sz) for p, b, bi, nb, sz in sub]
                fields.append((n, off, None, None, ssize))
                off += ssize
            continue
        size = SIZES[typ]
        for d in (x.strip() for x in rest.split(",")):
            bf = re.match(r"(\w+)\s*:\s*(\d+)", d)
            if bf:
                nb = int(bf.group(2))
                if size != 1:
                    raise ValueError("bit-field in a %s unit: %s" % (typ, d))
                if bit + nb > 8:
                    off, bit = off + 1, 0
                fields.append((bf.group(1), 0 if union else off, bit, nb, 1))
                bit += nb
                if bit == 8:
                    off, bit = off + 1, 0
                continue
            if bit:
                off, bit = off + 1, 0
            arr = re.match(r"(\w+)\s*\[(\w+)\]", d)
            name = arr.group(1) if arr else d
            n = int(arr.group(2), 0) if arr else 1
            if not union:
                off = (off + size - 1) // size * size
            fields.append((name, 0 if union else off, None, None, size * n))
            if union:
                maxsize = max(maxsize, size * n)
            else:
                off += size * n
    if bit:
        off += 1
    return fields, (maxsize if union else off)


BLOCKS = {   # symbol: (header, type, doc)
    "g_stateFlags": ("state_flags.h", "StateFlags_t", "state_flags.md"),
    "g_sysFlags": ("sys_flags.h", "SysFlags_t", "sys_flags.md"),
    "g_invStatus": ("inv_status.h", "InvStatus_t", "inv_status.md"),
    "g_bms": ("bms.h", "Bms_t", "bms.md"),
}


def declaration(sym):
    """the fields of the block's type (include/me3k/<header>)"""
    header, tname, _ = BLOCKS[sym]
    t = strip_comments((RE / "include" / "me3k" / header).read_text(encoding="utf-8"))
    m = re.search(r"typedef\s+(struct|union)\s*\{", t)
    e = body_end(t, m.end())
    assert re.match(r"\s*%s\s*;" % tname, t[e:]), "%s not found" % tname
    return layout(t[m.end():e - 1], {}, m.group(1) == "union")[0]


def documented(sym):
    """{name: (byte, bit or None)} from the tables of docs/<doc>: | +5 bit 3 | `name` |,
    | +1 bit 1..7 | `half` `sec` ... |, | +0x10 (u16) | `cnt` |"""
    out = {}
    for l in (RE / "docs" / BLOCKS[sym][2]).read_text(encoding="utf-8").splitlines():
        m = re.match(r"\|\s*\+(0x[0-9A-Fa-f]+|\d+)(?:\s+bit\s+(\d+)(?:\.\.(\d+))?)?[^|]*\|([^|]*)\|", l)
        if not m:
            continue
        b = int(m.group(1), 0)
        names = re.findall(r"`(\w+)`", m.group(4))
        if m.group(2) is None:
            for n in names:
                out[n] = (b, None)
        else:
            for i, n in enumerate(names):
                out[n] = (b, int(m.group(2)) + i)
    return out


def local_declarations(sym):
    """C files that declare the block themselves"""
    out = []
    for f in sorted(RE.glob("src/**/*.c")) + sorted(RE.glob("gcc/port/*.c")) + sorted(RE.glob("include/*.h")):
        t = strip_comments(f.read_text(encoding="utf-8", errors="replace"))
        if (re.search(r"\bextern\b[^;]*\b%s\s*(\[[^\]]*\])?\s*;" % sym, t)
                or re.search(r"\}\s*%s\s*;" % sym, t)):
            out.append(f.relative_to(RE).as_posix())
    return out


# the bit-field bytes of g_stateFlags (a bit write is a load, change, store of the byte): b0, b1, b2, b4 the
# interrupt writes too, b5..b7 several tasks; and the interrupt functions, which write them directly
SHARED = ("b0", "b1", "b2", "b4", "b5", "b6", "b7")
ISR_WRITERS = {"SoftClock_Tick", "ExtHeartbeat_Watch", "TIMER3_IRQHandler"}
# whole-block writes allowed: Settings_LoadAll clears the block once at the start (Task06), the clear is
# the point (an interrupt's bit lost then is cleared anyway)
WHOLE_OK = {"Settings_LoadAll"}
# functions the release build takes as Sofar's machine code (islands, gcc/gen/islands.S): their source does not
# reach the image. Eeprom_ReadRaw writes b0.badBcd unprotected: a divider step of the interrupt, or a clrAll /
# clrToday job a higher task sets meanwhile, can be undone (rare: two 2-instruction windows per EEPROM read).
ISLAND_FNS = {"Eeprom_ReadRaw"}


def unprotected_writes():
    """writes of a bit (or the whole) of a SHARED byte of g_stateFlags outside SF_SET and outside
    ISR_WRITERS: [(file:line, function, text)]"""
    out = []
    sh = "|".join(SHARED)
    store = re.compile(r"(?:\+\+|--)\s*\(?\s*g_stateFlags\s*\.\s*(?:%s)\b|g_stateFlags\s*\.\s*(?:%s)\b[\w.\s]*?\)*\s*"
                       r"(?:(?:<<|>>|[|&^+\-*/%%])?=(?!=)|\+\+|--)|\bg_stateFlags\s*=(?!=)" % (sh, sh))
    # the address of the block or of a shared byte (a write through a pointer); other members are not shared
    addr = re.compile(r"(?<![&\w\]])&\s*g_stateFlags\b(?!\s*\.\s*(?!(?:%s)\b)\w)" % sh)
    files = sorted(RE.glob("src/**/*.c")) + sorted(RE.glob("gcc/port/*.c")) + sorted(RE.glob("include/me3k/*.h"))
    for f in files:
        fn = "?"
        lines = strip_comments(f.read_text(encoding="utf-8", errors="replace")).splitlines()
        for i, line in enumerate(lines, 1):
            m = re.match(r"^[A-Za-z_][\w \*]*?\b(\w+)\s*\([^;]*$", line)
            if m:
                fn = m.group(1)
            elif line.startswith("}"):
                fn = "?"                                     # the function ended: no name carries over
            if f.name == "state_flags.h" and "SF_SET" in line:
                continue                                     # the macro itself
            nxt = lines[i] if i < len(lines) else ""         # an operator at the start of the next line
            if re.search(r"\bg_stateFlags\s*$", line) and re.match(r"\s*\.", nxt):
                line = line + " " + nxt.strip()              # g_stateFlags / .b5.x = 1 over two lines
            if re.search(r"g_stateFlags\s*\.\s*(?:%s)\b[\w.\s]*$" % sh, line) and re.match(r"\s*(?:<<|>>|[|&^+\-*/%%])?=(?!=)", nxt):
                line = line + " " + nxt.strip()
            whole = addr.search(line)
            if fn in ISLAND_FNS:
                continue
            if fn not in ISR_WRITERS and store.search(line) or whole and fn not in WHOLE_OK:
                out.append(("%s:%d" % (f.relative_to(RE).as_posix(), i), fn, line.strip()))
    return out


# g_sysFlags (me3k/sys_flags.h): tasks write its four bytes only through SysFlags_Write / SYSF_Bn_SET (an OS
# critical section). Plain writes allowed: LinkWatchdog_Check (the TIMER3 interrupt, b2: a task's critical
# section masks it, so it never cuts into a locked write; the jump to the image follows) and main (before
# OSStart). The whole-word clears of Settings_LoadAll (Task06, at its start: one store each, as in Sofar's
# original) are allowed: what they wipe is either not read or set again (sys_flags.h). The allow-lists are per
# function, not per byte: an interrupt or code before OSStart may write any byte plainly.
B_PLAIN_OK = {("src/app/ee_misc.c", "LinkWatchdog_Check"), ("src/app/main.c", "main")}
SYSW_OK = {("src/app/settings_loadall.c", "Settings_LoadAll"), ("gcc/port/ce_menu.c", "SysFlags_Write")}
B_MASKS = {"SYSF_B0_BUSY": "busy", "SYSF_B0_MENU_IDLE": "menuIdle", "SYSF_B0_DSP_REPLIED": "dspReplied",
           "SYSF_B0_DSP_ALIVE": "dspAlive", "SYSF_B0_DSP_SEEN": "dspSeen", "SYSF_B0_DSP_READY": "dspReady",
           "SYSF_B0_SD_OK": "sdOk", "SYSF_B0_IN_HOME": "inHome",
           "SYSF_B1_LOG_PENDING": "logPending", "SYSF_B1_LOG_FAILED": "logFailed", "SYSF_B1_DSP_NEW_DAY": "dspNewDay",
           "SYSF_B1_ADDR_CHANGED": "addrChanged", "SYSF_B1_REQ_DONE": "reqDone", "SYSF_B1_BMS_COMM_OK": "bmsCommOk",
           "SYSF_B2_LIVE_SCREEN": "liveScreen", "SYSF_B2_IN_WIZARD": "inWizard", "SYSF_B2_ENERGY_PAGE": "energyPage",
           "SYSF_B2_FORCED_CHARGE": "forcedCharge", "SYSF_B2_DISCHARGE_BLOCKED": "dischargeBlocked",
           "SYSF_B2_REDRAW": "redraw", "SYSF_B3_IN_WORK_MODE": "inWorkMode"}


def b_mask_problems(named):
    """the SYSF_Bn_* masks of sys_flags.h against the bit-field layout (a wrong mask writes another bit); a
    SYSF_Bn_SET / SysFlags_Write(n, ...) whose mask names a bit of another byte"""
    t = strip_comments((RE / "include" / "me3k" / "sys_flags.h").read_text(encoding="utf-8"))
    vals = {k: int(v, 0) for k, v in re.findall(r"\b(SYSF_B\d_\w+)\s*=\s*(0x[0-9A-Fa-f]+|\d+)", t)}
    out = []
    for k, field in B_MASKS.items():
        pl = named.get(field)
        if k not in vals or pl is None or pl[0] != int(k[6]) or vals[k] != 1 << pl[1]:
            out.append("%s = %s, but %s is at %s" % (k, hex(vals[k]) if k in vals else "?", field, fmt(pl) if pl else "?"))
    want = (1 << named["forcedCharge"][1]) | (1 << named["dischargeBlocked"][1])
    if vals.get("SYSF_B2_ENERGY_BITS") != want:
        out.append("SYSF_B2_ENERGY_BITS is not forcedCharge | dischargeBlocked (%s)" % hex(want))
    for k in set(vals) - set(B_MASKS) - {"SYSF_B2_ENERGY_BITS"}:
        out.append("%s is not in B_MASKS (stateflags.py): add it there" % k)
    for f in sorted(RE.glob("src/**/*.c")) + sorted(RE.glob("gcc/port/*.c")):
        txt = strip_comments(f.read_text(encoding="utf-8", errors="replace"))
        calls = [(m, m.group(1)) for m in re.finditer(r"\bSYSF_B(\d)_SET\s*\(([^,]*),", txt)]
        calls += [(m, m.group(1)) for m in re.finditer(r"\bSysFlags_Write\s*\(\s*(\d)\s*,([^,]*),", txt)]
        calls += [(m, m.group(1)) for m in re.finditer(r"\bSYSF_SET\s*\(\s*(\d)\s*,([^,]*),", txt)]
        calls += [(m, "2") for m in re.finditer(r"\bSysFlags_B2Write\s*\(()([^,]*),", txt)]
        for m in re.finditer(r"(?<!void )\b(SysFlags_Write|SYSF_SET)\s*\(\s*(?![0-3]\s*,)", txt):
            out.append("%s:%d: %s with a byte number that is not a literal 0..3" % (
                f.relative_to(RE).as_posix(), txt.count("\n", 0, m.start()) + 1, m.group(1)))
        for m, byte in calls:
            if not re.search(r"\bSYSF_B\d_\w+", m.group(2)):
                out.append("%s:%d: a write of byte %s with a mask that names no SYSF_Bn_ bit" % (
                    f.relative_to(RE).as_posix(), txt.count("\n", 0, m.start()) + 1, byte))
            for other in re.findall(r"\bSYSF_B(\d)_\w+", m.group(2)):
                if other != byte:
                    out.append("%s:%d: a write of byte %s with a mask of byte %s" % (
                        f.relative_to(RE).as_posix(), txt.count("\n", 0, m.start()) + 1, byte, other))
    return out


def b_writes():
    """plain writes of a g_sysFlags byte (or of the whole block, also through SYS_FLAGS_NOW) outside the allowed
    functions; a write over two lines is joined"""
    out = []
    blk = r"(?:\bg_sysFlags\b|\bSYS_FLAGS_NOW\b)"
    op = r"(?:(?:<<|>>|[|&^+\-*/%])?=(?!=)|\+\+|--)"
    store = re.compile(r"%s\s*\.\s*b[0-3]\b[\w.\s]*?\)*\s*%s|(?:\+\+|--)\s*\(?\s*%s\s*\.\s*b[0-3]\b" % (blk, op, blk))
    whole = re.compile(r"%s\s*(?:\.\s*w\s*)?(?:(?:<<|>>|[|&^+\-*/%%])?=(?!=)|\+\+|--)|(?:\+\+|--)\s*%s" % (blk, blk))
    # an address taken (not a bitwise and): of the block, a byte or .w (a write through a pointer)
    addr = re.compile(r"(?:^|[(=,;{?:]|\(\s*(?:const\s+|volatile\s+)*(?:\w+_t|char|void|int|unsigned)\s*\**\s*\)"
                      r"|\breturn|&&|\|\|)\s*&\s*\(?\s*%s" % blk)
    files = (sorted(RE.glob("src/**/*.c")) + sorted(RE.glob("gcc/port/*.[ch]")) + sorted(RE.glob("include/*.h"))
             + sorted(RE.glob("include/me3k/*.h")))
    for f in files:
        fn = "?"
        lines = strip_comments(f.read_text(encoding="utf-8", errors="replace")).splitlines()
        for i, line in enumerate(lines, 1):
            m = re.match(r"^[A-Za-z_][\w \*]*?\b(\w+)\s*\([^;]*$", line)
            if m:
                fn = m.group(1)
            elif line.startswith("}"):
                fn = "?"
            if f.name == "sys_flags.h" and line.startswith("#define SYS_FLAGS_NOW"):
                continue                                     # the fresh-read macro (writes through it are caught)
            nxt = lines[i].strip() if i < len(lines) else ""
            if re.search(r"%s(?:\s*\.\s*b[0-3]\b[\w.\s]*)?\s*$" % blk, line) and re.match(r"(?:\.|\w|%s)" % op, nxt):
                line = line + " " + nxt                      # g_sysFlags.b2 / .redraw = 0 over two lines
            rel = f.relative_to(RE).as_posix()
            if (store.search(line) and (rel, fn) not in B_PLAIN_OK
                    or (whole.search(line) or addr.search(line)) and (rel, fn) not in SYSW_OK):
                out.append(("%s:%d" % (f.relative_to(RE).as_posix(), i), fn, line.strip()))
    return out


def place_of(b, bi, sz):
    return (b, bi) if bi is not None else ((b, None) if sz <= 4 else None)


def fmt(p):
    return "+0x%02X%s" % (p[0], " bit %d" % p[1] if p[1] is not None else "")


def named_members(fields):
    named = {}
    for p, b, bi, nb, sz in fields:
        leaf = p.split(".")[-1]
        pl = place_of(b, bi, sz)
        if pl and (bi is None or nb == 1) and not generic(leaf) and not re.fullmatch(r"b\d+|b[0-9a-f]{2}|w|hi|[rx][0-9a-f]{2}", leaf):
            named[leaf] = pl
    return named


def check(sym):
    fields = declaration(sym)
    named = named_members(fields)
    doc = documented(sym)
    problems = []
    for n, pl in doc.items():
        if n not in named and n not in {p.split(".")[-1] for p, *_ in fields}:
            problems.append("%s.%s (docs, %s) is not in the declaration" % (sym, n, fmt(pl)))
        elif n in named and named[n] != pl:
            problems.append("%s.%s: docs say %s, the declaration has %s" % (sym, n, fmt(pl), fmt(named[n])))
    for n, pl in named.items():
        if n not in doc:
            problems.append("%s.%s (%s) is not in docs/%s" % (sym, n, fmt(pl), BLOCKS[sym][2]))
    for f in local_declarations(sym):
        problems.append("%s declares %s itself (use include/me3k/%s)" % (f, sym, BLOCKS[sym][0]))
    if sym == "g_stateFlags":
        for where, fn, text in unprotected_writes():
            problems.append("%s (%s): %s - a shared bit-field byte: use SF_SET" % (where, fn, text))
    if sym == "g_sysFlags":
        problems += b_mask_problems(named)
        for where, fn, text in b_writes():
            problems.append("%s (%s): %s - a byte with writers in several tasks: use SYSF_Bn_SET / SysFlags_Write"
                            % (where, fn, text))
    print("%-13s %d named members, %d in the docs, %d problems" % (sym, len(named), len(doc), len(problems)))
    return problems


def main():
    av = sys.argv[1:]
    sym = av[av.index("--block") + 1] if "--block" in av else "g_stateFlags"
    if "--at" in av:
        fields = declaration(sym)
        want = av[av.index("--at") + 1]
        wb, _, wbit = want.partition(".")
        wb = int(wb, 0)
        for p, b, bi, nb, sz in fields:
            hit = (b <= wb < b + sz and not wbit) if bi is None else (b == wb and (not wbit or bi <= int(wbit) < bi + nb))
            if hit:
                where = "+0x%02X" % b + (" bit %d%s" % (bi, ".." + str(bi + nb - 1) if nb > 1 else "") if bi is not None else " (%d bytes)" % sz)
                print("%-20s %s" % (where, p))
        return 0
    if "--map" in av:
        for n, pl in sorted(named_members(declaration(sym)).items(), key=lambda x: (x[1][0], -1 if x[1][1] is None else x[1][1])):
            print("%-12s %s" % (fmt(pl), n))
        return 0
    problems = []
    for s in BLOCKS:
        problems += check(s)
    for s in problems:
        print("PROBLEM ", s)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
