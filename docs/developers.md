# For developers

This page is the entry point for everyone who wants to build the firmware, change it, run it in
the emulator or understand how it was recovered. If you only want to install the firmware on an
inverter, the [front page](../README.md) and the [step-by-step guide](flashing.md) are all you need.

| I want to | Go to |
|---|---|
| build the image from source | [Quick start](#quick-start) below, then [building.md](building.md) |
| run the firmware without hardware | [The emulator](#the-emulator) below, then [emulator/README.md](../emulator/README.md) |
| understand how the source was recovered | [How it was reverse engineered](#how-it-was-reverse-engineered) below, then [firmware/README.md](../firmware/README.md) |
| change the source safely | [Changing the firmware](#changing-the-firmware) below, then [verification.md](verification.md) |
| learn how the device works | [firmware/docs/](../firmware/docs/): architecture, menus, settings, EEPROM map, battery types, protocols |
| know how an update works inside, and how to recover a board | [flashing-details.md](flashing-details.md) |
| publish a version | [releasing.md](releasing.md) |
| find my way around the folders | [repository.md](repository.md) |

## Quick start

Needs Python 3 (standard library only) and the
[Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) 14.2.Rel1
(`arm-none-eabi-gcc` on PATH, or its `bin` folder in the environment variable `ARM_GCC_BIN`).

```
build.cmd            (Windows)        ./build.sh           (Linux, macOS, Git Bash)
```

This builds the image, runs the static checks and writes the release package and the
emulator zip into `release/`.

Try the result without hardware:

```
python emulator/gui.py --image release/ME3000SP_CE_v<version>/ES3000firmware/ARM.bin
```

Single build steps, the CMake build, the two image layouts and the version number are in
[building.md](building.md).

## What is in the repository

| Folder | Content |
|---|---|
| [`firmware/`](../firmware/) | The ARM source (`src/`), the GCC port and linker files (`gcc/`), and every script to build, check and analyse it (`tools/`) |
| [`emulator/`](../emulator/) | LPC1768 emulator in pure Python with the front panel (LCD, keys, LEDs), a simulated DSP and battery; runs the original and the rebuilt image |
| [`reference/`](../reference/) | The original V360 firmware files and the vendor documents the work is based on; older versions (V290, V300) for reference only. See [reference/README.md](../reference/README.md) |
| [`docs/`](.) | Project documentation |
| `release/` | Created by the build; not in git |

More detail: [repository.md](repository.md).

## How it was reverse engineered

The starting point was one file: the vendor's V3.60 `ARM.bin`, 354,508 bytes of machine code
for an NXP LPC1768 (Cortex-M3), linked at 0x18000 behind a boot loader. There was no source,
no symbols and no map file.

**1. Disassembly.** The image was loaded into Ghidra. Its function list, instructions and
cross references are exported to `firmware/out`, and every name found since then lives in one
file, `firmware/config/symbols.txt`, which is pushed back into Ghidra.

**2. Finding the compiler.** The firmware contains the NXP driver library, whose source is
public. Compiling that source and comparing the output with the firmware calibrated the
setup: ARM Compiler 5.06 update 7 (Keil) at `-O0` reproduces it byte for byte; every other
optimisation level differs. From then on there was a test for every line of recovered source:
compile it and compare the bytes.

**3. Library code first.** A large part of the image is code whose source is public: the NXP
LPC17xx driver library, the uC/OS-II real-time kernel and the FatFs file system (identified as
R0.13a from one function that only that release has in this form). `libmatch` compiles
library source and finds each function in the firmware, which named these functions without
manual work and left the vendor's own application code.

**4. Matching decompilation of the application.** Each remaining function was rewritten in C
until the vendor's compiler produced the original bytes. At `-O0` the compiler translates
statement by statement, so the machine code shows the shape of the original source: the order
of statements, the types of variables, whether something was a `switch` or an `if` chain.
`verify` is the proof and `compare`, `shape`, `snip` and `vgen` are the tools to get there.
The rules learned on the way are collected in [firmware/README.md](../firmware/README.md).

**5. Result.**

| | Functions |
|---|---|
| byte-identical | 1377 |
| same size, differ only in which register holds a value (proven equivalent) | 17 |
| other instruction choice (tested equivalent on fuzzed inputs) | 30 |
| total | 1424 |

**6. A free compiler.** The vendor's compiler is not free, so the same source was made to
build with the Arm GNU Toolchain. GCC produces different machine code, which means the
byte comparison no longer applies; a second set of checks compares behaviour instead (next
section). The port also turned up places where the original only works because of what its
compiler happened to leave in a register; those are listed in
[firmware/gcc/README.md](../firmware/gcc/README.md) and in the [changelog](../CHANGELOG.md).

**7. An emulator.** To run both images without an inverter, an LPC1768 emulator was written,
with a simulated DSP and battery. It is the test bench for the comparison of the two images.

What was learned about the device itself (tasks, menus, settings, EEPROM layout, battery
protocols) is written down in [firmware/docs/](../firmware/docs/).

## The emulator

Pure Python 3, standard library only (tkinter for the window). It runs the original `ARM.bin`
and the rebuilt one and shows the front panel: LCD, the four keys, the three LEDs. The DSPs and
a Pylontech battery are simulated.

```
python emulator/gui.py                      front panel and simulation controls (original V3.60)
python emulator/gui.py --image <ARM.bin>    another image, for example your own build
python emulator/headless.py 15 --png out.png --keys "back,ok"     no window: state and a screenshot
python emulator/selftest.py                 end-to-end checks of the emulator with the vendor's V3.60 image (about 1 minute)
```

A rebuilt image brings its symbols as `ARM.sym` next to `ARM.bin`; the emulator reads it by
itself. Everything else (SD card image, faults, other firmware versions, limits) is in
[emulator/README.md](../emulator/README.md).

The emulator is not the device. It has no notion of analogue effects such as a pin that needs
time to reach its level: the LCD panel detection bug of the original was found on a real
inverter, not here.

## Changing the firmware

1. Edit the source in `firmware/src` (or `firmware/gcc/port` for code that only the GCC build
   has). The rules for source changes are in [building.md](building.md#rules-for-source-changes).
2. Build with `build.cmd` / `./build.sh`: it also runs the static checks.
3. Run the comparisons listed under "After every source change" in
   [verification.md](verification.md) and look at the result in the emulator.
4. Before it goes onto an inverter, read [flashing-details.md](flashing-details.md), in particular the
   recovery section.

Run single tools from `firmware/` as `.\t <tool> args` (Windows) or `./tb <tool> args`.

## Status

| | |
|---|---|
| Source vs original (vendor compiler) | at release 1.0 (tag `v1.0`): 1377 of 1424 functions byte-identical, 17 differ in register choice only (proven), 30 tested equivalent. From 1.1 this is no longer maintained: the source is allowed to differ from Sofar's image |
| GCC image vs original (emulator) | release 1.0: same screens, same EEPROM content, 664 hardware registers written with the same values, all DSP frames identical. The 1.1 source differs from the original on purpose (see the [changelog](../CHANGELOG.md)); there each change is compared with the build before it |
| On hardware | in use on one inverter (v1 screen); updates from V2.90 and V3.40 directly, between Community Editions and back to Sofar's firmware done there; almost all functions used |

What these checks prove and what they do not: [verification.md](verification.md).

## All developer documents

| | |
|---|---|
| [building.md](building.md) | Tools, build commands, layouts, version number |
| [verification.md](verification.md) | How the rebuilt image was compared with the original, and what is not proven |
| [releasing.md](releasing.md) | Steps to publish a new version |
| [repository.md](repository.md) | Layout in detail and where each kind of information lives |
| [firmware/README.md](../firmware/README.md) | The matching decompilation: method, tools, compiler rules |
| [firmware/gcc/README.md](../firmware/gcc/README.md) | The free-toolchain build in depth |
| [pylontech-can.md](pylontech-can.md) | What Pylontech batteries send on CAN, the frame 0x307, the CAN Monitor (build option) |
| [firmware/docs/](../firmware/docs/) | What was learned about the device: architecture, menus, settings, EEPROM map, battery types, protocols |
| [emulator/README.md](../emulator/README.md) | The emulator |
