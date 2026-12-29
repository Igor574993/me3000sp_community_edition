# g_bms (0x2007F49C)

The battery settings and what the BMS reports: 0x44 bytes at RAM address 0x2007F49C. Declared
once, as `Bms_t` in `include/me3k/bms.h`. Until CE 1.3 every file declared its own view (`BmsView_t`,
`BmsData_t`, `u16 g_bms[]`, byte arrays ...); those views were merged into this declaration with
the image byte-identical.

+0x00..+0x19 are the settings of the *Battery Parameter* menu: the menu edits a copy,
`g_batteryTypeSetting`, and `Bat_ApplySettings` copies it back (0x44 bytes). For the battery
types with a BMS, the BMS receivers (`BmsCan_Rx*`, `Pylon_GetAnalog`) overwrite several of them
with what the BMS reports. `.h[]` is the whole block as words: Modbus function 0x13
(`Sofar_Fn13_WriteDspParams`) and the setup wizard index it. Words of unknown use are `xNN`, bytes
`bNN`.

**Rule:** the names in the tables below are the names in the header; `tools/stateflags.py` checks
both ways and that no C file declares `g_bms` itself.

`ILink_Exchange` sends `tempC` as the word it is (`g_bms.h[0x32 / 2]`): it was built with an
unsigned view of it, and the signed member makes GCC load it with a sign (same bytes sent).

## Settings

| Place | Name | Meaning | Set by | Read by |
|---|---|---|---|---|
| +0x00 (u16) | `type` | battery type (`BATTYPE_*`) | `BatType_Load`, `BatType_Default`, `BatParams_FromDsp`, Modbus function 0x13 | everywhere (battery protocol, menus, CE pages) |
| +0x02 (u16) | `capacity` | capacity, Ah (BMS types: from the BMS) | the BMS receivers, `Task09_PeriodicJobs` | `EnergyMode_0`, `SystemInfo_Page` |
| +0x06 (u16) | `maxChargeV` | max charge voltage, 0.1 V | the BMS receivers, `BatParams_FromDsp` | `ILink_Exchange`, `Task09_PeriodicJobs`, `SystemInfo_Page` |
| +0x08 (u16) | `maxChargeA` | max charge current, 0.01 A | | `Bms_SetCurrentLimits`, `BatSet_SendToDsp`, `ILink_Exchange` |
| +0x0A (u16) | `overVProt` | over-voltage protection, 0.1 V | the BMS receivers | `Task09_PeriodicJobs`, `SystemInfo_Page` |
| +0x0C (u16) | `minDischargeV` | min discharge voltage, 0.1 V | the BMS receivers, `BatParams_FromDsp` | `EnergyMode_0`, `ILink_Exchange`, `Task09_PeriodicJobs` |
| +0x0E (u16) | `maxDischargeA` | max discharge current, 0.01 A | | `Bms_SetCurrentLimits`, `BatSet_SendToDsp`, `ILink_Exchange` |
| +0x10 (u16) | `lowVProt` | low-voltage protection, 0.1 V | | `EnergyMode_0`, `SystemInfo_Page` |
| +0x12 (u16) | `depthOffGrid` | discharge depth off-grid, % | `BatParams_FromDsp`, Modbus function 0x13, `BatSet_SendToDsp`, `CE_LowBat_*` | `EnergyMode_0`, `CE_Force_KeepDepth`, `CE_LowBat_*`; the DSPs' stop |
| +0x14 (u16) | `depthOnGrid` | discharge depth on-grid, % | `SetupWizard_Next`, `BatParams_FromDsp`, Modbus function 0x13, `BatSet_SendToDsp`, `CE_LowBat_*` | `EnergyMode_0` through `CE_Depth_OnGrid`, `CE_Force_KeepDepth`, `CE_LowBat_*` |
| +0x16 (u16) | `emptyV` | empty voltage, 0.01 V | | `SystemInfo_Page` |
| +0x18 (u16) | `fullV` | full voltage, 0.01 V | | `SystemInfo_Page` |

