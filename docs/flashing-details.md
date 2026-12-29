# Flashing: details for developers

This page is for developers. **If you only want to install the firmware, use the
[step-by-step guide](flashing.md).**

> The firmware runs on a real inverter; updates from Sofar's firmware (directly from V2.90 and V3.40),
> between Community Editions and back to Sofar's firmware have been done there. The boot loader
> is not part of any firmware package; its behaviour was read from the flash of two inverters, one
> of each hardware revision, and is described in [bootloader.md](bootloader.md). Work on the inverter only as its manual
> allows.

## How an update works

The control board has two programs in the LPC1768 flash:

| Flash | Program | Updated by |
|---|---|---|
| 0x00000..0x17FFF | boot loader (factory programmed) | nothing; never part of an update |
| 0x18000.. | application = `ARM.bin` | the boot loader |

The application does **not** program itself. The update is started from the front panel:
main menu, *Software Update*, password **0715**, then OK on the first line, *Update(PCS)*
(PCS, power conversion system, is the inverter itself; a Community Edition from 1.2 on calls
the line *Update(This Inverter)*). Sofar's V2.90, V3.00 and V3.40 have no such menu: there the OK
after the last digit of the password starts the update at once. The second line, *Update(BAT)*, is the firmware update of
a battery and has nothing to do with this. The screen then shows "Start Update" and the application does this:

1. Checks the SD card and initialises it again if it was marked as faulty. If the card
   cannot be used, it shows "SD Card Fault!" and stops there: nothing has been changed and
   there is no restart.
2. Tries to update the two DSPs from `DSPM` / `DSPS` files in `/ES3000firmware/` (`.hex` first,
   then `.bin`), first DSP1, then DSP2. The application sends these to the DSPs itself and
   shows a result line for each ("Update DSP1 Success!" or "Update DSP1 Fail!" with a code).
   With no such file it sends nothing and shows the failure with code 3 ("file not found")
   for that DSP.
