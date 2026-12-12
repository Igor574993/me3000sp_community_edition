# The boot loader

This page is for developers. It describes Sofar's boot loader in the first 96 KB of the
controller's flash: the program that installs `ARM.hex` from the SD card and starts the
application. **If you only want to install the firmware, use the [step-by-step guide](flashing.md).**

The boot loader is Sofar's code and is not part of this repository or of any package. What
follows is its behaviour, read from a copy of the flash of one inverter (December 2026). The copy
was made by a temporary test build that only read the flash and wrote it to the SD card. On that
unit the boot loader area 0x00000..0x17FFF has the CRC-32 `5B677999`, and its only version text
is "V100", which it writes to the EEPROM as its stamp: most likely version 1.00. From the
Community Edition after 1.7, *Community Extras → Build Information*, page 2 (Down), shows both for
any inverter.

**A later boot loader very likely exists.** Sofar's application expects more than this one
does: its update menu falls back to `ARM.bin` and starts the update for it, Sofar's V3.60 and
V3.64 packages contain only `ARM.bin`, and the application's update over the Wi-Fi port (XMODEM)
hands over with a mark this boot loader does not know. A later version may well read `ARM.bin`
and take a file over the serial port. Which inverters carry which version is not known: inverters
of two hardware revisions exist, and only one boot loader has been read. Everything below is true
for version 1.00; `ARM.hex` works with it and, as far as anything suggests, with every other.

## Layout

| Flash | Content |
|---|---|
| 0x00000..0x13A4B | the boot loader: about 20 KB of code, the rest FAT file system tables (code page conversion, upper case) |
| 0x13A4C..0x17FFF | empty |
| 0x18000..0x7FFFF | the application (`ARM.bin`, 416 KB); the boot loader erases and writes all of it |

The boot loader has no watchdog, no serial port, no interrupts and does not read the keys. It
acts on two things only: a mark in the settings EEPROM and the SD card.

## What it does at every start

1. Sets up the clock and the pins, then reads the **update mark**, EEPROM address 0x2000:
   - **0x55**: start the application.
   - **0xAA**: install from the SD card.
   - anything else: it reads its own copy at 0x2010; if that is not 0x55 or 0xAA either, it
     writes 0x55 to both and starts the application.

   On a new board (no "V100" stamp at EEPROM 0x2001 and 0x2005) it writes the stamp and the
   mark 0x55.
2. **Mark 0x55:** it jumps to the application at 0x18000. It does not check the application in
   any way: no checksum, no test of the vector table.
3. **Mark 0xAA:**
   1. It **erases the whole application area**, 0x18000..0x7FFFF. This happens first, before the
      card or the file is looked at.
   2. It mounts the card and opens `/ES3000firmware/ARM.hex`. **It never reads `ARM.bin`.**
   3. It reads the file record by record and writes the data in 256-byte pages, one after
      another from 0x18000.
   4. When the whole file has been read, it writes the mark 0x55 (to 0x2000 and 0x2010) and
      starts the new application.
   5. If anything fails (no card, no `ARM.hex`, a read error), it stops. The mark stays 0xAA and
      the application area stays erased.

The application's own part is in [flashing-details.md](flashing-details.md): the menu writes
0xAA to 0x2000 when it finds an ARM file, and the controller restarts.

## When something goes wrong

**As long as the mark is 0xAA, every power-on starts the whole installation again from the
erase.** The boot loader never touches its own area, so it is always there to try again.

| What happens | Result | Way out |
|---|---|---|
| Power cut during the erase or the programming | the mark is still 0xAA | none needed: the next start installs again |
| No card, a card it cannot mount, no `ARM.hex` (only `ARM.bin`), or an empty `ARM.hex` | application erased, the boot loader stops, the screen most likely blank | a card with `ARM.hex`, then switch off completely |
| Read error in the middle of the file | same | same |
| A card that never gets ready | the boot loader waits for it without limit | switch off completely, so that the card loses power too; then a good card |
| `ARM.hex` with anything after its last record, or without the final line break | the boot loader waits for more data without limit | a correct file, then switch off completely |
| A record whose checksum is wrong (for example a read error the card does not report) | the record is skipped; everything after it lands 16 bytes too low; the mark becomes 0x55 and the damaged application is started | not from the card: the boot loader does not try again once the mark is 0x55. SWD probe or the chip's serial ISP loader |
| An application that crashes before it can reach its update menu | started at every power-on | SWD probe or serial ISP |

