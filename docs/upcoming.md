# Coming in the next release

What is in the source on `main` and not yet in a release. Release 1.4: [what is new in 1.4](whats-new-1.4.md),
[all changes](../CHANGELOG.md).

## Soft charge: a gentle top for Pylontech batteries

*Community Extras -> Pylontech Batteries -> Soft Charge settings* (behind the password). Off by default.

Sofar's firmware charges a Pylontech battery with whatever current the battery allows until the
battery or the DSPs say stop, and starts again as soon as it may. A cell that is ahead of the
others then runs to its limit while the rest of the battery is far from full.

With Soft charge switched on, the top of the charge follows the highest cell:

- when that cell reaches 3.520 V, the charge current is lowered in steps (20, 10, 5 A),
- then the cell is held there with about 0.3 A, the smallest current the inverter regulates, so
  that the battery's balancer has time to work,
- the charge ends when all cells are up, when one cell is full, or after 2 hours,
- and the battery then **rests**: it is not charged again until its SOC has dropped by 5 points.

The phase is shown on a new fourth page of Pylontech Details and on the home screen ("Soft
charge: 10 A", "Charge (full)" with "Recharge at SOC 95%"). The voltage at which the current is reduced and the 5 points
can be changed. The battery's own limit, Max cell voltage and Pause all still apply; with Soft
charge off nothing changes.

How a charge works with Sofar's firmware, what Soft charge changes and why, what was measured,
and how Victron's systems charge the same battery:
[pylontech-charging.md](pylontech-charging.md).

For RS485 clients: registers 0x127D to 0x1281 and two more bits of 0x1278; a Passive-mode charge
command during a rest is answered *busy* with the new reason bit 0x80
([rs485-modbus.md](rs485-modbus.md#community-edition-registers)).

Tested in the emulator (81 checks) and, as a prototype, on one inverter with one US2000C.

## RS485: cell voltages, protection state and version in one read

For people who read the inverter with a logger or controller: the Community Edition's own
registers are now one block, 0x1270 to 0x128F, read with a single request. It tells which
Community Edition version runs, the lowest and highest cell voltage of a Pylontech battery,
whether a cell protection or Pause Battery Current holds the battery right now and for how long
at least, the cell limits that are set, the uptime and the free heap. The list is in
[rs485-modbus.md](rs485-modbus.md#community-edition-registers).
