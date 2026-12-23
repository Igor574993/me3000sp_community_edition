# SPDX-License-Identifier: 0BSD
r"""Test builds for people who want to try a change before it is released.

usage: testrelease.py build NAME [--define OPT]...
                                          package the current source as a test build
       testrelease.py publish NAME [--notes FILE] [--source-local]
                                          put that test build on GitHub as a pre-release
       testrelease.py list                the test builds on GitHub
       testrelease.py cleanup [--dry-run] delete every test build from GitHub (release and tag)

build     runs release.py --check --define CE_TEST_BUILD (the build, flashcheck, uninitcheck, stackcheck,
          stateflags, the two packages; the home screen says "DBG" between the date and the time), copies the packages
          to release\TEST_v<version>-<NAME>_<date>\, renamed ME3000SP_CE_v<version>-test-<NAME>.zip
          and ..._emulator.zip, and then removes the release-named packages it made
          (release\ME3000SP_CE_v<version>\ and its two zips; release.py replaces every such package on
          each run, so no genuine one is lost) and builds gcc\build\Og and O0 again without the
          options: afterwards no file under a release name and no build tree is a DBG image, also
          when the build fails. README.txt in both starts
          with a TEST BUILD notice. The folder also holds ES3000firmware\ for an SD card.
          The packaged image must pass the boot test on the emulator's plain interpreter (and on
          normal Python when the tools run on PyPy), else there is no package. The other functional tests are not run: run releasetest.py on the image first.
          --define adds a further build option (for example CE_SOFT_LOG); it is named in the
          notice.
publish   creates the GitHub release "test-v<version>-<NAME>" on the commit that is checked out
          (it must be on origin/main already; a build made with uncommitted changes is refused), marked as a pre-release and never as the latest
          release, and uploads the two zips. Nothing in the repository links to it: give the link to
          the people who test. The release page lists it, marked "Pre-release".
          --source-local: the change is not to go into the repository before it is confirmed. The
          commit of the build may then be a local one; the tag is put on origin/main as it is, and
          the release text says that the source is not published yet.
cleanup   deletes every GitHub release whose tag starts with "test-", and the tag. Part of every full
          release (docs/releasing.md, step 8).

NAME: lower-case letters, digits and "-" (for example can305). The GitHub token is taken from
git's credential helper (git credential fill) and never printed. Standard library only.
"""
import datetime
import hashlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.request
import zipfile
from pathlib import Path

RE = Path(__file__).resolve().parent.parent
ROOT = RE.parent
REL = ROOT / "release"
REPO = "Igor574993/me3000sp_community_edition"
API = "https://api.github.com/repos/" + REPO
GIT = shutil.which("git") or r"C:\Program Files\Git\cmd\git.exe"
PREFIX = "test-"

NOTICE = """TEST BUILD {tag} - NOT A RELEASE
Made {date} from commit {commit} to try a change before it is released ({what}).
It has passed the start-up test in the emulator but has not run on many inverters. Use a released version
unless you want to help test this change, and report what you see in the issue named on the
release page. The next release replaces it.

"""


