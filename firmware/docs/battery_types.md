# Battery types and auto-detection (firmware V360)

**Names per type code.** From the name tables (`g_batNamesDefault`, `g_batNamesAzzurro`,
`g_batNamesTrina`, all indexed by the type code), `Menu_BatteryParam` (texts of the lines) and
`Menu_BatteryParam_Ok` (line -> type code). In the source the codes have the names of
`include/me3k_enums.h`.

| Type | Name in the source | Standard unit | "Z" serial number (AZZURRO / ZCS) | "T" serial number (Trina) |
|---|---|---|---|---|
| 0 | `BATTYPE_AMASS` | AMASS | AZZURRO ZSX | AMASS |
| **1** | `BATTYPE_PYLON` | **PYLON** | **PYLON** | **Trinabess** |
| 2 | `BATTYPE_LG` | LG Smart | LG Smart | (LG Smart, not in the menu) |
| 3 | `BATTYPE_ALPHA` | Alpha.ESS | (Alpha.ESS, not in the menu) | (Alpha.ESS, not in the menu) |
| 4 | `BATTYPE_GENERAL` | General Lithium | WECO | General Lithium |
| 5 | `BATTYPE_DOWELL` | Dowell | Dowell | (Dowell, not in the menu) |
| 6 | `BATTYPE_DEFAULT` | DEFAULT | DEFAULT | DEFAULT |

The **lines of the menu are in another order**: standard 0, 2, 1, 3, 4, 5, 6 (so LG Smart comes
before PYLON); Z 0, 2, 1, 4, 5, 6; T 0, 1, 4, 6. The type code is a *protocol* number (1 and 2
share the Pylontech-style CAN handler). The 68-byte saved battery settings are `g_bms` (copied
to `g_batteryTypeSetting` for editing).

Sources: firmware code (CAN receive handlers `BmsCan_RxType0/RxPylon/RxType4/RxType6`, `Task09_PeriodicJobs`),
ME3000SP User Manual V3.0 (2023-02-20, `ME 3000SP_User Manual_2023-02-20_V3.0_en-EU.pdf`) and the
V360 release notes (`ME 3000 SP Release  Notes.pdf`, 2025-01-02).

