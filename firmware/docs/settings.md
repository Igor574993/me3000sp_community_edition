# User settings: menu -> RAM -> EEPROM

Session 4. Generated detail: `docs\settings_map.md` (`settings`: every editor that uses
the shared number editor `g_numEdit`) and `docs\eeprom_map.md` (`eemap`; both are tools of the
[initial decompilation](../../docs/initial_decompilation/tools.md)). Menu
mechanics: `docs\menu.md`; EEPROM layout: `docs\eeprom.md`.

## The number editor
`g_numEdit` (0x20081C14): `+0` max, `+4` min, `+8` value, `+0xC` decimals, `+0xE`/`+0xF`
screen column/row, `+0x10` option texts (list editors), `+0x14` unit string, `+0x18` apply
callback. The screen fills it, installs `NumEdit_Ok` / `NumEdit_UpDown` (or its own OK handler)
and draws with `NumEdit_Step(col, row, mode, ...)` (0 up, 1 down, 2 confirm, 4 draw). The apply
function copies `g_numEdit.value` into the setting, calls the setting's save function
(Eeprom_Write to A and A+0x4000) and shows `Msg_SetOk` (or `Msg_SetDisabled`).

## Settings (Menu_Settings items)
| Item | RAM | EEPROM | Range / meaning |
|---|---|---|---|
| Battery Parameter -> brand | `g_bms` (68 B), edited in `g_batteryTypeSetting` | type: 0x31 (u16, `BatType_Save`); the other fields: only in the DSPs (parameter 0x3B), read at the start | type code, see battery_types.md |
| Set Country | `g_countryCode` | 0x28 | 0..129 |
| Set Communication -> Addr. | `g_modbusAddr` | 0x29 | 1..99 |
| -> Baudrate / Parity / Databits / Stopbits | `g_rs485Cfg` (+0 baud u32, +4 parity 0..2, +5 databits-5, +6 stopbits-1) | 0x1380 (12 B) | 9600, 19200, 38400, ... |
| Set Language | `g_language` | 0x1A | 0 Chinese, 1 English, 2 Italian, 3 German, ... |
| Set EPS Mode | `g_epsMode` (0x55 on, 0xAA off) | 0x35 | on/off |
| Set EPS Changeover Time | `g_epsChangeoverTime` (u16) | 0x38 | 1..600 |
| Logic interface | `g_logicIf` (0x55 on / 0xAA off) | 0x3A | on/off |
| Work Mode Set | `g_storageMode` | 0x3E | 0 Auto, 1 Time-of-use, 2 Timing, 3 Passive, 4 Peak Shaving; 5 Run Once (Community Edition) |
| -> Time-of-use rules | `g_touSchedule` (4 x 36 B: From, To, SOC, Charge, Effective date, Weekday) | 0x1200 + 36n | |
| -> Timing Mode, windows 1 and 2 | `g_timingCfg` (6 x 6 B) | 0x2010 + 2n | |
| -> Timing Mode, Window OFF / Charge / Discharge / Auto (Community Edition) | `s_tmOn` (bit n window n + 1 ON), `s_tmType` (bit n set: window n + 1 discharges; bit n + 4: Auto) | 0x3E40 (8 B record) | a window that is OFF is standby in its time |
| -> Timing Mode, window 3 (Community Edition) | `s_tm3` (start, end BCD; power W) | 0x3E80 (8 B record) | OFF until switched on |
| -> Run Once Mode (Community Edition) | `s_roDir`, `s_roPower`, `s_roMin`, `s_roSoc`, `s_roThen`, `s_roPrev`, the run's state and end | 0x3EA0 (16 B record) | Charge, 500 W, 1:00, no stop SOC, Then back to the previous mode |
| Community Extras -> Wi-Fi Module -> Wi-Fi Link (Community Edition) | `s_wfCut` | 0x3E90 (8 B record) | not cut; cut = nothing answered or sent on UART0, no serial update |
| Community Extras -> Wi-Fi Module -> Updates by Wi-Fi (Community Edition) | `s_wfUpd` | 0x3EC0 (8 B record) | off; off = 0x0438 / 0x0439 refused (exception 7), no serial update; settings writes from the Wi-Fi module refused too (`CE_Wifi_Dispatch`) |
| Community Extras -> Easy Password Entry, Pylontech Batteries (Cell Volt / Cell Temp Protection, Soft Charge, Low Battery Limits: Force charge at SOC), Pause Battery Current, SD Card Event Log, CAN 0x305 Values (Community Edition) | see `eeprom.md`, Community Edition | 0x3E00, 0x3E10, 0x3EB0, 0x3E50 (+ 0x3E60 the rest), 0x3ED0, 0x3E30, 0x3E20, 0x3E70 (8 B records) | see there |
| -> Peak Shaving: Charge / Discharge Threshold | `g_peakShave` {u16 chargeThresh, dischargeThresh} | 0x130D (4 B) | 100..2500 W; then WorkMode_Set(4) |
| Set ForceCharge Enable / Time | `g_forceChargeEn` (0x55 on, 0xAA off); `g_forceChargeTime` u16[4] (editor table `g_forceChargeTimeEdit`) | 0x13BB; time 0x2020.. | |
| CTpv Scale Factor | `g_ctpvScale` (x100) | 0x130B | 1.00..5.00 |
| CT Direction | `g_ctDirection` (also sent to the DSP: internal link cmd 1) | 0x1311 | 0/1 |
| CT Calibration | `g_ctCalib` | 0x13B1 | 0..300 |
| Meter Control | `g_meterCtrl` (0x55 = external meter: Task13 polls it on RS485; 0xAA = off: Task07 runs the Modbus slave on that port) | 0x1307 | on/off |
| Anti Reflux Control / Reflux Power | `g_antiRefluxEn`, `g_antiRefluxPower` (u16 W) | 0x1303, 0x1301 | power 0..3100; every change sends both limits to the DSP (internal link cmd 3: power BE, `AA AA` = off) |
| Hard Anti Reflux Control / Hard Reflux Power | `g_hardRefluxEn`, `g_hardRefluxPower` | 0x1306, 0x1304 | 0..3100 |
| PCC Limit Scheme Config (UK G100-style) | `g_pccCfg` | 0x13BD.. (one byte per field) | see below |
| Auto Test -> PF Time Setting | `g_pfTime` (u16, 4 digits in `g_digitEdit`) | 0x3B | 0..1000 |
| Auto Test -> QV Time Setting | `g_qvTime` (2 BCD digits in `g_digitEdit2`) | 0x3D | 0..30 |
| Auto Test -> Control 81.S1 | `g_ctrl81S1` -> DSP parameter 0x32 byte 1 (`DspParam_Read/Write`) | (DSP) | |

