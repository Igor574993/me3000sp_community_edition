# SPDX-License-Identifier: 0BSD
r"""Write the Intel-hex form (ARM.hex) of an ARM application image (ARM.bin).

usage: bin2hex.py ARM.bin [ARM.hex]      write the hex file (default: next to the .bin)
       bin2hex.py --check                rebuild the vendor's ARM.hex of every reference version
                                         that has one and compare byte for byte

The vendor's older firmware packages hold every file twice, as .bin and as .hex; the V3.60 and
V3.64 packages only have the .bin files. The vendor's ARM.hex is a plain dump of ARM.bin:

    :02000004hhhhcc           extended linear address, whenever the upper 16 address bits change
    :10aaaa00<16 bytes>cc     data, 16 bytes per record, from 0x18000 (the last one is shorter)
    :04000005<reset vector>cc start address = the reset vector of the image (word at offset 4)
    :00000001FF               end
    upper-case hex, CR LF line ends

--check proves the recipe on the versions that come with both files (V2.90, V3.00): the result
must be identical to the vendor's file. Only for the ARM image: the vendor's DSP hex files are
cut at the section ends of the DSP program, which a .bin does not contain.
Standard library only.
"""
import struct
import sys
from pathlib import Path

BASE = 0x18000
ROOT = Path(__file__).resolve().parent.parent.parent
GENERATED = {"firmware_V360", "firmware_V364"}            # reference versions whose ARM.hex was written by this tool


def record(typ, addr, data):
    b = bytes([len(data), (addr >> 8) & 0xFF, addr & 0xFF, typ]) + data
    return b":" + (b + bytes([(-sum(b)) & 0xFF])).hex().upper().encode()


def arm_hex(image):
    if len(image) < 8 or len(image) > 0x80000 - BASE:
        raise SystemExit("not an application image for 0x18000 (size %d)" % len(image))
    reset = struct.unpack_from("<I", image, 4)[0]
    if not BASE <= (reset & ~1) < BASE + len(image):
        raise SystemExit("reset vector 0x%X is outside the image: not an application image for 0x18000" % reset)
    out, upper = [], None
    for off in range(0, len(image), 16):
        addr = BASE + off
        if addr >> 16 != upper:
            upper = addr >> 16
            out.append(record(4, 0, struct.pack(">H", upper)))
        out.append(record(0, addr & 0xFFFF, image[off:off + 16]))
    out.append(record(5, 0, struct.pack(">I", reset)))
    out.append(b":00000001FF")
    return b"\r\n".join(out) + b"\r\n"


def check():
    bad = n = 0
    for binf in sorted((ROOT / "reference").glob("*/ES3000firmware/ARM.bin")):
        hexf = binf.with_suffix(".hex")
        if not hexf.exists() or binf.parent.parent.name in GENERATED:
            continue                      # no vendor hex, or a hex made by this tool: proves nothing
        n += 1
        same = arm_hex(binf.read_bytes()) == hexf.read_bytes()
        bad += not same
        print("%-16s rebuilt ARM.hex %s the file next to it" % (binf.parent.parent.name, "is identical to" if same else "DIFFERS from"))
    print("%d compared, %d different" % (n, bad))
    return 1 if bad or not n else 0


def main():
    av = sys.argv[1:]
    if not av:
        sys.exit(__doc__)
    if av[0] == "--check":
        return check()
    src = Path(av[0])
    dst = Path(av[1]) if len(av) > 1 else src.with_suffix(".hex")
    data = arm_hex(src.read_bytes())
    dst.write_bytes(data)
    print("written: %s (%d bytes, %d records)" % (dst, len(data), data.count(b"\r\n")))
    return 0


if __name__ == "__main__":
    sys.exit(main())
