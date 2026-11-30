r"""Build the Community Edition image and package it for publication.

usage: release.py [--check] [--layout islands|plain]

1. builds the image with the free toolchain (gccbuild --opt Og --link),
2. with --check also runs the static pre-flash checks (-O0 build, flashcheck, uninitcheck) and
   stops if one of them fails,
3. writes two packages into ..\release\ (folder + zip each):

   ME3000SP_CE_v<version>_full       for an inverter on any other firmware than V3.60
       ES3000firmware\ARM.hex        the Community Edition as Intel hex (the inverter takes this one)
       ES3000firmware\ARM.bin        the same image as a binary
       ES3000firmware\DSPM.bin       the vendor's V360 DSP firmware, unchanged
       ES3000firmware\DSPS.bin       (from reference\firmware_V360)
   ME3000SP_CE_v<version>_update     only for an inverter already on V3.60 (Sofar's or ours)
       ES3000firmware\ARM.hex        the Community Edition; the DSPs are not touched
       ES3000firmware\ARM.bin

   ARM.hex is made from ARM.bin by bin2hex.py (same bytes). The inverter looks for ARM.hex first;
   on a real inverter the update from the hex file proved much more reliable than from the .bin.

   Each also holds README.txt and SHA256SUMS.txt.

   ME3000SP_CE_v<version>_emulator.zip   ARM.bin + ARM.sym (its symbols) for the emulator;
                                         not for the SD card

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

FULL = """
FULL RELEASE - for an inverter on any firmware version other than V3.60

Before anything else: note the firmware version the inverter runs now and keep the vendor
package of exactly that version on a second SD card; it is the way back if an update fails.
No intermediate versions are needed: an inverter on V2.x can take this package directly.

Still on V2.x: do not install Sofar's official 3.x firmware. On V1 hardware it can start with an
almost black screen (wrong LCD panel type chosen at start-up), and the hardware version is not
easy to find out: the firmware does not show it. This package has the bug fixed and is right
for either hardware.

Contains the Community Edition ARM firmware (ARM.hex and ARM.bin: the same image in two
forms) and the vendor's unchanged V3.60 DSP firmware (DSPM.bin, DSPS.bin). The ARM firmware is
built for the V3.60 DSPs, so all three are updated together. If the inverter is already on V3.60 (Sofar's or a Community Edition), use the
"update" package instead: it leaves the DSPs alone.

Install
  1. Copy the folder ES3000firmware with its four files to the root of the SD card.
     Keep ARM.hex: the inverter takes it before ARM.bin, and the update from the hex file has
     proved much more reliable. Nothing else in the folder (no DSPM.hex / DSPS.hex, no files
     of another version).
  2. On the inverter: open the software update menu (see the user manual) and choose "Start Update".
     Both DSPs are updated first, then the ARM part. Do not switch off during the update.
  3. After the restart the boot screen shows "{name}" and "v{ver} <build date>".
  4. If one of the DSPs reported a failure (typical when coming from V2.x) while the ARM part
     went through: start the update again with the same card, and repeat until both DSP lines
     report success. Then check in the system information menu that both DSPs show the new
     version.

If the screen stays dead after the update
  Switch off BOTH the AC and the battery, wait a full 5 minutes, then switch on again. A short
  off-and-on does not help. If it is still dead: format the SD card (FAT32) on a PC, copy the
  folder ES3000firmware again and restart the inverter. More in docs/flashing.md.

Go back
  Do the same with the vendor's firmware package.
"""

UPDATE = """
COMMUNITY UPDATE - only for an inverter that is already on V3.60 (Sofar's or a Community Edition)

Contains only the Community Edition ARM firmware (ARM.hex and ARM.bin: the same image in two
forms). The DSPs are not touched; they must already run V3.60. On any other version use the "full" package.

Install
  1. Copy the folder ES3000firmware (with ARM.hex and ARM.bin in it) to the root of the SD card.
     Keep ARM.hex: the inverter takes it before ARM.bin, and the update from the hex file has
     proved much more reliable. No DSPM / DSPS files in the folder.
  2. On the inverter: open the software update menu (see the user manual) and choose "Start Update".
     Two lines "DSP update fail (3)" or "DSP skipped (no file)" only mean that no DSP file was found.
  3. After the restart the boot screen shows "{name}" and "v{ver} <build date>".

If the screen stays dead after the update
  Switch off BOTH the AC and the battery, wait a full 5 minutes, then switch on again. A short
  off-and-on does not help. If it is still dead: format the SD card (FAT32) on a PC, copy the
  folder ES3000firmware again and restart the inverter. More in docs/flashing.md.

Go back
  Do the same with the V3.60 ARM.hex and ARM.bin of the project (reference/firmware_V360).
"""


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
    packages = [("full", FULL, {**arm, **dsp}), ("update", UPDATE, arm)]
    print("--- release")
    print("version %s, layout %s, ARM.bin %d bytes, sha256 %s" % (ver, layout, len(image), sha))
    for kind, text, content in packages:
        tag = "ME3000SP_CE_v%s_%s" % (ver, kind)
        out = rel / tag
        if out.exists():
            shutil.rmtree(out)
        (out / "ES3000firmware").mkdir(parents=True)
        files = []
        for n, data in content.items():
            (out / "ES3000firmware" / n).write_bytes(data)
            files.append("ES3000firmware/" + n)
        (out / "README.txt").write_text((HEAD + text).format(ver=ver, name=name), newline="\n")
        files.append("README.txt")
        sums = "".join("%s  %s\n" % (hashlib.sha256((out / f).read_bytes()).hexdigest(), f) for f in files)
        (out / "SHA256SUMS.txt").write_text(sums, newline="\n")
        zpath = rel / (tag + ".zip")
        with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
            for f in files + ["SHA256SUMS.txt"]:
                z.write(out / f, f)
        print("%-6s  %s  (%s)" % (kind, zpath, ", ".join(content)))
    old = rel / ("ME3000SP_CE_v%s.sym" % ver)
    if old.exists():
        old.unlink()
    zpath = rel / ("ME3000SP_CE_v%s_emulator.zip" % ver)      # not for the SD card
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("ARM.bin", image)
        z.write(built / "ARM.sym", "ARM.sym")
    print("%-6s  %s  (ARM.bin, ARM.sym)" % ("emu", zpath))
    return 0


if __name__ == "__main__":
    sys.exit(main())
