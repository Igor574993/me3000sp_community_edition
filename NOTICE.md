# Licences: what is whose

The ME3000SP Community Edition is an independent interoperability and repair project. It is
not made, tested or supported by Sofar. This file says which parts of the repository the
project licenses, and which parts belong to somebody else and are **not** licensed by it.

## The project's own work: as open as it gets

| Part | Licence |
|---|---|
| The Community Edition's own code: `firmware/gcc/port/`, the linker script and build files in `firmware/gcc/`, `firmware/tools/`, the scripts in the top folder, `.github/` | [0BSD](LICENSE) |
| The emulator: `emulator/` | [0BSD](LICENSE) |
| The documentation and its pictures: `README.md`, `CHANGELOG.md`, `docs/`, `firmware/docs/`, the other `README.md` files | [CC0 1.0](LICENSE-docs) |
| What the project added to the recovered source in `firmware/src/` and `firmware/include/`: the names, the comments, the structure, the fixes and additions marked `CE_MODIFIED` | [0BSD](LICENSE), as far as the project has rights in it (see below) |

The project's own code files carry the line `SPDX-License-Identifier: 0BSD`. Files without it are the
recovered source, third-party or generated files, data, or documentation (CC0).

0BSD and CC0 ask for nothing: use it, change it, sell it, without naming anyone. Both say that
there is **no warranty**. This is firmware for a device that handles mains voltage and a battery:
you install and use it at your own risk.

## Not the project's: no licence is given or implied

**Sofar's firmware.** The ME3000SP firmware is Sofar's program.
- `reference/` holds Sofar's original firmware files and manuals, unchanged, and a protocol
  document of Pylontech.
- `firmware/src/app/`, the headers that go with it and `firmware/gcc/gen/` are that firmware,
  recovered from the image V3.60 and written out as source so that it can be repaired and made to
  work with other equipment. The underlying program remains Sofar's. The project cannot license
  it and does not claim to; the 0BSD licence above covers only what the project itself added.
- `DSPM.bin` and `DSPS.bin` in a release package are Sofar's files for the two DSPs, unchanged.
- "Sofar" and "ME3000SP" are names of their owner and are used only to say what the firmware is
  for.

**Third-party components inside the firmware.** They keep their own terms; their notices stay in
the files.

| Component | Where | Owner and terms |
|---|---|---|
| uC/OS-II real-time kernel, V2.52 | `firmware/src/ucos2/`, `firmware/include/ucos_ii.h`, `firmware/gcc/port/os_cpu_a.S` | Micrium (Jean J. Labrosse), today Silicon Labs. Recovered from Sofar's image like the rest. Its publisher put uC/OS-II under the Apache License 2.0 in 2020; this project does not claim that this covers the version found here. |
| FatFs R0.13a | `firmware/src/fatfs/` | Copyright (C) 2017 ChaN. Its licence is below. |
| LPC17xx driver library | `firmware/src/nxp/`, `firmware/include/nxp/lpc17xx_*.h`, `lpc_types.h` | Copyright (C) 2010 NXP Semiconductor. Supplied "as is" for use with NXP's products; see the header of each file. |
| CMSIS Cortex-M3 headers | `firmware/include/nxp/core_cm*.h`, `LPC17xx.h`, `system_LPC17xx.h` | Copyright (C) 2009-2010 ARM Limited. "Can be freely distributed within development tools that are supporting such ARM based processors"; see the header of each file. |
| Start-up code and one C library routine of the vendor's toolchain | `firmware/src/startup/`, `firmware/src/armlib/` | The LPC17xx start-up file (NXP / Arm) and `strcat` of Arm's C library, as found in Sofar's image. Kept for reference; the released image is built with the project's own start-up code and newlib. |
| C library and compiler support in a built image | not in the repository; linked from the Arm GNU Toolchain | newlib (BSD-style licences) and libgcc (GPL 3 with the GCC Runtime Library Exception). |

### FatFs licence

```
FatFs - Generic FAT Filesystem Module  R0.13a

Copyright (C) 2017, ChaN, all right reserved.

FatFs module is an open source software. Redistribution and use of FatFs in
source and binary forms, with or without modification, are permitted provided
that the following condition is met:

1. Redistributions of source code must retain the above copyright notice,
   this condition and the following disclaimer.

This software is provided by the copyright holder and contributors "AS IS"
and any warranties related to this software are DISCLAIMED.
The copyright owner or contributors be NOT LIABLE for any damages caused
by use of this software.
```

## If you reuse something

- A tool, the emulator, a test, a page of the documentation, the Community Edition's own
  functions: take it, no conditions.
- The firmware as a whole, or the recovered source: the project's licence does not make Sofar's
  program free. What you may do with it depends on the law where you are (repair,
  interoperability) and is your own decision.
