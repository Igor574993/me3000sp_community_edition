# Pylontech battery protections in detail

How the ME3000SP decides when to stop charging and discharging a Pylontech battery. The short
version for users, with screenshots: [pylontech-battery-protections.md](pylontech-battery-protections.md).

Most of this page describes **Sofar's behaviour (V3.64)**, which the Community Edition shares. The Community
Edition differs in these things, each marked "Community Edition" where it applies:

- the SOC at which the inverter charges a nearly empty battery from the grid is a setting
  ([Force charge at SOC](#2-low-battery-floor-with-protective-charge), 15 % as in Sofar's firmware by default),
- it shows what the battery sends, including the cell voltages (*Stack Details*),
- [cell voltage protections](#what-the-community-edition-does-about-it) (*Cell Volt Protection*, on by default):
  charging and discharging stop by the highest and the lowest cell,
- cell temperature protections (*Cell Temp Protection*, off by default): charging stops while a cell
  is too cold or too hot ([pylontech-battery-protections.md](pylontech-battery-protections.md#cell-temperatures)),
- a battery that stops answering is given 0 A where Sofar's firmware gives it the full
  configured current ([When the battery stops talking](#when-the-battery-stops-talking)).

## In short

- **End of discharge is decided by the inverter, by state of charge (SOC) and by battery
  voltage.** Discharging stops at the *Discharge Depth* you set. Far below that there is a
  second floor at which the inverter also charges the battery from the grid.
- **End of charge is decided by the battery.** The inverter has no "stop at 100 %" rule of its
  own. It charges up to the voltage the battery asks for, with at most the current the battery
  allows. The battery ends the charge by lowering that current to zero.
- **Both are stack-level.** The inverter looks at one SOC, one voltage and one pair of current
  limits for the whole battery. It does not look at single cells.
- **Several things the battery says are ignored**: its "charge / discharge allowed" flags, its
  requests to be charged (Community Edition: they can prolong a low-battery charge, never start one), its discharge voltage limit, and the cell voltages.
- **This is a real weakness with two or more modules**: after weeks without a full charge the
  cells drift apart, and on the next full charge a single cell can be held far above its
  limit while the stack looks normal. See
  [The major weakness](#the-major-weakness-cell-drift-with-more-than-one-battery). The
  Community Edition has a protection against it, on by default.

The battery's own BMS remains the last line of defence. It disconnects by itself when a cell
leaves its safe range, whatever the inverter does: a US5000 opens its charge switch when a cell
reaches **3.650 V**, the upper end of what a lithium iron phosphate cell is specified for. Below
that it only *asks* the inverter for less current. See
[The battery's own protection](#the-batterys-own-protection).

## Who does what

| Part | Role |
|---|---|
| Battery (BMS) | Measures cells, SOC and temperature. Sends limits and status on CAN about once a second. Opens its own switch as a last resort |
| ARM controller (this firmware) | Reads the battery's frames. Decides "discharge allowed", "protective charge" and the power requests. Passes limits on to the DSPs |
| DSPs (Sofar's firmware, unchanged) | Run the power stage: they regulate current and voltage inside the limits they are given. They also keep the battery settings |

What the DSPs do with these values was read from a disassembly of their firmware and mostly not
tested on an inverter: [firmware/docs/dsp.md](../firmware/docs/dsp.md).

## What the battery sends, and what is done with it

| CAN frame | Content | Used by the firmware |
|---|---|---|
| 0x351 | charge voltage, charge current limit, discharge current limit, discharge voltage | charge voltage and both current limits: **yes**. Discharge voltage: **ignored** |
| 0x355 | SOC, SOH | SOC: **yes**, it drives the discharge rules below. SOH: stored and shown only |
| 0x356 | voltage, current, temperature | passed to the DSPs and shown |
| 0x359 | protection and alarm flags, number of modules | logged as events and shown on the fault LED. **No effect on charging or discharging.** Module count gives the capacity |
| 0x35C | charge enable, discharge enable, force charge request I and II, full charge request | ignored by Sofar's rules. Community Edition: a force charge request keeps a running low-battery charge going, up to 19 % |
| 0x35E | manufacturer name "PYLON" | battery type detection |
| 0x373 | lowest / highest cell voltage and temperature | **ignored**. Community Edition: displayed, and used by the cell voltage protections (*Cell Volt Protection*) and the temperature ones (*Cell Temp Protection*) |

A frame 0x351 whose charge voltage is outside 30.0 .. 62.0 V is discarded as invalid.

## End of discharge

Checked by the energy manager in every work mode (see [Work modes](#work-modes) for the one
exception). Voltage is the battery voltage in 0.1 V steps; with a Pylontech battery that talks it is the
battery's own value (frame 0x356, given back by the DSPs), not a measurement of the inverter. SOC is the battery's own value.

**The energy manager runs once a minute.** A limit is therefore acted on up to a minute after
it is crossed. A single 50 Ah module at its full 50 A changes by 1 to 2 % SOC in that time.

### 1. Discharge Depth (the normal limit)

*Enter Setting → Battery Parameter → Discharge Depth* (on-grid), 0 .. 80 % for a Pylontech battery
(Community Edition: up to 90 % with a lower [Force charge at SOC](#2-low-battery-floor-with-protective-charge)).

| Condition | Result |
|---|---|
| SOC **below** 100 − depth | discharging is blocked |
| SOC **100 − depth or above** | discharging is allowed again |

With a depth of 80 % discharging stops when the SOC falls below 20 % and is released again at
20 %. Charging stays possible the whole time.

There is no gap between the two values in the controller's rule for a Pylontech battery (the DSPs have one of their own, below: with
80 % they stop at 20 % and allow it again from 23 %), so the block can come and go
around the limit. The code has a release value of its own (above 101 − depth), but it never
gets to matter: the "back to normal" line of the next section also clears this block, every
minute from 19 % SOC up (Community Edition: 4 points above *Force charge at SOC*), and the depth rule then only sets it again below 100 − depth.
(Measured in the emulator with V3.60's rule, depth 80 %: blocked at 17 %, free at 20 %.)

This limit does not apply while the inverter supplies the EPS (backup) output; there the
separate *EPS (off-grid)* depth is meant to apply. That depth is stored with the battery
settings in the DSP, and the ARM firmware does not evaluate it for a Pylontech battery.

### 2. Low-battery floor with protective charge

Independent of the Discharge Depth, with fixed numbers in Sofar's code:

| Condition | Result |
|---|---|
| battery voltage **below 46.6 V**, or SOC **15 % or less** | discharging is blocked **and** the battery is charged with **500 W**, from the grid if there is no PV |
| battery voltage **above 49.6 V**, or SOC **19 % or more** | back to normal |

Between the two lines the state stays as it was (hysteresis). For the 15 cells of a US2000 /
US3000 / US5000, 46.6 V is 3.11 V per cell and 49.6 V is 3.31 V per cell.

The rule runs in the energy manager, about once a minute. In Sofar's firmware it also ran in the
first seconds after a start, before the battery and the DSPs had reported: with SOC 0 and 0 V it
started this charge for up to a minute, and in Passive mode every command was answered BUSY
meanwhile. The Discharge Depth was applied to that SOC of 0 in the same way and blocked
discharging. **Community Edition:** for battery type PYLON both rules wait until the DSPs
have reported a battery voltage and the battery its SOC (a voltage under 46.6 V alone still
counts), at most for the first 2 minutes after a start. Other battery types are unchanged.

This floor is what matters when the Discharge Depth is set above 85 %, which Sofar's menu does not
allow for Pylontech (maximum 80 %), or when the SOC drops while the battery is idle.

**Community Edition:** the SOC is a setting, *Force charge at SOC* in *Community Extras -> Pylontech Batteries -> Low Battery Limits*, 5 .. 15 %, 15 % by
default (then everything is as above). The charge ends 4 points higher, or above 49.6 V (a 16-cell battery is nearly always above that:
its charge ends after one point). The Discharge Depth goes up to 95 % minus this setting,
at most 90 %: discharging then ends at least 5 points above the start of the charge, as with Sofar's 80 % and 15 %, so the two cannot work
against each other. The screen sets both depths and this SOC together and stores them in an order that keeps this rule if one of
the two writes fails. A stored depth that is too deep is lowered by the next save there, or by *Battery Parameter* and *Save*.
Whatever is stored, the controller blocks discharging at the depth that goes with the setting (not in Peak Shaving).

- The two voltages stay. A charge that the 46.6 V limit called for ends at 49.6 V or **19 %**, whatever the setting: a dip
  under load at 12 %, say, would otherwise switch the charge on and off every minute. With a setting below 15 % the voltage has to be low
  for 55 s, in practice in two of the once-a-minute checks. If the battery sags that far again and again, each charge up to 19 %
  is energy from the grid.
- The battery's own request (frame 0x35C) does not start a charge. While it asks, a running one goes on, at most to 19 % or 49.6 V; when
  it stops asking, the normal end applies, 4 points above the setting. A Pylontech asks below 5 %
  and stops asking above 12 % (read from its firmware).
- The DSPs stop discharging by the **EPS** (off-grid) depth in every work mode, at 100 minus that depth, and allow it again
  3 points higher; also below the *Min Discharge(V)* setting, and again 1.5 V above it (read from their firmware, not
  tested). For 10 % both depths have to be 90 %.
- *Cell Volt Protection* (lowest cell 3.155 V, which is 47.3 V for 15 equal cells) can stop the discharge before either.
- Not during a Time-of-use rule, as in Sofar's firmware: no low-battery charge runs while a rule is active.

### 3. The battery's discharge current limit

The battery lowers its discharge current limit as it gets empty and sets it to 0 when it wants
no discharge at all. The inverter follows it (see [Current limits](#current-limits)).

### What is not used

- The **discharge voltage** in frame 0x351.
- The **"discharge enable"** flag in frame 0x35C.
- Anything faster than the one-minute step of the energy manager, apart from the current limit.
- The **lowest cell voltage**. A stack whose total voltage and SOC look fine while one cell is
  low is not noticed by the inverter. The battery protects that cell itself, first by its
  current limit and finally by disconnecting. (Community Edition: the *Min cell
  voltage* of the cell voltage protections uses it.)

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
  to its limit. (Community Edition: the *Max cell voltage* of Cell Volt
  Protection uses it, and Soft charge works on it too, see [pylontech-charging.md](pylontech-charging.md).)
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
| Protective charge | voltage below 46.6 V or SOC 15 % or less (a setting, see above) | 500 W until 49.6 V or SOC 19 % (4 points above the setting) |
| After a long standstill | the inverter has been in standby or fault state for 24 hours without a break | for about 5 minutes: 200 W charge, or 200 W discharge if the SOC is above 94 % |
| Scheduled full charge ("ForceCharge") | only on units whose serial number starts with **Z** (ZCS Azzurro), if enabled, inside the set time window, after the SOC has been below 95 % for 30 days | 500 .. 1500 W depending on SOC and capacity, until SOC 100 % (or 99 % for 30 minutes) |

On a standard Sofar unit the scheduled full charge never runs.

The battery's own requests to be charged (force charge I / II and full charge request in frame
0x35C) are ignored (Community Edition: they never start a charge, but can prolong the protective one). The protective charge above comes from the inverter's own thresholds,
not from the battery asking.

## Alarms from the battery

The protection and alarm flags of frame 0x359 are:

- written to the event list (BatOCD, BatUV, BatOTD, BatOTC, BatUTD, BatUTC and others),
- shown by the fault LED,
- readable over Modbus.

The Community Edition also names the protections, over voltage included, on the home screen and in the event log
of the SD card (see [whats-new-4.0.md](whats-new/whats-new-4.0.md#the-batterys-own-protection-messages)).

They **do not stop or reduce charging or discharging** in the ARM firmware, and they are not
sent to the DSPs. Over- and under-temperature are recorded for both the "error" and the
"warning" flag of the battery; the over-voltage flag is not recorded for type PYLON.

## The battery's own protection

What the battery does by itself at the top of a charge, read from Pylontech's firmware for the
US5000 (V2.3, 2025; details for developers in
[batteries/pylontech-can-protocol.md](batteries/pylontech-can-protocol.md)). Other models and
older firmware were not read; a US2000C measured on an inverter lowered its limit at similar
voltages but in different steps ([pylontech-charging.md](pylontech-charging.md#a-charge-with-sofars-firmware)).

| Highest cell | What the battery does | Who has to act |
|---|---|---|
| 3.450 V | charge limit at most 20 % of the module's capacity (20 A on a 100 Ah US5000) | the inverter, by following the limit |
| 3.480 V | at most 10 % (10 A) | the inverter |
| 3.500 V | at most 5 % (5 A) | the inverter |
| 3.550 V | 0 A for this module, until the cell is back at 3.450 V | the inverter |
| 3.600 V | a high-voltage *alarm* inside the module (not sent on CAN by this firmware) | nobody |
| **3.650 V** | **the module opens its charge switch** and reports over-voltage protection (frame 0x359) | **the battery, by itself** |
| 4.200 V | a latched hardware fault ("charge switch failed"): 0 A for the whole stack | the inverter, by following the 0 A |

Above 89 % SOC the limit is also at most 20 % of the capacity, whatever the cells say.

So up to 3.650 V the battery only asks. Whether the cell stays below 3.55 V depends on the
inverter obeying the limit, and doing so quickly. The 3.650 V switch is the first thing the battery
does without the inverter, and 3.650 V is already the top of a lithium iron phosphate cell's
specified range: a cell that gets there has no margin left, and a cell that is held near it wears
faster.

**How the switch works:**

- The module checks its cells **every 2 seconds**. Each check reads them three times and uses
  the mean of the last four readings (so a single spike does not trip it). There is no
  further delay: the switch opens in the first check at or above 3.650 V. At a few amperes a
  cell gains about 70 mV a minute near the top, so 2 seconds hardly matter; at the full current of
  a module they can.
- The same check opens the switch for a module voltage of 54.0 V, for over- and under-temperature
  and for charge over-current.
- **It closes again** when the cell is down to 3.380 V, **or at once when the module discharges
  with more than 1 A**. An open charge switch still lets current out of the module (the firmware
  counts on that), so any load taken from the battery re-enables charging. An inverter that
  keeps charging against a 0 A limit can therefore drive a cell to 3.650 V, see it cut off,
  discharge a little and push it there again, over and over.
- The 4.200 V fault exists for a switch that failed to open: if charge current still flows while
  the switch is meant to be open, or a cell reaches 4.200 V, the module marks itself as faulty.

**With several modules** each module does all this for itself. The master adds the modules up for
the inverter: the stack's charge limit is the **smallest limit of the modules that still accept
charge, times their number**. A module at 0 A is left out, and the others go on; the inverter
then charges the whole stack, the full module included, because they are all on the same busbars.
That module's leading cell keeps rising until its own switch opens at 3.650 V. This is the gap
that *Max cell voltage* closes at 3.550 V
([below](#what-the-community-edition-does-about-it)).

## When the battery stops talking

- Frames from the battery reset a counter. If nothing valid arrives, the firmware first
  switches between CAN and the RS485 Pylontech protocol to look for the battery there.
- The supervision runs once a second. After 60 passes (about a minute) without a valid answer
  it raises the **BMS communication fault** and reports it to the DSPs.
- With that fault set, the current limits sent to the DSPs are the *Max Charge (A)* /
  *Max Discharge (A)* settings, no longer the battery's values. The DSPs take the reported fault
  as their own fault (ID52) and go to the state Fault, so the battery is not run (read from the
  DSP firmware V3.60, not tested on an inverter). Their EPS state checks for faults before
  anything else, so **backup operation stops too**, about 62 to 67 seconds after the battery's
  last frame: the output is switched off. Until then the battery's last limits apply, and the
  DSPs work with its last voltage and SOC.
- **Community Edition:** with the fault set, 0 A is sent for charging and discharging
  until the battery answers again (battery types with a BMS). Together with the 0 A the DSPs
  are told that EPS is disabled, because EPS against a limit of 0 A ended in a permanent fault
  on an inverter; so without the grid the inverter waits and does not start backup operation
  on a battery it cannot hear.
  **Exception: backup (EPS) operation that is already running.** There the 0 A is not sent
  and the limits are handled as in Sofar's firmware (the configured maxima). They are sent in the
  same frame as the fault, which stops the DSPs, so they drive no current. Whether backup starts
  again by itself when the battery answers was not tested on an inverter.

## Work modes

The rules above belong to the energy manager of the automatic mode, and the other modes call
it first:

| Mode | Protection |
|---|---|
| Auto (self consumption) | as described |
| Timing, Run Once, Passive, Peak Shaving | the low-battery floor is checked first and has priority over the mode's own charge and discharge commands; the Discharge Depth flag stays in force, except in Peak Shaving: there only the DSPs' stop at the EPS depth counts |
| Time-of-use | while a time-of-use rule is active the mode only charges or holds, and the checks are not run; outside the rules it behaves like Auto |

## The major weakness: cell drift with more than one battery

This is the flaw that matters in practice. It shows up in systems with **two or more
Pylontech modules** that are **not charged to 100 % for weeks or months**, typically over the
winter, when the PV never fills the battery.

### Why cells drift

A module has 15 cells in series. They are never exactly equal: each loses a slightly different
amount of charge by itself. The battery evens this out (balancing), but only near the top of
the charge, when the cells are almost full. A battery that cycles between 20 % and 80 % for
months never gets there. The cells slowly move apart, and nobody notices, because in the
middle of the charge range a lithium iron phosphate cell shows almost the same voltage
whether it is at 40 % or at 70 %.

The difference only becomes visible at the very top, where the voltage of a full cell rises
steeply.

### What happens on the first full charge

The inverter charges until the **stack** reaches the charge voltage, about 53.2 V. For 15
cells that is 3.55 V per cell *on average*. With equal cells this is fine. With drifted cells
the same stack voltage looks like this:

| | 14 cells | 1 cell (the one that is ahead) | Stack |
|---|---|---|---|
| Balanced module | 3.55 V | 3.55 V | 53.2 V |
| Drifted module | 3.53 V | **3.78 V** | 53.2 V |

Both modules show 53.2 V. Both look healthy to the inverter, which sees only the stack. In the
second one a cell is far above the 3.65 V that such a cell should not exceed. (An example of what
the stack voltage hides. A US5000 with firmware V2.3 opens its charge switch at 3.650 V, so its
cell would be cut off there rather than reach 3.78 V; see
[The battery's own protection](#the-batterys-own-protection).)

### Why one module is protected and several are not

**One module.** When its highest cell reaches the limit, the battery declares itself full: it
reports **100 % SOC** and lowers the charge current limit it sends to 0. The inverter follows
within a few seconds, the charge stops, the cell voltage relaxes. The protocol works as
intended.

**Two or more modules.** The modules are connected in parallel, and on CAN the master module
speaks for all of them with one voice: **one SOC, one charge voltage, one current limit for
the whole group**. Take two modules, A balanced and B drifted:

1. Both charge. B's leading cell reaches its limit. B on its own would now say "100 %, stop".
2. A is at 70 %. The master reports a value for the group, for example **85 %**, and a charge
   current limit above zero, because A can still take current. (In the US5000 firmware V2.3 the
   group limit is A's limit times the number of modules that still accept charge; B's 0 A is
   simply left out.)
3. The inverter sees nothing wrong: stack voltage normal, SOC 85 %, current allowed. It keeps
   the common voltage up and keeps charging. B is on the same busbars, so its leading cell is
   held at high voltage, or pushed higher, for as long as A needs to finish. That can be an
   hour or more.
4. In the end B's own protection opens its switch, or reports an over-voltage alarm. The
   inverter logs nothing for type PYLON (see [Alarms](#alarms-from-the-battery)) and changes
   nothing. On a US5000 (V2.3) the switch opens at 3.650 V, and closes again as soon as B
   discharges a little, so the cycle can repeat on the next charge
   ([details](#the-batterys-own-protection)).

The cell has then spent a long time above its limit. Repeated over several such charges, this
ages the cell or damages it, and the damaged cell drifts further, which makes the next time
worse.

**What the firmware does with the SOC, checked in the code:**

- On CAN it takes the single SOC value of frame 0x355 as it comes. It has no SOC per module
  there, so it cannot know that one module is already full.
- On RS485, where it does ask each module, it uses the **lowest** SOC of the modules, never
  the highest. That is the right choice for ending a discharge and the wrong one for ending a
  charge.
- And in neither case does the SOC end a charge: there is no "stop at 100 %" rule
  ([End of charge](#end-of-charge)). Only the current limit does, and that is the group's.

The inverter has what it would need to prevent this: since recent battery firmware the battery
sends the **highest cell voltage** of the whole group (frame 0x373). Sofar's firmware throws
it away.

### What makes it worse

- **The one-minute step** of the energy manager and the **10 A per second** ramp of the
  current limit: reactions are slow exactly where the cell voltage rises fastest.
- **No reaction to alarms**: a battery that reports over-voltage is charged on (still so in
  the Community Edition).
- **Charge requests are ignored**: the battery cannot ask for the regular full charge that
  would keep its cells balanced. On standard Sofar units the scheduled full charge is switched
  off altogether.

### What you can do today

- Let the battery reach 100 % regularly, and let it stay there for a while, so that it can
  balance. In winter that may mean charging it from the grid from time to time.
- Watch the spread between the lowest and the highest cell. The Community Edition shows the two
  on the *Stack Details* pages, the spread of each module on *Per-Module Details* ("Cell
  spread") and the highest cell on the home screen while charging. A few tens of millivolts are normal; a spread that grows quickly near the end of a
  charge is the sign of drift.

### What the Community Edition does about it

***Community Extras → Pylontech Batteries → Cell Volt Protection*** (behind the password), on by default. For
users, with screenshots: [pylontech-battery-protections.md](pylontech-battery-protections.md). The
*Over(V)Protection* screen in the battery settings, which is Sofar's limit on the stack voltage, says whether *Cell Volt
Protection* is on and where to find it.

| Setting | Default | Effect |
|---|---|---|
| Cell Volt Protection | **on** | the switch for both limits |
| Max cell voltage | 3.550 V (3.400 .. 3.650) | when the highest cell reaches it, charging is blocked |
| Min cell voltage | 3.155 V (2.900 .. 3.300) | when the lowest cell reaches it, discharging is blocked |

- **The default is ON** for every inverter that has no stored choice. The choice is stored the first time the
  switch or one of the two voltages is changed; a stored OFF stays OFF through every update.
- It acts when the battery's cell frame arrives (about once a second), not in the
  once-a-minute energy manager. A block starts after three readings in a row at or beyond the
  limit; readings that cannot be a cell voltage (below 2.0 V, above 4.5 V) are ignored. What is
  shown and logged takes a wider range, 1.5 .. 5.5 V: a cell of 1.8 V appears as "Battery now
  1.800" in the limit editor and in register 0x1275, while nothing is blocked. Once no good
  reading has come for 10 seconds (at once after a start), the *Cell Volt Protection* page says "Cell out of range: 1.800 V" (the lowest cell if it is
  below 2.0 V, else the highest; "No cell data: not active" for a frame of zeros) and, while the
  protections are ON, counts the readings under "Ignored bad readings". The *Soft Charge* page
  shows the same line while Soft charge is on and not resting.
- "Blocked" means the current limit passed to the DSPs is set to 0. That is the same signal
  the battery itself uses to end a charge, so the DSPs handle it in normal operation.
- A block is released when the cell is 0.100 V back inside the limit **and** 30 minutes have
  passed. Cell voltages jump back as soon as the current stops; without the waiting time the
  inverter would switch between charging and standby at the top.
- It stands aside completely when it is switched off, when the battery type is not PYLON, and
  when the battery sends no cell data (older battery firmware, or RS485 instead of CAN).
- While discharging is blocked, the DSPs are also told that EPS is disabled.
- **A low cell stops running EPS.** The discharge limit is still left
  alone in EPS (0 A there ended in a permanent fault). Instead the DSPs are sent an SOC of 0 while
  the block is on, and their own depth rule (next lines) stops EPS after about 50 seconds;
  Sofar's event list shows "BatLowVoltage", then "GridUVP" / "GridUFP", because EPS is now reported
  as disabled and the inverter has no grid. Home screen "Low cell: EPS stops".
  From then on EPS is reported as disabled **until the grid has been back for 10 seconds**
  (150 V or more), also when the block has ended before: a cell recovers quickly without load
  and EPS would otherwise start and stop again and again. Home screen "Low cell: no EPS". The
  same applies when the grid goes away while a block already holds (the inverter then shows
  "Fault", having neither grid nor battery to use). Only the DSPs see the 0; the screen and
  RS485, also register 0x210, keep the battery's SOC. Lines "CE EPS ..." in the event log on the
  SD card. A controller restart during the outage forgets the hold. Tested on one inverter
  (51 seconds to the stop).
- Sofar's *EPS (off-grid)* Discharge Depth is stored in the DSPs; the ARM firmware does
  not use it for a Pylontech battery. The DSPs do (read from their firmware V3.60, disassembled;
  not tested): they refuse to discharge, in every mode, when the SOC is at or below 100 minus that
  depth, and allow it again 3 points higher. They also refuse below the *min discharge voltage*
  the controller sends them (they limit it to 42.0 .. 52.0 V), with 1.5 V to come back. A battery that
  stops answering in backup operation is given the configured *Max Charge (A)* /
  *Max Discharge (A)* ([When the battery stops talking](#when-the-battery-stops-talking)).
- Tested: the low-cell cut-off has been used on an inverter with one US2000C. The
  high-cell side, measured in the emulator: with a cell reported at 3.560 V the charge limit sent to
  the DSPs was 0 A about 2.5 seconds after the first such reading, and with the cell back at
  3.400 V charging came back when the waiting time was over.

**Soft charge.** The charge current is reduced in steps when the highest
cell reaches a target below the limit above, the cell is held there with a very small current,
and after the charge the battery rests until its SOC has dropped. Max cell voltage stays as the
hard limit behind it. On by default, as the cell limits are:
[pylontech-charging.md](pylontech-charging.md#soft-charge-the-top-of-a-charge-by-the-highest-cell).

**Still planned, not in the source:**

- **react to the battery's alarms and requests** that are ignored today,
- shorten the once-a-minute step of Sofar's own rules where it matters.

Any such change will be optional at first and documented here, with what was tested and how.

## What else this means in practice

- The Discharge Depth is a real, enforced limit, and the 15 % (or *Force charge at SOC*) / 46.6 V floor below it is a
  sensible backstop.
- At the top, the inverter trusts the battery completely. That is the design of the Pylontech
  protocol, and with a single module it works.

## How sure is this

- Everything about Sofar's behaviour is read from the recovered source of the ARM firmware,
  which at release CE 1.0 reproduces Sofar's V3.60 machine code. The thresholds are the literal
  numbers in that code.
- The section on cell drift combines what the code does (certain: one SOC on CAN, the lowest
  on RS485, no SOC rule for the end of charge) with how a group of Pylontech modules reports
  itself (from systems in use; how exactly the master forms the group SOC and limit is not
  documented here and was not measured). The voltages and percentages are an example, not a
  recording.
- It has not been measured on a running inverter. The timing (energy manager once a minute,
  battery supervision once a second) follows from which software-clock flag starts each job,
  not from a measurement.
- The DSP firmware is a black box here. It may add protections of its own, for example on the
  voltage it measures itself.
- [The battery's own protection](#the-batterys-own-protection) is read from Pylontech's firmware
  for the US5000 (V2.3), disassembled; not measured. Each module runs its own firmware, so in a
  mixed stack the other models may differ. Whether the cell-measuring chip has a hardware
  cut-off of its own cannot be seen in the firmware.
- The RS485 path to a Pylontech battery (used only when no CAN frames arrive) follows the same
  rules, with the SOC taken as the lowest of up to four modules and the current limits as
  their sum.

## Where it is in the source

| Topic | File (under `firmware/src/app/`) |
|---|---|
| Battery frames | `bmscan.c` (`BmsCan_RxPylon`) |
| Current limit ramp | `bms_limits.c` (`Bms_SetCurrentLimits`) |
| Discharge rules, protective charge | `energy_mode0.c` (`EnergyMode_0`), `CE_Force_Rule` in `gcc/port/ce_menu.c` |
| Other work modes | `task07_energy.c`, `energy_mode1.c`, `passive_apply.c` |
| Standstill counter, scheduled full charge | `task09_minute.c`, `events_defaults.c` (`ForceCharge_Request`) |
| Communication supervision | `task09.c` (`Task09_PeriodicJobs`) |
| Data to the DSPs | `ilink_exchange.c` |
| Battery events | `event_scan.c` |
| Community Edition: Cell Volt and Cell Temp Protection, 0 A for a silent battery, the EPS rule | `firmware/gcc/port/ce_menu.c` (`CE_Prot_OnCells`, `CE_Temp_OnCells`, `CE_Prot_Clamp`, `CE_EpsModeForDsp`), called from `bmscan.c` and `ilink_exchange.c` |

More detail on the protocol itself: [`firmware/docs/pylontech.md`](../firmware/docs/pylontech.md)
and [`firmware/docs/battery_types.md`](../firmware/docs/battery_types.md).
