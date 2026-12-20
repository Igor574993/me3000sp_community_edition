# SPDX-License-Identifier: 0BSD
"""Compare what the original ARM.bin and a rebuilt image do to the hardware registers.

Both images run in the emulator (..\\emulator, used as a library, not modified) from the same
EEPROM copy for the same emulated time; every peripheral write (address, value, size) is logged:
system control, pin functions, clocks, UART / timer / CAN / SSP / ADC / watchdog setup, the NVIC
(interrupt enables and priorities) and the System Control Block, and every byte written to the
UART transmit registers (UART1 = DSP link, UART0 / UART2 / UART3) and CAN transmit buffers.

Compared per register address: the sequence of values written. Timing differs slightly between
the images (other machine code), so periodic traffic can be a frame longer on one side: the
common prefix must be equal. Reported: registers written by only one image, the first difference
per register, and for the DSP link (UART1) the frames (55 AA ...) of both sides.

usage: iocompare.py IMAGE [--seconds 30] [--keys "down,ok"] [--sd] [--show ADDR] [--ref IMAGE]
(--ref: compare with another image in place of the original, e.g. the previous build)
Output: summary on stdout, details in build/iocompare.txt. Guardrails: bounded emulated time,
step cap, log cap per run.
"""
import os
import shutil
import sys
from pathlib import Path

RE = Path(__file__).resolve().parent.parent
EMU = RE.parent / "emulator"
ORIG = RE.parent / "reference" / "firmware_V360" / "ES3000firmware" / "ARM.bin"
OUT = RE / "build" / "iocompare"
MAX_LOG = 3_000_000

NAMES = [(0x40000000, "WDT"), (0x40004000, "TIMER0"), (0x40008000, "TIMER1"), (0x4000C000, "UART0"),
         (0x40010000, "UART1"), (0x40018000, "PWM1"), (0x4001C000, "I2C0"), (0x40020000, "SPI"),
         (0x40024000, "RTC"), (0x40028000, "GPIOINT"), (0x4002C000, "PINCON"), (0x40030000, "SSP1"),
         (0x40034000, "ADC"), (0x40038000, "CANAF_RAM"), (0x4003C000, "CANAF"), (0x40040000, "CANCR"),
         (0x40044000, "CAN1"), (0x40048000, "CAN2"), (0x4005C000, "I2C1"), (0x40088000, "SSP0"),
         (0x4008C000, "DAC"), (0x40090000, "TIMER2"), (0x40094000, "TIMER3"), (0x40098000, "UART2"),
         (0x4009C000, "UART3"), (0x400A0000, "I2C2"), (0x400FC000, "SYSCON"), (0x2009C000, "GPIO"),
         (0xE000E000, "SCS")]


def reg_name(a):
    for base, n in NAMES:
        if base <= a < base + 0x4000:
            return "%s+0x%03X" % (n, a - base)
    return "0x%08X" % a


def run_image(image, tag, seconds, keys, sd=False):
    """Run one image; returns the ordered write log [(addr, value, size)]."""
    # the same moment in every run, as releasetest (the 1 Hz edges of the clock chip follow it)
    os.environ.setdefault("ME3K_FIXED_CLOCK", "%d" % __import__("time").mktime((2026, 6, 15, 10, 0, 0, 0, 0, -1)))
    sys.path.insert(0, str(EMU))
    cwd = os.getcwd()
    os.chdir(EMU)
    try:
        from emu.machine import Machine, CCLK
        d = OUT / tag
        d.mkdir(parents=True, exist_ok=True)
        ee = d / "eeprom.bin"
        if (EMU / "eeprom.bin").exists():       # else both images start from a blank EEPROM
            shutil.copy(EMU / "eeprom.bin", ee)
        if (EMU / "eeprom.bin.rtc").exists():
            shutil.copy(EMU / "eeprom.bin.rtc", d / "eeprom.bin.rtc")
        sdimg = None
        if sd:
            sdimg = d / "sd.img"
            if (EMU / "sdcard.img").exists():
                shutil.copy(EMU / "sdcard.img", sdimg)
        m = Machine(str(image), str(ee), log=None, sd_image=str(sdimg) if sdimg else None, sd_inserted=bool(sdimg))
        # the same clock for every run (the emulated clock chip starts from the host time
        # otherwise, and the SD card writers act on the time of day): 12:07:30, so that with
        # --seconds 60 and more the energy CSV writers at 12:08:10 are part of the run
        import time as _time
        m.rtc.offset = _time.mktime((2026, 6, 15, 12, 7, 30, 0, 0, -1)) - m.rtc.t0
        # The simulated PV power follows the HOST's time of day in steps of a minute, and the
        # battery current follows the PV: two runs a few seconds apart can differ in the battery
        # current word of the frames to the DSPs. Pin the PV to the model's value for 12:07.
        import math as _math
        mdl = m.dsp.model
        mdl.pv_override = int(mdl.pv_peak_w * _math.sin(_math.pi * (12 + 7 / 60.0 - 6) / 14.0))
        log = []
        io_write = m.mem.io_write

        def logged(a, v, size):
            if len(log) < MAX_LOG:
                log.append((a, v, size))
            io_write(a, v, size)
        m.mem.io_write = logged

        def run(sec):
            end = m.cpu.cycles + int(sec * CCLK)
            n = 0
            while m.cpu.cycles < end and n < 20_000_000:
                m._process_cmds()
                m.step_chunk()
                n += 1
        run(seconds)
        for k in keys:
            m.click(k)
            run(0.6)
        return log
    finally:
        os.chdir(cwd)