## What the manual lists (V3.0, menu "Select battery type")
| Menu | Name | Batteries |
|---|---|---|
| 1 | PYLON | Pylontech US2000 PLUS / US2000B (cabled to the inverter's **CAN** port: 4P4C inverter end, 8P8C battery end) |
| 2 | DARFON | Darfon 14S31P ESS |
| 3 | DEFAULT | lead acid / lead crystal / Aquion - needs capacity, voltages, currents, discharge depth set by hand |
| 4 | General Lithium | "all batteries that comply with SOFAR's BMS CAN communication protocol" |
| 5 | Alpha.ESS | M48112-P / SMILE-BAT |
| 6 | SOLTARO | SL-3KWH / SL-1KWH |

V360 release notes add **GTX5000S** support (and a "Software Update -> Update(BAT)" menu; battery
firmware files `GTX5000S_APP*.bin` / `GTX5000S_CORE*.bin` next to `/ES3000firmware/`).
V360 contains the strings `PYLON`, `PYLON-AH`, `AMASS`, `Alpha.ESS`, `DEFAULT`, `General Lithium`,
but **no "DARFON" or "SOLTARO"** in any encoding, so its menu differs from the 2023 manual.

## Firmware type values (`g_bms.batteryType`, `0x2007F49C`)
The menu index is **not** the firmware value. Evidence per value:

| Value | Battery | Evidence | Confidence |
|---|---|---|---|
| 0 | Sofar-protocol battery: **AMASS**, also **GTX5000S** (AZZURRO ZSX on Z units) | CAN `0x35E` name "GT…" -> 0 (+ BAT-upgrade flag `0x1000041E`); names starting "A…"/"?M" keep 0 and are stored at `0x1000040A` | medium |
| 1 | **Pylontech** | CAN `0x35E` = "PYLON" or `0x359` bytes `'P','N'` -> 1; the only type with the RS485 Pylontech master (`docs/pylontech.md`) | high |
| 2 | **LG Smart** (sends CAN ID `0x71C`) | name table; `0x71C` -> 2; shares the Pylontech CAN handler; capacity from `0x71C` byte 0: 1->63, 2->126, 3->189, 7->252 Ah. 63 Ah steps fit the LG Chem RESU batteries. (The 2023 manual lists a DARFON battery; that name is not in this firmware) | high (name), medium (models) |
| 3 | **Alpha.ESS** (29-bit CAN frames at 250 kbit/s, handler `0x51260`) | name table | high (name) |
| 4 | **General Lithium** (any other name in `0x35E`, SOFAR BMS CAN protocol); WECO on Z units | name table; `0x35E` with another name -> 4 | high |
| 5 | **Dowell** (own CAN handler `0x52994`) | name table | high (name) |
| 6 | **DEFAULT**: no BMS, settings by hand (for example lead acid) | name table; Task09 "else" branch: limits = configured maxima, no communication fault. UART2 (`Pylon_LinkTest`) and `g_bmsOps.poll2` are used only while DSP parameter 0x39 bit 7 is set (a test mode). While the type is 6 the CAN handler only listens for a battery that announces itself | high |
| 7 and above | not valid: the CAN handlers ignore it | `BmsCan_OnRx`, `BmsCan_Poll` | high |

## Auto-detection
The requested type (`0x10000408`) is written **only** by the CAN receive handlers; Task09 applies a
change (`g_batTypeChangeReq` request -> `BatType_CopyName`, `BatSet_SendToDsp`) and the setting lives at
`0x10005120`. So connecting a battery that announces itself on CAN switches the inverter to the
matching type. CAN messages from the expected battery clear `g_bmsCommLost` (no comm fault).

## CAN receive path (matched: `src/app/can_bms.c`, `src/app/bmscan.c`, `src/nxp/lpc17xx_can.c`)
- Battery CAN = **CAN2** (`0x40048000`). Driver = Sofar's edited copy of NXP `lpc17xx_can.c`
  (v2.x era, most CHECK_PARAMs removed; message layout id +0, data 0..3 at +4, data 4..7 at +0xA,
  DLC +0xE, 20 bytes).
- `CAN_IRQHandler` (`0x1B14C`): counts interrupts (`g_canIrqCount`); on ICR.RI reads the frame into
  `g_canRxMsg` and calls `g_bmsOps.onRx` with it by value. If CAN2SR.ES (error status) is set it
  counts `g_canErrCount` and resets the controller: reset mode, clear the RX/TX error counters
  (GSR &= 0xFF), leave reset mode. So a bus-off / error-passive port recovers on its own.
- Bit rate: `BmsCan_Init` (`0x1B004`, 5 callers) and `BmsCan_Reinit` (`0x1B070`, from Task09 after a
  battery type change) call `CAN_Init(LPC_CAN2, ...)` with **250 kbit/s for battery type 3** and
  **500 kbit/s for every other type**. CAN1/CAN2/ACF PCLK = CCLK/2 and SJW = 3; the bit timing is
  NXP's search (NT = 24, 22, ...), so the exact BTR depends on `SystemCoreClock`. The acceptance
  filter is bypassed (`CAN_SetAFMode(CAN_AccBP)`: every frame is received and the handlers filter by
  ID). CAN IRQ priority 24. The RX interrupt is enabled only if `g_canStarted` (`0x2007C163`) is set.
  `BmsCan_Init` also runs `BmsCan_InitOps` and clears `g_bms+0x1C` (u16, also used by `BmsCan_RxType3`).
- TX: `CAN_SendMsg` (`0x1B394`, NXP's 3-buffer version) has a Sofar prologue: if GSR shows
  bus-off / error status / error warning (bits 6,7,14,15 = `0xC0C0`), it clears the error counters in
  reset mode and returns ERROR without sending (that frame is dropped).
- `BmsCan_InitOps` (`0x1B2C8`) fills `g_bmsOps` (`0x2007F588`): TX frame (DLC 8, data frame),
  `testMode` = 0, poll / poll2 / onRx, and 7 receive handlers `rx[0..6]` = Type0, Pylon, Pylon,
  Type3, Type4, Type5, Type6.
- `BmsCan_OnRx` (`0x51E6C`): normally `g_bmsOps.rx[g_bmsCanRxIndex[g_bms.batteryType]](msg)` (index
  table at `0x63314` = 0..6; type >= 7 or index 0xFFFF -> ignored). With `g_bmsOps.testMode` != 0 it
  only checks for frame ID `0x305` with data `00 01 02 03 04 05 06 07` (const at `0x6333C`) and then
  posts semaphore `0x2007C03C` (the one the Pylontech RS485 code waits on).

## CAN transmit: what the inverter sends (matched: `src/app/bmscan_poll.c`)
- `BmsCan_Poll` (`0x3D5E8`, `g_bmsOps.poll`, each Task09 pass for types 0, 2, 3, 4, 5, and for
  type 1 when CAN is in use): only if `g_canStarted`. Looks up
  `g_bmsCanPollCfg[g_bmsCanRxIndex[type]]` (`0x6336C`, 8 bytes per entry: frame table, count,
  ID format, timeout) and sends each frame, waiting `timeout` ticks on `g_semUart2Rx` after each one.
  The table:

  | Handler index (battery type) | Frames sent (format) | Wait |
  |---|---|---|
  | 0, 4, 5, 6 | `0x305` 8x `00`, then `0x71F` 8x `00` (11-bit) | 10 ticks each |
  | 1, 2 (Pylontech, 0x71C battery) | `0x305` 8x `00`, then `0x71F` 8x `00` (11-bit; separate but identical table) | 10 ticks each |
| 1 (Pylontech), Community Edition only | then also `0x307` `12 34 56 78 'V' 'I' 'C' 00` (11-bit), see `docs/pylontech-can.md` | 10 ticks |
  | 3 | `0x0CF200A0` `FF 05 02 00 01 03 01 04` (29-bit; CAN at 250 kbit/s) | 10 ticks |

  `0x305` with zeros is the Pylontech-style inverter heartbeat. Community Edition: with
  *CAN 0x305 Values* on, 0x305 (11-bit, from this table) carries voltage, current, temperature and SOC
  in SMA's Sunny Island layout (`CE_Can305_Fill`); the test frame of `BmsCan_Poll2` stays as it is. The 29-bit ID of type 3 reads as
  J1939 style: priority 3, PGN 0xF200, source address 0xA0. The function returns 0 on a timeout
  only when `timeout > 30`, and every entry has 10, so in practice it always returns 1 (Task09
  ignores the return anyway). The semaphore is only posted in test mode or by UART2 RX, so the wait
  works as a 10-tick gap between frames.
- `BmsCan_Poll2` (`0x4B358`, `g_bmsOps.poll2`): **the only thing that sets `testMode`**. Task09
  calls it only for **battery type 6**, after the UART2 exchange (`Pylon_LinkTest`), when
  `g_dspParam39 & 0x80` and not `g_sofarFc46Value & 1`. It sets `testMode` = 1, sends
  `g_canTestFrame` (`0x305`, `00 01 .. 07`, 11-bit) and waits 120 ticks. If `BmsCan_OnRx` receives
  the same frame back (ID 0x305 + that data), it posts the semaphore: `g_bmsCommLost` = 0 and the
  function returns 1. On a timeout it returns 0, and Task09 counts that as a comm failure. `testMode`
  is cleared again in both cases. So for type 6 the CAN link is checked by having the other end
  **echo** the 0x305 test frame. All other frames are ignored during that window.

## Battery firmware update over CAN
`BatUpg_FlashApp` / `BatUpg_FlashCore` (both called from `Menu_StartBmsUpdate`) flash a **GTX5000S** battery from
the storage card: `0:/ES3000firmware/GTX5000S_APP*.bin` and `GTX5000S_CORE*.bin` respectively, with a
`"%s(%d%%)"` progress display. The CAN senders behind them (`BatUpg_ResendMissing`, `BatUpg_SendCmd7FD`,
`BatUpg_SendBlockHdr`, `BatUpg_SendStart`, `BatUpg_SendCmd7FF`) use 29-bit IDs built from bit fields of
`g_dspEnergyAtHello+0x1A8+0x85C`: an 11-bit field at bits 16..26 (0x7FE, 0x7FD, ...) and a 5-bit node
number at bits 8..12. This is the only other user of `g_bmsOps.txMsg`.

## Pylontech on CAN (handler `BmsCan_RxPylon`, `0x51F40`, types 1 and 2)
| ID | Content (Pylontech/SMA-style CAN) | Firmware use |
|---|---|---|
| `0x351` | charge voltage (0.1 V), charge / discharge current limits (0.1 A) | rejected unless 30.0..62.0 V; currents x10 -> `Bms_SetCurrentLimits` (10 A/step ramp); charge voltage clamped to 46.0..58.9 V -> `g_bms+0x06`, +1.0 V (47.0..59.3 V) -> `g_bms+0x0A`; sent to the DSP |
| `0x355` | SOC (%), SOH | SOC -> system SOC (`g_battSocMin`); SOH stored |
| `0x356` | voltage (0.01 V), current (0.1 A), temperature (0.1 °C) | /10, x10, /10 -> battery voltage, current, temperature |
| `0x359` | protection/alarm flags, module count, "PN" | flags -> `g_bms+0x2A/0x2B` and status bits; capacity = modules x **50 / 74 / 100 Ah** (setting `0x2007F4D0`, the `PYLON-AH` choice) |
| `0x35A` | (other brands; Pylontech sends it too, see `docs/pylontech-can.md`) | -> type 4 if the name was not seen yet; Community Edition: never with type 1 |
| `0x35E` | manufacturer name | detection, see above |
| `0x71C` | (Darfon) | -> type 2 |

Pylontech CAN V1.3 does not report capacity, hence the module-size setting. Newer Pylontech
firmware sends more (0x372..0x37F, among them the cell voltages and the capacity), some of it only
after the inverter's 0x307: `docs/pylontech-can.md` at the top of the repository.

## Other manual facts used in the analysis
- RS485 (Modbus) "Set Communication": address (default 01), baud rate, data bits, parity, stop bits
  -> `Uart3_SetupFromSettings` (`0x10000EAC..EB2`).
- Work modes (menu 12): 1 Auto, 2 Time-of-use, 3 Timing, **4 Passive**, 5 Peak shaving. (Firmware
  `g_storageMode` 3 = Passive, i.e. menu index - 1 for this setting.)
- EPS (emergency power) enable and changeover time; WIFI/GPRS logger module port.
