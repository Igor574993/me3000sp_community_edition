# Coming in the next release

What is in the source on `main` and not yet in a release. Release 1.3: [what is new in 1.3](whats-new-1.3.md),
[all changes](../CHANGELOG.md).

## RS485: the cell protections in the reply to passive-mode commands

For RS485 clients that control the inverter in Passive mode (Sofar function 0x42, for example
Sofar2mqtt-style clients). While a [cell protection](pylontech-battery-protections.md) blocks
charging, a charge command is answered "busy" with the new reason bit 0x10 (`BAT_CELL_HIGH`);
while one blocks discharging, a discharge command is answered "busy" with 0x20 (`BAT_CELL_LOW`).
The inverter still takes the mode over and resumes by itself when the cell is back inside its
limit, as it does for a full or empty battery. Before, it answered "accepted" and then did not
charge, without a hint why. The two bits also come with every other reply and the heartbeat.

A client that treats every "busy" answer to a charge command as a failure will now retry while
the protection holds; it should accept these two reasons like "battery full" / "battery empty".
The values: `firmware/docs/passive_commands.md`.
