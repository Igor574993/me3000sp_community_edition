# Pylontech batteries on CAN: what they send, 0x307, the CAN Monitor

For developers. What a Pylontech battery sends to the inverter on CAN, what the firmware takes from
it, why the Community Edition sends the frame 0x307, and the CAN Monitor that found it (a build
option, not in the released firmware). The receive code itself is described in
[firmware/docs/battery_types.md](../firmware/docs/battery_types.md), the RS485 path in
[firmware/docs/pylontech.md](../firmware/docs/pylontech.md), what the firmware does with the
values in [pylontech-battery-protections-details.md](pylontech-battery-protections-details.md).

The battery's side, read from Pylontech's own firmware (US5000, V2.3): which frames it sends and
why, every bit, how it calculates its limits, its protections:
[batteries/pylontech-can-protocol.md](batteries/pylontech-can-protocol.md).

## In short

- The inverter sends `0x305` and `0x71F` (8 zero bytes each, 11-bit IDs) once a second; the
  battery answers with a burst of frames every 1 to 2 seconds.
- **Newer Pylontech firmware sends its extended frames (cell voltages and more) only when the
  inverter identifies itself with `0x307`**, as a Victron does. Without them, *Stack Details*
  says "No cell data". Seen on a stack of 7 modules with a US5000C as master (Main Soft
  B69.26.0.0, Soft V2.3, 2025-07-07, all DIP switches up). A single US2000B sends them anyway.
- Since CE 1.3 the Community Edition sends `0x307` `12 34 56 78 56 49 43 00` ("VIC") once a second
  with battery type Pylontech (`src/app/bmscan_poll.c`, `BmsCan_Poll`).
