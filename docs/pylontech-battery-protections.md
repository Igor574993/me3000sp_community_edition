# Pylontech battery protections

What the Community Edition does to keep the cells of a Pylontech battery inside their safe
voltage range, and charging inside a safe temperature range, in plain words. The voltage
protections are **on by default** and need no set-up; the temperature protection is off until you
switch it on.

The full story, with every rule, number and measurement:
[Pylontech battery protections in detail](pylontech-battery-protections-details.md) and
[How a Pylontech battery is charged](pylontech-charging.md).

## The problem

A Pylontech module is 15 cells in a row. The battery tells the inverter the voltage of its lowest
and its highest cell about once a second. **Sofar's firmware does not read them.** It looks at the
battery as a whole: one voltage, one state of charge (SOC).

That works while all cells are alike. It goes wrong when they are not, and cells drift apart
whenever a battery is not charged to 100 % for weeks, typically in winter:

- **At the top of a charge** one cell is full before the others. Its voltage shoots up while the
  battery as a whole still looks normal, and the inverter keeps charging. The battery answers with
  a **high-voltage alarm**, or its protection switches the module off.
- **At the bottom of a discharge** one cell is empty before the others, with the same result the
  other way round: a **low-voltage alarm** or a module that switches itself off. In a long power
  cut (EPS) nothing in Sofar's firmware stops this.
- **With two or more modules it is worse.** The modules speak to the inverter with one voice. One
  module can be full while the group still reports 85 % and asks for more current.

Each such event stresses the cell, and a stressed cell drifts further.

## What the Community Edition does

It reads the cell voltages and acts on them:

| | What happens | When |
|---|---|---|
| **Soft charge** | the charge current is lowered in steps (20, 10, 5 A, then about 0.3 A), so the cells reach the top slowly and the battery can balance them. Then the battery rests until its SOC has dropped 5 points | the highest cell reaches 3.520 V |
| **Max cell voltage** | charging stops | the highest cell reaches 3.550 V |
| **Min cell voltage** | discharging stops, also in backup (EPS) operation | the lowest cell reaches 3.155 V |
| **Silent battery** | no charging and no discharging until it answers again; in backup (EPS) operation the inverter's power part stops the backup output after about a minute | the battery stops sending data |

Soft charge is the gentle part: in normal use it keeps the highest cell from ever getting near the
limit. The two cell limits are the hard stops behind it. A stop holds for at least 30 minutes and
until the cell is 0.100 V back inside the limit, so the inverter does not switch on and off at the
edge.

