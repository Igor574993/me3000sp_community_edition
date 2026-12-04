# How a Pylontech battery is charged

The whole way of a charge on the ME3000SP, from the first ampere to "full": what the battery
asks for, what Sofar's firmware does with it, what the Community Edition adds, and how that
compares with the way Victron's systems charge the same battery.

The page has two layers. Everything up to [Soft charge](#soft-charge-the-top-of-a-charge-by-the-highest-cell)
describes **Sofar's V3.60 behaviour, which every Community Edition release shares** unless a
paragraph says otherwise. *Soft charge* itself is **new, in the source on `main`, not yet in a
release**, and off by default.

For the limits that stop a charge or a discharge (Discharge Depth, the cell limits, a battery that
falls silent) see [pylontech-battery-protections.md](pylontech-battery-protections.md); this page
is about the charge itself.

## In short

- **The battery decides how much current it takes.** It sends a charge voltage and a charge
  current limit about once a second. The inverter passes both on and stays inside them.
- **Sofar's firmware has no charge phases.** There is no bulk, absorption or float in the
  controller. It charges with what the battery allows until the battery allows nothing, or until
  the DSPs call the battery full. It starts again as soon as it is allowed to.
- **Sofar's firmware does not read the cell voltages**, so it cannot do more. Steering the top
  of a charge by the highest cell is Victron's method for these batteries; Sofar never added it
  ([why](#why-sofars-firmware-does-not-do-better)).
- **A US2000C lowers its limit late and in coarse steps**: 25 A per module, 10 A when the highest
  cell reaches 3.450 V, 5 A at 3.520 V (measured). With all cells alike that is enough. With one
  cell ahead it is not: at 5 A that cell was seen to rise 69 mV a minute and to reach 3.556 V
  while the lowest cell was still at 3.411 V.
- **The Community Edition can stop a charge by the highest cell** (*Max cell voltage* of
  *Cell Volt protections*, since 1.1). That is a hard stop: 0 A for at least 30 minutes.
- **Soft charge shapes the top of the charge by the highest cell.** It lowers the
  current in steps when that cell reaches 3.520 V (*Reduce current at*), holds the cell there with the
  smallest current the inverter can regulate (about 0.3 A) so that the battery's balancer can
  work, then ends the charge and **lets the battery rest** until its SOC has dropped by 5 points.
  The hard stop stays as the limit behind it.
- **Victron's systems do something similar with a different handle and without the rest**: they
  lower the charge *voltage* so that the highest cell stays near 3.52 V, and hold it there for as
  long as power is available.

| | Sofar V3.60 | Community Edition with Soft charge | Victron (DVCC) with Pylontech |
|---|---|---|---|
| Follows the battery's current limit | yes | yes | yes |
| Looks at cell voltages | no | yes | yes |
| Handle at the top | none of its own | charge current limit, in steps | charge voltage, continuously |
| Aim at the top | whatever the battery allows | highest cell at 3.520 V | highest cell at 3.52 V |
| Smallest current | the battery's last step (5 A per module) | about 0.3 A | what the cells take at that voltage |
| Time at the top | until the battery or the DSPs stop | until balanced, at most 2 hours | unlimited |
| After the charge | charges again when allowed | rest until the SOC is 5 points down | keeps holding the voltage |
| Hard limit per cell | none | Max cell voltage, 3.550 V (optional) | none in the system; the battery's BMS |

## Who decides what

| Part | In a charge |
|---|---|
| Battery (BMS) | says to which voltage and with how much current it may be charged, reports SOC, cell voltages and temperatures; balances its cells; disconnects itself as the last resort |
| ARM controller (this firmware) | reads the battery's frames; decides whether to charge at all (work mode, time windows, commands from an RS485 controller) and with how much power; passes the battery's limits to the DSPs |
| DSPs (Sofar's firmware, unchanged) | regulate current and voltage inside the limits they are given; decide on their own when the battery is "full" |

The DSP firmware has not been analysed. What this page says about the DSPs comes from what they
are sent, what they report, and what was measured on an inverter.

## What the battery asks for, and what is done with it

| The battery says | Sofar V3.60 | Community Edition |
|---|---|---|
| Charge voltage (frame 0x351), typically 53.2 V | limited to 46.0 .. 58.9 V and given to the DSPs as the voltage to charge to | the same |
| Charge current limit (0x351) | followed; a change reaches the DSPs in steps of 10 A a second; never more than *Max Charge (A)* | the same; Soft charge and the cell limits can lower it further, nothing raises it |
| SOC (0x355) | passed to the DSPs; drives the discharge rules | the same; Soft charge uses it to end a rest |
| Lowest / highest cell voltage (0x373) | ignored | shown; Max / Min cell voltage (since 1.1); Soft charge |
| "Charge enable" flag (0x35C) | ignored (the current limit of 0 A does the work) | shown on Pylontech Details |
| Request for a forced charge (0x35C) | ignored (the inverter has its own low-battery rule) | shown; ends a rest of Soft charge |
| Request for a full charge (0x35C) | ignored | shown |
| Alarms and protection flags (0x359) | event list and fault LED only | the same |
| Silence (no frames) | the configured *Max Charge (A)* is used | 0 A until the battery answers again (since 1.1) |

So the battery's wishes about current and voltage are obeyed, and always were. What Sofar's
firmware does not use is everything the battery says about its *cells*.

## A charge with Sofar's firmware

1. **Whether and how fast to charge** comes from the work mode: surplus solar power in Auto, a
   time window in Timing mode, a command in Passive mode. That gives a power.
2. **The battery's limit caps it.** A US2000C allows 25 A per module for most of the charge
   (measured on one module: 12 A flowing at 700 W, limit 25 A).
3. **Near the top the battery lowers its limit by the highest cell** (measured, one US2000C, twice
   with the same values):

   | Highest cell | Charge current limit of the battery |
   |---|---|
   | below 3.450 V | 25 A |
   | 3.450 V | 10 A |
   | 3.520 V | 5 A |
   | "full" by the BMS | 0 A |

   The lowered limit stays when the cell voltage falls again. It was back at 25 A after the
   battery had been discharged a little.
4. **The charge ends** when the battery sets its limit to 0 A, or when the DSPs refuse to charge
   (next section), or when the work mode stops asking.
5. **It starts again** whenever all three allow it. Nothing remembers that the battery was just
   full.

### Where that goes wrong

Each of the battery's steps is for a whole module, and the last step above zero is 5 A. A cell
that is ahead of the others is nearly full when it reaches 3.5 V, and its voltage then rises
steeply with very little charge. Measured on a module with one weak cell, charged at 700 W:

- at 10 A the highest cell rose 95 mV a minute, at 5 A still 69 mV a minute;
- it reached **3.556 V** while the lowest cell was at 3.411 V (145 mV apart) and the BMS reported
  a SOC of 55 %;
- from 3.520 V to that point took well under a minute.

With several modules in parallel it is worse, because the battery's limit is the sum for all of
them and one module's cell can be driven by the current the others no longer take. That is the
weakness described in
[pylontech-battery-protections.md](pylontech-battery-protections.md#the-major-weakness-cell-drift-with-more-than-one-battery).

### Why Sofar's firmware does not do better

**It does not know the cell voltages.** Up to V3.60, the version the Community Edition is built
from, the firmware takes from a Pylontech battery its charge voltage, its two current limits, its
SOC, its voltage, current and temperature, the number of modules and the alarm flags. All of them
are values for the whole battery. The frame with the lowest and highest cell voltage (0x373) is
not read at all.

Without that, nothing can be done about a single cell. A cell that is 145 mV ahead of the others
changes the voltage of a 15-cell module by 0.3 %, and with several modules in parallel by less.
At the terminals the battery in the measurement above looked like any battery at 52 V.

The cell voltages are a later addition to what Pylontech batteries send, and steering the top of
a charge by the highest cell is **Victron's method**: their system software does it for
Pylontech batteries ([below](#compared-with-victron)). Newer Pylontech firmware even sends the
cell frames only to an inverter that introduces itself the way a Victron does (frame 0x307, see
[pylontech-can.md](pylontech-can.md#0x307)). Sofar's firmware never sends that frame and never
uses the answer; it leaves the top of the charge to the battery's own limit, as described above.
The Community Edition sends the frame since 1.3, shows the cell voltages since 1.1, and with Soft
charge uses them for what they were made for.

## When Sofar's firmware calls the battery full

- **The controller has no rule that stops a normal charge at 100 %.** The only place where it
  compares the SOC with 100 % is the scheduled full charge of ZCS-branded units
  ([details](pylontech-battery-protections.md#charging-the-battery-from-the-grid)).
- **The DSPs decide.** They report "charging refused" as a bit of their status (bit 6 of register
  0x22B). The controller only passes it on: a Passive-mode charge command is then answered *busy*
  with the reason "battery full" (0x04).
- **When they set that bit, and when they clear it, is not known.** They have the SOC, the battery
  voltage, the charge voltage and the current limits to go on. Users report that after 100 % the
  inverter does not charge for a while; the rule behind it is in the DSPs.
- After 24 hours of standby without a break the controller itself starts a 5-minute exercise:
  200 W of charge, or 200 W of discharge when the SOC is above 94 %.

For a healthy, balanced battery this works: all cells arrive together, the BMS reports 100 %, the
DSPs stop.

## What the Community Edition already does

| Function | Since | What it does to a charge |
|---|---|---|
| Max cell voltage ([Cell Volt protections](pylontech-battery-protections.md#what-the-community-edition-does-about-it), optional) | 1.1 | highest cell at 3.550 V: charge limit 0 A, for at least 30 minutes and until the cell is 0.100 V lower |
| Silent battery | 1.1 | no frames from the battery: 0 A in both directions |
| Pause Battery Current | 1.2 | 0 A in both directions until switched off |

All three act on the same value: the current limit that goes to the DSPs with every exchange,
about once a second. They can only lower it. Soft charge uses the same value.

## Soft charge: the top of a charge by the highest cell

*Community Extras -> Pylontech Batteries -> Soft Charge settings* (behind the password). Off by default. Only for battery type
PYLON, and only while the battery sends its cell voltages.

### The idea

Reach the top slowly enough that the highest cell stays where it is safe, give the balancer time
at a current it can compete with, then stop and leave the cells alone.

### The charge in four phases

The voltage that steers it is *Reduce current at* (3.520 V by default), called "the reduce
voltage" below. It is not the voltage the charge ends at: that is 20 mV higher, 3.540 V.

| Phase | Charge current limit | Ends when |
|---|---|---|
| **Bulk** | the battery's own | the highest cell reaches the reduce voltage, 3.520 V |
| **Taper** | 20 A, 10 A or 5 A | the cell is at the reduce voltage again: next step down |
| **Balancing** | the smallest: about 0.3 A flow | one of the ends below |
| **Rest** | 0 A (discharging is not touched) | the SOC is 5 points lower |

*Balancing* is the time the battery's own balancer gets at a current it can compete with. The
inverter does not balance anything itself, and a module with a failing cell will not be fixed by
it: such a charge usually ends with "cell full" or "2 hours", not "balanced".

The rules, all on the highest cell:

- **Down.** At the reduce voltage in two readings in a row, and at least 15 seconds after the last
  change: one level down. A level that would change nothing is skipped: the next level is the
  first one below both the limit in force and the current that is flowing. A battery that allows
  10 A goes to 5 A; a charge of 3 A on a dull day goes straight to the smallest level.
- **Straight down.** 20 mV over the reduce voltage: to the smallest level at once.
- **Up.** At least 45 mV under the reduce voltage for 10 minutes, and not higher than at the start of
  those 10 minutes: one level up. The second half matters: after a step down a cell first sags
  and then climbs back by itself (measured: 8 minutes), and that must not bring more current.
- **The top is left.** 120 mV or more under the reduce voltage for 5 minutes (a load has taken over):
  everything starts from the beginning.

Levels only change a current. The inverter stays in its charging state all the time.

### What ends the charge

The first of these starts the rest. The Pylontech Details page and register 0x1280 say which.

| Shown as | Condition | Meaning |
|---|---|---|
| balanced | a minute at the smallest level and the *lowest* cell is at 3.450 V or more | every cell is at the top: nothing left to do |
| cell full | the highest cell is 20 mV over the reduce voltage after 15 s at the smallest level | one cell is full and still rising at 0.3 A |
| 2 hours | 2 hours since the smallest level was first reached | enough time at the top for one day |
| battery | the battery sets its limit to 0 A | the BMS calls it full |
| inverter | the DSPs refuse to charge | Sofar's own "full" |
| max cell | Max cell voltage tripped | the hard limit was faster |

"battery" and "inverter" count only while the highest cell is within 70 mV of the reduce voltage. A
battery that forbids charging because it is cold, far from full, does not start a rest; charging
comes back with its limit.

### The rest

- The charge limit is 0 A. Discharging works as always.
- It ends when the SOC is **5 points below the highest SOC seen during the rest**. Points, not a
  level: a battery with a weak cell may be full at a SOC of 55 %, and then charges again at 50 %.
  If the BMS corrects itself to 100 % during the rest, charging starts again at 95 %.
- It also ends when the battery asks for a forced charge, and when Soft charge is switched off.
- It survives a restart of the controller (Sofar's firmware restarts it once a night) and a power
  cycle.
- Going to rest is the one moment of a charge at which the inverter may go to standby, which
  switches a relay. Measured: 6 to 9 seconds after the limit goes to 0 A.

In everyday use the evening's consumption ends the rest. A battery that is not used rests for
about a day per 5 points (the inverter's own standby draw is about 0.1 A).

### Settings

| Setting | Default | Range | |
|---|---|---|---|
| Soft charge | off | | |
| Reduce current at | 3.520 V | 3.450 .. 3.540 V | the voltage of the highest cell at which the current is lowered; Balancing ends 20 mV above it ("cell full", 3.540 V). While Cell Volt protections are on it is kept 30 mV under *Max cell voltage*, but never under 3.450 V (with *Max cell voltage* under 3.480 V that limit ends the charge first); the page shows the value in use |
| Recharge after | 5 % | 2 .. 20 | SOC points the battery has to drop before it is charged again |

The other numbers are fixed: 45 mV / 10 minutes, 120 mV / 5 minutes, 20 mV, 3.450 V, 2 hours.

### What you see

- **Pylontech Details, page 4**: the phase (Bulk, Taper, Balancing, Rest), the limit of Soft
  charge, what the battery allows, the reduce voltage, both cell voltages, minutes at the top, or the
  reason of the rest and the SOC at which charging resumes.
- **Home screen**: "Soft charge: 10 A" or "Soft charge: balancing" under the state while the current
  is held down; "Charge (full)" / "Standby (full)" with "Recharge at SOC 95%" during a rest.
- **RS485**: registers 0x127D .. 0x1281 and two bits of 0x1278
  ([rs485-modbus.md](rs485-modbus.md#community-edition-registers)). A Passive-mode charge command
  during a rest is answered *busy* with the reason bit 0x80; the mode is taken over, so charging
  starts by itself when the rest ends.

### What it leaves alone

- Other battery types, and a Pylontech battery that does not send cell voltages.
- The battery's own limit, *Max Charge (A)*, Pause, the cell limits, the 0 A before an update:
  each still applies, and the lowest one wins.
- Discharging, EPS.
- With Soft charge off, the firmware sends the DSPs exactly what it sent before.
- Without cell voltages for 30 seconds it stands aside until they are back. A rest goes on.

### Why these numbers

| Number | Reason |
|---|---|
| Reduce current at 3.520 V | the battery's own last step is at this voltage, and Victron aims at 3.52 V; above it a full cell gains voltage quickly for almost no charge |
| Levels 20, 10, 5 A | halving steps; with one module the battery's own steps (10 A, 5 A) do the same, with a stack the levels are per stack and act long before the battery's sum does |
| Smallest level about 0.3 A | measured: every limit from 0.2 A to 2 A makes the DSPs deliver 0.3 A, about 15 W; below that they go to standby. The balancer of a US2000C takes about 0.13 A from a cell (two 51 ohm resistors; from a teardown, not from Pylontech), so 0.3 A is the first current at which it counts |
| 15 s between steps | measured: a new limit takes 4 to 8 seconds to show in the current |
| 20 mV over the reduce voltage | measured peak 8 mV over the reduce voltage after a step from 10 A; 20 mV leaves 10 mV to the default hard limit |
| 3.450 V for "balanced" | at a third of an ampere a cell at 3.45 V is on the steep end of its curve: it is full |
| 2 hours | the time Victron's own lithium batteries are held at absorption "for cell balancing" |
| Rest by 5 SOC points | restarting at once would hold the battery at the top all day; a SOC level cannot be used because the BMS's "full" is not always 100 % |

### What is not settled

- **Stacks.** Measured so far: one inverter with one US2000C that has a weak cell. The rules
  adapt by the cell voltage, not by capacity, but a stack of healthy modules has not been through
  it yet.
- **The balancer's threshold** is not known for sure (reports say above 3.36 V with 30 mV between
  cells, or from 3.45 V). In both measured runs the highest cell kept rising during Balancing at
  0.3 A, and the spread between the cells grew.
- **How long Balancing is worth it** for a battery that is far out of balance. At 0.13 A the balancer
  moves 1 % of a module in about 4 hours; a daily Balancing of up to 2 hours gets there in small
  steps. A module with a failing cell will not be repaired by it.
- **When the DSPs call a battery full** and when they change their mind.
- **Between 5 A and 0.3 A** there is no level. Limits of 2 A and 1 A both give 0.3 A.

## What was measured

One ME3000SP, one US2000C with a weak cell, Timing-mode charge at 700 W from the grid, values logged
once a second. Cell voltages are the battery's.

| | Without Soft charge | With the prototype of Soft charge |
|---|---|---|
| Bulk | 12 A | 12 A |
| Battery's limit 25 -> 10 A | at 3.450 V | at 3.451 V |
| Battery's limit 10 -> 5 A | at 3.521 V | at 3.520 V, and the step to the smallest level in the same second |
| Highest cell, peak | 3.556 V | 3.528 V |
| Lowest cell at that moment | 3.411 V | 3.415 V |
| Then | the hard limit stopped the charge | Balancing at 0.3 A for 32 minutes: highest cell 3.470 -> 3.540 V, lowest cell flat at 3.358 V |
| End | 0 A by the hard limit | rest "cell full" |
| Changes to standby | several | one |
| SOC by the BMS at the end | 55 % | 55 % |

A second run, with Soft charge as built (same inverter and battery, Timing-mode charge at about
600 W, then a Timing-mode discharge): bulk at 12 A, the battery's limit 10 A from a highest cell of
3.450 V and 5 A at 3.523 V, and in the same second the step to the smallest level. Balancing for
27 minutes at 0.3 A by the battery's reading: highest cell 3.527 -> 3.540 V, lowest 3.441 ->
3.360 V. Rest "cell full"; the DSPs refused charging 10 s later and went to standby. The
discharge window that began during the rest ran normally: the rest only holds charging.

Also measured: with a limit of 10 A the DSPs deliver 10.0 A; with 5 A between 3.8 and 5.0 A; the
DSPs' own current reading is about 0.5 A off near zero, the battery's is used.

## Compared with Victron

Victron's GX devices control the chargers through DVCC. Their source is public
(`dbus-systemcalc-py`, `delegates/dvcc.py`); for Pylontech 15-cell batteries it does this:

```
charge voltage = battery voltage + (cells + 1) * (3.52 V - highest cell)     limited to 47.0 .. 52.8 V
```

filtered slowly (95 % old value, 5 % new), and 52.4 V when the battery sends no cell voltages. The
comment in the source: "By running the battery at 52.4V it will be 99%-100% full, balancing
should be active, and we should avoid high voltage alarms." The battery itself asks for 53.2 V.

| | Victron | Community Edition, Soft charge |
|---|---|---|
| What is steered | the charge voltage | the charge current limit |
| How | continuously, a control loop | five levels |
| Aim | highest cell at 3.52 V | highest cell at 3.520 V |
| Current at the top | falls by itself to what the cells take | 0.3 A, the smallest the DSPs regulate |
| How long | as long as power is available | until balanced or a cell is full, at most 2 hours |
| Afterwards | the voltage is held (a float at about 3.5 V per cell) | rest at 0 A until the SOC is 5 points down |
| Battery's current limit | followed | followed |
| Hard limit per cell | none of its own | Max cell voltage |

Why not the same handle: the charge voltage is regulated by the DSPs, whose firmware is not
changed, and how they follow a moving voltage has not been measured. The current limit has: it is
the value the battery itself uses to end a charge, the DSPs follow it within seconds, and all
existing protections of the Community Edition already act on it.

Why a rest where Victron holds: holding a lithium iron phosphate cell at 3.5 V for hours every day
keeps it at the top of its state of charge for no gain once balancing is done. Battery makers'
guides advise a float of 3.30 to 3.40 V per cell or none; Victron's own lithium batteries are
charged to 3.55 V per cell for 2 hours and then floated at 3.375 V. No measurement was found that
puts a number on the harm of a hold at 3.5 V, so this is caution, not proof. The price of the rest
is that a battery which sits unused is recharged a few points later than it could be.

## How sure is this

| Statement | Basis |
|---|---|
| What the controller does with the battery's frames | the source of V3.60 |
| What Soft charge does | its source and 81 checks in the emulator (levels down and up, every end, the rest and what ends it, a restart, the DSPs or the battery ending the charge in each phase, missing and wrong cell data, Pause, Passive commands) |
| The battery's steps, the DSPs' smallest current, the reaction times, the relay | measured on one inverter with one US2000C |
| The run with the prototype | measured once, same hardware |
| The balancer's current | a teardown reported in a forum |
| What the DSPs do at 100 % | not known |
| Victron's method | Victron's published source |

## Where it is in the source

| What | Where |
|---|---|
| Soft charge: rules, storage, menu, Details page | `firmware/gcc/port/ce_menu.c`, chapter "Soft charge" (`CE_Soft_Run`, `CE_Soft_Limit`) |
| The limit to the DSPs | `CE_Prot_Clamp` in the same file, called from `firmware/src/app/ilink_exchange.c` |
| Once a second | `CE_Soft_Step`, called from `firmware/src/app/task09.c` |
| The battery's limits, 10 A a second | `firmware/src/app/bms_limits.c` |
| Phases, reasons, registers | `firmware/include/me3k_enums.h` (`CE_SOFTPHASE_`, `CE_SOFTREST_`, `CE_REG_SOFT_`) |
| Tests | `firmware/tools/releasetest.py`, groups `softcharge` and `softend` |
