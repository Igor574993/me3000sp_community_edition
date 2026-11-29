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

## Which package to flash

| Inverter is on | Package | Content |
|---|---|---|
| any firmware other than V3.60 | `ME3000SP_CE_v1.0_full.zip` (**full release**) | Community Edition `ARM.bin` + the vendor's unchanged V3.60 `DSPM.bin` and `DSPS.bin` |
| V3.60 already (Sofar's or a Community Edition) | `ME3000SP_CE_v1.0_update.zip` (**community update**) | Community Edition `ARM.bin` only; the DSPs are not touched |

The ARM firmware is built for the V3.60 DSP firmware, so never put the ARM part alone on an
inverter whose DSPs run another version. Details: [docs/flashing.md](docs/flashing.md).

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
