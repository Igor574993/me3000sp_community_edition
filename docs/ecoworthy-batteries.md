# EcoWorthy batteries on the ME3000SP

EcoWorthy's 48 V server-rack batteries (for example the 48V 314Ah) work with the ME3000SP and the
Community Edition. They speak the same language as a Pylontech battery, so the inverter treats
them as one.

This page is based on a close look at EcoWorthy's battery firmware (version 2.10) and on reports
from users. Other firmware versions may behave a little differently. Inside the battery is a
battery management system (BMS) made by Pace, which other brands use too; what is written here
likely applies to them as well.

## In short

- **It works**: charging, discharging, SOC, the lowest and highest cell voltage, the protections.
- **Set the battery to address 1** (also a single battery): only that pack talks to the inverter.
- **Leave Soft charge on** (it is on by default). This battery needs it more than a Pylontech.
- **A single battery may switch itself off** after a long quiet day. Two or more linked batteries
  normally do not.
- Some screens show "--" or "No answer": the battery does not send that information.

## Setting up

| Where | Setting |
|---|---|
| Battery | CAN protocol **Pylontech** (PYLON), in EcoWorthy's app or PC software if it is not set already. Use the battery's CAN port for the inverter cable. |
| Battery | Address (DIP switches) **1**, also for a single battery: only the pack with address 1 talks to the inverter, so the inverter cable goes there. |
| Battery, several packs | The other packs get addresses 2, 3, ... and are linked to pack 1 as EcoWorthy's manual shows. |
| Inverter, *Enter Setting → Battery Parameter* | Battery type **PYLON**, and *PYLON-AH* (the size of one pack) **100**. |
| Inverter, *Community Extras → Pylontech Batteries* | Leave the defaults ([why](#the-batterys-own-limits-and-the-community-editions)). The menu shows "Cell Volt Protection ON" and "Soft Charge ON". |

**Voltages.** This battery has 16 cells (51.2 V); nothing needs setting for that. With battery type PYLON the
inverter charges to the voltage the battery asks for (*Stack Details*, page 3). Only *Min Discharge(V)* comes from
the menu, and the discharge depth normally stops discharging first. Do not pick a lead-acid or user-defined battery
type: the inverter would then ignore the battery's limits.

If *Community Extras → Pylontech Batteries → Stack Details* shows SOC, voltage and cell voltages,
the connection is right. If it says "No data from the battery", check the cable, the Pylontech
protocol setting and that the pack is address 1.

## Things to know

### Soft charge: please leave it on

A Pylontech battery lowers its charge current by itself as it gets full. **This battery does
not.** It asks for full current until a cell is nearly full, then half, and then it stops
abruptly: its own over-voltage protection switches charging off. Without Soft charge that is how
a normal full charge ends.

Soft charge (in the Community Edition, on by default) watches the highest cell and lowers the
current in steps (20, 10, 5 A) before that point. The battery should then reach full gently,
without its protection tripping.

### The battery's own limits and the Community Edition's

EcoWorthy's manual for the PowerMega 314 (model ECO-LFP4831400, manual version 2.0) lists the
battery's factory protections. Next to the Community Edition's defaults:

| | Battery (manual) | Community Edition (default) |
|---|---|---|
| Highest cell, charging | protection at **3.600 V** (after 1 s); charging off until the cell is back under 3.380 V | Soft charge lowers the current from **3.520 V** and ends the charge at about 3.540 V; *Max cell voltage* stops charging at **3.550 V** whatever happens |
| Battery voltage, charging | protection at 58.4 V; charging off until the battery is back under 54.0 V | - |
| Full | above 56.0 V with less than 2 A flowing: charging stops and the SOC is set to 100 % | only Soft charge's last step (about 0.3 A) is under the battery's 2 A |
| Lowest cell, discharging | protection at **2.700 V**; discharging off until the cell is back above 2.950 V. Not released within 30 s: the battery switches itself off | *Min cell voltage* stops discharging at **3.155 V** |
| Lowest cell, at rest | below **3.150 V** for 5 minutes with no current (and no protection, no balancing): a single battery switches itself off. The inverter's cable does not count as communication | - |

- At the top, the inverter stops at least 50 mV before the battery's protection. A normal charge
  should not trip it.
- 56.0 V is 3.500 V per cell on average. With the highest cell held near 3.520 .. 3.540 V the
  battery gets there only when its cells are close together. Otherwise the SOC may stop a little
  short of 100 % and Soft charge ends the charge ("all cells full", "cell full" or "2 hours"). If
  the battery does call itself full, the screen shows "battery (BMS)" or "inverter". All of that
  is normal.
- At the bottom, the battery's rest limit (3.150 V) is only 5 mV under *Min cell voltage*. After
  *Min cell voltage* stops discharging no current flows, which is what that rule waits for; a
  cell that does not recover above 3.150 V within 5 minutes switches a single battery off.
- The battery's thresholds can be changed with EcoWorthy's PC software, and other models or
  battery firmware versions may use other values. The manual gives no warning levels (the ones
  at which the battery halves its current).

**Leave the *Pylontech Batteries* settings at their defaults.** They sit just inside this
battery's own limits. Raising *Max cell voltage* (the menu allows up to 3.650 V) lets the
battery's 3.600 V protection end the charge instead. Lowering *Min cell voltage* (down to
2.900 V) brings the battery close to its 3.150 V rest limit and its 2.700 V protection, both of
which can switch it off. On a single battery a slightly higher *Min cell voltage* is the safer
side (not tested).

### Balancing only happens while charging

The battery evens out its cells (balancing) only while more than about 0.7 A flows into it, and
only when a cell is well above the others (in practice near the top of a charge). Soft charge
makes the end of a charge last longer, which gives the battery time to balance.

The balancing happens during the 20, 10 and 5 A steps. In Soft charge's last step the inverter
shows *Balancing*, but the current (about 0.3 A) is too small for this battery: it does not
balance then. A full charge now and then is still good for it.

(EcoWorthy's manual calls the balancer active, 2 A; in firmware 2.10 it looked passive. Either way it works only
while charging, near the top, and Soft charge makes that part longer.)

### After a full charge, charging pauses

After a full charge nothing is charged for a while, even with spare solar power. With Soft charge
on, the inverter lets the battery rest until its SOC is 5 points lower (the screen shows "Full,
resting"). If the battery ended the charge by its own protection, it refuses charge by itself
until its SOC is below 96 %. Neither is a fault.

### A single battery may go to sleep

If **one** battery sees almost no current (less than about 0.5 A, roughly 25 W) for **24 hours**,
it switches itself off to save energy. The inverter then reports a lost battery connection, and
the battery stays off until you **press and hold its button for a few seconds**. The inverter
cannot wake it over the cable; whether its charge voltage can has not been tested (EcoWorthy's
manual lists a charger above 48 V as a way to wake it).

This is read from the battery's firmware. The PowerMega 314 manual confirms the 24 hours (with
no communication, no charging or discharging and no mains power); the inverter's cable does not
count as communication. A battery can also switch itself off near empty (see the limits above).
In daily use it should not happen: some current flows every day. It can
happen in winter, when the battery sits at its lowest charge and there is no sun for a whole day.

- With **two or more** batteries this sleep does not happen as long as they are linked to each
  other: they talk all the time, and that keeps them awake.
- EcoWorthy's own app or PC software may let you switch this sleep off.

### Several batteries

- The inverter sees one big battery: the SOC is the average, the capacity is the total.
- *Stack Details* shows how many packs are connected, for example "Modules 2, 628 Ah". If a pack
  loses its link to the others, the count drops within moments, and the battery lowers its
  current limits to match.

### The low end

The battery stops discharging by itself when its emptiest pack falls below 10 %, and allows it
again above 14 %. With the normal *Discharge Depth* of 80 % the inverter stops well before that. The
inverter does not start a charge because the battery asks for one.

**In *Low Battery Limits*, leave both depths (Discharge Depth and EPS) at 80 % and *Force charge at SOC* at 15 %.** Deeper settings are meant for a Pylontech. With 90 % and 5 %
this battery would wait at 5 to 10 %, where a pack can switch itself off (its lowest cell resting below 3.150 V), and after you switched it on
with its button the inverter would not charge it from the grid. In a power cut, one empty pack stops the whole stack while
the average SOC still looks fine. (Read from the battery's manual and firmware, not tested.)

## What the screens show

| Screen | What you see | Why |
|---|---|---|
| *Stack Details*, page 1 | **SOH --** | The battery always reports 100 % here, so the number tells nothing. |
| *Stack Details*, page 2 | **Cycles (average) --** | The battery does not send its cycle count. |
| *Stack Details*, page 2 | lowest / highest cell without a module number | The battery does not say which pack holds them. |
| *Stack Details*, page 3 | **Master battery pN** | "pN" is how a Pace BMS identifies itself (a Pylontech sends "PN"). |
| *Stack Details*, page 3 | **Errors** / **Warnings** never show over-voltage | The battery does not report it; it simply stops charging. |
| *Module State* (OK on *Stack Details* page 1) | counts **--**, "No module counts from the battery" | The battery does not send them (frame 0x372). |
| *Per-Module Details* (also OK on *Module State*) | **"No answer from the battery"**, then "It looks like a Pace BMS" | The battery does not send per-pack details. The rest of the menu works. |
| Inverter's own *System Information* | **50, 74 or 100 Ah** per pack (the *PYLON-AH* choice), even for a 314 Ah pack | The inverter knows only Pylontech sizes, so choose 100. Charging and discharging follow the limits the battery sends. *Stack Details* shows the real capacity. |

## More

- [Pylontech battery protections](pylontech-battery-protections.md): Soft charge and the cell
  limits, with pictures of the screens.
- [How a Pylontech battery is charged](pylontech-charging.md): the same in more depth.
