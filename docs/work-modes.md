# Work modes: what the inverter does with your battery

The **work mode** decides when the ME3000SP charges the battery, when it discharges it, and when it
leaves it alone. This page explains every work mode in plain words, says when each one is a good
choice, and gives simple examples. Most homes only ever need **Auto**.

**SOC** (state of charge) on this page means how full the battery is, in percent.

The modes are Sofar's, described in Sofar's user manual. This page adds what the manual leaves out,
and what the Community Edition changes or adds. Those parts are marked **Community Edition**.

## Which mode should I use?

| Your situation | Use | Why |
|---|---|---|
| Solar panels, one electricity price all day | [Auto](#auto) | Stores your spare solar power, uses it when the sun is not enough. Nothing to set. |
| Cheap electricity at night, and you want a full battery in winter mornings | [Time-of-use](#time-of-use) | Tops the battery up at the cheap rate, behaves like Auto the rest of the time. |
| You want fixed times: charge at night, discharge in the evening at a set power | [Timing](#timing) | Does exactly what the clock says, at the power you set; Auto in the windows you choose. |
| Charge or discharge once, right now, for a while | [Run Once](#run-once) (Community Edition) | Starts at once, ends by itself, then goes back to your normal mode. |
| Home Assistant or another system controls the battery | [Passive](#passive) | The other system decides, over the RS485 cable. |
| Small loads from the grid, battery only for big ones | [Peak Shaving](#peak-shaving) | Keeps the battery for power peaks, for example a kettle or an oven. Needs solar power to recharge. |

Not sure? Choose **Auto**.

## How to choose a mode

On the inverter, press **Back** to reach the main menu, then *Enter Setting → Work Mode Set*. In the
Community Edition it is the **second line** of *Enter Setting*, right after *Battery Parameter*. Move
to a mode with **Up** / **Down** and press **OK**. Some modes then open their own settings first.

The mode in use is shown in the main menu under *System Information*. It stays chosen after a restart or a power cut.

## Auto

**The inverter keeps your grid connection close to zero.** A clamp on your main cable (the CT)
tells the inverter how much power goes in or out of the house.

- The sun makes **more** than the house uses: the spare power charges the battery.
- The battery is full, or already charging at its maximum: the rest goes to the grid.
- The sun makes **less** than the house uses: the battery makes up the difference.
- The battery is at its lower limit, or cannot deliver enough: the rest comes from the grid.
- Within about 100 W of balance, the battery waits (standby).

**Example.** At noon your panels make 3 kW and the house uses 1 kW: 2 kW go into the battery. In the
evening the house uses 600 W and there is no sun: the battery delivers 600 W, and your meter hardly
moves.

**Good for:** almost everyone with solar panels. It needs no settings beyond the battery's.

**Keep in mind:** Auto never charges from the grid on purpose. In winter, with little sun, the
battery may stay low for days. [Time-of-use](#time-of-use) fixes that with cheap night power.

## Time-of-use

**Auto, plus charging from the grid at the times you choose.** Up to **4 rules** (0 to 3). Each rule
has:

| Setting | Meaning | Example |
|---|---|---|
| Enabled | the rule is used | Enabled |
| From, To | the time of day the rule applies | 00:30 to 04:30 |
| SOC | charge until the battery is this full | 80 % |
| Charge | the charge power, in watts (up to 3000 W) | 2000 W |
| Effective date | the days of the year the rule applies | Oct. 1 to Mar. 31 |
| Weekday select | the days of the week the rule applies | Mon. to Sun. |

Inside a rule's time:

- the battery is **below** the SOC you set: it charges at about the set power, from the grid if the
  sun is not enough, and does not discharge;
- the battery has **reached** that SOC: it is held there. It does not discharge, but spare solar power
  can still charge it. The home screen says "Time-of-use rule: hold" (Community Edition).

Outside every rule's time, date and weekdays, the inverter works exactly as in **Auto**.

At least one rule must be enabled, or the mode is not accepted. If two rules apply at the same time,
the one with the lower number counts.

**Example: a cheap night tariff.** Electricity costs half from 00:30 to 04:30. One rule: 00:30 to
04:30, SOC 80 %, 2000 W, October to March, every day. On winter nights the battery is filled to 80 %
with cheap power and covers the expensive morning. In summer the rule is not used, and the sun fills
the battery as in Auto.

**Example: weekends at home.** Your family is out on weekdays and home all weekend. A rule for
Saturday and Sunday only, early in the morning, gives you a full battery for the busy days.

**Tips**

- With a LiFePO4 battery (Pylontech and most home batteries), let it reach 100 % about once a week. Its
  cells are balanced only near the top; a battery that is always stopped at 80 % drifts apart over time
  ([why](pylontech-battery-protections-details.md#the-major-weakness-cell-drift-with-more-than-one-battery)).
  In winter, a rule with 100 % for one night of the week does that; give it a lower number than the
  everyday rule, so it counts first. On the other nights 80 to 90 % leaves room for the morning sun.
- The charge power is shared with the house: at 2000 W from the grid plus a 1500 W house, your
  meter shows 3500 W. Choose a lower power if your main fuse is small.
- The inverter uses its own clock. Check it under *Enter Setting → Set Time*, also after a summer or
  winter time change.

## Timing

**Fixed times and fixed powers: the battery does what the clock says.** Inside a **charge window**
the battery charges at the set power, from the grid if needed. Inside a **discharge window** it
discharges at the set power, whatever the house uses: anything the house does not need goes to the
grid. Inside an **Auto window** it works as in [Auto](#auto): it stores spare solar power and supplies
the house. It stops at the *Discharge Depth*.

**Outside the windows, the battery waits** (standby): it does not store solar power and does not supply the house.
Cover that time with Auto windows if you do not want this.

Sofar's manual calls Timing a mode "for testing purposes only". The Community Edition makes it a
practical mode:

- **Three windows** instead of one charge and one discharge window, and **each one can be Charge,
  Discharge or Auto**: two charge windows (night and noon), two discharge windows, Auto for the day,
  or all three in use.
- **A window can be switched OFF.** In Sofar's firmware the only way was 0 W, which keeps the power part
  running and still takes some 60 W from the battery.
- **A clear menu:** an overview of the three windows, and one screen per window. If a window is
  refused, for example because two windows overlap, the screen says why and how to fix it.
- The home screen says why the battery waits: "Timing: outside windows", "Timing: window is OFF" or
  "Timing: power is 0 W".

| The overview | One window |
|---|---|
| ![Timing Mode: three windows](img/upcoming/timing3_overview.png) | ![Window 3](img/upcoming/timing3_window.png) |

*Work Mode Set → Timing Mode* opens the overview and **at once makes Timing the work mode**, also if you only wanted
to look: choose your usual mode again afterwards if you do not want Timing.

**Up** / **Down** choose a window, **OK** opens it. In a window, *Window* switches between OFF, Charge, Discharge and Auto;
*Start*, *End* and *Power* (up to 3000 W) are edited digit by digit; *Save* stores the window. A window that is
OFF or Auto uses no power: *Power* shows "--".

If the stored windows are not valid (a new inverter has 10:30 to 10:30 in both), the overview says "(not active)" and
Timing starts when you save a correct window.

Windows that are ON must not overlap. The end minute belongs to the window, so a window that ends at
15:00 and one that starts at 15:00 overlap: start the second at 15:01.

**Example: export at the expensive hours.** Your supplier pays well for power sent to the grid
between 16:00 and 19:00, and electricity is cheap at night:

- window 1: Charge, 01:00 to 04:59, 2500 W;
- window 2: Discharge, 16:00 to 18:59, 2500 W;
- window 3: OFF.

Before you send battery power to the grid, check that your supplier and grid operator allow it, and pay
for it.

**Example: charge at night, export at the peak, Auto the rest of the day:**

- window 1: Charge, 01:00 to 04:59, 2500 W;
- window 2: Discharge, 16:00 to 18:59, 2500 W;
- window 3: Auto, 05:00 to 15:59.

From 19:00 to 00:59 no window is set, so the battery waits. To use it in the evening as well, give that time to
window 3 instead (Auto, 19:00 to 00:59) and let the day go without a window.

**Going back to Sofar's firmware, or to a Community Edition before Auto:** they know fewer windows and types,
so set up Timing Mode again after the change. Sofar's firmware runs window 1 as a charge and window 2 as a
discharge, at their stored times and powers, whatever they were here (OFF and Auto included).

**Good for:** tariffs with set cheap and expensive hours, when you want the same plan every day.

**Keep in mind:** outside the windows the battery does nothing, also when the sun shines. If you only
want to add a night charge to Auto, [Time-of-use](#time-of-use) is the better choice.

## Run Once

*Community Edition only.* **Charge or discharge now, for a set time, then go back.** It is the last line of
*Work Mode Set*: *Run Once Mode*. Set:

| Setting | Meaning |
|---|---|
| Direction | Charge or Discharge |
| Power | 1 to 3000 W |
| Time | from 1 minute to 24 hours |
| Stop at SOC | optional, 5 to 100 %: a charge stops at or above it, a discharge at or below it. A discharge cannot be set to stop below the *Discharge Depth* |
| Then | at the end: **Back to** the work mode you had before (for example Auto), or **Standby**: the battery then stays idle until you choose a work mode again |

**Start** begins at once. The screen shows the end time, the minutes left and the battery power;
**Stop** ends the run early. The home screen shows "Run Once: 0:41 left".

![Run Once Mode](img/upcoming/run_once.png)

**Examples**

- A storm is coming: charge at 2500 W for 2 hours, stop at 100 %, then back to Auto.
- You will work on the batteries tomorrow: discharge at 1000 W, stop at 30 %, then Standby.
- You want to see how much power the battery takes: charge at 3000 W for 10 minutes. It takes what it
  allows, which may be less (see [below](#what-applies-in-every-mode)).

**Good to know**

- A restart (a power cut, or the inverter's own restart once a day) does not end a run; it goes on until its end time.
- Choosing another work mode during a run ends it.
- During a power cut the backup output (EPS) comes first: the run waits, its time goes on.

## Passive

**Another device decides.** In Passive mode the inverter takes its orders over the RS485 cable, from
Home Assistant, sofar2mqtt, a small controller of your own, or similar. On its own the inverter
does nothing: until the first order comes, the battery waits.

- When the other device **stops sending** for a while (60 seconds unless set otherwise), the inverter
  stops the battery for safety.
- **After a restart** (a power cut, the inverter's own restart once a day, an update) the inverter waits until the other
  device sends its order again.

**Good for:** smart-home systems that plan with prices, weather forecasts or several inverters.

**Community Edition:** when an order cannot be carried out, the answer says why: a cell
protection, *Pause Battery Current*, or the rest after Soft charge. The home screen shows "Passive:
standby command" when the order is to wait, and also when no order has come: before the first one,
after a restart, or when the other device has gone quiet. If it stays there, check the other device.

For whoever sets up the other device: [rs485-modbus.md](rs485-modbus.md#remote-control-functions-0x42-and-0x49).

## Peak Shaving

**The grid covers the small loads, the battery covers the peaks.** Two settings, each 100 to 2500 W:

- **Discharge Threshold:** the house takes up to this much from the grid. Only above it does the
  battery help, with the part above the threshold.
- **Charge Threshold:** spare solar power up to this much goes to the grid. Only above it does the
  battery charge, with the part above the threshold.

**Example.** Discharge Threshold 500 W. At night the fridge and standby loads take 300 W: they come
from the grid, the battery is not touched. You switch on a 2500 W kettle: the grid gives 500 W, the
battery 2000 W. The battery is kept for the moments that would otherwise draw a lot from the grid.

**How the battery is filled:** only with spare solar power above the Charge Threshold. Without enough
sun it is not charged (apart from the small charge of an almost empty battery, see below).

**Good for:** a tariff that charges for the highest power you draw, or keeping peaks off a small grid
connection. **It does not protect a fuse:** when the battery is empty, at its *EPS Discharge Depth* or held by a
protection, or a load is bigger than the inverter's 3 kW, the whole load comes from the grid again.

If the screen shows "Fail" after you set the thresholds, the power part of the inverter did not take
them; the work mode is then not changed.

This mode is carried out by the power part of the inverter. The description follows Sofar's manual;
the Community Edition does not change it.

## What applies in every mode

**Sofar's own rules**

- **[Discharge Depth](discharge-depth.md)** (*Battery Parameter*; for a Pylontech also *Low Battery Limits*): how much of the battery may be used while the grid is
  there. 80 % means: discharging stops at 20 % SOC. *Peak Shaving* does not look at it, only at the EPS depth. A separate setting, *EPS Discharge Depth*, applies
  during a power cut; the power boards never discharge below it in the other modes either (read from their firmware, not tested).
- **The battery's own limits come first.** A power you set (in Time-of-use, Timing, Run Once) is the
  most the inverter asks for; the battery can allow less.
- **Your own current limits:** *Max Charge (A)* and *Max Discharge (A)* in *Battery Parameter* cap the
  battery current in every work mode, below what the battery allows if you want. 1 A is about 50 W:
  20 A is about 1000 W. Use them to charge or discharge more gently, for example with a small battery.
  0 A stops charging or discharging completely.
- **A battery that is almost empty is charged a little from the grid**, in any mode (not while a Time-of-use rule is active). With a Pylontech
  battery: at 15 % or less or below 46.6 V, at 500 W, until 19 % or 49.6 V. The 15 % can be lowered in the Community Edition; a charge started by it then ends 4 points higher; one started by the
  voltage still ends at 19 % or 49.6 V, and the voltage must first stay low for about a minute
  ([Force charge at SOC](pylontech-battery-protections-details.md#2-low-battery-floor-with-protective-charge)).
- **After 24 hours of standby without a break**, a Pylontech battery is charged (or, above 94 %,
  discharged) at about 200 W for 5 minutes ([details](pylontech-battery-protections-details.md#charging-the-battery-from-the-grid)).
- **Backup (EPS):** if it is enabled and the grid fails, the inverter supplies the backup output
  from the battery, whatever the work mode.

**Community Edition**

- **Why it waits:** when the battery waits (standby), the home screen says why, for example
  "DOD limit: SOC 17% < 20%" or "Timing: outside windows".

  ![Standby with its reason](img/upcoming/standby_reason.png)

- **Pause Battery Current** (*Community Extras*, first line) stops the battery current in every
  work mode, for example before you switch a battery breaker.
- **Cell protections and Soft charge** for Pylontech batteries work in every mode: no cell is
  charged or discharged too far, and the top of the charge is gentle.
  [Pylontech battery protections](pylontech-battery-protections.md),
  [How a Pylontech battery is charged](pylontech-charging.md).

## More

- [Everything the Community Edition improves](improvements.md)
- [What it cannot do](limits.md)
- [RS485 Modbus](rs485-modbus.md): the work mode is register 0x1200, for those who control the
  inverter from outside.