def git(*a):
    r = subprocess.run([GIT, *a], cwd=ROOT, capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout.strip()


def version():
    import release
    return release.version()[0]


def token():
    r = subprocess.run([GIT, "credential", "fill"], input="protocol=https\nhost=github.com\n\n",
                       capture_output=True, text=True, timeout=60)
    for line in r.stdout.splitlines():
        if line.startswith("password="):
            return line[9:]
    raise SystemExit("testrelease: no GitHub credential from git credential fill")


def api(method, url, data=None, ctype="application/json", tok=None):
    if not url.startswith("http"):
        url = API + url
    body = data if isinstance(data, (bytes, type(None))) else json.dumps(data).encode()
    req = urllib.request.Request(url, data=body, method=method, headers={
        "Authorization": "Bearer " + tok, "Accept": "application/vnd.github+json", "Content-Type": ctype})
    with urllib.request.urlopen(req, timeout=300) as r:
        raw = r.read()
    return json.loads(raw) if raw else None


def check_name(name):
    if not re.fullmatch(r"[a-z0-9][a-z0-9-]{0,30}", name or ""):
        raise SystemExit("testrelease: NAME must be lower-case letters, digits and '-' (got %r)" % name)


def folder(ver, name):
    found = sorted(REL.glob("TEST_v%s-%s_*" % (ver, name)))
    return found[-1] if found else None


def with_notice(zpath, top, notice):
    """rewrite the zip with the notice in front of README.txt"""
    items = []
    with zipfile.ZipFile(zpath) as z:
        for i in z.infolist():
            items.append((i.filename, z.read(i.filename)))
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
        for n, d in items:
            if n == top + "README.txt":
                d = notice.replace("\n", "\r\n" if b"\r\n" in d else "\n").encode() + d
                readme = hashlib.sha256(d).hexdigest()
            elif n == top + "SHA256SUMS.txt":                       # the last file in the ZIP: README.txt has changed
                d = re.sub(rb"(?m)^[0-9a-f]{64}(?=  README\.txt$)", readme.encode(), d)
            z.writestr(n, d)


def plain_boot(zpath):
    """releasetest.py boot --interpreter with the image of the emulator package"""
    with tempfile.TemporaryDirectory(prefix="me3k_test_") as t:
        with zipfile.ZipFile(zpath) as z:
            for n in z.namelist():
                if n.endswith(("firmware/ARM.bin", "firmware/ARM.sym")):
                    (Path(t) / n.rsplit("/", 1)[1]).write_bytes(z.read(n))
        r = subprocess.run([sys.executable, str(RE / "tools" / "releasetest.py"), str(Path(t) / "ARM.bin"), "boot", "--interpreter"],
                           capture_output=True, text=True, timeout=1200)
        ok, text = r.returncode == 0, r.stdout + r.stderr
        if ok and sys.implementation.name == "pypy":    # the tools on PyPy: users run normal Python
            import mkrelease
            py, ver = mkrelease.find_cpython()
            if not py:
                return False, "FAIL  " + ver, (Path(t) / "ARM.bin").read_bytes()
            r = subprocess.run([py, str(RE / "tools" / "releasetest.py"), str(Path(t) / "ARM.bin"), "boot"],
                               capture_output=True, text=True, timeout=1200)
            ok, text = r.returncode == 0, text + "\nnormal Python %s:\n" % ver + r.stdout + r.stderr
        return (ok, text, (Path(t) / "ARM.bin").read_bytes())


def build(name, defines=()):
    check_name(name)
    ver = version()
    t0 = time.time()
    try:
        _build(name, ver, defines)
    finally:
        try:
            restore(ver, t0)
        except Exception as e:                                   # noqa: BLE001 - never hide the build's own error
            print("testrelease: WARNING: clean-up after the test build failed: %r" % e)


def restore(ver, t0):
    """No DBG image under a release name or in the build tree after a test build (also after a failure).
    Only packages written by this build (newer than t0): a genuine one release.py did not reach stays."""
    for p in (REL / ("ME3000SP_CE_v%s" % ver), REL / ("ME3000SP_CE_v%s.zip" % ver), REL / ("ME3000SP_CE_v%s_emulator.zip" % ver)):
        if not p.exists() or p.stat().st_mtime < t0:
            continue
        if p.is_dir():
            shutil.rmtree(p)
        else:
            p.unlink()
    gcc = str(RE / "tools" / "gccbuild.py")
    for args in (["--opt", "Og", "--link"], ["--opt", "O0"]):
        r = subprocess.run([sys.executable, gcc] + args, cwd=RE, capture_output=True, text=True, timeout=1800)
        if r.returncode or " 0 errors" not in r.stdout:
            print("testrelease: WARNING: the build tree could not be rebuilt without the options (%s): it still "
                  "holds the test build\n%s" % (" ".join(args), (r.stdout + r.stderr)[-800:]))
            return
    print("release-named packages of this build removed; gcc/build/Og and O0 rebuilt without the options")


def _build(name, ver, defines):
    r = subprocess.run([sys.executable, str(RE / "tools" / "release.py"), "--check", "--define", "CE_TEST_BUILD"]
                       + [x for d in defines for x in ("--define", d)], cwd=RE, timeout=3600)
    if r.returncode:
        raise SystemExit("testrelease: release.py --check failed")
    tag = "%sv%s-%s" % (PREFIX, ver, name)
    date = str(datetime.date.today())
    out = REL / ("TEST_v%s-%s_%s" % (ver, name, date))
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    _, commit = git("rev-parse", "--short", "HEAD")
    _, dirty = git("status", "--porcelain", "--untracked-files=no")
    what = "change: %s" % name + ("".join(", build option %s" % d for d in defines)) + (", with changes not yet committed" if dirty else "")
    notice = NOTICE.format(tag=tag, date=date, commit=commit, what=what)
    pkg = REL / ("ME3000SP_CE_v%s" % ver)
    shutil.copytree(pkg / "ES3000firmware", out / "ES3000firmware")
    for src, dst, top in ((REL / ("ME3000SP_CE_v%s.zip" % ver), "ME3000SP_CE_v%s-test-%s.zip" % (ver, name), ""),
                          (REL / ("ME3000SP_CE_v%s_emulator.zip" % ver), "ME3000SP_CE_v%s-test-%s_emulator.zip" % (ver, name),
                           "ME3000SP_CE_v%s_emulator/" % ver)):
        shutil.copy2(src, out / dst)
        with_notice(out / dst, top, notice)
    (out / "NOTICE.txt").write_text(notice, encoding="utf-8")
    ok, text, image = plain_boot(out / ("ME3000SP_CE_v%s-test-%s_emulator.zip" % (ver, name)))
    if not ok or image != (out / "ES3000firmware" / "ARM.bin").read_bytes():
        shutil.rmtree(out)
        raise SystemExit("%s\ntestrelease: the boot test failed; no package" % text[-2000:])
    print("boot test (plain interpreter%s): %s" % (", and normal Python" if sys.implementation.name == "pypy" else "",
                                                   text.strip().splitlines()[-1]))
    for f in sorted(out.iterdir()):
        if f.is_file():
            print("%-48s %s" % (f.name, hashlib.sha256(f.read_bytes()).hexdigest()))
    print("test build in %s%s" % (out, "  (NOTE: uncommitted changes in it: publish refuses it; commit, then build again)" if dirty else ""))


def publish(name, notes, local=False):
    check_name(name)
    ver = version()
    out = folder(ver, name)
    if not out:
        raise SystemExit("testrelease: no test build; run: testrelease.py build %s" % name)
    tag = "%sv%s-%s" % (PREFIX, ver, name)
    _, dirty = git("status", "--porcelain", "--untracked-files=no")
    if dirty:
        raise SystemExit("testrelease: uncommitted changes; commit and push first")
    git("fetch", "-q", "origin")
    _, sha = git("rev-parse", "HEAD")
    code, _ = git("merge-base", "--is-ancestor", sha, "origin/main")
    if code and not local:
        raise SystemExit("testrelease: HEAD is not on origin/main; push it first (or --source-local)")
    _, target = git("rev-parse", "origin/main") if local else (0, sha)
    n = out / "NOTICE.txt"
    if n.exists() and "with changes not yet committed" in n.read_text(encoding="utf-8"):
        raise SystemExit("testrelease: the test build was made with uncommitted changes; commit, then build it again")
    if commit_of(out) and not sha.startswith(commit_of(out)):
        raise SystemExit("testrelease: the test build was made from commit %s, HEAD is %s; build it again" % (commit_of(out), sha[:7]))
    tok = token()
    for rel in api("GET", "/releases?per_page=100", tok=tok):
        if rel["tag_name"] == tag:
            raise SystemExit("testrelease: %s exists already (%s); run cleanup first" % (tag, rel["html_url"]))
    body = ("> [!WARNING]\n> **Test build, not a release.** For the people testing one change before it is released. "
            "Use the [latest release](https://github.com/%s/releases/latest) unless you were asked to try this one. "
            "Read [SAFETY.md](https://github.com/%s/blob/main/SAFETY.md) before you install anything.\n\n"
            "CE version numbers are not Sofar version numbers: CE %s is built from Sofar's V3.64.\n\n"
            "Commit `%s`. The next release replaces this build, and it is deleted then.\n" % (REPO, REPO, ver, sha[:7]))
    if local:
        body += ("\nThe source of this change is not in the repository yet (local commit `%s`): it goes in once the "
                 "change is confirmed to work. The tag points at `main` as it was when this build was published.\n" % sha[:7])
    if notes:
        body += "\n" + Path(notes).read_text(encoding="utf-8")
    rel = api("POST", "/releases", {"tag_name": tag, "target_commitish": target, "name": "TEST BUILD CE %s (%s) - not a release" % (ver, name),
                                    "body": body, "prerelease": True, "make_latest": "false"}, tok=tok)
    up = rel["upload_url"].split("{")[0]
    for z in sorted(out.glob("*.zip")):
        data = z.read_bytes()
        a = api("POST", "%s?name=%s" % (up, z.name), data, "application/zip", tok=tok)
        req = urllib.request.Request(a["browser_download_url"])
        with urllib.request.urlopen(req, timeout=300) as r:
            back = r.read()
        if back != data:
            raise SystemExit("%s: UPLOAD DIFFERS; delete the pre-release %s and publish again" % (z.name, rel["html_url"]))
        print("%-48s uploaded, download verified" % z.name)
    print("published %s" % rel["html_url"])


def commit_of(out):
    n = out / "NOTICE.txt"
    m = re.search(r"from commit (\w+)", n.read_text(encoding="utf-8")) if n.exists() else None
    return m.group(1) if m else None


def tests(tok):
    return [r for r in api("GET", "/releases?per_page=100", tok=tok) if r["tag_name"].startswith(PREFIX)]


def list_():
    rs = tests(token())
    for r in rs:
        print("%-36s %s  %s" % (r["tag_name"], r["created_at"][:10], r["html_url"]))
    print("%d test build(s) on GitHub" % len(rs))


def cleanup(dry):
    tok = token()
    rs = tests(tok)
    for r in rs:
        if not r["prerelease"]:
            print("SKIP %s: not marked as a pre-release" % r["tag_name"])
            continue
        print("%s %s" % ("would delete" if dry else "delete", r["tag_name"]))
        if not dry:
            api("DELETE", "/releases/%d" % r["id"], tok=tok)
            api("DELETE", "/git/refs/tags/%s" % r["tag_name"], tok=tok)
    left = [] if dry else tests(tok)
    print("%d test build(s) %s, %d left" % (len(rs), "found" if dry else "deleted", len(left)))


def main():
    sys.path.insert(0, str(RE / "tools"))
    av = sys.argv[1:]
    if not av or av[0] not in ("build", "publish", "list", "cleanup"):
        raise SystemExit(__doc__)
    if av[0] == "build":
        build(av[1] if len(av) > 1 else "", [av[i + 1] for i, a in enumerate(av[:-1]) if a == "--define"])
    elif av[0] == "publish":
        publish(av[1] if len(av) > 1 else "", av[av.index("--notes") + 1] if "--notes" in av else None,
                "--source-local" in av)
    elif av[0] == "list":
        list_()
    else:
        cleanup("--dry-run" in av)
    return 0


if __name__ == "__main__":
    sys.exit(main())
