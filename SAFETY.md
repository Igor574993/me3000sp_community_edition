# Safety

> [!CAUTION]
> <img src="docs/img/danger-electricity.svg" alt="Warning: electricity" width="72" align="left">
>
> **For research, evaluation and education only.** This firmware does not change the DSP firmware
> that controls the power stages (the package carries Sofar's own, unchanged), but it runs the controller that tells the DSPs what to do and
> passes on the battery's limits. A fault there can still be dangerous in a real installation.
> Please do not use it in a real deployment.
>
> **No responsibility is taken in any form.** It is provided as it is, without any warranty. The
> authors are not liable for any damage, injury, fire, loss or other consequence of using it,
> whatever the cause.

## Why this matters

- **Changing the firmware of a power inverter is dangerous by nature.** The ME3000SP connects the
  grid, a battery of several kilowatt-hours and the house wiring. Its controller decides when the
  battery is charged and discharged and with how much current. A mistake in that decision is not
  a crash on a screen: it is current flowing where it should not.
- **It can lead to failure of the inverter or the battery, and possibly to fire.** A lithium
  battery that is charged or discharged outside its limits can be damaged, and a damaged cell can
  overheat. The battery's own protection (its BMS) is the last line of defence, and it is not
  meant to be relied on every day.
- **It can brick the inverter** ([recovery](docs/flashing-details.md#recovery-without-the-application)).
- **It may break local rules.** Grid-connected inverters are certified with the firmware of their
  maker. An inverter with other firmware may no longer meet the grid code, the electrical
  regulations or the conditions of your insurance where you live, and it may void the warranty.
- **It is not meant for real deployments.** The project is tested in an emulator and on a few
  inverters. That is far from the testing an inverter maker does before a release.

## If you decide to use it anyway

You do so against the advice above, and on your own responsibility. At least:

- **Do not install it on an inverter in a place where people live or sleep.** A detached shed or
  a garage away from the house, where a fire would not put anyone in danger, is a far safer place
  for an experiment.
- Keep the inverter and the battery where you can see and reach them, with a working smoke
  detector nearby, and know how to switch both off.
- Keep the Sofar firmware of your version at hand, so that you can go back:
  [Going back to Sofar's firmware](docs/flashing.md#going-back-to-sofars-firmware).
- Watch the first charges and discharges after an update.

**The author runs this firmware on one inverter that stands in a garage**, where a fire would not
endanger anyone's life or another person's property. That is a choice for that installation, not
a recommendation for yours.

## No warranty, no liability

The software is provided as it is, without any warranty of any kind, express or implied. If you
install it, in particular if you ignore the warnings on this page, you alone carry the risk. The
authors and contributors are not liable for any damage, injury, fire, a bricked inverter, loss of data, loss of
income, or any other consequence, whatever the cause and whatever the legal ground. See also
[LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).
