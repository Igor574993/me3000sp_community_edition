# Changelog

## CE 4.3 (2026-12-29)

### Added
- **Max Charge(V) and Over(V)Protection say that the battery sets them** (`CE_Bat_DrawOverride`; PYLON and Dowell, for Dowell also Min Discharge(V)): the
  value in use and "Your value is used only until the battery reports."; without a fresh 0x351 no number and "until the battery sends it". The voltages of every 0x351 frame (CAN) replace the setting, as in Sofar's firmware.
  **Max Charge(A), Max Discharge(A)** (`CE_Bat_DrawLower`, every type with a BMS): "The lower value is used." with the battery's limit
  (PYLON, while it is heard), else "The battery can lower it."
  The hint about the per-cell limits is shorter. releasetest `batvolt`, `batvoltx`.
- **Force charge at SOC** (`CE_Force_Rule`, ce_menu.c; `EnergyMode_0`): the SOC of Sofar's low-battery charge of
  a PYLON battery, 5 .. 15 % (default 15), end 4 points higher or above 49.6 V. A charge (also) started by the 46.6 V limit ends as before (19 %
  or 49.6 V; `s_fcVolt`, forgotten when the charge is not this rule's); while the battery asks for a charge (0x35C), a running one also goes on up to 19 %, but the request never starts one. Below 15 % the
  voltage must be low for 55 s (`CE_Force_VoltLow`; Passive runs the rule with every command). `Menu_BatDischargeDepth`: maximum 95 minus the setting (80 .. 90),
  PYLON except Trina; it names a stored depth above that or says how to get more, and OK above 80 % asks first
  (`CE_Force_DepthAsk`). Record at 0x3ED0 / 0x7ED0. No Modbus register. releasetest `forcesoc`, `forcesocsafe`.
- **Community Extras -> Pylontech Batteries -> Low Battery Limits: Discharge Depth up to 90 %** (Sofar's menu for PYLON: 80 %; `CE_LowBat_*`, ce_menu.c): the Discharge Depth, on-grid and EPS, and Force charge at
  SOC on one screen. The setting follows the deeper depth (95 minus it, at most 15) and can be lower; a depth above 80 % that is
  deeper than before asks first. The depths go back in the DSPs' own block, nothing else changed (capacity and
  over-voltage protection only if garbage stands there, by DSPS's listing after a PCC frame, not measured: `CE_LowBat_NoGarbage`); a lower or unchanged setting is stored before the depths, a
  higher one after them, so a write that fails leaves a pair that fits. PYLON except Trina. releasetest `forcesocmenu`, `lowbat`, `batsafe`.
- **The on-grid depth in use is at most what goes with Force charge at SOC** (`CE_Depth_OnGrid`, `EnergyMode_0`; PYLON, not Trina):
  a deeper one that was stored remotely (90 % with 15 %) made the battery cycle between 15 and 19 %. Not in Peak Shaving.
- **Updates by Wi-Fi off (the default) also refuses changes of settings over Wi-Fi** (`CE_Wifi_Dispatch`, ce_menu.c, called by
  `Uart0_HandleFrame`): exception 7 for every request on UART0 that is not on the list of allowed ones: the functions that read, 0x02
  (clock), 0x10 on 0x1211..0x122F without 0x1216 / 0x1218 (passive-mode commands) and on 0x1300. Before, the app or the cloud could write any
  setting, 0x13 (DSP parameters, battery block) even without a range check. RS485 is not affected. **Who changes settings through the
  app or the module must switch it on; the same switch then also allows firmware updates by Wi-Fi.** releasetest `wifi`.

### Fixed
- **Discharge Depth** (Sofar's behaviour): the screen showed the stored value instead of the one waiting for *Save* (`Menu_BatDischargeDepth`), and
  picking the stored battery type again reset the depths to its defaults (`Menu_BatteryParam_Ok`, now `CE_Force_KeepDepth`: kept, at most the menu's maximum).
  A larger EPS number stays when on-grid is lowered; an equal one follows, as before.
  Back at the EPS number no longer leaves the new on-grid number for *Save* (`BatPctPair_Apply`, `BatDepth_Take`). The screen is more compact.

- **Battery type picked in *Battery Parameter*** (`Menu_BatteryParam_Ok`): the message was "Success" although only *Save* stores. Now
  `CE_BatType_Message` names the type and says that its defaults are loaded, whether the Discharge Depth is kept or lowered (`CE_Force_KeepDepth`), and that
  nothing is saved until *Save*. OK continues to the parameter list; Back undoes the pick and shows the type list again (`CE_BatType_Undo`). releasetest `batpick`.
- **One user at a time on the bus of the EEPROM and the clock chip** (Sofar's behaviour; found by reading and on a model of the two chips, `tools/eebuscut.py`, not seen
  on an inverter). At midnight the TIMER3 interrupt (`SoftClock_Tick`) saved three totals, and the lock `g_mtx0` does not work in an interrupt: a task's transfer
  at that moment was cut, a read returned wrong bytes as good, and up to 7 bytes could be stored at a wrong address. Now Task09 saves them. `Eeprom_WritePage` /
  `Eeprom_FillPage` keep the lock until the EEPROM has stored the page (5 ms; another task read FF, or its fill was lost). The clock chip's routines (`Rtc_ReadRegs`,
  `Rtc_WriteRegs`, `Rtc_WriteReg`, `Pcf8563_ReadTime`) take the lock too. The EEPROM and clock chip functions that were copied from Sofar's image as machine code
  are compiled now, and `Eeprom_ReadRaw` no longer writes `b0.badBcd`, which nobody reads (it could undo a bit of the timer interrupt); the emulator needs `ARM.sym` next to the image for them, as in the emulator package. releasetest `eebus`.
- **Modbus 0x13 to 0x10B0** (Sofar's): less than 18 words, an unknown type code or a depth above 100 % is refused, and `g_bms` changes only
  when the DSPs took the block (before: anything was taken, and refused values stayed in use until a restart).
- **Questions with "OK: save"** (cell voltage limit, Discharge Depth, Low Battery Limits): OK held a little too long opened the question
  and answered it at once (Sofar's key repeat); now OK must have been released for half a second (`CE_Ask_Held`).
- **Emulator package:** `python gui.py` without `--image` said "Cannot load ...reference\firmware_V360...", a path only the repository has. `gui.py`
  and `headless.py` now load `firmware/ARM.bin` next to them (`default_image`); without any image `gui.py` says so and ends.
- **Emulator: the DSPs' parameters are kept** in `eeprom.bin.dsp` (`Machine.keep_dsp`, GUI): after closing the window the Discharge Depth and the
  other battery parameters were back at the defaults. Factory reset deletes the file; the tests start without it.
- **Emulator window:** the tabs on the right were cut off in a small window; they now have scroll bars when needed (`ScrollTab`), the Live data and
  Log tabs too. The mouse wheel scrolls and no longer changes a value. The RS485 tab shows all modules. The divider between the
  front panel and the tabs can be dragged (kept in settings.json).

### Build
- **All code comes from the source now:** the last pieces of Sofar's machine code ("islands") are gone, and with them the two
  image layouts and `--layout`; the image is `gcc/build/Og/ARM.bin`. The delay loop is Sofar's, instruction for instruction, in inline
  assembly (`delay_loop.c`; `flashcheck` compares it). The LCD bus cycle is C; a few `nop`s keep the shortest data setup, the write
  pulse and chip select at least as long as Sofar's (`lcd.c`).
- **Flash:** the linker fills the holes between the constants first. Free in one piece: 4,116 bytes (CE 4.2: 7,928; the new code took the rest).

### Docs
- docs/wifi-module.md: which firmware version the Wi-Fi module sends to the cloud (Sofar's `V364`, not the Community Edition's
  number; from reading two module firmwares, not checked on the portal).

### Changed
- **Pylontech Batteries menu** (`CE_PylMenu`): ON / OFF and the Discharge Depth in use at the right of the lines instead of three lines below the list; the lines are
  now "Cell Volt Protection", "Cell Temp Protection" and "Soft Charge" (were "Cell Volt protections", "Cell Temp protections",
  "Soft Charge settings").

## CE 4.2 (2026-12-23)

### Added
- **RS485 statistics, System Information page 4** (`gcc/port/ce_rs485.c`, `CE_Rs_Draw` in ce_menu.c):
  answered, bad CRC / likely shifted by one stray byte, broken frames (the 500 ms receive time-out with
  bytes collected, > 120 bytes after the 6-byte header), UART3 line errors (OE / PE / FE / BI read
  from the LSR before each byte in `UART3_IntReceive`, which `UART_Receive` cleared unseen; ring full), bytes that start no frame, the
  slowest reply (FC 0x60 left out), the longest gap between two 160 ms Task07 passes, seconds since the last
  good request; "Port energy meter" with Meter Control on. Live (Task08); OK resets (a request carried out
  by Task07, the interrupts' counters by a base taken in a critical section). Screen only, no registers.
  Hooks in task07_energy.c, uart0_rx.c, tick_timers.c, uart_ring.c, modbus_dispatch.c (CRC checked once
  more before the dispatch, which overwrites the length); the replies are unchanged. releasetest
  `rs485stats`. docs/rs485-modbus.md "Statistics on the screen".
- **RS485 fast wake** (`gcc/port/ce_rs485.c`): TIMER1 (`CE_Rs485_Tick`, every 10 ms) posts
  `g_semTask07` once more when a tick saw no new byte and the ring holds bytes, for a frame-only pass
  (`CE_Rs485_Parse(1)`: Rs485_RxFrame, no bus guard, no statistics' gap, ADC or logic interface; those
  stay on the 160 ms pass). Only when the burst began after 150 ms of quiet or Task07's last parse was
  ours answered and nothing else (counter snapshot, `s_ownTalk`; a pass that took only a frame's start
  decides nothing); never within 4 ticks of any post (at most 3 fast passes between two 160 ms passes),
  while the last one is untaken, with Meter Control on or while
  `g_modbusNoReply` waits for Task09. The kind of wake is read with Sofar's `OSSemSet` in one critical
  section (`CE_Rs485_Wake`); fast pass only for fast without tick. Emulator: first reply byte 10..40 ms
  (median ~20) instead of 7..155 (median ~90). `CE_RS485_FAST_WAKE 0` turns it off. releasetest
  `rs485fast`.

### Fixed
- **uC/OS-II mutexes** (`OSMutexPend`, `OSMutexPost`; ucos_ii.c; uC/OS-II's own bugs V2.52-004 / -005, fixed there after
  V2.52): the owner is asked for by its TCB, not by its priority (a task holding two mutexes and raised through one
  could not give the other back: `g_mtx3` / `g_mtxInternalLink` / `g_mtx0` taken for good); a raised owner that waits is moved in
  its wait list. releasetest `stuck`.
- **`serviceHold` always given back** (no DSP exchange while set): `ArmUpdate_Start` with an SD fault (its OK is now
  `CE_Update_Start`), the battery update (`BmsUpdate_End`; OK and Back open the Update menu on Update(BAT)), the menu time-out.
  The PCC lock flag's password prompt uses `sysInfoPwd`, which is cleared when a prompt is left. `BatUpg_*`:
  `FIL_t` initialised in the source, `path[44]` (41 bytes were copied into 40). releasetest `service`.
- **Energy counters booked twice**: `g_energyStatsDate` = the new day after midnight's month carry (soft_clock.c; was "32 Jan",
  so `EnergyStats_RollOver` added `g_dspEnergyAtHello` again), and = today after a roll-over. releasetest `energy`.
- **Battery parameters for the DSPs in an own buffer** (`BatSet_SendToDsp`, `Info_DrawPowerFactor`, `DspParam39_Read`,
  `Control81S1_Apply`; were four users of `g_dspParamBuf`): a table read by another task while the write waited for the link was
  sent as the battery table 0x3B. The power factor line shows "--" when its table could not be read. releasetest `stuck`.
- **Timing windows 1 and 2 over Modbus**: 0x1201..0x1206 are kept in `s_tmPend` (`CE_Timing_WritePending`, ce_menu.c),
  no longer in the digits of Sofar's editor (`g_touEditDigits`: 0 after a start, old after a save in the CE menu), from which
  0x1200 = 2 rebuilt both windows. `DspCmdQueue_Run` takes them over (`CE_Timing_TakePending`, check and RAM in one critical
  section; before, six single writes in `WorkMode_Set`); fields not written stay as saved. `WorkMode_Set(2)` (menu, Passive time-out)
  uses `g_timingCfg` only and writes the EEPROM copies that differ.
  releasetest `timing` (`_tm_modbus`).
- **RS485 functions carried out by Task09 on a copy of the request** (0x01, 0x04, 0x07, 0x13, 0x31, 0x32; `CE_Rs485_Deferred`,
  ce_rs485.c, called from task09.c; +350 bytes of .bss). Before, Task09 worked in `g_rs485RxBuf` / `g_rs485TxBuf` / `g_rs485ReplyLen` while
  Task07 received the next request there: a DSP table changed after its CRC check, a mixed reply with a right CRC, a false
  exception to a 0x10 write half received after a shifted request. The reply is left out when another complete frame came
  in meanwhile (not for a byte-identical retry) or Meter Control was switched on. releasetest `rs485defer`.
- **DSP exchange at least every second pass** (Sofar's code, task09.c): a pass of Task09 did either `ILink_Exchange` or the
  deferred RS485 request; a client that sent the next deferred request (0x01, 0x04, 0x07, 0x08, 0x13, 0x31, 0x32) right after
  each reply stopped the exchange, and with it the battery's limits and the protections. After a pass without it the next one
  does both. releasetest `rs485defer`.
- **Clear Production Data and the date stamp** (Sofar's code; `Menu_ClearProd`, functions 0x30 and 0x33 in task08.c):
  `RunCounters_ClearAll` leaves `g_lastDateStamp` at its default (2014), so a restart on the same day moved the yearly history.
  The three callers stamp today's date. releasetest `energy` (`_clear_prod`).
- **"CE<version>" on the home screen after every start** (since CE 1.6; `CE_DateLineVersion`, ce_banner.c): the minute began at
  `OSTime | 1`, at an even tick one tick ahead of the clock, so it was over at once: about every second start showed no
  version. The same start value could flash "Run firmware update again" for a second (`CE_Home_DrawProt`). releasetest `langtext`.
- **Small ones**: Pylontech temperature below 0 degC signed (bmscan.c: battery register 0x211 and the DSPs got 6548); Energy
  Statistic's calibration in 64 bits (energy_page.c, wrong above 21,474 kWh); `MeterCtrl_Apply` sets the meter protocol
  before it switches the meter on (null pointer in Task13); text buffers of `SystemInfo_Page` and
  `Dsp_UpdateBothFromSd` 56 bytes (28: too small in Ukrainian and Spanish; 40: in Ukrainian). releasetest `battery`, `energy`, `meter`, `langtext`.
- **`g_sysFlags` written under a lock** (`SysFlags_Write(byte, mask, bits)`, `SYSF_B0_SET` .. `SYSF_B3_SET`,
  `SysFlags_B2Write`; me3k/sys_flags.h; ce_menu.c): every task write of the four bytes in an OS critical section.
  Byte 2: the energy bits from Task06 / 07 / 09 / 10, the others from Task06 / 08 / 09 and Modbus; forcedCharge +
  dischargeBlocked in one call (`SYSF_B2_ENERGY_BITS`). Bytes 0 / 1 / 3 (96 writes, two pairs now one call): the
  DSP link bits (`busy`, `dspReplied`, `reqDone`, `dspReady`, `dspAlive`, `dspSeen`; a lost `busy = 0` refused
  every DSP request until the link watchdog restart), `dspNewDay`, `addrChanged`, the log bits, `bmsCommOk`,
  `inHome`, `menuIdle`, `sdOk`, `inWorkMode`. Plain writes left:
  `LinkWatchdog_Check` (TIMER3), `main` (before OSStart), `Settings_LoadAll`'s two `.w = 0`. stateflags.py checks
  the writes and every mask against its byte and bit.
- **Cell values only from a plausible 0x373** (`CE_Cells_Get`, ce_menu.c): the latest frame when it passes
  `CE_CELLS_SHOW_OK` (1500 .. 5500 mV, wider than the protections' 2000 .. 4500; its own tick
  `s_cellShowTick`, set in `CE_Pyl_Record`) and the last such frame is within PYL_STALE, else nothing; the age latched (tick
  before OSTime: 0x1277 no longer reads 0xFFFE once). Used by registers 0x1275..0x1277, `CE_Soft_Log` (had no
  age check at all), `CE_EpsCut_Log`, `CE_BatMsg_Log`, the Soft / Cell Volt editors' "Battery now" and
  `CE_Act_BeginText` (the voltages; `CE_Soft_Log` keeps the raw temperatures; `CE_BatMsg_Log` leaves the
  temperatures out with the cells). `CE_CELLS_OK` is the one plausibility test (also in `CE_Prot_OnCells`,
  `CE_Soft_Run`, `CE_Act_Ended`; their behaviour unchanged). Not using the helper: `CE_Soft_Run` (its own check),
  `CE_Act_Ended`, CAN 0x305, the home cell and `CE_CellOut_Line` (raw, each within its own range) and the
  Pylontech screens (raw on purpose).
  Home cell (`CE_Home_DrawCell`): nothing outside `CE_CELLS_SHOW_OK`. Cell Volt and Soft charge pages:
  `CE_CellOut_Line`, "Cell out of range: 1.200 V" (raw out-of-range cell; not for a lowest of 0 / above highest)
  instead of "No cell data: not active" while the latest 0x373 is fresh.
  tools/softlog.py and softplot.py: a cell value of 0 (no plausible reading) is left out of the stretch and
  note figures and of the plotted cell lines and axis.
  `CE_Soft_Log` takes the temperatures only from a 0x373 no older than PYL_STALE (else tcmin / tcmax 0). releasetest `cells`.
- **Reboot Device: a deadline** (`CE_Reboot_Do`, ce_menu.c): `s_ceResetLeft`, counted down in TIMER3 calls
  (not OSTime: it runs out even if the tick stops), 45 s from the start, 10 s once the saves begin (after
  `CE_BatteryIdleBeforeReset`). `CE_ResetDeadline_Check`, called from `Timer3_Jobs` (gen_simple.c) before
  `WDT_Feed`, writes the Reboot note once and stops the feed (the watchdog then runs out, ~1 s). A task that
  took g_mtx0 between the probe's post and the saves (page writes pend it with no time-out) left
  "Rebooting..." for ever; one holding g_mtxInternalLink (ILink_Exchange in the battery wait) left it until
  Sofar's link watchdog jumped after 60 s ("DSP link"). Not for the daily restart (its own fallback).
  releasetest `restart`: both cases.
- **New Year: the yearly history moved back twice** (Sofar's code, soft_clock.c; not when the old firmware ran through New Year and
  the first restart after it is this update: its stamp is already wrong): `Energy_Update`
  stamps `g_lastDateStamp` (EEPROM 0x57) with the day that ended (and only with the DSPs alive), before
  Task09 moves the date on and does the new month / year. The first start of the new day saw the change
  in the stamp and did it again (`ilink_exchange.c`): on 1 January `EeRing_StepBack` + `Energy_ShiftYears`
  a second time (last year 0, its total under the year before; the ring index saved), on the 1st of a
  month `Energy_ClearMonth`. Task09 now stamps the new date at the end of its midnight pass. The
  start's catch-up (for a controller off at midnight) raced with Task08, which stamps the date when the
  DSPs answer: when Task08 came first (a matter of where the clock chip's second fell) the catch-up was
  skipped and the new year never shifted. The first exchange now keeps the old stamp's month / year
  before Task08 can stamp (ilink_exchange.c), and Task08 stamps only after it (task08.c). While that
  catch-up is still owed (no exchange yet since the start), Task09's midnight stamp waits, and so does
  `Energy_Update`'s (with DSPs that answered something but completed no exchange), so DSPs
  silent through a midnight after the start no longer cancel it; and an exchange inside Task09's
  midnight pass (a restart just before New Year) leaves the year to Task09 (`b1.year`), which moved it
  twice. releasetest energy: `_new_year` (restart after midnight, DSPs silent over midnight, controller
  off at midnight at two start phases, DSPs silent through the next midnight after the start, the first
  exchange inside the midnight pass at two moments; the build before each fix fails its checks).
- **Midnight PV month / year bases** (Sofar's code, energy_update.c): `Energy_Update` runs before Task09
  moves the day on, so the day that ended is `g_energyDaily[d - 1]` (written at 23:59:50); it added
  `[d - 2]` (and nothing after the 1st). The month / year PV (screens, Modbus, the :47 / :45 EEPROM
  records) lagged a day, or held a day twice after a restart; the last day of a month never reached the
  year base. The restart recompute healed it, so it lived until the daily restart (about 00:05, standby
  only). releasetest energy: three midnights without a restart (`_midnight_pv`).
- **DSP command queue oldest first, under the lock** (Sofar's code, dsp_cmdq.c, modbus_writeholding.c):
  `DspCmdQueue_Run` (Task08) took the newest first and neither it nor `QUEUE_PUSH` (Task07, Task09,
  Task10) was locked: two 0x1200 writes in one second left the older mode, 0x1601 went before 0x1600, and
  a push or take interrupted by the other could lose a command or run a stale one twice. Now the oldest
  is taken under `OS_ENTER_CRITICAL` and run outside it; pushes are locked; no lock for an empty queue.
  releasetest rs485 (`_fc10_and_queue`).
- **FC 0x10 clock read needs register count 0** (Sofar's code, modbus_fn10.c): a valid CRC over the
  first 6 bytes alone made the frame the clock read, so a write whose byte count and first data byte
  equalled that CRC was neither written nor answered. The receiver sizes an FC 0x10 frame by its count
  (8 bytes for 0), so every 8-byte frame behaves as before. releasetest rs485.
- **Watchdog feed race** (Sofar's code): tasks run unprivileged, where the `cpsid` in `WDT_Feed` does
  nothing, so TIMER3's own feed (`Timer3_Jobs`) could come between a task's 0xAA and 0x55 and the chip
  reset at once. The 12 task feeds (start-up, XMODEM, DSP updates, `WDT_UpdateTimeOut`) now run in the OS
  critical section (`CE_WdtFeed`, `CE_WdtTimeOut`). The emulator now models unprivileged tasks and the
  strict feed sequence; releasetest boot reproduces the race (`_wdt_race`).
- **Modbus function 0x60 with no SD card** (`Sofar_Fn60_ReadSdRecord`): no answer (sdFault set), as
  during an update. Before, FatFs retried `SD_Init` for about a second and Task07 (or Task10) stood still. The read is
  still not protected against a lower task's card access (as in Sofar's firmware; comment in the code).
- **Soft charge rest and Sofar's 24 h standby charge** (`CE_Prot_Clamp`): during a rest the 0 A gives way
  while that run charges, at 94 % SOC or below (`CE_Force_24hCharge`, the same test as the temperature
  hold's give-way); 0x127E and the screens still say 0 A. Before, `g_forceChargeTimers[1]` could not count
  down at 0 A: forcedCharge, discharging blocked and Passive BUSY stayed until Soft charge was switched off.
  A rest also ends after 10 min without the SOC (no CAN frames from the battery, or no 0x355 since the
  start; `SOFT_NOSOC_TICKS`); before, it waited for the SOC for ever.
- **0 A hold and the CAN interrupt** (`CE_Prot_Latch`, ilink_exchange.c): the charge / discharge limits and
  the set index are taken under the OS critical section, capped by what `CE_Prot_Clamp` allowed. The CAN
  interrupt (`Bms_SetCurrentLimits`) could raise a limit between the clamp and the frame (one frame up to the
  battery's limit during a hold), and reset `g_ilinkSetIdx` between its two reads.
- Update question screen: `CE_UpdAsk_Show`'s line buffer has room for a long marker version (was one byte
  short with an 8-character version).
- Cell Volt block: the home row "Resume at 3.255V,12m" (was "Resume: >3.255V, 12m"; the block ends at >= /
  <=); the warning texts name 3.590 / 3.110 V (`PROT_WARN_MAX` / `PROT_WARN_MIN`, was 3.600 / 3.100).
- Timing overview: the "Now:" row is redrawn every second (`CE_TmMenu_Now` as `g_uiPeriodicFn`).
- Wi-Fi: the router name from `AT+WSLK` is cut at the last "(" (a name may hold one).
- Modbus 0x1305 / 0x1306 and the EPS log line's cell voltage only from fresh frames (`CE_Pyl_Fresh`;
  the CAN frames are kept for ever).
- Per-Module Details closed by the menu timeout stops recording module frames (`CE_Mod_Closed`).
- System Information: the Boot Loader page (2) no longer repeats "Free heap".
- Timing Mode over Modbus (0x1282..0x1287) from RS485 and Wi-Fi at once: the apply's check and its
  take-over, and every write of the staged values, run in one critical section; the other port could
  change the values between the check and the take-over (unchecked windows went live) or clear the
  mark of a staged write, which then never expired. And two Timing saves at once (RS485, Wi-Fi, the
  menu): a record built from older values could be written to the EEPROM last, so the windows changed
  at the next restart. Each record is now built under the lock and written again when RAM changed
  meanwhile (at most 3 times); the menu compares under the lock too. releasetest timing races two saves
  (the previous build keeps the older record).

### Changed (code only)
- **Names for magic numbers** (the image is byte-identical): country codes `COUNTRY_*`, languages `LANG_*`, Modbus function
  codes `MBFN_*` / `FN01_*`, register blocks `REG_*`, information registers `INFO_REG(INFOREG_*)`, events, DSP link
  `DSPLINK_*` / `DSPVARS_*` / `DSPPARAM_*`, DSP and battery updates `DSPUPG_*` / `BATUPG_*`, CAN identifiers `BMSCAN_*`,
  energy counters `ENERGYREC_*` / `ENERGYCNT_*`, states (`ARMUPD_*`, `PCCSTATE_*`, `PASSIVECTRL_*`, `LOGICIF_*`,
  `AUTOTEST_*`), EEPROM addresses `EE_*`, clock chip, SD card, GPIO pins, LCD glyphs, menu editors. `ILink_SetPowerFactor`
  lost its `likely_`. Comments with on / off the wrong way round corrected.
- **`g_stateFlags`: task writes of its bit-field bytes (b0, b1, b2, b4..b7) in an OS critical
  section** (`SF_SET`, include/me3k/state_flags.h; every such write in Sofar's code and in ce_menu.c). A
  bit write is a load, change, store of the byte: the interrupt's flag set in between was undone (a
  minute's jobs skipped, a day or week flag, a soft clock divider step, a Modbus clear job); in b5..b7
  another task's (the first DSP exchange's linkStarted against a menu's or update's serviceHold). `stateflags.py` checks
  that no other write remains (also in mkrelease's static step); releasetest timing fires the interrupt
  at every instruction of Task09's once-a-second path (the previous build loses minute jobs). Rare: the
  window is two instructions. `Eeprom_ReadRaw` keeps Sofar's write (its machine code ships as is).
- `g_batModules` / `g_sofarFn63Recs` declared with 8 modules, as used and as their RAM is laid out.
- `Log_ReadFields4` closes its file on a read error. The event snapshot keeps Sofar's error exits on
  purpose (a close would commit the partial lines; the retry writes over them).
- **Emulator: the clock chip's 1 Hz pulse (EINT2)** wakes Task08 as on the board (`Sqw1Hz`,
  emulator/emu/machine.py). Without it every emulated run had the clock fault (ID 96) and Task08 ran on
  its time-out (1.5 s, then 1 s), restarting the chip's oscillator at the first; releasetest boot keeps
  that path as a test (`rtc_sqw = False`). A time written to the chip keeps the phase within the second,
  so the pulse stays regular.
- **releasetest: the emulated clock starts at 15 June 2026 10:00** in every run (`ME3K_FIXED_CLOCK`),
  not at the PC's time: runs at night no longer cross midnight or meet the daily restart, and repeat
  exactly.
- **The image is 393,216 bytes (was 383,224, Sofar V3.00's length):** it ends at 0x78000 (marker at
  0x77FE0), the end of the flash sector in which V3.00 ends, so no flash sector is used that Sofar's
  images did not use. 9,992 bytes more room for code; the code itself does not move (the image is the
  same up to the old marker).
- `OS_Svc(2)` / `OS_Svc(3)` / `OS_Svc(4)` and `OS_SetUnprivileged()` written as `OS_ENTER_CRITICAL()`,
  `OS_EXIT_CRITICAL()`, `OS_SET_PRIVILEGED()` and `OS_SET_UNPRIVILEGED()` (image byte-identical).
- `CE_Soft_Step` renamed `CE_Task09_Step` (tools that hook the symbol: releasetest updated).
- `CE_Rec_Save` writes both copies of a settings record; one definition per variable; the 24 h
  standby test shared (`CE_Force_OwnRules`, `CE_Force_24hRun`); the update file check closes its
  file on every exit. Named constants for magic numbers (`MBFN_*`, `SYSF_*`, `PCCFL_*`, ...; image
  byte-identical).
- **Tools:** the tools and tests can run on PyPy (`ME3K_PYTHON` in local.cmd / local.sh, about twice as
  fast); a release or test build made on PyPy also runs the boot test on normal Python, and a release
  the emulator package too. New `abcheck.py` (record / compare: `releasetest` groups with the clock
  fixed, every slice and the end state of each machine against a recorded run) for emulator changes
  meant to change no result; `lockstep.py` fuzzes wider. Emulator: code is translated after it has
  started 16 times (`BlockCpu.hot`), card images are made without writing the zeros, equal flash bytes
  are not flushed. Release gates: cached objects keep the compiler's messages, so their warnings count
  again; protomismatch fails when its link fails, flashcheck when objdump / nm fail; testrelease
  publish stops on an upload that comes back different and refuses a build made with uncommitted changes; `headless.py`
  exits 1 after a CPU fault; the static checks also run `stateflags`.

## CE 4.1 (2026-12-18)

Still based on Sofar's V3.64, with its DSP files. Described in [docs/whats-new/whats-new-4.1.md](docs/whats-new/whats-new-4.1.md).

### Added
- **Update: "Keep SD card in: N s"** on row 1 of the home screen while an update from the card is still open
  (boot loader 2.0), first in row 1's order (`CE_UpdMark_Left`, also in `CE_Row1InUse`), counting down the
  45 s (`UPDMARK_TICKS`): a restart in them installs from the card in the slot again, also from a card
  put back with an old ARM.bin (fault ID 94; the likely cause of GitHub issue 5). Release test group `update`.
- **Updates by Wi-Fi** (Community Extras -> Wi-Fi Module, behind the password; **off by default**): Sofar's serial
  update registers 0x0438 / 0x0439 are refused with exception 7 on both Modbus ports (RS485 and the Wi-Fi
  module), nothing stored; Task06 drops a pending update as with the Wi-Fi Link cut. On = Sofar's behaviour.
  The Wi-Fi Link page (link on) now says "app, cloud. Updates: own menu entry." EEPROM 0x3EC0. Release test
  group `wifi`.
- **Cell Temp protections** (Pylontech Batteries menu, behind the password; **off by default**): charging held at
  0 A when the coldest cell (0x373) is below Min charge temp (5 °C, 0..25) or the hottest above Max
  charge temp (45 °C, 20..50), after 10 readings in a row; released 3 °C back inside and 10 min after the last
  reading at the limit, at once when switched off or a limit is changed. Charging only. The hold gives way while
  the battery asks for a force charge (0x35C) and to Sofar's charge after 24 h of standby (which counts down only
  outside Standby). Readings of -40 °C or less, above 80 °C, or stale ones: the function stands aside. Home screen
  "Charge (cold)" / "Charge (hot)" with a Resume line; CE log lines (begin / end); Passive: BUSY to a charge
  command; registers 0x1278 bits 0x40 / 0x80 / 0x100 and 0x128A (max << 8 | min). EEPROM 0x3EB0. Release test
  group `temps`.
- **Timing Mode: a window can be Auto** (OFF -> Charge -> Discharge -> Auto). In an Auto window the energy manager
  keeps what Auto decides (`EnergyMode_0`, run first by `EnergyMode_2` anyway) and sends both powers 0 when the
  command is Auto (no power left over from a charge or discharge window). The Power line shows "--" for OFF and
  Auto windows and cannot be edited; the value is kept (a value above 3000 W, which Save refuses,
  stays shown and editable). Stored in byte 6 of the ON/OFF record (0x3E40:
  `0xA0 | Auto windows`), and an Auto window is written OFF in the old bits, so CE 4.0 and older keep it OFF.
  Modbus 0x1283 bits 4..6; a write of 0..7 clears Auto; Auto on a window that is OFF is dropped. Docs:
  work-modes.md (Auto windows, an example, setting Timing up again after going back), flashing.md, rs485-modbus.md.
  Release test group `timing`.

### Fixed
- **Daily restart during the 0 A wait before an update / Reboot Device:** `CE_BatteryIdleBeforeReset` takes the
  update flag (serviceHold) away for 20 s and more with the inverter in Standby, Sofar's daily-restart
  condition; a daily restart there skipped the update. `CE_RestartHeld` now also holds it while
  `s_idleForReset` is set (set before the flag is cleared). Release test group `restart` (decision and 40 s
  time-out).
- **Cell Volt protections:** `CE_Prot_Clamp` reads the 0x373 tick before `OSTime` (a frame in between could make
  the age wrap and end a block for a moment); the confirmation counts are cleared with the blocks (no cell
  data, switched off, not PYLON), so a new block needs its own readings.
- **malloc / free locked** (`__malloc_lock` / `__malloc_unlock` in gcc/port/syscalls.c, a critical section):
  every EEPROM write allocates its compare buffer, from several tasks and, in Sofar's daily-restart time-out,
  the TIMER3 interrupt; neither Sofar's MicroLib nor newlib's default had a lock.
- **SD card during an update:** the update path (`CE_Update_Start`, `CE_Update_Go`, `CE_Update_Run` before
  `ArmUpdate_Start`, and the battery update) waits until the lower tasks are off the card (`CE_Card_WaitFree`, at most 2 s; again after
  the 0 A wait and the energy stamps, before the DSP files), and while an update or a service screen has it
  (`CE_Card_Taken`: serviceHold away from the home screen, or the 0 A wait) no lower task starts a card access:
  Task09 neither runs its 10 s card check nor writes event lines, Task08 leaves out its energy CSV lines (that
  quarter hour is missing in the CSV files; the EEPROM part goes on), Modbus function 0x60 gets no answer. The menu task could interrupt them in the middle of a card
  access (FatFs has no locking). serviceHold that Sofar's paths leave set (no card, battery update, PCC password)
  no longer counts once the menu has timed out to the home screen.
- **Event log only from the supervisor and calendar tasks** (`CE_EventLog_Enter`): the Wi-Fi task (then a 1 KB stack)
  no longer reaches FatFs for Sofar's "clock set" line (Modbus function 2), which RS485 and the menu never wrote
  either. Release test group `celog`. docs/building.md: why the `|=` pin writes outside port 2 are left.
- **Timing registers 0x1282..0x1287:** a window that is ON with start = end is refused by 0x1287 and, for
  windows 1 and 2, by Sofar's 0x1200 = 2 (`CE_TM_EMPTY`; Sofar refused it, both windows always ON; it was a
  one-minute window); written values expire 60 s after the last write (a later 0x1287 gets exception 3) and
  are dropped by any exception, so a client that stopped half-way leaves nothing for another one. An inverter
  that already has such a window (only possible through that hole) gets 0x1200 = 2 refused until window 3 is set
  again (menu or 0x1282..0x1287). Release test group `timing`.
- **Update mark:** "Start Update" during `CE_UpdMark_Step` (Task09 ending the 45 s of an earlier update) could
  leave 0x55 in RAM, or, before the reset, in the EEPROM: `CE_UpdMark_New` waits (at most 1 s) while Step is at
  work (`s_updBusy`), and Step decides in a critical section. Release test group `restart` (Start Update at
  every instruction of Step).
- **Reboot Device with the EEPROM bus held:** it waited for the bus for ever (energy save, update mark, the final
  lock), at 0 A; now it waits at most 2 s, then restarts without saving. Release test group `restart`.
- **Cell data only from plausible readings** (`CE_Prot_OnCells`): a 0x373 outside 2.000..4.500 V (or min > max)
  no longer refreshes `s_protCellTick` / Seen / Seq, so a battery sending only such frames lets the age grow
  (0x1277) and a block ends after 10 s, as with no frame. `CE_Prot_Clamp` stands aside (blocks and counts
  cleared) also while paused or in the 0 A wait. The Cell Volt page shows "Ignored bad readings" (counted while the
  protections are on, up to 9999) with "No cell data" too. The "allowed again" log line takes "no cell data" when the reading it would show is not
  plausible (a bad frame right behind the one that ended the block logged "0.000V"). Release test groups
  `cells`, `celog`.
- **Cell values on the screens:** the home screen's cell, the Stack Details cells page and the Soft Charge page use the
  age of 0x373 itself (`s_pyl373Tick`), not of any Pylontech frame. Ticks read before `OSTime` also in
  `CE_Can305_Fill` and `CE_Soft_Run`. Release test group `cells`.
- **Daily restart during a Module Details read** (`CE_Wifi_ReadBusy` in `CE_RestartHeld`): the module was left in
  its AT command mode. Held while a read runs or is asked for and has made progress in the last 10 s (a
  Task10 that never takes the request cannot hold it for good); `CE_BatteryIdleBeforeReset` also waits for it
  (within its 20 s) where that wait runs (not in EPS, not for an update with DSP files, not for the serial update). Release test group `restart`.
- **Daily restart right after "Start Update":** `DailyRestart_SaveFlags` (Sofar's 0x55 back into the update mark)
  goes through `CE_UpdMark_Daily`: `s_updBusy`, the read into a local, no write once an update has written
  its mark, the mark written again if it came during the writes. Release test group `restart`.
- **Small display fixes:** the Module Details footer offers "Down: passwords" only after a good read, and no
  "OK: read" in the factory test mode; Run once shows "Stopping..." after OK until Task09 has ended the run; the
  module list returns when the modules were cleared while it was drawn; "No answer from the battery" without
  the full stop that did not fit (26 columns).
- **Larger stacks for Task07 (RS485), Task10 (Wi-Fi) and Task11 (LEDs):** with a chain of nested interrupts
  (Sofar's daily-restart time-out writing the EEPROM in TIMER3, TIMER0 above, CAN below) on top of their deepest
  path (Modbus function 0x60 into FatFs) they would overflow by up to 180 bytes (`stackcheck.py`). Task07 grows to
  1536 bytes and Task10 to 2048 in place, into the slots of Task11 and Task12, which move to RAM2F (`.stacks` in
  `gcc/me3k.ld`; Task11 1024 bytes); linker checks for the neighbours and at least 4 KB of heap. The free heap
  (Build Information, register 0x1274) is now out of 5984 bytes, not 8032.
- **Sofar's `__nop()` fillers left out** (16, only there to match the original image; the delay loop's stays).
- **Tools:** `testrelease.py build` removes the release-named packages it wrote and rebuilds `gcc/build/Og` and `O0`
  without the test options, also after a failed build; `uninitcheck.py`, `protomismatch.py` and `gccloops.py`
  take `--define`, and `mkrelease.py` phase 3 runs them with the developer options (`CE_SOFT_LOG`, `CE_CAN_MONITOR`) too; `releasetest.py` kills
  a group that runs past its time and lists every group in its help. New tests: Cell Temp protections (menu,
  editor, home screen, log lines, Time-of-use, Soft charge, EPS) and Timing Auto windows set with the keys.
  `stackcheck.py` resolves function pointers from the source, reads the island functions from ARM.bin and adds
  the interrupts and the exception frame of each `svc` (the critical sections); `releasetest.py` measures the task stacks of the machines with the image's own stack layout
  (not Sofar's V3.60 or older images) and checks them against the deepest interrupt. `flashcheck.py` step 4
  covers the -Os Community Edition files. The CMake build gives the same ARM.bin as `gccbuild.py`. The emulator
  stops with a fault when code runs outside flash and RAM (it walked unmapped memory, gigabytes in a minute).

## CE 4.0 (2026-12-14)

CE 4.0 follows CE 1.8; there is no CE 1.9, 2.x or 3.x. Only the numbering changes: "1.8" was read as older than
Sofar's 3.64, which it is built from. Still based on Sofar's V3.64, with its DSP files.
Described in [docs/whats-new/whats-new-4.0.md](docs/whats-new/whats-new-4.0.md).

### Added
- **The firmware files are read completely before an update** (`CE_Update_Content`), warning only. The file the
  boot loader installs is checked by the rules of its parser: `ARM.hex` record by record (checksum, CR LF,
  upper case, addresses without a gap, whole pages, end record last), `ARM.bin` by size; both: stack
  and start address in the first 8 bytes. With both files on the card their contents are compared (length, CRC-32).
  New warnings: damaged, cannot be read, not the same firmware, could not be checked (30 s). The
  card is read in pieces of 8 KB, the other tasks run in between. Release test group `updatefile`; `updates` runs
  the three groups about updates.
- **The battery's own protections in words** (`CE_BatMsg_Step`, frame 0x359 bytes 0-1, type PYLON; the module's number
  from 0x37A..0x37F when the battery sends them, "Battery 5: too hot"): home screen row 1
  ("Battery: over voltage"), *Module State* with the time, two lines in the SD card event log whatever its setting (begin with
  values, end with time and duration; 10 an hour). The text goes 10 s after the bit, the end line is written after 30 s; both also end when the battery is silent. Display
  and logging only; the red LED is on with the text (new for over voltage), Sofar's Event List and register 0x23D are
  unchanged. Release test group `batmsg`.
- **SD Card Event Log: lines about what the CE does by itself** (`CE_Act_Step`, Task09): cell limits, rest of Soft charge, Run Once,
  Pause Battery Current, the RS485 bus guard, start of the controller; beginning, end, duration and reason. Only with the
  setting on (the EPS and battery protection lines are still written always). Read only: the states are compared once a second.
  10 beginnings an hour. Release test group `celog`.
- **Why the controller last restarted** (`CE_Rr_Step`): *Community Extras → Build Information* renamed **System Information**,
  page 2 titled "Boot Loader", new page 3 "Restarts" (running for, "Last restart", "Uptime before", RS485 bus guard count);
  registers 0x1288 (reason) and 0x1289 (minutes before), and the start line of the SD card log. From RSID (kept by
  `main()`) and a note in the RTC register GPREG0 that each deliberate restart stores just before it happens (Reboot Device,
  end of an update, daily restart, link watchdog, keys, serial update; the fault handlers store "crash" when there is
  none); GPREG1/2 count the minutes; GPREG3 holds the version that ran last, so the first start after an update from an
  older firmware (which leaves no note) reads "update". One store per restart, no other change to any restart path. The emulator keeps the
  RTC registers through a reset and sets RSID by the kind of restart. Release test group `rstwhy`.
- **Docs: the work modes for users** (`docs/work-modes.md`): Auto, Time-of-use, Timing, Run Once, Passive, Peak
  Shaving in plain words, when to use which, examples, the Community Edition's changes.

### Fixed
- **Boot loaders `FFE9C95E` and `E31D6B26` are 2.0** (shared by owners; v2 compiled again, the same behaviour when run on
  the PC): `CE_BootKind` in `ce_menu.c`. CE 1.8 took them for unknown: page 2 showed "?", the update check asked for both
  files, and the update mark was ended at once instead of after 45 s, so v2's second installation after a failing new
  firmware did not happen on them. `FFE9C95E` came from an older board: the docs name the boot loaders by behaviour
  (v1 / v2) instead of by board. Emulator: both in the boot loader list; release test groups `display` (page 2),
  `updatewarn` (the update check) and `update` (the end of an update) cover them.
- *Stack Details* page 3: a module's internal fault (0x359 bit 1.3, "SYS") and a module that does not answer the master
  (bit 3.3, "COM") were shown as "none"; the code tested bit 7.
- Home screen: "Low cell: EPS stops" / "Low cell: no EPS" no longer lose their middle character at a refresh.
- Docs and emulator: a battery that stops talking during backup (EPS) operation. The DSPs' EPS state checks for faults
  first, so the controller's "battery does not answer" (their ID52) stops the backup output about a minute after the
  battery's last frame (read in the DSP firmware). The pages said this was not covered; the emulator's DSP model kept
  EPS running and is corrected (ID52 in the fault words, Fault in EPS; Fault with GridUVP while EPS is disabled without
  grid, as seen on an inverter).
- Docs: the Wi-Fi module's Modbus port has a different function set from RS485, not a smaller one; register writes,
  also 0x0438 / 0x0439, work on both.

### For developers
- `releasetest.py` removes the temp folders of earlier runs that were stopped (owner.pid; folders of running parallel
  groups are kept), and cleans its own folder also after a usage message.

## CE 1.8 (2026-12-12)

Described in [docs/whats-new/whats-new-1.8.md](docs/whats-new/whats-new-1.8.md).

### Added
- **Warning before an update that is likely to brick** (`CE_Update_Start`): when the file
  the boot loader needs is not on the card. Boot loader 1.0 (by CRC-32) without `ARM.hex`, an
  unknown one with only one of `ARM.hex` / `ARM.bin`, an empty file (0 bytes) in place of the one
  that will be installed, or neither file (any boot loader). Two pages with
  tiny.cc/me3000sp (docs/unbricking.md), *Cancel* (default) / *Update anyway*; nothing is written or
  sent to the DSPs before. The question about the DSPs now reads the marker of the file that
  will be installed (2.0: `ARM.bin` first). `LCD_DrawText` draws "/". Release test group `updatewarn`.
  Emulator: the SD card tab makes update cards (buttons) and chooses the boot loader the firmware finds.
- **Run Once Mode** (*Work Mode Set*, 6th line): work mode 5, charge or discharge at
  a set power (1..3000 W) for a set time (up to 24:00) from Start, optional stop SOC, then back to
  the previous work mode (default) or standby. Like Timing, `EnergyMode_0` runs first. The run is
  saved at EEPROM 0x3EA0 (copy 0x7EA0, 16 bytes, end as a clock time) and survives a restart; at
  start, mode 5 is standby until the record is checked (`settings_loadall.c`). The end (time, SOC,
  Stop) is decided in Task09 once a second (`CE_RunOnce_Step`); back to the previous mode saves it
  as the work mode (0x3E) with no checks. Sofar's work mode names (`g_txtWorkMode`, 5 rows) are
  read through `CE_WorkModeName`; `WorkMode_Set(5)` only from Start (`CE_RunOnce_Armed`), so
  Sofar's Passive timeout cannot return to it, and `WorkMode_Set(3)` from mode 5 records Auto as
  Passive's previous mode (`g_passive.unk00`); `WorkMode_Allowed` still refuses 5 over Modbus.
  Start writes the record before the work mode. Besides the clock, a count of the run's seconds
  (+ 60 s) ends a run (a clock set back adds one minute at most, without a restart in the same run). EPS first: in EPS the DSPs get
  Auto (as Sofar's Auto, where EPS is proven), in a run and in the standby after it; Start is refused.
  Screen: values right-justified, the reason when no current flows ("Held: high cell", Sofar's
  reasons, "EPS first: Run Once waits"); home row 1 "Run Once: 0:41 left" at the lowest priority;
  home reasons in mode 5 standby "Run Once: done / stopped / SOC limit". Release test group
  `runonce` (also EPS, a run that ended while the inverter was off, the Passive paths).
- **Wi-Fi Link** (*Community Extras → Wi-Fi Module → Wi-Fi Link*, behind the installer password):
  "cut the cord". While cut, Task10 reads what comes in on UART0 and throws it away (only the time
  is noted for "Module heard ... ago"); nothing is answered or sent there (no Modbus replies, no
  Wi-Fi Module read, no factory-test `AT+`), and Task06 drops a pending serial (XMODEM) update,
  also one started over RS485. RS485 and the SD card update are not touched. EEPROM 0x3E90 (copy
  0x7E90), default not cut; until it is read at start the link counts as cut. *Wi-Fi Module* is
  now a list: *Module Details* (the read screen of CE 1.6) and *Wi-Fi Link: On / Cut*
  (`CE_WfLink`, `CE_Wifi_Cut`).
- **docs/ecoworthy-batteries.md**: EcoWorthy (Pace BMS) batteries for users: settings, Soft
  charge, balancing, the 24-hour sleep of a single pack, several packs, what the screens show.
- **Module State**: *Stack Details* page 1, OK (menu and home screen), shows the
  counts of CAN 0x372 (online, charging off, discharging off, offline or both off; offline taken
  out of Pylontech's blocking counts) with a note on what they mean; OK there opens *Per-Module
  Details*. Row 7 of page 1 says "Charging off / Discharging off / Modules off  k of N" or "Chg off
  x, dischg off y" while 0x372 counts one; row 8 is now "Press OK for module state". *Cycles
  (average)* moved to page 2 row 8; OK on page 2 does nothing now. Emulator: `Battery.module_counts`
  (0x372 with newer firmware). `CE_Pyl_Counts`, `CE_Ms_*`.
- **Emulator: the battery as a table of modules** (Pylontech battery tab): one row per module
  (model, SOC, temperature, lowest / highest cell, a condition such as Charging off, Offline or a
  protection, answers the module requests); the number of rows is the stack size. Every frame
  the battery sends is derived from the rows as a V2.3 master does it (0x351 0 A and 0x35C when
  no module takes a direction, 0x355 SOC, 0x359 count and flags, 0x372 counts, 0x373..0x377,
  0x379, the replies to 0x4000000, RS485 per address); charge goes only to the modules that take
  it and are not full / empty; every module offline = a silent battery. A SOC slider sets all
  modules. Buttons for all modules (All normal, Every module a fault, Cold, Hot, stacks 2 x US5000
  and Mixed 7) and for the selected ones (High cell, Low cell). Saved in `settings.json` with the
  SOC, kept over restarts; an older `settings.json` is taken over once. It replaces the Modules,
  temperature and cell sliders, five checkboxes and the Module State choice. Scripts keep the
  stack-level values (`Battery.packs` None); `emulator/stacktest.py` checks that they send the
  same frames as before (`stack_golden.json`) and checks the derivation (49 checks).
- **Emulator: an EcoWorthy 314 Ah battery** (Pace BMS 2.10; battery tab, *Battery*): one row per
  pack, behaving as its decompiled firmware does - one frame every 200 ms (0x359 "pN" without
  over-voltage flags, 0x351 with its own limits, 0x355 SOH 100 and no cycles, 0x356, 0x35C with its
  latches, 0x35E, 0x373, 0x379), nothing else and listening to nothing; protections from the
  packs' cells, voltage and temperature (a fast full charge ends with a cell over-voltage trip, a
  gentle one does not); packs dropping off the link; a single pack sleeps after 24 h below 0.5 A
  until its button is pressed (the inverter then reports the lost BMS); RS485 0x42 with 16 cells.
  Protections and their release values from EcoWorthy's PowerMega 314 manual, alarm levels assumed (`emu/pace.py` `PACE_PARAMS`). `stacktest.py`: 108 checks.

- **Build Information page 2** (Down / Up): the version of Sofar's boot loader, found by the CRC-32 of
  0x00000..0x17FFF (`k_biBoot`: `5B677999` = 1.0, older board; `632F017E` = 2.0, newer board; else
  "?"), the CRC itself, and the free heap. Worked out once with plain reads through a volatile
  base, `CE_BuildInfo_Boot`. The boot loaders' own text is "V100" in both.
  With an unknown one, OK on that page saves 0x00000..0x17FFF to the SD card as `BOOT-<CRC-32>.BIN`
  (`CE_BootSave`; never offered with a known one) and asks to share it: tiny.cc/me3000boot (docs/bootloader.md).

### Changed
- **Emulator about twice as fast, same results** (`emulator/emu/blocks.py`): Thumb code is translated into
  Python functions, and a critical section no longer ends a slice when nothing is pending. Compared with the
  plain interpreter by the new release test group `lockstep` (`ME3K_INTERPRETER=1` switches back). All
  release tests: 7 minutes instead of 16.
- **The end of an update**: the mark 0x55 (EEPROM 0x2000, copy 0x6000) is written after
  45 s of running (`CE_UpdMark_Step`, Task09), not at once in `Settings_LoadAll`, but only with boot
  loader 2.0, known by its CRC-32, and only after an update from the card (0xAA; after a serial one,
  0xA5, 2.0 erases the application at every restart): a firmware that hangs or restarts before that is installed from
  the card again. With any other boot loader, also an unknown one, at once as before (1.0 writes the
  mark itself anyway). The state of the DSPs does not matter; the time is below the 60 s after which
  Sofar's link watchdog restarts the controller when the DSPs are dead. An update started meanwhile keeps its own mark (`CE_UpdMark_New`). *Reboot Device*
  before the 45 s ends the update first (`CE_UpdMark_EndNow`).
- **Documentation**: new [docs/bootloader.md](docs/bootloader.md): Sofar's two boot loaders, read
  from one inverter of each hardware revision and compared. The older board's erases first, installs
  only `ARM.hex` and ends the update itself; the newer board's looks for the file first, prefers
  `ARM.bin`, leaves the end of the update to the new application (so one that faults at its start
  is installed again from the card, but a half-written one is started when the card cannot be read), starts a watchdog and takes an update over UART0 (XMODEM, mark 0xA5). Only
  the older one drives P0.6 low, the likely reason for the dark picture there. flashing,
  flashing-details, limits, hardware, eeprom, wifi-interface, wifi-module, two-bugs-in-depth and
  gcc/README corrected to match.
- **Documentation, the dark picture of Sofar's 3.x**: it belongs to the older board, not to "the v1
  screen" (both boards use v1); the panel choice came with Sofar's 3.00 (2.90 has none); the older boot
  loader drives P0.6 low after a reset, and neither changes it after a restart by jump.
- **Per-Module Details**, "No answer from the battery": the text now says only some batteries
  send per-module data (newer Pylontech firmware) and most others do not (an EcoWorthy 314 Ah on
  Pylontech CAN does not).
- **Stack Details**, "Cycles (average)": "--" when 0x355 bytes 6..7 (Pylontech's cell count) are 0:
  a Pace BMS (EcoWorthy) pads 0x355 to 8 bytes with zeros. Emulator: `Battery.pace`.
- **Stack Details**, "SOH": "--" when the master is a Pace BMS (0x359 "pN") and SOH is 100: its
  firmware sends a constant 100. Any other value is shown.
- **Stack Details** page 3: "Master firmware" became **Master battery**: 0x359 bytes 5..6 (ID: "PN",
  "pN" from a Pace BMS, "MR") and the 0x35E version ("PN, V2.3"). Per-Module Details "No answer"
  names a Pace BMS when the ID is "pN" (the request is still sent). `CE_Pyl_Id`.

## CE 1.7 (2026-12-10)

Described in [docs/whats-new/whats-new-1.7.md](docs/whats-new/whats-new-1.7.md).

### Added
- **Per-Module Details** (*Community Extras → Pylontech Batteries*): every module of a Pylontech
  stack. Pylontech firmware (US5000 V2.3) answers the 29-bit requests 0x4000000 (4 frames per
  module: cells, current, voltage, temperatures, SOC, SOH, capacity, MOSFET states, status bits,
  error code) and 0x5000000 (serial numbers), the master for all modules. Sent only while the
  screen is open: 0x4000000 at once and every 10 s, 0x5000000 2 s after a 0x4000000 while a
  listed module has no serial number (3 times at most), never two requests within 2 s
  (`CE_Mod_Request` in `BmsCan_Poll`, `CE_Mod_Record` in `BmsCan_OnRx`). List of the modules (8 a
  page: model by capacity, SOC, state), two pages per module, a status page with every active
  bit. Values older than 25 s and fields that read FF show "--"; "No answer from the battery"
  after 3 s, "No CAN communication" when the CAN poll does not run (battery on RS485). Tried on
  a mixed stack of 7 for 18 hours (1159 of 1161 requests answered), and the menu on the same
  stack; a single US2000C does not answer. Emulator: the battery answers both requests (`Battery.answers_module_requests`), stack
  size up to 16, a mixed stack (`module_caps`), every module with a different fault
  (`faults_all`), 0x374..0x377, 0x379, the version in 0x35E, 0x355 with 8 bytes (`firmware`).
  Docs: pylontech-can.md "Per-Module Details", the reply layout and what real batteries answer in
  batteries/pylontech-can-protocol.md. Release test group `pylontech` (12 checks): Stack Details
  pages 1..3, OK on the cells page and Back (menu and home screen), the list, a module's pages,
  faults and the status page, the requests only while open and 2 s apart, a battery that does
  not answer. (The research build option `CE_MODULE_LOG`, which was
  never in a release, is gone.)
- **Per-module data over Modbus** (registers 0x1300.., `CE_REG_MOD_*`): a client writes 1 (2: with
  the serial numbers) to 0x1300, reads the state 0x1301 (0 never, 1 busy, 2 done, 3 not every
  module answered, 4 no answer, 5 not possible), then 0x1300..0x1307 (read counter, age, modules
  answered / reported, master firmware, mask of the modules that answered), 16 registers a module
  from 0x1500 (the words of the battery's 4 frames in order, word 8 the module's age) and 8 a
  module from 0x1700 (serial number). The CAN poll sends one 0x4000000 per read (and one
  0x5000000 for 2), at least 10 s after the last 0x4000000 of the screen or Modbus, which share
  one scheduler (`CE_Mb_Step` in `CE_Mod_Request`); the write handler only counts the writes, so
  the state reads busy from the write on and an earlier "done" is never taken for the new read.
  Nothing is sent without a write; the screen behaves as before. Release test group `modules`
  (19 checks). Emulator: the RS485 client tab reads the modules (*Read modules*,
  `Rs485Client.read_modules`); the battery can leave modules out of its replies (`silent_modules`,
  *The last module does not answer*) and logs the inverter's requests (`PylonCan.module_requests`).
- **Emulator: a Wi-Fi module on UART0** (`emulator/emu/wifi.py`, tab "Wi-Fi module",
  `headless.py --wifi pass|cmd`): the built-in module or the stick of newer units. It polls the
  inverter with Modbus reads in its normal mode, answers `+++` / `a`, the read-only `AT+` queries
  with invented values and `AT+ENTM`, and can start in command mode as the real one did after
  restarts. Release test group `wifi` (9 checks): the *Wi-Fi Module* screen against it in both
  modes and without a module; the read sends only read-only queries and always ends with
  `AT+ENTM`.

### Fixed
- **DSP update: DSP2 failed on the first run ("Update DSP2 Fail!(8)").** With `.bin` files
  `DspUpg_SendFile` does not read DSP1's answer to its last record, and `Dsp_UpdateBothFromSd`
  did not clear the UART1 receive ring before DSP2: that answer (`3A 02 00 C4`, seen on an
  inverter) passed DSP2's start check and the transfer ran one answer behind until a record was
  lost. Now `Uart1_FlushRx()` (after 20 ms) before DSP2's start; the bytes sent to the DSPs are
  unchanged (emulator, silent DSPs: the same start frames as CE 1.6). Confirmed with an
  experiment build that counted the cleared bytes: 4 bytes on each forced update, both DSPs OK on
  the first try. Same code in the vendor's V2.90 / V3.60 / V3.64. Docs: flashing-details.md "Why
  the second DSP fails".
- **CAN 0x305 Values: the cell data comes back after a battery restart.** Pylontech firmware
  (US5000 V2.3, disassembled) sends its extended frames (0x373 ...) only after a 0x305 of 8 zero
  bytes and a 0x307 "VIC", and forgets both when it restarts; with the setting on, 0x305 always
  carried values, so a battery that restarted under a running inverter sent no cell data any more
  (Stack Details, the cell limits and Soft charge stood aside). Now, for battery type PYLON, 20 s
  of battery frames (0x351) without a 0x373 make the next 5 frames 0x305 zeros, once; again only
  after the cell data has come back or the battery has been silent for 5 s (`CE_Can305_Fill`,
  `s_pyl373Tick`). Setting off: unchanged. Emulator: the battery stub can follow the rule
  (`Battery.ext_needs_305_307`); release test group `can305`: 11 more checks (a restart of 8 s and
  of 2 s, no zeros while cell data arrives, one burst for a battery without cell data, the setting
  off). I/O with the default settings identical to the previous build (iocompare --ref).

### Changed
- **Pylontech Details is now "Stack Details", on four re-arranged pages.** Page 1 the battery
  (one value a line; new: capacity next to the module count, average cycle count from 0x355
  bytes 4..5); page 2 the cells: lowest / highest voltage and temperature with the module each
  is in ("module 5" for the battery's text `0105` of 0x374..0x377: group 01, module 05; "G2 mod
  3" for another group; without these frames the value at the right edge), OK opens Per-Module
  Details, also from the home screen (Back returns to the page); page 3 charge and discharge
  side by side (enabled, voltage, highest current), requests, errors, warnings, the master's
  firmware version (0x35E bytes 5..6); page 4 Soft charge, unchanged. Gone: "Cell diff", the
  second copy of the cell values on page 1. Screenshots renewed.
- **The image is as long as Sofar's longest, V3.00: 383,224 bytes (was 355,112, V3.64's).** It
  ends at 0x758F8 (marker at 0x758D8), in flash sector 0x70000..0x77FFF, which V2.90 and V3.00
  used too; `ARM.hex` has exactly the records of Sofar's V3.00 file (address, length, type).
  28,112 bytes more room: 33,771 free. `release.MAX_SIZE` follows. Installed on an inverter at
  this length with the test builds before the release.
- **gccbuild: the texts of the Community Edition's files in a section per function.**
  `gcc/port/ce_*.c` are compiled with `-fmerge-constants` and the merge flags of their
  `.rodata*` sections are cleared afterwards (`unmerge`): the one 6 KB block of texts of
  `ce_menu.c` no longer fitted a gap between the islands (ld exit 5). Nothing is merged (ld
  cannot with `--enable-non-contiguous-regions`); 172 bytes more, but the gaps are used better.
  The recovered source is compiled as before.
- **Build Information: the inverter's revision and the screen setup, values right-aligned.**
  New lines *Board* ("old, Wi-Fi inside" / "new, Wi-Fi stick") and *Screen setup* ("v1" / "v2");
  a DSP that does not run the package's version turns the label *DSP versions* into *DSP
  DIFFERS!* (was the bottom line "DSP version differs!"). Labels left, values right (`CE_Row`).
  The revision is `g_keyPinsAlt` (P0.19 / P0.20 at
  start-up: 0 = keys on P0.23..26; 1 = keys on P1.18..21 and the ADC logic interface); the screen
  setup is `g_lcdPanelType` (P0.6), which was shown alone as "HW sub-revision v1 (old) / v2
  (new)". Tried on one inverter of each revision: older (Wi-Fi module inside, pull-out antenna)
  = old board, newer (Wi-Fi stick port, other screen) = new board; both screen v1, so P0.6 is
  not the revision. Docs: hardware.md "Two revisions of the inverter";
  "built-in Wi-Fi module" corrected everywhere (newer units take a stick).

## CE 1.6 (2026-12-07)

Described in [docs/whats-new/whats-new-1.6.md](docs/whats-new/whats-new-1.6.md).

### Added
- **Timing Mode: three windows, each Charge or Discharge.** Windows 1 and 2 are Sofar's (`g_timingCfg`, EEPROM 0x2010, Modbus 0x1201..0x1206);
  window 3 is new (EEPROM 0x3E80, copy 0x7E80). A type for each window and window 3's ON/OFF go
  into the existing ON/OFF record 0x3E40 (bytes 4, 5; CE 1.4 / 1.5 read byte 2 alone). Settings of
  an earlier version carry over: window 1 Charge, window 2 Discharge, ON/OFF as they were, window 3
  Discharge and OFF. Windows that are ON must not overlap, whatever their type (Sofar's rule,
  applied to every pair: menu, `Timing_CheckWindows` for 0x1200 = 2, and the new registers). Menu:
  the *Window* line is OFF / Charge / Discharge (was ON / OFF), the other two windows on the first
  two lines. Modbus: 0x1282 ON bits, 0x1283
  type bits, 0x1284..0x1286 window 3, 0x1287 = 1 checks and saves them together (exception 3 on an
  overlap); the rest of the CE block stays read only. `CE_Timing_Command` in `EnergyMode_2`,
  `CE_Timing_WindowsOk` in `Timing_CheckWindows`, `CE_WriteHoldingReg` in `Modbus_WriteHoldingReg`
  (`gcc/port/ce_menu.c`). Release test group `timing`: 23 checks (migration from a CE 1.5 record,
  two charge windows, window 3, the registers).
- `firmware/tools/releasetest.py`: a memory limit for the whole run (6 GB, job object on Windows),
  as the release script already sets.
- **Community Extras -> Wi-Fi Module**: what the Wi-Fi module on UART0 (built in, or the stick of newer units) says, read with its
  AT commands (about 4 s, when the screen opens; OK reads again): router connection, IP, mode, own
  access point, module ID, firmware, and when the module last polled the inverter. Down shows the
  passwords (own access point, router, set-up page) after the installer password; nothing is
  saved. Read-only queries, always `AT+ENTM` at the end, so a module stuck in its command mode is
  put back into normal operation ("command mode fixed" for 10 s). Not in the factory test mode.
  The read runs in Task10 (`CE_MODIFIED` hook before `Uart0_RxFrame`); `CE_Wifi_*` in
  `gcc/port/ce_menu.c`. Developer page: docs/wifi-module.md, docs/wifi-interface.md.
- **CAN 0x305 Values** (*Community Extras*, off by default): the frame 0x305 the inverter sends to
  a CAN battery every second carries the battery's voltage (0.1 V), current (0.1 A, negative while
  charging), temperature (0.1 °C) and SOC (0.1 %), little-endian, in the layout of SMA's Sunny
  Island 6.0H, for devices that listen on the bus (issue #1). Off: 8 zero bytes as before. The
  values are those of the Modbus registers 0x20E..0x211; the temperature keeps the battery's own
  tenths from its 0x356 (the register has whole degrees, cut toward zero: 10.8 °C -> 10), also below
  0 °C, where the Pylontech handler gives the register an unsigned value. EEPROM 0x3E70 (copy 0x7E70). The CAN link
  test of battery type 6 (0x305 with 00..07) is not touched. `CE_Can305_Fill` in
  `gcc/port/ce_menu.c`, called from `BmsCan_Poll` (`src/app/bmscan_poll.c`). Release test group
  `can305` (14 checks; V3.60 as the control). Tested by @Tinbum1 on two inverters, one with
  Pylontech and one with Growatt batteries: the values are read correctly, nothing else changes.
- `firmware/tools/testrelease.py`: test builds as GitHub pre-releases (`test-v<version>-<name>`),
  deleted at every full release (docs/releasing.md).

### Changed
- **Built on Sofar V3.64; the package ships the V3.64 DSP firmware.** The DSP link of V3.64 was
  compared word by word with V3.60: no frame layout and no DSP RAM address changed; the master DSP
  regulates self-use on the external meter's power when *Meter Control* is on, and clears a
  status bit the controller does not use. The controller's version text `k_fwVersion` (0x59DE0) is
  "V364" (`CONST_PATCHES` in `tools/gcc_gen.py`, checked by `flashcheck`), so DSPs on V3.64 are no
  version mismatch (ID 94), Build Information shows V3.64 and the boot screen "based on Sofar
  V3.64". Marker `DSP_V364` (`ME3K_CE_DSP_VERSION`): an update from a CE with DSPs on V3.60
  updates the DSPs without asking. `reference/firmware_V364` (vendor files + generated `ARM.hex`);
  `tools/release.py` checks the V3.64 DSP hashes. The emulator's DSPs report the image's version
  and V3.64 gets no "other version" warning. Release test group `update`: DSPs on V3.60 /
  mixed versions are updated without a question.
- **"CE" in front of the version, and the Sofar version it is built from.** The numbers 1.1 .. 1.5
  were taken for Sofar version numbers. The boot screen now shows "based on Sofar V3.64" under the
  edition name and the version as "CE 1.6  <build date>" (was "v1.5 <build date>"); *Build
  Information* shows "Version CE 1.6". The package's README.txt, the emulator's README.txt, the
  release title (docs/releasing.md), README.md and docs/flashing.md say that CE numbers are not
  Sofar numbers. The marker at the end of the image and the version register `0x1273` are
  unchanged. `gcc/port/ce_banner.c`, `gcc/port/ce_menu.c` (CE_BuildInfo), `tools/release.py`,
  `tools/mkrelease.py`.
- **Home screen: "CE<version>" between the date and the time for the first minute after a start**,
  so that a look at the home screen shows which version runs after an update (debug builds keep
  "DBG" there). `CE_DateLineVersion` in `gcc/port/ce_banner.c`, called from `Home_DrawDateLine`;
  docs/flashing.md step 6 says to look there first.
- **Pylontech Details, page 2: "Cell min in" / "Cell max in"** (were "Min cell ID" / "Max cell ID").
  The battery's frames 0x374 / 0x375 name the module that holds the lowest / highest cell, not the
  cell, so a single module shows `0101` in both. Screenshot and docs/pylontech-can.md updated.
- **Image as long as Sofar's V3.64: about 7.5 KB more room for code.** The image now always ends
  at 0x6EB28 (355,112 bytes), where Sofar's V3.64 image ends, instead of right after the pinned
  constants (348,768). It stays in the flash sector V3.60 already uses, and Sofar's own V2.90 and
  V3.00 images were longer still. The C library and the `.data` image moved behind the constants
  (`FLASH_T`); the marker is the last 32 bytes, at 0x6EB08. Four blocks of the pinned constants
  that nothing uses any more (1,274 bytes) are holes the linker fills with code
  (`CONST_HOLES` in `tools/gcc_gen.py`). Free by the linker's count: 13,233 bytes (was 5,613);
  measured with filler functions, 8,608 bytes of new code fit (was 1,056), because the linker
  leaves about 4.6 KB between the islands unused, as before. The emulator
  islands and all other pinned addresses are unchanged; the hardware I/O in the emulator is
  identical to the build before (`iocompare --ref`). `gcc/me3k.ld`, `tools/gcc_gen.py`,
  `tools/gccbuild.py` (free space from ld's memory usage), `tools/flashcheck.py` and
  `tools/release.py` (limit: the V3.64 length), `tools/equivimg.py` (code area: everything but
  the pinned constant pieces). Tried on an inverter: the update installs and it runs as before.
- **Home screen: no arrows on the battery line when nothing flows.** When less than 1 A flows (by
  the DSPs) and the inverter is in Standby (or a check or a fault), or a cell protection, Pause
  Battery Current or the rest of Soft charge holds the battery, the line between the battery and
  the inverter is drawn plain, without the blinking arrows. Sofar's firmware draws the charge
  arrows whenever the current is not negative, also at 0 A in Standby. Charging at 0.3 A in
  Balancing keeps its arrows (state Charge). `CE_Home_BattHeld` in `gcc/port/ce_menu.c`, called
  from `Home_Draw`; `LCD_Icon8x7` added in `src/app/lcd.c`. About 300 bytes of flash. Three checks
  in the release test groups `cells` and `display` (two of them fail on CE 1.5).

### Fixed
- **External meter: the power sent to the DSPs wrapped round above 3,276.7 W.** `Meter_ReplyFloatKw`
  cut the power (0.1 W) to 16 bits before dividing by 10: with *Meter Control* on, 3,500 W of import
  went to the DSPs as -3,053 W. Now divided first and kept within +-32,767 W (an integer division:
  same result as Sofar's float division, no float library code). `src/app/meter.c`. New release
  test group `meter` with a fake meter on RS485 (V3.60 as the control).
  Sofar fixed this in its V3.64; found by comparing the two versions after
  [@AintBigAintClever](https://github.com/AintBigAintClever) pointed out V3.64 in
  [issue #2](https://github.com/Igor574993/me3000sp_community_edition/issues/2).
- **Settings menu, countries 2 and 27: Down on the *Anti Reflux* line did nothing**, so *PCC Limit
  Scheme Config* below it was only reachable with Up. `Menu_Settings` (`src/app/menu_screens.c`);
  checked in the release test group `meter`. Sofar fixed this in its V3.64; found by comparing the two versions after
  [@AintBigAintClever](https://github.com/AintBigAintClever) pointed out V3.64 in
  [issue #2](https://github.com/Igor574993/me3000sp_community_edition/issues/2).

## CE 1.5 (2026-12-06)

Described in [docs/whats-new/whats-new-1.5.md](docs/whats-new/whats-new-1.5.md). Soft charge has run on two inverters
(a US2000C with a weak cell, and a stack of 7 modules on two nights, the second with the source of
this release: [the log and a picture](docs/pylontech-charging.md#a-real-charge-one-night-on-a-stack-of-7-modules)),
the low-cell stop of EPS on one inverter. The fix of the force charge after a restart has run in the emulator only.

### Licence
- **The project's own work is now licensed: 0BSD for the code, the tools and the emulator, CC0 1.0
  for the documentation** (`LICENSE`, `LICENSE-docs`). Both ask for nothing and give no warranty.
  [NOTICE.md](NOTICE.md) says which parts are not the project's and are not licensed by it: Sofar's
  firmware and the source recovered from it, the DSP files, uC/OS-II, FatFs, the NXP and ARM files.

### Added
- **Soft charge** (Community Extras -> Pylontech Batteries -> Soft Charge settings; on by default, battery
  type PYLON with cell voltages only). The top of a charge follows the highest cell: at *Reduce current at*
  (3.520 V, adjustable) the charge current limit to the DSPs is lowered in steps (the battery's own,
  20, 10, 5 A, then the smallest the DSPs regulate, about 0.3 A), raised a step again (never from
  20 A to the battery's own) when the cell
  stays 45 mV under that voltage for 10 minutes without rising, and the charge is ended when the
  lowest cell has reached 3.450 V, when the highest cell goes 20 mV over it (3.540 V) at the smallest
  current, after 2 hours at the top, or when the battery (0 A), the DSPs ("full") or Max cell voltage
  end it. Then the battery rests: charge limit 0 A until the SOC is 5 points (adjustable) under the
  highest SOC seen during the rest; kept in the EEPROM over a restart. It only lowers the limit;
  switched off, the frames to the DSPs are unchanged. New: page 4 of Pylontech Details ("Soft charge: top
  balancing": charge mode, the limit of Soft charge, what the battery allows, highest and lowest cell, the reduce
  voltage, minutes of balancing, or what ended the charge and the SOC at which it is charged again; "Discharging" as the
  mode while the battery gives more than 0.5 A, the phase itself goes on), home screen texts ("Soft charge: 10 A", "Charge (full)",
  "Recharge at SOC 95%"), registers 0x127D..0x1281 and bits 0x10 / 0x20 of 0x1278, reason bit 0x80
  (`SOFAR_BUSY_HI_BYTE_REASON_BAT_SOFT_REST`) in the replies to Passive commands; a charge command
  during a rest is answered BUSY. EEPROM 0x3E50 (settings) and 0x3E60 (the rest). Described, with
  the measurements behind the numbers and a comparison with Sofar's firmware and with Victron, in
  [docs/pylontech-charging.md](docs/pylontech-charging.md). Release test groups `softcharge` and
  `softend` (94 checks).
- **A low cell stops backup (EPS) operation** (Cell Volt protections on, battery type PYLON). Up to CE 1.4
  the low-cell block was not applied in running EPS. Now, while EPS runs and the block is on, the SOC
  sent to the DSPs is 0 (`CE_SocForDsp` in `ILink_Exchange`); their refusal rule (SOC + off-grid depth
  under 101, held for 2500 passes of 20 ms) then sets the "discharge refused" alert and their EPS state
  goes to Standby, without a fault. The discharge current limit is not touched in EPS (EPS against 0 A
  ended in a permanent fault). Register 0x210, the DSPs' echo of the SOC, is put right by the
  controller (`CE_SocEcho`). After such a stop, and when the grid goes away while a block already
  holds, EPS is reported as disabled until the grid voltage has been 150 V or more in 10 exchanges
  in a row, also when the block ends first (no cycling on a cell that recovers without load);
  Sofar's daily restart waits meanwhile (`CE_RestartHeld` in `DailyRestart_Held`), because a restart
  forgets the hold. Home screen: "Low cell: EPS stops", then "Low cell: no EPS". Event log lines,
  written whatever "SD Card Event Log" says: "CE EPS low cell ..: SOC 0 to DSPs", "CE EPS stopped by
  DSPs after ..s", "CE EPS low cell over after ..s, no stop", "CE EPS not started: low cell block",
  "CE EPS allowed again: grid back". Seen on one inverter: stop after 51 s (Sofar's event
  "BatLowVoltage"), Standby, no fault. Release test group `eps` (20 checks).

### Changed
- **Cell Volt protections (the former Pylontech Protections) and Soft charge are ON by default.**
  An inverter without a stored choice has both: a first installation, and an update on an
  inverter where the switch (or one of its values) was never changed. A stored choice, ON or OFF,
  is kept. Up to CE 1.4 Cell Volt protections were off by default. Both act only with battery type
  PYLON and cell voltages on CAN. The release tests start from stored OFF records and switch on
  what they test; new checks for an inverter without records (group `softcharge`).
- **Enter Setting: "Work Mode Set" is the second line**, right after Battery Parameter (it was
  the 11th, or the 12th with Auto Test). The other lines keep their order.
- **Every "Success" / "Fail" message of the settings closes with either OK or Back**, both going
  where the one working key went before. Sofar's firmware closed most of them with Back only (Clear
  Energy Data, Set Country, Function To Set Country, Set Time, Set EPS Mode, Logic interface,
  Passive mode, Safety Param., ForceCharge, EPS Changeover / PF / QV time, Control 81.S1, Battery
  Paras set complete) and the Battery Parameter values with OK only; on Clear Events a second OK
  cleared the events again.
- **Clear Events asks first: "Clear all events? OK: clear, Back: cancel".** Sofar's firmware drew
  nothing after the first OK: the list stayed on the screen with Up and Down dead, as if frozen,
  and the next OK cleared all events without a word.
- **Pylontech Details, pages 2 to 4: every value with its unit ends at the right edge of the
  line** (they stood in a column of their own, with the units and the texts sticking out by
  different lengths).
- **Battery Parameter: Back leaves the battery type list** and returns to Enter Setting with
  nothing changed. Sofar's firmware locked Back there: the only way out was picking a type.
- **Community Extras: one entry for the Pylontech battery, "Pylontech Batteries"**, in place of
  "Pylontech Details" and "Pylontech Protections". Under it: *Details* (the pages), *Cell Volt
  protections* (Max / Min cell voltage) and *Soft Charge settings*, both behind the password. Below
  the list: whether the cell protections and Soft charge are on. The hint in the battery's
  Over(V)Protection setting points there.
- **The release tests use every core**: `releasetest.py` and `mkrelease.py` run as many groups at
  the same time as the PC has cores (`--jobs N` for another number; it was at most 4), and start
  the longest groups first (`softcharge`, `softend`, `cells`). `mkrelease.py` now runs every group,
  also `rs485dead`, `softcharge` and `softend`.
- **RS485: one block of Community Edition registers, 0x1270..0x128F** (function 0x03, read only),
  read with a single request (`01 03 12 70 00 20`). Besides the uptime and the bus guard count
  of CE 1.4 it holds the version of the Community Edition (0x1273), the free heap (0x1274), the
  lowest and highest cell voltage of the Pylontech battery in mV and their age (0x1275 ..
  0x1277), the state of the cell protections and of the pause (0x1278), the two cell limits
  (0x1279, 0x127A) and the time left of a block (0x127B, 0x127C). Registers without a meaning
  read 0, so later additions do not change the request. Names `CE_REG_*` / `CE_PROTSTATE_*` in
  `firmware/include/me3k_enums.h`; [docs/rs485-modbus.md](docs/rs485-modbus.md#community-edition-registers).
  A read of more than 97 registers above 0x1000 is refused with exception 3 (the original
  accepted up to 149; no run of existing registers was that long). Release test checks (groups
  `rs485`, `cells`, `battery`).

### Fixed
- **No force charge right after a start (battery type PYLON).** Sofar's rule "charge with 500 W and
  block discharging when the battery is under 46.6 V or at SOC 15 % or less" (`EnergyMode_0`) ran in
  the first seconds after a start with SOC 0 and 0 V, before the battery and the DSPs had reported,
  and held force charge until its next pass, up to a minute later. Seen on inverters as a short force
  charge after a restart, and in Passive mode as BUSY (0x0103) to every command meanwhile. The same
  pass applied the on-grid Discharge Depth to that SOC of 0 and blocked discharging (Passive
  discharge commands BUSY). Both rules now wait until the DSPs have reported a battery voltage and
  the battery its SOC (an SOC other than 0, or a CAN frame 0x355; without an SOC a voltage under
  46.6 V still counts), for at most the first 2 minutes after a start; after that they run as in
  the original: `CE_PylValuesIn`. Other battery types unchanged. Release test group `restart`: a
  start in Passive with the battery silent for 30 s (fails on CE 1.4: BUSY from 10 to 40 s), a battery
  that stays silent (force charge after 2 minutes, as before), and a battery at 10 % that still
  gets force charge.
- **The "today" energy counters no longer go back when the controller restarts** (registers
  0x218..0x21B and the other "today" values, the Energy Statistic page, the sums made at midnight).
  The counters are the DSPs' own. The DSP saves them to its EEPROM only now and then (about every
  15 minutes, an estimate) and reads them back from there at every hello of the controller, so after
  the daily restart, Reboot Device or a software update they came back up to that much lower; in
  Sofar's firmware too. The controller now keeps the lost part as an offset per counter and adds it
  until the DSPs start a new day (`CE_Energy_Take` in `gcc/port/ce_menu.c`, called from
  `ILink_Exchange`). After a start it compares with its own saved counters when their date is today.
  Not covered: a start after a crash or a power cut, where the controller's own copy is up to 10
  minutes old. Release test group `energy`.
- **SD card: files and folders get the right time stamp.** Sofar's code put the seconds into the
  FAT time stamp unhalved, so from 32 s on the minute could be one too high, and at 30 or 31 s the
  time was invalid and Windows showed none.
- **Timing Mode: a saved window takes effect at once.** With Timing Mode already the work mode,
  Save in the Timing Mode menu (also switching a window ON / OFF) stored the windows but left
  them to the energy manager's next run, up to a minute later; the inverter went on charging or
  discharging by the old window meanwhile. Save now runs it at once, as Sofar's own menu did.
- **"Run firmware update again" no longer flashes up after a start.** The hint under "Communicate
  Fail" appeared about two seconds after the home screen, which a healthy inverter can need for
  the handshake with its DSPs, most of all right after an update. It now needs 5 seconds without
  an answer from the DSPs.

### For developers
- **About 2 KB more flash free:** the SysTick setup at start (`src/ucos2/os_cpu_c.c`) computed
  0.96 x (CALIB + 1) in double precision, the only use of double arithmetic in the image, which
  linked the library's double routines. It is now integer arithmetic with the same result for
  every possible register value (checked exhaustively); the C library shrinks from 6544 to 4532 bytes.
- **The build compiles with warnings** (`-Wall -Wextra -Wshadow -Wformat=2 -Wduplicated-cond
  -Wlogical-op`, without the kinds that are only noise in decompiled code) and reports 0. Known,
  checked cases in Sofar's code and NXP's library are switched off per file and per kind
  (`WARN_OFF` in `tools/gccbuild.py`).
- **Emulator: a grid outage with EPS.** `PowerModel.outage` in `emulator/emu/dsp.py`: grid voltage 0,
  state 5 (EPS) while the EPS byte is 0x55, the battery answers and the DSPs' refusal rule allows
  it, else Standby. Not modelled: the changeover time, the grid faults and the state Fault of a real
  inverter without grid and EPS, the fault of an EPS start against 0 A.
- **`releasetest.py --selftest`** runs `emulator/selftest.py` as one more process of the parallel batch.
- **What Sofar's DSP firmware does with the controller's values**: a new page,
  [firmware/docs/dsp.md](firmware/docs/dsp.md), read from a disassembly of the DSP firmware V3.60
  (which is not in the repository; the page says how to make it). It has the rule by which the
  DSPs refuse to charge (SOC 100, charging again below 96) and to discharge (min discharge voltage,
  *off-grid* discharge depth), all bits of the alert register 0x22B, what happens to every value of
  the once-a-second frame, and the energy counters. The user pages that said "not known" about the
  DSPs now give the rule ([pylontech-charging.md](docs/pylontech-charging.md),
  [pylontech-battery-protections-details.md](docs/pylontech-battery-protections-details.md),
  [rs485-modbus.md](docs/rs485-modbus.md)).
- **The emulator's DSPs follow those rules** (`emulator/emu/dsp.py`): alert bits 4..7, Standby after
  a refusal (before: "Charge" at 0 W for ever), the scaling of the current limits, the battery
  parameters the controller writes. Four release checks expected the old behaviour and now expect
  "Standby (full)" / "Standby (high cell)".
- Names settled by the DSP code: `g_dspEnergyAtHello` (was `maybe_g_energyPending`),
  `BatParams_FromDsp` (was `maybe_BatType_FromDsp`), `ILink_ClearEnergy` (was `ILink_Req50`),
  `ILink_CountryDefaults` (`ILink_Req40`), `ILink_SetRemoteSwitch` (`ILink_Req80`),
  `ILink_SetPowerLimitPct` (`ILink_Req81`), `g_logicIfImportPct` / `g_logicIfExportPct` (were
  `likely_...`). The image is unchanged by this.
- **Grid limits per country code** as the DSP firmware holds them (connection window, voltage and
  frequency stages with times, all 130 codes): [firmware/docs/dsp_country_tables.md](firmware/docs/dsp_country_tables.md).
  The DSP page also has the link commands 0x40 and 0x70..0x84, the parameter tables, and the floor
  under the charge current set-point that explains why limits of 2 A and less all give 0.3 A.
- **Times and faults of the DSPs**: one pass of their main loops is 20 ms (from their timer set-up),
  so the refusal delays are 5 s / 50 s / 0.4 s and the energy counters are saved every 15 minutes;
  the emulator uses these values. The DSP page has a table of the fault bits of registers
  0x201..0x205 with what sets each (levels and counts) for the faults that were followed.
- More names in the source: the link requests `ILink_SetReactiveMode`, `ILink_SetReactivePower`,
  `likely_ILink_SetPowerFactor`, and the Sofar function handlers whose purpose the code shows
  (`Sofar_Fn30_ClearAll`, `Sofar_Fn33_ClearProduction`, `Sofar_Fn34_ClearEvents`,
  `Sofar_Fn21_WriteSerial`, `Sofar_Fn51_SetEnergyHistory`, `Sofar_Fn62_BatModules`, ...). The
  Modbus page says what each of these functions does.
- The `maybe_` / `likely_` names are settled where the code shows what the thing does: the PV energy
  totals (`g_pvEnergyTotal`, `g_pvEnergyTotalBase`, ...), `g_forceChargeTimers` (three minute
  counters, described at the declaration), the clock chip routines (`Rtc0_WriteMarker`,
  `Rtc1_Reset`, `Rtc1_Init`, ...), `InfoRegs_LoadStartValues`, `CtDirPage_Refresh`,
  `ExtHeartbeat_Watch`. Left with a prefix: two fields of Sofar's undocumented battery records
  (`likely_cellV`, `likely_temp`) and `likely_ILink_SetPowerFactor`.
- Less compiler trickery left over from the byte-identical rebuild: the data aliases
  (`ME3K_AS_BUILT_DATA`) are gone, each replaced by a cast or the real name, and
  `InfoRegs_LoadStartValues` clears its two tables by name instead of running past the end of an
  array as the original did. Twelve functions compile to slightly different code; behaviour is
  the same.
- The logging build (`CE_SOFT_LOG`) also logs the "today" energy counters: what the DSPs come
  back with after a start, and every minute their values next to the ones shown. `softlog.py`
  lists the starts and every time a shown value went down.
- **The emulator's DSPs keep their energy counters the way the real ones do** (`emulator/emu/dsp.py`):
  eight "today" counters in the order of the controller's record, saved every `energy_save_s`
  seconds, read back at the hello, cleared when the day in the frames changes and by command 0x50.
  Before, the stub sent four "today" and four invented total values and never lost anything.
- **Soft charge log**, a build option (`gccbuild ... --define CE_SOFT_LOG`, not in releases): a line
  with the state of Soft charge, the battery's values and what the DSPs say goes to the event log
  on the SD card every 5 seconds and at every change. `firmware/tools/softlog.py` reads the card
  and lists the changes and what to look at; `softlogtest.py` tests the option.
  [docs/pylontech-charging.md](docs/pylontech-charging.md#logging-a-charge-build-option) has the
  columns, and the night on a stack of 7 modules that changed the rule "up".
- **A build with a developer option says "DBG"** on the home screen, between the date and the time
  (`CE_SOFT_LOG`, `CE_CAN_MONITOR`; `CE_DEBUG_BUILD` in `firmware/include/me3k/ce.h`). A normal build
  is unchanged.

## CE 1.4 (2026-12-04)

Described in [docs/whats-new/whats-new-1.4.md](docs/whats-new/whats-new-1.4.md). The Timing Mode menu and the daily
restart fix have run on two inverters as test builds, and the image of this release has been
installed on an inverter and works there. Whether RS485 no longer goes silent can only show over
months of use.

### Changed
- **Timing Mode: a new menu.** Work Mode Set -> Timing Mode opens an overview of the charge and
  the discharge window (ON/OFF, times, power, what the inverter does now) instead of Sofar's 24
  digits in a row. A window opens with OK: Window ON/OFF, Start, End, Power (each edited digit by
  digit on its own), Save; Back leaves without saving. The other window's times are shown. Selecting
  Timing Mode makes it the work mode; if the saved windows are refused, the reason is shown and
  saving a corrected window activates it. Sofar's overlap rule is kept (the end minute belongs
  to the window); a refusal says how to fix it ("Start discharge at 15:01").
- **Timing Mode: a window can be switched OFF.** In its time the inverter is in standby; the home
  screen says "Timing: window is OFF". Sofar's only way was a power of 0 W, which keeps the power
  stage running (about 60 W from the battery). A window that is OFF cannot overlap, also for
  RS485 (work mode 2 through register 0x1200). The times and powers stay at Sofar's EEPROM place
  and Modbus registers 0x1201 .. 0x1206; ON/OFF is a new record at 0x3E40 (both ON without it).

- **Pylontech Protections: default Min cell voltage 3.155 V.** A battery was seen to switch
  itself off at 3.130 V, and the block needs three readings (about 3 s): the old default left
  too little room. Resume level accordingly 3.255 V. Only inverters that never saved the setting get
  the new default: switching the protection on saves the limits, so an inverter that has it on
  keeps its value (set it under Community Extras -> Pylontech Protections).

- **Pylontech Protections: a block holds at least 30 minutes** (was 15) after the last reading at
  the limit, still also until the cell is 0.100 V back inside it. At the top a full battery's cell
  relaxes within minutes, so the waiting time alone decided: about four short top-ups an hour
  became two. Near empty fewer short discharges. The "Resume: ..., 28m" countdown follows.

- **RS485: uptime registers 0x1270 / 0x1271** (function 0x03, read only): the seconds since the
  inverter started, 32 bits. A client that sees the value go down knows the inverter restarted and
  its passive mode is standby again (it is not saved; Sofar's design), and can send its mode at once.
  Sofar's firmware answers these registers with exception 2. Names `CE_REG_UPTIME_HI` / `_LO` in
  `firmware/include/me3k_enums.h`; [docs/rs485-modbus.md](docs/rs485-modbus.md). Release test checks.

- **RS485 (Sofar function 0x42 "passive mode", 0x49 heartbeat): the cell protections and Pause
  Battery Current are visible in the reply.** While a cell protection blocks charging, a charge
  command is answered "busy" (3) with the new reason bit 0x10; while one blocks discharging, a
  discharge command with 0x20; during the pause both with 0x40. The mode is taken over, as for a
  full or empty battery. Before, the inverter answered "accepted" and then did not charge, without
  any hint. The bits only come for the direction the passive mode asks for (charge: 0x10 / 0x40,
  discharge: 0x20 / 0x40, auto: all, standby: none). The values have names in
  `firmware/include/me3k_enums.h`; the table is in `firmware/docs/passive_commands.md`. A client
  that treats every "busy" to a charge command as a failure should accept these too.

- **Home screen: the state names the cause of a block in every state of the blocked direction**
  ("Charge (high cell)", "Disch. (low cell)", "Standby (high cell)", "Charge (paused)"), not only in
  Standby. One rule in `gcc/port/ce_menu.c` (`CE_ChgBlockedByCell`, `CE_DisBlockedByCell`, the
  causes) now serves the state text, the "Resume" line, the cell value next to the battery and the
  Modbus busy reasons. In Standby a cell block is named only if it blocks the direction Sofar's
  energy manager asks for; otherwise Sofar's reason ("Timing: outside windows") shows. Sofar's
  status line no longer writes its "*" into row 1 while that row shows the Community Edition's
  text (one character flickered). The "Resume" line, like the cause in the state text, only appears while the
  inverter goes the blocked way (not while it charges with discharging blocked); with both blocks
  it names the one of the current direction.

- **Build Information shows the HW sub-revision**: "HW sub-revision v1 (old)" / "v2 (new)", the LCD
  panel the firmware detects at start-up from P0.6 (`g_lcdPanelType`; named `LCDPANEL_OLD_V1` /
  `LCDPANEL_NEW_V2` in `include/me3k_enums.h`). The new screen is the one driven with the picture
  offset of 24 columns.

- **Build Information shows the free heap**: "Free heap 7904 of 8032" (bytes). It is the part of
  the heap area that `malloc` has never asked for, so the least that was free since the start;
  it only goes down, and 0 would mean the heap ran out (`Heap_NeverUsed`,
  `gcc/port/syscalls.c`). The only user of the heap is the read-back check after an EEPROM
  write, which the emulator replaces: there the line always shows the full size. The edition
  name moved up one row to make room. Release test check (group `display`).

### Fixed
- **Software Update: the DSP question also right after the card is put in.** The firmware looks
  for a card only every 10 s. With the card put in and "Update(This Inverter)" started within that
  time, the card counted as absent, the question "skip the DSP update?" was left out, and the
  update (which starts the card itself) programmed both DSPs although they were up to date. The
  card is now looked for at that key press. Without a card nothing changes: the update says so,
  as before.
  Release test checks (group `update`).

### Fixed (bug of the original firmware)
- **RS485 dead until a restart.** A few times a year the inverter stopped answering on RS485
  while everything else kept working, and only a restart brought it back. Two faults of Sofar's
  firmware lead there; both are reproduced in the emulator on V3.60 by putting the interrupts
  into the order that is needed, and both are fixed. Which of them it was on an inverter
  cannot be told afterwards. In depth, with the code: [docs/two-bugs-in-depth.md](docs/two-bugs-in-depth.md#rs485-silent-until-a-restart).
  - *The RS485 driver was switched on again.* The firmware sets pins of port 2 with
    `FIOSET |= bit`: read the output state of the whole port, add the bit, write all of it
    back. The pin that makes the inverter drive the RS485 bus (P2.13) is switched off by the
    interrupt at the end of a reply. When that interrupt came between the read and the write
    of such a statement elsewhere (the link to the DSPs has one about twice a second), the
    write switched the driver on again. The inverter then held the bus, heard no request and
    so never sent again, which is the only thing that switches the driver off. The same held
    for the driver of the battery's RS485 port (P2.4). Now these pins are written with the
    bit alone, which is what the register is made for (24 places).
  - *The task scheduler could lose a task.* uC/OS-II V2.52 notes the next task in two
    variables and, at the end of an interrupt, updated the second one only when a switch was
    needed; this port does the switch later, in PendSV. A second interrupt before PendSV that
    made the running task the highest ready one again left the pair inconsistent: another
    task was resumed under the priority of the running one, which never ran again. For the
    RS485 task that also starved the tasks of lower priority until a key was pressed. Now the
    pair is always written together (`OSIntExit`, one statement moved; later versions of
    uC/OS-II have it that way).
  Below both there is a net, the **RS485 bus guard** (`gcc/port/ce_rs485.c`): if the driver is
  on and nothing is being sent for about half a second, the RS485 task switches it off and
  counts that in the new register **0x1272** (read only, 0 in normal operation). A client that
  logs it shows whether an inverter ever was in that state.
- **RS485 function 0x04 with 98 or more registers wrote behind its reply buffer** (the register
  range was checked, the length of the reply was not): with 99 to 107 registers the CRC landed
  on the ring pointers of the RS485 port. No known logger asks for that; a request for more
  than 97 registers now gets no reply.
- **Daily restart: the energy counters are saved first.** Sofar's firmware restarts the controller
  once a day (outside 00:00..00:04, the first time the inverter is in Wait or Fault) without
  saving the energy counters, so up to 10 minutes of the controller's copy were lost; and it wrote
  the EEPROM inside the timer interrupt, where the bus lock cannot be taken, so the restart could
  cut into another EEPROM write. Now the timer interrupt only decides (Sofar's rules, unchanged);
  the once-a-second task saves the energy counters and Sofar's records with the bus lock, and the
  interrupt then jumps to the boot loader as before. The interrupt has the last word, as in the
  original: when the task is ready it tests once more (no update running, still Wait or Fault) and
  only then jumps, so the restart cannot cut into an update that was started while the task was
  saving; if it refuses, the task takes the "done today" mark back and the decision is made again
  later. If the task does not finish within 40 s, the interrupt restarts as the original does.
  The "done today" mark is also cleared after midnight: Sofar wrote that to the EEPROM in the
  interrupt too; now the task writes it. Today's values themselves come from the DSPs, which
  may lose a few minutes of their own at the restart: that is not changed by this.
- **`MemFill` with a length of 0 filled 65,536 bytes** (it wrote before it tested the length) and
  overwrote the RAM behind the buffer. The one call that could pass 0 (reply to Modbus function
  0x37) has been guarded since CE 1.1; now the function itself does nothing for 0. Every other length
  fills the same bytes as before.

### Emulator
- **PV is the slider value** (the option "PV follows time of day" is gone: with it the slider was the
  midday peak, and in the evening a third of it arrived). The DSP/plant and Pylontech tabs show a
  "Now:" line with PV, load, battery and grid power, the battery current and the charge /
  discharge limits from the battery and from the firmware. Every settings tab has "Restore defaults".
- **The emulated DSP keeps the state of the direction it is told to run when the power is 0 W**
  (a limit of 0 A, as during a cell protection). Before, any 0 W was "Charge", so in Auto mode a
  blocked discharge showed "Charge". Seen on an inverter: a charge with the high cell blocked stays
  "Charge".
- **New tab "RS485 client"**: a simulated controller on the Modbus port (like Sofar2mqtt). It reads
  registers 0x200..0x255 every 5 s, sends the heartbeat (0x49) every 9 s and the Passive-mode
  commands (0x42: standby, auto, charge, discharge with a power), and shows the decoded answers
  and the frames. The logic is `emulator/emu/rs485client.py`; the emulator's selftest uses it.
- **Pylontech tab: lowest / highest cell voltage by hand** (two sliders, quick buttons Normal / High
  cell / Low cell from the limits set in the firmware), to trip the cell protections. A release test charges through the RS485 client while the high-cell protection
  trips and releases.

### For developers
- **`g_stateFlags` (0x100014B0): one name per bit in all 40 files that declare it**, and a map of
  every known member: [firmware/docs/state_flags.md](firmware/docs/state_flags.md). Among them
  `serviceHold` (update / service screen: no DSP exchange, restarts held, factory passwords only),
  `countryUnlock`, `rtcSyncCnt`, `linkIdle`, `autotest`, `eventPage` (was `offGrid`, a wrong name),
  `autotestBegin1` (was `running`, misleading). New tool `tools/stateflags.py` checks the rule.
  Image byte-identical.
- **Source clean-up, image unchanged at every step** (each commit compared byte for byte with the
  one before, `tools/samebin.py`):
  - Every function and global is declared once, in `firmware/include/me3k/*.h` (were about 2,800
    `extern` statements in the C files; 9 are left, inside the NXP library and uC/OS-II). The field
    blocks `g_sysFlags`, `g_invStatus` and `g_bms` got one declaration and a document each, like
    `g_stateFlags` (`firmware/docs/sys_flags.md`, `inv_status.md`, `bms.md`); `tools/externs.py`
    lists what is left.
  - `uint8_t` / `uint16_t` / `uint32_t` instead of 317 local `#define u8 ...`; structure types and
    members named after what they hold (`BcdClock_t`, `EnergyCsv_t`, `DspReading_t`, `TouRule_t`
    ...); `g_clockBcd.month` instead of `g_clockBcd[5]`; Modbus info registers indexed as
    `g_mbInfoRegs[0x20E - 0x200]`; the hardware registers from `LPC17xx.h` instead of local copies;
    `ARMFAULT_*` masks for the faults of the ARM board.
  - Names: the placeholders (`g_unk_...`, `FUN_...`, names made of addresses) replaced where the
    code shows the meaning (2 `g_unk_` left), 81 `likely_` / `maybe_` names confirmed, the
    functions of the EEPROM records named after what they store (`DailyRestartDone_Save`,
    `ClrProdLog_Add` ...). `firmware/config/symbols.txt` follows.
  - 21 source files named after their content instead of their address (`sys_24x.c` ->
    `events_defaults.c` ...). The link order is pinned for them in `firmware/gcc/link_order.txt`,
    because the code follows the file order.
  The rules are in [docs/building.md](docs/building.md), "Rules for source changes".
- **Source: `CE_MODIFIED` markers, no `__CC_ARM` guards.** The 80 `#ifndef __CC_ARM` blocks that
  kept the recovered source buildable with Sofar's compiler are removed together with their
  legacy branches. Every place where the source differs from Sofar's firmware in what it does
  now carries a comment starting with `CE_MODIFIED` (what changed and, where useful, what the
  original did). Image unchanged.
- **Release tests: group `restart`**: the daily restart saves the energy counters first (V3.60 as
  the control loses them), is cancelled when the inverter is no longer idle, never follows when an
  update starts or the inverter leaves Wait while the task saves, the 40 s time-out of the
  interrupt, Sofar's rules unchanged (once a day, not in 00:00..00:04, not during an update), the
  midnight write done by the task (18 checks). Group `update`: the card put in right before the
  key press, and no card at all (13 checks). New group `rs485dead`: the two faults above with
  V3.60 as the control, the bus guard, function 0x04 (17 checks).
- **Names**: `DailyRestart_Check`, `g_dailyRestartDone`, `g_dailyRestartTicks` (Sofar's daily
  restart, was `likely_NightlyBootJump`: it is not tied to the night), `LinkWatchdog_Check` (60 s
  without a frame to the DSPs -> restart, was `likely_IdleBootJump`). Image unchanged by the names.
- **Release tests: group `timing`**: the Timing Mode menu driven by the keys (a refusal at
  selection, editing, Save / Back, a Save refused because of the other window), the settings
  after Reboot Device, a window that is OFF giving standby, Sofar's Modbus registers.
- **[docs/rs485-modbus.md](docs/rs485-modbus.md)**: the whole RS485 Modbus protocol in one place (functions,
  registers 0x200..0x255 with Sofar's names, fault bits, settings registers, the passive mode and its
  replies), checked against Sofar's documents, with what the Community Edition does differently.
- **Names for the passive mode** in `include/me3k_enums.h`: the commands of function 0x42
  (`SOFAR_FN_STANDBY` .. `SOFAR_FN_HEARTBEAT`,
  `SOFAR_PARAM_STANDBY`) and the mode in effect (`PASSIVE_MODE_*`, 0..7). Machine code unchanged.
- **11 names without `maybe_` / `likely_`** where the purpose is now certain: `g_dspCmdMode`,
  `EventCsv_Add`, `EnergyLog_Tick`, `EnergyCsv_AddDay` / `Month` / `Year`, `ILink_Hello`,
  `JumpToImage` / `JumpToImage2`, `Passive_ClampPower`, `SoftClock_Tick` (115 remain). Image unchanged.
- **`releasetest.py` runs several groups in parallel** (`--jobs N`, default the number of cores, at
  most 4), and the long cells group is split: `cells` (the protection, the Modbus replies) and
  `display` (the home screen, the pause).
- The initial decompilation (how the source was recovered from Sofar's image, up to CE 1.0) has its
  own section, [docs/initial_decompilation/](docs/initial_decompilation/README.md): the process
  step by step, every tool, the compiler rules, the GCC port of CE 1.0. Its tools moved to
  `firmware/tools/initial_decompilation/` (`.\t <tool>` still finds them); `firmware/tools` keeps
  the tools to build, check, test and release. `firmware/README.md` describes the folder and
  those tools.

## CE 1.3 (2026-12-02)

Described in [docs/whats-new/whats-new-1.3.md](docs/whats-new/whats-new-1.3.md). The 0x307 frame was tested on a US5000C
stack with a test build.

### Changed
- **Pylontech on CAN: the inverter also sends 0x307 ("VIC") once a second**, as a Victron does.
  Newer Pylontech firmware sends its extended frames, among them the cell voltages (0x373), only
  after it: on a US5000C stack "Pylontech Details" said "No cell data" without it. The values the
  inverter works with did not change. Only for battery type Pylontech. Details:
  [docs/pylontech-can.md](docs/pylontech-can.md).
- **Update: the question "Skip DSP update" no longer depends on one single DSP answer.** It looked
  only at the last exchange with the DSPs; one late answer, and the full update ran without the
  question (seen on an inverter on CE 1.2). It now waits up to 1.5 s for the next answer.
- Home screen: H / L shows the cell a tripped cell protection waits for.

### Fixed (bug of the original firmware)
- **Battery type Pylontech could switch itself to General Lithium for a second or two.** A frame
  0x35A that arrives before the battery's name requests General Lithium (written to the EEPROM),
  and the next 0x359 switches back. Pylontech batteries do send 0x35A (a US2000B always, newer
  ones after 0x307); it needs the inverter to start listening in the middle of a burst, so it is
  rare. With battery type Pylontech, 0x35A now never changes the type.

### For developers
- **CAN Monitor**, a build option (`gccbuild ... --define CE_CAN_MONITOR`, not in releases):
  lists every CAN ID from the battery with its last frame and saves the list to the SD card.
  `firmware/tools/canmontest.py` tests it. `gccbuild` has the option `--define NAME[=VALUE]`.

## CE 1.2 (2026-12-01)

Described with screenshots in [docs/whats-new/whats-new-1.2.md](docs/whats-new/whats-new-1.2.md). In use on one inverter
(v1 screen), updated directly from Sofar's V3.40.

### Changed
- **The update menu entry "Update(PCS)" reads "Update(This Inverter)".** PCS (power conversion
  system) is the inverter itself. Only where the English text is shown; Chinese, Italian and
  German keep the vendor's text.
- **Home screen: "Run firmware update again" under "Communicate Fail".** Seen on an inverter:
  after an update in which a DSP did not take its file it starts with "Communicate Fail". The
  line below now names the cure. It appears about two seconds after "Communicate Fail" and
  goes away when the DSPs answer.
- **Home screen: the reason for a standby**, on the line below the state: battery silent, start-up,
  Discharge Depth, the battery's own limits, Max Charge / Max Discharge (A) at 0, Timing,
  Time-of-use and Passive, or "Ready, inverter waiting" when the power stage does not start.
  Also, in standby and while charging: Sofar's low-battery rule ("Force chrg: ...") and its
  charge after 24 hours of standstill ("24h standby: ..."), which were both silent.
  The list with the conditions is in `docs/whats-new/whats-new-1.2.md`. Display only; the texts for Pause and
  the cell protections come first as before.
- Three reads in `gcc/port/ce_menu.c` went past the declared end of a structure (right address,
  but undefined behaviour); they now use a declaration without a size. No change in function.

### Fixed (bug of the original firmware)
- **RS485 silent after the update from V3.40 or older.** Meter Control moved in the EEPROM from
  0x1300 / 0x5300 to 0x1307 / 0x5307 in V3.60, which does not read the old place. Its loading code
  is wrong in two ways that V3.40's is not: the test of a copy is always true (`||` in place of
  `&&`), and a backup that could be read is never checked (`Eeprom_Read` returns 0 when it worked).
  On an updated inverter both new bytes read 0xFF, the value is neither on nor off, and neither the
  external meter nor the Modbus slave runs. Up to V3.40 a task also set the byte to off every few
  moments, except in Australia and New Zealand; V3.60 dropped that. Now: the main copy if it is
  valid, else the backup, else off. Nothing else is reset, nothing is written, and the old place is
  not read (an old "on" had no effect outside those two countries). If the two copies differ, the
  main copy (the one written first) wins. Confirmed on an inverter updated from V3.40. Community
  Edition 1.0 and 1.1 have the fault.

### Changed (source)
- Numbers that are used in many files have names now (`include/me3k_enums.h`), about 575 places:
  battery type, inverter state, work mode, command to the DSPs, keys, on / off settings, text
  alignment, time-outs, FatFs modes, DSP update results, access level. The image is
  byte-identical before and after.

### Fixed (documentation)
- The front page is shorter. `docs/flashing.md` is now a step-by-step guide for users, and
  `docs/flashing-details.md` has the details for developers. New in them: V2.90, V3.00 and V3.40
  start the update at the last digit of the password, V3.60 shows its version only behind "Service
  Code", and the screen exists in the revisions v1 and v2 (called V1 hardware before), both with
  *Hardware Version V1.00* in the menu.
- `firmware/docs/battery_types.md`: type 2 is LG Smart, 3 Alpha.ESS, 5 Dowell, 6 DEFAULT (they
  were given as unknown or as Darfon), and on Z units 1 is PYLON and 2 LG Smart.
- Backup (EPS) operation: the pages said that Sofar's off-grid Discharge Depth protects a
  Pylontech battery there. The ARM firmware does not use it for that battery type.
- The Discharge Depth block of a Pylontech battery ends at 100 − depth (20 % with a depth of
  80 %), not at 22 %.

## CE 1.1 (2026-11-30)

Described with screenshots in [docs/whats-new/whats-new-1.1.md](docs/whats-new/whats-new-1.1.md).

### Package
- **One package for every inverter**, `ME3000SP_CE_v1.1.zip`: the Community Edition as
  `ARM.hex` and `ARM.bin` (the same bytes) with the vendor's unchanged V3.60 `DSPM.bin` and
  `DSPS.bin`. The separate package without the DSP files is gone: an inverter that already
  runs a Community Edition 1.1 or later with both DSPs on V3.60 recognises the image by its
  marker and offers to skip the DSP update itself (below). On an inverter with Sofar's V3.60
  or Community Edition 1.0 the DSPs are rewritten with the V3.60 firmware they already hold.
- `ME3000SP_CE_v1.1_emulator.zip` (not for the SD card): the emulator with this image and its
  symbols, with a start script, to try the firmware on a PC with Python 3.
- Hardware: in use on one inverter (v1 screen); almost all functions have been used there.

### Added
- Main menu line 6, **Community Extras**: functions the vendor's firmware does not have.
  English only for now.
  - **Reboot Device**: asks for confirmation, then restarts the ARM controller the way the
    vendor's firmware does after a software update (save the energy counters, stop feeding
    the watchdog). In addition it holds the EEPROM lock, so the reset cannot fall into an
    EEPROM write.
  - **Build Information**: Community Edition version and build date, the Sofar version it is
    based on, the versions the two DSPs report (with a note if they differ).
  - Reboot Device is the last line of the menu.
  - **Easy Password Entry**, with **Remember Password** and **Forget Password**: enter the password once; every password
    screen then opens with it filled in (OK accepts, Back leaves, Up/Down start a new entry).
    Only a password the inverter accepts is stored. It is kept in the EEPROM at 0x3E00 (copy
    at 0x7E00), a place the vendor's V3.60 does not use, so a downgrade ignores it. Anyone at
    the front panel can then pass the password screens.
  - **Pylontech Details**: three live pages with what a Pylontech battery reports on CAN:
    SOC, SOH, voltage, current, power, temperature, the lowest and highest cell voltage and
    cell temperature (frame 0x373, which the vendor's firmware receives and ignores), limits,
    requests, errors and warnings. If the battery sends no cell data, the screen says so
    and suggests a battery firmware update; other battery types and a silent CAN bus get a
    message of their own. Confirmed with a US2000C on a real inverter.
  - **Pylontech Protections** (optional, off by default; the vendor's *Over(V)Protection*
    screen of a PYLON battery says whether they are on and where to find them): charging is blocked when the highest cell reaches *Max cell
    voltage* (default 3.550 V), discharging when the lowest cell reaches *Min cell voltage*
    (default 3.145 V). It acts when the battery's cell frame arrives, not once a minute, by
    setting the current limit passed to the DSPs to 0. A block is released when the cell is
    0.100 V back inside the limit and 15 minutes have passed. A block starts after three
    readings in a row over the limit; readings that cannot be cell voltages are ignored. Only for battery type PYLON and
    only while the battery sends cell data. Settings in the EEPROM at 0x3E10 (copy 0x7E10).
    While a block is active the home screen shows the resume condition ("Resume: >3.245V, 12m") and, in standby, "Standby (low cell)" / "Standby (high cell)". The low-cell
    cut-off has been tried on an inverter; the rest in the emulator.
  - **Pause Battery Current** (first line of the menu): sets the charge and the discharge
    current limit sent to the DSPs to 0 A in every work mode, also against an external
    controller, until *Resume* is chosen. Meant for the moment before a breaker is switched.
    It is not an isolation: the battery terminals and the AC side stay live. The state is kept
    in the EEPROM at 0x3E30 (copy 0x7E30), because the vendor's firmware restarts the
    controller once a night in standby and the current must not come back by itself; the home
    screen shows "PAUSED (Comm.Extras)" and, in standby, "Standby (paused)". Pausing and
    resuming have been used on an inverter.
  - **SD Card Event Log** (optional, off by default): events, their end and every change of
    the inverter state are written to the SD card with the readings of that moment
    (`/20yy/Event/Ev_yy-mm-dd.csv`; an event also gets the three readings before it). The
    writer is the vendor's own; in the original a guard that is tested the wrong way round
    keeps it from ever running, and its first line of a day would have gone over the file
    header. Setting in the EEPROM at 0x3E20 (copy 0x7E20).
- **Marker at the end of every image**: the last 32 bytes of `ARM.bin` (and so the last 32
  data bytes of `ARM.hex`) read `FWR_COMM_ED_v<version> DSP_<DSP version>`, for this version
  `FWR_COMM_ED_v1.1 DSP_V360`, padded with zero bytes. It tells a person and the firmware that
  a file is a Community Edition image, and which DSP firmware it is built for. The image grows
  by 40 bytes (348,768).
- **Update from one Community Edition to another: the DSP update can be skipped.** When
  "Update(PCS)" is chosen and the ARM file on the card ends with the marker, the card holds
  DSP files, and both DSPs answer and report the DSP version the marker names, a screen says
  so ("installed v1.1, new v1.x; both DSPs run V3.60: no DSP update is needed") and offers
  *Skip DSP update* (the default) or *Force DSP update*; Back cancels. With skip, the DSP part
  behaves as if the card held no DSP files (the lines read "DSP1 / DSP2 skipped (up to
  date)"), and the battery is set to 0 A first as in every update without DSP files. In every
  other case (a vendor image, a DSP on another version or silent, no DSP files) there is no
  question and the update does what it always did.
- Timing mode editor: when the entries are refused, the screen says why (a time that is not a
  time, power above 3000 W, start equal to end, overlapping windows) and OK returns to the
  editor with the entries kept and the cursor on the field to correct. Back leaves without saving. The original shows a
  general failure text and drops the entries.
- Home screen, under the battery arrow: the highest cell voltage while the battery is charged
  ("H3.45V"), the lowest otherwise ("L3.21V"). Only with a Pylontech battery that sends
  the cell data; nothing is shown without.
- Home screen: with battery type PYLON, Up/Down reach the three Pylontech Details pages after
  the three original pages (power flow, values, CT powers).
- All selection lists (main menu, settings and the lists below them): Up on the first line
  goes to the last line and Down on the last line to the first. Page viewers (events, energy
  statistics, system information, auto test results) are unchanged.

### Fixed (bug of the vendor's boot loader)
- **Timing mode: "Charge Start" jumps to minute 55 after every firmware update.** After an
  update the boot loader writes its "done" value 0x55 to EEPROM 0x2010 as well as to its flag
  byte at 0x2000. 0x2010 holds the minutes of the Timing mode charge start, so 22:50 becomes
  22:55. The backup copy at 0x6010 is not touched. At start-up the firmware now restores the
  value from the backup copy when it finds this pattern (minutes 55 in the main copy, the same
  hour and other valid minutes in the backup). Seen and confirmed on an inverter.

### Changed (source and build)
- **The source is no longer kept byte-identical with Sofar's image.** Release CE 1.0 (tag `v1.0`)
  is the reference for the byte-matching source; from CE 1.1 the GCC image is the only product.
- Unused code is left out at link time (`--gc-sections`), and 30 non-critical files of the
  recovered source are built `-Os` (`firmware/gcc/size_opt.txt`: auto test, System
  Information, Energy Statistic, Event List, PCC menu, Sofar function 0x63). Free flash went
  from 4.7 KB to 23 KB (about 20 KB are left with what has been added since). Checked against
  the build before: identical screens on 247 steps
  through those pages, identical EEPROM and SD card contents, identical values written to all
  664 hardware registers; details in `docs/verification.md`.
- `iocompare` / `emucompare` can compare with any earlier build (`--ref`); `iocompare` uses a
  fixed clock and a fixed PV power, so its runs are repeatable. (The emulator's PV follows the
  host's time of day in steps of a minute; before, two runs a few seconds apart could differ
  in the battery current sent to the DSPs.)
- `g_unk_2007c166` is named `g_lcdPanelType`: the LCD panel variant read from pin P0.6 at
  start-up (the value the display fix of CE 1.0 is about); Modbus holding register 0x1264
  returns it.

### Changed
- **No EPS while the discharge current is held at 0 A.** Seen on an inverter: with Pause
  Battery Current on, opening the AC breaker made the DSPs start EPS (backup) operation against
  a discharge limit of 0 A, which ended in a permanent fault that only a power cycle cleared.
  Whenever this firmware holds the discharge limit at 0 A (pause, the 0 A before a restart, a
  low-cell block of Pylontech Protections, a battery that stopped answering), the DSPs are now
  told that EPS is disabled, whatever the EPS setting is; without the grid the inverter waits.
  EPS comes back 15 seconds after the hold has ended and the limit has recovered. A limit of
  0 A that the battery itself reports is passed on as before.
- **In EPS operation the firmware never forces the discharge current to 0 A.** While the DSPs
  report EPS operation (the house runs from the battery), Pause Battery Current is refused, a
  reboot or update does not send its 0 A first, a low-cell block is not applied and a silent
  battery is handled as in the vendor's firmware. Reboot Device shows a warning in that
  state. What protects the battery there is its own discharge current limit and its BMS; the
  vendor's off-grid discharge depth is not used by the ARM firmware for a Pylontech battery
  (it is stored in the DSPs, and whether they act on it is not known). A silent battery is
  given the configured maximum currents there.
- **Software update with DSP files on the card: the 0 A step is left out**, so that the DSP
  update runs exactly as in the vendor's firmware (in the emulator the bytes on the link to
  the DSPs after the update is started are identical for V3.60 and this build). The DSPs stop the
  power stage themselves while they are programmed.
- **Software update and Reboot Device: the battery is set to 0 A first.** While the boot
  loader programs the flash, the ARM controller is away and the DSPs go on with the last values
  they were given: the battery kept charging or discharging with nobody passing on what the
  BMS says. Before the restart the current limits are now sent as 0 A, and the firmware waits
  (3 to 20 s) until the DSPs report a battery power of zero; the Reboot Device screen shows
  "Stopping battery current" and then "Battery current is zero", the update screen nothing. After the restart the limits follow the battery
  again. The first update *to* this version still behaves the old way, because the old firmware
  is the one that starts it. A first version of this did nothing on an inverter: "Start
  Update" sets its update flag first, and no frame goes to the DSPs while that flag is set.
- **Software update screen: two hints.** From the start of the update the bottom three lines
  read "Screen dead after update? Turn off BOTH AC and BAT, wait 5 minutes, turn on." (seen
  on an inverter: a short off-and-on did not bring the screen back, five minutes without any
  power did). After a DSP failure the top two lines read "DSP failures are common: run the
  same update again", in place of "Start Update". Text only: nothing waits for a key and the
  update sequence is unchanged. To make room, "Start Update" is on the top line and the DSP1,
  DSP2 and ARM lines are one line higher; in the machine code of the DSP file sender that is
  two changed row numbers and nothing else. The update screen says nothing about the battery
  current (Reboot Device still does).
- **Software update without DSP files** shows "DSP1 skipped (no file)" / "DSP2 skipped (no
  file)" in place of "Update DSP1 Fail!(3)" / "Update DSP2 Fail!(3)". A package with only the
  ARM image is the normal case of the Community Edition. A DSP file that is on the card but
  cannot be read still gives the failure with code 3. Also only from the next update on.
- **Battery communication fault**: when a battery with a BMS stops answering (60 s, 10 s for
  some types) the original sends the configured *Max Charge (A)* / *Max Discharge (A)* to the
  DSPs in place of the battery's own limits, so a battery that had asked for 10 A or 0 A is
  offered 65 A the moment it falls silent. The Community Edition sends 0 A until the battery
  answers again.
- The image is about 8 KB smaller: the C library's `mktime` (which drags in a time-zone parser
  that can never run here) is replaced by a small one with the same result
  (`firmware/gcc/port/mktime.c`).

### Fixed (bug of the original firmware)
- **Modbus functions 0x38 / 0x37** (store and read back a 100-byte block): a block of exactly
  100 bytes, or a longer one (the frame can carry 119), made the read-back write 65,000 bytes of
  0xFF over the RAM; Modbus stopped answering until a restart. Longer blocks are now refused
  and the read-back fills only what is left.
- **Sofar function 0x60** (read the day, month or year log from the SD card): the files were
  opened with "create always", which emptied them, and no data came back. They are now opened
  for reading.
- **Update from the SD card**: a cut-off DSP or battery update file made the controller hang in
  the update (the file reader waited for bytes that never come). It now ends with an error.
- Settings list: after a visit to its second page, the next page change did not clear the
  screen, and line 9 of the first page stayed visible below the second page.

## CE 1.0

Base: Sofar ME3000SP ARM firmware V360 (`reference/firmware_V360/ES3000firmware/ARM.bin`),
rebuilt from the recovered source with the Arm GNU Toolchain 14.2.Rel1. No change in function
apart from the display fix below.

### Fixed (bug of the original firmware)
- **Dark, shifted picture on the v1 screen.** The firmware chooses between two LCD panels by
  reading pin P0.6 at start-up, a few microseconds after switching it to input. With the v1 screen
  the line has not reached its level by then and the wrong panel is chosen: the picture sits
  72 pixels to the right and the contrast voltage is too high (screen almost black, readable
  only from a steep angle). This happens with the vendor's 3.x firmware. The Community Edition
  waits 50 ms before reading the pin (`firmware/src/nxp/gpio_init.c`). Confirmed on a real
  inverter. In depth, with the code: [docs/two-bugs-in-depth.md](docs/two-bugs-in-depth.md#the-dark-shifted-picture).

### Added
- Boot screen: "ME3000SP Community Edition" and, bottom right, the version and build date.
  The screen is shown for the same time as before.

### Fixed (undefined behaviour of the original source)
The original only works because of what its compiler happened to leave in registers and on the
stack. Each case now has a defined value: the one the original machine code actually used.
The full table with reasons is in `firmware/gcc/README.md`.

- Functions that end without returning a value (`MemCmp`, `Bcd_AnyInvalid`,
  `NVIC_SetPriorityEnable`, `Rtc_ReadClock` on its failure path).
- Variables read before they are set (`AsciiToHexNibble`, `DspUpg_Start`, the wizard number
  editor, `LCD_Icon640CE`, `likely_Event_ScanAll`, two NXP driver functions).
- Objects declared smaller than they are and accessed past the declared end (battery settings,
  PCC view, a BMS CAN message, the energy statistics test values).
- String copies that read past the end of a literal (six CSV / log writers).
- A `sprintf` that needs 29 bytes in a 28-byte buffer (system information page).
- Declarations that disagree with the definition in another file where a value was cut off
  (`ILink_Req*` buffer pointers, the 16-bit `ByteSum`).
- Empty delay loops, which an optimising compiler would remove, are kept.

### Kept as in the original, on purpose
- `DspUpg_Start` waits for the DSP without a timeout (the original does the same). If the DSP
  stops answering at exactly that step of a DSP update, the front panel hangs until a restart.

### Not different, but worth knowing
- The image is 348,728 bytes (original 354,508) and starts at the same address with the same
  interrupt vector layout.
- The code that bit-bangs the EEPROM and clock chip, drives the LCD bus and the busy-wait delays
  is the original machine code ("islands" layout), so those timings are unchanged.
- Installed and running on one real inverter (v1 screen). The first 1.0 build, without the
  display fix, was not tested on hardware when it was published; the packages were replaced
  with the fixed image on 2026-11-29.

### Packages
- Both packages hold the ARM image twice, as `ARM.hex` and `ARM.bin` (the same bytes). The
  inverter takes the hex file first; on a real inverter the update from it proved much more
  reliable than from the binary.
- `ME3000SP_CE_v1.0_full.zip`: Community Edition `ARM.hex` / `ARM.bin` with the vendor's unchanged V3.60
  `DSPM.bin` and `DSPS.bin`. For inverters on any firmware version other than V3.60.
- `ME3000SP_CE_v1.0_update.zip`: Community Edition `ARM.hex` / `ARM.bin` only. For inverters already on
  V3.60 (Sofar's or a Community Edition).
