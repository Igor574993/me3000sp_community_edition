# Coming in the next release

What is in the source on `main` and not yet in a release. Release 1.5: [what is new in 1.5](whats-new-1.5.md),
[all changes](../CHANGELOG.md).

## Home screen: a held battery is shown as held

While the Community Edition holds the battery (a cell protection, *Pause Battery Current*, or the
rest after a Soft charge) and no current flows, the line between the battery and the inverter
shows two still bars, **--||--**, instead of arrows. Sofar's firmware shows the blinking charge
arrows whenever the battery is not discharging, also when nothing flows at all, which looked as if
the battery was being charged.

![Home screen: Standby (high cell) with the bars on the battery line](img/upcoming/home_battery_held.png)

As soon as current flows again (for example a discharge during the rest), the arrows are back.
