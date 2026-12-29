# New in CE 1.3

What release CE 1.3 adds to [release CE 1.2](whats-new-1.2.md). How to install it:
[step-by-step guide](../flashing.md). The firmware calls itself **1.3** on the boot screen and under
Build Information. An inverter on CE 1.1 or CE 1.2 recognises it as a Community Edition image and offers
to skip the DSP update.

| | |
|---|---|
| [Cell voltages from newer Pylontech batteries](#cell-voltages-from-newer-pylontech-batteries) | "Pylontech Details" showed "No cell data" with some newer batteries |
| [Home screen: the cell a protection waits for](#home-screen-the-cell-a-protection-waits-for) | H / L under the battery follows a tripped cell protection |
| [The update question](#the-update-question) | "Skip DSP update" no longer goes missing |
| [Battery type stays Pylontech](#battery-type-stays-pylontech) | fixed: it could switch to General Lithium for a moment |

The list of all changes is in the [changelog](../../CHANGELOG.md).

## Cell voltages from newer Pylontech batteries

Newer Pylontech firmware sends the lowest and highest cell voltage only to an inverter that
identifies itself, as Victron inverters do. The inverter now does that, so "Pylontech Details",
the cell voltage on the home screen and the per-cell protections work with these batteries too.
Seen with a US5000C stack (firmware from 2025), which showed "No cell data" before. Batteries that
sent the cell data anyway, such as the US2000B, are not affected.

## Home screen: the cell a protection waits for

The home screen shows one cell voltage under the battery: the highest ("H") while charging, the
lowest ("L") otherwise. While a [cell protection](../pylontech-battery-protections.md) blocks
charging it now always shows the highest cell, while one blocks discharging the lowest: the
value the "Resume" line above is waiting for.

![Charging blocked, discharging: the highest cell](../img/upcoming/home_cell_blocked.png)

## The update question

From one Community Edition to the next the update asks whether to skip the DSP update. It
asked only if the very last exchange with the DSPs had worked, and one late answer was enough to
leave the question out (the full update then ran, which takes longer but does no harm). It now
waits up to 1.5 seconds for the next answer.

## Battery type stays Pylontech

Sofar's firmware switches the battery type to General Lithium if a certain frame from the battery
arrives before the battery has given its name, and back a second or two later. Pylontech
batteries send that frame, so it could happen right after a start, rarely. With battery type
Pylontech it now never happens.
