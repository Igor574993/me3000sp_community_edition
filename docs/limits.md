# What the Community Edition cannot do

The Community Edition replaces the firmware of one part of the inverter: the controller, which
runs the menus, the display, the work modes and the battery limits. Other parts keep Sofar's
firmware, and some things a modern inverter does need hardware the ME3000SP does not have. This
page lists what people ask for that is not possible, why, and what to use instead.

| What people ask for | Possible? | Why not | Instead |
|---|---|---|---|
| [MQTT, Home Assistant or a cloud directly from the inverter](#mqtt-home-assistant-cloud) | Maybe, through the Wi-Fi module | The controller has no network. But the Wi-Fi module is a separate device with its own firmware, and a replacement firmware for it could publish MQTT itself | A bridge on the RS485 port, for example sofar2mqtt |
| [Clock from the internet](#clock-from-the-internet) | No | No network | Set the clock in the menu or over RS485 |
| [Changes to the power stage](#changes-to-the-power-stage): faster switch-over to backup, more power, Victron-style PowerAssist, frequency shifting for off-grid PV | No | The power stage runs on two DSPs with Sofar's firmware, which the Community Edition does not change | - |
| [Other rules of the DSPs](#rules-of-the-dsps): no charging at 100 % until below 96 %, the backup (EPS) discharge depth | No | These rules are inside the DSPs | The Community Edition changes what it gives them: current limits and SOC |
| [A check of the battery cables](#a-check-of-the-battery-cables) by comparing two voltages | No | With a Pylontech battery the inverter knows only the battery's own voltage | Check lugs, fuse and breaker by hand |
| [Telling why an update failed](#telling-why-an-update-failed) | No | The update is done by Sofar's boot loader, which shows nothing | Check the version in System Information after every update |
| [Balancing, calibrating the battery, all cell voltages](#balancing-calibrating-reading-every-cell) | No | The battery's own management system does this; over CAN only the lowest and highest cell are sent | Soft charge gives the battery time to balance; Pylontech's console port shows every cell |
| [Other batteries and voltages](#other-batteries-and-voltages) | No | The battery protocols are Sofar's, the hardware is built for 48 V | The battery types the inverter already knows |

[Not known yet](#not-known-yet): a charge ended by voltage, as Victron does it; a firmware update
through the Wi-Fi module.

## How the inverter is built

```
 Wi-Fi module --(serial, Modbus)---+
 RS485 port  ---(Modbus)-----------+
 Battery     ---(CAN or RS485)-----+---  CONTROLLER (ARM)  <-- the Community Edition
 Display, keys, SD card -----------+     menus, work modes, battery limits, logs
                                              |
                                              |  internal link, once a second
                                              v
                                    DSPs (2): power stage, grid, backup (EPS)
                                    Sofar's firmware, unchanged

 Boot loader (installs updates): Sofar's, unchanged
```

The controller decides *what* the inverter should do: charge or discharge, how much, within which
limits. The two DSPs decide *how*: they switch the power electronics, watch the grid and run the
backup output. Most rows of the table above come from this split.

## MQTT, Home Assistant, cloud

The controller has serial ports (RS485, the battery link, the link to the DSPs), CAN for the
battery, the display and the SD card. It has no Wi-Fi, no Ethernet and no network software, so the
Community Edition cannot publish MQTT or talk to a cloud.

The Wi-Fi module (built in on older units, a plug-in stick on newer ones) is a device of its own, with
its own processor and firmware. It reads the inverter over a serial Modbus link
(UART0, [details](wifi-interface.md)) like any other logger and sends the data to Sofar's portal.

So the one part that *does* have a network is the module, not the controller. That leaves a door
open: a replacement firmware for the module could read the inverter over the same serial link and
publish MQTT or talk to Home Assistant directly, with no extra hardware. This is a *maybe*, not a
plan. It needs the module's own firmware, which this project does not have, and it would run on the
module, not in the Community Edition. It may become possible if a firmware update (or a buildable
firmware) for the Wi-Fi module can be obtained.

**Instead, today:** a bridge on the RS485 port, such as sofar2mqtt or a Home Assistant Modbus setup. The
Community Edition works on that side: it fixed the RS485 port going silent
([details](two-bugs-in-depth.md#rs485-silent-until-a-restart)), adds a guard that frees the bus,
and offers [its own registers](rs485-modbus.md#community-edition-registers) with cell voltages,
protection state, Soft charge and uptime.

## Clock from the internet

For the same reason the clock cannot set itself. **Instead:** set it in the menu, or let the
controller on RS485 set it ([function 0x02](rs485-modbus.md#setting-the-clock-function-0x02)).

## Changes to the power stage

How fast the backup output takes over after a power cut, how much power the inverter delivers,
how it reacts to the grid: all of this is in the DSPs' firmware. The Community Edition reads that
firmware to understand it ([what the DSPs do](../firmware/docs/dsp.md)), but does not change it.
A mistake there could damage the inverter, and there is no way to test it safely.

So the Community Edition cannot add features that need new behaviour of the power electronics,
such as Victron's PowerAssist (the battery helping a weak generator or grid connection) or
frequency shifting (slowing down solar inverters on the backup output in off-grid operation).

## Rules of the DSPs

The DSPs have rules of their own that the controller cannot switch off, for example:

- At an SOC of 100 % they refuse to charge, and charge again only below 96 %.
- In backup (EPS) operation they stop discharging at the discharge depth set for off-grid use.

**Instead:** the Community Edition works through what it sends the DSPs. The charge and discharge
current limits are how Soft charge, the Cell Volt protections and Pause work; the SOC it sends is
how a low cell stops backup operation.

## A check of the battery cables

A loose or corroded battery cable shows as a difference between the voltage at the battery and
the voltage at the inverter, growing with the current. Some inverters compare the two and warn.

The ME3000SP cannot: with a Pylontech battery, the battery voltage the inverter shows, logs and
reports over RS485 is the battery's own value. The controller passes it to the DSPs and they hand
it back. The DSPs measure the voltage themselves but never send their measurement to the
controller.

**Instead:** check the torque of the cable lugs, the fuse holder and the breaker now and then, and
feel for warm connections after a long charge at high current.

## Telling why an update failed

A firmware update is installed by Sofar's boot loader after a restart. It is Sofar's code, it
cannot be replaced, and it shows nothing on the screen ([bootloader.md](bootloader.md)). These
outcomes are possible when something is wrong:

- The update menu found no ARM file: it says "Update ARM Fail!" (from CE 1.8 a warning comes first), nothing is erased, and the old
  version starts again.
- The boot loader finds no usable file. Boot loader v1 (most older boards) has already erased the old version by then,
  so the screen most likely stays blank; it tries again at every start. v2 starts the
  old version again.
- The boot loader stops in the middle of the file (a card it cannot read): the old version is
  erased on both, and it tries again at every start.

**Instead:** after a blank screen follow [The inverter looks dead after an
update](unbricking.md); after every update look at *Community Extras → System Information* and compare the
version and build date ([how](flashing.md#from-one-community-edition-to-the-next), and
[if the old version is still there](flashing.md#if-the-old-version-is-still-there)).

## Balancing, calibrating, reading every cell

The battery's own management system measures the cells, balances them and calculates the SOC. The
inverter can only make room for it: Soft charge brings the charge in slowly at the top and holds
it there, which gives the balancing time to work
([Soft charge](pylontech-charging.md#soft-charge-the-top-of-a-charge-by-the-highest-cell)).

Over CAN a Pylontech battery sends the lowest and highest cell voltage and temperature, with where
they are, not every cell. **Instead:** Pylontech's console port and its tools show every cell.

## Other batteries and voltages

The battery protocols the inverter understands are those in Sofar's firmware (Pylontech and the
other types of the battery menu), and the hardware is built for 48 V batteries. The Community
Edition does not add protocols: a new one could not be tested without the battery, and a mistake
in battery limits is a safety matter. The Community Edition's extra battery features (cell
protections, Soft charge, Stack Details, Per-Module Details) are for Pylontech batteries.

## Not known yet

These may turn out to be possible; they are not tried yet.

| Question | What is known |
|---|---|
| End a charge by voltage, as Victron does | Victron charges to a voltage limit and the current falls by itself near it. The DSPs seem to have the control needed (from reading their firmware), but it has never been tried on an inverter. Soft charge therefore works through the charge current, which is proven |
| Update the firmware through the Wi-Fi module | Sofar's firmware has a second update path: a file sent over the module's serial port (XMODEM), started by a Modbus command ([details](wifi-interface.md#firmware-update-through-the-module)). The boot loader of the newer board takes such a file, that of the older one does not ([bootloader.md](bootloader.md)). It is probably how remote updates through the module work. The Community Edition keeps it unchanged but has never tested it. Use the SD card |
