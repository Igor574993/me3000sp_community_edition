# The boot loaders

This page is for developers. It describes Sofar's boot loader in the first 96 KB of the
controller's flash: the program that installs the firmware from the SD card and starts the
application. **If you only want to install the firmware, use the [step-by-step guide](flashing.md);
if the screen is dead after an update, see [unbricking.md](unbricking.md); if your inverter says that it has
an unknown boot loader, go to [the end of this page](#share-an-unknown-boot-loader).**

**There are two of them, and they behave very differently when an update goes wrong.** v2 exists in three
builds that behave the same:

| | v1 | v2 |
|---|---|---|
| Found on | the **older** board (Wi-Fi module inside) | the **newer** board (port for a Wi-Fi stick), **and an older board made in 2019** |
| CRC-32 of 0x00000..0x17FFF | `5B677999` | `632F017E`, `FFE9C95E`, `E31D6B26` |
| Shown in System Information | 1.0 | 2.0 |
| Its own version text | "V100" | "V100" as well |

"v1" and "v2" are this project's names. The version text does not tell them apart, the CRC-32 does.
**The [revision of the inverter](hardware.md#two-revisions-of-the-inverter) does not tell it either:**
`FFE9C95E` came from an older inverter with built-in Wi-Fi.
*Community Extras → System Information*, page 2 (Down), shows the version worked out from the CRC, **1.0**
or **2.0**, and the CRC itself (from CE 1.8).
Others may exist: the version is then **?**. **If yours shows that,
please [share it](#share-an-unknown-boot-loader)**: OK on that page saves it to the SD card.

The boot loader is Sofar's code and is not part of this repository or of any package. What follows
is its behaviour, read from copies of the flash made by a temporary test build that only read it
(v1 and the first v2 build) and from the files owners shared (the other two v2 builds).
Most of it was also checked by running both original boot loaders on a PC, in the processor part
of the emulator with the EEPROM, the file system and the flash programming simulated. The failure
cases were not tried on an inverter.

## The differences

| | v1 (1.0) | v2 (2.0) |
|---|---|---|
| **File it installs** | `ARM.hex` only | `ARM.bin`; `ARM.hex` only if there is no `ARM.bin` |
| **Order** | erases the application, then looks for the file | looks for the file, then erases |
| **No card or no file** | the application is gone, the boot loader stops | **nothing is erased, what is in the flash starts**: the old application, or a half-written one if an earlier try broke off |
| **Who ends the update** (mark 0x55) | the boot loader, before the first start | the new application, once it runs |
| **New application faults at its start** | started again and again; only a tool helps | **the card is installed again**: a good file on the card repairs it |
| **Watchdog** | none | on, 10 seconds, just before it starts the application |
| **Update over the serial port** (Wi-Fi) | not known to it | yes, XMODEM |
| Timing Mode's start minute (EEPROM 0x2010) | overwritten by every update | left alone |
| Pin P0.6 (screen setup) after power-on or a reset | driven low | input with pull-up: the likely reason why the [dark picture](two-bugs-in-depth.md#the-dark-shifted-picture) was seen only on older boards, with v1 |
| Screen | commands for a text display the ME3000SP does not have, only on failure | nothing at all |

What they share: neither checks the application or the file as a whole, both stop on a read error,
both may write up to 0x7FFFF, both leave their own area alone, and on both inverters the flash had no
code read protection.

**For the card this means:** always have **both** `ARM.hex` and `ARM.bin` on it, **of the same
version**. With two different versions v1 installs one and v2 the other.
Every package of this project has both.

**With v2, never switch on without a readable card while an update is unfinished.** v2
then starts whatever is in the flash, also a half-written application. If that gets far enough to write
the mark 0x55, the boot loader does not look at the card any more, and only a tool helps. v1 cannot do
this, because it erases first.

## Layout

| Flash | v1 | v2 |
|---|---|---|
| the boot loader | 0x00000..0x13A4B, about 20 KB of it code | 0x00000..0x168D3, about 25 KB of it code |
| empty | up to 0x17FFF | up to 0x17FFF |
| the application | 0x18000..0x7FFFF (416 KB), erased and written as a whole | the same |

The rest of the boot loader is mostly tables of the FAT file system; v2 also holds fonts it
never shows.

## The update mark

Both act on one byte in the settings EEPROM, address 0x2000:

| Mark | Written by | v1 | v2 |
|---|---|---|---|
| 0x55 | the application when it differs (Sofar's and the Community Edition up to 1.7 early at every start, from 1.8 on after running for 45 seconds if the boot loader is v2 and the mark was 0xAA), and before Sofar's daily restart; v1 after an installation | start the application | start the application |
| 0xAA | the application's update menu | install from the card | install from the card |
| 0xA5 | the application, for an update over Wi-Fi | unknown: as "anything else" | receive the file on the serial port |
| anything else | | use the copy at 0x2010; if that is no mark either, write 0x55 to both | the same |

On a new board (no "V100" at EEPROM 0x2001 and 0x2005) both write that stamp and the mark 0x55. The
application keeps Timing Mode at 0x2010; the Community Edition repairs what v1 writes there
([eeprom.md](../firmware/docs/eeprom.md)). Neither reads the application's mirror at 0x6000.

## v1

No watchdog, no serial port, no interrupts, no keys. With the mark 0xAA:

1. It **erases the whole application area**. This happens first, before the card or the file is
   looked at.
2. It mounts the card and opens `/ES3000firmware/ARM.hex`. **It never reads `ARM.bin`.**
3. It reads the file record by record and writes the data in 256-byte pages, one after another from
   0x18000.
4. When the whole file has been read, it writes the mark 0x55 (to 0x2000 and 0x2010) and starts the
   new application, without any check.
5. If anything fails, it stops. The mark stays 0xAA and the application stays erased.

**As long as the mark is 0xAA, every power-on starts the whole installation again from the erase.**

| What happens | Result | Way out |
|---|---|---|
| Power cut during the erase or the programming | the mark is still 0xAA | none needed: the next start installs again |
| No card, a card it cannot mount, no `ARM.hex` (only `ARM.bin`), or an empty `ARM.hex` | application erased, the boot loader stops, the screen most likely blank | a card with `ARM.hex`, then switch off completely |
| Read error in the middle of the file | same | same |
| A card that never gets ready | waits for it without limit, application erased | switch off completely, so that the card loses power too; then a good card |
| `ARM.hex` with anything after its last record, or without the final line break | waits for more data without limit | a correct file, then switch off completely |
| A record whose checksum is wrong (for example a read error the card does not report) | the record is skipped and everything after it lands too low; the mark becomes 0x55 and the damaged application is started | not from the card: SWD probe or the chip's serial ISP loader |
| An application that crashes before it can reach its update menu | started at every power-on | SWD probe or serial ISP |

## v2

With the mark 0xAA:

1. It mounts the card and opens `/ES3000firmware/ARM.bin`, and if there is none, `ARM.hex`.
2. **If neither can be opened, it starts the application that is in the flash.** Nothing has been
   erased by this start. It does not check whether an earlier try left a half-written one there.
3. It erases the whole application area and writes the file: `ARM.bin` as it is, `ARM.hex` with the
   same code as v1.
4. It switches on the watchdog with 10 seconds and starts the new application, without any check.
   **It does not change the mark.** Sofar's application and the Community
   Edition up to 1.7 do that early at their start, from 1.8 on after they have run for 45 seconds.

So an installation only counts when the new application has got that far. If it stops before that (a
fault, or a hang before its timer interrupt runs), the watchdog restarts the controller and the boot loader
installs the card again. The application feeds the watchdog from that interrupt: a later hang in one
of its tasks is not caught.

| What happens | Result | Way out |
|---|---|---|
| No card, no file, a card it cannot mount; the flash still holds the old application | the old application starts and ends the update | none needed |
| The same, after an earlier try broke off in the middle | **a half-written application is started.** If it faults early, the watchdog restarts it every 10 seconds and the mark stays; if it gets far enough to write 0x55, the card is no longer read | put a good card in before switching on; in the second case SWD probe or serial ISP |
| A card that never gets ready | waits for it without limit; nothing is erased | switch off completely and take the card out |
| Power cut during the erase or the programming | the mark is still 0xAA | **leave the card in**: the next start installs again |
| Empty file, or a read error in the middle | the application is gone, the boot loader stops | a good card, then switch off completely |
| `ARM.hex` with anything after its last record, or without the final line break (only used without `ARM.bin`) | waits for more data without limit | a correct file, then switch off completely |
| A damaged or wrong file (a damaged `ARM.bin` is used even if a good `ARM.hex` is next to it) | it is started. If it faults at once, the watchdog restarts and the card is installed again, without end | switch off, a good file on the card. Do not leave it running like this: every round erases the flash, which is made for about 10,000 times |
| An application that gets as far as writing the mark 0x55 and then crashes | started again and again | SWD probe or serial ISP |

### The update over the serial port

The mark 0xA5 comes from the application when it gets the Modbus command for a controller update
([wifi-interface.md](wifi-interface.md#firmware-update-through-the-module)). v2 then **erases the
application at once**, sends `C` on UART0 (9600 baud) and takes the file with XMODEM-1K, straight into
the flash. It starts what it received, without a check; a transfer that ends before its first packet
also counts as received. The mark stays 0xA5 until the new application writes 0x55.

If no file comes, or it breaks off, the application is gone and v2 waits without limit; pin P0.9, the
fault LED, blinks. It goes on when

- the same Modbus command (registers 0x0438 = 1, 0x0439 = 0x60) arrives on UART0: it starts again
  from the erase;
- or pin P0.24 reads high for a while: it then installs from the card. That pin is the OK key of
  the *older* board: on an older board with v2, holding OK there starts the card. The newer board has OK
  on another pin. If P0.24 is not connected there, its
  pull-up makes it read high and the card is tried by itself after a moment; not known. Without a file
  on the card the erased application is then "started", and the watchdog begins the round again.

Switching off and on starts the same wait again, with a new erase. There is no password and no
signature. **Use the SD card.** None of this has been tried on an inverter.

### A weak point: the serial port during the erase

v2 switches on the receive interrupt of UART0 at every start and leaves it on while it erases the
application. NXP asks for interrupts to be off then, because the interrupt code is in the flash that
is busy. A byte from the Wi-Fi stick in that moment could therefore stop the boot loader, with the
application erased. The mark stays 0xAA, so switching off completely and on again (with the card in)
starts the installation again. This is read from the code; it has not been seen.

## Both: switching off, tools, the screen

"Switch off completely" means **both the AC and the battery**. A stopped boot loader cannot restart
itself (v1 has no watchdog, v2 switches it on only for the application), and a stuck card only
recovers when it loses power. The 5 minutes of the recovery in
[flashing-details.md](flashing-details.md#if-the-screen-is-dead-after-the-update) come from experience on
an inverter, not from the code.

**Recovery with a tool is open.** Neither flash has code read protection (the word at 0x2FC is
0xFFFFFFFF), so an SWD probe and the chip's serial ISP loader can read and write it. Whether every
inverter is left like that is not known.

**The screen.** No boot loader shows anything useful. A screen that stays blank after an update most
likely means that the boot loader stopped or waits. (Read from the code, not observed on purpose.)

## What has to be in the file

`ARM.bin` is the plain image from 0x18000; v2 does not look at its content. `ARM.hex` is read by the
same code in both, which checks none of the following (not even the ':' at the start of a record):

- Intel hex with CR LF line ends and upper-case digits;
- data records of 16 (or 32) bytes, at consecutive addresses with no gaps: the addresses do not
  place the data, the order does. No record may cross a 256-byte page, and a type 04 or 05
  record with data after it may only stand at the start of a page. Otherwise the page buffer overflows,
  or the rest of the image is installed shifted. Records of 128 bytes and more are read wrongly;
- a type 04 record with the upper address 0x0001 before the first data;
- the end record `:00000001FF` with its CR LF as the very last bytes of the file.

`firmware/tools/bin2hex.py` writes exactly this; it rebuilds Sofar's own `ARM.hex` files byte for
byte.

**Sofar's official V3.60 and V3.64 packages contain only `ARM.bin`.** They fit v2. On v1 the
application's update menu accepts them (the Community Edition warns first, from CE 1.8), the boot loader then erases the application, finds no
`ARM.hex` and stops. That is the trouble with `ARM.bin` in
[flashing-details.md](flashing-details.md#use-armhex). `reference/` has an `ARM.hex` for both
versions.

## The builds of v2

`FFE9C95E` and `E31D6B26` were shared by owners (December 2026). Both are v2 compiled again: the same steps, the same
file choice, the same watchdog and the same failure cases. Run on the PC like the others, they gave v2's results in
every case. From `632F017E` they differ only in how they were compiled. Between each other they differ in one detail: `E31D6B26` reads single sectors of the SD card (the FAT and
the folders) faster. The firmware file itself is read the same way by all three.

## Size of the application

Both boot loaders erase and write up to 0x7FFFF, so the application may be up to 425,984 bytes long;
a longer file makes them hang. Sofar's longest (V3.00) is 383,224 bytes; the Community Edition is
393,216 bytes and ends at 0x78000, the end of the flash sector in which V3.00 ends. Other boot loaders
may exist, so it stays within the flash sectors that Sofar's images used.

## Share an unknown boot loader

**Does your inverter show "?" as the boot loader version? Then you have one that nobody here has seen, and you can
help.** Two are known, v1 and v2, and v2 in three builds. Up to CE 1.8 the inverter shows **?** also for
`FFE9C95E` and `E31D6B26`: those two are known, they are v2. With yours we can find out which file it
installs, what happens when an update goes wrong on it, and how to rescue it. The firmware can then give
you, and everyone with the same inverter, the right warning before an update.

It needs no tools and about 15 minutes; to take the card out, the inverter is off for part of that time. Nothing in the inverter is changed: the boot loader is only read.
You need CE 1.8 or later and an SD card in the inverter.

**1. Open *Community Extras → System Information* and press Down.** With an unknown
boot loader, page 2 looks like this. If it shows version 1.0 or 2.0, we already have yours and there is nothing to do.

![System Information, page 2, with an unknown boot loader](img/upcoming/boot_unknown.png)

**2. Press OK** and wait a few seconds. The boot loader is now a file on the SD card:

![The boot loader was saved to the SD card](img/upcoming/boot_saved.png)

The file is in the **main folder of the card**, next to the folder `ES3000firmware`, not in it. Its name is
`BOOT-`, the CRC from page 2 and `.BIN`; its size is 96 KB (98,304 bytes). If the screen says "The file was
not saved", there is no card in the inverter or it cannot be written. To check the card, switch everything off
first, as in step 3.

**3. Take the card out safely.** It is behind a cover of the inverter: switch off **both** the AC and the battery
and wait 5 minutes first ([SAFETY.md](../SAFETY.md)). There is no hurry, the file stays on the card.

**4. Put the file on a file host**, for example Google Drive, Dropbox or OneDrive, and make a link that
**anyone with the link** can open.

**5. [Open a new issue on GitHub](../../../issues/new?title=Unknown%20boot%20loader)** (a free account is needed) with:

- the link to the file;
- the CRC from page 2;
- built-in Wi-Fi (only an antenna outside) or a port for a Wi-Fi stick;
- the model and the year on the label, and the firmware it had before, if you know it.

> **Please do not attach the file to the issue.** It is Sofar's program, so this project does not keep
> copies of it on GitHub. If you cannot put it on a file host, open the issue without it: the CRC and
> the description already help, and we can find another way.

**What you share:** only the boot loader. The ones we know contain no settings, passwords or serial number; those
are stored elsewhere in the inverter. The issue and the link in it are public, and some file hosts show
your name with the file. **Leave the serial number of the inverter out**, also on photos.

Until your boot loader is known, keep **both** `ARM.hex` and `ARM.bin`, of the same version, on every update card.

Thank you!
