# New in CE 4.3

What release CE 4.3 adds to [release CE 4.2](whats-new-4.2.md). How to install it:
[step-by-step guide](../flashing.md). The firmware calls itself **CE 4.3** on the boot screen, under
*Community Extras → System Information*, and for the first minute on the home screen.

> **Coming from CE 1.6 or later, the DSPs stay as they are.** CE 4.3 carries the same V3.64 DSP files, so
> the update offers *Skip DSP update*: leave it selected
> ([from one Community Edition to the next](../flashing.md#from-one-community-edition-to-the-next)).
> Coming from Sofar's firmware or from CE 1.5 or older, the update writes the DSPs.

> **Do you change settings with the app, or with Home Assistant through the Wi-Fi module?** After this update the inverter refuses that
> until you switch *Updates by Wi-Fi* on ([why](#updates-by-wi-fi-off-now-also-protects-the-settings)). RS485 is not affected.

> **Around New Year, coming from CE 4.1 or older or from Sofar's firmware:** install it before midnight on 31 December, not in the last
> minutes of the year, and **not on 1 January**: on that day the update can move the yearly PV history one year too far
> ([why](whats-new-4.2.md#energy-counters-and-history)). From 2 January on it is safe again. An inverter that ran CE 4.2 at midnight can be updated at any time.

| | |
|---|---|
| [Low Battery Limits](#discharge-depth-up-to-90--low-battery-limits) | use up to 90 % of a Pylontech battery instead of 80 % |
| [Discharge Depth](#discharge-depth-what-you-see-is-what-save-stores) | the screen shows what *Save* stores |
| [Battery type](#battery-type-a-clear-message-instead-of-success) | says what was loaded; Back undoes it |
| [Battery Parameter](#battery-parameter-says-what-the-battery-sets-and-what-you-set) | says what the battery sets and what you set |
| [Pylontech Batteries](#the-pylontech-batteries-menu-says-what-is-on) | the menu shows what is on |
| [Updates by Wi-Fi](#updates-by-wi-fi-off-now-also-protects-the-settings) | off, the default, now also blocks changes of settings over Wi-Fi |
| [Stored settings](#stored-settings-one-at-a-time) | no clash of two parts of the firmware on the settings memory |

The list of all changes is in the [changelog](../../CHANGELOG.md).

> **Tested** in the emulator. On a real inverter: the start, the battery screens, and saving *Low Battery Limits*. Not tried on a real
> inverter yet: a full discharge to 10 %. [Reports](../../../../issues) are welcome.

## Discharge Depth up to 90 %: Low Battery Limits

**You can now use up to 90 % of a Pylontech battery instead of 80 %**: about 1 kWh more from every 10 kWh of battery.
It is your choice; 80 % stays the default. (Saving the setting is tested on a real inverter; a full discharge to 10 % is not yet.)

Sofar's firmware charges a Pylontech battery from the grid, with 500 W and at any hour (except while a Time-of-use rule is
active), when its charge falls to 15 %, and goes on until 19 %. The number could not be changed. With a Discharge Depth of 90 % (Sofar's support can set that) the
battery therefore never got to 10 %: it went down to 15 %, up to 19 % and down again.

*Community Extras -> Pylontech Batteries -> Low Battery Limits* (behind the password) now sets it, together with the *Discharge Depth*, on one
screen. Three numbers: the Discharge Depth, the EPS depth (for a power cut) and *Force charge at SOC*, from 15 % (Sofar's value, the default) down
to 5 %. They go together:

| Discharge Depth (the deeper of the two) | Force charge at SOC | Charged until |
|---|---|---|
| up to 80 % (default) | 15 % | 19 % |
| 85 % | 10 % | 14 % |
| 90 % | 5 % | 9 % |

![The defaults](../img/upcoming/low_battery.png) ![90 %](../img/upcoming/low_battery_deep.png)

Up / Down picks a line, OK starts to change its number, OK again saves it, Back leaves it as it was; no other *Save* is needed. *Force charge at SOC* follows
the depth down and up, and can be set lower. EPS goes with the Discharge Depth if the two are equal; otherwise it stays, but is never the
smaller one. Unlike *Battery Parameter*, this screen does not touch the other battery values. A depth above 80 %, deeper than before,
asks first. If nobody changes anything, nothing changes.

![The question above 80 %](../img/upcoming/low_battery_ask.png)

Before you do:

- **Check the depth your battery is rated for** (its data sheet or warranty). The battery does not tell the inverter.
- **With two equal numbers nothing is left for a power cut** once the battery has stopped: for backup power keep the on-grid number
  smaller, for example 80 % and EPS 90 %. *Peak Shaving* looks at the EPS number only.
- **Leave an EcoWorthy, or another 16-cell battery, at 15 % and 80 %**: it can switch itself off at a low SOC, and may then need its button.
- **Little is left at 5 %**: for a time when the inverter is switched off or the battery is too cold to charge, and
  when the battery's SOC is wrong. A Pylontech US5000 stops by itself below 6 %, an EcoWorthy already below 10 %.
- **The voltage can end the discharge earlier**, above all with one or two modules under a high load. *Cell Volt Protection* stops it at
  a lowest cell of 3.155 V, for at least 30 minutes; **do not lower that limit** to get to 10 %. The power boards stop below the
  *Min Discharge(V)* setting, and below 46.6 V the inverter still charges from the grid, then until 19 % or 49.6 V as before (with a setting below 15 %: when
  it stays below for about a minute, so that one short dip does not start it).
- **The charge goes on up to 19 %** when the battery itself asks for it, and ends early above 49.6 V.
- **Whatever is stored, in normal operation the inverter stops at the depth that goes with the setting.** Not in a power cut and not in
  *Peak Shaving*: there the stored EPS depth counts. So 90 % set remotely no longer makes the battery go up and down.
- **Going back:** set both depths to 80 % on the same screen; *Force charge at SOC* goes back to 15 % with them, unless you had chosen a lower one.
  **Before installing Sofar's firmware or an older CE**, do this first: otherwise the battery goes up and down between 15 and 19 %.

[Discharge Depth in plain words](../discharge-depth.md) · [Details](../pylontech-battery-protections-details.md#2-low-battery-floor-with-protective-charge)

## Discharge Depth: what you see is what Save stores

Sofar's *Discharge Depth* screen always showed the stored value. After "Success", but before *Save*, it showed the old number again.
Also, choosing the battery type again on the way into *Battery Parameter* loaded its default depth (PYLON 80 %, lead acid 50 %)
without a word, and the next *Save* of anything stored it. Now the screen in *Battery Parameter* is more compact, says where a deeper limit can be set, shows the number that *Save* will store, and choosing the
same battery type again keeps your Discharge Depth, at most 90 % (PYLON: what *Force charge at SOC* allows). (The other battery parameters still go back to their defaults then, as in Sofar's firmware,
and the password 0001 does not show them; for a Pylontech use *Low Battery Limits*, which leaves them alone.)

![Discharge Depth](../img/upcoming/discharge_depth.png)

## Battery type: a clear message instead of "Success"

After you picked a battery type in *Battery Parameter*, Sofar's firmware said "Success", although nothing was stored yet. Now the screen says what
happened: the default values of that type are loaded, and nothing is saved until you choose *Save* in the list. If you picked the
type that is stored already, it also says that your Discharge Depth is kept, or lowered if it was
deeper than allowed now or deeper than the one for EPS. The text is in English in every language.

Picked the wrong one? Back on this screen undoes it: you are in the list of the types again, and values you had changed but not saved yet
are as before. After OK, press Back twice in the parameter list to cancel. The first press only moves to *Save*: do not press OK there.

| Another type | The same type again |
|---|---|
| ![General Lithium selected](../img/upcoming/battery_type_other.png) | ![PYLON selected](../img/upcoming/battery_type_same.png) |

## Battery Parameter says what the battery sets and what you set

*Battery Parameter* (the full list, behind the installer password) has two voltages that do practically nothing with a Pylontech on the
CAN cable: *Max Charge(V)* and *Over(V)Protection*. The battery sends its own charge voltage all the time, and the inverter uses that
one, whether it is higher or lower than yours; the over-voltage protection is 1 V above it, at most 59.3 V. Now both screens say so and
show the value in use.

| Max Charge(V) | Over(V)Protection |
|---|---|
| ![Max Charge(V)](../img/upcoming/max_charge_v.png) | ![Over(V)Protection](../img/upcoming/over_v_protection.png) |

For *Max Charge(A)* and *Max Discharge(A)* the lower value counts: yours or the one the battery allows at the moment. These screens say so
too, and show the battery's limit:

![Max Charge(A)](../img/upcoming/max_charge_a.png)

With a Pylontech, *Min Discharge(V)* counts: the inverter stops discharging there. To charge more gently, lower *Max Charge(A)* or use
*Soft Charge*. (A Dowell battery sets *Min Discharge(V)* itself; the screen says so there.)

The battery's numbers are shown only while they arrive on the CAN cable, and the current limits only for a Pylontech; otherwise the
current screens say "The battery can lower it." From a Pylontech on the RS485 cable the inverter takes the current limits, but no voltage:
there your two voltages stay in use, and the screen says "until the battery sends it".

## The Pylontech Batteries menu says what is on

Each setting's line now ends with its state: ON or OFF, or the Discharge Depth in use. The three lines below the list are gone.
The settings are now called *Cell Volt Protection*, *Cell Temp Protection* and *Soft Charge* (before: *Cell Volt protections*,
*Cell Temp protections*, *Soft Charge settings*).

![The menu Pylontech Batteries](../img/protections/menu_pylontech.png)

## Updates by Wi-Fi: off now also protects the settings

Through the Wi-Fi module, the app, the cloud and Sofar's support can change the inverter's settings, the battery's voltages and
Discharge Depth included. Sofar's firmware does not ask for a password there and does not check all the numbers.

*Community Extras -> Wi-Fi Module -> Updates by Wi-Fi* (behind the password) used to block only firmware updates. While it is
**off, the default**, the inverter now also refuses changes to its settings that come over Wi-Fi:

| Over Wi-Fi | Off (default) | On |
|---|---|---|
| Live data, history and settings: read | yes | yes |
| Set the clock | yes | yes |
| Charge / discharge commands while the work mode is Passive | yes | yes |
| Change settings, the work mode or the battery type; switch the inverter on or off; clear the counters | **no** | yes |
| Start a firmware update | no | yes |

**If you change settings with the app, or want Sofar's support to do it:** switch *Updates by Wi-Fi* on first, and off again
afterwards. The same goes for a Home Assistant integration that writes settings through the Wi-Fi module. While *Updates by Wi-Fi* is on,
firmware updates are allowed too. If you already switched it on in CE 4.1 or 4.2, it stays on and nothing changes for you.

RS485 is not affected: a controller on that port changes settings as before (a firmware update it still cannot start while the setting is off).

## Stored settings: one at a time

The settings and the energy history are kept in a small memory chip, which shares its two wires with the clock chip. Sofar's
firmware did not always wait until one part of the program was done before another one used them, above all at
midnight. In rare cases a value could be read wrong, or a few stored bytes overwritten. Nobody has reported it, and we have only seen it in a
simulation of the two chips; now everyone waits their turn.

## Emulator

The emulator package now starts with `python gui.py` too (it looked for a file that only the repository has), keeps the battery parameters
such as the Discharge Depth when you close it, and its tabs have scroll bars in a small window.
