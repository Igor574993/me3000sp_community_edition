# RS485 Modbus protocol

The protocol of the inverter's RS485 port (the "RS485" connector, UART3): Sofar's Modbus RTU
dialect, as the firmware implements it. The behaviour comes from the source in
`firmware/src/app/` (the handlers are named in each section). The names and units of the data
registers come from Sofar's own documents, checked against the source:

- *SOFARSOLAR ModBus-RTU Communication Protocol*, 2017-11-27 (registers 0x200..0x245, fault bits,
  clock, function 0x04 blocks);
- *ME3000SP Passive mode protocol* (functions 0x42, 0x49, 0x41).

Copies of both circulate on the internet (for example in the GitHub repository
`greentangerine/ME3000`); they are not part of this repository.

Markers used below:

- **[CE]**: the Community Edition behaves differently from Sofar's V3.64; all collected in
  [Differences from Sofar's firmware](#differences-from-sofars-firmware).
- **[not in Sofar's documents]**: implemented in Sofar's firmware but not described by Sofar.
  Taken from the source; use with care.

Not on this port: the battery's own RS485 link (UART2, Pylontech protocol) is described in
[firmware/docs/pylontech.md](../firmware/docs/pylontech.md), the battery CAN bus in
[pylontech-can.md](pylontech-can.md).

## Contents

- [Physical layer and settings](#physical-layer-and-settings)
- [Addresses](#addresses)
- [Framing and CRC](#framing-and-crc)
- [Function codes](#function-codes)
- [Reading data: function 0x03](#reading-data-function-0x03)
- [Writing settings: function 0x10](#writing-settings-function-0x10)
- [Pylontech modules: per-module data](#pylontech-modules-per-module-data)
- [Remote control: functions 0x42 and 0x49](#remote-control-functions-0x42-and-0x49)
- [Setting the clock: function 0x02](#setting-the-clock-function-0x02)
- [Service functions](#service-functions)
- [Statistics on the screen](#statistics-on-the-screen)
- [Differences from Sofar's firmware](#differences-from-sofars-firmware)
- [Names in the source](#names-in-the-source)

## Physical layer and settings

| | |
|---|---|
| Port | UART3, RS485 half duplex (direction pin P2.13), task `Task07_Rs485` |
| Default | 9600 baud, 8 data bits, no parity, 1 stop bit |
| Baud rates | 9600, 19200, 38400, 57600, 115200 (EEPROM `0x1380`, backup `0x5380`; anything else falls back to the default) |
| Role | Modbus **slave**, unless *Meter Control* is on: then the port is the **master** of an external energy meter (address 1, function 0x03) and does not answer requests |
| Own address | menu *RS485 Address*, or function 0x39; 1..99 |

The inverter answers at most one request at a time. Most replies are sent straight from the
receive task. Functions that need the internal link to the DSPs are answered later, from the
once-a-second task (see [Function codes](#function-codes)). A client should therefore wait up to
about 2 s for those replies and leave a gap between requests. **[CE]** If another request comes in
before such a reply, one of two things happens. The once-a-second task has not started on the first
request yet: the newer one replaces it, and the first is not carried out (as in Sofar's firmware).
The task has started: the first request is carried out unchanged, but its reply is left out. The
newer request is handled as usual in both cases. The client cannot tell the two cases apart, so
send the first request again if its reply did not come. The same request sent again while the first
is being carried out normally gets one reply and is not carried out twice. A request that comes in
just before the task finishes (within the last 160 ms) may not be seen in time: then the first reply is still sent, and
the new request is then handled on its own, also when it is the same one. (In Sofar's firmware the newer
request could change the table on its way to the DSPs, or the reply was a mix of both with a right CRC.)

A second Modbus port (UART0, 9600 8N1, addresses 1 and 0x88 only) is the line to the Wi-Fi module. It uses
a different handler table, `Modbus_SlaveDispatchFull`, the one RS485 uses for its deferred replies: it
answers 0x01, 0x04, 0x07, 0x13, 0x31 and 0x32 itself, but has no 0x39 (address), 0x41 (EPS) or 0x42..0x49
(remote control, heartbeat, the other Sofar functions). Register reads and writes (0x03, 0x10) are the same
on both ports, but while *Updates by Wi-Fi* is off (the default) the module may write only the passive-mode registers
(0x1211..0x122F without 0x1216 and 0x1218) and 0x1300; every other changing request except the clock (0x02) gets exception 7 **[CE]**
([details](wifi-interface.md#community-extras--wi-fi-module--updates-by-wi-fi)). The firmware
update registers 0x0438 / 0x0439 are refused on both ports unless *Updates by Wi-Fi* is on **[CE]**.
It is not described further here.

## Addresses

| Address | Name in the source | Accepted | Replies |
|---|---|---|---|
| own (1..99) | `g_modbusAddr` | yes | yes |
| `0x00` | `MODBUS_ADDR_BROADCAST` | yes | most functions still reply (see below) |
| `0x88` | `MODBUS_ADDR_SOFAR` | yes, by every inverter whatever its own address | most functions still reply |

`0x88` is Sofar's service address. Some functions only work from it (the clock, function 0x02;
the DSP link commands, function 0x01). The following are carried out but **not answered** for
`0x88`: writes with function 0x10, reads above 0x1000 with function 0x03, and the remote-control
functions 0x42 and 0x49. Writes with function 0x10 and the extended reads are not answered for
`0x00` either.

Every other reply is sent, also for `0x00` and `0x88`. With more than one inverter on the bus,
such a request makes them all answer at once. Use the own address for reads.

Depending on the function, the reply carries the request's address (for example 0x03 below
0x1000, 0x42, 0x49) or the inverter's own address (for example 0x10 and its exceptions).

## Framing and CRC

Standard Modbus RTU frames: `address, function, data..., CRC`. The CRC is CRC-16/Modbus
(polynomial 0xA001, start 0xFFFF), low byte first as usual in Modbus (`Modbus_CRC16`,
`Modbus_CrcMismatch`; Sofar's example frames below check out with it).

The receiver (`Rs485_RxFrame`) does not use the Modbus 3.5-character silence to find the end of
a frame. It reads 6 header bytes, then a number of bytes given by the function code:

| Function | Bytes after the first 6 | Whole request |
|---|---|---|
| 0x02 | 8 | 14 bytes |
| 0x07, 0x13, 0x21 | 2 × count (bytes 4..5) + 2 | no byte-count field |
| 0x10 | 2 × count + 3 (count 0: 2) | standard "write multiple registers" |
| 0x38 | byte 4 + 1 | |
| 0x41 | 4 | 10 bytes |
| 0x51 | byte 5 + 2 | |
| 0x60 | 3 | 9 bytes |
| all others | 2 | 8 bytes |

More than 120 bytes after the header, or a pause in the middle of a frame, makes the receiver
start over. A frame with a wrong CRC gets no reply, except function 0x10 (exception, code 3) and
functions 0x42 / 0x49 (result 2, CRC failed).

Exceptions follow Modbus where the firmware uses them: function | 0x80 and a code
(`0x83` for the extended reads, `0x90` for writes; codes in
[Writing settings](#writing-settings-function-0x10)). Most Sofar functions simply do not answer
a request they do not accept.

**Reply time.** The RS485 task looks at the port every 160 ms. **[CE]** It also looks once the line
has gone quiet after a request (one 10 ms timer tick without a byte), so a reply normally starts
10 to 40 ms after the request's last byte (Sofar's firmware: 0 to 160 ms). That holds for a request
after 150 ms of quiet, and for a client that sends its next request right after each reply. On a
bus that also carries other devices' traffic, noise or bad frames, the inverter answers on the
160 ms looks only, until the line has been quiet for 150 ms again. The 160 ms looks only, too, while
one of Sofar's service functions 0x01, 0x04, 0x07, 0x08, 0x13, 0x31 or 0x32 is being handled by the
once-a-second task (with *Meter Control* on the port answers no requests at all). At most 3 extra looks
between two 160 ms ones, whatever the traffic (`firmware/gcc/port/ce_rs485.c`, fast wake). A client that
sends its requests back to back gets about three times as many answers a second as with Sofar's firmware;
settings that go to the EEPROM are best not written in a loop.

## Function codes

Handler table `Modbus_SlaveDispatch` (`firmware/src/app/modbus_dispatch.c`). "Deferred" =
answered by the once-a-second task (`Task09_PeriodicJobs` → `CE_Rs485_Deferred` → `Modbus_SlaveDispatchFull`), because
the handler waits for the DSPs; the inverter skips its own exchange with the DSPs for that second. **[CE]** Never
two seconds in a row: with one such request after the other, every second one is carried out after an exchange.

| Fn | Purpose | Reply | Handler |
|---|---|---|---|
| 0x01 | DSP link commands 0x41 / 0x42 / 0x61 / 0x62, only from address 0x88 | none (deferred) | `Sofar_Fn01_DspSetting` |
| 0x02 | set the clock, only from 0x88 | none | `Modbus_Fn02_Handler` |
| 0x03 | read registers: 0x200..0x255 (live data), 0x1200.. (settings) | yes | `Modbus_Fn03_ReadRegs` |
| 0x04 | read DSP parameter blocks and the device info | deferred | `Modbus_Fn04_Handler` |
| 0x07 | write DSP parameter block 0x3A (registers 0x3000..0x301F) | deferred | `Sofar_Fn07_WriteParam3A` |
| 0x08 | (none) | none | |
| 0x10 | write registers 0x1200.. (settings, remote control); special: clock read | yes | `Modbus_Fn10_Handler` |
| 0x13 | write DSP parameter blocks (0x1000..; 0x10B0 = battery settings) | deferred | `Sofar_Fn13_WriteDspParams` |
| 0x21 | write the serial number and four version bytes (registers 0x2000..0x200F) | yes | `Sofar_Fn21_WriteSerial` |
| 0x30 | clear all counters, events and records, echo | yes | `Sofar_Fn30_ClearAll` |
| 0x31 | reset the energy counters | deferred | `Sofar_Fn31_ClearEnergy` |
| 0x32 | the DSPs restore the set country's default parameter tables | deferred | `Sofar_Fn32_CountryDefaults` |
| 0x33, 0x34 | clear the production data (energy, statistics, run counters) / clear the event records, echo | yes | `Sofar_Fn33_ClearProduction`, `Sofar_Fn34_ClearEvents` |
| 0x35 / 0x36 | read / write a one-byte setting (EEPROM 0x27) | yes | `Sofar_Fn35_Handler`, `Sofar_Fn36_Handler` |
| 0x37 / 0x38 | read back / store a list of up to 100 event codes; an event on the list sets an internal flag **[CE]** | yes | `Sofar_Fn37_GetWatchedEvents`, `Sofar_Fn38_SetWatchedEvents` |
| 0x39 | set the own Modbus address (byte 5, ≤ 99) | none | `Sofar_Fn39_SetAddress` |
| 0x40 | set the country code | yes (8 bytes) | `Sofar_Fn40_SetCountry` |
| 0x41 | EPS mode: `0x0055` on, anything else off | yes (10 bytes) | `Sofar_Fn41_SetEpsMode` |
| **0x42** | **remote control ("passive mode" commands)** **[CE]** | yes, not for 0x88 | `Sofar_Fn42_PassiveCmd` |
| 0x43 | language (< 10) | yes | `Sofar_Fn43_SetLanguage` |
| 0x44 | one-byte setting 10..15 (EEPROM 0x2A) | yes | `Sofar_Fn44_Handler` |
| 0x45 / 0x46 | read / write a one-byte setting ≤ 7 (EEPROM 0x2B) | yes | `Sofar_Fn45_Handler`, `Sofar_Fn46_Handler` |
| 0x47 / 0x48 | write / read a 16-bit setting ≤ 500 or 0xAAAA (EEPROM 0x2E) | yes | `Sofar_Fn47_Handler`, `Sofar_Fn48_Handler` |
| **0x49** | **heartbeat** **[CE]** | yes, not for 0x88 | `Sofar_Fn49_Heartbeat` |
| 0x50 | energy history (registers 0x6000..0x6008) | yes | `Sofar_Fn50_EnergyHistory` |
| 0x51 | write the energy history (hourly, daily, monthly, total, yearly: 0x6000..0x6004) | yes | `Sofar_Fn51_SetEnergyHistory` |
| 0x60 | read a record of the SD card logs; **[CE]** no answer with no card in the slot or while an SD card update uses the card. As in Sofar's firmware, a 0x60 that arrives while the inverter writes to the card can damage that file | yes | `Sofar_Fn60_ReadSdRecord` |
| 0x61 | registers 0xA070..0xA083: time stamp, BMS and battery data | yes | `Sofar_Fn61_BatteryData` |
| 0x62 | what up to six battery modules report (registers 0xA0B0..0xA21B, six blocks of 0x40) | yes | `Sofar_Fn62_BatModules` |
| 0x63 | the same per cluster and module, 6 x 5 records (registers 0xA230..0xA7CA, ≤ 0x30 at a time) | yes | `Sofar_Fn63_BatClusters` |

Any other function code is ignored. Every accepted frame (any function, any of the three
addresses) counts as "remote alive" for the [remote timeout](#remote-timeout).

The functions 0x01, 0x04, 0x07, 0x13, 0x30..0x38, 0x40, 0x44..0x48, 0x50, 0x51 and 0x60..0x63 are
Sofar's service and production functions. Their handlers are listed for completeness. Writing
DSP parameters (0x07, 0x13, 0x01) or the country code (0x40) changes the inverter's grid and
battery behaviour; do not use them from a home-automation client.

## Reading data: function 0x03

Request: `addr 03 REGhi REGlo CNThi CNTlo CRC`. Reply: `addr 03 N data... CRC`, N = 2 × CNT,
registers big-endian. The usual way is one request for the whole block 0x200..0x255
(CNT = 0x56).

Below 0x1000: the range must lie within 0x200..0x255, otherwise no reply. Above 0x1000: the
settings registers listed under [function 0x10](#writing-settings-function-0x10), up to 97 at a
time (98..149: exception 3; 150 and more: exception code 0, as in Sofar's firmware); an unknown register gives exception `0x83` with code 2. No reply for addresses 0 and 0x88.

### Live data 0x200..0x255

Most registers are copied from the DSPs once a second (`ILink_Exchange`). The ARM firmware fills
the energy counters and a few others itself when the request arrives (column "ARM"). Names and
units are Sofar's (2017 document) unless the table says otherwise. "int" = signed (two's
complement). 32-bit values: high word in the lower register.

| Reg | Sofar's name | Type, unit | Source / remarks |
|---|---|---|---|
| 0x200 | running state: 0 Wait, 1 Check (charge), 2 Charge, 3 Check (discharge), 4 Discharge, 5 EPS, 6 Fault, 7 Permanent fault | uint | DSP |
| 0x201..0x205 | fault message list 1..5 (high byte = odd byte) | bits | DSP; [fault bits](#fault-and-alert-bits) |
| 0x206 | grid voltage (phase A) | uint, 0.1 V | DSP |
| 0x207 | grid current (phase A) | int, 0.01 A | DSP |
| 0x208..0x20B | grid B / C voltage and current | | three-phase models; DSP |
| 0x20C | grid frequency | uint, 0.01 Hz | DSP |
| 0x20D | battery charge / discharge power, + = charge | int, 0.01 kW | DSP |
| 0x20E | battery voltage | uint, **0.01 V** | DSP. With a BMS battery (Pylontech and others) this is **the battery's own value** (CAN 0x356) while the battery talks: the controller sends it to the DSPs, cut to 0.1 V, and they give it back. Not a measurement of the inverter. Sofar's document says 0.1 V, but the firmware multiplies the DSPs' 0.1 V value by 10 |
| 0x20F | battery charge / discharge current, + = charge | int, 0.01 A | DSP |
| 0x210 | battery SOC | uint, 1 % | DSP |
| 0x211 | battery temperature | int, 1 °C | BMS battery types: the BMS value; other types: the DSPs' |
| 0x212 | feed in / out power, + = export | int, 0.01 kW | DSP |
| 0x213 | load power | uint, 0.01 kW | DSP |
| 0x214 | input / output power (inverter AC side) | int, 0.01 kW | DSP |
| 0x215 | generation power (the AC-coupled PV, measured) | uint, 0.01 kW | DSP (sign removed) |
| 0x216 | EPS output voltage | uint, 0.1 V | DSP |
| 0x217 | EPS output power | uint, 0.01 kW | DSP |
| 0x218 | generation today | uint, 0.01 kWh | ARM |
| 0x219 | sold to the grid today | uint, 0.01 kWh | ARM |
| 0x21A | bought from the grid today | uint, 0.01 kWh | ARM |
| 0x21B | load consumption today | uint, 0.01 kWh | ARM |
| 0x21C/0x21D | total generation | 32 bit, 1 kWh | ARM |
| 0x21E/0x21F | total sold to the grid | 32 bit, 1 kWh | ARM |
| 0x220/0x221 | total bought from the grid | 32 bit, 1 kWh | ARM |
| 0x222/0x223 | total load consumption | 32 bit, 1 kWh | ARM |
| 0x224..0x229 | reserved | | **[not in Sofar's documents]** the firmware fills them: two more "today" counters (0.01 kWh) and their 32-bit totals (kWh); the battery energies: charge today (0x224), discharge today (0x225), charge total (0x226 high, 0x227 low), discharge total (0x228 high, 0x229 low) |
| 0x22A | countdown time | uint | DSP (reconnect wait) |
| 0x22B | inverter alert message | bits | DSP; [alert bits](#fault-and-alert-bits) |
| 0x22C | battery cycle times | uint | DSP (Amass battery: from the BMS) |
| 0x22D | INV bus voltage | int | DSP |
| 0x22E | LLC bus voltage | uint | DSP |
| 0x22F | buck current | uint | DSP |
| 0x230..0x235 | grid R / S / T voltage (0.1 V) and current (0.01 A) | uint | three-phase models; DSP |
| 0x236 | generation current | uint, 0.01 A | DSP |
| 0x237 | battery state of health (Sofar: reserved) | % | ARM: the SOH of the BMS (`g_bms.soh`, +0x30) |
| 0x238 | inner temperature | int, 1 °C | DSP |
| 0x239 | heat-sink temperature | int, 1 °C | DSP |
| 0x23A | country code | uint | ARM; list in Sofar's document (0 Germany VDE4105, 9 UK G59, 12 Poland, ...) |
| 0x23B | DC current component | int, 1 mA | DSP |
| 0x23C | DC voltage component | int, 0.1 V | DSP |
| 0x23D..0x241 | battery fault message 1..5 | bits | 0x23D: ARM (the BMS's fault byte); [battery bits](#fault-and-alert-bits) |
| 0x242 | communication board inner message | bits | ARM; [bits](#fault-and-alert-bits) |
| 0x243 | generation time today | uint, 1 min | ARM |
| 0x244/0x245 | total generation time | 32 bit, 1 h | ARM |
| 0x246..0x255 | | | **[not in Sofar's documents]** the DSPs' eight "today" energy counters, 32 bits each: battery discharge, battery charge, bought, sold, generation, load, two unused |

The energy registers are multiplied by the calibration factors (registers 0x1250..0x1257,
50..150 %), like the *Energy Statistic* screens. Some AC values have another scale on models
whose serial number has 'F' in position 4 (`g_productSN[3] == 'F'`).

### Fault and alert bits

Sofar numbers the bits with IDs. In the fault, communication-board and battery lists the IDs run
on continuously: ID n of a list starting at ID s is bit (n - s) mod 8 of byte (n - s) / 8. Each
register holds byte 2k in its low byte and byte 2k + 1 in its high byte. Only the named bits are
listed; the others are reserved.

| Registers | IDs | Named bits (Sofar's names) |
|---|---|---|
| 0x201..0x205 faults | 1..80 | 1 GridOVP, 2 GridUVP, 3 GridOFP, 4 GridUFP, 5 BatOVP, 9 HW_LLCBus_OVP, 10 HW_Boost_OVP, 11 HwBuckBoostOCP, 12 HwBatOCP, 15 HwAcOCP, 17 HwADFaultIGrid, 18 HwADFaultDCI, 19 HwADFaultVGrid, 21 MChip_Fault, 22 HwAuxPowerFault, 25 LLCBusOVP, 26 SwBusOVP, 27 BatOCP, 28 DciOCP, 29 SwOCPInstant, 30 BuckOCP, 31 AcRmsOCP, 49 ConsistentFault_VGrid, 50 ConsistentFault_FGrid, 51 ConsistentFault_DCI, 52 BatCommunicationFlag, 53 SpiCommLose, 54 SciCommLose, 55 RecoverRelayFail, 57 OverTempFault_BAT (inverter), 58 OverTempFault_HeatSink, 59 OverTempFault_Env, 65 unrecoverHwAcOCP, 66 unrecoverBusOVP, 67 EPS unrecoverBatOCP, 70 unrecoverOCPInstant, 75 unrecoverEEPROM_W, 76 unrecoverEEPROM_R, 77 unrecoverRelayFail |
| 0x22B alerts (low byte) | bits | bit 0 ID81 OverTempAlarmLoadShedding, bit 1 ID82 OverFreqAlarmLoadShedding, bit 2 ID83 derated by remote control, bit 3 ID84 shut down by remote control, bit 7 ID85 batLowVoltageAlarm. Not in Sofar's list, read from the DSP firmware V3.60 ([firmware/docs/dsp.md](../firmware/docs/dsp.md)): bit 4 charging asked and allowed, bit 5 discharging asked and allowed, bit 6 **charging refused** (SOC 100, battery voltage at the over-voltage protection, or a charge limit of 0 A; cleared below SOC 96), bit 7 is **discharging refused** in general (min discharge voltage, off-grid discharge depth, or a discharge limit of 0 A). Bit 2 is never set by the firmware; bit 3 is set when the remote switch (register 0x1042) is 0x66 and enabled |
| 0x242 communication board | 91..106 | 94 software versions not consistent, 95 CommEEPROMFault, 96 RTCFault, 97 InValidCountry, 98 SDfault |
| 0x23D..0x241 battery | 100..179 | 100 BatOCD (discharge over-current), 101 BatSCD (short circuit), 102 BatOV, 103 BatUV, 104 BatOTD, 105 BatOTC, 106 BatUTD, 107 BatUTC (discharge / charge over / under temperature) |

Register 0x242: the firmware clears RTCFault and SDfault (bits 5 and 7) unless DSP parameter 0x39
bit 7 is set.

### Device info: function 0x04, registers 0x2000..0x200F

| Reg | Sofar's name | Content |
|---|---|---|
| 0x2000 | production code | DSP model index |
| 0x2001..0x2007 | serial number (14 characters) | serial number |
| 0x2008, 0x2009 | software version | "V364" (the ARM version text, also what the [Wi-Fi module sends to the cloud](wifi-module.md#which-firmware-version-the-cloud-sees-v364); the Community Edition's own number is in 0x1273) |
| 0x200A, 0x200B | hardware version | version digits |
| 0x200C..0x200F | reserved | more version digits of the DSPs and the ARM |

## Writing settings: function 0x10

Standard "write multiple registers": `addr 10 REGhi REGlo CNThi CNTlo BYTES data... CRC`.
Reply: `addr 10 REGhi REGlo CNThi CNTlo CRC`. The registers are written one after the other
(`Modbus_WriteHoldingReg`); at the first error the rest is skipped and the reply is the
exception `addr 90 code CRC`:

| Code | Meaning |
|---|---|
| 2 | unknown register; also the low half of a 32-bit value without its high half in the same request just before; or the frame is too long |
| 3 | bad value (or bad CRC of the request) |
| 4 | the DSPs refused the setting |
| 7 | locked (0x1200..0x1210 while the Work Mode menu is open on the display), or a remote-control command is held **[CE]**, or the firmware update registers 0x0438 / 0x0439 while *Updates by Wi-Fi* is off **[CE]** (Sofar's firmware gives 7 for a bad 0x0438 value too: the code alone does not tell the two apart) |
| 8 | bad value (firmware update request) |

Not answered for addresses 0 and 0x88 (but carried out).

Special case, Sofar's clock read: a request with register count 0, 6 bytes plus CRC
(`addr 10 80 00 00 00 CRC`), with register 0x8000 returns the clock, 0x8001 the last date stamp:
`addr 10 07 <7 BCD bytes> CRC` (seconds, minutes, hours, weekday, day, month, year). Such a request for
another register is not answered. **[CE]** A write (count 1 or more) is always a write; Sofar's firmware
took the rare write whose byte count and first data byte equal the CRC of its first 6 bytes for a clock
read, and neither wrote nor answered it.

### Settings registers (function 0x03 above 0x1000 reads them, 0x10 writes them)

| Reg | Content | Write |
|---|---|---|
| 0x1200 | work mode (energy storage mode; 3 = Passive). **[CE]** Reads 5 while Run Once Mode is the work mode; writing another mode ends a run (the run counts as stopped) | only modes the model allows; **[CE]** 5 refused (exception 3): Run Once is started on the display only |
| 0x1201..0x1206 | Timing mode: charge start, end, discharge start, end (`hh << 8 \| mm`), charge power, discharge power (W). **[CE]** These are windows 1 and 2; their types can be changed (0x1283), so "charge" and "discharge" are their names, not always what they do | kept until 0x1200 = 2 takes them over ([details](#timing-windows-1-and-2)); reads give the saved values. A window switched OFF **[CE]** cannot overlap |
| 0x1207..0x120F | time-of-use settings | |
| 0x1211..0x122F | remote-control commands as registers, see [below](#the-same-commands-as-registers) | |
| 0x1218 | battery type (write only) | sent to the DSPs, code 4 if refused; loads the defaults of the type, also when it is the type already (PYLON: Discharge Depth 80 %) |
| 0x1240 | EPS mode: 0x55 on, 0xAA off | saved |
| 0x1246 | logic interface: 0x55 on, 0xAA off | saved |
| 0x1247 | CT direction 0 / 1 | saved |
| 0x1248 | CT calibration, -300..300 | saved |
| 0x1250..0x1257 | energy calibration factors, 50..150 % | saved |
| 0x1261 | forced charge: 0x55 on, 0xAA off | saved |
| 0x1262, 0x1263 | forced charge start / end time, `hh << 8 \| mm` | |
| 0x1264 | screen setup (P0.6): 0 = v1, 1 = v2; read only. Not the inverter's revision ([hardware.md](hardware.md#two-revisions-of-the-inverter)) | |
| 0x1270, 0x1271 | **[CE]** uptime: seconds since the start, 32 bits, see [below](#community-edition-registers); read only | exception 2 |
| 0x1272 | **[CE]** RS485 bus guard count, see [below](#community-edition-registers); read only | exception 2 |
| 0x1273..0x128F | **[CE]** (from CE 1.5) the rest of the Community Edition's block: version, free heap, cell voltages, protection state, Timing Mode, see [below](#community-edition-registers); read only except 0x1282..0x1287 | exception 2 |
| 0x1300..0x130F | **[CE]** (from CE 1.7) per-module data of a Pylontech stack: 0x1300 starts a read (**writable**), 0x1301.. its state, see [below](#pylontech-modules-per-module-data) | exception 2 |
| 0x1400..0x1403 | read only: a DSP value (0x1400, 0x1401), the active discharge and charge current limits of the BMS | |
| 0x1500..0x15FF | **[CE]** (from CE 1.7) the modules of the Pylontech stack, 16 registers each; read only | exception 2 |
| 0x1600, 0x1601 | commands for the DSPs (0x1601: -1450..1450); with the work mode 0x1200 they reach the DSPs once a second, **[CE]** in the order written (Sofar's firmware: the newest first) | |
| 0x1700..0x177F | **[CE]** (from CE 1.7) the serial numbers of the modules, 8 registers each; read only | exception 2 |
| 0x1042 | DSP link request 0x80 with 0x55 or 0x66 | |
| 0x1F00 | 0: mark the country setting invalid | |
| 0x0438, 0x0439 | firmware update over the Wi-Fi module's port: 0x0438 = 1 controller, 2 DSPM, 3 DSPS; then 0x0439 = 0x60 (9600 baud) or 0 starts it. See [wifi-interface.md](wifi-interface.md#firmware-update-through-the-module). **[CE]** Refused unless *Community Extras → Wi-Fi Module → Updates by Wi-Fi* is on (off by default) | exception 7 |

### Community Edition registers

**[CE]** Read with function 0x03 from the own address. Sofar's firmware answers them with
exception `0x83`, code 2, so a client can tell whether the inverter runs the Community Edition.

They are one block of 32 registers, 0x1270..0x128F, that a client reads
with a single request: `01 03 12 70 00 20 CRC`. A register of the block that has no meaning yet
reads 0, so the block can grow without the request changing. (Release CE 1.4 has only the first
three and answers a longer read with exception 2.)

| Reg | Content | Name in the source |
|---|---|---|
| 0x1270 | uptime, high word | `CE_REG_UPTIME_HI` |
| 0x1271 | uptime, low word | `CE_REG_UPTIME_LO` |
| 0x1272 | RS485 bus guard: how often it acted since the start | `CE_REG_RS485_GUARD` |
| 0x1273 | version of the Community Edition: major in the high byte, minor in the low byte (CE 1.8 = 0x0108, CE 4.0 = 0x0400, CE 4.1 = 0x0401, CE 4.2 = 0x0402, CE 4.3 = 0x0403) | `CE_REG_VERSION` |
| 0x1274 | free heap, bytes: the heap never handed out since the start (the figure of System Information) | `CE_REG_FREE_HEAP` |
| 0x1275 | lowest cell voltage of the Pylontech battery, mV; 0 = no fresh plausible cell data (a reading outside 1500 .. 5500 mV, or lowest above highest, gives 0 too; Cell Volt Protection uses a narrower range, 2000 .. 4500 mV) | `CE_REG_CELL_MIN_MV` |
| 0x1276 | highest cell voltage, mV; 0 = no fresh plausible cell data | `CE_REG_CELL_MAX_MV` |
| 0x1277 | seconds since the last plausible cell voltages arrived (1500 .. 5500 mV; a frame of zeros does not count); 0xFFFF = never since the start | `CE_REG_CELL_AGE_S` |
| 0x1278 | state bits: 1 Cell Volt Protection is on, 2 charging held by a high cell, 4 discharging held by a low cell, 8 Pause Battery Current is on, 0x10 Soft charge is on, 0x20 Soft charge: the battery rests (charging held at 0 A), 0x40 Cell Temp Protection is on, 0x80 charging held by a cold cell, 0x100 charging held by a hot cell. More bits may be added: test single bits | `CE_REG_PROT_STATE`, `CE_PROTSTATE_*` |
| 0x1279 | Max cell voltage of Cell Volt Protection, mV | `CE_REG_PROT_MAX_MV` |
| 0x127A | Min cell voltage of Cell Volt Protection, mV | `CE_REG_PROT_MIN_MV` |
| 0x127B | seconds left of the hold time of the high-cell block | `CE_REG_CHG_BLOCK_LEFT_S` |
| 0x127C | seconds left of the hold time of the low-cell block | `CE_REG_DIS_BLOCK_LEFT_S` |
| 0x127D | Soft charge, phase: 0 off (or the battery is no Pylontech), 1 bulk, 2 taper, 3 balancing (the smallest current at the top), 4 rest | `CE_REG_SOFT_PHASE`, `CE_SOFTPHASE_*` |
| 0x127E | Soft charge, its charge current limit now, 0.01 A; 0xFFFF = none (bulk: the battery's own limit applies); 0 in a rest and while the phase is 0 | `CE_REG_SOFT_LIMIT_CA` |
| 0x127F | Soft charge, minutes since the smallest level was first reached in this charge; 0 = not yet | `CE_REG_SOFT_TOP_MIN` |
| 0x1280 | Soft charge, why the battery rests: 0 it does not, 1 balanced, 2 two hours at the top, 3 a cell is full, 4 the battery set 0 A, 5 Max cell voltage tripped, 6 the DSPs refused to charge | `CE_REG_SOFT_REST_REASON`, `CE_SOFTREST_*` |
| 0x1281 | Soft charge, during a rest: the SOC (%) at which charging is allowed again; else 0 | `CE_REG_SOFT_RESUME_SOC` |
| 0x1282 | (from CE 1.6) Timing Mode: windows ON, bit 0 window 1, bit 1 window 2, bit 2 window 3. **Writable** | `CE_REG_TM_ON` |
| 0x1283 | Timing Mode: window types, bit set = the window discharges, clear = it charges; bit 0 window 1, bit 1 window 2, bit 2 window 3. Until changed 6 (Charge, Discharge, Discharge). Bits 4..6: the window is **Auto** (bit 4 window 1 .. bit 6 window 3), only on a window that is ON; mask with 7 for the types. A write of 0..7 clears Auto. **Writable** | `CE_REG_TM_TYPE` |
| 0x1284, 0x1285 | Timing Mode: window 3 start and end, `hh << 8 \| mm` (as 0x1201). **Writable** | `CE_REG_TM3_START`, `CE_REG_TM3_END` |
| 0x1286 | Timing Mode: window 3 power, W, 0..3000. **Writable** | `CE_REG_TM3_POWER` |
| 0x1287 | Timing Mode: write 1 to take over what was written to 0x1282..0x1286; reads 0. **Writable** | `CE_REG_TM_APPLY` |
| 0x1288 | why the controller last started (from CE 4.0), see [below](#why-it-restarted-0x1288-0x1289): 0 unknown, 1 power on, 2 power dip, 3 Reboot Device, 4 update, 5 daily restart, 6 DSP link lost, 7 keys Back + OK + Up, 8 watchdog, 9 crash, 10 reset pin, 11 serial update | `CE_REG_RESTART_WHY` |
| 0x1289 | minutes the controller had run before that start; 0xFFFF = not known (or 45 days and more) | `CE_REG_RESTART_BEFORE_MIN` |
| 0x128A | Cell Temp Protection: Max charge temp << 8 \| Min charge temp, °C (default 45, 5: 0x2D05) | `CE_REG_TEMP_LIMITS` |
| 0x128B..0x128F | not used yet: 0 | |

The cell voltages are what the battery sends in its CAN frame 0x373, about once a second; they
read 0 when no plausible frame (1500 .. 5500 mV, lowest not above highest) came for 10 s, or when the
latest frame is not plausible (the age then keeps counting from the last plausible one). Cell Volt
Protection and Soft charge believe only 2000 .. 4500 mV: with a cell of 1800 mV, 0x1275 reads 1800 and
0x1277 stays fresh while they have no cell data (0x1278 shows no block). The low-cell bit follows
the rule of the protection itself: it is not set while EPS runs (a low cell stops EPS about 50 seconds later, and the bit is set
once the inverter is in Standby). A block holds at least 30 minutes after the last reading at the limit and until the
cell is 0.100 V back inside it; the two time registers give what is left of the 30 minutes, so 0
with the bit still set means that only the voltage is waited for. The limits are reported also
while the protection is switched off.

#### Timing windows 1 and 2

A write to 0x1201..0x1206 is kept until 0x1200 = 2, which checks the
windows, saves them and makes Timing the work mode, up to a second after its reply. **[CE]** What was not
written stays as saved, so 0x1200 = 2 alone selects Timing with the saved windows, also after a restart. It leaves
window 3, the types and ON/OFF as they are, and is refused with exception 3 when two windows that are ON overlap or one
of them has the same start and end. Out of range values (24:00, more than 3000 W) are refused at once with exception 3 and
not kept. Values whose 0x1200 = 2 was refused, or that were never taken over, are kept without a time limit; a restart drops
them, and so does selecting or saving Timing Mode on the display.

Write 0x1201..0x1206 first and 0x1200 = 2 in a request after them. In one request (0x1200..0x1206) the work mode comes first
and is checked before the new values are in:
- when the windows from before the request do not fit (a new inverter with 10:30 - 10:30, or values refused earlier),
  the reply is exception 3 and none of the new values is kept;
- when only the new values do not fit, the reply is OK but nothing changes, and they are kept, so the next such request gets
  exception 3 until 0x1201..0x1206 are written on their own;
- when a value is out of range, the reply is exception 3, but Timing may still be selected, with the values before it.

#### Timing Mode registers (0x1282..0x1287)

The only writable ones of the block 0x1270..0x128F, with function
0x10. Windows 1 and 2 themselves are Sofar's registers 0x1201..0x1206, taken over with
0x1200 = 2 as always; 0x1282..0x1286 take a type for each window, ON/OFF and window 3. A write
there is only kept until 1 is written to 0x1287, which checks and saves all of it at once, and for
at most 60 s after the last of those writes (then dropped, and 0x1287 answers exception 3), so
write them in one request, for example window 3 on 18:00 - 20:00 discharging 900 W with windows
1 and 3 ON: `01 10 12 82 00 06 0C 00 05 00 06 12 00 14 00 03 84 00 01 CRC`. 0x1287 does not change the
work mode, and it checks against windows 1 and 2 as saved: to change those too, do that first (0x1201..0x1206, 0x1200 = 2,
then wait 2 s). 0x1287 is refused with
exception 3 when two windows that are ON would overlap (the end minute belongs to a window, as in
Sofar's check) or one that is ON has the same start and end (also refused for windows 1 and 2 by
0x1200 = 2, as Sofar did); nothing is then changed, and the written values are dropped. Out of range values
(a type with a bit set outside 0..2 and 4..6, an ON value above 7, 24:00, more than 3000 W) are refused at once with exception 3,
which drops everything written before it too, and all of them
with exception 7 while the Work Mode menu is open on the display. Two clients that write these
registers at the same time (RS485 and the Wi-Fi module) share what is written: one at a time. Reading gives the saved values. A
window that is OFF keeps its type bit; it has no effect until the window is ON again. Its Auto bit is
dropped: to switch an Auto window back ON, write 0x1283 with its Auto bit together with 0x1282.
The energy manager takes the new windows at its next run, within a minute.

#### Why it restarted (0x1288, 0x1289)

The same as *Community Extras → System Information*, page 3 "Restarts", "Last restart" and "Uptime before". The chip itself tells a
power-on, a power dip, a watchdog reset and the reset pin apart. A restart the firmware makes on purpose (Reboot Device,
the end of an update, Sofar's daily restart, the restart after 60 s without the DSPs, the keys Back + OK + Up, a serial
update) leaves a note in a register of the chip's clock, which keeps its value through a reset. "crash" is a fault
of the controller (after which the watchdog restarts it); "watchdog" is a restart nobody announced, for example a
task that hung. The values are decided once, a few seconds after the start, and stay until the next restart; before
that they read 0 and 0xFFFF. A restart within the first 5 seconds after a start repeats the reason of that start.

"Uptime before" is counted in minutes; after a power-on it is only known when the clock kept running on its backup
cell (0xFFFF without one). The first start after an update reads "update", also when the update came from an older
firmware; the uptime before is then not known.

The Soft charge registers are described with the function in
[pylontech-charging.md](pylontech-charging.md#soft-charge-the-top-of-a-charge-by-the-highest-cell).

A request for 98..149 registers above 0x1000 gets exception `0x83`, code 3 (150 and more: code 0,
as in Sofar's firmware): the reply would not fit the buffer.

The uptime is the number of seconds since the ARM started (`OSTime / OS_TICKS_PER_SEC`); it wraps
after 497 days. Read both registers in one request (`01 03 12 70 00 02 CRC`): reading 0x1270 latches
the value, so the two halves always belong together. A value lower than the last one means the
inverter restarted (power cut, update, its daily restart), and the passive mode is
[standby again](#after-a-restart). Writing them gives exception `0x90`, code 2.

The bus guard count is 0 in normal operation. RS485 is half duplex: while the inverter's driver
is on, it hears nothing. Sofar's firmware could leave the driver on after a reply (see
[two bugs in depth](two-bugs-in-depth.md#rs485-silent-until-a-restart)), and then never answered again until a restart. That cause is
fixed; in addition the RS485 task switches the driver off when it is on with nothing being
sent for about half a second, and counts it here (up to 65535). A client that logs a value
above 0 has seen an inverter that would have gone silent; please report it.

## Pylontech modules: per-module data

**[CE]** (from CE 1.7) What *Per-Module Details* shows on the screen, for a client: every module
of a Pylontech stack with its cells, current, voltage, temperatures, SOC, SOH, capacity, state and
serial number. The data comes from the battery's master over CAN
([pylontech-can.md](pylontech-can.md#per-module-details)), so a battery on RS485 cannot give it,
and only newer Pylontech firmware answers (a US5000 V2.3 as master does, for all modules of the
stack).

**Nothing is asked unless a client asks.** The inverter sends the battery one CAN request for
each read that a client starts (two with the serial numbers), and otherwise only while
*Per-Module Details* is open on its screen:

1. Write **1** to **0x1300** (function 0x10, one register): read the modules. Write **2** for the
   same with the serial numbers (they do not change; ask once, or now and then).
2. Read **0x1301** until it is no longer 1 (busy). A read takes about 1 to 4 seconds (6 with
   the serial numbers), longer when the last read was less than 10 seconds ago: the inverter
   sends the battery at most one request every 10 seconds, however often a client writes.
3. Read **0x1300..0x1307**, then the modules from **0x1500** and, after a write of 2, the serial
   numbers from **0x1700**.

`01 10 13 00 00 01 02 00 01 CRC` starts a read, `01 03 13 01 00 01 CRC` reads the state,
`01 03 15 00 00 60 CRC` the first six modules (one request reads 97 registers at most, so 6
modules; a stack of 7 needs a second request, `01 03 15 60 00 10 CRC`).

| Register | Meaning |
|---|---|
| 0x1300 | write 1: read the modules; 2: the same with the serial numbers. Reads 0. Other values: exception 3 |
| 0x1301 | state: 0 never asked since the start, 1 busy, 2 done, 3 done but not every module answered, 4 no answer from the battery, 5 not possible (battery type not Pylontech at once; after 5 s when the battery does not talk CAN) |
| 0x1302 | read counter: +1 at every finished read (2, 3 or 4); a client that missed the busy phase still sees that new data came |
| 0x1303 | seconds since the last finished read; 0xFFFF never, 0xFFFE that long or longer |
| 0x1304 | modules that answered in the last read |
| 0x1305 | modules in the stack as the battery reports them (CAN 0x359); 0 unknown, or no frame from the battery for 10 s |
| 0x1306 | the master's firmware version, `0x0203` = 2.3 (CAN 0x35E); 0 unknown, or no frame from the battery for 10 s |
| 0x1307 | the modules that answered in the last read, one bit each (bit 0 = module 1, the master) |
| 0x1308..0x130F | 0 |

**Module m** is at 0x1500 + (m - 1) × 16 (module 1, the master, at 0x1500; module 16 at
0x15F0). The registers are the words of the battery's four CAN frames in their order, so the units
are Pylontech's ([the frame table](batteries/pylontech-can-protocol.md)):

| + | Meaning | Unit |
|---|---|---|
| 0 | lowest cell voltage | mV |
| 1 | highest cell voltage | mV |
| 2 | current, signed (+ charging) | 0.1 A |
| 3 | voltage | 0.01 V |
| 4 | highest cell temperature, signed | 0.1 °C |
| 5 | lowest cell temperature, signed | 0.1 °C |
| 6 | MOSFET temperature, signed | 0.1 °C |
| 7 | BMS temperature, signed | 0.1 °C |
| 8 | **seconds since this module last answered**; 0xFFFF never (the frame has 0 here) | s |
| 9 | SOC | % |
| 10 | SOH (only the master reports it, for itself; the others 0) | % |
| 11 | nominal capacity (50 = US2000, 74 = US3000, 100 = US5000) | Ah |
| 12 | status: bits 0..5 alarms (low / high voltage, low / high temperature, charge / discharge current), 7 see the error code, 8..14 protections (over / under voltage, over / under temperature, charge / discharge over current, locked) | |
| 13 | flags: bit 13 discharge switch (MOSFET) on, 14 charge switch on, 15 the module is offline | |
| 14, 15 | error code, high word, low word | |

A value the battery does not support reads 0xFFFF, as the battery sends it (a US2000 has no
MOSFET sensor and sends -1000, that is -100.0 °C). A module that never answered reads 0, with
0xFFFF in +8. A module that did not answer in the last read keeps its values from before: its
+8 says how old they are, and its bit in 0x1307 is clear.

**Serial numbers**: module m at 0x1700 + (m - 1) × 8, 16 ASCII characters, two a register (the
first in the high byte); 0 until a read with 2.

Notes:
- Read the modules after the state says 2 or 3. While a read is busy the registers may change
  between two requests, and the two words of the error code could then come from two answers.
- Wait for the end of a read before the next write. A write while a read is busy asks for one
  more read after it (10 seconds later), and the state stays 1 until that one has finished: a
  client that writes every few seconds without waiting sees "done" only for moments. Nothing
  is lost by it: the counter 0x1302 and the ages still tell what is new.
- State 5 does not end the request: it is served when the battery talks CAN again (or the
  battery type becomes Pylontech).
- Write only register 0x1300. A request that writes more registers starts the read and then
  fails with exception 2 on the next one. A write to any other register of these ranges gives
  exception 2; there is no lock by the Work Mode menu (this is not a setting).
- With *Per-Module Details* open on the screen, a read is served by the screen's own requests:
  the battery sees no more than the screen asks for.
- A read that a client started cannot be cancelled; it ends by itself after at most 3 seconds
  from the request (another 3 for the serial numbers).

## Remote control: functions 0x42 and 0x49

This is the interface for controlling the battery from outside (Sofar calls it "passive mode").
The commands only act while the work mode is **Passive** (menu, or register 0x1200 = 3).

Request: `addr 42 CMDhi CMDlo VALhi VALlo CRC` (8 bytes). VAL is a signed 16-bit value.

Reply (7 bytes): `addr 42 02 <reasons> <result> CRC`. Read as one 16-bit value: high byte =
reasons, low byte = result. Address 0x88: carried out, no reply.

### Commands

| CMD | Name in the source | VAL | Effect |
|---|---|---|---|
| 0x0100 | `SOFAR_FN_STANDBY` | `0x5555` (`SOFAR_PARAM_STANDBY`) | standby, power 0 |
| 0x0101 | `SOFAR_FN_DISCHARGE` | W, 0..3000 (more = 3000) | discharge at that power |
| 0x0102 | `SOFAR_FN_CHARGE` | W, 0..3000 (more = 3000) | charge at that power |
| 0x0103 | `SOFAR_FN_AUTO` | target grid power in W, -9999..9999: + = discharge (to the grid side), - = charge; `0x5555` = 0 W | automatic: the inverter regulates the grid power (CT) to the target |
| 0x0104 | `SOFAR_FN_REMOTE_TIMEOUT` | s, < 9999; -1 (`0xFFFF`) = off | **[not in Sofar's documents]** remote timeout, saved (default 60 s); also outside Passive |
| 0x0105..0x011A | `SOFAR_FN_BAND_*`, `_BEFORE_*`, `_DURING_*`, `_WINDOW_*` | 32-bit values in two commands, high word first | **[not in Sofar's documents]** power band and time-window set-points |
| 0x011B | `SOFAR_FN_CTRL_STATE` | 0..2 | **[not in Sofar's documents]** control state of the band mode |
| 0x2201 | `SOFAR_FN_HEARTBEAT` | `0x2202` (`SOFAR_PARAM_HEARTBEAT`); also `0x5555` **[not in Sofar's documents]** | keeps the remote control alive; also outside Passive |

Unknown commands give result 4. The set-points, their ranges and side effects are described in
detail in [firmware/docs/passive_commands.md](../firmware/docs/passive_commands.md).

Sofar's examples (address 1): standby `01 42 01 00 55 55 87 56`, discharge 1 kW
`01 42 01 01 03 E8 29 47`, charge 1 kW `01 42 01 02 03 E8 D9 47`, heartbeat
`01 49 22 01 22 02 1E DD`, heartbeat to all inverters `88 49 22 01 22 02 01 84` (no reply).

### Result (low byte)

| Value | Name | Meaning |
|---|---|---|
| 0 | `SOFAR_LO_BYTE_ACCEPT` | accept |
| 1 | `SOFAR_LO_BYTE_INVALID_MODE` | invalid mode ("check the work mode on the screen"): not Passive; nothing changed |
| 2 | `SOFAR_LO_BYTE_CRC_FAIL` | CRC failed; nothing changed |
| 3 | `SOFAR_LO_BYTE_BUSY` | busy ("check the status byte"): the mode **was taken over**, but the battery cannot follow it now; see the reasons. Also: a set-point out of range (not stored) |
| 4 | `SOFAR_LO_BYTE_INVALID_DATA` | invalid data: bad value or unknown command; nothing changed |

The names and meanings of 0..4 and of the reason bits 0x01..0x08 are Sofar's (passive mode
document); "mode taken over" on BUSY is what the firmware does.

BUSY is not a refusal: after a charge command answered with 3 the inverter is in passive charge
mode and starts charging as soon as the reason goes away. A client should not keep resending.

When does a charge / discharge command get BUSY:

| Command | Sofar's firmware | Community Edition |
|---|---|---|
| charge | battery full (status bit 6) | also: high-cell protection, Pause Battery Current, the rest of Soft charge, Cell Temp Protection **[CE]** (no reason bit for the last: register 0x1278 bits 0x80 / 0x100) |
| discharge | battery empty (status bit 7), or discharging blocked | also: low-cell protection, Pause Battery Current **[CE]** |

### Reasons (high byte)

Bit field, `SOFAR_BUSY_HI_BYTE_REASON_*`. Sent with every reply of 0x42 and 0x49, whatever the
result.

| Bit | Name | Source | Meaning |
|---|---|---|---|
| 0x01 | `..._CHARGE_ENABLED` | DSPs | charging allowed |
| 0x02 | `..._DISCHARGE_ENABLED` | DSPs | discharging allowed |
| 0x04 | `..._BAT_FULL_CHARGE_DISABLED` | DSPs | battery full, charging blocked |
| 0x08 | `..._BAT_EMPTY_DISCHARGE_DISABLED` | DSPs | battery empty, discharging blocked |
| 0x10 | `..._BAT_CELL_PROTECT_HIGH` | **[CE]** | a cell is too high: charging held at 0 A |
| 0x20 | `..._BAT_CELL_PROTECT_LOW` | **[CE]** | a cell is too low: discharging held at 0 A (not during EPS operation) |
| 0x40 | `..._BAT_PAUSED` | **[CE]** | *Pause Battery Current* holds both directions |
| 0x80 | `..._BAT_SOFT_REST` | **[CE]** (from CE 1.5) | Soft charge: the battery rests after a full charge, charging held at 0 A until the SOC has dropped ([pylontech-charging.md](pylontech-charging.md#the-rest)) |

Bits 0x01..0x08 are the status byte of the DSPs shifted right by 4 (`g_invStatus[0x42] >> 4`).
They come in every reply, in every work mode, for both directions.

The Community Edition's bits 0x10..0x80 **[CE]** follow a stricter rule
(`CE_PassiveReasonBits`, `firmware/src/app/passive_ctrl.c`):

- only in the work mode Passive (otherwise 0);
- only for the direction the passive mode asks for, **after** the command of the request has
  been applied. A hold of the other direction does not stop what the inverter was told to do,
  so it is not reported:

| Passive mode after the command | Bits that can be set |
|---|---|
| standby (0) | none |
| discharge (1), band discharge (6) | 0x20 low cell, 0x40 paused |
| charge (2), band charge (5) | 0x10 high cell, 0x40 paused, 0x80 Soft charge rest |
| auto (3), band (4), band auto (7) | 0x10, 0x20, 0x40, 0x80 |

Examples: high-cell protection active, a discharge command → result 0, no 0x10. The same with
a charge command → result 3, reasons 0x10. A heartbeat (0x49) reports the bits for the mode that
is already set.

The inverter's home screen shows the same state ("Charge (high cell)", "Disch. (low cell)",
"Standby (paused)"); the display and the reply use one rule.

### Heartbeat: function 0x49

Request: `addr 49 22 01 22 02 CRC` (command 0x2201, value 0x2202). Reply as for 0x42. Sofar:
at most once a second, at least once a minute.

The handler passes CMD and VAL of the frame to the same command interpreter as 0x42, so a 0x49
frame with another command would carry that command out. Only use it for the heartbeat.

### Remote timeout

**[not in Sofar's documents]** (Sofar's document only asks for a heartbeat at least once a
minute.) In the work mode Passive, the inverter counts seconds without any accepted request on
this port (any function counts, not only the heartbeat). After the remote timeout (command
0x104, default 60 s, saved in the EEPROM) the passive mode falls back to **standby** (on models with an F as
the fourth character of the serial number the work mode goes back to the one before Passive, or to Auto
after a restart or a Run Once; Timing then uses its saved
windows). `0xFFFF` switches the
timeout off. A client that controls the battery should send a heartbeat or a read at least every
timeout / 2 (a read every few seconds is enough).

### After a restart

The passive mode is not saved: after every restart (power cut, firmware update, the inverter's own
daily restart in standby or fault) the inverter is in the work mode Passive with the passive mode
**standby**, set-points 0. This is Sofar's design (the state starts from the image's initial data).
A client must send its mode again. It can see a restart from:

- the uptime registers 0x1270 / 0x1271 going down **[CE]** (exact, any mode);
- register 0x122F (control state) reading 3 while it last set auto (0): 3 is its value after a
  restart. Works on Sofar's firmware too, but 3 also follows standby / charge / discharge commands,
  and the remote timeout changes the mode without changing 0x122F;
- reads failing for more than a few seconds and then working again (indirect).

### The same commands as registers

Registers 0x1211..0x122F written with function 0x10 run the same commands; 0x1219..0x122F hold
the 32-bit set-points (high word in the odd register, written first in the same request).

| Reg | Command |
|---|---|
| 0x1211 | 0x2201 heartbeat |
| 0x1212 | 0x100 standby |
| 0x1213 | 0x101 discharge |
| 0x1214 | 0x102 charge |
| 0x1215 | 0x103 auto |
| 0x1216 | 0x104 remote timeout |
| 0x1219..0x122E | 0x105..0x11A |
| 0x122F | 0x11B control state |

The register path reports a held command as exception code 7 **[CE]** instead of BUSY, and has
no reason byte. Read the set-points back with function 0x03.

## Setting the clock: function 0x02

Only from address **0x88**, never answered:

```
88 02 50 00 00 03 ss mm hh DD MM YY CRC      (BCD: seconds, minutes, hours, day, month, year % 100)
```

An invalid time is ignored. A new day or month starts the energy counters of that period, as at
midnight. Since 0x88 reaches every inverter, all inverters on the bus take the time.

## Service functions

Short notes on the functions not meant for clients.

- **0x01** (from 0x88): commands over the internal link to the DSPs.
- **0x04**: registers 0x1000..0x10CF = DSP parameter blocks 0x30..0x3B (16 registers each; the long ones more: 0x1060 25, 0x1080 27, 0x10B0 19),
  0x2000..0x200F device info (above), 0x3000..0x301F block 0x3A, 0x3100 block 0x39. **[CE]** At
  most 97 registers per request; more get no reply (Sofar's firmware wrote behind its reply
  buffer from 98 registers on).
- **0x13** / **0x07**: write those DSP blocks; 0x10B0 is the battery settings block (also stored
  by the ARM, battery type looked up, BMS links restarted): send all 19 words (the last is not used), word 0 = type code (as the battery type, but 0x100 for
  DEFAULT), word 9 = EPS and word 10 = on-grid Discharge Depth. **[CE]** Less than 18 words, an unknown type code or a depth
  above 100 % gets no reply and changes nothing; the other words are not checked.
- **0x39**: sets the own address (no reply; the next request must use the new address).
- **0x40**: country code (some codes are refused depending on the serial number).
- **0x41**: EPS mode, as register 0x1240.
- **0x50 / 0x51**, **0x60**: energy history, settings blocks, SD card log records.
- **0x61..0x63**: Sofar's extended data areas (BMS and battery data, records).

## Statistics on the screen

**[CE]** *Community Extras → System Information*, page 4 (Up once from page 1, or Down three times),
counts what the inverter receives on this port. It helps when a client (a Wi-Fi bridge, a
home-automation adapter) says the inverter does not answer: the page tells a request that never
arrived from one that was answered. It is on the screen only (no registers), live (it is redrawn every
second), and counts from the start; **OK sets every counter to 0** (the bus guard count on page 3 stays).

```
RS485   OK: reset   4 of 4
Answered             12345
Bad CRC / shifted      2/1
Broken frames            3
Line errors              0
Other bytes             37
Slowest reply        30 ms
Longest gap         170 ms
Last request       2 s ago
```

| Row | What it counts |
|---|---|
| Answered | Requests that were answered (a reply was sent; an exception reply counts too). Sofar's service functions 0x01, 0x04, 0x07, 0x08, 0x13, 0x31 and 0x32 are carried out a moment later by another part of the firmware (which also sends their reply, where they have one) and are not counted here (they do count for *Last request*). |
| Bad CRC / shifted | Requests for this inverter with a wrong CRC: not carried out, and not answered (except a write, function 0x10, which gets an error reply, and functions 0x42 / 0x49, which get result 2). The second number is the part of them that **looks shifted by one byte**: the frame began with 0x00 or 0x88 instead of the address, or with the address twice. The inverter also takes 0x00 (broadcast) and 0x88 as the start of a frame, so a single noise byte read as 0x00 just before a request makes it one byte late, and it is lost. A likely count, not a proof. |
| Broken frames | Frames that stopped in the middle (nothing more for half a second), also a single stray byte that reads as a frame start (0x00, 0x88 or the address); or frames that announced more than 120 bytes after their first 6. |
| Line errors | Bytes the serial port received damaged (framing, parity, a break, an overrun), and bytes lost because the receive buffer was full. |
| Other bytes | Bytes that start no frame for this inverter: requests for another address, another device on the bus, noise, the rest of a shifted frame. |
| Slowest reply | The longest time from the last byte of a request to its reply, in steps of 10 ms. Function 0x60 (reads the SD card) is left out. `--`: nothing answered yet. A single request on the 160 ms looks (see [Reply time](#framing-and-crc)) sets it to up to about 170 ms. |
| Longest gap | The longest time between two of the RS485 task's regular 160 ms looks at the port (normally 160 ms; the extra looks after a request do not count). A write to the settings, a function 0x60 (it reads the SD card) or a line of the SD Card Event Log can make it longer, and so can the start-up: press OK to start from a clean count. |
| Last request | Seconds since the last request for this inverter with a right CRC (hours after 99,999 s); `none yet` after a start. OK does not change it. With *Meter Control* on, it reads `Port energy meter`: the port then polls the energy meter and the inverter answers no requests. |

**What is normal.** *Answered* grows with every request of the client. *Slowest reply* is normally up to
40 ms with one client alone on the bus, up to about 170 ms on a shared bus or after a request that
came while another device was talking ([Reply time](#framing-and-crc)), *Longest gap* 160 to 170 ms, a little more
for a moment while the SD Card Event Log writes a line. Clients that wait 400 ms or more for a reply are
not affected by such delays. *Bad
CRC*, *Broken frames* and *Line errors* stay at 0 or grow very slowly; a few right after a client starts
or a cable is plugged in are harmless. *Other bytes* is 0 when the inverter is alone on the bus with one
client. On a shared bus the other devices' traffic raises *Other bytes*, and also *Bad CRC*, *shifted*
and *Broken frames* (their bytes can look like the start of a frame for this inverter).

**Reading it when a client reports no answer.**

- *Last request* grows and *Answered* stands still: no request arrives. The client stopped asking, or
  the wiring (A/B swapped, no common ground) or its settings (9600 baud, 8N1, the address) are wrong.
- *Answered* grows and *Slowest reply* stays low: the inverter answers in time; the answers are lost on the
  client's side (its RS485 adapter, its reading of the reply, or its network).
- *Bad CRC* and *shifted* grow together: noise on the line spoils the start of requests (termination,
  shielding, ground, cable length).
- *Line errors* or *Bad CRC* grow on their own: noise, or a wrong baud rate or format.
- *Other bytes* grows and *Last request* says `none yet`: there is traffic, but none for this
  inverter's address.
- *Slowest reply* or *Longest gap* high: the inverter answered late; please report it with the numbers.

## Differences from Sofar's firmware

Everything else on this port behaves as in Sofar's V3.64.

| | Sofar V3.64 | Community Edition |
|---|---|---|
| Reason bits 0x10..0x80 in the replies of 0x42 / 0x49 (bits 4..7; Sofar's document defines only bits 0..3) | never set | set for the Community Edition's cell protections, the pause and the rest of Soft charge, by the direction rule above |
| Charge command (0x42, CMD 0x102) while the high-cell protection, the pause, the rest of Soft charge or Cell Temp Protection holds charging | no such holds | result 3 (BUSY), mode still taken over (Cell Temp has no reason bit) |
| Discharge command (0x42, CMD 0x101) while the low-cell protection or the pause holds discharging | no such holds | result 3 (BUSY), mode still taken over |
| The same via registers 0x1213 / 0x1214 | no such holds | exception 7, mode still taken over |
| Function 0x38 with more than 100 bytes | stored past the end of the block | refused, no reply |
| Function 0x13 to block 0x10B0 with less than 18 words, an unknown type code or a Discharge Depth above 100 % | taken into the controller, also when the DSPs refused it | no reply, nothing changed; the controller takes the values only after the DSPs did |
| Function 0x37 after a block of exactly 100 bytes (or a stored length > 100) | overwrote RAM with 0xFF; the port stopped answering | correct reply |
| Meter Control after an update from V3.40 or older | setting read from the wrong EEPROM place: the port could stay a meter master and never answer | read correctly |
| Reply time ([Framing and CRC](#framing-and-crc)) | 0..160 ms after the request | 10..40 ms once the line is quiet (one client), the 160 ms looks on a busy bus |
| Function 0x60 with no SD card, or while an SD card update has the card | no card: tried the card for about a second, and the port stood still; update: read the card in the middle of it | no answer |
| Function 0x10 write whose byte count and first data byte equal the CRC of its first 6 bytes | taken for a clock read: not written, not answered | written as any write |
| Registers 0x1200, 0x1600, 0x1601: several writes within one second | the newest reached the DSPs first (0x1601 before 0x1600; of two 0x1200 writes the older mode stayed) | in the order written |
| Register 0x211 (battery temperature) below 0 °C, Pylontech on CAN | about 6548 | the right negative value |
| Register 0x1264 | the panel type | the same value; shown on the *System Information* screen as *Screen setup* v1 / v2 |
| Registers 0x1270 / 0x1271 (uptime) | exception 0x83 / 2 | seconds since the start |
| Register 0x1272 (RS485 bus guard count) | exception 0x83 / 2 | 0, or how often the guard freed the bus |
| What the port receives | not shown | counted on the screen, [statistics](#statistics-on-the-screen) |
| Registers 0x1273..0x128F | exception 0x83 / 2 | version, free heap, cell voltages, protection state (0x1278, bits up to 0x100), Soft charge, Timing Mode (0x1282..0x1287, writable), why it restarted (0x1288, 0x1289), Cell Temp limits (0x128A); unused ones 0 |
| Registers 0x1300..0x130F, 0x1500..0x15FF, 0x1700..0x177F | exception 0x83 / 2 | per-module data of a Pylontech stack ([above](#pylontech-modules-per-module-data)) |
| The port after months of use | could stop answering until a restart (driver left on, or the RS485 task lost) | both causes fixed; a guard below them ([in depth](two-bugs-in-depth.md#rs485-silent-until-a-restart)) |
| Function 0x04 with more than 97 registers | wrote behind the reply buffer | no reply |
| Another request while 0x01, 0x04, 0x07, 0x13, 0x31 or 0x32 is being carried out | could change the table sent to the DSPs, mix the two replies, or give a write (0x10) that was half received a false exception | the first is carried out unchanged, its reply is left out; the newer one is handled as usual ([above](#physical-layer-and-settings)) |
| Work mode 2 (Timing) through 0x1200 with overlapping windows | refused (exception 3) | refused too, unless one of them is switched OFF; window 3 counts too; a window that is OFF is standby in its time |
| Work mode 2 (Timing) through 0x1200 without writing all of 0x1201..0x1206 | the others came from the display's editor: 0 after a start, or old values, which replaced the saved ones | the others stay as saved |
| Sofar's serial update, 0x0438 / 0x0439 | accepted | refused with exception 7 unless *Updates by Wi-Fi* is on; with the Wi-Fi Link cut an update started this way is dropped ([details](wifi-interface.md#community-extras--wi-fi-module--updates-by-wi-fi)) |
| Timing windows 1 and 2 (0x1201..0x1206) | always a charge and a discharge window | Charge, Discharge or Auto each (0x1283); a third window (0x1284..0x1286) |

The cell protections, the pause, the rest of Soft charge and Cell Temp Protection (charging
only) hold the battery current at 0 A through the battery limits;
they are not a work mode and do not change the work mode register 0x1200. While the Community
Edition holds discharging at 0 A (pause, low cell, and 15 s after), it tells the DSPs
that EPS is off, and the pause cannot be switched on during EPS operation: the two exclude each
other. Register 0x1240 still shows the user's EPS setting.

## Names in the source

| What | Where |
|---|---|
| Addresses, results, reasons, commands, passive modes | `firmware/include/me3k_enums.h` (`MODBUS_ADDR_*`, `SOFAR_LO_BYTE_*`, `SOFAR_BUSY_HI_BYTE_REASON_*`, `SOFAR_FN_*`, `SOFAR_PARAM_*`, `PASSIVE_MODE_*`) |
| Receive, dispatch | `firmware/src/app/uart0_rx.c` (`Rs485_RxFrame`), `modbus_dispatch.c` |
| Function 0x03 / 0x04 | `modbus_fn04.c`, `modbus_sofar_fn2.c`, `modbus_readholding.c` |
| Function 0x10 | `modbus_fn10.c`, `modbus_writeregs.c`, `modbus_writeholding.c` |
| Statistics on the screen, fast wake, bus guard | `firmware/gcc/port/ce_rs485.c` (`CE_Rs485_*`); page 4 is `CE_Rs_Draw` in `ce_menu.c` |
| Functions 0x42 / 0x49 and the commands | `modbus_sofar_fn.c`, `passive_ctrl.c` |
| Function 0x02 | `modbus_settime.c` |
| Other Sofar functions | `modbus_sofar_fn.c`, `modbus_sofar_fn3.c`, `sofar_fn61.c`, `sofar_fn63.c` |
| Live data from the DSPs | `ilink_exchange.c` |
| Per-module data (0x1300..) | `firmware/gcc/port/ce_menu.c` (`CE_Mb_*`, `CE_Mod_Request`, `CE_Mod_Record`), registers `CE_REG_MOD_*` in `me3k_enums.h` |
| Meter master | `meter.c`, `meter_ctrl.c` |

The emulator has an RS485 client tab that speaks this protocol (`emulator/emu/rs485client.py`),
and the release tests check the reply bytes (`firmware/tools/releasetest.py`, groups `rs485`,
`cells` and `modules`). The client tab can also start a per-module read (*Read modules*) and
shows the modules.
