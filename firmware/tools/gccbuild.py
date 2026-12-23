# SPDX-License-Identifier: 0BSD
"""Compile firmware\\src with arm-none-eabi-gcc (the free-toolchain build, see gcc\\README.md).

usage: gccbuild.py [--opt O0|Og|O1|Os] [--only REGEX] [--link [--layout islands|plain]] [--define NAME[=VALUE]]... [-v]
       --define: a build option for the C files, e.g. CE_CAN_MONITOR (docs/pylontech-can.md);
                 the build goes to the same folder as without it
Compiles every src/**/*.c (plus gcc/port/*.c, *.S and gcc/gen/*.S) to gcc/build/<opt>/obj, in
parallel, and
prints a short summary: files with errors (first error line each), warning count, and the code
size per file and in total (from arm-none-eabi-size). Objects are reused when the source, the project
headers it includes and the flags did not change. --link links gcc/build/<opt>/me3k.elf with gcc/me3k.ld (newlib, libgcc)
and writes ARM.bin (from 0x18000, gaps 0xFF) and me3k.map, in gcc/build/<opt>/<layout>/.
Layout "islands" (default) keeps the functions the emulator replaces by host code at their V360
address and bytes (gcc/gen/islands.S), so ../emulator runs the image with its shortcuts;
"plain" is GCC code only.
Guardrails: at most 8 compiler processes, 120 s per file.
"""
import concurrent.futures as cf
import hashlib
import time
import os
import re
import subprocess
import sys
from pathlib import Path

RE = Path(__file__).resolve().parent.parent
def _gcc_bin():
    """ARM_GCC_BIN, else arm-none-eabi-gcc on PATH, else the default install of 14.2.Rel1."""
    import shutil
    if os.environ.get("ARM_GCC_BIN"):
        return Path(os.environ["ARM_GCC_BIN"])
    found = shutil.which("arm-none-eabi-gcc")
    if found:
        return Path(found).parent
    return Path(r"C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\14.2 rel1\bin")


GCC_BIN = _gcc_bin()
EXE = ".exe" if os.name == "nt" else ""
GCC = str(GCC_BIN / ("arm-none-eabi-gcc" + EXE))
SIZE = str(GCC_BIN / ("arm-none-eabi-size" + EXE))

# Warnings: the ones that find real mistakes, without the noise that decompiled code makes (unused
# parameters, signed / unsigned compares, char signedness). Only the diagnostics change, never the code.
# The build should report 0 warnings; known cases in Sofar's code are switched off per file (WARN_OFF).
WARN = ["-Wall", "-Wextra", "-Wshadow", "-Wformat=2", "-Wduplicated-cond", "-Wlogical-op",
        "-Wno-unused-parameter", "-Wno-sign-compare", "-Wno-pointer-sign"]

# Known, checked warnings in Sofar's (decompiled) code and NXP's library: switched off for that file
# only, by kind, so everything else in the file stays checked. Each one was compared with the original.
WARN_OFF = {
    "bat_can_cmd.c":     ["-Wno-unused-variable"],       # k, unused in the original too
    "bat_name.c":        ["-Wno-format-zero-length"],    # sprintf(ver, ""): an empty string, as meant
    "info_settings.c":   ["-Wno-format"],                # "%0.2d": the precision gives the 2 digits
    "info_misc.c":       ["-Wno-format-security",        # menu texts as the format, without '%'
                          "-Wno-format-nonliteral"],
    "sys_info_pages.c":  ["-Wno-format-security",        # the same
                          "-Wno-format-nonliteral",
                          "-Wno-format-truncation"],     # the CE snprintf that cuts off on purpose
    "menu_apply.c":      ["-Wno-implicit-fallthrough"],  # TOU editor: case 0 continues into case 1
    "passive_ctrl.c":    ["-Wno-type-limits"],           # value == 0xFFFF on an int16_t: dead in the
                                                         # original as well (signed compare at 0x3A874)
    "lpc17xx_i2c.c":     ["-Wno-implicit-fallthrough"],  # NXP: arbitration lost continues into retry
}

COMMON = ["-mcpu=cortex-m3", "-mthumb", "-std=gnu99", "-ffunction-sections", "-fdata-sections",
          "-fno-common", "-fno-strict-aliasing", "-fno-delete-null-pointer-checks", "-fwrapv",
          "-fpermissive", "-fno-merge-constants", "-fno-aggressive-loop-optimizations", "-ftrivial-auto-var-init=zero", "-D__MICROLIB", "-include", str(RE / "gcc" / "compat.h"),
          "-I" + str(RE / "include"), "-I" + str(RE / "include" / "nxp"),
          "-Wno-unknown-pragmas", "-Wno-builtin-declaration-mismatch", "-g"] + WARN


