# Coming in the next release

What is in the source on `main` and not yet in a release. Release 1.5: [what is new in 1.5](whats-new-1.5.md),
[all changes](../CHANGELOG.md).

## Home screen: no arrows when the battery is idle

When no current flows to or from the battery, the line between the battery and the inverter is
now drawn plain, without arrows: in Standby, and while the Community Edition holds the battery (a
cell protection, *Pause Battery Current*, or the rest after a Soft charge). Sofar's firmware shows
the blinking charge arrows whenever the battery is not discharging, also when nothing flows at
all, which looked as if the battery was being charged.

![Home screen: Standby (high cell), the battery line without arrows](img/upcoming/home_battery_line.png)

As soon as current flows again, the arrows are back.
