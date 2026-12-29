# SPDX-License-Identifier: 0BSD
r"""Prepare a release: compile, test, and put the two ZIP files ready for upload into
..\release\UPLOAD_v<version>\. Nothing is committed, tagged, pushed or published.

usage: mkrelease.py [--quick] [--ref ARM.bin] [--accept-changes] [--allow-tagged] [--allow-dirty] [--jobs N]
       (prepare_release.cmd / prepare_release.sh in the repository root call it)

  --quick            leave the long tests out (phases 5 and 6): compile, static checks, contents of the
                     packages, the start on the plain interpreter (and on normal Python when the tools
                     run on PyPy), and the ZIPs. The report says so.
  --ref ARM.bin      the previous release's image to compare with (default: the one in the newest
                     release\PUBLISHED_v* folder that is not this version)
  --accept-changes   the comparison with the previous release shows differences, and they are the
                     ones that are wanted. Without it they stop the release.
  --allow-tagged     the version is tagged in git already (to rebuild or to try the script)
  --allow-dirty      uncommitted changes are fine (to try the script)
  --jobs N           test groups at the same time (default: the cores this process may use)

What it does, in this order; the first failure of a phase stops everything after that phase:
  1 state      git clean, version not used yet, changelog / what's new / front page name the version,
               links between the documents
  2 build      release.py --check: -Og image and packages, -O0 build, flashcheck, uninitcheck, stackcheck
  3 static     line endings (eol --check); stateflags (field blocks, SF_SET); protomismatch, gccloops against
               the reviewed list; uninitcheck,
               protomismatch and gccloops once more with the developer options (OPTIONS) switched on;
               stackcheck (every task's deepest path and an interrupt fit its stack); eebuscut (one user at
               a time on the bus of the EEPROM and the clock chip)
  4 packages   exact contents of both ZIPs, ARM.hex = ARM.bin, the vendor's DSP files, marker, vector
               table, no personal data and no local files
  5 tests      of the files as they are in the ZIPs, not of the build: releasetest.py (boot, RS485,
               battery limits, cell protections, update path, Timing Mode menu,
               daily restart), the start also on the emulator's plain interpreter (with --quick: only that),
               the emulator ZIP unpacked and run outside the repository; when the tools run on PyPy, the
               start also on normal Python (python or python3 on PATH, also with --quick), and the
               emulator ZIP on it instead of PyPy
  6 compare    with the previous release: hardware registers, DSP frames, screens, EEPROM
  7 ready      the tested ZIPs, SHA256SUMS.txt and REPORT.txt in release\UPLOAD_v<version>\

UPLOAD_v<version> is removed at the start and written only at the very end, so what is in it has
passed everything that was run. Guardrails: every program it starts has a time limit and a memory limit, and
its child processes are ended with it. Not run: equivimg (long; see docs/verification.md), and of
course nothing on an inverter.
"""
import concurrent.futures as cf
import datetime
import getpass
import hashlib
import os
import re
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import time
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import release                                                   # noqa: E402

RE = Path(__file__).resolve().parent.parent
ROOT = RE.parent
REL = ROOT / "release"
EMU_ATTEMPTS = 4
# EEPROM bytes that hold the time: the clock, the date stamp, minute / second (rtc_clock.c, LastDateStamp_Save)
CLOCK_BYTES = {*range(0x50, 0x57), *range(0x4050, 0x4057), *range(0x57, 0x5E), *range(0x4057, 0x405E), 0x7FFC, 0x7FFD}
MEM_MB = 4096                                                    # per started program, with its children
# what gccloops lists and is fine: function -> why
TAIL = "a jump to another function; in the object file the linker has not filled in its target yet"
LOOPS = {
    "CE_PwdMenu_Back": TAIL, "CE_EvLogMenu_Back": TAIL, "CE_PauseMenu_Back": TAIL, "CE_BuildInfo_Back": TAIL,
    "CE_ProtEdit_Min": TAIL, "CE_ProtEdit_Max": TAIL, "CE_TempEdit_Min": TAIL, "CE_TempEdit_Max": TAIL, "CE_PylMenu_Back": TAIL,
    "CE_SoftEdit_Target": TAIL, "CE_SoftEdit_Drop": TAIL, "CE_Can305Menu_Back": TAIL,
    "CE_Mod_Show": TAIL, "CE_Pyl_HomeOk": TAIL, "CE_WifiMenu_Back": TAIL, "CE_Ms_Ok": TAIL,
    "CE_Reboot_Do": "waits for the watchdog", "Sys_Reset": "waits for the watchdog", "OS_TaskEntry": "end of a task",
    "UART0_IntErr": "as in the original", "can_SetBaudrate": "as in the original"}