## What the BMS reports

| Place | Name | Meaning | Set by | Read by |
|---|---|---|---|---|
| +0x1A (u16) | `perm` | permissions: 1 charge allowed, 2 discharge allowed, 4 the BMS asks for a forced charge | the BMS receivers, `Task09_MinuteJobs` | `EnergyMode_0`, the BMS receivers |
| +0x1A bit 0 | `chgOk` | charge allowed | | `BmsCan_RxType3` |
| +0x1A bit 1 | `disOk` | discharge allowed | | |
| +0x1A bit 2 | `forceChg` | forced charge requested | | |
| +0x1C (u16) | `bmsCapacity` | capacity the BMS reports (or modules x module Ah) | `BmsCan_Init` (0), `BmsCan_RxType3` / `4`, `BatParams_FromDsp` | `Bat_FormatName`, `BatParams_FromDsp` |
| +0x22 (u16) | `cycles` | cycle count | the BMS receivers | `ILink_Exchange` |
| +0x2A (u16) | `alarms` | alarm and protection flags (bits `a0`..`a7` at +0x2A, `b0`..`b4` at +0x2B, protocol-specific) | the BMS receivers | `Modbus_Fn03_ReadRegs`, `Task11_Indicators` (fault LED), `EventLog_CheckChange` |
| +0x2A bit 0 | `a0` `a1` `a2` `a3` `a4` `a5` `a6` `a7` | protocol-specific alarm bits ([pylontech-can.md](../../docs/pylontech-can.md)) | the BMS receivers | |
| +0x2B bit 5 | `noCap` | type 0 battery: no capacity reported yet | `BmsCan_RxType0` | `BmsCan_RxType0` |
| +0x2B bit 6 | `noVer` | type 0 battery: no version reported yet | `BmsCan_RxType0` | `BmsCan_RxType0` |
| +0x2B bit 7 | `newVer` | type 0 battery: a new version was reported | `BmsCan_RxType0` | `BmsCan_RxType0` |
| +0x2C (u16) | `current` | battery current, signed | the BMS receivers | `ILink_Exchange` |
| +0x2E (u16) | `voltage` | battery voltage | the BMS receivers | `ILink_Exchange`, `BmsCan_RxType3` |
| +0x30 (u16) | `soh` | state of health | the BMS receivers | `Modbus_Fn03_ReadRegs`, `Sofar_Fn61_BatteryData` |
| +0x32 (u16) | `tempC` | temperature, 1 C (signed) | the BMS receivers | `ILink_Exchange`, `Pylon_GetAnalog` |
| +0x34 (u16) | `ahChoice` | the PYLON-AH choice, module capacity 0 = 50, 1 = 74, 2 = 100 Ah (EEPROM 0x49); the battery brand menu keeps its selected line in the low byte | `AhChoice_Load` / `_Default` | `BmsCan_RxPylon`, `Menu_BatBrand` |
| +0x36 | `modules` | number of battery modules | the BMS receivers, `BatCan_PollStep` | `BatUpg_Start`, `Sofar_Fn61_BatteryData` |
| +0x38 (u16) | `ver` | BMS software version | `BmsCan_RxType0` | `Sofar_Fn61_BatteryData` |

`x24` is the type code (`k_batTypes[].code`) of the battery block last read from or sent to the DSPs; 0 = none yet, or AMASS, whose code is 0.
It is set by Modbus function 0x13, `BatParams_FromDsp`, `CE_LowBat_ReadBlock` and with a type's defaults (`BatType_CopyName`). `b26` (EEPROM 0x30, `Bms26_Load`), `b37`,
`x3a`..`x3e` and `b40`..`b43` (type 0 battery: name characters, `Bat_FormatName`,
`Sofar_Fn61_BatteryData`) are set and read as listed in the source; their meaning is not known.
