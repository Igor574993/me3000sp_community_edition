# EcoWorthy batteries on the ME3000SP

EcoWorthy's 48 V server-rack batteries (for example the 48V 314Ah) work with the ME3000SP and the
Community Edition. They pretend to be a Pylontech battery, so the inverter treats them as one.
Inside is a battery management system (BMS) made by Pace, used by several other brands too; what
is written here likely applies to those as well.

This page is based on a close look at EcoWorthy's battery firmware (version 2.10) and on reports
from users. Other firmware versions may behave a little differently.

## In short

- **It works**: charging, discharging, SOC, the cell voltages and the protections.
- **Leave Soft charge on** (it is on by default). This battery needs it more than a Pylontech.
- **A single battery can switch itself off** after a long quiet day. Two or more batteries cannot.
- Some screens show "--" or "No answer": the battery does not send that information.

## Setting up

| Where | Setting |
|---|---|
| Battery | CAN protocol **Pylontech** (PYLON). Use the battery's CAN port for the inverter cable. |
| Battery, several packs | The pack with **address 1** is the one that talks to the inverter: the inverter cable goes there. The other packs get addresses 2, 3, ... and are linked to it as EcoWorthy's manual shows. |
| Inverter, *Battery Parameter* | Battery type **PYLON**. |
| Inverter, *Community Extras → Pylontech Batteries* | Leave the defaults: *Cell Volt protections* on, *Soft charge* on. |

If *Community Extras → Pylontech Batteries → Stack Details* shows SOC, voltage and cell voltages,
the connection is right.

## Things to know

### Soft charge: please leave it on

A Pylontech battery lowers its charge current by itself as it gets full. **This battery does
not.** It asks for full current until a cell is nearly full, then half, and then it stops charging
hard by tripping its own over-voltage protection. That happens at the end of every full charge.

Soft charge (in the Community Edition, on by default) watches the highest cell and lowers the
current in steps before that point. The battery then reaches full gently, without the protection
tripping.

### Balancing only happens while charging

The battery evens out its cells (balancing) only while more than about 0.7 A flows into it, and
only near the top of the charge. With Soft charge on, the end of a charge lasts longer, which gives
the battery time to balance. A full charge now and then is good for it.

### After a full charge, the battery waits before charging again

Once the battery has reached 100 %, it refuses more charge until its SOC has dropped below 96 %.
This is the battery's own rule. It is not an inverter fault, even if there is spare solar power.

### A single battery can go to sleep

If **one** battery sees almost no current (less than about 0.5 A, roughly 25 W) for **24 hours**,
it switches itself off to save energy. The inverter then reports a lost battery connection, and
the battery stays off until you **press its button**. The inverter cannot wake it.

In daily use this does not happen: some current flows every day. It can happen in winter, when the
battery sits at its lowest charge and there is no sun for a whole day.

- With **two or more** batteries this sleep does not happen: the batteries talk to each other all
  the time, and that keeps them awake.
- EcoWorthy's own app or PC software may let you switch this sleep off.

### Several batteries

- The inverter sees one big battery: the SOC is the average, the capacity is the total.
- *Stack Details* shows how many packs are connected, for example "Modules 2, 628 Ah". If a pack
  loses its link to the others, the count drops at once, and the battery lowers its current limits
  to match.

### The low end

The battery stops discharging by itself when its emptiest pack falls below 10 %, and allows it again
above 14 %.

## What the screens show

| Screen | What you see | Why |
|---|---|---|
| *Stack Details*, page 1 | **SOH --** | The battery always reports 100 % here, so the number tells nothing. |
| *Stack Details*, page 1 | **Cycles (average) --** | The battery does not send its cycle count. |
| *Stack Details*, page 3 | **Master battery pN** | "pN" is how a Pace BMS identifies itself (a Pylontech sends "PN"). |
| *Per-Module Details* | **No answer**, "It looks like a Pace BMS" | The battery does not send per-pack details. The rest of the menu works. |
| Inverter's own *System Info* | **100 Ah** per pack, even for a 314 Ah pack | The inverter's own count knows only Pylontech sizes. Charging and discharging follow the limits the battery sends, so this mostly affects the number on that screen. *Stack Details* shows the real capacity. |
| Errors / warnings | no over-voltage warnings | The battery does not report over-voltage as a warning; it simply stops charging. |

## More

- [Pylontech battery protections](pylontech-battery-protections.md): Soft charge and the cell
  limits, with pictures of the screens.
- [How a Pylontech battery is charged](pylontech-charging.md): the same in more depth.
