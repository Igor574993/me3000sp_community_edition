# ME3000SP passive-mode commands (Modbus FC 0x42)

Source: `Sofar_ExecPassiveCmd` at `0x3A6D0` (firmware V360). **Verified**: the C in
`src/app/passive_ctrl.c` compiles to the original 1,420 bytes, so everything below is exact.

Frame: `addr 42 CMDhi CMDlo VALhi VALlo CRChi CRClo`. `VAL` is a **signed** 16-bit value.
Reply: `addr 42 02 <state> <result> CRC CRC`, where `<state>` = status byte `0x10001518 >> 4`
and `<result>` is the return code below. Address `0x88` (`MODBUS_ADDR_SOFAR`, Sofar's service
address, accepted by every inverter) gets no reply: the command is carried out silently.

Names of the values (`include/me3k_enums.h`; the whole protocol: `docs/rs485-modbus.md`):

| `<result>` | | `<state>` bit | |
|---|---|---|---|
| 0 `SOFAR_LO_BYTE_ACCEPT` | | 0x01 `..._CHARGE_ENABLED` | from the DSPs |
| 1 `SOFAR_LO_BYTE_INVALID_MODE` | not in Passive | 0x02 `..._DISCHARGE_ENABLED` | from the DSPs |
| 2 `SOFAR_LO_BYTE_CRC_FAIL` | | 0x04 `..._BAT_FULL_CHARGE_DISABLED` | from the DSPs (status bit 6) |
| 3 `SOFAR_LO_BYTE_BUSY` | see `<state>` | 0x08 `..._BAT_EMPTY_DISCHARGE_DISABLED` | from the DSPs (status bit 7) |
| 4 `SOFAR_LO_BYTE_INVALID_DATA` | | 0x10 `..._BAT_CELL_PROTECT_HIGH` | Community Edition: a cell protection blocks charging |
| | | 0x20 `..._BAT_CELL_PROTECT_LOW` | Community Edition: a cell protection blocks discharging (not in EPS operation) |
| | | 0x40 `..._BAT_PAUSED` | Community Edition: Pause Battery Current holds both directions |
| | | 0x80 `..._BAT_SOFT_REST` | Community Edition: Soft charge rests after a full charge (charging held) |

The bits are `SOFAR_BUSY_HI_BYTE_REASON_...`. The DSPs' bits (0x01..0x08) come with every reply.
The Community Edition's bits (0x10..0x80) come only for a hold of the direction the passive mode
asks for after the command of the request, and only in the work mode Passive: charge -> 0x10,
0x40, 0x80; discharge -> 0x20, 0x40; auto and set-points -> all; standby -> none (also the heartbeat
0x49, for the mode that is set). A hold of the other direction does not stop what the inverter
is told to do. The Community Edition answers a charge command with 3 while its high-cell
protection, the pause, the rest of Soft charge or Cell Temp protections (no reason bit) hold, a discharge command while its low-cell protection or the pause
holds, and takes the mode over as for a full / empty battery (Sofar's firmware returned 0 in
that case).

## Gate
All commands except `0x104` and `0x2201` require `g_storageMode == 3` (inverter in **Passive**
energy-storage mode), else result **1**. If `g_sysFlags.b2.forcedCharge` (byte `0x2007C14A` bit 5: the DSPs charge
with a forced power, [sys_flags.md](sys_flags.md)) is set they return 3.

## Commands
State lives in `g_passive` (`PassiveCtrl_t` at `0x2007C278`).

| Cmd | Value | Effect |
|---|---|---|
| `0x0100` standby | must be `0x5555` | mode 0, power 0, ctrlState 3; other values -> 4 |
| `0x0101` discharge | W | mode 1, ctrlState 3, power = value if 0..3000 **else 3000**. Returns 3 if status bit 7 or sysFlags bit 6 is set, **but the mode is still applied** |
| `0x0102` charge | W | mode 2, as discharge; returns 3 if status bit 6 is set (mode still applied) |
| `0x0103` auto | `0x5555` or offset | mode 3, ctrlState 0, power 0; offset = 0 for `0x5555`, else value if \|value\| < 10000, else result 4 |
| `0x0104` **remote timeout** | < 9999 | `cmd104Value = value`, saved to EEPROM (`0x1398` + backup `0x5398`). Allowed in any mode. Used by `Task09_PeriodicJobs`: in Passive mode, if no heartbeat / handled Modbus frame (`remoteAlive`) arrives for `cmd104Value` task-9 passes, the inverter **falls back to standby** (`mode = 0`), or calls `WorkMode_Set` when setting byte `0x10000EBB == 'F'`. `0xFFFF` disables the timeout. (Command parsing also tests `value == 0xFFFF`, which a signed 16-bit value can never equal; `-1` passes the `< 9999` test instead and is stored as `0xFFFF`.) |
| odd `0x105`..`0x119` | high word | `g_cmdLatch32 = value << 16` |
| even `0x106`..`0x11A` | low word | `g_cmdLatch32 |= (uint16_t)value`, range check, store - table below |
| `0x011B` | 0..2 | `ctrlState = value` (calls `PassiveCtrl_Snapshot` when changing to 2); else 3 |
| `0x2201` heartbeat | `0x2202` or `0x5555` | `remoteAlive = 1`; else 4 |

Unknown commands return 4.

### 32-bit set-points (high word first, then low word)
| Low-word cmd | Field (offset) | Range | Side effects |
|---|---|---|---|
| `0x106` | `sp106` (+0x0C) | ±10000 | mode 4, ctrlState 1 |
| `0x108` | `sp108` (+0x10) | ±3000 | mode 4, ctrlState 1; raises `sp10A` to keep sp108 <= sp10A |
| `0x10A` | `sp10A` (+0x14) | ±3000 | mode 4, ctrlState 1; lowers `sp108`. **Bug**: low word OR'd without the `(uint16_t)` cast, so a low word with bit 15 set corrupts the high word |
| `0x10C` | `sp10C` (+0x18) | ±10000 | none |
| `0x10E` | `sp10E` (+0x1C) | ±3000 | raises `sp110` |
| `0x110` | `sp110` (+0x20) | ±3000 | lowers `sp10E` |
| `0x112` | `sp112` (+0x24) | ±10000 | none |
| `0x114` | `sp114` (+0x28) | ±3000 | raises `sp116` |
| `0x116` | `sp116` (+0x2C) | ±3000 | lowers `sp114` |
| `0x118` | `sp118` (+0x30) | none | none |
| `0x11A` | `sp11A` (+0x34) | none | none |

Out-of-range set-points return 3 and are not stored.

## Result codes (Modbus path, src = 0)
| Code | Meaning |
|---|---|
| 0 | OK. Then the energy manager runs at once (`EnergyMode_Run()`) and a 7-byte record (`0x2007C1E2`, `0x2007C1E4`, `0x2007C1E6` as big-endian 16-bit, then flags) is sent to the DSPs with `InternalLink_SendLocked(0, rec, 7)` |
| 1 | not in Passive mode |
| 3 | blocked, or set-point out of range |
| 4 | invalid value or unknown command |

With `src != 0` (the register writes 0x1211..0x122F, function 0x10; from any port) the codes become
7 instead of 3 for "blocked", 3 instead of 4 for "invalid", and 2 for "unknown command".
