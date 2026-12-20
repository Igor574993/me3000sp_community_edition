"""Draws the top of a charge from a Soft charge log as an SVG picture.

    python tools/softlog.py Ev_a.csv Ev_b.csv --csv all.csv
    python tools/softplot.py all.csv out.svg --from 02:50 --to 03:50 [--title "..."]

Upper panel: highest and lowest cell voltage. Lower panel: the battery's current and the limit of
Soft charge. Vertical lines: every change of the Soft charge level, and the start of the rest with its SOC.
No libraries needed. The window must not cross midnight; of several days in the table the last
one that has the window is drawn.
"""
import argparse
import csv
import sys

W, H = 920, 600
L, R = 70, 150                      # margins left / right (right: room for the line labels)
PA = (70, 300)                      # upper panel, y from .. to
PB = (350, 540)                     # lower panel
INK, INK2, GRID = "#191919", "#666666", "#e4e4e4"
C_HI, C_LO, C_I = "#f47230", "#257de0", "#257de0"
FONT = 'font-family="Segoe UI, Helvetica, Arial, sans-serif"'


def secs(t):
    p = [int(x) for x in t.split(":")]
    return p[0] * 3600 + p[1] * 60 + (p[2] if len(p) > 2 else 0)


def hhmm(s):
    return "%02d:%02d" % (s // 3600, s % 3600 // 60)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("table")
    ap.add_argument("out")
    ap.add_argument("--from", dest="t0", required=True)
    ap.add_argument("--to", dest="t1", required=True)
    ap.add_argument("--title", default="The top of a charge with Soft charge")
    a = ap.parse_args()
    t0, t1 = secs(a.t0), secs(a.t1)
    if t1 <= t0:
        sys.exit("the window must not cross midnight")

    rows, prev, day, days = [], -1, 0, {}
    with open(a.table, newline="") as f:
        for i, r in enumerate(csv.DictReader(f)):
            if i > 500000:
                sys.exit("table too long")
            s = secs(r["t"])
            if s < prev:
                day += 1
            prev = s
            if t0 <= s <= t1:
                days.setdefault(day, []).append((s, r))
    if not days:
        sys.exit("no lines in the window")
    rows = days[max(days)]

    def X(s):
        return L + (s - t0) * (W - L - R) / (t1 - t0)

    crows = [(s, r) for s, r in rows if int(r["cmin"]) and int(r["cmax"])]   # 0 = no plausible cell reading
    cells = [int(r["cmin"]) for _, r in crows] + [int(r["cmax"]) for _, r in crows] or [3300]
    v_lo = min(cells) // 20 * 20
    v_hi = max(max(cells), 3520) // 20 * 20 + 20
    amps = [float(r["ibms"]) for _, r in rows]
    i_lo = 0 if min(amps) > -2 else int(min(amps) // 10 * 10)
    i_hi = int(max(amps) // 10 * 10 + 10)

    def YA(mv):
        return PA[1] - (mv - v_lo) * (PA[1] - PA[0]) / (v_hi - v_lo)

    def YB(amp):
        return PB[1] - (amp - i_lo) * (PB[1] - PB[0]) / (i_hi - i_lo)

    def path(pts):
        return "M" + " L".join("%.1f %.1f" % p for p in pts) if pts else ""

    o = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" height="%d" %s>'
         % (W, H, W, H, FONT),
         '<rect width="%d" height="%d" fill="#ffffff"/>' % (W, H),
         '<text x="%d" y="26" font-size="17" font-weight="600" fill="%s">%s</text>' % (L, INK, a.title)]

    # grid and axes
    for mv in range(v_lo, v_hi + 1, 20):
        y = YA(mv)
        o.append('<line x1="%d" x2="%d" y1="%.1f" y2="%.1f" stroke="%s"/>' % (L, W - R, y, y, GRID))
        o.append('<text x="%d" y="%.1f" font-size="12" fill="%s" text-anchor="end">%.2f</text>'
                 % (L - 8, y + 4, INK2, mv / 1000))
    for amp in range(i_lo, i_hi + 1, 10):
        y = YB(amp)
        o.append('<line x1="%d" x2="%d" y1="%.1f" y2="%.1f" stroke="%s"/>' % (L, W - R, y, y, GRID))
        o.append('<text x="%d" y="%.1f" font-size="12" fill="%s" text-anchor="end">%d</text>'
                 % (L - 8, y + 4, INK2, amp))
    step = 600 if t1 - t0 <= 2 * 3600 else 1800
    for s in range((t0 + step - 1) // step * step, t1 + 1, step):
        o.append('<text x="%.1f" y="%d" font-size="12" fill="%s" text-anchor="middle">%s</text>'
                 % (X(s), PB[1] + 18, INK2, hhmm(s)))
        for p in (PA, PB):
            o.append('<line x1="%.1f" x2="%.1f" y1="%d" y2="%d" stroke="%s"/>' % (X(s), X(s), p[1], p[1] + 4, INK2))
    o.append('<text x="%d" y="%d" font-size="12" fill="%s">Cell voltage, V</text>' % (L, PA[0] - 26, INK2))
    o.append('<text x="%d" y="%d" font-size="12" fill="%s">Battery current, A</text>' % (L, PB[0] - 12, INK2))

    # events: level changes and the start of the rest
    ev, lvl = [], None
    for s, r in rows:
        k, p = (r["phase"], r["level"]), r["phase"]
        if lvl is not None and k != lvl:
            if p == "4":
                ev.append((s, "SOC %s %%: charge ends," % r["soc"], "rest"))
            elif p in ("2", "3"):
                lim = float(r["limit"]) / 100
                ev.append((s, "limit", ("%g A" % lim) if lim >= 1 else "0.3 A"))
        lvl = k
    for n, (s, a1, a2) in enumerate(ev):
        x = X(s)
        o.append('<line x1="%.1f" x2="%.1f" y1="%d" y2="%d" stroke="%s" stroke-dasharray="3 3"/>'
                 % (x, x, PA[0] - 8, PB[1], INK2))
        last = a2 == "rest"
        o.append('<text x="%.1f" y="%d" font-size="12" fill="%s" text-anchor="%s">%s %s</text>'
                 % (x + (4 if last else -4), PA[0] - 12, INK, "start" if last else "end", a1, a2))
        o.append('<text x="%.1f" y="%d" font-size="11" fill="%s" text-anchor="%s">%s</text>'
                 % (x + (4 if last else -4), PA[0] - 26, INK2, "start" if last else "end", hhmm(s)))

    # reference line: reduce voltage
    y = YA(3520)
    o.append('<line x1="%d" x2="%d" y1="%.1f" y2="%.1f" stroke="%s" stroke-dasharray="6 4"/>' % (L, W - R, y, y, INK2))
    o.append('<text x="%d" y="%.1f" font-size="12" fill="%s">Reduce current at</text>' % (W - R + 6, y - 2, INK2))
    o.append('<text x="%d" y="%.1f" font-size="12" fill="%s">3.520 V</text>' % (W - R + 6, y + 12, INK2))

    # the lines
    hi = [(X(s), YA(int(r["cmax"]))) for s, r in crows]
    lo = [(X(s), YA(int(r["cmin"]))) for s, r in crows]
    cur = [(X(s), YB(float(r["ibms"]))) for s, r in rows]
    o.append('<path d="%s" fill="none" stroke="%s" stroke-width="2" stroke-linejoin="round"/>' % (path(lo), C_LO))
    o.append('<path d="%s" fill="none" stroke="%s" stroke-width="2" stroke-linejoin="round"/>' % (path(hi), C_HI))
    o.append('<path d="%s" fill="none" stroke="%s" stroke-width="2" stroke-linejoin="round"/>' % (path(cur), C_I))
    lim, last = [], None
    for s, r in rows:
        v = float(r["limit"]) / 100
        if v < 0:
            continue
        if last is not None and v != last:
            lim.append((X(s), YB(last)))
        lim.append((X(s), YB(v)))
        last = v
    if lim:
        o.append('<path d="%s" fill="none" stroke="%s" stroke-width="1.5" stroke-dasharray="6 4"/>' % (path(lim), INK))

    # direct labels at the right end, kept apart
    yh, yl = (hi[-1][1], lo[-1][1]) if hi else (YA(3300), YA(3300))   # no cell reading in the window
    if yl - yh < 16:
        m = (yh + yl) / 2
        yh, yl = m - 8, m + 8
    for y, c, t in ((yh, C_HI, "highest cell"), (yl, C_LO, "lowest cell")):
        o.append('<circle cx="%d" cy="%.1f" r="4" fill="%s"/>' % (W - R + 10, y, c))
        o.append('<text x="%d" y="%.1f" font-size="12" fill="%s">%s</text>' % (W - R + 20, y + 4, INK, t))
    o.append('<circle cx="%d" cy="%.1f" r="4" fill="%s"/>' % (W - R + 10, PB[0] + 30, C_I))
    o.append('<text x="%d" y="%.1f" font-size="12" fill="%s">current (by the</text>' % (W - R + 20, PB[0] + 34, INK))
    o.append('<text x="%d" y="%.1f" font-size="12" fill="%s">battery)</text>' % (W - R + 20, PB[0] + 48, INK))
    o.append('<line x1="%d" x2="%d" y1="%d" y2="%d" stroke="%s" stroke-width="1.5" stroke-dasharray="4 3"/>'
             % (W - R + 4, W - R + 16, PB[0] + 68, PB[0] + 68, INK))
    o.append('<text x="%d" y="%d" font-size="12" fill="%s">Soft charge limit</text>' % (W - R + 20, PB[0] + 72, INK))

    o.append('<text x="%d" y="%d" font-size="11" fill="%s">One value every 5 seconds, from the Soft charge log.</text>'
             % (L, H - 14, INK2))
    o.append("</svg>")
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(o) + "\n")
    print("%s: %d values, %s .. %s, %d events" % (a.out, len(rows), hhmm(rows[0][0]), hhmm(rows[-1][0]), len(ev)))


if __name__ == "__main__":
    main()
