# New in CE 4.1

What release CE 4.1 adds to [release CE 4.0](whats-new-4.0.md). How to install it:
[step-by-step guide](../flashing.md). The firmware calls itself **CE 4.1** on the boot screen, under
*Community Extras → System Information*, and for the first minute on the home screen.

> **Coming from CE 1.6 or later, the DSPs stay as they are.** CE 4.1 carries the same V3.64 DSP files, so
> the update offers *Skip DSP update*: leave it selected
> ([from one Community Edition to the next](../flashing.md#from-one-community-edition-to-the-next)).
> Coming from Sofar's firmware or from CE 1.5 or older, the update writes the DSPs.

| | |
|---|---|
| [Keep the SD card in](#keep-the-sd-card-in-after-an-update) | after an update from the card the home screen counts down the 45 seconds in which the card is still needed |
| [Updates by Wi-Fi: off](#updates-by-wi-fi-off) | the app, the cloud or an RS485 device can no longer start a firmware update, unless you allow it |
| [Cell Temp protections](#cell-temp-protections) | no charging when the battery is too cold or too hot (off until you switch it on) |
| [Timing Mode: Auto windows](#timing-mode-auto-windows) | a Timing window can now work as Auto |
| [Fixes](#fixes) | updates, the Cell Volt protections, the SD card, Reboot Device, Timing over Modbus, the Wi-Fi Module page |

The list of all changes is in the [changelog](../../CHANGELOG.md).

> **Tried on real inverters:** this release ran on one older and one newer inverter, and the changes were tested
> in the emulator. [Reports](../../../../issues) are welcome.

## Keep the SD card in after an update

For its first 45 seconds after an update from the card (newer inverters) the home screen shows *Keep SD card in:
37 s*, counting down. A restart in that time installs from the card again: a card put back too early with old
files on it can put an old version on the controller, fault ID 94 (the likely cause of GitHub issue 5).

## Updates by Wi-Fi: off

*Community Extras → Wi-Fi Module → Updates by Wi-Fi*, behind the password, **off unless you switch it on**.
Sofar's firmware lets the app, the cloud or an RS485 device start a firmware update; on boards with Sofar's newer
boot loader that update first erases the firmware. Now the inverter refuses it, while the app and the cloud keep working. Install updates
from the SD card ([details](../wifi-interface.md#community-extras--wi-fi-module--updates-by-wi-fi)).

## Cell Temp protections

*Community Extras → Pylontech Batteries → Cell Temp protections*, **off until you switch it on**:
charging stops when the coldest cell is below *Min charge temp* (5 °C) or the hottest above
*Max charge temp* (45 °C). For a battery in an unheated room. Discharging is never stopped, so the house
and backup keep their power; when the battery itself asks to be charged, it is charged
([details](../pylontech-battery-protections.md#cell-temperatures)). Over RS485: register 0x1278 bits
0x40..0x100 and 0x128A.

## Timing Mode: Auto windows

A Timing window can now be **Auto** as well as Charge, Discharge or OFF: in its time the battery works as in
work mode Auto, storing spare solar power and supplying the house. So Timing can charge at night, send power to
the grid at the expensive hours and work as Auto the rest of the day ([work modes](../work-modes.md#timing)).

*Work Mode Set → Timing Mode*, a window, *Window*: OK steps through OFF, Charge, Discharge and Auto. A window
that is OFF or Auto uses no power: *Power* shows "--", and the value is kept for later.

Going back to Sofar's firmware or to CE 4.0: set up Timing Mode again afterwards. Over RS485, register 0x1283
bits 4..6 ([details](../rs485-modbus.md#community-edition-registers)).

## Fixes

- **An update could be skipped by Sofar's daily restart.** Before an update from the card or *Reboot Device*
  the battery current is brought to 0 A, which can take up to 20 seconds with the inverter in standby. On a day
  the daily restart had not happened yet, it could come in those seconds: the controller restarted without
  updating, and the update had to be started again. The daily restart now waits.
- **Cell Volt protections:** after the cell data went missing for a moment, or after the function was
  switched off and on, a single reading over a limit could start a block. It now needs its 3 readings in a row,
  as always.
- **SD card during an update:** the update now waits a moment until the controller has finished with the card,
  and while it runs no log lines (event log, energy files) are written and Modbus clients get no records from the
  card. Before, a log write in that second could damage a log file on the card.
- **Reboot Device always restarts.** If the controller's settings memory was stuck, it could wait for ever on
  "Rebooting..." with the battery at 0 A; now it restarts after 2 seconds without saving.
- **Timing over Modbus:** a window with the same start and end is refused, and values written but not applied
  are dropped after a minute ([details](../rs485-modbus.md#community-edition-registers)).
- **Cell Volt protections and readings that cannot be cells:** a battery that sends cell voltages of 0 V (for
  example right after its own start) no longer keeps an old block alive: such readings count as no cell data,
  and after 10 seconds the block ends, as when the cell data stops. While the protections are on, their page
  then shows "Ignored bad readings: N". A block also ends while the battery current is paused, and the "allowed again"
  line in the SD card log no longer shows a cell at 0.000 V.
- **Cell voltages on the screens** (home screen, Stack Details, Soft Charge) are shown only while the battery
  sends them; before, the last values stayed while the battery's other data came in.
- **Wi-Fi Module, Module Details:** Sofar's daily restart now waits until a read of the module has ended. A
  restart in the middle left the module in its command mode, with the app and cloud silent until the next
  read. The last row offers "Down: passwords" only after a good read, nothing while reading, and no read in
  the factory test mode.
- **More stack room for the RS485, Wi-Fi and LED tasks.** In a rare coincidence of interrupts while a Modbus
  client read the SD card records, these tasks could run out of stack. They now have room to spare. The "Free
  heap" line on the Build Information page is now out of 5984 bytes (was 8032).
