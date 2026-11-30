# Coming in the next release

What has been added to the source on `main` since release 1.1 and is not in a released package
yet. Release 1.1 is described in [whats-new-1.1.md](whats-new-1.1.md); the list of all changes
is in the [changelog](../CHANGELOG.md).

The screenshots are from the emulator; both changes have only run there so far.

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

The line appears when the DSPs have not answered for about six seconds, so it does not flash
up during a normal start, and it goes away when they answer again. "Communicate Fail" can have
other causes than a failed update; the hint names the most likely one.
