# New in CE 1.6

What release CE 1.6 adds to [release CE 1.5](whats-new-1.5.md). How to install it:
[step-by-step guide](../flashing.md). The firmware calls itself **CE 1.6** on the boot screen, under
Build Information, and for the first minute on the home screen.

> **This update writes the two DSPs, also coming from an earlier Community Edition.** CE 1.6 is
> built on Sofar's V3.64 and brings its DSP firmware. There is no "Skip DSP update" question this
> time, and the update takes several minutes. Keep all four files on the card; if a DSP fails,
> [run the same update again](../flashing.md#if-a-dsp-update-fails).

| | |
|---|---|
| [Built on Sofar V3.64](#built-on-sofar-v364) | Sofar's V3.64 and its DSP firmware; an external meter's readings above 3.3 kW are right |
| [Timing Mode: three windows](#timing-mode-three-windows-each-charge-or-discharge) | three windows, each OFF, Charge or Discharge; your settings carry over |
| [Wi-Fi Module](#community-extras--wi-fi-module) | what the Wi-Fi module knows: router, IP, mode, firmware; frees it from its command mode |
| [CAN 0x305 Values](#can-0x305-values-the-batterys-values-on-the-can-bus) | the battery's voltage, current, temperature and SOC on the CAN bus, for loggers and displays |
| ["CE" in front of the version](#ce-in-front-of-the-version) | CE numbers are not Sofar numbers; the version on the home screen after an update |
| [No arrows when idle](#home-screen-no-arrows-when-the-battery-is-idle) | the battery line on the home screen shows when nothing flows |
| [More room](#more-room-for-new-features) | about 7.5 KB more for new code |

The list of all changes is in the [changelog](../../CHANGELOG.md).

## Built on Sofar V3.64

The firmware is built on Sofar's V3.64 (seen in the ZCS Azzurro download, built in May 2025), and
the package carries its two DSP files. What that brings:

- **External energy meter: readings above about 3.3 kW are right.** With *Meter Control* on, the
  controller passes the meter's power to the DSPs. Above 3,276.7 W, import or export, the old code
  sent a wrong value, often with the wrong sign: 3,500 W of import went out as about -3,050 W.
- **External energy meter: self-use follows the meter.** With *Meter Control* on, the DSPs balance
  the household's consumption by the meter's reading instead of their own current sensors (read
  from the DSP firmware; not yet measured on an inverter). Without
  a meter nothing changes.
- **Settings menu: Down works on the *Anti Reflux* line.** That line is shown in place of *Meter
  Control* for two country settings (codes 2 and 27). Down did nothing there, so the line below it,
  *PCC Limit Scheme Config*, could only be reached with Up from the top.

**If you use an external meter (*Meter Control* on):** watch the first hour after the update. The
battery should hold the grid near zero as before; if it charges or discharges against the house
instead, switch *Meter Control* off and report it. (Sofar's own V3.64 switches *Meter Control* off
at its first start; the Community Edition leaves your setting alone.)

Tested on two inverters, updated from CE 1.5. The update writes the two DSPs as well, also coming
from an earlier Community Edition: there is no "Skip DSP update" question this time, and it takes
several minutes. Keep all four files on the card. Found after
[@AintBigAintClever](https://github.com/AintBigAintClever) pointed out V3.64 in
[issue #2](https://github.com/Igor574993/me3000sp_community_edition/issues/2).

Not taken over from V3.64: it switches *Meter Control* off once at its first start (a setting
changed without asking), and its two RS485 safety nets (the Community Edition has its own fix for
an RS485 port that goes silent).

## Timing Mode: three windows, each Charge or Discharge

Timing Mode had one charge window and one discharge window. Now there are three, and each one can
charge or discharge: two charge windows (night and noon, for example), two discharge windows, or
all three in use.

![Timing Mode: three windows](../img/upcoming/timing3_overview.png)

- **Your settings carry over.** After the update window 1 is your charge window and window 2 your
  discharge window, with the same times, power and ON/OFF. Window 3 is new: a discharge window,
  **OFF** until you switch it on.
- The **Window** line of each window is now *OFF*, *Charge* or *Discharge*; OK steps through
  them.
- The first two lines of a window show the other two windows, so you can see which times to avoid.
  Windows that are ON must not overlap, whatever their type (the end minute belongs to the
  window, as before).

![Window 3](../img/upcoming/timing3_window.png)

Over RS485 the types, ON/OFF and window 3 are new registers 0x1282..0x1287
([rs485-modbus.md](../rs485-modbus.md#community-edition-registers)); Sofar's registers
0x1201..0x1206 stay windows 1 and 2.

**Going back to Sofar's firmware, or to CE 1.5 or older:** they know no types and no window 3.
Their window 1 always charges and window 2 always discharges (Sofar's also ignores OFF). Before
you go back, set window 1 to Charge and window 2 to Discharge, or choose another work mode.

## Community Extras → Wi-Fi Module

A new screen that asks the inverter's Wi-Fi module (built in, or the plug-in stick of newer units) about itself. The reading takes about
4 seconds and starts when the screen opens; OK reads again.

![Community Extras with the new line Wi-Fi Module](../img/upcoming/wifi_extras.png)

![Wi-Fi Module: router, IP, mode, own access point, module ID, firmware](../img/upcoming/wifi_module.png)

| Row | What it shows |
|---|---|
| Wi-Fi … seen | when the module last read the inverter ("seen 5 s ago"; "not seen" since the start) |
| Router | `Disconnected`, or the name of the router the module is connected to |
| IP | the address the router gave the module |
| Mode | `STA` (joins your router), `AP` (only its own network), `APSTA` (both) |
| Own AP | the name of the module's own network; you can see it only in `AP` or `APSTA` mode |
| Module ID | the module's ID number (probably the logger serial number the portal uses) |
| Firmware | the module's firmware version |

**Down** shows the passwords, after the installer password (the one of *Advanced Settings*): the
password of the module's own network, of your router, and the login of the module's set-up page.
They are only shown, never saved. (In the picture they are replaced by stars.)

![Wi-Fi passwords: own access point, router, web page login (here replaced by stars)](../img/upcoming/wifi_passwords.png)

The set-up page is at http://10.10.100.254 when you are connected to the module's own network.

The reading only asks; it changes nothing in the module. It does one thing more: if the module
was stuck in its command mode, where it does not read the inverter, the reading puts it back into
normal operation. The top line then says "command mode fixed" for 10 seconds. On the inverter
this was tried on, the module was in command mode after every restart of the inverter, until this
screen was opened; why is not known yet.

![Wi-Fi Module after it found the module in its command mode](../img/upcoming/wifi_command_mode_fixed.png)

The display cannot show some characters (`+ / = @ # _ $ & ; [ ]` and a few more). In names and
passwords they appear as their code in angle brackets: `my_net` is shown as `my<5F>net`, `@` as
`<40>`. A password that does not fit ends with `..`; the router password has room for the longest
one (63 characters).

"Not in the test mode" is shown while the inverter is in its factory test mode.

Details for developers: [wifi-interface.md](../wifi-interface.md#community-extras--wi-fi-module).

## CAN 0x305 Values: the battery's values on the CAN bus

*Community Extras -> CAN 0x305 Values*, off by default. Every second the inverter sends the frame
0x305 to a CAN battery; it has always been 8 zero bytes, the keep-alive of the Pylontech protocol.
With the setting on it carries the battery's voltage, current, temperature and SOC in the layout
of SMA's Sunny Island, for devices that listen on the bus (a logger, a display, another
controller). Asked for in [issue #1](https://github.com/Igor574993/me3000sp_community_edition/issues/1).

![Community Extras, CAN 0x305 Values](../img/upcoming/can305_menu.png)

| Bytes | Value | Unit |
|---|---|---|
| 0-1 | battery voltage | 0.1 V, unsigned |
| 2-3 | battery current, **negative while charging** | 0.1 A, signed |
| 4-5 | battery temperature | 0.1 °C, signed |
| 6-7 | SOC | 0.1 %, unsigned |

Little-endian, like the battery's own frames. The values are the ones the RS485 registers
0x20E..0x211 give at the same moment, except that the temperature keeps the tenths the battery
sends: 10.8 °C goes out as 10.8, as on the *Community Extras* battery screen. The inverter's own
screens show whole degrees (10). The layout is SMA's ("Connecting Batteries with external
Battery Management System to SUNNY ISLAND 6.0H-11", section 6). The other frames the inverter sends
do not change.

A battery is not expected to mind: a Pylontech is sold for SMA's Sunny Island, which sends these
values. Tested by [@Tinbum1](https://github.com/Tinbum1), who asked for it, on two inverters, one with Pylontech and one
with Growatt batteries: the values are read correctly and nothing else changes. Still, it is off unless you switch it on; if your battery
behaves differently with it, switch it off and tell us.

> [!NOTE]
> Found after the release: with the setting on, a Pylontech battery whose BMS restarts while the
> inverter keeps running (rare: an ME3000SP normally goes off with its battery) may stop sending
> its cell voltages ("No cell data" on *Pylontech
> Details*; Soft charge and the cell voltage protections then stand aside). Switching the setting
> off brings them back within seconds. Fixed in CE 1.7:
> [whats-new-1.7.md](whats-new-1.7.md#can-0x305-values-the-cell-data-comes-back-after-a-battery-restart).

## "CE" in front of the version

Community Edition numbers (1.1 … 1.5) were taken for Sofar version numbers: "1.5" looks older
than Sofar 3.20. They are the Community Edition's own count, and the release is built from
Sofar's V3.64. The boot screen now says so: "based on Sofar V3.64" under the name, and the
version as "CE 1.6" instead of "v1.6". *Build Information* shows "Version CE 1.6". The release
titles, the README.txt in the package and the guide say it too.

For the first minute after a start, the home screen also shows the version between the date and
the time ("CE1.6"). After an update one look at the home screen tells you that the new version
runs; *Build Information* is only needed if it does not show up. Then the line is as before.

![Boot screen: ME3000SP Community Edition, based on Sofar V3.64, CE and the build date](../img/upcoming/boot_screen_ce.png)

Nothing else changes: the marker at the end of the image and the version register on RS485
(`0x1273`) stay as they were.

## Home screen: no arrows when the battery is idle

When no current flows to or from the battery, the line between the battery and the inverter is
now drawn plain, without arrows: in Standby, and while the Community Edition holds the battery (a
cell protection, *Pause Battery Current*, or the rest after a Soft charge). Sofar's firmware shows
the blinking charge arrows whenever the battery is not discharging, also when nothing flows at
all, which looked as if the battery was being charged.

![Home screen: Standby (high cell), the battery line without arrows](../img/upcoming/home_battery_line.png)

As soon as current flows again, the arrows are back.

## More room for new features

The firmware file `ARM.bin` is now 355,112 bytes, as long as Sofar's V3.64 (CE 1.5: 348,768).
That gives about 7.5 KB more room for code. Nothing changes in how the inverter works, and the
update installs as before, also over an older Community Edition or a Sofar firmware.
