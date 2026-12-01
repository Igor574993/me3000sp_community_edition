# Free-toolchain build of the ME3000SP application (arm-none-eabi-gcc)

Builds a complete application image (`ARM.bin`, loaded at 0x18000 behind the bootloader) from
`firmware\src` with the free Arm GNU Toolchain. The goal is the same behaviour as the original V360
`ARM.bin`; the code is GCC's, not byte-identical (armcc 5 is not used). 
Up to release 1.0 (tag `v1.0`) the same source, compiled with armcc 5, gave Sofar's binary almost 1:1.
From 1.1 that is no longer kept up: the source may differ from Sofar's image, and what is said
below about the armcc build describes 1.0 (see `docs/building.md`, "Rules for source changes").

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
  Edition's own code `ce_*.c`). At release 1.0 the armcc build of `src\` was unaffected
  (`verify.py` MATCHed): the source changes for GCC were guarded with `#ifndef __CC_ARM` or
  were macros that expand to nothing for armcc. From 1.1 new changes are no longer guarded.
- **Flash**: vector table at 0x18000 (same entries, by name); GCC code below 0x59DCA; the
  original constant data 0x59DCA..0x6D238 byte for byte at its original address (fonts, menu
  texts, tables - pointers between them stay valid; the 13 code pointers in it, the battery
  wizard table, are relocated symbols). The C library and the RAM init images sit in the free end
  of the code area, so the image ends right after the constants, with the 32-byte Community
  Edition marker at 0x6D240 (`gcc/version.h`; 8 bytes of 0xFF before it): 348,768 bytes
  (348,728 at release 1.0, which has no marker), shorter than the
  original (354,508), and the boot loader programs no flash sector the original did not use.
- **RAM**: every data symbol of `symbols.txt` keeps its original address (`gen\symbols.ld`), and
  the startup code recreates the original initial RAM contents (decompressed scatter-load data
  of ARM.bin) and zero regions exactly. The runtime's own variables (newlib, FatFs statics) and
  the heap use RAM the original left unused.
- **C library**: newlib-nano (integer printf covers every format the firmware uses: `%d %i %s
  %c %X %%` with widths); `MemCopy` / `__2sprintf` (armlib names) are aliased to memcpy / sprintf.
  `mktime` is our own (`gcc/port/mktime.c`): the library's version reads the TZ variable and
  pulls a time-zone parser (sscanf, strtoul, getenv, about 8 KB) into the image, which can
  never run without an environment. Same seconds for the same date.
- **Free space**: the application code, then the C library and the `.data` init image, must
  end below the pinned constants at 0x59DCA. `gccbuild --link` prints what is left
  ("free below the constants", summed over all regions, and the part of it that is one block
  at the end); about 18 KB in the 1.2 source.
