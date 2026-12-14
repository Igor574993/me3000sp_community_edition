# ME3000SP <-> Pylontech batteries

Firmware V360. **Everything below is from code that is matched byte-for-byte** (`src/app/pylon.c`,
`uart2.c`, `bms_limits.c`, `task09.c`, helpers), compared with the Pylontech low-voltage RS485
protocol V3.3 (`reference/manuals/RS485-protocol-pylon-low-voltage-V3.3-20180821.pdf`) and
[python-pylontech](https://github.com/Frankkkkk/python-pylontech).
What the firmware does with the values (end of charge and discharge, the weak points, and what
the Community Edition adds) is in `docs/pylontech-battery-protections-details.md` at the top of the
repository.

> The user manual (V3.0) cables Pylontech US2000 PLUS / US2000B to the inverter's **CAN** port;
> the RS485 master below is the alternative path. Battery-type values, auto-detection and the
> Pylontech CAN message handling are in `docs/battery_types.md`.

## Battery type and buses
- `g_bms.batteryType` (`0x2007F49C`, u16) selects the BMS protocol. **1 = Pylontech.**
- Pylontech is supported on **two buses, auto-detected**:
  - **CAN** on **CAN2** (`0x40048000`), through the BMS driver table `g_bmsOps` (`0x2007F588`, `+0x18 poll`);
  - **RS485** on **UART2** at 115200 8N1 (`Uart2_Setup` uses 115200 only for type 1).
- Each pass of `Task09_PeriodicJobs`: if something has cleared `g_bmsCommLost` since the previous
  pass (i.e. CAN BMS frames are arriving), it uses CAN (`g_bmsUseCan = 1`); otherwise it polls
  RS485. After `threshold / 2` passes without any valid reply, it **toggles** between CAN and RS485.
- Other types: 0, 2, 3, 4, 5 use the CAN driver only; 6 (no BMS) uses `Pylon_LinkTest` (UART2) plus
  `g_bmsOps.poll2` in a test mode only (names of the types: `docs/battery_types.md`).

## RS485 link (UART2)
- Half-duplex: **P2.4** high while transmitting (`Uart2_Send`), low again when the TX ring empties
  (`Uart2_IntTransmit`, after a short delay). Interrupt-driven 256-byte rings (NXP CMSIS example code).
- The receive callback posts `g_semUart2Rx` whenever the RX FIFO is drained; the request functions
  wait for one post per expected character, 100 ticks each.
- The inverter is the master; modules are addressed **2..5** (battery index 0..3).

## Frames
Request, ASCII after `~`: `20 ADR 46 CID2 E002 ADR CHKSUM` then `\r` (spec frame, LENGTH `E002` =
2 INFO characters, INFO = module address). `CHKSUM` = two's complement of the ASCII byte sum
(`Pylon_FrameChecksum`), as `get_frame_checksum` in python-pylontech.

Reply checks: a **fixed number of characters**, `~` first and `\r` last, checksum, ADR echo,
CID1 = `0x46`; for `0x42` also RTN = 0. Failures increment the module's fail counter (a timeout
always does; for `0x92` a bad frame/checksum also does, a wrong ADR/CID1 does not).

## Commands used
| CID2 | Spec name | Reply length | Function |
|---|---|---|---|
| `0x42` | get analog value | 128 chars | `Pylon_GetAnalog` (`0x4052C`) |
| `0x92` | get charge/discharge management info | 38 chars | `Pylon_GetChargeMgmt` (`0x408C0`) |

Not used: `0x44` alarms, `0x47` system parameters, `0x4F` protocol version, `0x51` manufacturer
info, `0x93` serial number, and all set commands.

### 0x42 - fields read at fixed offsets (decoded byte index)
Assumes 15 cells and 5 temperatures per module:

| Index | Spec field | Firmware use |
|---|---|---|
| 49..50 | 5th temperature (last cell-group sensor) | module 1 only: `(raw - 2731) / 10` °C -> `g_bms.tempC`, status block, **Modbus reg `0x211`** |
| 51..52 | current (0.1 A) | module 1 only: x10 -> `g_bms.current` (0.01 A) |
| 53..54 | voltage (mV) | module 1 only: /100 -> `g_bms.voltage` (0.1 V) |
| 55..56 | remaining capacity (mAh) | every module: SOC% = remaining x 100 / total |
| 58..59 | total capacity (mAh) | every module: /1000 -> capacity Ah |
| 60..61 | cycle count | module 1 only: status block and `g_bms.cycles` |

A module reporting a different number of cells or temperatures is misread.

### 0x92 - fields used
| Index | Spec field | Firmware use |
|---|---|---|
| 12..13 | charge current limit | per module |
| 14..15 | discharge current limit | `0xFFFF - v + 1` (stored positive) |

**Ignored**: charge/discharge voltage limits and the status byte (ChargeEnable, DischargeEnable,
ChargeImmediately1/2, FullChargeRequest).

## Polling and aggregation (`Task09_PeriodicJobs`, `0x39C04`)
- One request per pass; `g_pylonPollStep` 0..7: even = `0x42`, odd = `0x92`, module = step / 2,
  so **at most 4 modules**. The step restarts at 0 after 8, **and whenever module 1 has failures**
  (so modules 2..4 are only polled while module 1 answers).
- After each `0x92`, over modules with **fail count <= 5** (others are pinned at 6 and skipped):
  - charge / discharge limits = **sums**, x10 -> `Bms_SetCurrentLimits`;
  - system SOC = **minimum** (status block `+0x58`);
  - total capacity = **sum** (`g_bms.capacitySum`); a change is sent over the internal link
    (`InternalLink_SendLocked(6, {capSum, g_bms+0x0A}, 4)`).

## Current limits (`Bms_SetCurrentLimits`, `0x345E8`)
The active limits `g_bmsChgLimitActive` / `g_bmsDischgLimitActive` (0.01 A) move **at most 10 A per
call** towards the summed request and are capped at the configured maxima (`g_bms` `+0x08` / `+0x0E`).
A battery asking for 0 A is therefore ramped down over several polling passes.

## Communication loss
- `g_bmsFailCnt` counts passes with no valid reply; threshold **60** passes (10 for types 2 and 6).
- At `threshold`: `g_sysFlags.b1.bmsCommOk = 0`, status block `+0x46` bit 6 (**BMS comm fault**) set,
  `BmsCan_Reinit()` called. Below it, `BmsCan_Reinit()` is called every 5th failed pass.
- For the CAN types 0, 2, 3, 4, 5 (not Pylontech), after more than 10 failed passes the limits are forced to **5 A / 5 A** when the
  battery voltage (status `+0x56`) is near the configured limits (`g_bms` `+0x06` / `+0x0C`).
- Other battery types (no BMS): limits = configured maxima, no fault.
- With the fault set, `ILink_Exchange` sends the configured maxima to the DSPs, no longer the
  battery's limits. Community Edition from 1.1: 0 A, except in EPS operation that is already
  running.
