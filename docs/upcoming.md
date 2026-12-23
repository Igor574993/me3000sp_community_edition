# Coming in the next release

What is in the source on `main` and not yet in a release. Release CE 4.1: [what is new in CE 4.1](whats-new-4.1.md),
[all changes](../CHANGELOG.md).

## New

- **RS485 statistics on the screen.** *Community Extras → System Information* has a fourth page (Up once
  from the first): what the inverter receives on its RS485 port: requests answered, requests with a wrong
  CRC (and how many of them look shifted by a stray byte), broken frames, line errors, bytes not for this
  inverter, the slowest reply, and how long ago the last request came. It is live, and OK sets it to 0.
  When a Wi-Fi bridge or another client reports that the inverter does not answer, the page shows whether
  the requests arrive and are answered. [What each row means](rs485-modbus.md#statistics-on-the-screen).
- **RS485: faster replies.** The inverter used to look at its RS485 port every 160 ms, so a reply came
  0 to 160 ms after a request. It now also looks as soon as a request has ended: replies start 10 to
  40 ms after it, for a client alone on the bus, also one that asks again right after each reply. After
  other devices' traffic on the bus it keeps to the 160 ms looks until the line has been quiet for
  150 ms, so their traffic cannot keep it busy.
  [Reply time](rs485-modbus.md#framing-and-crc).

## Changes

- **The firmware file is a little longer:** `ARM.bin` is 393,216 bytes (384 KB), was 383,224, to make room
  for new code. It installs the same way, and it stays within the part of the flash that Sofar's own
  firmware uses.

## Fixes

- **A rare freeze is gone.** A key press at just the wrong moment, while the screen or an event line was being
  written, could leave an internal lock taken for good. The menus, or the clock and the link to the power
  boards, then stood still until a restart. The fault was in the operating system Sofar used; its maker fixed it in a
  later version in the same way.
- **The link to the power boards goes on after a failed update from the SD card.** After "SD Card Fault!", after a
  battery update, or when the password question for the PCC setting was left alone, the inverter could go on
  without its limits, protections and readings being refreshed until the main menu was opened. OK on the result of a battery
  update now goes back to the Update menu instead of running the update again.
- **Energy counters no longer count a part of a day twice** at the end of a month.
- **Another table can no longer be sent to the power boards as the battery settings.** This could happen when the
  battery type was changed (over Modbus, or by the automatic detection) at the moment page 3 of System Information was
  opened. Very rare, and no message showed it. The power factor on that page now shows "--" when it could not be read.
- **RS485: the next request no longer changes a service request that is being carried out.** A few service functions
  (settings of the power boards, reset of the energy counters) are answered later, after up to about 2 seconds. A
  client that sent its next request before that could change the values on their way to the power boards, or get a
  mixed answer. Such a client should still wait for the answer: a request sent too early can replace the one before
  it, or that one gets no answer. On a noisy line an ordinary write could also get a false error reply; this is
  fixed too. Ordinary clients see no other difference.
- **Battery temperatures below 0 °C** of a Pylontech battery are read correctly (-5 °C was 6548).
- **Energy Statistic shows totals above 21,474 kWh correctly.**
- **Switching Meter Control on with no meter connected** no longer restarts the inverter.
- **Long texts** (Ukrainian, Spanish) no longer overflow on the System Information pages and after a failed update of the power boards.
- **No cell voltages from a reading that cannot be one.** While a battery starts it can send cell readings
  that are clearly wrong (zeros, or values outside 1.500 .. 5.500 V). The protections never acted on them,
  but the Modbus registers 0x1275 / 0x1276, the SD card log lines and the "Battery now" line of the Cell Volt
  and Soft charge editors still used them. Until the next good reading the registers now read 0 (no cell
  data), the editors show "--", the battery message lines leave the cells and their temperatures out, the
  Soft charge rest line leaves the cells out, the EPS lines write 0.000 V and the Soft charge log (a build
  option) writes 0 in its cell columns. Stack Details still shows what the battery sends; the home
  screen shows no cell for a reading outside 1.5 .. 5.5 V. The
  Cell Volt protections and Soft charge still believe only 2.000 .. 4.500 V; while the battery sends a
  cell outside it, their pages say "Cell out of range: 1.200 V" (with the value) instead of "No cell
  data" once no good reading has come for 10 seconds (the Soft charge page while Soft charge is on and
  not resting; a frame of zeros is still "No cell data").
- **Status flags no longer lost to a clash of two tasks.** The "charge now" and "no discharge" flags
  share a byte with screen flags, and several parts of the firmware (the minute job, the menus, Modbus)
  write it. A write could undo another one made at the same moment, for up to a minute. The same was
  true of the flags of the link to the power boards, the event log and the screens: rarely, a setting
  sent to the power boards could be skipped, an event line lost, or every request to the power boards
  refused until the inverter restarted itself a minute later. Every write is now made in one step.
- **Reboot Device can no longer hang on "Rebooting...".** If another part of the firmware held the settings
  memory, or the link to the power boards, at just the wrong moment and never let it go, the reboot waited
  for ever (or a minute, until another fallback restarted it). It now restarts anyway, whichever comes
  first: about 11 seconds after it began to save, or 46 seconds after the reboot began, without the saves
  that could not be made.
- **Modbus: no more stall on a log read with no SD card.** A request for an SD card log record
  (function 0x60) with no card in the slot made the RS485 (or Wi-Fi) port stand still for about a second
  while the inverter tried to wake the missing card. It now gets no answer at once, as during an update.
- **The yearly energy history no longer moves back twice on New Year.** At midnight the firmware moves the
  history by one year, but it left a date mark that made the first restart on 1 January (Sofar's daily
  restart soon after midnight is enough) move it once more: last year then showed 0 and its total appeared
  under the year before. The first restart on the 1st of a month cleared the new month again too
  (harmless). And a controller that was off at midnight could miss the new year completely at its start
  (the history then never moved). Both were in Sofar's firmware too; whether a given start hit them
  depended on a fraction of a second. The catch-up after such a start now also holds when the DSPs
  stay silent through the next midnight, and a restart just before midnight moves the history once.
- **A rare restart during an update or at start-up is gone.** When the firmware fed its watchdog from the
  update or the start-up, the timer that feeds it four times a second could feed it at the same moment,
  between the two halves of that feed. The chip takes this as a broken feed and restarts at once. It was
  rare, but an update feeds the watchdog thousands of times. This was in Sofar's firmware too.
- **Soft charge: a rest no longer blocks discharging after 24 hours in standby.** Sofar's firmware then
  charges about 200 W for 5 minutes (at 94 % SOC or below). During a rest at 0 A that charge could never
  run, and until Soft charge was switched off the battery could not discharge and Passive mode refused
  commands (busy). The rest now lets it run and goes on
  after it. A rest also ends when the battery has sent no SOC for 10 minutes (no CAN
  frames), as it could not end otherwise.
- **A held charge limit of 0 A is now 0 A in every frame to the DSPs.** A battery frame arriving at that
  moment could let one frame through with the battery's own limit.
- **Cell Volt protections:** the home screen says "Resume at 3.255V,12m": the block ends at that voltage,
  not only above it. The warning before a risky setting names the value where it appears (above
  3.590 V, below 3.110 V).
- **Timing Mode set from two places at once** (Modbus over RS485 or the Wi-Fi port, and the menu): the windows
  are checked and taken in one step, and the saved copy always ends as the one in use. Before, a
  second write could slip in between, and an older set of windows could end up saved, so the windows
  changed at the next restart.
- **Timing Mode:** the overview's last line ("Now: charge, 2000 W") follows the clock while the screen is
  open; before, it changed only with a key.
- **Wi-Fi Module screen:** a router name with a bracket in it ("Home (5G)") is shown whole.
- **Modbus 0x1305 / 0x1306** (modules in the stack, the master's firmware) read 0 when the battery has
  sent nothing for 10 s, as the screens show "--".
- **System Information:** "Free heap" is on page 1 (Build Information) only.
- **Month and year PV are right from midnight on.** At midnight Sofar's firmware added the day before
  yesterday's PV instead of yesterday's to the month and year totals, so they lagged a day (or held a day
  twice), and the last day of a month never reached the year. The daily restart at about 00:05 counted
  them again, so this showed only between midnight and that restart, or for longer when the inverter did
  not reach standby for it.
- **Selecting Timing Mode over Modbus keeps the saved windows.** Work mode 2 written to 0x1200 without the times
  and powers (0x1201..0x1206) could replace windows 1 and 2 with older values (an edit saved on the display was lost). After a
  restart it was refused, or, with both windows OFF, set them to 00:00 - 00:00 and 0 W. Now what the client does
  not write stays as saved. Choosing Timing Mode on the display was not affected. [Details](rs485-modbus.md#timing-windows-1-and-2).
- **Modbus writes of the work mode (0x1200) and the DSP commands (0x1600, 0x1601) are carried out in the
  order written.** Sofar's firmware took the newest first: two work mode writes within a second left the
  older mode, and 0x1601 (reactive power) went to the DSPs before 0x1600 (its mode). A write arriving
  just as the commands were sent could also be lost or one sent twice.
- **Modbus: a rare write is no longer taken for Sofar's clock read.** A write (function 0x10) whose first
  bytes happened to match the clock read's checksum was neither carried out nor answered.