FW_FILES = ["ES3000firmware/ARM.hex", "ES3000firmware/ARM.bin", "ES3000firmware/DSPM.bin", "ES3000firmware/DSPS.bin",
            "README.txt", "SAFETY.txt", "SHA256SUMS.txt"]
T0 = time.time()
report = []


class Stop(Exception):
    pass


def say(text):
    print(text, flush=True)
    report.append(text)


def check(name, ok, detail=""):
    say("  %s  %s%s" % ("ok  " if ok else "FAIL", name, "" if ok or detail == "" else "  [%s]" % detail))
    return bool(ok)


def phase(n, title):
    say("\n== %d %s   (%d s)" % (n, title, time.time() - T0))


def need(results, what):
    if not all(results):
        raise Stop("%s: %d of %d checks failed" % (what, sum(not r for r in results), len(results)))


# ---------------------------------------------------------------- programs with a time and memory limit
def _windows_job(proc):
    """Job object: memory limit for the whole tree, and the tree ends when the handle is closed."""
    import ctypes
    from ctypes import wintypes as w

    class Basic(ctypes.Structure):
        _fields_ = [("a", w.LARGE_INTEGER), ("b", w.LARGE_INTEGER), ("flags", w.DWORD), ("c", ctypes.c_size_t), ("d", ctypes.c_size_t),
                    ("e", w.DWORD), ("f", ctypes.c_size_t), ("g", w.DWORD), ("h", w.DWORD)]

    class Ext(ctypes.Structure):
        _fields_ = [("basic", Basic), ("io", ctypes.c_ulonglong * 6), ("proc", ctypes.c_size_t), ("job", ctypes.c_size_t),
                    ("p1", ctypes.c_size_t), ("p2", ctypes.c_size_t)]
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.CreateJobObjectW.restype = w.HANDLE
    k.CreateJobObjectW.argtypes = [w.LPVOID, w.LPCWSTR]
    k.SetInformationJobObject.argtypes = [w.HANDLE, ctypes.c_int, w.LPVOID, w.DWORD]
    k.AssignProcessToJobObject.argtypes = [w.HANDLE, w.HANDLE]
    k.CloseHandle.argtypes = [w.HANDLE]
    h = k.CreateJobObjectW(None, None)
    e = Ext()
    e.basic.flags = 0x200 | 0x2000                               # JOB_MEMORY | KILL_ON_JOB_CLOSE
    e.job = MEM_MB << 20
    if not h or not k.SetInformationJobObject(h, 9, ctypes.byref(e), ctypes.sizeof(e)) \
            or not k.AssignProcessToJobObject(h, w.HANDLE(int(proc._handle))):
        proc.kill()
        raise Stop("cannot set the memory limit of a started program")
    return lambda: k.CloseHandle(h)


def run(cmd, timeout, cwd=RE):
    """(exit code, output); exit code 124 on a time-out. The whole process tree is ended."""
    kw = {}
    if os.name != "nt":
        def limit():
            import resource
            resource.setrlimit(resource.RLIMIT_AS, (MEM_MB << 20, MEM_MB << 20))
        kw = {"start_new_session": True, "preexec_fn": limit}
    with tempfile.TemporaryFile() as out:
        p = subprocess.Popen([str(c) for c in cmd], cwd=str(cwd), stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT,
                             env={**os.environ, "PYTHONUTF8": "1", "PYTHONDONTWRITEBYTECODE": "1"}, **kw)
        close = None
        try:
            if os.name == "nt":
                close = _windows_job(p)
            code = p.wait(timeout)
        except subprocess.TimeoutExpired:
            code = 124
        finally:
            if close:
                close()
            elif os.name != "nt":
                try:
                    os.killpg(p.pid, signal.SIGKILL)
                except (ProcessLookupError, PermissionError):
                    pass
            if p.poll() is None:
                p.kill()
            p.wait()
        out.seek(0)
        text = out.read().decode("utf-8", "replace").replace("\r\n", "\n")
    return code, text + ("\n(time limit of %d s)" % timeout if code == 124 else "")


