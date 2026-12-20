# SPDX-License-Identifier: 0BSD
"""Cross-file prototype check with the compiler's own type system.

Compiles every source with -flto and makes a partial LTO link, so GCC reports every function
whose declaration in one file does not match its definition in another (-Wlto-type-mismatch),
also for functions made by macros. Prints the declaration and the definition side by side and
classifies the mismatch:
  DANGER  the definition's parameter is narrower than the declaration a caller uses (a pointer
          or wider value passed through u8 / u16: GCC may truncate it), or a caller assumes a
          narrower return type than the definition returns
  ok      the caller's view is the wider one for returns / the narrower one for parameters
          (same values on both sides), or only signedness / pointer target types differ
Mismatches that were looked at are listed with the reason in config/proto_reviewed.txt
("reviewed"). Diagnostics only: the LTO objects are not used for the image.

usage: protomismatch.py [--all] [--define NAME]...      -> build/protomismatch.txt
--define: a build option (gccbuild --define), so that the code of CE_SOFT_LOG / CE_CAN_MONITOR is checked too.
"""
import collections
import concurrent.futures as cf
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import gccbuild

RE = gccbuild.RE
WIDTH = {"void": 0, "char": 1, "u8": 1, "uint8_t": 1, "int8_t": 1, "s8": 1, "BYTE": 1, "unsigned char": 1,
         "signed char": 1, "_Bool": 1, "u16": 2, "uint16_t": 2, "int16_t": 2, "s16": 2, "short": 2, "WORD": 2,
         "WCHAR": 2, "unsigned short": 2, "INT16U": 2, "INT8U": 1, "INT32U": 4, "UINT": 4, "DWORD": 4,
         "FRESULT": 1, "DSTATUS": 1, "DRESULT": 1}


def width(t):
    t = re.sub(r"\b(const|volatile|static|extern|register)\b", "", t).strip()
    if "*" in t or "[" in t:
        return 4, "ptr"
    t = re.sub(r"\s+\w+$", "", t) if re.search(r"\s\w+$", t) and t.split()[-1] not in WIDTH and len(t.split()) > 1 else t
    return WIDTH.get(t.strip(), 4), t.strip()


AS_BUILT = {}   # alias -> function, from the ME3K_AS_BUILT declarations of the C files


def proto(path, line, name):
    """(return type, [parameter types]) of the declaration / definition of name at path:line."""
    try:
        text = path.read_text(errors="replace").splitlines()
    except OSError:
        return None
    chunk = " ".join(text[max(0, line - 2):line + 6])
    a = re.search(r"ME3K_AS_BUILT\(\s*([^,]+?)\s*,\s*%s\s*,\s*\w+\s*,\s*\(([^)]*)\)\s*\)" % re.escape(name), chunk)
    if a:                       # an alias with the caller's old view (include/me3k/as_built.h)
        params = [p.strip() for p in a.group(2).split(",")] if a.group(2).strip() not in ("", "void") else []
        return a.group(1).strip(), params
    m = re.search(r"([\w\s\*]+?)\b%s\s*\(([^)]*)\)" % re.escape(name), chunk)
    if not m and name in AS_BUILT:   # the definition, under the function's own name
        m = re.search(r"([\w\s\*]+?)\b%s\s*\(([^)]*)\)" % re.escape(AS_BUILT[name]), chunk)
    if not m:
        return None
    ret = m.group(1).replace("extern", "").strip().split(",")[-1].strip()
    params = [p.strip() for p in m.group(2).split(",")] if m.group(2).strip() not in ("", "void") else []
    return ret, params


