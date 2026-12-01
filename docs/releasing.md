# Releasing a version

1. **Version**: set `ME3K_CE_VERSION` in `firmware/gcc/version.h`.
2. **Changelog**: add the version to `CHANGELOG.md` (the "Unreleased" section becomes the
   version). `docs/upcoming.md` describes that section for users, with screenshots: it
   becomes `docs/whats-new-<version>.md`, and a new, empty `docs/upcoming.md` is started.
   Update the "New in release" section of the front page; its "Coming in the next release"
   section goes away until there is something to show again.
3. **Checks**: run the list "After every source change" in [verification.md](verification.md).
   Update the numbers in `docs/developers.md` ("Status"), `docs/verification.md` and
   `firmware/gcc/EQUIVIMG_STATUS.md` if they changed.
4. **Build and package**:
   ```
   build.cmd        or        ./build.sh
   ```
   Result:
   ```
   release/ME3000SP_CE_v<version>.zip            the firmware package: ARM.hex, ARM.bin + the vendor's V3.60 DSPM.bin, DSPS.bin
   release/ME3000SP_CE_v<version>/               the same, unpacked: ES3000firmware/, README.txt, SHA256SUMS.txt
   release/ME3000SP_CE_v<version>_emulator.zip   the emulator with this image and its symbols, ready to start; not for the SD card
   ```
   There is one firmware package for every inverter: see "The package" in
   [flashing-details.md](flashing-details.md#the-package).
5. **Try the packaged image** in the emulator:
   ```
   python emulator/gui.py --image release/ME3000SP_CE_v<version>/ES3000firmware/ARM.bin
   ```
6. **Commit, tag, publish** (with the GitHub command line tool, or on the releases page of the
   repository):
   ```
   git commit -am "Release <version>"
   git tag v<version>
   git push origin main v<version>
   gh release create v<version> release/ME3000SP_CE_v<version>.zip release/ME3000SP_CE_v<version>_emulator.zip --title "ME3000SP Community Edition <version>" --notes-file <notes>
   ```
   Say in the release notes what is new and whether the image has run on hardware.

Notes:
- `release/` is not in git; the two zips are attached to the GitHub release.
- The emulator zip holds `emulator/gui.py`, `headless.py`, `emu/` and the emulator's README,
  the image with its symbol file (`firmware/ARM.bin`, `ARM.sym`) and a start script (`run.cmd`,
  `run.sh`). It runs from any folder with Python 3 alone and contains none of the vendor's
  files. Try it once from a folder outside the repository before publishing.
- The boot screen shows the compile date, so the image is reproducible only on the same day
  with the same compiler version. The published zip is the reference; its SHA-256 is in
  `SHA256SUMS.txt`.
- `.github/workflows/build.yml` builds the image on GitHub (on a `v*` tag or started by hand)
  and keeps the zip as a workflow artifact, as an independent check that a clean checkout
  builds. It does not publish anything.
