# New in CE 4.0

What release CE 4.0 adds to [release CE 1.8](whats-new-1.8.md). How to install it:
[step-by-step guide](flashing.md). The firmware calls itself **CE 4.0** on the boot screen, under
*Community Extras → System Information*, and for the first minute on the home screen.

> **CE 4.0 is the release after CE 1.8.** Only the number changes: some owners read "1.8" as older than Sofar's
> 3.64, and it is the other way round. There is no CE 1.9, 2 or 3. CE 4.0 is still the Community Edition, built
> from Sofar's V3.64, **not a Sofar version**, and it installs the same way as before. Everything marked
> "from CE 1.x" in the documents is in it.

> **Coming from CE 1.6, 1.7 or 1.8, the DSPs stay as they are.** CE 4.0 carries the same V3.64 DSP files, so
> the update offers *Skip DSP update*: leave it selected
> ([from one Community Edition to the next](flashing.md#from-one-community-edition-to-the-next)).
> Coming from Sofar's firmware or from CE 1.5 or older, the update writes the DSPs.

| | |
|---|---|
| [Update files checked](#the-firmware-files-are-checked-before-an-update) | the files on the card are read completely before an update; a warning when one is damaged |
| [Battery messages](#the-batterys-own-protection-messages) | the battery's own protections (over voltage, too hot, ...) named on the home screen, with the module |
| [SD card log](#the-sd-card-log-says-what-the-community-edition-did) | what the Community Edition stopped or changed by itself, and when it ended |
| [Two more boot loaders](#two-more-boot-loaders-known) | known as 2.0: no "?" and no needless warning, the second chance after an update works |
| [Why it restarted](#why-did-the-inverter-restart) | *Community Extras → System Information*, page 3: why the controller last started, and how long it had run |
| [Work modes explained](work-modes.md) | a new page: every work mode in plain words, with examples |

The list of all changes is in the [changelog](../CHANGELOG.md).

> **Tried on real inverters:** test builds with the update file check and with the battery messages ran on one
> older and one newer inverter. The SD card log lines, the restart reason and the two boot loaders were tested in
> the emulator. [Reports](../../../issues) are welcome.

## The firmware files are checked before an update

*Software Update → Update(This Inverter)* now reads the firmware files on the SD card completely before anything is
changed, and warns when something is wrong with them. Before, it only looked whether the right file is there.

This matters most on older inverters (boot loader 1.0). If a line of `ARM.hex` is damaged, for example by a bad card
or an interrupted copy, that boot loader leaves the line out without a message and starts the broken firmware.
After that it no longer looks at the card, so a good card may not repair it.

| While it reads (5 to 6 seconds) | A damaged file |
|---|---|
| ![Checking the files](img/upcoming/update_checking.png) | ![Warning: ARM.hex is damaged](img/upcoming/update_file_damaged.png) |

| Warning | Meaning |
|---|---|
| "damaged, or not for this inverter" | the file the inverter would install is damaged, incomplete, or no firmware for this controller |
| "cannot be read" | the card gives errors, or was taken out |
| "not the same firmware" | `ARM.hex` and `ARM.bin` do not hold the same firmware: one is damaged or from another version |
| "could not be checked" | the card was too slow (more than 30 seconds), or the inverter was busy |

It is only a warning: *Cancel* is selected, **Update anyway** goes on. Back ends the check. The inverter keeps
talking to the battery while the files are read.

What it cannot see:

- damage in `ARM.bin` when `ARM.hex` is not on the card: `ARM.bin` has no checksums. Every package of
  this project has both files. A newer inverter (it installs `ARM.bin`) gets no warning either when both files are
  damaged and the damage in `ARM.bin` does not show by itself;
- a card that fails later, while the boot loader reads it;
- an intact file with a firmware that does not work, and damage in the DSP files;
- an update started from Sofar's firmware or from CE 1.8 or older: the check is in the firmware that is running.

Tested in the emulator and, as a test build, on one older and one newer inverter.

## The battery's own protection messages

A battery protects itself when something is wrong, for example when a cell is too full or too cold. Until now the
home screen did not say so: there was at most the red light and an entry such as "BMS Low Voltage" in the Event List,
and for over voltage not even that. Now the second line of the home screen names it, and
*Module State* (*Stack Details* page 1, then OK) says since when:

| Home screen | Module State |
|---|---|
| ![Home screen, Battery: over voltage](img/upcoming/battery_message_home.png) | ![Module State with the message and its time](img/upcoming/battery_message_module_state.png) |

| Message | What the battery reports |
|---|---|
| Battery: internal fault | a fault inside a module (with a module number above 9: "module fault") |
| Battery: over voltage | a cell or the battery is too full; charging is switched off |
| Battery: under voltage | a cell or the battery is too empty; discharging is switched off |
| Battery: too hot / too cold | outside its temperature limits |
| Battery: over current | charged or discharged with too much current |

- It is for batteries set up as **type PYLON**: Pylontech, and others that use the same protocol (EcoWorthy; it does not
  report over voltage).
- **With the module's number, if the battery sends it:** "Battery 5: too hot" is module 5, counted from the master (1).
  Pylontech's newer firmware does (read from the US5000's V2.3); EcoWorthy does not, then it is only "Battery: too hot".
  With several modules in trouble it names one of them. Without a number the battery did not say which module it is.
- The message stays for 10 seconds after the battery is fine again. With several at once, the most important one is shown.
- If there is an SD card in the inverter, two lines go to the event log of the day, also when *SD Card Event Log* is off:
  one when it comes, with cell voltages, temperatures, current and SOC, and one with the time it ended. At most ten
  messages an hour.
- **The red light is on as long as the message is there**, now also for over voltage. Over voltage does not mean that the
  inverter is broken: the battery has switched charging off because a cell is too full. If it comes often, switch on *Soft charge*
  and *Cell Volt protections* (*Community Extras → Pylontech Batteries*).
- A red light without a "Battery" message: look at the *Event List* or at *Stack Details* page 3. A temperature warning, for
  example, switches the light on, as with Sofar's firmware.
- **It only shows and records.** Charging and discharging work as before.
- The battery's warnings are not shown here, because they can come and go with every charge. They are on *Stack Details* page 3.

Also corrected: *Stack Details* page 3 said "Errors none" when a module had an internal fault (now SYS) and
"Warnings none" when a module did not answer the master battery (now COM).

The messages were tested in the emulator. A test build with them ran on one older and one newer inverter.

## The SD card log says what the Community Edition did

"Why did the battery stop charging last night?" With **SD Card Event Log** on (*Community Extras*; it is off by default) the
file of the day now also has a line when the Community Edition itself stops or changes something, and when that is over:

| What | Examples |
|---|---|
| Cell Volt protections | `CE cell limit: charging off at cell 3.553V (limit 3.550V)`<br>`CE cell limit: charging allowed again after 34 min at cell 3.402V` |
| Soft charge, the rest after a charge | `CE Soft charge: rest (all cells full) cells 3.448 3.471V`<br>`CE Soft charge: rest over after 95 min at SOC 94` |
| Run Once | `CE Run Once: charge 2000W until 14:05`<br>`CE Run Once: ended after 60 min (SOC limit)` |
| Pause Battery Current | `CE battery current paused`<br>`CE battery current normal again after 3 h` |
| RS485 bus guard | `CE RS485 bus guard acted 3 times since the start` |
| Start of the inverter's controller | `CE log: inverter started (DSP link lost after 3d 04h)`: why, see below |

- The file is `Event/Ev_yy-mm-dd.csv` in the folder of the year. Each line starts with the time; the usual readings follow the text.
- "(at start)": it was already on when the controller started. "(since 14:05)": the line was written later than it began,
  for example because the log was switched on later. "(at 14:05)" at an end: the card was out when it ended.
- "Block ended (...)" instead of "allowed again": the cell limit ended for another reason, for example "(no cell data)",
  "(limit changed)", "(switched off)" or "(EPS)": during EPS this limit does not switch the battery off.
- "Allowed again" means that the cell limit no longer holds the battery. Soft charge may still let it rest; then that line follows.
- At most ten such actions an hour are written, and one line an hour about the RS485 bus guard. Nothing is written in the first minute.
- It only records. **Faults are recorded also with the log off**: a low cell during EPS (backup) and the battery's own protection messages.

Tested in the emulator only so far.

## Two more boot loaders known

Owners shared two boot loaders that CE 1.8 showed as unknown (**?**): `FFE9C95E` and `E31D6B26`. Both turned out to be
Sofar's boot loader 2.0 built again: they install the same file and behave the same when an update goes wrong.
*Community Extras → System Information*, page 2, now shows **2.0** for them, the update check knows that they install `ARM.bin`, and the
end of an update after 45 seconds works as on other 2.0 inverters: if a new firmware fails at its start, the
inverter installs it from the card again. With CE 1.8 the update was ended at once on them.

One of them came from an older inverter with built-in Wi-Fi: the outside of the inverter does not tell the boot
loader. Page 2 does. Thank you for sharing them! [More](bootloader.md#the-builds-of-v2)

## Why did the inverter restart?

The menu line *Community Extras → Build Information* is now called **System Information**. Its first page keeps the
title "Build Information", page 2 is now titled "Boot Loader", and there is a third page, **Restarts** (press Down
twice, or Up once). It says how long the controller has run, why it last started and how long it had run before,
and how often the RS485 bus guard had to free the bus since the start. (Not to be confused with *System Information*
in the main menu: that one is Sofar's and unchanged.)

![System Information, page 3: Restarts](img/upcoming/build_info_restart.png)

| Last restart | Meaning |
|---|---|
| power on | the inverter was switched on (or had no power at all) |
| power dip | the supply of the controller dropped for a moment |
| Reboot Device | *Community Extras → Reboot Device* |
| update | the first start after a firmware update from the SD card |
| serial update | the first start after an update over the serial port |
| daily restart | Sofar's own restart once a day, in Wait at night |
| DSP link lost | Sofar's restart after 60 seconds without contact to the power part (DSPs) |
| Back+OK+Up | the restart with the keys: Back and OK held, then Up |
| watchdog | the controller hung and its watchdog restarted it |
| crash | a fault of the controller; the watchdog restarted it |
| reset pin | the reset line of the controller |
| unknown | none of these could be told |

"Running for" and "Uptime before" are `45 min`, `13h 20min` or `3d 04h`; `--` when it is not known, for example after the power was
off. "Last restart" and "Uptime before" can also be read over RS485, registers
[0x1288 and 0x1289](rs485-modbus.md#why-it-restarted-0x1288-0x1289), and with *SD Card Event Log* on the start line in
the log says it too.

This only shows what happened: it does not change any restart. Sofar's daily restart and the restart after a lost DSP
link work as before. Tested in the emulator only so far.
