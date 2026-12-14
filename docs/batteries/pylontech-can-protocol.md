# Pylontech on CAN: what the battery firmware does

For developers. What a Pylontech US5000 battery sends and accepts on its CAN port, how it
decides its charge and discharge limits, and when it raises alarms and protections. It is read
from Pylontech's own BMS firmware, not from bus logs. Bus logs and the user-level side are in
[../pylontech-can.md](../pylontech-can.md); what the Community Edition does with the values is in
[../pylontech-battery-protections-details.md](../pylontech-battery-protections-details.md).

**Firmware analysed:** US5000 "E3" board, Main Soft B69.26.0.0, Soft V2.3 (2025-07-07). This is
the firmware of the stack the Community Edition was tested with. An older image for the classic
board (V1.4, 2023) was used for comparison; differences are noted where they matter.

**Getting the firmware:** this project does not distribute it. Pylontech gives updates to
installers together with its update tool, and copies get posted on user forums. The images are
plain STM32F105/107 flash images (load address 0x08003800, after the bootloader). Disassembling
them needs no special tools (Ghidra works).

Everything here is what the code does. Where a value can be changed on the battery's service
console, it is the factory default. Where something is not certain, the text says so.

**Pylontech's own document**, "PYLON low voltage Protocol CAN Bus", version 2.0, revision 2.0.1 of
2021-04-02 (15 pages, posted by users in the Victron community; not distributed here), describes
most of the frames below. The firmware agrees with it, with the differences noted where they
occur. It does not describe 0x37A..0x37F, the SMA set, the console settings, or how the limits
are calculated.

## Contents

