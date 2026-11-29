# Releasing a version

1. **Version**: set `ME3K_CE_VERSION` in `firmware/gcc/version.h`.
2. **Changelog**: add the version to `CHANGELOG.md` (the "Unreleased" section becomes the
   version). `docs/upcoming.md` describes that section for users, with screenshots: turn it
   into the description of the release and start a new, empty one.
3. **Checks**: run the list "After every source change" in [verification.md](verification.md).
   Update the numbers in `docs/developers.md` ("Status"), `docs/verification.md` and
   `firmware/gcc/EQUIVIMG_STATUS.md` if they changed.
4. **Build and package**:
   ```
   build.cmd        or        ./build.sh
   ```
   Result:
   ```
   release/ME3000SP_CE_v<version>_full.zip      full release: ARM.hex, ARM.bin + the vendor's V3.60 DSPM.bin, DSPS.bin
   release/ME3000SP_CE_v<version>_update.zip    community update: ARM.hex, ARM.bin
   release/ME3000SP_CE_v<version>_full/         the same, unpacked: ES3000firmware/, README.txt, SHA256SUMS.txt
   release/ME3000SP_CE_v<version>_update/
   release/ME3000SP_CE_v<version>_emulator.zip  ARM.bin + ARM.sym (symbols) for the emulator; not for the SD card
   ```
   Both packages hold the same `ARM.bin`. Which one a user needs depends on the firmware
   version on the inverter: see "Two packages" in [flashing.md](flashing.md).
5. **Try the packaged image** in the emulator:
   ```
   python emulator/gui.py --image release/ME3000SP_CE_v<version>_update/ES3000firmware/ARM.bin
   ```
6. **Commit, tag, publish** (with the GitHub command line tool):
   ```
   git commit -am "Release <version>"
   git tag v<version>
   git push origin main v<version>
   gh release create v<version> release/ME3000SP_CE_v<version>_full.zip release/ME3000SP_CE_v<version>_update.zip release/ME3000SP_CE_v<version>_emulator.zip --title "ME3000SP Community Edition <version>" --notes-file CHANGELOG.md
   ```
   Say in the release notes which package is for whom (full: any version other than V3.60;
   update: already on V3.60) and whether the image has run on hardware.

Notes:
- `release/` is not in git; the zips are attached to the GitHub release.
- The emulator package holds the same `ARM.bin` with `ARM.sym` next to it: unzip both into one
  folder and load that `ARM.bin`; the emulator then places its shortcuts by name and shows
  names in traces. (The symbols are zipped because GitHub does not accept a `.sym` file as a
  release attachment. The released islands image also runs without them.)
- The boot screen shows the compile date, so the image is reproducible only on the same day
  with the same compiler version. The published zip is the reference; its SHA-256 is in
  `SHA256SUMS.txt`.
- `.github/workflows/build.yml` builds the image on GitHub (on a `v*` tag or started by hand)
  and keeps the zip as a workflow artifact, as an independent check that a clean checkout
  builds. It does not publish anything.
