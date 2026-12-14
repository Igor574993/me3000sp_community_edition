# Free-toolchain build of the ME3000SP application (arm-none-eabi-gcc)

Builds a complete application image (`ARM.bin`, loaded at 0x18000 behind the bootloader) from
`firmware\src` with the free Arm GNU Toolchain. How this build was first made from the recovered
source and checked against Sofar's image for release CE 1.0 (the source fixes, the results):
`docs/initial_decompilation/gcc-port.md`.

## Tools
| | |
|---|---|
| Arm GNU Toolchain 14.2.Rel1 | `arm-none-eabi-gcc` on PATH, or its `bin` folder in `ARM_GCC_BIN` (the default Windows install folder is found without either) |
| CMake, Ninja (optional) | only for the CMake build |
| Python 3 (stdlib only) | generators and checks in `firmware\tools` |

## Build
```
cd firmware
.\t gccbuild --opt Og --link                 # quick driver: gcc\build\Og\islands\ARM.bin (+ ARM.sym, me3k.elf, me3k.map)
.\t gccbuild --opt Og --link --layout plain  # GCC code only (no emulator islands)

cmake -S gcc -B gcc\build\cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE=%CD%\gcc\arm-none-eabi.cmake
cmake --build gcc\build\cmake                # same image via CMake (-DME3K_LAYOUT=plain|islands)
```
`tools\gcc_gen.py` (run by both after `config\symbols.txt` changes) writes `gcc\gen\`.

## How the image is put together
- **Sources**: every `src\**\*.c`, plus `gcc\compat.h` (forced include: maps the few
  armcc keywords - `__svc`, `__nop`, `__inline`, `__declspec(noreturn)`, `__dsb`/`__isb`) and
  `gcc\port\` (startup, uC/OS port assembly in GNU syntax, `_sbrk`, `mktime`, and the Community
  Edition's own code `ce_*.c`). Where the recovered source differs from Sofar's in what it does,
  a comment starting with `CE_MODIFIED` says so (docs/building.md); the `#ifndef __CC_ARM` guards
  of the time when the source also built with armcc are gone.
- **Flash**: vector table at 0x18000 (same entries, by name); GCC code below 0x59DCA; the
  original constant data 0x59DCA..0x6D238 byte for byte at its original address (fonts, menu
  texts, tables - pointers between them stay valid; the 13 code pointers in it, the battery
  wizard table, are relocated symbols). Four blocks of it that nothing uses any more (1,274
  bytes: FatFs tables the source has its own copies of, the old timing labels, two path
  initialisers) are holes that take code (`CONST_HOLES` in `tools/gcc_gen.py`; their names get no
  `PROVIDE`, so a new use fails to link). The RAM init images sit in the free end of the code
  area. Behind the constants, from 0x6D238: the C library, the `.data` image and whatever code is
  left; the 32-byte Community Edition marker (`gcc/version.h`) is always at 0x758D8, so the image
  always ends at 0x758F8 (383,224 bytes, gaps 0xFF). That is where Sofar's longest image ends, V3.00 (its `ARM.hex` and ours have the same records: address, length, type; only the data differs),
  so the image uses no flash beyond what Sofar's images used (the boot loader erases and writes up to 0x7FFFF either way,
  [docs/bootloader.md](../../docs/bootloader.md); V3.64 ends at 0x6EB28, and so did
  the image from 2026-12-06 to CE 1.6). Up to CE 1.5 the image ended right after the constants (348,768 bytes;
  348,728 at CE 1.0, which has no marker).
- **RAM**: every data symbol of `symbols.txt` keeps its original address (`gen\symbols.ld`), and
  the startup code recreates the original initial RAM contents (decompressed scatter-load data
  of ARM.bin) and zero regions exactly. The runtime's own variables (newlib, FatFs statics) and
  the heap use RAM the original left unused.
- **C library**: newlib-nano (integer printf covers every format the firmware uses: `%d %i %s
  %c %X %%` with widths); `MemCopy` / `__2sprintf` (armlib names) are aliased to memcpy / sprintf.
  `mktime` is our own (`gcc/port/mktime.c`): the library's version reads the TZ variable and
  pulls a time-zone parser (sscanf, strtoul, getenv, about 8 KB) into the image, which can
  never run without an environment. Same seconds for the same date.