def tool(name, *args, timeout=1800):
    return run([sys.executable, RE / "tools" / "_run.py", name, *args], timeout)


def git(*args):
    r = subprocess.run(["git", "-C", str(ROOT), *args], capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=60)
    return r.returncode, r.stdout.strip()


def sha(data):
    return hashlib.sha256(data).hexdigest()


# ------------------------------------------------------------------------------------------- 1 state
def anchors(md):
    out = set()
    for line in md.read_text(encoding="utf-8").splitlines():
        m = re.match(r"#+\s+(.*)", line)
        if m:
            out.add(re.sub(r"[^\w\- ]", "", m.group(1).strip().lower()).replace(" ", "-"))
    return out


def broken_links(files):
    bad = []
    for md in files:
        text = re.sub(r"```.*?```", "", md.read_text(encoding="utf-8"), flags=re.S)
        text = re.sub(r"`[^`\n]*`", "", text)
        for t in re.findall(r"\]\(([^)\s]+)\)", text):
            if t.startswith(("http", "mailto")) or re.match(r"(\.\./)+(releases|issues)", t):
                continue
            path, _, frag = t.partition("#")
            p = (md.parent / path).resolve() if path else md
            if not p.exists() or (frag and p.suffix == ".md" and frag not in anchors(p)):
                bad.append("%s: %s" % (md.relative_to(ROOT).as_posix(), t))
    return bad


def unchanged(head, av):
    """At the end: nothing was edited or committed since phase 1, so the image belongs to that commit."""
    code, out = git("status", "--porcelain")
    if code:
        return
    need([check("git: still the same commit, no changes since the start", git("rev-parse", "HEAD")[1] == head
                and (not out or "--allow-dirty" in av), "; ".join(out.splitlines())[:200])], "ready")


def state(ver, av):
    r = []
    code, out = git("status", "--porcelain")
    if code == 0:
        if out and "--allow-dirty" in av:
            say("  NOTE  git: uncommitted changes, allowed. This package does not belong to a commit")
        else:
            r.append(check("git: no uncommitted changes", not out, "; ".join(out.splitlines())[:200]))
        code, tag = git("tag", "-l", "v" + ver)
        if tag and "--allow-tagged" in av:
            say("  NOTE  git: v%s is tagged already, allowed. This package must not replace the published one" % ver)
        else:
            r.append(check("git: v%s is not tagged yet" % ver, not tag, "raise ME3K_CE_VERSION in firmware/gcc/version.h"))
    else:
        say("  NOTE  not a git checkout, its state cannot be checked")
    text = {n: (ROOT / n).read_text(encoding="utf-8") if (ROOT / n).exists() else "" for n in
            ("CHANGELOG.md", "README.md", "docs/upcoming.md", "docs/whats-new/whats-new-%s.md" % ver)}
    m = re.search(r"^## CE %s \((\d{4}-\d\d-\d\d)\)" % re.escape(ver), text["CHANGELOG.md"], re.M)
    r.append(check("CHANGELOG.md has the section '## CE %s (date)'" % ver, m))
    if m and m.group(1) != str(datetime.date.today()):
        say("  NOTE  the changelog says %s, the image will show %s" % (m.group(1), datetime.date.today()))
    r.append(check("CHANGELOG.md has no 'Unreleased' section left", "## Unreleased" not in text["CHANGELOG.md"]))
    r.append(check("docs/whats-new/whats-new-%s.md exists and README.md links to it" % ver,
                   text["docs/whats-new/whats-new-%s.md" % ver] and "docs/whats-new/whats-new-%s.md" % ver in text["README.md"]))
    r.append(check("README.md names ME3000SP_CE_v%s_emulator.zip" % ver, "ME3000SP_CE_v%s_emulator.zip" % ver in text["README.md"]))
    mds = [ROOT / "README.md", ROOT / "CHANGELOG.md", *sorted((ROOT / "docs").glob("*.md")), *sorted((ROOT / "docs" / "whats-new").glob("*.md")),
           *sorted((RE / "docs").glob("*.md")),
           RE / "README.md", RE / "gcc" / "README.md", ROOT / "emulator" / "README.md", ROOT / "reference" / "README.md"]
    bad = broken_links([p for p in mds if p.exists()])
    r.append(check("the links between the documents work", not bad, "; ".join(bad[:4])))
    need(r, "state")


