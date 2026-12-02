# Coming in the next release

What is in the source on `main` and not yet in a release. Release 1.3: [what is new in 1.3](whats-new-1.3.md),
[all changes](../CHANGELOG.md).

## RS485: cell protections and Pause in the reply to passive-mode commands

For RS485 clients that control the inverter in Passive mode (Sofar function 0x42, for example
Sofar2mqtt-style clients). While a [cell protection](pylontech-battery-protections.md) blocks
charging, a charge command is answered "busy" with the new reason bit 0x10 (`BAT_CELL_HIGH`);
while one blocks discharging, a discharge command is answered "busy" with 0x20 (`BAT_CELL_LOW`);
while *Pause Battery Current* is on, both with 0x40 (`BAT_PAUSED`). The inverter still takes the
mode over and resumes by itself when the cell is back inside its limit or the pause ends, as it
does for a full or empty battery. Before, it answered "accepted" and then did not charge, without
a hint why. A reason only comes for the direction the inverter is told to go: a discharge command
while the high cell blocks charging is simply accepted. The heartbeat carries the reasons of the
mode that is set.

A client that treats every "busy" answer to a charge command as a failure will now retry while
the protection or the pause holds; it should accept these reasons like "battery full" / "battery
empty".
The values: `firmware/docs/passive_commands.md`.

## Pylontech Protections: Min cell voltage 3.155 V by default, 30 minutes rest

The default lowest cell voltage at which discharging is blocked is now 3.155 V, resuming at
3.255 V. A battery was seen to switch itself off at 3.130 V, which left too little
room. If you have already switched the protection on, your inverter keeps the value it saved:
change it under *Community Extras -> Pylontech Protections -> Min cell voltage* if you want the
new one.

A block now lasts at least 30 minutes after the last reading at the limit (was 15), and as
before until the cell is 0.100 V back inside it. When the battery is full, its cells settle within
minutes once charging stops, so the inverter used to top up in short bursts about four times an
hour; now about twice. The home screen counts the remaining minutes down as before.

## RS485: uptime, to notice a restart

After a restart (power cut, update, the inverter's own daily restart) the inverter is in Passive
mode with the command standby: the remote command is not saved. Two new read-only registers,
0x1270 (high word) and 0x1271 (low word), hold the seconds since the inverter started. A client that
reads them and sees the value go down knows the inverter restarted and can send its mode again at
once, instead of waiting for its next routine repeat. Sofar's firmware answers these registers with
an error, so a client also learns whether the inverter runs the Community Edition. The protocol in
full: [rs485-modbus.md](rs485-modbus.md).

## Home screen: what a cell protection blocks

While a [cell protection](pylontech-battery-protections.md) or *Pause Battery Current* holds the
battery, the state at the top now names the cause in every state that goes in the blocked
direction, in every work mode: "Charge (high cell)", "Disch. (low cell)", "Standby (high cell)",
"Charge (paused)" and so on. Before, only "Standby" got the cause, and the inverter could show
"Charge" while charging was blocked. A state in the direction that is not blocked keeps its own
text, and so does the "Resume" line below it: while discharging is blocked and the inverter
charges, the screen does not mention the block; it comes back when the inverter tries to discharge.
Next to the battery the cell the block waits for: the highest (H) or the lowest (L).

![Charging blocked by the high cell](img/upcoming/home_blocked_charge.png)

A charge command over RS485 in Passive mode while the highest cell is at 3.60 V: the battery stays
at 0 W, the house takes its 0.8 kW from the grid.

![Discharging blocked by the low cell](img/upcoming/home_blocked_discharge.png)

Auto mode at night with the lowest cell at 3.10 V: the battery would cover the house, the
protection keeps it at 0 W.

## Build Information: which screen your inverter has

The ME3000SP exists with two revisions of the screen. Sofar's menus show *Hardware Version V1.00*
for both; the firmware tells them apart at start-up by one pin and drives each one differently.
*Community Extras → Build Information* now shows which one it found: **HW sub-revision v1 (old)** or
**v2 (new)**. It matters when you go back to Sofar's 3.x firmware: on the old (v1) screen that
can leave an almost black picture ([details](flashing-details.md#the-dark-shifted-picture-on-the-v1-screen)).

![Build Information with the sub-revision](img/upcoming/build_info_hw.png)

## Emulator: an RS485 client to try remote control

The emulator (`ME3000SP_CE_v<version>_emulator.zip`) has a new tab, "RS485 client". It plays a
controller on the inverter's RS485 port, like Sofar2mqtt: Connect, and it shows the values a
client reads (battery SOC and power, grid, house load, PV), sends the heartbeat, and lets you
send the Passive-mode commands Standby, Auto, Charge and Discharge with a power. The answer is
shown decoded, including the new cell-protection reasons. A way to see how remote control
behaves before you connect a real client.

The Pylontech tab can now set the lowest and highest cell voltage by hand, with quick buttons
Normal / High cell / Low cell, so the cell protections can be tried as well.
