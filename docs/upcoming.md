# Coming in the next release

What is in the source on `main` and not yet in a release. Release CE 1.5: [what is new in CE 1.5](whats-new-1.5.md),
[all changes](../CHANGELOG.md).

## Home screen: no arrows when the battery is idle

When no current flows to or from the battery, the line between the battery and the inverter is
now drawn plain, without arrows: in Standby, and while the Community Edition holds the battery (a
cell protection, *Pause Battery Current*, or the rest after a Soft charge). Sofar's firmware shows
the blinking charge arrows whenever the battery is not discharging, also when nothing flows at
all, which looked as if the battery was being charged.

![Home screen: Standby (high cell), the battery line without arrows](img/upcoming/home_battery_line.png)

As soon as current flows again, the arrows are back.

## "CE" in front of the version

Community Edition numbers (1.1 … 1.5) were taken for Sofar version numbers: "1.5" looks older
than Sofar 3.20. They are the Community Edition's own count, and every release is built from
Sofar's V3.60. The boot screen now says so: "based on Sofar V3.60" under the name, and the
version as "CE 1.6" instead of "v1.6". *Build Information* shows "Version CE 1.6". The release
titles, the README.txt in the package and the guide say it too.

![Boot screen: ME3000SP Community Edition, based on Sofar V3.60, CE and the build date](img/upcoming/boot_screen_ce.png)

Nothing else changes: the marker at the end of the image and the version register on RS485
(`0x1273`) stay as they were, and an update from any earlier Community Edition works as before.
