# SPDX-License-Identifier: 0BSD
"""Line endings of changed files against HEAD: report, or --fix them back.

    eol [--fix] [--new lf|crlf] [path ...]
    eol --check                 every tracked text file of the repository is CRLF (exceptions below)

Without paths: every file git reports as changed or new in the repository of the current folder.
A path may be a file or a folder, in any git repository (the public repo, notes\\, another one).

Report: one line per file whose endings are not as in HEAD ("ok" files are only counted).
--fix: lines whose text is unchanged get HEAD's ending back; new or changed lines get HEAD's ending
when HEAD uses one style, else the ending of the HEAD line just before them (mixed files keep
their mix). A file not in HEAD is only reported, unless --new lf|crlf says what it should be.
A missing newline at the very end stays missing. Binary files are skipped.

--check (the public repository's rule since 2026-12-14): text files are CRLF, except shell scripts
(LF, or the shell fails), git's own files, images (.svg), Intel HEX, Sofar's original files in
reference/, the inverter's logs in docs/logs/ (kept byte for byte) and emulator/stack_golden.json
(generated). Exit code 1 if any is not.
"""
import argparse
import difflib
import subprocess
import sys
from pathlib import Path

LF, CRLF = b"\n", b"\r\n"


def git(cwd, *args):
    r = subprocess.run(["git", "-C", str(cwd)] + list(args), capture_output=True)
    return r.returncode, r.stdout


def split(b):
    """[(text without ending, ending)]; ending b"" only for a last line without newline"""
    out = []
    for line in b.splitlines(keepends=True):
        if line.endswith(CRLF):
            out.append((line[:-2], CRLF))
        elif line.endswith(LF):
            out.append((line[:-1], LF))
        else:
            out.append((line, b""))
    return out


def style(lines):
    n_crlf = sum(1 for _, e in lines if e == CRLF)
    n_lf = sum(1 for _, e in lines if e == LF)
    if n_crlf and n_lf:
        return "mixed %d crlf / %d lf" % (n_crlf, n_lf)
    return "crlf" if n_crlf else "lf" if n_lf else "none"


def fixed(head, work):
    """work's lines with endings taken from head as described above"""
    uniform = None
    if head and all(e == head[0][1] or e == b"" for _, e in head):
        uniform = head[0][1] or LF
    sm = difflib.SequenceMatcher(None, [t for t, _ in head], [t for t, _ in work], autojunk=False)
    out = list(work)
    for op, i1, i2, j1, j2 in sm.get_opcodes():
        for k in range(j2 - j1):
            j = j1 + k
            if work[j][1] == b"":
                continue                                   # the last line without newline: as it is
            if op == "equal" and head[i1 + k][1]:
                e = head[i1 + k][1]
            elif uniform:
                e = uniform
            else:
                before = [e for _, e in head[:i1] if e]
                after = [e for _, e in head[i1:] if e]
                e = before[-1] if before else after[0] if after else LF
            out[j] = (work[j][0], e)
    return out


def files_of(arg_paths):
    """(repo root, path relative to it, absolute path) of every file to look at"""
    todo = []
    if not arg_paths:
        arg_paths = ["."]
        only_changed = True
    else:
        only_changed = False
    for p in arg_paths:
        p = Path(p).resolve()
        folder = p if p.is_dir() else p.parent
        rc, top = git(folder, "rev-parse", "--show-toplevel")
        if rc:
            print("not in a git repository:", p)
            continue
        root = Path(top.decode().strip())
        if p.is_file() and not only_changed:
            todo.append((root, p.relative_to(root).as_posix(), p))
            continue
        rc, st = git(root, "status", "--porcelain", "-z", "--untracked-files=all", "--", str(p))
        items = st.split(b"\0")
        i = 0
        while i < len(items):
            it = items[i].decode("utf-8", "replace")
            i += 1
            if len(it) < 4:
                continue
            code, rel = it[:2], it[3:]
            if code[0] == "R":
                i += 1                                     # the old name follows
            if "D" in code:
                continue
            f = root / rel
            if f.is_file():
                todo.append((root, rel, f))
    return todo


NOT_CRLF = (".sh", ".hex", ".svg")
NOT_CRLF_NAMES = ("tb", ".gitignore", ".gitattributes")
NOT_CRLF_DIRS = ("reference/", "docs/logs/")
NOT_CRLF_FILES = ("emulator/stack_golden.json",)   # written by stacktest.py --record


def check(cwd):
    rc, top = git(cwd, "rev-parse", "--show-toplevel")
    root = Path(top.decode().strip())
    rc, out = git(root, "ls-files", "-z")
    bad = n = 0
    for rel in out.decode("utf-8", "replace").split("\0"):
        if not rel or rel.endswith(NOT_CRLF) or rel.split("/")[-1] in NOT_CRLF_NAMES or rel.startswith(NOT_CRLF_DIRS) \
                or rel in NOT_CRLF_FILES:
            continue
        f = root / rel
        if not f.is_file():
            continue
        b = f.read_bytes()
        if b"\0" in b[:8192]:
            continue
        n += 1
        lf = b.count(LF) - b.count(CRLF)
        if lf:
            bad += 1
            print("%-60s %d LF line endings" % (rel, lf))
    print("%d text files, %d not CRLF%s" % (n, bad, " (fix: eol --fix --new crlf <file>, or convert)" if bad else ""))
    return 1 if bad else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--fix", action="store_true")
    ap.add_argument("--new", choices=("lf", "crlf"), help="with --fix: the style of files not in HEAD")
    ap.add_argument("--check", action="store_true", help="every tracked text file is CRLF (exceptions in the doc)")
    ap.add_argument("paths", nargs="*")
    a = ap.parse_args()
    if a.check:
        return check(Path(a.paths[0]) if a.paths else Path("."))
    ok = bad = 0
    for root, rel, f in files_of(a.paths):
        b = f.read_bytes()
        if b"\0" in b[:8192]:
            continue
        work = split(b)
        rc, hb = git(root, "show", "HEAD:" + rel)
        if rc:
            s = style(work)
            want = {"lf": LF, "crlf": CRLF}.get(a.new)
            if a.fix and want and s != a.new:
                f.write_bytes(b"".join(t + (want if e else b"") for t, e in work))
                print("%-60s new file: %s -> %s" % (rel, s, a.new))
            elif s.startswith("mixed"):
                print("%-60s new file: %s" % (rel, s))
                bad += 1
            else:
                ok += 1
            continue
        if b"\0" in hb[:8192]:
            continue
        head = split(hb)
        want = fixed(head, work)
        n = sum(1 for x, y in zip(work, want) if x[1] != y[1])
        if not n:
            ok += 1
            continue
        bad += 1
        if a.fix:
            f.write_bytes(b"".join(t + e for t, e in want))
            print("%-60s fixed %d line endings (HEAD: %s)" % (rel, n, style(head)))
        else:
            print("%-60s %d line endings differ from HEAD (HEAD: %s, now: %s)" % (rel, n, style(head), style(work)))
    print("%d files ok, %d %s" % (ok, bad, "fixed" if a.fix else "to fix (run with --fix)"))
    return 1 if bad and not a.fix else 0


if __name__ == "__main__":
    sys.exit(main())
