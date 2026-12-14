# ME3000SP Community Edition

Free, open firmware for the **Sofar ME3000SP** battery storage inverter. It is Sofar's own
firmware V3.64, rebuilt from recovered source: everything you know still works, faults of the
original are fixed, and it can do things the original cannot.

> [!CAUTION]
> <img src="docs/img/danger-electricity.svg" alt="Warning: electricity" width="72" align="left">
>
> **For research and education only.** This firmware does not change the DSP firmware that controls
> the power stages (the package carries Sofar's own, unchanged), but it runs the controller that tells the DSPs what to do and passes on the
> battery's limits. A fault there can still be dangerous in a real installation. Please do not use
> it in a real deployment. **Read [SAFETY.md](SAFETY.md) before you install it.**
>
> **No responsibility is taken in any form.** It is provided as it is, without any warranty. The
> authors are not liable for any damage, injury, fire, a bricked inverter, loss or other
> consequence of using it, whatever the cause.

| A high cell has stopped the charge | Cell voltages of the battery |
|---|---|
| [![Home screen: Standby (high cell)](docs/img/protections/home_high_cell.png)](docs/pylontech-battery-protections.md) | [![Stack Details, the cells](docs/img/protections/details_cells.png)](docs/pylontech-battery-protections.md#settings) |

## Why install it

- **See your battery.** Lowest and highest cell voltage, temperatures, limits and alarms of a
  Pylontech battery, on the inverter's own screen.
- **Protect your battery.** Charging and discharging stop by the highest and lowest cell, not
  only by the voltage of the whole battery, and *Soft charge* brings the cells to the top gently
  (both on by default; [why this matters](docs/pylontech-battery-protections.md)).
- **Bug fixes:**
  - Dark, shifted screen on some inverters ([what was wrong](docs/two-bugs-in-depth.md#the-dark-shifted-picture)).
  - RS485 that goes silent requiring reboot (sofar2mqtt will be more reliable;
    [what was wrong](docs/two-bugs-in-depth.md#rs485-silent-until-a-restart)).
  - Silent battery that was offered the unsafe/full current.
  - [And more: everything the Community Edition improves](docs/improvements.md).
  - [What it cannot do, and why](docs/limits.md): MQTT, the power stage, and more.
- **It says why.** The home screen gives the reason for a standby, or for a charge you did not ask
  for.
- **Everyday comfort.** Three Timing Mode windows, each OFF, Charge or Discharge; Run Once Mode
  (charge or discharge for a set time from now, then back to the previous mode); remembered
  password, reboot from the menu, pause charge/discharge, an optional event log on the SD card,
  lists that wrap around.
- **Easy to update, and you can always go back** to Sofar's official firmware (tested on a real
  inverter). It warns you before an update that would leave the screen blank.

## Install it

**[Installing and updating: step-by-step guide](docs/flashing.md)**, from Sofar 2.x or 3.x, from
an earlier Community Edition, and back to Sofar; with troubleshooting.

The package is on the **[releases page](../../releases)**. One package fits every inverter.

**CE numbers are not Sofar numbers.** The Community Edition counts its own releases (CE 1.1 …
CE 1.8, then CE 4.0). CE 4.0 follows CE 1.8: only the number jumped, so that nobody takes it for older than Sofar's
3.64. It is Sofar's V3.64 with fixes and additions, and installs over any Sofar 2.x or 3.x (not tested from Sofar 1.x).
Everything marked "from CE 1.x" in the documents is in CE 4.0.

> **Unofficial. Not made, tested or supported by Sofar.** It is in use on real inverters, but
> there is no warranty: you install it at your own risk, and it may void the warranty of the
> inverter. Please read [SAFETY.md](SAFETY.md) and the guide before you start.

## What is new

[New in the latest, CE 4.0](docs/whats-new-4.0.md) ·
[All changes](CHANGELOG.md)

## Try it without an inverter

The [releases page](../../releases) also has `ME3000SP_CE_v4.0_emulator.zip`: the emulator of
this project with the CE 4.0 firmware in it. Unzip it anywhere and start `run.cmd` (Windows) or
`sh run.sh`; it needs Python 3 and nothing else. It shows the front panel (display, keys, LEDs)
with a simulated power stage and battery, so you can walk through the menus before you decide
to flash. It is a model, not the inverter: do not judge from it how a real device behaves.
That zip is not for the SD card.

## More for users

| | |
|---|---|
| [docs/improvements.md](docs/improvements.md) | Everything the Community Edition improves over Sofar's firmware, most important first, with links |
| [docs/limits.md](docs/limits.md) | What the Community Edition cannot do (MQTT, the power stage, the DSPs' own rules, ...), why, and what to use instead |
| [docs/work-modes.md](docs/work-modes.md) | The work modes (Auto, Time-of-use, Timing, Run Once, Passive, Peak Shaving) in plain words: what each does, when to use it, examples |
| [docs/flashing.md](docs/flashing.md) | Installing, updating, going back to Sofar's firmware, troubleshooting: step by step |
| [docs/unbricking.md](docs/unbricking.md) | The screen stays dead after an update: how to bring the inverter back, also after Sofar's own 3.60 / 3.64 |
| [CHANGELOG.md](CHANGELOG.md) | All changes, release by release |
| [docs/ecoworthy-batteries.md](docs/ecoworthy-batteries.md) | EcoWorthy (Pace BMS) batteries: settings, Soft charge, the 24-hour sleep of a single pack, what the screens show |
| [docs/pylontech-charging.md](docs/pylontech-charging.md) | How a Pylontech battery is charged: Sofar's firmware, the Community Edition's Soft charge, and a comparison with Victron |
| [docs/pylontech-battery-protections.md](docs/pylontech-battery-protections.md) | Pylontech battery protections in plain words: the problem with single cells, what the Community Edition does about it, what you see on the screen |
| [docs/pylontech-battery-protections-details.md](docs/pylontech-battery-protections-details.md) | The same in depth: how the inverter decides when to stop charging and discharging a Pylontech battery, where that is weak, every rule of the cell limits |
| [reference/manuals](reference/manuals) | The vendor's user manual |

## For developers

Building from source, the emulator, how the firmware was reverse engineered, how the rebuilt
image was checked against the original: **[docs/developers.md](docs/developers.md)**. How an update
works inside: [docs/flashing-details.md](docs/flashing-details.md).

## Legal

This is an independent interoperability and repair project. "Sofar" and "ME3000SP" are names of
their owner and are used only to say what the firmware is for.

The project's own work is as open as it gets: its code, tools and emulator are under
[0BSD](LICENSE), its documentation under [CC0](LICENSE-docs). Use it, change it, sell it, without
conditions and without warranty. Sofar's firmware (the files in `reference/`, the source recovered
from it, the DSP files in a release) and the third-party components inside it (uC/OS-II, FatFs, the
NXP and ARM files) belong to their owners and are not licensed by this project:
[NOTICE.md](NOTICE.md) says what is whose.
