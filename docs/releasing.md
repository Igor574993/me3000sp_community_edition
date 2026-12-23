# Releasing a version

1. **Version**: set `ME3K_CE_VERSION` in `firmware/gcc/version.h`.
2. **Changelog**: add the version to `CHANGELOG.md` (the "Unreleased" section becomes the
   version, with the heading `## CE <version> (date)`). `docs/upcoming.md` describes that section for users, with screenshots: it
   becomes `docs/whats-new-<version>.md`, and a new, empty `docs/upcoming.md` is started.
   Update the links under "What is new" on the front page; a link to `docs/upcoming.md` comes
   back when there is something to show.
3. **Improvements**: every non-trivial improvement and fix of the release goes into
   `docs/improvements.md`, in its place by importance to the user (the most important at the top,
   not the newest), with a link to its full description. Update the "new in CE <version>" link in its
   first lines.
4. **Docs pass**: read **all** documents in the repository once (README.md, SAFETY.md, CHANGELOG.md,
   everything in `docs/` and `firmware/docs/`, the READMEs of `firmware/gcc/`, `emulator/` and
   `reference/`, the README.txt of both packages, whose text is in `firmware/tools/release.py`) and fix statements that are out of date or
   contradict each other: version numbers, defaults, "from CE x.y", sizes and addresses, screen
   texts and screenshots, links. The decompilation history (`docs/initial_decompilation/`)
   describes its own time and stays as it is.
5. **Commit** all of it. The package must belong to a commit, so the next step refuses
   uncommitted changes.
6. **Prepare the packages**:
   ```
   prepare_release.cmd        or        ./prepare_release.sh
   ```
   It compiles, runs the checks, builds both ZIPs, tests the files **as they are in the ZIPs**, and
   compares the image with the previous release. Only if everything passed, the result is in
   ```
   release/UPLOAD_v<version>/
       ME3000SP_CE_v<version>.zip            the firmware package: ARM.hex, ARM.bin + the vendor's V3.64 DSPM.bin, DSPS.bin
       ME3000SP_CE_v<version>_emulator.zip   the emulator with this image and its symbols, ready to start; not for the SD card
       SHA256SUMS.txt, REPORT.txt            checksums, and what was checked
   ```
   `--quick` leaves the long tests out (only the compile, static checks, package checks and the start on the
   emulator's plain interpreter, about a minute and a half); the report then says that they were not run.
   When the tools run on PyPy (`ME3K_PYTHON`, [building](building.md)), the start also runs on normal Python.

   It commits, tags and publishes nothing. What it checks in detail, and its options, are at the top
   of `firmware/tools/mkrelease.py`.

   If the image behaves differently from the previous release in this comparison (a short, fixed
   sequence: hardware registers, frames to the DSPs, a few screens, the EEPROM), the script stops.
   "Identical" does not mean that nothing changed, only that these things did not. Look at the differences (`firmware/build/iocompare.txt`, `firmware/build/emucompare/`); if all of
   them are wanted, run it again with `--accept-changes`. The previous release is looked for in
   `release/PUBLISHED_v<version>/`, or given with `--ref ARM.bin`.

   There is one firmware package for every inverter: see "The package" in
   [flashing-details.md](flashing-details.md#the-package).
7. **What the script does not do**: `equivimg` (long, see [verification.md](verification.md)), the
   emulated screens looked at by a person, and a real inverter. Update the numbers in
   `docs/developers.md` ("Status") and `docs/verification.md` if they changed
   (`firmware/gcc/EQUIVIMG_STATUS.md` is the record of the CE 1.0 / 1.1 runs).
8. **Tag and publish** the files of `release/UPLOAD_v<version>/` (with the GitHub command line tool,
   or on the releases page of the repository), without building again:
   ```
   git tag v<version>
   git push origin main v<version>
   gh release create v<version> --verify-tag release/UPLOAD_v<version>/*.zip --title "ME3000SP Community Edition CE <version> (based on Sofar V3.64)" --notes-file <notes>
   ```
   Start the release notes with this safety warning:
   ```
   > [!CAUTION]
   > **For research, evaluation and education only. Read [SAFETY.md](https://github.com/Igor574993/me3000sp_community_edition/blob/main/SAFETY.md) before you install it.** Changing the firmware of a power inverter is dangerous: it can lead to failure and possibly fire, it can brick the inverter, and it may break local rules. Do not use it in a real deployment, and never on an inverter in a place where people live. No warranty, no liability.
   ```
   and the line "CE version numbers are not Sofar version numbers: CE <version> is built
   from Sofar's V3.64 and installs over any Sofar 2.x or 3.x", then say what is new and whether the image has run on hardware. Look at the result
   of the build workflow on GitHub.
   Then **delete the test builds**: `python firmware/tools/testrelease.py cleanup` (see below). The
   release replaces them.
9. **Keep the published files**: rename `release/UPLOAD_v<version>` to `release/PUBLISHED_v<version>`.
   The next release is compared with them.

## Test builds

A change that people should try before it is released goes out as a test build: a GitHub
pre-release with the tag `test-v<version>-<name>`, linked from nothing in the repository, only
from the issue or message that asks for testing.

```
python firmware/tools/releasetest.py <image> <groups>      the functional tests first (<image> with its
                                                           ARM.sym next to it: the build's, or the
                                                           emulator zip's firmware/ARM.bin)
python firmware/tools/testrelease.py build <name>          packages: release/TEST_v<version>-<name>_<date>/
                                                           (with the boot test on the plain interpreter)
python firmware/tools/testrelease.py publish <name>        after commit and push: the pre-release
python firmware/tools/testrelease.py publish <name> --source-local
                                                           the same, for a change whose source waits for
                                                           the confirmation (the commit stays local)
python firmware/tools/testrelease.py list
python firmware/tools/testrelease.py cleanup               at every full release (step 8)
```

The zips are named `ME3000SP_CE_v<version>-test-<name>.zip` and their README.txt begins with a
"TEST BUILD - NOT A RELEASE" notice. A test build is built with `CE_TEST_BUILD`: its home screen
says "DBG" between the date and the time, as every build with a developer option does. A pre-release is never marked as the latest release, but the
releases page does list it, marked "Pre-release".

Notes:
- **Every image that is given out** (release, `--quick` release, test build, a card for one's own inverter)
  must pass at least the boot test on the emulator's plain interpreter, because the other tests run on
  translated code. The scripts do it; by hand: `releasetest.py <image> boot --interpreter`.
- `release/` is not in git; the two zips are attached to the GitHub release.
- The emulator zip holds `emulator/gui.py`, `headless.py`, `emu/` and the emulator's README,
  the image with its symbol file (`firmware/ARM.bin`, `ARM.sym`) and a start script (`run.cmd`,
  `run.sh`). It runs from any folder with Python 3 alone and contains none of the vendor's
  files. The script unpacks it outside the repository and starts it.
- `build.cmd` / `build.sh` still build and package without the tests, for development. They replace
  the packages in `release/`, so never upload from there.
- A new function that matters for the battery, the update or RS485 gets a test in
  `firmware/tools/releasetest.py`.
- The boot screen shows the compile date, so the image is reproducible only on the same day
  with the same compiler version. The published zip is the reference; its SHA-256 is in
  `SHA256SUMS.txt`.
- `.github/workflows/build.yml` builds the image on GitHub (on a `v*` tag or started by hand)
  and keeps the zip as a workflow artifact, as an independent check that a clean checkout
  builds. It does not publish anything.
