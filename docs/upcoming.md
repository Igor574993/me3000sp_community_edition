# Coming in the next release

What is in the source on `main` and not yet in a release. Release 1.4: [what is new in 1.4](whats-new-1.4.md),
[all changes](../CHANGELOG.md).

## RS485: cell voltages, protection state and version in one read

For people who read the inverter with a logger or controller: the Community Edition's own
registers are now one block, 0x1270 to 0x128F, read with a single request. It tells which
Community Edition version runs, the lowest and highest cell voltage of a Pylontech battery,
whether a cell protection or Pause Battery Current holds the battery right now and for how long
at least, the cell limits that are set, the uptime and the free heap. The list is in
[rs485-modbus.md](rs485-modbus.md#community-edition-registers).
