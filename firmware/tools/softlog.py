# SPDX-License-Identifier: 0BSD
"""Reads the Soft charge log (build option CE_SOFT_LOG, docs/pylontech-charging.md) from the SD card.

usage: softlog.py FILE_OR_FOLDER... [--csv OUT.csv]
       the event log files (Ev_yy-mm-dd.csv) or a folder with them (searched in depth)

Prints every change of phase, level, reason of the rest, the battery's own limit, the DSPs'
"charging refused" bit, the inverter state and the battery's protection / alarm bytes, then a
summary per stretch of a phase, the top of the charge and what to look at. --csv writes all lines
as a table. Columns of a line: firmware/gcc/port/ce_menu.c, "Soft charge log". Lines of the first
format ("SC", before the columns cvl .. maxid existed) are read as well.
"""
import csv
import os
import re
import sys

RX = re.compile(r"(\d\d):(\d\d):(\d\d),SC(2?),([-0-9A-Za-z,;._]*)")
PHASE = ["off", "bulk", "taper", "balancing", "rest"]
WHY = ["", "balanced", "2 hours", "cell full", "battery", "max cell", "inverter"]
LEVEL_A = [None, 20.0, 10.0, 5.0, 1.0]
OWN = 14                                     # the event log's own columns at the end of a line
TARGET_GUESS = 3520


def files(args):
    for a in args:
        if os.path.isdir(a):
            for root, _, names in os.walk(a):
                for n in sorted(names):
                    if n.lower().endswith(".csv"):
                        yield os.path.join(root, n)
        else:
            yield a


def num(s, default=0):
    try:
        return int(s)
    except ValueError:
        return default


def parse(t, new, rest):
    f = rest.rstrip(",").split(",")
    need = 16 + (11 if new else 0)
    if len(f) < need:
        return None
    try:
        r = dict(t=t, phase=int(f[0]), level=int(f[1]), limit=int(f[2]), why=int(f[3]), ccl=int(f[4]) / 10.0,
                 ibms=int(f[5]) / 10.0, vbms=int(f[6]) / 100.0, cmin=int(f[7]), cmax=int(f[8]), flags=f[9],
                 idsp=int(f[10]) / 100.0, state=int(f[11]), alerts=int(f[12], 16), socref=int(f[13]), soc=int(f[14]),
                 active=int(f[15]) / 100.0)
    except ValueError:
        return None
    r.update(cvl=None, tbms=None, tcmin=None, tcmax=None, prot="", chgw=None, upsec=-1, upmv=0, leftsec=-1, topmin=0, maxid="")
    if new:
        r.update(cvl=num(f[16]) / 10.0, tbms=num(f[17]) / 10.0, tcmin=num(f[18]), tcmax=num(f[19]), prot=f[20], chgw=num(f[21]),
                 upsec=num(f[22], -1), upmv=num(f[23]), leftsec=num(f[24], -1), topmin=num(f[25]), maxid=f[26] if len(f) > 26 else "")
    own = f[-OWN:] if len(f) >= need + OWN else []
    r["given"] = num(own[12]) / 100.0 if own else None       # Ibcl: the charge limit the DSPs report back
    r["tbat"] = num(own[9]) if own else None
    return r


def read(paths):
    rows, day = [], 0
    for path in paths:
        with open(path, "rb") as f:
            text = f.read().decode("latin1")
        last = -1
        for m in RX.finditer(text):
            t = int(m.group(1)) * 3600 + int(m.group(2)) * 60 + int(m.group(3))
            if t < last - 3600:
                day += 1
            last = t
            r = parse(day * 86400 + t, bool(m.group(4)), m.group(5))
            if r:
                rows.append(r)
        day += 1
    return rows


ENRX = re.compile(r"(\d\d:\d\d:\d\d),(EN0?),([-0-9,]*)")
ENNAME = ("discharge", "charge", "bought", "sold", "generation", "load")


