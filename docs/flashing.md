# Installing and updating

A step-by-step guide. You need no programming knowledge, only an SD card and about half an hour.

| I want to | Go to |
|---|---|
| install the Community Edition on an inverter that runs **Sofar's firmware** (2.x or 3.x) | [Prepare](#prepare), then [From Sofar to the Community Edition](#from-sofar-2x-or-3x-to-the-community-edition) |
| update an inverter that **already runs the Community Edition** | [Prepare](#prepare), then [From one Community Edition to the next](#from-one-community-edition-to-the-next) |
| go **back to Sofar's firmware** | [Going back](#going-back-to-sofars-firmware) |
| solve a problem | [Troubleshooting](#troubleshooting) |
| rescue an inverter whose **screen stays dead** | [The inverter looks dead after an update](unbricking.md) |

> **CE numbers are not Sofar numbers.** The Community Edition counts its own releases: CE 1.1,
> 1.2 … CE 1.8, then CE 4.0. CE 4.0 comes right after CE 1.8: only the number jumped, so that nobody takes it
> for older than Sofar's 3.64. It is built from Sofar's V3.64, with fixes and additions, and installs over any
> Sofar firmware, 2.x or 3.x. Everything marked "from CE 1.x" on this page is in CE 4.0.
>
> **Not tested from Sofar 1.x.** If your inverter still runs a Sofar 1.x version, we do not know whether this
> update works. Please ask in an [issue](../../../issues) first.

> **You can always go back.** Returning from the Community Edition to Sofar's official firmware
> works the same way as installing it, and has been tested on a real inverter.

> **Please read this once.** The firmware is unofficial and comes without any warranty; you
> install it at your own risk, and it may void the warranty of the inverter. The SD card is
> behind a cover of the inverter. If you are not sure how to open it safely, ask an electrician.
> **Read [SAFETY.md](../SAFETY.md) first**: why this is not for real deployments, and where not
> to install it.

How the update works inside, and recovery with hardware tools, is on a separate page for
developers: [flashing-details.md](flashing-details.md).

## Prepare

### 1. Find out which version you have

On the inverter, press **Back** for the main menu and choose **3. System Information**.

- **Sofar 2.x:** *Software Version* is on the first page.
- **Sofar 3.60 and 3.64:** the first page shows no software version. (*Safety Cert. Version* is
  something else.) Press **Down** to page 2, "Service Code: Press Enter to view!", press **OK**
  and enter the password **0715**.
- **Community Edition:** the boot screen shows it ("CE 4.0"; from CE 1.6 on with "CE" in front, "v1.5" before). From CE 1.1 on,
  *Community Extras → System Information* does too.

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

**Look into its `ES3000firmware` folder: is there an `ARM.hex`?** An older inverter (built-in Wi-Fi) needs
that file, and Sofar's 3.60 and 3.64 downloads do not have it. Take
[this project's copy](unbricking.md#sofars-firmware-on-the-rescue-card) of those two instead.

(Not needed if you already run the Community Edition and kept the files from the first time.)

### 3. Download the Community Edition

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

   Keep both ARM files: an older inverter installs `ARM.hex`, a newer one `ARM.bin`.
6. Put the card back, switch on the battery, wait 5 seconds, then switch on the AC.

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

**5.** A few seconds later the inverter restarts by itself. You are done when the boot screen
shows **ME3000SP Community Edition**.

**6.** Now check the two DSPs: *Community Extras → System Information* must show **V3.64** for
DSP1 and DSP2, and the line must say *DSP versions*, not *DSP DIFFERS!* (up to CE 1.6:
without "DSP version differs!" at the bottom).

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

This is quicker when the DSPs already have the firmware of the package (V3.64): only the ARM
part is updated then. **Coming from CE 1.5 or older they do not:** there is no question in step 3,
the DSPs are updated as well, and it takes several minutes, as in an
[update from Sofar's firmware](#from-sofar-2x-or-3x-to-the-community-edition). If a DSP fails,
[run the same update again](#if-a-dsp-update-fails). Keep all four files on the card.

**1.** Press **Back** for the main menu, choose **4. Software Update** and enter the password
**0715**.

**2.** Choose the first line: **Update(PCS)**, or **Update(This Inverter)** from CE 1.2 on.

**3.** From CE 1.1 on the inverter recognises the Community Edition on the card and, when its DSPs
already run the package's version, tells you that no DSP update is needed. Leave **Skip DSP
update** selected and press **OK**.

![Community Edition update](img/upcoming/update_question.png)

**4.** "Start Update" stays alone on the screen for 3 to 20 seconds while the battery current is
brought to zero. Then the DSP lines read "skipped (up to date)", the ARM part is updated and the
inverter restarts.

![After choosing skip](img/upcoming/update_skipped.png)

**5.** The boot screen shows the new version. Your settings are kept.

**6. Check that the new version is really installed.** Rarely the update ends without installing
the new firmware, and nothing says so: the old version simply starts again.

From CE 1.6 a look at the home screen is enough: for the first minute after the start it shows the
version between the date and the time, for example **CE4.0**. Then that place is empty again, as
in Sofar's firmware. If it shows the version you downloaded, you are done. (CE 1.5 and older do
not show it there.)

If it shows another version or nothing, or you missed that minute: press **Back** for the main
menu, open **Community Extras → System Information** and compare

- **Version** with the version you downloaded (up to CE 1.5 it reads "1.5", from CE 1.6 with "CE" in front: "CE 4.0");
- **Built on** with the date of the release.

![System Information: version and build date](img/flashing/build_info_version.png)

If it still shows the old version, run the update again (steps 1 to 5); see also
[If the old version is still there](#if-the-old-version-is-still-there).

**Good to know**

- **Coming from release 1.0** there is no question yet. The DSPs are written again, which takes
  several minutes, as in an update from Sofar's firmware.
- **The question does not appear?** Then a DSP is not on the version of the package (V3.64) or
  does not answer, and the inverter updates the DSPs as well, which is what it needs. Up to CE 1.3 it is also left out when
  the card was put into the running inverter less than 10 seconds before you started the
  update; the DSPs are then written again, which takes longer and does no harm.
- **A pause stays a pause.** If *Pause Battery Current* was on before, it is on afterwards.

## Going back to Sofar's firmware

Tested on a real inverter. It is the same procedure with Sofar's files:

1. [Prepare the SD card](#4-prepare-the-sd-card) with the `ES3000firmware` folder of the Sofar
   version **you came from**, complete: the ARM files and the DSP files of that version. **On an older
   inverter (built-in Wi-Fi) there must be an `ARM.hex`**, else the screen stays blank afterwards
   ([why](unbricking.md#why-sofars-own-download-can-do-this)).
2. *Software Update*, password **0715**, first line of the menu.
3. Wait until the inverter has restarted. If a DSP fails,
   [run the update again](#if-a-dsp-update-fails).

Keep in mind:

- **Sofar 3.60 or 3.64:** use the files of this project
  ([`reference/firmware_V360`](../reference/firmware_V360/ES3000firmware),
  [`reference/firmware_V364`](../reference/firmware_V364/ES3000firmware)) and not Sofar's own
  download, which has no `ARM.hex`: an older inverter (built-in Wi-Fi) is left with a blank screen
  without it ([why](unbricking.md#why-sofars-own-download-can-do-this)).
- **On an older inverter** (built-in Wi-Fi) Sofar's 3.x can show an almost black picture. Go back to
  2.x instead.
- **Timing Mode:** Sofar's firmware knows only two windows, and no types and no OFF: window 1
  charges and window 2 discharges, always. If you use Timing Mode, set window 1 to Charge and
  window 2 to Discharge before you go back, or choose another work mode. The same holds for a
  Community Edition up to 1.5 (it knows OFF, but no types and no window 3).
- **The additions of the Community Edition stop working**, of course. A pause ends and the
  cell protections are gone; the battery is charged and discharged as Sofar's firmware does it.
- If you return to the Community Edition later, it finds its own settings again.

## Troubleshooting

| What you see | What to do |
|---|---|
| The screen stays dead after the update | [most likely not broken: what to do](#if-the-screen-is-dead-after-the-update) |
| "Update DSP1 Fail!" or "Update DSP2 Fail!" | [run the same update again](#if-a-dsp-update-fails) |
| "Communicate Fail" on the home screen | [run the same update again](#if-a-dsp-update-fails) |
| "DSP DIFFERS!" (up to CE 1.6 "DSP version differs!") in *Community Extras → System Information* | [run the same update again](#if-a-dsp-update-fails) |
| "WARNING" at the start of the update (from CE 1.8) | nothing has been changed. Choose *Cancel* and [copy the missing or damaged file](unbricking.md#the-inverter-warned-me-before-an-update) |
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
- Are `ARM.hex` **and** `ARM.bin` in it? An older inverter installs the hex file, a newer one the
  bin file.
- Are there files of another version in it? Remove them: the two files must be the same version.
- Format the card as FAT32, copy the folder again and repeat the update.
- If you were installing Sofar's 3.60 or 3.64: use the files of this project
  ([3.60](../reference/firmware_V360/ES3000firmware), [3.64](../reference/firmware_V364/ES3000firmware)),
  which have the `ARM.hex` that Sofar's download lacks. An older inverter needs it: without it the
  screen stays [blank](#if-the-screen-is-dead-after-the-update).

### If RS485 is silent

- In *Enter Setting → Meter Control*, the setting must be **Disable**, unless an external energy
  meter is connected to RS485. With *Enable* the inverter asks the meter and answers nobody.
- Sofar's own V3.64 sets *Meter Control* to **Disable** once, at its first start. If an external
  meter is connected, set it back to *Enable* after installing Sofar V3.64.
- **After an update from Sofar 3.40 or older to Sofar 3.60 or to Community Edition 1.0 / 1.1**, RS485
  is silent although the menu shows *Disable*
  ([why](whats-new-1.2.md#fixed-rs485-silent-after-an-update-from-sofar-340-or-older)). Open *Meter
  Control* and press **OK** on *Disable*: it works at once. From Community Edition 1.2 on this is not needed.

### Nothing helps

Open an [issue](../../../issues) and say which version you came from, which package you used,
what the screen showed (a photo is best) and what you have already tried.
