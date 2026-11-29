# Flashing

> Release 1.0 has **not been run on a real inverter** yet. Everything below about the boot
> loader is read from the application's side: the boot loader itself is not part of any
> firmware package and has not been examined. Flash only if you accept that the device may need
> a hardware tool to recover, and work on the inverter only as its manual allows.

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
   nothing and shows a DSP update failure with code 3 ("file not found") for each DSP.
3. Looks for `/ES3000firmware/ARM.hex`, then `/ES3000firmware/ARM.bin`. It only checks that one
   of them can be opened; it does not look at the content.
4. If found: writes the byte 0xAA to EEPROM addresses 0x2000 and 0x6000 and lets the device
   restart. The boot loader sees the mark, reads the file and programs the application area.
5. A running application writes 0x55 to EEPROM 0x2000 early at start-up.

The Community Edition does steps 1 to 5 exactly like the original, so going back to the
original firmware works the same way as installing this one.

## Two packages

The inverter has three processors: the ARM control board and two DSPs (`DSPM`, `DSPS`) that
run the power stage. The ARM firmware and the DSP firmware of one vendor version belong
together: they talk over an internal serial link whose messages can change between versions.
The Community Edition is the V3.60 ARM firmware, so the DSPs must run V3.60 too.

| Package | Content of `ES3000firmware/` | Use it when |
|---|---|---|
| **Full release** `ME3000SP_CE_v<version>_full.zip` | `ARM.bin` (Community Edition), `DSPM.bin`, `DSPS.bin` (the vendor's V3.60 files, unchanged) | the inverter is on any firmware version **other than V3.60** |
| **Community update** `ME3000SP_CE_v<version>_update.zip` | `ARM.bin` (Community Edition) only | the inverter is **already on V3.60**, Sofar's or a Community Edition |

### Recommended: vendor V3.60 first, then the Community Edition

If the inverter is on another version than V3.60, the recommended route is two steps instead of
the full release:

1. Update to the vendor's own ("vanilla") V3.60: `ARM.bin`, `DSPM.bin` and `DSPS.bin` from
   `reference/firmware_V360/ES3000firmware`, installed as described below.
2. Run the inverter and check that everything works as before: display and menus, battery
   communication, charging and discharging, meter / CT readings, your settings.
3. Then install the Community Edition with the **community update** package.

Why:

- A problem can be told apart. Anything wrong after step 1 comes from the vendor's V3.60 or from
  the update procedure, not from the Community Edition.
- Step 3 changes only the ARM firmware. The DSPs, which run the power stage, are left alone, and
  going back is one more ARM-only update with the vendor's `ARM.bin`.
- You have seen the vendor's V3.60 work on your inverter before you compare anything with it.

The full release does both in one step. It installs the same DSP files, so the end result is
the same; what is lost is the check in between.

- Do not use the community update on another version: the new ARM firmware would then talk to
  DSPs of a different version.
- On V3.60 the full release is not needed: it would only rewrite the DSPs with what they
  already have, and every DSP update carries a risk of its own (below).
- The installed version is shown in the inverter's system information menu.

## Installing

1. Take an SD card that the inverter already accepts.
2. Unzip the package and copy its `ES3000firmware` folder to the root of the card. Nothing else
   in that folder:
   - no `ARM.hex`, `DSPM.hex`, `DSPS.hex`: `.hex` files are preferred over `.bin`,
   - with the community update, no `DSPM.*` / `DSPS.*` at all.
3. Start the update from the inverter's software update menu (see the user manual in
   `reference/manuals`).
4. Expected on the screen:
   - full release: a result line for each DSP, then the "updating" text for the ARM part. Do
     not switch off while the DSPs are being updated.
   - community update: a failure line with code 3 for each DSP (no DSP file found, nothing
     sent), then the "updating" text for the ARM part.

   If the ARM line shows a failure, no ARM file was found and the ARM firmware is unchanged.
5. After the restart the boot screen shows "ME3000SP Community Edition" and the version.

## If the device appears dead after the update

1. Switch the inverter off completely, **battery and AC**, and leave it off for a
   **full 5 minutes**, then switch it on again. This really helps: in practice it is the step
   that most often brings the device back.

   > **Do not shorten the wait.** It has been demonstrated on a real inverter that a short
   > power cycle does not help: the screen stays dead and the device appears permanently
   > bricked. The same device started normally after it had been without battery and AC for
   > 5 minutes. Do not conclude that the inverter is bricked before you have done this.

2. If the screen is still dead: take the SD card out and format it as FAT32 on a PC.
3. Copy the `ES3000firmware` folder to the card again, put the card back and restart the
   inverter (off and on, battery and AC).

The inverter is known to corrupt the SD card now and then, and it does not start with a
corrupted card: that is why a freshly formatted card is part of the recovery.

If neither helps, see "Recovery without the application" below.

## If a DSP update fails

The result line of a DSP shows a code:

| Code | Meaning |
|---|---|
| 3 | no file for this DSP on the card (expected with the community update), or the file cannot be read |
| 4 | the DSP did not answer the start of the update |
| 5, 6, 7 | the DSP answered, but the handshake before the data failed |
| 8 | a data record was not acknowledged after four tries |

A failed DSP update can be started again; the ARM part is handled separately afterwards.

**"Fail (8)" on the second DSP.** Reading the update code (the same in the vendor's V2.90 and
V3.60 and in the Community Edition) shows a weakness that fits this symptom. With `.bin` files
the firmware does not read the first DSP's last answer and does not clear its receive buffer
before it starts on the second DSP, so that leftover answer can be taken for the second DSP's
first reply. From then on the firmware is one answer out of step and sends each record while the
DSP is still busy with the one before. This is a diagnosis from the code, not confirmed by
measurement.

Workaround: update the DSPs one per run, so that nothing is left over from the other one.

1. A card with `ARM.bin` and `DSPS.bin` only: the first DSP reports "fail (3)" (no file), the
   second one is updated.
2. If the first DSP still needs the update: a card with `ARM.bin` and `DSPM.bin` only.

### About the DSP part of the full release

- The DSP files are the vendor's, byte for byte (`reference/firmware_V360`; the build checks
  their SHA-256).
- The DSPs are programmed by the firmware that is running when you start the update, that is
  the vendor's older version, exactly as with the vendor's own V3.60 package. The Community
  Edition is not involved in that step.
- The DSP update has not been exercised in the emulator.

## Going back

- To the vendor's V3.60 ARM firmware: the same procedure with
  `reference/firmware_V360/ES3000firmware/ARM.bin` alone.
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
