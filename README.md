# ME3000SP Community Edition

Free, open firmware for the **Sofar ME3000SP** battery storage inverter. It is Sofar's own
firmware V3.64, rebuilt from recovered source: everything you know still works, faults of the
original are fixed, and it can do things the original cannot.

> [!CAUTION]
> <img src="docs/img/danger-electricity.svg" alt="Warning: electricity" width="72" align="left">
>
> **For research and education only.** The DSP firmware that controls the power stages stays Sofar's own, but this
> firmware runs the controller that tells the DSPs what to do and passes on the battery's limits. A fault there can
> be dangerous. Please do not use it in a real deployment. **Read [SAFETY.md](SAFETY.md) before you install it.**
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
  (both on by default; [why this matters](docs/pylontech-battery-protections.md)). Optional: no
  charging when the battery is too cold or too hot.
- **Use more of your battery: up to 90 % instead of 80 %** *(coming with the next release, not in CE 4.2)*. For a Pylontech
  battery, Sofar's menu stops at a Discharge Depth (DOD) of 80 %. *Low Battery Limits* lets you choose up to 90 %: about 1 kWh
  more from every 10 kWh of battery. 80 % stays the default. Deeper means more wear and less left for a power cut, so check
  first which depth your battery is rated for. Not for EcoWorthy batteries.
  ([How it works](docs/discharge-depth.md#how-to-go-deeper-than-80-))
- **Bug fixes:**
  - Dark, shifted screen on some inverters ([what was wrong](docs/two-bugs-in-depth.md#the-dark-shifted-picture)).
  - RS485 going silent until a restart, the fault that stops sofar2mqtt
    ([what was wrong](docs/two-bugs-in-depth.md#rs485-silent-until-a-restart)).
  - A battery that stops answering gets 0 A, not the full current.
- **It says why.** The home screen gives the reason for a standby, or for a charge you did not ask
  for.
- **Everyday comfort.** Three Timing Mode windows, each OFF, Charge, Discharge or Auto; Run Once Mode
  (charge or discharge for a set time from now, then back to the previous mode); remembered
  password, reboot from the menu, pause charge/discharge, an optional event log on the SD card,
  lists that wrap around.
- **Easy to update, and you can always go back** to Sofar's official firmware (tested on a real
  inverter). It warns you before an update that would leave the screen blank, and the app or the
  cloud cannot start a firmware update or change settings unless you allow it.

[Everything it improves](docs/improvements.md) · [What it cannot do, and why](docs/limits.md)

## Install it

**[Installing and updating: step-by-step guide](docs/flashing.md)**, from Sofar 2.x or 3.x, from
an earlier Community Edition, and back to Sofar; with troubleshooting.

The package is on the **[releases page](../../releases)**. One package fits every inverter.

**CE 4.2 is Community Edition firmware built on Sofar's V3.64.** Numbers with "CE" in front are the Community
Edition's own and do not compare with Sofar's. CE 4.0 came after CE 1.8.

> **Unofficial. Not made, tested or supported by Sofar.** It is in use on real inverters, but
> there is no warranty: you install it at your own risk, and it may void the warranty of the
> inverter. Please read [SAFETY.md](SAFETY.md) and the guide before you start.

## What is new

[New in the latest, CE 4.2](docs/whats-new-4.2.md) ·
[All changes](CHANGELOG.md)

## Try it without an inverter

The [releases page](../../releases) also has `ME3000SP_CE_v4.2_emulator.zip`: the front panel (display, keys, LEDs)
on a PC, with a simulated power stage and battery. Unzip it and start `run.cmd` (Windows) or `sh run.sh`; it needs
only Python 3. It is a model: do not judge from it how a real inverter behaves. That zip is not for the SD card.

## More for users

| | |
|---|---|
| [docs/improvements.md](docs/improvements.md) | Everything it improves over Sofar's firmware, most important first |
| [docs/limits.md](docs/limits.md) | What it cannot do, why, and what to use instead |
| [docs/work-modes.md](docs/work-modes.md) | The work modes in plain words: what each does, when to use it |
| [docs/flashing.md](docs/flashing.md) | Installing, updating, going back to Sofar, troubleshooting |
| [docs/unbricking.md](docs/unbricking.md) | The screen stays dead after an update: how to bring the inverter back |
| [CHANGELOG.md](CHANGELOG.md) | All changes, release by release |
| [docs/ecoworthy-batteries.md](docs/ecoworthy-batteries.md) | EcoWorthy (Pace BMS) batteries: settings and what the screens show |
| [docs/pylontech-battery-protections.md](docs/pylontech-battery-protections.md) | Pylontech battery protections in plain words |
| [docs/discharge-depth.md](docs/discharge-depth.md) | Discharge Depth (DOD) in plain words: what it means, how to change it, how to go deeper than 80 % |
| [docs/pylontech-charging.md](docs/pylontech-charging.md) | In depth: how a Pylontech battery is charged, Soft charge in full, compared with Victron |
| [docs/pylontech-battery-protections-details.md](docs/pylontech-battery-protections-details.md) | In depth: every rule and number of the battery protections |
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