def main():
    out = RE / "gcc" / "build" / "lto"
    out.mkdir(parents=True, exist_ok=True)
    srcs = [s for s in gccbuild.sources() if s.suffix == ".c"]
    for s in srcs:
        for al, fn in re.findall(r"ME3K_AS_BUILT\(\s*[^,]+?\s*,\s*(\w+)\s*,\s*(\w+)\s*,", s.read_text(errors="replace")):
            AS_BUILT[al] = fn
    av = sys.argv[1:]
    flags = [f for f in gccbuild.COMMON if f != "-g"] + ["-Og", "-flto"] + ["-D" + av[i + 1] for i, a in enumerate(av[:-1]) if a == "--define"]

    def one(s):
        o = out / (s.relative_to(RE).as_posix().replace("/", "__")[:-2] + ".o")
        r = subprocess.run([gccbuild.GCC] + flags + ["-c", str(s), "-o", str(o)], capture_output=True, text=True,
                           timeout=180)
        return o, r.returncode

    objs = []
    with cf.ThreadPoolExecutor(max_workers=8) as ex:
        for o, rc in ex.map(one, srcs):
            if rc:
                print("compile error", o.name)
                return 2
            objs.append(str(o))
    rsp = out / "objs.rsp"
    rsp.write_text("\n".join('"%s"' % o.replace("\\", "/") for o in objs))
    r = subprocess.run([gccbuild.GCC, "-mcpu=cortex-m3", "-mthumb", "-Og", "-flto", "-Wlto-type-mismatch", "-r",
                        "-nostdlib", "-flinker-output=nolto-rel", "@" + str(rsp), "-o", str(out / "all.o")],
                       capture_output=True, text=True, timeout=900)
    if r.returncode:                 # a failed link leaves no warnings to read: never "0 mismatching"
        print("LTO link failed (rc %d):\n%s" % (r.returncode, r.stderr[-2000:]))
        return 2
    by_name = {s.name: s for s in srcs}
    rows, seen = [], set()
    for b in re.split(r"(?m)^(?=\S.*: warning: )", r.stderr):
        m = re.search(r"([\w\.]+\.c):(\d+):\d+: warning: type of '(\w+)' does not match original declaration", b)
        d = re.search(r"([\w\.]+\.c):(\d+):\d+: note: '\w+' was previously declared here", b)
        if not m or not d or "type mismatch in parameter" not in b and "return value type mismatch" not in b:
            continue
        name = m.group(3)
        p1 = proto(by_name[m.group(1)], int(m.group(2)), name) if m.group(1) in by_name else None
        p2 = proto(by_name[d.group(1)], int(d.group(2)), name) if d.group(1) in by_name else None
        if not p1 or not p2:
            rows.append(("?", name, m.group(1), d.group(1), "could not read the prototypes", "", ""))
            continue
        # which one is the definition? the one whose line is followed by '{'
        def is_def(f, l):
            t = by_name[f].read_text(errors="replace").splitlines()
            return "{" in " ".join(t[l - 1:l + 2]) and ";" not in t[l - 1]
        if is_def(m.group(1), int(m.group(2))) and not is_def(d.group(1), int(d.group(2))):
            decl, dfn, fdecl, fdef = p2, p1, d.group(1), m.group(1)
        else:
            decl, dfn, fdecl, fdef = p1, p2, m.group(1), d.group(1)
        key = (name, fdecl)
        if key in seen:
            continue
        seen.add(key)
        notes, danger = [], False
        rw_decl, rw_def = width(decl[0])[0], width(dfn[0])[0]
        if rw_decl != rw_def:
            if 0 < rw_decl < rw_def:
                danger = True
                notes.append("caller assumes a %d-byte return, definition returns %d bytes" % (rw_decl, rw_def))
            else:
                notes.append("return %d vs %d bytes (caller's view is wider or void)" % (rw_decl, rw_def))
        for i in range(max(len(decl[1]), len(dfn[1]))):
            a = width(decl[1][i]) if i < len(decl[1]) else (None, "-")
            c = width(dfn[1][i]) if i < len(dfn[1]) else (None, "-")
            if a[0] != c[0] or (a[1] == "ptr") != (c[1] == "ptr"):
                if a[0] is None or c[0] is None:
                    notes.append("parameter %d: only on one side" % (i + 1))
                    danger = danger or c[0] is not None
                elif c[0] < a[0] or (a[1] == "ptr" and c[1] != "ptr" and c[0] < 4):
                    danger = True
                    notes.append("parameter %d: caller passes %s, definition takes %s" % (i + 1, decl[1][i], dfn[1][i]))
                else:
                    notes.append("parameter %d: caller passes %s, definition takes %s (narrowed by the caller)"
                                 % (i + 1, decl[1][i], dfn[1][i]))
        rows.append(("DANGER" if danger else "ok", name, fdecl, fdef, "; ".join(notes) or "types differ in name only",
                     "%s (%s)" % (decl[0], ", ".join(decl[1])), "%s (%s)" % (dfn[0], ", ".join(dfn[1]))))
    ok = {}
    rv = RE / "config" / "proto_reviewed.txt"
    if rv.exists():
        for l in rv.read_text().splitlines():
            f = l.split("	")
            if len(f) >= 2 and not l.startswith("#"):
                ok[f[0]] = f[1]
    fn = lambda name: AS_BUILT.get(name, name)   # an alias is reviewed under its function's name
    rows = [(("reviewed", r_[1], r_[2], r_[3], ok[fn(r_[1])] + " | " + r_[4], r_[5], r_[6])
             if r_[0] in ("DANGER", "?") and fn(r_[1]) in ok else r_) for r_ in rows]
    rows.sort()
    lines = ["%-6s %-26s %-22s -> %-18s %s\n         declared: %s\n         defined:  %s" % r_ for r_ in rows]
    (RE / "build" / "protomismatch.txt").write_text("\n".join(lines) + "\n")
    n = collections.Counter(r_[0] for r_ in rows)
    print("%d mismatching declarations: %s; build/protomismatch.txt" % (len(rows), dict(n)))
    for r_ in rows:
        if r_[0] not in ("ok", "reviewed") or "--all" in sys.argv:
            print("%-6s %-26s %-20s %s" % (r_[0], r_[1], r_[2], r_[4][:150]))
    return 1 if n.get("DANGER") or n.get("?") else 0


if __name__ == "__main__":
    sys.exit(main())
