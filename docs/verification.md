# Verification

There are two separate questions, answered by different tools. All tools are in
`firmware/tools`; run them from `firmware/` as `.\t <tool>` or `./tb <tool>`.

## 1. Is the source the original firmware?

*This section describes release 1.0 (tag `v1.0`). From 1.1 the source is no longer kept
byte-identical with Sofar's image, and `verify` is not part of the checks any more; `v1.0` is
the reference for the comparison below.*

`verify` compiles every function with the compiler the vendor used (ARM Compiler 5.06u7, `-O0`)
and compares the machine code with the original `ARM.bin`.

| Result | Functions | Meaning |
|---|---|---|
| MATCH | 1377 | byte-identical |
| NEAR | 17 | same size, differs only in which register holds a value; proven equivalent by `regmap` |
| SAME | 30 | other instruction choice; tested equivalent by `equiv` on fuzzed inputs |
| total | 1424 | |

The status of a NEAR / SAME function is the comment above its definition (`NOT 1:1 (...)`,
`NO BIN MATCH, SAME EFFECT (...)`). Needs the vendor compiler; see `firmware/README.md`.

## 2. Does the GCC image behave like the original?

GCC produces different machine code, so this is checked by comparison, not by identity.

| Check | What it compares | Result for 1.0 |
|---|---|---|
| `flashcheck` | image size; vector table by handler name; the assembly of the RTOS port byte by byte; the islands; each function at `-O0` against `-Og` (calls, global references or loops the optimiser dropped); trap instructions; functions that run off their end; function sizes | clean |
| `uninitcheck` | local variables that can be read before they are written | 0 open, 4 reviewed |
| `protomismatch` | declarations that differ from the definition in another file | 55 fine, 36 reviewed (every value fits the narrower type) |
| `iocompare` | both images in the emulator: every write to a hardware register (clock, pins, UARTs, timers, CAN, SSP, watchdog, interrupt enables and priorities) and every frame sent to the DSP | 664 registers and 148 of 148 frames identical |
| `emucompare` | both images in the emulator with the same key presses: screens, LEDs, serial and CAN traffic, EEPROM content | identical apart from the boot banner |
| `equivimg` | each function of both images on the same fuzzed inputs | about 1,250 functions; 42 flagged, each explained in `firmware/gcc/EQUIVIMG_STATUS.md` |
| `stackcheck` and a measured run | stack use per task | below a third of every stack |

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

`build.cmd` / `build.sh` run the first GCC steps (`gccbuild` twice, `flashcheck`, `uninitcheck`).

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
32 changed on purpose, the rest harness limits) is in `firmware/gcc/EQUIVIMG_STATUS.md`.

State of the files listed at 1.1: 30 files, no warning from the optimiser-dependent checks;
69 functions compared with Sofar's code, 64 the same, 4 flagged as before the change (each
explained in `firmware/gcc/EQUIVIMG_STATUS.md`), 1 newly flagged and explained there
(`Energy_DrawPage`); 247 screens in four tours (System Information, Energy Statistic, Event
List, home pages; Timing editor; PCC menu; auto test with the country set to Italy) identical
to the build before, as were the EEPROM and the SD card contents; the replies to Sofar
functions 0x62 / 0x63 identical; 664 hardware registers written with identical values.

## What is not proven

- **Hardware experience is one inverter** (V1 hardware): the image was installed from the SD
  card and runs there. That is not a test of every function. The emulator models the LPC1768
  peripherals, a DSP and a battery as far as the firmware uses them; it is not the device. It
  did not show the LCD panel detection bug (a pin level that depends on time), which was
  found on that inverter.
- **Timing** is only compared where it was measured: the busy-wait delays (original code in the
  islands layout), the XMODEM byte wait (56 ms against 62 ms). Interrupt latency and task timing
  differ slightly because the code is different.
- **The boot loader** has not been seen. See [flashing.md](flashing.md).
- **Paths the emulator does not reach**: fault handling of the real power stage, rare DSP
  errors, CAN batteries other than the simulated Pylontech, the firmware update of the DSPs.
- The differential tests are tests, not proofs.
