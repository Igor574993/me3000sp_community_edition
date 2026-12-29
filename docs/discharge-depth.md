# Discharge Depth: how much of your battery is used

*Discharge Depth* (DOD, "depth of discharge") decides how far your battery is emptied before the inverter stops using it. This page
explains it for a **Pylontech** battery (battery type PYLON).

> **From CE 4.3 on you can choose a Discharge Depth of up to 90 %**; Sofar's own menu ends at 80 %.
> [How to go deeper than 80 %](#how-to-go-deeper-than-80-)

## In one picture

![Battery levels with a Discharge Depth of 80 % and of 90 %](img/discharge-depth/battery-levels.svg)

A Discharge Depth of **80 %** means: 80 % of the battery is used, **20 % stays in it**. The number to subtract from 100 is the
charge level (SOC, shown on the home screen) at which the battery stops.

| Discharge Depth | The battery stops at | From a 10 kWh battery you can use about |
|---|---|---|
| 70 % | 30 % | 7 kWh |
| **80 % (normal)** | **20 %** | **8 kWh** |
| 85 % | 15 % | 8.5 kWh |
| 90 % | 10 % | 9 kWh |

When the battery has stopped, your house runs from the grid (and your solar panels) until the battery is charged again.

## Which value should I choose?

- **80 % is right for most people.** It is Sofar's normal maximum. If you are happy with it, change nothing.
- **Less than 80 % on-grid** if you count on the battery in a power cut. With two equal numbers, such as the normal 80 % and 80 %,
  **nothing is left for a power cut** once the battery has stopped for the day. Leave the EPS number at 80 %
  ([why](#two-numbers-on-grid-and-eps)).
- **More than 80 %** if you want the last bit of capacity. First check in the data sheet or the warranty of your battery which depth
  it is rated for: the battery does not tell the inverter. A deeper discharge wears the battery more, and less is left for a power
  cut. Read [Before you go deeper](#before-you-go-deeper) too.

## Two numbers: on-grid and EPS

| Number | What it is for |
|---|---|
| **on-grid** | normal days, while the grid is there (not in the work mode *Peak Shaving*, see below) |
| **EPS (off-grid)** | a power cut, when the battery runs your backup sockets |

The EPS number can be the same or larger, never smaller. Example: on-grid 70 % and EPS 80 % keeps 30 % for a power cut on normal days,
and 10 of those 30 % can then be used in the power cut.

| On-grid / EPS | On normal days it stops at | Left for a power cut after that |
|---|---|---|
| 80 % / 80 % (normal) | 20 % | nothing |
| 70 % / 80 % | 30 % | 30 % down to 20 % |
| 90 % / 90 % | 10 % | nothing |
| 80 % / 90 % | 20 % | 20 % down to 10 % |

The rows with 90 % also need *Force charge at SOC* at 5 %; the screen sets it for you ([how](#how-to-change-it)).

After the battery has stopped at the EPS number, backup power is available again when it has been charged about 3 points.

**To go deeper than 80 % on normal days, set both.** The inverter's power boards stop at the EPS number on normal days too.

**Peak Shaving looks at the EPS number only.** If you use that work mode, the on-grid number keeps nothing in the battery: set the EPS
number to the depth you want.

(How the power boards behave is read from their software, not tested.)

## How to change it

For a Pylontech battery everything is on one screen: *Community Extras* -> *Pylontech Batteries* -> *Low Battery Limits* (password,
normally 0001).

![Low Battery Limits](img/upcoming/low_battery.png)

| Line | What it means |
|---|---|
| Discharge Depth | how much of the battery is used on normal days |
| EPS (power cut) depth | the same for a power cut; never less than the line above |
| Force charge at SOC | the safety net: at this level the battery is charged a little from the grid |

1. Pick a line with Up / Down. Below the lines the screen explains the picked one, for example "Stops at SOC 20%", and shows its default.
2. Press OK. Now only the number is marked; change it with Up / Down.
3. Press OK to save it, or Back to leave it as it was. No other *Save* is needed.

The numbers look after each other: if EPS was the same as the Discharge Depth, it goes with it, and *Force charge at SOC* goes down when a
depth is above 80 %, and up again. You can still choose a lower *Force charge at SOC* yourself.

The numbers that move are saved together. If "Not saved", "NOT saved" or "not confirmed" appears, read what was saved and press OK: the number is marked
again. OK tries again (above 80 % the question may come again), Back shows what is stored, or says
that the power boards do not answer; then try again later.

**Another battery type,** or the way in Sofar's own menu: *Enter Setting* -> *Battery Parameter* -> choose your battery type -> *Discharge
Depth*, then ***Save***, the last line. Careful: choosing the type there sets the other battery values, such as the current limits, back
to normal (the screen says "Default values are loaded."), and *Save* stores that. With the password 0001 the menu does not show them. If somebody set them for you: with a
Pylontech use *Low Battery Limits*, which leaves them alone; with another battery ask your installer first.

## Before you go deeper

- **90 % needs a battery in good condition.** The weakest cell decides how far you get. Near the end its voltage drops quickly, and in an
  old or worn battery, or one whose cells have drifted apart, one cell can be empty while the others still have charge. The Community
  Edition's [*Cell Volt Protection*](pylontech-battery-protections.md#what-the-community-edition-does) then stops the discharge (normally at 3.155 V), and the home screen shows "Disch. (low cell)". So you
  may never see 10 %. That is the protection doing its job, not a fault: choose a smaller depth instead of lowering the cell limit.
  In a power cut such a stop switches the backup power off until the grid is back.
- **Check the depth your battery is rated for.** The battery does not tell the inverter.
- **Only for a Pylontech.** Leave an **EcoWorthy** or another 16-cell battery at 80 % and 15 %: it stops below 10 % by itself, can switch
  itself off when it is nearly empty, and may then need its button before it can be charged again.
- **Do not leave the inverter switched off for long** with a nearly empty battery, and do not let the battery get cold: below about 0 °C
  it cannot be charged.
- **Keep *Cell Volt Protection* on.** It stops the discharge when a single cell is low, even if the charge level looks fine.

## How to go deeper than 80 %

The inverter has a safety net: when the battery is nearly empty, it is charged a little from the grid (with 500 W;
not in a power cut, and not while a Time-of-use rule is active). Normally that starts at 15 %. To use the battery down to 10 %, this
safety net has to be lower, or the battery never gets there. *Low Battery Limits* does that for you:

| Discharge Depth (the deeper of the two) | Force charge at SOC | Charging stops at |
|---|---|---|
| up to 80 % (normal) | 15 % | 19 % |
| 85 % | 10 % | 14 % |
| 90 % | 5 % | 9 % |

![90 %](img/upcoming/low_battery_deep.png)

Before it saves a depth above 80 % that is deeper than before, the inverter asks. OK saves, Back returns to the number:

![Go deeper than normal?](img/upcoming/low_battery_ask.png)

The charge also ends when the battery voltage rises above 49.6 V, and it goes on up to 19 % when the battery itself asks for it.

## How to go back

On the same screen, set the Discharge Depth back to 80 %. If EPS keeps its own number, set that to 80 % too. *Force charge at SOC* then goes
back to 15 % by itself, unless you had chosen a lower one. The screen shows the default of each line.

**Do this before you install Sofar's firmware or an older Community Edition.** They always charge at 15 %. With a depth of 90 % the
battery would go up and down between 15 and 19 % and waste energy from the grid. (This Community Edition does not let that happen,
except in the work mode *Peak Shaving*: whatever is stored, it stops at the depth that goes with *Force charge at SOC*.)

## Questions

**I set 90 %, but it still shows 80 %.**
In *Battery Parameter* the number is stored only by *Save*, the last line. *Low Battery Limits* needs no *Save*.

**I cannot choose more than 80 % in *Battery Parameter*.**
Use *Low Battery Limits* ([see above](#how-to-change-it)): it lowers *Force charge at SOC* with it.

**The screen says "Stored 90%: save to lower".**
Somebody, or another firmware, stored a depth that is too deep for *Force charge at SOC*. The screen shows the depths that fit. On normal
days the inverter already stops there, but in a power cut and in *Peak Shaving* it goes as deep as stored until you save. Press OK twice
to save the numbers shown. If you want to keep the deeper one, raise the depth to it before the second OK.

**The battery stops before it reaches the level I set.**
Other limits may come first: a weak cell (*Cell Volt Protection*, [more likely in an old battery](#before-you-go-deeper)), a low battery voltage under a high load, or the battery itself. A
Pylontech US5000 stops below 6 % by itself, an EcoWorthy below 10 %. Do not lower the cell voltage limit to get further.

**The battery charges from the grid although I did not ask for it.**
If it is nearly empty, that is the safety net. It also starts when the battery voltage is below 46.6 V (with *Force charge at SOC* below
15 %: when it stays below for about a minute), and then goes on until 19 % or 49.6 V, whichever comes first. With a deep setting and a
high load this can happen again and again, and each time it takes energy from the grid. A charging time or a work mode that you set can charge from the grid as well.

**The battery stopped at 20 % and does not start again at 21 %.**
That is normal: it usually starts again a few points higher, so that it does not switch on and off all the time.

**Does a deeper setting help in a power cut?**
A larger EPS number lets the battery run longer in the power cut. A deeper on-grid number does the opposite: less is left when the power
cut begins.

## More

- [Pylontech battery protections](pylontech-battery-protections.md): what protects the cells
- [The work modes](work-modes.md)
- All rules and numbers: [protections in detail](pylontech-battery-protections-details.md#2-low-battery-floor-with-protective-charge)
