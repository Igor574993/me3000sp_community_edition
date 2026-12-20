# For developers

This page is the entry point for everyone who wants to build the firmware, change it, run it in
the emulator or understand how it was recovered. If you only want to install the firmware on an
inverter, the [front page](../README.md) and the [step-by-step guide](flashing.md) are all you need.

| I want to | Go to |
|---|---|
| build the image from source | [Quick start](#quick-start) below, then [building.md](building.md) |
| run the firmware without hardware | [The emulator](#the-emulator) below, then [emulator/README.md](../emulator/README.md) |
| understand how the source was recovered | [initial_decompilation/](initial_decompilation/README.md) (history up to CE 1.0, not needed for the ongoing work) |
| change the source safely | [Changing the firmware](#changing-the-firmware) below, then [verification.md](verification.md) |
| know what hardware is inside: processors, memory, what is connected to what | [hardware.md](hardware.md), with a diagram |
| know how the controller talks to the Wi-Fi module | [wifi-interface.md](wifi-interface.md): UART0, the Modbus functions it serves, the update path, the factory test |
| understand the Wi-Fi module itself: what it is, its firmware, its AT commands, and that a logger can reflash the inverter | [wifi-module.md](wifi-module.md) |
| learn how the device works | [firmware/docs/](../firmware/docs/): architecture, menus, settings, EEPROM map, battery types, protocols |
| know what Sofar's DSP firmware does with the controller's values | [firmware/docs/dsp.md](../firmware/docs/dsp.md): the refusal rules, alert bits, energy counters, link commands, parameter tables, and how to disassemble the DSP images yourself; grid limits per country code in [dsp_country_tables.md](../firmware/docs/dsp_country_tables.md) |
| know how an update works inside, and how to recover a board | [flashing-details.md](flashing-details.md) |
| know what Sofar's two boot loaders do (the hardware revision does not tell which one a board has), also when an update goes wrong | [bootloader.md](bootloader.md) |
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

Try the result without hardware (the build folder also holds `ARM.sym`, which the emulator needs):

```
python emulator/gui.py --image firmware/gcc/build/Og/islands/ARM.bin
```

Single build steps, the CMake build, the two image layouts and the version number are in
[building.md](building.md).

## What is in the repository

| Folder | Content |
|---|---|
| [`firmware/`](../firmware/) | The ARM source (`src/`), the GCC build (`gcc/`) and the tools to build, check and release it (`tools/`); see [firmware/README.md](../firmware/README.md) |
| [`emulator/`](../emulator/) | LPC1768 emulator in pure Python with the front panel (LCD, keys, LEDs), a simulated DSP and battery; runs the original and the rebuilt image |
| [`reference/`](../reference/) | The vendor's firmware files: V364 (the base; its DSP files go into the package) and V360 (the image the source was recovered from), and the vendor documents; older versions (V290, V300) for reference only. See [reference/README.md](../reference/README.md) |
| [`docs/`](.) | Project documentation |
| `release/` | Created by the build; not in git |

More detail: [repository.md](repository.md).

## How the source was recovered

There was no source: only the vendor's V3.60 `ARM.bin`. Every function was rewritten in C until
the vendor's compiler (ARM Compiler 5.06u7 at `-O0`) produced the original bytes, and the result
was then made to build with GCC and compared with the original in an emulator. That effort ended
with release CE 1.0; it is described, with its tools and everything learned about the compiler, in
[initial_decompilation/](initial_decompilation/README.md). The ongoing work does not need any of it.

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
inverter, not here ([two bugs in depth](two-bugs-in-depth.md#the-dark-shifted-picture)).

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
| Source vs original (vendor compiler) | release CE 1.0 (tag `v1.0`): every function reproduced, 1377 of 1424 byte for byte ([details](initial_decompilation/README.md#the-result)). Not maintained from CE 1.1: the source may differ from Sofar's image |
| GCC image vs original (emulator) | release CE 1.0: same screens, EEPROM content, hardware register writes and DSP frames ([details](initial_decompilation/gcc-port.md)). From CE 1.1 the image differs on purpose (see the [changelog](../CHANGELOG.md)); each change is compared with the build before it |
| On hardware | in use on two inverters, one of each board revision (both with the v1 screen setup); updates from V2.90 and V3.40 directly, between Community Editions (also CE 1.5 to the V3.64 DSPs of CE 1.6) and back to Sofar's firmware done there; almost all functions used |

What these checks prove and what they do not: [verification.md](verification.md).

## All developer documents

| | |
|---|---|
| [building.md](building.md) | Tools, build commands, layouts, version number |
| [verification.md](verification.md) | How the rebuilt image was compared with the original, and what is not proven |
| [releasing.md](releasing.md) | Steps to publish a new version |
| [repository.md](repository.md) | Layout in detail and where each kind of information lives |
| [firmware/README.md](../firmware/README.md) | The firmware folder: layout, tools, names |
| [firmware/gcc/README.md](../firmware/gcc/README.md) | The free-toolchain build in depth |
| [bootloader.md](bootloader.md) | Sofar's two boot loaders: what each installs, what happens when an update goes wrong |
| [two-bugs-in-depth.md](two-bugs-in-depth.md) | The dark, shifted picture and RS485 going silent until a restart: what was wrong in Sofar's code, how it was fixed and tested |
| [rs485-modbus.md](rs485-modbus.md) | The RS485 Modbus protocol: functions, registers, remote control (passive mode), what the Community Edition adds |
| [wifi-interface.md](wifi-interface.md) | How the controller talks to the Wi-Fi module on UART0: Modbus functions, the icon, the factory test, the serial update path |
| [wifi-module.md](wifi-module.md) | The Wi-Fi module itself: what it is, its firmware, its AT commands, the inverter poll, and that a logger can reflash the inverter |
| [pylontech-can.md](pylontech-can.md) | What Pylontech batteries send on CAN, the frame 0x307, the CAN Monitor (build option) |
| [batteries/pylontech-can-protocol.md](batteries/pylontech-can-protocol.md) | The Pylontech CAN protocol as the battery's own firmware implements it (US5000, V2.3): every frame and bit, how the limits are calculated, the protections, what an inverter should do |
| [pylontech-charging.md](pylontech-charging.md) | How a Pylontech battery is charged, Soft charge and its rules, what was measured, the Soft charge log (build option) |
| [pylontech-battery-protections-details.md](pylontech-battery-protections-details.md) | How charging and discharging of a Pylontech battery end, the weak spot with several modules, every rule of the cell limits |
| [firmware/docs/](../firmware/docs/) | What was learned about the device: architecture, menus, settings, EEPROM map, battery types, protocols |
| [emulator/README.md](../emulator/README.md) | The emulator |

History: [initial_decompilation/](initial_decompilation/README.md), how the source was recovered
from Sofar's image up to release CE 1.0 (process, tools, compiler rules, the GCC port).