## Battery parameter record (`g_bms`, 68 bytes; edit copy `g_batteryTypeSetting`)
| Off | Field (menu text) | Scale / limits from the editors |
|---|---|---|
| +0 | type code (u16) | battery_types.md |
| +2 | Battery Capacity | < 1000 Ah |
| +6 | Max Charge(V) | x0.1 V, editor between Min Discharge(V)+1 and Over(V)Protection-1; apply <= 58.9 |
| +8 | Max Charge(A) | x0.01 A, 0..65.00 |
| +0xA | Over(V)Protection | x0.1 V, <= 59.3 |
| +0xC | Min Discharge(V) | x0.1 V; apply 47.0..52.0 (types 0..5) / 43.5..54.0 |
| +0xE | Max Discharge(A) | x0.01 A, 0..70.00 |
| +0x10 | Low(V)Protection | x0.1 V; apply 46.0..54.0 (types 0..5) / 42.5..54.0 |
| +0x12 / +0x14 | Discharge Depth off-grid / on-grid | 0..90 %, edited on-grid first; PYLON (not Trina) 0..95 minus Force charge at SOC (80 by default); also in Community Extras, Low Battery Limits, which changes only these two words of the block (words 1 and 5 too if the over-voltage protection there is not a possible setting, [dsp.md](dsp.md)) |
| +0x16 | Empty Discharged(V) | x0.01 V, 42.50..54.00 |
| +0x18 | Full Charged(V) | x0.01 V, 47.01..58.90 |
| +0x26 | (EEPROM 0x30, 1 byte) | |

## PCC limitation record (`g_pccCfg`)
| Off | Field | Range |
|---|---|---|
| +0 | bit0 PCC Limit bit, bit1 Lock enable bit, bit4 locked (edits refused), bit5 reset flag | |
| +3 | current export limit | 1..100 % |
| +4 | current import limit | 1..100 % |
| +5 | current limit time | 1..255 s |
| +6 | current protect time | 1..255 s |
| +7 | Device type | 0/1 (1 = non-domestic) |
| +8, +9 | reset / lock-clear flags | |
| +0x10.. | date fields used by `Pcc_Process` (1-day and 30-day constants) | |
