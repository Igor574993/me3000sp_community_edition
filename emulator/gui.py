# SPDX-License-Identifier: 0BSD
"""ME3000SP emulator - front panel GUI (tkinter).

  python gui.py [--image ARM.bin] [--eeprom eeprom.bin] [--sd sdcard.img] [--speed 1.0]

Keys: Up/Down arrows, Enter = OK, Esc or Backspace = Back (hold Esc+Enter for Back+OK).
All settings (firmware file, plant, battery, SD card, speed, window position) are kept in
settings.json next to this script; command-line options override them for that run.
"""
import argparse
import json
import os
import sys
import threading
import time
import tkinter as tk
from tkinter import ttk

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from emu.machine import Machine, BOOT_LOADERS, CCLK, G, check_image, hook_source, version_warning     # noqa: E402
from emu import default_image                                          # noqa: E402
from emu import hookfind                                               # noqa: E402
from emu.sdcard import FAULTS, CORRUPTIONS, corrupt_image, make_fat16_image, FatVolume, \
    arm_hex, make_update_card   # noqa: E402
from emu import rs485client                                            # noqa: E402
from emu import bms                                                    # noqa: E402
from emu import pace                                                   # noqa: E402

DEFAULT_IMAGE = default_image(HERE)
SETTINGS_FILE = os.path.join(HERE, 'settings.json')
SCALE = 3


# the "Update card" buttons (SD card tab): what comes into ES3000firmware (1 the file, 0 an empty file, None no file)
UPDATE_CARDS = {'HEX and BIN': (1, 1), 'No HEX': (None, 1), 'No update files': (None, None),
                'No BIN': (1, None), 'Empty HEX': (0, 1), 'Empty BIN': (1, 0)}


def load_settings(path=SETTINGS_FILE):
    try:
        with open(path, encoding='utf-8') as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}
LCD_OFF = (0x55, 0x62, 0x4C)
PALETTE = [(0xB8, 0xD8, 0x9C), (0x82, 0x9E, 0x6E), (0x46, 0x5A, 0x3C), (0x14, 0x1E, 0x12)]
STATES = {0: 'Wait', 1: 'Check', 2: 'Charge', 3: 'Check discharge', 4: 'Discharge', 5: 'EPS',
          6: 'Fault', 7: 'Permanent fault'}
WORK_MODES = {0: 'Auto (self consumption)', 1: 'Time of use', 2: 'Timing', 3: 'Passive (remote control)',
              4: 'Peak shaving'}
BAT_TYPES = {0: 'Sofar/AMASS (0)', 1: 'Pylontech (1)', 2: 'type 2 (0x71C)', 3: 'type 3', 4: 'General Lithium (4)',
             5: 'type 5', 6: 'auto/other (6)'}


PALETTE_DARK = [(0x5E, 0x6E, 0x52), (0x4A, 0x58, 0x40), (0x30, 0x3A, 0x2A), (0x10, 0x16, 0x0E)]


def build_lut(palette=PALETTE):
    """byte (3 pixels, 2 bits each) -> SCALE*3 RGB pixels"""
    lut = []
    for b in range(256):
        px = ((b >> 6) & 3, (b >> 3) & 3, b & 3)
        row = b''.join(bytes(palette[p]) * SCALE for p in px)
        lut.append(row)
    return lut


class ScrollTab(ttk.Frame):
    """a notebook tab for more than fits: its widgets go into .body; scroll bars only while something is out of sight"""
    WHEEL = ('<MouseWheel>', '<Shift-MouseWheel>', '<Button-4>', '<Button-5>')     # 4 / 5: the wheel on Linux

    def __init__(self, parent, padding=8):
        super().__init__(parent)
        self.canvas = tk.Canvas(self, highlightthickness=0, bd=0, bg=ttk.Style().lookup('TFrame', 'background') or '#dcdad5')
        self.vbar = ttk.Scrollbar(self, orient='vertical', command=self.canvas.yview)
        self.hbar = ttk.Scrollbar(self, orient='horizontal', command=self.canvas.xview)
        self.canvas.configure(yscrollcommand=self.vbar.set, xscrollcommand=self.hbar.set)
        self.canvas.grid(row=0, column=0, sticky='nsew')
        self.columnconfigure(0, weight=1)
        self.rowconfigure(0, weight=1)
        self.body = ttk.Frame(self.canvas, padding=padding)
        self.item = self.canvas.create_window(0, 0, anchor='nw', window=self.body)
        self.bind('<Configure>', self._fit)
        self.body.bind('<Configure>', self._fit)

    def _fit(self, _=None):
        w, h = self.winfo_width(), self.winfo_height()
        need_w, need_h = self.body.winfo_reqwidth(), self.body.winfo_reqheight()
        self.canvas.configure(width=need_w, height=need_h)       # what the window asks for at the first start
        if w <= 1 or h <= 1:
            return                                               # not on the screen yet
        bar = self.vbar.winfo_reqwidth()
        v = need_h > h
        x = need_w > w - (bar if v else 0)
        v = need_h > h - (bar if x else 0)
        x = need_w > w - (bar if v else 0)
        for on, sb, row, col, sticky in ((v, self.vbar, 0, 1, 'ns'), (x, self.hbar, 1, 0, 'we')):
            if on:
                sb.grid(row=row, column=col, sticky=sticky)
            else:
                sb.grid_remove()
        w, h = max(need_w, w - (bar if v else 0)), max(need_h, h - (bar if x else 0))
        self.canvas.itemconfigure(self.item, width=w, height=h)
        self.canvas.configure(scrollregion=(0, 0, w, h))

    def bind_wheel(self, w=None):
        """call when the tab is complete: the wheel scrolls the tab over every widget (it must not change a value in
        passing), but first a list or text that has more lines itself"""
        w = w or self
        for seq in self.WHEEL:
            w.bind(seq, lambda e, w=w: self._wheel(e, w))
        for child in w.winfo_children():
            self.bind_wheel(child)

    def _wheel(self, e, w):
        up = e.num == 4 or e.delta > 0
        across = bool(e.state & 1) and e.num not in (4, 5)
        if not across and isinstance(w, (tk.Text, ttk.Treeview)) and w.yview() != (0.0, 1.0):
            return None                                          # its own scrolling
        bar = self.hbar if across else self.vbar
        if bar.winfo_ismapped():
            (self.canvas.xview_scroll if across else self.canvas.yview_scroll)(-3 if up else 3, 'units')
        return 'break'


def scrolled_text(parent, **options):
    """a text that fills parent, with a scroll bar"""
    t = tk.Text(parent, **options)
    sb = ttk.Scrollbar(parent, orient='vertical', command=t.yview)
    t.configure(yscrollcommand=sb.set)
    sb.pack(side='right', fill='y')
    t.pack(side='left', fill='both', expand=True)
    return t


def replace_text(t, text, follow=False):
    """new contents; the place scrolled to stays (follow: the end, if that was in sight)"""
    top, bottom = t.yview()
    t.delete('1.0', 'end')
    t.insert('1.0', text)
    if follow and bottom >= 1.0:
        t.see('end')
    else:
        t.yview_moveto(top)


