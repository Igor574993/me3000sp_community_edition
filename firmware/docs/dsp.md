# The two DSPs: what they do with what the controller sends

The Community Edition replaces only the controller's firmware (`ARM.bin`). The two DSPs keep
Sofar's firmware (`DSPM.bin`, `DSPS.bin`), and they decide what the power stage really does. This
page records what was read from Sofar's DSP firmware, so that work on the controller does not
have to guess. The package ships V3.64. The reading was done on V3.60; V3.64 differs from it only in
the master DSP (DSPS only in its version text): with *Meter Control* on, self-use is regulated on
the meter's power that the controller sends (DSP RAM 0x8864) instead of the DSP's own current
sensors (0x8862; read at 3E8B37 and 3E8E4C), and on entering Charge or Discharge it clears bit 0
of 0x8FBA, a status bit the controller does not use. The internal link (frame layouts, RAM addresses) is the
same.

**How sure is this.** Everything here was read from a disassembly made with Ghidra and a community
processor module, not with Texas Instruments' tools, and most of it was not tested on an inverter.
Where a measurement exists it is said so. Times given in "passes" are counts of the DSPs' main loop,
20 ms each (see [Timing](#timing)). Addresses are word addresses in the V3.60 images (V3.64 moves code by up to 7 words, data not) and are given so
that the next reader can find the place again.

The disassembly itself is not in this repository: it is Sofar's code. The next section says how to
make it.

## Making the disassembly yourself

1. Take `DSPM.bin` and `DSPS.bin` from `reference/firmware_V364` or `firmware_V360` (folder `ES3000firmware`).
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

## Timing

Both DSPs run a small real-time kernel (TI's DSP/BIOS by the look of its objects).

- The system tick comes from CPU timer 2 with a period of 60000 clock cycles. The PLL is set to
  x6 / 2; with a 20 MHz crystal that is a 60 MHz clock and a **1 ms tick**. The crystal is not
  visible in the code: the 1 ms is the value the numbers fit, and it agrees with the measurement
  below.
- DSPM: a periodic function runs every 2 ticks and releases the main loop on every tenth run. So
  **one pass of DSPM's main loop is 20 ms**. Each pass does one SPI exchange with DSPS and then
  the slow logic (refusal rules, direction, state machine).
- DSPS: its main loop waits for the end of that SPI exchange, so it also runs **every 20 ms**. A
  second periodic function runs every 500 ms (supervision of the link to the controller).
- The fast protections run in an interrupt at the sampling rate, which was not worked out.

With that: 250 passes = 5 s, 2500 passes = 50 s, 20 passes = 0.4 s, and the 45001 passes between
two saves of the energy counters = 15 minutes.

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
| 0x40 | copies the default parameter tables of the set country from its flash into tables 0x30..0x38 ([values](dsp_country_tables.md)) |
| 0x50 | clears the eight "today" energy counters |
| 0x06 / 0x60 + id 0x30..0x3B | writes / reads a parameter table (below) |
| 0x70 | answers with four version bytes and the text `V360` |
| 0x80 | sets word 2 of table 0x34, the remote switch: 0x55 run, 0x66 stop |
| 0x81 | sets word 1 of table 0x34, the active power limit in percent |
| 0x84 | sets word 0 of table 0x36, the reactive power mode bits (`ILink_SetReactiveMode`). As read, it saves the word to the EEPROM place of word 2, so it would not survive a DSP restart |
| 0x83 | sets word 2 of table 0x36, the reactive power set-point (`ILink_SetReactivePower`) |
| 0x82 | sets word 1 of table 0x36: the power factor in percent, signed, default 100 |
| 0xB2 + sub-command | writes values straight into DSPS's variables: 0 the power commands, offset and flags of the exchange, 1 the CT direction, 2 the peak shaving thresholds, 3 the anti-reflux limit (two words), 4 the PCC limitation (flags, limits, times), 6 capacity and over-voltage protection of the battery parameters (Task09, with every change; after every 0x351 frame) |
| 0xB6 | not followed |
| 0x90 | software update of a DSP |

## What happens to each value of the once-a-second frame

Source: `src/app/ilink_exchange.c`. The frame carries a fixed part and one of three alternating
sets.

| Controller sends | Use in the DSPs |
|---|---|
| Battery voltage, current and temperature from the BMS | passed on to DSPM. The voltage is what the refusal rules below work with while the BMS talks (`0x3EA0D4`); current and temperature are stored and never read |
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
| Two percentages from the logic interface (`g_logicIfImportPct`, `g_logicIfExportPct`) | power caps in percent of the rated power, approached in steps. The first caps the charge power (traced); the second is the same kind of cap, taken to be for discharging |
| EPS mode, EPS changeover time, CT calibration, meter power, logic interface state | passed on (not followed in detail) |
| Day of the month (frame byte 4) | a day other than the stored one clears the energy counters |

The DSPs never get cell voltages. Of what a battery reports, they use the SOC, the two current
limits, the two voltage limits and, for the refusal rules while the BMS talks, the battery voltage; for everything else about voltage and
current they use their own measurements.

## Parameter tables

Read and written with commands 0x60 / 0x06 and an id; Modbus registers 0x1000.. map to them
(`src/app/modbus_fn04.c`). DSPS keeps them in its EEPROM and passes them on to DSPM.

| Id | Words | Content |
|---|---|---|
| 0x30 | 12 | connection: waiting times, voltage and frequency window |
| 0x31 | 10 | voltage protection: four stages with times, and the 10-minute level |
| 0x32 | 9 | frequency protection: four stages with times |
| 0x33 | 6 | not decoded |
| 0x34 | 12 | word 0 enable bits (bit 0 power limit, bit 1 remote switch), word 1 active power limit in percent, word 2 remote switch (0x55 / 0x66); the rest not decoded |
| 0x35 | 16 | over-frequency derating (word 1 start frequency, word 2 slope); the rest not decoded |
| 0x36 | 25 | reactive power: word 0 mode bits, word 2 set-point, word 1 power factor (percent, signed); the rest not decoded |
| 0x37 | 27 | not decoded |
| 0x38 | 4 | insulation (`Insulation.txt` on the SD card); the words not decoded |
| 0x39, 0x3A | | no country defaults; 0x39's first word is the controller's `g_dspParam39` |
| 0x3B | 19 | battery parameters (next section) |

The defaults of 0x30..0x32 for all 130 country codes: [dsp_country_tables.md](dsp_country_tables.md).

## Battery parameter table (parameter 0x3B)

Written by `BatSet_SendToDsp` and `CE_LowBat_SaveDepths`, read by `BatParams_FromDsp`. DSPS stores it and passes it to DSPM.

Command 0x60 reads DSPS's copy in RAM, and in that copy the capacity and the over-voltage protection are live: 0xB2 / 6 changes them
without storing them (`0x3ED81C`); only 0x06 stores the block. In the listing the PCC frame (0xB2 / 4) runs on into the same code and
leaves its flags byte (capacity) and trip counters (over-voltage protection, normally 0) in the two words until the next 0xB2 / 6; not
measured on an inverter. *Low Battery Limits* writes back the block it has read. When the over-voltage protection in it is
outside 47.0 .. 59.3 V, or below Max Charge(V) and not the value in use, it writes the values in use for both words, or a PYLON's
defaults when there are none (`CE_LowBat_NoGarbage`).

| Value | Use in DSPM |
|---|---|
| Over-voltage protection | limited to 50.0 .. 59.2 V (default 57.5 V); threshold of "charging refused" |
| Low-voltage protection | limited to 42.0 .. 52.0 V |
| Discharge depth **off-grid** | threshold of "discharging refused", in every mode (default 50) |
| Discharge depth on-grid | stored, never read. The controller enforces this one |
| Empty voltage, full voltage | SOC estimate for batteries without a BMS |

## When the DSPs refuse to charge or to discharge

Alert register 0x22B, bits 6 and 7, set by DSPM at `0x3E909D`. V = the battery's own voltage as the
controller sends it while the BMS talks, else the one the DSP measures. The delays are longer or shorter for battery type codes of 0x80 and above; the figures below
are for the BMS types.

| | Set after 5 s (250 passes; bit 7: 50 s, 2500 passes) of | Cleared after 0.4 s (20 passes) of |
|---|---|---|
| Bit 6, charging refused | V at or above the over-voltage protection, **or SOC = 100**, or the charge limit is 0 A while charging is asked | V more than 1.5 V under the over-voltage protection **and SOC below 96** and charge limit above 0 A |
| Bit 7, discharging refused | V at or below the min discharge voltage, or SOC + off-grid depth below 101, or the discharge limit is 0 A while discharging is asked; not while fault ID52 is set (3E911E: the count is reset) | V more than 1.5 V above the min discharge voltage and SOC + off-grid depth above 102 and discharge limit above 0 A |

Measured on an inverter: bit 6 came within 10 seconds after a charge limit of 0 A (the log had a
line every 5 seconds, and the limit reaches the DSPs in every third frame).

Consequences:

- After a charge that reached 100 % the inverter does not charge again until the battery reports
  95 % or less. Nothing in the controller can shorten that except sending a different SOC.
- A refused direction clears the direction bit (4 or 5), and without a direction bit DSPM leaves
  Charge or Discharge for Standby. That is why a limit of 0 A ends in Standby with a relay click
  and not in "Charge at 0 W".

## The smallest charge current

The charge current set-point is built at `0x3E8D7A` and used at `0x3E8B37`:

1. the smaller of the (scaled) charge current limit and the charge power cap divided by the battery
   voltage;
2. in the Charge state, **not less than a floor**. The floor has a fixed part and a part that grows
   with 6.5 times the battery voltage minus a second voltage (taken to be the DC bus) minus 10 V,
   limited to ten times the fixed part. In the units of the set-point the fixed part is what a
   current limit of 0.65 A gives, the largest floor what 6.5 A gives.

This is why small limits are not followed. Measured on an inverter: every limit from 0.2 A to 2 A
gave the same 0.3 A at the battery, and 5 A gave 5 A. Where the floor sits in normal operation,
and how the set-point relates to the current at the battery at such small values, was not
established; the measurement says the floor acts on limits of 2 A and below.

In Auto mode the direction comes from the same place (`0x3E8E4C`): the DSP adds up the difference
between the grid power and the power offset and changes between Charge, Standby and Discharge when
the sum passes a threshold; differences under 50 W are ignored in Standby.

## The other bits of register 0x22B

The register is the low byte of DSPM's alert word, plus bit 8 from DSPS.

| Bit | Sofar's name | What sets it in V3.60 |
|---|---|---|
| 0 | ID81 OverTempAlarmLoadShedding | a temperature is above its derating threshold; the power limit is lowered in proportion, not below a quarter of the rated power |
| 1 | ID82 OverFreqAlarmLoadShedding | the grid frequency is above the country's derating start; the power is lowered in proportion |
| 2 | ID83 derated by remote control | not set anywhere in DSPM V3.60 |
| 3 | ID84 shut down by remote control | the remote switch (table 0x34 word 2, link command 0x80, Modbus register 0x1042) is 0x66 while bit 1 of word 0 is set |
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

### The EPS state (DSPM, state 5)

Read from the disassembly; the stop by the refusal was then seen on an inverter (51 s; then GridUVP / GridUFP, because the Community Edition reports EPS disabled after the stop).

- "EPS wanted" is a flag of DSPM: set when the grid voltage is under 150.0 V for 50 passes and the
  EPS byte from the controller is 0x55; cleared when the grid voltage is back for 250 passes, and
  at once when the EPS byte is 0xAA.
- The EPS state handler (3EBABF; dispatch at 3EBFB7) first looks for faults: states 8, 7, then any bit in
  the fault words (DSPM's own and DSPS's, 3EBE4B) -> state Fault, all PWM outputs off (3ED1AE). So the
  controller's "battery does not answer" (ID52, taken by DSPS from the controller's fault byte in every
  frame, 3ED21C) stops a running EPS. From Fault, when no fault is left, DSPM goes to Standby and waits the
  country's reconnect time.
- The state Check discharge enters EPS. The EPS state leaves to Standby, without a fault, when
  "EPS wanted" is clear or when alert bit 7 ("discharging refused") is set.
- Alert bit 7 is set after 2501 passes of 20 ms (50 s) unless the battery voltage is over the min
  discharge voltage and SOC + off-grid depth is 101 or more; it is cleared after 21 passes with
  the voltage 1.5 V higher, SOC + depth over 102 and a discharge limit above 0.
- The SOC the controller sends is used for this rule (and for "SOC is 100" / "under 96" in the
  same function) and nothing else; DSPS only stores it and gives it back as register 0x210.
  There is no forced charge and no fault that depends on the SOC in the DSPs.
- The Community Edition uses this to stop EPS for a low cell: SOC 0 to the DSPs while the block
  is on (`CE_SocForDsp`), see [pylontech-battery-protections-details.md](../../docs/pylontech-battery-protections-details.md).
- Without grid and with EPS disabled an inverter shows Fault with GridUVP / GridUFP until the
  grid is back (seen, not read).

## Fault bits (registers 0x201..0x205)

ID n is bit (n - 1) mod 16 of word (n - 1) / 16. DSPM sets its own bits and DSPS its own; both sets
appear in the registers. Every place where V3.60 sets a bit was listed, and the bits found are
exactly the ones Sofar's list names, plus ID6, ID7, ID34 and ID35, which have no name there.
"Samples" are runs of the fast interrupt, "passes" the 20 ms loop where the routine is part of
it; for routines whose caller was not followed only the count is given.

| ID | Sofar's name | Set when (V3.60) |
|---|---|---|
| 1 | GridOVP | fast: the momentary grid voltage is beyond +-430.0 V for 3 samples, or beyond +-390.0 V for 100 samples. Slow: the stages of parameter table 0x31 ([per country](dsp_country_tables.md)) |
| 2, 3, 4 | GridUVP, GridOFP, GridUFP | the stages of tables 0x31 and 0x32 |
| 5 | BatOVP | battery voltage above 60.0 V for 5 samples |
| 25 | LLCBusOVP | bus voltage above 440.0 V for 5 samples |
| 26, 66 | SwBusOVP, unrecoverBusOVP | a second bus voltage above its limit (a variable); the fourth time gives the unrecoverable ID66 |
| 27, 67 | BatOCP, EPS unrecoverBatOCP | battery current above its trip level for 5 counts: while the BMS talks the level follows the discharge current limit, else it is fixed (7351 in the DSP's units). Cleared after 250 counts under 480. The fifth time gives ID67 |
| 28 | DciOCP | DC part of the grid current above the limit of a parameter table for the time given there |
| 29, 70 | SwOCPInstant, unrecoverOCPInstant | momentary current beyond its limit for 3 samples; the fifth time gives ID70 |
| 30 | BuckOCP | momentary current of the battery stage beyond 1450 (DSP units) for 5 samples |
| 31 | AcRmsOCP | grid current (RMS) more than 200 units above its limit for 10 counts; cleared after 250 counts under the limit |
| 49, 50, 51 | ConsistentFault_VGrid / FGrid / DCI | set by DSPS: its own measurement and DSPM's disagree |
| 52 | BatCommunicationFlag | the controller reports that the battery does not talk (its fault bit in the once-a-second frame) |
| 53 | SpiCommLose | DSPS: no SPI exchange with DSPM for 3000 counts |
| 54 | SciCommLose | DSPS: no frame from the controller for 60 s (120 runs of the 500 ms function), once the link had worked. Cleared about 6 s after frames return |
| 57 | OverTempFault_BAT | the temperature DSPM gets as "battery" is 45 C or more, or -15 C or less, for more than 10 counts; cleared after 600 counts inside the range |
| 58 | OverTempFault_HeatSink | above 85 C for 25 counts; cleared after 250 counts under 77 C |
| 59 | OverTempFault_Env | above 80 C for 25 counts; cleared after 250 counts under 73 C |
| 75 | unrecoverEEPROM_W | DSPS: a write to its EEPROM failed (every parameter and settings write checks this) |
| 76 | unrecoverEEPROM_R | DSPS: a read from its EEPROM failed |
| 55, 77 | RecoverRelayFail, unrecoverRelayFail | DSPS: relay check failed; conditions not followed |
| 9..12, 15, 17..19, 21, 22, 65 | hardware faults | set from hardware flags and AD checks; conditions not followed |

Any bit puts DSPM in state Fault (above). The controller logs each new bit as an event.

## Energy counters

Registers 0x218..0x21B and the handshake carry the same eight 32-bit "today" counters, kept by
DSPS (order: battery discharge, battery charge, bought, sold, generation, load, two unused).

- They are written to DSPS's EEPROM only every 45001 passes of its main loop (15 minutes) and on an internal low-voltage condition.
- **The hello command reloads them from the EEPROM.** A controller restart therefore takes them
  back by up to one save period. No command forces a save.
- A frame whose day byte differs from the stored day clears them, command 0x50 too.

The controller keeps its own running values because of this: `CE_Energy_Take` in
`gcc/port/ce_menu.c`.

## Not found

- Why a charge limit under about 0.2 A ended in Standby in the measurement. By the code only a
  limit that is 0 after the scaling (0.01 A) counts as 0 A.
- The rate of the fast protection interrupt, and the crystal frequency (taken as 20 MHz).
- Command 0xB6, and the tables marked "not decoded" above.

The emulator's DSP stub (`emulator/emu/dsp.py`) follows this page for the energy counters, the two
refusal rules, the direction bits and the scaling of the current limits.
