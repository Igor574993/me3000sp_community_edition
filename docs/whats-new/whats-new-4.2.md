# New in CE 4.2

What release CE 4.2 adds to [release CE 4.1](whats-new-4.1.md). How to install it:
[step-by-step guide](../flashing.md). The firmware calls itself **CE 4.2** on the boot screen, under
*Community Extras → System Information*, and for the first minute on the home screen.

> **Coming from CE 1.6 or later, the DSPs stay as they are.** CE 4.2 carries the same V3.64 DSP files, so
> the update offers *Skip DSP update*: leave it selected
> ([from one Community Edition to the next](../flashing.md#from-one-community-edition-to-the-next)).
> Coming from Sofar's firmware or from CE 1.5 or older, the update writes the DSPs.

> **Around New Year:** the New Year fix works only when CE 4.2 is already running at midnight on 31 December, so install
> it before then, and not in the last minutes of the year. **Do not install it on 1 January:** if the inverter has not
> restarted since midnight, the restart of the update moves the yearly PV history one year too far. From 2 January on
> the update is safe again. Only the yearly energy history is concerned, not how the inverter works
> ([why](#energy-counters-and-history)).

| | |
|---|---|
| [RS485 statistics](#rs485-statistics-on-the-screen) | a new page on the display: what arrives on the RS485 port and what is answered |
| [Faster RS485 replies](#rs485-faster-replies) | 10 to 40 ms after a request, was up to 160 ms |
| [No more rare freezes](#freezes-and-restarts) | four faults that could stop the menus, the clock or the link to the power boards |
| [Energy figures](#energy-counters-and-history) | right at midnight, at the end of a month and at New Year |
| [Modbus](#modbus) | writes in the order written, Timing Mode keeps the saved windows |
| [Battery](#battery) | temperatures below 0 °C, impossible cell readings, Soft charge's rest |

The list of all changes is in the [changelog](../../CHANGELOG.md). "The power boards" below are the two DSPs.

> **Tested** in the emulator and on a real inverter. Most of the rare faults below were reproduced in the emulator only.
> [Reports](../../../../issues) are welcome.

## RS485 statistics on the screen

*Community Extras → System Information* has a fourth page (Up once from the first): what the inverter receives on its
RS485 port. It shows requests answered, requests with a wrong CRC (and how many of them look shifted by a stray byte),
broken frames, line errors, bytes not for this inverter, the slowest reply, and how long ago the last request came. It
is live, and OK sets it to 0.

When a Wi-Fi bridge or another client reports that the inverter does not answer, the page shows whether the requests
arrive and are answered. [What each row means](../rs485-modbus.md#statistics-on-the-screen).

![System Information, page 4: the RS485 statistics](../img/upcoming/rs485_statistics.png)

## RS485: faster replies

The inverter used to look at its RS485 port every 160 ms, so a reply came 0 to 160 ms after a request. It now also
looks as soon as a request has ended: replies start 10 to 40 ms after it, for a client alone on the bus, also one that
asks again right after each reply. After other devices' traffic on the bus it keeps to the 160 ms looks until the line
has been quiet for 150 ms, so their traffic cannot keep it busy. [Reply time](../rs485-modbus.md#framing-and-crc).

## Fixes

### Freezes and restarts

- **A rare freeze is gone.** A key press at just the wrong moment, while the screen or an event line was being
  written, could leave an internal lock taken for good. The menus, or the clock and the link to the power boards, then
  stood still until a restart. The fault was in the operating system Sofar used; its maker fixed it in a later version
  in the same way.
- **The link to the power boards goes on after a failed update from the SD card.** After "SD Card Fault!", after a
  battery update, or when the password question for the PCC setting was left alone, the inverter could go on without
  its limits, protections and readings being refreshed until the main menu was opened. OK on the result of a battery
  update now goes back to the Update menu instead of running the update again.
- **A rare restart during an update or at start-up is gone.** The firmware could feed its watchdog twice at the same
  moment; the chip takes that as a fault and restarts at once. An update feeds it thousands of times. This was in
  Sofar's firmware too.
- **Reboot Device can no longer hang on "Rebooting...".** If another part of the firmware held the settings memory, or
  the link to the power boards, and never let it go, the reboot waited for ever (or a minute). It now restarts anyway:
  about 11 seconds after it began to save, or 46 seconds after the reboot began, without the saves that could not be
  made.
- **Status flags no longer lost to a clash of two tasks.** Two parts of the firmware writing flags at the same moment
  could undo each other's change. Rarely, a setting for the power boards was skipped, an event line lost, "charge now"
  or "no discharge" wrong for up to a minute, or every request to the power boards refused until the inverter restarted
  itself a minute later. Every such write is now made in one step.
- **Switching Meter Control on with no meter connected** no longer restarts the inverter.
- **Long texts** (Ukrainian, Spanish) no longer overflow on the pages of Sofar's *System Information* (main menu) and
  after a failed update of the power boards.

### Energy counters and history

- **The yearly energy history no longer moves back twice on New Year.** At midnight the firmware moves the history by
  one year, but it left a date mark that made the first restart on 1 January (Sofar's daily restart soon after midnight
  is enough) move it once more: last year then showed 0 and its total appeared under the year before. And a controller
  that was off at midnight could miss the new year completely. Both were in Sofar's firmware too; whether a given start
  hit them depended on a fraction of a second. The mark is written at midnight, so it only helps when CE 4.2 is already
  running then: see the note at the top.
- **Clear Production Data left an old date mark too**: a restart later on the same day moved the yearly history, and the
  day's PV was counted under last year as well.
- **Month and year PV are right from midnight on.** At midnight Sofar's firmware added the day before yesterday's PV
  instead of yesterday's, and the last day of a month never reached the year. The daily restart at about 00:05 counted
  them again, so this showed only until that restart, or for longer when the inverter did not reach standby for it.
- **No part of a day is counted twice** at the end of a month.
- **Energy Statistic shows totals above 21,474 kWh correctly.**

### Modbus

- **Selecting Timing Mode over Modbus keeps the saved windows.** Work mode 2 written to 0x1200 without the times and
  powers (0x1201..0x1206) could replace windows 1 and 2 with older values (an edit saved on the display was lost). After
  a restart it was refused, or, with both windows OFF, set them to 00:00 - 00:00 and 0 W. Now what the client does not
  write stays as saved. Choosing Timing Mode on the display was not affected.
  [Details](../rs485-modbus.md#timing-windows-1-and-2).
- **Writes are carried out in the order written**: the work mode (0x1200) and the DSP commands (0x1600, 0x1601). Sofar's
  firmware took the newest first: two work mode writes within a second left the older mode. A write arriving just as the
  commands were sent could also be lost or one sent twice.
- **The next request no longer changes a service request that is being carried out.** A few service functions (settings of
  the power boards, reset of the energy counters) are answered later, after up to about 2 seconds. A client that sent
  its next request before that could change the values on their way to the power boards, or get a mixed answer. Such a
  client should still wait for the answer: a request sent too early can replace the one before it, or that one gets no
  answer. On a noisy line an ordinary write could also get a false error reply; this is fixed too.
- **Service requests without a pause no longer hold up the battery's limits.** A client that sent the next of those
  service requests right after each answer kept the inverter from passing new limits to the power boards for as long as
  it went on. Now they go out at least every second time. Ordinary clients do not use these functions.
- **Another table can no longer be sent to the power boards as the battery settings.** This could happen when the battery
  type was changed (over Modbus, or by the automatic detection) at the moment page 3 of Sofar's *System Information*
  (main menu) was opened. Very rare, and no message showed it. The power factor on that page now shows "--" when it
  could not be read.
- **Timing Mode set from two places at once** (RS485 or the Wi-Fi port, and the menu): the windows are checked and taken in
  one step, and the saved copy always ends as the one in use.
- **No more stall on a log read with no SD card** (function 0x60): the port stood still for about a second. It now gets no
  answer at once, as during an update.
- **A rare write is no longer taken for Sofar's clock read.** A write (function 0x10) whose first bytes happened to match
  the clock read's checksum was neither carried out nor answered.
- **0x1305 / 0x1306** (modules in the stack, the master's firmware) read 0 when the battery has sent nothing for 10 s, as
  the screens show "--".

### Battery

- **Battery temperatures below 0 °C** of a Pylontech battery are read correctly (-5 °C was 6548).
- **No cell voltages from a reading that cannot be one.** While a battery starts it can send cell readings that are clearly
  wrong (zeros, or values outside 1.500 .. 5.500 V). The protections never acted on them, but the registers
  0x1275 / 0x1276, the SD card log lines and the "Battery now" line of the Cell Volt and Soft charge editors still used
  them. They now show no value until the next good reading: 0 in the registers, "--" in the editors.
- **"Cell out of range: 1.200 V"** on the Cell Volt protections and Soft charge pages, instead of "No cell data", when the
  battery sends a cell outside 2.000 .. 4.500 V (what these functions believe) and no good reading has come for 10
  seconds. [Details](../pylontech-battery-protections.md).
- **Soft charge: a rest no longer blocks discharging after 24 hours in standby.** Sofar's firmware then charges about
  200 W for 5 minutes (at 94 % SOC or below). During a rest at 0 A that charge could never run, and until Soft charge
  was switched off the battery could not discharge and Passive mode refused commands (busy). The rest now lets it run
  and goes on after it. A rest also ends when the battery has sent no SOC for 10 minutes, as it could not end otherwise.
- **A held charge limit of 0 A is now 0 A in every message that carries the limit.** A battery frame arriving at that
  moment could let one message through with the battery's own limit.
- **Cell Volt protections:** the home screen says "Resume at 3.255V,12m": the block ends at that voltage, not only above
  it. The warning before a risky setting names the value where it appears (above 3.590 V, below 3.110 V).

### Smaller changes

- **The version on the home screen after every start.** For the first minute the home screen shows the version between the
  date and the time ("CE4.2"). Since CE 1.6 that was missing after about every second start, also after an update.
  "Run firmware update again" could also show for a second without need.
- **Timing Mode:** the overview's last line ("Now: charge, 2000 W") follows the clock while the screen is open.
- **Wi-Fi Module screen:** a router name with a bracket in it ("Home (5G)") is shown whole.
- ***Community Extras → System Information*:** "Free heap" is on page 1 (Build Information) only.
- **The firmware file is a little longer:** `ARM.bin` is 393,216 bytes (384 KB), was 383,224, to make room for new code. It
  installs the same way, and it stays within the part of the flash that Sofar's own firmware uses.
