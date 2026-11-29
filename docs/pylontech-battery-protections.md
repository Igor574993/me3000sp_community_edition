# Pylontech battery protections

How the ME3000SP decides when to stop charging and discharging a Pylontech battery, as the
firmware does it today. This describes **Sofar's V3.60 behaviour, which the Community Edition
has not changed**. The Community Edition only displays more of what the battery sends
([Pylontech Details](upcoming.md#pylontech-details)).

## In short

- **End of discharge is decided by the inverter, by state of charge (SOC) and by battery
  voltage.** Discharging stops at the *Discharge Depth* you set. Far below that there is a
  second, fixed floor at which the inverter also charges the battery from the grid.
- **End of charge is decided by the battery.** The inverter has no "stop at 100 %" rule of its
  own. It charges up to the voltage the battery asks for, with at most the current the battery
  allows. The battery ends the charge by lowering that current to zero.
- **Both are stack-level.** The inverter looks at one SOC, one voltage and one pair of current
  limits for the whole battery. It does not look at single cells.
- **Several things the battery says are ignored**: its "charge / discharge allowed" flags, its
  requests to be charged, its discharge voltage limit, and the cell voltages.

The battery's own BMS remains the last line of defence. It disconnects by itself when a cell
leaves its safe range, whatever the inverter does.

## Who does what

| Part | Role |
|---|---|
| Battery (BMS) | Measures cells, SOC and temperature. Sends limits and status on CAN about once a second. Opens its own switch as a last resort |
| ARM controller (this firmware) | Reads the battery's frames. Decides "discharge allowed", "protective charge" and the power requests. Passes limits on to the DSPs |
| DSPs (Sofar's firmware, unchanged) | Run the power stage: they regulate current and voltage inside the limits they are given. They also keep the battery settings |

The DSP firmware has not been analysed. Where this document says "the DSP regulates", that is
what the data it receives is evidently for, not something read from its code.

## What the battery sends, and what is done with it

| CAN frame | Content | Used by the firmware |
|---|---|---|
| 0x351 | charge voltage, charge current limit, discharge current limit, discharge voltage | charge voltage and both current limits: **yes**. Discharge voltage: **ignored** |
| 0x355 | SOC, SOH | SOC: **yes**, it drives the discharge rules below. SOH: stored and shown only |
| 0x356 | voltage, current, temperature | passed to the DSPs and shown |
| 0x359 | protection and alarm flags, number of modules | logged as events and shown on the fault LED. **No effect on charging or discharging.** Module count gives the capacity |
| 0x35C | charge enable, discharge enable, force charge request I and II, full charge request | **ignored completely** |
| 0x35E | manufacturer name "PYLON" | battery type detection |
| 0x373 | lowest / highest cell voltage and temperature | **ignored** (the Community Edition displays it) |

A frame 0x351 whose charge voltage is outside 30.0 .. 62.0 V is discarded as invalid.

## End of discharge

Checked by the energy manager in every work mode (see [Work modes](#work-modes) for the one
exception). Voltage is the battery voltage in 0.1 V steps; SOC is the battery's own value.

**The energy manager runs once a minute.** A limit is therefore acted on up to a minute after
it is crossed. A single 50 Ah module at its full 50 A changes by 1 to 2 % SOC in that time.

### 1. Discharge Depth (the normal limit)

*Settings, Battery Parameter, Discharge Depth (on-grid)*, 0 .. 80 % for a Pylontech battery.

| Condition | Result |
|---|---|
| SOC **below** 100 − depth | discharging is blocked |
| SOC **above** 101 − depth | discharging is allowed again |

With a depth of 80 % discharging stops when the SOC falls below 20 % and is released again at
22 %. Charging stays possible the whole time.

This limit does not apply while the inverter supplies the EPS (backup) output; there the
separate *EPS (off-grid)* depth is meant to apply. That depth is stored with the battery
settings in the DSP, and the ARM firmware does not evaluate it for a Pylontech battery.

### 2. Low-battery floor with protective charge (fixed)

Independent of the Discharge Depth, with fixed numbers in the code:

| Condition | Result |
|---|---|
| battery voltage **below 46.6 V**, or SOC **15 % or less** | discharging is blocked **and** the battery is charged with **500 W**, from the grid if there is no PV |
| battery voltage **above 49.6 V**, or SOC **19 % or more** | back to normal |

Between the two lines the state stays as it was (hysteresis). For the 15 cells of a US2000 /
US3000 / US5000, 46.6 V is 3.11 V per cell and 49.6 V is 3.31 V per cell.

This floor is what matters when the Discharge Depth is set above 85 %, which the menu does not
allow for Pylontech (maximum 80 %), or when the SOC drops while the battery is idle.

### 3. The battery's discharge current limit

The battery lowers its discharge current limit as it gets empty and sets it to 0 when it wants
no discharge at all. The inverter follows it (see [Current limits](#current-limits)).

### What is not used

- The **discharge voltage** in frame 0x351.
- The **"discharge enable"** flag in frame 0x35C.
- Anything faster than the one-minute step of the energy manager, apart from the current limit.
- The **lowest cell voltage**. A stack whose total voltage and SOC look fine while one cell is
  low is not noticed by the inverter. The battery protects that cell itself, first by its
  current limit and finally by disconnecting.

## End of charge

There is no rule of the form "stop charging at SOC x". Three things end a charge:

### 1. Charge voltage

The battery sends the voltage it wants to be charged to (frame 0x351). The firmware limits
that value to **46.0 .. 58.9 V** and passes it to the DSPs as the charge voltage limit. A
second value 1.0 V higher (at most 59.3 V) is passed as the over-voltage protection level.
A US2000C typically asks for about 53.2 V.

### 2. Charge current limit

The battery lowers its charge current limit as it fills up and sets it to 0 when it is full.
The inverter follows it (next section). This is the mechanism that actually ends a normal
charge.

### 3. Maximum currents from the settings

*Max Charge (A)* and *Max Discharge (A)* in the battery settings cap whatever the battery
allows.

### What is not used

- The **"charge enable"** flag and the **full charge request** in frame 0x35C.
- The **highest cell voltage**. Charging continues at the allowed current while one cell runs
  ahead of the others; the battery has to pull its current limit down in time. Victron's
  systems, for comparison, lower the charge voltage themselves when the highest cell gets close
  to its limit.
- The battery's **over-voltage alarm**: for battery type PYLON the firmware does not even
  record this flag (it does for the other battery types that share the same code).

## Current limits

The charge and discharge current limits from frame 0x351 are not applied in one step:

- Each new value moves the active limit **by at most 10 A** towards the battery's value. The
  frame comes about once a second, so a limit of 50 A that the battery drops to 0 takes about
  five seconds to arrive.
- The active limit is never higher than *Max Charge (A)* / *Max Discharge (A)*.
- The active limits are sent to the DSPs with every data exchange, together with the SOC, the
  charge voltage limit and the two flags "discharge blocked" and "protective charge".

The slow step is deliberate smoothing, but it also means that for a few seconds the inverter
may charge or discharge with more current than the battery has just allowed.

## Charging the battery from the grid

The firmware charges a Pylontech battery on its own initiative in these cases:

| Case | When | How |
|---|---|---|
| Protective charge | voltage below 46.6 V or SOC 15 % or less (see above) | 500 W until 49.6 V or SOC 19 % |
| After a long standstill | the inverter has been in standby or fault state for 24 hours without a break | for about 5 minutes: 200 W charge, or 200 W discharge if the SOC is above 94 % |
| Scheduled full charge ("ForceCharge") | only on units whose serial number starts with **Z** (ZCS Azzurro), if enabled, inside the set time window, after the SOC has been below 95 % for 30 days | 500 .. 1500 W depending on SOC and capacity, until SOC 100 % (or 99 % for 30 minutes) |

On a standard Sofar unit the scheduled full charge never runs.

The battery's own requests to be charged (force charge I / II and full charge request in frame
0x35C) are ignored. The protective charge above comes from the inverter's fixed thresholds,
not from the battery asking.

## Alarms from the battery

The protection and alarm flags of frame 0x359 are:

- written to the event list (BatOCD, BatUV, BatOTD, BatOTC, BatUTD, BatUTC and others),
- shown by the fault LED,
- readable over Modbus.

They **do not stop or reduce charging or discharging** in the ARM firmware, and they are not
sent to the DSPs. Over- and under-temperature are recorded for both the "error" and the
"warning" flag of the battery; the over-voltage flag is not recorded for type PYLON.

## When the battery stops talking

- Frames from the battery reset a counter. If nothing valid arrives, the firmware first
  switches between CAN and the RS485 Pylontech protocol to look for the battery there.
- The supervision runs once a second. After 60 passes (about a minute) without a valid answer
  it raises the **BMS communication fault** and reports it to the DSPs.
- With that fault set, the current limits sent to the DSPs are the *Max Charge (A)* /
  *Max Discharge (A)* settings, no longer the battery's values. Whether the DSPs still run the
  battery in that state is their decision and not known from this firmware.

## Work modes

The rules above belong to the energy manager of the automatic mode, and the other modes call
it first:

| Mode | Protection |
|---|---|
| Auto (self consumption) | as described |
| Timing, Passive, Peak Shaving | the low-battery floor is checked first and has priority over the mode's own charge and discharge commands; the Discharge Depth flag stays in force |
| Time-of-use | while a time-of-use rule is active the mode only charges or holds, and the checks are not run; outside the rules it behaves like Auto |

## What this means in practice

- The Discharge Depth is a real, enforced limit, and the 15 % / 46.6 V floor below it is a
  sensible backstop.
- At the top, the inverter trusts the battery completely. That is the design of the Pylontech
  protocol, and it works as long as the battery lowers its current limit in time.
- The weak spot is **cell imbalance**: the inverter reacts to the whole stack while the
  battery's protection reacts to the worst cell. A cell that runs ahead at the end of a charge
  can push the battery into its over-voltage alarm or make it disconnect, with the inverter
  still charging at the allowed current until the limit arrives.
- The cell values are now available in the firmware (frame 0x373, shown by Pylontech
  Details). They could be used for a gentler end of charge and discharge. That would be a new
  function and is not part of any release.

## How sure is this

- Everything here is read from the recovered source of the ARM firmware, which reproduces
  Sofar's V3.60 machine code. The thresholds are the literal numbers in that code.
- It has not been measured on a running inverter. The timing (energy manager once a minute,
  battery supervision once a second) follows from which software-clock flag starts each job,
  not from a measurement.
- The DSP firmware is a black box here. It may add protections of its own, for example on the
  voltage it measures itself.
- The RS485 path to a Pylontech battery (used only when no CAN frames arrive) follows the same
  rules, with the SOC taken as the lowest of up to four modules and the current limits as
  their sum.

## Where it is in the source

| Topic | File (under `firmware/src/app/`) |
|---|---|
| Battery frames | `bmscan.c` (`BmsCan_RxPylon`) |
| Current limit ramp | `bms_limits.c` (`Bms_SetCurrentLimits`) |
| Discharge rules, protective charge | `energy_mode0.c` (`EnergyMode_0`) |
| Other work modes | `task07_energy.c`, `energy_mode1.c`, `passive_apply.c` |
| Standstill counter, scheduled full charge | `task09_minute.c`, `sys_24x.c` (`ForceCharge_Request`) |
| Communication supervision | `task09.c` (`Task09_PeriodicJobs`) |
| Data to the DSPs | `ilink_exchange.c` |
| Battery events | `event_scan.c` |

More detail on the protocol itself: [`firmware/docs/pylontech.md`](../firmware/docs/pylontech.md)
and [`firmware/docs/battery_types.md`](../firmware/docs/battery_types.md).