def link_order():
    """gcc/link_order.txt: {new path: former path}; a renamed file is sorted by its former name, so
    that its code keeps its place in the image."""
    out = {}
    p = RE / "gcc" / "link_order.txt"
    if p.exists():
        for line in p.read_text(encoding="utf-8").splitlines():
            f = line.split("#")[0].split()
            if len(f) == 2:
                out[f[0]] = f[1]
    return out


def sources():
    keep = link_order()
    app = list((RE / "src").rglob("*.c"))
    known = {s.relative_to(RE).as_posix() for s in app}
    missing = sorted(n for n in keep if n not in known)
    if missing:
        raise SystemExit("gcc/link_order.txt: no such file: " + ", ".join(missing))
    out = sorted(app, key=lambda s: Path(keep.get(s.relative_to(RE).as_posix(), s.relative_to(RE).as_posix())))
    for d in (RE / "gcc" / "port", RE / "gcc" / "gen"):
        if d.exists():
            out += sorted(d.glob("*.c")) + sorted(d.glob("*.S"))
    return out


def obj_path(src, objdir):
    rel = src.relative_to(RE).as_posix().replace("/", "__")
    return objdir / (rel.rsplit(".", 1)[0] + ".o")


INC_RE = re.compile(rb'^\s*#\s*include\s*"([^"]+)"', re.M)


def project_headers(src):
    """the contents of the project headers a file includes ("..." includes, recursively, looked up
    next to the including file, then in include/, include/nxp/, gcc/), for the object's cache key:
    a changed header recompiles the files that include it"""
    seen, out, todo = set(), [], [src]
    while todo:
        f = todo.pop()
        for name in INC_RE.findall(f.read_bytes()):
            name = name.decode()
            for d in (f.parent, RE / "include", RE / "include" / "nxp", RE / "gcc"):
                h = (d / name).resolve()
                if h.is_file():
                    if h not in seen:
                        seen.add(h)
                        out.append(h)
                        todo.append(h)
                    break
    return b"".join(str(h).encode() + h.read_bytes() for h in sorted(out))


def compile_one(src, objdir, flags):
    obj = obj_path(src, objdir)
    text = src.read_bytes()
    extra = project_headers(src) + project_headers(RE / "gcc" / "compat.h")
    extra += (RE / "gcc" / "version.h").read_bytes() if b"version.h" in text else b""
    if b"__DATE__" in text:                      # the boot banner shows the build date
        extra += time.strftime("%Y-%m-%d").encode()
    key = hashlib.sha256((text + (RE / "gcc" / "compat.h").read_bytes() + extra
                          + " ".join(flags).encode()
                          + (b"unmerge 1" if "-fmerge-constants" in flags else b""))).hexdigest()[:16]
    stamp = obj.with_suffix(".key")
    log = obj.with_suffix(".log")   # the compiler's messages: a cached object counts its warnings again
    if obj.exists() and stamp.exists() and log.exists() and stamp.read_text() == key:
        return src, True, log.read_text(encoding="utf-8"), True
    cmd = [GCC] + flags + ["-c", str(src), "-o", str(obj)]
    stamp.unlink(missing_ok=True)   # killed between the object and its key: the old key must not name the new object
    try:
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
    except subprocess.TimeoutExpired:
        return src, False, "timeout", False
    ok = r.returncode == 0
    if ok and "-fmerge-constants" in flags:
        unmerge(obj)
    if ok:
        log.write_text(r.stderr, encoding="utf-8")
        stamp.write_text(key)
    return src, ok, r.stderr, False


