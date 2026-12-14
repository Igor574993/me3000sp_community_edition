# Initial decompilation: from ARM.bin to source code

This section describes how the source code in `firmware/src` was recovered from Sofar's V3.60
`ARM.bin`: the one-time effort that ended with release CE 1.0 (tag `v1.0`, 2026-11-29). Everything a
developer needs for the ongoing work (building, changing, testing and releasing the firmware)
is in [developers.md](../developers.md) and does not depend on anything described here.

| Page | Content |
|---|---|
| this page | the process, step by step, and how to repeat it |
| [tools.md](tools.md) | every tool of `firmware/tools/initial_decompilation`, the Ghidra scripts, the files they use |
| [compiler-rules.md](compiler-rules.md) | what was learned about the vendor's compiler: which source shape gives which machine code; the rules for functions that could not be matched byte for byte |
| [gcc-port.md](gcc-port.md) | how the recovered source was made to build with GCC for release CE 1.0, and how that image was checked against the original |

## The result

At CE 1.0, every function of the original image had source code, and that source, compiled with
the vendor's compiler, reproduced the original:

| | Functions |
|---|---|
| byte-identical (MATCH) | 1377 |
| same size, differ only in which register holds a value, proven equivalent (NEAR) | 17 |
| other instruction choice, tested equivalent on fuzzed inputs (SAME) | 30 |
| total | 1424 |

No code was left outside a verified function: 76 % of the image is covered by them, the rest
is the vector table and 84.7 KB of constant data, strings and RAM initialisation data.

