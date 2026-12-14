# SPDX-License-Identifier: 0BSD
"""Draws docs/img/hardware/architecture.svg, the hardware diagram of docs/hardware.md.

usage: python firmware/tools/hwdiagram.py docs/img/hardware/architecture.svg

Plain SVG by hand, standard library only. Change the boxes and lines here, not in the SVG.
"""
import sys
W, H = 980, 770
o = []
def box(x, y, w, h, title, lines=(), fill="#ffffff", stroke="#555", tc="#111", dash=False, bold=True):
    d = ' stroke-dasharray="6 4"' if dash else ''
    o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="8" fill="{fill}" stroke="{stroke}" stroke-width="1.6"{d}/>')
    o.append(f'<text x="{x+w/2}" y="{y+20}" text-anchor="middle" font-size="14" font-weight="{"bold" if bold else "normal"}" fill="{tc}">{title}</text>')
    for i, l in enumerate(lines):
        o.append(f'<text x="{x+w/2}" y="{y+38+i*16}" text-anchor="middle" font-size="12" fill="#333">{l}</text>')
def line(x1, y1, x2, y2, label="", lx=None, ly=None, dash=False, color="#444", arrow=True, anchor="middle"):
    d = ' stroke-dasharray="5 4"' if dash else ''
    m = ' marker-end="url(#a)" marker-start="url(#a)"' if arrow else ''
    o.append(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="{color}" stroke-width="1.6"{d}{m}/>')
    if label:
        lx = (x1+x2)/2 if lx is None else lx; ly = (y1+y2)/2 - 5 if ly is None else ly
        for i, t in enumerate(label.split("|")):
            o.append(f'<text x="{lx}" y="{ly+i*14}" text-anchor="{anchor}" font-size="11.5" fill="#333">{t}</text>')
CE = "#e3f1e0"; CES = "#3c8c3c"; SOF = "#eef0f4"; EXT = "#fff8e6"; PWR = "#fbe9e7"
# title
o.append(f'<text x="{W/2}" y="28" text-anchor="middle" font-size="18" font-weight="bold" fill="#111">Sofar ME3000SP: what is connected to what</text>')
# externals left
box(20, 70, 230, 58, "Wi-Fi module (built in)", ["own processor and firmware", "serial Modbus, 9600 baud"], fill=EXT)
box(20, 150, 230, 58, "RS485 port", ["Modbus clients or energy meter"], fill=EXT)
box(20, 230, 230, 74, "Battery (BMS)", ["CAN 500 kbit/s (Pylontech)", "or RS485 115200"], fill=EXT)
box(20, 326, 230, 58, "SD card", ["updates, logs (FAT)"], fill=EXT)
# controller
cx, cy, cw, ch = 340, 120, 320, 250
box(cx, cy, cw, ch, "CONTROLLER: NXP LPC1768", [
    "Arm Cortex-M3, 96 MHz (12 MHz crystal)",
    "512 KB flash, 64 KB RAM",
    "flash: boot loader 96 KB (Sofar's, unchanged)",
    "+ application up to 416 KB (ARM.bin)",
    "uC/OS-II, 9 tasks",
    "",
    "menus, work modes, battery limits,",
    "RS485 Modbus, logs, updates",
    "", ], fill=CE, stroke=CES)
o.append(f'<text x="{cx+cw/2}" y="{cy+ch-14}" text-anchor="middle" font-size="12.5" font-weight="bold" fill="{CES}">firmware replaced by the Community Edition</text>')
line(250, 99, cx, 150, "UART0", lx=295, ly=114)
line(250, 179, cx, 185, "UART3", lx=295, ly=175)
line(250, 252, cx, 245, "CAN2", lx=295, ly=241)
line(250, 282, cx, 282, "UART2", lx=295, ly=276)
line(250, 355, cx, 335, "SSP0 (SPI)", lx=295, ly=337)
# front panel top
box(340, 44, 320, 54, "Front panel", ["LCD 240 x 160, 4 greys · 4 keys · 3 LEDs"])
line(500, 98, 500, cy, "GPIO", lx=510, ly=113, anchor="start")
# right: EEPROM, RTC
box(730, 140, 230, 58, "EEPROM 32 KB", ["24C256-class, settings, 2 copies"])
box(730, 220, 230, 58, "Clock chip (RTC)", ["DS1307-style; two variants"])
line(cx+cw, 169, 730, 169, "I2C", lx=695, ly=162)
line(cx+cw, 249, 730, 249, "I2C", lx=695, ly=242)
# DSPs
box(340, 440, 320, 92, "DSPS: TI C2000 Piccolo F2803x", ["60 MHz, 64 K words flash (128 KB)", "grid supervision, link to the controller", "Sofar's firmware DSPS.bin, unchanged"], fill=SOF)
box(340, 580, 320, 92, "DSPM: TI C2000 Piccolo F2803x", ["60 MHz, 64 K words flash (128 KB)", "controls the power stage", "Sofar's firmware DSPM.bin, unchanged"], fill=SOF)
line(500, cy+ch, 500, 440, "UART1, 9600 baud|one frame a second", lx=490, ly=400, anchor="end")
line(500, 532, 500, 580, "SPI", lx=510, ly=560, anchor="start")
box(730, 456, 230, 58, "DSP EEPROM", ["I2C; energy counters, tables"], fill=SOF)
line(660, 485, 730, 485, "I2C", lx=695, ly=478)
# power stage
box(730, 550, 230, 108, "Power stage", ["battery DC-DC (buck / LLC)", "DC bus up to ~440 V", "inverter bridge, relays"], fill=PWR)
line(660, 600, 730, 600, "PWM, ADC", lx=695, ly=593)
box(730, 700, 108, 50, "Grid", ["230 V AC"], fill=EXT)
box(852, 700, 108, 50, "EPS output", ["backup"], fill=EXT)
o.append('<line x1="784" y1="658" x2="784" y2="700" stroke="#b03a2e" stroke-width="2.2"/>')
o.append('<line x1="906" y1="658" x2="906" y2="700" stroke="#b03a2e" stroke-width="2.2"/>')
o.append('<path d="M 20 292 L 8 292 L 8 700 L 705 700 L 705 640 L 730 640" fill="none" stroke="#b03a2e" stroke-width="2.2"/>')
o.append('<text x="360" y="694" text-anchor="middle" font-size="11.5" fill="#b03a2e">battery power cables (48 V)</text>')
# legend
lx, ly = 730, 300
o.append(f'<rect x="{lx}" y="{ly}" width="230" height="122" rx="6" fill="#fff" stroke="#bbb"/>')
items = [(CE, CES, "Community Edition firmware"), (SOF, "#555", "Sofar's firmware, unchanged"), (EXT, "#555", "other devices, connections"), (PWR, "#555", "power electronics")]
for i, (f, s, t) in enumerate(items):
    y = ly + 14 + i * 22
    o.append(f'<rect x="{lx+10}" y="{y}" width="18" height="14" fill="{f}" stroke="{s}"/>')
    o.append(f'<text x="{lx+36}" y="{y+12}" font-size="12" fill="#333">{t}</text>')
o.append(f'<line x1="{lx+10}" y1="{ly+107}" x2="{lx+28}" y2="{ly+107}" stroke="#b03a2e" stroke-width="2.2"/>')
o.append(f'<text x="{lx+36}" y="{ly+111}" font-size="12" fill="#333">power; dashed = not confirmed</text>')
svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" font-family="Segoe UI, Helvetica, Arial, sans-serif">'
       '<defs><marker id="a" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="5" markerHeight="5" orient="auto-start-reverse"><path d="M0,1 L9,5 L0,9 z" fill="#444"/></marker></defs>'
       f'<rect width="{W}" height="{H}" fill="#ffffff"/>' + "".join(o) + '</svg>')
open(sys.argv[1], "w", encoding="utf-8").write(svg)
