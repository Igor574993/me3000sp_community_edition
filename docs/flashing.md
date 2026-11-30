# Flashing

> Release 1.0 has been installed and runs on **one real inverter** (V1 hardware); that is the
> whole hardware experience so far. Everything below about the boot
> loader is read from the application's side: the boot loader itself is not part of any
> firmware package and has not been examined. Flash only if you accept that the device may need
> a hardware tool to recover, and work on the inverter only as its manual allows.

> **Screen dead after flashing? Switch off BOTH the AC and the battery, wait a full
> 5 minutes, then switch on again.** A short off-and-on does not help; the same inverter that
> looked bricked started normally after 5 minutes without any power. Do this before anything
> else: [If the screen is dead after the update](#if-the-screen-is-dead-after-the-update).

## How an update works

The control board has two programs in the LPC1768 flash:

| Flash | Program | Updated by |
|---|---|---|
| 0x00000..0x17FFF | boot loader (factory programmed) | nothing; never part of an update |
| 0x18000.. | application = `ARM.bin` | the boot loader |

The application does **not** program itself. "Start Update" in the menu does this:

1. Initialises the SD card.
2. Tries to update the two DSPs from `DSPM` / `DSPS` files in `/ES3000firmware/` (`.hex` first,
   then `.bin`). The application sends these to the DSPs itself. With no such file it sends
   nothing and shows a DSP update failure with code 3 ("file not found") for each DSP
   (a Community Edition from 1.1 on shows "DSP1 skipped (no file)" instead).
3. Looks for `/ES3000firmware/ARM.hex`, then `/ES3000firmware/ARM.bin`. It only checks that one
   of them can be opened; it does not look at the content.
4. If found: writes the byte 0xAA to EEPROM addresses 0x2000 and 0x6000. In either case the
   device restarts about 5 seconds later. The boot loader sees the mark, reads the file and
   programs the application area.
5. A running application writes 0x55 to EEPROM 0x2000 early at start-up.

Release 1.0 of the Community Edition does steps 1 to 5 exactly like the original, so going
back to the original firmware works the same way as installing this one. A Community Edition
from 1.1 on differs in three places, none of them in the hand-over to the boot loader (steps
3 to 5):

- Between step 1 and 2, **only when the card holds no DSP file** and the inverter is not in
  EPS operation, it sets the battery current to 0 A and waits until the battery power is zero
  (3 to 20 seconds). With a DSP file on the card nothing is added, and the DSP update starts
  as in the original.
- A missing DSP file is reported as "skipped (no file)", not as failure 3.
- Before step 1, when the ARM file on the card is itself a Community Edition image (it ends
  with the marker `FWR_COMM_ED_v<version> DSP_<version>`), the card holds DSP files, and both
  DSPs already run that DSP version: a screen offers to skip the DSP update (the default) or
  to force it. With skip, step 2 treats the DSP files as absent. A vendor image has no marker,
  so going back to the vendor's firmware is never shortened.
- The screen carries two hints (dead screen after the restart; run the update again after a
  DSP failure). They are text only: nothing waits for a key.
- A DSP file that ends too early ends the DSP update with a failure; the original waits
  forever.

## Before you start

**1. Find out the current firmware version.** Look it up in the inverter's system information
menu (software version, DSP1 and DSP2 software version) and write it down before you change
anything. Everything else depends on it.

**2. Get the firmware of that version first.** Download the vendor package of exactly the
version the inverter runs now and put it on a second SD card, before you flash anything newer.
Vendor packages of many versions are collected here:
[firmware archive (Google Drive)](https://drive.google.com/drive/folders/1-AcNeoWvFcYnqnImUBnOYreo2CHbupfR)
(a collection kept by users, not an official source).

This is the way back: flashing the complete package of the version the inverter came from puts
the ARM and both DSPs back on one version that is known to have worked on this device.

**3. No intermediate versions.** An inverter on V2.x can take the Community Edition full
release directly. This was done on a real inverter: V2.90 to the Community Edition in one
update. Update failures seen with the vendor's V3.60 package come from that package having no
`ARM.hex` (see "Use ARM.hex" below), not from the size of the jump. Every package of this
project contains it.

| Inverter is on | Install |
|---|---|
| any version other than V3.60 | Community Edition, **full release** |
| V3.60 (Sofar's or a Community Edition) | Community Edition, **community update** |

**4. On V2.x: do not install Sofar's official 3.x firmware.** On V1 hardware the vendor's 3.x
firmware can start with an almost black screen: it picks the wrong LCD panel type at start-up
(details in the [README](../README.md#fixed-dark-shifted-screen-on-v1-hardware)). The hardware
version is not easy to find out: the firmware does not show it. So treat every inverter that
is still on V2.x as if it could be V1 hardware and go straight to the Community Edition full
release. It has the fix and is right for either hardware.

## Two packages

The inverter has three processors: the ARM control board and two DSPs (`DSPM`, `DSPS`) that
run the power stage. The ARM firmware and the DSP firmware of one vendor version belong
together: they talk over an internal serial link whose messages can change between versions.
The Community Edition is the V3.60 ARM firmware, so the DSPs must run V3.60 too.

| Package | Content of `ES3000firmware/` | Use it when |
|---|---|---|
| **Full release** `ME3000SP_CE_v<version>_full.zip` | `ARM.hex` and `ARM.bin` (Community Edition, the same image in two forms), `DSPM.bin`, `DSPS.bin` (the vendor's V3.60 files, unchanged) | the inverter is on any firmware version **other than V3.60** |
| **Community update** `ME3000SP_CE_v<version>_update.zip` | `ARM.hex` and `ARM.bin` (Community Edition) only | the inverter is **already on V3.60**, Sofar's or a Community Edition |

- Do not use the community update on another version: the new ARM firmware would then talk to
  DSPs of a different version.
- On V3.60 the full release is not needed: it would only rewrite the DSPs with what they
  already have, and every DSP update carries a risk of its own (below). An inverter that
  already runs a Community Edition 1.1 or later notices this by itself and offers to skip the
  DSP part of a full release; Sofar's V3.60 and Community Edition 1.0 do not, so for them the
  community update remains the right package.
- The installed version is shown in the inverter's system information menu.

## Installing

1. Take an SD card that the inverter already accepts.
2. Unzip the package and copy its `ES3000firmware` folder to the root of the card. Nothing else
   in that folder:
   - keep both `ARM.hex` and `ARM.bin` (the same image in two forms; the inverter takes the
     hex, see "Use ARM.hex" below),
   - no `DSPM.hex` / `DSPS.hex` and no files of another version,
   - with the community update, no `DSPM.*` / `DSPS.*` at all.
3. Start the update from the inverter's software update menu (see the user manual in
   `reference/manuals`).
4. Expected on the screen:
   - full release: a result line for each DSP, then the "updating" text for the ARM part. Do
     not switch off while the DSPs are being updated. If one DSP line reports a failure and
     the ARM part goes through, start the update again after the restart (see "If a DSP
     update fails").
   - community update: a failure line with code 3 for each DSP (no DSP file found, nothing
     sent), then the "updating" text for the ARM part. When the firmware that is running is a
     Community Edition 1.1 or later, the lines read "DSP1 skipped (no file)" / "DSP2 skipped
     (no file)". "Start Update" then stays alone for 3 to 20 seconds while the battery
     current is brought to zero.

   A Community Edition 1.1 or later also shows two hints on this screen: at the bottom what
   to do if the screen stays dead after the restart, and after a DSP failure the advice to
   run the same update again. Neither stops the update.

   If the ARM line shows a failure, no ARM file was found and the ARM firmware is unchanged.
5. After the restart the boot screen shows "ME3000SP Community Edition" and the version.
   **If the screen stays dead:** switch off both the AC and the battery, wait a full
   5 minutes and switch on again (next section).

## If the screen is dead after the update

1. Switch the inverter off completely, **BOTH the AC and the battery** (with one of them
   still on, the controller may stay powered), and leave it off for a **full 5 minutes**,
   then switch it on again. This really helps: in practice it is the step that most often
   brings the device back.

   > **Do not shorten the wait.** It has been demonstrated on a real inverter that a short
   > power cycle does not help: the screen stays dead and the device appears permanently
   > bricked. The same device started normally after it had been without battery and AC for
   > 5 minutes. Do not conclude that the inverter is bricked before you have done this.

2. If the screen is still dead: take the SD card out and format it as FAT32 on a PC.
3. Copy the `ES3000firmware` folder to the card again, **with `ARM.hex` in it**, put the card
   back and restart the inverter (off and on, battery and AC). If the files came from the
   vendor's official V3.60 package, which has no `ARM.hex`, use the V3.60 files of this project
   instead (`reference/firmware_V360/ES3000firmware`, see "Use ARM.hex" below).

The inverter is known to corrupt the SD card now and then, and it does not start with a
corrupted card: that is why a freshly formatted card is part of the recovery.

If neither helps, see "Recovery without the application" below.

## Use ARM.hex

The ARM firmware can be on the card as `ARM.hex` (Intel hex text) or `ARM.bin` (raw binary).
The inverter looks for `ARM.hex` first and only takes `ARM.bin` when there is no hex file.

**On a real inverter the update from `ARM.hex` proved much more reliable than from `ARM.bin`.**
That is why every package of this project contains `ARM.hex` next to `ARM.bin`, and why the
build writes both.

What is known and what is not:

- Known: the vendor's packages up to V3.00 hold every file as `.hex` and `.bin`, so on those
  versions the boot loader has always been fed the hex file. The vendor's V3.60 package is the
  first that has only `.bin` files, and that is the one that gave trouble.
- Known: the two files hold the same bytes. `firmware/tools/bin2hex.py` makes the hex from the
  binary, and its recipe is proven: it rebuilds the vendor's own `ARM.hex` of V2.90 and V3.00
  byte for byte.
- Not known: why the boot loader copes better with the hex file. Its code is not available. A
  hex file carries an address and a checksum with every 16 bytes, which a raw binary does not;
  whether that is the reason is a guess.

**Use the V3.60 of this project, not the official download.** For the vendor's V3.60 take
`reference/firmware_V360/ES3000firmware`: the vendor's unchanged `ARM.bin`, `DSPM.bin` and
`DSPS.bin`, plus an `ARM.hex` generated from that `ARM.bin`. The official V3.60 package is the
same firmware without the hex file. This matters when you go back to the vendor's firmware.

The DSP files stay `.bin`: the vendor's DSP hex files cannot be rebuilt exactly from the
binaries (see `reference/README.md`).

## If a DSP update fails

The result line of a DSP shows a code:

| Code | Meaning |
|---|---|
| 3 | no file for this DSP on the card (expected with the community update), or the file cannot be read. When the running firmware is a Community Edition 1.1 or later, a missing file is shown as "DSP1 skipped (no file)" / "DSP2 skipped (no file)" and code 3 only means that the file cannot be read |
| 4 | the DSP did not answer the start of the update |
| 5, 6, 7 | the DSP answered, but the handshake before the data failed |
| 8 | a data record was not acknowledged after four tries |

**The usual case: one DSP fails, the ARM part succeeds.** Coming from V2.x with the full
release, it is typical that one of the two DSPs reports a failure while the ARM update goes
through. The inverter then restarts into the Community Edition with one DSP still on its old
firmware.

**Just start the update again**, with the same card, and repeat until both DSP lines report
success. Each run also rewrites the ARM part, which does no harm. Afterwards check in the
system information menu that DSP1 and DSP2 both show the new version. Do not leave the
inverter in operation with the DSPs on different versions.

If the same DSP keeps failing after several tries, update the DSPs one per run:

1. A card with `ARM.hex`, `ARM.bin` and `DSPS.bin` only: the first DSP reports "fail (3)" or
   "skipped (no file)", the second one is updated.
2. If the first DSP still needs the update: a card with `ARM.hex`, `ARM.bin` and `DSPM.bin`
   only.

Background for "Fail (8)" on the second DSP: reading the update code (the same in the vendor's
V2.90 and V3.60 and in the Community Edition) shows a weakness that fits this symptom. With
`.bin` files the firmware does not read the first DSP's last answer and does not clear its
receive buffer before it starts on the second DSP, so that leftover answer can be taken for
the second DSP's first reply. From then on the firmware is one answer out of step and sends
each record while the DSP is still busy with the one before. This is a diagnosis from the
code, not confirmed by measurement.

### About the DSP part of the full release

- The DSP files are the vendor's, byte for byte (`reference/firmware_V360`; the build checks
  their SHA-256).
- The DSPs are programmed by the firmware that is running when you start the update: the
  vendor's older version on the first run, the Community Edition on a repeated run. The update
  code is the same in both, with one exception from 1.1: a DSP file that ends too early gives
  a failure where the original hangs.
- The emulated DSPs do not implement the update protocol, so a DSP update cannot be run in the
  emulator. What was compared there is its start: with DSP files on the card, the bytes sent
  to the DSPs after "Start Update" are identical for Sofar's V3.60 image and the Community
  Edition 1.1 source.

## Going back

- To the vendor's V3.60 ARM firmware: the same procedure with `ARM.hex` and `ARM.bin` from
  `reference/firmware_V360/ES3000firmware` (no DSP files on the card).
- To another vendor version: the vendor's complete package (ARM and DSP files together).

Keep the vendor package on a second SD card before you start.

## What is not known

- What the boot loader checks in the file (size, checksum, version), and whether it verifies
  the flash after programming.
- What happens when the new application fails before it writes 0x55. The mark 0xAA would then
  still be in the EEPROM, so the boot loader probably programs again from the card at the next
  restart, which would allow recovery by swapping the file on the card. This is an inference.

## Recovery without the application

Have one of these ready before the first flash:

- an SWD debug probe for the LPC1768 (also the way to read the boot loader out first, if code
  read protection is not set: that would answer the open questions and give a full backup),
- the LPC1768 serial ISP loader (UART0 with the ISP pin held low at reset).

## What was checked instead of hardware

See [verification.md](verification.md).
