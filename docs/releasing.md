# Releasing a version

1. **Version**: set `ME3K_CE_VERSION` in `firmware/gcc/version.h`.
2. **Changelog**: add the version to `CHANGELOG.md` (the "Unreleased" section becomes the
   version). `docs/upcoming.md` describes that section for users, with screenshots: it
   becomes `docs/whats-new-<version>.md`, and a new, empty `docs/upcoming.md` is started.
   Update the "New in release" section of the front page.
3. **Checks**: run the list "After every source change" in [verification.md](verification.md).
   Update the numbers in `docs/developers.md` ("Status"), `docs/verification.md` and
   `firmware/gcc/EQUIVIMG_STATUS.md` if they changed.
4. **Build and package**:
   ```
   build.cmd        or        ./build.sh
   ```
   Result:
   ```
   release/ME3000SP_CE_v<version>.zip      the package: ARM.hex, ARM.bin + the vendor's V3.60 DSPM.bin, DSPS.bin
   release/ME3000SP_CE_v<version>/         the same, unpacked: ES3000firmware/, README.txt, SHA256SUMS.txt
   ```
   There is one package for every inverter: see "The package" in [flashing.md](flashing.md).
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
   gh release create v<version> release/ME3000SP_CE_v<version>.zip --title "ME3000SP Community Edition <version>" --notes-file <notes>
   ```
   Say in the release notes what is new and whether the image has run on hardware.

Notes:
- `release/` is not in git; the zip is attached to the GitHub release.
- The packaged image runs in the emulator as it is (the islands layout keeps the functions the
  emulator replaces at their V360 addresses). A build of your own also writes `ARM.sym` next
  to `ARM.bin`; with it the emulator shows names in traces.
- The boot screen shows the compile date, so the image is reproducible only on the same day
  with the same compiler version. The published zip is the reference; its SHA-256 is in
  `SHA256SUMS.txt`.
- `.github/workflows/build.yml` builds the image on GitHub (on a `v*` tag or started by hand)
  and keeps the zip as a workflow artifact, as an independent check that a clean checkout
  builds. It does not publish anything.