- **Optimisation**: `-Og` (`-O0` does not fit the 512 KB flash: 347 KB of code). Extra flags keep
  the armcc -O0 semantics the sources rely on: `-fno-strict-aliasing -fwrapv
  -fno-delete-null-pointer-checks -fno-aggressive-loop-optimizations -fno-common`, and
  `-ftrivial-auto-var-init=zero`: a local that is read before it is written is 0 instead of
  undefined, so the compiler can never invent a value or drop code for that reason (the
  original had a stack / register leftover there; known cases use the original's value).
- **Optimisation per file**: `-Og` for the recovered source. The Community Edition's own files
  (`gcc/port/ce_*.c`) are new code and are built `-Os`; `flashcheck`'s optimiser check does not
  compare them (it reports them as `opt-skip`). From 1.1 the files listed in `gcc/size_opt.txt`
  (non-critical pages and reports of the recovered source) are built `-Os` as well; they stay
  in the optimiser check. The rules for that list are in the file and in
  `docs/verification.md`, "Files built for size".
- **Unused code**: the link uses `--gc-sections` (from 1.1): functions nothing refers to are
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
| `uninitcheck.py` | scalar locals that can be read before they are written (GCC drops such code without a warning: `-Wuninitialized` did not report the LCD_Icon640CE case); reviewed cases in `config/uninit_reviewed.txt` |
| `protomismatch.py` | declarations that do not match the definition in another file, by the compiler's own type system (LTO link, diagnostics only); DANGER = a wider value passes through a narrower type |
| `iocompare.py IMAGE [--sd --keys ...]` | both images in the emulator: every hardware register write (clock, pins, UART, timers, CAN, SSP, watchdog, NVIC enables and priorities, SCB) and every DSP link frame, compared per register |
| `stackcheck.py` | static stack depth per task (pessimistic for function pointers) |

## Source fixes for GCC and undefined behaviour (behaviour of the original kept)
The fixes of release 1.0. All are guarded with `#ifndef __CC_ARM` / `#ifdef __CC_ARM` or done
so that armcc output is unchanged (at 1.0 `verify.py` was MATCH / NEAR / SAME for every
file). Found with
`-Wall -Wextra -Warray-bounds=2 -Wmaybe-uninitialized -Wformat-overflow=2 ...` at `-O2`, the
tools above and a look at the original machine code for each case.

| Where | Undefined behaviour | Fix (value of the original) |
|---|---|---|
| `util_bcd.c` MemCmp, `sys_1bc.c` Bcd_AnyInvalid | non-void function falls off the end | `return 0` (armcc left the loop counter, 0, in r0). MemCmp was the cause of the wrong clock in the first emulator run |
| `nvic_setprio.c` | same | `return 3` (last r0); result unused |
| `ee_misc.c` Rtc_ReadClock | same, failure path | `return 1`; the original returns garbage here, the only caller ignores it |
| `hex_parse.c` AsciiToHexNibble | `v` unset for a non-hex character | `v = c` (the original keeps v in r0, which still holds c) |
| `dspupg_hex.c` DspUpg_Start | `tmo` never set | `tmo = 0`: in the original it is r8, never written since Task06 started (task contexts start with r8 = 0), i.e. OSSemPend without timeout |
| `wizard_num.c` (4x), `lpc17xx_timer.c`, `lpc17xx_uart.c` UART_IntConfig | variable unset on a `switch` path that cannot be reached (all table entries / arguments valid) | `= 0` |
| `menu_apply.c` BatSet_t, `menu_pcc.c` PccView_t | extern object declared smaller than the real one (0x44 / 0x51 bytes), accessed past the declared end | declared with the real size (trailing padding; member offsets unchanged) |
| `bmscan_type5.c` | `m.d0[4]`, `m.d0[5]` index past a 4-byte array | GCC: the same bytes by name (`m.unk8`, `m.unk9`) |
| `test_values.c` | the loop clears `sizeof(array)` halfwords per row: 360 bytes from g_energyStats on, past its end | GCC: the same stores through a pointer the compiler cannot bound (plus `-fno-aggressive-loop-optimizations` for all files) |
| 6 CSV / log writers | `memcpy(buf, "literal", sizeof buf)` reads 2-3 bytes past the literal | `ME3K_COPY_LIT`: armcc unchanged, GCC `strncpy` (the bytes after the terminator are zero instead of whatever followed the literal; never read) |
| `sys_info_pages.c` | `sprintf` of "%d%%(off-grid) %d%%(on-grid)" needs 29 bytes in `buf[28]` for two 3-digit depths | GCC: `snprintf` (identical output for every value the menu allows, 0..80) |
| `mmc_sd.c`, `xmodem.c` | (not UB) empty delay loops an optimiser deletes | `ME3K_SPIN()`: nothing for armcc, a compiler barrier for GCC |
| `system_LPC17xx.c` | (link) `SystemFrequency` defined twice in effect | `extern`: it lives in the original RW data at 0x2007C004 |

Reviewed, no change needed:
- 45 casts of byte buffers to `u16 *` / `u32 *` (`-Wcast-align`): every one points to a word-aligned
  address (pinned globals at aligned addresses, a buffer at +8 of an aligned struct, GCC aligns
  local char arrays to words); the Cortex-M3 would also accept single unaligned LDR/STR.
- `sprintf(buf, table_text)` with a non-literal format: the menu texts contain no `%`.
- `%0.2d`: the `0` flag is ignored with a precision in both C libraries.
- Calls through declarations that disagree with the definition (`protocheck.py`): 4, all with
  the result unused or extra arguments ignored.

## Version (Community Edition)
The GCC image identifies itself on the boot screen ("System Initializing..."): text row 5 shows
"ME3000SP Community Edition", the bottom-right corner for example "v1.2 2026-11-30" (version,
build date).
- **Version number:** `gcc/version.h`, `#define ME3K_CE_VERSION "1.2"`: edit this one line to release
  a new version (`ME3K_CE_NAME` holds the edition name).
- **Display time:** the same as the original "System Initializing..." screen (about 1 s); no
  delay is added.
- **Build date:** the compile date of `gcc/port/ce_banner.c` (`__DATE__`, shown as yyyy-mm-dd).
  `tools/gccbuild.py` recompiles that file on every new day and whenever version.h changes; with
  CMake/Ninja touch `gcc/port/ce_banner.c` (or do a clean build) to refresh the date.
- Code: `CE_DrawBootBanner()` in `gcc/port/ce_banner.c`, called from the boot message in
  `src/app/lcd.c` under `#ifndef __CC_ARM`, so the armcc build (byte-exact check) is unchanged.
- This is a deliberate difference from V360. In release 1.0 it is the only one
  `tools/emucompare.py` shows; the differences of the 1.1 source are in `CHANGELOG.md`.

## Known weaknesses of the original, kept on purpose
- **DSP update can hang** (`DspUpg_Start`, 0x4F630): after the DSP accepted the start frame, the
  firmware sends the id and waits for the answer with `OSSemPend(g_semInternalLinkRx, tmo, &err)`
  where `tmo` is never assigned. In the original it is r8, which is 0 on that path (Task06 ->
  FwUpdate_Xmodem -> Dsp_Update -> DspUpg_Start never write r8, uC/OS starts tasks with r8 = 0), and
  0 means "no timeout". If the DSP falls silent at exactly that point, the UI task (Task06) blocks
  for good and the front panel freezes. Other DSP link waits use 100 ticks, so this is most likely
  an oversight in the original. The GCC build keeps 0 (decided 2026-11-29: behave like the
  original); a finite timeout would make the update fail with error 4 instead.

## Status of the 1.1 source (2026-11-30)
- Image 348,768 bytes (the pinned constants and the marker are its end, so the size does not
  change with the code). App
  code 230,713 bytes with the Community Edition's functions, library 6.5 KB (own `mktime`),
  20,385 bytes free below the constants.
- `flashcheck.py` clean, `uninitcheck.py` 0 open. Compared with the build before each change,
  not with Sofar's image: see `docs/verification.md`.
- `mktime` is our own from 1.1 (UTC, no time zone); its day count was checked for the years
  1970 to 2099.

## Status of release 1.0 (2026-11-29, after the pre-flash review)
- Image: `gcc/build/Og/islands/ARM.bin`, 348,728 bytes. App code 228 KB, library 15.6 KB.
- armcc side unchanged: 1377 exact + 17 NEAR + 30 SAME of 1424 functions.
- `flashcheck.py`: all clean (vectors, assembly port + SVC table, islands, optimiser check, no
  trap instructions). `uninitcheck.py`: 0 open (4 reviewed). `iocompare.py` (60 s, SD card, 21
  keys): 664 registers with identical write sequences, 148 of 148 DSP frames identical, for the
  islands and the plain image. `emucompare.py`: screens and EEPROM identical apart from the boot
  banner (a frame caught mid-redraw can differ).
- Found and fixed by the review: `LCD_Icon640CE` (index never set: GCC dropped the table read and
  drew the icon blank), `ILink_Req*` wrappers declared with `u8` for a buffer pointer, `ByteSum`
  declared as returning `u8` (16-bit checksum of the DSP update start frame), the image reaching
  one flash sector further than the original.
- Library differences checked: `mktime` gives the same result as armlib for 300 random dates
  (also with garbage in the unset `tm_isdst`); `memcmp` is only compared with 0; `sprintf` uses
  more stack (measured task stack use stays below a third of every stack).
- Timing: software delays are the original code in the islands image; loop-count timeouts
  compiled by GCC are within 10 % (XMODEM byte wait 56 ms vs 62 ms).
- Hardware: installed and running on one inverter (v1 screen).

## Bug of the original, fixed
- **LCD panel detection** (`Gpio_Init`, 0x572F8): P0.6 (LCD /RD) is switched to input and read
  about 3 us later, with only the internal pull-up raising the line; the result
  (`g_lcdPanelType`) selects the panel variant in `LCD_InitController` (column offset 0 or 24,
  contrast voltage 0x118 or 0x137, bias 2 or 3). With the v1 screen the pin still reads low, so
  the wrong variant is used: picture 72 pixels to the right, screen almost black. Seen with the
  vendor's 3.x firmware and with the first GCC build. The GCC build waits 50 ms (`Delay1ms` x
  50; the first fixed build used 10 ms, which was enough on the inverter) before the read, under `#ifndef __CC_ARM`; the armcc build is unchanged. Confirmed on
  the inverter. The value can be read over RS485: Modbus holding register 0x1264.

