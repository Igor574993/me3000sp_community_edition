# Building

## What you need

| Tool | For | Notes |
|---|---|---|
| Python 3 | everything | standard library only, no packages |
| Arm GNU Toolchain 14.2.Rel1 (`arm-none-eabi-gcc`) | the image | on PATH, or its `bin` folder in `ARM_GCC_BIN`; the default Windows install folder is found without either |
| CMake + Ninja | optional | second way to build the same sources |
| ARM Compiler 5.06u7 (Keil MDK) | optional | only for the byte-matching proof (`verify`); set `ME3K_ARMCC_BIN` and `ME3K_KEIL_MAPPINGS` if it is not in `C:\Tools` |
| Ghidra 12 + JDK 25 | optional | only to refresh the disassembly exports in `firmware/out` |

Use the same compiler version as the release. All checks were made with 14.2.Rel1; another
version produces other machine code, which then has to be checked again.

If `python` is not on PATH, name the interpreter in `firmware/local.cmd` or `firmware/local.sh`
(both are ignored by git):

```
@set "ME3K_PYTHON=C:\path\to\python.exe"         (local.cmd)
ME3K_PYTHON=/path/to/python                      (local.sh)
```

## One command

```
build.cmd            (Windows)
./build.sh           (Linux, macOS, Git Bash)
```

Both run `firmware/tools/release.py --check`:

1. build the image (`-Og`, layout `islands`),
2. build once more at `-O0` and run the static checks (`flashcheck`, `uninitcheck`),
3. write the two packages into `release/`: `ME3000SP_CE_v<version>_full.zip` (ARM image plus
   the vendor's V3.60 DSP files, for inverters on another version) and
   `ME3000SP_CE_v<version>_update.zip` (ARM image only, for inverters already on V3.60).
   See [flashing.md](flashing.md) for which one to use.

Without `--check` (`firmware\t release`) only step 1 and 3 run.

## Single steps

Run tools from `firmware/` as `.\t <tool> args` (Windows) or `./tb <tool> args`.

```
.\t gccbuild --opt Og --link                 # gcc\build\Og\islands\ARM.bin, ARM.hex, ARM.sym, me3k.elf, me3k.map
.\t gccbuild --opt Og --link --layout plain  # GCC code only
.\t gccbuild --opt O0                        # compile only; needed by flashcheck
.\t gcc_gen                                  # regenerate gcc\gen after config\symbols.txt changed
```

CMake builds the same sources (the image differs in link order, so it is not byte-identical to
the one above; releases are made with `gccbuild`):

```
cd firmware
cmake -S gcc -B gcc/build/cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE=gcc/arm-none-eabi.cmake
cmake --build gcc/build/cmake
```

Every link writes the image twice: `ARM.bin` and `ARM.hex` (the same bytes as Intel hex, made
by `tools/bin2hex.py`). The release packages contain both, because the inverter takes
`ARM.hex` first and updates from it much more reliably (see [flashing.md](flashing.md#use-armhex)).
`.\t bin2hex --check` proves the conversion against the vendor's own hex files.

## Layouts

| Layout | What | Use |
|---|---|---|
| `islands` (default) | ten small blocks of original machine code stay at their V360 addresses: EEPROM / clock chip bit-banging, the LCD bus cycle, the busy-wait delays | releases: these timings are exactly the original's |
| `plain` | every function is compiled by GCC | development; the delay loops are about 20 % longer than the original's |

Both run in the emulator. The build writes `ARM.sym` next to `ARM.bin`; the emulator reads it
and places its shortcuts by function name.

## Version number and build date

`firmware/gcc/version.h`:

```c
#define ME3K_CE_VERSION "1.0"
#define ME3K_CE_NAME    "ME3000SP Community Edition"
```

Change `ME3K_CE_VERSION` to release a new version. The date on the boot screen is the compile
date, so two builds of the same source on different days differ in those few bytes.

## Rules for source changes

`firmware/src` is shared by two compilers. The vendor compiler build is the proof that the
source is the original; the GCC build is the product.

- A change that is only for the GCC image goes under `#ifndef __CC_ARM`, so the byte-matching
  proof stays valid.
- GCC removes code that depends on an uninitialised variable **without a warning**. After every
  source change run the checks in [verification.md](verification.md).
- The image must not be larger than the original (354,508 bytes); the build stops otherwise.
