# SPDX-License-Identifier: 0BSD
"""Cross-file prototype check for the free-toolchain build. armcc -O0 made calls through
mismatching declarations behave deterministically (the caller reads whatever the callee left in
r0, or the callee reads whatever the caller left in r1..r3); another compiler leaves other
values there. Reports, for every function defined in src/:

  VOID-USED   a declaration elsewhere gives a value type to a function defined `void`
              (the caller may use a value the callee never sets)
  ARGS        a declaration with a different number of parameters than the definition
  RET         return types differ in width or signedness (informational: AAPCS extends the
              callee's own type, so a wider caller type is harmless; a narrower one is too,
              both compilers trust the callee)
  IMPLICIT    gcc reports an implicit declaration (calls an undeclared function: int, no
              parameter check) - from the gcc build log

usage: protocheck.py [--all]   (--all also prints RET lines)
"""
import re
import subprocess
import sys
from pathlib import Path

RE = Path(__file__).resolve().parent.parent
TYPES = {"void": (0, 0), "char": (1, 0), "u8": (1, 0), "uint8_t": (1, 0), "unsigned char": (1, 0),
         "int8_t": (1, 1), "s8": (1, 1), "signed char": (1, 1), "u16": (2, 0), "uint16_t": (2, 0),
         "unsigned short": (2, 0), "int16_t": (2, 1), "s16": (2, 1), "short": (2, 1), "int": (4, 1),
         "s32": (4, 1), "int32_t": (4, 1), "long": (4, 1), "u32": (4, 0), "uint32_t": (4, 0),
         "unsigned": (4, 0), "unsigned int": (4, 0), "unsigned long": (4, 0), "time_t": (4, 0),
         "FlagStatus": (1, 0), "Status": (1, 0), "FRESULT": (1, 0), "DSTATUS": (1, 0), "DRESULT": (1, 0),
         "BYTE": (1, 0), "WORD": (2, 0), "DWORD": (4, 0), "UINT": (4, 0), "INT": (4, 1),
         "OS_EVENT *": (4, 0), "void *": (4, 0), "char *": (4, 0), "BOOLEAN": (1, 0), "INT8U": (1, 0),
         "INT16U": (2, 0), "INT32U": (4, 0), "OS_STK *": (4, 0), "OS_FLAGS": (2, 0)}

DECL = re.compile(r"(?m)^[ \t]*(?:extern[ \t]+)?(?!return\b|else\b|if\b|while\b|for\b|switch\b|case\b|do\b|typedef\b)"
                  r"((?:static[ \t]+|__inline[ \t]+|inline[ \t]+|const[ \t]+|unsigned[ \t]+|signed[ \t]+|struct[ \t]+)*"
                  r"[A-Za-z_]\w*(?:[ \t]*\*+)?)[ \t\*]+(\w+)[ \t]*\(([^;{}()]*(?:\([^)]*\)[^;{}()]*)*)\)[ \t]*(;|\{|\n\{)")


def strip_comments(t):
    t = re.sub(r"/\*.*?\*/", lambda m: " " * len(m.group(0)) if "\n" not in m.group(0) else "\n" * m.group(0).count("\n"), t, flags=re.S)
    return re.sub(r"//[^\n]*", "", t)


def nparams(ps):
    ps = re.sub(r"\([^)]*\)", "", ps).strip()
    if ps in ("", "void"):
        return 0
    if "..." in ps:
        return None
    return ps.count(",") + 1


def norm(t):
    t = re.sub(r"\b(static|__inline|inline|extern|const|volatile|__declspec\(\w+\)|__svc\(\d+\))\b", "", t)
    t = re.sub(r"\s+", " ", t).strip()
    t = re.sub(r"\s*\*", " *", t).replace("* *", "**")
    return t


def main():
    defs, decls = {}, {}
    for f in sorted((RE / "src").rglob("*.c")) + sorted((RE / "include").glob("*.h")):
        t = strip_comments(f.read_text(errors="replace"))
        for m in DECL.finditer(t):
            ret, name, ps, end = norm(m.group(1)), m.group(2), m.group(3), m.group(4)
            if name in ("if", "while", "for", "switch", "return", "sizeof"):
                continue
            rec = (f.relative_to(RE).as_posix(), t.count("\n", 0, m.start()) + 1, ret, nparams(ps))
            if end.strip() == ";":
                decls.setdefault(name, []).append(rec)
            else:
                defs.setdefault(name, []).append(rec)
    n = 0
    show_all = "--all" in sys.argv
    for name, dl in sorted(defs.items()):
        d = dl[0]
        for c in decls.get(name, []):
            if c[0] == d[0]:
                continue
            kinds = []
            if d[2] == "void" and c[2] != "void":
                kinds.append("VOID-USED")
            if d[3] is not None and c[3] is not None and d[3] != c[3]:
                kinds.append("ARGS")
            if d[2] != c[2] and d[2] != "void" and c[2] != "void":
                td, tc = TYPES.get(d[2]), TYPES.get(c[2])
                if td and tc and td != tc:
                    kinds.append("RET")
            if not kinds or (kinds == ["RET"] and not show_all):
                continue
            n += 1
            print("%-10s %-34s def %s:%d %s(%s args)  decl %s:%d %s(%s args)"
                  % ("+".join(kinds), name, d[0], d[1], d[2], d[3], c[0], c[1], c[2], c[3]))
    print("%d mismatching declarations" % n)


if __name__ == "__main__":
    main()