**From CE 1.1 on the source is no longer kept byte-identical with Sofar's image.** The GCC image
is the only product; changes are checked against the previous build, not against Sofar's code
(see [verification.md](../verification.md)). To repeat or extend the byte comparison, check out
`v1.0` (see [Repeating it](#repeating-it)).

## The process

### 1. The starting point

One file: `reference/firmware_V360/ES3000firmware/ARM.bin`, 354,508 bytes, SHA-256
`6AE23C9E722B562C28B81BD228A6A06BE78C5000CB1E5B9633BDD146448D130E`. No source, no symbols, no map
file. What the bytes showed at once:

- an NXP LPC17xx (Cortex-M3, Thumb-2): initial stack pointer 0x10008000, strings such as
  `LPC17xx\lpc17xx_uart.c` (the NXP driver library's assertion file names);
- linked at **0x18000**, behind a boot loader that is not in the firmware package;
- the reset handler at 0x180CD leads into ARM Compiler's `__main` / `__scatterload` with
  compressed RW data (`__decompress`): the image was linked by armlink, so it was built with
  Keil MDK.

Older and other vendor firmware versions (some are in `reference/`):
https://drive.google.com/drive/folders/1-AcNeoWvFcYnqnImUBnOYreo2CHbupfR

### 2. Disassembly in Ghidra

Ghidra 12.2 runs headless (the scripts are in `firmware/scripts`, the project folder
`firmware/ghidra_project` is not in git):

1. `Me3kSetup.java` creates the memory blocks (flash at 0x18000, RAM), sets Thumb mode and creates
   functions from the vector table, then Ghidra's analysis runs.
2. `Me3kFixSwitches.java` recovers the `tbb` / `tbh` jump tables Ghidra misses (39 of 41; two in
   the C library were left) and analysis runs again.
3. `Me3kExport.java`, `Me3kInsns.java`, `Me3kXrefs.java` write the exports in `firmware/out`:
   `functions.csv` (every function: address, size, name), `instructions.tsv` (every instruction),
   `xrefs.tsv` (data references). All tools read these files; none of them needs Ghidra.

At the start Ghidra knew 1127 functions; 69 % of the bytes were instructions, 12 % data and 19 %
unclassified. Code Ghidra never turned into a function was found later by `gaps` (step 9).

Names live in one file, `firmware/config/symbols.txt` (`<address> <name> code|data`), which
`ghidra_sync` pushes back into Ghidra (`Me3kApplySymbols.java`) before it re-exports `out/`.

### 3. Finding the compiler

The firmware contains the NXP LPC17xx driver library, whose source is public. That made a
calibration possible: compile a driver function from NXP's source and compare the bytes.

- Fingerprint of the code: no `movw`/`movt` pairs, about 21,000 literal-pool loads, 426 hardware
  divisions, 41 `tbb`/`tbh` tables: ARM Compiler 5 (armcc), not armclang 6.
- Keil MDK 5.43a (MDK-Lite licence) with **ARM Compiler 5.06 update 7** (build 960) was installed.
  `TIM_ClearIntPending` (0x4D33C), compiled from NXP's source with
  `--cpu=Cortex-M3 -O0 --c99 --split_sections --apcs=interwork -D__MICROLIB`, matched byte for
  byte. `-O1` to `-O3` all differ. Later the Sofar application code proved to be `-O0` too.
- The driver library is NXP's **v2.x** (2010), built with `DEBUG`: every `CHECK_PARAM` calls
  `check_failed` with a file name and line number. Matching it needs the v2.x source and
  `#line N "LPC17xx\\lpc17xx_xxx.c"` lines. (NXP's v3.1 headers are used, the API is the same.)

From then on there was a test for every line of recovered source: compile it and compare the
bytes.

**The licence limit.** MDK-Lite cannot link an image larger than 32 KB, and its compiler writes
objects in a wrapped format that only Arm's tools read. So the comparison is made **per
function** (compile, disassemble the object with `fromelf`, compare), and no complete image is
ever linked with the vendor's toolchain. Converting the wrapped objects or splicing them with
another linker to get around the limit was ruled out. The complete image comes from GCC
instead (step 10).

### 4. The verifier

`verify` is the proof. For each source file it compiles every function into its own section,
disassembles it with `fromelf` and compares it with the original bytes at the address
`symbols.txt` gives the function:

- every byte that is not relocated must be identical;
- every call (`bl`) must go to the address `symbols.txt` gives the callee;
- every pointer word in the literal pool must be the address of its symbol;
- the function must fit its slot (the next function's address).

Only then the function is **MATCH**. The full run writes `firmware/build/verify_report.txt`, which
`todo` reads. Other states: `INSIDE` (a Ghidra entry point inside a matched function),
`UNLINKED` (library functions the original linker left out), `LIB` (C library sections, step 5),
`NEAR` and `SAME` (step 8). It also assembles the RTOS port and the start-up code.

### 5. Library code first

A large part of the image is code whose source is public. Recognising it named hundreds of
functions without manual work and left the vendor's own code:

| Code | How it was matched |
|---|---|
| NXP LPC17xx driver library v2.x | source copied verbatim, `#line` for the assertions; Sofar edited some files (the CAN driver has most `CHECK_PARAM`s removed and Sofar code inside) |
| uC/OS-II | the kernel was named from a reference source (v2.93; the firmware has an older version with the v2.52 TCB layout), then written to match |
| FatFs R0.13a | identified from one function only that release has in this form; `libmatch` compiled the reference source and placed 48 of 59 functions exactly in the first run; the configuration (`FF_VOLUMES 2`, LFN, code page 437) followed from the near misses |
| SD card driver | ALIENTEK `MMC_SD.c` on SSP0 |
| C library (armlib, microlib, fplib) | not written as C: `armlib --record` finds the library sections and records them in `config/libfuncs.tsv`; verify counts them as `LIB` |

### 6. The application, function by function

Each remaining function was rewritten in C until the compiler produced the original bytes. At
`-O0` armcc translates statement by statement, so the machine code shows the shape of the
original source: the order of the statements, the types of the variables, a `switch` or an `if`
chain, even which functions were in the same file (see [compiler-rules.md](compiler-rules.md)).

The loop for one function:

1. **Pick** a function: `calls range`, `todo`, or the next caller of something just matched.
2. **Read** it: `dis <name>` prints the annotated assembly (pool words resolved to symbols,
   strings and peripherals, calls by name) and a summary of the literal pool and the callees,
   which is the list of declarations the C file needs. For every global it touches that is
   not laid out yet, `offsets <global>` lists every offset any function accesses, with width,
   read/write counts and bit-field operations: one literal base with offsets is a struct.
   `table` dumps constant tables, `strings` and `wordrefs` find who uses a text or an address.
3. **Write** it in `firmware/src` (`src/nxp` for driver code, `src/app` for Sofar's code), in
   the file the evidence points to (callers and callees in the same file change the frame).
4. **Verify**: `verify "app/<file>"`.
5. **When it does not match**: `compare <file> <fn> --diff` shows only the differing
   instructions, `shape` the inserted or missing ones once the layout shifts. A register or
   instruction choice is reproduced in a few-line experiment with `snip --vs fn+0xOFF:N`
   (compiled next to the original instructions), the shape that gives it is put back, and
   `vgen` searches the remaining choices (types, statement forms, declaration order) over the
   whole function: it generates every combination of the marked choice points and scores them
   in parallel.
6. **Name** what was learned: rows in a `config/names_*.tsv`, `set_symbols <tsv> --fix`
   (updates `symbols.txt` and every source line using an old name), `ghidra_sync`, and the full
   `verify`. Unknown globals get `g_unk_<address>` / `k_unk_<address>` names, which `autosym` adds
   to `symbols.txt`; `rename_unk` renames them in bulk later. A name that is inferred, not
   confirmed, starts with `likely_` or `maybe_`.
7. **Commit** after every verified batch and before bulk edits (a tool once overwrote a source
   file and 35 verified functions had to be recovered).

Understanding the device went along with it. Tools that look at the whole firmware at once
produced the documents in `firmware/docs`: `menumap` (every store of a handler into the menu
table: the screens, their texts, the menu tree), `callargs` (the arguments of every call to a
function), `eemap` (the EEPROM map, `eeprom_map.md`), `settings` (every number editor of the
menu with its limits and storage, `settings_map.md`), `calls` / `callchain` (who calls what, up
to which task or interrupt).

### 7. Speed-ups

With most of the image done, repetition took over:

- `clonegen`: open functions whose code equals a matched one apart from symbols and callees get
  a renamed copy of that source (run after every batch).
- `simplegen`, `calls2c`: the common `-O0` shapes of menu handlers (store a constant, call
  something) generated from the listing.
- `csvgen`, `strexpand`, `autotestgen`: the CSV and report writers that build text one
  character at a time (`buf[len] = c; len++;` for every character).
- `swsim`: simulates a `switch` dispatch (compare tree, `tbb`, `tbh`) to recover which case
  goes to which code block; the cases are then written in code order.
- Functions with hundreds of `if` leaves or long stage machines were generated from the listing
  by a one-off script that printed the C.

### 8. What could not be matched byte for byte

47 functions resisted: the compiler chose other registers or one instruction more or less,
and no source shape found reproduced it (one hypothesis: those objects came from another armcc
build). Two rules, set by the project owner, let them into the source without lowering the bar
for what the device does:

- **NEAR** (`/* NOT 1:1 (Name): ... */` above the definition): same size, every instruction the
  same operation, only the registers differ. `regmap` proves it by translation validation of the
  whole function: both sides disassembled, walked in lockstep with a register correspondence;
  every value stored, compared, passed or returned must correspond. Only `PROVEN` counts.
- **SAME** (`/* NO BIN MATCH, SAME EFFECT (Name): ... */`): other instructions or another size.
  `equiv` runs the original bytes and the compiled code in the emulator's CPU on the same
  fuzzed inputs (a coverage-guided fuzzer, callees as stubs) and compares calls, arguments,
  memory, peripheral accesses and results. It is a test, not a proof; at least 90 % coverage
  is required. A `DIFFERENT` result is a source error until shown otherwise: it found two real
  mistakes in a CSV writer, after which all six writers of that family matched 1:1.

`promote_near` moves such a function into `src` with its comment; `verify` reruns `regmap` /
`equiv` (results cached in `config/equiv_cache.json`) and reports `NEAR` / `SAME`. Details:
[compiler-rules.md](compiler-rules.md#not-11-but-proven-equivalent-near).

### 9. Completeness

`todo` lists the functions without a verified state, but it only knows Ghidra's functions.
`gaps` lists the image bytes that no verified function covers, with the number of bytes Ghidra
disassembled in each gap: code that never became a function shows up there. At the end both
were empty.

### 10. A complete image with a free compiler

The per-function proof does not produce a flashable image, and the vendor's compiler is not free.
So the same source was made to build with the Arm GNU Toolchain (GCC 14.2): constants and RAM
symbols at their original addresses (`gcc_gen`), a few blocks of original machine code kept in
place (the "islands": bit-banged EEPROM / clock access, LCD bus cycle, busy delays), fixes for
undefined behaviour that armcc happened to get right, and a second kind of check that compares
behaviour instead of bytes, because GCC's machine code is different. An LPC1768 emulator was
written to run both images side by side. All of this, with the checks and the result for CE 1.0,
is in [gcc-port.md](gcc-port.md). Release CE 1.0 (2026-11-29) is that image; it ran on a real
inverter the same day.

### Working practice

- All tools are Python 3 with the standard library only, run as `.\t <tool>` (Windows) or
  `./tb <tool>` from `firmware/`; they print little by default (`verify` only mismatches,
  `dis --summary`, `snip --best N`) because long listings were the main cost.
- Tools that can run away have limits: `equiv` once took 20 GB of memory, since then it has
  step, call and write limits per run, a wall clock and a hard 1.5 GB memory limit.
- Long jobs (full `verify`, `equiv`) one at a time: they share the objects in `build/obj`.

## Repeating it

1. `git checkout v1.0`: the source as it was verified. (`main` has moved on; its source no longer
   matches the original by design.)
2. Install:
   - Keil MDK 5 with ARM Compiler 5.06 update 7 (MDK-Lite is enough). The tools look in
     `C:\Tools\ARM_Compiler_5.06u7\bin` and `C:\Tools\Keil_v5\ARM\sw\mappings`, or where
     `ME3K_ARMCC_BIN` and `ME3K_KEIL_MAPPINGS` say.
   - Ghidra 12.2 with a JDK 25, only to recreate the exports in `firmware/out` or to push new
     names into Ghidra (`GHIDRA_INSTALL_DIR`, `JAVA_HOME`). The exports are in git, so reading
     and verifying functions does not need Ghidra.
3. From `firmware/`: `.\t verify` (full run, a few minutes) must report 1377 MATCH, 17 NEAR,
   30 SAME. `.\t todo --stats` and `.\t gaps` show what is left: nothing.

Not in git: the Ghidra project (`firmware/ghidra_project`), the working folder of unmatched
functions (`firmware/wip`, empty at CE 1.0), the build output (`firmware/build`).