# --------------------------------------------------------------------------------- 2 build, 3 static
def build(ver):
    code, out = tool("release", "--check", timeout=2400)
    (RE / "build").mkdir(exist_ok=True)
    (RE / "build" / "mkrelease_build.txt").write_text(out, encoding="utf-8")
    r = [check("release.py --check (build, flashcheck, uninitcheck, packages)", code == 0, out[-600:])]
    w = re.findall(r"(\d+) files, (\d+) errors, (\d+) warnings", out)
    r.append(check("no compiler errors or warnings (-Og and -O0)", len(w) == 2 and all(e == "0" and n == "0" for _, e, n in w), w))
    for line in out.splitlines():
        if re.match(r"linked |\d\. |version |\d+ files: ", line):
            say("        " + line.strip()[:170])
    need(r, "build")


OPTIONS = ("CE_SOFT_LOG", "CE_CAN_MONITOR")                    # developer build options: their code is checked too


def static():
    r = []
    code, out = tool("eol", "--check")
    r.append(check("line endings: every text file as the rule says (eol --check)", code == 0, out[-300:]))
    code, out = tool("stateflags")
    r.append(check("stateflags: the field blocks as documented; task writes of the interrupt's bytes through SF_SET",
                   code == 0, out[-300:]))
    defs = [x for o in OPTIONS for x in ("--define", o)]
    for extra, what in ((defs, " (with %s)" % ", ".join(OPTIONS)), ([], "")):   # the plain run last: its result files stay (uninitcheck runs only with the options)
        code, out = tool("protomismatch", *extra)
        r.append(check("protomismatch%s: nothing new" % what, code == 0, out[-300:]))
        code, out = tool("gccloops", "--opt", "Og", *extra)
        found = re.findall(r"^(STUCK|SELF)\s+(\S+)\s+(\S+)", out, re.M)
        new = ["%s %s" % (f, w) for _, f, w in found if f not in LOOPS]
        r.append(check("gccloops%s: only reviewed loops" % what, code == 0 and found and not new and
                       re.search(r"^%d loops to review" % len(found), out, re.M), new or out[-200:]))
        if extra:
            code, out = tool("uninitcheck", *extra)
            r.append(check("uninitcheck%s: nothing open" % what, code == 0, out[-300:]))
    code, out = tool("stackcheck")                               # the image without build options (phase 2 built it)
    r.append(check("stackcheck: every task stack holds its deepest path and an interrupt", code == 0, out[-600:]))
    # releasetest's measured check carries copies of stackcheck's figures: the same?
    import releasetest
    import stackcheck
    one = re.search(r"^interrupts: one (\d+)", out, re.M)
    sizes = stackcheck.stack_sizes()
    same = {sym: size for _, sym, size in releasetest.STACKS} == {sym: sizes.get(sym) for _, sym, _ in releasetest.STACKS}
    r.append(check("releasetest's STACKS and STK_IRQ as stackcheck finds them", one and same
                   and releasetest.STK_IRQ == int(one.group(1)) + 4, (one and one.group(1), releasetest.STK_IRQ, same)))
    code, out = tool("eebuscut", timeout=900)
    r.append(check("eebuscut: no byte stored or read wrong when two users of the EEPROM bus meet",
                   code == 0 and re.search(r"^0 of (\d\d+) pairs with a fault", out, re.M), out[-600:]))
    need(r, "static checks")


# ------------------------------------------------------------------------------------------ 4 packages
def hex_image(text):
    mem, base, end = {}, 0, False
    for n, l in enumerate(text.decode("ascii").split(), 1):
        b = bytes.fromhex(l[1:])
        if l[0] != ":" or sum(b) & 255 or len(b) != b[0] + 5 or end:
            raise Stop("ARM.hex: bad record in line %d" % n)
        if b[3] == 4:
            base = struct.unpack(">H", b[4:6])[0] << 16
        elif b[3] == 0:
            a = base + struct.unpack(">H", b[1:3])[0]
            for k, v in enumerate(b[4:-1]):
                mem[a + k] = v
        elif b[3] == 1:
            end = True
        elif b[3] != 5:
            raise Stop("ARM.hex: record type %d in line %d" % (b[3], n))
    return mem, end


