# The two DSPs: what they do with what the controller sends

The Community Edition replaces only the controller's firmware (`ARM.bin`). The two DSPs keep
Sofar's firmware (`DSPM.bin`, `DSPS.bin`), and they decide what the power stage really does. This
page records what was read from Sofar's DSP firmware V3.60, so that work on the controller does
not have to guess.

**How sure is this.** Everything here was read from a disassembly made with Ghidra and a community
processor module, not with Texas Instruments' tools, and most of it was not tested on an inverter.
Where a measurement exists it is said so. Times given in "passes" are counts of the DSP's loop; the
length of one pass is not known. Addresses are word addresses in the V3.60 images and are given so
that the next reader can find the place again.

The disassembly itself is not in this repository: it is Sofar's code. The next section says how to
make it.

## Making the disassembly yourself

1. Take `DSPM.bin` and `DSPS.bin` from Sofar's V3.60 update package (folder `ES3000firmware`).
2. Each file is a raw image of the flash from word address `0x3E8000`. The processor is a Texas
   Instruments C2000 (C28x core) of the Piccolo F2803x family. The 16-bit words are stored high
   byte first: swap the two bytes of every word before loading the file into a tool that expects
   little-endian words.
3. Use [Ghidra](https://github.com/NationalSecurityAgency/ghidra) with the processor module
   [ghidra-tms320c28x](https://github.com/outlandnish/ghidra-tms320c28x) installed as an
   extension. Import as a raw binary, base address `0x3E8000`, language `TMS320C28x:LE:32:default`.
   With the module's `f2812` variant the decompiler did not work here.
4. The first 256 words are 128 interrupt vectors (32 bits each). Start functions at the vector
   targets, analyse, then disassemble the gaps that are left between functions: about half of the
   code is reached only through tables and is not found by the automatic analysis.
5. Most data is addressed through the data page register (`DP`). Follow `DP` to turn an operand
   such as `@0x38` into an address; without that the listing cannot be searched for a variable.

Useful anchors: in DSPS, the frame from the controller is at RAM `0x8D40` and the reply at `0x8DC0`;
the command dispatcher is at `0x3ED05E`. In DSPM, the frame from DSPS is at `0x8F80`.

## Who does what

| | DSPM (master) | DSPS (slave) |
|---|---|---|
| Job | controls the power stage; runs the state machine (register 0x200) | talks to the controller; keeps the settings and the energy counters; second measurement of the grid |
| Serial link | only for its own update (start text `FDSPM`) | to the controller: all commands below (update start text `FDSPS`) |
| EEPROM | none | I2C EEPROM with the parameter tables and the energy counters |
| Between them | SPI. DSPS passes on the controller's values and the parameter tables; DSPM returns state, measurements, faults and alerts | |

The controller never talks to DSPM in normal operation. Everything goes through DSPS.

## Commands of the link (controller to DSPS)

Frame layout and checksum: [architecture.md](architecture.md) and `src/app/ilink_req.c`. Byte 4 of
every frame is the day of the month; see the energy counters below.

| Command | What DSPS does |
|---|---|
| 0x10 hello | reloads the energy counters from its EEPROM, answers with versions and those counters |
| 0x20 exchange | takes the controller's values (table below), answers with the 0x200.. register block |
| 0x50 | clears the eight "today" energy counters |
| 0x06 / 0x60 + id 0x30..0x3B | writes / reads a parameter table (0x3B: the battery parameters) |
| 0x70, 0x80..0x84, 0xB2, 0xB6 | single settings and service values (not followed in detail) |
| 0x90 | software update of a DSP |

## What happens to each value of the once-a-second frame

Source: `src/app/ilink_exchange.c`. The frame carries a fixed part and one of three alternating
sets.

| Controller sends | Use in the DSPs |
|---|---|
| Battery voltage, current and temperature from the BMS | passed on to DSPM, stored there and **never read** |
| SOC | used for the two refusal rules below. For a battery with a BMS this is the only SOC the DSPs have |
| Charge current limit | multiplied by 253/256, then the upper bound of the charge current set-point |
| Discharge current limit | multiplied by 247/256, then the upper bound of the discharge current set-point; also the base of the over-current trip (below) |
| Charge power, discharge power (work mode's command) | capped at the rated power |
| Max charge voltage | limited to 48.0 .. 58.9 V |
| Min discharge voltage | limited to 42.0 .. 52.0 V; discharge is refused below it |
| Power offset | limited to +-10000, then moved by at most 300 per frame |
| Flags: forced charge, discharge blocked, command mode | decide the direction (alert bits 4 and 5 below) |
| Controller fault "battery does not talk" | becomes fault ID52 in DSPS's fault words; any fault puts DSPM in state Fault |
| "BMS talks" flag | DSPM waits for it before its first start (BMS battery types); selects the over-current rule |
| EPS mode, EPS changeover time, CT calibration, meter power, logic interface state | passed on (not followed in detail) |
| Day of the month (frame byte 4) | a day other than the stored one clears the energy counters |

The DSPs never get cell voltages. Of what a battery reports, they use the SOC, the two current
limits and the two voltage limits; for voltage and current they use their own measurements.

## Battery parameter table (parameter 0x3B)

Written by `BatSet_SendToDsp`, read by `BatParams_FromDsp`. DSPS stores it and passes it to DSPM.

| Value | Use in DSPM |
|---|---|
| Over-voltage protection | limited to 50.0 .. 59.2 V (default 57.5 V); threshold of "charging refused" |
| Low-voltage protection | limited to 42.0 .. 52.0 V |
| Discharge depth **off-grid** | threshold of "discharging refused", in every mode (default 50) |
| Discharge depth on-grid | stored, never read. The controller enforces this one |
| Empty voltage, full voltage | SOC estimate for batteries without a BMS |

## When the DSPs refuse to charge or to discharge

Alert register 0x22B, bits 6 and 7, set by DSPM at `0x3E909D`. V = battery voltage measured by the
DSP. The delays are longer or shorter for battery type codes of 0x80 and above; the figures below
are for the BMS types.

| | Set after about 250 passes (bit 7: 2500) of | Cleared after about 20 passes of |
|---|---|---|
| Bit 6, charging refused | V at or above the over-voltage protection, **or SOC = 100**, or the charge limit is 0 A while charging is asked | V more than 1.5 V under the over-voltage protection **and SOC below 96** and charge limit above 0 A |
| Bit 7, discharging refused | V at or below the min discharge voltage, or SOC + off-grid depth below 101, or the discharge limit is 0 A while discharging is asked, or fault ID52 | V more than 1.5 V above the min discharge voltage and SOC + off-grid depth above 102 and discharge limit above 0 A |

Measured on an inverter: bit 6 came about 10 seconds after a charge limit of 0 A.

Consequences:

- After a charge that reached 100 % the inverter does not charge again until the battery reports
  95 % or less. Nothing in the controller can shorten that except sending a different SOC.
- A refused direction clears the direction bit (4 or 5), and without a direction bit DSPM leaves
  Charge or Discharge for Standby. That is why a limit of 0 A ends in Standby with a relay click
  and not in "Charge at 0 W".

## The other bits of register 0x22B

The register is the low byte of DSPM's alert word, plus bit 8 from DSPS.

| Bit | Sofar's name | What sets it in V3.60 |
|---|---|---|
| 0 | ID81 OverTempAlarmLoadShedding | a temperature is above its derating threshold; the power limit is lowered in proportion, not below a quarter of the rated power |
| 1 | ID82 OverFreqAlarmLoadShedding | the grid frequency is above the country's derating start; the power is lowered in proportion |
| 2 | ID83 derated by remote control | not set anywhere in DSPM V3.60 |
| 3 | ID84 shut down by remote control | a stop value in one of the parameter tables while its enable bit is set (taken to be the logic interface; not followed further) |
| 4 | | charging is asked and allowed |
| 5 | | discharging is asked and allowed |
| 6 | | charging refused (above) |
| 7 | ID85 batLowVoltageAlarm | discharging refused (above) |
| 8 | | set by DSPS after a parameter write, cleared after about 180 replies |

The controller's Passive-mode replies carry bits 4..7 as their status bits
(`Sofar_Fn42_PassiveCmd`, `Sofar_Fn49_Heartbeat`).

## States and faults

- Register 0x200 is DSPM's state: 0 Standby, 1 check before charging, 2 Charge, 3 check before
  discharging, 4 Discharge, 5 EPS, 6 Fault, 7 permanent fault. DSPM also has a state 8, whose meaning was not established.
- From Standby DSPM starts only when all parameter tables have arrived, no stop is asked, and
  bit 4 or 5 of the alert word is set. For a BMS battery type it also needs the controller's
  "BMS talks" flag once, before the first start.
- Registers 0x201..0x205 are five fault words. DSPM has its own four and gets DSPS's four; a bit in
  any of them means state Fault. The controller's "battery does not talk" arrives as ID52 this way,
  so a silent battery ends in Fault.
- Battery over-current: while the BMS talks, the trip level follows the discharge current limit
  (the factor was not established: the units of the two values are not known for sure); when it
  does not, a fixed level is used (7351 in the DSP's units, taken to be 73.5 A).

## Energy counters

Registers 0x218..0x21B and the handshake carry the same eight 32-bit "today" counters, kept by
DSPS (order: battery discharge, battery charge, bought, sold, generation, load, two unused).

- They are written to DSPS's EEPROM only every 45001 passes of its main loop (estimated at 15
  minutes) and on an internal low-voltage condition.
- **The hello command reloads them from the EEPROM.** A controller restart therefore takes them
  back by up to one save period. No command forces a save.
- A frame whose day byte differs from the stored day clears them, command 0x50 too.

The controller keeps its own running values because of this: `CE_Energy_Take` in
`gcc/port/ce_menu.c`.

## Not found

- The smallest charge current (0.3 A was measured) and why a limit under about 0.2 A ends in
  Standby. The set-point is built at `0x3E8D7A` (charge) and `0x3E8DD8` (discharge); no floor was
  seen there.
- The length of one loop pass in either DSP.
- The meaning of commands 0x70, 0x80..0x84, 0xB2 and 0xB6 on the DSP side.

The emulator's DSP stub (`emulator/emu/dsp.py`) follows this page for the energy counters, the two
refusal rules, the direction bits and the scaling of the current limits.