def energy(paths):
    """The counter lines (EN0 after every start, EN every minute): what the DSPs came back with and
    whether a shown value ever went down within a day."""
    out, starts, down, n = [], 0, 0, 0
    for path in paths:
        with open(path, "rb") as f:
            text = f.read().decode("latin1")
        prev = None
        for m in dict.fromkeys(ENRX.findall(text)):
            v = [int(x) for x in m[2].split(",")[:13] if x.lstrip("-").isdigit()]
            if m[1] == "EN0" and len(v) >= 13:
                starts += 1
                lost = ["%s %.2f" % (ENNAME[i], (v[1 + i] - v[7 + i]) / 100.0) for i in range(6) if v[1 + i] > v[7 + i]]
                out.append("%s  start: saved block %s; the DSPs came back lower by (kWh): %s"
                           % (m[0], "of today" if v[0] else "not of today (nothing added)", ", ".join(lost) or "nothing"))
            elif m[1] == "EN" and len(v) >= 12:
                n += 1
                shown = v[6:12]
                if prev and any(a < b for a, b in zip(shown, prev)):
                    down += 1
                    out.append("%s  SHOWN VALUE WENT DOWN: %s -> %s" % (m[0], prev, shown))
                prev = shown
    if starts or n:
        out.insert(0, "%d counter lines, %d starts, shown values went down %d times (a new day counts)" % (n, starts, down))
    return out


