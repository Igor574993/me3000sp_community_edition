# Repository layout

```
README.md  CHANGELOG.md          front page for users (what it is, how to install it), changes
SAFETY.md                        the risks and who may install it (also in the release package as SAFETY.txt)
LICENSE  LICENSE-docs  NOTICE.md 0BSD for the project's own code, CC0 for its documentation; NOTICE.md says what
                                 is whose (Sofar's firmware and the third-party parts are not licensed by the project)
build.cmd  build.sh              build + static checks + package into release/
prepare_release.cmd  .sh         the same with all tests: ZIP files ready for upload (docs/releasing.md)
docs/                            project documentation (this folder); developers.md is the entry
                                 point for developers, flashing.md the guide for users,
                                 flashing-details.md how an update works, bootloader.md
                                 what Sofar's two boot loaders do
    whats-new/                   what is new for users, one page per version
    initial_decompilation/       how the source was recovered from Sofar's image (up to 1.0)
reference/
    firmware_V364/ES3000firmware/    ARM.bin, DSPM.bin, DSPS.bin as published by the vendor (V364), plus a generated ARM.hex:
                                     the version the Community Edition is built on; the package ships its DSP files
    firmware_V360/ES3000firmware/    the same for V360 (ARM built 2025-01-08): the image the source was recovered from
    firmware_v290/ES3000firmware/    vendor firmware V290 (2021): for reference only, nothing here uses it
    firmware_v300/ES3000firmware/    vendor firmware V300 (2021): for reference only
    manuals/                         user manual, Pylontech RS485 protocol
    README.md                        what each folder is for
firmware/
    src/        app/ (Sofar application), nxp/ (LPC17xx drivers), ucos2/, fatfs/, startup/, armlib/
    include/    headers: me3k/*.h declare every function and global once (docs/building.md),
                me3k_enums.h the names for numbers, nxp/ the vendor's CMSIS and driver headers
    gcc/        free-toolchain build: linker script, start-up, RTOS port and the Community
                Edition's own code (port/, ce_*.c), generated linker fragments (gen/), version.h,
                compat.h, size_opt.txt (files built -Os), link_order.txt (renamed files), CMake files
    config/     symbols.txt (every name with its original address), name lists, reviewed-case lists,
                caches of the equivalence tests
    tools/      the tools to build, check, test and release (Python, standard library)
        initial_decompilation/   the tools that recovered the source (docs/initial_decompilation)
    out/        exports of the original image from Ghidra (initial decompilation)
    scripts/    the Ghidra scripts that write out/ (initial decompilation)
    docs/       what was learned about the device
    t.cmd  tb   tool launchers: .\t <tool> args   /   ./tb <tool> args
emulator/
    emu/        CPU, memory, peripherals, LCD, SD card, DSP and battery models
    gui.py  headless.py  selftest.py  sd_experiments.py
    stacktest.py  stack_golden.json   checks of the emulated Pylontech battery against its recorded frames
release/                         build output: the firmware package and the emulator zip, not in git
```

## Where to find what

| Question | Place |
|---|---|
| Where do I start as a developer? | `docs/developers.md` |
| How do I build / flash / release? | `docs/building.md`, `docs/flashing-details.md`, `docs/releasing.md` |
| How sure is it that the image behaves like the original? | `docs/verification.md`, `firmware/gcc/EQUIVIMG_STATUS.md` |
| How does the device work (tasks, menus, settings, EEPROM, batteries, protocols)? | `firmware/docs/` |
| Which tools are there? | `firmware/README.md` |
| How is the GCC image linked? | `firmware/gcc/README.md` |
| What does the emulator model? | `emulator/README.md` |
| Where is function X of the original? | `firmware/config/symbols.txt` (its address); the source by name in `firmware/src` |
| How was the source recovered (up to CE 1.0)? | `docs/initial_decompilation/`: process, tools, Ghidra scripts, compiler rules, the GCC port |

## Names in the source

- Every function and global of the recovered source carries its address in the original image
  (in `config/symbols.txt` and as a comment at the definition, for data at its declaration in
  `firmware/include/me3k/*.h`). The
  Community Edition's own code (`gcc/port/ce_*.c`, names starting with `CE_`) has no such address.
- `likely_` / `maybe_` prefixes mark names that are inferred, not confirmed.
- `g_unk_<addr>` are data whose meaning is not known yet (2 left, both only ever cleared).
- A comment starting with `CE_MODIFIED` marks every place where the recovered source differs
  from Sofar's firmware in what it does (rules: `docs/building.md`).

## Paths between the folders

- `firmware/tools` reads the original image from `reference/firmware_V360/ES3000firmware/ARM.bin`
  (its SHA-256 is checked) and uses `emulator/` as a library for the comparisons.
- `emulator/` starts the original image by default and reads `firmware/config/symbols.txt` for
  names in traces.
- Files that belong to one machine are not in git: `firmware/local.cmd`, `firmware/local.sh`
  (Python interpreter), `emulator/settings.json`, `emulator/eeprom.bin`,
  `emulator/eeprom.bin.dsp`, SD card images.
