# ME3000SP Community Edition

Free, open firmware for the **Sofar ME3000SP** battery storage inverter. It is Sofar's own
firmware V3.60, rebuilt from recovered source: everything you know still works, faults of the
original are fixed, and it can do things the original cannot.

| A low cell has stopped the discharge | Cell voltages of the battery |
|---|---|
| [![Main screen: standby, low cell](docs/img/upcoming/protections_home.png)](docs/whats-new-1.1.md#pylontech-protections) | [![Pylontech Details](docs/img/upcoming/pylontech_1.png)](docs/whats-new-1.1.md#pylontech-details) |

## Why install it

- **See your battery.** Lowest and highest cell voltage, temperatures, limits and alarms of a
  Pylontech battery, on the inverter's own screen.
- **Protect your battery.** Optionally stop charging or discharging by the highest or lowest
  cell, not only by the voltage of the whole battery
  ([why this matters](docs/pylontech-battery-protections.md)).
- **Pause the battery from the menu**, for example before you switch a breaker.
- **Fewer faults.** Fixes for a dark, shifted screen on some inverters, RS485 that goes silent
  after the update to Sofar's 3.60, a silent battery that was offered the full current, and more.
- **It says why.** The home screen gives the reason for a standby, or for a charge you did not ask
  for.
- **Everyday comfort.** Remembered password, reboot from the menu, an optional event log on the
  SD card, lists that wrap around.
- **Easy to update, and you can always go back** to Sofar's official firmware (tested on a real
  inverter).

## Install it

**[Installing and updating: step-by-step guide](docs/flashing.md)**, from Sofar 2.x or 3.x, from
an earlier Community Edition, and back to Sofar; with troubleshooting.

The package is on the **[releases page](../../releases)**. One package fits every inverter.

> **Unofficial. Not made, tested or supported by Sofar.** It is in use on a real inverter, but
> there is no warranty: you install it at your own risk, and it may void the warranty of the
> inverter. Please read the guide before you start.

## What is new

[New in 1.3](docs/whats-new-1.3.md) ·
[New in 1.2, with screenshots](docs/whats-new-1.2.md) ·
[New in 1.1](docs/whats-new-1.1.md) ·
[All changes](CHANGELOG.md)

## Try it without an inverter

The [releases page](../../releases) also has `ME3000SP_CE_v1.3_emulator.zip`: the emulator of
this project with the 1.3 firmware in it. Unzip it anywhere and start `run.cmd` (Windows) or
`sh run.sh`; it needs Python 3 and nothing else. It shows the front panel (display, keys, LEDs)
with a simulated power stage and battery, so you can walk through the menus before you decide
to flash. It is a model, not the inverter: do not judge from it how a real device behaves.
That zip is not for the SD card.

## More for users

| | |
|---|---|
| [docs/flashing.md](docs/flashing.md) | Installing, updating, going back to Sofar's firmware, troubleshooting: step by step |
| [CHANGELOG.md](CHANGELOG.md) | What is different from Sofar's V3.60 |
| [docs/whats-new-1.3.md](docs/whats-new-1.3.md) | What release 1.3 adds: cell voltages from newer Pylontech batteries, the home screen during a cell protection, a more reliable update question, a fix of the battery type |
| [docs/whats-new-1.2.md](docs/whats-new-1.2.md) | What release 1.2 adds, with screenshots: RS485 after an update from Sofar, the reason for a standby, clearer update texts |
| [docs/whats-new-1.1.md](docs/whats-new-1.1.md) | What release 1.1 adds, with screenshots: Community Extras menu, Pause Battery Current, Pylontech cell details and protections, SD card event log, easy password entry, the update screens, fixes |
| [docs/pylontech-battery-protections.md](docs/pylontech-battery-protections.md) | How the inverter decides when to stop charging and discharging a Pylontech battery, where that is weak, and what the Community Edition adds |
| [reference/manuals](reference/manuals) | The vendor's user manual |

## For developers

Building from source, the emulator, how the firmware was reverse engineered, how the rebuilt
image was checked against the original: **[docs/developers.md](docs/developers.md)**. How an update
works inside: [docs/flashing-details.md](docs/flashing-details.md).

## Legal

This is an independent interoperability and repair project. "Sofar" and "ME3000SP" are names of
their owner and are used only to say what the firmware is for. The files in `reference/` and the
third-party components inside the firmware (uC/OS-II, FatFs, NXP LPC17xx driver library) belong
to their respective owners. No licence file has been chosen for the project's own scripts and
documentation yet.
