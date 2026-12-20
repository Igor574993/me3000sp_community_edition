# The inverter looks dead after an update

Don't panic. In most cases an ME3000SP with a dead screen after an update is **not broken**: the old
firmware has been erased and the new one is not installed yet. The small program that installs
firmware from the SD card (the *boot loader*) is still there. It is never part of an update, and it
tries again at every start until the update is finished. It only needs a good card.

> **Safety first.** The SD card is behind a cover of the inverter. Switch off **both** the AC
> breaker (grid) and the battery isolator and **wait 5 minutes** before you open it. If you are not
> sure how to do that safely, ask an electrician. See [SAFETY.md](../SAFETY.md).

## What do you see?

| What you see | Is it bricked? | What to do |
|---|---|---|
| A **WARNING** on the screen before the update | No, nothing has been changed | [Cancel, and copy the missing or damaged file](#the-inverter-warned-me-before-an-update) |
| *Community Extras → System Information*, page 2, says "You have an unknown boot loader" | No, the inverter is fine | [Share it with us](bootloader.md#share-an-unknown-boot-loader) |
| The screen stays blank after the update | Probably not | [The rescue](#the-rescue), steps 1 to 5 |
| Blank after installing **Sofar's 3.60 or 3.64** from Sofar's own download | Probably not. Typical for [older inverters](#which-inverter-do-you-have) | The card has [no `ARM.hex`](#why-sofars-own-download-can-do-this): [the rescue](#the-rescue), start with step 2 |
| The power failed during the update | Probably not | Leave the card in and do [step 1](#the-rescue). It installs again by itself |
| An almost black picture; text can be read from a steep angle | No, it runs | [The dark picture](#the-dark-picture) |
| "Update DSP1 Fail!", "Update DSP2 Fail!" or "Communicate Fail" | No | [Run the same update again](flashing.md#if-a-dsp-update-fails) |
| "SD Card Fault!" or "Update ARM Fail!" | No, the old version is still there | [Check the card](flashing.md#if-the-old-version-is-still-there) and try again |
| It starts, but still with the old version | No | [Check the card](flashing.md#if-the-old-version-is-still-there) and try again |

## The rescue

> **Newer inverter** ([port for a Wi-Fi stick](#which-inverter-do-you-have)), and the power did not fail
> during the update? Then start with **step 2**: the card itself may be the problem.

**Step 1. Five minutes without any power.** Switch off **both the AC and the battery**. Leave the
card in. Wait a **full 5 minutes**, switch on the battery and, 5 seconds later, the AC. Then give it
10 minutes.

> Do not shorten the wait. On a real inverter a short off-and-on did not help, and it looked dead for
> good. After 5 minutes without power the same inverter started normally.

**Step 2. Prepare a rescue card on a PC.** If the screen is still blank, switch off both again, wait 5
minutes and take the card out. Better still, use another SD card.

1. Format it as **FAT32**.
2. Download `ME3000SP_CE_v<version>.zip` from the [releases page](../../../releases) (not the one with
   `emulator` in its name) and unzip it. It fits every ME3000SP, whatever was on it before. If you
   want Sofar's firmware instead, see [below](#sofars-firmware-on-the-rescue-card).
3. Copy its folder `ES3000firmware` to the card. It must look like this, with nothing else in the
   folder:

   ```
   ES3000firmware
     ARM.hex      <- an older inverter needs this one
     ARM.bin      <- a newer inverter uses this one
     DSPM.bin
     DSPS.bin
   ```

**Step 3. Put the card in while everything is still off.**

> **Never switch on without a good card while an update is unfinished.** A newer inverter may then try to
> start a half-installed firmware. In the worst case it never looks at the card again.

**Step 4. Switch on** the battery and, 5 seconds later, the AC. The screen can stay blank while the
firmware is being installed. **Wait 10 minutes and do not switch off.** Leave the cover off until the
inverter works again: the card may be needed once more.

**Step 5. When it starts, check the DSPs.** The rescue installs only the main firmware. The two power
processors (DSP1 and DSP2) may still have another version.

- **Community Edition:** open *Community Extras → System Information*. If DSP1 and DSP2 both show
  V3.64, you are done.
- **If they do not, or with Sofar's firmware:** run the update once more from the menu (*Software Update*,
  password **0715**, first line if there is a menu). Repeat it until both DSPs report success
  ([details](flashing.md#if-a-dsp-update-fails)). Until then "Communicate Fail" or a fault is normal.

When it works and *Keep SD card in* is gone from the home screen, switch off the AC and the battery,
close the cover, and switch on the battery and,
5 seconds later, the AC.

**Still blank?** Repeat steps 2 to 4 once with a different SD card, and prepare it on a different PC if
you can. After that, see [When the card does not help](#when-the-card-does-not-help).

**Do not leave the inverter switched on with a blank screen for hours.** It may be installing a bad file
again and again, which wears out its memory. Switch off AC and battery until you have the next card.

## Which inverter do you have?

Two kinds of ME3000SP are known, and their boot loaders behave very differently. Look at the outside:

| | Older inverter | Newer inverter |
|---|---|---|
| Wi-Fi | **built in**; only an antenna is outside | a **port for a Wi-Fi stick** under a screwed cover |
| Installs | **only `ARM.hex`** | `ARM.bin`, or `ARM.hex` if there is no `ARM.bin` |
| No file, or the card cannot be read at all | has **already erased** the old firmware: blank screen | starts what is installed, normally the old firmware |
| Risk of a blank screen | **higher** | lower |

**You do not need to know which one you have.** A card with **both files**, of the **same version**, works
on every ME3000SP we know. The outside is only a rough guide: at least one inverter with built-in Wi-Fi behaves like
the newer ones. If the inverter runs CE 4.0 or later, *Community Extras → System Information*, page 2, says it for certain:
boot loader 1.0 installs only `ARM.hex`, 2.0 `ARM.bin` first.

## Why Sofar's own download can do this

Sofar's packages up to 3.00 that we have seen contain the firmware twice, as `ARM.hex` and as
`ARM.bin`. **Sofar's 3.60 and 3.64 packages contain only `ARM.bin`.** That is fine for a newer
inverter. On an older one this happens:

1. The update menu accepts `ARM.bin`. Sofar's firmware does not warn you (the Community Edition does, from CE 1.8).
2. The inverter restarts, and the boot loader erases the old firmware.
3. It looks for `ARM.hex`, does not find it, and stops. The screen stays blank.

Switching off and on only repeats steps 2 and 3. A card with `ARM.hex` ends it: do
[the rescue](#the-rescue) from step 2.

**Before you install any package from Sofar, look into its `ES3000firmware` folder.** If there is no
`ARM.hex`, do not use it on an older inverter.

**Never rename `ARM.bin` to `ARM.hex`.** They are different formats, and the inverter can end up in a
state that no card repairs.

### Sofar's firmware on the rescue card

This project keeps Sofar's unchanged firmware with the missing `ARM.hex` added:
[3.60](../reference/firmware_V360/ES3000firmware) and
[3.64](../reference/firmware_V364/ES3000firmware). [2.90](../reference/firmware_v290/ES3000firmware) and
[3.00](../reference/firmware_v300/ES3000firmware) are there as well, with Sofar's own `ARM.hex`.

- Copy **all** files of one folder, and do not mix versions. The 2.90 and 3.00 folders also hold Sofar's
  `DSPM.hex` and `DSPS.hex`: they belong there. "With nothing else in the folder" (step 2) is for the
  Community Edition and Sofar's 3.60 and 3.64.
- On GitHub, click a file and then the **download button** ("Download raw file"). Do not use "Save link
  as": it can save a web page under the name of the firmware file.
- `ARM.hex` must be about 1 MB, and `ARM.bin` about 345 to 395 KB. Do not open and save them in an
  editor.
- On an older inverter, Sofar's 3.x can show [the dark picture](#the-dark-picture) and look dead
  although it runs. The Community Edition does not have this fault.

## The dark picture

If the screen is almost black, look at it from a steep angle, with a torch if needed. If you can see
text, shifted to the right, the inverter is **running**. It is a fault of Sofar's 3.x, seen on the
older inverter (built-in Wi-Fi)
([why](two-bugs-in-depth.md#the-dark-shifted-picture)). Install the Community Edition, or go back to
Sofar's 2.x, [from the menu](flashing.md#from-sofar-2x-or-3x-to-the-community-edition) as usual.

## When the card does not help

A few cases cannot be repaired with a card:

- a damaged firmware was installed, and the boot loader believes that the update is finished;
- a newer inverter was switched on without a good card in the middle of an update, and started a
  half-installed firmware;
- an update over Wi-Fi broke off on a newer inverter: it may wait for the file over Wi-Fi and not read
  the card. Always update from the SD card.

The controller can then still be programmed directly with a hardware tool, by someone with
electronics experience: [recovery without the application](flashing-details.md#recovery-without-the-application).

Before that, please open an [issue](../../../issues) and tell us:

- older or newer inverter (built-in Wi-Fi or a port for a stick);
- which version it had, and which package you installed;
- the names and sizes of the files on the card;
- what the screen and the LEDs show (a photo helps), and what you have tried.

## The inverter warned me before an update

Nothing has been changed yet. Choose **Cancel**. The Community Edition shows this warning when a file your inverter
needs is missing, empty or damaged (CE 1.8 or later must be installed; damage is found from CE 4.0 on):

- **"Boot loader 1.0 needs it. It is missing or empty":** put `ARM.hex` of the same version into the
  folder `ES3000firmware` and start the update again. For Sofar's 3.60 and 3.64 take the files
  [from here](#sofars-firmware-on-the-rescue-card); every package of this project has the file.
- **"ARM.bin (or ARM.hex) on this card is empty":** the copy went wrong. Copy the files again.
- **"No firmware file found":** check the name of the folder, `ES3000firmware`, and that the files are in it.
  Do not choose *Update anyway*: the old main firmware would stay, and DSP files on the card would be written.
- **"damaged, or not for this inverter"** or **"cannot be read"**: copy the files from the ZIP to
  the card again, or use another card. Do not choose *Update anyway* with a damaged `ARM.hex`: a good card
  may not repair that afterwards.
- **"not the same firmware"**: the card has `ARM.hex` and `ARM.bin` of two versions, or one is
  damaged. Copy all files of one package.
- **"could not be checked"**: the card is very slow, or the inverter was busy. Try again, then use
  another card.
- **"Boot loader not known":** copy both `ARM.hex` and `ARM.bin` of the same version. Please also
  [share your boot loader](bootloader.md#share-an-unknown-boot-loader).

*Update anyway* starts the update in spite of the warning. If the warning said BRICK, the screen then most likely
stays blank until you follow [the rescue](#the-rescue). After a damaged `ARM.hex` even the rescue may not work.

## How to avoid it

- Have **both** `ARM.hex` and `ARM.bin` on the card, of the same version. Every package of this project
  has both.
- Use a freshly formatted FAT32 card with nothing but the one `ES3000firmware` folder. The inverter
  sometimes damages its card.
- Prepare a **second card** with the same files before you start.
- Do not switch anything off or take the card out until the new version is on the screen. The inverter may
  be installing, also while the screen is blank or frozen: give it 10 minutes. If it is still blank then,
  follow [the rescue](#the-rescue). Once the new version is on the screen and the home screen no longer shows
  *Keep SD card in*, the card is no longer needed.

*How we know: the 5-minute wait comes from a real inverter. What [the boot loaders](bootloader.md) do was read from
their code and checked by running them on a PC; the failures were not provoked on an inverter on
purpose.*
