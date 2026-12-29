# New in CE 1.5

What release CE 1.5 adds to [release CE 1.4](whats-new-1.4.md). How to install it:
[step-by-step guide](../flashing.md). The firmware calls itself **1.5** on the boot screen and under
Build Information. An inverter on CE 1.1 to CE 1.4 recognises it as a Community Edition image and offers
to skip the DSP update.

| | |
|---|---|
| [Soft charge](#soft-charge-a-gentle-top-for-pylontech-batteries) | a gentle top of charge for Pylontech batteries: current lowered near the cell limit, a hold to balance, then a rest |
| [A low cell stops backup (EPS)](#a-low-cell-now-stops-backup-eps-operation) | a long power cut no longer runs a weak cell down; EPS waits for the grid afterwards |
| [On by default](#cell-volt-protections-and-soft-charge-are-on-by-default) | Cell Volt protections and Soft charge, unless you have chosen otherwise |
| [Pylontech Batteries](#community-extras-one-entry-for-the-pylontech-battery) | one entry in Community Extras for details, cell protections and Soft charge |
| [Smaller changes](#smaller-changes) | no false force charge after a restart, "today" energy kept, menu fixes, SD card time stamps |
| [RS485: one register block](#rs485-cell-voltages-protection-state-and-version-in-one-read) | cell voltages, protection state and version in one read |

The list of all changes is in the [changelog](../../CHANGELOG.md).

## Soft charge: a gentle top for Pylontech batteries

*Community Extras -> Pylontech Batteries -> Soft Charge settings* (behind the password). On by default
([see below](#cell-volt-protections-and-soft-charge-are-on-by-default)).

Sofar's firmware charges a Pylontech battery with whatever current the battery allows until the
battery or the DSPs say stop, and starts again as soon as it may. A cell that is ahead of the
others then runs to its limit while the rest of the battery is far from full.

With Soft charge switched on, the top of the charge follows the highest cell:

- when that cell reaches 3.520 V, the charge current is lowered in steps (20, 10, 5 A),
- then the cell is held there with about 0.3 A, the smallest current the inverter regulates, so
  that the battery's balancer has time to work,
- the charge ends when all cells are up, when one cell is full, or after 2 hours,
- and the battery then **rests**: it is not charged again until its SOC has dropped by 5 points.

The phase is shown on a new fourth page of Pylontech Details and on the home screen ("Soft
charge: 10 A", "Charge (full)" with "Recharge at SOC 95%"). The voltage at which the current
is reduced and the 5 points can be changed. The battery's own limit, Max cell voltage and Pause all still apply; with Soft
charge off nothing changes.

How a charge works with Sofar's firmware, what Soft charge changes and why, what was measured,
and how Victron's systems charge the same battery:
[pylontech-charging.md](../pylontech-charging.md).

For RS485 clients: registers 0x127D to 0x1281 and two more bits of 0x1278; a Passive-mode charge
command during a rest is answered *busy* with the new reason bit 0x80
([rs485-modbus.md](../rs485-modbus.md#community-edition-registers)).

Tested in the emulator (94 checks) and on two inverters: one US2000C with a weak cell (first as a
prototype, then as built, through a whole charge, Balancing, the rest and a discharge during the
rest), and two nights on a stack of 7 modules, the second with this release's rules
([the log and a picture](../pylontech-charging.md#a-real-charge-one-night-on-a-stack-of-7-modules)).

## A low cell now stops backup (EPS) operation

Up to CE 1.4 the low-cell protection stood aside while the inverter supplied the backup output: there
was no way known to stop EPS without a fault. A long outage could therefore run a weak cell down to the
point where the battery's own BMS disconnects.

Now, with *Cell Volt protections* on and the lowest cell at or under *Min cell voltage* while EPS runs:

- the home screen says **"Low cell: EPS stops"**,
- about 50 seconds later the inverter goes to Standby and the backup output is off. No fault: it
  is the same stop Sofar's firmware makes when the *EPS (off-grid)* discharge depth is reached,
- EPS then **stays off until the grid has been back** for 10 seconds (home screen: "Low cell: no
  EPS"). A cell recovers within minutes once its load is gone; without this rule the inverter
  would start EPS again, pull the cell down again, and so on through the outage,
- the battery may be charged all the time; discharging on the grid follows the usual rule (cell
  0.100 V back over the limit and 30 minutes).

If the grid goes away while a low-cell block already holds, EPS is not started, as before. The
inverter then shows "Fault" (it has no grid and may not use the battery); new is the line "Low
cell: no EPS" under it, and that EPS waits for the grid in this case too.

How it is done: for those 50 seconds the DSPs are told that the SOC is 0, which makes their own
depth-of-discharge rule stop EPS. The screen, RS485 (also register 0x210) and everything else keep
the battery's real SOC. Each of these events writes a line to the event log on the SD card ("CE
EPS ..."), whatever *SD Card Event Log* is set to.

Limits: a restart of the controller during the outage (Reboot Device, an update) forgets that EPS
is held off. The 50 seconds are the DSPs' own delay and cannot be shortened this way.

Tested in the emulator (release test group `eps`, 20 checks) and on one inverter with a US2000C:
the stop after 51 seconds without a fault, EPS available again after the grid came back, and no
EPS start during a block.

## Cell Volt protections and Soft charge are on by default

Both switches under *Community Extras -> Pylontech Batteries* are now **ON unless you have chosen
otherwise**:

- *Cell Volt protections*: charging stops when the highest cell reaches 3.550 V, discharging when
  the lowest cell reaches 3.155 V (both adjustable). Up to CE 1.4 this was off by default.
- *Soft charge*: see above.

This applies to a first installation and to an update on an inverter where the switch was never
used. If you have switched one of them on or off before, or changed one of its values, your
choice is stored and kept. To switch one off: its menu, first line, *Disable*.

They only act with battery type PYLON and a battery that sends cell voltages. With another battery
nothing changes. What they protect against, in plain words and with screenshots:
[pylontech-battery-protections.md](../pylontech-battery-protections.md).

## Community Extras: one entry for the Pylontech battery

*Pylontech Details* and *Pylontech Protections* are now one entry, **Pylontech Batteries**, with
three lines: *Details* (the pages, now four), *Cell Volt protections* (Max / Min cell voltage, the
former Pylontech Protections) and *Soft Charge settings*, the last two behind the password. Below
the list the screen says whether the cell protections and Soft charge are on. Nothing about the
protections themselves changed, and their settings are kept.

## Smaller changes

- **No short force charge after a restart** (Pylontech). Right after a start Sofar's firmware could
  take the battery for empty because it had not reported yet, charge it from the grid and block
  discharging for up to a minute, and answer every Passive-mode command with BUSY meanwhile. It now
  waits for the battery's values (at most 2 minutes). A battery that is really low is still
  charged as before.
- **The "today" energy figures no longer drop when the controller restarts.** After the nightly
  restart, Reboot Device or a software update, bought, sold, generation and load of today came back
  a few minutes of energy lower (up to about 15 minutes), on RS485 and on the screen. Sofar's
  firmware does the same. They now stay where they were and count on.
- **"Run firmware update again" no longer shows briefly after a start.** The hint on the home screen
  now waits until the DSPs have been silent for 5 seconds; before, it could flash up after an update
  while the DSPs were still starting.
- **Work Mode Set is the second line of Enter Setting**, right after Battery Parameter (it was the
  11th). The other lines keep their order.
- **"Success" messages close with OK or Back.** Before, most of them in the settings reacted to
  Back only, and the battery parameter values to OK only.
- **Clear Events asks before it clears** ("Clear all events?"). Before, the menu looked frozen after
  the first OK, and a second OK cleared the events without warning.
- **Battery Parameter can be left with Back** from the battery type list, without picking a type.
- **Timing Mode: a saved window takes effect at once.** With Timing Mode already the work mode, a
  change saved in its menu (also switching a window on or off) waited up to a minute; meanwhile the
  inverter went on by the old window.
- **SD card: the files have the right date and time.** Sofar's firmware wrote the seconds wrongly
  into the time stamp of a file, so the minute could be one too high, and Windows showed no time
  at all for some files.
- **Licence.** The project's own code is now under 0BSD and its documentation under CC0 1.0; both
  ask for nothing. [NOTICE.md](../../NOTICE.md) lists the parts that are not the project's.

## RS485: cell voltages, protection state and version in one read

For people who read the inverter with a logger or controller: the Community Edition's own
registers are now one block, 0x1270 to 0x128F, read with a single request. It tells which
Community Edition version runs, the lowest and highest cell voltage of a Pylontech battery,
whether a cell protection or Pause Battery Current holds the battery right now and for how long
at least, the cell limits that are set, the uptime and the free heap. The list is in
[rs485-modbus.md](../rs485-modbus.md#community-edition-registers).
