# ME3000SP ARM firmware - architecture (V360)

Identified 2026-11-27 from `main` (`0x56F10`), the µC/OS-II kernel and call chains. Task purposes
are inferred from what each task initialises and calls; names marked *likely* are not yet confirmed.

## Platform
- NXP LPC17xx (Cortex-M3), image linked at `0x18000` behind a bootloader.
- Built with ARM Compiler 5.06u7 `-O0` (Keil MDK); NXP CMSIS driver library v2.x with `DEBUG`.
- RTOS: **µC/OS-II**, v2.52-era layout (TCB 52 bytes, 16-bit delays/timeouts, no `OSTCBStatPend`).
  Config: lowest priority 63, idle task 63, statistics task 62, 21 TCBs (19 application tasks),
  67 events, 14 flag groups, 15 memory partitions, 12 queues. Kernel code `0x376E8`..`0x3951A`,
  port in `0x18288` (`OSStartHighRdy`), `PendSV_Handler`, `OSIntCtxSw` (`0x376D8`).

## Start-up
`Reset_Handler` -> Arm C library `__main`/`__scatterload` -> `main`:
1. reads and clears the reset source (`RSID`, `0x400FC180`), hardware set-up, reads configuration
   straps from GPIO port 0 (`0x2009C014` bits 19, 20, 21 -> `0x2007C06B`, `0x2007C187`);
2. `OSInit`, then 9 tasks with `OSTaskCreate`;
3. 5 mutexes with priority-inheritance priorities 0..4 (`g_mtx0`, `g_mtx1`, `g_mtxInternalLink`, `g_mtx3`, `g_mtx4`);
4. `OSStart` (SysTick from the core clock, PendSV lowest priority).

## Tasks
| Prio | Task | Role |
|---|---|---|
| 5 | `Task05_Keys` | **front-panel keys**: key event -> `g_key`, Back+OK = next language, wakes Task06 for keys 1/2/4/8 (see front_panel.md) |
| 6 | `Task06_InternalLink` | UART1 internal link (Sofar `55 AA` frames, command `0xB2`) - likely to the DSP(s); also sets up UART2 |
| 7 | `Task07_Rs485` | **RS485 Modbus slave on UART3** (baud/format from saved settings) |
| 8 | `Task08_Supervisor` | 150-tick supervision loop; wakes Task11 |
| 9 | `Task09_Calendar` | date roll-over and periodic jobs flagged in `0x100014B1` |
| 10 | `Task10_Uart0` | UART0 link (9600 8N1); comm fault after 200 failures - *likely* the WiFi logger stick or BMS |
| 11 | `Task11_Indicators` | **the three LEDs** (P0.8, P0.22, P0.9 = fault) from the inverter state (see front_panel.md) |
| 12 | `Task12_Poll` | 5-tick polling loop |
| 13 | `Task_Prio13` -> `Task13_Body` | not yet identified |

Each task increments its own counter in `0x10001668`..`0x10001674` (likely a watchdog check).

## Serial ports
| UART | Use | Evidence |
|---|---|---|
| UART0 | Task10 link, 9600 8N1 | `Task10_Uart0` |
| UART1 | internal link, 9600 8N1, `55 AA` frames | `InternalLink_SendFrame` |
| UART2 | 9600 or 115200; drives P2.4 | set up by Task06 |
| UART3 | **RS485 Modbus slave**, settings from EEPROM, drives P2.13 | `Task07_Rs485` -> `Rs485_RxFrame` -> `Rs485_HandleFrame` -> `Modbus_SlaveDispatch` |

## RS485 Modbus path
`Rs485_RxFrame` (byte state machine, 50-tick inter-byte timeout via `Rs485_RxTimeoutTick`) accepts
frames for the own address `g_modbusAddr`, broadcast `0x00`, or `0x88` (no reply). `Rs485_HandleFrame`
dispatches and sends the reply on UART3. Passive commands arrive either as FC `0x42` (`src = 0`) or
as register writes to `0x12xx` through FC `0x10` (`Modbus_WriteHoldingReg`, `src = 1`),
see `docs/passive_commands.md`.

## Persistent settings
`Eeprom_Write(src, addr, len)`: 64-byte pages, 3 retries, verify. Settings are written twice,
`addr` and `addr + 0x4000` (e.g. passive cmd 0x104 value at `0x1398` / `0x5398`).
