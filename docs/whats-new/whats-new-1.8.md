# New in CE 1.8

What release CE 1.8 adds to [release CE 1.7](whats-new-1.7.md). How to install it:
[step-by-step guide](../flashing.md). The firmware calls itself **CE 1.8** on the boot screen, under
Build Information, and for the first minute on the home screen.

> **Coming from CE 1.6 or 1.7, the DSPs stay as they are.** CE 1.8 carries the same V3.64 DSP files, so
> the update offers *Skip DSP update*: leave it selected
> ([from one Community Edition to the next](../flashing.md#from-one-community-edition-to-the-next)).
> Coming from Sofar's firmware or from CE 1.5 or older, the update writes the DSPs.

| | |
|---|---|
| [Warning before an update](#a-warning-before-an-update-that-is-likely-to-brick) | when the file your inverter needs is not on the card, before anything is changed |
| [A second chance for updates](#updates-a-second-chance-on-newer-inverters) | on newer inverters, a new firmware that crashes at its start is installed again from the card |
| [Run Once Mode](#run-once-mode-new-work-mode) | charge or discharge for a set time from now, then back to the previous work mode |
| [Module State](#stack-details-modules-that-turned-charging-or-discharging-off) | which Pylontech modules have turned charging or discharging off |
| [Wi-Fi Link](#cut-the-wi-fi-link) | cut the inverter off from its Wi-Fi module |
| [Boot loader](#build-information-the-boot-loader) | its version in Build Information; [share yours](../bootloader.md#share-an-unknown-boot-loader) if it is unknown |
| [EcoWorthy batteries](#per-module-details-clearer-no-answer) | honest values on the screen, and a [page for owners](../ecoworthy-batteries.md) |
| [Emulator](#emulator-the-battery-module-by-module) | the battery module by module, an EcoWorthy battery, twice as fast |

The list of all changes is in the [changelog](../../CHANGELOG.md).

> **Tried on real inverters:** CE 1.8 was installed on one older and one newer inverter. Tried there: the warning
> before an update, *Reboot Device* right after an update on the newer inverter, a Run Once run, and saving a
> boot loader to the card. The second installation after a crash, Module State and Wi-Fi Link were tested in the
> emulator only. [Reports](../../../../issues) are welcome.

## A warning before an update that is likely to brick

Sofar's 3.60 and 3.64 downloads have no `ARM.hex`, and an older inverter (boot loader 1.0) installs
nothing else: it erases its firmware and the screen stays blank until a card with `ARM.hex` is put in.
*Software Update → Update(This Inverter)* now looks at the card first, before anything is changed, and
warns:

| Page 1 | Page 2 |
|---|---|
| ![Warning, page 1](../img/upcoming/update_warning_1.png) | ![Warning, page 2](../img/upcoming/update_warning_2.png) |

It is only a warning: **Update anyway** goes on with the update. *Cancel* and Back change nothing.

| `ES3000firmware` on the card has | Older inverter (boot loader 1.0) | Newer inverter (boot loader 2.0) | Boot loader not known ("?") |
|---|---|---|---|
| `ARM.hex` and `ARM.bin` | no warning | no warning | no warning |
| only `ARM.bin` (Sofar 3.60 / 3.64 as downloaded) | **warning**: `ARM.hex` is missing | no warning, it installs `ARM.bin` | **warning**: one of two is missing |
| only `ARM.hex` | no warning, it installs `ARM.hex` | no warning, it installs `ARM.hex` | **warning**: one of two is missing |
| neither | **warning**: no firmware file found; the update would fail and the old version stays | the same | the same |
| `ARM.hex` empty (0 bytes), `ARM.bin` good | **warning**: `ARM.hex` is missing or empty | no warning, it installs `ARM.bin` | **warning**: one of two is missing or empty |
| `ARM.bin` empty (0 bytes), `ARM.hex` good | no warning, it installs `ARM.hex` | **warning**: `ARM.bin` is empty | **warning**: one of two is missing or empty |
| one empty, the other empty or missing | **warning** | **warning** | **warning** |
| no card in the inverter | no warning; "SD Card Fault!", nothing is changed | the same | the same |

It looks only at which files are there and that they are not empty, not at what is in them. And it can only
warn when the update is started from this Community Edition or a later one: Sofar's firmware does not.

## Updates: a second chance on newer inverters

After an update from the SD card, the new firmware now has to run for **45 seconds** before the update counts as
finished. Until now it counted within the first second.

This helps inverters with boot loader 2.0 (port for a Wi-Fi stick): if the new firmware crashes or
restarts in that time, the boot loader installs from the SD card again, so a good file on the card
repairs it. If it hangs without a restart, switch off both the AC and the battery and on again: the card is
then installed again. (Read from the code of the boot loader and tested in parts in the emulator; a crash
was not provoked on an inverter.) On older inverters nothing changes; their boot loader ends the update itself.
Nothing changes either with a boot loader this project does not know ("?" in Build Information).

**Do not switch off or take the card out until the new version is on the screen.** The inverter may be
installing, also while the screen is blank or frozen: give it 10 minutes. If it is still blank then, see
[the rescue](../unbricking.md#the-rescue). Once the new version is on the screen, the card is no longer needed.
If a newer inverter is switched off within the
first 45 seconds, it installs from the card once more. That does no harm as long as the card is in and good. *Community Extras → Reboot
Device* ends the update first, so it is a normal restart at any time. (The restart by keys, Back + OK held and
then Up, does not: use it when the menus of the new firmware do not work.)

## Run Once Mode (new work mode)

*Enter Setting → Work Mode Set → Run Once Mode*: charge or discharge the battery at a set power for
a set time, starting now. Set **Direction** (Charge / Discharge), **Power** (1..3000 W), **Time**
(0:01..24:00), **Stop at SOC** (optional: a charge stops at or above it, a discharge at or below)
and **Then**, what happens at the end: **Back to** the work mode in use before (the default, for
example Auto), or **Standby** until you choose another work mode. **Start** begins the run; while
it runs the screen shows the end time, the minutes left and the battery power (with the reason
when no current flows), and **Stop** ends it early: with *Back to*, the inverter returns to that
work mode at once. Choosing another work mode during a run (menu or Modbus) ends the run; *Then* is
not applied. The home screen shows "Run Once: 0:41 left" on its second line while nothing more
important is shown there.

| Set up | Running | Home screen |
|---|---|---|
| ![Run Once Mode, set up](../img/upcoming/run_once.png) | ![Run Once Mode, running](../img/upcoming/run_once_running.png) | ![Home screen during a run](../img/upcoming/run_once_home.png) |

Good to know:

- **A restart does not end a run** (power cut, Sofar's daily restart): it goes on until its end time. If the
  end time passed meanwhile, the run is over and *Then* applies at the start.
- **EPS (backup) comes first.** While the inverter supplies the backup output, a run does not charge or discharge
  (the inverter does what it does in Auto), its time goes on, and Start is refused.
- **The battery's protections stay on**: cell limits, Soft charge and Pause act as in every work mode.
- **Sofar's own rules stay on too**, during a run and in the standby after it, as in Timing Mode: force charge at
  a low SOC or voltage, the charge after 24 hours of standby, and the Discharge Depth (a discharge stop SOC below
  it is refused at Start).
- **The end is a time of the inverter's clock.** Setting the clock forward ends a run early. Setting it back
  makes a run one minute longer at most (more only if the inverter also restarts during that run); set to a time
  before the start, it ends the run.
- **Going back** to an older version or to Sofar's firmware: a work mode left on Run Once becomes Auto.
- **Home Assistant, sofar2mqtt and other Modbus clients**: Passive commands get "invalid mode" during a run,
  until the work mode is Passive again. Register 0x1200 reads 5 (apps may show an unknown mode). Run Once cannot be
  started over Modbus.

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

![Module State, one module has turned charging off](../img/upcoming/module_state.png)

- A module with charging off near full is normal: it turns charging on again once the cell has
  dropped or the battery discharges.
- *Cycles (average)* moved to page 2, whose OK no longer opens *Per-Module Details* (that goes
  through Module State now).

Older Pylontech firmware and EcoWorthy (Pace) batteries do not send 0x372: Module State shows "--".

New page for owners: [EcoWorthy batteries](../ecoworthy-batteries.md): the settings to use, why
Soft charge matters more on them, and the 24-hour sleep of a single pack.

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

![Wi-Fi Link, cut](../img/upcoming/wifi_link.png)

Not changed: RS485 (meters, sofar2mqtt and other Modbus clients) and the update from the SD card.
The module stays powered and keeps asking; the screen shows when it was last heard. Sofar's boot
loader is not part of the Community Edition and does not know this setting. Neither of the [two known
ones](../bootloader.md) takes a file from the module unless the firmware has asked for it, and with the link cut it does not.

## Build Information: the boot loader

*Community Extras → Build Information* has a second page: press Down (or Up). It shows the
version and a checksum (CRC-32) of Sofar's boot loader, the program that installs firmware from
the SD card, and the free memory (as on page 1). Two boot loaders are known:

| Version shown | CRC | Inverter |
|---|---|---|
| **1.0** | 5B677999 | older, Wi-Fi module inside. Installs `ARM.hex` |
| **2.0** | 632F017E | newer, port for a Wi-Fi stick. Installs `ARM.bin`, and is safer in most cases when an update goes wrong |
| **?** | anything else | not known yet: please [share it](../bootloader.md#share-an-unknown-boot-loader) |

With an unknown boot loader this page says "You have an unknown boot loader. Press OK to share it with the
community": **OK** saves it to the SD card, as `BOOT-<CRC>.BIN`. With a known one nothing is offered.
[What to do with the file](../bootloader.md#share-an-unknown-boot-loader).

The numbers are this project's: both boot loaders call themselves "V100"
([how they work](../bootloader.md)).

## Per-Module Details: clearer "No answer"

When the battery does not answer, the screen now says that only some batteries send per-module
data (newer Pylontech firmware) and most others do not. Reported with an EcoWorthy 314 Ah: it
speaks Pylontech CAN and shows the min / max cell voltages, but sends no per-module data.

*Stack Details* shows "Cycles (average) --" (page 2) instead of 0 for batteries that do not report a
cycle count, as this EcoWorthy, and "SOH --" (page 1) when an EcoWorthy reports 100 % (its BMS always sends
100, so the number means nothing). Page 3's last row is now **Master battery**: the two ID letters the
battery sends and its firmware version, "PN, V2.3" on a recent Pylontech, "pN" on an EcoWorthy (a
Pace BMS, whose firmware has no code to answer module requests). With "pN" the "No answer" screen
says so.

## Emulator: the battery, module by module

The emulator's battery tab is now a table with one row per module: model, SOC, temperature,
lowest and highest cell, and a condition (OK, charging off, offline, a protection ...). Everything
the battery sends follows from the rows, so *Stack Details*, *Module State* and *Per-Module
Details* agree with each other. Buttons set all modules to normal or to faults, or give the
selected modules a high or low cell. See [the emulator's README](../../emulator/README.md).

The emulator can also be an **EcoWorthy 314 Ah** battery that behaves as the real one does: the
frames it sends and when, its own limits and protections (a fast full charge ends with a cell
over-voltage trip), packs dropping off, and the 24-hour sleep of a single pack.

It also runs about twice as fast as before, with the same results.
