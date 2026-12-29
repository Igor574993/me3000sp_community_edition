# The GCC port of release CE 1.0

How the recovered source was made into a complete image with the free Arm GNU Toolchain, and how
that image was checked against Sofar's. Part of the [initial decompilation](README.md). How the
image is built today is in [firmware/gcc/README.md](../../firmware/gcc/README.md); how a change
is checked today is in [verification.md](../verification.md).

## Why a second compiler

The vendor's compiler proves the source (see [the verifier](README.md#4-the-verifier)), but under
the MDK-Lite licence it cannot link a complete image, and it is not free. GCC produces other
machine code, so the byte comparison does not carry over: the GCC image had to be shown to
**behave** like the original instead.

## One source, two compilers (up to CE 1.0)

Up to release CE 1.0, `firmware/src` was shared by both: built with armcc it reproduced Sofar's
image function by function, which was the proof that the source is the original, and every
change for GCC was made so that the armcc output stayed the same:

- under `#ifndef __CC_ARM` / `#ifdef __CC_ARM`, or as macros that expand to nothing for armcc
  (`ME3K_SPIN()`, `ME3K_COPY_LIT()` in `gcc/compat.h`);
- `gcc/compat.h` is a forced include that maps the few armcc keywords (`__svc`, `__nop`,
  `__inline`, `__declspec(noreturn)`, `__dsb` / `__isb`);
- after every such change `verify` had to stay MATCH / NEAR / SAME for every file.

From CE 1.1 the GCC image is the only product, new changes are no longer guarded, and the guards
that exist stay where they are: they mark what differs from the original.

## Building an image around the original's data

`gcc_gen` (still part of every build) writes `gcc/gen` from the original image and
`config/symbols.txt`:

- the original constant data (0x59DCA..0x6D238: fonts, menu texts, tables) is placed byte for byte
  at its original address, so pointers between those tables stay valid; the 13 code pointers in
  it are relocated symbols;
- every data symbol keeps its original RAM address, and the start-up code recreates the original
  initial RAM contents (the decompressed scatter-load data) and zero regions;
- ten small blocks of original machine code stay at their original addresses ("islands": the
  bit-banged EEPROM and clock chip access, the LCD bus cycle, the busy-wait delays, the idle
  loop), with their calls relocated. Their timing is exactly the original's, and the emulator,
  which places shortcuts at these functions, runs the image without any change.
  (That was CE 1.0. Since CE 4.3 there are no such blocks: all code is compiled, the delay loop is inline assembly.)

## Source fixes for GCC and undefined behaviour

The fixes of release CE 1.0. All are guarded with `#ifndef __CC_ARM` / `#ifdef __CC_ARM` or done
so that armcc output is unchanged (at CE 1.0 `verify` was MATCH / NEAR / SAME for every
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
- Calls through declarations that disagree with the definition (`protocheck`): 4, all with
  the result unused or extra arguments ignored.

## The checks against the original

GCC deletes code that depends on an uninitialised variable without a warning, and it is free to
reorder or drop what armcc at `-O0` kept. So the CE 1.0 image was compared with Sofar's in several
independent ways (the tools are in `firmware/tools` and are still used today, now against the
previous build):

| Check | What it compares | Result for CE 1.0 |
|---|---|---|
| `flashcheck` | image size; vector table by handler name; the assembly of the RTOS port byte by byte; the islands; each function at `-O0` against `-Og` (calls, global references or loops the optimiser dropped); trap instructions; functions that run off their end; function sizes | clean |
| `uninitcheck` | local variables that can be read before they are written | 0 open, 4 reviewed |
| `protomismatch` | declarations that differ from the definition in another file (the matching decompilation declared callees per file as armcc needed them) | 55 fine, 36 reviewed (every value fits the narrower type) |
| `iocompare` | both images in the emulator: every write to a hardware register and every frame sent to the DSP | 664 registers and 148 of 148 frames identical |
| `emucompare` | both images in the emulator with the same key presses: screens, LEDs, serial and CAN traffic, EEPROM content | identical apart from the boot banner |
| `equivimg` | each function of both images on the same fuzzed inputs | about 1,250 functions; 42 flagged, each explained in [EQUIVIMG_STATUS.md](../../firmware/gcc/EQUIVIMG_STATUS.md) |
| `stackcheck` and a measured run | stack use per task | below a third of every stack |

Two real defects of the first GCC image were found only by these checks, not by comparing
screens (`LCD_Icon640CE`, the `ILink_Req*` / `ByteSum` declarations; below). As a net, the build
also zero-initialises locals (`-ftrivial-auto-var-init=zero`).

## Status of release CE 1.0 (2026-11-29, after the pre-flash review)

- Image: `gcc/build/Og/islands/ARM.bin`, 348,728 bytes. App code 228 KB, library 15.6 KB.
- armcc side unchanged: 1377 exact + 17 NEAR + 30 SAME of 1424 functions.
- `flashcheck`: all clean (vectors, assembly port + SVC table, islands, optimiser check, no
  trap instructions). `uninitcheck`: 0 open (4 reviewed). `iocompare` (60 s, SD card, 21
  keys): 664 registers with identical write sequences, 148 of 148 DSP frames identical, for the
  islands and the plain image. `emucompare`: screens and EEPROM identical apart from the boot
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

The first run on the inverter found one more fault, invisible in the emulator because it depends
on time: the LCD panel detection of the original reads a pin too early (see "Bug of the
original, fixed" in [firmware/gcc/README.md](../../firmware/gcc/README.md)).
