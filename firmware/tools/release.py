# SPDX-License-Identifier: 0BSD
r"""Build the Community Edition image and package it for publication.

usage: release.py [--check] [--define NAME]...

1. builds the image with the free toolchain (gccbuild --opt Og --link),
   --define passes a build option to gccbuild (tools/testrelease.py: CE_TEST_BUILD, "DBG" on the
   home screen).
2. with --check also runs the static pre-flash checks (-O0 build, flashcheck, uninitcheck, stackcheck, stateflags) and
   stops if one of them fails,
3. writes the firmware package into ..\release\ (folder + zip), and next to it the emulator
   as a zip of its own:

   ME3000SP_CE_v<version>            for every inverter
       ES3000firmware\ARM.hex        the Community Edition as Intel hex (the inverter takes this one)
       ES3000firmware\ARM.bin        the same image as a binary
       ES3000firmware\DSPM.bin       the vendor's V3.64 DSP firmware, unchanged
       ES3000firmware\DSPS.bin       (from reference\firmware_V364)
       README.txt, SAFETY.txt, SHA256SUMS.txt

   ARM.hex is made from ARM.bin by bin2hex.py (same bytes). The inverter looks for ARM.hex first;
   on a real inverter the update from the hex file proved much more reliable than from the .bin.

   An inverter that already runs a Community Edition (1.1 or later) whose DSPs already run the
   version named in the marker at the image's end offers to leave the DSP update out.

   ME3000SP_CE_v<version>_emulator.zip   not for the SD card: the emulator (..\emulator: gui.py,
       headless.py, emu\) with this image and its symbols (firmware\ARM.bin, ARM.sym) and a
       start script, to try the firmware on a PC without an inverter. Needs Python 3 only.

   Both ZIPs carry SAFETY.txt, the plain-text form of SAFETY.md (safety_text()).

The version comes from gcc/version.h (ME3K_CE_VERSION); the build date on the boot screen is the
compile date. Standard library only; one build, no loops.
"""
import hashlib
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

RE = Path(__file__).resolve().parent.parent
ROOT = RE.parent
# The image always ends at 0x78000 (gcc/me3k.ld), the end of the last flash sector Sofar's longest
# image uses (V3.00, 383,224 bytes, the length up to CE 4.1; up to CE 1.6 V3.64's, 355,112).
MAX_SIZE = 393216
DSP_SHA256 = {"DSPM.bin": "75d3df5817e40c8df288c393d976fc2eabe9f942c0e621ddb41f90f6ac65b71b",
              "DSPS.bin": "9d3db14672387fdb14fa2641cab0f5cce0f52fb82ef69abf761d67bc052e4040"}

HEAD = """ME3000SP Community Edition, CE {ver} (based on Sofar V3.64) - firmware for the Sofar ME3000SP
control board (ARM / LPC1768)

CE {ver} is Community Edition firmware built on Sofar's V3.64. Numbers with "CE" in front are the
Community Edition's own and do not compare with Sofar's. It installs over any Sofar 2.x or 3.x;
not tested from Sofar 1.x. CE 4.0 came after CE 1.8; there is no CE 1.9, 2 or 3.

Unofficial firmware. Not made, tested or supported by Sofar. Flashing it is at your own risk and
may void the warranty.

For research, evaluation and education only. Modifying the firmware of a power inverter is
dangerous: it can lead to failure and possibly fire, it can brick the inverter, and it may break
local rules. Do not use it in a real deployment, and never on an inverter in a place where people
live. No warranty, no liability.

READ FIRST: SAFETY.txt in this package
            (https://github.com/Igor574993/me3000sp_community_edition/blob/main/SAFETY.md)
Step-by-step guide:  https://github.com/Igor574993/me3000sp_community_edition/blob/main/docs/flashing.md
What is new:         https://github.com/Igor574993/me3000sp_community_edition/blob/main/docs/whats-new/whats-new-{ver}.md
What it cannot do:   https://github.com/Igor574993/me3000sp_community_edition/blob/main/docs/limits.md
"""

