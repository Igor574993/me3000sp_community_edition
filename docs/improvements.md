# What the Community Edition improves

Everything the Community Edition does better than Sofar's firmware V3.64, most important first. Each line links to
the full description. Release by release: [all changes](../CHANGELOG.md); [new in CE 4.3](whats-new/whats-new-4.3.md).

## Battery care (Pylontech)

### Soft charge: a gentle top of the charge

Sofar's firmware charges at the full current the battery allows right up to the end: at 3.52 V a
stack was still taking 48 A, and the last 30 mV to a cell's limit go in under a minute. Soft charge
watches the highest cell and lowers the current in steps (20, 10, 5 A, then about 0.3 A), so the
battery's balancer can bring the other cells up. Then the battery rests until its SOC has dropped
5 points. On by default.

| Soft charge at work | Stack Details, Soft charge |
|---|---|
| ![Home screen: Soft charge has lowered the current to 10 A](img/protections/home_soft_charge.png) | ![Stack Details, page 4](img/protections/details_soft_charge.png) |

[How it works, with a real night on 7 modules](pylontech-charging.md#soft-charge-the-top-of-a-charge-by-the-highest-cell)

### Cell Volt Protection: stops by the highest and the lowest cell

Sofar's firmware never looks at the cell voltages the battery sends. The Community Edition stops
charging when a cell reaches 3.550 V and discharging when one falls to 3.155 V, also in backup
(EPS) operation, and the home screen says why. On by default.

| Charging stopped by a high cell | Discharging stopped by a low cell |
|---|---|
| ![Home screen: Standby (high cell)](img/protections/home_high_cell.png) | ![Home screen: Disch. (low cell)](img/protections/home_low_cell.png) |

[In plain words](pylontech-battery-protections.md) · [in detail](pylontech-battery-protections-details.md)

### Low Battery Limits: Discharge Depth up to 90 %, not only 80 %

For a Pylontech battery, Sofar's menu ends at a Discharge Depth (DOD) of 80 %. Sofar's
support could set 90 %, but the battery never got there: at 15 % the inverter began to charge it from the grid. The Community Edition
lets you choose up to **90 %: about 1 kWh more from every 10 kWh of battery**, and moves that charge down with it. One screen has all three
numbers: the Discharge Depth, the depth for a power cut (EPS) and the SOC at which the charge from the grid starts.

80 % stays the default. Deeper means more wear and less left for a power cut, so check first which depth your battery is rated for.
Leave an EcoWorthy at 80 %. (Saving the setting is tested on a real inverter; a full discharge to 10 % is not yet.)

| Low Battery Limits | It asks before it goes deeper |
|---|---|
| ![Low Battery Limits, 90 %](img/upcoming/low_battery_deep.png) | ![Go deeper than normal?](img/upcoming/low_battery_ask.png) |

[In plain words](discharge-depth.md) · [in detail](pylontech-battery-protections-details.md#2-low-battery-floor-with-protective-charge)

### More for the battery

- **A silent battery gets 0 A**, not the full configured current (Sofar's firmware offers 65 A to a
  battery that asked for 10 A the moment it stops answering).
  [Details](whats-new/whats-new-1.1.md#fixed).
- **A low cell stops backup (EPS) operation**, where Sofar's firmware discharges on.
  [Details](whats-new/whats-new-1.5.md#a-low-cell-now-stops-backup-eps-operation).
- **Cell voltages from newer Pylontech batteries** (US5000 and others send them only to an inverter
  that identifies itself). [Details](whats-new/whats-new-1.3.md#cell-voltages-from-newer-pylontech-batteries).
- **Battery type Pylontech no longer switches itself to General Lithium** for a moment.
  [Details](whats-new/whats-new-1.3.md#battery-type-stays-pylontech).
- **EcoWorthy (Pace BMS) batteries**: values the battery does not really send show "--", and there is a
  [page for owners](ecoworthy-batteries.md).
  [Details](whats-new/whats-new-1.8.md#per-module-details-clearer-no-answer).
- **No short force charge after a restart** while the battery has not reported yet.
  [Details](whats-new/whats-new-1.5.md#smaller-changes).
- **Cell Temp Protection**: no charging below 5 °C or above 45 °C (the coldest and the hottest cell), for a
  battery in an unheated room; discharging is never stopped. Off until you switch it on.
  [Details](whats-new/whats-new-4.1.md#cell-temp-protections).

- **The battery screens say what counts**: which voltages the battery sets itself, that the lower current limit wins, and, after you
  picked a battery type, what was loaded and that nothing is saved yet (Sofar: "Success").
  [Details](whats-new/whats-new-4.3.md#battery-parameter-says-what-the-battery-sets-and-what-you-set).

## Fixes of Sofar's firmware

- **Dark, shifted screen** on older inverters (built-in Wi-Fi): almost black, readable only
  from an angle, the picture moved to the right. Sofar's 3.x firmware reads the panel type too
  early. [What was wrong](two-bugs-in-depth.md#the-dark-shifted-picture).
- **RS485 (Modbus) going silent until a restart**, a few times a year: sofar2mqtt and other
  controllers lose the inverter until it is switched off and on. Two causes fixed, and a guard
  frees the bus if it ever happens again.
  [What was wrong](two-bugs-in-depth.md#rs485-silent-until-a-restart).
- **RS485 silent after an update from Sofar 3.40 or older** (a setting read from the wrong place).
  [Details](whats-new/whats-new-1.2.md#fixed-rs485-silent-after-an-update-from-sofar-340-or-older).
- **RS485 answers faster**: 10 to 40 ms after a request instead of up to 160 ms, for a client alone on the bus.
  [Details](rs485-modbus.md#framing-and-crc).
- **A rare freeze** of the menus, or of the clock and the link to the power boards, until a restart; and **limits and
  protections that stood still** after a failed update from the SD card, until the main menu was opened.
  [Details](whats-new/whats-new-4.2.md#freezes-and-restarts).
- **Stored settings and energy totals**: two parts of the firmware could use the memory chip at the same time, above all at
  midnight; in rare cases a value could be read wrong or overwritten. [Details](whats-new/whats-new-4.3.md#stored-settings-one-at-a-time).
- **Timing mode: the charge start jumped to minute 55** after every firmware update
  (older inverters, built-in Wi-Fi).
  [Details](whats-new/whats-new-1.1.md#fixed).
- **The "today" energy figures dropped** after the daily restart, Reboot Device or an update.
  [Details](whats-new/whats-new-1.4.md#daily-restart-energy-counters-are-kept).
- **Discharge Depth**: the screen shows the number that *Save* stores, and choosing the same battery type again keeps it.
  [Details](whats-new/whats-new-4.3.md#discharge-depth-what-you-see-is-what-save-stores).
- **Energy history**: the years no longer move back twice at New Year, month and year PV are right from midnight on, and
  no part of a day is counted twice at the end of a month.
  [Details](whats-new/whats-new-4.2.md#energy-counters-and-history).
- **Two Modbus frames could stop RS485**, and reading a log file over RS485 emptied it.
  [Details](whats-new/whats-new-1.1.md#fixed).
- **Modbus writes** are carried out in the order written, selecting Timing Mode keeps the saved windows, and a request
  sent too early no longer changes the one being carried out. [Details](whats-new/whats-new-4.2.md#modbus).
- **Battery settings written over Modbus** (function 0x13) are checked: a short block, an unknown battery type or a depth above 100 %
  is refused. [Details](rs485-modbus.md#differences-from-sofars-firmware).
- **A cut-off update file hung the update.** [Details](whats-new/whats-new-1.1.md#fixed).
- **DSP2 failed on the first update run** ("Update DSP2 Fail!(8)"): an answer of DSP1 was left
  over and taken for DSP2's.
  [Details](whats-new/whats-new-1.7.md#dsp-update-dsp2-no-longer-fails-on-the-first-run).
- **SD card files with a wrong time stamp.** [Details](whats-new/whats-new-1.5.md#smaller-changes).
- **Meter Control stays as you set it.** Sofar's V3.64 switches it off once, at its first start;
  the Community Edition, built on V3.64, leaves it alone.
  [Details](whats-new/whats-new-1.6.md#built-on-sofar-v364).
- **Battery temperatures below 0 °C** are read correctly. [Details](whats-new/whats-new-4.2.md#battery).
- **Switching Meter Control on with no meter connected** no longer restarts the inverter.
  [Details](whats-new/whats-new-4.2.md#freezes-and-restarts).

## Safer updates

- **Nothing changes over Wi-Fi unless you allow it** (*Updates by Wi-Fi*, off by default): no firmware update from the app, the cloud or
  RS485 (on newer inverters such an update first erases the firmware), and no change of settings from the app or the cloud.
  Reading, setting the clock and Passive-mode commands still work; settings over RS485 are not affected.
  [Details](wifi-interface.md#community-extras--wi-fi-module--updates-by-wi-fi).
- **The update files are read completely before an update.** A damaged `ARM.hex` (a bad card, an interrupted copy)
  is installed by an older inverter without a word and may not be repaired by a good card afterwards. The update
  menu now reads both files to the end, compares them, and warns when one is damaged, unreadable or from another
  version. [Details](whats-new/whats-new-4.0.md#the-firmware-files-are-checked-before-an-update).
- **A warning before an update that is likely to brick.** An older inverter needs `ARM.hex`, and Sofar's
  own 3.60 and 3.64 downloads do not have it: the screen stays blank afterwards. The update menu now looks at the
  card first and says so. [Details](whats-new/whats-new-1.8.md#a-warning-before-an-update-that-is-likely-to-brick).
- **A second chance on newer inverters**: an update counts as finished only after the new firmware has run
  for 45 seconds (the home screen counts them down: *Keep SD card in*). If it crashes or restarts
  before that, it is installed again from the card.
  [Details](whats-new/whats-new-1.8.md#updates-a-second-chance-on-newer-inverters),
  [the countdown](whats-new/whats-new-4.1.md#keep-the-sd-card-in-after-an-update).

- **A rare restart in the middle of an update** (the watchdog fed twice at the same moment).
  [Details](whats-new/whats-new-4.2.md#freezes-and-restarts).

## The inverter says why

![Home screen: Standby with its reason](img/upcoming/standby_reason.png)

- **The reason for a standby** on the home screen: battery silent, start-up, a cell protection, a
  Timing window that is off, and more. [Details](whats-new/whats-new-1.2.md#why-it-is-in-standby).
- **The battery's own protections in words**: "Battery: over voltage", "Battery 5: too hot" on the home screen,
  since when on Module State, and on the SD card; the red light with it.
  [Details](whats-new/whats-new-4.0.md#the-batterys-own-protection-messages).
- **Why the controller last restarted**: power cut, update, Sofar's daily restart, a hang, and how long it had run.
  [Details](whats-new/whats-new-4.0.md#why-did-the-inverter-restart).
- **The SD card log says what the Community Edition did by itself**: cell limits, Soft charge's rest, Run Once,
  Pause, with the time it ended.
  [Details](whats-new/whats-new-4.0.md#the-sd-card-log-says-what-the-community-edition-did).
- **Stack Details**: lowest and highest cell and the module each
  is in, temperatures, limits, alarms and Soft charge, on the inverter's own screen.
  [Details](whats-new/whats-new-1.7.md#stack-details-the-pylontech-pages-put-in-order).
- **Per-Module Details**: every module of a Pylontech stack: model, SOC, current, cells,
  temperatures, alarms, serial number; on the screen and over RS485 (Modbus).
  [Details](whats-new/whats-new-1.7.md#per-module-details-every-module-of-a-pylontech-stack-on-the-screen).
- **Module State**: how many modules of a Pylontech stack have turned charging or discharging off, or
  are offline, and what that most likely means.
  [Details](whats-new/whats-new-1.8.md#stack-details-modules-that-turned-charging-or-discharging-off).
- **RS485 registers of the Community Edition**: cell voltages, protection state, Soft charge,
  uptime, version, in one read.
  [Details](rs485-modbus.md#community-edition-registers).
- **RS485 statistics on the screen**: requests answered, wrong, broken, and how long ago the last one came. They show
  whether a silent client or the inverter is at fault. [Details](rs485-modbus.md#statistics-on-the-screen).
- **Passive-mode commands say why they are refused** (a cell protection, Pause).
  [Details](whats-new/whats-new-1.4.md#rs485-cell-protections-and-pause-in-the-reply-to-passive-mode-commands).
- **Wi-Fi Module**: router, IP, mode, module ID and firmware of the Wi-Fi module, and a
  module stuck in its command mode is set free.
  [Details](whats-new/whats-new-1.6.md#community-extras--wi-fi-module).
- **No arrows when nothing flows**: the battery line on the home screen is drawn plain in
  standby and while the battery is held.
  [Details](whats-new/whats-new-1.6.md#home-screen-no-arrows-when-the-battery-is-idle).

## Everyday use

- **Timing Mode: three windows, each OFF, Charge, Discharge or Auto**: charge at night, sell at the
  expensive hours and work as Auto the rest of the day; a clear menu instead of 24 digits in a row.
  [Details](whats-new/whats-new-1.6.md#timing-mode-three-windows-each-charge-or-discharge),
  [Auto windows](whats-new/whats-new-4.1.md#timing-mode-auto-windows).
- **Run Once Mode**: charge or discharge at a set power for a set time from now, then back to the
  previous work mode (or standby). [Details](whats-new/whats-new-1.8.md#run-once-mode-new-work-mode).
- **Pause Battery Current**: 0 A in both directions, before you switch a breaker.
  [Details](whats-new/whats-new-1.1.md#pause-battery-current).
- **Updates**: one package for every inverter, from Sofar 2.x or 3.x; between Community Editions
  the DSP update can be skipped, and the home screen shows the new version for a minute.
  [Details](whats-new/whats-new-1.1.md#software-update).
- **CAN 0x305 Values**: the battery's voltage, current, temperature and SOC on the CAN bus, for a
  logger, a display or another controller.
  [Details](whats-new/whats-new-1.6.md#can-0x305-values-the-batterys-values-on-the-can-bus).
- **Wi-Fi Link**: cut the inverter off from its Wi-Fi module: no app, no cloud, no update over Wi-Fi.
  [Details](whats-new/whats-new-1.8.md#cut-the-wi-fi-link).
- **Easy Password Entry**: the inverter remembers the password.
  [Details](whats-new/whats-new-1.1.md#easy-password-entry).
- **Reboot Device** from the menu. [Details](whats-new/whats-new-1.1.md#reboot-device).
- **SD Card Event Log**: events and state changes on the card, one file per day.
  [Details](whats-new/whats-new-1.1.md#sd-card-event-log).
- **Smaller things**: lists wrap around, Clear Events asks first, Work Mode Set is the second line
  of Enter Setting, every message closes with OK or Back.
  [Details](whats-new/whats-new-1.5.md#smaller-changes).
- **System Information** (*Community Extras*): version, DSP versions, the inverter's revision, Sofar's boot loader,
  and why it last restarted. [Details](whats-new/whats-new-4.0.md#why-did-the-inverter-restart).
- **The work modes explained** in plain words, with examples: [work-modes.md](work-modes.md).

## Try it on a PC

The releases page has an emulator with the firmware in it: the front panel with a simulated power
stage and battery, to walk through the menus before you install anything.
[README](../README.md#try-it-without-an-inverter).

And what it cannot do, with the reasons: [limits](limits.md).