- [The inverter decides the frame set (0x305 and 0x307)](#the-inverter-decides-the-frame-set-0x305-and-0x307)
- [The frames](#the-frames)
- [Status bits: 0x359 and 0x35A](#status-bits-0x359-and-0x35a)
- [Other CAN IDs the battery accepts](#other-can-ids-the-battery-accepts)
- [How the limits in 0x351 are computed](#how-the-limits-in-0x351-are-computed)
- [Protections and alarms](#protections-and-alarms)
- [What this means for an inverter](#what-this-means-for-an-inverter)

## The inverter decides the frame set (0x305 and 0x307)

The battery always sends its basic frames. The extended ones (cell voltages, locations,
0x35A and more) depend on what the inverter sends:

| The battery received | Sets |
|---|---|
| `0x305` with **8 zero bytes** | "inverter present" |
| `0x307` with 8 zero bytes, or `12 34 56 78 56 49 43 00` ("VIC") | "Victron" |
| `0x307` with `47 49 4E 4C 4F 4E 47 00` ("GINLONG") | "Ginlong" |

- "inverter present" + "Victron" turns the extended frames on.
- "inverter present" + "Ginlong" adds three Ginlong (Solis) frames.
- All three together give both.
- **A 0x305 with anything other than 8 zero bytes does not count.** Without a zero 0x305, a
  0x307 has no effect.
- The flags are **never cleared** while the battery runs. Once the extended frames are on, they
  stay on until the battery restarts, whatever the inverter sends later. After a restart they
  come back only when the conditions are met again.
- A service-console setting can also turn the extended set on permanently (and another one adds
  frame [0x350](#0x350-service-setting)), independent of the inverter.
- A third console setting switches to a different, SMA-style frame set
  ([below](#the-sma-frame-set-service-setting)). Factory default: the Pylon set described here.

The same rule is in the V1.4 firmware (there without the Ginlong part).

> **The Community Edition and this rule:** CE 1.6 can put values into 0x305 (*CAN 0x305
> Values*). By the code above, a battery that restarts while that option is on stops sending its
> extended frames. Since the release after 1.6 the inverter sends five zero frames 0x305 once
> when the battery talks for 20 s without cell data. An ME3000SP goes off with its battery, and a
> restart of both kept the cell data on a real inverter (its first 0x305 frames after the start
> are zeros anyway); the case is a BMS restart while the inverter keeps its supply.

## The frames

All values little-endian. IDs are 11-bit. With several battery groups on one bus, each group
adds `group × 0x1000` to every ID (group 0 for a single stack).

### Always sent

Order: 359, 351, 355, 356, 35C, 35E; one burst every 1 to 2 seconds.

| ID | DLC | Content |
|---|---|---|
| 0x359 | 7 | bytes 0-1 protections, 2-3 alarms ([bits](#status-bits-0x359-and-0x35a)); byte 4 number of modules; bytes 5-6 "PN" |
| 0x351 | 8 | charge voltage (0.1 V) = **52.8 V, fixed**; charge current limit (0.1 A); discharge current limit (0.1 A, positive); discharge voltage (0.1 V) = **45.0 V, fixed** |
| 0x355 | 8 | SOC (%); SOH (%); average charge **cycle count** of the modules; **total number of cells** in the stack (105 = 7 modules × 15). V1.4 sends only the first 4 bytes |
| 0x356 | 6 | voltage (0.01 V); current (0.1 A, signed, + = charging); temperature (0.1 °C, the mean of all cell temperatures) |
| 0x35C | 2 | byte 0: bit 7 charge enable, 6 discharge enable, 5 force charge I, 4 force charge II, 3 full charge request; byte 1 = 0 |
| 0x35E | 8 | "PYLON", then the software version (`02 03` = 2.3), 0 |

### Extended set (zero 0x305 + "VIC" 0x307)

| ID | DLC | Content |
|---|---|---|
| 0x35A | 8 | alarms in the SMA / Victron 2-bit layout ([bits](#0x35a)) |
| 0x372 | 8 | modules online (with a MOSFET on); modules **blocking charge** (charge MOSFET off, or offline); modules blocking discharge (discharge MOSFET off, or offline); modules offline (16-bit each). Pylontech's document defines "blocking" as "under protection or limit = 0"; V2.3 counts only modules whose MOSFET is off, so a module that only *asks* for 0 A does not count |
| 0x373 | 8 | lowest cell voltage (mV); highest cell voltage (mV); lowest cell temperature (K); highest cell temperature (K) |
| 0x374 / 0x375 | 8 | where the lowest / highest cell voltage is: text, see below |
| 0x376 / 0x377 | 8 | where the lowest / highest cell temperature is: same format |
| 0x379 | 4 | installed capacity, Ah |
| 0x37A, 0x37C, 0x37E | 8 | up to three modules that have an alarm or protection: that module's 0x35A-style word (bytes 0-3). With none: `AA AA AA 02 00 00 00 00` |
| 0x37B, 0x37D, 0x37F | 8 | the location text of that module. With none: zeros |

**Location text**, for example `30 31 30 35` = "0105": two hex digits for the battery group
(`01` for a single stack), two hex digits for the **module** counted from 1 (master = 01). It
is not a cell number.

### Ginlong set (zero 0x305 + "GINLONG" 0x307)

| ID | Content |
|---|---|
| 0x390 | model text, "US5000E" |
| 0x391 | zeros |
| 0x392 | software version `02 03`, main software `45 1A` (B69.26), zeros |

### 0x350 (service setting)

Sent only when the service-console setting for it is on. DLC 2:

| Byte.bit | Meaning |
|---|---|
| 0.7 | a module has a discharge MOSFET failure |
| 0.6 | a module has a charge MOSFET failure |
| 1.7 | **float charge request**: a module had a cell at 3.630 V or more while its SOC was below 100 % (cleared when that module reaches 100 % with its cells within 40 mV). Pylontech's document: "keep charge the system" |
| 1.6 | the SOC of the modules differs by 25 % or more |

### The SMA frame set (service setting)

Instead of the set above: 0x351 (limits capped at 1200 A), 0x355 (6 bytes: SOC, SOH, 0),
0x356, 0x35A (all 8 bytes, SMA alarms and warnings with their own thresholds, for example high
temperature from 57 °C, low temperature below -7 °C), 0x35E "PYLON" + 3 spaces, 0x35F ("LI",
software version, capacity in Ah). No 0x359, 0x35C or extended frames.

### 29-bit requests

The inverter (or a tool) can ask for more. Any data; the battery looks only at the ID. The
**master answers for every module** from its own table, so the slaves' firmware does not
matter. 29-bit IDs, DLC 8, little-endian; `m` = module (1 = master), `k` = frame:

**`0x4000000`, module details**: 4 frames per module, ID `0x4010000 + m × 0x100 + k` (another
battery group g: `0x4000000 + g × 0x10000 + ...`).

| k | bytes 0-1 | 2-3 | 4-5 | 6-7 |
|---|---|---|---|---|
| 1 | lowest cell, mV | highest cell, mV | current, 0.1 A, signed | voltage, 0.01 V |
| 2 | highest cell temperature | lowest cell temperature | MOSFET temperature | BMS temperature (all 0.1 °C) |
| 3 | 0 | SOC, % | SOH, % | nominal capacity, Ah |
| 4 | status (16 bits, below) | flags (16 bits, below) | error code (32 bits) | |

Status bits (Pylontech's document; "V2.3" = what this firmware sets):

| Bit | Meaning | | Bit | Meaning |
|---|---|---|---|---|
| 0 | cell or module low voltage (alarm; not set by V2.3) | | 8 | cell or module over voltage (protection) |
| 1 | cell or module high voltage (alarm; not set by V2.3) | | 9 | cell or module under voltage (protection) |
| 2 | cell low temperature (alarm) | | 10 | cell over temperature (protection) |
| 3 | cell high temperature (alarm) | | 11 | cell under temperature (protection) |
| 4 | charge high current (alarm) | | 12 | charge over current |
| 5 | discharge high current (alarm) | | 13 | discharge over current, short circuit |
| 6 | reserved | | 14 | lock: charge or discharge forbidden |
| 7 | see the error code | | 15 | reserved |

Flag bits: 13 discharge MOSFET on, 14 charge MOSFET on, 15 **this module is offline** (no
communication with the master); 0..3 reserved in the document (force charge, full charge,
balance charge, cell voltage difference), not set by V2.3. The error code carries the module's
protection and fault bits (V2.3: 18 bits).

**`0x5000000`, serial numbers**: 5 frames per module: k 1-2 the serial number (barcode, 16
characters), k 3-4 reserved (FF), k 5 bytes 0-1 the **master's** firmware version (`02 03` =
2.3) and bytes 4-5 its internal version (`45 1A` = 69.26, the "B69.26" of the main software).

Seven modules answer with 28 (35) frames. Pylontech's document: send these requests at most once
every 2 seconds; "for debug, trouble shooting, after sale service"; a field the product does not
support reads FF. No inverter is known to send them; the Community Edition does, while its screen
[Per-Module Details](../pylontech-can.md#per-module-details) is open, or when a Modbus client asks
([registers 0x1300..](../rs485-modbus.md#pylontech-modules-per-module-data)).

**What real batteries answer** (logged with a research build, one request a minute, December
2026):

- A single US2000C does not answer either request. Its firmware is older; nothing else changes.
- A mixed stack of seven (two US5000, the master with V2.3, one US3000, four US2000) answers both,
  overnight and in daytime use, about 18 hours: 1159 of 1161 requests answered, 11 replies
  (under 1 %) with some frames missing. The inverter ran normally throughout.
- Every module is in the reply, also the older ones: the master sends what it knows of each.
  - Cell voltages, current, voltage, cell and BMS temperatures, SOC and nominal capacity:
    real values for every module. The capacities as the modules report them (100, 74, 4 × 50
    and 100 Ah for the second US5000) add up to the 474 Ah of 0x379.
  - SOH: only the master's own (99 %); 0 for the other six, the second US5000 too.
  - MOSFET temperature: -100.0 °C for the four US2000, which have no such sensor.
  - Status, error code: 0; flags `6000` (both MOSFETs on, online) all the time; no alarm or
    protection happened.
  - The per-module current shows how the stack shares it: a 100 Ah module carried up to 22 A,
    the 50 Ah ones 3 to 8 A. One 50 Ah module stood out: least current (3.4 A), the widest cell
    spread (79 mV, the others 17-62 mV), the lowest cell (3.234 V) and an SOC a few % above the
    rest, the signs of a weaker module. Nothing else on the bus shows this.
- `0x5000000`: all seven serial numbers; the version is the master's (2.3, internal 69.26) in
  every module's frame.
- Not in either reply: single cell voltages, cycles per module (0x355 has the average), each
  module's own firmware version, per-module limits.

## Status bits: 0x359 and 0x35A

Each module tracks one **state** for voltage, one for temperature, and one for current. The
voltage states are: over voltage (protection), high voltage (alarm), normal, low voltage
(alarm), under voltage (protection), sleep. Temperature and current have the same shape. The
master ORs the modules together, so a bit in 0x359 / 0x35A means "at least one module".

### 0x359

| Byte.bit | Meaning | Set when a module is in |
|---|---|---|
| 0.1 | over voltage | cell or pack over voltage (protection) |
| 0.2 | under voltage | cell or pack under voltage (protection) |
| 0.3 | over temperature | over temperature (protection) |
| 0.4 | under temperature | under temperature (protection) |
| 0.7 | discharge over current | discharge OC, OC2 or short circuit |
| 1.0 | charge over current | charge OC or OC2 |
| 1.3 | system error | a module fault (MOSFET, internal) |
| 2.3 | high temperature | high temperature (alarm) |
| 2.4 | low temperature | low temperature (alarm) |
| 2.7 | discharge high current | discharge current alarm |
| 3.0 | charge high current | charge current alarm |
| 3.3 | internal communication fail | the master lost a module |

In V2.3 the **high and low voltage alarm bits (2.1, 2.2) are never set**; only the
protections are. V1.4 still set them.

### 0x35A

2-bit fields, `10` = OK, `01` = active. Only bytes 0-3 are used; bytes 4-7 (the "warning"
half of the layout) are always 0.

| Byte.bits | Field | Source |
|---|---|---|
| 0.0-1 | general alarm | always OK |
| 0.2-3 | battery high voltage | over voltage protection |
| 0.4-5 | battery low voltage | under voltage protection |
| 0.6-7 | high temperature | over temperature protection |
| 1.0-1 | low temperature | under temperature protection |
| 1.2-3, 1.4-5 | charge temperature high / low | always OK |
| 1.6-7 | discharge high current | discharge OC, OC2 or short circuit |
| 2.0-1 | charge high current | charge OC or OC2 |
| 2.2-3 | contactor | MOSFET failure (see below) |
| 2.4-5 | short circuit | short circuit |
| 2.6-7 | BMS internal | internal faults |
| 3.0-1 | cell imbalance | always OK |

So 0x35A carries the same events as the protection half of 0x359, never the alarms.
`AA AA AA 02` = everything OK.

## Other CAN IDs the battery accepts

Everything else is ignored. The inverter port is the second CAN controller; the first one links
the modules of a stack (those frames never reach the inverter bus). Both run at **500 kbit/s**.

| ID | What the battery does |
|---|---|
| 0x305, 0x307 (11-bit) | see above |
| 0x4000000, 0x5000000 | the requests above |
| 0x4710 .. 0x4750 | link between battery groups (several stacks on one bus) |
| **0x1001** | **shutdown watchdog**. Each 0x1001 restarts a countdown. When it runs out (probably about 5 minutes after the last 0x1001; the exact period was not measured), the whole stack shuts down. Once sent, it has to keep coming |
| **0x4610 .. 0x46D0** | **firmware update over CAN** (start, data blocks with CRC, check, finish and pass on to the other modules, status) |
| **0x4800** | **shuts the whole stack down**. The data is not checked. The master tells every module to power off, then powers off itself (unless external power is present: "Cannot shut down") |
| 0x20 followed by 0x60 (11-bit) | switches the battery to the [SMA frame set](#the-sma-frame-set-service-setting) until it restarts (not stored); from then on it ignores 0x305, 0x307 and the other IDs above |

An inverter must never send the update IDs, 0x4800, 0x1001, or 0x20 + 0x60. The 29-bit IDs are shown
without the group offset.

## How the limits in 0x351 are computed

### Each module

Every module computes its own charge current limit (CCL) and discharge current limit (DCL) on
every pass. It uses rule tables in flash. Every rule that applies proposes a step, and the
**lowest step wins**. The steps are a share of the module's capacity:
0, 2, 4, 5, 6, 8, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100 % of C. For a US5000 (100 Ah)
that is the current in amps.

The rules:

1. **Cell voltage** (each cell, with hysteresis):

   | Rule | On at | Off at | Charge | Discharge |
   |---|---|---|---|---|
   | low | <= 2.800 V | >= 2.900 V | 10 A | **0** |
   | low | <= 2.900 V | >= 3.000 V | 100 A | **0** |
   | high | >= 3.450 V | <= 3.300 V | 20 A | 100 A |
   | high | >= 3.480 V | <= 3.380 V | 10 A | 100 A |
   | high | >= 3.500 V | <= 3.380 V | 5 A | 100 A |
   | high | >= 3.550 V | <= 3.450 V | **0** | 100 A |

2. **Cell temperature, charging**: one table per SOC band. The value in brackets is the floor
   that the SOH reduction (rule 4) cannot go below.

   | Cell temperature | SOC < 30 % | 30-39 % | 40-49 % | 50-59 % | 60-69 % | 70-79 % | 80-89 % | 90-100 % |
   |---|---|---|---|---|---|---|---|---|
   | below -9 °C | **0** | **0** | **0** | **0** | **0** | **0** | **0** | **0** |
   | -9..0 °C | 2 A | 2 A | 2 A | **0** | **0** | **0** | **0** | **0** |
   | 0..2 °C | 4 A | 4 A | 4 A | 4 A | 4 A | 4 A | 4 A | 4 A |
   | 2..4 °C | 20 A | 10 A | 10 A | 10 A | 10 A | 10 A | 4 A | 4 A |
   | 4..6 °C | 20 A | 20 A | 20 A | 20 A | 10 A | 10 A | 10 A | 4 A |
   | 6..8 °C | 40 A (30) | 40 A (30) | 30 A (20) | 30 A (20) | 20 A (10) | 20 A (10) | 10 A | 4 A |
   | 8..10 °C | 50 A (30) | 40 A (30) | 30 A (20) | 30 A (20) | 20 A (10) | 20 A (10) | 10 A | 10 A |
   | 10..11 °C | 60 A (40) | 50 A (30) | 40 A (30) | 40 A (30) | 40 A (30) | 20 A (10) | 10 A | 10 A |
   | 11..13 °C | 60 A (40) | 50 A (30) | 50 A (30) | 50 A (30) | 50 A (30) | 30 A (10) | 20 A (10) | 10 A |
   | 13..15 °C | 70 A (50) | 60 A (40) | 50 A (40) | 50 A (40) | 50 A (40) | 30 A (20) | 20 A (10) | 10 A |
   | 15..17 °C | 80 A (50) | 70 A (50) | 60 A (40) | 60 A (40) | 60 A (40) | 40 A (20) | 20 A (10) | 10 A |
   | 17..19 °C | 100 A (70) | 100 A (70) | 90 A (60) | 90 A (60) | 90 A (60) | 60 A (30) | 40 A (20) | 20 A |
   | 19..20 °C | 100 A (90) | 100 A (90) | 100 A (80) | 100 A (80) | 100 A (80) | 70 A (40) | 50 A (30) | 20 A |
   | 20..38 °C | 100 A (80) | 100 A (80) | 100 A (80) | 100 A (80) | 100 A (80) | 70 A (50) | 50 A (40) | 20 A |
   | 38..45 °C | 100 A (70) | 100 A (70) | 100 A (70) | 100 A (70) | 90 A (60) | 80 A (50) | 60 A (40) | 20 A |
   | 45..46 °C | 80 A (60) | 80 A (60) | 80 A (60) | 80 A (60) | 80 A (60) | 80 A (60) | 60 A (40) | 20 A |
   | 46..51 °C | 50 A | 50 A | 50 A | 50 A | 50 A | 50 A | 40 A | 20 A |
   | 51..53 °C | 40 A | 40 A | 40 A | 40 A | 40 A | 40 A | 40 A | 20 A |
   | 53..56 °C | 20 A | 20 A | 20 A | 20 A | 20 A | 20 A | 20 A | 20 A |
   | 56 °C and above | **0** | **0** | **0** | **0** | **0** | **0** | **0** | **0** |

   A band includes its lower limit, not its upper one ("0..2 °C" = 0 °C to below 2 °C).

3. **Cell temperature, discharging**:

   | Cell temperature | SOC <= 10 % | SOC > 10 % |
   |---|---|---|
   | below -9 °C | **0** | **0** |
   | -9..0 °C | 5 A | 5 A |
   | 0..4 °C | 10 A | 10 A |
   | 4..6 °C | 30 A | 30 A |
   | 6..8 °C | 50 A | 50 A |
   | 8..10 °C | 70 A | 70 A |
   | 10..11 °C | 80 A | 80 A |
   | 11..13 °C | 80 A | 90 A |
   | 13..45 °C | 80 A | 100 A |
   | 45..46 °C | 80 A | 80 A |
   | 46..51 °C | 50 A | 50 A |
   | 51..53 °C | 20 A | 20 A |
   | 53..56 °C | 10 A | 10 A |
   | 56..60 °C | 5 A | 5 A |
   | 60 °C and above | **0** | **0** |

4. **SOH**: below 90 % SOH, the charge-temperature step drops by one step per 10 % (for
   example 100 A -> 90 A), down to the floor in brackets.
5. **SOC**: below 6 % -> discharge 0. At 100 % with the module's highest cell above 3.379 V
   -> charge 0. Above 89 % -> charge at most 20 % of C (20 A).
6. **Blocks**: any protection in the module -> both 0. While charging, over voltage or
   charge over current -> charge 0. While discharging, under voltage or discharge over current
   -> discharge 0.

### The stack (master)

- **CCL = the smallest positive module CCL × the number of modules with a positive CCL.** One
  module limited to 20 A limits a stack of 7 to 140 A. A module at 0 does not count; the others
  go on, and since all modules share the busbars, the inverter keeps charging the one at 0 too.
  In a mixed stack the smallest module sets the pace: above 89 % SOC a US2000 (50 Ah) is at
  20 % = 10 A, so 7 modules get 70 A. A bus log of a stack of two US5000, one US3000 and four
  US2000 showed exactly these steps: 140, 104 (7 × 14.8 A, the US3000) and 70 A.
- **DCL = the sum of the module DCLs.**
- Both 0 while any module has a MOSFET failure ([below](#module-faults)).
- DCL 0 below 6 % SOC.
- Charge enable (0x35C bit 7) = CCL > 0; discharge enable (bit 6) = DCL > 0.
- Charge voltage 52.8 V (3.52 V × 15 cells) and discharge voltage 45.0 V, **fixed**.
  (V1.4: 53.25 V, and CCL was the plain sum.)
- Force charge (bits 5 and 4): on at SOC < 5 % or stack voltage < 43.5 V; off again at
  SOC > 12 % and voltage > 48.5 V.

## Protections and alarms

### Thresholds (factory defaults, US5000, 15 cells)

| Item | Cell | Pack |
|---|---|---|
| Over voltage, protection / release | 3.650 / 3.380 V | 54.0 / 51.0 V |
| High voltage, alarm / release | 3.600 / 3.380 V | 53.7 / 51.0 V |
| Low voltage, alarm / release | 3.050 / 3.100 V | 46.0 / 47.0 V |
| Under voltage, protection / release | 2.800 / 3.250 V | 43.0 / 49.0 V |
| Sleep | 2.500 V | 38.0 V |
| Over temperature, protection / release | 61 / 55 °C | |
| High temperature, alarm / release | 59 / 55 °C | |
| Low temperature, alarm / release | -5 / 0 °C | |
| Under temperature, protection / release | -10 / -5 °C | |
| MOSFET over temperature / release | | 90 / 80 °C |
| Board high temperature / release | | 60 / 50 °C |

The same temperature limits apply to charging and discharging.

| Current | Value |
|---|---|
| Over current alarm / release (charge and discharge) | 104 / 100 A |
| Over current protection | 105 A for 900 s, released after 60 s |
| Second level (OC2) | 200 A for 0.5 s, released after 60 s |
| Short circuit | 400 A, at once, released after 60 s |

### How they behave

- Voltage: normal -> high voltage (alarm) -> over voltage (protection) on the way up; normal ->
  low voltage -> under voltage -> sleep on the way down. Each step back uses the release value.
- **No time delay for voltage or temperature.** The module checks every 2 seconds (each check
  reads the cells three times; the mean of the last four readings is used), and the state changes
  in the first check past the threshold. Only the current protections have delays (above).
- **The charge switch** (MOSFET) opens in the check that finds any of: cell or pack over voltage
  (3.650 V / 54.0 V), cell or pack over or under temperature, charge over current, a module fault.
  It closes again when none is left. The 3.600 V high-voltage alarm does not open it.
- **The recovery direction releases a protection at once.** While the module charges with more
  than 1 A, under voltage, low voltage and sleep go straight back to normal. While it
  discharges with more than 1 A, over voltage and high voltage go back to normal. An inverter
  that discharges a battery in over voltage protection, or charges one in under voltage
  protection, ends the protection.
- The 0x359 / 0x35A bits follow these states directly. There is no separate "alarm" timer.

### Module faults

Two latched faults stop a module completely and set **both stack limits to 0**. In 0x35A they
show as "contactor":

- **discharge MOSFET failure**: discharge current (more than 1 A) flows although the
  discharge MOSFET is off;
- **charge MOSFET failure**: charge current flows although the charge MOSFET is off, or the
  pack reaches 60 V, or a cell reaches 4.200 V.

Both point to a hardware fault.

## What this means for an inverter

- Send `0x305` with **8 zero bytes**, and `0x307` "VIC" if you want the extended frames. Data in
  0x305 loses them after the next battery restart, until a zero 0x305 comes again.
- Never send 0x4800, 0x1001, the update IDs 0x4610..0x46D0, or 0x20 + 0x60.
- Pylontech's document asks the inverter to record the **protection** flags of 0x359 (bytes 0-1)
  and show them to the user, and only to record the alarm flags (bytes 2-3), which can come and
  go in every cycle. It calls the charge / discharge enable bits of 0x35C "high priority": the
  inverter shall follow them (in V2.3 they are 0 exactly when the limit in 0x351 is 0).
- The battery's own limits already follow cell voltage, temperature, SOC and SOH (tables
  above), and the stack CCL follows the weakest module **that still accepts charge**. A module
  that has reached 0 A is left out, and an inverter that obeys 0x351 keeps charging it with the
  others until its cell reaches 3.650 V and its charge MOSFET opens. Watching the highest cell
  (0x373) and stopping near 3.55 V closes that gap.
- Charging tapers by cell voltage from 3.45 V per cell (20 % of C, 20 A on a US5000) and stops at
  3.55 V. Above 89 % SOC a module takes at most 20 % of C.
- The charge MOSFET opens at 3.650 V and closes again at 3.380 V **or as soon as the module
  discharges with more than 1 A**. It is a last resort, not a way to end a charge.
- 0x372 shows at once when a module blocks charging or discharging, or goes offline.
- 0x37A..0x37F name up to three modules with an alarm and give their alarm bits.
- Firmware versions differ: V1.4 used a higher charge voltage (53.25 V) and summed the module
  CCLs. Treat the tables as "what V2.3 does", not as a Pylontech specification.