def unmerge(obj):
    """With -fmerge-constants GCC puts the texts of each function in a section of their own
    (.rodata.<function>.str1.1); without it all texts of a file are one .rodata block, which must
    fit in a single gap between the islands. But ld cannot merge strings with
    --enable-non-contiguous-regions (a merged section changes its size after it was placed:
    "Relaxation not supported"). So the sections keep their own names and lose the flags
    SHF_MERGE and SHF_STRINGS: ld places them like any other constant, nothing is merged (a text
    used by two functions is there twice)."""
    import struct
    b = bytearray(obj.read_bytes())
    if b[:4] != b"\x7fELF" or b[4] != 1 or b[5] != 1:   # ELF32, little-endian
        raise SystemExit("unmerge: %s is not an ELF32 little-endian object" % obj)
    shoff, = struct.unpack_from("<I", b, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", b, 0x2E)
    stroff, = struct.unpack_from("<I", b, shoff + shstrndx * shentsize + 16)
    for i in range(shnum):
        h = shoff + i * shentsize
        name_at, = struct.unpack_from("<I", b, h)
        name = b[stroff + name_at:b.index(b"\0", stroff + name_at)]
        flags, = struct.unpack_from("<I", b, h + 8)
        if name.startswith(b".rodata") and flags & 0x30:
            struct.pack_into("<I", b, h + 8, flags & ~0x30)
    obj.write_bytes(bytes(b))


def flags_for(src, flags, opt):
    """The Community Edition's own files (gcc/port/ce_*.c) are new code, not decompiled: they
    are built for size. The last -O option wins. The -O0 build stays -O0 everywhere."""
    flags = flags + WARN_OFF.get(src.name, [])
    if src.parent.name == "port" and src.name.startswith("ce_"):
        # new code: its texts may be merged (identical strings once, in a section of their own,
        # .rodata.str1.1, apart from the other constants), which makes the file's constant blocks
        # smaller; they must fit in the gaps between the islands
        flags = flags + ["-fmerge-constants"]
        if opt != "O0":
            return flags + ["-Os"]
        return flags
    if opt != "O0" and src.parent.name == "app" and src.name in size_opt_files():
        return flags + ["-Os"]         # selected non-critical files, see gcc/size_opt.txt
    return flags


_size_opt = None


def size_opt_files():
    """File names (src/app) listed in gcc/size_opt.txt."""
    global _size_opt
    if _size_opt is None:
        p = RE / "gcc" / "size_opt.txt"
        _size_opt = {l.strip() for l in p.read_text().splitlines()
                     if l.strip() and not l.startswith("#")} if p.exists() else set()
        missing = [n for n in _size_opt if not (RE / "src" / "app" / n).exists()]
        if missing:
            raise SystemExit("gcc/size_opt.txt: no such file in src/app: " + ", ".join(sorted(missing)))
    return _size_opt


def main():
    av = sys.argv[1:]
    opt = av[av.index("--opt") + 1] if "--opt" in av else "O0"
    only = re.compile(av[av.index("--only") + 1]) if "--only" in av else None
    verbose = "-v" in av
    objdir = RE / "gcc" / "build" / opt / "obj"
    objdir.mkdir(parents=True, exist_ok=True)
    flags = COMMON + ["-" + opt] + ["-D" + av[i + 1] for i, a in enumerate(av[:-1]) if a == "--define"]
    srcs = [s for s in sources() if not only or only.search(s.as_posix())]
    bad, warns, results = [], 0, []
    with cf.ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 4)) as ex:
        for src, ok, err, cached in ex.map(lambda s: compile_one(s, objdir, flags_for(s, flags, opt)), srcs):
            warns += err.count("warning:")
            if not ok:
                first = next((l for l in err.splitlines() if "error" in l), err.strip()[:200])
                bad.append((src, first, err))
            elif verbose and err.strip():
                print(err.strip())
    for src, first, err in bad:
        print("ERROR %s: %s" % (src.relative_to(RE).as_posix(), first.split(": error: ")[-1][:160]))
        if verbose:
            print(err)
    objs = [obj_path(s, objdir) for s in srcs if obj_path(s, objdir).exists()]
    total = [0, 0, 0]
    if objs:
        r = subprocess.run([SIZE] + [str(o) for o in objs], capture_output=True, text=True)
        for line in r.stdout.splitlines()[1:]:
            f = line.split()
            if len(f) >= 3 and f[0].isdigit():
                for i in range(3):
                    total[i] += int(f[i])
    print("%d files, %d errors, %d warnings; text %d, data %d, bss %d bytes (-%s)"
          % (len(srcs), len(bad), warns, total[0], total[1], total[2], opt))
    if bad:
        return 1
    if "--link" in av:
        layout = av[av.index("--layout") + 1] if "--layout" in av else "islands"
        return link(objs, objdir.parent / layout, layout)
    return 0


