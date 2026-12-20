# Coming in the next release

What is in the source on `main` and not yet in a release. Release CE 4.1: [what is new in CE 4.1](whats-new-4.1.md),
[all changes](../CHANGELOG.md).

## Changes

- **The firmware file is a little longer:** `ARM.bin` is 393,216 bytes (384 KB), was 383,224, to make room
  for new code. It installs the same way, and it stays within the part of the flash that Sofar's own
  firmware uses.

## Fixes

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
- **Timing Mode:** the overview's last line ("Now: charge, 2000 W") follows the clock while the screen is
  open; before, it changed only with a key.
- **Wi-Fi Module screen:** a router name with a bracket in it ("Home (5G)") is shown whole.
- **Modbus 0x1305 / 0x1306** (modules in the stack, the master's firmware) read 0 when the battery has
  sent nothing for 10 s, as the screens show "--".
- **Build Information:** "Free heap" is on page 1 only.
