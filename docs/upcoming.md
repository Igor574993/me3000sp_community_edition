# Coming in the next release

What is in the source on `main` and not yet in a release. Release CE 1.7: [what is new in CE 1.7](whats-new-1.7.md),
[all changes](../CHANGELOG.md).

## Cut the Wi-Fi link

*Community Extras → Wi-Fi Module* is now a short list: **Module Details** (the screen that reads
the module, as before) and **Wi-Fi Link**, a new setting behind the installer password.

**Cut the Link** makes the inverter ignore the Wi-Fi module (the built-in one or the stick): it
answers nothing and sends nothing on the module's port. The app and the cloud get no data, and
the module cannot change a setting or start a firmware update. A serial update started over
RS485 is refused too, because its file would come in through the module's port. The Wi-Fi logo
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

*Stack Details* page 1 shows "Cycles (average) --" instead of 0 for batteries that do not report a
cycle count, as this EcoWorthy, and "SOH --" when an EcoWorthy reports 100 % (its BMS always sends
100, so the number means nothing). Page 3's last row is now **Master battery**: the two ID letters the
battery sends and its firmware version, "PN, V2.3" on a recent Pylontech, "pN" on an EcoWorthy (a
Pace BMS, whose firmware has no code to answer module requests). With "pN" the "No answer" screen
says so.

New page for owners: [EcoWorthy batteries](ecoworthy-batteries.md): the settings to use, why
Soft charge matters more on them, and the 24-hour sleep of a single pack.
