# g_stateFlags (0x100014B0)

A block of flags, job requests and small counters of Sofar's firmware, at RAM address 0x100014B0.
Declared once, as `StateFlags_t` in `include/me3k/state_flags.h`: a flag byte is a union of
`.byte` and its bits (`g_stateFlags.b5.serviceHold`, `g_stateFlags.b5.byte`); a bit without a
known meaning is `fN` (bit N of its byte). Until CE 1.3 every file declared only the bytes it used;
those views were merged into this one declaration with the image byte-identical.

**Rule:** the names in the tables below are the names in the header. `tools/stateflags.py`
checks both ways (`.\t stateflags`; `--map` lists the names, `--at 5.3` the members that cover
+5 bit 3) and that no C file declares `g_stateFlags` itself.

**Bytes 0..2 and 4..7** are bit fields: a bit write is a load, change and store of the whole
byte. Bytes 0, 1, 2 and 4 are also written by the TIMER3 interrupt (`SoftClock_Tick`,
`ExtHeartbeat_Watch`), bytes 5..7 by several tasks (`ILink_Exchange` in Task09 once a second, and in Task06 / Task07 /
Task10, the menus, the updates, the auto test). A task writes them only through `SF_SET(b1, sec, 0)` (an OS
critical section, `state_flags.h`); `stateflags.py` checks that no other task write remains
(`Eeprom_ReadRaw` excepted: the release ships Sofar's machine code for it; and `Settings_LoadAll`,
which clears the whole block once at start-up).

Set / read: the functions that write and read the member in the C source.

## Byte 0..2: clock ticks and the home screen

| Place | Name | Meaning | Set by | Read by |
|---|---|---|---|---|
| +0 bit 0..2 | `div0` `div1` `div2` | divider of the 0.25 s tick: `div0` toggles every tick, `div1` every 0.5 s, `div2` every second | `SoftClock_Tick`; cleared by `Clock_Set` | `SoftClock_Tick` |
| +0 bit 5 | `badBcd` | a byte read from the EEPROM was not valid BCD | `Eeprom_ReadRaw` | |
| +0 bit 6 | `clrAll` | job: clear all counters, events and records (also the country-unlock time) | Modbus function 0x30 (`Sofar_Fn30_ClearAll`) | `Task08_Supervisor`, which clears it |
| +0 bit 7 | `clrToday` | job: clear today's energy | Modbus function 0x31 | `Task08_Supervisor` |
| +1 bit 0 | `tick` | the TIMER3 interrupt has run (every 0.25 s) | `TIMER3_IRQHandler` | `SoftClock_Tick` |
| +1 bit 1..7 | `half` `sec` `min` `hour` `day` `month` `year` | that unit of the soft clock has rolled over; `day` .. `year` are handled by `Task09_Calendar` (date, energy periods) | `SoftClock_Tick`, `Task09_Calendar` | `Task09_Calendar`; `PassiveCtrl_Apply` skips its time window while `day` is pending (date not updated yet) |
| +2 bit 0 | `shown` | the home screen is open; `Home_Draw` and `Screen_Home` do nothing before | `Task08_Supervisor` (at start-up and after the menu timeout) | `Home_Draw`, `Screen_Home` |
| +2 bit 3 | `blink` | blink phase of the home screen | `Screen_Home`, `Home_Draw` | `Home_Draw` |
| +2 bit 4 | `week` | week rollover of the soft clock | `SoftClock_Tick` | `Task09_Calendar` |

## Byte 4..7: jobs, holds, auto test

