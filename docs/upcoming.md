# Coming in the next release

What is in the source on `main` and not yet in a release. Release CE 4.0: [what is new in CE 4.0](whats-new-4.0.md),
[all changes](../CHANGELOG.md).

## Keep the SD card in after an update

For its first 45 seconds after an update from the card (newer inverters) the home screen shows *Keep SD card in:
37 s*, counting down. A restart in that time installs from the card again: a card put back too early with old
files on it can put an old version on the controller, fault ID 94 (the likely cause of GitHub issue 5).

## Updates by Wi-Fi: off

*Community Extras → Wi-Fi Module → Updates by Wi-Fi*, behind the password, **off unless you switch it on**.
Sofar's firmware lets the app, the cloud or an RS485 device start a firmware update; on boards with Sofar's newer
boot loader that update first erases the firmware. Now the inverter refuses it, while the app and the cloud keep working. Install updates
from the SD card ([details](wifi-interface.md#community-extras--wi-fi-module--updates-by-wi-fi)).

## Cell Temp protections

*Community Extras → Pylontech Batteries → Cell Temp protections*, **off until you switch it on**:
charging stops when the coldest cell is below *Min charge temp* (5 °C) or the hottest above
*Max charge temp* (45 °C). For a battery in an unheated room. Discharging is never stopped, so the house
and backup keep their power; when the battery itself asks to be charged, it is charged
([details](pylontech-battery-protections.md#cell-temperatures)). Over RS485: register 0x1278 bits
0x40..0x100 and 0x128A.

## Timing Mode: Auto windows

A Timing window can now be **Auto** as well as Charge, Discharge or OFF: in its time the battery works as in
work mode Auto, storing spare solar power and supplying the house. So Timing can charge at night, send power to
the grid at the expensive hours and work as Auto the rest of the day ([work modes](work-modes.md#timing)).

*Work Mode Set → Timing Mode*, a window, *Window*: OK steps through OFF, Charge, Discharge and Auto. A window
that is OFF or Auto uses no power: *Power* shows "--", and the value is kept for later.

Going back to Sofar's firmware or to CE 4.0: set up Timing Mode again afterwards. Over RS485, register 0x1283
bits 4..6 ([details](rs485-modbus.md#community-edition-registers)).