class App:
    def __init__(self, root, args):
        self.root = root
        self.args = args
        self.lut = build_lut()
        self.lut_dark = build_lut(PALETTE_DARK)
        self.machine = None
        self.thread = None
        self.lcd_version = -1
        self.pressed = set()
        self.slider_labels = {}
        self.slider_defaults = {}
        self.now_labels = {}
        self._save_job = None
        self.settings_file = args.settings
        self.settings = load_settings(self.settings_file)
        self.rs485 = rs485client.Rs485Client(lambda: self.machine,
                                             log=lambda s: self.machine.log(s) if self.machine else None)
        s = self.settings
        # command line > settings.json > defaults
        self.firmware = os.path.abspath(args.image) if args.image else s.get('firmware') or DEFAULT_IMAGE
        # recently loaded firmware images, newest first (settings.json "recent_firmware")
        self.recent_fw = [os.path.normpath(x) for x in s.get('recent_firmware', []) if isinstance(x, str)]
        self._remember_firmware(self.firmware)
        args.eeprom = args.eeprom or s.get('eeprom') or os.path.join(HERE, 'eeprom.bin')
        args.sd = args.sd or s.get('sd_image') or os.path.join(HERE, 'sdcard.img')
        if args.speed is None:
            args.speed = float(s.get('speed', 1.0))
        root.configure(bg='#2b2b2b')
        if s.get('geometry'):
            try:
                root.geometry(s['geometry'])
            except tk.TclError:
                pass
        self._build()
        root.update_idletasks()
        d = s.get('divider')
        self.set_divider(d if isinstance(d, int) and 300 <= d <= 5000 else None)
        self._apply_settings_to_widgets()
        self._update_title()
        self.start_machine()
        self.root.after(50, self.refresh_lcd)
        self.root.after(300, self.refresh_status)
        self.root.after(100, self.rs485_tick)
        root.protocol('WM_DELETE_WINDOW', self.on_close)

    # ------------------------------------------------------------------ layout
    def _build(self):
        root = self.root
        # the divider can be dragged (double click: back to its place); a resized window changes the right side only
        self.panes = tk.PanedWindow(root, orient='horizontal', bg='#2b2b2b', bd=0, sashwidth=8, sashcursor='sb_h_double_arrow')
        self.panes.pack(fill='both', expand=True, padx=8, pady=8)
        left = self.left = tk.Frame(self.panes, bg='#d9d9d4', bd=2, relief='ridge', padx=14, pady=12)
        right = tk.Frame(self.panes, bg='#2b2b2b')
        self.panes.add(left, minsize=300, stretch='never')
        self.panes.add(right, minsize=200, stretch='always')
        self.panes.bind('<ButtonRelease-1>', lambda e: self.save_settings_soon())
        self.panes.bind('<Double-Button-1>', lambda e: self.set_divider())
        left.bind('<Configure>', self._wrap_fw_label)

        tk.Label(left, text='SOFAR  ME 3000SP', font=('Segoe UI', 13, 'bold'), bg='#d9d9d4',
                 fg='#1d3c6e').grid(row=0, column=0, columnspan=2, sticky='w')
        panel = tk.Frame(left, bg='#d9d9d4')
        panel.grid(row=1, column=0, columnspan=2, pady=6)

        # LEDs column
        ledf = tk.Frame(panel, bg='#d9d9d4')
        ledf.grid(row=0, column=0, padx=(0, 10), sticky='n')
        self.led_items = {}
        for i, (name, label, color) in enumerate((('CHARGE', 'Charge\nP0.8', '#3ad13a'),
                                                   ('DISCHARGE', 'Discharge\nP0.22', '#3ad13a'),
                                                   ('FAULT', 'Fault\nP0.9', '#ff3030'))):
            c = tk.Canvas(ledf, width=26, height=26, bg='#d9d9d4', highlightthickness=0)
            c.grid(row=i * 2, column=0, pady=(14 if i == 0 else 22, 0))
            item = c.create_oval(4, 4, 22, 22, fill='#555', outline='#333', width=2)
            tk.Label(ledf, text=label, bg='#d9d9d4', font=('Segoe UI', 8)).grid(row=i * 2 + 1, column=0)
            self.led_items[name] = (c, item, color)

        # LCD
        bezel = tk.Frame(panel, bg='#222', padx=8, pady=8)
        bezel.grid(row=0, column=1)
        self.canvas = tk.Canvas(bezel, width=240 * SCALE, height=160 * SCALE, bg='#%02x%02x%02x' % LCD_OFF,
                                highlightthickness=0)
        self.canvas.pack()
        self.img = None
        self.img_item = self.canvas.create_image(0, 0, anchor='nw')

        # buttons
        btnf = tk.Frame(panel, bg='#d9d9d4')
        btnf.grid(row=0, column=2, padx=(12, 0))
        for i, (key, text, pin) in enumerate((('back', 'ESC\n(Back)', 'P0.25'), ('up', '▲\n(Up)', 'P0.26'),
                                              ('down', '▼\n(Down)', 'P0.23'), ('ok', 'ENTER\n(OK)', 'P0.24'))):
            b = tk.Button(btnf, text=text, width=8, height=3, font=('Segoe UI', 9, 'bold'),
                          bg='#eeeeea', activebackground='#bbbbb5', relief='raised', bd=3)
            b.grid(row=i * 2, column=0, pady=(6, 0))
            tk.Label(btnf, text=pin, bg='#d9d9d4', font=('Segoe UI', 7)).grid(row=i * 2 + 1, column=0)
            b.bind('<ButtonPress-1>', lambda e, k=key: self.key(k, True))
            b.bind('<ButtonRelease-1>', lambda e, k=key: self.key(k, False))
        tk.Label(left, text='Keyboard: arrows = Up/Down, Enter = OK, Esc/Backspace = Back '
                            '(Esc+Enter together = next language)',
                 bg='#d9d9d4', font=('Segoe UI', 8)).grid(row=2, column=0, columnspan=2, sticky='w')
        self.pwd_label = tk.Label(left, text='', bg='#d9d9d4', fg='#1d3c6e', font=('Segoe UI', 9, 'bold'))
        self.pwd_label.grid(row=5, column=0, columnspan=2, sticky='w', pady=(4, 0))
        self._tooltip(self.pwd_label,
                      'Menu passwords, read live from the firmware RAM:\n'
                      '  user   g_userPassword (EEPROM 0x23, default 0001, changeable in the menu)\n'
                      '  level 2 g_password2 and level 3 g_password3 (fixed, set at start-up)\n'
                      'Menu_PasswordCheck compares the 4 digits with level 3, 2, then user and\n'
                      'sets g_accessLevel (what each level unlocks is not fully mapped yet).\n'
                      'Entering: digits start blank (*); Up sets 0, 1, 2...; OK moves to the next\n'
                      'digit (only once the digit is set). 0001 = Up OK Up OK Up OK Up Up OK.')

        fw = tk.Frame(left, bg='#d9d9d4')
        fw.grid(row=4, column=0, columnspan=2, sticky='we', pady=(6, 0))
        self.load_btn = ttk.Button(fw, text='Load firmware...', command=self.choose_firmware)
        self.load_btn.pack(side='left', padx=2)
        self.recent_btn = ttk.Menubutton(fw, text='Recent ▾')
        self.recent_menu = tk.Menu(self.recent_btn, tearoff=0)
        self.recent_btn['menu'] = self.recent_menu
        self.recent_btn.pack(side='left', padx=2)
        self._fill_recent_menu()
        self.fw_label = tk.Label(fw, text='', bg='#d9d9d4', font=('Segoe UI', 8), anchor='w', justify='left')
        self.fw_label.pack(side='left', padx=6, fill='x')

        ctl = tk.Frame(left, bg='#d9d9d4')
        ctl.grid(row=3, column=0, columnspan=2, sticky='w', pady=(8, 0))
        ttk.Button(ctl, text='Reset board', command=self.restart).pack(side='left', padx=2)
        ttk.Button(ctl, text='Factory reset (erase EEPROM)', command=self.factory_reset).pack(side='left', padx=2)
        ttk.Button(ctl, text='Screenshot', command=self.screenshot).pack(side='left', padx=2)
        tk.Label(ctl, text='Speed', bg='#d9d9d4').pack(side='left', padx=(12, 2))
        self.speed = tk.DoubleVar(value=self.args.speed)
        sp = ttk.Combobox(ctl, width=6, textvariable=self.speed, values=(0.5, 1.0, 2.0, 5.0, 10.0, 50.0))
        sp.pack(side='left')
        sp.bind('<<ComboboxSelected>>', lambda e: self.set_speed())
        sp.bind('<Return>', lambda e: self.set_speed())

        for seq, k in (('<KeyPress-Up>', 'up'), ('<KeyPress-Down>', 'down'), ('<KeyPress-Return>', 'ok'),
                       ('<KeyPress-Escape>', 'back'), ('<KeyPress-BackSpace>', 'back')):
            root.bind(seq, lambda e, k=k: self.key(k, True))
            root.bind(seq.replace('KeyPress', 'KeyRelease'), lambda e, k=k: self.key(k, False))

        # ---------------- right: simulation controls + live data
        style = ttk.Style()
        try:
            style.theme_use('clam')
        except tk.TclError:
            pass
        nb = ttk.Notebook(right)
        nb.pack(fill='both', expand=True)
        self.vars = {}
        live = ttk.Frame(nb, padding=8)
        logf = ttk.Frame(nb, padding=4)
        self.tabs = [ScrollTab(nb) for _ in range(5)]
        plant, batt, sdf, rsf, wff = (t.body for t in self.tabs)
        nb.add(live, text='Live data')
        for t, text in zip(self.tabs, ('DSP / plant', 'Pylontech battery', 'SD card', 'RS485 client', 'Wi-Fi module')):
            nb.add(t, text=text)
        nb.add(logf, text='Log')
        self._build_sd_tab(sdf)
        self._build_rs485_tab(rsf)
        self._build_wifi_tab(wff)

        r = 0
        r = self._slider(plant, r, 'pv', 'PV power (W)', 0, 6000, 3000, self.apply_plant)
        r = self._slider(plant, r, 'load', 'House load (W)', 0, 8000, 800, self.apply_plant)
        r = self._slider(plant, r, 'gridv', 'Grid voltage (V)', 180, 270, 230, self.apply_plant)
        r = self._slider(plant, r, 'gridf', 'Grid frequency (Hz x10)', 450, 550, 500, self.apply_plant)
        r = self._slider(plant, r, 'tinv', 'Inverter temp (C)', -10, 90, 35, self.apply_plant)
        ttk.Label(plant, text='Running state').grid(row=r, column=0, sticky='w')
        self.state_var = tk.StringVar(value='auto')
        cb = ttk.Combobox(plant, textvariable=self.state_var, width=22,
                          values=['auto'] + ['%d %s' % kv for kv in STATES.items()])
        cb.grid(row=r, column=1, sticky='w')
        cb.bind('<<ComboboxSelected>>', lambda e: self.apply_plant())
        r += 1
        ttk.Label(plant, text='Fault word 1 (hex)').grid(row=r, column=0, sticky='w')
        self.fault_var = tk.StringVar(value='0')
        e = ttk.Entry(plant, textvariable=self.fault_var, width=8)
        e.grid(row=r, column=1, sticky='w')
        e.bind('<Return>', lambda ev: self.apply_plant())
        r += 1
        self.dsp_online = tk.BooleanVar(value=True)
        ttk.Checkbutton(plant, text='DSP answers on the internal link (UART1)', variable=self.dsp_online,
                        command=self.apply_plant).grid(row=r, column=0, columnspan=3, sticky='w')
        r += 1
        self.grid_protect = tk.BooleanVar(value=True)
        ttk.Checkbutton(plant, text='DSP grid protection (trip > 264.5 V / < 184 V / > 51.5 Hz / < 47.5 Hz, '
                        '60 s reconnect)', variable=self.grid_protect,
                        command=self.apply_plant).grid(row=r, column=0, columnspan=3, sticky='w')
        r += 1
        self.dsp_flag39 = tk.BooleanVar(value=False)
        ttk.Checkbutton(plant, text='DSP parameter 0x39 bit 7 (home screen "*", wakes the menu task)',
                        variable=self.dsp_flag39, command=self.apply_plant).grid(row=r, column=0, columnspan=3, sticky='w')

        self._build_batt_tab(batt)

        for frame, kind in ((plant, 'plant'), (batt, 'batt')):
            lab = ttk.Label(frame, text='', font=('Consolas', 9), justify='left')
            lab.grid(row=frame.grid_size()[1], column=0, columnspan=3, sticky='w', pady=(10, 0))
            self.now_labels[kind] = lab
        for frame, kind in ((plant, 'plant'), (batt, 'batt'), (sdf, 'sd'), (rsf, 'rs485')):
            ttk.Button(frame, text='Restore defaults', command=lambda k=kind: self.restore_defaults(k)).grid(
                row=frame.grid_size()[1], column=0, sticky='w', pady=(10, 0))

        for t in self.tabs:
            t.bind_wheel()

        self.live_text = scrolled_text(live, width=58, height=30, font=('Consolas', 9), bg='#111', fg='#c8f0c8',
                                       relief='flat')
        self.log_text = scrolled_text(logf, width=58, height=30, font=('Consolas', 8), bg='#111', fg='#ddd',
                                      relief='flat')
        self.log_seen = 0

    def set_divider(self, x=None):
        """the width of the left side; None: what the display, the keys and the buttons need"""
        if x is None:
            x = max(w.winfo_reqwidth() for w in self.left.winfo_children() if w is not self.fw_label.master) + 32
        self.panes.paneconfigure(self.left, width=int(x))
        self.save_settings_soon()

    def _wrap_fw_label(self, e):
        """the file name and the note next to "Load firmware...": in the width that is left"""
        self.fw_label.config(wraplength=max(150, e.width - self.recent_btn.winfo_reqwidth() - self.load_btn.winfo_reqwidth() - 60))

    # ------------------------------------------------------------------ RS485 client
    WIFI_MODES = ('off', 'normal mode (polls the inverter)', 'starts in command mode')

    def _build_wifi_tab(self, f):
        f.columnconfigure(1, weight=1)
        ttk.Label(f, wraplength=560, justify='left', text=(
            'Simulates the Wi-Fi module on UART0: built in on older ME3000SP units, a plug-in stick '
            'on newer ones. In its normal mode it reads registers 0x200.. every 5 s, as the logger '
            'does for the portal (Wi-Fi logo on the home screen). It answers the AT commands of the '
            "Community Edition's Wi-Fi Module screen (+++ / a, AT+..., AT+ENTM) with invented "
            'values. "Starts in command mode" is the case seen on an inverter: the module does not '
            'poll until AT+ENTM.')).grid(row=0, column=0, columnspan=3, sticky='w')
        ttk.Label(f, text='Module').grid(row=1, column=0, sticky='w', pady=(8, 2))
        self.wifi_var = tk.StringVar(value=self.WIFI_MODES[1])
        cb = ttk.Combobox(f, textvariable=self.wifi_var, values=self.WIFI_MODES, state='readonly', width=32)
        cb.grid(row=1, column=1, sticky='w', pady=(8, 2))
        cb.bind('<<ComboboxSelected>>', lambda e: self.apply_wifi())
        ttk.Button(f, text='Restart the module', command=self.wifi_power_cycle).grid(row=2, column=1, sticky='w')
        self.wifi_state = ttk.Label(f, text='', justify='left', wraplength=560)
        self.wifi_state.grid(row=3, column=0, columnspan=3, sticky='w', pady=(8, 0))

    def _wifi_mode(self):
        i = self.WIFI_MODES.index(self.wifi_var.get()) if self.wifi_var.get() in self.WIFI_MODES else 1
        return (None, 'pass', 'cmd')[i]

    def apply_wifi(self):
        m = self.machine
        if m:
            mode = self._wifi_mode()
            m.cmd_queue.append(lambda: m.set_wifi(mode))
        self.save_settings_soon()

    def wifi_power_cycle(self):
        m = self.machine
        if m:
            m.cmd_queue.append(lambda: m.wifi and m.wifi.power_cycle())

    def wifi_refresh(self):
        m = self.machine
        w = m.wifi if m else None
        if w is None:
            self.wifi_state.config(text='No module on UART0.')
        else:
            s = w.stats
            self.wifi_state.config(text=(
                'Mode: %s   polls %d, answered %d (%d bad)   command mode entered %d, AT+ENTM %d\n'
                'Last commands: %s' % ('normal (pass-through)' if w.mode == 'pass' else 'command',
                                       s['polls'], s['replies'], s['bad_replies'], s['enter_cmd'], s['entm'],
                                       ' '.join(list(w.at_log)[-10:]) or '-')))

    def _build_rs485_tab(self, f):
        f.columnconfigure(1, weight=1)
        ttk.Label(f, wraplength=560, justify='left', text=(
            'Simulates a client connected to the RS485 port (Modbus, UART3) that reads the inverter '
            'and controls it remotely, for example Sofar2mqtt. It reads registers 0x200..0x255 every '
            '5 s, sends the heartbeat (function 0x49) every 9 s and the Passive-mode commands '
            '(function 0x42). The commands work when the work mode is "Passive" (set it in the '
            'menu) and Meter Control is off (else the port is a master that polls an energy meter).')
                  ).grid(row=0, column=0, columnspan=4, sticky='w')
        top = ttk.Frame(f)
        top.grid(row=1, column=0, columnspan=4, sticky='w', pady=(8, 2))
        self.rs_btn = ttk.Button(top, text='Connect', width=12, command=self.rs485_toggle)
        self.rs_btn.pack(side='left')
        ttk.Label(top, text='  Modbus address').pack(side='left')
        self.rs_addr = tk.StringVar(value='1')
        ttk.Spinbox(top, from_=1, to=247, width=5, textvariable=self.rs_addr,
                    command=self.save_settings_soon).pack(side='left', padx=4)
        self.rs_hb = tk.BooleanVar(value=True)
        ttk.Checkbutton(top, text='Heartbeat every 9 s', variable=self.rs_hb,
                        command=self.rs485_options).pack(side='left', padx=(10, 0))
        self._tooltip(top, 'Without the heartbeat (and without other requests) the inverter leaves the\n'
                           'remote command after its remote timeout (Passive command 0x104, default 60 s)\n'
                           'and goes to standby. Reading the registers counts as a request as well.')
        self.rs_state = ttk.Label(f, text='disconnected')
        self.rs_state.grid(row=2, column=0, columnspan=4, sticky='w')

        ttk.Separator(f).grid(row=3, column=0, columnspan=4, sticky='we', pady=6)
        ttk.Label(f, text='Readings', font=('Segoe UI', 9, 'bold')).grid(row=4, column=0, sticky='w')
        rd = ttk.Frame(f)
        rd.grid(row=5, column=0, columnspan=4, sticky='w')
        self.rs_vals = []
        for i, (name, _) in enumerate(self.rs485.readings()):
            ttk.Label(rd, text=name).grid(row=i, column=0, sticky='w', padx=(0, 12))
            v = ttk.Label(rd, text='-', font=('Consolas', 9))
            v.grid(row=i, column=1, sticky='w')
            self.rs_vals.append(v)

        ttk.Separator(f).grid(row=6, column=0, columnspan=4, sticky='we', pady=6)
        ttk.Label(f, text='Remote control (Passive mode)', font=('Segoe UI', 9, 'bold')).grid(
            row=7, column=0, sticky='w')
        cf = ttk.Frame(f)
        cf.grid(row=8, column=0, columnspan=4, sticky='w', pady=2)
        self.rs_chg_w = tk.StringVar(value='1000')
        self.rs_dis_w = tk.StringVar(value='1000')
        ttk.Button(cf, text='Standby', command=lambda: self.rs485_cmd(rs485client.CMD_STANDBY)).grid(
            row=0, column=0, padx=2, sticky='w')
        ttk.Button(cf, text='Auto', command=lambda: self.rs485_cmd(rs485client.CMD_AUTO)).grid(
            row=0, column=1, padx=2, sticky='w')
        ttk.Button(cf, text='Charge', command=lambda: self.rs485_cmd(rs485client.CMD_CHARGE, self.rs_chg_w)).grid(
            row=1, column=0, padx=2, pady=2, sticky='w')
        ttk.Spinbox(cf, from_=0, to=3000, increment=100, width=6, textvariable=self.rs_chg_w,
                    command=self.save_settings_soon).grid(row=1, column=1, sticky='w')
        ttk.Label(cf, text='W').grid(row=1, column=2, sticky='w')
        ttk.Button(cf, text='Discharge', command=lambda: self.rs485_cmd(rs485client.CMD_DISCHARGE, self.rs_dis_w)).grid(
            row=2, column=0, padx=2, sticky='w')
        ttk.Spinbox(cf, from_=0, to=3000, increment=100, width=6, textvariable=self.rs_dis_w,
                    command=self.save_settings_soon).grid(row=2, column=1, sticky='w')
        ttk.Label(cf, text='W   (0..3000; more is sent as 3000)').grid(row=2, column=2, sticky='w')
        self.rs_result = ttk.Label(f, text='Last command: -', font=('Consolas', 9))
        self.rs_result.grid(row=9, column=0, columnspan=4, sticky='w', pady=(4, 0))

        ttk.Separator(f).grid(row=10, column=0, columnspan=4, sticky='we', pady=6)
        ttk.Label(f, text='Pylontech modules (registers 0x1300.., Community Edition)',
                  font=('Segoe UI', 9, 'bold')).grid(row=11, column=0, columnspan=4, sticky='w')
        mf = ttk.Frame(f)
        mf.grid(row=12, column=0, columnspan=4, sticky='w', pady=2)
        ttk.Button(mf, text='Read modules', command=lambda: self.rs485_modules(False)).pack(side='left', padx=2)
        ttk.Button(mf, text='... with serial numbers', command=lambda: self.rs485_modules(True)).pack(side='left', padx=2)
        self._tooltip(mf, 'Writes 1 (or 2) to 0x1300, reads the state 0x1301 every second until the\n'
                          'read has finished, then 0x1300..0x1307, the modules from 0x1500 (16 registers\n'
                          'each) and the serial numbers from 0x1700. The inverter sends one CAN request\n'
                          '0x4000000 for it, at least 10 s after the last one.')
        self.rs_mod_state = ttk.Label(f, text='Modules: -', font=('Consolas', 9))
        self.rs_mod_state.grid(row=13, column=0, columnspan=4, sticky='w')
        self.rs_mods = tk.Text(f, width=70, height=5, font=('Consolas', 8), relief='flat', wrap='none')
        self.rs_mods.grid(row=14, column=0, columnspan=4, sticky='we')
        self.rs_mods_seen = None

        ttk.Separator(f).grid(row=15, column=0, columnspan=4, sticky='we', pady=6)
        ttk.Label(f, text='Frames (emulated seconds)', font=('Segoe UI', 9, 'bold')).grid(
            row=16, column=0, sticky='w')
        self.rs_frames = tk.Text(f, width=70, height=8, font=('Consolas', 8), bg='#111', fg='#ddd',
                                 relief='flat')
        self.rs_frames.grid(row=17, column=0, columnspan=4, sticky='nsew')
        f.rowconfigure(17, weight=1)
        self.rs_frames_seen = None

    def rs485_options(self):
        self.rs485.heartbeat = self.rs_hb.get()
        self.save_settings_soon()

    def rs485_toggle(self):
        c = self.rs485
        if c.connected:
            c.disconnect()
        else:
            try:
                c.addr = max(1, min(247, int(self.rs_addr.get())))
            except ValueError:
                c.addr = 1
            c.heartbeat = self.rs_hb.get()
            c.connect()
        self.rs_btn.config(text='Disconnect' if c.connected else 'Connect')
        self.rs485_show()

    def rs485_cmd(self, cmd, var=None):
        c = self.rs485
        if not c.connected:
            self.rs485_toggle()
        w = 0
        if var is not None:
            try:
                w = max(0, int(var.get()))
            except ValueError:
                w = 0
        c.command(cmd, w)
        self.rs_result.config(text='Last command: %s %s ... waiting for the answer' % (
            rs485client.COMMANDS[cmd], w if var is not None else ''))

    def rs485_modules(self, serials):
        self.rs485.read_modules(serials)
        self.rs_btn.config(text='Disconnect')
        self.rs485_show()

    def rs485_tick(self):
        try:
            self.rs485.tick()
            self._rs485_n = getattr(self, '_rs485_n', 0) + 1
            if self._rs485_n % 5 == 0:
                self.rs485_show()
        finally:
            self.root.after(100, self.rs485_tick)

    def rs485_show(self):
        c = self.rs485
        m = self.machine
        if c.connected:
            age = ''
            if c.regs_time is not None and m:
                age = ', registers %.0f s old' % (m.cpu.cycles / CCLK - c.regs_time)
            hb = ''
            if c.last_heartbeat:
                hb = ', heartbeat: ' + rs485client.result_text(*c.last_heartbeat)
            state = 'connected: %d answers, %d failed%s%s' % (c.ok, c.failed, age, hb)
            if c.last_error:
                state += '\nlast error: ' + c.last_error
        else:
            state = 'disconnected'
        self.rs_state.config(text=state)
        for lab, (_, v) in zip(self.rs_vals, c.readings()):
            lab.config(text=v)
        if c.last_cmd:
            cmd, param, res, t = c.last_cmd
            txt = '%s %s -> %s' % (rs485client.COMMANDS.get(cmd, hex(cmd)),
                                   param if cmd in (rs485client.CMD_CHARGE, rs485client.CMD_DISCHARGE) else '',
                                   rs485client.result_text(*res) if res else 'no answer')
            self.rs_result.config(text='Last command: ' + txt)
        self.rs_mod_state.config(text='Modules: ' + (c.mod_status or '-'))
        rows = c.module_rows()
        if rows != self.rs_mods_seen:
            self.rs_mods_seen = rows
            self.rs_mods.delete('1.0', 'end')
            self.rs_mods.insert('end', '\n'.join(rows))
            self.rs_mods.config(width=max([70] + [len(x) for x in rows]), height=max(5, len(rows)))    # all of it; the tab scrolls
        frames = list(c.frames)
        key = (len(frames), frames[-1] if frames else None)
        if key != self.rs_frames_seen:
            self.rs_frames_seen = key
            self.rs_frames.delete('1.0', 'end')
            self.rs_frames.insert('end', '\n'.join('%8.1f %s %s' % x for x in frames[-60:]))
            self.rs_frames.see('end')

    # ------------------------------------------------------------------ SD card
    def _build_sd_tab(self, f):
        self.sd_path = tk.StringVar(value=self.args.sd)
        self.sd_in = tk.BooleanVar(value=not self.args.no_sd)
        ttk.Label(f, text='Card image').grid(row=0, column=0, sticky='w')
        ttk.Entry(f, textvariable=self.sd_path, width=46).grid(row=0, column=1, columnspan=2, sticky='we')
        ttk.Button(f, text='Browse...', command=self.sd_browse).grid(row=0, column=3, padx=2)
        self.sd_btn = ttk.Button(f, text='Eject card', command=self.sd_toggle, width=16)
        self.sd_btn.grid(row=1, column=0, pady=6, sticky='w')
        self.sd_state = ttk.Label(f, text='')
        self.sd_state.grid(row=1, column=1, columnspan=3, sticky='w')
        ttk.Label(f, text='Card behaviour').grid(row=2, column=0, sticky='w')
        self.sd_fault = tk.StringVar(value='ok')
        cb = ttk.Combobox(f, textvariable=self.sd_fault, width=60, state='readonly',
                          values=['%s - %s' % kv for kv in FAULTS.items()])
        cb.set('ok - %s' % FAULTS['ok'])
        cb.grid(row=2, column=1, columnspan=3, sticky='w')
        cb.bind('<<ComboboxSelected>>', lambda e: self.sd_apply_fault())
        ttk.Label(f, text='Boot loader').grid(row=3, column=0, sticky='w')
        self.boot_var = tk.StringVar(value='unknown')
        cb = ttk.Combobox(f, textvariable=self.boot_var, width=34, state='readonly', values=list(BOOT_LOADERS))
        cb.grid(row=3, column=1, sticky='w')
        cb.bind('<<ComboboxSelected>>', lambda e: self.apply_boot())
        ttk.Label(f, text='(a change restarts the board)').grid(row=3, column=2, columnspan=2, sticky='w')
        ttk.Label(f, text='Update card').grid(row=4, column=0, sticky='w')
        uf = ttk.Frame(f)
        uf.grid(row=4, column=1, columnspan=3, sticky='w', pady=4)
        for i, kind in enumerate(UPDATE_CARDS):
            ttk.Button(uf, text=kind, width=18, command=lambda k=kind: self.sd_update_card(k)).grid(
                row=i // 3, column=i % 3, padx=2, pady=1)
        ttk.Separator(f).grid(row=5, column=0, columnspan=4, sticky='we', pady=8)
        ttk.Label(f, text='Damage the image\n(card is ejected first)').grid(row=6, column=0, sticky='w')
        self.sd_corr = tk.StringVar()
        cc = ttk.Combobox(f, textvariable=self.sd_corr, width=60, state='readonly',
                          values=['%s - %s' % kv for kv in CORRUPTIONS.items()])
        cc.grid(row=6, column=1, columnspan=3, sticky='w')
        bf = ttk.Frame(f)
        bf.grid(row=7, column=0, columnspan=4, sticky='w', pady=4)
        ttk.Button(bf, text='Apply damage', command=self.sd_corrupt).pack(side='left', padx=2)
        ttk.Button(bf, text='New blank card (FAT16 64 MB)', command=self.sd_new).pack(side='left', padx=2)
        ttk.Button(bf, text='List files', command=self.sd_list).pack(side='left', padx=2)
        ttk.Button(bf, text='Export files...', command=self.sd_export).pack(side='left', padx=2)
        self.sd_text = tk.Text(f, width=70, height=18, font=('Consolas', 9), bg='#111', fg='#ddd', relief='flat')
        self.sd_text.grid(row=8, column=0, columnspan=4, sticky='nsew', pady=(6, 0))
        f.rowconfigure(8, weight=1)
        f.columnconfigure(1, weight=1)

    def _sd_cmd(self, fn):
        """run fn() in the emulation thread and wait for it"""
        done = threading.Event()
        m = self.machine

        def job():
            try:
                fn(m)
            finally:
                done.set()
        m.cmd_queue.append(job)
        done.wait(5)

    def sd_toggle(self):
        m = self.machine
        if m.sd.inserted:
            self._sd_cmd(lambda m: m.sd.eject())
            self.sd_in.set(False)
        else:
            path = self.sd_path.get()
            try:
                self._sd_cmd(lambda m: m.sd.insert(path))
                self.sd_in.set(True)
            except Exception as e:
                self.sd_message('insert failed: %s' % e)
        self.save_settings_soon()

    def sd_apply_fault(self):
        mode = self.sd_fault.get().split(' - ')[0]
        self.machine.sd.fault = mode
        self.save_settings_soon()

    def sd_browse(self):
        from tkinter import filedialog
        p = filedialog.askopenfilename(title='SD card image', initialdir=HERE,
                                       filetypes=[('Disk images', '*.img *.bin *.dd'), ('All files', '*.*')])
        if p:
            if self.machine.sd.inserted:
                self._sd_cmd(lambda m: m.sd.eject())
            self.sd_path.set(os.path.normpath(p))
            self.save_settings_soon()

    def sd_message(self, s):
        self.sd_text.delete('1.0', 'end')
        self.sd_text.insert('1.0', s)

    def _sd_offline(self):
        if self.machine.sd.inserted:
            self._sd_cmd(lambda m: m.sd.eject())
            self.sd_in.set(False)

    def sd_corrupt(self):
        mode = self.sd_corr.get().split(' - ')[0]
        if not mode:
            return
        self._sd_offline()
        try:
            corrupt_image(self.sd_path.get(), mode)
            self.sd_message('applied "%s" to %s\nInsert the card again to let the inverter see it.' % (
                mode, self.sd_path.get()))
        except Exception as e:
            self.sd_message('could not apply %s: %s' % (mode, e))

    def sd_new(self):
        self._sd_offline()
        p = self.sd_path.get()
        if os.path.exists(p):
            os.remove(p)
        make_fat16_image(p)
        self.sd_message('new formatted card: %s' % p)

    def apply_boot(self):
        crc = BOOT_LOADERS.get(self.boot_var.get())

        def job(m):
            m.set_boot(crc)
            m.reboot('boot loader changed')   # the firmware looks at the boot loader once per start
        self._sd_cmd(job)
        self.save_settings_soon()

    def sd_update_card(self, kind):
        """a card of its own (update_card.img) with the running image as the update"""
        image = self.machine.image
        have_hex, have_bin = UPDATE_CARDS[kind]
        files = {}
        if have_hex is not None:
            files['ARM.hex'] = arm_hex(image) if have_hex else b''
        if have_bin is not None:
            files['ARM.bin'] = image if have_bin else b''
        self._sd_offline()
        p = os.path.join(HERE, 'update_card.img')
        try:
            make_update_card(p, files or {'README.txt': b'no firmware here'})
            self.sd_path.set(p)
            self._sd_cmd(lambda m: m.sd.insert(p))
            self.sd_in.set(True)
        except Exception as e:
            self.sd_message('could not make the card: %s' % e)
            return
        self.save_settings_soon()
        self.sd_list()

    def sd_list(self):
        p = self.sd_path.get()
        try:
            v = FatVolume(p)
            lines = ['%s  (FAT%d, %d clusters)' % (p, v.type, v.clusters)]
            for name, e in v.walk():
                lines.append('%-48s %s' % (name + ('/' if e['dir'] else ''), '' if e['dir'] else e['size']))
            v.close()
            self.sd_message('\n'.join(lines))
        except Exception as e:
            self.sd_message('cannot read the file system: %s' % e)

    def sd_export(self):
        from tkinter import filedialog
        d = filedialog.askdirectory(title='Export the card files to', initialdir=HERE)
        if not d:
            return
        try:
            v = FatVolume(self.sd_path.get())
            n = 0
            for name, e in v.walk():
                dst = os.path.join(d, *name.strip('/').split('/'))
                if e['dir']:
                    os.makedirs(dst, exist_ok=True)
                else:
                    os.makedirs(os.path.dirname(dst), exist_ok=True)
                    with open(dst, 'wb') as f:
                        f.write(v.read_file(e))
                    n += 1
            v.close()
            self.sd_message('exported %d files to %s' % (n, d))
        except Exception as e:
            self.sd_message('export failed: %s' % e)

    def _slider(self, parent, r, name, label, lo, hi, val, cmd):
        ttk.Label(parent, text=label).grid(row=r, column=0, sticky='w')
        v = tk.DoubleVar(value=val)
        self.vars[name] = v
        self.slider_defaults[name] = val
        lab = ttk.Label(parent, text=str(val), width=6)
        self.slider_labels[name] = lab
        s = ttk.Scale(parent, from_=lo, to=hi, variable=v, length=220,
                      command=lambda x, l=lab, vv=v: (l.config(text='%d' % vv.get()), cmd()))
        s.grid(row=r, column=1, sticky='we', padx=4)
        lab.grid(row=r, column=2, sticky='w')
        return r + 1

    # ------------------------------------------------------------------ settings (settings.json)
    BOOLS = ('dsp_online', 'grid_protect', 'dsp_flag39', 'b_online', 'b_can', 'b_485', 'sd_in',
             'rs_hb')
    STRS = ('state_var', 'fault_var', 'sd_fault', 'rs_addr', 'rs_chg_w', 'rs_dis_w', 'wifi_var', 'boot_var')     # the battery's firmware is in "stack"
    def _apply_settings_to_widgets(self):
        s = self.settings
        for name, val in s.get('sliders', {}).items():
            if name in self.vars:
                self.vars[name].set(val)
                self.slider_labels[name].config(text='%d' % val)
        for name in self.BOOLS:
            if name in s and name != 'sd_in':
                getattr(self, name).set(bool(s[name]))
        if 'sd_inserted' in s and not self.args.no_sd:
            self.sd_in.set(bool(s['sd_inserted']))
        for name in self.STRS:
            if name in s:
                getattr(self, name).set(s[name])
        self.b_kind.set(bms.stack_kind_from_settings(s))
        self.tables = {'pyl': bms.packs_from_settings(s), 'pace': pace.packs_from_settings(s)}
        st = s.get('stack') if isinstance(s.get('stack'), dict) else {}
        self.b_sleep.set(st.get('pace_sleep', True) is not False)
        self.pyl_485 = st.get('pyl_485', True) is not False
        self.kind_changed(initial=True)
        self.speed.set(self.args.speed)

    def collect_settings(self):
        s = {
            'firmware': self.firmware,
            'recent_firmware': list(self.recent_fw),
            'eeprom': self.args.eeprom,
            'sd_image': self.sd_path.get(),
            'sd_inserted': bool(self.machine.sd.inserted) if self.machine else self.sd_in.get(),
            'speed': float(self.machine.speed if self.machine else self.args.speed),
            'sliders': {k: int(v.get()) for k, v in self.vars.items()},
            'geometry': self.root.geometry(),
            'divider': self.panes.sash_coord(0)[0],
        }
        s['stack'] = bms.stack_settings(self.b_kind.get(), self.tables['pyl'])
        s['stack']['pace_packs'] = [p.to_dict() for p in self.tables['pace']]
        s['stack']['pace_sleep'] = bool(self.b_sleep.get())
        s['stack']['pyl_485'] = bool(self.b_485.get() if not self.is_pace() else self.pyl_485)
        for name in self.BOOLS:
            if name != 'sd_in':
                s[name] = bool(getattr(self, name).get())
        for name in self.STRS:
            s[name] = getattr(self, name).get()
        return s

    def save_settings(self):
        self._save_job = None
        try:
            data = self.collect_settings()
            tmp = self.settings_file + '.tmp'
            with open(tmp, 'w', encoding='utf-8') as f:
                json.dump(data, f, indent=2)
            os.replace(tmp, self.settings_file)
        except (OSError, tk.TclError) as e:
            if self.machine:
                self.machine.log('could not save settings: %s' % e)

    def save_settings_soon(self):
        if self._save_job is not None:
            self.root.after_cancel(self._save_job)
        self._save_job = self.root.after(1000, self.save_settings)

    # ------------------------------------------------------------------ firmware
    def _update_title(self, info=None):
        name = os.path.basename(self.firmware)
        parent = os.path.basename(os.path.dirname(os.path.dirname(self.firmware)))
        self.root.title('Sofar ME3000SP - firmware emulator - %s' % os.path.join(parent, name))
        if info is None:
            try:
                with open(self.firmware, 'rb') as f:
                    ok, info = check_image(f.read())
            except OSError as e:
                info = str(e)
        self.fw_label.config(text='%s\n%s' % (self.firmware, info))

    RECENT_MAX = 10

    def _remember_firmware(self, path):
        """Put path first in the recent list (no duplicates, at most RECENT_MAX entries)."""
        path = os.path.normpath(path)
        key = os.path.normcase(path)
        self.recent_fw = [path] + [x for x in self.recent_fw if os.path.normcase(x) != key]
        del self.recent_fw[self.RECENT_MAX:]

    def _fill_recent_menu(self):
        m = self.recent_menu
        m.delete(0, 'end')
        for path in self.recent_fw:
            parent = os.path.basename(os.path.dirname(path))
            label = '%s   (%s)' % (os.path.join(parent, os.path.basename(path)), path)
            m.add_command(label=label, command=lambda p=path: self.load_firmware(p),
                          state='normal' if os.path.exists(path) else 'disabled')
        if self.recent_fw:
            m.add_separator()
            m.add_command(label='Clear list', command=self._clear_recent)

    def _clear_recent(self):
        self.recent_fw = [self.firmware]
        self._fill_recent_menu()
        self.save_settings()

    def choose_firmware(self):
        from tkinter import filedialog
        start = os.path.dirname(self.firmware) if os.path.exists(self.firmware) else HERE
        p = filedialog.askopenfilename(title='ARM application image (linked at 0x18000)', initialdir=start,
                                       initialfile=os.path.basename(self.firmware),
                                       filetypes=[('Firmware images', '*.bin'), ('All files', '*.*')])
        if not p:
            return
        self.load_firmware(p)

    def load_firmware(self, p):
        from tkinter import messagebox
        try:
            with open(p, 'rb') as f:
                ok, info = check_image(f.read())
        except OSError as e:
            ok, info = False, str(e)
        if not ok:
            messagebox.showerror('Firmware', 'Not loadable:\n%s\n\n%s' % (p, info))
            return
        if not self._prepare_hooks(p):
            return
        with open(p, 'rb') as f:
            warn = version_warning(f.read())
        if warn and not messagebox.askokcancel('Firmware', '%s\n\n%s\n\nLoad it?' % (p, warn),
                                               icon='warning'):
            return
        self.firmware = os.path.normpath(p)
        self._remember_firmware(self.firmware)
        self._fill_recent_menu()
        self._update_title(info)
        self.save_settings()
        self.restart()

    def _prepare_hooks(self, p):
        """An image the emulator has no hooks for: offer to search them (stored next to the image as
        ARM.sym) or to run slowly. Returns False when the user cancels the load."""
        from tkinter import messagebox
        with open(p, 'rb') as f:
            data = f.read()
        if hook_source(p, data) is not None:
            return True
        ans = messagebox.askyesnocancel('Firmware', (
            '%s\n\nThis is not the V360 image and there are no emulator hooks for it yet.\n\n'
            'Without hooks it runs about 100 times slower than real time and the screen stays '
            'empty for minutes.\n\n'
            'Yes - search the hooks in this image now (a few seconds) and store them next to it '
            'as %s\n'
            'No - run it slowly, without hooks\n'
            'Cancel - do not load it') % (p, os.path.basename(hookfind.hook_file(p))))
        if ans is None:
            return False
        if ans:
            try:
                ok, text = hookfind.generate(p)
            except OSError as e:
                ok, text = False, str(e)
            if ok:
                messagebox.showinfo('Firmware', 'Hooks found:\n\n%s' % text)
            elif not messagebox.askokcancel('Firmware', (
                    'Not every hook was found; the image will run slowly or with parts missing '
                    '(EEPROM, clock, display).\n\n%s\n\nLoad it anyway?') % text):
                return False
        return True

    # ------------------------------------------------------------------ machine control
    def start_machine(self):
        try:
            m = Machine(self.firmware, self.args.eeprom, log=None, sd_image=self.sd_path.get(),
                        sd_inserted=self.sd_in.get())
        except (OSError, ValueError) as e:
            from tkinter import messagebox
            if os.path.normcase(os.path.abspath(self.firmware)) == os.path.normcase(DEFAULT_IMAGE):
                messagebox.showerror('Firmware', 'Cannot load %s:\n%s\n\nStart with: python gui.py --image FILE' % (
                    self.firmware, e))
                raise SystemExit(1)
            messagebox.showerror('Firmware', 'Cannot load %s:\n%s\n\nUsing the default image:\n%s' % (
                self.firmware, e, DEFAULT_IMAGE))
            self.firmware = DEFAULT_IMAGE
            self._update_title()
            m = Machine(self.firmware, self.args.eeprom, log=None, sd_image=self.sd_path.get(),
                        sd_inserted=self.sd_in.get())
        m.speed = float(self.speed.get())
        m.sd.fault = self.sd_fault.get().split(' - ')[0]
        m.set_boot(BOOT_LOADERS.get(self.boot_var.get()))
        self.machine = m
        m.keep_dsp(self.args.eeprom + '.dsp')     # before the thread starts
        m.set_wifi(self._wifi_mode())             # before the thread starts
        self.apply_plant()
        self.apply_batt()
        self.thread = threading.Thread(target=self._run, daemon=True)
        self.thread.start()

    def _run(self):
        try:
            self.machine.run_realtime()
        except Exception as e:      # CPU fault etc.
            self.machine.log('emulation stopped: %r' % e)

    def stop_machine(self):
        if self.machine:
            self.machine.running = False
            if self.thread:
                self.thread.join(timeout=3)
            self.machine.save()
            self.machine.sd.eject() if self.machine.sd.inserted else None

    def restart(self):
        self.save_settings()
        self.stop_machine()
        self.lcd_version = -1
        self.log_seen = 0
        self.log_text.delete('1.0', 'end')
        self.start_machine()

    def factory_reset(self):
        self.stop_machine()
        for p in (self.args.eeprom, self.args.eeprom + '.dsp'):
            if os.path.exists(p):
                os.remove(p)
        self.lcd_version = -1
        self.start_machine()

    def screenshot(self):
        path = os.path.join(HERE, 'screenshot_%s.png' % time.strftime('%Y%m%d_%H%M%S'))
        m = self.machine
        m.lcd.save_png(path, m.mem.read8(G['g_lcdColOffset']))
        m.log('screenshot saved: %s' % path)

    def set_speed(self):
        try:
            self.machine.speed = max(0.05, float(self.speed.get()))
            self.save_settings_soon()
        except (ValueError, tk.TclError):
            pass

    def key(self, k, down):
        if down:
            if k in self.pressed:
                return
            self.pressed.add(k)
        else:
            self.pressed.discard(k)
        m = self.machine
        m.cmd_queue.append(lambda: m.press(k, down))

    # what "Restore defaults" sets on each tab: sliders (their own defaults) and other variables
    TAB_DEFAULTS = {
        'plant': (('pv', 'load', 'gridv', 'gridf', 'tinv'),
                  {'state_var': 'auto', 'fault_var': '0', 'dsp_online': True, 'grid_protect': True,
                   'dsp_flag39': False}),
        # the battery type and the rows stay (models, count); "All normal" is applied to them (evens
        # out the SOC)
        'batt': (('chg', 'dis'),
                 {'b_online': True, 'b_can': True, 'b_485': True, 'b_sleep': True}),
        'sd': ((), {}),
        'rs485': ((), {'rs_addr': '1', 'rs_hb': True, 'rs_chg_w': '1000', 'rs_dis_w': '1000'}),
    }

    def restore_defaults(self, tab):
        sliders, others = self.TAB_DEFAULTS[tab]
        for name in sliders:
            val = self.slider_defaults[name]
            self.vars[name].set(val)
            self.slider_labels[name].config(text='%d' % val)
        for name, val in others.items():
            getattr(self, name).set(val)
        if tab == 'plant':
            self.apply_plant()
        elif tab == 'batt':
            self.b_485.set(not self.is_pace())      # EcoWorthy: RS485 off (see kind_changed)
            self.cell_info.config(text='')
            if self.machine:
                self.machine.battery.pace_state.reset()     # awake, latches cleared
            for p in self.tables['pace']:
                p.auto.clear()
            self.scenario('normal')
        elif tab == 'sd':
            self.sd_fault.set('ok - %s' % FAULTS['ok'])        # the card image and its slot stay as they are
            self.sd_apply_fault()
        elif tab == 'rs485':
            self.rs485_options()
        self.save_settings_soon()

    def apply_plant(self):
        m = self.machine
        if not m:
            return
        pm = m.dsp.model
        v = self.vars
        pm.pv_peak_w = int(v['pv'].get())
        pm.pv_override = int(v['pv'].get())     # the slider is the PV power (no curve over the day here)
        pm.load_w = int(v['load'].get())
        pm.grid_v = float(int(v['gridv'].get()))
        pm.grid_hz = int(v['gridf'].get()) / 10.0
        pm.inv_temp = int(v['tinv'].get())
        pm.hs_temp = pm.inv_temp + 6
        s = self.state_var.get()
        pm.state = None if s == 'auto' else int(s.split()[0])
        try:
            pm.fault[0] = int(self.fault_var.get(), 16) & 0xFFFF
        except ValueError:
            pass
        m.dsp.online = self.dsp_online.get()
        pm.grid_protect = self.grid_protect.get()
        m.dsp.params[0x39] = bytes((0, 0x80 if self.dsp_flag39.get() else 0))
        self.save_settings_soon()

    CELL_LIMITS_DEFAULT = (3550, 3155)      # max, min: the Community Edition's defaults (gcc/port/ce_menu.c)

    def cell_limits(self):
        """(max mV, min mV, protections on, from the firmware) of the running image"""
        m = self.machine
        a_max = m.syms.addr('s_protMax') if m else None
        a_min = m.syms.addr('s_protMin') if m else None
        a_on = m.syms.addr('s_protOn') if m else None
        if a_max is None or a_min is None:
            return self.CELL_LIMITS_DEFAULT + (None, False)
        mx, mn = m.mem.read16(a_max), m.mem.read16(a_min)
        if not (3000 <= mx <= 3800 and 2700 <= mn <= 3500):
            return self.CELL_LIMITS_DEFAULT + (None, False)
        return mx, mn, bool(m.mem.read8(a_on)) if a_on is not None else None, True

    def apply_batt(self):
        """the stack controls and the module table -> the emulated battery (the GUI owns the packs;
        the emulator thread moves their SOC while current flows)"""
        m = self.machine
        if not m:
            return
        b = m.battery
        v = self.vars
        b.chg_limit_a = float(int(v['chg'].get()))
        b.dischg_limit_a = float(int(v['dis'].get()))
        b.online = self.b_online.get()
        b.can_enabled = self.b_can.get()
        b.rs485_enabled = self.b_485.get()
        # the new table first, then the other one cleared: the model looks at pace_packs first, so the
        # emulator thread never sees neither (a new list: it reads it once per frame)
        if self.is_pace():
            b.pace_state.sleep_enabled = self.b_sleep.get()
            b.pace_packs = list(self.packs)
            b.packs = None
            b.firmware = None
        else:
            b.firmware = (2, 3) if self.b_kind.get() == bms.STACK_KINDS[1] else None
            b.packs = list(self.packs)
            b.pace_packs = None
        b.sync()
        self.save_settings_soon()

    # ------------------------------------------------------------------ battery tab: the module table
    # (key, heading, widest value): the widths follow the font (display scaling)
    TREE_COLS = (('n', '#', '16'), ('model', 'Model', 'US5000'), ('soc', 'SOC %', '100'), ('lo', 'Low mV', '3000'),
                 ('hi', 'High mV', '3000'), ('temp', 'Temp C', '-20'), ('cond', 'Condition', 'Fault 4: under temp, chg off'),
                 ('ans', 'Answers', 'yes'))

    def _build_batt_tab(self, batt):
        r = 0
        top = ttk.Frame(batt)
        top.grid(row=r, column=0, columnspan=3, sticky='w')
        self.b_online = tk.BooleanVar(value=True)
        self.b_can = tk.BooleanVar(value=True)
        self.b_485 = tk.BooleanVar(value=True)
        for text, var in (('Connected', self.b_online), ('Talks CAN', self.b_can), ('Answers RS485', self.b_485)):
            ttk.Checkbutton(top, text=text, variable=var, command=self.apply_batt).pack(side='left', padx=(0, 8))
        ttk.Label(top, text='Battery:').pack(side='left')
        self.b_kind = tk.StringVar(value=bms.STACK_KINDS[1])
        cb = ttk.Combobox(top, textvariable=self.b_kind, values=bms.STACK_KINDS, state='readonly', width=31)
        cb.pack(side='left', padx=2)
        cb.bind('<<ComboboxSelected>>', lambda e: self.kind_changed())
        self._no_wheel(cb)
        self._tooltip(cb, 'Pylontech V2.3 (newer): cycles, version, 0x372 module counts, 0x379 capacity.\n'
                          'Older firmware: none of these.\n'
                          'EcoWorthy 314 Ah: a Pace BMS (firmware 2.10) on its PYLON setting, as the real one:\n'
                          '  one frame every 200 ms, listens to nothing, its own limits and protections,\n'
                          '  16 cells, one pack sleeps after 24 h below 0.5 A (emulator/README.md).')
        r += 1
        r = self._slider(batt, r, 'chg', 'Charge current limit (A)', 0, 150, 50, self.apply_batt)
        self.lim_scales = [batt.grid_slaves(row=r - 1, column=1)[0]]
        r = self._slider(batt, r, 'dis', 'Discharge current limit (A)', 0, 150, 50, self.apply_batt)
        self.lim_scales.append(batt.grid_slaves(row=r - 1, column=1)[0])
        self.lim_note = ttk.Label(batt, text='EcoWorthy: the battery sets its limits itself (100 A per pack, '
                                             'half on an alarm, 0 when blocked)')
        self.lim_note.grid(row=r, column=0, columnspan=3, sticky='w')
        self.lim_note.grid_remove()
        r += 1
        r = self._slider(batt, r, 'soc', 'SOC, all modules (%)', 0, 100, 65, self.soc_slider)
        self._tooltip(self.slider_labels['soc'], 'Moving it sets every module to that SOC; otherwise it\n'
                                                 'follows the stack SOC as the simulation charges.')

        ttk.Label(batt, text='Modules (one row each; select one or more to edit them below)').grid(
            row=r, column=0, columnspan=3, sticky='w', pady=(6, 0))
        r += 1
        tf = ttk.Frame(batt)
        tf.grid(row=r, column=0, columnspan=3, sticky='w')
        self.tree = ttk.Treeview(tf, columns=[c[0] for c in self.TREE_COLS], show='headings', height=8,
                                 selectmode='extended')
        from tkinter import font as tkfont
        f = tkfont.nametofont('TkDefaultFont')
        try:
            hf = tkfont.nametofont('TkHeadingFont')
        except tk.TclError:
            hf = f
        for key, head, widest in self.TREE_COLS:
            self.tree.heading(key, text=head)
            self.tree.column(key, width=max(hf.measure(head), f.measure(widest)) + f.measure('0000'),
                             anchor='w' if key == 'cond' else 'center', stretch=False)
        sb = ttk.Scrollbar(tf, orient='vertical', command=self.tree.yview)
        self.tree.configure(yscrollcommand=sb.set)
        self.tree.pack(side='left')
        sb.pack(side='left', fill='y')
        self.tree.bind('<<TreeviewSelect>>', lambda e: self.editor_load())
        r += 1

        # the editor: what it shows is the first selected module; a field changed applies to all selected
        ed = ttk.Frame(batt)
        ed.grid(row=r, column=0, columnspan=3, sticky='w', pady=(2, 0))
        self.ed = {k: tk.StringVar() for k in ('model', 'soc', 'temp', 'lo', 'hi', 'cond')}
        self.ed_ans = tk.BooleanVar(value=True)
        self._ed_loaded = {}
        self._ed_rows = []
        self.ed_combo = {}

        def field(label, key, w):
            ttk.Label(ed, text=label).pack(side='left', padx=(4, 1))
            if key in ('model', 'cond'):
                vals = list(bms.MODELS) if key == 'model' else list(bms.CONDITIONS)
                x = ttk.Combobox(ed, textvariable=self.ed[key], values=vals, state='readonly', width=w)
                x.bind('<<ComboboxSelected>>', lambda e, k=key: self.editor_commit(force=k))
                self._no_wheel(x)
                self.ed_combo[key] = x
            else:
                x = ttk.Entry(ed, textvariable=self.ed[key], width=w)
                x.bind('<Return>', lambda e, k=key: self.editor_commit(force=k))
                x.bind('<FocusOut>', lambda e: self.editor_commit())
            x.pack(side='left')
        field('Model', 'model', 7)
        field('SOC', 'soc', 4)
        field('Temp', 'temp', 4)
        field('Low', 'lo', 5)
        field('High', 'hi', 5)
        r += 1
        ed2 = ttk.Frame(batt)
        ed2.grid(row=r, column=0, columnspan=3, sticky='w')
        ed, saved = ed2, ed
        field('Condition', 'cond', 24)
        self.ans_check = ttk.Checkbutton(ed2, text='Answers module requests', variable=self.ed_ans,
                                         command=lambda: self.editor_commit(force='answers'))
        self.ans_check.pack(side='left', padx=6)
        self._tooltip(saved, 'Low / High: the module\'s lowest / highest cell in mV; empty = from its SOC.\n'
                             'Enter or leaving a field applies it to every selected module.')
        r += 1

        bf = ttk.Frame(batt)
        bf.grid(row=r, column=0, columnspan=3, sticky='w', pady=(4, 0))
        ttk.Label(bf, text='Rows:').pack(side='left')
        ttk.Button(bf, text='+ Add', command=self.row_add).pack(side='left', padx=2)
        ttk.Button(bf, text='Remove', command=self.row_remove).pack(side='left', padx=2)
        ttk.Label(bf, text='  Stack:').pack(side='left')
        self.preset_btns = [ttk.Button(bf, text='2 x US5000', command=lambda: self.stack_preset('2')),
                            ttk.Button(bf, text='Mixed 7', command=lambda: self.stack_preset('7'))]
        for x in self.preset_btns:
            x.pack(side='left', padx=2)
        self._tooltip(self.preset_btns[1], 'Pylontech: US5000, US3000, 4 x US2000, US5000 at 82 % (the release\n'
                                           'tests\' stack). EcoWorthy: 3 packs.')
        r += 1
        self.sleep_frame = slf = ttk.Frame(batt)
        slf.grid(row=r, column=0, columnspan=3, sticky='w', pady=(2, 0))
        self.b_sleep = tk.BooleanVar(value=True)
        ttk.Checkbutton(slf, text='24 h sleep (one pack)', variable=self.b_sleep,
                        command=self.apply_batt).pack(side='left')
        ttk.Button(slf, text='Press the battery button', command=self.pace_wake).pack(side='left', padx=4)
        ttk.Button(slf, text='Idle 24 h now', command=self.pace_idle).pack(side='left', padx=2)
        self._tooltip(slf, 'A single EcoWorthy pack switches itself off after 24 h with less than 0.5 A\n'
                           '(no RS485 host either): CAN stops, the inverter sees no battery. Only its button\n'
                           'wakes it. "Idle 24 h now" makes it fall asleep within seconds (no current).\n'
                           'Two or more packs keep each other awake. The flag is on by default.')
        slf.grid_remove()
        r += 1
        sf = ttk.Frame(batt)
        sf.grid(row=r, column=0, columnspan=3, sticky='w', pady=(2, 0))
        ttk.Label(sf, text='All modules:').pack(side='left')
        for text, kind in (('All normal', 'normal'), ('Every module a fault', 'faults'), ('Cold 2 C', 'cold'),
                           ('Hot 55 C', 'hot')):
            ttk.Button(sf, text=text, command=lambda k=kind: self.scenario(k)).pack(side='left', padx=2)
        self._tooltip(sf, 'All normal: condition OK, cells from the SOC, every module answers, 25 C, the SOC\n'
                          '  of all modules evened out.\n'
                          'Every module a fault: each module a different status / flags / error code in turn\n'
                          '  (Per-Module Details); 0x359 and 0x372 follow.')
        r += 1
        qf = ttk.Frame(batt)
        qf.grid(row=r, column=0, columnspan=3, sticky='w', pady=(2, 0))
        ttk.Label(qf, text='Selected:').pack(side='left')
        for text, kind in (('High cell (trips charging)', 'high'), ('Low cell (trips discharging)', 'low'),
                           ('Cells from SOC', 'auto')):
            ttk.Button(qf, text=text, command=lambda k=kind: self.cell_preset(k)).pack(side='left', padx=2)
        self._tooltip(qf, 'High cell: the selected modules\' highest cell = the firmware\'s max limit + 50 mV\n'
                          'Low cell: their lowest cell = the firmware\'s min limit - 50 mV\n'
                          'The limits are read from the running Community Edition (s_protMax / s_protMin,\n'
                          'Community Extras -> Pylontech Batteries -> Cell Volt Protection); without one, the defaults 3550 / 3155.\n'
                          'A block starts after 3 readings in a row and is released 30 minutes after the cell\n'
                          'is back 100 mV inside its limit.')
        r += 1
        self.cell_info = ttk.Label(batt, text='')
        self.cell_info.grid(row=r, column=0, columnspan=3, sticky='w')
        r += 1
        self.stack_info = ttk.Label(batt, text='', font=('Consolas', 9), justify='left')
        self.stack_info.grid(row=r, column=0, columnspan=3, sticky='w', pady=(6, 0))
        self.tables = {'pyl': [bms.Pack(), bms.Pack()], 'pace': [pace.PacePack()]}
        self.pyl_485 = True             # "Answers RS485" of the Pylontech battery while EcoWorthy is chosen

    # the table of the battery type chosen; each type keeps its own (settings.json "stack")
    @property
    def packs(self):
        return self.tables['pace' if self.is_pace() else 'pyl']

    @packs.setter
    def packs(self, rows):
        self.tables['pace' if self.is_pace() else 'pyl'] = rows

    def is_pace(self):
        return self.b_kind.get() == bms.PACE_KIND

    def _pack_cls(self):
        return pace.PacePack if self.is_pace() else bms.Pack

    def _conds(self):
        return list(pace.CONDITIONS) if self.is_pace() else list(bms.CONDITIONS)

    def _cond_label(self, name):
        return name if self.is_pace() else bms.condition_label(name)

    def kind_changed(self, initial=False):
        """the battery type: its table, its condition list, its buttons"""
        p = self.is_pace()
        self.ed_combo['model'].config(values=list(pace.PacePack.MODELS) if p else list(bms.MODELS))
        self.ed_combo['cond'].config(values=self._conds())
        self.preset_btns[0].config(text='1 pack' if p else '2 x US5000')
        self.preset_btns[1].config(text='3 packs' if p else 'Mixed 7')
        for s in self.lim_scales:
            s.state(['disabled'] if p else ['!disabled'])
        (self.lim_note.grid if p else self.lim_note.grid_remove)()
        (self.sleep_frame.grid if p else self.sleep_frame.grid_remove)()
        self.ans_check.state(['disabled'] if p else ['!disabled'])
        if not initial:
            # EcoWorthy: RS485 off - the inverter falls back to RS485 when CAN stops, which would hide
            # a sleeping or lost battery. Back on Pylontech the setting it had there returns.
            if p:
                self.pyl_485 = self.b_485.get()
                self.b_485.set(False)
            else:
                self.b_485.set(self.pyl_485)
        self.tree_fill()
        if not initial:
            self.apply_batt()

    def pace_wake(self):
        if self.machine:
            self.machine.battery.pace_state.wake()

    def pace_idle(self):
        if self.machine:
            b = self.machine.battery
            st = b.pace_state
            st.idle_s = max(st.idle_s, st.SLEEP_S - 5.0)
            why = []
            if len(self.packs) > 1:
                why.append('two or more packs never sleep')
            if abs(b.current) >= 0.5:
                why.append('%.1f A flows (it must be below 0.5 A)' % b.current)
            if st.host_quiet_s < 15:
                why.append('an RS485 host talked in the last 15 s')
            if not st.sleep_enabled:
                why.append('the 24 h sleep is switched off')
            self.cell_info.config(text=('Will not sleep now: ' + '; '.join(why)) if why else
                                  'Falls asleep in about 5 s.')

    def soc_slider(self):
        soc = int(self.vars['soc'].get())
        if self.machine:
            self.machine.battery.set_soc(soc)
        else:
            for p in self.packs:
                p.soc = float(soc)
        self.tree_refresh()
        self.editor_load()
        self.save_settings_soon()

    @staticmethod
    def _no_wheel(w):
        w.bind('<MouseWheel>', lambda e: 'break')       # the wheel must not change a value in passing

    def _pack_row(self, i, p):
        def mv(x):
            return 'auto' if x is None else str(x)
        ans = '-' if self.is_pace() else 'yes' if p.answers else 'no'
        cond = self._cond_label(p.condition)
        if self.is_pace() and p.auto - set(pace.CONDITIONS.get(p.condition, ())):
            cond += ' + ' + ', '.join(sorted(p.auto))      # what it found itself (cells, temperature)
        return (i + 1, p.model, '%.0f' % p.soc, mv(p.cell_min_mv), mv(p.cell_max_mv), '%.0f' % p.temp, cond, ans)

    def tree_fill(self, select=None):
        """rebuild the rows from self.packs; select: row indices to select"""
        t = self.tree
        t.delete(*t.get_children())
        for i, p in enumerate(self.packs):
            t.insert('', 'end', iid=str(i), values=self._pack_row(i, p))
        if select:
            t.selection_set([str(i) for i in select if 0 <= i < len(self.packs)])
        self.editor_load()

    def tree_refresh(self):
        """the values of the rows (SOC moves while current flows), keeping the selection"""
        t = self.tree
        if len(t.get_children()) != len(self.packs):
            return self.tree_fill()
        for i, p in enumerate(self.packs):
            vals = self._pack_row(i, p)
            if tuple(str(x) for x in t.item(str(i), 'values')) != tuple(str(x) for x in vals):
                t.item(str(i), values=vals)

    def selected(self):
        return sorted(int(x) for x in self.tree.selection() if int(x) < len(self.packs))

    def editor_load(self):
        rows = self.selected()
        self._ed_rows = rows
        p = self.packs[rows[0]] if rows else None
        vals = {'model': p.model if p else '', 'soc': '%.0f' % p.soc if p else '',
                'temp': '%.0f' % p.temp if p else '', 'lo': '' if not p or p.cell_min_mv is None else str(p.cell_min_mv),
                'hi': '' if not p or p.cell_max_mv is None else str(p.cell_max_mv),
                'cond': self._cond_label(p.condition) if p else ''}
        for k, v in vals.items():
            self.ed[k].set(v)
        self.ed_ans.set(p.answers if p else True)
        self._ed_loaded = dict(vals)

    def editor_commit(self, force=None):
        """the editor fields the user changed -> every selected module. force: a field applied even
        when it equals what the editor shows (Enter, a choice from the list, the Answers box)"""
        rows = [i for i in self._ed_rows if i < len(self.packs)]
        if not rows:
            return
        keys = {k for k, v in self.ed.items() if v.get().strip() != self._ed_loaded.get(k)}
        if force:
            keys.add(force)
        if not keys:
            return
        names = {'lo': 'cell_min_mv', 'hi': 'cell_max_mv', 'cond': 'condition'}
        new = {}
        for k in keys:
            if k == 'answers':
                new['answers'] = self.ed_ans.get()
                continue
            v = self.ed[k].get().strip()
            if k == 'cond' and v not in self._conds():
                continue                    # a "Fault N" label shown, not picked
            try:
                new[names.get(k, k)] = (None if v == '' else int(float(v))) if k in ('lo', 'hi') else (
                    float(v) if k in ('soc', 'temp') else v)
            except ValueError:
                pass                        # not a number: that field stays as it was
        for i in rows:
            q = self.packs[i]
            d = q.to_dict()
            d.update(new)
            p = self._pack_cls().from_dict(d)       # checked and clamped
            for k in new:                   # only these: the emulator thread moves the SOC meanwhile
                setattr(q, k, getattr(p, k))
        self.tree_refresh()
        self.editor_load()
        self.apply_batt()

    def row_add(self):
        if len(self.packs) >= (pace.MAX_PACKS if self.is_pace() else bms.MAX_PACKS):
            return
        rows = self.selected()
        src = self.packs[rows[-1] if rows else -1]
        at = (rows[-1] + 1) if rows else len(self.packs)
        self.packs.insert(at, src.copy())
        self.tree_fill(select=[at])
        self.apply_batt()

    def row_remove(self):
        rows = self.selected()
        if not rows or len(rows) >= len(self.packs):
            return                          # at least one module stays
        self.packs = [p for i, p in enumerate(self.packs) if i not in rows]
        self.tree_fill(select=[min(rows[0], len(self.packs) - 1)])
        self.apply_batt()

    def stack_preset(self, kind):
        if self.is_pace():
            self.packs = [pace.PacePack(soc=65) for _ in range(1 if kind == '2' else 3)]
        elif kind == '7':
            self.packs = [bms.Pack(mdl, 82) for mdl in
                          ('US5000', 'US3000', 'US2000', 'US2000', 'US2000', 'US2000', 'US5000')]
        else:
            self.packs = [bms.Pack('US5000', 65), bms.Pack('US5000', 65)]
        self.tree_fill()
        self.apply_batt()

    def scenario(self, kind):
        ps = self.packs
        if kind == 'normal':
            soc = sum(p.soc * p.ah for p in ps) / sum(p.ah for p in ps)
            for p in ps:
                p.condition, p.cell_min_mv, p.cell_max_mv, p.answers, p.temp, p.soc = 'OK', None, None, True, 25.0, soc
        elif kind == 'faults' and self.is_pace():
            conds = list(pace.CONDITIONS)[2:]           # not OK, not "Not on the link"
            for i, p in enumerate(ps):
                p.condition = conds[i % len(conds)]
        elif kind == 'faults':
            for i, p in enumerate(ps):
                p.condition = 'preset %d' % (i % len(bms.MODULE_FAULTS))
        elif kind in ('cold', 'hot'):
            for p in ps:
                p.temp = 2.0 if kind == 'cold' else 55.0
        self.tree_refresh()
        self.editor_load()
        self.apply_batt()

    def cell_preset(self, kind):
        rows = self.selected()
        if not rows:
            self.cell_info.config(text='Select one or more modules first.')
            return
        mx, mn, on, fw = self.cell_limits()
        for i in rows:
            p = self.packs[i]
            if kind == 'high':
                p.cell_max_mv = mx + 50
            elif kind == 'low':
                p.cell_min_mv = mn - 50
            else:
                p.cell_min_mv = p.cell_max_mv = None
        self.tree_refresh()
        self.editor_load()
        self.apply_batt()
        where = 'set in the firmware' if fw else 'defaults (no Community Edition with cell protections)'
        state = '' if on is None else (', protections ON' if on else
                                        ', protections OFF: switch them on in Community Extras')
        self.cell_info.config(text='Limits %d / %d mV, %s%s' % (mx, mn, where, state))

    def stack_text(self, b):
        """what the battery sends now, derived from the modules"""
        if b.pace_packs is not None:
            return self.pace_text(b)
        v = bms._view(b)
        lo, hi = v.cells
        if not b.talking():
            return 'Battery sends: nothing (not connected, or every module offline)'
        txt = 'Battery sends: %d modules, %d Ah, SOC %d %%, cells %d..%d mV (module %d / %d), %d..%d C' % (
            v.modules, v.capacity, int(v.soc), lo, hi, int(v.where[0][2:], 16), int(v.where[1][2:], 16), v.t373[0] - 273,
            v.t373[1] - 273)
        txt += '\n               0x359 %s' % bytes(v.alarm).hex(' ')
        if b.firmware:
            txt += ', 0x372 online %d, blocking charge %d, discharge %d, offline %d' % v.counts
        return txt

    def pace_text(self, b):
        st = b.pace_state
        if st.asleep:
            return 'Battery sends: nothing - ASLEEP (24 h below 0.5 A). Press the battery button.'
        if not b.talking():
            return 'Battery sends: nothing (not connected, or the master, row 1, is off the link)'
        packs = b.pace_packs
        on = pace.on_link(packs)
        chg, dis, fl = pace.limits(packs, st, b.pace_params)
        fr = dict(pace.frames(packs, st, b.pace_params, b.soc))
        lo = min(p.cells()[0] for p in on)
        hi = max(p.cells()[1] for p in on)
        txt = ('Battery sends (one frame / 200 ms): %d packs, %d Ah, SOC %d %%, %.2f V, cells %d..%d mV\n'
               '               limits %.0f / %.0f A, 0x35C %02X, 0x359 %s') % (
            len(on), pace.PACK_AH * len(on), int(b.soc), pace.stack_voltage(packs), lo, hi, chg, dis, fl,
            fr[0x359][:4].hex(' '))
        if len(packs) == 1 and st.sleep_enabled:
            left = max(0.0, st.SLEEP_S - st.idle_s)
            txt += '\n               sleep in %d:%02d h (timer runs below 0.5 A)' % (left // 3600, left % 3600 // 60)
        return txt

    # ------------------------------------------------------------------ refresh
    def refresh_lcd(self):
        m = self.machine
        lcd = m.lcd
        bl = m.backlight
        if (lcd.version, bl) != self.lcd_version:
            self.lcd_version = (lcd.version, bl)
            off = m.mem.read8(G['g_lcdColOffset'])
            lut = self.lut if bl else self.lut_dark
            ram = lcd.ram
            rows = []
            if lcd.on:
                for y in range(160):
                    b = y * 128 + off
                    line = b''.join([lut[x] for x in ram[b:b + 80]])
                    rows.append(line * SCALE)
                data = b''.join(rows)
            else:
                data = bytes(LCD_OFF) * (240 * SCALE * 160 * SCALE)
            ppm = b'P6 %d %d 255\n' % (240 * SCALE, 160 * SCALE) + data
            try:
                self.img = tk.PhotoImage(data=ppm, format='ppm')
            except tk.TclError:
                self.img = tk.PhotoImage(width=240 * SCALE, height=160 * SCALE)
            self.canvas.itemconfig(self.img_item, image=self.img)
        for name, (c, item, color) in self.led_items.items():
            c.itemconfig(item, fill=color if m.leds.get(name) else '#555')
        self.root.after(40, self.refresh_lcd)

    def refresh_status(self):
        m = self.machine
        try:
            self.wifi_refresh()
        except Exception:
            pass
        mem = m.mem
        try:
            regs = m.modbus_regs()
            st = m.status()
        except Exception:
            self.root.after(500, self.refresh_status)
            return

        def s16(v):
            return v - 0x10000 if v & 0x8000 else v
        b = m.battery
        pm = m.dsp.model
        if not pm.grid_protect:
            grid_txt = 'off'
        elif pm.grid_trip:
            grid_txt = 'TRIPPED ' + ' '.join(n for bit, n in ((1, 'GridOVP'), (2, 'GridUVP'), (4, 'GridOFP'),
                                                              (8, 'GridUFP')) if pm.grid_trip & bit)
        elif pm.reconnect_left > 0:
            grid_txt = 'reconnect in %.0f s' % pm.reconnect_left
        else:
            grid_txt = 'ok'
        lines = [
            'emulator  %.0f k instr/s   emulated time %.1f s   speed x%.2g' % (
                m.stats['ips'] / 1000, m.cpu.cycles / CCLK, m.speed),
            'cpu pc %08x %s   reboots %d' % (m.cpu.last_pc, m.syms.name(m.cpu.last_pc), m.reboots),
        ]
        if m.fault:
            lines.append('*** CPU FAULT: %s' % m.fault)
        lines += [
            '',
            'firmware state',
            '  running state     %d (%s)' % (st['state'], STATES.get(st['state'], '?')),
            '  DSP link ok       %d    CAN started %d' % (st['linkOk'], st['canStarted']),
            '  battery type      %s' % BAT_TYPES.get(st['batteryType'], st['batteryType']),
            '  work mode         %s%s' % (
                WORK_MODES.get(mem.read8(G['g_storageMode']), mem.read8(G['g_storageMode'])),
                ('   (remote cmd mode %d, %d W)' % (mem.read8(G['g_passive'] + 1), mem.read16(G['g_passive'] + 2))
                 if mem.read8(G['g_storageMode']) == 3 else '')),
            '  command to DSP    %s' % self._em_text(mem),
            '  language          %d    menu line %d' % (st['language'], st['menuSel']),
            '  LEDs              %s   LCD backlight %s' % (' '.join('%s=%d' % kv for kv in m.leds.items()),
                                                         'on' if m.backlight else 'OFF (next key only wakes it)'),
            '',
            'Modbus info registers (what the RS485 port would report)',
            '  0x200 state %-5d 0x201 fault1 %04X   grid protection: %s' % (
                regs[0], regs[1], grid_txt),
            '  0x206 grid V  %6.1f   0x207 grid A %6.2f   0x20C Hz %5.2f' % (
                regs[6] / 10, regs[7] / 100, regs[0x0C] / 100),
            '  0x20D batt kW %6.2f   0x20E batt V %6.2f   0x20F batt A %6.2f' % (
                s16(regs[0x0D]) / 100, regs[0x0E] / 100, s16(regs[0x0F]) / 100),
            '  0x210 SOC %d %%   0x211 batt temp %d C   0x22C cycles %d' % (regs[0x10], s16(regs[0x11]), regs[0x2C]),
            '  0x212 grid kW %6.2f   0x213 load kW %5.2f   0x215 PV kW %5.2f' % (
                s16(regs[0x12]) / 100, s16(regs[0x13]) / 100, s16(regs[0x15]) / 100),
            '  0x238 inv temp %d C   0x239 heatsink %d C' % (s16(regs[0x38]), s16(regs[0x39])),
            '',
            'BMS view in the firmware (g_bms @0x2007F49C)',
            '  voltage %.1f V  current %.2f A  temp %d C  SOH %d %%  modules %d' % (
                mem.read16(G['g_bms'] + 0x2E) / 10, s16(mem.read16(G['g_bms'] + 0x2C)) / 100,
                s16(mem.read16(G['g_bms'] + 0x32)), mem.read16(G['g_bms'] + 0x30), mem.read8(G['g_bms'] + 0x36)),
            '  BMS comm fault    %s   (status +0x46 bit 6; set after ~60 failed polls, ~62 s)' % (
                'YES' if mem.read8(G['g_status'] + 0x46) & 0x40 else 'no'),
            '  capacity %d Ah   active limits chg %.1f A / dis %.1f A' % (
                mem.read16(G['g_bms'] + 2), mem.read16(G['g_bmsChgLimitActive']) / 100,
                mem.read16(G['g_bmsDischgLimitActive']) / 100),
            '',
            'simulation',
            '  PV %d W  load %d W  battery %+d W  grid %+d W (+ export)' % (pm.pv_w, pm.load_w, pm.batt_w, pm.grid_w),
            '  battery SOC %.1f %%  %.2f V  %+.1f A' % (b.soc, b.voltage, b.current),
            '',
            'links',
            '  UART1 DSP     frames %d   cmds %s' % (m.dsp.rx_frames, ' '.join(
                '%02X:%d' % kv for kv in sorted(m.dsp.cmd_counts.items()))),
            '  CAN2 BMS      rx %d  tx %d   inverter sent %s' % (m.can2.rx_count, m.can2.tx_count,
                                                             ', '.join('0x%X' % k for k in m.pylon_can.tx_seen)),
            '  UART2 RS485   Pylontech requests answered %d' % m.pylon_485.requests,
            '  EEPROM        %d page writes (file %s)' % (m.eeprom.writes, os.path.basename(self.args.eeprom)),
            '  SD card       %s  %s  cmds %d reads %d writes %d errors %d  (firmware: %s)' % (
                'inserted' if m.sd.inserted else 'EMPTY SLOT', m.sd.fault if m.sd.inserted else '',
                m.sd.stats['cmd'], m.sd.stats['read'], m.sd.stats['write'], m.sd.stats['errors'],
                'no card' if mem.read8(G['g_status'] + 0x46) & 0x80 else 'card ok'),
        ]
        self.pwd_label.config(text='Menu password hint:  %s (user)   %s (level 2)   %s (level 3)   '
                                   '- current access level %d' % (
                                       self._pwd(mem, G['g_userPassword']), self._pwd(mem, G['g_password2']),
                                       self._pwd(mem, G['g_password3']), mem.read8(G['g_accessLevel'])))
        self.sd_btn.config(text='Eject card' if m.sd.inserted else 'Insert card')
        self.sd_state.config(text=('inserted: ' if m.sd.inserted else 'slot empty; next insert: ') +
                             os.path.basename(self.sd_path.get()))
        self.now_labels['plant'].config(text='Now: PV %d W, house load %d W, battery %+d W, grid %+d W (+ export)' % (
            pm.pv_w, pm.load_w, pm.batt_w, pm.grid_w))

        def amps(a):
            return '-' if a is None else '%.0f' % a
        volts = max(1.0, b.voltage)
        self.now_labels['batt'].config(text=(
            'Now: %+d W at %.1f V = %+.1f A, SOC %.1f %%  (+ = charging)\n'
            'Limits: from the battery %.0f / %.0f A, from the firmware to the DSP %s / %s A\n'
            '(charge / discharge; at most 3000 W). In Auto mode the battery takes PV minus load.') % (
            pm.batt_w, b.voltage, pm.batt_w / volts, b.soc, *b.limits(),
            amps(pm.arm_chg_a), amps(pm.arm_dis_a)))
        replace_text(self.live_text, '\n'.join(lines))
        logs = list(m.logs)
        if len(logs) != self.log_seen:
            replace_text(self.log_text, '\n'.join(logs[-200:]), follow=True)
            self.log_seen = len(logs)
        self.vars['soc'].set(int(round(b.soc)))
        self.slider_labels['soc'].config(text='%d' % int(round(b.soc)))
        self.tree_refresh()
        try:
            self.stack_info.config(text=self.stack_text(b))
        except Exception as e:      # never stop the refresh
            self.stack_info.config(text='(%r)' % e)
        self.root.after(500, self.refresh_status)

    def _tooltip(self, widget, text):
        tip = {}

        def show(e):
            if tip.get('w'):                 # one tooltip only (a frame gets Enter again from its children)
                return
            w = tk.Toplevel(widget)
            w.wm_overrideredirect(True)
            w.wm_geometry('+%d+%d' % (e.x_root + 12, e.y_root + 12))
            tk.Label(w, text=text, justify='left', bg='#ffffe0', relief='solid', bd=1,
                     font=('Segoe UI', 8)).pack()
            tip['w'] = w

        def hide(e=None):
            if tip.get('w'):
                tip['w'].destroy()
                tip['w'] = None
        widget.bind('<Enter>', show)
        widget.bind('<Leave>', hide)
        # a click closes it too: a button keeps the pointer while it is pressed, and the tooltip of
        # the frame around the quick buttons stayed on the screen after a click
        widget.bind('<ButtonPress>', hide, add='+')
        for child in widget.winfo_children():
            child.bind('<ButtonPress>', hide, add='+')

    @staticmethod
    def _pwd(mem, addr):
        d = mem.read_bytes(addr, 4)
        return ''.join(str(x) if x < 10 else '?' for x in d)

    @staticmethod
    def _em_text(mem):
        cmd = mem.read8(G['g_emCmd'])
        chg, dis = mem.read16(G['g_emChgW']), mem.read16(G['g_emDisW'])
        off = mem.read16(G['g_emOffsetW'])
        off = off - 0x10000 if off & 0x8000 else off
        if cmd == 1:
            return 'standby'
        if cmd == 2:
            return 'discharge %d W' % dis
        if cmd == 3:
            return 'charge %d W' % chg
        return 'auto (self consumption, offset %+d W)' % off

    def on_close(self):
        if self._save_job is not None:
            self.root.after_cancel(self._save_job)
        self.save_settings()
        self.stop_machine()
        self.root.destroy()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--image', help='ARM application image (default: last used, else firmware/ARM.bin next to this script, else V3.60)')
    ap.add_argument('--eeprom', help='settings EEPROM file (default: last used, else eeprom.bin)')
    ap.add_argument('--speed', type=float, help='emulation speed factor (default: last used, else 1.0)')
    ap.add_argument('--sd', help='SD card image (default: last used, else sdcard.img; created on first insert)')
    ap.add_argument('--no-sd', action='store_true', help='start with the card slot empty')
    ap.add_argument('--settings', default=SETTINGS_FILE, help=argparse.SUPPRESS)
    ap.add_argument('--autoclose', type=float, default=0, help=argparse.SUPPRESS)
    args = ap.parse_args()
    root = tk.Tk()
    app = App(root, args)
    if args.autoclose:
        def finish():
            m = app.machine
            print('autoclose: vtime %.1f s, ips %.0f, lcd version %d, img %s, leds %s, fault %s' % (
                m.cpu.cycles / CCLK, m.stats['ips'], m.lcd.version, app.img is not None, m.leds, m.fault))
            app.on_close()
        root.after(int(args.autoclose * 1000), finish)
    root.mainloop()


if __name__ == '__main__':
    main()