| Place | Name | Meaning | Set by | Read by |
|---|---|---|---|---|
| +4 bit 0 | `clrProd` | job: clear the production data (energy, statistics, run counters) and log it | Modbus function 0x33 | `Task08_Supervisor` |
| +4 bit 1 | `clrEvents` | job: clear the event records | *Clear Events* (`Msg_Success`), Modbus function 0x34 | `Task08_Supervisor` |
| +4 bit 2 | `eventPage` | an event list page is open | `EventPage_Open` / `_Open2`; cleared by `EventPage_Back`, `FaultRecord_Back` and `Task06_InternalLink` (key wake to home) | `EventLog_CheckChange` (fault output, list refresh) |
| +4 bit 3 | *(unnamed)* | an event whose code is in a list (`Event_IsWatched`) has been raised; the purpose of the list is not identified | `Event_Raise`, `Event_ScanAll` (which clears it first) | |
| +4 bit 4 | `countryUnlock` | *Function To Set Country* is unlocked (24 h; minutes in EEPROM 0x71) | `Menu_CountryUnlock`, `CountryUnlock_Load`; cleared by `Task09_MinuteJobs` | `Menu_SetCountryLocked` |
| +4 bit 5..7 | `pulse` `level` `last` | the external watchdog pin | `ExtHeartbeat_Watch` | `ExtHeartbeat_Watch` |
| +5 bit 0 | `logOn` | the DSP link has delivered data: the energy log may run | `ILink_Exchange` | `EnergyLog_Tick` |
| +5 bit 1 | `linkStarted` | the first good exchange with the DSPs is done (one-time loads: run clock, clock chip, energy bases) | `ILink_Exchange` | `ILink_Exchange` |
| +5 bit 2 | *(unnamed)* | set at the first exchange when the run clock's date is not today; no reader in the C source | `ILink_Exchange` | |
| +5 bit 3 | `serviceHold` | an update from the SD card runs. While set: no exchange with the DSPs, the daily restart and the link watchdog are held, the password screen accepts only the factory passwords | the SD card update, the battery update; cleared at their end, at the end of the serial (XMODEM) update, by `Menu_Main` and by the menu time-out (`Task06_InternalLink`) | `ILink_Exchange`, `DailyRestart_Check`, `LinkWatchdog_Check`, `Menu_PasswordCheck` |
| +5 bit 6 | *(unnamed)* | a result flag of the auto test steps | `AutoTest_Step` | `AutoTest_Step` |
| +6 bit 0 | `sysInfoPwd` | the password screen is the one of *System Information* or of the PCC lock flag: factory passwords | `Menu_PasswordThen26b60`, `Menu_PasswordPccUnlock`; cleared by `Menu_PasswordCheck` (right password), `Password_Back`, `Menu_SystemInfoPages` and the menu time-out | `Menu_PasswordCheck` |
| +6 bit 6 | `autotest` | the auto test drives the DSPs: the energy manager pauses, remote commands are blocked | `AutoTest_Start`, `AutoTest_Run`, `AutoTest_Step`; cleared by `AutoTest_Exit`, `AutoTest_RunKeys`, `Settings_LoadAll` | `EnergyMode_Run`, `Task09_PeriodicJobs` |
| +6 bit 7 | `autotestBegin1` | the auto test was started by `AutoTest_Begin` (not `AutoTest_Begin2`); `AutoTest_Run` then changes DSP parameters 4..7. Byte 7 bit 0 is set the other way round | `AutoTest_Begin`, `AutoTest_Begin2`; cleared by `AutoTest_Exit`, `Settings_LoadAll` | `AutoTest_Run` |

## Byte 8 and up: counters

| Place | Name | Meaning | Set by | Read by |
|---|---|---|---|---|
| +8 | `rtcSyncCnt` | calls of `Rtc_SyncEvery3` since the clock chip was last written (it writes on every third call). 0 after a good read of the chip; 3 (write at the next call) after a failed read or a new clock | `Rtc_ReadClock`, `Rtc_ReadClockChecked`, `Rtc_LoadClock`, `Clock_Default`, `Clock_LoadAtStart`, `Rtc_SyncEvery3` | `Rtc_SyncEvery3` |
| +9 | `code` | key bits held (latched) | `Key_Process` | `Key_Process` |
| +0x0A | `debounce` | key debounce counter | `Key_Process` | `Key_Process` |
| +0x0B | `released` | the key release has been reported | `Key_Process` | `Key_Process` |
| +0x10 (u16) | `cnt` | external watchdog counter | `ExtHeartbeat_Watch` | `ExtHeartbeat_Watch` |
| +0x12 | `cnt12` | countdown to reopen the home screen (2 at start-up) | `Task08_Supervisor`, `Settings_LoadAll` | `Task08_Supervisor` |
| +0x13 | `cnt13` | 10 s divider of `Task09_PeriodicJobs` | `Task09_PeriodicJobs` | |
| +0x14 | `atPollDiv` | 4 s divider: `Uart0_AtPoll` | `Task09_PeriodicJobs` | |
| +0x16 (u16) | `linkIdle` | quarter seconds since the last frame to the DSPs; 241 (60 s) restarts the controller | `Uart1_Send` (to 0), `LinkWatchdog_Check` | `LinkWatchdog_Check` |
| +0x18 | `cnt18` | countdown; at 0, P2.9 is cleared. No setter in the C source (0 at start-up) | `Task09_PeriodicJobs`, `Settings_LoadAll` | `Task09_PeriodicJobs` |
| +0x1A (u16) | `meterTmo` | reply timeout of the external energy meter | `Meter_PollStep`, `Meter_ReplyTimeout`, `Meter_SetProtocol`, `MeterCtrl_Apply` | `Meter_ReplyTimeout` |

The Community Edition reads and writes the `serviceHold` bit in `gcc/port/ce_menu.c`
(`CE_BatteryIdleBeforeReset`, `CE_LinkQuiet`, `CE_Card_Taken`; the writes through `SF_SET`).

## Seen while naming

- In Sofar's firmware the PCC unlock password screen, the battery update and "SD Card Fault!" in the
  inverter update left `serviceHold` set: no exchange with the DSPs (limits, protections, readings)
  until the main menu was opened, and both restarts held. The Community Edition clears it at the end of
  the updates and at the menu time-out; the PCC screen uses `sysInfoPwd` instead.
