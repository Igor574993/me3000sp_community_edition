# Repository layout

```
README.md  CHANGELOG.md          front page for users (what it is, how to install it), changes
build.cmd  build.sh              build + static checks + package into release/
prepare_release.cmd  .sh         the same with all tests: ZIP files ready for upload (docs/releasing.md)
docs/                            project documentation (this folder); developers.md is the entry
                                 point for developers, flashing.md the guide for users,
                                 flashing-details.md how an update works
reference/
    firmware_V360/ES3000firmware/    ARM.bin, DSPM.bin, DSPS.bin as published by the vendor (2025-01-15, V360)
    firmware_v290/ES3000firmware/    vendor firmware V290 (2021): for reference only, nothing here uses it
    firmware_v300/ES3000firmware/    vendor firmware V300 (2021): for reference only
    manuals/                         user manual, Pylontech RS485 protocol
    README.md                        what each folder is for
firmware/
    src/        app/ (Sofar application), nxp/ (LPC17xx drivers), ucos2/, fatfs/, startup/, armlib/
    include/    headers
    gcc/        free-toolchain build: linker script, start-up, RTOS port and the Community
                Edition's own code (port/, ce_*.c), generated linker fragments (gen/), version.h,
                compat.h, size_opt.txt (files built -Os), CMake files
    config/     symbols.txt (every name with its original address), name lists, reviewed-case lists,
                caches of the equivalence tests
    tools/      all scripts (Python, standard library)
    out/        exports of the original image from Ghidra (function list, instructions) used by the tools
    scripts/    the Ghidra scripts that write out/
    docs/       what was learned about the device
    t.cmd  tb   tool launchers: .\t <tool> args   /   ./tb <tool> args
emulator/
    emu/        CPU, memory, peripherals, LCD, SD card, DSP and battery models
    gui.py  headless.py  selftest.py  sd_experiments.py
release/                         build output: the firmware package and the emulator zip, not in git
```

## Where to find what

| Question | Place |
|---|---|
| Where do I start as a developer? | `docs/developers.md` |
| How do I build / flash / release? | `docs/building.md`, `docs/flashing-details.md`, `docs/releasing.md` |
| How sure is it that the image behaves like the original? | `docs/verification.md`, `firmware/gcc/EQUIVIMG_STATUS.md` |
| How does the device work (tasks, menus, settings, EEPROM, batteries, protocols)? | `firmware/docs/` |
| How was the source recovered, what do the tools do? | `firmware/README.md` |
| How is the GCC image linked, which source fixes were needed? | `firmware/gcc/README.md` |
| What does the emulator model? | `emulator/README.md` |
| Where is function X of the original? | `firmware/config/symbols.txt`; `.\t dis <name or 0xaddr>` prints the original code |

## Ghidra scripts (`firmware/scripts`)

Only needed to recreate the exports in `firmware/out` from the original image. The Ghidra
project itself is not in git.

| Script | When |
|---|---|
| `Me3kSetup` | once, before analysis of a new project: memory blocks, Thumb mode, functions from the vector table |
| `Me3kFixSwitches` | once, after analysis: recovers the switch jump tables |
| `Me3kXrefs` | writes `out/xrefs.tsv` (data references, used by `strings`) |
| `Me3kApplySymbols`, `Me3kExport`, `Me3kInsns` | run by `.\t ghidra_sync`: push `config/symbols.txt` into Ghidra, write `out/functions.csv` and `out/instructions.tsv` |

## Names in the source

- Every function and global of the recovered source carries its address in the original image
  (in `config/symbols.txt` and as a comment at `extern` declarations). The Community Edition's
  own code (`gcc/port/ce_*.c`, names starting with `CE_`) has no such address.
- `likely_` / `maybe_` prefixes mark names that are inferred, not confirmed.
- `g_unk_<addr>` / `k_unk_<addr>` are data whose meaning is not known yet (26 left).

## Paths between the folders

- `firmware/tools` reads the original image from `reference/firmware_V360/ES3000firmware/ARM.bin`
  (its SHA-256 is checked) and uses `emulator/` as a library for the comparisons.
- `emulator/` starts the original image by default and reads `firmware/config/symbols.txt` for
  names in traces.
- Files that belong to one machine are not in git: `firmware/local.cmd`, `firmware/local.sh`
  (Python interpreter), `emulator/settings.json`, `emulator/eeprom.bin`, SD card images.
