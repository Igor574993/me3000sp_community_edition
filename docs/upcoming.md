# Coming in the next release

What is in the source on `main` and not yet in a release. Release CE 1.7: [what is new in CE 1.7](whats-new-1.7.md),
[all changes](../CHANGELOG.md).

## Cut the Wi-Fi link

*Community Extras → Wi-Fi Module* is now a short list: **Module Details** (the screen that reads
the module, as before) and **Wi-Fi Link**, a new setting behind the installer password.

**Cut the Link** makes the inverter ignore the Wi-Fi module (the built-in one or the stick): it
answers nothing and sends nothing on the module's port. The app and the cloud get no data, and
the module cannot change a setting or start a firmware update. A serial update started over
RS485 does not start either, because its file would come in through the module's port: the
inverter accepts the RS485 command as before, but nothing follows (use the SD card). The Wi-Fi logo
leaves the home screen about 30 s after the cut. **Restore the Link** undoes it. The setting stays
after a restart and is off by default.

Not changed: RS485 (meters, sofar2mqtt and other Modbus clients) and the update from the SD card.
The module stays powered and keeps asking; the screen shows when it was last heard. Sofar's boot
loader is not part of the Community Edition: whether it listens to the module by itself at
power-on is not known, so only unplugging the module rules that out.

## Per-Module Details: clearer "No answer"

When the battery does not answer, the screen now says that only some batteries send per-module
data (newer Pylontech firmware) and most others do not. Reported with an EcoWorthy 314 Ah: it
speaks Pylontech CAN and shows the min / max cell voltages, but sends no per-module data.

*Stack Details* page 2 shows "Cycles (average) --" instead of 0 for batteries that do not report a
cycle count, as this EcoWorthy, and "SOH --" when an EcoWorthy reports 100 % (its BMS always sends
100, so the number means nothing). Page 3's last row is now **Master battery**: the two ID letters the
battery sends and its firmware version, "PN, V2.3" on a recent Pylontech, "pN" on an EcoWorthy (a
Pace BMS, whose firmware has no code to answer module requests). With "pN" the "No answer" screen
says so.

## Stack Details: modules that turned charging or discharging off

A Pylontech module turns charging off by itself when a cell is full (3.650 V) or too cold or hot,
and discharging off when a cell is low or too cold or hot. Until now the inverter's screen did not
show it. Newer Pylontech firmware counts such modules in its frame 0x372, and the Community Edition
now shows them:

- *Stack Details* page 1, row 7 says it while it happens: "Charging off 1 of 7", "Discharging off
  1 of 7", "Modules off 1 of 7" (offline), instead of the module count and capacity.
- **OK on page 1** (also on the home screen) opens the new **Module State** page: the counts and
  what they most likely mean. OK there opens *Per-Module Details*, which names the module, as
  before.
- A module with charging off near full is normal: it turns charging on again once the cell has
  dropped or the battery discharges.
- *Cycles (average)* moved to page 2, whose OK no longer opens *Per-Module Details* (that goes
  through Module State now).

Older Pylontech firmware and EcoWorthy (Pace) batteries do not send 0x372: Module State shows "--".

New page for owners: [EcoWorthy batteries](ecoworthy-batteries.md): the settings to use, why
Soft charge matters more on them, and the 24-hour sleep of a single pack.

## Emulator: the battery, module by module

The emulator's battery tab is now a table with one row per module: model, SOC, temperature,
lowest and highest cell, and a condition (OK, charging off, offline, a protection ...). Everything
the battery sends follows from the rows, so *Stack Details*, *Module State* and *Per-Module
Details* agree with each other. Buttons set all modules to normal or to faults, or give the
selected modules a high or low cell. See [the emulator's README](../emulator/README.md).

The emulator can also be an **EcoWorthy 314 Ah** battery that behaves as the real one does: the
frames it sends and when, its own limits and protections (a fast full charge ends with a cell
over-voltage trip), packs dropping off, and the 24-hour sleep of a single pack.