PACKAGE = """
One package for every inverter, whatever firmware it runs now. No intermediate versions needed.

Before you start
  Write down the firmware version the inverter runs now and keep the Sofar package of exactly
  that version: with it you can always go back.
  If you are on Sofar 2.x, do not install Sofar's 3.x first: on an older inverter (built-in Wi-Fi)
  its 3.60 and 3.64 downloads leave a blank screen (no ARM.hex), and its 3.x can show an almost
  black picture. This package fits both kinds of inverter.
  Around New Year, coming from CE 4.1 or older or from Sofar's firmware: install before midnight on
  31 December, not in the last minutes of the year, and not on 1 January (the yearly PV history can
  move one year too far). From 2 January on it is safe again.

Install
  1. Switch off AC and battery, wait 5 minutes, take the SD card out. Format it as FAT32 and copy
     the folder ES3000firmware with its four files to it, nothing else. Put it back, switch on.
     Do not copy it over an old folder: old DSP files left in it (often Sofar's DSPM.hex / DSPS.hex)
     are installed on the DSPs first, and the inverter stops with fault ID 94.
     Switching on: the battery first, the AC 5 seconds later. Before you open or close the cover,
     both are off.
  2. On the inverter: Back, "Software Update", password 0715.
     - Sofar 2.90, 3.00 and 3.40: the OK after the last digit starts the update at once.
     - Sofar 3.60, 3.64 and Community Edition: choose the first line, "Update(PCS)" or
       "Update(This Inverter)".
     - Coming from CE 1.6 or later it says that no DSP update is needed: leave "Skip DSP update"
       selected and press OK. From CE 1.5 or older there is no such question: the DSPs are
       updated too.
  3. Do not switch off and leave the card in until the new version is on the screen and the home
     screen no longer shows "Keep SD card in: .. s" (the first 45 seconds). Without "skip" it takes
     several minutes, and the screen can be blank while the new version is installed: give it
     10 minutes.
  4. After the restart the boot screen shows "{name}", "based on Sofar V3.64" and
     "CE {ver}  <build date>"; for the first minute the home screen shows "CE{ver}" between
     the date and the time.
     Then open Community Extras -> System Information: DSP1 and DSP2 must both show V3.64; if
     not, run the same update again.

If something goes wrong
  - The old version is still shown after the restart: the new one was not installed. Format the card
    again, copy the folder again and repeat the update.
  - A DSP reports a failure, or the home screen shows "Communicate Fail": start the same update
    again, until both DSPs report success.
  - "WARNING" before the update: nothing has been changed. Choose "Cancel" and copy the missing
    or damaged file to the card again.
  - The screen stays dead: it is most likely not broken.
    Older inverter (built-in Wi-Fi), or the power failed during the update: switch off BOTH the AC
    and the battery, leave the card in, wait a full 5 minutes, switch on again and wait 10 minutes.
    A short off-and-on does not help.
    Newer inverter (port for a Wi-Fi stick), or still dead: switch off both and wait 5 minutes,
    prepare a freshly formatted card (FAT32) with the folder ES3000firmware on a PC, put it in while
    everything is off, switch on and wait 10 minutes. Do not switch on without a good card.
    All steps: https://github.com/Igor574993/me3000sp_community_edition/blob/main/docs/unbricking.md

Go back
  Do the same with Sofar's package of your old version, all files. Look into its ES3000firmware
  folder first: an older inverter (built-in Wi-Fi) needs ARM.hex, and Sofar's 3.60 and 3.64
  downloads do not have it. Without it the screen stays blank. Take those two versions from this
  project instead (on GitHub: reference/firmware_V360 and reference/firmware_V364).
  If you set a Discharge Depth above 80 %, set both numbers back to 80 % first (Community Extras ->
  Pylontech Batteries -> Low Battery Limits); do the same before you install an older Community
  Edition.
  If you use Timing Mode, set window 1 to Charge and window 2 to Discharge first: Sofar's firmware
  knows no window types.
"""


