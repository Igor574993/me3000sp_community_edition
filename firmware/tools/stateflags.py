"""The members of g_stateFlags (0x100014B0) in all source files: byte / bit of every field and a
check of the naming rule (docs/state_flags.md).

Each file declares only the bytes it uses, so the same bit can get different names in different
files. This tool parses every declaration (inline struct or typedef; u8 / u16 / u32 fields,
bit-fields, arrays, nested structs and unions; GCC's little-endian layout: bit-fields from bit 0
of their byte) and checks:
  - a meaningful name sits at one place only, and a place has one meaningful name only;
  - no generic name (b5, f3, f6_6, unk..) is used in code where the place has a meaningful name.
Renaming members does not change the machine code; this check is what shows that a name sits on
the bit it is meant for.

usage: stateflags.py               check; exit code 1 on a problem
       stateflags.py --map         the meaningful names, by place
       stateflags.py --at 5.3      every field of every file that covers +5 bit 3 (or a byte: 8)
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


def declarations():
    """{file: fields} for every source file that declares g_stateFlags"""
    out = {}
    files = sorted(RE.glob("src/**/*.c")) + sorted(RE.glob("gcc/port/*.c"))
    for f in files:
        t = strip_comments(f.read_text(encoding="utf-8", errors="replace"))
        typedefs = {}
        for m in re.finditer(r"typedef\s+(struct|union)\s*\{", t):
            e = body_end(t, m.end())
            name = re.match(r"\s*(\w+)", t[e:]).group(1)
            try:
                typedefs[name] = layout(t[m.end():e - 1], typedefs, m.group(1) == "union")
            except (KeyError, AttributeError, ValueError):
                pass
        fields = None
        for m in re.finditer(r"\bextern\s+struct\s*\{", t):
            e = body_end(t, m.end())
            if re.match(r"\s*g_stateFlags\s*;", t[e:]):
                fields = layout(t[m.end():e - 1], typedefs)[0]
        m = re.search(r"\bextern\s+(\w+)\s+g_stateFlags\s*;", t)
        if fields is None and m and m.group(1) in typedefs:
            fields = typedefs[m.group(1)][0]
        if fields is not None:
            out[f.relative_to(RE).as_posix()] = fields
    return out


def place_of(b, bi, sz):
    return (b, bi) if bi is not None else ((b, None) if sz <= 4 else None)


def fmt(p):
    return "+0x%02X%s" % (p[0], " bit %d" % p[1] if p[1] is not None else "")


def main():
    decls = declarations()
    av = sys.argv[1:]
    if "--at" in av:
        want = av[av.index("--at") + 1]
        wb, _, wbit = want.partition(".")
        wb = int(wb, 0)
        for f, fields in decls.items():
            for p, b, bi, nb, sz in fields:
                hit = (b <= wb < b + sz and not wbit) if bi is None else (b == wb and (not wbit or bi <= int(wbit) < bi + nb))
                if hit:
                    where = "+0x%02X" % b + (" bit %d%s" % (bi, ".." + str(bi + nb - 1) if nb > 1 else "") if bi is not None else " (%d bytes)" % sz)
                    print("%-30s %-20s %s" % (f, where, p))
        return 0
    places = collections.defaultdict(set)
    names = collections.defaultdict(set)
    for f, fields in decls.items():
        for p, b, bi, nb, sz in fields:
            leaf = p.split(".")[-1]
            pl = place_of(b, bi, sz)
            if pl and (bi is None or nb == 1) and not generic(leaf):
                places[pl].add(leaf)
                names[leaf].add(pl)
    if "--map" in av:
        for pl in sorted(places, key=lambda x: (x[0], -1 if x[1] is None else x[1])):
            print("%-12s %s" % (fmt(pl), ", ".join(sorted(places[pl]))))
        return 0
    problems = []
    for pl, ns in places.items():
        if len(ns) > 1:
            problems.append("%s has several names: %s" % (fmt(pl), ", ".join(sorted(ns))))
    for n, pls in names.items():
        if len(pls) > 1:
            problems.append("%s is at several places: %s" % (n, ", ".join(fmt(p) for p in sorted(pls, key=str))))
    for f, fields in decls.items():
        code = (RE / f).read_text(encoding="utf-8", errors="replace")
        used = set(re.findall(r"g_stateFlags\.((?:\w+\.)*\w+)", code))
        for p, b, bi, nb, sz in fields:
            pl = place_of(b, bi, sz)
            if p in used and generic(p.split(".")[-1]) and pl in places and (bi is None or nb == 1):
                problems.append("%s uses %s for %s, named %s elsewhere" % (f, p, fmt(pl), ", ".join(sorted(places[pl]))))
    for s in problems:
        print("PROBLEM ", s)
    print("%d declarations, %d named places, %d problems" % (len(decls), len(places), len(problems)))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
