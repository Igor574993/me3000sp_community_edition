# Coming in the next release

What is in the source on `main` and not yet in a release. Release CE 4.1: [what is new in CE 4.1](whats-new-4.1.md),
[all changes](../CHANGELOG.md).

## Fixes

- **SD card: no more clashes between card users.** The energy lines, the event lines, the card check and
  the Modbus reads of the log files (function 0x60, RS485 and Wi-Fi) now each finish before another one
  starts. Before, a 0x60 request could arrive in the middle of an energy line and open a file under it;
  the card could end up with a damaged file. With no card in the slot, 0x60 gets no answer (as during an
  update) and the energy lines are left out, so the inverter does not stall trying to wake a missing card.
- **Cell Volt protections:** the home screen says "Resume at 3.255V,12m": the block ends at that voltage,
  not only above it. The warning before a risky setting names the value where it appears (above
  3.590 V, below 3.110 V).
- **Timing Mode:** the overview's last line ("Now: charge, 2000 W") follows the clock while the screen is
  open; before, it changed only with a key.
- **Wi-Fi Module screen:** a router name with a bracket in it ("Home (5G)") is shown whole.
- **Modbus 0x1305 / 0x1306** (modules in the stack, the master's firmware) read 0 when the battery has
  sent nothing for 10 s, as the screens show "--".
- **Build Information:** "Free heap" is on page 1 only.
