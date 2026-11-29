# Coming in the next release

What has been added since release 1.0. It is in the source on `main` but **not in a released
package yet**: the packages on the release page are still 1.0. To try it now, build the image
yourself ([For developers](developers.md)).

The screenshots are from the emulator. The functions marked "on hardware" have also been used
on a real inverter; the others have only run in the emulator so far.

| | |
|---|---|
| [Community Extras menu](#community-extras-menu) | a new main menu line for everything the vendor's firmware does not have |
| [Reboot Device](#reboot-device) | restart the inverter's controller from the menu |
| [Easy Password Entry](#easy-password-entry) | enter the password once, then just press OK |
| [Pylontech Details](#pylontech-details) | cell voltages, temperatures, limits and alarms of a Pylontech battery |
| [Cell voltage on the home screen](#cell-voltage-on-the-home-screen) | highest or lowest cell under the battery symbol |
| [Lists wrap around](#lists-wrap-around) | Up on the first line goes to the last one |
| [Fixed](#fixed) | a leftover line in the settings list |

All new texts are English only for now.

## Community Extras menu

The main menu has a sixth line. Everything this project adds to the menus is behind it.

![Main menu with Community Extras](img/upcoming/main_menu.png)
![Community Extras](img/upcoming/extras.png)

## Reboot Device

Restarts the ARM controller, the part of the inverter that runs the display, the menus and
the communication. Useful after a setting that only takes effect at start-up, or when the
display or the communication is stuck, without switching the inverter off.

![Reboot confirmation](img/upcoming/reboot_confirm.png)

It asks first. On OK the firmware saves the energy counters and restarts the same way the
vendor's firmware does at the end of a software update. In addition it makes sure that no
write to the settings memory is in progress at that moment.

Not tried on hardware yet.

## Easy Password Entry

Many settings ask for a password every time. With **Remember Password** you enter it once.
From then on every password screen opens with it filled in:

- **OK** accepts it,
- **Back** leaves the screen,
- **Up / Down** clear it, so that you can type another password.

![Easy Password Entry, nothing stored](img/upcoming/easy_password.png)
![Easy Password Entry, password stored](img/upcoming/easy_password_set.png)
![A password screen with the password filled in](img/upcoming/password_prefilled.png)

Only a password the inverter accepts is stored. **Forget Password** removes it again, and the
menu shows whether one is stored.

Things to know:

- With a password stored, anyone standing at the inverter gets past the password screens by
  pressing OK. That is the purpose, but it does take the protection away.
- The password is kept in the inverter's settings memory (EEPROM), in a place Sofar's V3.60
  firmware does not use. If you go back to Sofar's firmware it is simply ignored.

## Pylontech Details

A Pylontech battery sends more over the CAN cable than Sofar's firmware shows. Newer battery
firmware also sends the lowest and the highest cell voltage and cell temperature; Sofar's
firmware receives that and throws it away. These three pages show all of it and refresh by
themselves. Up / Down change the page.

![Overview](img/upcoming/pylontech_1.png)
![Cells](img/upcoming/pylontech_2.png)
![Limits and flags](img/upcoming/pylontech_3.png)

| Page | Content |
|---|---|
| 1 Overview | SOC and SOH, voltage, current, power, temperature, lowest .. highest cell voltage and cell temperature, charge / discharge allowed, number of modules, errors and warnings |
| 2 Cells | lowest and highest cell voltage and their difference, lowest and highest cell temperature, and the ID the battery gives for each |
| 3 Limits and flags | what the battery asks for: charge voltage and current limit, discharge current limit and voltage, enable flags, charge requests, errors and warnings by name |

Short names on page 3: OV / UV cell over- / under-voltage, OT / UT over- / under-temperature,
DOC / COC discharge / charge over-current, SYS system; `frc1`, `frc2`, `full` are the battery's
force-charge and full-charge requests.

The pages are reached in two ways:

- **Community Extras, Pylontech Details**, or
- **on the home screen with Up / Down**: with battery type PYLON they follow the three pages
  the home screen always had.

![Home screen, fourth page](img/upcoming/home_pylontech.png)

When something is missing, the screen says what:

| Message | Meaning |
|---|---|
| Battery type is not PYLON | another battery type is selected in the battery settings |
| No data from the battery / No CAN frame received | nothing has arrived for 10 seconds: check the CAN cable |
| No cell data from battery (update its firmware?) | the battery talks, but does not send the cell values. Older Pylontech firmware does not have them. It can also take a moment after switching on |

![No data](img/upcoming/pylontech_nodata.png)

On hardware: used with one US2000C; the cell values are shown. "Min cell ID" / "Max cell ID"
both read `0101` there, so this is probably the module the cell is in, not the cell itself.

## Cell voltage on the home screen

With a Pylontech battery that sends the cell values, the home screen shows one of them under
the battery arrow: the **highest** cell while the battery is being charged (`H3.23V`), the
**lowest** otherwise (`L3.21V`). That is the cell which reaches its limit first in each
direction. Without cell values nothing is shown there.

![Home screen with the cell voltage](img/upcoming/home_cell.png)

## Lists wrap around

In every list where you pick a line, Up on the first line goes to the last line and Down on
the last line goes to the first: the main menu, the settings list and the lists below them.
The picture of the main menu above was taken after one press of Up.

Screens that page through data (events, energy statistics, system information) are unchanged.

## Fixed

- **Settings list, leftover line** (a bug of Sofar's firmware). After a visit to the second
  page of the settings list, the next change of page did not clear the screen, and line 9 of
  the first page stayed visible below the second page.

## For developers

- The Community Edition's own code is in `firmware/gcc/port/ce_menu.c`; the hooks in the
  recovered source are marked `#ifndef __CC_ARM`, so the build with the vendor's compiler
  still reproduces the original.
- These files are built `-Os`; the recovered source stays at `-Og`.
- The emulator now models the watchdog (the firmware reboots through it) and its Pylontech
  battery sends the cell frame 0x373.
- The full list is in the [changelog](../CHANGELOG.md).
