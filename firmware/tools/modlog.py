# SPDX-License-Identifier: 0BSD
"""Decode the module log (build option CE_MODULE_LOG, see gcc/port/ce_menu.c, CE_Mod_Log): the
replies of a Pylontech battery to the 29-bit requests 0x4000000 (details of every module) and
0x5000000 (barcodes, versions), as written to the SD card's event log.

usage: modlog.py FILE_OR_DIR... [--all]
       Ev_yy-mm-dd.csv files, or folders searched for them. Without --all only the last reply of
       each kind is printed in full, and a summary of every request.

Layout (Pylontech's "PYLON low voltage Protocol CAN Bus" V2.0 rev 2.0.1, section 2.5, and the
firmware US5000 V2.3; docs/batteries/pylontech-can-protocol.md), per module, little-endian:
  k1  lowest cell mV, highest cell mV, current 0.1 A (signed), module voltage 0.01 V
  k2  highest cell temperature, lowest cell temperature, MOSFET temperature, BMS temperature, 0.1 degC
  k3  reserved, SOC %, SOH %, nominal capacity Ah
  k4  status (16 bits), flags (16 bits: 13 discharge MOSFET on, 14 charge MOSFET on, 15 module
      offline), error code (32 bits)
  MD5: serial number (k1, k2; k3, k4 reserved), k5 the master's firmware version (bytes 0-1) and
      internal version (bytes 4-5)"""
import os
import re

STATUS = {0: "low V alarm", 1: "high V alarm", 2: "low T alarm", 3: "high T alarm", 4: "charge high I",
          5: "discharge high I", 7: "error code", 8: "OVER VOLTAGE", 9: "UNDER VOLTAGE", 10: "OVER TEMP",
          11: "UNDER TEMP", 12: "CHARGE OVER CURRENT", 13: "DISCHARGE OVER CURRENT / SHORT", 14: "LOCK"}
import struct
import sys


def files(args):
    for a in args:
        if os.path.isdir(a):
            for root, _, names in os.walk(a):
                for n in sorted(names):
                    if re.match(r"Ev_.*\.csv$", n, re.I):
                        yield os.path.join(root, n)
        else:
            yield a


def lines(paths):
    for p in paths:
        with open(p, "rb") as fh:
            for raw in fh.read().decode("latin1").splitlines():
                m = re.match(r"(\d\d:\d\d:\d\d),(MD[045]),(.*)$", raw)
                if m:
                    f = m.group(3).split(",")
                    if len(f) >= {"MD0": 11, "MD4": 5, "MD5": 6}[m.group(2)] and all(
                            re.fullmatch(r"[0-9A-Fa-f]*", x) for x in f[:11]):
                        yield os.path.basename(p), m.group(1), m.group(2), f


def b8(h):
    return bytes.fromhex(h) if re.fullmatch(r"[0-9A-Fa-f]{16}", h or "") else None


def md4(f):
    m, k = int(f[0]), [b8(x) for x in f[1:5]]
    out = {"module": m}
    if k[0]:
        lo, hi, i, v = struct.unpack("<HHhH", k[0])
        out.update(cells="%.3f..%.3f V" % (lo / 1000, hi / 1000), diff="%d mV" % (hi - lo), I="%.1f A" % (i / 10),
                   V="%.2f V" % (v / 100))
    if k[1]:
        tmax, tmin, ta, tb = struct.unpack("<hhhh", k[1])
        out["temps"] = "cell %.1f..%.1f C, MOSFET %.1f C, BMS %.1f C" % (tmin / 10, tmax / 10, ta / 10, tb / 10)
    if k[2]:
        _, soc, soh, cap = struct.unpack("<HHHH", k[2])
        out.update(SOC="%d %%" % soc, SOH="%d %%" % soh, cap="%d Ah" % cap)
    if k[3]:
        st, fl, err = struct.unpack("<HHI", k[3])
        names = [v for b, v in STATUS.items() if st >> b & 1]
        out.update(chg="on" if fl >> 14 & 1 else "OFF", dsg="on" if fl >> 13 & 1 else "OFF",
                   offline="YES" if fl >> 15 & 1 else "no", status="%04X %s" % (st, "/".join(names) or "ok"),
                   flags="%04X" % fl, error="%08X" % err)
    return out


def md5(f):
    m, k = int(f[0]), [b8(x) for x in f[1:6]]
    code = b"".join(x for x in k[:2] if x).split(b"\0")[0].decode("latin1", "replace")
    ver = "firmware %d.%d, internal %d.%d" % (k[4][0], k[4][1], k[4][4], k[4][5]) if k[4] else ""
    return {"module": m, "barcode": code, "version": ver}


def main(av):
    show_all = "--all" in av
    paths = list(files([a for a in av if a != "--all"]))
    if not paths:
        sys.exit(__doc__)
    reqs, last4, last5 = [], {}, {}
    cur = None
    for name, t, kind, f in lines(paths):
        if kind == "MD0":
            masks = [int(x, 16) for x in f[2:10]]
            cur = (name, t, f[0], f[1], masks, f[10] if len(f) > 10 else "")
            reqs.append(cur)
            if f[0] == "4":
                last4 = {}
            else:
                last5 = {}
        elif kind == "MD4":
            d = md4(f)
            last4[d["module"]] = d
            if show_all:
                print(t, d)
        else:
            d = md5(f)
            last5[d["module"]] = d
            if show_all:
                print(t, d)
    print("Requests: %d (0x4000000: %d, 0x5000000: %d)" % (len(reqs), sum(r[2] == "4" for r in reqs),
                                                         sum(r[2] == "5" for r in reqs)))
    answered = [r for r in reqs if any(r[4])]
    print("Answered: %d; never answered: %d" % (len(answered), len(reqs) - len(answered)))
    for r in reqs[-3:]:
        print("  %s %s 0x%s000000 group %s, frames per module %s, other 29-bit frames %s"
              % (r[0], r[1], r[2], r[3], " ".join("%X" % x for x in r[4]), r[5]))
    if last5:
        print("\nBarcodes (last 0x5000000):")
        for m in sorted(last5):
            print("  module %d: %-18s master's %s" % (m, last5[m]["barcode"], last5[m]["version"]))
    if last4:
        print("\nModules (last 0x4000000):")
        for m in sorted(last4):
            d = last4[m]
            print("  module %d: %s" % (m, ", ".join("%s %s" % (k, v) for k, v in d.items() if k != "module")))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