def private_words():
    """What must not be in a package: names of this machine and account, found at run time."""
    words = {str(Path.home()), str(Path.home()).replace("\\", "/"), str(ROOT), str(ROOT).replace("\\", "/")}
    for w in (getpass.getuser(), os.environ.get("COMPUTERNAME", ""), os.environ.get("USERDOMAIN", "")):
        if len(w) >= 5:
            words.add(w)
    for key in ("user.email", "user.name"):
        code, v = git("config", "--global", key)
        if code == 0 and len(v) >= 5:
            words.add(v)
    return {w for w in words if len(w) >= 5}


def packages(ver, work):
    r = []
    zf, ze = REL / ("ME3000SP_CE_v%s.zip" % ver), REL / ("ME3000SP_CE_v%s_emulator.zip" % ver)
    top = "ME3000SP_CE_v%s_emulator/" % ver
    with zipfile.ZipFile(zf) as z:
        r.append(check("firmware ZIP: intact", z.testzip() is None))
        fw = {i.filename: z.read(i) for i in z.infolist()}
    with zipfile.ZipFile(ze) as z:
        r.append(check("emulator ZIP: intact", z.testzip() is None))
        emu = {i.filename: z.read(i) for i in z.infolist()}
    r.append(check("firmware ZIP: exactly the seven files", sorted(fw) == sorted(FW_FILES), sorted(fw)))
    need(r, "packages")
    arm = fw["ES3000firmware/ARM.bin"]
    mem, end = hex_image(fw["ES3000firmware/ARM.hex"])
    r.append(check("ARM.hex holds exactly the bytes of ARM.bin, from 0x18000", end and len(mem) == len(arm)
                   and bytes(mem.get(0x18000 + i, -1) & 255 for i in range(len(arm))) == arm and min(mem) == 0x18000))
    built = RE / "gcc" / "build" / "Og"
    r.append(check("ARM.bin is the image that was built and checked", arm == (built / "ARM.bin").read_bytes()))
    for n, want in release.DSP_SHA256.items():
        r.append(check("%s is the vendor's V3.64 file" % n, sha(fw["ES3000firmware/" + n]) == want))
    mark = b"FWR_COMM_ED_v%s DSP_V364" % ver.encode()
    r.append(check("marker at the end of the image: %s" % mark.decode(), arm[-32:] == mark.ljust(32, b"\0"), arm[-32:]))
    r.append(check("no developer option in the image (the home screen's DBG)", b"DBG\0" not in arm))
    sp, reset = struct.unpack_from("<II", arm)
    r.append(check("size and vector table are plausible", 0x10000 < len(arm) <= release.MAX_SIZE and sp == 0x10008000
                   and reset & 1 and 0x18000 < reset < 0x18000 + len(arm), (len(arm), hex(sp), hex(reset))))
    sums = dict(reversed(l.split(None, 1)) for l in fw["SHA256SUMS.txt"].decode().splitlines())
    r.append(check("SHA256SUMS.txt fits the files", sums == {n: sha(fw[n]) for n in FW_FILES if n != "SHA256SUMS.txt"}))
    r.append(check("README.txt names the version and is filled in", "CE " + ver in fw["README.txt"].decode()
                   and not re.search(r"\{(ver|name)\}", fw["README.txt"].decode())))
    r.append(check("SAFETY.txt is SAFETY.md as text, in both ZIPs", fw.get("SAFETY.txt") == release.safety_text().encode()
                   and emu.get(top + "SAFETY.txt") == fw.get("SAFETY.txt") and b"garage" in fw.get("SAFETY.txt", b"")))
    want = {top + n for n in release.EMU_FILES} | {top + "emu/" + f.name for f in (ROOT / "emulator" / "emu").glob("*.py")} \
        | {top + n for n in ("firmware/ARM.bin", "firmware/ARM.sym", "run.cmd", "run.sh", "README.txt", "SAFETY.txt")}
    r.append(check("emulator ZIP: exactly the expected files (no EEPROM, no caches)", set(emu) == want, sorted(set(emu) ^ want)[:5]))
    r.append(check("emulator ZIP: the same ARM.bin", emu.get(top + "firmware/ARM.bin") == arm))
    r.append(check("emulator ZIP: the symbols of this build", emu.get(top + "firmware/ARM.sym") == (built / "ARM.sym").read_bytes()))
    vendor_arm = [(ROOT / "reference" / v / "ES3000firmware" / "ARM.bin").read_bytes() for v in ("firmware_V360", "firmware_V364")]
    r.append(check("emulator ZIP: no vendor file", not any(sha(d) in (release.DSP_SHA256.values()) or
                   d in vendor_arm for d in emu.values())))
    hits = sorted({n for w in private_words() for n, d in {**fw, **emu}.items() if w.lower().encode() in d.lower()})
    r.append(check("no personal data in the packages", not hits, hits[:4]))
    need(r, "packages")
    t = work / "image"
    t.mkdir()
    (t / "ARM.bin").write_bytes(arm)
    (t / "ARM.hex").write_bytes(fw["ES3000firmware/ARM.hex"])
    (t / "ARM.sym").write_bytes(emu[top + "firmware/ARM.sym"])
    e = work / "emulator"
    e.mkdir()
    for n, d in emu.items():
        p = e / n
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(d)
    return zf, ze, t / "ARM.bin", e / top.rstrip("/"), arm


