# Verification

There are two separate questions. The tools are in `firmware/tools`; run them from
`firmware/` as `.\t <tool>` or `./tb <tool>`.

## 1. Is the source the original firmware?

Up to release CE 1.0 this was proven function by function with the vendor's compiler: every function
of Sofar's V3.60 image is reproduced, 1377 of 1424 byte for byte, the rest proven or tested
equivalent. That proof belongs to the [initial decompilation](initial_decompilation/README.md)
and to the tag `v1.0`; from CE 1.1 the source differs from Sofar's on purpose and the proof is no
longer part of the checks.

## 2. Does the GCC image behave like the original?

GCC produces different machine code, so this is checked by comparison, not by identity. For
release CE 1.0 the image was compared with Sofar's; the results are in
[initial_decompilation/gcc-port.md](initial_decompilation/gcc-port.md#the-checks-against-the-original).
From CE 1.1 each change is compared with the previous build.

| Check | What it compares |
|---|---|
| `flashcheck` | image size; vector table by handler name; the assembly of the RTOS port byte by byte; the islands; each function at `-O0` against `-Og` (calls, global references or loops the optimiser dropped); trap instructions; functions that run off their end; function sizes |
| `uninitcheck` | local variables that can be read before they are written (reviewed cases: `firmware/config/uninit_reviewed.txt`) |
| `protomismatch` | declarations that differ from the definition in another file (reviewed cases: `firmware/config/proto_reviewed.txt`) |
| `iocompare` | two images in the emulator: every write to a hardware register (clock, pins, UARTs, timers, CAN, SSP, watchdog, interrupt enables and priorities) and every frame sent to the DSP |
| `emucompare` | two images in the emulator with the same key presses: screens, LEDs, serial and CAN traffic, EEPROM content |
| `equivimg` | each function of the image against Sofar's code on the same fuzzed inputs (`firmware/gcc/EQUIVIMG_STATUS.md`) |
| `stackcheck` and a measured run | stack use per task. `stackcheck`: the deepest call path of each task from the disassembly (function pointers resolved by what the source stores in them), plus the deepest interrupt, which runs on the same stack: it must fit. It also shows a rarer chain of nested interrupts (a warning) and all of them nested (the bound). `releasetest` paints the task stacks in the emulated machines of the image under test (its own stack layout) and prints the highest use at the end of a run; with the deepest interrupt it must fit |
| `releasetest` | the functional tests of a release in the emulator: start, RS485, battery, cell protections, Cell Temp Protection, Force charge at SOC, display, update, the warning before an update, the check of the firmware files, the battery's protection messages, the SD card log lines, the restart reason, Run Once Mode, Timing Mode menu, daily restart, RS485 going dead (interrupts placed in the order that kills it in V3.60), the RS485 statistics page, the fast reply and the requests answered later, tasks blocking each other (`stuck`), the DSP exchange after updates (`service`), long texts in every language, Soft charge and its ends, energy counters, EPS, CAN 0x305 Values, the Wi-Fi Module screen against an emulated module, Stack Details and Per-Module Details, the per-module registers over Modbus (`releasetest.py` lists every group) |
| `lockstep` | the emulator itself: its fast execution (code translated into Python) against its plain interpreter, side by side with the image under test, and with random programs; each special form of the random programs (calls and their returns, a branch in an IT block, TBB / TBH, LDR pc, BASEPRI, SVC, constant addresses) must run often enough, and a deliberately wrong translation of each must be found. Also a group of `releasetest` |
| `eebuscut` | two users of the bus of the EEPROM and the clock chip at the same time (a task or an interrupt cuts another task's transfer at every point): the image's own routines on a model of both chips; the emulator does these routines in one go and cannot show it |
| `abcheck` | a change to the emulator meant to change no result (speed): `releasetest` groups with the clock fixed (`ME3K_FIXED_CLOCK`), every slice and the end state of every machine compared with a recorded run |
| `samebin` | for a change that must not alter the code (names, declarations, comments): is `ARM.bin` byte-identical to the build of a commit? |
| `stateflags` | the declarations of the field blocks (`g_stateFlags`, `g_sysFlags`, `g_invStatus`, `g_bms`) against their documents in `firmware/docs/`; the bit-field bytes of `g_stateFlags` (written by the timer interrupt or by several tasks) are written by tasks only through `SF_SET` (a critical section), and the four bytes of `g_sysFlags` only through `SYSF_Bn_SET` / `SysFlags_Write` (each mask checked against its byte and bit) |

`uninitcheck` and the `-O0` / `-Og` comparison exist because GCC deletes code that depends on an
uninitialised variable without any warning. Two real defects of the first GCC image were found
only by these checks, not by comparing screens. As a net, the build also zero-initialises
locals (`-ftrivial-auto-var-init=zero`).

### After every source change

```
.\t gccbuild --opt O0
.\t gccbuild --opt Og --link
.\t flashcheck
.\t uninitcheck
.\t protomismatch
.\t gccloops --opt Og
.\t iocompare gcc\build\Og\islands\ARM.bin --ref <previous ARM.bin> --seconds 60 --sd --keys ok,down,ok,back
.\t emucompare gcc\build\Og\islands\ARM.bin --ref <previous ARM.bin> --seconds 20 --keys ok,down,ok,back
.\t equivimg gcc\build\Og\islands\me3k.elf --jobs 4        (long)
```

`iocompare` and `emucompare` compare with Sofar's image by default. Since the Community
Edition behaves differently on purpose in more and more places, the useful comparison from
1.1 on is with the previous build (`--ref`): a change that is not meant to alter behaviour
must give identical results. `iocompare` runs both images with the same fixed clock and the
same fixed PV power, so two runs of the same image are identical to the last register write.
`emucompare` does not: the emulator takes the time and the PV power from the host's clock, so
a screen or a power value can differ when a minute has passed between the two runs; run it
again before looking for a cause. `equivimg` still compares each function with Sofar's code;
compare its verdicts with those of the previous build.

`build.cmd` / `build.sh` run the first GCC steps (`gccbuild` twice, `flashcheck`, `uninitcheck`, `stackcheck`, `stateflags`).

A change that is not meant to alter the code at all (a rename, a moved declaration, a comment)
is checked with `.\t samebin` alone: it builds the last commit and the working tree and compares
the two images byte for byte. After a rename of data, run `.\t gcc_gen` first.

### Files built for size

A file may be added to `firmware/gcc/size_opt.txt` (built `-Os`) when it is not needed for
the start-up, the home screen, the periodic tasks, the battery and DSP handling or the way to
"Software Update". For every file added:

1. Compile it at `-Os` with the full warning set (`-Wall -Wextra -Warray-bounds=2
   -Wstringop-overflow=4 -Wformat=2 -Wformat-overflow=2 -Wmaybe-uninitialized
   -Wstrict-aliasing=1 -Wstrict-overflow=2 -Wnull-dereference -Waggressive-loop-optimizations`
   and the like) and look at every warning.
2. `flashcheck` (its optimiser check compares the `-O0` code of every function with the
   shipped code: lost calls, lost references to globals, lost loops), `uninitcheck`,
   `gccloops`.
3. `equivimg` for every function of the file: the verdict must be the same as before the
   change; look at the machine code for every function that changes.
4. `emucompare --ref` with a key sequence that opens the pages the file draws: every screen
   and the EEPROM must be identical. `iocompare --ref`: identical.
5. Stack depth of the affected paths before and after.

The complete run of `equivimg` for the released 1.1 image (1,247 functions, 100 flagged:
32 changed on purpose, the rest harness limits) is in `firmware/gcc/EQUIVIMG_STATUS.md`, kept as
the record of the port; it has not been run on later images, whose changes it would list too.

State of the files listed at CE 1.1: 30 files, no warning from the optimiser-dependent checks;
69 functions compared with Sofar's code, 64 the same, 4 flagged as before the change (each
explained in `firmware/gcc/EQUIVIMG_STATUS.md`), 1 newly flagged and explained there
(`Energy_DrawPage`); 247 screens in four tours (System Information, Energy Statistic, Event
List, home pages; Timing editor; PCC menu; auto test with the country set to Italy) identical
to the build before, as were the EEPROM and the SD card contents; the replies to Sofar
functions 0x62 / 0x63 identical; 664 hardware registers written with identical values.

## What is not proven

- **Hardware experience is two inverters**, one of each revision. Almost all
  functions have been used there, and updates in both directions. The emulator models the LPC1768
  peripherals, a DSP and a battery as far as the firmware uses them; it is not the device. It
  did not show the LCD panel detection bug (a pin level that depends on time), which was
  found on the older one ([two bugs in depth](two-bugs-in-depth.md#the-dark-shifted-picture)).
- **Timing** is only compared where it was measured: the busy-wait delays (original code in the
  islands layout), the XMODEM byte wait (56 ms against 62 ms). Interrupt latency and task timing
  differ slightly because the code is different.
- **The boot loader** is not emulated (the emulator has a stand-in that only restarts). Its
  behaviour was read from the flash of two inverters, one of each revision, and from two more builds that owners
  shared: [bootloader.md](bootloader.md).
- **Paths the emulator does not reach**: fault handling of the real power stage, rare DSP
  errors, CAN batteries other than the simulated Pylontech, the firmware update of the DSPs.
- The differential tests are tests, not proofs.
