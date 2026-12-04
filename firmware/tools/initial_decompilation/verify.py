# SPDX-License-Identifier: 0BSD
"""Per-function match verifier (compile only; within the MDK-Lite licence).

For every src/**/*.c: compile with the calibrated settings, read each function section back
through fromelf, and compare with ARM.bin at the address from config/symbols.txt:
  - every byte not covered by a relocation must be identical;
  - each BL/B.W must, in the firmware, target the address symbols.txt gives the callee;
  - each ABS32 word in the firmware must equal the symbol address (+1 for Thumb code);
  - the section must fit its slot (up to the next code symbol).
Exit 0 when every compiled function matches.

usage: python tools/initial_decompilation/verify.py [glob]      e.g.  python tools/initial_decompilation/verify.py "app/modbus*"
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import struct
import sys

import me3k


def check_section(sec, rel_path, fw, syms, starts):
    problems = []
    entry = syms.get(sec.name)
    if entry is None:
        return None, [f"{sec.name} not in symbols.txt"]
    a = entry.addr
    start = a - me3k.FLASH_BASE
    slot = me3k.slot_end(a, starts, me3k.FLASH_BASE + len(fw)) - a
    data = sec.data
    if len(data) > slot and not is_same(sec.name):
        problems.append(f"size {len(data)} > slot {slot}")
    masked = bytearray(len(data))
    for r in sec.relocs:
        if r.type == "R_ARM_NONE":          # printf feature markers (_printf_percent ...), no bytes
            continue
        key =f"{rel_path}:{r.sym}" if r.sym.startswith(".") else r.sym   # file-local sections
        t = syms.get(key)
        for i in range(4):
            if r.offset + i < len(masked):
                masked[r.offset + i] = 1
        if t is None:
            problems.append(f"reloc to '{key}' not in symbols.txt")
            continue
        if r.type in ("R_ARM_THM_CALL", "R_ARM_THM_JUMP24"):
            got = me3k.thumb_branch_target(fw, start + r.offset, a + r.offset)
            if got != t.addr:
                problems.append(f"+0x{r.offset:X}: firmware branches to 0x{got:05X}, {key} is 0x{t.addr:05X}")
        elif r.type == "R_ARM_ABS32":
            addend = struct.unpack_from("<I", data, r.offset)[0]
            want = (t.addr + addend + (1 if t.is_code else 0)) & 0xFFFFFFFF
            have = struct.unpack_from("<I", fw, start + r.offset)[0]
            if have != want:
                problems.append(f"+0x{r.offset:X}: firmware word 0x{have:08X}, expected {key} = 0x{want:08X}")
        else:
            problems.append(f"unsupported relocation {r.type} at +0x{r.offset:X}")
    diff = [i for i in range(len(data)) if not masked[i] and start + i < len(fw) and data[i] != fw[start + i]]
    if diff:
        problems.append(f"{len(diff)} bytes differ, first at +0x{diff[0]:X}")
    # "NOT 1:1" functions (reviewed, see README): accepted as NEAR only when the code
    # fills the original slot exactly (<= 3 bytes alignment pad) so no other address moves
    if is_near(sec.name) and slot - len(data) > 3:
        problems.append(f"size {len(data)} < slot {slot} (NEAR needs the same size)")
    return a, problems


# The status of a function that is not byte-identical is the comment directly above its
# definition in src:
#   /* NOT 1:1 (Name): <what differs> */  -> NEAR: accepted when tools/regmap.py proves it
#       equivalent (same operations, register allocation only) and the size is the same
#   /* NO BIN MATCH, SAME EFFECT (Name): <what differs> */  -> SAME: other instructions and maybe
#       another size than the original, accepted when tools/equiv.py (differential execution of
#       original and compiled code on fuzzed inputs) finds no difference and reaches
#       SAME_MIN_COVERAGE % of the instructions.
NEAR_TAG = "NOT 1:1"
SAME_TAG = "NO BIN MATCH, SAME EFFECT"
_STATUS = None


def _status():
    global _STATUS
    if _STATUS is None:
        import re
        near, same = set(), set()
        for f in (me3k.RE / "src").rglob("*.c"):
            text = f.read_text(errors="replace")
            near.update(re.findall(r"/\* NOT 1:1 \((\w+)\)", text))
            same.update(re.findall(r"/\* NO BIN MATCH, SAME EFFECT \((\w+)\)", text))
        _STATUS = (near, same)
    return _STATUS


def is_near(name):
    return name in _status()[0]


def is_same(name):
    return name in _status()[1]


SAME_MIN_COVERAGE = 90
_SAME_CACHE = None


def same_ok(sec, src):
    """(ok, note) for a "NO BIN MATCH, SAME EFFECT" function. The equiv.py result is cached in
    config/equiv_cache.json by a hash of the compiled code + relocations + options, so a full
    verify only reruns the (slow) test for functions whose code changed."""
    global _SAME_CACHE
    import hashlib
    import json
    import re
    import subprocess
    cpath = me3k.RE / "config" / "equiv_cache.json"
    if _SAME_CACHE is None:
        _SAME_CACHE = json.loads(cpath.read_text()) if cpath.exists() else {}
    opts = []
    opath = me3k.RE / "config" / "equiv_opts.tsv"
    if opath.exists():
        for line in opath.read_text().splitlines():
            f = line.split("\t")
            if len(f) >= 2 and f[0] == sec.name:
                opts = f[1].split()
    key = hashlib.sha256(bytes(sec.data) + repr([(r.offset, r.type, r.sym) for r in sec.relocs]).encode()
                         + " ".join(opts).encode()).hexdigest()
    hit = _SAME_CACHE.get(sec.name)
    if hit and hit.get("key") == key:
        last = hit["result"]
    else:
        r = subprocess.run([sys.executable, str(me3k.DECOMP / "equiv.py"), str(src), sec.name,
                            "--runs", "20000", "--time", "150", "--stale", "4000"] + opts,
                           capture_output=True, text=True, cwd=str(me3k.RE))
        last = (r.stdout.strip().splitlines() or ["equiv: no output"])[-1]
        if last.startswith("SAME-EFFECT"):          # only passes are cached; a failure is retested
            _SAME_CACHE[sec.name] = {"key": key, "result": last}
            cpath.write_text(json.dumps(_SAME_CACHE, indent=1, sort_keys=True) + "\n")
    m = re.search(r"\((\d+)%\)", last)
    if not last.startswith("SAME-EFFECT"):
        return False, last
    if not m or int(m.group(1)) < SAME_MIN_COVERAGE:
        return False, f"coverage below {SAME_MIN_COVERAGE}%: " + last
    return True, last


def near_ok(name, problems, src):
    """True when a "NOT 1:1" function differs only in its (unrelocated) code bytes AND
    tools/regmap.py proves it equivalent to the original (same operations, register allocation
    only). Returns (ok, note)."""
    if not (is_near(name) and problems and all(" bytes differ, first at " in p for p in problems)):
        return False, ""
    import subprocess
    r = subprocess.run([sys.executable, str(me3k.DECOMP / "regmap.py"), str(src), name],
                       capture_output=True, text=True, cwd=str(me3k.RE))
    last = (r.stdout.strip().splitlines() or ["regmap: no output"])[-1]
    return last.startswith("PROVEN"), last


def check_library(fw, syms, starts, report):
    """config/libfuncs.tsv: ARM library sections found by tools/armlib.py (the original object code).
    Each recorded pattern must still equal ARM.bin; every code symbol whose slot is covered by
    such sections (alignment padding of <= 3 bytes at the end allowed) is a LIB match."""
    path = me3k.RE / "config" / "libfuncs.tsv"
    if not path.exists():
        return 0, 0, 0
    cov = {}
    for line in path.read_text().splitlines():
        if not line or line.startswith("#"):
            continue
        addr, src, name, pat = line.split("\t")
        a = int(addr, 16)
        raw = bytes.fromhex(pat.replace("??", "00"))
        bad = [i for i in range(len(raw)) if pat[2 * i:2 * i + 2] != "??" and fw[a - me3k.FLASH_BASE + i] != raw[i]]
        if bad:
            report.append(f"MISMATCH {name:<32} 0x{a:05X} {len(raw):5} bytes (library {src})")
            report.append(f"           {len(bad)} bytes differ, first at +0x{bad[0]:X}")
            continue
        for i in range(len(raw)):
            cov[a + i] = src
    total = ok = nbytes = 0
    end_fw = me3k.FLASH_BASE + len(fw)
    starts = sorted(set(starts) | {s.addr for s in syms.values() if me3k.in_flash(fw, s.addr)})
    for s in sorted((s for s in syms.values() if s.is_code and s.addr in cov), key=lambda s: s.addr):
        end = me3k.slot_end(s.addr, starts, end_fw)
        n = sum(1 for x in range(s.addr, end) if x in cov)
        last = max(x for x in range(s.addr, end) if x in cov) + 1
        total += 1
        if n == last - s.addr and end - last <= 3:
            ok += 1
            nbytes += n
            report.append(f"LIB      {s.name:<32} 0x{s.addr:05X} {n:5} bytes ({cov[s.addr]})")
        else:
            report.append(f"MISMATCH {s.name:<32} 0x{s.addr:05X} {end - s.addr:5} bytes (library: only {n} bytes covered)")
    return total, ok, nbytes


def inside_lines(report):
    """Ghidra function entries (out/functions.csv) that are not functions of their own but lie
    inside a matched function (Ghidra split it, e.g. 'nop; b .' handlers): INSIDE lines, which
    todo.py counts as done."""
    import csv
    import re
    ranges, done = [], set()
    for line in report:
        m = re.match(r"(MATCH|LIB)\s+(\S+)\s+0x([0-9A-F]+)\s+(\d+) bytes", line)
        if m:
            a, n = int(m.group(3), 16), int(m.group(4))
            ranges.append((a, a + n, m.group(2)))
            done.add(a)
    out = []
    for r in csv.DictReader(open(me3k.RE / "out" / "functions.csv")):
        e = int(r["entry"], 16)
        if e in done:
            continue
        for lo, hi, name in ranges:
            if lo < e < hi:
                out.append(f"INSIDE   {r['name']:<32} 0x{e:05X}       (inside {name})")
                break
    return out


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    pattern = args[0] if args else "**/*"
    if not pattern.endswith(".c"):
        pattern += ".c"
    fw = me3k.firmware()
    syms, starts = me3k.load_symbols()
    total = ok = matched_bytes = near = same = 0
    report = []
    seen = {}
    srcs = sorted((me3k.RE / "src").glob(pattern)) + sorted((me3k.RE / "src").glob(pattern[:-2] + ".s"))
    for src in srcs:
        rel = src.relative_to(me3k.RE / "src").as_posix()
        obj = me3k.OBJ_DIR / (rel.replace("/", "__")[:-2] + ".o")
        good, msgs = me3k.compile_c(src, obj)
        for m in msgs:
            if "Warning" in m or "Error" in m:
                print(f"  {rel}: {m}")
        if not good:
            raise SystemExit(f"armcc failed: {rel}")
        # library sources marked "verify: unlinked-ok" may hold functions the linker dropped
        # (unused sections): those without a symbols.txt entry are listed, not counted
        unlinked_ok = "verify: unlinked-ok" in src.read_text(errors="replace")[:4000]
        for sec in me3k.read_object(obj).values():
            if unlinked_ok and sec.name not in syms:
                report.append(f"UNLINKED {sec.name:<32}         {len(sec.data):5} bytes ({rel})")
                continue
            total += 1
            a, problems = check_section(sec, rel, fw, syms, starts)
            if sec.name in seen and seen[sec.name] != rel:
                problems.append(f"DUPLICATE: also defined in {seen[sec.name]}")
            seen.setdefault(sec.name, rel)
            where = f"0x{a:05X}" if a is not None else "   ?   "
            if not problems:
                ok += 1
                matched_bytes += len(sec.data)
                report.append(f"MATCH    {sec.name:<32} {where} {len(sec.data):5} bytes ({rel})")
            elif (nr := near_ok(sec.name, problems, src))[0]:
                near += 1
                report.append(f"NEAR     {sec.name:<32} {where} {len(sec.data):5} bytes ({rel}) {problems[0]}")
            elif (sr := (False, "not run (relocation / symbol problem)")) and is_same(sec.name) and not any("reloc" in p or "not in symbols" in p or "DUPLICATE" in p for p in problems) \
                    and (sr := same_ok(sec, src))[0]:
                same += 1
                cov = sr[1].split("coverage ")[1].split(";")[0] if "coverage " in sr[1] else ""
                report.append(f"SAME     {sec.name:<32} {where} {len(sec.data):5} bytes ({rel}) equiv: {cov}")
            else:
                if nr[1]:
                    problems.append("regmap: " + nr[1])
                if is_same(sec.name):          # byte differences are expected here
                    problems = [p for p in problems if "reloc" in p or "not in symbols" in p or "DUPLICATE" in p]
                    problems.append("equiv: " + sr[1])
                report.append(f"MISMATCH {sec.name:<32} {where} {len(sec.data):5} bytes ({rel})")
                report += [f"           {p}" for p in problems]
    if pattern == "**/*.c" or "--lib" in sys.argv:
        t, o, b = check_library(fw, syms, starts, report)
        total, ok, matched_bytes = total + t, ok + o, matched_bytes + b
    verbose = "-v" in sys.argv
    shown = report if verbose else [r for r in report if not r.startswith(("MATCH ", "LIB "))]
    if shown:
        print("\n".join(shown))
    summary = f"{ok}/{total} functions match ({matched_bytes} bytes, {100.0 * matched_bytes / len(fw):.2f}% of the image)"
    if near:
        summary += f", {near} NEAR ({NEAR_TAG}, register allocation only)"
    if same:
        summary += f", {same} SAME ({SAME_TAG}, tested equivalent)"
    print(summary)
    (me3k.RE / "build").mkdir(exist_ok=True)
    if pattern == "**/*.c":
        report += inside_lines(report)
        (me3k.RE / "build" / "verify_report.txt").write_text("\n".join(report + [summary]) + "\n")
    sys.exit(0 if ok + near + same == total else 1)


if __name__ == "__main__":
    main()