- **Free space**: the code regions are the gaps between the islands, the holes in the
  constants and `FLASH_T` behind them. `gccbuild --link` prints what is left ("free", summed over
  all of them from ld's `--print-memory-usage`, and the part of it that is the one block at the
  end, before the marker); 13,233 bytes on 2026-12-06 (5,613 before the image went to the V3.64
  length), 11,265 at CE 1.6, 33,155 on 2026-12-09 with the image at the V3.00 length (28,888 of
  them in one block at the end), 20,171 at CE 1.8 (16,028 of them at the end), 11,869 at CE 4.0 (6,568 of them at the end). **Not all of it is usable:** ld leaves the ends of some regions between the islands
  empty (about 4.6 KB in five of them) even when it runs out of room. Measured by linking filler
  functions of 32 bytes until the link fails: 8,608 bytes of new code fit (1,056 before). The
  linker fills the regions below the constants first, then the holes, then `FLASH_T`. When
  nothing fits, ld 2.43 fails with "assertion fail ... elflink.c" in place of a message;
  `gccbuild` adds "most likely OUT OF FLASH". A single section that fits no gap ends the link the
  same way or with "ld returned 5": with `-fno-merge-constants` all texts of a file are one
  `.rodata` block, and the 6 KB of `ce_menu.c` stopped fitting. So `gcc/port/ce_*.c` are compiled
  with `-fmerge-constants`, which gives every function's texts a section of their own, and
  `gccbuild` (`unmerge`) clears the merge flags of those sections in the object: ld cannot merge
  with `--enable-non-contiguous-regions` ("Relaxation not supported"), it places them like any
  constant. Costs 172 bytes (a text used by two functions is there twice), uses the gaps better.
