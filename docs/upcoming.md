# Coming in the next release

What is in the source on `main` and not yet in a release. Release CE 1.6: [what is new in CE 1.6](whats-new-1.6.md),
[all changes](../CHANGELOG.md).

## Build Information: which revision of the inverter, a tidier page

*Community Extras → Build Information* now says which of the two ME3000SP revisions the inverter
is, on the line **Board**, and how its screen is set up, on the line **Screen setup**:

| Inverter | Board | Screen setup |
|---|---|---|
| older: the Wi-Fi module is inside, only a pull-out antenna is outside | `old, Wi-Fi inside` | `v1` |
| newer: a port for a Wi-Fi stick (9-pin, like an old VGA plug), another screen | `new, Wi-Fi stick` | `v1` |

It used to say "HW sub-revision v1 (old)" or "v2 (new)", which looked like the inverter's
revision but was only the screen setup: both revisions use v1. The revision comes from two pins
that also decide where the keys are wired; both inverters it was tried on showed the right one.

The values now stand right-aligned at the end of each line. When a DSP does not run the
package's version, the line says **DSP DIFFERS!** in place of *DSP versions* (it was a separate
line at the bottom, "DSP version differs!").

![Build Information: the board and the screen setup on lines of their own](img/upcoming/build_info_board.png)

(The picture is from the emulator, whose simulated screen uses the v2 setup.)
More in [hardware.md](hardware.md#two-revisions-of-the-inverter).
