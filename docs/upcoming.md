# Coming in the next release

What has been added to the source on `main` since release 1.1. It is **not in a released
package yet**: the package on the release page is 1.1. The next release will be **1.2**; an
image built from the source already calls itself 1.2 on the boot screen and under Build
Information, and its marker reads `FWR_COMM_ED_v1.2 DSP_V360`. To try it now, build the image
yourself ([For developers](developers.md)).

Release 1.1 is described in [whats-new-1.1.md](whats-new-1.1.md); the list of all changes is
in the [changelog](../CHANGELOG.md).

| | |
|---|---|
| ["Update(This Inverter)"](#updatethis-inverter) | the menu entry that starts a firmware update says what it updates |
| ["Run firmware update again"](#run-firmware-update-again-under-communicate-fail) | a hint on the home screen when the DSPs do not answer |

The screenshots are from the emulator; both changes have only run there so far.

An inverter on 1.1 that is given a 1.2 package recognises it as a Community Edition image and
offers to skip the DSP update, as described for 1.1.

## "Update(This Inverter)"

The entry that starts a firmware update was called *Update(PCS)*. PCS stands for power
conversion system, which is the inverter itself, but hardly anyone knows that. It now reads
**Update(This Inverter)**, next to *Update(BAT)* for a battery's firmware. Languages with a
text of their own for it (Chinese, Italian, German) keep theirs.

![Update menu](img/upcoming/update_menu.png)

## "Run firmware update again" under "Communicate Fail"

After an update in which a DSP did not take its file, the inverter starts with "Communicate
Fail" where the state should be: the controller cannot talk to the DSPs. What helps is to run
the same update once more ([If a DSP update fails](flashing.md#if-a-dsp-update-fails)). The
home screen now says so on the line below:

![Home screen without the DSPs](img/upcoming/comm_fail_hint.png)

The line appears about two seconds after "Communicate Fail" and goes away when the DSPs answer.
Both lines belong to the connection made at start-up: in the emulator neither shows up during
a normal start, nor when the DSPs fall silent for up to 20 seconds later on. "Communicate Fail"
can have other causes than a failed update; the hint names the most likely one.