# --------------------------------------------------------------------------------------------- 5 tests
def test_groups():
    """Every group of releasetest.py, the longest first (its SLOW), read from its source: a new group
    there is run here without a second list to keep up to date."""
    import ast
    tree = ast.parse((RE / "tools" / "releasetest.py").read_text(encoding="utf-8"))
    val = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and getattr(node.targets[0], "id", "") in ("GROUPS", "SLOW"):
            val[node.targets[0].id] = node.value
    names = [k.value for k in val["GROUPS"].keys]
    slow = [e.value for e in val["SLOW"].elts]
    return [n for n in slow if n in names] + [n for n in names if n not in slow]


PLAIN = "boot, plain interpreter"


def plain_boot(image):
    """The boot group on the emulator's plain interpreter: part of every release, also with --quick. The
    other tests run on translated code (emulator/emu/blocks.py); an image must not depend on that alone."""
    return PLAIN, run([sys.executable, RE / "tools" / "releasetest.py", image, "boot", "--interpreter"], 1200)


def on_pypy():
    return sys.implementation.name == "pypy"


def find_cpython():
    """(path, version) of normal Python (CPython) on PATH, python or python3; else (None, why).
    The tools may run on PyPy (ME3K_PYTHON in local.cmd / local.sh); users run normal Python."""
    seen = []
    for name in ("python", "python3"):
        p = shutil.which(name)
        if not p:
            continue
        try:
            r = subprocess.run([p, "-c", "import sys; print(sys.implementation.name, sys.version.split()[0])"],
                               capture_output=True, text=True, timeout=60)
            f = r.stdout.split()
        except (OSError, subprocess.TimeoutExpired) as e:
            seen.append("%s: %s" % (p, e))
            continue
        if r.returncode == 0 and f[:1] == ["cpython"] and len(f) > 1:
            return p, f[1]
        seen.append("%s: %s" % (p, " ".join(f) or "exit code %d" % r.returncode))
    return None, "no normal Python (CPython) on PATH" + (" (%s)" % "; ".join(seen) if seen else "")


def cpython_boot(image):
    """The boot group on normal Python, when the tools run on PyPy"""
    py, ver = find_cpython()
    if not py:
        return "boot, normal Python", (1, "FAIL  %s\n" % ver)
    return "boot, normal Python %s" % ver, run([py, RE / "tools" / "releasetest.py", image, "boot"], 1200)


def start_tests(image):
    """The start tests of every release, also with --quick"""
    return [plain_boot(image)] + ([cpython_boot(image)] if on_pypy() else [])


def results(done):
    r = []
    for g, (code, out) in done:
        n, bad = len(re.findall(r"^PASS", out, re.M)), re.findall(r"^FAIL.*", out, re.M)
        r.append(check("%s: %d checks" % (g, n + len(bad)), code == 0 and n and not bad, bad[:3] or "exit code %d: %s" % (code, out[-300:])))
        report.extend("          " + l for l in out.splitlines() if l.startswith(("PASS", "FAIL")))
    need(r, "tests")


