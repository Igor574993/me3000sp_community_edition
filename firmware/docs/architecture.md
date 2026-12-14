# ME3000SP ARM firmware - architecture (V360)

From `main` (`0x56F10`), the µC/OS-II kernel and the recovered source of each task. The task
names date from the first survey (2026-11-27) and were kept; the roles below are what the code
does. Names marked *likely* are not confirmed.

## Platform
- NXP LPC17xx (Cortex-M3), image linked at `0x18000` behind a bootloader.
- Built with ARM Compiler 5.06u7 `-O0` (Keil MDK); NXP CMSIS driver library v2.x with `DEBUG`.
- RTOS: **µC/OS-II**, v2.52-era layout (TCB 52 bytes, 16-bit delays/timeouts, no `OSTCBStatPend`).
  Config: lowest priority 63, idle task 63, statistics task 62, 21 TCBs (19 application tasks),
  67 events, 14 flag groups, 15 memory partitions, 12 queues. Kernel code `0x376E8`..`0x3951A`,
  port in `0x18288` (`OSStartHighRdy`), `PendSV_Handler`, `OSIntCtxSw` (`0x376D8`).
  The port: tasks run unprivileged on the main stack; critical sections and the task-level
  switch are SVC calls (priority 0), a critical section is BASEPRI = 8, which holds every
  interrupt of the application (priorities 9..30) and PendSV (31); a switch asked for by an
  interrupt is done by PendSV from the pair `OSPrioHighRdy` / `OSTCBHighRdy`. `OSIntExit` of
  V2.52 wrote the second only when it asked for a switch, which could lose a task when a
  second interrupt came before PendSV; the Community Edition always writes both
  (`CE_MODIFIED` in `src/ucos2/ucos_ii.c`; [in depth](../../docs/two-bugs-in-depth.md#rs485-silent-until-a-restart)).

## Start-up
`Reset_Handler` -> Arm C library `__main`/`__scatterload` -> `main`:
1. reads and clears the reset source (`RSID`, `0x400FC180`), hardware set-up, reads configuration
   straps from GPIO port 0 (`0x2009C014` bits 19, 20, 21 -> `g_keyPinsAlt` `0x2007C06B`,
   `g_rtcType` `0x2007C187`; `g_keyPinsAlt` 0 = the older board, 1 = the newer one) and the
   screen setup from P0.6 (`g_lcdPanelType`: 0 = v1, 1 = v2; both revisions use v1);
2. `OSInit`, then 9 tasks with `OSTaskCreate`;
3. 5 mutexes with priority-inheritance priorities 0..4 (`g_mtx0`, `g_mtx1`, `g_mtxInternalLink`, `g_mtx3`, `g_mtx4`);
4. `OSStart` (SysTick from the core clock, PendSV lowest priority).

## Tasks
| Prio | Task | Role |
|---|---|---|
| 5 | `Task05_Keys` | **front-panel keys**: key event -> `g_key`, Back+OK = next language, wakes Task06 for keys 1/2/4/8 (see front_panel.md) |
| 6 | `Task06_InternalLink` | **the front-panel task** (the name is from the first survey): at start-up it sets up UART1 (internal link to the DSPs), UART2 and the battery CAN and loads the settings; then it runs the menu handler for every key (`g_menu[g_menuSel]`, see menu.md). Firmware updates started from the menu run in it |
| 7 | `Task07_Rs485` | **RS485 on UART3** (baud/format from saved settings): the Modbus slave (`Rs485_RxFrame`) runs while Meter Control is off (`g_meterCtrl == 0xAA`); also the logic interface inputs |
| 8 | `Task08_Supervisor` | 150-tick loop: redraws the home screen or the open live screen, `EnergyLog_Tick` (energy CSV files on the SD card), the "clear" jobs; wakes Task11 |
| 9 | `Task09_Calendar` | software clock and date roll-over; once a second `Task09_PeriodicJobs` (the exchange with the DSPs `ILink_Exchange`, battery polling and supervision), once a minute `Task09_MinuteJobs` (the energy manager `EnergyMode_Run`) |
| 10 | `Task10_Uart0` | UART0 (9600 8N1): the Modbus port of the Wi-Fi module (built in, or the stick) ([wifi-interface.md](../../docs/wifi-interface.md)) |
| 11 | `Task11_Indicators` | **the three LEDs** (P0.8, P0.22, P0.9 = fault) from the inverter state (see front_panel.md) |
| 12 | `Task12_Poll` | 5-tick loop; `BatCan_PollStep` every 21st pass while the battery type is 0 |
| 13 | `Task_Prio13` | every 100 ticks: polls the external energy meter (`Meter_PollStep`) and, with Meter Control on (`g_meterCtrl == 0x55`), its reply timeout |

Each task increments its own counter in `g_taskAlive` (`0x10001668`..`0x10001674`).

## Serial ports
| UART | Use | Evidence |
|---|---|---|
| UART0 | the Wi-Fi module (built in, or the stick): Modbus, 9600 8N1 | `Task10_Uart0`, the Wi-Fi logo `k_iconWifi`, the `AT+` factory test |
| UART1 | internal link to the DSPs, 9600 8N1, `55 AA` frames; what the DSPs do with each command and value: [dsp.md](dsp.md) | `InternalLink_SendFrame`, `ILink_Exchange` |
| UART2 | battery RS485: 115200 for battery type 1 (Pylontech), otherwise 9600; drives P2.4 | `Uart2_Setup`, set up by Task06, used by Task09 |
| UART3 | **RS485 Modbus slave**, or the external meter; settings from EEPROM, drives P2.13 | `Task07_Rs485` -> `Rs485_RxFrame` -> `Rs485_HandleFrame` -> `Modbus_SlaveDispatch` |

## RS485 Modbus path
`Rs485_RxFrame` (byte state machine, 50-tick inter-byte timeout via `Rs485_RxTimeoutTick`) accepts
frames for the own address `g_modbusAddr`, broadcast `0x00`, or `0x88` (no reply). `Rs485_HandleFrame`
dispatches and sends the reply on UART3. Passive commands arrive either as FC `0x42` (`src = 0`) or
as register writes to `0x12xx` through FC `0x10` (`Modbus_WriteHoldingReg`, `src = 1`),
see `docs/passive_commands.md`.

## Persistent settings
`Eeprom_Write(src, addr, len)`: 64-byte pages, 3 retries, verify. Settings are written twice,
`addr` and `addr + 0x4000` (e.g. passive cmd 0x104 value at `0x1398` / `0x5398`).

## g_stateFlags
A block of flags, job requests and counters at 0x100014B0, declared once in
`include/me3k/state_flags.h`: [state_flags.md](state_flags.md). The other field blocks have a
header and a document of the same kind: `g_sysFlags` ([sys_flags.md](sys_flags.md)), `g_invStatus`
([inv_status.md](inv_status.md)), `g_bms` ([bms.md](bms.md)); `tools/stateflags.py` checks the four
headers against their documents.

## Community Edition
Everything the Community Edition adds is in `gcc/port/` (`ce_menu.c`, `ce_banner.c`, `ce_rs485.c`), called
from a few places of the recovered source: Task06 (`CE_Init`, `CE_MenuEdgeKey`), the main menu
and the home screen (`CE_MainMenu_*`, `CE_Home_*`), the password screen (`CE_Pwd_*`), the
Pylontech CAN handler (`CE_Pyl_Record`), the exchange with the DSPs (`CE_Prot_Clamp`,
`CE_EpsModeForDsp`), the event log writer (`CE_EventLog_Enter` / `_Leave`), the update start
(`CE_Update_Start`, `CE_BatteryIdleBeforeReset`), the Timing Mode menu (`CE_TimingMenu_Open`),
Sofar's daily restart (`CE_DailyRestart_*`) and the RS485 receiver (`CE_Rs485_BusGuard`). Each of these places, and every other one where the
recovered source does something different from Sofar's firmware, has a comment starting with
`CE_MODIFIED`: `grep -rn CE_MODIFIED src include` lists them.
