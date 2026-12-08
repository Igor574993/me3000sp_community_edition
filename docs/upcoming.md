# Coming in the next release

What is in the source on `main` and not yet in a release. Release CE 1.6: [what is new in CE 1.6](whats-new-1.6.md),
[all changes](../CHANGELOG.md).

## Pylontech Details: the module with the lowest and highest cell by number

*Cell min in* and *Cell max in* on the second page of *Pylontech Details* now say **module 5**
where they showed the battery's text `0105`. Pylontech's firmware confirms what that text is:
two digits for the battery group, two for the module, counted from the master (module 1, the one
the inverter's cable goes to). A second group of modules shows as *G2 module 3*.

![Pylontech Details, the cells: lowest cell in module 2, highest in module 1](img/protections/details_cells.png)

## CAN 0x305 Values: the cell data comes back after a battery restart

With [*CAN 0x305 Values*](whats-new-1.6.md#can-0x305-values-the-batterys-values-on-the-can-bus)
on, a Pylontech battery that restarted while the inverter kept running could stop sending its
cell voltages for good. *Pylontech Details* then showed "No cell data", and Soft charge and the
cell voltage protections stood aside without saying so, until the setting was switched off.

The reason is in Pylontech's firmware (read from the US5000's, V2.3): the battery sends its cell
data only after it has received a frame 0x305 of 8 zero bytes and the frame 0x307 that the
inverter sends since CE 1.3. It remembers both until it restarts. With the setting on, every
0x305 carries values, so after a restart the zero frame never came. (When the inverter restarts
too, it sends zeros for a few seconds at start-up, before it has the battery's values: that is
why a restart of both was not affected.) An ME3000SP goes off when its battery is switched off, so
in practice this needs a battery that restarts while the inverter keeps its supply: the master of
a stack restarted while the other modules stay on, a BMS reset, a battery firmware update.

Now, when the battery has been talking for 20 seconds without sending cell data, the next five
0x305 frames go out as 8 zero bytes, once; then the values again. A device that listens on the
bus sees zeros only then, never while the battery sends its cell data. A battery that never
sends cell data (older firmware) gets the five zero frames once each time it appears. With the
setting off nothing changes: 0x305 is always 8 zero bytes, as in Sofar's firmware.

Tested in the emulator, with a battery that follows Pylontech's rule: a restart of 8 seconds and
one of 2 seconds bring the cell data back about 20 seconds later. On a real inverter with a
US2000C and the setting on, switching the battery off and on (the inverter went off with it) kept
the cell data, as expected.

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