EMU_README = """ME3000SP Community Edition, CE {ver} (based on Sofar V3.64) - emulator

Runs the Community Edition firmware on a PC, without an inverter: the front panel (display,
the four keys, the three LEDs), with a simulated power stage and a simulated battery
(Pylontech, or EcoWorthy 314 Ah).
Nothing here goes onto the SD card of an inverter; the firmware package is the other zip.

Needs Python 3 (standard library only; the window uses tkinter, which the Windows and macOS
installers of python.org include; on Linux install the package python3-tk).

Start
  Windows:        run.cmd            (or:  python gui.py)
  Linux, macOS:   sh run.sh          (or:  python3 gui.py)
  Without a window:  python headless.py 15 --png screen.png

Keys: arrows = Up / Down, Enter = OK, Esc = Back. The first key after a while only switches the
backlight on. The first start runs the set-up wizard of the firmware (time, country, battery
type); its settings are kept in eeprom.bin and eeprom.bin.dsp next to the scripts.
Passwords: 0001 for the user menus (Up OK Up OK Up OK Up Up OK), 0715 for Software Update.

What it is and what it is not: README.md. In short: the firmware is the real machine code, the
inverter around it is a model. Do not judge from the emulator how a real inverter behaves.

The emulator with its tests and the source of the firmware are in the project repository.
"""

EMU_FILES = ("gui.py", "headless.py", "README.md")


def emulator_zip(rel, ver, image, sym):
    """<release>/ME3000SP_CE_v<ver>_emulator.zip: the emulator with this image, ready to start."""
    emu = ROOT / "emulator"
    top = "ME3000SP_CE_v%s_emulator/" % ver
    zpath = rel / ("ME3000SP_CE_v%s_emulator.zip" % ver)
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
        for n in EMU_FILES:
            z.write(emu / n, top + n)
        for f in sorted((emu / "emu").glob("*.py")):          # the sources only: no caches, no local state
            z.write(f, top + "emu/" + f.name)
        z.writestr(top + "firmware/ARM.bin", image)
        z.write(sym, top + "firmware/ARM.sym")
        z.writestr(top + "run.cmd", "@echo off\r\ncd /d \"%~dp0\"\r\npython gui.py --image firmware\\ARM.bin %*\r\n")
        z.writestr(top + "run.sh", "#!/bin/sh\ncd \"$(dirname \"$0\")\"\nexec python3 gui.py --image firmware/ARM.bin \"$@\"\n")
        z.writestr(top + "README.txt", EMU_README.format(ver=ver))
        z.writestr(top + "SAFETY.txt", safety_text())
    return zpath


REPO_URL = "https://github.com/Igor574993/me3000sp_community_edition/blob/main/"


def safety_text():
    """SAFETY.md as plain text for the packages: no markup, links written out as full addresses."""
    out = []
    for line in (ROOT / "SAFETY.md").read_text(encoding="utf-8").splitlines():
        if line.startswith("> [!") or "<img " in line:
            continue
        line = re.sub(r"^> ?", "", line)

        def link(m):
            url = m.group(2)
            if not re.match(r"[a-z]+:", url):
                url = REPO_URL + url
            return "%s (%s)" % (m.group(1), url)
        line = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", link, line)
        line = line.replace("**", "").replace("`", "")
        h = re.match(r"(#+) (.*)", line)
        if h:
            title = h.group(2).upper() if len(h.group(1)) == 1 else h.group(2)
            line = title + "\n" + ("=" if len(h.group(1)) == 1 else "-") * len(title)
        out.append(line)
    text = re.sub(r"\n{3,}", "\n\n", "\n".join(out)).strip() + "\n"
    return text.replace("\n", "\r\n")                     # opened with Notepad on Windows


def version():
    t = (RE / "gcc" / "version.h").read_text()
    ver = re.search(r'#define\s+ME3K_CE_VERSION\s+"([^"]+)"', t).group(1)
    name = re.search(r'#define\s+ME3K_CE_NAME\s+"([^"]+)"', t).group(1)
    return ver, name


