# Hardware of the ME3000SP

What is inside the inverter, as far as the firmware shows it: which processors, what memory they
have, what is connected to what, and which part runs which firmware. For the software of the
controller see [firmware/docs/architecture.md](../firmware/docs/architecture.md); for the DSPs
[firmware/docs/dsp.md](../firmware/docs/dsp.md).

**How this is known.** Almost everything here was read from the firmware: the controller's
peripheral set-up, pins and drivers, and the disassembly of the DSP images. No schematic and no
board photos were used. Where a fact is an inference it says so; [What is not known](#what-is-not-known)
lists the gaps.

![Hardware of the ME3000SP: what is connected to what](img/hardware/architecture.svg)

The diagram is drawn by `firmware/tools/hwdiagram.py`.

## The parts

| Part | Chip | Clock | Memory | Firmware | Changed by the Community Edition |
|---|---|---|---|---|---|
| Controller | NXP LPC1768, Arm Cortex-M3 | 96 MHz (12 MHz crystal, PLL) | 512 KB flash, 64 KB RAM | boot loader + application `ARM.bin` | the application only |
| DSPS ("slave") | TI C2000 Piccolo, F2803x family (C28x core) | 60 MHz (inferred) | 64 K words (128 KB) flash from `0x3E8000` | `DSPS.bin` | no |
| DSPM ("master") | the same | 60 MHz (inferred) | the same | `DSPM.bin` | no |
| Settings EEPROM | I2C, 24C256 class | - | 32 KB | - | new records in free slots ([eeprom.md](../firmware/docs/eeprom.md)) |
| Clock chip | I2C, DS1307 style (two variants, chosen by a pin) | - | - | - | no |
| DSP EEPROM | I2C, on DSPS | - | not known | - | no |
| Display | 240 x 160 pixels, 4 grey levels, ST7586-style controller | - | - | - | no (two panel versions, see below) |
| SD card | any SD card, FAT | - | - | - | - |
| Wi-Fi module (inside the case; only the antenna is outside) | own processor | - | - | its own (Sofar / Solarman) | no ([the link to it](wifi-interface.md)) |

## The controller (LPC1768)

The controller runs the menus, the work modes, the battery limits, RS485, the logs and the
updates. It is the only part whose firmware the Community Edition replaces.

**Flash, 512 KB**

| Address | Content | Written by |
|---|---|---|
| `0x00000..0x17FFF` (96 KB) | Sofar's boot loader | the factory; never part of an update |
| `0x18000..0x7FFFF` (416 KB) | the application, `ARM.bin` | the boot loader, from the SD card |

Sofar's V3.60 application is 354,508 bytes, its V3.64 355,112 bytes. The Community Edition's is
355,112 bytes, like V3.64, and ends with a 32-byte marker ([flashing-details.md](flashing-details.md) has the whole update path).

**RAM, 64 KB**: 32 KB local SRAM and two 16 KB AHB banks. The operating system is uC/OS-II with
9 tasks ([architecture.md](../firmware/docs/architecture.md)).

**Connections**

| Peripheral | Connected to | Details |
|---|---|---|
| UART0 | the built-in Wi-Fi module: Modbus, 9600 8N1 | also the XMODEM firmware update; the LPC1768's serial ISP loader uses it too. [wifi-interface.md](wifi-interface.md) |
| UART1 | DSPS, 9600 8N1, frames `55 AA`, one exchange a second | [dsp.md](../firmware/docs/dsp.md) |
| UART2 | battery RS485: 115200 for Pylontech, otherwise 9600 | [battery_types.md](../firmware/docs/battery_types.md) |
| UART3 | the RS485 port: Modbus slave, or the external energy meter | [rs485-modbus.md](rs485-modbus.md) |
| CAN2 | battery CAN, 500 kbit/s (250 kbit/s for one battery type) | [pylontech-can.md](pylontech-can.md) |
| SSP0 (SPI) | SD card | [storage_display.md](../firmware/docs/storage_display.md) |
| GPIO P0.27 / P0.28 | I2C, bit-banged: clock chip and settings EEPROM | |
| GPIO, 8-bit parallel bus | display, bit-banged | |
| GPIO | 4 keys (Back, OK, Up, Down), 3 LEDs (P0.8, P0.22, P0.9 = fault) | [front_panel.md](../firmware/docs/front_panel.md) |
| GPIO P0.6 | display version: high = v1 (old), low = v2 (new) | shown under Build Information |
| GPIO P0.19..21 | board variant straps: key pins, clock chip type | |
| SWD | debug probe | with the serial ISP loader, the way back when no application starts ([recovery](flashing-details.md#recovery-without-the-application)) |

## The DSPs

Two Texas Instruments C2000 processors of the Piccolo F2803x family. Their firmware images start at
word address `0x3E8000`, which fits the F28034 / F28035 (64 K words of flash); the exact part is not
known. The V3.60 images are 49,256 (DSPM) and 49,356 (DSPS) words.

- **DSPS** talks to the controller (its SCI-A, the controller's UART1) and to DSPM (SPI). It
  supervises the grid, holds the energy counters and has its own I2C EEPROM.
- **DSPM** controls the power stage: PWM, the fast measurements (ADC) and the protections. It talks
  only to DSPS.
- A real-time kernel with a 1 ms tick; the main loop passes every 20 ms. The 60 MHz assume a 20 MHz
  crystal, which the code does not show.
- Both are updated by the controller from the SD card (`DSPM.bin`, `DSPS.bin`).

What the DSPs do with the controller's values, their own rules and fault codes:
[dsp.md](../firmware/docs/dsp.md).

## The front panel

- **Display**: 240 x 160 pixels, 2 bits per pixel (4 grey levels), an ST7586-style controller on a
  parallel bus driven by GPIO. Two versions exist: v1 (older) needs another column offset and
  contrast. Sofar's firmware 3.x reads the version too early and shows a dark, shifted picture on v1;
  fixed in the Community Edition ([what was wrong](two-bugs-in-depth.md#the-dark-shifted-picture)).
- **Keys**: Back, OK, Up, Down. Two board variants put them on different pins.
- **LEDs**: three, driven from the inverter state; the third (P0.9) is the fault LED.

## The power stage

Inferred from the DSPs' fault names and measurements, not seen: a bidirectional DC-DC stage
between the 48 V battery and a high-voltage DC bus (fault names "Buck" and "LLC"; the bus trips
above 440 V), an inverter bridge to the grid, and relays for the grid and the backup (EPS) output.
Rated power and limits: the vendor's [manual](../reference/manuals).

## What is not known

- The exact DSP part, their crystal and RAM size.
- The parts without firmware: RS485 and CAN transceivers, the EEPROM and clock chip markings, the
  power stage components.
- The type of the built-in Wi-Fi module, and its pins ([wifi-interface.md](wifi-interface.md#what-is-not-known)).
- What Sofar's boot loader checks in an update file ([flashing-details.md](flashing-details.md#what-is-not-known)).

Photos of the board or a schematic would close most of these gaps.
