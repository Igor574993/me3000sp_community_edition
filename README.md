# ME3000SP Community Edition

Open, rebuildable firmware for the control board of the **Sofar ME3000SP** battery storage
inverter (the ARM / LPC1768 side: display, menus, settings, battery and meter communication,
logging).

The source was recovered from the vendor's V360 `ARM.bin` by a *matching decompilation*: compiled
with the vendor's compiler it reproduces the original machine code function by function. The
same source also builds with the free Arm GNU Toolchain into a complete image that can replace
the original.

> **Unofficial. Not made, tested or supported by Sofar.** Release 1.0 has been compared with the
> original in an emulator in many ways, but **has not yet been run on a real inverter**. Flashing
> can leave the device unusable and may void the warranty. Read [docs/flashing.md](docs/flashing.md)
> before you do anything with hardware.

## What release 1.0 is

The V360 firmware, recompiled, with no change in function:

- the original V360 behaviour, from the recovered source,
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

**Recommended route if the inverter is not on V3.60 yet: two steps.**

1. Update to the vendor's own ("vanilla") V3.60 first: the three files in
   [`reference/firmware_V360/ES3000firmware`](reference/firmware_V360/ES3000firmware).
2. Check that everything works as before: display, battery communication, charging and
   discharging, the meter / CT readings, your settings.
3. Only then install the Community Edition with the **community update** package.

That way a problem can be told apart: if something is wrong after step 1, it is the vendor's
V3.60 or the update itself, not the Community Edition; and step 3 then changes only the ARM
firmware and leaves the DSPs alone. The full release does both at once and is there for those
who want a single step.

**1. Pick the package** from the [releases page](../../releases):

| Inverter is on | Package | Content |
|---|---|---|
| any firmware other than V3.60 | `ME3000SP_CE_v1.0_full.zip` (**full release**) | Community Edition `ARM.bin` + the vendor's unchanged V3.60 `DSPM.bin` and `DSPS.bin` |
| V3.60 already (Sofar's or a Community Edition) | `ME3000SP_CE_v1.0_update.zip` (**community update**) | Community Edition `ARM.bin` only; the DSPs are not touched |

The ARM firmware is built for the V3.60 DSP firmware, so never put the ARM part alone on an
inverter whose DSPs run another version ([why](docs/flashing.md#two-packages)).

**2. Prepare the SD card.** Format it as FAT32. Unzip the package and copy its `ES3000firmware`
folder to the root of the card. Nothing else in that folder (no `.hex` files, no files of another
version).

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

**A DSP line shows "Fail (8)"** (a data record was not acknowledged): start the update again.
If it keeps failing on the second DSP, update the DSPs one per run: a card with `ARM.bin` and
`DSPS.bin` only, then, if needed, one with `ARM.bin` and `DSPM.bin` only
([background](docs/flashing.md#if-a-dsp-update-fails)).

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
| [`reference/`](reference/) | The original V360 firmware files and the vendor documents the work is based on; an older version (V290) for comparison only. See [reference/README.md](reference/README.md) |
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
| On hardware | **not yet tested** |

## Legal

This is an independent interoperability and repair project. "Sofar" and "ME3000SP" are names of
their owner and are used only to say what the firmware is for. The files in `reference/` and the
third-party components inside the firmware (uC/OS-II, FatFs, NXP LPC17xx driver library) belong
to their respective owners. No licence file has been chosen for the project's own scripts and
documentation yet.
