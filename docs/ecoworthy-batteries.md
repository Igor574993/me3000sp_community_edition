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
| Inverter, *Settings → Battery Parameter* | Battery type **PYLON**, and *PYLON-AH* (the size of one pack) **100**. |
| Inverter, *Community Extras → Pylontech Batteries* | Leave the defaults. The menu shows "Cell Volt protections: ON" and "Soft charge: ON". |

**Voltages.** This battery has 16 cells (51.2 V); a Pylontech has 15 (48 V). You do not need to
set a charge voltage for that: with battery type PYLON the inverter takes it from the battery
(56.8 V on the battery we looked at) and passes it on about once a second. *Max Charge(V)* and
*Over(V)Protection* in the inverter's menu are replaced by the battery's values as long as
it talks. *Min Discharge(V)* (47.0 .. 52.0 V) is the one voltage the inverter keeps from its
menu; on 16 cells 47 V is close to empty, and the discharge depth (SOC) stops discharging long
before. Do not choose a lead-acid or user-defined battery type with voltages typed in by hand.
EcoWorthy's manual gives 58.4 V as the highest charge voltage and 40 V as the discharge cut-off;
the battery keeps well inside that by itself.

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

### Balancing only happens while charging

The battery evens out its cells (balancing) only while more than about 0.7 A flows into it, and
only when a cell is well above the others (in practice near the top of a charge). Soft charge
makes the end of a charge last longer, which gives the battery time to balance.

The balancing happens during the 20, 10 and 5 A steps. In Soft charge's last step the inverter
shows *Balancing*, but the current (about 0.3 A) is too small for this battery: it does not
balance then. A full charge now and then is still good for it.

### After a full charge, charging pauses

After a full charge nothing is charged for a while, even with spare solar power. With Soft charge
on, the inverter lets the battery rest until its SOC is 5 points lower (the screen shows "Full,
resting"). If the battery ended the charge by its own protection, it refuses charge by itself
until its SOC is below 96 %. Neither is a fault.

### A single battery may go to sleep

If **one** battery sees almost no current (less than about 0.5 A, roughly 25 W) for **24 hours**,
it switches itself off to save energy. The inverter then reports a lost battery connection, and
the battery stays off until you **press and hold its button for a few seconds**. The inverter
cannot wake it.

This is read from the battery's firmware and not yet confirmed on a real battery; older battery
firmware may not do it. In daily use it should not happen: some current flows every day. It can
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
again above 14 %. Normally the inverter's own discharge-depth setting stops well before that. The
inverter does not act on the battery's request to be recharged.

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
