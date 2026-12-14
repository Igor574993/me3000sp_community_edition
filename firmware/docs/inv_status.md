# g_invStatus (0x100014D6)

The inverter's state as the DSPs report it, and the fault bits of the ARM board: 0x66 bytes at RAM
address 0x100014D6. Declared once, as `InvStatus_t` in `include/me3k/inv_status.h`. Until CE 1.3
every file declared its own view (byte arrays with a few named words, `u16` arrays, typedefs
named `Status14d6_t`, `StatusView_t`, ...); those views were merged into this declaration with
the image byte-identical.

Most words are copies of Modbus info registers: `ILink_Exchange` decodes the DSPs' answer into
`g_mbInfoRegs` (register 0x200 + n at `g_mbInfoRegs[n]`) and copies words from there. The
registers: [rs485-modbus.md](../../docs/rs485-modbus.md). Words of unknown use are `xNN`, unused
gaps `rNN` (NN = offset); a word whose bits are used is a union of `.w` and its bits, `.byte` is
its low byte.

**Rule:** the names in the tables below are the names in the header; `tools/stateflags.py`
checks both ways and that no C file declares `g_invStatus` itself.

The signed words (`gridPower`, `battI`, `pvPower`, `invPower`) are written with `INV_SET_WORD`
in `ILink_Exchange` and `InfoRegs_LoadStartValues`: these two were built with the words unsigned, and
storing into a signed member would make GCC load the register value with a sign (same values,
other instructions).

## Words

| Place | Name | Meaning | Set by | Read by |
|---|---|---|---|---|
| +0x00 (u16) | `state` | reg 0x200 running state (`INVSTATE_*`) | `ILink_Exchange` (copy of 0x200..0x205), `EventRec_Load` | the home screen, the daily restart, the auto test, the CE pages, ... |
| +0x02 (u16) | `fault1` | reg 0x201 fault list 1; bits `f2`, `f3`: with the grid voltage below 50 V the frequency reads 0 | `ILink_Exchange`, `EventRec_Load` | `Task11_Indicators`, `EventLog_CheckChange`, `BatUpg_Start` (`f1`) |
| +0x04 (u16) | `fault2` | reg 0x202 fault list 2; `fault3` .. `fault5` (+0x06 .. +0x0A) the same for 0x203..0x205 | as `fault1` | as `fault1` |
| +0x06 (u16) | `fault3` | reg 0x203 | | |
| +0x08 (u16) | `fault4` | reg 0x204 | | |
| +0x0A (u16) | `fault5` | reg 0x205 | | |
| +0x18 (u16) | `gridPower` | reg 0x212 feed in / out power, + = export; W here, the DSPs' value (the register: divided by 10, 0.01 kW) (signed) | `ILink_Exchange` | `Home_Draw`, `Info_DrawGridPower` |
| +0x1C (u16) | `gridFreq` | reg 0x20C grid frequency, 0.01 Hz | `ILink_Exchange` | the auto test, `Info_DrawGridFreq` |
| +0x1E (u16) | `gridV` | reg 0x206 grid voltage, 0.1 V | `ILink_Exchange` | the auto test, `BatUpg_Start`, `Info_DrawGridVoltage` |
| +0x20 (u16) | `gridI` | reg 0x207 grid current, 0.01 A | `ILink_Exchange` | `Info_DrawGridCurrent` |
| +0x22 (u16) | `gridBV` | reg 0x208..0x20B: grid B / C voltage and current (`gridBV`, `gridBI`, `gridCV`, `gridCI`), three-phase models | `ILink_Exchange` | |
| +0x24 (u16) | `gridBI` | | | |
| +0x26 (u16) | `gridCV` | | | |
| +0x28 (u16) | `gridCI` | | | |
| +0x32 (u16) | `pvToday` | PV energy today as the DSPs count it, 0.01 kWh | `ILink_Exchange`; cleared by `Energy_ClearToday`, `SoftClock_Tick` (new day), `Task06_InternalLink` | the energy log and totals |
| +0x36 (u16) | `battTempC` | reg 0x211 battery temperature, 1 C (signed): the BMS value for BMS battery types, else the DSPs' | `ILink_Exchange`, the BMS receivers (`BmsCan_Rx*`, `Pylon_GetAnalog`) | `Info_DrawBattTemp`, `ILink_Exchange` |
| +0x38 (u16) | `innerTempC` | reg 0x238 inner temperature, 1 C | `ILink_Exchange` | |
| +0x40 (u16) | `wait` | reg 0x22A countdown (reconnect wait) | `ILink_Exchange` | `Home_DrawStatus`, CE status texts |
| +0x42 (u16) | `alerts` | reg 0x22B alert message | `ILink_Exchange` (copy), `EventRec_Load` | `Sofar_Fn42_PassiveCmd`, `Sofar_Fn49_Heartbeat` (`.byte >> 4`), `Task11_Indicators` |
| +0x44 | `b44` | sent to the DSPs by `ILink_Hello` | | `ILink_Hello` |
| +0x46 (u16) | `armFaults` | reg 0x242 faults of the ARM board (IDs 91..106: bit N = ID 91 + N) | the bits below, `EventRec_Load` | `Modbus_Fn03_ReadRegs` (masked 0xFF5F for some battery types), `ILink_Exchange` (sent to the DSPs), `Task11_Indicators`, `EventLog_CheckChange` |
| +0x50 (u16) | `battI` | reg 0x20F battery current, + = charge, 0.01 A (signed) | `ILink_Exchange` | `Home_Draw`, `Info_DrawChargeCurrent` / `Neg` |
| +0x52 (u16) | `todayB` | the DSPs' second energy-today counter (with `g_energyTotalB`) | `ILink_Exchange` | the energy log and totals |
| +0x54 (u16) | `todayC` | the third (with `g_energyTotalC`) | `ILink_Exchange` | the energy log and totals |
| +0x56 (u16) | `battV` | reg 0x20E battery voltage, 0.1 V (the register carries 0.01 V) | `ILink_Exchange` | `EnergyMode_0`, `ForceCharge_Request`, `Task09_PeriodicJobs` |
| +0x58 (u16) | `soc` | reg 0x210 battery SOC, 1 % | `ILink_Exchange`, the BMS receivers | `EnergyMode_0` / `_1`, `ForceCharge_Request`, `Info_DrawLevelIcon` |
| +0x5A (u16) | `pvPower` | reg 0x215 generation power; W here (signed; the register: 0.01 kW, sign removed) | `ILink_Exchange` | `Info_DrawPvPower`, `PassiveCtrl_Apply` |
| +0x5C (u16) | `invPower` | reg 0x214 inverter AC power (what goes to / comes from the battery); W here (the register: 0.01 kW) (signed) | `ILink_Exchange` | `Info_DrawInvPower` |
| +0x5E (u16) | `loadPower` | reg 0x213 load power; W here (the register: 0.01 kW) (signed) | `ILink_Exchange` | `Info_DrawLoadPower`, `PassiveCtrl_Apply` |
| +0x60 (u16) | `battCycles` | reg 0x22C battery cycle count (from the BMS for BMS battery types) | `ILink_Exchange`, `BmsCan_RxType5`, `Pylon_GetAnalog` | `Info_DrawBattCycles` |

