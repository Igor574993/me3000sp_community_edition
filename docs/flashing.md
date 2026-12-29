# Installing and updating

A step-by-step guide. You need no programming knowledge, only an SD card and about half an hour.

| I want to | Go to |
|---|---|
| install the Community Edition on an inverter that runs **Sofar's firmware** (2.x or 3.x) | [Prepare](#prepare), then [From Sofar to the Community Edition](#from-sofar-2x-or-3x-to-the-community-edition) |
| update an inverter that **already runs the Community Edition** | [Prepare](#prepare), then [From one Community Edition to the next](#from-one-community-edition-to-the-next) |
| go **back to Sofar's firmware** | [Going back](#going-back-to-sofars-firmware) |
| solve a problem | [Troubleshooting](#troubleshooting) |
| rescue an inverter whose **screen stays dead** | [The inverter looks dead after an update](unbricking.md) |

> **CE 4.3 is Community Edition firmware built on Sofar's V3.64.** Numbers with "CE" in front are the Community
> Edition's own and do not compare with Sofar's. CE 4.0 came after CE 1.8.
>
> **Please read this once.** The firmware is unofficial and comes without any warranty; you install it at your own
> risk, and it may void the warranty of the inverter. The SD card is behind a cover of the inverter: if you are not
> sure how to open it safely, ask an electrician. **Read [SAFETY.md](../SAFETY.md) first.** Not tested from Sofar
> 1.x: if your inverter still runs 1.x, please ask in an [issue](../../../issues) first.

How the update works inside, and recovery with hardware tools, is on a separate page for
developers: [flashing-details.md](flashing-details.md).

## Prepare

### 1. Find out which version you have

On the inverter, press **Back** for the main menu and choose **3. System Information**.

- **Sofar 2.x:** *Software Version* is on the first page.
- **Sofar 3.60 and 3.64:** the first page shows no software version. (*Safety Cert. Version* is
  something else.) Press **Down** to page 2, "Service Code: Press Enter to view!", press **OK**
  and enter the password **0715**.
- **Community Edition:** the boot screen shows it (for example "CE 1.8"; CE 1.5 and older show "v1.5").

| Sofar 2.90 | Sofar 3.60, page 2 | Sofar 3.60, after the password |
|---|---|---|
| ![Version in Sofar 2.90](img/flashing/sofar2_version.png) | ![Service code page](img/flashing/sofar3_service_code.png) | ![Versions in Sofar 3.60](img/flashing/sofar3_version.png) |

Write the version down. It is also a good idea to **take a photo of every System Information
page**: they show your settings.

### 2. Get the firmware you have now, as your way back

Before you change anything, download the Sofar firmware of exactly **your current version** and
keep it. Many versions are collected in this
[firmware archive (Google Drive)](https://drive.google.com/drive/folders/1-AcNeoWvFcYnqnImUBnOYreo2CHbupfR),
which is kept by users.

**Look into its `ES3000firmware` folder: is there an `ARM.hex`?** An older inverter (built-in
Wi-Fi) usually needs that file ([which one you have](unbricking.md#which-inverter-do-you-have)),
and Sofar's 3.60 and 3.64 downloads do not have it. Take
[this project's copy](unbricking.md#sofars-firmware-on-the-rescue-card) of those two instead.

(Not needed if you already run the Community Edition and kept the files from the first time.)

### 3. Download the Community Edition

**Around New Year**, coming from CE 4.1 or older or from Sofar's firmware: install before midnight on 31 December, not in the last minutes
of the year, and not on 1 January; the yearly PV history can move one year too far
([why](whats-new/whats-new-4.2.md#energy-counters-and-history)). From 2 January on it is safe again.

Get `ME3000SP_CE_v<version>.zip` from the [releases page](../../../releases). There is one
package for every inverter. The file with `emulator` in its name is not for the inverter.

### 4. Prepare the SD card

1. Switch off **both** the AC breaker (grid) and the battery isolator, and wait 5 minutes.
2. Remove the communication cover, press the SD card and take it out.
3. Put the card into a PC. If you want to keep the statistics files on it, copy them first:
   the next step erases the card.
4. Format the card as **FAT32**.
5. Unzip the package and copy the folder **`ES3000firmware`** to the card, with these four
   files in it and nothing else:

   ```
   ES3000firmware
     ARM.hex
     ARM.bin
     DSPM.bin
     DSPS.bin
   ```

   Keep both ARM files: an older inverter usually installs `ARM.hex`, a newer one `ARM.bin`. Do not copy the
   folder over an old one: old DSP files left in it (often Sofar's `DSPM.hex` / `DSPS.hex` from 2.90 or
   3.00) are sent to the DSPs first, and the inverter stops with fault ID 94 after the update.
6. Put the card back, switch on the battery, wait 5 seconds, then switch on the AC. Leave the cover off
   until the update is done and checked: if it has to be repeated, the card is within reach.

Choose a moment when the grid is available and nothing important hangs on the backup (EPS)
output: the inverter restarts during the update.

## From Sofar 2.x or 3.x to the Community Edition

You can go directly from any Sofar version. **No steps in between are needed**; updates straight
from 2.90 and from 3.40 have been done on a real inverter.

> **If you are on 2.x, do not install Sofar's official 3.x first.** On an older inverter (built-in
> Wi-Fi, only an antenna outside) it can go wrong in two ways: Sofar's 3.60 and 3.64 downloads lack the
> file it needs and leave a [blank screen](unbricking.md#why-sofars-own-download-can-do-this), and
> Sofar's 3.x can show an [almost black picture](unbricking.md#the-dark-picture). The Community Edition
> has neither problem and fits both kinds of inverter.

**1.** Press **Back** for the main menu and choose **4. Software Update**.

**2.** Enter the password **0715**: Up / Down change a digit, OK goes to the next one.

| Main menu | Password |
|---|---|
| ![Main menu](img/flashing/main_menu.png) | ![Password](img/flashing/password.png) |

**3.** Start the update:

- **Sofar 2.90, 3.00 and 3.40:** the **OK after the last digit starts the update at once**. There is
  no further question.
- **Sofar 3.60 and 3.64:** a menu appears. Choose the first line, **1. Update(PCS)**. (PCS is the
  inverter itself. *Update(BAT)* is for a battery; do not use it.)

  ![Update menu in Sofar 3.60](img/flashing/update_menu_sofar3.png)

**4.** Wait, and **do not switch anything off**. The inverter updates three processors one after
the other: DSP1, DSP2 and ARM. The two DSPs take several minutes. The screen shows a result
line for each DSP, then "Updating ARM...".

**5.** A few seconds later the inverter restarts by itself, and the boot screen shows **ME3000SP
Community Edition**. Leave the card in and the power on until the home screen no longer shows *Keep SD card
in: … s* (newer inverters, up to 45 seconds): a restart in that time installs again from whatever card is in
the slot. Then go on with step 6.

**6.** Now check the two DSPs: *Community Extras → System Information* must show **V3.64** for
DSP1 and DSP2, and the line must say *DSP versions*, not *DSP DIFFERS!*.

![System Information](img/upcoming/build_info_ce.png)

**7.** Compare your settings with the photos. Then switch off AC and battery, close the cover,
and switch on the battery and, 5 seconds later, the AC.

**What is normal at this first update**

- **One DSP fails and the ARM part succeeds.** This is common when coming from 2.x and nothing
  is broken: [run the same update again](#if-a-dsp-update-fails).
- **The home screen says "Communicate Fail"** afterwards. It is the same case: run the update
  again.
- **The screen stays dead** after the restart: it is most likely not broken,
  [what to do](#if-the-screen-is-dead-after-the-update).
- **With a Pylontech battery the top of a charge is gentler, and a charge or discharge can stop
  by a single cell.** Soft charge and the cell protections are on by default
  ([what they do](pylontech-battery-protections.md)).

## From one Community Edition to the next

Coming from **CE 1.6 or later** only the ARM part is updated: the DSPs already have V3.64. Coming from **CE 1.5
or older** there is no question in step 3 and the DSPs are updated too, which takes several minutes, as in an
[update from Sofar's firmware](#from-sofar-2x-or-3x-to-the-community-edition). Keep all four files on the card.

**1.** Press **Back** for the main menu, choose **4. Software Update** and enter the password
**0715**.

**2.** Choose the first line of the menu.

**3.** The inverter tells you that no DSP update is needed. Leave **Skip DSP update** selected and press **OK**.

![Community Edition update](img/upcoming/update_question.png)

**4.** "Start Update" stays alone on the screen for 3 to 20 seconds while the battery current is
brought to zero. Then the DSP lines read "skipped (up to date)", the ARM part is updated and the
inverter restarts.

![After choosing skip](img/upcoming/update_skipped.png)

**5.** The boot screen shows the new version. Your settings are kept. Leave the card in until *Keep SD card
in* is gone from the home screen ([step 5 above](#from-sofar-2x-or-3x-to-the-community-edition)).

**6. Check that the new version is really installed.** Rarely the update ends without installing
the new firmware, and nothing says so: the old version simply starts again.

For the first minute after the start the home screen shows the version between the date and the time, for
example **CE4.3**. If it is the version you downloaded, go on with step 7.

If it shows another version or nothing, or you missed that minute: open **Community Extras → System Information**
and compare **Version** and **Built on** with the release.

![System Information: version and build date](img/flashing/build_info_version.png)

If it still shows the old version, run the update again (steps 1 to 5); see also
[If the old version is still there](#if-the-old-version-is-still-there).

**7.** Switch off AC and battery, close the cover, and switch on the battery and, 5 seconds later, the AC.

**Good to know**

- **The question does not appear?** Then a DSP is not on V3.64 or does not answer, and the inverter updates the
  DSPs as well, which is what it needs.
- **A pause stays a pause.** If *Pause Battery Current* was on before, it is on afterwards.

## Going back to Sofar's firmware

Tested on a real inverter. It is the same procedure with Sofar's files.

**Before you start**, while the Community Edition still runs:

- **A Discharge Depth above 80 %:** set both numbers (Discharge Depth and EPS) back to 80 % on *Community Extras → Pylontech Batteries →
  Low Battery Limits* ([why](discharge-depth.md#how-to-go-back)). Do the same before you install an older Community Edition.
- **Timing Mode:** Sofar's firmware knows only two windows, and no types, no OFF and no Auto: window 1
  charges and window 2 discharges, always, at their stored times and powers. If you use Timing Mode, set
  window 1 to Charge and window 2 to Discharge, both with the power you want, or choose
  another work mode; check Timing Mode again afterwards.

Then:

1. [Prepare the SD card](#4-prepare-the-sd-card) with the `ES3000firmware` folder of the Sofar
   version **you came from**, complete: the ARM files and the DSP files of that version. **On an older
   inverter (built-in Wi-Fi) there must be an `ARM.hex`**, else the screen stays blank afterwards. For 3.60 and
   3.64 take this project's copies ([3.60](../reference/firmware_V360/ES3000firmware),
   [3.64](../reference/firmware_V364/ES3000firmware)): Sofar's downloads lack it
   ([why](unbricking.md#why-sofars-own-download-can-do-this)).
2. *Software Update*, password **0715**, first line of the menu.
3. Wait until the inverter has restarted. If a DSP fails,
   [run the update again](#if-a-dsp-update-fails).
4. Switch off AC and battery, close the cover, and switch on the battery and, 5 seconds later, the AC.

Keep in mind:

- **On an older inverter** (built-in Wi-Fi) Sofar's 3.x can show an almost black picture. Go back to
  2.x instead.
- **The Community Edition's additions are gone**: a pause ends, and there are no cell protections.
- If you return to the Community Edition later, it finds its own settings again.

## Troubleshooting

| What you see | What to do |
|---|---|
| The screen stays dead after the update | [most likely not broken: what to do](#if-the-screen-is-dead-after-the-update) |
| "Update DSP1 Fail!" or "Update DSP2 Fail!" | [run the same update again](#if-a-dsp-update-fails) |
| "Communicate Fail" on the home screen | [run the same update again](#if-a-dsp-update-fails) |
| "DSP DIFFERS!" in *Community Extras → System Information* | [run the same update again](#if-a-dsp-update-fails) |
| "WARNING" at the start of the update (CE 1.8 or later installed) | nothing has been changed. Choose *Cancel* and [copy the missing or damaged file](unbricking.md#the-inverter-warned-me-before-an-update) |
| Fault ID 94 after the update (DSP version not consistent) | an old file was installed: old `DSPM.hex` / `DSPS.hex` left in the folder, or a card with an old folder was in the slot at a restart while *Keep SD card in* still showed. Format the card, copy the folder again, run the update again |
| "SD Card Fault!" | nothing has been changed. Format the card as FAT32, copy the folder again, try again; or try another card |
| "Update ARM Fail!" | [the ARM files were not found](#if-the-old-version-is-still-there) |
| After the restart the old version is still there | [check the card](#if-the-old-version-is-still-there) |
| The picture is almost black, or shifted to the right | you are running Sofar's 3.x on an older inverter ([why](two-bugs-in-depth.md#the-dark-shifted-picture)): [install the Community Edition](#from-sofar-2x-or-3x-to-the-community-edition). The text can be read from a steep angle |
| A logger or Home Assistant gets no answer on RS485 | [RS485 is silent](#if-rs485-is-silent) |

### If the screen is dead after the update

It is most likely not broken.

- **Older inverter (built-in Wi-Fi), or the power failed during the update:** switch off **BOTH the AC
  and the battery**, leave the card in, wait a **full 5 minutes** (a short off-and-on does not help),
  switch on again and give it 10 minutes.
- **Newer inverter (port for a Wi-Fi stick):** start with a fresh card, see the page below.

Still dead? Do not switch on without a good card. **[The inverter looks dead after an update](unbricking.md)**
goes through the rescue step by step.

### If a DSP update fails

**Start the same update again**, with the same card. Repeat until both DSPs report success. Each
run also writes the ARM part again, which does no harm.

![Update with a DSP failure](img/upcoming/update_dsp_fail.png)

Afterwards check *Community Extras → System Information*: DSP1 and DSP2 must both show V3.64. Do
not leave the inverter running with two different DSP versions.

If the same DSP keeps failing after several tries, update them
[one per run](flashing-details.md#if-a-dsp-update-fails).

### If the old version is still there

Check with *Community Extras → System Information* (*Version* and *Built on*), see
[step 6](#from-one-community-edition-to-the-next) of the update. Then:

- Is the folder called exactly `ES3000firmware`, directly on the card and not inside another
  folder?
- Are `ARM.hex` **and** `ARM.bin` in it? An older inverter usually installs the hex file, a newer
  one the bin file.
- Are there files of another version in it? Remove them: the two files must be the same version.
- Format the card as FAT32, copy the folder again and repeat the update.
- If you were installing Sofar's 3.60 or 3.64:
  [use this project's copies](unbricking.md#sofars-firmware-on-the-rescue-card), which have the `ARM.hex` an older
  inverter needs.

### If RS485 is silent

- In *Enter Setting → Meter Control*, the setting must be **Disable**, unless an external energy
  meter is connected to RS485. With *Enable* the inverter asks the meter and answers nobody.
- Sofar's own V3.64 sets *Meter Control* to **Disable** once, at its first start. If an external
  meter is connected, set it back to *Enable* after installing Sofar V3.64.
- **After an update from Sofar 3.40 or older to Sofar 3.60**, RS485 is silent although the menu shows *Disable*.
  Open *Meter Control* and press **OK** on *Disable*: it works at once. The Community Edition does not have this
  fault.

### Nothing helps

Open an [issue](../../../issues) and say which version you came from, which package you used,
what the screen showed (a photo is best) and what you have already tried.