- **Optimisation**: `-Og` (`-O0` does not fit the 512 KB flash: 347 KB of code). Extra flags keep
  the armcc -O0 semantics the sources rely on: `-fno-strict-aliasing -fwrapv
  -fno-delete-null-pointer-checks -fno-aggressive-loop-optimizations -fno-common`, and
  `-ftrivial-auto-var-init=zero`: a local that is read before it is written is 0 instead of
  undefined, so the compiler can never invent a value or drop code for that reason (the
  original had a stack / register leftover there; known cases use the original's value).
- **Optimisation per file**: `-Og` for the recovered source. The Community Edition's own files
  (`gcc/port/ce_*.c`) are new code and are built `-Os`; `flashcheck`'s optimiser check does not
  compare them (it reports them as `opt-skip`). From CE 1.1 the files listed in `gcc/size_opt.txt`
  (non-critical pages and reports of the recovered source) are built `-Os` as well; they stay
  in the optimiser check. The rules for that list are in the file and in
  `docs/verification.md`, "Files built for size".
- **Unused code**: the link uses `--gc-sections` (from CE 1.1): functions nothing refers to are
  left out, for example FatFs functions the firmware never calls and the GCC copies of the
  island functions.
- **Layouts**: `islands` (default) keeps 10 small blocks of original functions (EEPROM / RTC /
  LCD access, busy delays, the idle loop) at their V360 address with their V360 code, calls
  relocated: the emulator (`..\emulator`, unmodified) recognises them and runs the image with its
  EEPROM / RTC / LCD shortcuts. `plain` is GCC code only. Both run in the emulator: the build
  writes `ARM.sym` next to `ARM.bin` and the emulator places its shortcuts by name from it.
  For hardware the islands image is the more conservative one: the bit-banged EEPROM / RTC
  access, the LCD bus cycle and the busy-wait delays are the original machine code. (In the
  plain image the delay loops are about 20 % longer than the original's: measured, safe side.)

## Checks
| Tool | What it checks |
|---|---|
| `gccloops.py --opt Og` | loops the optimiser made unable to terminate (hoisted polls) or emptied |
| `protocheck.py` | declarations that disagree with the definition across files (void used, arg count) |
| `gcc -Wreturn-type` | non-void functions that fall off the end (armcc -O0 left a usable r0) |
| `emucompare.py IMAGE` | original and rebuilt image in the emulator with the same keys: screens after every key, LEDs, UART / DSP / CAN traffic, EEPROM, SD card |
| `equivimg.py ELF [FUNC] --jobs 4` | function by function: original code vs GCC code on fuzzed inputs (calls by name, memory, peripherals, return value); status in `EQUIVIMG_STATUS.md` |
| `flashcheck.py` | pre-flash: image size <= original, vector table by handler name, assembly port instruction bytes, islands, **optimiser check** (-O0 vs -Og per function: lost calls / global references / loops), trap instructions, functions running off their end, size table |
| `uninitcheck.py` | scalar locals that can be read before they are written (GCC drops such code without a warning: `-Wuninitialized` did not report the LCD_IconArrowLeft case); reviewed cases in `config/uninit_reviewed.txt` |
| `protomismatch.py` | declarations that do not match the definition in another file, by the compiler's own type system (LTO link, diagnostics only); DANGER = a wider value passes through a narrower type |
| `iocompare.py IMAGE [--sd --keys ...]` | both images in the emulator: every hardware register write (clock, pins, UART, timers, CAN, SSP, watchdog, NVIC enables and priorities, SCB) and every DSP link frame, compared per register |
| `stackcheck.py` | static stack depth per task (pessimistic for function pointers) |

## Source fixes for GCC and undefined behaviour
The places where the original only worked because of what its compiler left in a register, and
how they were fixed with the original's values for release CE 1.0, are listed in
`docs/initial_decompilation/gcc-port.md`. The rule still holds for new code: fix undefined
behaviour with the value the original produced, and check it as described in
`docs/verification.md`.

## Version (Community Edition)
The GCC image identifies itself on the boot screen ("System Initializing..."): text row 5 shows
"ME3000SP Community Edition", the bottom-right corner for example "CE 4.0  2026-12-14" (version,
build date), and text row 6 "based on Sofar V3.64".
- **Version number:** `gcc/version.h`, `#define ME3K_CE_VERSION "4.0"`: edit this one line to release
  a new version (`ME3K_CE_NAME` holds the edition name).
- **Display time:** the same as the original "System Initializing..." screen (about 1 s); no
  delay is added.
- **Build date:** the compile date of `gcc/port/ce_banner.c` (`__DATE__`, shown as yyyy-mm-dd).
  `tools/gccbuild.py` recompiles that file on every new day and whenever version.h changes; with
  CMake/Ninja touch `gcc/port/ce_banner.c` (or do a clean build) to refresh the date.
- Code: `CE_DrawBootBanner()` in `gcc/port/ce_banner.c`, called from the boot message in
  `src/app/lcd.c`.
- This is a deliberate difference from V360. In release CE 1.0 it is the only one
  `emucompare` shows; the later differences are in `CHANGELOG.md`.

## Known weaknesses of the original, kept on purpose
- **DSP update can hang** (`DspUpg_Start`, 0x4F630): after the DSP accepted the start frame, the
  firmware sends the id and waits for the answer with `OSSemPend(g_semInternalLinkRx, tmo, &err)`
  where `tmo` is never assigned. In the original it is r8, which is 0 on that path (Task06 ->
  FwUpdate_Xmodem -> Dsp_Update -> DspUpg_Start never write r8, uC/OS starts tasks with r8 = 0), and
  0 means "no timeout". If the DSP falls silent at exactly that point, the UI task (Task06) blocks
  for good and the front panel freezes. Other DSP link waits use 100 ticks, so this is most likely
  an oversight in the original. The GCC build keeps 0 (decided 2026-11-29: behave like the
  original); a finite timeout would make the update fail with error 4 instead.

## Status of the CE 1.1 source (2026-11-30)
- Image 348,768 bytes (then the pinned constants and the marker were its end, so the size did
  not change with the code; 355,112 from 2026-12-06, 383,224 from 2026-12-09, see Flash above). App
  code 230,713 bytes with the Community Edition's functions, library 6.5 KB (own `mktime`),
  20,385 bytes free below the constants.
- `flashcheck.py` clean, `uninitcheck.py` 0 open. Compared with the build before each change,
  not with Sofar's image: see `docs/verification.md`.
- `mktime` is our own from CE 1.1 (UTC, no time zone); its day count was checked for the years
  1970 to 2099.

## Status of release CE 1.0
In `docs/initial_decompilation/gcc-port.md` (image, checks against Sofar's image, the faults the
pre-flash review found, library and timing differences).

## Bug of the original, fixed
- **LCD panel detection** (`Gpio_Init`, 0x572F8): P0.6 (LCD /RD) is switched to input and read
  about 3 us later, with only the internal pull-up raising the line; the result
  (`g_lcdPanelType`) selects the panel variant in `LCD_InitController` (column offset 0 or 24,
  contrast voltage 0x118 or 0x137, bias 2 or 3). On the older board seen the pin still reads low
  (its boot loader v1 has just driven it low; v2 leaves it an input with pull-up), so
  the wrong variant is used: picture 72 pixels to the right, screen almost black. Seen with the
  vendor's 3.x firmware and with the first GCC build. The GCC build waits 50 ms (`Delay1ms` x
  50; the first fixed build used 10 ms, which was enough on the inverter) before the read. Confirmed on
  the inverter. The value can be read over RS485: Modbus holding register 0x1264 (0 = old screen,
  v1; 1 = new screen, v2: `LCDPANEL_OLD_V1` / `LCDPANEL_NEW_V2` in `include/me3k_enums.h`).
  Community Extras -> System Information shows it as *Screen setup* v1 / v2 (up to CE 1.6 "HW sub-revision").
  In depth: [docs/two-bugs-in-depth.md](../../docs/two-bugs-in-depth.md#the-dark-shifted-picture).

## Before flashing
What the application and the boot loader share (the boot loader is Sofar's and not in the
firmware package; its behaviour: [docs/bootloader.md](../../docs/bootloader.md)):
- The application does not validate the update file. The update (menu "Software Update",
  "Update(PCS)"; it shows "Start Update") needs the SD card, looks for
  `/ES3000firmware/ARM.hex` first and `ARM.bin` second (boot loader v1 reads only `ARM.hex`, v2 `ARM.bin` first, so the packages ship both; no stale file of another version on the card), writes
  0xAA to EEPROM 0x2000 / 0x6000 and lets the watchdog reset the device; the boot loader does the
  rest. Before that it tries to update both DSPs from `DSPM` / `DSPS` `.hex` / `.bin` in the same
  folder. (From CE 1.1 a running Community Edition offers to skip them when the ARM file is a
  Community Edition image and both DSPs already run its DSP version, `CE_Update_Start`; when no
  DSP update follows, the battery current is set to 0 A first, `CE_BatteryIdleBeforeReset`.)
- Both boot loaders start the image without any check. v1 writes 0x55 to EEPROM
  0x2000 (and 0x2010) before that; v2 leaves it to the application and starts a
  10 s watchdog. **So the application must write 0x55**, else v2 would install the card
  again at every start. Sofar's does it at once in `Settings_LoadAll`; the Community Edition after
  45 s of running (`CE_UpdMark_Step`; the home screen counts down "Keep SD card in") if the boot loader is 2.0 by its CRC-32 (`CE_BootKind`: three builds) and the mark is
  0xAA, else at once (with 0xA5 a restart makes 2.0 erase the application); and as Sofar's before the daily restart. An update that does not finish leaves 0xAA and is repeated at every
  start. An image that faults: with v1 it is started every time (way out: SWD or ISP); with
  v2 the card is installed again, as long as it faults, or hangs before Timer3 feeds the
  watchdog, before that write.
- Same in both images: vector table at 0x18000 (initial SP 0x10008000, handlers), `SCB->VTOR`
  set in SystemInit, the jump into the boot loader (`ldr sp,[r0]; ldr pc,[r0,#4]` with r0 = 0).
- Different by construction: the reset handler (GCC start-up instead of armlib `__main`; it
  recreates the same initial RAM), the main stack (0x10008000 downwards instead of 0x400 bytes
  below 0x10007E00: more room), the heap (newlib, in RAM the original left unused).
Have a recovery path that does not depend on the application: an SWD probe, or the LPC1768 ISP
serial loader, and the original `ARM.bin` on a second SD card.
