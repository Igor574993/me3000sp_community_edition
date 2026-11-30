r"""Build the Community Edition image and package it for publication.

usage: release.py [--check] [--layout islands|plain]

1. builds the image with the free toolchain (gccbuild --opt Og --link),
2. with --check also runs the static pre-flash checks (-O0 build, flashcheck, uninitcheck) and
   stops if one of them fails,
3. writes the firmware package into ..\release\ (folder + zip), and next to it the emulator
   as a zip of its own:

   ME3000SP_CE_v<version>            for every inverter
       ES3000firmware\ARM.hex        the Community Edition as Intel hex (the inverter takes this one)
       ES3000firmware\ARM.bin        the same image as a binary
       ES3000firmware\DSPM.bin       the vendor's V360 DSP firmware, unchanged
       ES3000firmware\DSPS.bin       (from reference\firmware_V360)
       README.txt, SHA256SUMS.txt

   ARM.hex is made from ARM.bin by bin2hex.py (same bytes). The inverter looks for ARM.hex first;
   on a real inverter the update from the hex file proved much more reliable than from the .bin.

   An inverter that already runs a Community Edition (1.1 or later) with both DSPs on V3.60
   recognises the image by the marker at its end and offers to leave the DSP update out.

   ME3000SP_CE_v<version>_emulator.zip   not for the SD card: the emulator (..\emulator: gui.py,
       headless.py, emu\) with this image and its symbols (firmware\ARM.bin, ARM.sym) and a
       start script, to try the firmware on a PC without an inverter. Needs Python 3 only.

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
ORIG_SIZE = 354508
DSP_SHA256 = {"DSPM.bin": "d36281618bda6ce07fd3f2451e679fceee29f82934b5a0adaab0231604f9c6c1",
              "DSPS.bin": "94c4ab9483944cc9e7ac16c9a78369ef6669397bd8f0382505537fcae3c75321"}

HEAD = """ME3000SP Community Edition v{ver} - firmware for the Sofar ME3000SP control board (ARM / LPC1768)

Unofficial firmware. Not made, tested or supported by Sofar. Flashing it is at your own risk and
may void the warranty. Read docs/flashing.md of the project first.
"""

PACKAGE = """
One package for every inverter, whatever firmware it runs now.

Contains the Community Edition ARM firmware (ARM.hex and ARM.bin: the same image in two
forms) and the vendor's unchanged V3.60 DSP firmware (DSPM.bin, DSPS.bin). The ARM firmware is
built for the V3.60 DSPs, so the DSPs must run V3.60 too.

Before anything else: note the firmware version the inverter runs now and keep the vendor
package of exactly that version on a second SD card; it is the way back if an update fails.
No intermediate versions are needed: an inverter on V2.x can take this package directly.

Still on V2.x: do not install Sofar's official 3.x firmware. On V1 hardware it can start with an
almost black screen (wrong LCD panel type chosen at start-up), and the hardware version is not
easy to find out: the firmware does not show it. This package has the bug fixed and is right
for either hardware.

Install
  1. Copy the folder ES3000firmware with its four files to the root of the SD card.
     Keep ARM.hex: the inverter takes it before ARM.bin, and the update from the hex file has
     proved much more reliable. Nothing else in the folder (no DSPM.hex / DSPS.hex, no files
     of another version).
  2. On the inverter: Back opens the main menu; choose "Software Update", enter the password
     0715 and press OK on the first line, "Update(PCS)" or "Update(This Inverter)".
     - The inverter already runs a Community Edition 1.1 or later and both DSPs are on V3.60:
       a screen says that no DSP update is needed. "Skip DSP update" is selected; press OK.
       Only the ARM part is updated then, which takes seconds.
     - In every other case both DSPs are updated first, then the ARM part. This takes several
       minutes. Do not switch off during the update.
  3. After the restart the boot screen shows "{name}" and "v{ver} <build date>".
  4. If one of the DSPs reported a failure (typical when coming from V2.x) while the ARM part
     went through: start the update again with the same card, and repeat until both DSP lines
     report success. Then check in the system information menu that both DSPs show the new
     version. If the home screen shows "Communicate Fail" after an update, that is the same
     case: run the update again.

If the screen stays dead after the update
  Switch off BOTH the AC and the battery, wait a full 5 minutes, then switch on again. A short
  off-and-on does not help. If it is still dead: format the SD card (FAT32) on a PC, copy the
  folder ES3000firmware again and restart the inverter. More in docs/flashing.md.

Go back
  Do the same with the vendor's firmware package.
"""


EMU_README = """ME3000SP Community Edition v{ver} - emulator

Runs the Community Edition firmware on a PC, without an inverter: the front panel (display,
the four keys, the three LEDs), with a simulated power stage and a simulated Pylontech battery.
Nothing here goes onto the SD card of an inverter; the firmware package is the other zip.

Needs Python 3 (standard library only; the window uses tkinter, which the Windows and macOS
installers of python.org include; on Linux install the package python3-tk).

Start
  Windows:        run.cmd            (or:  python gui.py --image firmware\\ARM.bin)
  Linux, macOS:   sh run.sh          (or:  python3 gui.py --image firmware/ARM.bin)
  Without a window:  python headless.py 15 --image firmware/ARM.bin --png screen.png

Keys: arrows = Up / Down, Enter = OK, Esc = Back. The first key after a while only switches the
backlight on. The first start runs the set-up wizard of the firmware (time, country, battery
type); its settings are kept in eeprom.bin next to the scripts.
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
    return zpath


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
    layout = av[av.index("--layout") + 1] if "--layout" in av else "islands"
    ver, name = version()
    step("gccbuild", "--opt", "Og", "--link", "--layout", layout, bad=lambda o: " 0 errors" not in o)
    if "--check" in av:
        step("gccbuild", "--opt", "O0", bad=lambda o: " 0 errors" not in o)
        step("flashcheck")       # both return a non-zero exit code when something is open
        step("uninitcheck")
    built = RE / "gcc" / "build" / "Og" / layout
    image = (built / "ARM.bin").read_bytes()
    if len(image) > ORIG_SIZE:
        raise SystemExit("release: image is larger than the original (%d > %d)" % (len(image), ORIG_SIZE))
    sha = hashlib.sha256(image).hexdigest()
    rel = ROOT / "release"
    rel.mkdir(exist_ok=True)
    ref = ROOT / "reference" / "firmware_V360" / "ES3000firmware"
    dsp = {n: (ref / n).read_bytes() for n in ("DSPM.bin", "DSPS.bin")}
    for n, want in DSP_SHA256.items():
        if hashlib.sha256(dsp[n]).hexdigest() != want:
            raise SystemExit("release: reference %s is not the V360 file" % n)
    import bin2hex
    arm = {"ARM.hex": bin2hex.arm_hex(image), "ARM.bin": image}
    content = {**arm, **dsp}
    print("--- release")
    print("version %s, layout %s, ARM.bin %d bytes, sha256 %s" % (ver, layout, len(image), sha))
    for old in rel.glob("ME3000SP_CE_v*"):                    # packages of earlier builds and layouts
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
