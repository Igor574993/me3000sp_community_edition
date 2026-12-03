"""g_stateFlags (0x100014B0): the declaration in include/me3k/state_flags.h against its
documentation, docs/state_flags.md.

The flags were declared in every file that used them, each file with only the bytes it needed;
now there is one declaration (StateFlags_t), so the compiler keeps one name per bit. This tool
parses it (u8 / u16 fields, bit-fields, arrays, nested and anonymous structs and unions; GCC's
little-endian layout: bit-fields from bit 0 of their byte) and checks:
  - every member named in the tables of docs/state_flags.md is at the place given there;
  - every named member of the declaration (not fN / bN / byte) is in the tables;
  - no C file declares g_stateFlags itself (an ME3K_AS_BUILT_DATA alias is allowed).

usage: stateflags.py               check; exit code 1 on a problem
       stateflags.py --map         the named members, by place
       stateflags.py --at 5.3      the members that cover +5 bit 3 (or a byte: 8)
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
    t = re.sub(r"/\*.*?\*/", " ", t, flags=re.S)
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


HEADER = RE / "include" / "me3k" / "state_flags.h"
DOC = RE / "docs" / "state_flags.md"


def declaration():
    """the fields of StateFlags_t (include/me3k/state_flags.h)"""
    t = strip_comments(HEADER.read_text(encoding="utf-8"))
    m = re.search(r"typedef\s+struct\s*\{", t)
    e = body_end(t, m.end())
    assert re.match(r"\s*StateFlags_t\s*;", t[e:]), "StateFlags_t not found"
    return layout(t[m.end():e - 1], {})[0]


def documented():
    """{name: (byte, bit or None)} from the tables of docs/state_flags.md: | +5 bit 3 | `name` |,
    | +1 bit 1..7 | `half` `sec` ... |, | +0x10 (u16) | `cnt` |"""
    out = {}
    for l in DOC.read_text(encoding="utf-8").splitlines():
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


def local_declarations():
    """C files that declare g_stateFlags themselves (other than through ME3K_AS_BUILT_DATA)"""
    out = []
    for f in sorted(RE.glob("src/**/*.c")) + sorted(RE.glob("gcc/port/*.c")):
        t = strip_comments(f.read_text(encoding="utf-8", errors="replace"))
        if (re.search(r"\bextern\b[^;]*\bg_stateFlags\s*(\[[^\]]*\])?\s*;", t)
                or re.search(r"\}\s*g_stateFlags\s*;", t)):
            out.append(f.relative_to(RE).as_posix())
    return out


def place_of(b, bi, sz):
    return (b, bi) if bi is not None else ((b, None) if sz <= 4 else None)


def fmt(p):
    return "+0x%02X%s" % (p[0], " bit %d" % p[1] if p[1] is not None else "")


def main():
    fields = declaration()
    av = sys.argv[1:]
    if "--at" in av:
        want = av[av.index("--at") + 1]
        wb, _, wbit = want.partition(".")
        wb = int(wb, 0)
        for p, b, bi, nb, sz in fields:
            hit = (b <= wb < b + sz and not wbit) if bi is None else (b == wb and (not wbit or bi <= int(wbit) < bi + nb))
            if hit:
                where = "+0x%02X" % b + (" bit %d%s" % (bi, ".." + str(bi + nb - 1) if nb > 1 else "") if bi is not None else " (%d bytes)" % sz)
                print("%-20s %s" % (where, p))
        return 0
    named = {}
    for p, b, bi, nb, sz in fields:
        leaf = p.split(".")[-1]
        pl = place_of(b, bi, sz)
        if pl and (bi is None or nb == 1) and not generic(leaf) and not re.fullmatch(r"b\d+|b[0-9a-f]{2}", leaf):
            named[leaf] = pl
    if "--map" in av:
        for n, pl in sorted(named.items(), key=lambda x: (x[1][0], -1 if x[1][1] is None else x[1][1])):
            print("%-12s %s" % (fmt(pl), n))
        return 0
    doc = documented()
    problems = []
    for n, pl in doc.items():
        if n not in named and n not in {p.split(".")[-1] for p, *_ in fields}:
            problems.append("%s (docs, %s) is not in the declaration" % (n, fmt(pl)))
        elif n in named and named[n] != pl:
            problems.append("%s: docs say %s, the declaration has %s" % (n, fmt(pl), fmt(named[n])))
    for n, pl in named.items():
        if n not in doc:
            problems.append("%s (%s) is not in docs/state_flags.md" % (n, fmt(pl)))
    for f in local_declarations():
        problems.append("%s declares g_stateFlags itself (use include/me3k/state_flags.h)" % f)
    for s in problems:
        print("PROBLEM ", s)
    print("%d named members, %d in the docs, %d problems" % (len(named), len(doc), len(problems)))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
