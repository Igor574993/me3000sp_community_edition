# SPDX-License-Identifier: 0BSD
"""The extern declarations left in the C files (src/**, gcc/port): a measure for moving them into
headers (include/me3k/*.h). Counts the extern statements, the symbols, the symbols declared in
more than one file and those whose declarations differ between files.

usage: externs.py [--files] [--top N] [--sym NAME]
       --files   the count per file
       --top N   the N symbols declared in the most files (default 20)
       --sym     every declaration of one symbol
"""
import collections
import re
import sys
from pathlib import Path

FW = Path(__file__).resolve().parent.parent


def strip_comments(t):
    t = re.sub(r"/\*.*?\*/", " ", t, flags=re.S)
    return re.sub(r"//[^\n]*", " ", t)


def statements(t):
    """the extern statements of a file (up to ';' at bracket depth 0), whitespace normalised"""
    for m in re.finditer(r"\bextern\b(?!\s*\"C\")", t):
        i, d = m.start(), 0
        while i < len(t):
            c = t[i]
            d += {"{": 1, "(": 1, "}": -1, ")": -1}.get(c, 0)
            if c == ";" and d == 0:
                break
            i += 1
        yield " ".join(t[m.start():i + 1].split())


def names(stmt):
    head = stmt.split("(")[0]
    if "(" in stmt and not re.search(r"\(\s*\*", stmt) and "{" not in head:
        return re.findall(r"(\w+)\s*\((?![^()]*\)\s*\()", stmt)[:1] if stmt.count("(") == 1 else \
            [n for n in re.findall(r"(?:^|[\s\*,])(\w+)\s*\(", stmt) if n != "extern"]
    body = re.sub(r"\{.*\}", "", stmt)
    return re.findall(r"(\w+)\s*(?:\[[^\]]*\]\s*)*(?=[,;=])", body)


def main():
    av = sys.argv[1:]
    files = sorted(FW.glob("src/**/*.c")) + sorted(FW.glob("gcc/port/*.c"))
    per_file = collections.Counter()
    per_sym = collections.defaultdict(list)
    for f in files:
        rel = f.relative_to(FW).as_posix()
        for s in statements(strip_comments(f.read_text(encoding="utf-8", errors="replace"))):
            per_file[rel] += 1
            for n in names(s):
                per_sym[n].append((rel, s))
    multi = {s: v for s, v in per_sym.items() if len({f for f, _ in v}) > 1}
    texts = lambda s, v: len({re.sub(r"\b%s\b" % re.escape(s), "X", d) for _, d in v})   # noqa: E731
    differ = [s for s, v in multi.items() if texts(s, v) > 1]
    if "--sym" in av:
        s = av[av.index("--sym") + 1]
        for f, d in per_sym.get(s, []):
            print("%-34s %s" % (f, d))
        return 0
    print("extern statements: %d in %d of %d files" % (sum(per_file.values()), len(per_file), len(files)))
    print("symbols: %d, in more than one file: %d, of those with differing declarations: %d"
          % (len(per_sym), len(multi), len(differ)))
    if "--files" in av:
        for f, n in per_file.most_common():
            print("%5d  %s" % (n, f))
    n = int(av[av.index("--top") + 1]) if "--top" in av else 20
    for s, v in sorted(multi.items(), key=lambda x: -len({f for f, _ in x[1]}))[:n]:
        print("  %-30s %3d files, %2d different" % (s, len({f for f, _ in v}), texts(s, v)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
