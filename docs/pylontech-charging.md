# How a Pylontech battery is charged

The whole way of a charge on the ME3000SP, from the first ampere to "full": what the battery
asks for, what Sofar's firmware does with it, what the Community Edition adds, and how that
compares with the way Victron's systems charge the same battery.

The page has two layers. Everything up to [Soft charge](#soft-charge-the-top-of-a-charge-by-the-highest-cell)
describes **Sofar's behaviour (V3.64), which the Community Edition shares** unless a
paragraph says otherwise. *Soft charge* is the Community Edition's addition. It is on by default;
switched off, the top of the charge is as in Sofar's firmware.

For the limits that stop a charge or a discharge (Discharge Depth, the cell limits, a battery that
falls silent) see [pylontech-battery-protections-details.md](pylontech-battery-protections-details.md); this page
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
- **The battery itself acts only at 3.650 V.** Below that it asks for less current and relies on the
  inverter; at 3.650 V per cell, the top of the cell's specified range, a US5000 opens its charge
  switch (read from its firmware, [details](#what-stands-behind-it-the-batterys-own-limits)).
- **The Community Edition can stop a charge by the highest cell** (*Max cell voltage* of
  *Cell Volt Protection*, on by default). That is a hard stop: 0 A for at
  least 30 minutes.
- **Soft charge shapes the top of the charge by the highest cell.** It lowers the
  current in steps when that cell reaches 3.520 V (*Reduce current at*), holds the cell there with the
  smallest current the inverter can regulate (about 0.3 A) so that the battery's balancer can
  work, then ends the charge and **lets the battery rest** until its SOC has dropped by 5 points.
  The hard stop stays as the limit behind it.
- **Victron's systems do something similar with a different handle and without the rest**: they
  lower the charge *voltage* so that the highest cell stays near 3.52 V, and hold it there for as
  long as power is available.
- **Let the battery reach 100 % about once a week.** The cells are balanced only near the top of a
  charge. A battery that is always stopped short, by a Time-of-use rule at 80 % or by a winter without
  enough sun, drifts apart over time; a weekly full charge (from the grid if need be) lets the
  balancer catch up ([details](pylontech-battery-protections-details.md#the-major-weakness-cell-drift-with-more-than-one-battery)).

| | Sofar V3.64 | Community Edition with Soft charge | Victron (DVCC) with Pylontech |
|---|---|---|---|
| Follows the battery's current limit | yes | yes | yes |
| Looks at cell voltages | no | yes | yes |
| Handle at the top | none of its own | charge current limit, in steps | charge voltage, continuously |
| Aim at the top | whatever the battery allows | highest cell at 3.520 V | highest cell at 3.52 V |
| Smallest current | the battery's last step (5 A per module) | about 0.3 A | what the cells take at that voltage |
| Time at the top | until the battery or the DSPs stop | until balanced, at most 2 hours | unlimited |
| After the charge | charges again when allowed | rest until the SOC is 5 points down | keeps holding the voltage |
| Hard limit per cell | none; only the battery's own switch (3.650 V on a US5000) | Max cell voltage, 3.550 V (on by default) | none in the system; the battery's BMS |

## Who decides what

| Part | In a charge |
|---|---|
| Battery (BMS) | says to which voltage and with how much current it may be charged, reports SOC, cell voltages and temperatures; balances its cells; opens its charge switch as the last resort (a US5000 at 3.650 V per cell) |
| ARM controller (this firmware) | reads the battery's frames; decides whether to charge at all (work mode, time windows, commands from an RS485 controller) and with how much power; passes the battery's limits to the DSPs |
| DSPs (Sofar's firmware, unchanged) | regulate current and voltage inside the limits they are given; decide on their own when the battery is "full" |

What this page says about the DSPs comes from what they are sent, what they report, what was measured
on an inverter, and a disassembly of their firmware ([firmware/docs/dsp.md](../firmware/docs/dsp.md)).

## What the battery asks for, and what is done with it

| The battery says | Sofar V3.64 | Community Edition |
|---|---|---|
| Charge voltage (frame 0x351), typically 53.2 V | limited to 46.0 .. 58.9 V and given to the DSPs as the voltage to charge to | the same |
| Charge current limit (0x351) | followed; a change reaches the DSPs in steps of 10 A a second; never more than *Max Charge (A)* | the same; Soft charge and the cell limits can lower it further, nothing raises it |
| SOC (0x355) | passed to the DSPs; drives the discharge rules | the same; Soft charge uses it to end a rest |
| Lowest / highest cell voltage (0x373) | ignored | shown; used by Max / Min cell voltage and Soft charge |
| "Charge enable" flag (0x35C) | ignored (the current limit of 0 A does the work) | shown on Stack Details |
| Request for a forced charge (0x35C) | ignored (the inverter has its own low-battery rule) | shown; ends a rest of Soft charge; does not start a charge, but keeps a running low-battery charge going, up to 19 % |
| Request for a full charge (0x35C) | ignored | shown |
| Alarms and protection flags (0x359) | event list and fault LED only | the same |
| Silence (no frames) | the configured *Max Charge (A)* is used | 0 A until the battery answers again |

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

With several modules in parallel it is worse, because the battery's limit is one value for all of
them and one module's cell can be driven by the current the others still take. A US5000 master
with firmware V2.3 computes it as the smallest limit of the modules that still accept charge,
times their number: a module that asks for 0 A is left out, and the stack is charged on, that
module included. (The older firmware V1.4 of 2023 added the modules' limits up.) That is the
weakness described in
[pylontech-battery-protections.md](pylontech-battery-protections-details.md#the-major-weakness-cell-drift-with-more-than-one-battery).

### Why Sofar's firmware does not do better

**It does not know the cell voltages.** Sofar's firmware, up to V3.64 that the Community Edition is
built on, takes from a Pylontech battery its charge voltage, its two current limits, its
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
The Community Edition sends the frame, shows the cell voltages, and with Soft
charge uses them for what they were made for.

## When Sofar's firmware calls the battery full

- **The controller has no rule that stops a normal charge at 100 %.** The only place where it
  compares the SOC with 100 % is the scheduled full charge of ZCS-branded units
  ([details](pylontech-battery-protections-details.md#charging-the-battery-from-the-grid)).
- **The DSPs decide.** They report "charging refused" as a bit of their status (bit 6 of register
  0x22B). The controller only passes it on: a Passive-mode charge command is then answered *busy*
  with the reason "battery full" (0x04).
- **Their rule, read from the DSP firmware (V3.60, disassembled; not tested on an inverter; details
  for developers in [firmware/docs/dsp.md](../firmware/docs/dsp.md)):**
  charging is refused when, for about 5 seconds, the battery voltage they
  measure is at or above the battery's *over-voltage protection* parameter (they limit it to
  50.0 .. 59.2 V), **or the SOC is 100**, or the charge current limit is 0 A while they are
  charging. The SOC is the one the controller sends them, which for a Pylontech battery is the
  battery's own. The refusal ends when, for about half a second, the voltage is 1.5 V under that
  parameter **and the SOC is below 96** and the charge current limit is above 0 A.
  So after 100 % the inverter does not charge again until the battery reports 95 % or less. In
  the measurements the bit came within 10 seconds after the condition.
- They do not look at the battery's charge voltage (0x351) for this, and not at cell voltages,
  which they never get.

## What else the Community Edition does to a charge

| Function | What it does to a charge |
|---|---|
| Max cell voltage ([Cell Volt Protection](pylontech-battery-protections-details.md#what-the-community-edition-does-about-it); on by default) | highest cell at 3.550 V: charge limit 0 A, for at least 30 minutes and until the cell is 0.100 V lower |
| Silent battery | no frames from the battery: 0 A in both directions |
| Pause Battery Current | 0 A in both directions until switched off |

All three act on the same value: the charge current limit that goes to the DSPs with every
third exchange, about every 3 seconds (sooner when one of them begins). They can only lower it. Soft charge uses the same value.

## Soft charge: the top of a charge by the highest cell

*Community Extras -> Pylontech Batteries -> Soft Charge* (behind the password). On by default. Only for battery type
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
- **Up.** At least 45 mV under the reduce voltage for 10 minutes, and at their end not more than
  2 mV above the lowest value of those 10 minutes: one level up. The second half matters: after a
  step down a cell first sags and then climbs back by itself (measured: 6 to 8 minutes), and that
  must not bring more current. A cell that rose gets another 10 minutes.
- **Never up from 20 A.** The step from 20 A to the battery's own limit is not taken: on a stack
  that is the full current of the inverter, and it was measured what it does near the top (see
  [the third run](#what-was-measured)). The battery's own limit comes back only by the next rule.
- **The top is left.** 120 mV or more under the reduce voltage for 5 minutes (a load has taken over):
  everything starts from the beginning.

Levels only change a current. The inverter stays in its charging state all the time.

### What ends the charge

The first of these starts the rest. The Stack Details page ("Ended by") and register 0x1280
say which. The first column is the name used in this document and in the Soft charge log.

| Name | On the screen | Condition | Meaning |
|---|---|---|---|
| balanced | all cells full | a minute at the smallest level and the *lowest* cell is at 3.450 V or more | every cell is at the top: nothing left to do |
| cell full | one cell full | the highest cell is 20 mV over the reduce voltage after 15 s at the smallest level | one cell is full and still rising at 0.3 A |
| 2 hours | 2 hour limit | 2 hours since the smallest level was first reached | enough time at the top for one day |
| battery | battery (BMS) | the battery sets its limit to 0 A | the BMS calls it full |
| inverter | inverter | the DSPs refuse to charge | Sofar's own "full" |
| max cell | Max cell volt. | Max cell voltage tripped | the hard limit was faster |

"battery" and "inverter" count only while the highest cell is within 70 mV of the reduce voltage. A
battery that forbids charging because it is cold, far from full, does not start a rest; charging
comes back with its limit.

### The rest

- The charge limit is 0 A. Discharging works as always.
- It ends when the SOC is **5 points below the highest SOC seen during the rest**. Points, not a
  level: a battery with a weak cell may be full at a SOC of 55 %, and then charges again at 50 %.
  If the BMS corrects itself to 100 % during the rest, charging starts again at 95 %.
- It also ends when the battery asks for a forced charge, and when Soft charge is switched off.
- Without the battery's SOC for 10 minutes (no CAN frames from it) it ends too, as nothing else could
  end it. Soft charge then stands aside, and the battery's own limits apply.
- After 24 hours in standby, Sofar's firmware charges about 200 W for 5 minutes (at 94 % SOC or below;
  above that it discharges 200 W, which a rest never held back). The rest lets that charge run and goes
  on after it: held at 0 A, that charge could not end, and discharging and Passive mode would stay blocked. The screens still show the
  rest's 0 A.
- It survives a restart of the controller (Sofar's firmware restarts it once a night) and a power
  cycle.
- Going to rest is the one moment of a charge at which the inverter may go to standby, which
  switches a relay. Measured: 6 to 9 seconds after the limit goes to 0 A.

In everyday use the evening's consumption ends the rest. A battery that is not used rests for
about a day per 5 points (the inverter's own standby draw is about 0.1 A).

### A real charge: one night on a stack of 7 modules

An ME3000SP with seven modules in parallel (two US5000, one of them the master, one US3000, four US2000), one of
them older, charged from the grid in Timing mode
with 49 A during the night of 5 to 6 December 2026. The firmware was the source of CE 1.5, built with
the [Soft charge log](#logging-a-charge-build-option); every setting of Soft charge at its default.

![Cell voltages and battery current during the last 10 % of the charge](img/soft-charge/overnight-7-modules.svg)

| Time | | Highest / lowest cell |
|---|---|---|
| 23:19 | the log begins: SOC 53 %, 49 A; the battery allows 175 A | 3.346 / 3.328 V, 18 mV apart |
| 03:03 .. 03:08 | SOC 89 .. 92 %: the battery lowers its limit to 140, 104 and 70 A (the last at a highest cell of 3.450 V). Nothing changes: 49 A are less than each of them. (The steps fit [the master's rule](#what-stands-behind-it-the-batterys-own-limits), the smallest module limit times 7, with each module limiting itself to 20 % of its own capacity above 89 % SOC as the modules pass that mark one after another: 140 = 7 × 20 A (US5000, 100 Ah), 104 ≈ 7 × 14.8 A (US3000, 74 Ah), 70 = 7 × 10 A (US2000, 50 Ah). The rule is read from the US5000's firmware; that the US3000 and US2000 follow it too is inferred from these numbers.) | 3.450 / 3.401 V |
| 03:14 | SOC 97 %: the highest cell is at *Reduce current at*. Soft charge 20 A (the battery's own limit goes to 35 A in the same second) | 3.522 / 3.434 V, 88 mV apart |
| 03:24 | the cell is back at 3.520 V: 10 A | 3.520 / 3.460 V, 60 mV apart |
| 03:31 | and again: 5 A | 3.521 / 3.480 V, 41 mV apart |
| 03:38 | SOC 100 %: the DSPs stop charging, the inverter goes to standby, rest "inverter" | 3.510 / 3.472 V, 38 mV apart |
| 03:40 | the controller's nightly restart; the rest goes on | |
| 06:00 | a Timing-mode discharge begins, under the rest | 3.403 / 3.368 V |
| 06:48 | SOC 95 %: the rest is over | 3.307 / 3.285 V, 22 mV apart |

- **The highest cell of the whole night was 3.522 V**, 2 mV over the voltage that was aimed at and
  28 mV under the hard limit. Without Soft charge the battery's own limit would have been the only
  brake: 35 A at that moment, 30 A from 03:17, and under 20 A only at 03:25.
- **Each step did what it should.** After a step the cell sagged (by 50, 19 and 13 mV) and climbed
  back to 3.520 V in 9, 8 and 6 minutes, and the next step followed. The currents by the battery's
  reading were 18.5, 8.7 and 3.8 A for the levels 20, 10 and 5 A. No step up, no return to full
  current.
- **The cells came together**: from 88 mV apart at the first step to 38 mV at the end, in 24
  minutes. The lowest cell was at 3.472 V by then, so every cell was full; the smallest level
  (0.3 A) was not needed, because the SOC reached 100 % at the 5 A level and Sofar's own "full"
  ended the charge.
- **One change to standby**, at the end. The rest held through the nightly restart and through 48
  minutes of discharging, until the SOC was 5 points down.

The full log, as the inverter wrote it to its SD card (serial number removed):
[5 December](logs/soft-charge-7-modules_Ev_26-12-05.csv),
[6 December](logs/soft-charge-7-modules_Ev_26-12-06.csv). Its columns and the tool that reads it are
described under [Logging a charge](#logging-a-charge-build-option); the picture is drawn from it by
`firmware/tools/softplot.py`. The log has no lines between 00:00 and 02:33: the controller ran on
(its uptime counter shows that), the lines did not get to the card. Why is not known yet.

### Settings

| Setting | Default | Range | |
|---|---|---|---|
| Soft charge | on | | on for every inverter without a stored choice (a first installation, or the switch was never used); a stored OFF stays OFF |
| Reduce current at | 3.520 V | 3.450 .. 3.540 V | the voltage of the highest cell at which the current is lowered; Balancing ends 20 mV above it ("cell full", 3.540 V). While Cell Volt Protection is on it is kept 30 mV under *Max cell voltage*, but never under 3.450 V (with *Max cell voltage* under 3.480 V that limit ends the charge first); the page shows the value in use |
| Recharge after | 5 % | 2 .. 20 | SOC points the battery has to drop before it is charged again. After a charge that reached 100 % the DSPs do not charge above 95 % anyway (see [When Sofar's firmware calls the battery full](#when-sofars-firmware-calls-the-battery-full)), so less than 5 only has an effect when the charge ended below 100 % |

The other numbers are fixed: 45 mV / 10 minutes / 2 mV, 120 mV / 5 minutes, 20 mV, 3.450 V, 2 hours.

### What you see

- **Stack Details, page 4**, written for somebody who has not read this document:

  ```
  Stack Details       4 of 4        Stack Details       4 of 4
  Soft charge is ON                 Soft charge is ON
  Charge mode       Reducing        Charge mode  Full, resting
  Soft charge limit  10.00 A        Soft charge limit   0.00 A
  Battery allows      35.0 A        Battery allows      40.0 A
  Highest cell       3.512 V        Highest cell       3.422 V
  Reduce current at  3.520 V        Lowest cell        3.391 V
  Lowest cell        3.401 V        Ended by     one cell full
  Balancing    12 of 120 min        Recharge at SOC       95 %
  ```

  | Charge mode | Phase |
  |---|---|
  | off | Soft charge is switched off (the second line says so too) |
  | Full current | Bulk; *Soft charge limit* is "none" |
  | Reducing | Taper |
  | Balancing | Balancing; the last line counts its minutes, of the 120 it may last |
  | Full, resting | Rest; the last two lines say what ended the charge and at which SOC it is charged again |
  | Discharging | the battery gives more than 0.5 A, in any phase but the rest |
  | Not charging | the inverter is not charging (Waiting after a start, Standby, a check), in any phase but the rest |

  "Discharging" and "Not charging" replace the phase only on the screen: the phase is where the next charge goes
  on, so a short discharge (a cloud, a Timing window) does not send the current back to full near
  the top. Balancing still ends by its own rules: back to Bulk when the highest cell has been
  120 mV under *Reduce current at* for 5 minutes, or a rest after 2 hours.
- **Soft Charge** page, last lines: "Now: full current", "Now: reducing, 10 A", "Now: balancing,
  12 min", "Now: ended, one cell full" with "Recharge at SOC 95 %".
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
- Without cell voltages for 30 seconds it stands aside until they are back. A rest goes on; it ends
  after 10 minutes without the battery's SOC ([The rest](#the-rest)).

### What stands behind it: the battery's own limits

Soft charge and *Max cell voltage* work inside the limits the battery sets itself. Read from
Pylontech's firmware for the US5000 (V2.3; not measured; a US2000C, measured, steps at
[slightly different voltages](#a-charge-with-sofars-firmware)), every module does this on its own:

| Highest cell of the module | The module |
|---|---|
| 3.450 / 3.480 / 3.500 V | asks for at most 20 / 10 / 5 % of its capacity, 20 / 10 / 5 A on a US5000 (and at most 20 % above 89 % SOC) |
| 3.520 V | *Soft charge begins to lower the current* |
| 3.550 V | asks for 0 A, until the cell is back at 3.450 V; *Max cell voltage stops the charge* |
| 3.650 V | **opens its charge switch**, within one check (every 2 s) |
| 4.200 V | marks the switch as failed: 0 A for the whole stack |

Everything up to 3.550 V is a request: the inverter has to follow it, and Sofar's firmware follows
only the stack's one limit, never a single cell. The first thing the battery does by itself is the
switch at 3.650 V, which is the top of the range a lithium iron phosphate cell is specified for. It
is the last resort, not the end of a charge. And it does not last: the switch closes again when the
cell is down to 3.380 V or as soon as the module discharges with more than 1 A, so an inverter that
ignores the limits can bring the cell back to 3.650 V again and again.

That is why Soft charge aims at 3.520 V and *Max cell voltage* stops at 3.550 V: both act on the
battery's own request levels, 100 mV and more below the point where the battery has to step in.
More on the switch and on stacks:
[pylontech-battery-protections-details.md](pylontech-battery-protections-details.md#the-batterys-own-protection).

### Why these numbers

| Number | Reason |
|---|---|
| Reduce current at 3.520 V | the battery's own last step is at this voltage, and Victron aims at 3.52 V; above it a full cell gains voltage quickly for almost no charge |
| Levels 20, 10, 5 A | halving steps; with one module the battery's own steps (10 A, 5 A) do the same, with a stack the levels are per stack and act long before the battery's sum does |
| Smallest level about 0.3 A | measured: every limit from 0.2 A to 2 A makes the DSPs deliver 0.3 A, about 15 W; below that they go to standby. The balancer of a US2000C takes about 0.13 A from a cell (two 51 ohm resistors; from a teardown, not from Pylontech), so 0.3 A is the first current at which it counts |
| No step up from 20 A | measured on 7 modules: 49 A in place of 18 A lifted the highest cell by 85 mV in 75 seconds, at 92 % SOC |
| 15 s between steps | measured: a new limit takes 4 to 8 seconds to show in the current |
| 20 mV over the reduce voltage | measured peak 8 mV over the reduce voltage after a step from 10 A; 20 mV leaves 10 mV to the default hard limit |
| 3.450 V for "balanced" | at a third of an ampere a cell at 3.45 V is on the steep end of its curve: it is full |
| 2 hours | the time Victron's own lithium batteries are held at absorption "for cell balancing" |
| Rest by 5 SOC points | restarting at once would hold the battery at the top all day; a SOC level cannot be used because the BMS's "full" is not always 100 % |

### What is not settled

- **Stacks.** Measured: one US2000C with a weak cell, and two nights on a stack of 7 modules with
  one older module. The rules adapt by the cell voltage, not by capacity, but the levels are
  amperes for the whole stack: 20 A is a quarter of a module's rating for one module and a
  fiftieth for seven. With 7 modules the last 3 % of the charge took 24 minutes
  ([above](#a-real-charge-one-night-on-a-stack-of-7-modules)); a stack on a short charging window
  may want a level between 20 A and the battery's own.
- **A charge that the BMS ends at 100 %.** On the stack the SOC reached 100 % at the 5 A level in
  both nights and Sofar's firmware stopped the charge there (rest "inverter"). The smallest level
  was not reached; the lowest cell was at 3.474 V and 3.472 V by then, so nothing was missed. Whether that holds for
  a stack that is further out of balance is open.
- **The balancer's threshold** is not known for sure (reports say above 3.36 V with 30 mV between
  cells, or from 3.45 V). In both measured runs the highest cell kept rising during Balancing at
  0.3 A, and the spread between the cells grew.
- **How long Balancing is worth it** for a battery that is far out of balance. At 0.13 A the balancer
  moves 1 % of a module in about 4 hours; a daily Balancing of up to 2 hours gets there in small
  steps. A module with a failing cell will not be repaired by it.
- **Between 5 A and 0.3 A** there is no level. Limits of 2 A and 1 A both give 0.3 A. The cause is in
  the DSP firmware: it does not let its charge current set-point fall below a floor
  ([firmware/docs/dsp.md](../firmware/docs/dsp.md)). Whether a limit of 3 A or 4 A is followed has
  not been measured.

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

A third run, one night on another ME3000SP with a stack of 7 modules, one of them older, with an
earlier version of the rule "up" (Timing-mode charge from the grid, 49 A, logged every 5 seconds with the [Soft charge log](#logging-a-charge-build-option)):

| Time | | Highest / lowest cell |
|---|---|---|
| 23:00 | bulk, 49 A; the battery allowed 175 A, and 70 A from a highest cell of 3.449 V | |
| 04:18 | SOC 92 %: the cell at the reduce voltage, the battery's limit 35 A, Soft charge 20 A | 3.521 / 3.396 V, 125 mV apart |
| 04:25 | at 18 A the cell had sagged and stayed there | 3.438 / 3.378 V |
| 04:29 | the rule "up" of that version: back to the battery's own limit, 49 A for 75 seconds | 3.442 -> 3.527 V |
| 04:30 | 20 A again | |
| 04:42 | 10 A | 3.520 / 3.423 V |
| 05:04 | 5 A | 3.522 / 3.479 V |
| 05:06 | SOC 100 %: the DSPs stop charging, rest "inverter" | 3.512 / 3.474 V, 38 mV apart |
| 05:08 | the controller's nightly restart; the rest goes on | |
| 06:00 | a Timing-mode discharge, under the rest | |
| 07:38 | SOC 95 %: the rest is over | 3.324 / 3.315 V, 9 mV apart |

The 47 minutes of taper brought the cells from 125 mV apart to 38 mV. The step at 04:29 was a
fault of the rule, and the reason for its two changes: its reference was the first reading of the
10 minutes, taken while the cell was still sagging, so "not higher than at the start" was always
true; and one level up from 20 A is the full current. Every level held its current: 18.5 A, 8.7 A
and 3.8 A by the battery's reading for 20, 10 and 5 A.

A fourth run, the next night on the same stack with the rules as released in CE 1.5, is
[described above with its picture and the full log](#a-real-charge-one-night-on-a-stack-of-7-modules):
no step up, highest cell 3.522 V, 24 minutes from the first step to 100 %.

Also measured: with a limit of 10 A the DSPs deliver 10.0 A; with 5 A between 3.8 and 5.0 A; the
DSPs' own current reading is about 0.5 A off near zero, the battery's is used.

## Logging a charge (build option)

For looking at a charge afterwards, the firmware can be built with a log of Soft charge. It is a
developer's option: not in a normal build, not in the released firmware, and `prepare_release`
never uses it.

```
cd firmware
t.cmd gccbuild --opt Og --link --define CE_SOFT_LOG
```

The image goes to the same place as a normal build (`gcc/build/Og/islands/ARM.bin`, `.hex`); build
again without `--define` afterwards. It adds about 1 KB of code and 180 bytes of RAM.

- With battery type PYLON and an SD card in the inverter, one line goes to the event log of the
  day (`/20yy/Event/Ev_yy-mm-dd.csv`) every 5 seconds, and at once when the phase, the level or
  the reason of a rest changes. Also while Soft charge is switched off (to compare), and whatever
  the setting *SD Card Event Log* says. Nothing in the first minute after a start.
- About 3 MB a day. Nothing stops it when the card is full.
- It only reads: what goes to the DSPs is the same as without it.
- The home screen says **DBG** between the date and the time, as with every build option, so the
  image is not taken for a release.

The same build logs the "today" energy counters, to see what a restart of the controller does to
them: once after every start `hh:mm:ss,EN0,` with a flag (the saved values were of today), the six
saved values and the six the DSPs came back with; then every minute `hh:mm:ss,EN,` with the DSPs' six
values and the six shown in registers 0x218 and on (0.01 kWh: discharge, charge, bought, sold,
generation, load). `softlog.py` lists the starts and every time a shown value went down.

A line is `hh:mm:ss,SC2,` and 27 values, then the 14 values the event log adds to every line:

| Values | |
|---|---|
| phase, level, limit, reason | of Soft charge: phase 0 off, 1 bulk, 2 taper, 3 balancing, 4 rest; level 0..4; limit in 0.01 A, -1 = none; reason of the rest 0..6 |
| ccl, ibms, vbms | the battery's charge limit (0.1 A), current (0.1 A) and voltage (0.01 V) |
| cmin, cmax | lowest and highest cell, mV; 0 = no fresh plausible reading (`softlog.py` leaves these out of its figures) |
| flags | byte 0 of the battery's frame 0x35C, hex (charge / discharge enable, forced charge) |
| idsp, state, alerts | battery current by the DSPs (0.01 A), inverter state, the DSPs' alert word in hex (bit 6: they refuse to charge) |
| socref, soc | the SOC reference of the rest, the SOC |
| active | the firmware's charge limit variable at that moment, 0.01 A. Between two exchanges it holds the battery's value or a step of Sofar's ramp. What the DSPs were given is *Ibcl*, the 13th of the event log's values |
| cvl, tbms, tcmin, tcmax | the battery's charge voltage (0.1 V), its temperature (0.1 C), lowest and highest cell temperature (C; 0 when the cell frame is more than 10 s old) |
| prot | bytes 0..3 of frame 0x359, hex: the battery's protections and alarms |
| chgw | the charge power the firmware asks of the DSPs, W |
| upsec, upmv | the rule "up": seconds its 10 minutes have run (-1: not running), and the lowest cell value in them |
| leftsec | the rule "the top is left": seconds its 5 minutes have run (-1: not running) |
| topmin | minutes since the smallest level was first reached |
| maxid | the name of the highest cell (frame 0x375), empty when the battery does not send it |

Reading the card on the PC:

```
t.cmd softlog E:\2026                  # or single files; --csv out.csv writes all lines as a table
```

It prints every change (phase, level, the battery's limit, the DSPs' refusal, the inverter state,
the battery's alarms), a summary of every stretch of a phase with the cell spread at its start and
end, the highest cell of the log, and a list "To look at": a return to bulk from a taper, every
step up, more current than a level allows, gaps in the log, a cell 20 mV over 3.520 V.

`firmware/tools/softlogtest.py <ARM.bin of such a build>` tests the option in the emulator.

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
| What Soft charge does | its source and 94 checks in the emulator (levels down and up, every end, the rest and what ends it, a restart, the DSPs or the battery ending the charge in each phase, missing and wrong cell data, Pause, Passive commands) |
| The battery's steps, the DSPs' smallest current, the reaction times, the relay | measured on one inverter with one US2000C |
| The run with the prototype | measured once, same hardware |
| Soft charge on a stack | two nights on a second inverter with 7 modules, the second with the rules of CE 1.5 (log in this repository) |
| The balancer's current | a teardown reported in a forum |
| What the DSPs do at 100 % | the DSP firmware V3.60, disassembled and read; not tested |
| The battery's own limits and its charge switch | Pylontech's firmware for the US5000 (V2.3), disassembled and read; not measured |
| Victron's method | Victron's published source |

## Where it is in the source

| What | Where |
|---|---|
| Soft charge: rules, storage, menu, Details page | `firmware/gcc/port/ce_menu.c`, chapter "Soft charge" (`CE_Soft_Run`, `CE_Soft_Limit`) |
| The limit to the DSPs | `CE_Prot_Clamp` in the same file, called from `firmware/src/app/ilink_exchange.c` |
| Once a second | `CE_Task09_Step` (it runs `CE_Soft_Run`), called from `firmware/src/app/task09.c` |
| The battery's limits, 10 A a second | `firmware/src/app/bms_limits.c` |
| Phases, reasons, registers | `firmware/include/me3k_enums.h` (`CE_SOFTPHASE_`, `CE_SOFTREST_`, `CE_REG_SOFT_`) |
| Tests | `firmware/tools/releasetest.py`, groups `softcharge` and `softend` |
| The log (build option `CE_SOFT_LOG`) | `CE_Soft_Log` in the same chapter; `firmware/tools/softlog.py` reads it, `softlogtest.py` tests it |
