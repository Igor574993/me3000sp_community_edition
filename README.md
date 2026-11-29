# ME3000SP Community Edition

Open, rebuildable firmware for the control board of the **Sofar ME3000SP** battery storage
inverter (the ARM / LPC1768 side: display, menus, settings, battery and meter communication,
logging).

The source was recovered from the vendor's V360 `ARM.bin` by a *matching decompilation*: compiled
with the vendor's compiler it reproduces the original machine code function by function. The
same source also builds with the free Arm GNU Toolchain into a complete image that can replace
the original.

> **Unofficial. Not made, tested or supported by Sofar.** Release 1.0 has been compared with the
> original in an emulator in many ways and **runs on one real inverter (V1 hardware)**; that is
> one device, not a test of every function. Flashing can leave the device unusable and may void
> the warranty. Read [docs/flashing.md](docs/flashing.md) before you do anything with hardware.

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

## What release 1.0 is

The V360 firmware, recompiled, with one bug of the original fixed:

- the original V360 behaviour, from the recovered source,
- the LCD panel detection fixed (see above),
- the undefined-behaviour bugs of the original fixed so that a modern compiler produces the
  code the original relied on (list in [CHANGELOG.md](CHANGELOG.md)),
- a boot screen line "ME3000SP Community Edition" with the version and build date.

It is the base for future changes, not a feature release.

## Quick start

Needs Python 3 (standard library only) and the
[Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) 14.2.Rel1
(`arm-none-eabi-gcc` on PATH, or its `bin` folder in the environment variable `ARM_GCC_BIN`).

```
build.cmd            (Windows)        ./build.sh           (Linux, macOS, Git Bash)
```

This builds the image, runs the static checks and writes the two release packages into
`release/`.

Try it without hardware:

```
python emulator/gui.py --image release/ME3000SP_CE_v1.0_update/ES3000firmware/ARM.bin
```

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

**No intermediate versions are needed.** An inverter on V2.x can take the full release
directly; this was done on a real inverter (V2.90 to the Community Edition in one update).
Earlier advice to go up version by version was wrong: the trouble it tried to avoid came from
the vendor's V3.60 package having no `ARM.hex` ([why that matters](docs/flashing.md#use-armhex)).
Every package of this project has it.

> **Still on V2.x: do not install Sofar's official 3.x firmware.** On V1 hardware it can leave
> you with an almost black screen (the bug described
> [above](#fixed-dark-shifted-screen-on-v1-hardware)), and the hardware version is not easy to
> find out: the firmware does not show it. So do not try: go straight to the Community Edition
> **full release**, which has the fix and is right for either hardware.

**1. Pick the package** from the [releases page](../../releases):

| Inverter is on | Package | Content |
|---|---|---|
| any firmware other than V3.60 | `ME3000SP_CE_v1.0_full.zip` (**full release**) | Community Edition `ARM.hex` / `ARM.bin` + the vendor's unchanged V3.60 `DSPM.bin` and `DSPS.bin` |
| V3.60 already (Sofar's or a Community Edition) | `ME3000SP_CE_v1.0_update.zip` (**community update**) | Community Edition `ARM.hex` / `ARM.bin` only; the DSPs are not touched |

The ARM firmware is built for the V3.60 DSP firmware, so never put the ARM part alone on an
inverter whose DSPs run another version ([why](docs/flashing.md#two-packages)).

**2. Prepare the SD card.** Format it as FAT32. Unzip the package and copy its `ES3000firmware`
folder to the root of the card: `ARM.hex` and `ARM.bin` (the same image in two forms; keep
both), plus the two DSP files in the full release. Nothing else in that folder (no files of
another version).

**3. Start the update.** Put the card into the inverter, open the software update menu (see the
[user manual](reference/manuals)) and choose "Start Update". Do not switch off while it runs.

**4. What you should see** ([details](docs/flashing.md#installing)):

- full release: a result line for each DSP, then the "updating" text for the ARM part;
- community update: "fail (3)" for each DSP, which only means that no DSP file is on the card,
  then the "updating" text for the ARM part;
- about 5 seconds later the inverter restarts, the boot loader programs the ARM firmware, and
  the boot screen shows "ME3000SP Community Edition" with the version.

### If the update fails

**The screen stays dead after the restart**

1. Switch the inverter off completely, **battery and AC**, and leave it off for a
   **full 5 minutes**. Then switch it on again. This alone often brings it back.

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

**One of the DSPs fails, the ARM part succeeds** (typical when coming from V2.x with the full
release): the inverter restarts into the Community Edition while one DSP still has its old
firmware. Leave the card as it is and **start the update again; repeat until both DSP lines
report success**. Then check in the system information menu that both DSPs show the new
version ([background](docs/flashing.md#if-a-dsp-update-fails)).

**Going back to the vendor's firmware**: the same procedure with the vendor's package
([details](docs/flashing.md#going-back)).

More: [recovery without the application](docs/flashing.md#recovery-without-the-application)
(SWD probe, serial loader), [what was verified and what was not](docs/verification.md),
[changes in this release](CHANGELOG.md).

## What is in the repository

| Folder | Content |
|---|---|
| [`firmware/`](firmware/) | The ARM source (`src/`), the GCC port and linker files (`gcc/`), and every script to build, check and analyse it (`tools/`) |
| [`emulator/`](emulator/) | LPC1768 emulator in pure Python with the front panel (LCD, keys, LEDs), a simulated DSP and battery; runs the original and the rebuilt image |
| [`reference/`](reference/) | The original V360 firmware files and the vendor documents the work is based on; older versions (V290, V300) for reference only. See [reference/README.md](reference/README.md) |
| [`docs/`](docs/) | Project documentation |
| `release/` | Created by the build; not in git |

## Documentation

| | |
|---|---|
| [docs/building.md](docs/building.md) | Tools, build commands, layouts, version number |
| [docs/flashing.md](docs/flashing.md) | How the update works, what to put on the SD card, risks, recovery |
| [docs/verification.md](docs/verification.md) | How the rebuilt image was compared with the original, and what is not proven |
| [docs/releasing.md](docs/releasing.md) | Steps to publish a new version |
| [docs/repository.md](docs/repository.md) | Layout in detail and where each kind of information lives |
| [firmware/docs/](firmware/docs/) | What was learned about the device: architecture, menus, settings, EEPROM map, battery types, protocols |
| [firmware/README.md](firmware/README.md) | The matching decompilation: method, tools, compiler rules |
| [firmware/gcc/README.md](firmware/gcc/README.md) | The free-toolchain build in depth |
| [emulator/README.md](emulator/README.md) | The emulator |

## Status

| | |
|---|---|
| Source vs original (vendor compiler) | 1377 of 1424 functions byte-identical, 17 differ in register choice only (proven), 30 tested equivalent |
| GCC image vs original (emulator) | same screens, same EEPROM content, 664 hardware registers written with the same values, all DSP frames identical |
| On hardware | installed and running on one inverter (V1 hardware), also by a direct update from V2.90 with the full release; display fix confirmed there. Not a full function test |

## Legal

This is an independent interoperability and repair project. "Sofar" and "ME3000SP" are names of
their owner and are used only to say what the firmware is for. The files in `reference/` and the
third-party components inside the firmware (uC/OS-II, FatFs, NXP LPC17xx driver library) belong
to their respective owners. No licence file has been chosen for the project's own scripts and
documentation yet.
