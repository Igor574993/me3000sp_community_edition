# Coming in the next release

What is in the source on `main` and not yet in a release. Release CE 1.8: [what is new in CE 1.8](whats-new-1.8.md),
[all changes](../CHANGELOG.md).

**The next version will be CE 4.0, not 1.9.** Some users took CE 1.8 for something older than Sofar's 3.64. It is
not: CE 1.8 is built from Sofar's V3.64 and adds to it. With 4.0 the number no longer looks smaller. It is only
a new way of counting: CE 4.0 follows CE 1.8, is still made by this project and not by Sofar, and the
update works as before.

## The firmware files are checked before an update

*Software Update → Update(This Inverter)* now reads the firmware files on the SD card completely before anything is
changed, and warns when something is wrong with them. CE 1.8 only looked whether the right file is there.

This matters most on older inverters (boot loader 1.0). If a line of `ARM.hex` is damaged, for example by a bad card
or an interrupted copy, that boot loader leaves the line out without a message and starts the broken firmware.
After that it no longer looks at the card, so a good card may not repair it.

| While it reads (5 to 6 seconds) | A damaged file |
|---|---|
| ![Checking the files](img/upcoming/update_checking.png) | ![Warning: ARM.hex is damaged](img/upcoming/update_file_damaged.png) |

| Warning | Meaning |
|---|---|
| "damaged, or not for this inverter" | the file the inverter would install is damaged, incomplete, or no firmware for this controller |
| "cannot be read" | the card gives errors, or was taken out |
| "not the same firmware" | `ARM.hex` and `ARM.bin` do not hold the same firmware: one is damaged or from another version |
| "could not be checked" | the card was too slow (more than 30 seconds), or the inverter was busy |

It is only a warning: *Cancel* is selected, **Update anyway** goes on. Back ends the check. The inverter keeps
talking to the battery while the files are read.

What it cannot see:

- damage in `ARM.bin` when `ARM.hex` is not on the card: `ARM.bin` has no checksums. Every package of
  this project has both files. A newer inverter (it installs `ARM.bin`) gets no warning either when both files are
  damaged and the damage in `ARM.bin` does not show by itself;
- a card that fails later, while the boot loader reads it;
- an intact file with a firmware that does not work, and damage in the DSP files;
- an update started from Sofar's firmware or from CE 1.8 or older: the check is in the firmware that is running.

Tested in the emulator and, as a test build, on one older and one newer inverter.