def tests(image, emu, jobs):
    def one(g):
        return g, run([sys.executable, RE / "tools" / "releasetest.py", image, g], 1200)

    def smoke(_):
        png = emu.parent / "screen.png"
        py, ver = find_cpython() if on_pypy() else (sys.executable, None)           # as users start it
        if not py:
            return "emulator", (1, "FAIL  the emulator ZIP runs on its own: %s\n" % ver)
        code, out = run([py, "headless.py", "15", "--image", "firmware/ARM.bin", "--png", png], 300, cwd=emu)
        ok = code == 0 and png.exists() and png.stat().st_size > 1500 and "reboots 0" in out
        return "emulator", (0 if ok else code or 1, "PASS  the emulator ZIP runs on its own\n" if ok else out + "\nFAIL  the emulator ZIP runs on its own\n")
    with cf.ThreadPoolExecutor(max(1, jobs)) as ex:
        extra = [ex.submit(plain_boot, image)] + ([ex.submit(cpython_boot, image)] if on_pypy() else [])
        done = [f.result() for f in [ex.submit(smoke, 0)] + [ex.submit(one, g) for g in test_groups()] + extra]
    results(done)


# ------------------------------------------------------------------------------------------- 6 compare
def eeprom_same(text):
    """emucompare's line: identical, or nothing but the time differs (it lists up to 12 addresses)."""
    m = re.match(r"(\d+) bytes differ, at 0x[0-9A-F]+\.\.([0-9A-F ]+)$", text)
    if not m:
        return text == "identical"
    a = [int(x, 16) for x in m.group(2).split()]
    return len(a) == int(m.group(1)) and set(a) <= CLOCK_BYTES


def reference(ver, av):
    if "--ref" in av:
        p = Path(av[av.index("--ref") + 1]).resolve()
        if not p.is_file():
            raise Stop("--ref: no such file: %s" % p)
        return p.read_bytes(), p.name
    key = lambda p: [int(x) for x in re.findall(r"\d+", p.name)]
    for d in sorted(REL.glob("PUBLISHED_v*"), key=key, reverse=True):
        z = d / ("ME3000SP_CE_%s.zip" % d.name.split("_", 1)[1])
        if d.name != "PUBLISHED_v" + ver and z.exists():
            with zipfile.ZipFile(z) as f:
                return f.read("ES3000firmware/ARM.bin"), d.name
    return None, None


def compare(ver, image, arm, work, av):
    ref, name = reference(ver, av)
    if ref is None:
        say("  NOT RUN: no previous release found. Give one with --ref, or keep the published ZIP of the last version\n"
            "           in release\\PUBLISHED_v<version>\\ (the release folder is not in git).")
        return "NOT compared with a previous release (none found)"
    p = work / "previous"
    p.mkdir()
    (p / "ARM.bin").write_bytes(ref)
    say("        compared with: %s, %s" % (name, "identical image" if ref == arm else "%d bytes differ in size" % (len(arm) - len(ref))
        if len(ref) != len(arm) else "%d bytes differ" % sum(a != b for a, b in zip(ref, arm))))
    code, io = tool("iocompare", image, "--ref", p / "ARM.bin", "--seconds", "60", "--sd", "--keys", "ok,down,ok,back", timeout=1500)
    m = re.search(r"registers written: (\d+); identical value sequences: (\d+)", io)
    d = re.search(r"DSP link .*?: (\d+) / (\d+) frames, (\d+) of", io)
    if not m or not d:
        raise Stop("iocompare did not finish: %s" % io[-300:])
    # emucompare takes the time from the host's clock: when a minute ends between its two runs, a screen
    # and a time stamp differ. A real difference is there in every attempt, the clock is not.
    for attempt in range(1, EMU_ATTEMPTS + 1):
        code2, em = tool("emucompare", image, "--ref", p / "ARM.bin", "--seconds", "20", "--keys", "ok,down,ok,back", timeout=1500)
        s = re.search(r"screens: (\d+) of (\d+) identical", em)
        e = re.search(r"^EEPROM: (.*)", em, re.M)
        if code2 or not s or not e:
            raise Stop("emucompare did not finish: %s" % em[-300:])
        if s.group(1) == s.group(2) and eeprom_same(e.group(1)):
            break
        say("        attempt %d: screens %s of %s identical, EEPROM %s" % (attempt, s.group(1), s.group(2), e.group(1)))
    r = [check("hardware registers: %s of %s identical" % (m.group(2), m.group(1)), code == 0 and m.group(1) == m.group(2) and int(m.group(1)) > 500),
         check("frames to the DSPs: %s, %s differ" % (d.group(1), d.group(3)), d.group(3) == "0" and d.group(1) == d.group(2) and int(d.group(1)) > 50),
         check("screens: %s of %s identical" % s.groups(), s.group(1) == s.group(2) != "0"),
         check("EEPROM: %s" % (e.group(1) if e.group(1) == "identical" or not eeprom_same(e.group(1)) else "identical but for the time stamps"),
               eeprom_same(e.group(1)))]
    if all(r):
        return "identical behaviour to %s in the comparison" % name
    if "--accept-changes" not in av:
        raise Stop("the behaviour differs from %s, in every attempt. Look at build/iocompare.txt and "
                   "build/emucompare/. If every difference is wanted: --accept-changes" % name)
    say("  NOTE  differences accepted with --accept-changes")
    return "DIFFERS from %s, accepted with --accept-changes" % name


