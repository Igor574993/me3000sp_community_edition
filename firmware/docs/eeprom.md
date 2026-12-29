# EEPROM (settings storage)

The full generated table is **`docs/eeprom_map.md`**
(`.\t eemap --md docs\eeprom_map.md` regenerates it after new names; a tool of the
[initial decompilation](../../docs/initial_decompilation/tools.md)).

## Device and access
- I2C EEPROM at device address **0xA0/0xA1**, 16-bit word addresses, up to 0x7FFF used
  (24C256-class, 32 KB). Raw read `Eeprom_ReadRaw` (0x551B8, under `g_mtx0`); `Eeprom_Read`
  (0x22310) retries 3 times (0 = ok); `Eeprom_Write` (0x2246A) writes 64-byte pages, 3 retries,
  verifies.
- The clock chip is on the same two pins (P0.27 / P0.28), so **[CE]** its routines take `g_mtx0` too, and a page write keeps the lock
  for the 5 ms in which the EEPROM stores the page. At midnight Task09 saves the energy bases, not the TIMER3 interrupt.
- **Two copies**: almost every setting is stored at `A` and at `A + 0x4000`. The loader reads
  `A` and falls back to `A + 0x4000`; if both fail it applies a default (e.g. `ProductSN_Default` sets
  `g_productSN` to "SE1ES0..."). The `0x1000..0x10FF` slots have no mirror.
- Each setting has its own small load function (callers of Eeprom_Read, mostly
  0x3D000..0x41C00) and save function (callers of Eeprom_Write, mostly 0x49800..0x4AE00).

