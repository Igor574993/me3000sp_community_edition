# g_sysFlags (0x2007C148)

Four bytes of flags of Sofar's firmware: the link to the DSPs, the screens, the setup wizard and
the energy manager. Declared once, as `SysFlags_t` in `include/me3k/sys_flags.h`: a flag byte is a
union of `.byte` and its bits (`g_sysFlags.b2.inWizard`, `g_sysFlags.b2.byte`), `.w` is all four
bytes; a bit without a known use is `fN` (bit N of its byte). Until CE 1.3 every file declared its
own view, and several bits had different names in different files (byte 2 bit 6 was `noChg` in one
file and `dischargeBlocked` in another); the names below come from what the code does with each
bit. The image stayed byte-identical.

**Rule:** the names in the tables below are the names in the header. `tools/stateflags.py` checks
both ways and that no C file declares `g_sysFlags` itself. Code that waits for another task to
change a flag reads the whole byte with `SYS_FLAGS_NOW` (see the header).

**All four bytes are written under a lock.** Their bits have writers in several tasks (byte 0:
Task05 to 10 - the task that holds the DSP link, Task09 every second and Task06, 07, 08, 10 for
requests; the screens; Task08's DSP watch; the card mount -; byte 1: Task06 to 10; byte 2: Task06
to 10; byte 3: Task06 only, locked all the same), and a bit write is a
load, change and store of the byte, so a task preempted in between would store the old byte back.
In byte 0 that could keep `busy` at 1: every DSP request is then refused until the link watchdog
restarts the device. Tasks write the bytes only in an OS critical section (gcc/port/ce_menu.c),
through `SYSF_B0_SET` .. `SYSF_B3_SET(bit, on)` or `SysFlags_Write(byte, mask, bits)`
(`SysFlags_B2Write(mask, bits)` is byte 2); `forcedCharge` and `dischargeBlocked` change together
in one call.
Plain writes left, listed in `tools/stateflags.py`: `LinkWatchdog_Check` (the TIMER3 interrupt,
byte 2: a task's critical section masks it, so it never cuts into a locked write; the jump to the
image follows), `main` (before the tasks start) and the two clears of all four bytes in
`Settings_LoadAll` (Task06 at its start, one store each, as in Sofar's original). They wipe what
is set before them: `sdOk` (Task05's card mount; nothing reads it), `reqDone` (cleared again
before every request) and the values of `main` / `InfoRegs_LoadStartValues` (`inWizard` is set
again right after). Normally only Task05 runs before them; after an EEPROM or RTC read error (a
retry waits) the lower tasks may run first.

Set / read: the functions that write and read the member in the C source. The DSP requests are
made by macros: `ILINK_REQ` (src/app/ilink_req.c), `LINK_LOCKED` (src/app/ilink_locked.c).

## Byte 0: the link to the DSPs, the home screen, the SD card

| Place | Name | Meaning | Set by | Read by |
|---|---|---|---|---|
| +0 bit 0 | `busy` | a request to the DSPs is running | `ILink_Exchange`, the `LINK_LOCKED` wrappers | `ILink_Exchange` (waits), the `LINK_LOCKED` wrappers, `CE_LinkQuiet` |
| +0 bit 1 | `menuIdle` | the menu was idle once (backlight on, 10 s armed): the next idle time-out goes back to the home screen | `Task06_InternalLink` | `Task06_InternalLink` |
| +0 bit 2 | `dspReplied` | the last request to the DSPs got its answer (a late one clears it) | `ILink_Exchange`, the `ILINK_REQ` requests, `ILink_Hello`, `ILink_ReadParam`, `ILink_WriteParam` | `Task08_Supervisor`, `CE_Update_DspsAnswer` |
| +0 bit 3 | `dspAlive` | the DSPs answered within the last 10 s | `Task08_Supervisor` (from `dspReplied`, once a second) | `Energy_Update`, `Modbus_Fn02_Handler`, `DateEdit_Ok` (the date stamp is only written then), `Task08_Supervisor` |
| +0 bit 4 | `dspSeen` | the DSPs answered; cleared after 0xFD20 s (about 18 h) without an answer. 10 s after the answers stop, the energy counters are saved once | `Task08_Supervisor` | `Task08_Supervisor` |
| +0 bit 5 | `dspReady` | the DSPs reported ready at the start-up handshake (answer byte 0x2C: 0x55 ready, 0x66 not); clear while P2.11 is low. `ILink_Exchange` only runs while it is set; clear = "Communicate Fail" on the status line, fault LED | `ILink_Hello`; cleared by `Task06_InternalLink` after a serial update | `ILink_Exchange`, `Home_DrawStatus`, `Task08_Supervisor` (opens the home screen), `Task11_Indicators`, CE status texts |
| +0 bit 6 | `sdOk` | the SD card is mounted and its folder opened | `Sd_Mount` | |
| +0 bit 7 | `inHome` | the home screen is shown | `Screen_Home`; cleared by `Menu_Main`, `EventPage_Open` / `_Open2`, `CE_Mod_Open`, `CE_Ms_Open` | `CE_Home_DrawPage` |

## Byte 1: event log, DSP requests, BMS

| Place | Name | Meaning | Set by | Read by |
|---|---|---|---|---|
| +1 bit 0 | `logPending` | an event log line waits to be written to the SD card | `EventCsv_Add`; cleared by `LogPending_Flush`, `Settings_LoadAll` | `LogPending_Flush` |
| +1 bit 1 | `logFailed` | writing it failed | `LogPending_Flush` | |
| +1 bit 3 | `dspNewDay` | the next `ILink_Exchange` sends the next day of the month instead of today's, then clears the flag | *ClearProd* (`Menu_ClearProd`), Modbus functions 0x30 / 0x31 / 0x33, setting the clock (`DateEdit_Ok`, Modbus function 0x02) | `ILink_Exchange` |
| +1 bit 4 | `addrChanged` | the Modbus address was changed | `Comm_ApplyAddr`, Modbus function 0x39 | |
| +1 bit 5 | `reqDone` | the running DSP request has ended: answered, given up after 3 errors, or (a frame without an answer) sent. The `LINK_LOCKED` wrappers stop retrying | the `ILINK_REQ` requests, `InternalLink_SendFrame`, `ILink_SendFrame2`, `Task06_InternalLink` (at start) | the `LINK_LOCKED` wrappers |
| +1 bit 6 | `bmsCommOk` | the BMS talks; sent to the DSPs in every exchange ([pylontech.md](pylontech.md)) | `Task09_PeriodicJobs`, `InfoRegs_LoadStartValues` | `ILink_Exchange` |

## Byte 2: screens, setup wizard, energy manager

| Place | Name | Meaning | Set by | Read by |
|---|---|---|---|---|
| +2 bit 1 | `liveScreen` | a screen that refreshes itself is open (home screen, System Information, the power page, the auto test, the CE pages): `Task08_Supervisor` calls `g_uiPeriodicFn` (or `Home_Draw`) every second. Opening a menu clears it | `Screen_Home`, `Menu_SystemInfo`, `Menu_CtDirection`, the auto test screens, `CE_Pyl_Show`, `CE_Can_Show`; cleared by the menus | `Task08_Supervisor`, `Home_Draw` |
| +2 bit 3 | `inWizard` | the setup wizard runs: set at start-up, kept when no country was confirmed (EEPROM 0x37 is not 0xA5) | `main`, `Settings_LoadAll`; cleared by `Wizard_Finish`, `Task09_PeriodicJobs` (when DSP parameter 0x39 bit 7 is set: wakes the wizard loop), Modbus register 0x1F00, `LinkWatchdog_Check` | `Task06_InternalLink` (wizard loop), `Task08_Supervisor` (no home screen meanwhile), `DateEdit_Draw`, `DateEdit_Ok`, `Country_ApplyCode`, `Wizard_BatteryTypeUp` |
| +2 bit 4 | `energyPage` | the Energy Statistic page is open | `Menu_EnergyStat`; cleared by `Menu_EnergyStat_Back`, `Task06_InternalLink` | `Task08_Supervisor` (refreshes the page) |
| +2 bit 5 | `forcedCharge` | the DSPs charge with `g_dspChargePowerW`: low battery (500 W), a timing-mode charge window, the auto test. Sent to the DSPs in every exchange (bit 0 of the mode byte); passive commands answer *busy* and `PassiveCtrl_Apply` is skipped | `EnergyMode_0`, `EnergyMode_1`, `Task09_PeriodicJobs` (auto test); cleared by `EnergyMode_4`, `EnergyMode_Run`, `Settings_LoadAll` | `ILink_Exchange`, `EnergyMode_0`, `EnergyMode_PassiveApply`, `Sofar_ExecPassiveCmd` ([passive_commands.md](passive_commands.md)) |
| +2 bit 6 | `dischargeBlocked` | no discharge: SOC below the on-grid discharge depth (`g_bms` +0x14; **[CE]** for PYLON at most 95 minus *Force charge at SOC*, `CE_Depth_OnGrid`), the BMS does not allow it, timing mode outside a discharge window, the auto test. Sent to the DSPs (bit 1 of the mode byte) | `EnergyMode_0`, `EnergyMode_1`, `Task09_PeriodicJobs`; cleared by `EnergyMode_4`, `EnergyMode_Run`, `Settings_LoadAll` | `ILink_Exchange`, `Sofar_ExecPassiveCmd` (discharge: *busy*) |
| +2 bit 7 | `redraw` | redraw the open screen once | `EventLog_CheckChange` (an event list page is open and the events changed) | `Task08_Supervisor`, which clears it |

## Byte 3

| Place | Name | Meaning | Set by | Read by |
|---|---|---|---|---|
| +3 bit 0 | `inWorkMode` | the Work Mode menu is open: Modbus writes to registers 0x1200..0x1210 are refused (result 7) | `Menu_WorkMode`; cleared by `WorkMode_Back`, `Task06_InternalLink` | `Modbus_WriteHoldingReg` |

The other bits (+1 bit 2 and 7, +2 bit 0 and 2, +3 bit 1..7) are not used by the C source.
`Settings_LoadAll` clears all four bytes (`.w = 0`).