# ----------------------------------------------------------------------------------------------- main
def main():
    av = sys.argv[1:]
    known = ("--quick", "--ref", "--accept-changes", "--allow-tagged", "--allow-dirty", "--jobs")
    skip = {i + 1 for i, a in enumerate(av) if a in ("--ref", "--jobs")}
    if any(a not in known for i, a in enumerate(av) if i not in skip) or any(i >= len(av) for i in skip):
        print(__doc__)
        return 2
    jobs = int(av[av.index("--jobs") + 1]) if "--jobs" in av else ((os.process_cpu_count() if hasattr(os, "process_cpu_count") else os.cpu_count()) or 4)
    quick = "--quick" in av
    if quick and ("--ref" in av or "--accept-changes" in av):
        print("--quick leaves the comparison out: --ref and --accept-changes have no meaning with it")
        return 2
    ver, name = release.version()
    upload = REL / ("UPLOAD_v%s" % ver)
    if upload.exists():
        shutil.rmtree(upload)
    say("%s %s, %s" % (name, ver, time.strftime("%Y-%m-%d %H:%M")))
    say("commit %s" % (git("rev-parse", "--short", "HEAD")[1] or "unknown"))
    head = git("rev-parse", "HEAD")[1]
    work = Path(tempfile.mkdtemp(prefix="me3k_release_"))
    try:
        phase(1, "state")
        state(ver, av)
        phase(2, "build")
        build(ver)
        phase(3, "static checks")
        static()
        phase(4, "packages")
        zf, ze, image, emu, arm = packages(ver, work)
        if quick:
            phase(5, "tests of the packaged files: only the start, on the plain interpreter%s (--quick)"
                  % (" and on normal Python" if on_pypy() else ""))
            results(start_tests(image))
            phase(6, "comparison with the previous release: LEFT OUT (--quick)")
            result = "QUICK BUILD: the functional tests (but the start) and the comparison with the previous release were NOT run"
        else:
            phase(5, "tests of the packaged files")
            tests(image, emu, jobs)
            phase(6, "comparison with the previous release")
            result = compare(ver, image, arm, work, av)
        phase(7, "ready")
        unchanged(head, av)
        tmp = REL / ("UPLOAD_v%s.part" % ver)
        shutil.rmtree(tmp, ignore_errors=True)
        tmp.mkdir(parents=True)
        for f in (zf, ze):
            shutil.copy2(f, tmp / f.name)
        (tmp / "SHA256SUMS.txt").write_text("".join("%s  %s\n" % (sha((tmp / f.name).read_bytes()), f.name) for f in (zf, ze)), newline="\n")
        with zipfile.ZipFile(tmp / zf.name) as z:
            if z.read("ES3000firmware/ARM.bin") != arm:
                raise Stop("the copied ZIP is not the tested one")
        say("  %s" % result)
        for f in (zf, ze):
            say("  %s  %s" % (sha((tmp / f.name).read_bytes()), f.name))
        say("  ARM.bin %s" % sha(arm))
        (tmp / "REPORT.txt").write_text("\n".join(report) + "\n", encoding="utf-8", newline="\n")
        tmp.rename(upload)
        print("\nREADY FOR UPLOAD%s after %d s: %s\nNothing was committed, tagged or published. Next steps: docs/releasing.md"
              % (" (QUICK BUILD, NOT FULLY TESTED)" if quick else "", time.time() - T0, upload))
        return 0
    except Stop as e:
        say("\nSTOPPED after %d s: %s\nNothing is ready for upload." % (time.time() - T0, e))
        (RE / "build").mkdir(exist_ok=True)
        (RE / "build" / "mkrelease_failed.txt").write_text("\n".join(report) + "\n", encoding="utf-8")
        return 1
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
