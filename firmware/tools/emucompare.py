# SPDX-License-Identifier: 0BSD
"""Run the original ARM.bin and a rebuilt image in the emulator (..\\emulator\\headless.py,
unmodified) with the same inputs and compare what they did.

usage: emucompare.py IMAGE [--seconds 20] [--keys "down,ok,back"] [--eeprom FILE] [--sd]
                           [--timeout 900]
Both runs start from a copy of the same EEPROM file (default: the emulator's eeprom.bin) and the
same RTC offset. Compared: the LCD after boot and after every key (PNG per step; pixel rows that
differ are listed, the clock rows are expected to differ by a second or so), the final status /
LED / traffic lines of headless.py, and the EEPROM contents at the end.
Output files go to build/emucompare/. Guardrails: both runs have a wall-clock timeout.
"""
import shutil
import subprocess
import sys
import zlib
from pathlib import Path

RE = Path(__file__).resolve().parent.parent
EMU = RE.parent / "emulator"
ORIG = RE.parent / "reference" / "firmware_V360" / "ES3000firmware" / "ARM.bin"
PY = sys.executable
OUT = RE / "build" / "emucompare"


def png_rows(path):
    """Decode the emulator's PNG (8-bit greyscale or RGB, no interlace) into rows of bytes."""
    data = Path(path).read_bytes()
    pos, idat, w, h, ct = 8, b"", 0, 0, 0
    while pos < len(data):
        n = int.from_bytes(data[pos:pos + 4], "big")
        typ = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + n]
        if typ == b"IHDR":
            w, h, ct = int.from_bytes(body[0:4], "big"), int.from_bytes(body[4:8], "big"), body[9]
        elif typ == b"IDAT":
            idat += body
        pos += 12 + n
    bpp = {0: 1, 2: 3, 6: 4, 4: 2}[ct]
    raw = zlib.decompress(idat)
    stride = w * bpp
    rows, prev = [], bytearray(stride)
    i = 0
    for _ in range(h):
        f = raw[i]
        line = bytearray(raw[i + 1:i + 1 + stride])
        i += 1 + stride
        for x in range(stride):
            a = line[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if f == 1:
                line[x] = (line[x] + a) & 255
            elif f == 2:
                line[x] = (line[x] + b) & 255
            elif f == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(bytes(line))
        prev = line
    return rows


def run(tag, image, a):
    d = OUT / tag
    if d.exists():
        shutil.rmtree(d)
    d.mkdir(parents=True)
    (d / "shots").mkdir()
    ee = d / "eeprom.bin"
    if Path(str(a["eeprom"])).exists():         # else both images start from a blank EEPROM
        shutil.copy(a["eeprom"], ee)
    if Path(str(a["eeprom"]) + ".rtc").exists():
        shutil.copy(str(a["eeprom"]) + ".rtc", str(ee) + ".rtc")
    cmd = [PY, "-u", str(EMU / "headless.py"), str(a["seconds"]), "--image", str(image), "--eeprom", str(ee),
           "--shots", str(d / "shots"), "--png", str(d / "final.png"), "--quiet"]
    if a["keys"]:
        cmd += ["--keys", a["keys"]]
    if a["sd"]:
        sd = d / "sd.img"
        cmd += ["--sd", str(sd)]
    log = open(d / "headless.txt", "w")
    return subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT, cwd=str(EMU)), d


def main():
    av = sys.argv[1:]
    if not av or av[0].startswith("-"):
        raise SystemExit(__doc__)
    image = Path(av[0]).resolve()
    a = {"seconds": 20, "keys": "", "eeprom": EMU / "eeprom.bin", "sd": "--sd" in av, "timeout": 900}
    for k in ("seconds", "keys", "eeprom", "timeout"):
        if "--" + k in av:
            a[k] = av[av.index("--" + k) + 1]
    ref = Path(av[av.index("--ref") + 1]).resolve() if "--ref" in av else ORIG   # --ref IMAGE: compare with another build
    procs = [run("orig", ref, a), run("new", image, a)]
    for p, d in procs:
        try:
            p.wait(timeout=float(a["timeout"]))
        except subprocess.TimeoutExpired:
            p.kill()
            print("TIMEOUT", d.name)
    od, nd = procs[0][1], procs[1][1]
    # screens
    shots = sorted(p.name for p in (od / "shots").glob("*.png")) if (od / "shots").exists() else []
    shots = [(od / "shots" / s, nd / "shots" / s) for s in shots] + [(od / "final.png", nd / "final.png")]
    same = 0
    for o, n in shots:
        if not n.exists():
            print("SCREEN %-20s missing in the new run" % o.name)
            continue
        ro, rn = png_rows(o), png_rows(n)
        diff = [y for y, (x1, x2) in enumerate(zip(ro, rn)) if x1 != x2]
        if not diff:
            same += 1
        else:
            print("SCREEN %-20s %d pixel rows differ (rows %d..%d)" % (o.name, len(diff), diff[0], diff[-1]))
    print("screens: %d of %d identical" % (same, len(shots)))
    # final state lines
    def tail(d):
        lines = (d / "headless.txt").read_text(errors="replace").splitlines()
        return {l.split()[0]: l for l in lines if l.split() and l.split()[0] in
                ("status", "leds", "uart", "dsp", "can2", "eeprom", "emulated", "pc=")} | \
               {"pc": next((l for l in lines if l.startswith("pc=")), "")}
    to, tn = tail(od), tail(nd)
    for k in ("status", "leds", "uart", "dsp", "can2", "eeprom"):
        mark = "  " if to.get(k) == tn.get(k) else "!="
        print("%s orig: %s" % (mark, to.get(k, "-")))
        if mark == "!=":
            print("   new:  %s" % tn.get(k, "-"))
    print("   orig: %s" % to.get("emulated", "-"))
    print("   new:  %s" % tn.get("emulated", "-"))
    eo, en = (od / "eeprom.bin").read_bytes(), (nd / "eeprom.bin").read_bytes()
    dif = [i for i in range(min(len(eo), len(en))) if eo[i] != en[i]]
    print("EEPROM: %s" % ("identical" if not dif else "%d bytes differ, at 0x%X.." % (len(dif), dif[0]) +
                          " ".join("%X" % i for i in dif[:12])))


if __name__ == "__main__":
    main()