The battery's own protection (its BMS) is still the last line of defence, but it acts late: a US5000 switches
charging off only when a cell reaches **3.65 V**. Below that it only *asks* for less current. Soft charge and *Max
cell voltage* keep the cells 100 mV and more below that point. [More](pylontech-battery-protections-details.md#the-batterys-own-protection).

## What you see on the inverter

The home screen shows the highest cell while charging ("H") and the lowest while discharging
("L"); nothing when the battery sends a reading outside 1.5 .. 5.5 V (such as all zeros while it
starts up). When something is held back, the first lines say what and why:

| Normal charge | Soft charge at work |
|---|---|
| ![Home screen while charging, highest cell 3.35 V](img/protections/home_charging.png) | ![Home screen: Soft charge has lowered the current to 10 A](img/protections/home_soft_charge.png) |
| the highest cell is at 3.35 V, far from the limit | the highest cell is near the top; the current is held at 10 A |

| Charging stopped by a high cell | Discharging stopped by a low cell |
|---|---|
| ![Home screen: Standby (high cell)](img/protections/home_high_cell.png) | ![Home screen: Disch. (low cell)](img/protections/home_low_cell.png) |
| a cell reached 3.550 V; charging comes back when it is at 3.450 V or lower and 30 minutes have passed | a cell reached 3.155 V; discharging comes back at 3.255 V or higher and after 30 minutes |

## A real night on 7 modules

A stack of seven modules (two US5000, one US3000 and four US2000), one of them older, charged from
the grid with 49 A. When the highest
cell reached 3.520 V, Soft charge lowered the current three times. The cell never went higher than
3.522 V, the difference between the highest and the lowest cell shrank from 88 mV to 38 mV in 24
minutes, and the charge ended at 100 % without any alarm.

![Cell voltages and battery current during the last 10 % of the charge](img/soft-charge/overnight-7-modules.svg)

> [!WARNING]
> **Without Soft charge this is a risky moment.** When the highest cell reached 3.52 V the stack was
> still taking 48 A, and the Pylontech BMS still allowed it: 70 A up to that second, then 35 A.
> Sofar's firmware follows the BMS and nothing else, so it would have kept charging at 35 A. A full
> cell rises fast at that point: on the same stack a night earlier, 49 A lifted the highest cell by
> 85 mV in 75 seconds. At that pace the 30 mV left to the 3.55 V limit are gone in under a minute.
>
> Soft charge takes the current down before that happens, and keeps it low long enough for the
> balancer in each module to bring the other cells up.

[The whole night, with the log](pylontech-charging.md#a-real-charge-one-night-on-a-stack-of-7-modules).

## Settings

*Main menu -> Community Extras -> Pylontech Batteries*. The first two entries show what the
battery reports (*Stack Details* for the stack, *Per-Module Details* for each module); the others
are the settings, behind the same password as Sofar's battery settings (0001).

| Pylontech Batteries | Cell Volt Protection |
|---|---|
| ![Menu Pylontech Batteries](img/protections/menu_pylontech.png) | ![Cell Volt Protection page](img/protections/protections.png) |

| Details: the cells | Details: Soft charge | After a stop |
|---|---|---|
| ![Stack Details, the cells](img/protections/details_cells.png) | ![Stack Details, Soft charge](img/protections/details_soft_charge.png) | ![Cell Volt Protection: charge blocked](img/protections/protections_blocked.png) |

*Stack Details* names the **module** that holds the
lowest / highest cell, not the cell: *module 1* is the master, the one the inverter's cable goes
to, and the others are counted from there. With a single module it is always *module 1*.
OK on page 1 opens *Module State* (how many modules have turned charging or discharging off), and OK there *Per-Module Details*, with the cells of every module.

| Setting | Default | Range |
|---|---|---|
| Cell Volt Protection | on | on / off |
| Max cell voltage | 3.550 V | 3.400 .. 3.650 V |
| Min cell voltage | 3.155 V | 2.900 .. 3.300 V |
| Cell Temp Protection | **off** | on / off |
| Min charge temp | 5 °C | 0 .. 25 °C |
| Max charge temp | 45 °C | 20 .. 50 °C |
| Soft charge | on | on / off |
| Soft charge: Reduce current at | 3.520 V | 3.450 .. 3.540 V |
| Soft charge: Recharge after | 5 % | 2 .. 20 |
| Low Battery Limits: Discharge Depth, on-grid and EPS | 80 % | 0 .. 90 % |
| Low Battery Limits: Force charge at SOC | 15 % | 5 .. 15 %, at most 95 minus the deeper depth |

The defaults are chosen for Pylontech's 15-cell modules and were tried on US2000C. If you switched a setting off in an earlier release, it
stays off after the update.

## Cell temperatures

**Cell Temp Protection** stops charging when the coldest cell is below *Min charge temp*, or
the hottest above *Max charge temp*. Charging a cold lithium battery wears it; Pylontech allows
charging from 0 °C, Victron's own batteries from 5 °C. Switch it on if the battery stands in an
unheated room, a garage or a shed.

- **Charging only.** Discharging goes on, so the house and backup (EPS) keep their power in a cold
  winter. The battery stops discharging by itself at its own limits.
- It acts after 10 readings in a row (about 10 s). Charging resumes when the temperature is 3 °C
  inside the limit (8 °C with *Min charge temp* 5 °C) and 10 minutes have passed since it was last
  beyond it; at once when you
  switch it off or change a limit. *Max charge temp* stays at least 7 °C above *Min charge temp*.
- **The battery comes first** (also with a hot cell): when it asks to be charged (a nearly empty
  battery), this protection does not hold it back, and it is charged at the small current it allows itself in the cold. After 24 hours in
  standby, Sofar's firmware charges about 200 W for 5 minutes; that runs too, in every work mode (Time-of-use: outside its rules), and
  comes again after the next 24 hours.
- A nearly empty battery (at or below *Force charge at SOC*, 15 % by default, or below 46.6 V; until it is 4 points higher, 19 % by
  default, or at 49.6 V) that is too cold to charge
  neither charges nor discharges until it warms up or asks to be charged itself: the house runs from
  the grid meanwhile.
- A reading of -40 °C or less or above 80 °C (a broken sensor) or no cell data for 10 seconds: the
  protection stands aside, and the menu says "No cell data: not active".
- On the home screen: "Charge (cold)" or "Charge (hot)" ("Standby (cold)" / "Standby (hot)" while the
  inverter waits), and below it when charging resumes.
- The ranges reach room temperature, so you can try it: set *Min charge temp* above the room
  temperature while the battery charges.
- After a restart of the controller (one comes every day) charging may run for some seconds until the
  protection holds it again.

## Good to know

- **It needs the cell voltages.** Battery type PYLON, connected by CAN, with battery firmware that
  sends them. If *Stack Details* shows cell voltages, it works. Without them the firmware
  behaves like Sofar's.
- **It does not repair a battery.** A module with a failing cell will still be the first to be
  full and the first to be empty; the protections make sure it is not pushed beyond that. A cell
  difference that stays large at the end of every charge is a reason to look at that module.
- **A full charge now and then is still good for the battery**: balancing only happens near the
  top.
- **A stop is not a fault.** "Standby (high cell)" at the end of a charge, or "Disch. (low cell)"
  on a nearly empty battery, means the protection did its work. It ends by itself.
- In backup (EPS) operation a low cell stops EPS, and EPS stays off until the grid is back.

## More

- [Pylontech battery protections in detail](pylontech-battery-protections-details.md): how Sofar's
  firmware ends a charge and a discharge, why several modules are the weak spot, every rule of the
  cell limits, what was tested.
- [How a Pylontech battery is charged](pylontech-charging.md): Soft charge in full, the
  measurements, a comparison with Victron.