## Identified slots
| EEPROM | len | RAM | Meaning |
|---|---|---|---|
| 0x0000 | 8 | - | stamp "P0165195" (from the string "P01651951.1301.1325") |
| 0x0008 | 14 | `g_productSN` | product serial number; first letter selects OEM variants ('T' -> `g_oemTrina`, 'Z' -> AZZURRO battery list) |
| 0x001A | 1 | `g_language` | display language (0 Chinese, 1 English, 2 Italian, 3 German, ...) |
| 0x0028 | 1 | `g_countryCode` | country / grid standard (Set Country, "Invalid Country Code!") |
| 0x0029 | 1 | `g_modbusAddr` | RS485 Modbus address (Set Communication -> Communication Addr.) |
| 0x0031 | 2 | `g_bms` +0 | battery type code (u16, `BatType_Save`) |
| 0x0035 | 1 | `g_epsMode` | Set EPS Mode (0x55 on, 0xAA off) |
| 0x0038 | 2 | `g_epsChangeoverTime` | Set EPS Changeover Time, 1..600 |
| 0x003A | 1 | `g_logicIf` | Logic interface (0x55 on / 0xAA off) |
| 0x003E | 1 | `g_storageMode` | work mode 0 Auto, 1 Time-of-use, 2 Timing, 3 Passive, 4 Peak Shaving; **[CE]** 5 Run Once (Sofar's firmware reads 5 as Auto) |
| 0x0049 | 2 | `g_pylonModuleAh` | Pylontech module size (Ah) |
| 0x0050, 0x0057 | 7 | `0x2007C0A6`, `+0xE` | date/time records (Set Time) |
| 0x0065..0x0071, 0x018F..0x01A7 | 4 | (stack -> `g_runClock+n`, `0x2007C114..`) | cleared by "ClearProd": energy / run counters (not decoded yet) |
| 0x1200 + 36n | 36 | `g_touSchedule[n]` (n < 4) | Time-of-use rules (From, To, SOC, Charge, Effective date, Weekday) |
| 0x1301 / 0x1303 | 2 / 1 | `g_antiRefluxPower` / `g_antiRefluxEn` | Reflux Power (W, 0..3100) / Anti Reflux Control |
| 0x1304 / 0x1306 | 2 / 1 | `g_hardRefluxPower` / `g_hardRefluxEn` | Hard Reflux Power / Hard Anti Reflux Control |
| 0x1307 | 1 | `g_meterCtrl` | Meter Control (0x55 = external meter, 0xAA = off) |
| 0x1308 | 1 | (reserved) | Not used by V3.60 or the CE. Sofar V3.64 keeps a mark here (0x55, +0x5308): without it, its first start sets Meter Control to off. Keep it free |
| 0x130A | 1 | `g_dailyRestartDone` | Sofar's daily restart done today (1), re-armed (0) in 00:00..00:04 (`DailyRestart_Check`) |
| 0x130B | 2 | `g_ctpvScale` | CTpv Scale Factor x100 |
| 0x130D | 4 | `g_peakShave` | Peak Shaving charge / discharge threshold (2 x u16, 100..2500 W) |
| 0x1311 | 1 | `g_ctDirection` | CT Direction |
| 0x1380 | 12 | `g_rs485Cfg` | serial port: +0 baud, +4 parity, +5 databits-5, +6 stopbits-1 |
| 0x1398 | 2 | `g_cmd104Value` | passive-mode command 104 value (`PassiveCmd104_Save`) |
| 0x13A0 | 6 | `g_forceChargeTimers` | three minute counters: in standby (the charge after 24 h), left of that charge, below SOC 95 (a force charge after 30 days); `ForceChargeState_Save`, before the daily restart |
| 0x13B1 | 2 | `g_ctCalib` | CT Calibration |
| 0x13BB | 1 | `g_forceChargeEn` | Set ForceCharge Enable (0x55 on, 0xAA off) |
| 0x13BD..0x13FE | 1 each | `g_pccCfg+n` | PCC limitation scheme (G100-style), see `settings.md` |
| 0x2000 | 1 | `g_armUpdateFlag` | update mark: 0xAA = the boot loader installs the ARM file from the card at the next start, 0xA5 = boot loader v2 receives it on UART0, 0x55 = it starts the application (boot loader v1 writes 0x55 after an installation, v2 does not; the application when it differs: Sofar's at every start, `Settings_LoadAll`, the Community Edition after 45 s of running (the home screen counts down "Keep SD card in") when it is 0xAA and the boot loader 2.0, `CE_UpdMark_Step`, else as Sofar's; and before Sofar's daily restart). Mirror 0x6000 is written but never read by the boot loader ([docs/bootloader.md](../../docs/bootloader.md)). The XMODEM update writes 0xA5, which only v2 knows |
| 0x2001..0x2008 | 8 | (boot loader) | "V100" twice: the boot loader's stamp, written on a new board. Not used by the application |
| 0x2010 + 2n | 2 | `g_timingCfg[n]` (n < 6) | Timing Mode. **Boot loader v1 writes 0x55 to 0x2010 after a firmware update** (its copy of the 0x2000 mark; here the minutes of Charge Start); the Community Edition restores it from 0x6010 at start-up (`CE_Timing_RepairAfterUpdate`) |
| 0x2020, 0x2022 | 2 | | Set ForceChargeTime |

## Community Edition
| EEPROM | len | Meaning |
|---|---|---|
| 0x3E00 (copy 0x7E00) | 8 | remembered password: 'C' 'E', four digits 0..9, digit sum / 10, digit sum % 10. All zero = none. Written by Community Extras, Easy Password Entry (Remember Password / Forget Password, `gcc/port/ce_menu.c`) |
| 0x3E10 (copy 0x7E10) | 8 | Cell Volt Protection: 'C' 'E', on (0/1), max cell mV as 4 BCD digits, min cell mV as 4 BCD digits, check = sum of those five bytes (as two-digit numbers) % 100 in BCD. Anything else = on, 3.550 / 3.155 V. Written by Community Extras, Pylontech Batteries, Cell Volt Protection |
| 0x3E20 (copy 0x7E20) | 8 | SD Card Event Log: 'C' 'E', on (0/1), 0x34, 0, 0, 0, 0x34 + on. Anything else = off. Written by Community Extras, SD Card Event Log |
| 0x3E30 (copy 0x7E30) | 8 | Pause Battery Current: 'C' 'E', paused (0/1), 0x35, 0, 0, 0, 0x35 + paused. Anything else = not paused. Written by Community Extras, Pause Battery Current |
| 0x3E40 (copy 0x7E40) | 8 | Timing Mode windows ON/OFF and types: 'C' 'E', on (bit 0 window 1, bit 1 window 2), 0x36, ext (bits 0..2 the types of windows 1..3, 1 = discharge; bit 3 window 3 ON), 0x36 + ext, auto, 0x36 + on; auto (after CE 4.0) = 0xA0 \| bits 0..2 the windows that are Auto, else 0: an Auto window is written OFF in on / ext so older versions keep it OFF, and no check sum covers the byte (the 0xA0 tag guards it). No record = windows 1 and 2 ON (as in the vendor's firmware); ext not valid (CE 1.4, 1.5) = types Charge, Discharge, Discharge, window 3 OFF. CE 1.4 and 1.5 read the on byte alone. Written by the Timing Mode menu and register 0x1287 (`gcc/port/ce_menu.c`) |
| 0x3E50 (copy 0x7E50) | 8 | Soft charge, settings: 'C' 'E', on (0/1), *Reduce current at* in cell mV as 4 BCD digits, SOC points in BCD, 0x37, check = sum of bytes 2..6 (as two-digit numbers) % 100 in BCD. Anything else = on with the defaults (3.520 V, 5 points). Written by Community Extras, Pylontech Batteries, Soft Charge |
| 0x3E60 (copy 0x7E60) | 8 | Soft charge, the rest: 'C' 'E', reason (0 = no rest, 1..6 = `CE_SOFTREST_*`), SOC reference as 4 BCD digits, 0, 0x38, check as above. Written when a rest begins, ends, or its SOC reference rises (`CE_Soft_SaveState`) |
| 0x3E70 (copy 0x7E70) | 8 | CAN 0x305 Values: 'C' 'E', on (0/1), 0x39, 0, 0, 0, 0x39 + on. Anything else = off (8 zero bytes in 0x305). Written by Community Extras, CAN 0x305 Values |
| 0x3E80 (copy 0x7E80) | 8 | Timing Mode window 3: 'C' 'E', start hh mm, end hh mm (BCD), power in W (high byte first). Not valid = 00:00 - 00:00, 0 W. Written by the Timing Mode menu and register 0x1287 |
| 0x3E90 (copy 0x7E90) | 8 | Wi-Fi Link: 'C' 'E', cut (0/1), 0x40, 0, 0, 0, 0x40 + cut. Anything else = not cut. Written by Community Extras, Wi-Fi Module, Wi-Fi Link |
| 0x3EA0 (copy 0x7EA0) | 16 | Run Once Mode: 'C' 'E', state (1 running, 2 done, 3 SOC reached, 4 stopped), direction (0 charge, 1 discharge), power W (2, high byte first), minutes (2), stop SOC (0 = none, 5..100), end (4, seconds of `Clock_ToTimeT`, high byte first), previous work mode (0..4), Then (0 standby, 1 back to the previous mode), sum of bytes 0..14. Anything else = never ran. Written at Start and at the end of a run (`CE_Ro_Save`) |
| 0x3EB0 (copy 0x7EB0) | 8 | Cell Temp Protection: 'C' 'E', on (0/1), min °C (BCD), max °C (BCD), 0, 0, check = sum of bytes 2..6 (as two-digit numbers) % 100 in BCD. Anything else = off, 5 / 45 °C. Written by Community Extras, Pylontech Batteries, Cell Temp Protection |
| 0x3EC0 (copy 0x7EC0) | 8 | Updates by Wi-Fi: 'C' 'E', on (0/1), 0x41, 0, 0, 0, 0x41 + on. Anything else = off (0x0438 / 0x0439 and settings writes on UART0 refused). Written by Community Extras, Wi-Fi Module, Updates by Wi-Fi |
| 0x3ED0 (copy 0x7ED0) | 8 | Force charge at SOC: 'C' 'E', SOC (5..15, binary), 0x42, 0, 0, 0, 0x42 + SOC. Anything else = 15. Written by Community Extras, Pylontech Batteries, Low Battery Limits |

## Open
- The energy counters (Energy Statistic screen `Energy_DrawPage`) and the time records are
  not described here; `eeprom_map.md` lists their slots.
- Unknown 1-byte slots 0x27, 0x2A, 0x2B, 0x33, 0x37, 0x3D, 0x13BC, 0x650, 0xB00/0xB01
  (100-byte list), 0x1000/0x107D/0x10BE (5-byte records, no mirror).