## Before flashing
What the application and the boot loader share (the boot loader itself is not in the firmware
package, so what it checks is unknown):
- The application does not validate the update file. The update (menu "Software Update",
  "Update(PCS)"; it shows "Start Update") needs the SD card, looks for
  `/ES3000firmware/ARM.hex` first and `ARM.bin` second (the packages therefore ship `ARM.hex` next to `ARM.bin`; no stale `ARM.hex` of another version on the card), writes
  0xAA to EEPROM 0x2000 / 0x6000 and lets the watchdog reset the device; the boot loader does the
  rest. Before that it tries to update both DSPs from `DSPM` / `DSPS` `.hex` / `.bin` in the same
  folder: leave those files out unless a DSP update is wanted. (From 1.1, with no DSP file on
  the card, the battery current is set to 0 A first: `CE_BatteryIdleBeforeReset`.)
- A running application writes 0x55 to EEPROM 0x2000 early at start-up ("image valid").
  Presumably an image that never gets that far leaves 0xAA there and the boot loader flashes
  again from the card at the next reset - not confirmed.
- Same in both images: vector table at 0x18000 (initial SP 0x10008000, handlers), `SCB->VTOR`
  set in SystemInit, the jump into the boot loader (`ldr sp,[r0]; ldr pc,[r0,#4]` with r0 = 0).
- Different by construction: the reset handler (GCC start-up instead of armlib `__main`; it
  recreates the same initial RAM), the main stack (0x10008000 downwards instead of 0x400 bytes
  below 0x10007E00: more room), the heap (newlib, in RAM the original left unused).
Have a recovery path that does not depend on the application: an SWD probe, or the LPC1768 ISP
serial loader, and the original `ARM.bin` on a second SD card.
