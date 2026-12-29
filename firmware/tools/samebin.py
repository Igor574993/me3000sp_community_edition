# SPDX-License-Identifier: 0BSD
"""Is the image of the working tree byte-identical to the image of a commit? The gate for changes
that must not change the machine code (renames, declarations moved into headers, comments).

Builds the commit (default HEAD) in a git worktree of its own and the working tree, both with
gccbuild --opt Og --link, and compares ARM.bin. Both builds are made now, so the
build date in the boot banner (__DATE__) is the same in both. The commit's build is cached by its
hash and the date. On a difference: the number of differing bytes and, for the first few, the
function or object they belong to (from the working tree's me3k.map).

usage: samebin.py [--base REV] [--keep]
       --keep: leave the worktree (otherwise removed after the build; the ARM.bin is kept)
Exit code 0 = identical, 1 = different or a build failed.
"""
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

FW = Path(__file__).resolve().parent.parent          # firmware/
ROOT = FW.parent
CACHE = FW / "build" / "samebin"
BUILD = ["--opt", "Og", "--link"]


def git(*args, cwd=ROOT):
    return subprocess.run(["git", *args], cwd=cwd, capture_output=True, text=True, check=True).stdout.strip()


def img_dir(fw_dir):
    """where the build puts the image; older commits have a folder per layout, 'islands' by default"""
    d = fw_dir / "gcc" / "build" / "Og"
    return d if (d / "ARM.bin").exists() else d / "islands"


def build(fw_dir):
    r = subprocess.run([sys.executable, str(fw_dir / "tools" / "gccbuild.py"), *BUILD], cwd=fw_dir,
                       capture_output=True, text=True, timeout=1800)
    summary = [l for l in r.stdout.splitlines() if "errors" in l or "ERROR" in l or "linked" in l]
    ok = r.returncode == 0 and (img_dir(fw_dir) / "ARM.bin").exists() and not any("ERROR" in l for l in summary)
    return ok, "\n".join(summary) if summary else (r.stdout + r.stderr)[-2000:]


def base_bin(rev, keep):
    sha = git("rev-parse", rev)
    out = CACHE / ("%s_%s.bin" % (sha[:12], time.strftime("%Y%m%d")))
    if out.exists():
        return out, "cached"
    CACHE.mkdir(parents=True, exist_ok=True)
    for old in CACHE.glob("*_*.*"):              # builds of other days are never used again (the date is in the image)
        if old.is_file() and not old.stem.endswith(time.strftime("%Y%m%d")):
            old.unlink()
    wt = CACHE / ("wt_" + sha[:12])
    if wt.exists():
        subprocess.run(["git", "worktree", "remove", "--force", str(wt)], cwd=ROOT, capture_output=True)
        shutil.rmtree(wt, ignore_errors=True)
    git("worktree", "add", "--detach", "-q", str(wt), sha)
    try:
        ok, log = build(wt / "firmware")
        if not ok:
            raise SystemExit("build of %s failed:\n%s" % (rev, log))
        shutil.copyfile(img_dir(wt / "firmware") / "ARM.bin", out)
        shutil.copyfile(img_dir(wt / "firmware") / "me3k.map", out.with_suffix(".map"))
    finally:
        if not keep:
            subprocess.run(["git", "worktree", "remove", "--force", str(wt)], cwd=ROOT, capture_output=True)
    return out, "built"


def symbols(map_path):
    """[(address, size, name)] of the functions / objects in the map (input sections .text.X / .rodata.X)"""
    out = []
    pend = None
    for line in map_path.read_text(errors="replace").splitlines():
        m = re.match(r"\s*\.(?:text|rodata|data|bss)\.(\S+)\s*$", line)
        if m:
            pend = m.group(1)
            continue
        m = re.match(r"\s*(?:\.(?:text|rodata|data)\.(\S+))?\s+0x([0-9a-f]{8,})\s+0x([0-9a-f]+)\s+\S", line)
        if m:
            name = m.group(1) or pend
            if name:
                out.append((int(m.group(2), 16), int(m.group(3), 16), name))
            pend = None
    return out


def main():
    av = sys.argv[1:]
    rev = av[av.index("--base") + 1] if "--base" in av else "HEAD"
    ref, how = base_bin(rev, "--keep" in av)
    ok, log = build(FW)
    if not ok:
        print(log)
        print("FAIL  the working tree does not build")
        return 1
    a, b = ref.read_bytes(), (img_dir(FW) / "ARM.bin").read_bytes()
    print("base %s (%s): %d bytes; working tree: %d bytes" % (rev, how, len(a), len(b)))
    if a == b:
        print("IDENTICAL  ARM.bin is byte-identical to %s" % rev)
        return 0
    diffs = [i for i in range(min(len(a), len(b))) if a[i] != b[i]] + list(range(min(len(a), len(b)), max(len(a), len(b))))
    print("DIFFERENT  %d bytes differ (lengths %d / %d)" % (len(diffs), len(a), len(b)))
    syms = symbols(img_dir(FW) / "me3k.map")
    base_map = ref.with_suffix(".map")
    if base_map.exists():
        old = {n: z for s, z, n in symbols(base_map)}
        new = {n: z for s, z, n in syms}
        sized = sorted(n for n in set(old) & set(new) if old[n] != new[n])
        if sized:
            print("  size changed (%d): %s" % (len(sized), ", ".join("%s %d->%d" % (n, old[n], new[n]) for n in sized[:40])))
        only = sorted(set(old) ^ set(new))
        if only:
            print("  only in one image (%d): %s" % (len(only), ", ".join(only[:30])))
    seen = []
    for off in diffs:
        addr = 0x18000 + off
        name = next((n for s, z, n in syms if s <= addr < s + z), "?")
        if name not in seen:
            seen.append(name)
            print("  0x%05X  %s" % (addr, name))
        if len(seen) >= 15:
            break
    return 1


if __name__ == "__main__":
    sys.exit(main())