def per_reg(log):
    res = {}
    for a, v, size in log:
        res.setdefault(a, []).append(v)
    return res


def frames(stream):
    """Split the DSP link bytes at the 55 AA header."""
    out, cur = [], []
    for i, b in enumerate(stream):
        if b == 0x55 and i + 1 < len(stream) and stream[i + 1] == 0xAA and cur:
            out.append(bytes(cur))
            cur = []
        cur.append(b & 0xFF)
    if cur:
        out.append(bytes(cur))
    return out


def main():
    av = sys.argv[1:]
    seconds = float(av[av.index("--seconds") + 1]) if "--seconds" in av else 30.0
    keys = [k for k in (av[av.index("--keys") + 1].split(",") if "--keys" in av else []) if k]
    show = int(av[av.index("--show") + 1], 16) if "--show" in av else None
    image = Path(av[0]).resolve()
    OUT.mkdir(parents=True, exist_ok=True)
    sd = "--sd" in av
    ref = Path(av[av.index("--ref") + 1]).resolve() if "--ref" in av else ORIG
    a = per_reg(run_image(ref, "orig", seconds, keys, sd))
    b = per_reg(run_image(image, "new", seconds, keys, sd))
    out, bad, same, shorter = [], 0, 0, 0
    for addr in sorted(set(a) | set(b)):
        x, y = a.get(addr, []), b.get(addr, [])
        name = reg_name(addr)
        if not x or not y:
            bad += 1
            out.append("ONLY-%s %-18s %d writes, first values %s" % ("ORIG" if x else "NEW ", name, len(x or y),
                                                                 " ".join("%X" % v for v in (x or y)[:8])))
            continue
        k = min(len(x), len(y))
        d = next((i for i in range(k) if x[i] != y[i]), None)
        if d is None:
            same += 1
            if len(x) != len(y):
                shorter += 1
            out.append("same      %-18s %d / %d writes" % (name, len(x), len(y)))
        else:
            bad += 1
            out.append("DIFFERENT %-18s write #%d of %d / %d: original %X, new %X   (before: %s)"
                       % (name, d, len(x), len(y), x[d], y[d], " ".join("%X" % v for v in x[max(0, d - 4):d])))
        if show == addr:
            out.append("   orig: " + " ".join("%X" % v for v in x[:200]))
            out.append("   new:  " + " ".join("%X" % v for v in y[:200]))
    # DSP link frames
    fa, fb = frames(a.get(0x40010000, [])), frames(b.get(0x40010000, []))
    k = min(len(fa), len(fb))
    fd = [i for i in range(k) if fa[i] != fb[i]]
    out.append("")
    out.append("DSP link (UART1 THR): %d / %d frames, %d of the first %d differ" % (len(fa), len(fb), len(fd), k))
    for i in fd[:20]:
        out.append("  frame %d\n    orig %s\n    new  %s" % (i, fa[i].hex(" "), fb[i].hex(" ")))
    (RE / "build" / "iocompare.txt").write_text("\n".join(out) + "\n")
    print("registers written: %d; identical value sequences: %d (%d with a different number of writes); "
          "different / one-sided: %d" % (len(set(a) | set(b)), same, shorter, bad))
    print(out[-1 - min(len(fd), 20)])
    for l in out:
        if l.startswith(("DIFFERENT", "ONLY")):
            print(l[:170])
    return 1 if bad or fd else 0


if __name__ == "__main__":
    sys.exit(main())