def hms(t):
    t %= 86400
    return "%02d:%02d:%02d" % (t // 3600, t // 60 % 60, t % 60)


def notes(rows):
    """things worth a look, as text lines"""
    out = []
    # full current near the top: a return to bulk within 30 minutes of a taper
    last_taper = None
    for a, b in zip(rows, rows[1:]):
        if a["phase"] in (2, 3):
            last_taper = a
        if a["phase"] in (2, 3) and b["phase"] == 1:
            out.append("%s  back to bulk from level %d%s" % (hms(b["t"]), a["level"],
                       " with the highest cell at %d mV" % b["cmax"] if b["cmax"] else ""))
        if a["phase"] in (2, 3) and b["phase"] in (2, 3) and b["level"] < a["level"]:
            out.append("%s  step up, level %d -> %d (highest cell %s%s)" % (
                hms(b["t"]), a["level"], b["level"], "%d mV" % b["cmax"] if b["cmax"] else "not read",
                ", lowest in the 10 minutes %d" % a["upmv"] if a["upmv"] else ""))
    # more current than the level allows, 30 s after a change of level
    since = 0
    worst = None
    for i, r in enumerate(rows):
        if i and (r["phase"], r["level"]) != (rows[i - 1]["phase"], rows[i - 1]["level"]):
            since = r["t"]
        cap = LEVEL_A[r["level"]] if r["phase"] in (2, 3) and r["level"] < len(LEVEL_A) else 0.0 if r["phase"] == 4 else None
        if cap is not None and r["t"] - since > 30 and r["ibms"] > cap + 1.0 and (worst is None or r["ibms"] - cap > worst[1]):
            worst = (r, r["ibms"] - cap)
    if worst:
        out.append("%s  %.1f A flow with a limit of %.0f A (the largest excess, 30 s after a change)" % (
            hms(worst[0]["t"]), worst[0]["ibms"], worst[0]["ibms"] - worst[1]))
    gaps = [(a, b) for a, b in zip(rows, rows[1:]) if b["t"] - a["t"] > 20]
    for a, b in gaps[:10]:
        out.append("%s  no line for %d s (a restart of the controller, or the card)" % (hms(a["t"]), b["t"] - a["t"]))
    over = [r for r in rows if r["cmax"] >= TARGET_GUESS + 20]
    if over:
        out.append("%s  highest cell 20 mV or more over 3.520 V in %d lines" % (hms(over[0]["t"]), len(over)))
    return out


def main():
    av = sys.argv[1:]
    out = None
    if "--csv" in av:
        i = av.index("--csv")
        out = av[i + 1]
        del av[i:i + 2]
    if not av:
        raise SystemExit(__doc__)
    rows = read(files(av))
    en = energy(files(av))
    if not rows and not en:
        raise SystemExit("no SC lines found")
    if en:
        print("Energy counters (0x218..)")
        for line in en:
            print("  " + line)
        print()
    if not rows:
        return
    print("%d lines, %s .. %s" % (len(rows), hms(rows[0]["t"]), hms(rows[-1]["t"])))
    if out:
        with open(out, "w", newline="") as f:
            w = csv.DictWriter(f, fieldnames=list(rows[0]))
            w.writeheader()
            for r in rows:
                w.writerow(dict(r, t=hms(r["t"])))
    print("\nChanges")
    print("time      phase     lvl  limit | DSPs got | bat lim |  I bms |  V bms |  cmin  cmax | SOC |  T C | refused | state | what")
    prev = None
    zeros = 0
    for r in rows:
        what = []
        if prev is None or (r["phase"], r["level"]) != (prev["phase"], prev["level"]):
            what.append("phase / level")
        if prev is not None and r["why"] != prev["why"]:
            what.append("rest: " + WHY[r["why"]] if r["why"] else "rest over")
        if prev is not None and r["ccl"] != prev["ccl"]:
            what.append("battery's limit %.1f -> %.1f A" % (prev["ccl"], r["ccl"]))
        if prev is not None and (r["alerts"] ^ prev["alerts"]) & 0x40:
            what.append("DSPs refuse to charge" if r["alerts"] & 0x40 else "DSPs charge again")
        if prev is not None and r["state"] != prev["state"]:
            what.append("inverter state %d -> %d" % (prev["state"], r["state"]))
        if prev is not None and r["soc"] != prev["soc"] and r["cmax"] >= 3400:
            what.append("SOC %d -> %d" % (prev["soc"], r["soc"]))
        if prev is not None and r["prot"] != prev["prot"]:
            what.append("battery's protections / alarms %s -> %s" % (prev["prot"] or "-", r["prot"] or "-"))
        if prev is not None and r["flags"] != prev["flags"]:
            what.append("battery's request flags %s -> %s" % (prev["flags"], r["flags"]))
        if prev is not None and r["cvl"] != prev["cvl"] and r["cvl"] is not None and prev["cvl"] is not None:
            what.append("battery's charge voltage %.1f -> %.1f V" % (prev["cvl"], r["cvl"]))
        if prev is not None and r["maxid"] != prev["maxid"] and r["phase"] in (2, 3):
            what.append("highest cell is now %s" % (r["maxid"] or "?"))
        if prev is not None and prev["phase"] != 4 and r["phase"] == 4:
            zeros += 1
        if what:
            temp = r["tbms"] if r["tbms"] is not None else r["tbat"]
            print("%s  %-9s %d  %6s | %8s | %7.1f | %6.1f | %6.2f | %5d %5d | %3d | %4s | %-7s | %5d | %s" % (
                hms(r["t"]), PHASE[min(r["phase"], 4)], r["level"], "none" if r["limit"] < 0 else "%.2f" % (r["limit"] / 100.0),
                "" if r["given"] is None else "%.2f" % r["given"], r["ccl"], r["ibms"], r["vbms"], r["cmin"], r["cmax"], r["soc"],
                "" if temp is None else "%.0f" % temp, "yes" if r["alerts"] & 0x40 else "", r["state"], "; ".join(what)))
        prev = r
    print("\nStretches")
    start = 0
    for i in range(1, len(rows) + 1):
        if i == len(rows) or (rows[i]["phase"], rows[i]["level"]) != (rows[start]["phase"], rows[start]["level"]):
            seg = rows[start:i]
            a, b = seg[0], seg[-1]
            mins = (b["t"] - a["t"]) / 60.0
            cur = sum(r["ibms"] for r in seg) / len(seg)
            cs = [r for r in seg if r["cmin"] and r["cmax"]]    # 0 = no plausible cell reading in that row
            ca, cb = (cs[0], cs[-1]) if cs else (None, None)
            cells = ("highest cell %d -> %d (max %d)  lowest %d -> %d  spread %d -> %d mV" % (
                ca["cmax"], cb["cmax"], max(r["cmax"] for r in cs), ca["cmin"], cb["cmin"], ca["cmax"] - ca["cmin"],
                cb["cmax"] - cb["cmin"]) if cs else "no cell readings")
            print("%s .. %s  %-9s level %d  %6.1f min  I %6.1f A (mean)  %s" % (
                hms(a["t"]), hms(b["t"]), PHASE[min(a["phase"], 4)], a["level"], mins, cur, cells))
            start = i
    top = max(rows, key=lambda r: r["cmax"])
    if not top["cmax"]:
        print("\nHighest cell seen: no cell readings")
    else:
        print("\nHighest cell seen: %d mV at %s (lowest %d, battery %.2f V, %.1f A, SOC %d %%, phase %s%s)" % (
            top["cmax"], hms(top["t"]), top["cmin"], top["vbms"], top["ibms"], top["soc"], PHASE[min(top["phase"], 4)],
            ", cell " + top["maxid"] if top["maxid"] else ""))
    print("Rests begun (each is one change to 0 A): %d" % zeros)
    print("Inverter states seen: %s" % sorted(set(r["state"] for r in rows)))
    print("Alert words seen: %s" % ", ".join("%04X" % a for a in sorted(set(r["alerts"] for r in rows))))
    temps = [r["tbms"] for r in rows if r["tbms"] is not None]
    if temps:
        print("Battery temperature: %.1f .. %.1f C" % (min(temps), max(temps)))
    print("\nTo look at")
    for line in notes(rows) or ["nothing"]:
        print("  " + line)


if __name__ == "__main__":
    main()
