# New in CE 1.1

What release CE 1.1 adds to release CE 1.0. **A newer release is [CE 1.2](whats-new-1.2.md)**; it also
fixes RS485 after an update from Sofar 3.40 or older. How to install it:
[step-by-step guide](../flashing.md). The firmware calls itself **1.1** on the boot screen and under
Build Information.

The screenshots are from the emulator. The firmware is in use on a real inverter, and almost all
functions have been used there.

| | |
|---|---|
| [Community Extras menu](#community-extras-menu) | a new main menu line for everything the vendor's firmware does not have |
| [Pause Battery Current](#pause-battery-current) | set charging and discharging to 0 A from the menu, for example before switching breakers |
| [Build Information](#build-information) | which version is running, when it was built, the DSP versions |
| [Reboot Device](#reboot-device) | restart the inverter's controller from the menu |
| [Easy Password Entry](#easy-password-entry) | enter the password once, then just press OK |
| [Pylontech Details](#pylontech-details) | cell voltages, temperatures, limits and alarms of a Pylontech battery |
| [Pylontech Protections](#pylontech-protections) | optional: stop charging or discharging by the highest / lowest cell voltage |
| [SD Card Event Log](#sd-card-event-log) | optional: a file per day with every event and state change |
| [Software update](#software-update) | the battery is set to 0 A first; missing DSP files are "skipped", not "failed"; the screen says what to do if it stays dead afterwards |
| [Cell voltage on the home screen](#cell-voltage-on-the-home-screen) | highest or lowest cell under the battery symbol |
| [Timing mode: a refused entry is explained](#timing-mode-a-refused-entry-is-explained) | why the entries were not saved, and back to the editor to correct them |
| [Lists wrap around](#lists-wrap-around) | Up on the first line goes to the last one |
| [Fixed](#fixed) | faults of Sofar's firmware and boot loader: the Timing mode start time after an update, a silent battery, two Modbus faults, a hanging update, a leftover line |

All new texts are English only for now.

## Community Extras menu

The main menu has a sixth line. Everything this project adds to the menus is behind it.

![Main menu with Community Extras](../img/upcoming/main_menu.png)
![Community Extras](../img/upcoming/extras.png)

## Pause Battery Current

*Community Extras, first line.*

A switch that stops the battery current: *Pause* sets the charge and the discharge current
to 0 A, *Resume* gives control back. It works in every work mode and also against an
external controller on RS485, because it acts at the last step before the limits go to the
power stage (the same way a [cell protection block](#pylontech-protections) does). It takes
effect within about a second.

It is meant for the moment before you switch a breaker or a battery switch: no current, no
arc. Wait until the home screen shows 0.00 kW at the battery before you switch.

![Pause Battery Current, normal](../img/upcoming/pause_off.png)
![Pause Battery Current, paused](../img/upcoming/pause_on.png)

What it is not: an isolation. The battery terminals and the AC side stay live, and the
inverter stays connected to the grid.

**No EPS while paused.** Backup (EPS) operation runs from the battery, so it cannot work with
0 A. On an inverter, a pause followed by opening the AC breaker ended in a permanent fault
that only a power cycle cleared: the power stage had started EPS against the 0 A limit. The
firmware therefore tells the power stage that EPS is disabled for as long as it holds the
discharge current at 0 A, whatever the EPS setting is. Without the grid the inverter then
simply waits. After *Resume*, EPS is available again about 15 seconds later, when the current
limit is back. The same rule applies to the other cases in which this firmware sets the
discharge current to 0 A: before a software update or reboot, during a low-cell block of the
Pylontech Protections, and when the battery has stopped answering.

**Not during EPS operation.** While the inverter is already supplying the house from the
battery, *Pause* is refused ("Not possible during EPS"): it would cut the backup supply, and
0 A in that state is what caused the fault. For the same reason the other functions leave the
discharge current alone in EPS operation: a reboot or update restarts the controller without
the 0 A step (Reboot Device warns that the backup may drop out), a low-cell block is not
applied, and a silent battery is handled as in Sofar's firmware.

The pause **stays on after a restart** of the controller. Sofar's firmware restarts the
controller once a night while it is in standby, which is exactly the state a pause produces;
without this the current would come back by itself. So that a pause is not forgotten, the
home screen says so:

![Home screen while paused](../img/upcoming/pause_home.png)

In standby the state text reads "Standby (paused)".

## Build Information

Shows what is running: the Community Edition version and its build date, the Sofar version it
is built from, and the firmware versions the two DSPs report.

![Build Information](../img/upcoming/build_info.png)

If a DSP reports a version other than the one this firmware is based on, the screen adds
"DSP version differs!". That is the case after an update in which a DSP did not take its new
firmware (see [If a DSP update fails](../flashing.md#if-a-dsp-update-fails)).

## Reboot Device

The last line of the menu, so that it is not the first thing under the OK key.

Restarts the ARM controller, the part of the inverter that runs the display, the menus and
the communication. Useful after a setting that only takes effect at start-up, or when the
display or the communication is stuck, without switching the inverter off.

![Reboot confirmation](../img/upcoming/reboot_confirm.png)

It asks first. On OK the firmware sets the battery current to 0 A and waits until the
battery power is zero (see [Software update](#software-update)), saves the energy counters
and restarts the same way the vendor's firmware does at the end of a software update. In
addition it makes sure that no write to the settings memory is in progress at that moment.
In EPS operation the 0 A step is left out and the question carries a warning that the backup
may drop out.

## Easy Password Entry

Many settings ask for a password every time. With **Remember Password** you enter it once.
From then on every password screen opens with it filled in:

- **OK** accepts it,
- **Back** leaves the screen,
- **Up / Down** clear it, so that you can type another password.

![Easy Password Entry, nothing stored](../img/upcoming/easy_password.png)
![Easy Password Entry, password stored](../img/upcoming/easy_password_set.png)
![A password screen with the password filled in](../img/upcoming/password_prefilled.png)

Only a password the inverter accepts is stored. **Forget Password** removes it again, and the
menu shows whether one is stored.

Things to know:

- With a password stored, anyone standing at the inverter gets past the password screens by
  pressing OK. That is the purpose, but it does take the protection away.
- The password is kept in the inverter's settings memory (EEPROM), in a place Sofar's V3.60
  firmware does not use. If you go back to Sofar's firmware it is simply ignored.

## Pylontech Details

A Pylontech battery sends more over the CAN cable than Sofar's firmware shows. Newer battery
firmware also sends the lowest and the highest cell voltage and cell temperature; Sofar's
firmware receives that and throws it away. These three pages show all of it and refresh by
themselves. Up / Down change the page.

![Overview](../img/upcoming/pylontech_1.png)
![Cells](../img/upcoming/pylontech_2.png)
![Limits and flags](../img/upcoming/pylontech_3.png)

| Page | Content |
|---|---|
| 1 Overview | SOC and SOH, voltage, current, power, temperature, lowest .. highest cell voltage and cell temperature, charge / discharge allowed, errors and warnings |
| 2 Cells | lowest and highest cell voltage and their difference, lowest and highest cell temperature, the ID the battery gives for each, number of modules |
| 3 Limits and flags | what the battery asks for: charge voltage and current limit, discharge current limit and voltage, enable flags, charge requests, errors and warnings by name |

Short names on page 3: OV / UV cell over- / under-voltage, OT / UT over- / under-temperature,
DOC / COC discharge / charge over-current, SYS system; `frc1`, `frc2`, `full` are the battery's
force-charge and full-charge requests.

The pages are reached in two ways:

- **Community Extras, Pylontech Details**, or
- **on the home screen with Up / Down**: with battery type PYLON they follow the three pages
  the home screen always had.

![Home screen, fourth page](../img/upcoming/home_pylontech.png)

When something is missing, the screen says what:

| Message | Meaning |
|---|---|
| Battery type is not PYLON | another battery type is selected in the battery settings |
| No data from the battery / No CAN frame received | nothing has arrived for 10 seconds: check the CAN cable; if it is fine, the battery may need newer firmware |
| No cell data from battery (update its firmware?) | the battery talks, but does not send the cell values. Older Pylontech firmware does not have them. It can also take a moment after switching on |

![No data](../img/upcoming/pylontech_nodata.png)

With a US2000C "Min cell ID" / "Max cell ID" both read `0101`, so this is probably the module the cell is in, not the cell itself.

## Pylontech Protections

Sofar's firmware ends a charge and a discharge by looking at the whole battery: one voltage,
one SOC. It never looks at single cells. With two or more Pylontech modules that have not been
fully charged for weeks, one cell can end up far above its limit while everything the inverter
looks at seems normal. The background, with an example, is in
[Pylontech battery protections](../pylontech-battery-protections.md).

This function adds a limit on the **highest** and the **lowest cell voltage**. It is **off by
default**.

![Pylontech Protections, off](../img/upcoming/protections_off.png)
![Setting the limit](../img/upcoming/protections_edit.png)
![Charging blocked](../img/upcoming/protections_blocked.png)

| Setting | Default | Range | What it does |
|---|---|---|---|
| Max cell voltage | 3.550 V | 3.400 .. 3.650 V | charging is blocked when the highest cell reaches it |
| Min cell voltage | 3.145 V | 2.900 .. 3.300 V | discharging is blocked when the lowest cell reaches it |
| Enable / Disable | off | | the whole function |

The settings are behind the password and are kept over a restart.

### How a block works

Take the default of 3.550 V for the highest cell:

1. **Trip.** The battery reports its cell voltages about once a second. When the highest cell
   reads 3.550 V or more **three times in a row**, the charge current the inverter is allowed
   to use is set to 0. That is about three seconds, not the minute Sofar's own checks need.
   A single odd reading does not trip it, and readings that cannot be a cell voltage (below
   2.0 V, above 4.5 V) are ignored altogether.
2. **While the cell stays high**, every new reading restarts a 15-minute timer.
3. **Release needs two things at once:** the highest cell is at 3.450 V or below (0.100 V under
   the limit), **and** 15 minutes have passed since it was last at or above the limit.
4. **After the release** the charge current comes back in steps of 10 A per second, up to what
   the battery allows.

| What the cell does after the trip | Result |
|---|---|
| falls to 3.40 V within a minute and stays there | charging resumes after 15 minutes |
| stays at 3.48 V | charging stays blocked, because 3.450 V is never reached |
| falls to 3.40 V only after 20 minutes | charging resumes at that moment |

Why the waiting time: a cell's voltage drops back within moments when the current stops.
Without the 15 minutes the inverter would switch between charging and standby again and again
at the top of the charge.

The low side works the same way in the other direction: lowest cell at 3.145 V or below blocks
discharging; it is released at 3.245 V or above and 15 minutes after the last low reading.

### What it does not change

- **Discharging stays possible while charging is blocked**, and the other way round. A full
  battery can still supply the house.
- **Sofar's own rules keep working underneath**: Discharge Depth, the fixed floor at 15 % SOC,
  and the limits the battery itself sends.
- **It stands aside completely** when it is switched off, when the battery type is not PYLON,
  and when the battery sends no cell values for 10 seconds (older battery firmware, or a
  battery connected by RS485 only). In those cases the inverter behaves exactly like Sofar's
  firmware.
- **Saving a new limit starts from scratch**: a block caused by the old limit is dropped
  together with its waiting time. If the cell is over the new limit, it trips again within
  seconds.
- A restart of the inverter forgets a running block, not the settings. If the cell is still
  over the limit, it trips again within a few seconds.
- **Backup (EPS) operation.** While discharging is blocked, the power stage is told that EPS
  is disabled, so a grid failure does not start backup operation on a cell that is already
  low. If backup operation is already running when the cell gets low, the discharge is
  **not** stopped (see [Pause Battery Current](#pause-battery-current)). What is left there is
  the battery's own discharge current limit and its BMS, which disconnects as a last resort.
  Sofar's *EPS (off-grid)* Discharge Depth is stored in the DSPs; the ARM firmware does not use
  it for a Pylontech battery, and whether the DSPs act on it is not known. A battery that stops
  answering in backup operation is given the configured *Max Charge (A)* / *Max Discharge (A)*,
  as in Sofar's firmware.

### What to expect

With PV still available after the 15 minutes, charging starts again, the leading cell rises
back to the limit, and the block trips again. The result is a short burst of charging about
every quarter of an hour until the sun is gone or the house uses the power. That is
deliberate for this first version: simple and predictable. A later version may reduce the
current gradually near the limit instead of switching it off.

### On the home screen

While a block is active, the line under the state text says when it ends: the voltage the
cell has to reach and the minutes still to wait.

![Home screen during a block](../img/upcoming/protections_home.png)

| Line | Meaning |
|---|---|
| `Resume: >3.245V, 14m` | discharging is blocked; it resumes when the lowest cell is above 3.245 V and 14 more minutes have passed |
| `Resume: <3.450V, 9m` | charging is blocked; it resumes when the highest cell is below 3.450 V and 9 more minutes have passed |
| `Resume: >3.245V` | the waiting time is over; only the voltage is missing |

When the inverter is in standby because of the block, the state text itself changes to
"Standby (low cell)" or "Standby (high cell)". If both blocks are active, the low cell is
shown.

### Where to find it

*Community Extras, Pylontech Protections.* While a block is active the menu shows
"Blocked: charge" or "Blocked: discharge" and the reading that started it ("Tripped at
3.142 V").

Sofar's *Over(V)Protection* screen in the battery settings, which is the limit on the voltage
of the whole battery, now says whether the per-cell protections are on and where to set them:

![Hint on the Over(V)Protection screen](../img/upcoming/protections_hint.png)

**How far it is tested.** The low-cell cut-off has been used on an inverter with one US2000C
(a false trip right after a restart seen there is the reason for the three readings in a
row and for ignoring impossible values). The high-cell side, measured in the emulator:
with a cell reported at 3.560 V the charge limit sent to the power stage was 0 A about 2.5
seconds after the first such reading, and with the cell back at 3.400 V charging came back
after 15 minutes. How the inverter behaves with a charge limit of 0 A while PV is available
is known from the normal end of a charge, where the battery sends the same limit; watch it
on the first day anyway.

## SD Card Event Log

*Community Extras, SD Card Event Log. Off by default.*

Sofar's firmware contains a writer for an event log on the SD card, but it never runs: the
check at its start is the wrong way round. (If your card has no `Event` folder, that is why.)
The Community Edition makes it a setting.

When it is on, the inverter writes one file per day, `/20yy/Event/Ev_yy-mm-dd.csv`. Every
event (for example a battery communication error), the end of an event and every change of
the inverter state (Wait, Check, Charge, Discharge, ...) gets a line with the time and the
readings of that moment: grid voltage and frequency, output current, bus voltages, battery
voltage and current, temperatures, SOC, and the battery's charge and discharge limits. An
event is followed by the three readings before it.

```
PSN,SE1ES050E31001,Vg,Fg,Io,Vbus,Vmid,Ibb,Vbat,Ibat,Tinv,Tbat,SOC,DCI,Ibcl,Ibdl
12:13:19,LiBat_Com_Err,2300,5000,347,0,0,0,0,0,35,25,64,0,5000,5000
,,2300,5000,347,0,0,0,0,0,35,25,64,0,5000,5000
,,2300,5000,347,0,0,0,0,0,35,25,64,0,5000,5000
,,2300,5000,347,0,0,0,0,0,35,25,64,0,5000,5000
12:13:38,exit_LiBat_Com_Err,2300,5000,347,0,0,0,4810,0,35,25,64,0,0,0
12:14:00,Discharge,2300,5000,0,0,0,0,4800,-1666,35,25,64,0,5000,5000
```

![SD Card Event Log, off](../img/upcoming/event_log_off.png)
![SD Card Event Log, on](../img/upcoming/event_log_on.png)

Why it is off by default: in Sofar's firmware this code never runs. One fault in it is
fixed (the first line of a day was written over the file header). The card is shared with
the energy statistics files, and the firmware has no lock for the card, so the log is only
written from the two background tasks that cannot interrupt each other's card access, and
only while a card is present. Events caused from the menu or over RS485 (clearing the event
list, for example) are not logged.

## Software update

*These changes show from the next update on: the firmware that is running starts the update,
so the first update to this version still looks and behaves like before.*

![Update without DSP files](../img/upcoming/update_hint.png)
![Update with a DSP failure](../img/upcoming/update_dsp_fail.png)

- **The battery is set to 0 A before the update.** During an update the controller is away
  for a while (the boot loader programs the flash, then the firmware starts again). Sofar's
  firmware leaves the power stage running with its last values for that time: the battery
  keeps charging or discharging with nobody passing on what the BMS says. The Community
  Edition sends 0 A for charging and discharging before it hands over to the boot loader
  and waits until the battery power is really zero (3 to 20 seconds, during which the update
  screen shows "Start Update" and the hint at the bottom). After the restart
  the limits follow the battery again by themselves. Reboot Device does the same.
  Two exceptions: when a DSP update follows (DSP files on the card, and not skipped) this step
  is left out, so that the DSP update runs exactly as in Sofar's firmware (the DSPs stop the
  power stage themselves while they are programmed); and in EPS operation nothing is changed
  (see Pause Battery Current).
- **From one Community Edition to the next, the DSP update can be skipped.** A DSP update
  takes minutes and is the part of an update that most often fails, and between two Community
  Editions it writes into the DSPs what they already hold. Every Community Edition image now
  ends with a marker (`FWR_COMM_ED_v1.1 DSP_V360`). When the file on the card has it, the card
  also holds DSP files, and both DSPs answer and already run that DSP version, a question
  comes before the update:

  ![Community Edition update](../img/upcoming/update_question.png)
  ![After choosing skip](../img/upcoming/update_skipped.png)

  *Skip DSP update* is the default; *Force DSP update* does the full update; Back cancels.
  There is no question when the file is a vendor image (going back to Sofar's firmware is a
  full update, as before), when a DSP reports another version or does not answer (then the
  DSP update is exactly what is needed), or when the card holds no DSP files.
- **"DSP1 skipped (no file)"** and **"DSP2 skipped (no file)"** replace the two lines
  "Update DSP1 Fail!(3)" / "Update DSP2 Fail!(3)" when the card holds no DSP files: nothing
  has failed then. A DSP file that is on the card but cannot be read still gives the failure
  line with code 3.
- **What to do if the screen stays dead**, on the update screen itself, where you are looking
  at that moment: "Screen dead after update? Turn off BOTH AC and BAT, wait 5 minutes, turn
  on." It is shown from the start of the update to the restart. The background is in
  [flashing.md](../flashing.md#if-the-screen-is-dead-after-the-update).
- **After a DSP failure** (a real one, not a skipped file) the top two lines change to "DSP
  failures are common: run the same update again", in place of "Start Update". The update
  does not stop or wait there: the ARM part follows as before, and you start the update again
  after the restart ([If a DSP update fails](../flashing.md#if-a-dsp-update-fails)).
- To make room, "Start Update" is on the top line and the lines for DSP1, DSP2 and ARM are
  one line higher than in Sofar's firmware.

## Cell voltage on the home screen

With a Pylontech battery that sends the cell values, the home screen shows one of them under
the battery arrow: the **highest** cell while the battery is being charged (`H3.23V`), the
**lowest** otherwise (`L3.21V`). That is the cell which reaches its limit first in each
direction. Without cell values nothing is shown there.

![Home screen with the cell voltage](../img/upcoming/home_cell.png)

## Lists wrap around

In every list where you pick a line, Up on the first line goes to the last line and Down on
the last line goes to the first: the main menu, the settings list and the lists below them.
The picture of the main menu above was taken after one press of Up.

Screens that page through data (events, energy statistics, system information) are unchanged.

## Timing mode: a refused entry is explained

The Timing mode editor (*Work Mode Set, Timing Mode*) saves its six values only when OK is
pressed on the last digit, and only if they pass a check. Sofar's firmware answers a failed
check with a general failure text and throws the entries away; the old values silently stay
in force.

Now the screen says what is wrong, and OK takes you back to the editor with your entries as
you typed them and the cursor on the field to correct. Back leaves without saving.

![Refused timing entry](../img/upcoming/timing_refused.png)

| Message | Meaning |
|---|---|
| A charge / discharge time is not a time | hours above 23 or minutes above 59 |
| Power is above 3000 W | |
| Start and end must be different times | a window cannot be switched off by giving it the same start and end; that rule is Sofar's and unchanged |
| The charge and discharge times overlap | one window starts or ends inside the other. A window whose start is later than its end runs past midnight |
| The times are stored, but the mode was not switched | the values were accepted; the inverter did not take the change of work mode |

Two things about this editor that are unchanged and easy to trip over: leaving it before the
last digit discards the entries without a message, and so does the menu time-out.

## Fixed

- **Timing mode: the charge start time changes after every firmware update** (a bug of
  Sofar's boot loader on the older inverter, the one with built-in Wi-Fi). If you use Timing mode, you
  may have seen "Charge Start" at minute 55
  although you set something else: 22:50 turns into 22:55, 06:00 into 06:55. With an end time
  just before that, the window then covers almost the whole day.
  After an update, the boot loader writes a marker into the inverter's settings memory, and
  one copy of it lands on the minutes of the charge start time. The firmware keeps a second
  copy of every setting, and that one stays intact. The Community Edition now notices the
  overwritten value when it starts and restores it from the second copy.
  Found with photos of the stored values before and after an update, and confirmed fixed on
  an inverter. If you set minute 55 yourself, nothing is changed.
- **A silent battery was offered the full current** (Sofar's firmware). When a battery with a
  BMS stops answering, the original replaces the battery's own current limits by the
  configured *Max Charge (A)* / *Max Discharge (A)* after 60 seconds: a battery that had asked
  for 10 A is offered 65 A the moment it falls silent. The Community Edition sends 0 A until
  the battery answers again.
- **Reading the log files over RS485 damaged them** (Sofar's firmware). Sofar's function 0x60
  returns the day, month or year file of the energy statistics. It opened the file in a mode
  that empties it, and returned no data.
- **Two Modbus frames could stop Modbus** (Sofar's firmware). Functions 0x38 and 0x37 store
  and read back a 100-byte block; a full or over-long block made the read-back write far
  beyond its buffer, and the inverter stopped answering on RS485 until a restart. Tried in
  the emulator.
- **A cut-off update file hung the update** (Sofar's firmware). A DSP or battery firmware file
  that ends too early made the controller wait forever. It now reports a failure.
- **Settings list, leftover line** (a bug of Sofar's firmware). After a visit to the second
  page of the settings list, the next change of page did not clear the screen, and line 9 of
  the first page stayed visible below the second page.

## For developers

- **From CE 1.1 the source is no longer kept byte-identical with Sofar's image.** Release CE 1.0
  (tag `v1.0`) is the reference for that: there, the source built with the vendor's compiler
  reproduces V3.60. New changes need no `#ifndef __CC_ARM` guard any more.
- The Community Edition's own code is in `firmware/gcc/port/ce_menu.c`, built `-Os`.
- Flash space: unused code is now left out at link time, and 30 files with non-critical
  pages and reports (auto test, System Information, Energy Statistic, Event List, PCC menu)
  are built `-Os`; everything else stays at `-Og`. With a smaller `mktime` on top, about
  20 KB are free now. How the files were chosen and checked:
  [verification.md](../verification.md), "Files built for size".
- The emulator now models the watchdog (the firmware reboots through it) and its Pylontech
  battery sends the cell frame 0x373.
- The full list is in the [changelog](../../CHANGELOG.md).
