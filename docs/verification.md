# Verification

There are two separate questions, answered by different tools. All tools are in
`firmware/tools`; run them from `firmware/` as `.\t <tool>` or `./tb <tool>`.

## 1. Is the source the original firmware?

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
.\t verify                                   (needs the vendor compiler)
.\t gccbuild --opt O0
.\t gccbuild --opt Og --link
.\t flashcheck
.\t uninitcheck
.\t protomismatch
.\t iocompare gcc\build\Og\islands\ARM.bin --seconds 60 --sd --keys ok,down,ok,back
.\t emucompare gcc\build\Og\islands\ARM.bin --seconds 20 --keys ok,down,ok,back
.\t equivimg gcc\build\Og\islands\me3k.elf --jobs 4        (long)
```

`build.cmd` / `build.sh` run the first GCC steps (`gccbuild` twice, `flashcheck`, `uninitcheck`).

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
