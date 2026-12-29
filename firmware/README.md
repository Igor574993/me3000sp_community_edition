# firmware: the source of the ME3000SP application

The C source of the inverter's ARM application (`ARM.bin`, NXP LPC1768, linked at 0x18000 behind
the boot loader), the files to build it with the free Arm GNU Toolchain, and the tools to check
and release it. Start with [docs/developers.md](../docs/developers.md); building is described in
[docs/building.md](../docs/building.md), checking a change in
[docs/verification.md](../docs/verification.md).

## Folders

| | |
|---|---|
| `src/` | the source: `app/` (Sofar's application), `nxp/` (LPC17xx drivers), `ucos2/` (RTOS), `fatfs/`, `startup/`, `armlib/` |
| `include/` | headers: `me3k/*.h` declare every function and global once, `me3k_enums.h` has the names for numbers used in many files, `nxp/` the vendor's CMSIS and driver headers |
| `gcc/` | the build: linker script, start-up, RTOS port, the Community Edition's own code (`port/ce_*.c`), generated linker data (`gen/`), `version.h`, `compat.h`, `size_opt.txt` (files built for size), `link_order.txt` (renamed files keep their place in the image); see [gcc/README.md](gcc/README.md) |
| `config/` | `symbols.txt` (every name with its address in the original image), lists of reviewed cases for the checks, files of the initial decompilation |
| `tools/` | the tools of the ongoing work (below); `tools/initial_decompilation/` holds the tools that recovered the source |
| `docs/` | what is known about the device: architecture, menus, settings, EEPROM, battery types, protocols |
| `out/`, `scripts/` | exports of the original image from Ghidra and the Ghidra scripts that write them; only the initial decompilation uses them |
| `t.cmd`, `tb` | tool launchers |

## Tools

Python 3, standard library only. Run them from this folder as `.\t <tool> args` (Windows) or
`./tb <tool> args`. If `python` is not on PATH, name the interpreter as `ME3K_PYTHON` in
`local.cmd` / `local.sh` next to the launchers (not in git).

| Tool | Use it for |
|---|---|
| `gccbuild --opt Og --link [--layout plain] [--define NAME]` | compile and link the image: `gcc/build/Og/islands/ARM.bin`, `ARM.hex`, `ARM.sym`, `me3k.elf`, `me3k.map` ([building.md](../docs/building.md)) |
| `gcc_gen` | write `gcc/gen` (pinned constants, RAM addresses, islands) from the original image and `config/symbols.txt`; run it after `symbols.txt` changed |
| `bin2hex`, `elfsym` | `ARM.hex` from `ARM.bin`; `ARM.sym` for the emulator (both run by the build) |
| `release [--check]` | build and package into `release/` (what `build.cmd` / `build.sh` run) |
| `mkrelease [--quick]` | build, check, test and package a release (what `prepare_release.cmd` / `.sh` run; [releasing.md](../docs/releasing.md)) |
| `releasetest IMAGE GROUP... [--jobs N]` | the functional tests of an image in the emulator (boot, eebus, lockstep, rs485, meter, battery, cells, temps, forcesoc, forcesocmenu, forcesocsafe, batpick, batvolt, batvoltx, batsafe, lowbat, display, update, updatewarn, updatefile, timing, runonce, restart, rs485dead, rs485stats, rs485fast, rs485defer, softcharge, softend, energy, eps, can305, wifi, pylontech, modules, batmsg, celog, rstwhy, stuck, service, langtext; `all`; `updates` = the three about updates); several groups run in parallel processes. IMAGE needs its symbol file next to it (`ARM.sym`): the build's `gcc/build/Og/islands/ARM.bin` or `firmware/ARM.bin` of the emulator zip, not the bare ARM.bin of the inverter package |
| `eebuscut [IMAGE] [--only TEXT] [-j N]` | two users of the bus of the EEPROM and the clock chip at the same time: the image's own routines on a model of both chips, one cut by another at every point; every byte stored and read is compared (about 1.5 minutes). Run it after a change to these routines |
| `flashcheck` | static checks of the image: size, vector table, assembly port, islands, `-O0` against `-Og` per function, trap instructions |
| `stateflags` | the declarations of the field blocks `g_stateFlags`, `g_sysFlags`, `g_invStatus`, `g_bms` (`include/me3k/*.h`) against their documents in docs/; no file declares them itself; tasks write the bit-field bytes of `g_stateFlags` (written by the timer interrupt or by several tasks) only through `SF_SET`, and the four bytes of `g_sysFlags` only through `SYSF_Bn_SET` / `SysFlags_Write` |
| `samebin [--base REV]` | is `ARM.bin` byte-identical to the image of a commit (default `HEAD`)? Builds both now; for changes that must not change the code (declarations, names, comments) |
| `externs` | the `extern` declarations left in the C files (all declarations are in `include/me3k/*.h`; only the NXP library and uC/OS-II keep a few), by symbol: how many files declare each one and whether their declarations differ |
| `uninitcheck`, `protomismatch`, `protocheck`, `gccloops`, `stackcheck` | locals read before they are written, declarations that differ between files, loops the optimiser broke, stack depth per task |
| `eol` | line endings of changed files against HEAD; `--fix` puts them back (unchanged lines as in HEAD, new lines in the file's style), `--check` every text file against the rule (CRLF, the exceptions in `eol.py`), `--fix --new crlf FILE` for a new file |
| `testrelease build NAME [--define OPT]`, `testrelease publish NAME` | a test build (shows DBG) for people who want to try a change before it is released; publish puts it on GitHub as a pre-release |
| `lockstep IMAGE [--fuzz N]` | the emulator's fast execution against its plain interpreter (also a `releasetest` group); the random programs report which instruction forms ran (coverage), and a deliberately wrong translation of each form must be found (mutation) |
| `abcheck record\|compare IMAGE FILE [GROUPS] [--jobs N] [--interpreter]` | a change to the emulator that must not change any result (speed): `releasetest` groups with the clock fixed, a signature over every slice and the state at the end of every machine, compared with a recorded run |
| `hwdiagram SVG`, `softplot CSV SVG` | draw the hardware diagram of docs/hardware.md; the top of a charge from a Soft charge log |
| `iocompare IMAGE --ref OTHER`, `emucompare IMAGE --ref OTHER` | two images in the emulator: every hardware register write and DSP frame; screens, LEDs, traffic, EEPROM |
| `equivimg ELF [FUNC] --jobs 4` | each function of the image against Sofar's code on fuzzed inputs (long; [gcc/EQUIVIMG_STATUS.md](gcc/EQUIVIMG_STATUS.md)) |
| `canmontest IMAGE` | the tests of the CAN Monitor build option ([pylontech-can.md](../docs/pylontech-can.md)) |
| `softlog FILE_OR_FOLDER...` | reads the Soft charge log from the SD card (build option, [pylontech-charging.md](../docs/pylontech-charging.md#logging-a-charge-build-option)) |
| `softlogtest IMAGE` | the test of that build option |
| `set_symbols TSV [--fix]`, `rename_unk LIST [--dry]` | give a function or a global a better name: `symbols.txt` and every source line that uses the old name; then `gcc_gen` and the build |
| `me3k.py` | shared helpers (paths, symbols, the original image), not a tool |

What each check proves and when to run it: [docs/verification.md](../docs/verification.md).

## Names

Every function and global of the recovered source has its address in the original image in
`config/symbols.txt` and as a comment at its definition (data: at its declaration in `include/me3k/`); the
build places data at
those addresses. Names that are inferred, not confirmed, start with `likely_` or `maybe_`;
`g_unk_<address>` are data whose meaning is not known yet. The Community
Edition's own code (`gcc/port/ce_*.c`, names starting with `CE_`) has no such address. Where the
recovered source differs from Sofar's firmware in what it does, a comment starting with
`CE_MODIFIED` says so ([building.md](../docs/building.md#rules-for-source-changes)).

## Initial decompilation

How the source was recovered from Sofar's `ARM.bin`, matched byte for byte with the vendor's
compiler up to release CE 1.0, and which tools did it (`tools/initial_decompilation/`, `out/`,
`scripts/`): [docs/initial_decompilation/](../docs/initial_decompilation/README.md).

## Version

The image shows "ME3000SP Community Edition", the version and the build date on the boot screen.
The version number is `ME3K_CE_VERSION` in `gcc/version.h`; details in [gcc/README.md](gcc/README.md),
section "Version".
