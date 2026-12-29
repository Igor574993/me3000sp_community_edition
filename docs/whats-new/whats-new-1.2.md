# New in CE 1.2

What release CE 1.2 adds to [release CE 1.1](whats-new-1.1.md). How to install it:
[step-by-step guide](../flashing.md). The firmware calls itself **1.2** on the boot screen and under
Build Information. An inverter on CE 1.1 recognises it as a Community Edition image and offers to skip
the DSP update, so the update takes seconds.

The screenshots are from the emulator. The firmware is in use on a real inverter.

| | |
|---|---|
| [RS485 after an update from Sofar](#fixed-rs485-silent-after-an-update-from-sofar-340-or-older) | fixed: a logger or Home Assistant got no answer after the update from Sofar 3.40 or older |
| [Why it is in standby](#why-it-is-in-standby) | the home screen gives the reason for a standby, and for a charge Sofar's firmware starts on its own |
| ["Update(This Inverter)"](#updatethis-inverter) | the menu entry that starts a firmware update says what it updates |
| ["Run firmware update again"](#run-firmware-update-again-under-communicate-fail) | a hint on the home screen when the DSPs do not answer |

The list of all changes is in the [changelog](../../CHANGELOG.md).

## Fixed: RS485 silent after an update from Sofar 3.40 or older

*Meter Control* (in the settings) says whether an external energy meter is connected to the RS485
port. Off, the port is the inverter's own Modbus slave, the one a logger, a computer or Home
Assistant talks to. Only one of the two runs.

Sofar's 3.60 stores this setting in a new place, does not look at the old one, and checks the stored
value wrongly. On an inverter that comes from 3.40 or older the new place was never written, so the
setting is neither on nor off: nobody uses RS485, over every restart, while the menu shows
"Disable". **Sofar's 3.60 and the Community Editions 1.0 and 1.1 have this fault.**

1.2 takes the first copy of the setting if it is valid, then the second, then "off". No other
setting is touched. Confirmed on an inverter updated from 3.40 directly to CE 1.2.

If you stay on CE 1.1 or on Sofar's 3.60: open *Enter Setting → Meter Control* and press **OK** on
*Disable*. That writes the setting, and RS485 works at once.

## Why it is in standby

A standby that the Community Edition causes itself (Pause, cell protection) says so on the home
screen. Every other cause was silent: the inverter just showed "Standby". Now the line below
gives the reason.

![Standby with its reason](../img/upcoming/standby_reason.png)

This came from an inverter in Timing mode, inside its discharge window: the low-cell
protection had stopped the discharge and said so. After a firmware update it stayed in standby
without a word. A restart forgets a cell block, and what remained was Sofar's Discharge Depth
rule at 17 % SOC, which shows nothing.

The first line of this list that applies is shown:

| Line on the home screen | When |
|---|---|
| `No data from battery` | battery communication fault (about a minute without an answer) |
| `Starting: up to 1 minute` | the energy manager has not run since the start; Sofar's rules run once a minute |
| `DOD limit: SOC 17% < 20%` | discharging is blocked by *Discharge Depth (on-grid)*; the second number is 100 minus the depth |
| `Battery: no discharging` | the battery itself sets its discharge current limit to 0 A |
| `Battery full (100%)` | charging is asked for, the battery's charge limit is 0 A, SOC 99 % or more |
| `Battery: no charging` | the same below 99 % SOC |
| `Max Discharge(A) is 0` | a discharge is asked for, and that battery setting is 0 |
| `Max Charge(A) is 0` | charging is asked for, and that battery setting is 0 |
| `24h standby: charging` / `24h standby: discharging` | Sofar's standstill charge: after 24 hours in standby or fault it charges with 200 W for about five minutes of running (discharges above 94 % SOC). The selected work mode is bypassed meanwhile |
| `Force chrg: SOC 14%` | Sofar's low-battery rule charges with 500 W, also from the grid: SOC 15 % or less |
| `Force chrg: 46.4V` | the same rule, because the battery voltage is below 46.6 V |
| `Force chrg until SOC 19%` | the same rule between 15 % and 19 %: once started it goes on until 19 % (or above 49.6 V) |
| `Force chrg: ending` | the same rule, its end is reached; it stops with the next once-a-minute step |
| `Timing: outside windows` | Timing mode, the clock is in neither window |
| `Timing: power is 0 W` | Timing mode, inside a window whose power is 0 |
| `Time-of-use rule: hold` | a time-of-use rule with 0 W is active |
| `Passive: standby command` | Passive mode, standby was commanded or no command has come yet |
| `Ready, inverter waiting` | Timing or Passive mode asks for power, nothing above is in the way, and it has been in standby for two minutes: the power stage itself is not starting |

- **Only in plain standby**: not during the "Wait ... s" countdown, and not while charging,
  discharging, in EPS operation or with a fault. **The force charge and 24 hour lines are the
  exception**: they also appear while the inverter charges (or, for the 24 hour line,
  discharges), because "why is it charging from the grid?" is the real question there.
- **The texts that were there before come first**: "Run firmware update again", "PAUSED
  (Comm.Extras)", and "Resume: ..." of a cell block. One reason is shown at a time, so behind a
  cell block there may be another one that appears when the block ends.
- **In Auto and Peak Shaving mode** it is usually one of the first four, or nothing. Standby
  without a reason is normal there: no surplus to store and no load to supply. (The battery's
  charging lines can appear there only while one of Sofar's own charges is on.)
- **The battery's limits** are the ones in its CAN frame 0x351, which Sofar's firmware obeys
  anyway. They must be at most 10 seconds old, and a frame Sofar's firmware would reject is not
  believed. Only for battery type PYLON on CAN.
- **The force charge and 24 hour lines** are for battery type PYLON only; other types have other
  limits. A charge from a time-of-use rule or from the scheduled ForceCharge (serial numbers
  starting with Z) is not shown as one of them. On the Trina variant (serial numbers starting
  with T) the rule knows only the voltages, and the line reads `Force chrg until 49.6V`.
- **Display only.** Nothing that goes to the power stage or the battery changes.
- English only, also when another language is selected; the state above it stays in that
  language.

## "Update(This Inverter)"

The entry that starts a firmware update was called *Update(PCS)*. PCS stands for power
conversion system, which is the inverter itself, but hardly anyone knows that. It now reads
**Update(This Inverter)**, next to *Update(BAT)* for a battery's firmware. Languages with a
text of their own for it (Chinese, Italian, German) keep theirs.

![Update menu](../img/upcoming/update_menu.png)

## "Run firmware update again" under "Communicate Fail"

After an update in which a DSP did not take its file, the inverter starts with "Communicate
Fail" where the state should be: the controller cannot talk to the DSPs. What helps is to run
the same update once more ([If a DSP update fails](../flashing.md#if-a-dsp-update-fails)). The
home screen now says so on the line below:

![Home screen without the DSPs](../img/upcoming/comm_fail_hint.png)

The line appears about two seconds after "Communicate Fail" and goes away when the DSPs answer.
Both lines belong to the connection made at start-up: in the emulator neither shows up during
a normal start, nor when the DSPs fall silent for up to 20 seconds later on. "Communicate Fail"
can have other causes than a failed update; the hint names the most likely one.