- Since CE 1.3 a `0x35A` never switches battery type Pylontech to General Lithium (see below).
- From CE 1.6 `0x305` can carry the battery's voltage, current, temperature and SOC in SMA's
  Sunny Island layout (*Community Extras -> CAN 0x305 Values*, off by default; see
  [whats-new-1.6.md](whats-new-1.6.md#can-0x305-values-the-batterys-values-on-the-can-bus)).

## The frames

Little-endian 16-bit values; "both" = sent by the US2000B and by the US5000 stack with 0x307.
Columns "used" = what the firmware reads (vendor code in `BmsCan_RxPylon`, `src/app/bmscan.c`;
Community Edition: `CE_Pyl_Record` in `gcc/port/ce_menu.c` for *Stack Details*).

| ID | Example (US5000 stack) | Content | Without 0x307 | Used |
|---|---|---|---|---|
| 351 | `10 02 D6 06 2A 0D C2 01` | charge voltage 52.8 V (0.1 V), charge limit 175.0 A, discharge limit 337.0 A (0.1 A), discharge voltage 45.0 V (0.1 V) | yes | vendor: limits; CE: Stack Details page 3 |
| 355 | `46 00 5E 00 72 03 69 00` | SOC 70 %, SOH 94 % (a Pace BMS always sends 100: CE shows "--"); bytes 4..5 the modules' average cycle count (882), 6..7 the number of cells (105 = 7 × 15); the US2000B sends only 4 bytes | yes | vendor: SOC, SOH; CE: cycles on page 2 |
| 356 | `92 13 39 01 BD 00` | 50.10 V (0.01 V), 31.3 A (0.1 A, signed), 18.9 °C (0.1 °C) | yes | vendor |
| 359 | `00 00 00 00 07 50 4E` | protection and alarm bits (bytes 0..3), number of modules (byte 4), "PN" (a Pace BMS, as in an EcoWorthy: "pN") | yes | vendor: flags, module count, type detection; CE: "Master battery" on page 3 (the ID) |
| 35A | `AA AA AA 02 00 00 00 00` | alarms and warnings in the Victron style, 2 bits each: `10` = OK, `01` = active, `00` = not supported | **no** | vendor: only in the type detection (below) |
| 35C | `C0 00` | request flags: charge and discharge enabled (bits 7, 6), force charge | yes | vendor, CE page 3 |
| 35E | `50 59 4C 4F 4E 02 03 00` | "PYLON"; the US2000B sends three spaces after it, the US5000 `02 03 00`: its firmware version 2.3 | yes | vendor: type detection; CE: "Master battery" on page 3 (the version) |
| 372 | `07 00 00 00 00 00 00 00` | modules online 7, blocking charge 0, blocking discharge 0, offline 0 | **no** | CE: Stack Details page 1 (row 7 when a module is off), [Module State](#module-state) |
| 373 | `05 0D 1B 0D 22 01 25 01` | lowest cell 3.333 V, highest 3.355 V (mV); lowest / highest cell temperature 290 / 293 K | **no** | CE: Stack Details page 2, cell limits |
| 374 | `30 31 30 35 00 00 00 00` | text "0105": the module that holds the lowest cell voltage (group 01, module 05) | **no** | CE: page 2, shown as "module 5" |
| 375 | `30 31 30 35 00 00 00 00` | text "0105": the module that holds the highest cell voltage | **no** | CE: page 2 |
| 376 | `30 31 30 31 00 00 00 00` | text "0101": where the lowest cell temperature is | **no** | CE: page 2 |
| 377 | `30 31 30 33 00 00 00 00` | text "0103": where the highest cell temperature is | **no** | CE: page 2 |
| 379 | `DA 01 00 00` (4 bytes) | installed capacity 474 Ah (US2000B alone: `32 00` = 50 Ah) | **no** | CE: page 1 |
| 37A, 37C, 37E | `AA AA AA 02 00 00 00 00` | up to three modules with an alarm or a protection: the state of each, as 0x35A | **no** | module number in the battery messages (from CE 4.0) |
| 37B, 37D, 37F | 8 zero bytes | where that module is, text as 0x374; zeros = none (US5000 only) | **no** | the same |

The meaning of 0x372 and 0x374..0x379 follows the Victron CAN-bus BMS protocol as described in
public sources; Pylontech's CAN document V1.3 lists only 0x351..0x35E. Version 2.0 (2021) and the
battery's firmware confirm them: [batteries/pylontech-can-protocol.md](batteries/pylontech-can-protocol.md). The values fit
what the battery shows (7 modules, cell voltages in the range of the stack voltage / 15).

Not used yet, possibly interesting: 0x35A (the battery's alarms in one frame). The stack is mixed: two US5000 (one is the master), one US3000 and
four US2000, 474 Ah by their nominal capacities, and that is what the battery reports: the master
adds up the capacities the modules report ([Per-Module Details](#per-module-details)
shows 100, 74, 4 × 50 and 100 Ah). The firmware's own capacity from 0x359 (module count × one
size) cannot know a mixed stack.

## 0x307

What the US5000 stack sent, from the CAN Monitor:

- without 0x307: 351, 355, 356, 359, 35C, 35E, one burst every 2 s, 0 bus errors;
- with 0x307 once a second: 20 IDs, all of the table, within the first seconds.

The charge and discharge limits, SOC and the other values the inverter works with did not change.
Payload `12 34 56 78 'V' 'I' 'C' 00`: what a Victron GX sends (reported in forum posts; sources
differ on whether the name has 3 or 4 characters, Pylontech does not document it). Victron sends
it always, there is no setting; the Community Edition does the same for battery type Pylontech
(not for the other CAN types). It goes after 0x305 and 0x71F in the same poll, with the same
wait of 10 ticks.

## 0x35A and the battery type

In the vendor code, a 0x35A that arrives before the battery has been recognised
(`g_pylonNameSeen`, set by 0x359 "PN" or 0x35E "PYLON") requests battery type **General
Lithium**; Task09 then writes the new type to the EEPROM (0x31 / 0x4031) and to the DSPs. The
next 0x359 switches it back. The comment in the vendor source said "not sent by Pylontech"; it is:
the US2000B always, newer ones after 0x307. A battery sends its whole burst within a few
milliseconds, so this needs the inverter to start listening between 0x359 and 0x35A of one
burst - rare, but shown in the emulator: type 4 for 1-2 s, four EEPROM writes. Since CE 1.3
the case returns early when the type is Pylontech. Consequence: an inverter set to Pylontech no
longer switches itself to General Lithium when such a battery is connected; that is chosen in
the menu. The release tests check it (`releasetest.py battery`).

## The CAN Monitor (build option)

A screen that lists every CAN ID that arrives from the battery with the last frame and a count,
and can save the list to the SD card. It found the 0x307 behaviour above. It is **not** in a
normal build, and so not in the released firmware.

Build with it:

```
cd firmware
t.cmd gccbuild --opt Og --link --define CE_CAN_MONITOR
```

The image goes to the same place as a normal build (`gcc/build/Og/islands/ARM.bin`, `.hex`);
build again without `--define` afterwards. `prepare_release` never uses the option. A build with it
says **DBG** between the date and the time on the home screen. It adds about
1.6 KB of code and 500 bytes of RAM (24 IDs of 20 bytes, one entry per ID).

Use: Community Extras -> CAN Monitor (after SD Card Event Log).

```
20 IDs 12s err 0        2 of 3      IDs seen, seconds since opened, controller resets, page
372 8 0700000000000000  6           ID, length, data, frames since opened
18FF50E5 0011223344556677           a 29-bit ID (8 digits), without length and count
OK: save list to SD card
```

- Up / Down: pages of 7 IDs, sorted by ID. More than 24 IDs: the header shows "24+".
- OK: writes one line per ID to the event log of the day on the SD card
  (`/20yy/Event/Ev_yy-mm-dd.csv`, lines `hh:mm:ss,CAN 373 8 050D1B0D22012501 45`), one line per
  screen refresh, with the event log's writer (scheduler locked, only from Task08). Works with the
  event log switched off.
- It only listens: nothing is sent, nothing is stored apart from that file. It records only while
  its screen is the one being refreshed (`g_uiPeriodicFn == CE_Can_Draw` is checked in the CAN
  interrupt), so it stops by itself when the screen is left or closed. While it is open the menu
  timeout is 10 minutes instead of 60 s; it is put back on leaving.
- Tests: `firmware/tools/canmontest.py <ARM.bin of such a build>` (screen, recording only while open, saving, more than 24 IDs,
  29-bit and empty frames, no card, the 10-minute timeout).

Source: `gcc/port/ce_menu.c` (section "CAN Monitor", everything inside `#ifdef CE_CAN_MONITOR`)
and one call in `BmsCan_OnRx` (`src/app/bmscan.c`).

## Module State

*Stack Details* page 1, OK (also on the home screen): the counts of `0x372`, for every battery
that sends it (Pylontech's newer firmware, in the extended set after a zero `0x305` and `0x307`). No
request is sent; OK there opens [Per-Module Details](#per-module-details).

- **Rows:** modules (0x359 byte 4, the most modules ever seen), online, charging off, discharging
  off, offline or both off. Pylontech (V2.3) counts an offline module as blocking both: the CE takes
  the offline count out of the two "off" counts (at least 0). Its "offline" is modules seen minus
  online, so a module that still talks but has both MOSFETs off is counted there too.
- **Row 7 of page 1** says it while a module is off: "Modules off 1 of 7" (first), "Chg off 1,
  dischg off 1", "Charging off 1 of 7" or "Discharging off 1 of 7"; otherwise "Modules 7, 474 Ah".
- **A note** on Module State says what it most likely means: charging off = a full cell, or too cold
  or hot; discharging off = a low cell, or too cold or hot; both = too cold or hot, or a fault. A
  module that turns charging off near full is normal: it opens its charge MOSFET at a cell of
  3.650 V and closes it again at 3.380 V or on a discharge.
- **No counts** ("--", "No module counts from the battery") while `0x372` is missing, older than 10
  seconds, or a count is larger than the stack: older Pylontech firmware, a Pace BMS (EcoWorthy).

## Per-Module Details

Pylontech's firmware (US5000 V2.3) answers two 29-bit requests on its inverter port: `0x4000000`
gives four frames per module (cells, current, voltage, temperatures, SOC, SOH, design capacity,
the state of its charge and discharge switches, status bits, error code), `0x5000000` five frames
per module (serial number and versions). The master answers for every module from its own table,
so a mixed stack answers as a whole. Layout, and what real batteries answer:
[batteries/pylontech-can-protocol.md](batteries/pylontech-can-protocol.md#29-bit-requests).
No inverter is known to send them; Victron's does not.

*Community Extras → Pylontech Batteries → Per-Module Details* uses them (for users:
[whats-new-1.7.md](whats-new-1.7.md#per-module-details-every-module-of-a-pylontech-stack-on-the-screen)),
and so do the Modbus registers 0x1300.. for a client on RS485
([rs485-modbus.md](rs485-modbus.md#pylontech-modules-per-module-data)).

- **When the screen asks.** Only while the screen is open (its list, a module's pages) and the
  battery type is PYLON: `0x4000000` at once and every 10 seconds; `0x5000000` 2 seconds after a
  `0x4000000` while a listed module has no serial number yet, three times at most per opening.
  Never two requests within 2 seconds (Pylontech's document asks for that), also when the screen
  is closed and opened again. Each request is one 29-bit frame of 8 zero bytes, sent by the CAN
  poll after the inverter's own frames (`CE_Mod_Request` in `BmsCan_Poll`). With the screen closed
  and no Modbus client asking, nothing is sent and nothing is recorded: the bus is as in every
  release before.
- **When a Modbus client asks.** A write to register 0x1300 asks for one `0x4000000` (with 2,
  then one `0x5000000` 2 seconds later). The poll sends it at least 10 seconds after the last
  `0x4000000`, whoever asked for that, so a client that writes every second still gets one
  request in 10 seconds; with the screen open its own requests serve. Replies are recorded while
  such a read runs (at most 3 seconds after its request, 3 more for the serial numbers). A read
  has finished when every module the battery reports in 0x359 sent its four frames, or after
  the 3 seconds. Each module keeps the time of its last answer, for the register of its age.
- **What it keeps.** The last reply of up to 16 modules of battery group 1 (`CE_Mod_Record` in
  `BmsCan_OnRx`), about 0.9 KB of RAM. A module's values are shown while they are younger than 25
  seconds (two requests missed), then as "--"; a field that reads FF ("not supported" in
  Pylontech's document) as "--" too.
- **Messages.** "No answer from the battery" 3 seconds after the first request without a reply, or
  when a battery that answered stops. Only some batteries answer the module request: newer
  Pylontech firmware (US5000 V2.3 does; a single US2000C does not). Other batteries that speak
  Pylontech CAN most likely do not: an EcoWorthy 314 Ah shows the min / max cell voltages but no
  per-module data. Its BMS firmware (EcoWorthy's 2.10 upgrade package, a Pace BMS) only sends its
  frames: it has no CAN receive code, so it never answers the 0x4000000 / 0x5000000 requests. When
  0x359 carries the ID "pN" (a Pace BMS), the screen says "It looks like a Pace BMS (EcoWorthy and
  others): these do not send per-module data." instead; see [EcoWorthy batteries](ecoworthy-batteries.md). "No CAN communication
  with the battery" when no request could be sent for 5 seconds: the CAN poll only runs while the
  battery talks CAN, not on RS485. OK asks again.
- **The model** is a guess from the capacity the module reports (50 / 74 / 100 Ah = US2000 /
  US3000 / US5000). A UP5000 reports 100 Ah too.
- **State.** In the list: PROT (a protection bit, status bits 8..14), OFF (offline flag, or a
  MOSFET off), ALARM (bits 0..5), ERR (bit 7: see the error code), else OK. The status page
  names every bit; of the error code the three bits read from the firmware have names (10 charge
  MOSFET failure, 11 discharge MOSFET failure, 16 cell sensor fault), the others show as "Error
  bit n".
- **Emulator**: the battery answers as V2.3 does (`Battery.answers_module_requests`); the battery
  tab is a table with one row per module (model, SOC, cells, temperature, condition, answers the
  requests or not), and the replies come from the rows; the RS485 client tab reads the modules
  over Modbus (*Read modules*).

Source: `gcc/port/ce_menu.c`, section "Pylontech Module Details".