3. Looks for `/ES3000firmware/ARM.hex`, then `/ES3000firmware/ARM.bin`. It only checks that one
   of them can be opened; it does not look at the content. (Which
   one is installed depends on the boot loader: v1 reads only `ARM.hex`, v2 takes `ARM.bin` first,
   see [Use ARM.hex](#use-armhex).)
4. If found: shows "Updating ARM..." and writes the byte 0xAA to EEPROM addresses 0x2000 and
   0x6000. If not: shows "Update ARM Fail!". In either case the device restarts about
   5 seconds later. After the restart the boot loader sees the mark, erases the whole application
   area, programs the file into it and starts it. v1 erases before it looks for the
   file, v2 only once it has opened it. v1 writes the mark
   0x55 itself first, v2 leaves that to the new application (step 5)
   ([bootloader.md](bootloader.md)).
5. A running application writes 0x55 to EEPROM 0x2000 (and 0x6000) when it holds anything else:
   Sofar's and the Community Edition up to 1.7 early at start-up, from 1.8 on with
   boot loader v2, after an update from the card, once they have run for 45 seconds; and again
   before Sofar's daily restart.

While steps 1 to 4 run, the normal exchange with the DSPs is paused.

Release CE 1.0 of the Community Edition does steps 1 to 5 exactly like the original, so going
back to the original firmware works the same way as installing this one. A Community Edition
from CE 1.1 on differs in the following places, none of them in the hand-over to the boot loader
(steps 3 to 5):

- **Before step 1, a warning** (from CE 1.8) when the file the boot loader needs is not on the card.
  The boot loader is known by its CRC-32. 1.0: `ARM.hex` missing or empty; 2.0: `ARM.bin` empty, or not
  there and `ARM.hex` empty; unknown: one of the two missing or empty; any: neither file there. Two pages; Cancel is the default, Back cancels,
  *Update anyway* goes on, and 5 minutes without a key close it. Nothing is written and the DSPs are
  not touched before the choice. From CE 4.0 it also reads them completely and warns when one is damaged, unreadable or from another version.
- **Before step 1, a question** when all of this is true: the ARM file on the card is itself
  a Community Edition image (it ends with the marker `FWR_COMM_ED_v<version>
  DSP_<version>`), the card holds at least one DSP file, and both DSPs answer and already run
  the DSP version the marker names. (The application looks for a card only every 10 s. Up to
  1.3 a card put in less than that before the key press therefore counted as absent and the
  question was left out; later versions look for the card at the key press.) The screen offers to skip the DSP update (the default) or
  to force it; Back returns to the menu with nothing started. From CE 1.8 the
  marker is read from the file that will be installed (2.0: `ARM.bin` first; unknown boot loader: both files
  must have it), before from `ARM.hex` first. A vendor image has no marker,
  so going back to the vendor's firmware is never shortened.
- **Step 2 with "skip":** the DSP files are treated as absent; the lines read "DSP1 skipped
  (up to date)" / "DSP2 skipped (up to date)".
- **Step 2 without a DSP file:** the line reads "DSP1 skipped (no file)" / "DSP2 skipped (no
  file)", not failure 3.
- **Between step 1 and 2, when no DSP update follows** (skip was chosen, or the card holds no
  DSP file) and the inverter is not in EPS operation: the battery current is set to 0 A and
  the firmware waits until the battery power is zero (3 to 20 seconds). When a DSP update
  follows, nothing is sent to the DSPs before it, and it starts as in the original.
- **Two hints on the screen** (what to do if the screen stays dead after the restart; after a
  DSP failure, to run the same update again). They are text only: nothing waits for a key.
  "Start Update" is on the top line and the DSP1, DSP2 and ARM lines are one line higher than
  in the original.
- **A DSP file that ends too early** ends that DSP's update with a failure; the original
  waits forever.

## Before you start

**1. Find out the current firmware version** and write it down before you change anything.
Everything else depends on it. V2.90 shows the software version on System Information page 1.
V3.60 and V3.64 show it, with the DSP1 and DSP2 versions, only behind the "Service Code" line: System
Information page 2, OK, password 0715. The *Safety Cert. Version* on its page 1 follows from the
country setting and has nothing to do with the firmware. A Community Edition from 1.1 on also
has Community Extras, System Information.

**2. Get the firmware of that version first.** Download the vendor package of exactly the
version the inverter runs now and put it on a second SD card, before you flash anything newer.
With boot loader v1 (most older boards) the package must contain `ARM.hex` ([Use ARM.hex](#use-armhex)).
Vendor packages of many versions are collected here:
[firmware archive (Google Drive)](https://drive.google.com/drive/folders/1-AcNeoWvFcYnqnImUBnOYreo2CHbupfR)
(a collection kept by users, not an official source).

This is the way back: flashing the complete package of the version the inverter came from puts
the ARM and both DSPs back on one version that is known to have worked on this device.

**3. No intermediate versions.** An inverter on V2.x can take the Community Edition
directly. This was done on a real inverter: V2.90 to the Community Edition in one
update. Update failures seen with the vendor's V3.60 package come from that package having no
`ARM.hex` (see "Use ARM.hex" below), not from the size of the jump. The package of this
project contains it.

**4. On V2.x: do not install Sofar's official 3.x firmware.** On the older board its V3.60 and V3.64
packages cannot be installed at all ([Use ARM.hex](#use-armhex)), and the vendor's 3.x can start with an
almost black picture ([below](#the-dark-shifted-picture)). V2.90 cannot. Go straight to the Community
Edition. *Community Extras → System Information* shows the revision (*Board*) and the screen
setup it found (*Screen setup*, "v1" or "v2").
The two are not the same thing: two inverters of different revisions both use v1
([hardware.md](hardware.md#two-revisions-of-the-inverter)).

## The package

The inverter has three processors: the ARM control board and two DSPs (`DSPM`, `DSPS`) that
run the power stage. The ARM firmware and the DSP firmware of one vendor version belong
together: they talk over an internal serial link whose messages can change between versions.
The Community Edition is built on the V3.64 ARM firmware, so the DSPs must run V3.64 too.

That is why there is one package, `ME3000SP_CE_v<version>.zip`, for every inverter. Its
`ES3000firmware` folder holds:

| File | What |
|---|---|
| `ARM.hex`, `ARM.bin` | the Community Edition, the same image in two forms |
| `DSPM.bin`, `DSPS.bin` | the vendor's V3.64 DSP firmware, unchanged |

What happens to the DSP files depends on the firmware that is running when you start the
update:

- **A Community Edition 1.1 or later, with both DSPs on V3.64:** it recognises the new image
  by the marker at its end and tells you that no DSP update is needed. "Skip DSP update" is
  the default; the DSPs are then left alone and the update takes seconds.
- **Anything else** (Sofar's firmware of any version, Community Edition 1.0, or a DSP that is
  not on V3.64): both DSPs are updated first, then the ARM part. On an inverter that is
  already on V3.64 this writes into the DSPs what they already hold; it takes several minutes
  and can fail like any DSP update (see "If a DSP update fails": start the update again).

The installed versions are shown in the inverter's system information menu.

## Installing

1. Take an SD card that the inverter already accepts.
2. Unzip the package and copy its `ES3000firmware` folder with its four files to the root of
   the card. Nothing else in that folder:
   - keep both `ARM.hex` and `ARM.bin` (the same image in two forms; the older
     board installs the hex, the newer one the bin, see "Use ARM.hex" below),
   - no `DSPM.hex` / `DSPS.hex` and no files of another version.
3. Start the update on the inverter: Back opens the main menu; choose *Software Update*,
   enter the password **0715** (Up / Down set a digit, OK moves to the next), and press OK on
   the first line, *Update(PCS)* (*Update(This Inverter)* in a Community Edition from 1.2 on).
   The user manual in `reference/manuals` describes the same menu, and how to reach the card:
   AC and battery off, wait 5 minutes, take off the communication cover.
4. Expected on the screen:
   - **The question "Community Edition update"** (only when a Community Edition 1.1 or later
     is running and both DSPs are on V3.64): it shows the installed and the new version and
     says that no DSP update is needed. Leave "Skip DSP update" selected and press OK; "Force
     DSP update" does the full update; Back cancels.
   - **The update screen:** a result line for each DSP, then the "updating" text for the ARM
     part. Do not switch off while the DSPs are being updated. If one DSP line reports a
     failure and the ARM part goes through, start the update again after the restart (see "If
     a DSP update fails"). After the question with "Skip", the two lines read "DSP1 skipped
     (up to date)" / "DSP2 skipped (up to date)", and "Start Update" stays alone for 3 to 20
     seconds first, while the battery current is brought to zero.

   A Community Edition 1.1 or later also shows two hints on the update screen: at the bottom
   what to do if the screen stays dead after the restart, and after a DSP failure the advice
   to run the same update again. Neither stops the update.

   If the ARM line shows a failure, no ARM file was found and the ARM firmware is unchanged.
5. After the restart the boot screen shows "ME3000SP Community Edition" and the version.
   **If the screen stays dead:** see the next section.

## If the screen is dead after the update

A blank screen after the restart most likely means that the boot loader stopped: the old
application is erased and there is nothing to start until it has installed the new one. It tries again
at every start ([bootloader.md](bootloader.md#the-differences)).

With v2 (the newer board, and some older ones) start with step 2 and a fresh card, unless the power failed during the update: after
a read error the flash holds a half-written application, and if the same card cannot be opened at the next
start, that application is started ([bootloader.md](bootloader.md#v2)).

1. Switch the inverter off completely, **BOTH the AC and the battery** (with one of them
   still on, the controller may stay powered), and leave it off for a **full 5 minutes**,
   then switch it on again. This really helps: in practice it is the step that most often
   brings the device back.

   > **Do not shorten the wait.** It has been demonstrated on a real inverter that a short
   > power cycle does not help: the screen stays dead and the device appears permanently
   > bricked. The same device started normally after it had been without battery and AC for
   > 5 minutes. Do not conclude that the inverter is bricked before you have done this.

2. If the screen is still dead: switch off both again and prepare a fresh card with `ARM.hex` **and**
   `ARM.bin`. Do not switch on without a good card. All steps: [unbricking.md](unbricking.md).

The inverter is known to corrupt the SD card now and then, and during an
unfinished update v1 does not start with a corrupted card: that is why a freshly formatted card is part of the recovery.

If neither helps, see "Recovery without the application" below.

## Use ARM.hex

The ARM firmware can be on the card as `ARM.hex` (Intel hex text) or `ARM.bin` (raw binary).
The application's update menu accepts either: it looks for `ARM.hex` first, takes `ARM.bin` when
there is no hex file, and sets the update mark in both cases. Then the two boot loaders differ ([bootloader.md](bootloader.md)):

- **v1 (found on older boards, Wi-Fi module inside): only `ARM.hex`.** With `ARM.bin` alone on the card it erases
  the application, finds no file and stops: the screen most likely stays blank at every start
  until a card with `ARM.hex` is put in.
- **v2 (newer boards, port for a Wi-Fi stick, and at least one older board): `ARM.bin`**, and `ARM.hex` only if there is no `ARM.bin`.

The outside of the inverter is only a hint; *System Information*, page 2, shows which one it has (1.0 or 2.0).

So the two files on a card must always be **the same version**: a leftover `ARM.bin` of another
version is what v2 would install, a leftover `ARM.hex` what v1 would.

That is why every package of this project contains `ARM.hex` next to `ARM.bin`. The two files
hold the same bytes: `firmware/tools/bin2hex.py` makes the hex from the binary and rebuilds the
vendor's own `ARM.hex` of V2.90 and V3.00 byte for byte, in exactly the form the boot loader
needs (CR LF, upper case, 16-byte records, nothing after the end record).

The vendor's packages up to V3.00 hold every file as `.hex` and `.bin`. The vendor's V3.60
package is the first with only `.bin` files (V3.64 too), and that is the one that gave trouble: with
v1 it cannot be installed.

**Use the V3.60 / V3.64 of this project, not the official download.** Take
`reference/firmware_V360/ES3000firmware` or `reference/firmware_V364/ES3000firmware`: the
vendor's unchanged `ARM.bin`, `DSPM.bin` and `DSPS.bin`, plus an `ARM.hex` generated from that
`ARM.bin`. The official packages are the same firmware without the hex file. This matters when you go back to the vendor's firmware.

The DSP files stay `.bin`: the vendor's DSP hex files cannot be rebuilt exactly from the
binaries (see `reference/README.md`).

## If a DSP update fails

The result line of a DSP shows a code:

| Code | Meaning |
|---|---|
| 3 | no file for this DSP on the card, or the file cannot be read. When the running firmware is a Community Edition 1.1 or later, a missing file is shown as "DSP1 skipped (no file)" / "DSP2 skipped (no file)" and code 3 means that the file is there but cannot be read |
| 4 | the DSP did not answer the start of the update |
| 5, 6, 7 | the DSP answered, but the handshake before the data failed |
| 8 | a data record was not acknowledged after four tries |

**The usual case: one DSP fails, the ARM part succeeds.** Coming from V2.x, it is typical
that one of the two DSPs reports a failure while the ARM update goes through. The inverter then restarts into the Community Edition with one DSP still on its old
firmware.

After such an update the home screen can show **"Communicate Fail"** where the state should
be: the controller gets no answer from the DSPs. The update menu can still be reached. (A
Community Edition from 1.2 on adds the line "Run firmware update again" below it, once the DSPs
have been silent for 5 seconds.)

**Just start the update again**, with the same card, and repeat until both DSP lines report
success. Each run also rewrites the ARM part, which does no harm. Afterwards check in the
system information menu that DSP1 and DSP2 both show the new version. Do not leave the
inverter in operation with the DSPs on different versions.

If the same DSP keeps failing after several tries, update the DSPs one per run:

1. A card with `ARM.hex`, `ARM.bin` and `DSPS.bin` only: the first DSP reports "fail (3)" or
   "skipped (no file)", the second one is updated.
2. If the first DSP still needs the update: a card with `ARM.hex`, `ARM.bin` and `DSPM.bin`
   only.

### Why the second DSP fails

The common pattern: DSP1 is updated, DSP2 runs for a while and then fails ("Fail (8)" as far as
noted), and the same update run again succeeds for both. Seen coming from Sofar's firmware and
from a Community Edition with *Force DSP update*.

**The cause** (found in the update code, the same in the vendor's V2.90, V3.60 and V3.64, and
confirmed on an inverter): with `.bin` files, which this project's packages use, the firmware
sends DSP1 its last record and does not read the answer to it, and it does not clear its receive
buffer before it starts on DSP2. That answer (`3A 02 00 C4`, seen on an inverter) is then taken
for DSP2's reply to the start. From there on the firmware is one answer out of step and sends
each record while DSP2 is still writing the one before, until a record is lost: "Fail (8)" after
a while. With `.hex` files, as in the vendor's packages up to V3.00, the last answer is read.

**The fix** (CE 1.7, [whats-new-1.7.md](whats-new/whats-new-1.7.md#dsp-update-dsp2-no-longer-fails-on-the-first-run)): the receive buffer is cleared before DSP2
starts. Nothing has been sent to DSP2 at that point, so only the stale answer goes; every byte
sent to the DSPs is the same as before. With a test build that showed what it cleared, the same
4 bytes were found on each forced update, and both DSPs succeeded on the first try every time.

The fix works only when the firmware that runs the update has it: the DSPs are programmed by the
firmware running before the update (below). An update from Sofar's firmware or from an older
Community Edition can still fail on DSP2 once; then run it again, as described above.

### About the DSP part

- The DSP files are the vendor's, byte for byte (`reference/firmware_V364`; the build checks
  their SHA-256).
- The DSPs are programmed by the firmware that is running when you start the update: the
  vendor's older version on the first run, the Community Edition on a repeated run. The update
  code is the same in both, with one exception from CE 1.1: a DSP file that ends too early gives
  a failure where the original hangs.
- The update sends `DSPx.hex` when it is there and `DSPx.bin` only without it (Sofar's order).
  Sofar's 2.90 and 3.00 packages have both, with the same data; 3.60, 3.64 and the Community
  Edition only the `.bin`. A package copied over an old folder leaves the old `.hex` behind: the DSPs
  get the old version, fault ID 94 after the restart. Format the card before copying the folder.
- The emulated DSPs do not implement the update protocol, so a DSP update cannot be run in the
  emulator. What was compared there is its start: with DSP files on the card, the bytes sent
  to the DSPs after the update is started are identical for Sofar's V3.60 image and the
  Community Edition 1.1.

## Going back

Returning from the Community Edition to the vendor's firmware has been tested on a real inverter.

- To the vendor's V3.64: the same procedure with `ARM.hex` and `ARM.bin` from
  `reference/firmware_V364/ES3000firmware` (no DSP files needed: the DSPs already run V3.64).
- To any other vendor version: its complete package, ARM and DSP files together
  (`reference/firmware_V360/ES3000firmware` with all four files for V3.60). With the ARM part
  alone the DSPs would report another version and the inverter stops with fault ID 94.

A vendor image is never mistaken for a Community Edition image, so the question about skipping
the DSP update does not appear and the DSP files on the card are installed.

The vendor's firmware does not know the Community Edition's own settings (Pause Battery
Current, the cell voltage protections, Soft charge, *Force charge at SOC*, the remembered password, the SD card event log) and ignores
them. In particular **a pause ends with the update**: the battery current comes back by
itself (seen in the emulator: V3.60 started with the pause setting in the memory uses the
battery's normal limits). The settings stay where they are, in a part of the settings memory
the vendor's V3.60 does not use, and a later Community Edition finds them again. If you use a Discharge
Depth above 80 %, set both depths back to 80 % first (*Low Battery Limits*), also before an older Community Edition: they charge
from the grid at 15 % again.

On the older board the vendor's 3.x can show an almost black picture; go back to 2.x there.

Keep the vendor package on a second SD card before you start.

## The dark, shifted picture

The vendor's 3.x firmware can start with an almost black picture: the text is only visible from a
steep angle, and it sits about a third of the screen to the right, with its right part cut off. Seen on
the older board, never on the newer one, although both use the screen setup v1.

From V3.00 on the firmware supports two LCD panels and decides which one is fitted by reading one pin
at start-up. It reads the pin a few microseconds after switching it to input. The older board's boot
loader has just held that line low, the newer board's has not touched it: most likely that is why the
line has not reached its level only on the older board. The firmware then picks the wrong setup, v2: a
column offset of 72 pixels and a contrast voltage that is too high. The Community Edition waits 50 ms
before it reads the pin. Confirmed on a real inverter: the same device shows a normal picture with the
fixed image. The code before and after, the boot loader's part, and why no test found it:
[two bugs in depth](two-bugs-in-depth.md#the-dark-shifted-picture).

## What the boot loader checks

Read from its code ([bootloader.md](bootloader.md)):

- In the file: only the checksum of each hex record. A record with a wrong checksum is skipped
  without a word, and the image after it is then shifted. `ARM.bin` is not checked at all. Nothing
  checks the size, the version or the whole image, and nothing is verified after programming.
- Before it starts the application: nothing. Once the mark is 0x55 it starts whatever is in the
  flash.
- While the mark is 0xAA (an update that did not finish) it installs again at every start.
  Swapping the card and switching off completely is therefore a real way back, as described above.
- With v2 the mark stays 0xAA until the new application has started (from CE 1.8: has run
  for 45 seconds), and without a file
  on the card nothing is erased. A damaged file that faults at its start can be replaced on the card
  there; with v1 it cannot.

## Recovery without the application

The card cannot help once the mark is 0x55 and the application does not run: a damaged `ARM.hex` with
v1 (a record with a wrong checksum is skipped, the rest is installed shifted), or a half-written
application that was started by v2. An update over Wi-Fi that broke off with v2
waits for the file over the serial line and does not read the card. Have one of these ready before the first flash:

- an SWD debug probe for the LPC1768 (also a way to make a full backup of the flash first; the
  two inverters that were read have no code read protection, [bootloader.md](bootloader.md)),
- the LPC1768 serial ISP loader (UART0 with the ISP pin held low at reset).

## What was checked instead of hardware

See [verification.md](verification.md).