def tool(name, *args):
    """Run a project tool; returns (exit code, output)."""
    r = subprocess.run([sys.executable, str(RE / "tools" / "_run.py"), name, *args], cwd=RE,
                       capture_output=True, text=True, timeout=3600)
    return r.returncode, (r.stdout + r.stderr).strip()


def step(name, *args, bad=None):
    code, out = tool(name, *args)
    lines = out.splitlines()
    print("--- %s %s" % (name, " ".join(args)))
    print("\n".join(lines[-12:]))
    if code != 0 or (bad and bad(out)):
        raise SystemExit("release: %s failed" % name)
    return out


def main():
    av = sys.argv[1:]
    ver, name = version()
    defs = [x for i, a in enumerate(av[:-1]) if a == "--define" for x in ("--define", av[i + 1])]
    step("gccbuild", "--opt", "Og", "--link", *defs, bad=lambda o: " 0 errors" not in o)
    if "--check" in av:
        step("gccbuild", "--opt", "O0", *defs, bad=lambda o: " 0 errors" not in o)
        step("flashcheck")       # these return a non-zero exit code when something is open
        step("uninitcheck", *defs)
        step("stackcheck")       # the image just built: every task with room for an interrupt
        step("stateflags")       # the g_stateFlags bit-field bytes written by tasks only through SF_SET
    built = RE / "gcc" / "build" / "Og"
    image = (built / "ARM.bin").read_bytes()
    if len(image) > MAX_SIZE:
        raise SystemExit("release: image is larger than the limit, to the end of flash sector 0x70000..0x77FFF (%d > %d)" % (len(image), MAX_SIZE))
    sha = hashlib.sha256(image).hexdigest()
    rel = ROOT / "release"
    rel.mkdir(exist_ok=True)
    ref = ROOT / "reference" / "firmware_V364" / "ES3000firmware"
    dsp = {n: (ref / n).read_bytes() for n in ("DSPM.bin", "DSPS.bin")}
    for n, want in DSP_SHA256.items():
        if hashlib.sha256(dsp[n]).hexdigest() != want:
            raise SystemExit("release: reference %s is not the V3.64 file" % n)
    import bin2hex
    arm = {"ARM.hex": bin2hex.arm_hex(image), "ARM.bin": image}
    content = {**arm, **dsp}
    print("--- release")
    print("version %s, ARM.bin %d bytes, sha256 %s" % (ver, len(image), sha))
    for old in rel.glob("ME3000SP_CE_v*"):                    # packages of earlier builds
        if old.is_dir():
            shutil.rmtree(old)
        else:
            old.unlink()
    tag = "ME3000SP_CE_v%s" % ver
    out = rel / tag
    (out / "ES3000firmware").mkdir(parents=True)
    files = []
    for n, data in content.items():
        (out / "ES3000firmware" / n).write_bytes(data)
        files.append("ES3000firmware/" + n)
    (out / "README.txt").write_text((HEAD + PACKAGE).format(ver=ver, name=name), newline="\n")
    files.append("README.txt")
    (out / "SAFETY.txt").write_bytes(safety_text().encode("utf-8"))
    files.append("SAFETY.txt")
    sums = "".join("%s  %s\n" % (hashlib.sha256((out / f).read_bytes()).hexdigest(), f) for f in files)
    (out / "SHA256SUMS.txt").write_text(sums, newline="\n")
    zpath = rel / (tag + ".zip")
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
        for f in files + ["SHA256SUMS.txt"]:
            z.write(out / f, f)
    print("package  %s  (%s)" % (zpath, ", ".join(content)))
    zpath = emulator_zip(rel, ver, image, built / "ARM.sym")
    print("emulator %s  (the emulator with ARM.bin and ARM.sym; not for the SD card)" % zpath)
    return 0


if __name__ == "__main__":
    sys.exit(main())
