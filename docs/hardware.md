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
| Wi-Fi module (older units: inside the case, a pull-out antenna; newer units: a plug-in stick, see [two revisions](#two-revisions-of-the-inverter)) | own processor | - | - | its own (Sofar / Solarman) | no ([the link to it](wifi-interface.md)) |

## The controller (LPC1768)

The controller runs the menus, the work modes, the battery limits, RS485, the logs and the
updates. It is the only part whose firmware the Community Edition replaces.

**Flash, 512 KB**

| Address | Content | Written by |
|---|---|---|
| `0x00000..0x17FFF` (96 KB) | Sofar's boot loader ([bootloader.md](bootloader.md)) | the factory; never part of an update |
| `0x18000..0x7FFFF` (416 KB) | the application, `ARM.bin` | the boot loader, from the SD card (`ARM.hex` with v1, `ARM.bin` first with v2); it erases and writes the whole area |

Sofar's V3.64 application is 355,112 bytes, its longest, V3.00, 383,224. The Community Edition's is 393,216 bytes: it runs to the end of the flash sector in which V3.00 ends (0x78000), and its last 32 bytes are a marker ([flashing-details.md](flashing-details.md) has the whole update path).

**RAM, 64 KB**: 32 KB local SRAM and two 16 KB AHB banks. The operating system is uC/OS-II with
9 tasks ([architecture.md](../firmware/docs/architecture.md)).

**Connections**

| Peripheral | Connected to | Details |
|---|---|---|
| UART0 | the Wi-Fi module (built in, or the stick): Modbus, 9600 8N1 | also the XMODEM firmware update; the LPC1768's serial ISP loader uses it too. [wifi-interface.md](wifi-interface.md) |
| UART1 | DSPS, 9600 8N1, frames `55 AA`, one exchange a second | [dsp.md](../firmware/docs/dsp.md) |
| UART2 | battery RS485: 115200 for Pylontech, otherwise 9600 | [battery_types.md](../firmware/docs/battery_types.md) |
| UART3 | the RS485 port: Modbus slave, or the external energy meter | [rs485-modbus.md](rs485-modbus.md) |
| CAN2 | battery CAN, 500 kbit/s (250 kbit/s for one battery type) | [pylontech-can.md](pylontech-can.md) |
| SSP0 (SPI) | SD card | [storage_display.md](../firmware/docs/storage_display.md) |
| GPIO P0.27 / P0.28 | I2C, bit-banged: clock chip and settings EEPROM | |
| GPIO, 8-bit parallel bus | display, bit-banged | |
| GPIO | 4 keys (Back, OK, Up, Down), 3 LEDs (P0.8, P0.22, P0.9 = fault) | [front_panel.md](../firmware/docs/front_panel.md) |
| GPIO P0.6 | screen setup: high = v1, low = v2 | System Information, *Screen setup* |
| GPIO P0.19..21 | board straps: P0.19 / P0.20 the revision (key pins, logic interface), P0.21 the clock chip type | System Information, *Board* |
| SWD | debug probe | with the serial ISP loader, the way back when no application starts ([recovery](flashing-details.md#recovery-without-the-application)) |

## The DSPs

Two Texas Instruments C2000 processors of the Piccolo F2803x family. Their firmware images start at
word address `0x3E8000`, which fits the F28034 / F28035 (64 K words of flash); the exact part is not
known. The V3.64 images are 49,256 (DSPM) and 49,356 (DSPS) words.

- **DSPS** talks to the controller (its SCI-A, the controller's UART1) and to DSPM (SPI). It
  supervises the grid, holds the energy counters and has its own I2C EEPROM.
- **DSPM** controls the power stage: PWM, the fast measurements (ADC) and the protections. It talks
  only to DSPS.
- A real-time kernel with a 1 ms tick; the main loop passes every 20 ms. The 60 MHz assume a 20 MHz
  crystal, which the code does not show.
- Both are updated by the controller from the SD card (`DSPM.bin`, `DSPS.bin`).

What the DSPs do with the controller's values, their own rules and fault codes:
[dsp.md](../firmware/docs/dsp.md).

## Two revisions of the inverter

ME3000SP inverters were built in (at least) two revisions. Sofar's menus show *Hardware Version
V1.00* for both. What an owner sees from outside:

| | Older revision | Newer revision |
|---|---|---|
| Screen | the old panel | the new panel |
| Wi-Fi | a module **inside** the case; only a pull-out antenna is outside | a **port for a Wi-Fi stick** under a screwed waterproof cover; the connector is a 9-pin D-sub (it looks like an old VGA plug) |
| Board straps P0.19 / P0.20 (`g_keyPinsAlt`) | 0: keys on P0.23..26 | 1: keys on P1.18..21, ADC *Logic interface* |
| *System Information*, *Board* | `old, Wi-Fi inside` | `new, Wi-Fi stick` |
| Screen setup chosen by P0.6 | v1 | v1 |
| Sofar's 3.x, dark shifted picture | seen | never seen |
| Sofar's boot loader ([bootloader.md](bootloader.md)) | v1, CRC-32 `5B677999`; **one older inverter (2019) has v2** (`FFE9C95E`) | v2, CRC-32 `632F017E`: safer in most cases when an update goes wrong |

Sofar's manual of 2023 describes the newer one: "Remove WIFI/GPRS waterproof cover using screw
driver. Install WIFI/GPRS module. Fasten WIFI/GPRS module using screws." The sticks sold for Sofar
inverters with that connector are Solarman-made loggers (LSW-3 class, the 9-pin variant); which
one fits the ME3000SP exactly is not confirmed here. The controller has one link for either: UART0
([wifi-interface.md](wifi-interface.md)); the Community Edition's *Wi-Fi Module* screen talks to
whatever answers there.

**What the firmware can tell.** Two inputs are read at start-up:

- **P0.19 / P0.20** (`g_keyPinsAlt`, `firmware/src/app/main.c`): **the revision.** On the newer
  board they read high: the keys move from P0.23..26 to P1.18..21 and the ADC-based *Logic
  interface* is switched on (the demand response input of AS/NZS 4777, VDE-AR-N 4105, EN 50549
  that the 2023 manual describes). Seen on one inverter of each revision (2026-12-07), and it fits:
  the logic interface belongs to the newer manual.
- **P0.6** (`g_lcdPanelType`): how the screen is set up, v1 (column offset 0, low contrast) or v2
  (shifted 72 pixels, higher contrast). **Not the revision:** both revisions read v1, although
  their screens look different. No inverter with the v2 setup has been seen yet; it may belong to
  a third panel.

Reports of the *Board* and *Screen setup* lines together with what the inverter looks like (built-in antenna or stick
port) are welcome.

## The front panel

- **Display**: 240 x 160 pixels, 2 bits per pixel (4 grey levels), an ST7586-style controller on a
  parallel bus driven by GPIO. The firmware knows two setups, v1 and v2 (column offset and
  contrast), chosen by P0.6; both revisions seen so far use v1. Sofar's 3.x showed the dark,
  shifted picture only on the older board. Sofar's 3.x reads the pin too early, and only boot loader v1, seen on the
  older board, leaves it low before that; fixed in the Community Edition ([what was wrong](two-bugs-in-depth.md#the-dark-shifted-picture)).
- **Keys**: Back, OK, Up, Down. The two revisions put them on different pins.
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
- The type of the Wi-Fi module and of the stick, their pins, and the pinout of the stick port ([wifi-interface.md](wifi-interface.md#what-is-not-known)).
- Whether there are more boot loaders than v1 and the three builds of v2, and which revisions have which
  ([bootloader.md](bootloader.md)).

Photos of the board or a schematic would close most of these gaps.
