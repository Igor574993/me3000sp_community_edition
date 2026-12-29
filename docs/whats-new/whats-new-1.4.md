# New in CE 1.4

What release CE 1.4 adds to [release CE 1.3](whats-new-1.3.md). How to install it:
[step-by-step guide](../flashing.md). The firmware calls itself **1.4** on the boot screen and under
Build Information. An inverter on CE 1.1, CE 1.2 or CE 1.3 recognises it as a Community Edition image and
offers to skip the DSP update.

| | |
|---|---|
| [Timing Mode: a new menu](#timing-mode-a-new-menu-windows-you-can-switch-off) | an overview of both windows; a window can be switched off (standby) |
| [RS485: no longer silent until a restart](#rs485-no-longer-silent-until-a-restart) | two faults of the original firmware fixed, and a guard below them |
| [Daily restart: energy counters are kept](#daily-restart-energy-counters-are-kept) | "today" values no longer go down at Sofar's daily restart |
| [Software Update: the DSP question](#software-update-the-dsp-question-also-right-after-the-card-is-put-in) | it also comes right after the card is put in |
| [RS485: cell protections and Pause in the reply](#rs485-cell-protections-and-pause-in-the-reply-to-passive-mode-commands) | a controller sees why the inverter does not charge or discharge |
| [Pylontech Protections](#pylontech-protections-min-cell-voltage-3155-v-by-default-30-minutes-rest) | Min cell voltage 3.155 V by default, 30 minutes rest |
| [RS485: uptime](#rs485-uptime-to-notice-a-restart) | registers that show a restart |
| [Home screen: what a cell protection blocks](#home-screen-what-a-cell-protection-blocks) | the cause is named in every state |
| [Build Information](#build-information-which-screen-your-inverter-has) | which screen your inverter has; free heap |
| [Emulator: an RS485 client](#emulator-an-rs485-client-to-try-remote-control) | try remote control without an inverter |

The list of all changes is in the [changelog](../../CHANGELOG.md).

## Timing Mode: a new menu, windows you can switch off

*Enter Setting → Work Mode Set → Timing Mode* opens an overview of the two windows instead of
Sofar's screen with all 24 digits in a row. Selecting it makes Timing the work mode.

![Timing Mode overview](../img/upcoming/timing_overview.png)

The overview shows both windows with ON/OFF, times and power, and what the inverter does now.
Up/Down chooses a window, OK opens it:

![Discharge window](../img/upcoming/timing_window.png)

- **Window** ON/OFF: OK switches it. A window that is **OFF** is no window: in its time the
  inverter is in standby. Sofar's only way to "switch off" a window was a power of 0 W, which keeps
  the power stage running and still takes some 60 W from the battery.
- **Start**, **End**, **Power**: OK edits only that value, digit by digit as before (Up/Down change
  the digit, OK goes to the next, Back to the previous one; Back on the first digit cancels).

  ![Editing the start time](../img/upcoming/timing_digit.png)

- **Save** stores the window. **Back** leaves the window without saving.
- The line under the title shows the other window, so you can see which times to avoid.

The rules are Sofar's: the end minute belongs to the window, so a charge window 06:00 - 15:00 and
a discharge window from 15:00 overlap. Save then says so and how to fix it; OK goes back to the
line to correct, with your entries kept:

![Windows overlap](../img/upcoming/timing_overlap.png)

A window that is switched off cannot overlap. If the saved windows are refused when you select
Timing Mode (a new inverter has 10:30 - 10:30 for both), the reason is shown and the overview opens
"(not active)"; saving a corrected window activates Timing. While a window that is OFF keeps the
inverter in standby, the home screen says so:

![Home screen: window is OFF](../img/upcoming/timing_home_off.png)

The times and powers stay where Sofar keeps them, so the RS485 registers 0x1201 .. 0x1206 work as
before. Going back to Sofar's firmware keeps them too; it only does not know about OFF.

## Daily restart: energy counters are kept

Sofar's firmware restarts the inverter's controller once a day, the first time it is idle (Wait)
or in a fault after 00:05; with an evening or night charge that can be in the middle of the
night. It did not save the energy counters first, so the controller's copy lost up to 10 minutes,
and Home Assistant and similar tools saw "today" values going down. Now the counters are saved
right before the restart. The restart itself, and when it happens, are unchanged.

Today's values are counted by the inverter's power electronics (the DSPs), which may still lose a
few minutes of their own at such a restart; this change does not cover that part.

## RS485: no longer silent until a restart

With Sofar's firmware the inverter can stop answering on its RS485 port a few times a year:
everything else works, the logger or controller gets no reply any more, and only switching
the inverter off and on helps. Two faults of the original firmware that lead to this were
found and fixed. Both need two events to meet within a few millionths of a second, which is
why it was so rare, and why only time on real inverters can show that it is gone.

As a second line of defence the inverter now notices when it blocks the RS485 line without
sending anything and frees it within a second. For developers of clients: register 0x1272
counts how often that was needed (see [rs485-modbus.md](../rs485-modbus.md)); it should stay 0.

What exactly went wrong, with the code: [two bugs in depth](../two-bugs-in-depth.md#rs485-silent-until-a-restart).

## Software Update: the DSP question also right after the card is put in

When you update from one Community Edition to the next, the inverter asks whether the DSP update
can be skipped. Up to CE 1.3 that question was left out, and both DSPs were written again, when the
SD card had been put into the running inverter less than 10 seconds before the update was
started: the inverter looks for a card only every 10 seconds and did not know about it yet. Now
it looks for the card at the moment you start the update.

## RS485: cell protections and Pause in the reply to passive-mode commands

For RS485 clients that control the inverter in Passive mode (Sofar function 0x42, for example
Sofar2mqtt-style clients). While a [cell protection](../pylontech-battery-protections.md) blocks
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
full: [rs485-modbus.md](../rs485-modbus.md).

## Home screen: what a cell protection blocks

While a [cell protection](../pylontech-battery-protections.md) or *Pause Battery Current* holds the
battery, the state at the top now names the cause in every state that goes in the blocked
direction, in every work mode: "Charge (high cell)", "Disch. (low cell)", "Standby (high cell)",
"Charge (paused)" and so on. Before, only "Standby" got the cause, and the inverter could show
"Charge" while charging was blocked. A state in the direction that is not blocked keeps its own
text, and so does the "Resume" line below it: while discharging is blocked and the inverter
charges, the screen does not mention the block; it comes back when the inverter tries to discharge.
Next to the battery the cell the block waits for: the highest (H) or the lowest (L).

![Charging blocked by the high cell](../img/upcoming/home_blocked_charge.png)

A charge command over RS485 in Passive mode while the highest cell is at 3.60 V: the battery stays
at 0 W, the house takes its 0.8 kW from the grid.

![Discharging blocked by the low cell](../img/upcoming/home_blocked_discharge.png)

Auto mode at night with the lowest cell at 3.10 V: the battery would cover the house, the
protection keeps it at 0 W.

## Build Information: which screen your inverter has

The ME3000SP exists with two revisions of the screen. Sofar's menus show *Hardware Version V1.00*
for both; the firmware tells them apart at start-up by one pin and drives each one differently.
*Community Extras → Build Information* now shows which one it found: **HW sub-revision v1 (old)** or
**v2 (new)**. When you go back to Sofar's 3.x firmware, an inverter with v1
can show an almost black picture ([details](../flashing-details.md#the-dark-shifted-picture),
[the cause in the code](../two-bugs-in-depth.md#the-dark-shifted-picture)). (Found later: this line is not the
inverter's revision, and only the older one, with built-in Wi-Fi, has shown that picture;
[CE 1.7](whats-new-1.7.md#build-information-which-revision-of-the-inverter-a-tidier-page).)

![Build Information with the sub-revision](../img/upcoming/build_info_hw.png)

The screen also has a line for developers, **Free heap**: how many bytes of the firmware's small
working memory for temporary data were never needed since the start. It should stay far from 0.

## Emulator: an RS485 client to try remote control

The emulator (`ME3000SP_CE_v<version>_emulator.zip`) has a new tab, "RS485 client". It plays a
controller on the inverter's RS485 port, like Sofar2mqtt: Connect, and it shows the values a
client reads (battery SOC and power, grid, house load, PV), sends the heartbeat, and lets you
send the Passive-mode commands Standby, Auto, Charge and Discharge with a power. The answer is
shown decoded, including the new cell-protection reasons. A way to see how remote control
behaves before you connect a real client.

The Pylontech tab can now set the lowest and highest cell voltage by hand, with quick buttons
Normal / High cell / Low cell, so the cell protections can be tried as well.
