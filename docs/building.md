# Building

## What you need

| Tool | For | Notes |
|---|---|---|
| Python 3 | everything | standard library only, no packages |
| Arm GNU Toolchain 14.2.Rel1 (`arm-none-eabi-gcc`) | the image | on PATH, or its `bin` folder in `ARM_GCC_BIN`; the default Windows install folder is found without either |
| CMake + Ninja | optional | second way to build the same sources |

The vendor's compiler and Ghidra are needed only to repeat the
[initial decompilation](initial_decompilation/README.md#repeating-it), not for the build.

Use the same compiler version as the release. All checks were made with 14.2.Rel1; another
version produces other machine code, which then has to be checked again.

If `python` is not on PATH, name the interpreter in `firmware/local.cmd` or `firmware/local.sh`
(both are ignored by git):

```
@set "ME3K_PYTHON=C:\path\to\python.exe"         (local.cmd)
ME3K_PYTHON=/path/to/python                      (local.sh)
```

[PyPy](https://pypy.org) 3.12 runs the tests about twice as fast as normal Python, with the same results
(`.\t abcheck`: record on one, compare on the other), and can be named here the same way. Users run
normal Python, so a release or test build made with PyPy also runs the boot test on normal Python
(`python` or `python3` on PATH), and the release starts the unpacked emulator package on normal Python
instead of PyPy.

## One command

```
build.cmd            (Windows)
./build.sh           (Linux, macOS, Git Bash)
```

Both run `firmware/tools/release.py --check`:

1. build the image (`-Og`, layout `islands`),
2. build once more at `-O0` and run the static checks (`flashcheck`, `uninitcheck`, `stackcheck`, `stateflags`),
3. write the package into `release/`: `ME3000SP_CE_v<version>.zip` and the same unpacked,
   with the ARM image (`ARM.hex`, `ARM.bin`) and the vendor's V3.64 DSP files. It is the one
   package for every inverter; see [flashing-details.md](flashing-details.md#the-package). Next to it,
   `ME3000SP_CE_v<version>_emulator.zip`: the emulator with this image, ready to start on a PC
   (not for the SD card).

The build replaces the packages of earlier builds in `release/`.

Without `--check` (`firmware\t release`) only step 1 and 3 run.

## Single steps

Run tools from `firmware/` as `.\t <tool> args` (Windows) or `./tb <tool> args`.

```
.\t gccbuild --opt Og --link                 # gcc\build\Og\islands\ARM.bin, ARM.hex, ARM.sym, me3k.elf, me3k.map
.\t gccbuild --opt Og --link --layout plain  # GCC code only
.\t gccbuild --opt O0                        # compile only; needed by flashcheck
.\t gcc_gen                                  # regenerate gcc\gen after config\symbols.txt changed
.\t gccbuild --opt Og --link --define CE_CAN_MONITOR   # with the CAN Monitor, see pylontech-can.md (same output folder)
.\t gccbuild --opt Og --link --define CE_SOFT_LOG      # with the Soft charge log, see pylontech-charging.md
```

A build with one of these options shows `DBG` between the date and the time on the home screen
(`CE_DEBUG_BUILD` in `include/me3k/ce.h`; a new option is added to its list there).

CMake builds the same image, byte for byte (releases are made with `gccbuild`; the toolchain file
needs a full path; options: `-DME3K_DEFINES="CE_SOFT_LOG;CE_CAN_MONITOR"`):

```
cd firmware
cmake -S gcc -B gcc\build\cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE="$PWD\gcc\arm-none-eabi.cmake"
cmake --build gcc\build\cmake
```

On Linux: `-DCMAKE_TOOLCHAIN_FILE="$(pwd)/gcc/arm-none-eabi.cmake"` and forward slashes.

Every link writes the image twice: `ARM.bin` and `ARM.hex` (the same bytes as Intel hex, made
by `tools/bin2hex.py`). The release packages contain both, because the older
board installs only the hex file and the newer one the bin file (see [flashing-details.md](flashing-details.md#use-armhex)).
`.\t bin2hex --check` proves the conversion against the vendor's own hex files.

## Layouts

| Layout | What | Use |
|---|---|---|
| `islands` (default) | three small blocks are Sofar's original machine code: the LCD bus cycle and the busy-wait delays. A change in the C source of these functions does not reach the image; `flashcheck` reports one that is marked `CE_MODIFIED`. To change such a function, take its block out of `ISLANDS` in `tools/gcc_gen.py` and run `gcc_gen` | releases: these timings are exactly the original's |
| `plain` | every function is compiled by GCC | development; the delay loops are about 20 % longer than the original's |

Both run in the emulator. The build writes `ARM.sym` next to `ARM.bin`; the emulator reads it
and places its shortcuts by function name.

## Version number and build date

`firmware/gcc/version.h`:

```c
#define ME3K_CE_VERSION "4.2"
#define ME3K_CE_NAME    "ME3000SP Community Edition"
```

Change `ME3K_CE_VERSION` to release a new version. The date on the boot screen is the compile
date, so two builds of the same source on different days differ in those few bytes.

The same header defines the marker that ends every image: the last 32 bytes of `ARM.bin` read
`FWR_COMM_ED_v<version> DSP_<DSP version>` (zero padded; `ME3K_CE_DSP_VERSION` is the vendor
version the DSPs must run, `V364`). The build stops if the file does not end with it. A
running Community Edition reads it from the file on the card to decide whether the DSP update
can be offered as optional (see [flashing-details.md](flashing-details.md)). To look at it on a PC:

```
python -c "print(open('ARM.bin','rb').read()[-32:])"
```

## Line endings

CRLF in every text file, except shell scripts (LF, or the shell fails), git's own files, `.svg`,
Intel HEX and Sofar's original files (the full list is in `firmware/tools/eol.py`). An editor or a
tool that writes LF breaks it: after an edit run `.\t eol` (changed files against HEAD), `--fix`
to put them back, `--check` for the whole repository; a new file: `.\t eol --fix --new crlf FILE`.

## Rules for source changes

**The GCC image is the only product, and the source is free to move away from Sofar's
image.** (Up to release CE 1.0 the source also reproduced Sofar's image with the vendor's compiler;
that state is the tag `v1.0`, see [initial_decompilation/](initial_decompilation/README.md).) In
practice:

- **`CE_MODIFIED` marks every place where the recovered source differs from Sofar's firmware
  in what it does**: a hook into the Community Edition's code, a changed value, a bug of the
  original that was fixed, an addition. The marker starts a comment that says what was changed
  and, where it helps, what the original did (`/* CE_MODIFIED: ... (original: row 5) */`;
  `/* CE_MODIFIED (bug of the original fixed): ... */`). `grep -rn CE_MODIFIED firmware/src
  firmware/include` lists them all. Add it with every such change; `gcc/port/ce_*.c` is the
  Community Edition's own code and needs none. The list wrap-around is marked once, at the
  macros `CE_WRAP_TO_LAST` / `CE_WRAP_TO_FIRST` (`include/menu.h`).
- **Pins are set and cleared with a plain store** (`LPC_GPIO2->FIOSET = 1 << 10;`), never with
  `|=`: that reads the output state of the whole port and writes it back, and a pin an interrupt
  has cleared in between is set again. This is how Sofar's firmware lost its RS485 port
  (`Uart3_Send`, `src/app/uart_ring.c`; [in depth](two-bugs-in-depth.md#rs485-silent-until-a-restart)). Port 2 is done. On
  the other ports a task that is interrupted by another one between the read and the write can still set a
  pin again (`FIOCLR` reads as 0, so only `FIOSET |=` does this). They are left as they were: the most
  frequent writers (`LCD_WriteCmd` / `LCD_WriteData`) ship as Sofar's original code
  (islands, `gcc/gen/islands.S`), and the pins such a write can hit are the EEPROM write protection (the
  write is then verified and retried, `Eeprom_Write`), the backlight and the LEDs. The EEPROM page write
  itself uses a plain store since the release after CE 4.2.
- Places where only the wording was changed for GCC and the behaviour is Sofar's (a value the
  old compiler happened to leave in a register is now written out, for example) carry a plain
  comment, no marker.
- The `#ifndef __CC_ARM` guards that kept the source buildable with the vendor's compiler are
  gone (the last state with them is commit `4256dcc`); only the vendor's own CMSIS headers in
  `include/nxp/` still test for it.
- Unused code is left out at link time, and selected files are built for size (next
  section).
- What still counts is behaviour: a change must be compared with the previous build as
  described in [verification.md](verification.md).

### Size

The code goes into the area below the constant data that is pinned at its original address, the
holes in it, and the area behind it up to the end of the image (0x78000, the end of the flash
sector in which Sofar's longest image ends). `gccbuild --link` prints what is free: about 4.7 KB on 2026-12-29,
4.2 KB of it in one block at the end (CE 4.2: 12 and 8 KB). How the linker fills the areas and what to do when space runs
out: [firmware/gcc/README.md](../firmware/gcc/README.md).

- The linker drops functions nothing refers to (`--gc-sections`).
- The recovered source is built `-Og`. The files listed in `firmware/gcc/size_opt.txt` are
  built `-Os`: code that only runs when the user opens a certain page or a bus device asks
  for certain data (auto test, System Information, Energy Statistic, Event List, PCC menu).
  Code that the start-up, the home screen, the periodic tasks, the battery and DSP handling
  or the way to "Software Update" depend on is not on that list, so that a fault introduced
  by the optimiser cannot leave an inverter that can no longer be updated.
- The Community Edition's own files (`gcc/port/ce_*.c`) are built `-Os`.
- Link order: the sources are linked in alphabetical order, and the code follows it in the
  image. A renamed file is listed in `firmware/gcc/link_order.txt` with its former name and
  sorted by that, so a rename does not move code and `tools/samebin.py` can confirm it.

### Names for numbers

Numbers that are used in many files have names in `firmware/include/me3k_enums.h` (battery type,
inverter state, work mode, command to the DSPs, keys and so on). Use them in new code. They are
constants only: do not change the type of a variable to an enum, because this compiler makes an
enum as small as its values allow, and many of these variables lie at fixed addresses in RAM and
in the EEPROM. A change that only introduces names must leave the image byte-identical.

### Declarations

Every function and every global is declared once, in a header of `firmware/include/me3k/`:

| Header | Contents |
|---|---|
| `battery.h`, `bms.h` | battery types and protocols (CAN, Pylontech RS485, BMS update); `g_bms`, the battery's values ([bms.md](../firmware/docs/bms.md)) |
| `inv_status.h` | `g_invStatus`, what the DSPs report ([inv_status.md](../firmware/docs/inv_status.md)) |
| `state_flags.h`, `sys_flags.h` | `g_stateFlags`, `g_sysFlags` ([state_flags.md](../firmware/docs/state_flags.md), [sys_flags.md](../firmware/docs/sys_flags.md)) |
| `energy.h`, `clock.h` | energy statistics, working modes (passive, time of use, PCC); the clock |
| `dsplink.h`, `modbus.h` | the link to the DSPs; RS485 Modbus, the info registers, the meter |
| `events.h`, `eeprom.h`, `settings.h` | event log; EEPROM; settings and country |
| `lcd.h`, `ui.h` | display; menu texts and tables (`include/menu.h`: the menu itself) |
| `os.h`, `fs.h`, `hw.h` | uC/OS-II calls, semaphores and task stacks; FatFs; the NXP drivers as the application calls them, UART rings, CAN messages |
| `system.h`, `util.h`, `autotest.h` | start-up, firmware update, tasks; helpers; the auto test |
| `ce.h` | the Community Edition's own code |

The prototypes are grouped by the file that defines them, each with a one-line summary where the
definition has one. The global data follows, by address, with the notes of
`config/symbols.txt`: plain C types, or a struct whose members carry their offsets where the
object is a block of fields.

- A C file includes the headers of the functions it calls and of the functions it defines (so the
  compiler checks the prototype against the definition). A new function or global gets its
  declaration in the header of its subsystem; do not declare it `extern` in a C file.
  `tools/externs.py` lists the `extern` statements left: only inside the NXP library and uC/OS-II.
- A few files call a function through a second name declared with
  `ME3K_AS_BUILT` (`include/me3k/as_built.h`): their code was built with a
  view of the types that differs from the definition (a result taken as `uint8_t` from a function
  that returns `int`, a length passed as `uint16_t` to a `uint8_t` parameter), and
  the header's declaration would change a few instructions of theirs. Replace such a name by the
  real one only together with a check of the image.
- `tools/samebin.py` checks that a change that only moves declarations (or renames, or edits
  comments) leaves `ARM.bin` byte-identical; `tools/protomismatch.py` lists the declarations
  that still differ from their definitions; `tools/stateflags.py` compares the block headers
  with their documents.

### Rules

- GCC removes code that depends on an uninitialised variable **without a warning**. After every
  source change run the checks in [verification.md](verification.md).
- The code must fit the code regions (below the constants, the holes in them, the end behind
  them): the link fails otherwise. The image is always 393,216 bytes, to the end of the flash sector
  in which Sofar's longest image (V3.00) ends; it must not be larger: `flashcheck` and the release script
  report that.