"Switch off completely" means **both the AC and the battery**. The boot loader cannot restart
itself (there is no watchdog), and a stuck card only recovers when it loses power. The 5 minutes
of the recovery in [flashing-details.md](flashing-details.md#if-the-screen-is-dead-after-the-update)
come from experience on an inverter, not from the code: the controller and the card must really
lose their supply.

**Recovery with a tool is open.** The flash that was read has no code read protection (the word
at 0x2FC is 0xFFFFFFFF), so an SWD probe and the chip's serial ISP loader can both read and write
it. Whether every inverter is left like that is not known.

**The screen.** The boot loader does not draw during an installation. When it stops, it clears
the screen and sends "Check your SD...", using commands of a text display that the ME3000SP does
not have. On the inverter the result is most likely a blank screen, so a blank screen after an
update most likely means that the boot loader stopped. (Read from the code, not observed on
purpose.)

## Why `ARM.hex` matters

The application's update menu (Sofar's and the Community Edition's) accepts `ARM.hex` or
`ARM.bin` and writes the mark 0xAA either way. This boot loader reads only `ARM.hex`. Sofar's
official V3.60 and V3.64 packages contain only `ARM.bin`: installed from those, the application
is erased and the boot loader stops, at every start, until a card with `ARM.hex` is put in. That
is the "much less reliable" `ARM.bin` of [flashing-details.md](flashing-details.md#use-armhex).
Every package of this project contains `ARM.hex`, and `reference/` has an `ARM.hex` for V3.60
and V3.64.

What the boot loader needs in `ARM.hex` (it checks none of it; it does not even check the ':'
at the start of a record):

- Intel hex with CR LF line ends and upper-case digits;
- data records of 16 (or 32) bytes, at consecutive addresses with no gaps: the addresses do not
  place the data, the order does. The lengths must fill 256-byte pages exactly; a shorter record
  is only allowed directly before a type 04, 05 or end record. Otherwise the page buffer
  overflows and nothing more is written;
- a type 04 record with the upper address 0x0001 before the first data;
- the end record `:00000001FF` with its CR LF as the very last bytes of the file.

`firmware/tools/bin2hex.py` writes exactly this; it rebuilds Sofar's own `ARM.hex` files byte for
byte.

## Size of the application

The boot loader erases and writes up to 0x7FFFF, so the application may be up to 425,984 bytes
long. Sofar's longest (V3.00) and the Community Edition since 1.7 are 383,224 bytes. On the
unit that was read, everything above that was empty. Other units may carry another boot loader
(Sofar's `ARM.bin`-only packages suggest so), which could set other limits; the Community
Edition keeps to Sofar's longest length until more is known.

## The EEPROM addresses the boot loader uses

| EEPROM | Written by | Meaning |
|---|---|---|
| 0x2000 | the application (0x55 at every start when it differs, and before Sofar's daily restart; 0xAA before an update) and the boot loader (0x55 after an installation) | the update mark |
| 0x2001..0x2008 | the boot loader | "V100" twice, its stamp |
| 0x2010 | the boot loader (0x55 after every installation) | its copy of the mark. The application keeps Timing Mode at the same address; the Community Edition repairs it at start-up ([eeprom.md](../firmware/docs/eeprom.md)) |

The application mirrors 0x2000 at 0x6000; the boot loader does not read 0x6000.

The update over Wi-Fi (XMODEM on the serial port) writes 0xA5 to 0x2000. This boot loader does
not know 0xA5: it reads its copy at 0x2010 and starts the application again, which sets 0x2000
back to 0x55. That path belongs to another boot loader.
