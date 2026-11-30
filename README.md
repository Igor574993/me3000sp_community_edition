# ME3000SP Community Edition

Open, rebuildable firmware for the control board of the **Sofar ME3000SP** battery storage
inverter (the ARM / LPC1768 side: display, menus, settings, battery and meter communication,
logging).

It is Sofar's V3.60 firmware, rebuilt from recovered source, with faults of the original fixed
and with functions the original does not have. This page is for owners who want to install it.
If you want to build it, change it, run it in the emulator or read how it was reverse
engineered, go to **[For developers](docs/developers.md)**.

> **Unofficial. Not made, tested or supported by Sofar.** The firmware has been compared with
> the original in an emulator in many ways. On hardware it runs on **one real inverter (V1
> hardware)**: release 1.0 and test builds of 1.1. That is one device, not a test of every
> function, and several functions of 1.1 have only run in the emulator
> ([which ones](docs/whats-new-1.1.md)). Flashing can leave the device unusable and may void
> the warranty. Read [docs/flashing.md](docs/flashing.md) before you do anything with
> hardware.

## New in release 1.1

**[What is new, with screenshots](docs/whats-new-1.1.md).**

- a **Community Extras** menu, with **Reboot Device** and **Easy Password Entry** (enter the
  password once, then just press OK),
- **Pylontech Details**: lowest and highest cell voltage and temperature, limits and alarms of
  a Pylontech battery, also on the home screen,
- optional **Pylontech Protections**: stop charging or discharging by the highest / lowest
  cell voltage ([why this matters](docs/pylontech-battery-protections.md)),
- **Pause Battery Current**: set charging and discharging to 0 A from the menu, for example
  before switching breakers; the battery is also set to 0 A before a reboot and before an
  update of the ARM firmware,