`x0c`, `x0e`, `x10` (+0x0C..+0x11): only read, by `BatUpg_Start` (no battery update while
`x0c` and `x10` are below 1800, `fault1.f1` is set and `gridV` is at most 500); nothing in the
source writes them.

## Bits

| Place | Name | Meaning | Set by | Read by |
|---|---|---|---|---|
| +0x42 bit 6 | `chargeBlocked` | the DSPs refuse to charge | (DSPs) | `Sofar_ExecPassiveCmd` |
| +0x42 bit 7 | `dischargeBlocked` | the DSPs refuse to discharge | (DSPs) | `Sofar_ExecPassiveCmd` |
| +0x46 bit 3 | `versionMismatch` | ID 94: the version text of a DSP ("V360") differs from the controller's own (`k_fwVersion`) | `ILink_Hello` | |
| +0x46 bit 4 | `eepromFault` | ID 95: the EEPROM is blank or does not keep its marker | `Settings_LoadAll`, `Task09_MinuteJobs`, `Task09_PeriodicJobs` | `Settings_LoadAll`, `Task09_PeriodicJobs` |
| +0x46 bit 5 | `rtcFault` | ID 96: reading the clock chip failed (`Task08_Supervisor` retries) | `Task08_Supervisor`; cleared by `Settings_LoadAll` | `Task08_Supervisor` |
| +0x46 bit 6 | `bmsCommFault` | the BMS does not answer (ID 97 is "InValidCountry" in Sofar's list) | `Task09_PeriodicJobs` | `ILink_Exchange` ([pylontech.md](pylontech.md)) |
| +0x46 bit 7 | `sdFault` | ID 98: SD card fault | `Sd_ReadCsd`, `Menu_StartBmsUpdate` | `ArmUpdate_Start`, `Menu_StartBmsUpdate`, `Task09_PeriodicJobs` |
| +0x47 bit 1 | `uart0Silent` | Wi-Fi module test (DSP parameter 0x39 bit 7): no byte from UART0 for 200 polls | `Task10_Uart0` | |
| +0x47 bit 3 | `meterLost` | the external energy meter does not answer | `Meter_ReplyTimeout`; cleared by `Meter_PollStep`, `Meter_Probe`, `MeterCtrl_Apply` | `Status_DrawIcons` |
