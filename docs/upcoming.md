# Coming in the next release

What is in the source on `main` and not yet in a release. Release CE 4.1: [what is new in CE 4.1](whats-new-4.1.md),
[all changes](../CHANGELOG.md).

## Changes

- **The firmware file is a little longer:** `ARM.bin` is 393,216 bytes (384 KB), was 383,224, to make room
  for new code. It installs the same way, and it stays within the part of the flash that Sofar's own
  firmware uses.

## Fixes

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
- **SD card: no more clashes between card users.** The energy lines, the event lines, the card check and
  the Modbus reads of the log files (function 0x60, RS485 and Wi-Fi) now each finish before another one
  starts. Before, a 0x60 request could arrive in the middle of an energy line and open a file under it;
  the card could end up with a damaged file. With no card in the slot, 0x60 gets no answer (as during an
  update) and the energy lines are left out, so the inverter does not stall trying to wake a missing card.
- **Soft charge: a rest no longer blocks discharging after 24 hours in standby.** Sofar's firmware then
  charges about 200 W for 5 minutes (at 94 % SOC or below). During a rest at 0 A that charge could never
  run, and until Soft charge was switched off the battery could not discharge and Passive mode refused
  commands (busy). The rest now lets it
  run and goes on after it. A rest also ends when the battery has sent no SOC for 10 minutes (no CAN
  frames), as it could not end otherwise.
- **A held charge limit of 0 A is now 0 A in every frame to the DSPs.** A battery frame arriving at that
  moment could let one frame through with the battery's own limit.
- **Cell Volt protections:** the home screen says "Resume at 3.255V,12m": the block ends at that voltage,
  not only above it. The warning before a risky setting names the value where it appears (above
  3.590 V, below 3.110 V).
- **Timing Mode over Modbus from two places at once** (RS485, the Wi-Fi port and the menu): the windows
  are checked and taken in one step, and the saved copy always ends as the one in use. Before, a
  second write could slip in between, and an older set of windows could end up saved, so the windows
  changed at the next restart.
- **Timing Mode:** the overview's last line ("Now: charge, 2000 W") follows the clock while the screen is
  open; before, it changed only with a key.
- **Wi-Fi Module screen:** a router name with a bracket in it ("Home (5G)") is shown whole.
- **Modbus 0x1305 / 0x1306** (modules in the stack, the master's firmware) read 0 when the battery has
  sent nothing for 10 s, as the screens show "--".
- **Build Information:** "Free heap" is on page 1 only.
- **Month and year PV are right from midnight on.** At midnight Sofar's firmware added the day before
  yesterday's PV instead of yesterday's to the month and year totals, so they lagged a day (or held a day
  twice), and the last day of a month never reached the year. The daily restart at about 00:05 counted
  them again, so this showed only between midnight and that restart, or for longer when the inverter did
  not reach standby for it.
- **Modbus writes of the work mode (0x1200) and the DSP commands (0x1600, 0x1601) are carried out in the
  order written.** Sofar's firmware took the newest first: two work mode writes within a second left the
  older mode, and 0x1601 (reactive power) went to the DSPs before 0x1600 (its mode). A write arriving
  just as the commands were sent could also be lost or one sent twice.
- **Modbus: a rare write is no longer taken for Sofar's clock read.** A write (function 0x10) whose first
  bytes happened to match the clock read's checksum was neither carried out nor answered.