- an optional **SD Card Event Log**: a file per day with every event and state change (the
  vendor's firmware has this writer, but it never runs),
- **faster updates between Community Editions**: the inverter recognises a Community Edition
  file and offers to skip the DSP update when the DSPs are already up to date; the update
  screen says what to do if the screen stays dead afterwards,
- fixes for faults of the vendor's firmware: a battery that stops answering was offered the
  full current, two Modbus frames could stop Modbus, reading the log files over RS485 damaged
  them, a cut-off update file hung the update, the Timing mode start time changed after every
  update,
- lists that wrap around from the first line to the last.

[![Pylontech Details](docs/img/upcoming/pylontech_1.png)](docs/whats-new-1.1.md)

## Coming in the next release (1.2)

**[See what is coming](docs/upcoming.md).** Already in the source, not in a released package
yet:

- the update menu says **Update(This Inverter)** in place of the cryptic *Update(PCS)*,
- **"Run firmware update again"** on the home screen under "Communicate Fail", the state an
  inverter can start in after a failed DSP update,
- **the reason for a standby** on the home screen: Discharge Depth reached, battery full, outside
  the Timing windows and so on; and the reason when Sofar's firmware charges on its own.

[![Standby with its reason](docs/img/upcoming/standby_reason.png)](docs/upcoming.md#why-it-is-in-standby)

## Fixed: dark, shifted screen on V1 hardware

On inverters with V1 hardware the vendor's 3.x firmware can start with an **almost black
screen**: the text is only visible from a steep angle and the picture sits about a third of the
screen to the right, with its right part cut off.

This is a bug in Sofar's firmware, and the Community Edition fixes it. The firmware supports two
LCD panels and decides which one is fitted by reading one pin at start-up. It reads the pin a
few microseconds after switching it to input, before the line has reached its level. On V1
hardware it then picks the wrong panel: a column offset of 72 pixels and a contrast voltage
that is too high. The Community Edition waits 50 ms before it reads the pin. Confirmed on a
real inverter: the same device shows a normal screen with the fixed image.

## What it is

Release 1.0 was the V360 firmware recompiled with one bug fixed: the base for everything that
follows. Release 1.1 adds the functions listed above. Both contain:

- the original V360 behaviour, from the recovered source, wherever the
  [changelog](CHANGELOG.md) does not list a change,
- the LCD panel detection fixed (see above),
- the undefined-behaviour bugs of the original fixed so that a modern compiler produces the
  code the original relied on,
- a boot screen line "ME3000SP Community Edition" with the version and build date.

## How to update the firmware

Read [docs/flashing.md](docs/flashing.md) once before the first update: it explains how the
update works, the risks and what is not known.

**Before anything else**

1. **Find out which firmware version the inverter runs now** (system information menu: software
   version, DSP1 and DSP2 version) and write it down.
2. **Download that exact version first** and keep it on a second SD card. Vendor firmware
   packages of many versions are collected here:
   [firmware archive (Google Drive)](https://drive.google.com/drive/folders/1-AcNeoWvFcYnqnImUBnOYreo2CHbupfR).
   It is the way back if you want the old state again.

**No intermediate versions are needed.** An inverter on V2.x can take the package directly;
this was done on a real inverter (V2.90 to the Community Edition in one update). The package
contains `ARM.hex`, which the vendor's V3.60 package lacks
([why that matters](docs/flashing.md#use-armhex)).

> **Still on V2.x: do not install Sofar's official 3.x firmware.** On V1 hardware it can leave
> you with an almost black screen (the bug described
> [above](#fixed-dark-shifted-screen-on-v1-hardware)), and the hardware version is not easy to
> find out: the firmware does not show it. So do not try: go straight to the Community
> Edition, which has the fix and is right for either hardware.

**1. Get the package** from the [releases page](../../releases): `ME3000SP_CE_v1.1.zip`. There
is one package, the same for every inverter. It holds the Community Edition `ARM.hex` /
`ARM.bin` and the vendor's unchanged V3.60 `DSPM.bin` and `DSPS.bin`: the ARM firmware is
built for the V3.60 DSP firmware, so the two come together
([why](docs/flashing.md#the-package)).

**2. Prepare the SD card.** Format it as FAT32. Unzip the package and copy its `ES3000firmware`
folder with its four files to the root of the card: `ARM.hex` and `ARM.bin` (the same image in
two forms; keep both), `DSPM.bin` and `DSPS.bin`. Nothing else in that folder (no files of
another version).

**3. Start the update.** Put the card into the inverter. Press Back for the main menu, choose
*Software Update*, enter the password **0715** and press OK on the first line, *Update(PCS)*
(PCS is the inverter itself). Do not switch off while it runs.

**4. What you should see** ([details](docs/flashing.md#installing)):

- a result line for each DSP, then the "updating" text for the ARM part. The DSP part takes
  several minutes;
- if the inverter already runs a Community Edition 1.1 or later and both DSPs are on V3.60:
  first a screen saying that no DSP update is needed, with "Skip DSP update" selected. Press
  OK; the DSP lines then read "skipped (up to date)" and the update takes seconds;
- about 5 seconds later the inverter restarts, the boot loader programs the ARM firmware, and
  the boot screen shows "ME3000SP Community Edition" with the version.

### If the update fails

**The screen stays dead after the restart**

1. Switch the inverter off completely, **BOTH the AC and the battery**, and leave it off for
   a **full 5 minutes**. Then switch it on again. This alone often brings it back.

   > **Wait the whole 5 minutes.** A short power cycle does not help: it has been observed
   > that after a brief off-and-on the screen stays dead and the device looks permanently
   > bricked, while the same device started normally after 5 minutes without power.

2. If the screen is still dead: take the card out, format it as FAT32 on a PC, copy the
   `ES3000firmware` folder again, put it back and restart the inverter. The inverter is known to
   corrupt the card now and then, and it does not start with a corrupted card.

**The ARM update does not take** (the old version is still there after the restart, or the
screen stays dead even after the steps above): make sure `ARM.hex` is on the card. If you used
the vendor's official V3.60 package, use the V3.60 files of this project instead
([`reference/firmware_V360/ES3000firmware`](reference/firmware_V360/ES3000firmware)): the same
firmware, with the `ARM.hex` the official package does not have
([why](docs/flashing.md#use-armhex)).

**One of the DSPs fails, the ARM part succeeds** (typical when coming from V2.x): the
inverter restarts into the Community Edition while one DSP still has its old
firmware. Leave the card as it is and **start the update again; repeat until both DSP lines
report success**. Then check in the system information menu that both DSPs show the new
version ([background](docs/flashing.md#if-a-dsp-update-fails)). If the home screen shows
"Communicate Fail" after such an update, that is the same case: run the update again.

**Going back to the vendor's firmware**: the same procedure with the vendor's package
([details](docs/flashing.md#going-back)).

More: [recovery without the application](docs/flashing.md#recovery-without-the-application)
(SWD probe, serial loader), [what was verified and what was not](docs/verification.md),
[changes in this release](CHANGELOG.md).

## Try it without an inverter

The [releases page](../../releases) also has `ME3000SP_CE_v1.1_emulator.zip`: the emulator of
this project with the 1.1 firmware in it. Unzip it anywhere and start `run.cmd` (Windows) or
`sh run.sh`; it needs Python 3 and nothing else. It shows the front panel (display, keys, LEDs)
with a simulated power stage and battery, so you can walk through the menus before you decide
to flash. It is a model, not the inverter: do not judge from it how a real device behaves.
That zip is not for the SD card.

## More for users

| | |
|---|---|
| [docs/flashing.md](docs/flashing.md) | How the update works, what to put on the SD card, risks, recovery |
| [CHANGELOG.md](CHANGELOG.md) | What is different from Sofar's V3.60 |
| [docs/whats-new-1.1.md](docs/whats-new-1.1.md) | What release 1.1 adds, with screenshots: Community Extras menu, Pause Battery Current, Pylontech cell details and protections, SD card event log, easy password entry, the update screens, fixes |
| [docs/upcoming.md](docs/upcoming.md) | What is in the source for the next release, 1.2 |
| [docs/pylontech-battery-protections.md](docs/pylontech-battery-protections.md) | How the inverter decides when to stop charging and discharging a Pylontech battery, where that is weak, and what the Community Edition adds |
| [reference/manuals](reference/manuals) | The vendor's user manual |

## For developers

Building from source, the emulator, how the firmware was reverse engineered, how the rebuilt
image was checked against the original: **[docs/developers.md](docs/developers.md)**.

## Legal

This is an independent interoperability and repair project. "Sofar" and "ME3000SP" are names of
their owner and are used only to say what the firmware is for. The files in `reference/` and the
third-party components inside the firmware (uC/OS-II, FatFs, NXP LPC17xx driver library) belong
to their respective owners. No licence file has been chosen for the project's own scripts and
documentation yet.