def link(objs, outdir, layout):
    outdir.mkdir(parents=True, exist_ok=True)
    elf, mp, binf = outdir / "me3k.elf", outdir / "me3k.map", outdir / "ARM.bin"
    isl = [o for o in objs if o.name == "gcc__gen__islands.o"]
    objs = [o for o in objs if o.name != "gcc__gen__islands.o"]
    extra = []
    if layout == "islands":
        # the island copies come first and win over the GCC definitions of the same functions
        objs = isl + objs
        extra = ["-Wl,--enable-non-contiguous-regions", "-Wl,--allow-multiple-definition"]
    cmd = [GCC, "-mcpu=cortex-m3", "-mthumb", "-nostartfiles", "-specs=nano.specs", "-specs=nosys.specs",
           "-L" + str(RE / "gcc" / "gen" / layout), "-L" + str(RE / "gcc"), "-T", str(RE / "gcc" / "me3k.ld")] + extra + [
           "-Wl,-Map=" + str(mp), "-Wl,--no-warn-rwx-segments", "-Wl,--cref", "-Wl,--gc-sections",
           "-Wl,--print-memory-usage",
           "-o", str(elf)] + [str(o) for o in objs] + ["-Wl,--start-group", "-lc", "-lm", "-lgcc", "-lnosys",
                                                      "-Wl,--end-group"]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300, cwd=str(RE / "gcc"))
    if r.returncode:
        lines = [l for l in r.stderr.splitlines() if l.strip()]
        print("LINK FAILED (%d lines):" % len(lines))
        for l in lines[:400]:
            print(l)
        if any("assertion fail" in l and "elflink" in l for l in lines) or any("overflowed" in l for l in lines):
            # with --enable-non-contiguous-regions ld 2.43 answers a section that fits no region
            # with "assertion fail ... elflink.c" in place of a message
            print("gccbuild: most likely OUT OF FLASH: a function fits none of the code regions "
                  "(gcc/README.md, Free space)")
        return 1
    # ld's memory usage table: "  FLASH_A0:  20460 B  20460 B  100.00%" (sizes in B, KB, MB)
    unit = {"B": 1, "KB": 1024, "MB": 1024 * 1024}
    usage = {}
    for line in r.stdout.splitlines():
        m = re.match(r"\s*(\w+):\s+(\d+) (B|KB|MB)\s+(\d+) (B|KB|MB)\s", line)
        if m:
            usage[m.group(1)] = (int(m.group(2)) * unit[m.group(3)], int(m.group(4)) * unit[m.group(5)])
    objcopy = str(GCC_BIN / ("arm-none-eabi-objcopy" + EXE))
    subprocess.run([objcopy, "-O", "binary", "--gap-fill", "0xFF", str(elf), str(binf)], check=True)
    import elfsym                    # ARM.sym: lets the emulator place its hooks in this image
    elfsym.write(elf, outdir / "ARM.sym", str(GCC_BIN / ("arm-none-eabi-nm" + EXE)))
    tail = binf.read_bytes()[-32:]   # the Community Edition marker must be the end of the file
    if not tail.startswith(b"FWR_COMM_ED_v") or b" DSP_" not in tail:
        raise SystemExit("ARM.bin does not end with the Community Edition marker (gcc/version.h): %r" % tail)
    import bin2hex                   # ARM.hex: same image as Intel hex; the inverter prefers it over ARM.bin
    (outdir / "ARM.hex").write_bytes(bin2hex.arm_hex(binf.read_bytes()))
    rs = subprocess.run([SIZE, "-A", str(elf)], capture_output=True, text=True)
    sec = {}
    for line in rs.stdout.splitlines():
        f = line.split()
        if len(f) == 3 and f[1].isdigit():
            sec[f[0]] = (int(f[1]), int(f[2]))
    texts = [v for k, v in sec.items() if re.match(r"\.text(\d+|_h[0-9a-f]+|_tail)$", k)]
    isl_b = sum(v[0] for k, v in sec.items() if k.startswith(".me3k_island_"))
    code = sum(v[0] for v in texts)
    # free = what is left in the regions that take code: those between the islands, the holes
    # in the constants and FLASH_T behind them (the linker fills them function by function);
    # FLASH_T's rest is the one block at the end, before the marker
    code_regions = [k for k in usage if re.match(r"FLASH_(A\d+|H_[0-9A-F]+|T)$", k)]
    if "FLASH_T" not in usage:
        raise SystemExit("gccbuild: no memory usage from ld (--print-memory-usage): %r" % r.stdout[:300])
    free = sum(usage[k][1] - usage[k][0] for k in code_regions)
    print("linked %s/%s: app code %d bytes in %d regions, %d free (%d of them at the end), islands %d, "
          "lib %d, .data %d, .bss %d, image %d bytes"
          % (layout, elf.name, code, sum(1 for v in texts if v[0]), free,
             usage["FLASH_T"][1] - usage["FLASH_T"][0], isl_b,
             sec[".text_lib"][0], sec[".data"][0], sec[".bss"][0], binf.stat().st_size))
    for l in r.stderr.splitlines():
        print(l)
    return 0


if __name__ == "__main__":
    sys.exit(main())
