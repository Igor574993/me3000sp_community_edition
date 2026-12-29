# New in CE 1.7

What release CE 1.7 adds to [release CE 1.6](whats-new-1.6.md). How to install it:
[step-by-step guide](../flashing.md). The firmware calls itself **CE 1.7** on the boot screen, under
Build Information, and for the first minute on the home screen.

> **Coming from CE 1.6, the DSPs stay as they are.** CE 1.7 carries the same V3.64 DSP files, so
> the update offers *Skip DSP update*: leave it selected
> ([from one Community Edition to the next](../flashing.md#from-one-community-edition-to-the-next)).
> Coming from Sofar's firmware or from CE 1.5 or older, the update writes the DSPs, as CE 1.6 did.

| | |
|---|---|
| [DSP update](#dsp-update-dsp2-no-longer-fails-on-the-first-run) | DSP2 no longer fails on the first run ("Update DSP2 Fail!(8)") |
| [Per-Module Details](#per-module-details-every-module-of-a-pylontech-stack-on-the-screen) | every module of a Pylontech stack: model, SOC, cells, temperatures, alarms, serial number; on the screen and over RS485 |
| [Stack Details](#stack-details-the-pylontech-pages-put-in-order) | the Pylontech pages re-arranged; the module each extreme cell is in |
| [CAN 0x305 Values](#can-0x305-values-the-cell-data-comes-back-after-a-battery-restart) | the cell data comes back after a battery restart |
| [Build Information](#build-information-which-revision-of-the-inverter-a-tidier-page) | which revision of the inverter; values right-aligned |

The list of all changes is in the [changelog](../../CHANGELOG.md).

## DSP update: DSP2 no longer fails on the first run

Updating the DSPs often went like this: DSP1 succeeds, DSP2 runs for a while and then shows
"Update DSP2 Fail!(8)", and only the second run gets both through. The cause is in the update
code that Sofar's firmware and the Community Edition share: the last answer of DSP1 stayed in the
receive buffer and was taken for DSP2's first reply, which put the whole DSP2 transfer one answer
out of step. The buffer is now cleared before DSP2 starts. On an inverter, forced DSP updates
with the fix went through for both DSPs on the first try each time.

The update is carried out by the firmware that is installed when you start it, so the fix only
helps from the update after the one that installs it. Coming from Sofar's firmware (or an older
Community Edition), two runs will still likely be needed: the advice in
[flashing.md](../flashing.md#if-a-dsp-update-fails) stays as it is. Details:
[flashing-details.md](../flashing-details.md#why-the-second-dsp-fails).

## Per-Module Details: every module of a Pylontech stack on the screen

*Community Extras → Pylontech Batteries → Per-Module Details* asks the battery for the values of
each module and lists them: which model, its SOC, and whether it is fine.

| The stack | One module | A module with a fault |
|---|---|---|
| ![Per-Module Details: the list of modules](../img/upcoming/modules_list.png) | ![Per-Module Details: a module, page 1](../img/upcoming/module_page1.png) | ![Per-Module Details: status of a module](../img/upcoming/module_status.png) |

- **The list**: one line a module, 8 a page (*1 of 2* in the title with more). Module 1 is the
  master, the one the inverter's cable goes to. The model is taken from the capacity the module
  reports: 50 Ah = US2000, 74 Ah = US3000, 100 Ah = US5000, anything else as "37Ah". The last
  word is the state: **OK**, **ALARM**, **PROT** (a protection of the module is active), **OFF**
  (a charge or discharge switch is off, or the module is offline), **ERR**.
- **OK on a module** opens its two pages (Up / Down): SOC, SOH, capacity, voltage, current, the
  lowest and highest cell and their spread, cell temperatures; then the MOSFET and BMS
  temperatures, the charge and discharge switches, the error code, the serial number and the state
  in words. When something is wrong, *Press OK for details* opens a page that names every active
  alarm and protection.
- **"--"** stands for a value the battery does not send. That is normal for the SOH of every
  module but the master (the master reports only its own) and for the MOSFET temperature of a
  US2000 (no sensor).
- The current of each module shows how the stack shares the load, and a module whose cells drift
  apart or that carries little current stands out. Nothing else on the bus shows this.

For the screen the inverter asks only while it is open: one CAN request when it opens and every 10
seconds, one more for the serial numbers. Nothing is sent at any other time (unless a client on
RS485 asks, see below), and nothing else on the bus changes. Leaving the screen, or the menu timeout, ends it.

**Over RS485 (Modbus) too.** A home-automation controller or logger on the RS485 port can read
the same data: it writes one register to start a read, waits until the inverter says it is done,
then reads every module (registers 0x1300.., described in
[rs485-modbus.md](../rs485-modbus.md#pylontech-modules-per-module-data)). Here too the inverter asks
the battery only when the client asks, and at most once every 10 seconds. Tried on an inverter
with a mixed stack of seven: all seven modules and their serial numbers were read.

Which batteries answer: a stack with a US5000 as master (firmware V2.3) does, for all its modules,
older ones included. Tried for 18 hours on a mixed stack of seven (1159 of 1161 requests
answered, the inverter ran as always), and the screen itself on the same stack. A single US2000C does not answer: the screen says "No answer from the
battery" after 3 seconds. The data comes over CAN only; with a battery on RS485 the screen says so.

## Stack Details: the Pylontech pages put in order

*Pylontech Details* is now **Stack Details** (the battery as a whole, next to the new
*Per-Module Details*), and its four pages are re-arranged:

| 1: the battery | 2: the cells | 3: what it allows |
|---|---|---|
| ![Stack Details, page 1](../img/upcoming/stack_overview.png) | ![Stack Details, page 2: the cells](../img/upcoming/stack_cells.png) | ![Stack Details, page 3](../img/upcoming/stack_limits.png) |

- **Page 1**: one value a line. New: the capacity next to the number of modules, and the average
  number of charge cycles (newer battery firmware).
- **Page 2**: the lowest and highest cell voltage and temperature, each with **the module it is
  in** (*module 5*; module 1 is the master). It showed the battery's text `0105` before, and only
  for the voltages. **OK on this page opens Per-Module Details**, also from the home screen.
- **Page 3**: charge and discharge side by side (enabled, voltage, highest current), the battery's
  requests, errors and warnings, and the **firmware version of the master** (newer battery
  firmware; "--" on older).
- **Page 4**: Soft charge, as before.

The same pages follow the three standard pages of the home screen, as before.

## CAN 0x305 Values: the cell data comes back after a battery restart

With [*CAN 0x305 Values*](whats-new-1.6.md#can-0x305-values-the-batterys-values-on-the-can-bus)
on, a Pylontech battery that restarted while the inverter kept running could stop sending its
cell voltages for good. *Stack Details* then showed "No cell data", and Soft charge and the
cell voltage protections stood aside without saying so, until the setting was switched off.

The reason is in Pylontech's firmware (read from the US5000's, V2.3): the battery sends its cell
data only after it has received a frame 0x305 of 8 zero bytes and the frame 0x307 that the
inverter sends since CE 1.3. It remembers both until it restarts. With the setting on, every
0x305 carries values, so after a restart the zero frame never came. (When the inverter restarts
too, it sends zeros for a few seconds at start-up, before it has the battery's values: that is
why a restart of both was not affected.) An ME3000SP goes off when its battery is switched off, so
in practice this needs a battery that restarts while the inverter keeps its supply: the master of
a stack restarted while the other modules stay on, a BMS reset, a battery firmware update.

Now, when the battery has been talking for 20 seconds without sending cell data, the next five
0x305 frames go out as 8 zero bytes, once; then the values again. A device that listens on the
bus sees zeros only then, never while the battery sends its cell data. A battery that never
sends cell data (older firmware) gets the five zero frames once each time it appears. With the
setting off nothing changes: 0x305 is always 8 zero bytes, as in Sofar's firmware.

Tested in the emulator, with a battery that follows Pylontech's rule: a restart of 8 seconds and
one of 2 seconds bring the cell data back about 20 seconds later. On a real inverter with a
US2000C and the setting on, switching the battery off and on (the inverter went off with it) kept
the cell data, as expected.

## Build Information: which revision of the inverter, a tidier page

*Community Extras → Build Information* now says which of the two ME3000SP revisions the inverter
is, on the line **Board**, and how its screen is set up, on the line **Screen setup**:

| Inverter | Board | Screen setup |
|---|---|---|
| older: the Wi-Fi module is inside, only a pull-out antenna is outside | `old, Wi-Fi inside` | `v1` |
| newer: a port for a Wi-Fi stick (9-pin, like an old VGA plug), another screen | `new, Wi-Fi stick` | `v1` |

It used to say "HW sub-revision v1 (old)" or "v2 (new)", which looked like the inverter's
revision but was only the screen setup: both revisions use v1. The revision comes from two pins
that also decide where the keys are wired; both inverters it was tried on showed the right one.

The values now stand right-aligned at the end of each line. When a DSP does not run the
package's version, the line says **DSP DIFFERS!** in place of *DSP versions* (it was a separate
line at the bottom, "DSP version differs!").

![Build Information: the board and the screen setup on lines of their own](../img/upcoming/build_info_board.png)

(The picture is from the emulator, whose simulated screen uses the v2 setup.)
More in [hardware.md](../hardware.md#two-revisions-of-the-inverter).
